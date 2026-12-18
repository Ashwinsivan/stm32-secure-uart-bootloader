# Secure update design v2.0

## Memory ownership

The 64 KiB device is divided into a 16 KiB bootloader, a 46 KiB application, a 1 KiB security log and a 1 KiB update-metadata page. All Flash operations are checked against these regions. Application writes are restricted to `0x08004000` through `0x0800F7FF`; security and metadata operations use only their own pages.

## Packet and authentication flow

Packets retain the v1 framing:

```text
0xAA | command | payload_length:u16_le | payload | CRC32:u32_le
```

CRC32 covers command, length and payload. The host first requests a challenge. The bootloader derives `auth_key` and `image_key` from the provisioned master key, creates a nonce containing the device UID, ID code, persisted boot counter, request counter and timebase, and accepts one matching HMAC response. Sessions expire after 120 seconds of inactivity.

The image MAC is:

```text
HMAC-SHA256(image_key,
            "IMG1" | version:u32_le | size:u32_le | image_bytes)
```

`END_UPDATE` carries the 32-byte MAC. The bootloader checks authentication, payload length, active state, written size, image CRC and image MAC in that order. Only then does it raise the version floor, commit a `VALID` record and revoke the session.

## Metadata records

The metadata page contains eight 128-byte `UBL2` records. Slot 0 records `BEGIN_UPDATE`; slots 1–6 record checkpoints every 256 packets; slot 7 is reserved for the commit. A checkpoint is skipped when no checkpoint slot remains. The newest valid record wins at startup, while new records are appended after the last non-blank slot, including a torn slot. A torn write is therefore never reused.

The commit record stores the image MAC. At boot, a `VALID` record is accepted only after the image size, CRC32 and MAC are recomputed. v1 metadata is ignored because its magic and format do not match `UBL2` version 2.

## Security log

The security page stores 64 append-only `SEC1` records containing a boot counter, minimum accepted version and CRC. Startup takes the maximum valid counter and floor. When all slots are consumed, the page is erased and the latest values are rewritten. A power loss during this compaction can lose the most recent persisted counter and floor; the design documents this limitation explicitly.

The floor is monotonic in normal operation: `Security_RaiseFloor()` rejects lower values, and `BEGIN_UPDATE` rejects versions at or below the floor. `ERASE_APP`, interrupted updates and metadata checkpoints never erase or write the security page.

Nonce uniqueness is based on the device UID, the persisted boot counter and the per-boot request counter. If power is lost during security-page compaction, the most recent counter record can be lost; the implementation therefore documents that event as an exception to the normal uniqueness guarantee.

## Handoff and key cleanup

The bootloader clears SysTick, USART state, NVIC enable and pending registers, moves `SCB->VTOR` to the application vector table and calls `Auth_Wipe()` before entering the application. The default configuration rejects unsigned applications. Enabling `BL_ALLOW_UNSIGNED_APP` is an explicit development-only choice.

## Limitations

- HMAC verification adds about 1 second to boot on the current implementation.
- A torn commit in the reserved final metadata slot leaves the update active. If the security floor was already raised, retrying requires version+1.
- The symmetric key is only protected from readout after RDP Level 1 is enabled. Returning RDP to Level 0 performs a destructive mass erase.
- The current design has one application slot and does not provide atomic A/B image rollback.
