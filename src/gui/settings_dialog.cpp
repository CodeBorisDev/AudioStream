#include "gui/settings_dialog.h"
#include "config/config_manager.h"
#include "core/core_engine.h"
#include "core/interfaces/iaudio_engine.h"
#include "logger/logger.h"
#include "utils/helpers.h"
#include <commctrl.h>
#include <uxtheme.h>

#ifdef SetPort
#undef SetPort
#endif

namespace audiostream::gui {

bool SettingsDialog::Show(HWND parentHwnd,
                          std::shared_ptr<config::ConfigManager> configManager,
                          std::shared_ptr<core::CoreEngine>      coreEngine,
                          std::shared_ptr<logger::Logger>        logger) {
    SettingsDialog dlg(parentHwnd, configManager, coreEngine, logger);
    return dlg.CreateAndShow();
}

SettingsDialog::SettingsDialog(HWND parentHwnd,
                               std::shared_ptr<config::ConfigManager> configManager,
                               std::shared_ptr<core::CoreEngine>      coreEngine,
                               std::shared_ptr<logger::Logger>        logger)
    : parent_hwnd_(parentHwnd),
      config_manager_(std::move(configManager)),
      core_engine_(std::move(coreEngine)),
      logger_(std::move(logger)) {}

SettingsDialog::~SettingsDialog() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

bool SettingsDialog::CreateAndShow() {
    HINSTANCE hInst = GetModuleHandle(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc   = SettingsDialog::WndProcStatic;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(24, 24, 24)); // Dark background
    wc.lpszClassName = L"AudioStreamSettingsDialogClass";

    RegisterClassExW(&wc);

    int dlgW = 460;
    int dlgH = 500;

    RECT parentRect;
    GetWindowRect(parent_hwnd_ ? parent_hwnd_ : GetDesktopWindow(), &parentRect);
    int posX = parentRect.left + (parentRect.right - parentRect.left - dlgW) / 2;
    int posY = parentRect.top  + (parentRect.bottom - parentRect.top - dlgH) / 2;

    hwnd_ = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOPMOST,
        wc.lpszClassName,
        L"AudioStream Settings",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE | WS_CLIPCHILDREN,
        posX, posY, dlgW, dlgH,
        parent_hwnd_, nullptr, hInst, this);

    if (!hwnd_) return false;

    if (parent_hwnd_) EnableWindow(parent_hwnd_, FALSE);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (!IsWindow(hwnd_)) break;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (parent_hwnd_) {
        EnableWindow(parent_hwnd_, TRUE);
        SetForegroundWindow(parent_hwnd_);
    }

    return saved_;
}

