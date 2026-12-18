# Secure UART bootloader for STM32F103C8T6

This repository contains a custom USART1 bootloader and a separate demonstration application for the STM32F103C8T6 Blue Pill. The bootloader accepts authenticated, versioned and resumable application updates through a CP2102 USB-UART bridge.

## Features

- Binary packets with `0xAA` SOF and reflected CRC32.
- HMAC-SHA256 challenge-response authentication.
- Image MAC over `IMG1 | version | size | image`.
- Append-only update metadata with torn-record recovery.
- Persistent boot counter and anti-rollback version floor.
- Resume after an interrupted transfer.
- Application CRC and MAC verification at commit and boot.
- Safe vector-table validation and application handoff.

## Memory map

| Region | Start | End (exclusive) | Size |
|---|---:|---:|---:|
| Bootloader | `0x08000000` | `0x08004000` | 16 KiB |
| Application | `0x08004000` | `0x0800F800` | 46 KiB |
| Security log | `0x0800F800` | `0x0800FC00` | 1 KiB |
| Update metadata | `0x0800FC00` | `0x08010000` | 1 KiB |

The bootloader never erases or programs its own 16 KiB region. The application linker script is limited to 46 KiB and relocates its vector table to `0x08004000`.

## Hardware and UART

| CP2102 | Blue Pill |
|---|---|
| TXD | PA10 / USART1_RX |
| RXD | PA9 / USART1_TX |
| GND | GND |

The custom protocol uses 115200 baud, 8 data bits, no parity, one stop bit and no flow control. `BOOT0=HIGH` selects the factory ROM bootloader for initial programming. `BOOT0=LOW` starts the custom bootloader.

## Build

The root Makefile uses `arm-none-eabi-gcc -Os`, includes the STM32 HAL sources, produces a binary, and rejects any bootloader image larger than 16 KiB:

```sh
make
```

The host tests use a simulated Flash with one-to-zero programming and power-loss injection:

```sh
make host-tests
```

The local key files are intentionally ignored. Copy the example templates and use the same development key on the device and host. Never commit a real key.

## Update procedure

1. Build the bootloader and application.
2. With `BOOT0=HIGH`, connect STM32CubeProgrammer to the factory UART bootloader and program the bootloader at `0x08000000`.
3. Set `BOOT0=LOW`, reset the board, and confirm the custom banner in a terminal.
4. Install the host dependency with `python -m pip install -r Tools/requirements.txt`.
5. Upload the application:

```sh
python Tools/secure_upload_firmware.py --port COM7 --version 1
```

Use `--status-only` to inspect progress without modifying application Flash. A new version must be strictly above the persistent security floor.

## RDP warning and key protection

The development key is symmetric and is present in the bootloader image. It is not a production-grade root of trust while Flash can be read through a debugger or factory programming interface. After recovery and verification, STM32CubeProgrammer can enable Read Out Protection:

1. Connect to the device with STM32CubeProgrammer.
2. Open **Option Bytes**.
3. Set **Read Out Protection** to **Level 1**.
4. Apply the option-byte change and reset the device.

Changing RDP back to Level 0 performs a mass erase on STM32F1 devices. Treat that operation as destructive: it erases the bootloader, application, metadata and security log.

## Known limits

- Power loss during security-page compaction resets the persisted counter and floor to the last record that was successfully rewritten.
- Challenge nonce uniqueness depends on that persisted boot-counter write completing; a power cut during security-page compaction is the documented exception.
- A torn commit in the last metadata slot leaves the update active; recovery requires a new update with version+1 because the security floor may already have advanced.
- HMAC verification adds about 1 second to boot on the current implementation.
- v1.0 metadata is ignored because only `UBL2` format version 2 records are accepted.
- A symmetric key stored in internal Flash is only protected from readout after RDP Level 1 is enabled; RDP is not a substitute for device-specific provisioning.

See [`SECURE_UPDATE_DESIGN.md`](SECURE_UPDATE_DESIGN.md) for the state machine and [`docs/THREAT_MODEL.md`](docs/THREAT_MODEL.md) for assumptions and limitations.
