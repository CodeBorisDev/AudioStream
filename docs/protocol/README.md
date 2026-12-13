# Network & USB Streaming Protocol

This document defines the wire protocol for UDP (LAN / USB Tethering) and TCP (USB Direct via ADB) streaming between **AudioStream Server** and receiver clients.

## Packet Format (23-Byte Big-Endian Header + Payload)

Every packet consists of a 23-byte Big-Endian binary header followed by `payload_size` bytes of payload.

| Offset (Bytes) | Field Name | Type | Description |
| :--- | :--- | :--- | :--- |
| `0 - 1` | `magic` | `uint16_t` | `0x4153` (`'A'`, `'S'`) |
| `2` | `version` | `uint8_t` | Protocol version (`0x01`) |
| `3` | `flags` | `uint8_t` | Bit 0: silent frame flag (`0x01`) |
| `4` | `type` | `uint8_t` | `1`=DiscoverServer, `2`=ServerInfo, `3`=Hello, `4`=Heartbeat, `5`=Audio, `6`=Disconnect |
| `5 - 8` | `session_id` | `uint32_t` | Client session identifier |
| `9 - 12` | `sequence` | `uint32_t` | Monotonically increasing packet sequence number |
| `13 - 20` | `timestamp` | `uint64_t` | Capture/frame timestamp |
| `21 - 22` | `payload_size` | `uint16_t` | Length in bytes of the payload immediately following the header |

## Transports

1. **UDP (LAN Wi-Fi / Ethernet / USB Tethering RNDIS)**:
   - Default port: `5000` (UDP).
   - Clients send `Hello` (payload = UTF-8 device name), receive `ServerInfo`, send periodic `Heartbeat` (< `heartbeat_timeout_ms`), and receive `Audio` packets containing Opus-compressed audio frames (48 kHz stereo default).
2. **USB Direct (TCP over ADB Reverse)**:
   - Default port: `5000` (TCP, `TCP_NODELAY` enabled).
   - Server detects authorized USB Android devices and executes `adb reverse tcp:<port> tcp:<port>`.
   - Phone client connects via TCP to `127.0.0.1:<port>`, sends `Hello` (same 23-byte header framing), and reads framed `[23-byte header][payload]` packets continuously over the USB cable.
