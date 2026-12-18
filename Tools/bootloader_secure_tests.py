"""Run the authenticated v2 bootloader smoke tests."""

import argparse
import sys
import time

import serial

from auth_key_local import UPDATE_KEY
from blproto import (
    CMD_AUTH_CHALLENGE,
    CMD_AUTH_RESPONSE,
    NACK_AUTH,
    Protocol,
    auth_response,
    derive_keys,
    request,
)


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--no-prompt", action="store_true")
    return parser.parse_args()


def expect_auth_rejection(protocol, payload):
    try:
        request(protocol, CMD_AUTH_RESPONSE, payload)
    except Exception as error:
        if getattr(error, "status", None) == NACK_AUTH:
            return
        raise
    raise RuntimeError("authentication response was accepted")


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

        challenge = request(protocol, CMD_AUTH_CHALLENGE)
        if len(challenge) != 17:
            raise RuntimeError("invalid authentication challenge")
        expect_auth_rejection(protocol, bytes(32))
        print("Wrong key rejected: PASS")

        challenge = request(protocol, CMD_AUTH_CHALLENGE)
        response = auth_response(auth_key, challenge[1:])
        request(protocol, CMD_AUTH_RESPONSE, response)
        print("Challenge: PASS")

        expect_auth_rejection(protocol, response)
        print("Replayed response rejected: PASS")

    print("Secure negative-path tests passed; application Flash was not modified.")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(f"TEST FAILED: {error}")
        sys.exit(1)
