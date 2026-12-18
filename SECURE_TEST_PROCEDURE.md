# Secure bootloader v2.0 test procedure

## Hardware setup

- STM32F103C8T6 Blue Pill
- CP2102: TXD -> PA10, RXD -> PA9, GND -> GND
- Custom UART: 115200 baud, 8 data bits, no parity, 1 stop bit
- `BOOT0=LOW` for normal custom-bootloader operation

Close Tera Term before running a Python tool because only one application can own the serial port.

## 1. Install the bootloader

1. Set `BOOT0=HIGH` and keep PB2/BOOT1 LOW.
2. Open STM32CubeProgrammer and select UART.
3. Select the board's COM port, 115200 baud, even parity, 8 data bits, 1 stop bit and no flow control for the factory ROM protocol.
4. Program `Debug/STM32F103_USART_Bootloader.bin` at `0x08000000` with verification enabled.
5. Set `BOOT0=LOW`, reset the board and confirm the custom banner.

## 2. Secure protocol tests

From the repository root, run:

```powershell
py Tools\bootloader_secure_tests.py --port COM7
```

Expected checks:

```text
Wrong key rejected: PASS
Challenge: PASS
Replayed response rejected: PASS
Secure negative-path tests passed; application Flash was not modified.
```

The non-destructive negative suite additionally checks bad CRC, rejection of legacy `WRITE_DATA`, unauthenticated protected commands, wrong-key rejection and response replay:

```powershell
py Tools\bootloader_negative_tests.py --port COM7
```

## 3. Authenticated application update

Build the application so its binary is available under `Application/Debug/`, then run:

```powershell
py Tools\secure_upload_firmware.py --port COM7 --version 1
```

The uploader authenticates, begins or resumes the update, sends the image MAC in `END_UPDATE`, verifies the image CRC and MAC, commits metadata and launches the application. `--status-only` reads progress without modifying application Flash.

## 4. Resume test

Start an interrupted version 2 update:

```powershell
py Tools\secure_upload_firmware.py --port COM7 --version 2 --stop-after 16
```

Run the same command again without `--stop-after`:

```powershell
py Tools\secure_upload_firmware.py --port COM7 --version 2
```

Expected result: the uploader reports the persisted sequence and byte offset, completes the image, verifies CRC and MAC, commits it and launches the application.

## 5. Anti-rollback test

After version 2 is committed, attempt version 1:

```powershell
py Tools\secure_upload_firmware.py --port COM7 --version 1
```

Expected result: the bootloader reports that the version must be above the security floor and does not erase or modify the installed application.

## Development-key limitation

The HMAC key is intentionally a development secret for this project. A production design needs device-specific provisioning or a signed-image scheme. RDP Level 1 protects the key from ordinary readout; changing RDP back to Level 0 performs a destructive mass erase.
