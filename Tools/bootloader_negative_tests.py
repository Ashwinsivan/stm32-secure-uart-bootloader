"""Run non-destructive negative-path tests against the v2.0 bootloader."""

import argparse
import struct
import sys
import time

import serial

from auth_key_local import UPDATE_KEY
from blproto import (
    CMD_AUTH_CHALLENGE,
    CMD_AUTH_RESPONSE,
    CMD_BEGIN_UPDATE,
    CMD_END_UPDATE,
    CMD_ERASE_APP,
    CMD_WRITE_DATA,
    CMD_WRITE_DATA_V2,
    NACK_AUTH,
    NACK_COMMAND,
    NACK_CRC,
    Protocol,
    auth_response,
    derive_keys,
    make_packet,
    receive_frame,
)


def send_expect(ser, command, payload, expected_status, label):
    ser.write(make_packet(command, payload))
    ser.flush()
    response_command, response = receive_frame(ser, command | 0x80)
    if response != bytes([expected_status]):
        raise RuntimeError(
            f"{label} failed: command=0x{response_command:02X}, "
            f"payload={response.hex()}"
        )
    print(f"{label}: PASS")


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--no-prompt", action="store_true")
    return parser.parse_args()


def request_raw(ser, command, payload=b""):
    ser.write(make_packet(command, payload))
    ser.flush()
    _, response = receive_frame(ser, command | 0x80)
    return response


def main():
    args = parse_args()
    auth_key, _ = derive_keys(UPDATE_KEY)

    with serial.Serial(args.port, 115200, 8, serial.PARITY_NONE, 1,
                       timeout=0.1, write_timeout=2) as ser:
        protocol = Protocol(ser)
        if not args.no_prompt:
            input(f"{args.port} is ready. Press RESET now, then press Enter here: ")
        else:
            time.sleep(0.3)
        ser.reset_input_buffer()

        bad_crc = bytearray(make_packet(0x0A))
        bad_crc[-1] ^= 0xFF
        ser.write(bad_crc)
        ser.flush()
        _, response = receive_frame(ser, 0x8A)
        if response != bytes([NACK_CRC]):
            raise RuntimeError(f"Invalid CRC failed: {response.hex()}")
        print("Invalid CRC: PASS")

        legacy_payload = struct.pack("<I", 0x08004000) + b"\xAA"
        send_expect(ser, CMD_WRITE_DATA, legacy_payload,
                    NACK_COMMAND, "Legacy WRITE_DATA rejected")

        send_expect(ser, CMD_ERASE_APP, b"", NACK_AUTH,
                    "Unauthenticated ERASE_APP")
        send_expect(ser, CMD_BEGIN_UPDATE, struct.pack("<III", 1, 1, 0),
                    NACK_AUTH, "Unauthenticated BEGIN_UPDATE")
        send_expect(ser, CMD_WRITE_DATA_V2,
                    struct.pack("<IH", 0x08004000, 0) + b"\xAA",
                    NACK_AUTH, "Unauthenticated WRITE_DATA_V2")
        send_expect(ser, CMD_END_UPDATE, bytes(32), NACK_AUTH,
                    "Unauthenticated END_UPDATE")

        challenge = request_raw(ser, CMD_AUTH_CHALLENGE)
        if len(challenge) != 17:
            raise RuntimeError("invalid challenge response")
        wrong_result = request_raw(ser, CMD_AUTH_RESPONSE, bytes(32))
        if wrong_result != bytes([NACK_AUTH]):
            raise RuntimeError(f"wrong key was accepted: {wrong_result.hex()}")
        print("Wrong key rejected: PASS")

        challenge = request_raw(ser, CMD_AUTH_CHALLENGE)
        valid = auth_response(auth_key, challenge[1:])
        if request_raw(ser, CMD_AUTH_RESPONSE, valid) != bytes([0]):
            raise RuntimeError("valid authentication failed")
        replay_result = request_raw(ser, CMD_AUTH_RESPONSE, valid)
        if replay_result != bytes([NACK_AUTH]):
            raise RuntimeError(f"replayed response was accepted: {replay_result.hex()}")
        print("Replayed response rejected: PASS")

    print("Negative-path tests passed; application Flash was not modified.")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(f"TEST FAILED: {error}")
        sys.exit(1)
