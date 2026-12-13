#pragma once

#include <memory>
#include <string>
#include <vector>
#include <windows.h>

namespace audiostream::logger { class Logger; }
namespace audiostream::config { class ConfigManager; }
namespace audiostream::core   { class CoreEngine; }

namespace audiostream::gui {

class SettingsDialog {
public:
    static bool Show(HWND parentHwnd,
                     std::shared_ptr<config::ConfigManager> configManager,
                     std::shared_ptr<core::CoreEngine>      coreEngine,
                     std::shared_ptr<logger::Logger>        logger);

private:
    SettingsDialog(HWND parentHwnd,
                   std::shared_ptr<config::ConfigManager> configManager,
                   std::shared_ptr<core::CoreEngine>      coreEngine,
                   std::shared_ptr<logger::Logger>        logger);
    ~SettingsDialog();

    bool CreateAndShow();
    static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    LRESULT WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

    void CreateControls();
    void PopulateValues();
    void SaveValues();

    HWND parent_hwnd_{nullptr};
    HWND hwnd_{nullptr};

    std::shared_ptr<config::ConfigManager> config_manager_;
    std::shared_ptr<core::CoreEngine>      core_engine_;
    std::shared_ptr<logger::Logger>        logger_;

    // Form Controls
    HWND edit_server_name_{nullptr};
    HWND combo_transport_mode_{nullptr};
    HWND edit_port_{nullptr};
    HWND edit_usb_port_{nullptr};
    HWND combo_bitrate_{nullptr};
    HWND combo_device_{nullptr};
    HWND combo_buffer_size_{nullptr};
    HWND edit_max_clients_{nullptr};
    HWND chk_autostart_{nullptr};
    HWND chk_minimize_to_tray_{nullptr};
    HWND chk_audio_debug_{nullptr};
    HWND combo_theme_{nullptr};
    HWND combo_log_level_{nullptr};
    HWND btn_save_{nullptr};
    HWND btn_cancel_{nullptr};

    std::vector<std::wstring> device_ids_;
    bool saved_{false};
};

} // namespace audiostream::gui
