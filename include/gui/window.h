#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <chrono>
#include <windows.h>
#include <d3d11.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include "gui/ui_renderer.h"
#include "gui/button_action.h"

namespace audiostream::logger { class Logger; }
namespace audiostream::config { class ConfigManager; }
namespace audiostream::core   { class CoreEngine; }

namespace audiostream::gui {

enum class ButtonState { Normal, Hover, Pressed };

struct CustomButton {
    D2D1_RECT_F  rect    = {};
    std::wstring label;
    ButtonState  state   = ButtonState::Normal;
    bool         enabled = true;
    bool         accent  = false; // draws filled accent background when true
    bool         danger  = false; // draws red fill on hover (close button)
};

class MainWindow {
public:
    MainWindow(std::shared_ptr<logger::Logger>        logger,
               std::shared_ptr<config::ConfigManager> config,
               std::shared_ptr<core::CoreEngine>      coreEngine = nullptr);
    ~MainWindow();

    MainWindow(const MainWindow&)            = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    bool Create(std::wstring_view title, int width = 780, int height = 560);
    void Show(int nCmdShow);
    bool ProcessMessages();
    void AppendLog(std::string_view message);

private:
    // ── Win32 plumbing ───────────────────────────────────────────────────────
    static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT uMsg,
                                          WPARAM wParam, LPARAM lParam);
    LRESULT WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

    // ── DirectX pipeline ─────────────────────────────────────────────────────
    bool InitDirectX();
    void CleanupDirectX();
    bool CreateDeviceResources();
    void DiscardDeviceResources();
    void Render();
    void SyncTheme();
    void ResizeSwapChain(int width, int height);

    // ── Layout / controls ────────────────────────────────────────────────────
    void SetupLayout();
    void SyncButtonStates();
    void CreateLogTextBox();
    void FlushLoggerToConsole();

    // ── System tray ──────────────────────────────────────────────────────────
    void AddTrayIcon();
    void RemoveTrayIcon();
    void HideToTray();
    void RestoreFromTray();
    void ShowTrayContextMenu();

    // ── Render helpers ───────────────────────────────────────────────────────
    void DrawTitlebar(float width);
    void DrawStatusCard(const D2D1_RECT_F& r);
    void DrawAudioCard(const D2D1_RECT_F& r);
    void DrawLogSection(float W, float H);
    void DrawFooter(float width, float height);
    void DrawButton(const CustomButton& btn);

    // ── Mouse events ─────────────────────────────────────────────────────────
    void OnMouseMove(int x, int y);
    void OnLButtonDown(int x, int y);
    void OnLButtonUp(int x, int y);
    void OnMouseLeave();

    // ── Button actions ───────────────────────────────────────────────────────
    void OnStartClicked();
    void OnStopClicked();
    void OnSettingsClicked();
    void OnStartCaptureClicked();
    void OnStopCaptureClicked();
    void RegisterActions();           // wires all handlers into ButtonActionRegistry

    // ── Dependencies ─────────────────────────────────────────────────────────
    std::shared_ptr<logger::Logger>        logger_;
    std::shared_ptr<config::ConfigManager> config_;
    std::shared_ptr<core::CoreEngine>      core_engine_;

    // ── Win32 handles ────────────────────────────────────────────────────────
    HWND     hwnd_               = nullptr;
    HWND     hwnd_log_box_       = nullptr;
    HICON    tray_icon_          = nullptr;
    bool     tray_icon_added_    = false;
    UINT     wm_taskbar_created_ = 0;
    COLORREF log_bg_ref_         = RGB(20, 20, 20); // #141414 dark terminal window background
    HBRUSH   log_brush_          = nullptr;

    // ── Direct2D / DXGI ──────────────────────────────────────────────────────
    Microsoft::WRL::ComPtr<ID3D11Device>        d3d_device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_context_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1>     swap_chain_;
    Microsoft::WRL::ComPtr<ID2D1Factory1>       d2d_factory_;
    Microsoft::WRL::ComPtr<ID2D1Device>         d2d_device_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext>  d2d_context_;
    Microsoft::WRL::ComPtr<IDWriteFactory>      dwrite_factory_;

    // ── Device-dependent resources ───────────────────────────────────────────
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> scratch_brush_;

    // ── DirectWrite fonts ────────────────────────────────────────────────────
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tf_title_;    // 16pt Bold
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tf_header_;   // 13pt SemiBold
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tf_body_;     // 12pt Regular
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tf_label_;    // 11pt Regular
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tf_btn_;      // 12pt Medium

    // ── UIRenderer (constructed after D2D/DWrite are alive) ──────────────────
    std::unique_ptr<UIRenderer> ui_;

    // ── Buttons ──────────────────────────────────────────────────────────────
    CustomButton btn_start_;
    CustomButton btn_stop_;
    CustomButton btn_settings_;
    CustomButton btn_refresh_;
    CustomButton btn_start_cap_;
    CustomButton btn_stop_cap_;
    CustomButton btn_close_;
    CustomButton btn_minimize_;

    // ── Titlebar drag rect ───────────────────────────────────────────────────
    D2D1_RECT_F rect_titlebar_ = {};

    // ── State ────────────────────────────────────────────────────────────────
    bool is_running_       = false;
    bool is_mouse_tracking_= false;
    std::chrono::steady_clock::time_point session_start_time_{};
    std::string last_usb_ui_status_;
};

} // namespace audiostream::gui
