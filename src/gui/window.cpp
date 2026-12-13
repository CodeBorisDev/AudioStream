#include "gui/window.h"
#include "gui/ui_renderer.h"
#include "gui/button_action.h"
#include "gui/settings_dialog.h"
#include "logger/logger.h"
#include "config/config_manager.h"
#include "core/core_engine.h"
#include "core/interfaces/iaudio_engine.h"
#include "core/state_manager.h"
#include "core/diagnostics_manager.h"
#include "utils/helpers.h"
#include "core/version.h"
#include "core/constants.h"
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <sstream>

namespace {
constexpr UINT WM_APP_DRAIN_LOGS = WM_APP + 1;
constexpr UINT WM_APP_TRAYICON   = WM_APP + 2;
constexpr UINT ID_TRAY_ICON      = 100;
constexpr UINT ID_TRAY_SHOW      = 2001;
constexpr UINT ID_TRAY_START     = 2002;
constexpr UINT ID_TRAY_STOP      = 2003;
constexpr UINT ID_TRAY_EXIT      = 2004;
} // namespace

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00100000L
#endif

namespace audiostream::gui {

// ─────────────────────────────────────────────────────────────────────────────
// Helper: D2D1_RECT_F (float) → RECT (LONG) hit-test
// NEVER reinterpret_cast between these two structs — the float bit-patterns
// are read as integers by PtInRect, producing completely wrong results.
// ─────────────────────────────────────────────────────────────────────────────
static inline bool HitTest(const D2D1_RECT_F& r, POINT pt) noexcept {
    return pt.x >= static_cast<LONG>(r.left)  &&
           pt.x <  static_cast<LONG>(r.right) &&
           pt.y >= static_cast<LONG>(r.top)   &&
           pt.y <  static_cast<LONG>(r.bottom);
}

// ─────────────────────────────────────────────────────────────────────────────
// Construction / destruction
// ─────────────────────────────────────────────────────────────────────────────
MainWindow::MainWindow(std::shared_ptr<logger::Logger>        logger,
                       std::shared_ptr<config::ConfigManager> config,
                       std::shared_ptr<core::CoreEngine>      coreEngine)
    : logger_(std::move(logger)),
      config_(std::move(config)),
      core_engine_(std::move(coreEngine)) {
    log_brush_     = CreateSolidBrush(log_bg_ref_);
    rect_titlebar_ = D2D1::RectF(0.f, 0.f, 780.f, 44.f);
    btn_start_cap_.label = L"\u25B6  Start Cap";
    btn_stop_cap_.label  = L"\u25A0  Stop Cap";
}

MainWindow::~MainWindow() {
    RemoveTrayIcon();
    if (tray_icon_) {
        DestroyIcon(tray_icon_);
        tray_icon_ = nullptr;
    }
    if (logger_) {
        logger_->SetUiNotifyCallback(nullptr);
    }
    CleanupDirectX();
    if (log_brush_) DeleteObject(log_brush_);
}

// ─────────────────────────────────────────────────────────────────────────────
// Window creation
// ─────────────────────────────────────────────────────────────────────────────
bool MainWindow::Create(std::wstring_view title, int width, int height) {
    HINSTANCE hInst = GetModuleHandle(nullptr);

    HICON hIconBig = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    if (!hIconBig) {
        hIconBig = static_cast<HICON>(LoadImageW(hInst, L"IDI_ICON1", IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    }

    HICON hIconSmall = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    if (!hIconSmall) {
        hIconSmall = static_cast<HICON>(LoadImageW(hInst, L"IDI_ICON1", IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    }

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(WNDCLASSEXW);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProcStatic;
    wc.hInstance     = hInst;
    wc.hIcon         = hIconBig;
    wc.hIconSm       = hIconSmall;
    wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"AudioStreamServerWindowClass";

    if (!RegisterClassExW(&wc)) {
        if (logger_) logger_->Error("Failed to register window class.");
        return false;
    }

    int x = (GetSystemMetrics(SM_CXSCREEN) - width)  / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;

    // WS_MAXIMIZEBOX intentionally omitted → disables double-click maximize.
    // WS_EX_APPWINDOW forces Windows to register this as a foreground App
    // in Task Manager (Processes tab) and pin it to the taskbar.
    hwnd_ = CreateWindowExW(
        WS_EX_APPWINDOW,
        wc.lpszClassName, title.data(),
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_SYSMENU | WS_CLIPCHILDREN,
        x, y, width, height,
        nullptr, nullptr, wc.hInstance, this
    );

    if (!hwnd_) {
        if (logger_) logger_->Error("Failed to create window.");
        return false;
    }

    if (hIconBig)   SendMessageW(hwnd_, WM_SETICON, ICON_BIG,   reinterpret_cast<LPARAM>(hIconBig));
    if (hIconSmall) SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hIconSmall));
    tray_icon_          = hIconSmall;
    wm_taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");

    // Force Windows 11 DWM Round Corners
    #ifndef DWMWA_WINDOW_CORNER_PREFERENCE
    #define DWMWA_WINDOW_CORNER_PREFERENCE 33
    #endif
    #ifndef DWMWCP_ROUND
    #define DWMWCP_ROUND 2
    #endif
    DWORD cornerPref = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd_, static_cast<DWMWINDOWATTRIBUTE>(DWMWA_WINDOW_CORNER_PREFERENCE), &cornerPref, sizeof(cornerPref));

    MARGINS margins = {1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    // Force frame update and set exact initial window bounds immediately
    SetWindowPos(hwnd_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

    if (!InitDirectX()) {
        if (logger_) logger_->Error("DirectX Render target initialization failed.");
        return false;
    }

    SetupLayout();
    RegisterActions();   // wire ButtonActionRegistry handlers

    if (logger_) {
        HWND targetHwnd = hwnd_;
        logger_->SetUiNotifyCallback([targetHwnd]() {
            if (targetHwnd) {
                PostMessageW(targetHwnd, WM_APP_DRAIN_LOGS, 0, 0);
            }
        });
        FlushLoggerToConsole();
    }
    return true;
}

void MainWindow::AddTrayIcon() {
    if (!hwnd_ || tray_icon_added_) return;

    NOTIFYICONDATAW nid{};
    nid.cbSize           = sizeof(NOTIFYICONDATAW);
    nid.hWnd             = hwnd_;
    nid.uID              = ID_TRAY_ICON;
    nid.uFlags           = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAYICON;
    nid.hIcon            = tray_icon_ ? tray_icon_ : LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    wcscpy_s(nid.szTip, L"AudioStream Server");

    if (Shell_NotifyIconW(NIM_ADD, &nid)) {
        tray_icon_added_ = true;
    }
}

void MainWindow::RemoveTrayIcon() {
    if (!hwnd_ || !tray_icon_added_) return;

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd   = hwnd_;
    nid.uID    = ID_TRAY_ICON;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    tray_icon_added_ = false;
}

void MainWindow::HideToTray() {
    if (!hwnd_) return;
    AddTrayIcon();
    ShowWindow(hwnd_, SW_HIDE);
    if (logger_) {
        logger_->Info("Minimized to Windows system tray.");
    }
}

void MainWindow::RestoreFromTray() {
    if (!hwnd_) return;
    RemoveTrayIcon();
    ShowWindow(hwnd_, SW_RESTORE);
    SetForegroundWindow(hwnd_);
    Render();
}

void MainWindow::ShowTrayContextMenu() {
    if (!hwnd_) return;
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;

    bool running = core_engine_ ? core_engine_->GetStateManager().IsRunning() : is_running_;
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_SHOW, L"Open AudioStream Server");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING | (running ? MF_GRAYED : MF_ENABLED), ID_TRAY_START, L"Start Streaming");
    AppendMenuW(hMenu, MF_STRING | (running ? MF_ENABLED : MF_GRAYED), ID_TRAY_STOP, L"Stop Streaming");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Exit");
    SetMenuDefaultItem(hMenu, ID_TRAY_SHOW, FALSE);

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd_);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(hMenu);
}

void MainWindow::Show(int nCmdShow) {
    ShowWindow(hwnd_, nCmdShow);
    UpdateWindow(hwnd_);
    Render();
}

bool MainWindow::ProcessMessages() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) return false;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return true;
}

