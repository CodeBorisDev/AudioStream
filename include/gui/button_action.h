#pragma once

// ─────────────────────────────────────────────────────────────────────────────
//  gui/button_action.h  —  Public Button Action Registry
//
//  Decouples button *identity* from button *behaviour*.
//  Instead of wiring OnStartClicked() directly in WndProc, you register a
//  named handler once and the registry dispatches it when the button fires.
//
//  Usage (registering):
//      ButtonActionRegistry& reg = ButtonActionRegistry::Get();
//      reg.Register(ButtonId::Start,    [this]{ StartStreaming(); });
//      reg.Register(ButtonId::Stop,     [this]{ StopStreaming();  });
//      reg.Register(ButtonId::Settings, []{ OpenSettingsDialog(); });
//
//  Usage (firing — called by MainWindow internally):
//      ButtonActionRegistry::Get().Dispatch(ButtonId::Start);
//
//  Usage (querying — e.g. to conditionally enable a button):
//      bool hasHandler = ButtonActionRegistry::Get().HasHandler(ButtonId::Start);
// ─────────────────────────────────────────────────────────────────────────────

#include <functional>
#include <unordered_map>
#include <string>
#include <string_view>
#include <stdexcept>

namespace audiostream::gui {

// ─────────────────────────────────────────────────────────────────────────────
// ButtonId — canonical identifier for every interactive button in the UI.
// Add new IDs here as the UI grows; no other file needs changing.
// ─────────────────────────────────────────────────────────────────────────────
enum class ButtonId : int {
    // ── Titlebar system buttons ───────────────────────────────────────────────
    Close    = 0,
    Minimize = 1,

    // ── Main control buttons ──────────────────────────────────────────────────
    Start    = 10,
    Stop     = 11,
    Settings = 12,
    StartCapture = 13,
    StopCapture  = 14,
    Refresh      = 15,

    // ── Reserved for future panels ────────────────────────────────────────────
    AudioDevices = 20,
    NetworkConfig= 21,
    About        = 22,
};

// Human-readable name for a ButtonId (useful for logging / debugging)
constexpr std::string_view ButtonIdName(ButtonId id) noexcept {
    switch (id) {
        case ButtonId::Close:        return "Close";
        case ButtonId::Minimize:     return "Minimize";
        case ButtonId::Start:        return "Start";
        case ButtonId::Stop:         return "Stop";
        case ButtonId::Settings:     return "Settings";
        case ButtonId::StartCapture: return "StartCapture";
        case ButtonId::StopCapture:  return "StopCapture";
        case ButtonId::Refresh:      return "Refresh";
        case ButtonId::AudioDevices: return "AudioDevices";
        case ButtonId::NetworkConfig:return "NetworkConfig";
        case ButtonId::About:        return "About";
        default:                     return "Unknown";
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// ActionHandler — any callable with signature void()
// ─────────────────────────────────────────────────────────────────────────────
using ActionHandler = std::function<void()>;

// ─────────────────────────────────────────────────────────────────────────────
// ButtonActionRegistry
//
// Singleton registry that maps ButtonId → ActionHandler.
// Thread-safety: designed for single-threaded GUI use only.
// ─────────────────────────────────────────────────────────────────────────────
class ButtonActionRegistry {
public:
    // ── Singleton access ──────────────────────────────────────────────────────
    static ButtonActionRegistry& Get() {
        static ButtonActionRegistry instance;
        return instance;
    }

    ButtonActionRegistry(const ButtonActionRegistry&)            = delete;
    ButtonActionRegistry& operator=(const ButtonActionRegistry&) = delete;

    // ── Register a handler for a button ───────────────────────────────────────
    //
    // Calling Register() twice for the same ButtonId overwrites the previous
    // handler (last-writer-wins).  Pass nullptr to unregister.
    //
    void Register(ButtonId id, ActionHandler handler) {
        if (handler) {
            handlers_[id] = std::move(handler);
        } else {
            handlers_.erase(id);
        }
    }

    // ── Unregister a handler ──────────────────────────────────────────────────
    void Unregister(ButtonId id) {
        handlers_.erase(id);
    }

    // ── Check whether a handler is registered ─────────────────────────────────
    bool HasHandler(ButtonId id) const {
        return handlers_.count(id) > 0;
    }

    // ── Dispatch — call the handler for `id` if one is registered ─────────────
    //
    // Returns true  if a handler was found and called.
    // Returns false if no handler was registered (silent no-op).
    //
    bool Dispatch(ButtonId id) const {
        auto it = handlers_.find(id);
        if (it != handlers_.end()) {
            it->second();
            return true;
        }
        return false;
    }

    // ── Clear all registered handlers ─────────────────────────────────────────
    void Clear() {
        handlers_.clear();
    }

private:
    ButtonActionRegistry() = default;

    struct ButtonIdHash {
        std::size_t operator()(ButtonId id) const noexcept {
            return std::hash<int>{}(static_cast<int>(id));
        }
    };

    std::unordered_map<ButtonId, ActionHandler, ButtonIdHash> handlers_;
};

} // namespace audiostream::gui
