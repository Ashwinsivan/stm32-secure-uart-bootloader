# Threat model

## Scope

The protected asset is the application image stored in the STM32F103C8T6 internal Flash. The bootloader is reached over USART1 through a CP2102 bridge. The attacker is assumed to control the UART traffic and may interrupt power during an update.

## Security goals

- Reject unauthenticated update commands.
- Reject modified images and packets.
- Prevent an older committed version from being installed through the update protocol.
- Recover from torn metadata writes without reusing a partially programmed slot.
- Avoid entering an incomplete or unauthenticated application at boot.

## Controls

| Threat | Control |
|---|---|
| Bit errors or modified packet | CRC32 over command, length and payload |
| Unauthorized update | HMAC-SHA256 challenge-response with a single-use nonce |
| Replay of a response | Challenge is invalidated after verification |
| Modified complete image | Image HMAC checked at commit and every boot |
| Rollback | Persistent monotonic version floor |
| Power loss during metadata write | CRC-protected append-only records and non-blank-slot rule |
| Accidental bootloader overwrite | Address checks and separate memory regions |
| Interrupt leakage at handoff | NVIC enable/pending clear and authentication-key wipe |

## Non-goals and assumptions

- The UART link is not confidential; the protocol authenticates integrity and authorization, not secrecy.
- The master key is a symmetric development secret. If an attacker can read the bootloader Flash, that key can be recovered.
- RDP Level 1 is required to protect the key from ordinary readout. Changing RDP back to Level 0 causes a mass erase; this destroys the bootloader, application, metadata and security records.
- The design has no redundant application slot. A power cut while programming the application leaves the bootloader available, but the previous application is not preserved.
- The documented HMAC verification time is approximately 1 second on the current target and should be measured again after optimization.

## Recovery limits

Power loss during security-page compaction can reset the persisted counter and floor to the latest record rewritten after the erase. A torn commit in the last metadata slot leaves the update active; if the security floor has already advanced, the next accepted image must use version+1. v1.0 metadata is ignored by the v2.0 parser.

## RDP Level 1 procedure

In STM32CubeProgrammer, connect through the available programming interface, open **Option Bytes**, set **Read Out Protection** to **Level 1**, apply the change and reset. Do not return it to Level 0 unless a complete mass erase is acceptable. The factory UART bootloader is still used for initial programming and recovery before protection is enabled.