void MainWindow::AppendLog(std::string_view message) {
    if (!hwnd_log_box_ || message.empty()) return;
    std::wstring wmsg = utils::ToWideString(message) + L"\r\n";
    int len = GetWindowTextLengthW(hwnd_log_box_);
    if (len > 60000) {
        // Trim oldest half of buffer to keep Diagnostics Console responsive
        SendMessageW(hwnd_log_box_, EM_SETSEL, 0, len / 2);
        SendMessageW(hwnd_log_box_, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(L""));
        len = GetWindowTextLengthW(hwnd_log_box_);
    }
    SendMessageW(hwnd_log_box_, EM_SETSEL, len, len);
    SendMessageW(hwnd_log_box_, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(wmsg.c_str()));
    SendMessageW(hwnd_log_box_, WM_VSCROLL, SB_BOTTOM, 0);
}

void MainWindow::FlushLoggerToConsole() {
    if (!logger_ || !hwnd_log_box_) return;
    std::vector<std::string> lines;
    logger_->DrainUiLogs(lines);
    if (lines.empty()) return;

    std::string combined;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) combined += "\r\n";
        combined += lines[i];
    }
    AppendLog(combined);
}

// ─────────────────────────────────────────────────────────────────────────────
// DirectX initialisation
// ─────────────────────────────────────────────────────────────────────────────
bool MainWindow::InitDirectX() {
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL fl;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                   flags, nullptr, 0, D3D11_SDK_VERSION,
                                   &d3d_device_, &fl, &d3d_context_);
    if (FAILED(hr)) {
        if (logger_) logger_->Error("D3D11CreateDevice failed. HRESULT: " + std::to_string(hr));
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIDevice>   dxgiDevice;
    Microsoft::WRL::ComPtr<IDXGIAdapter>  dxgiAdapter;
    Microsoft::WRL::ComPtr<IDXGIFactory2> dxgiFactory;

    if (FAILED(d3d_device_.As(&dxgiDevice)))                          return false;
    if (FAILED(dxgiDevice->GetAdapter(&dxgiAdapter)))                 return false;
    if (FAILED(dxgiAdapter->GetParent(IID_PPV_ARGS(&dxgiFactory))))   return false;

    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Format      = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc  = {1, 0};
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = 2;
    sd.Scaling     = DXGI_SCALING_STRETCH;
    sd.SwapEffect  = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.AlphaMode   = DXGI_ALPHA_MODE_IGNORE;

    hr = dxgiFactory->CreateSwapChainForHwnd(d3d_device_.Get(), hwnd_, &sd,
                                             nullptr, nullptr, &swap_chain_);
    if (FAILED(hr)) {
        if (logger_) logger_->Error("CreateSwapChainForHwnd failed. HRESULT: " + std::to_string(hr));
        return false;
    }
    dxgiFactory->MakeWindowAssociation(hwnd_, DXGI_MWA_NO_ALT_ENTER);

    D2D1_FACTORY_OPTIONS opts{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                  __uuidof(ID2D1Factory1), &opts, &d2d_factory_))) return false;
    if (FAILED(d2d_factory_->CreateDevice(dxgiDevice.Get(), &d2d_device_)))        return false;
    if (FAILED(d2d_device_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
                                                 &d2d_context_)))                  return false;

    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                             __uuidof(IDWriteFactory), &dwrite_factory_);
    if (FAILED(hr)) return false;

    dwrite_factory_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD,      DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 16.f, L"en-us", &tf_title_);
    dwrite_factory_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.f, L"en-us", &tf_header_);
    dwrite_factory_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.f, L"en-us", &tf_body_);
    dwrite_factory_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.f, L"en-us", &tf_label_);
    dwrite_factory_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_MEDIUM,    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.f, L"en-us", &tf_btn_);

    if (logger_) logger_->Info("Direct2D + DirectWrite initialized successfully.");
    return true;
}

void MainWindow::CleanupDirectX() {
    ui_.reset();
    DiscardDeviceResources();
    tf_btn_.Reset(); tf_label_.Reset(); tf_body_.Reset();
    tf_header_.Reset(); tf_title_.Reset();
    dwrite_factory_.Reset();
    d2d_context_.Reset();
    d2d_device_.Reset();
    d2d_factory_.Reset();
    swap_chain_.Reset();
    d3d_context_.Reset();
    d3d_device_.Reset();
}

// ─────────────────────────────────────────────────────────────────────────────
// Device-dependent resources
// ─────────────────────────────────────────────────────────────────────────────
bool MainWindow::CreateDeviceResources() {
    if (!d2d_context_) return false;
    if (scratch_brush_) return true;

    Microsoft::WRL::ComPtr<IDXGISurface> backBuffer;
    if (FAILED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(&backBuffer)))) return false;

    D2D1_BITMAP_PROPERTIES1 bprop = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE));

    Microsoft::WRL::ComPtr<ID2D1Bitmap1> targetBitmap;
    if (FAILED(d2d_context_->CreateBitmapFromDxgiSurface(backBuffer.Get(),
                                                          &bprop, &targetBitmap))) return false;

    d2d_context_->SetTarget(targetBitmap.Get());
    d2d_context_->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &scratch_brush_);

    if (!ui_) {
        ui_ = std::make_unique<UIRenderer>(d2d_context_.Get(), dwrite_factory_.Get());
    }
    return true;
}

