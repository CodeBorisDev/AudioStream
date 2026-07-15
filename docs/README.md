# AudioStream Server

A modern C++20 Windows desktop application designed to capture Windows system audio via WASAPI Loopback, encode it using the Opus codec, encrypt packets, and stream them over UDP to Android client devices.

---

## Directory Structure & Module Responsibilities

The project is structured modularly to separate public interfaces from implementation details and maintain clean architectural boundaries.

```
AudioStream Server/
│
├── CMakeLists.txt              # Top-level CMake configuration
├── README.md                   # Project overview & structure definitions
├── LICENSE                     # Project license details (GPL-3.0)
├── .gitignore                  # Git ignore rules for builds/temp files
│
├── include/                    # Public headers (Header-only interfaces & API contracts)
│   ├── app/                    # Application main interface and state machine
│   ├── audio/                  # Audio capture & WASAPI loopback interface
│   ├── codec/                  # Opus encoder and audio compression wrappers
│   ├── network/                # UDP socket, packetization, and stream transport
│   ├── discovery/              # Network device discovery (SSDP/Multicast DNS)
│   ├── security/               # Packet encryption (AES/ChaCha20) and key exchange
│   ├── config/                 # Application configuration settings structure
│   ├── logger/                 # Asynchronous thread-safe logging interface
│   ├── gui/                    # Graphical user interface controller and views
│   ├── utils/                  # Common helpers, custom types, and algorithms
│   └── platform/               # Windows specific abstractions and OS integrations
│
├── src/                        # Implementation files (.cpp & private headers)
│   ├── app/                    # Main entry point (`main.cpp`) and loop management
│   ├── audio/                  # WASAPI loopback capturing implementation details
│   ├── codec/                  # Opus encoding logic and buffer management
│   ├── network/                # UDP transmission, retry-logic, and congestion control
│   ├── discovery/              # Multicast sockets and discovery response beacons
│   ├── security/               # Encryption algorithm implementations
│   ├── config/                 # Config persistence (JSON/INI parser implementations)
│   ├── logger/                 # Log file writers, stdout output streams
│   ├── gui/                    # Win32/Qt/wxWidgets system windowing implementation
│   ├── utils/                  # Utility functions implementations
│   └── platform/               # Windows API interactions (Registry, COM, permissions)
│
├── third_party/                # External dependencies (Opus, OpenSSL/mbedtls, etc.)
│
├── resources/                  # Frontend assets for GUI and execution
│   ├── icons/                  # Application taskbar and window icons
│   ├── images/                 # GUI visual assets
│   ├── fonts/                  # UI custom typography
│   └── styles/                 # Theme styling (QSS/CSS, layout config files)
│
├── config/                     # Configuration files (default.json, settings.ini)
│
├── tests/                      # Unit and integration test suites (GTest/Catch2)
│
├── docs/                       # Comprehensive documentation
│   ├── architecture/           # System design decisions, diagrams, and thread model
│   ├── diagrams/               # Architectural visuals (UML, flowchart, sequence)
│   ├── protocol/               # UDP binary stream protocol specifications
│   └── api/                    # API references for modular integration
│
├── scripts/                    # Automation scripts (packaging, code formatting, CI)
├── tools/                      # Debugging utilities (audio loopback validation)
└── build/                      # Build output and caching (ignored by git)
```

### Module Descriptions

#### 1. `app` (Application Control)
- **Responsibility:** Orchestrates application lifecycle, parses CLI parameters, initializes other modules, handles service state machines, and manages shutdown sequences.

#### 2. `audio` (Audio Capture)
- **Responsibility:** Captures system audio from the active default playback device using WASAPI Loopback. Handles COM initialization, format negotiations (resampling to 48kHz, stereo/mono, 16-bit PCM), and streaming audio buffers asynchronously.

#### 3. `codec` (Audio Compression)
- **Responsibility:** Wraps the Opus codec. Compresses raw PCM input buffers into high-fidelity, low-latency Opus frames, managing packet sizes, bitrates, and encoding parameters.

#### 4. `network` (UDP Transport)
- **Responsibility:** Manages UDP socket communication, custom low-latency reliability protocols, audio packet sequencing, frame buffering, and connection state with the Android clients.

#### 5. `discovery` (Device Discovery)
- **Responsibility:** Responds to UDP multicast/broadcast discovery requests sent by Android client apps, allowing client auto-detection of the streaming server on the local network (LAN).

#### 6. `security` (Encryption & Authentication)
- **Responsibility:** Encrypts outgoing audio frames and controls handshake authentication, ensuring audio streams remain private and secure over Wi-Fi.

#### 7. `config` (Configuration Manager)
- **Responsibility:** Loads, stores, and validates system and user configurations (port bindings, bitrates, audio devices, encryption keys) from local file formats (e.g., JSON/INI).

#### 8. `logger` (Diagnostics Log)
- **Responsibility:** Thread-safe asynchronous logging utility supporting file and console outputs with varying levels (`DEBUG`, `INFO`, `WARN`, `ERROR`).

#### 9. `gui` (User Interface)
- **Responsibility:** Manages the system tray icon, configuration dashboards, status indicators, and user controls. Communicates changes to the back-end via event queues or callbacks.

#### 10. `utils` (Utilities)
- **Responsibility:** Independent, reusable helper functions such as string formatting, network byte-order conversions, ring buffers, and concurrency wrappers.

#### 11. `platform` (OS Abstraction)
- **Responsibility:** Handles Windows-specific functions (e.g., COM lifecycle, Windows Registry manipulation for auto-start, system sleep prevention policies).

---

## Getting Started

### Prerequisites
- Windows 10/11
- Visual Studio 2022 / Build Tools supporting **C++20**
- **CMake** (version 3.20 or newer)
