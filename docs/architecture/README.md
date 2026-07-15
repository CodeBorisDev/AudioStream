# System Architecture - AudioStream Server

This document outlines the architecture, threading model, and data pipeline of the AudioStream Server.

## Pipeline Overview

```
 [System Audio]
       │ (WASAPI Loopback Capture Thread)
       ▼
 [Audio Capture (PCM)]
       │ (Ring Buffer / Queue)
       ▼
 [Opus Encoder (Compressed Codec)]
       │ (Queue)
       ▼
 [Encryption (Security Module)]
       │
       ▼
 [UDP Packetizer (Network Sender Thread)]
       │ (UDP Multicast / Unicast)
       ▼
  [Android Client]
```

## Threading Model

To ensure low latency (< 20ms target) and glitch-free audio, the server decouples audio capture from codec compression and network operations:

1. **Audio Capture Thread**: High-priority real-time thread capturing PCM frames from WASAPI. Stores data in a lock-free ring buffer.
2. **Encoding & Security Thread**: Pulls PCM blocks, runs the Opus encoder, encrypts payload packets, and queues them for the network layer.
3. **Network I/O Thread**: Handles UDP packet sending, checks for keep-alives, and manages network congestion/retransmission headers.
4. **GUI/Main Thread**: Runs the window message loop, handles config changes, updates UI metrics, and remains completely independent of the audio pipeline.