void MainWindow::DiscardDeviceResources() {
    ui_.reset();
    scratch_brush_.Reset();
    if (d2d_context_) d2d_context_->SetTarget(nullptr);
}

void MainWindow::ResizeSwapChain(int width, int height) {
    if (!swap_chain_) return;
    DiscardDeviceResources();
    swap_chain_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    SetupLayout();
    Render();
}

// ─────────────────────────────────────────────────────────────────────────────
// Layout
// ─────────────────────────────────────────────────────────────────────────────
void MainWindow::SetupLayout() {
    if (!hwnd_) return;

    RECT cr;
    GetClientRect(hwnd_, &cr);
    float W = static_cast<float>(cr.right  - cr.left);
    float H = static_cast<float>(cr.bottom - cr.top);

    constexpr float TB_H = 44.f;
    rect_titlebar_ = D2D1::RectF(0.f, 0.f, W, TB_H);

    // Titlebar system buttons
    btn_close_.rect    = D2D1::RectF(W - 46.f, 0.f, W, TB_H);
    btn_close_.label   = L"✕";
    btn_close_.danger  = true;
    btn_close_.enabled = true;

    btn_minimize_.rect    = D2D1::RectF(W - 92.f, 0.f, W - 46.f, TB_H);
    btn_minimize_.label   = L"–";
    btn_minimize_.enabled = true;

    constexpr float PAD  = 16.f;
    constexpr float GAP  = 14.f;

    bool debugMode = config_ ? config_->GetConfig().audio_debug : false;
    float CARD_H   = debugMode ? 255.f : 225.f;

    float cardTop = TB_H + 12.f;
    float cardBot = cardTop + CARD_H;

    // Divide client area into 2 equal-width cards
    float cardWidth = (W - PAD * 2.f - GAP) / 2.f;

    constexpr float CARD_MARGIN = 14.f;
    constexpr float BTN_GAP     = 8.f;
    constexpr float BH          = 32.f;
    float BY                    = cardBot - CARD_MARGIN - BH;

    // ── Card 1: System Status Buttons ─────────────────────────────────────────
    float cardLeft1 = PAD;
    float BW1 = (cardWidth - CARD_MARGIN * 2.f - BTN_GAP * 2.f) / 3.f;

    bool running = false;
    if (core_engine_) {
        running = core_engine_->GetStateManager().IsRunning();
    } else {
        running = is_running_;
    }

    float btnStartLeft = cardLeft1 + CARD_MARGIN;
    btn_start_.rect    = D2D1::RectF(btnStartLeft, BY, btnStartLeft + BW1, BY + BH);
    btn_start_.label   = L"\u25B6  Start";
    btn_start_.enabled = !running;
    btn_start_.accent  = !running;

    float btnStopLeft  = btnStartLeft + BW1 + BTN_GAP;
    btn_stop_.rect     = D2D1::RectF(btnStopLeft, BY, btnStopLeft + BW1, BY + BH);
    btn_stop_.label    = L"\u25A0  Stop";
    btn_stop_.enabled  = running;

    float btnSettingsLeft = btnStopLeft + BW1 + BTN_GAP;
    btn_settings_.rect    = D2D1::RectF(btnSettingsLeft, BY, btnSettingsLeft + BW1, BY + BH);
    btn_settings_.label   = L"\u2699  Settings";
    btn_settings_.enabled = true;

    // Refresh button at top-right of System Status card header
    btn_refresh_.rect    = D2D1::RectF(cardLeft1 + cardWidth - 96.f, cardTop + 10.f, cardLeft1 + cardWidth - 14.f, cardTop + 32.f);
    btn_refresh_.label   = L"\u21BB Refresh";
    btn_refresh_.enabled = true;

    // Log Card and textbox bounds (below 2 cards)
    float labelY     = cardBot + 12.f;
    float logCardTop = labelY + 24.f;
    float logCardBot = H - 28.f - 12.f;

    if (hwnd_log_box_) {
        constexpr float insetX = 4.f;
        constexpr float insetY = 4.f;
        int boxX = static_cast<int>(PAD + insetX);
        int boxY = static_cast<int>(logCardTop + insetY);
        int boxW = static_cast<int>((W - PAD * 2.f) - insetX * 2.f);
        int boxH = static_cast<int>((logCardBot - logCardTop) - insetY * 2.f);

        if (boxW > 0 && boxH > 0) {
            SetWindowPos(hwnd_log_box_, nullptr,
                         boxX, boxY, boxW, boxH,
                         SWP_NOZORDER);
        }
    }
}

void MainWindow::SyncButtonStates() {
    bool running = false;
    if (core_engine_) {
        running = core_engine_->GetStateManager().IsRunning();
    } else {
        running = is_running_;
    }
    btn_start_.enabled = !running;
    btn_start_.accent  = !running;
    btn_stop_.enabled  = running;
}

