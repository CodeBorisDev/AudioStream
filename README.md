# AudioStream Server

[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://isocpp.org/)
[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011-0078D6.svg)](https://microsoft.com/windows)
[![Audio Backend](https://img.shields.io/badge/Backend-WASAPI%20Loopback-00A4EF.svg)](https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi)
[![Codec](https://img.shields.io/badge/Codec-Opus%201.4%2B-orange.svg)](https://opus-codec.org/)
[![GUI Framework](https://img.shields.io/badge/GUI-Direct2D%20%2F%20DirectWrite-0078D7.svg)](https://learn.microsoft.com/en-us/windows/win32/direct2d/direct2d-portal)
[![License](https://img.shields.io/badge/License-GPL--3.0-green.svg)](LICENSE)

AudioStream Server is a high-performance, low-latency Windows desktop application engineered to capture system audio using WASAPI Loopback, compress it in real time via the Opus codec, and transmit binary UDP audio streams to client receiver devices (such as Android smartphones, tablets, or network players) over a Local Area Network (LAN).

The application is written in C++20 and features a hardware-accelerated Direct2D / DirectWrite graphical interface with real-time diagnostic telemetry, session stats, and customizable themes.

---

## Overview & Architecture

AudioStream Server captures playing system audio from your default playback device without requiring third-party virtual audio cables or kernel drivers.

```
┌───────────────────────────────┐
│     Windows Audio Output      │  System Audio (Games, Spotify, Media, Apps)
└───────────────┬───────────────┘
                │
                ▼  WASAPI Loopback Capture (Shared Mode PCM)
┌───────────────────────────────┐
│     Audio Processing Engine   │  Lock-free Ring Buffer & Processing Pipeline
└───────────────┬───────────────┘
                │
                ▼  Opus Encoder Worker
┌───────────────────────────────┐
│     Opus Compression DSP      │  PCM -> Low-Latency Opus Packets
└───────────────┬───────────────┘
                │
                ▼  UDP Transport Layer
┌───────────────────────────────┐
│       UDP Network Server      │  Streams binary UDP audio packets over LAN
└───────────────┬───────────────┘
                │
                ▼  Wi-Fi / Ethernet Network
┌───────────────────────────────┐
│   Android / Receiver Client   │  Real-time client playback
└───────────────────────────────┘
```

### How It Works

1. **WASAPI Loopback Capture**: Captures uncompressed floating-point PCM audio directly from the active Windows render endpoint.
2. **Buffer Pipeline**: Pushes PCM frames into a lock-free ring buffer, maintaining sub-millisecond audio queue stability without thread blocking.
3. **Opus Encoding**: Compresses PCM audio into compact Opus frames with configurable bitrates (32–512 kbps) and microsecond-level encode latency.
4. **UDP Transport**: Formats encoded frames with sequence headers and timestamps, transmitting non-blocking UDP datagrams to connected network receivers.
5. **Direct2D Desktop Interface**: Provides single-click operation (`Start Server`) to launch capture, pipeline, encoding, and UDP transport concurrently.

---

## Key Features

- **Low Latency Pipeline**: Processing pipeline designed for minimal end-to-end latency.
- **Native WASAPI Capture**: Hooks system output directly; compatible with all applications out of the box.
- **Configurable Opus Codec**: Supports variable and constant bitrates from 32 kbps to 512 kbps at 48 kHz.
- **Direct2D Interface**: Hardware-accelerated desktop window with dark and light themes, clean typography, and fixed window bounds.
- **Live Pipeline Telemetry**: Optional developer debug statistics card displaying:
  - Captured frames and silent frame counters
  - Frame drop statistics
  - Processing and encoding latency ($\mu\text{s}$)
  - Encoder queue size and total generated packets
  - Ring buffer capacity and utilization
  - Live CPU percentage and memory footprint
- **Configuration Management**: Persistent JSON settings for network ports, bitrates, audio devices, autostart policies, and logging levels.
- **Streaming Session Timer**: Live uptime counter tracking current streaming session duration.

---

## Installation & Setup

### 1. Windows Installer (`AudioStreamServer-Setup.exe`)

For standard installation on Windows 10/11:

1. Download `AudioStreamServer-Setup.exe` from the GitHub <a href="https://github.com/CodeBorisDev/AudioStream/releases">Release</a><br> page.
2. Run the setup wizard and follow the prompts to choose your destination directory.
3. Optionally select **Create Desktop Shortcut** or **Launch on Windows Startup**.
4. Click **Install** to complete setup, then open AudioStream Server from your Start Menu or Desktop.

### 2. Standalone Package (Portable)

To run AudioStream Server without installation or registry modification:

1. Download `AudioStreamServer-Portable.zip` from the GitHub <a href="https://github.com/CodeBorisDev/AudioStream/releases">Release</a><br> page..
2. Extract the contents to your preferred folder.
3. Launch `AudioStreamServer.exe` directly.

### 3. Building from Source

#### Requirements
- Windows 10 or 11 (64-bit)
- C++20 compliant compiler (MinGW-w64 GCC 11+ or Visual Studio 2022)
- CMake 3.20+

#### Compilation
```bash
git clone https://github.com/YourUsername/AudioStreamServer.git
cd AudioStreamServer

cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j 8
```

The executable will be located in `build/bin/AudioStreamServer.exe`.

---

## Quick Start Guide

1. Open `AudioStreamServer.exe`.
2. Click **Start** to initiate audio capture and the UDP server (status indicator will switch to `Running`).
3. Note your IP address and port displayed on the **System Status** card (e.g., `192.168.1.101:5000`).
4. Enter the IP address and port into your receiver application on your client device.
5. Access **Settings** to adjust audio input device, bitrate, theme, or enable **Audio & Pipeline Debug Info**.

---

## Project Structure

```
AudioStream Server/
├── include/                  # Public interfaces and API headers
│   ├── app/                  # Application state control
│   ├── audio/                # WASAPI capture, device manager, ring buffer
│   ├── codec/                # Opus encoder wrapper
│   ├── config/               # Configuration manager and data structures
│   ├── core/                 # Engine interface and diagnostics
│   ├── gui/                  # Direct2D window, renderer, and dialogs
│   ├── logger/               # Thread-safe logging subsystem
│   └── network/              # UDP sockets and streaming management
├── src/                      # Source implementations (.cpp)
│   ├── app/                  # Application entry point (main.cpp)
│   ├── audio/                # WASAPI loopback implementation
│   ├── config/               # JSON config persistence
│   ├── core/                 # Core engine implementation
│   ├── gui/                  # Direct2D window and Win32 message handling
│   └── network/              # UDP transport and packetization
├── docs/                     # Documentation resources
├── CMakeLists.txt            # Root build configuration
└── README.md                 # Primary documentation
```

---

## Mobile Client App (Required)

AudioStream Server requires the companion **AudioStream Mobile Client App** installed on your Android phone, tablet, or receiver device to connect to the server and play real-time audio streams over Wi-Fi / LAN.

Make sure to install and set up the mobile client app on your target receiver device:

👉 <a href="https://github.com/CodeBorisDev/AudioStream-Android/tree/main" target="_blank">Download AudioStream Mobile Client App From Github</a>

---

## License

This project is licensed under the **GPL-3.0 License**. See `LICENSE` for details.