LRESULT CALLBACK SettingsDialog::WndProcStatic(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    SettingsDialog* pThis = nullptr;
    if (uMsg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        pThis = reinterpret_cast<SettingsDialog*>(cs->lpCreateParams);
        if (pThis) {
            pThis->hwnd_ = hwnd;
        }
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
    } else {
        pThis = reinterpret_cast<SettingsDialog*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (pThis) {
        return pThis->WndProc(hwnd, uMsg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

LRESULT SettingsDialog::WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE:
            CreateControls();
            PopulateValues();
            return 0;

        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, RGB(220, 220, 220));
            SetBkMode(hdc, TRANSPARENT);
            static HBRUSH hBrush = CreateSolidBrush(RGB(24, 24, 24));
            return reinterpret_cast<INT_PTR>(hBrush);
        }

        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, RGB(240, 240, 240));
            SetBkColor(hdc, RGB(36, 36, 36));
            static HBRUSH hEditBrush = CreateSolidBrush(RGB(36, 36, 36));
            return reinterpret_cast<INT_PTR>(hEditBrush);
        }

        case WM_CTLCOLORBTN: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            SetTextColor(hdc, RGB(220, 220, 220));
            SetBkColor(hdc, RGB(24, 24, 24));
            static HBRUSH hBtnBrush = CreateSolidBrush(RGB(24, 24, 24));
            return reinterpret_cast<INT_PTR>(hBtnBrush);
        }

        case WM_COMMAND: {
            int wmId = LOWORD(wParam);
            if (wmId == 1001) { // Save button
                SaveValues();
                saved_ = true;
                DestroyWindow(hwnd);
                return 0;
            } else if (wmId == 1002 || wmId == IDCANCEL) { // Cancel button
                saved_ = false;
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }

        case WM_CLOSE:
            saved_ = false;
            DestroyWindow(hwnd);
            return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

void SettingsDialog::CreateControls() {
    HINSTANCE hInst = GetModuleHandle(nullptr);
    HFONT hFont = CreateFontW(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    int xLbl = 20, xCtrl = 160, y = 20, wLbl = 130, wCtrl = 250, h = 24, dy = 38;

    auto addLabel = [&](const wchar_t* text) {
        HWND hLbl = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE, xLbl, y + 2, wLbl, h, hwnd_, nullptr, hInst, nullptr);
        SendMessageW(hLbl, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    };

    // 1. Server Name
    addLabel(L"Server Name:");
    edit_server_name_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, xCtrl, y, wCtrl, h, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(edit_server_name_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    y += dy;

    // 2. Network Port
    addLabel(L"Network Port:");
    edit_port_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_NUMBER, xCtrl, y, wCtrl, h, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(edit_port_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    y += dy;

    // 3. Opus Bitrate
    addLabel(L"Opus Bitrate:");
    combo_bitrate_ = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, xCtrl, y, wCtrl, 150, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(combo_bitrate_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    SendMessageW(combo_bitrate_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"64 kbps"));
    SendMessageW(combo_bitrate_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"96 kbps"));
    SendMessageW(combo_bitrate_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"128 kbps"));
    SendMessageW(combo_bitrate_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"192 kbps"));
    SendMessageW(combo_bitrate_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"256 kbps"));
    SendMessageW(combo_bitrate_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"320 kbps"));
    y += dy;

    // 4. Audio Device
    addLabel(L"Audio Device:");
    combo_device_ = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, xCtrl, y, wCtrl, 180, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(combo_device_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    SendMessageW(combo_device_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Default Playback Device"));
    y += dy;

    // 5. Buffer Size
    addLabel(L"Buffer Size:");
    combo_buffer_size_ = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, xCtrl, y, wCtrl, 150, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(combo_buffer_size_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    SendMessageW(combo_buffer_size_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"10 ms"));
    SendMessageW(combo_buffer_size_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"20 ms"));
    SendMessageW(combo_buffer_size_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"40 ms"));
    SendMessageW(combo_buffer_size_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"60 ms"));
    y += dy;

    // 6. Max Clients
    addLabel(L"Max Clients:");
    edit_max_clients_ = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_NUMBER, xCtrl, y, wCtrl, h, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(edit_max_clients_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    y += dy;

    // 7. Theme
    addLabel(L"Theme:");
    combo_theme_ = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, xCtrl, y, wCtrl, 120, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(combo_theme_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    SendMessageW(combo_theme_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Dark"));
    SendMessageW(combo_theme_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Light"));
    y += dy;

    // 8. Log Level
    addLabel(L"Log Level:");
    combo_log_level_ = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, xCtrl, y, wCtrl, 120, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(combo_log_level_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    SendMessageW(combo_log_level_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"DEBUG"));
    SendMessageW(combo_log_level_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"INFO"));
    SendMessageW(combo_log_level_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"WARNING"));
    SendMessageW(combo_log_level_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"ERROR"));
    y += dy;

    // 9. Startup with Windows Checkbox
    chk_autostart_ = CreateWindowW(L"BUTTON", L"Launch on Windows Startup", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, xCtrl, y, wCtrl, h, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(chk_autostart_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    y += 28;

    // 10. Audio Debug Statistics Checkbox
    chk_audio_debug_ = CreateWindowW(L"BUTTON", L"Enable Audio & Pipeline Debug Info", WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, xCtrl, y, wCtrl + 40, h, hwnd_, nullptr, hInst, nullptr);
    SendMessageW(chk_audio_debug_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);
    y += dy + 6;

    // Save & Cancel Buttons
    btn_save_ = CreateWindowW(L"BUTTON", L"Save & Apply", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 130, y, 110, 32, hwnd_, reinterpret_cast<HMENU>(1001), hInst, nullptr);
    SendMessageW(btn_save_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);

    btn_cancel_ = CreateWindowW(L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE, 250, y, 100, 32, hwnd_, reinterpret_cast<HMENU>(1002), hInst, nullptr);
    SendMessageW(btn_cancel_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);

    // Apply Dark Explorer Theme styling to controls
    SetWindowTheme(edit_server_name_, L"DarkMode_Explorer", nullptr);
    SetWindowTheme(edit_port_, L"DarkMode_Explorer", nullptr);
    SetWindowTheme(edit_max_clients_, L"DarkMode_Explorer", nullptr);
}

void SettingsDialog::PopulateValues() {
    if (!config_manager_) return;

    const auto& cfg = config_manager_->GetConfig();

    SetWindowTextW(edit_server_name_, utils::ToWideString(cfg.server_name).c_str());
    SetWindowTextW(edit_port_, std::to_wstring(cfg.network.port).c_str());
    SetWindowTextW(edit_max_clients_, std::to_wstring(cfg.network.max_clients).c_str());

    // Populate WASAPI audio devices
    if (core_engine_ && core_engine_->GetAudioEngine() && combo_device_) {
        auto devices = core_engine_->GetAudioEngine()->EnumerateDevices();
        for (const auto& dev : devices) {
            SendMessageW(combo_device_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(dev.name.c_str()));
        }
    }

    SendMessageW(combo_bitrate_, CB_SETCURSEL, 3, 0); // Default 192 kbps
    SendMessageW(combo_device_, CB_SETCURSEL, 0, 0);
    SendMessageW(combo_buffer_size_, CB_SETCURSEL, 1, 0); // Default 20 ms

    // Set theme combo to match the saved config value
    {
        LRESULT themeIdx = (cfg.theme == "Light") ? 1 : 0;
        SendMessageW(combo_theme_, CB_SETCURSEL, themeIdx, 0);
    }

    // Set log level combo to match the saved config value
    {
        LRESULT logIdx = 1; // INFO default
        if      (cfg.log_level == "DEBUG")   logIdx = 0;
        else if (cfg.log_level == "INFO")    logIdx = 1;
        else if (cfg.log_level == "WARNING") logIdx = 2;
        else if (cfg.log_level == "ERROR")   logIdx = 3;
        SendMessageW(combo_log_level_, CB_SETCURSEL, logIdx, 0);
    }

    SendMessageW(chk_autostart_, BM_SETCHECK, cfg.startup_with_windows ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_audio_debug_, BM_SETCHECK, cfg.audio_debug ? BST_CHECKED : BST_UNCHECKED, 0);
}

void SettingsDialog::SaveValues() {
    if (!config_manager_) return;

    wchar_t buf[256];

    GetWindowTextW(edit_server_name_, buf, 256);
    config_manager_->SetServerName(utils::ToNarrowString(buf));

    GetWindowTextW(edit_port_, buf, 256);
    int port = _wtoi(buf);
    if (port > 0) {
        config_manager_->SetPort(port);
        config_manager_->GetMutableConfig().network.port = port;
    }

    GetWindowTextW(edit_max_clients_, buf, 256);
    int maxClients = _wtoi(buf);
    if (maxClients > 0) {
        config_manager_->GetMutableConfig().network.max_clients = maxClients;
    }

    LRESULT bitSel = SendMessageW(combo_bitrate_, CB_GETCURSEL, 0, 0);
    int bitrates[] = {64000, 96000, 128000, 192000, 256000, 320000};
    if (bitSel >= 0 && bitSel < 6) {
        config_manager_->GetMutableConfig().encoder.bitrate = bitrates[bitSel];
    }

    // Theme
    LRESULT themeSel = SendMessageW(combo_theme_, CB_GETCURSEL, 0, 0);
    config_manager_->SetTheme(themeSel == 1 ? "Light" : "Dark");

    // Log Level
    LRESULT logSel = SendMessageW(combo_log_level_, CB_GETCURSEL, 0, 0);
    const char* logLevels[] = {"DEBUG", "INFO", "WARNING", "ERROR"};
    if (logSel >= 0 && logSel < 4) {
        config_manager_->SetLogLevel(logLevels[logSel]);
    }

    LRESULT autostartCheck  = SendMessageW(chk_autostart_, BM_GETCHECK, 0, 0);
    LRESULT audioDebugCheck = SendMessageW(chk_audio_debug_, BM_GETCHECK, 0, 0);

    config_manager_->SetStartupWithWindows(autostartCheck == BST_CHECKED);
    config_manager_->GetMutableConfig().audio_debug = (audioDebugCheck == BST_CHECKED);

    // Save to config.json
    config_manager_->Save();

    if (logger_) {
        logger_->Info("[SettingsDialog] Settings saved successfully to config.json.");
    }
}

} // namespace audiostream::gui
