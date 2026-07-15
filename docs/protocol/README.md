# Network & Streaming Protocol

This document defines the wire protocol for UDP streaming between AudioStream Server and the Android client.

## UDP Packet Format

Every streaming packet consists of a binary header followed by the encrypted payload.

### Packet Header Layout (16 Bytes)

| Offset (Bytes) | Field Name | Type | Description |
| :--- | :--- | :--- | :--- |
| `0 - 1` | `Magic Number` | `uint16_t` | Identification protocol bytes (e.g., `0x41, 0x53` for 'AS') |
| `2` | `Version` | `uint8_t` | Protocol version (currently `0x01`) |
| `3` | `Packet Type` | `uint8_t` | `0x01` = Handshake, `0x02` = Audio Data, `0x03` = Keep-Alive |
| `4 - 7` | `Sequence Number` | `uint32_t` | Monotonically increasing ID to detect packet loss/reordering |
| `8 - 11` | `Timestamp` | `uint32_t` | Sampling timestamp (48kHz sample clock) |
| `12 - 13` | `Payload Length` | `uint16_t` | Size of the following encrypted audio payload |
| `14 - 15` | `Flags` | `uint16_t` | Bitmask (e.g., bit 0: keyframe / encoder reset) |

## Encryption Structure

- The payload is encrypted using a chosen algorithm (e.g., ChaCha20-Poly1305 or AES-GCM).
- A unique nonce/IV is derived dynamically using the packet's `Sequence Number` and `Timestamp` to avoid nonce reuse.
- The `Flags` and header can be authenticated as associated data (AAD).
