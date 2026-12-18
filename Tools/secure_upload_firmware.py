"""Upload a versioned image through the v2.0 secure bootloader."""

import argparse
import struct
import sys
import time
from pathlib import Path

import serial

from auth_key_local import UPDATE_KEY
from blproto import (
    APP_BASE,
    APP_MAX,
    CHUNK,
    CMD_BEGIN_UPDATE,
    CMD_END_UPDATE,
    CMD_JUMP_TO_APP,
    CMD_WRITE_DATA_V2,
    STATE_ACTIVE,
    Protocol,
    app_info,
    authenticate,
    crc32_stm32,
    image_mac,
    request,
)

REPOSITORY_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_FIRMWARE = (
    REPOSITORY_ROOT
    / "Application"
    / "Debug"
    / "STM32F103_Bootloader_Application.bin"
)


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="serial port, for example COM7")
    parser.add_argument("--firmware", type=Path, default=DEFAULT_FIRMWARE)
    parser.add_argument("--version", type=int, required=True)
    parser.add_argument("--no-prompt", action="store_true")
    parser.add_argument("--status-only", action="store_true")
    parser.add_argument("--stop-after", type=int, default=0,
                        help="stop after N packets for resume testing")
    return parser.parse_args()


def main():
    args = parse_args()

    if args.version < 1:
        raise RuntimeError("version must be at least 1")
    if not args.firmware.is_file():
        raise RuntimeError(f"firmware file not found: {args.firmware}")

    image = args.firmware.read_bytes()
    if not image or len(image) > APP_MAX:
        raise RuntimeError(f"image must be between 1 and {APP_MAX} bytes")

    image_crc = crc32_stm32(image)
    chunks = [image[i:i + CHUNK] for i in range(0, len(image), CHUNK)]

    print("STM32 SECURE UART UPLOADER")
    print(f"Firmware : {args.firmware}")
    print(f"Version  : {args.version}")
    print(f"Size/CRC : {len(image)} / 0x{image_crc:08X}")

    with serial.Serial(args.port, 115200, 8, serial.PARITY_NONE, 1,
                       timeout=0.10, write_timeout=2) as ser:
        protocol = Protocol(ser)
        if not args.no_prompt:
            input(f"{args.port} is ready. Press RESET now, then press Enter here: ")
        else:
            time.sleep(0.3)
        ser.reset_input_buffer()

        _, image_key = authenticate(protocol, UPDATE_KEY)
        print("Authentication: PASS")

        info = app_info(protocol)
        print(
            "Device status: state={state}, version={version}, size={size}, "
            "crc=0x{crc:08X}, next_sequence={sequence}, written={written}, "
            "floor={floor}".format(**info)
        )

        if args.status_only:
            return

        matches_active = (
            info["state"] == STATE_ACTIVE
            and info["version"] == args.version
            and info["size"] == len(image)
            and info["crc"] == image_crc
        )

        if not matches_active:
            if args.version <= info["floor"]:
                raise RuntimeError(
                    "version must be above the floor; "
                    f"requested {args.version}, current floor {info['floor']}"
                )
            print("Starting a new update...")
            request(
                protocol,
                CMD_BEGIN_UPDATE,
                struct.pack("<III", args.version, len(image), image_crc),
            )
            info = app_info(protocol)

        sequence = info["sequence"]
        offset = info["written"]
        if offset > len(image) or sequence > len(chunks):
            raise RuntimeError("invalid device progress")

        print(f"Resuming at packet {sequence}, byte {offset}")

        for index in range(sequence, len(chunks)):
            chunk = chunks[index]
            payload = struct.pack("<IH", APP_BASE + offset, index) + chunk
            request(protocol, CMD_WRITE_DATA_V2, payload)
            offset += len(chunk)
            print(
                f"\rProgress: {offset * 100 // len(image):3d}% "
                f"({offset}/{len(image)})",
                end="",
                flush=True,
            )

            if args.stop_after and index + 1 >= args.stop_after:
                print("\nIntentional interruption. Run the same command again to resume.")
                return

        mac = image_mac(image_key, args.version, image)
        request(protocol, CMD_END_UPDATE, mac)
        print("\nImage CRC and MAC verified; metadata committed.")
        request(protocol, CMD_JUMP_TO_APP)
        print("Application launched.")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(f"UPLOAD FAILED: {error}")
        sys.exit(1)
