#pragma once

// ─────────────────────────────────────────────────────────────────────────────
//  AudioStream Server — Master Version & Application Metadata
//
//  THIS IS THE SINGLE SOURCE OF TRUTH for all version, branding, and build
//  information across the entire project.  Every module that needs version
//  data must #include this file — never hard-code version strings elsewhere.
//
//  How to bump a release:
//    1. Increment VERSION_MAJOR / VERSION_MINOR / VERSION_PATCH below.
//    2. Increment BUILD_NUMBER (monotonically, never reset).
//    3. Update RELEASE_DATE to today's date (ISO-8601 YYYY-MM-DD).
//    4. Rebuild — every module picks up the new values automatically.
// ─────────────────────────────────────────────────────────────────────────────

#include <string_view>

namespace audiostream::version {

// ── Numeric version components ────────────────────────────────────────────────
constexpr int MAJOR = 1;      // Breaking / incompatible API changes
constexpr int MINOR = 0;      // New features, backwards-compatible
constexpr int PATCH = 0;      // Bug fixes only

// ── Build metadata ────────────────────────────────────────────────────────────
constexpr int         BUILD_NUMBER  = 1005;
constexpr std::string_view RELEASE_DATE = "2026-07-15";
#ifdef NDEBUG
constexpr std::string_view BUILD_TYPE   = "Release";     // "Debug" | "Release" | "RelWithDebInfo"
#else
constexpr std::string_view BUILD_TYPE   = "Debug";       // "Debug" | "Release" | "RelWithDebInfo"
#endif

// ── Application identity ──────────────────────────────────────────────────────
constexpr std::string_view APP_NAME         = "AudioStream Server";
constexpr std::string_view APP_AUTHOR       = "AudioStream Contributors";
constexpr std::string_view APP_DESCRIPTION  = "Windows WASAPI → Opus → UDP/USB streaming server";
constexpr std::string_view APP_LICENSE      = "GPL-3.0";
constexpr std::string_view APP_REPOSITORY   = "https://github.com/CodeBorisDev/AudioStream/tree/main";

// ── Network / protocol ────────────────────────────────────────────────────────
constexpr std::string_view PROTOCOL_NAME    = "AudioStream/UDP+USB";
constexpr int              PROTOCOL_VERSION = 1;    // wire-format version

// ── Codec ─────────────────────────────────────────────────────────────────────
constexpr std::string_view CODEC_NAME       = "Opus";
constexpr int              CODEC_SAMPLE_RATE= 48000; // Hz
constexpr int              CODEC_CHANNELS   = 2;     // stereo

// ── Security ─────────────────────────────────────────────────────────────────
constexpr std::string_view ENCRYPTION_ALGO  = "None (LAN/USB Direct)";

// ── Helpers — pre-formatted strings (computed at compile time) ────────────────
//
// Use Version::String()  → "1.0.0"
// Use Version::Full()    → "AudioStream Server v1.0.0 (build 1004)"
//
// These are plain functions so they can return std::string — the constexpr
// integer fields are the canonical source; these are just convenience wrappers.

#include <string>

inline std::string String() {
    return std::to_string(MAJOR) + "." +
           std::to_string(MINOR) + "." +
           std::to_string(PATCH);
}

inline std::string Full() {
    return std::string(APP_NAME) + " v" + String() +
           " (build " + std::to_string(BUILD_NUMBER) + ")";
}

inline std::string ShortTag() {
    return "v" + String();
}

} // namespace audiostream::version