void MainWindow::CreateLogTextBox() {
    HINSTANCE hInst = GetModuleHandle(nullptr);
    HFONT hFont = CreateFontW(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Consolas");

    hwnd_log_box_ = CreateWindowExW(
        0, L"EDIT", L"",
        WS_VISIBLE | WS_CHILD | WS_VSCROLL |
        ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
        32, 342, 696, 138, hwnd_, nullptr, hInst, nullptr);
    if (hFont)
        SendMessageW(hwnd_log_box_, WM_SETFONT, reinterpret_cast<WPARAM>(hFont), TRUE);

    // Apply the modern dark mode Explorer theme to replace standard white scrollbars
    SetWindowTheme(hwnd_log_box_, L"DarkMode_Explorer", nullptr);
}

// ─────────────────────────────────────────────────────────────────────────────
// Render
// ─────────────────────────────────────────────────────────────────────────────
void MainWindow::SyncTheme() {
    std::string themeName = config_ ? config_->GetConfig().theme : "Dark";
    bool isDark = (themeName != "Light");
    Theme::SetDarkTheme(isDark);

    if (hwnd_log_box_) {
        COLORREF newBg = isDark ? RGB(20, 20, 20) : RGB(245, 245, 250);
        if (log_bg_ref_ != newBg) {
            log_bg_ref_ = newBg;
            if (isDark) {
                SetWindowTheme(hwnd_log_box_, L"DarkMode_Explorer", nullptr);
            } else {
                SetWindowTheme(hwnd_log_box_, L"Explorer", nullptr);
            }
            if (log_brush_) DeleteObject(log_brush_);
            log_brush_ = CreateSolidBrush(log_bg_ref_);
            InvalidateRect(hwnd_log_box_, nullptr, TRUE);
        }
    }
}

void MainWindow::Render() {
    SyncTheme();
    SyncButtonStates();
    SetupLayout();
    if (!CreateDeviceResources() || !ui_) return;

    RECT cr;
    GetClientRect(hwnd_, &cr);
    float W = static_cast<float>(cr.right  - cr.left);
    float H = static_cast<float>(cr.bottom - cr.top);

    d2d_context_->BeginDraw();
    d2d_context_->Clear(Theme::Bg());

    DrawTitlebar(W);

    constexpr float PAD    = 16.f;
    constexpr float TB_H   = 44.f;
    constexpr float GAP    = 14.f;

    bool debugMode = config_ ? config_->GetConfig().audio_debug : false;
    float CARD_H   = debugMode ? 255.f : 225.f;

    float cardTop = TB_H + 12.f;
    float cardBot = cardTop + CARD_H;
    
    // Split top area into 2 equal-width cards
    float cardWidth = (W - PAD * 2.f - GAP) / 2.f;

    D2D1_RECT_F leftCard  = D2D1::RectF(PAD, cardTop, PAD + cardWidth, cardBot);
    D2D1_RECT_F rightCard = D2D1::RectF(PAD + cardWidth + GAP, cardTop, W - PAD, cardBot);

    DrawStatusCard(leftCard);
    DrawAudioCard(rightCard);

    DrawButton(btn_start_);
    DrawButton(btn_stop_);
    DrawButton(btn_settings_);
    DrawButton(btn_refresh_);

    DrawLogSection(W, H);
    DrawFooter(W, H);

    HRESULT hr = d2d_context_->EndDraw();
    if (hr == static_cast<HRESULT>(D2DERR_RECREATE_TARGET))
        DiscardDeviceResources();

    swap_chain_->Present(1, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// Render sub-sections
// ─────────────────────────────────────────────────────────────────────────────
void MainWindow::DrawTitlebar(float W) {
    constexpr float H = 44.f;
    ui_->FillRoundedRect(D2D1::RectF(0.f, 0.f, W, H), 0.f, Theme::Titlebar());
    ui_->DrawHSeparator(0.f, W, H - 0.5f, Theme::Border());

    // Accent left-edge strip
    ui_->FillRoundedRect(D2D1::RectF(0.f, 10.f, 3.f, 34.f), 1.5f, Theme::ACCENT);

    // App name — sourced from version.h
    std::wstring appName = utils::ToWideString(std::string(audiostream::version::APP_NAME));
    ui_->DrawLabel(appName,
                   D2D1::RectF(18.f, 0.f, W - 110.f, H),
                   tf_title_.Get(), Theme::Text(),
                   DWRITE_TEXT_ALIGNMENT_LEADING,
                   DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    ui_->DrawLabel(std::wstring(L"v") + utils::ToWideString(audiostream::version::String()),
                   D2D1::RectF(175.f, 0.f, 260.f, H),
                   tf_label_.Get(), Theme::TextMuted(),
                   DWRITE_TEXT_ALIGNMENT_LEADING,
                   DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DrawButton(btn_close_);
    DrawButton(btn_minimize_);
}

void MainWindow::DrawStatusCard(const D2D1_RECT_F& r) {
    ui_->DrawCardAccentTop(r, 8.f, Theme::ACCENT);

    float x = r.left + 16.f;
    float y = r.top;

    ui_->DrawLabel(L"System Status",
                   D2D1::RectF(x, y + 14.f, r.right - 102.f, y + 34.f),
                   tf_header_.Get(), Theme::Text());
    ui_->DrawHSeparator(x, r.right - 16.f, y + 38.f);

    std::wstring stateStr      = L"Idle";
    std::wstring modeStr       = L"USB Direct (No Network)";
    std::wstring serverAddrStr = L"127.0.0.1:5000";
    std::wstring usbDevNameStr = L"None";
    std::wstring usbInfoStr    = L"Connect phone via USB + USB Debugging";
    std::wstring clientsStr    = L"0 connected";
    std::wstring bandwidthStr  = L"0.0 kbps (0 pps)";
    std::wstring uptimeStr     = L"00:00:00";
    bool running = false;
    bool usbConnected = false;
    bool usbOnlyMode = true;

    if (core_engine_) {
        const auto& dm = core_engine_->GetDiagnosticsManager();
        auto info = dm.GetDiagnostics();
        
        stateStr = utils::ToWideString(info.app_state);
        running = (info.app_state == "Running");

        if (auto ae = core_engine_->GetAudioEngine()) {
            std::string tMode = ae->GetTransportMode();
            usbOnlyMode = (tMode == "usb");

            if (usbOnlyMode) {
                modeStr = L"USB Direct Only (ADB)";
            } else if (tMode == "udp") {
                modeStr = L"UDP Network Only";
            } else {
                modeStr = L"USB Direct + UDP";
            }

            std::string ip = ae->GetServerIPAddress();
            uint16_t port = ae->GetNetworkPort();
            serverAddrStr = utils::ToWideString(ip + ":" + std::to_string(port));

            usbConnected  = ae->HasAuthorizedUsbDevice();
            usbDevNameStr = utils::ToWideString(ae->GetUsbDeviceDisplayName());
            usbInfoStr    = utils::ToWideString(ae->GetUsbDeviceDetailsText());

            auto netStats = ae->GetNetworkStatistics();
            if (netStats) {
                size_t totalClients = netStats->GetConnectedClients();
                clientsStr = std::to_wstring(totalClients) + (usbOnlyMode ? L" USB client(s)" : L" connected");

                wchar_t bwBuf[64];
                swprintf_s(bwBuf, L"%.1f kbps (%.0f pps)", netStats->GetBitrateKbps(), netStats->GetPacketRatePps());
                bandwidthStr = bwBuf;
            }
        }

        if (running && session_start_time_.time_since_epoch().count() > 0) {
            auto elapsedSecs = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - session_start_time_).count();
            int hours = static_cast<int>(elapsedSecs / 3600);
            int mins  = static_cast<int>((elapsedSecs % 3600) / 60);
            int secs  = static_cast<int>(elapsedSecs % 60);
            wchar_t timeBuf[32];
            swprintf_s(timeBuf, L"%02d:%02d:%02d", hours, mins, secs);
            uptimeStr = timeBuf;
        } else {
            uptimeStr = L"00:00:00";
        }
    } else {
        running = is_running_;
    }

    ui_->DrawStatusBadge(D2D1::RectF(x, y + 44.f, x + 106.f, y + 66.f),
                         stateStr,
                         running);

    // Secondary pill badge showing live PC <-> USB Phone link state
    std::wstring usbBadgeText = usbConnected ? L"USB Linked" : L"No USB";
    ui_->DrawStatusBadge(D2D1::RectF(x + 114.f, y + 44.f, r.right - 16.f, y + 66.f),
                         usbBadgeText,
                         usbConnected);

    struct Row { std::wstring label; std::wstring value; };
    std::vector<Row> rows;
    if (usbOnlyMode) {
        rows = {
            {L"Mode",    modeStr},
            {L"Device",  usbDevNameStr},
            {L"USB Info",usbInfoStr},
            {L"Stream",  clientsStr + L" | " + bandwidthStr},
            {L"Uptime",  uptimeStr},
        };
    } else {
        rows = {
            {L"Address", serverAddrStr},
            {L"Device",  usbDevNameStr},
            {L"USB Info",usbInfoStr},
            {L"Stream",  clientsStr + L" | " + bandwidthStr},
            {L"Uptime",  uptimeStr},
        };
    }

    float rowY = y + 72.f;
    for (auto& row : rows) {
        ui_->DrawLabel(row.label,
                       D2D1::RectF(x, rowY, x + 64.f, rowY + 18.f),
                       tf_label_.Get(), Theme::TextMuted());
        ui_->DrawLabel(row.value,
                       D2D1::RectF(x + 68.f, rowY, r.right - 10.f, rowY + 18.f),
                       tf_label_.Get(), Theme::Text());
        rowY += 19.f;
    }
}

void MainWindow::DrawAudioCard(const D2D1_RECT_F& r) {
    ui_->DrawCard(r, 8.f);

    float x = r.left + 16.f;
    float y = r.top;

    bool debugMode = config_ ? config_->GetConfig().audio_debug : false;

    ui_->DrawLabel(debugMode ? L"Audio Status (Debug Enabled)" : L"Audio Status",
                   D2D1::RectF(x, y + 14.f, r.right - 10.f, y + 34.f),
                   tf_header_.Get(), Theme::Text());
    ui_->DrawHSeparator(x, r.right - 16.f, y + 38.f);

    std::vector<std::pair<std::wstring, std::wstring>> rows;

    if (core_engine_ && core_engine_->GetAudioEngine()) {
        auto ae = core_engine_->GetAudioEngine();
        auto stats     = ae->GetStatistics();
        auto pipeStats = ae->GetPipelineStatistics();
        auto encStats  = ae->GetEncoderStatistics();
        auto netStats  = ae->GetNetworkStatistics();

        static auto lastFpsCalcTime = std::chrono::steady_clock::now();
        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<double> elapsed = now - lastFpsCalcTime;
        if (elapsed.count() >= 1.0) {
            if (stats) stats->UpdateRates(elapsed.count());
            if (pipeStats) pipeStats->UpdateRates(elapsed.count());
            if (encStats) encStats->UpdateRates(elapsed.count());
            lastFpsCalcTime = now;
        }

        if (debugMode) {
            double capFps  = stats ? stats->GetFps() : 0.0;
            double pipeFps = pipeStats ? pipeStats->GetFps() : 0.0;
            double encFps  = encStats ? encStats->GetFps() : 0.0;
            double sendFps = netStats ? netStats->GetPacketRatePps() : 0.0;

            wchar_t fpsBuf[64];
            swprintf_s(fpsBuf, L"%.2f fps", capFps);
            rows.push_back({L"Capture FPS", fpsBuf});

            swprintf_s(fpsBuf, L"%.2f fps", pipeFps);
            rows.push_back({L"Pipeline FPS", fpsBuf});

            swprintf_s(fpsBuf, L"%.2f fps", encFps);
            rows.push_back({L"Encoder FPS", fpsBuf});

            swprintf_s(fpsBuf, L"%.2f pps", sendFps);
            rows.push_back({L"Sender PPS", fpsBuf});

            uint64_t captured = stats ? stats->GetFramesCaptured() : 0;
            uint64_t silent   = stats ? stats->GetSilentFrames() : 0;
            wchar_t capBuf[64];
            swprintf_s(capBuf, L"%llu (%llu silent)", captured, silent);
            rows.push_back({L"Frames", capBuf});

            size_t rbSize = ae->GetRingBuffer() ? ae->GetRingBuffer()->GetSize() : 0;
            size_t rbCap  = ae->GetRingBuffer() ? ae->GetRingBuffer()->GetCapacity() : 0;
            wchar_t rbBuf[64];
            swprintf_s(rbBuf, L"%zu / %zu frames", rbSize, rbCap);
            rows.push_back({L"Ring Buffer", rbBuf});

            auto diag = core_engine_->GetDiagnosticsManager().GetDiagnostics();
            wchar_t sysBuf[64];
            swprintf_s(sysBuf, L"%.1f%% CPU | %.1f MB", diag.cpu_usage_percent,
                       static_cast<double>(diag.memory_usage_bytes) / (1024.0 * 1024.0));
            rows.push_back({L"Resources", sysBuf});
        } else {
            std::wstring deviceStr = L"Speakers (Default)";
            std::wstring formatStr = L"48000 Hz, 2 ch, 32-bit Float";
            std::wstring codecStr  = L"Opus 192 kbps";
            std::wstring stateStr  = ae->IsCapturing() ? L"Capturing" : L"Idle";

            if (stats && !stats->GetDeviceName().empty() && stats->GetDeviceName() != L"None") {
                deviceStr = stats->GetDeviceName();
            }
            int bitrateKbps = config_ ? (config_->GetConfig().encoder.bitrate / 1000) : 192;
            if (encStats && ae->IsCapturing()) {
                bitrateKbps = encStats->GetCurrentBitrate() / 1000;
            }
            codecStr = L"Opus " + std::to_wstring(bitrateKbps) + L" kbps";

            auto fmt = ae->GetCaptureFormat();
            if (fmt.sample_rate > 0) {
                formatStr = fmt.GetFormatString();
            }

            double sendPps = netStats ? netStats->GetPacketRatePps() : 0.0;
            wchar_t rateBuf[64];
            swprintf_s(rateBuf, L"%.0f pps (Cap %.0f fps)", sendPps, stats ? stats->GetFps() : 0.0);

            rows = {
                {L"Device", deviceStr},
                {L"Format", formatStr},
                {L"Codec",  codecStr},
                {L"State",  stateStr},
                {L"Stream", rateBuf},
            };
        }
    } else {
        rows = {
            {L"Device",   L"Speakers (Default)"},
            {L"Format",   L"48 kHz, 2 ch, 32-bit Float"},
            {L"Codec",    L"Opus 192 kbps"},
            {L"State",    L"Idle"},
            {L"Pipeline", L"Healthy"},
        };
    }

    float rowY = y + 44.f;
    float rowHeight = debugMode ? 20.f : 24.f;
    float labelWidth = debugMode ? 105.f : 66.f;

    for (const auto& [label, value] : rows) {
        ui_->DrawLabel(label,
                       D2D1::RectF(x, rowY, x + labelWidth, rowY + 18.f),
                       tf_label_.Get(), Theme::TextMuted());
                       
        ui_->DrawLabel(value,
                       D2D1::RectF(x + labelWidth + 4.f, rowY, r.right - 10.f, rowY + 18.f),
                       tf_label_.Get(), Theme::Text());
        rowY += rowHeight;
    }
}

void MainWindow::DrawButton(const CustomButton& btn) {
    D2D1_COLOR_F fill;
    if (!btn.enabled) {
        fill = Theme::Elevated();
    } else if (btn.accent) {
        fill = (btn.state == ButtonState::Hover)   ? D2D1_COLOR_F{0.0f, 0.55f, 0.95f, 1.f}
             : (btn.state == ButtonState::Pressed)  ? D2D1_COLOR_F{0.0f, 0.35f, 0.70f, 1.f}
             :                                        Theme::ACCENT;
    } else if (btn.danger && btn.state != ButtonState::Normal) {
        fill = (btn.state == ButtonState::Pressed) ? Theme::DANGER : Theme::CLOSE_HOVER;
    } else {
        fill = (btn.state == ButtonState::Hover)   ? Theme::BtnHover()
             : (btn.state == ButtonState::Pressed)  ? Theme::BtnPress()
             :                                        Theme::BtnNormal();
    }

    bool isTitlebarBtn = (btn.rect.top == 0.f);
    float radius = isTitlebarBtn ? 0.f : 6.f;

    // Skip drawing background rectangle for normal titlebar buttons (keeps them transparent)
    if (!isTitlebarBtn || btn.state != ButtonState::Normal) {
        ui_->FillRoundedRect(btn.rect, radius, fill);
    }
    if (!isTitlebarBtn) {
        D2D1_COLOR_F border = (btn.accent && btn.enabled) ? Theme::ACCENT : Theme::Border();
        ui_->StrokeRoundedRect(btn.rect, radius, border, 1.f);
    }

    D2D1_COLOR_F textColor = btn.enabled ? Theme::Text() : Theme::TextMuted();
    ui_->DrawLabel(btn.label, btn.rect, tf_btn_.Get(), textColor,
                   DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

void MainWindow::DrawLogSection(float W, float H) {
    constexpr float PAD  = 16.f;
    constexpr float TB_H = 44.f;

    bool debugMode = config_ ? config_->GetConfig().audio_debug : false;
    float CARD_H   = debugMode ? 255.f : 225.f;

    float cardBotCards = TB_H + 12.f + CARD_H;
    float labelY       = cardBotCards + 12.f;

    // Accent mark left of label — positioned cleanly below top cards
    ui_->FillRoundedRect(D2D1::RectF(PAD + 4.f, labelY + 2.f, PAD + 6.5f, labelY + 16.f),
                         1.f, Theme::ACCENT);
    ui_->DrawLabel(L"Diagnostics Console",
                   D2D1::RectF(PAD + 12.f, labelY, W - PAD, labelY + 18.f),
                   tf_header_.Get(), Theme::TextMuted());

    // Draw the log container card
    float logCardTop = labelY + 24.f;
    float logCardBot = H - 28.f - 12.f;

    D2D1_RECT_F cardRect = D2D1::RectF(PAD, logCardTop, W - PAD, logCardBot);
    ui_->DrawCard(cardRect, 8.f);
    ui_->FillRoundedRect(D2D1::RectF(cardRect.left + 1.f, cardRect.top + 1.f, cardRect.right - 1.f, cardRect.bottom - 1.f),
                         7.f, Theme::Titlebar());
}

void MainWindow::DrawFooter(float W, float H) {
    constexpr float FH    = 28.f;
    float           footerY = H - FH;
    ui_->FillRoundedRect(D2D1::RectF(0.f, footerY, W, H), 0.f, Theme::Titlebar());
    ui_->DrawHSeparator(0.f, W, footerY, Theme::Border());

    // Footer left label — sourced from version.h
    std::wstring footerLabel = utils::ToWideString(
        std::string(audiostream::version::APP_NAME) + "  \u00B7  " + audiostream::version::String()
    );
    ui_->DrawLabel(footerLabel,
                   D2D1::RectF(16.f, footerY, W / 2.f, H),
                   tf_label_.Get(), Theme::TextMuted(),
                   DWRITE_TEXT_ALIGNMENT_LEADING,
                   DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    bool running = core_engine_ ? core_engine_->GetStateManager().IsRunning() : is_running_;
    D2D1_COLOR_F sc = running ? Theme::SUCCESS : Theme::TextMuted();
    ui_->DrawLabel(running ? L"\u25CF Streaming" : L"\u25CB Idle",
                   D2D1::RectF(W / 2.f, footerY, W - 16.f, H),
                   tf_label_.Get(), sc,
                   DWRITE_TEXT_ALIGNMENT_TRAILING,
                   DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
}

// ─────────────────────────────────────────────────────────────────────────────
// Win32 message routing
// ─────────────────────────────────────────────────────────────────────────────
LRESULT CALLBACK MainWindow::WndProcStatic(HWND hwnd, UINT uMsg,
                                            WPARAM wParam, LPARAM lParam) {
    MainWindow* pThis = nullptr;
    if (uMsg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
        pThis = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
        pThis->hwnd_ = hwnd;
    } else {
        pThis = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (pThis) return pThis->WndProc(hwnd, uMsg, wParam, lParam);
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

LRESULT MainWindow::WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {

        // Strip native NC area so the client area IS the entire window
        case WM_NCCALCSIZE:
            return 0;

        // Freeze window size to exactly 780x560 (prevents border dragging & resizing)
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            mmi->ptMinTrackSize.x = 780;
            mmi->ptMinTrackSize.y = 560;
            mmi->ptMaxTrackSize.x = 780;
            mmi->ptMaxTrackSize.y = 560;
            return 0;
        }

        // Block double-click maximize / fullscreen
        case WM_NCLBUTTONDBLCLK:
            return 0;

        // Custom hit-testing
        case WM_NCHITTEST: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(hwnd, &pt);

            // ── Titlebar system buttons must be HTCLIENT so WM_LBUTTONUP fires ──
            if (HitTest(btn_close_.rect,    pt)) return HTCLIENT;
            if (HitTest(btn_minimize_.rect, pt)) return HTCLIENT;

            // ── Drag zone ─────────────────────────────────────────────────────
            if (HitTest(rect_titlebar_, pt)) return HTCAPTION;

            return HTCLIENT;
        }

        case WM_CREATE:
            CreateLogTextBox();
            SetTimer(hwnd, 1, 500, nullptr); // Ticks every 500ms for live diagnostics (uptime, memory, etc.)
            return 0;

        case WM_APP_DRAIN_LOGS:
            FlushLoggerToConsole();
            return 0;

        case WM_APP_TRAYICON:
            if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
                RestoreFromTray();
            } else if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
                ShowTrayContextMenu();
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ID_TRAY_SHOW:
                    RestoreFromTray();
                    return 0;
                case ID_TRAY_START:
                    ButtonActionRegistry::Get().Dispatch(ButtonId::Start);
                    return 0;
                case ID_TRAY_STOP:
                    ButtonActionRegistry::Get().Dispatch(ButtonId::Stop);
                    return 0;
                case ID_TRAY_EXIT:
                    RemoveTrayIcon();
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                    return 0;
            }
            break;

        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE &&
                config_ && config_->GetConfig().minimize_to_tray) {
                HideToTray();
                return 0;
            }
            break;

        case WM_TIMER:
            if (wParam == 1) {
                FlushLoggerToConsole();
                if (core_engine_ && core_engine_->GetAudioEngine()) {
                    auto ae = core_engine_->GetAudioEngine();
                    std::string usbSummary = ae->GetUsbStatusSummary() + " | " + ae->GetUsbDeviceDetailsText();
                    if (usbSummary != last_usb_ui_status_) {
                        last_usb_ui_status_ = usbSummary;
                    }
                }
                if (IsWindowVisible(hwnd)) {
                    InvalidateRect(hwnd, nullptr, FALSE); // Force window repaint without erasing background to avoid flickering
                }
            }
            return 0;

        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) {
                if (config_ && config_->GetConfig().minimize_to_tray) {
                    HideToTray();
                }
                return 0;
            }
            if (LOWORD(lParam) > 0 && HIWORD(lParam) > 0) {
                ResizeSwapChain(LOWORD(lParam), HIWORD(lParam));
            }
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            Render();
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE:
            OnMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;

        case WM_LBUTTONDOWN:
            OnLButtonDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;

        case WM_LBUTTONUP:
            OnLButtonUp(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;

        case WM_MOUSELEAVE:
            OnMouseLeave();
            return 0;

        // Keep log edit-box colour matching the dark theme
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: {
            if (reinterpret_cast<HWND>(lParam) == hwnd_log_box_) {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                SetTextColor(hdc, RGB(140, 220, 140));
                SetBkColor(hdc,   log_bg_ref_);
                return reinterpret_cast<INT_PTR>(log_brush_);
            }
            break;
        }

        case WM_DESTROY:
            RemoveTrayIcon();
            if (logger_) {
                logger_->SetUiNotifyCallback(nullptr);
            }
            KillTimer(hwnd, 1);
            PostQuitMessage(0);
            return 0;

        default:
            if (wm_taskbar_created_ != 0 && uMsg == wm_taskbar_created_ && tray_icon_added_) {
                tray_icon_added_ = false;
                AddTrayIcon();
                return 0;
            }
            break;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

// ─────────────────────────────────────────────────────────────────────────────
// Mouse tracking
// ─────────────────────────────────────────────────────────────────────────────
void MainWindow::OnMouseMove(int x, int y) {
    SyncButtonStates();
    if (!is_mouse_tracking_) {
        TRACKMOUSEEVENT tme{sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd_, 0};
        TrackMouseEvent(&tme);
        is_mouse_tracking_ = true;
    }

    POINT pt = {x, y};
    bool dirty = false;

    auto hover = [&](CustomButton& btn) {
        ButtonState prev = btn.state;
        if (btn.enabled && HitTest(btn.rect, pt)) {
            if (btn.state != ButtonState::Pressed) btn.state = ButtonState::Hover;
        } else if (btn.state != ButtonState::Pressed) {
            btn.state = ButtonState::Normal;
        }
        if (prev != btn.state) dirty = true;
    };

    hover(btn_start_); hover(btn_stop_); hover(btn_settings_); hover(btn_refresh_);
    hover(btn_start_cap_); hover(btn_stop_cap_);
    hover(btn_close_); hover(btn_minimize_);
    if (dirty) Render();
}

void MainWindow::OnLButtonDown(int x, int y) {
    SyncButtonStates();
    POINT pt = {x, y};
    bool dirty = false;

    auto press = [&](CustomButton& btn) {
        if (btn.enabled && HitTest(btn.rect, pt)) {
            btn.state = ButtonState::Pressed;
            dirty     = true;
        }
    };

    press(btn_start_); press(btn_stop_); press(btn_settings_); press(btn_refresh_);
    press(btn_start_cap_); press(btn_stop_cap_);
    press(btn_close_); press(btn_minimize_);
    if (dirty) Render();
}

void MainWindow::OnLButtonUp(int x, int y) {
    SyncButtonStates();
    POINT pt = {x, y};
    bool startClicked    = false;
    bool stopClicked     = false;
    bool settingsClicked = false;
    bool refreshClicked  = false;
    bool startCapClicked = false;
    bool stopCapClicked  = false;
    bool closeClicked    = false;
    bool minimizeClicked = false;
    bool dirty           = false;

    auto release = [&](CustomButton& btn, bool& clicked) {
        ButtonState prev = btn.state;
        if (btn.enabled &&
            HitTest(btn.rect, pt) &&
            btn.state == ButtonState::Pressed) {
            clicked   = true;
            btn.state = ButtonState::Hover;
        } else {
            btn.state = ButtonState::Normal;
        }
        if (prev != btn.state) dirty = true;
    };

    release(btn_start_,     startClicked);
    release(btn_stop_,      stopClicked);
    release(btn_settings_,  settingsClicked);
    release(btn_refresh_,   refreshClicked);
    release(btn_start_cap_, startCapClicked);
    release(btn_stop_cap_,  stopCapClicked);
    release(btn_close_,     closeClicked);
    release(btn_minimize_,  minimizeClicked);

    if (dirty) Render();

    // Route through ButtonActionRegistry — decoupled from MainWindow internals
    auto& reg = ButtonActionRegistry::Get();
    if (startClicked)    reg.Dispatch(ButtonId::Start);
    if (stopClicked)     reg.Dispatch(ButtonId::Stop);
    if (settingsClicked) reg.Dispatch(ButtonId::Settings);
    if (refreshClicked)  reg.Dispatch(ButtonId::Refresh);
    if (startCapClicked) reg.Dispatch(ButtonId::StartCapture);
    if (stopCapClicked)  reg.Dispatch(ButtonId::StopCapture);
    if (closeClicked)    reg.Dispatch(ButtonId::Close);
    if (minimizeClicked) reg.Dispatch(ButtonId::Minimize);
}

void MainWindow::OnMouseLeave() {
    is_mouse_tracking_ = false;
    bool dirty = false;

    auto reset = [&](CustomButton& btn) {
        if (btn.state != ButtonState::Normal) {
            btn.state = ButtonState::Normal;
            dirty = true;
        }
    };

    reset(btn_start_); reset(btn_stop_); reset(btn_settings_); reset(btn_refresh_);
    reset(btn_start_cap_); reset(btn_stop_cap_);
    reset(btn_close_); reset(btn_minimize_);
    if (dirty) Render();
}

// ─────────────────────────────────────────────────────────────────────────────
// RegisterActions — wire all button handlers into ButtonActionRegistry
//
// Called once after the window is created.  Each lambda captures `this` so it
// can update window state and trigger a re-render.  To change what a button
// does, edit only this function — no other code needs touching.
// ─────────────────────────────────────────────────────────────────────────────
void MainWindow::RegisterActions() {
    auto& reg = ButtonActionRegistry::Get();
    reg.Clear(); // clean slate (safe to call Create() multiple times)

    // ── Close ─────────────────────────────────────────────────────────────────
    reg.Register(ButtonId::Close, [this] {
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
    });

    // ── Minimize ─────────────────────────────────────────────────────────────
    reg.Register(ButtonId::Minimize, [this] {
        if (config_ && config_->GetConfig().minimize_to_tray) {
            HideToTray();
        } else {
            ShowWindow(hwnd_, SW_MINIMIZE);
        }
    });

    // ── Start streaming ───────────────────────────────────────────────────────
    reg.Register(ButtonId::Start, [this] {
        bool started = true;
        if (core_engine_) started = core_engine_->Start();
        if (started && core_engine_ && core_engine_->GetAudioEngine()) {
            started = core_engine_->GetAudioEngine()->StartCapture();
        }

        if (started) {
            is_running_        = true;
            session_start_time_ = std::chrono::steady_clock::now();
            btn_start_.enabled = false;
            btn_start_.accent  = false;
            btn_stop_.enabled  = true;
            btn_start_.state   = ButtonState::Normal;
            btn_stop_.state    = ButtonState::Normal;
            std::string msg = (core_engine_ && core_engine_->GetAudioEngine() &&
                               core_engine_->GetAudioEngine()->GetTransportMode() == "usb")
                ? "AudioStream Server started in USB Direct Only mode (no network/LAN server)."
                : "AudioStream Server & streaming pipeline started.";
            if (logger_) {
                logger_->Info(msg);
                FlushLoggerToConsole();
            } else {
                AppendLog("[INFO]  " + msg);
            }
        } else {
            if (logger_) {
                logger_->Error("Failed to start AudioStream Server & streaming pipeline.");
                FlushLoggerToConsole();
            } else {
                AppendLog("[ERROR] Failed to start AudioStream Server & streaming pipeline.");
            }
        }
        SetupLayout();
        Render();
    });

    // ── Stop streaming ────────────────────────────────────────────────────────
    reg.Register(ButtonId::Stop, [this] {
        if (core_engine_) {
            if (core_engine_->GetAudioEngine()) {
                core_engine_->GetAudioEngine()->StopCapture();
            }
            core_engine_->Stop();
        }
        is_running_        = false;
        session_start_time_ = {};
        btn_start_.enabled = true;
        btn_start_.accent  = true;
        btn_stop_.enabled  = false;
        btn_start_.state   = ButtonState::Normal;
        btn_stop_.state    = ButtonState::Normal;
        std::string msg = "AudioStream Server & streaming pipeline stopped.";
        if (logger_) {
            logger_->Info(msg);
            FlushLoggerToConsole();
        } else {
            AppendLog("[INFO]  " + msg);
        }
        SetupLayout();
        Render();
    });

    // ── Settings ──────────────────────────────────────────────────────────────
    reg.Register(ButtonId::Settings, [this] {
        AppendLog("[INFO]  Opening Settings Dialog...");
        bool saved = SettingsDialog::Show(hwnd_, config_, core_engine_, logger_);
        if (saved) {
            AppendLog("[INFO]  Settings updated and applied successfully.");
            SetupLayout();
            Render();
        }
    });

    // ── Refresh USB & Status ──────────────────────────────────────────────────
    reg.Register(ButtonId::Refresh, [this] {
        if (core_engine_ && core_engine_->GetAudioEngine()) {
            auto ae = core_engine_->GetAudioEngine();
            ae->RefreshUsbStatus();
            std::string summary = ae->GetUsbStatusSummary();
            std::string details = ae->GetUsbDeviceDetailsText();
            last_usb_ui_status_ = summary + " | " + details;
            if (logger_) {
                logger_->Info("[USB] Refreshed: " + summary + " (" + details + ")");
                FlushLoggerToConsole();
            } else {
                AppendLog("[USB]   Refreshed: " + summary + " (" + details + ")");
            }
        } else {
            AppendLog("[INFO]  Status refreshed.");
        }
        SetupLayout();
        Render();
    });

    // ── Start Capture ─────────────────────────────────────────────────────────
    reg.Register(ButtonId::StartCapture, [this] {
        if (core_engine_ && core_engine_->GetAudioEngine()) {
            if (core_engine_->GetAudioEngine()->StartCapture()) {
                AppendLog("[INFO]  Audio capture started.");
            } else {
                AppendLog("[ERROR] Failed to start audio capture.");
            }
        }
        SetupLayout();
        Render();
    });

    // ── Stop Capture ──────────────────────────────────────────────────────────
    reg.Register(ButtonId::StopCapture, [this] {
        if (core_engine_ && core_engine_->GetAudioEngine()) {
            core_engine_->GetAudioEngine()->StopCapture();
            AppendLog("[INFO]  Audio capture stopped.");
        }
        SetupLayout();
        Render();
    });
}

// Keep the old named methods as thin delegates so any external caller still
// compiles — they simply forward into the registry.
void MainWindow::OnStartClicked()        { ButtonActionRegistry::Get().Dispatch(ButtonId::Start);        }
void MainWindow::OnStopClicked()         { ButtonActionRegistry::Get().Dispatch(ButtonId::Stop);         }
void MainWindow::OnSettingsClicked()     { ButtonActionRegistry::Get().Dispatch(ButtonId::Settings);     }
void MainWindow::OnStartCaptureClicked() { ButtonActionRegistry::Get().Dispatch(ButtonId::StartCapture); }
void MainWindow::OnStopCaptureClicked()  { ButtonActionRegistry::Get().Dispatch(ButtonId::StopCapture);  }

} // namespace audiostream::gui

