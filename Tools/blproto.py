"""Protocol helpers for the STM32F103 secure UART bootloader."""

import hashlib
import hmac
import struct
import time

SOF = 0xAA
BAUDRATE = 115200
APP_BASE = 0x08004000
APP_MAX = 47104
CHUNK = 26
MAX_PAYLOAD = 32

CMD_GET_APP_INFO = 0x07
CMD_BEGIN_UPDATE = 0x08
CMD_WRITE_DATA_V2 = 0x09
CMD_GET_PROGRESS = 0x0A
CMD_END_UPDATE = 0x0B
CMD_AUTH_CHALLENGE = 0x0C
CMD_AUTH_RESPONSE = 0x0D
CMD_JUMP_TO_APP = 0x06
CMD_ERASE_APP = 0x04
CMD_WRITE_DATA = 0x05

ACK = 0x00
NACK_COMMAND = 0x01
NACK_LENGTH = 0x02
NACK_CRC = 0x03
NACK_FLASH = 0x04
NACK_AUTH = 0x05
NACK_MAC = 0x06

STATE_EMPTY = 0
STATE_ACTIVE = 1
STATE_VALID = 2

NACK_MESSAGES = {
    NACK_COMMAND: "unsupported command",
    NACK_LENGTH: "invalid payload length or update size",
    NACK_CRC: "packet CRC32 failed",
    NACK_FLASH: "Flash operation, state, address, or version-floor check failed",
    NACK_AUTH: "authentication required or authentication failed",
    NACK_MAC: "image MAC verification failed",
}


class BootloaderError(RuntimeError):
    """Protocol or bootloader response error."""


class NackError(BootloaderError):
    def __init__(self, command, status, payload):
        message = NACK_MESSAGES.get(status, f"unknown NACK status 0x{status:02X}")
        super().__init__(
            f"bootloader NACK for 0x{command:02X}: {message} "
            f"(payload={payload.hex()})"
        )
        self.command = command
        self.status = status
        self.payload = payload


def crc32_stm32(data):
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ 0xEDB88320 if crc & 1 else crc >> 1
    return crc ^ 0xFFFFFFFF


def make_packet(command, payload=b""):
    if len(payload) > MAX_PAYLOAD:
        raise ValueError("payload exceeds 32 bytes")
    body = bytes([command]) + struct.pack("<H", len(payload)) + payload
    return bytes([SOF]) + body + struct.pack("<I", crc32_stm32(body))


def derive_keys(master):
    auth_key = hmac.new(master, b"STM32BL-AUTH-v2", hashlib.sha256).digest()
    image_key = hmac.new(master, b"STM32BL-IMAGE-v2", hashlib.sha256).digest()
    return auth_key, image_key


def auth_response(auth_key, nonce):
    return hmac.new(auth_key, b"AUTH" + nonce, hashlib.sha256).digest()


def image_mac(image_key, version, image):
    message = b"IMG1" + struct.pack("<II", version, len(image)) + image
    return hmac.new(image_key, message, hashlib.sha256).digest()


def read_exact(ser, count, deadline):
    result = bytearray()
    while len(result) < count:
        if time.monotonic() >= deadline:
            raise TimeoutError(
                f"expected {count} bytes, received {len(result)}"
            )
        result.extend(ser.read(count - len(result)))
    return bytes(result)


def receive_frame(ser, expected_command=None, timeout=4.0):
    deadline = time.monotonic() + timeout
    while True:
        if read_exact(ser, 1, deadline)[0] != SOF:
            continue

        command = read_exact(ser, 1, deadline)[0]
        length = struct.unpack("<H", read_exact(ser, 2, deadline))[0]
        if length > MAX_PAYLOAD:
            continue

        payload = read_exact(ser, length, deadline)
        received_crc = struct.unpack("<I", read_exact(ser, 4, deadline))[0]
        body = bytes([command]) + struct.pack("<H", length) + payload

        if received_crc != crc32_stm32(body):
            continue
        if expected_command is not None and command != expected_command:
            continue
        return command, payload


def request(protocol, command, payload=b""):
    protocol.serial.write(make_packet(command, payload))
    protocol.serial.flush()
    _, response = receive_frame(protocol.serial, command | 0x80)

    if not response:
        raise BootloaderError("empty bootloader response")
    if response[0] != ACK:
        raise NackError(command, response[0], response)
    return response


def app_info(protocol):
    response = request(protocol, CMD_GET_PROGRESS)
    if len(response) != 29:
        raise BootloaderError(f"unexpected app-info length: {len(response)}")

    return {
        "state": response[1],
        "version": struct.unpack_from("<I", response, 5)[0],
        "size": struct.unpack_from("<I", response, 9)[0],
        "crc": struct.unpack_from("<I", response, 13)[0],
        "sequence": struct.unpack_from("<I", response, 17)[0],
        "written": struct.unpack_from("<I", response, 21)[0],
        "floor": struct.unpack_from("<I", response, 25)[0],
    }


def authenticate(protocol, master):
    auth_key, image_key = derive_keys(master)
    challenge = request(protocol, CMD_AUTH_CHALLENGE)
    if len(challenge) != 17:
        raise BootloaderError("invalid authentication challenge")

    nonce = challenge[1:]
    request(protocol, CMD_AUTH_RESPONSE, auth_response(auth_key, nonce))
    return auth_key, image_key


class Protocol:
    def __init__(self, serial_port):
        self.serial = serial_port
