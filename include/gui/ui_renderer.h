#pragma once

#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <string_view>

namespace audiostream::gui {

// Color palette constants for the dark theme
namespace Theme {
    constexpr D2D1_COLOR_F BG          = {0.059f, 0.059f, 0.059f, 1.0f}; // #0F0F0F
    constexpr D2D1_COLOR_F SURFACE     = {0.102f, 0.102f, 0.102f, 1.0f}; // #1A1A1A
    constexpr D2D1_COLOR_F ELEVATED    = {0.145f, 0.145f, 0.145f, 1.0f}; // #252525
    constexpr D2D1_COLOR_F BORDER      = {0.196f, 0.196f, 0.196f, 1.0f}; // #323232
    constexpr D2D1_COLOR_F TEXT        = {0.933f, 0.933f, 0.933f, 1.0f}; // #EEEEEE
    constexpr D2D1_COLOR_F TEXT_MUTED  = {0.500f, 0.500f, 0.500f, 1.0f}; // #808080
    constexpr D2D1_COLOR_F ACCENT      = {0.000f, 0.471f, 0.843f, 1.0f}; // #0078D7
    constexpr D2D1_COLOR_F ACCENT_SOFT = {0.000f, 0.471f, 0.843f, 0.15f};
    constexpr D2D1_COLOR_F SUCCESS     = {0.133f, 0.773f, 0.369f, 1.0f}; // #22C55E
    constexpr D2D1_COLOR_F DANGER      = {0.937f, 0.267f, 0.267f, 1.0f}; // #EF4444
    constexpr D2D1_COLOR_F BTN_NORMAL  = {0.180f, 0.180f, 0.180f, 1.0f}; // #2E2E2E
    constexpr D2D1_COLOR_F BTN_HOVER   = {0.220f, 0.220f, 0.220f, 1.0f}; // #383838
    constexpr D2D1_COLOR_F BTN_PRESS   = {0.140f, 0.140f, 0.140f, 1.0f}; // #242424
    constexpr D2D1_COLOR_F CLOSE_HOVER = {0.780f, 0.110f, 0.110f, 1.0f}; // #C71C1C
    constexpr D2D1_COLOR_F TITLEBAR    = {0.078f, 0.078f, 0.078f, 1.0f}; // #141414
}

// ─────────────────────────────────────────────────────────────────────────────
// UIRenderer - Reusable Direct2D drawing primitives
// Construct once with a borrowed D2D1DeviceContext pointer.
// All methods are stateless helpers — pass colours/geometry at each callsite.
// ─────────────────────────────────────────────────────────────────────────────
class UIRenderer {
public:
    explicit UIRenderer(ID2D1DeviceContext* ctx, IDWriteFactory* dwrite);
    ~UIRenderer() = default;

    UIRenderer(const UIRenderer&) = delete;
    UIRenderer& operator=(const UIRenderer&) = delete;

    // ── Rounded rectangle primitives ────────────────────────────────────────
    void FillRoundedRect(const D2D1_RECT_F& rect, float radius,
                         const D2D1_COLOR_F& color, float opacity = 1.0f);

    void StrokeRoundedRect(const D2D1_RECT_F& rect, float radius,
                           const D2D1_COLOR_F& color, float strokeWidth = 1.0f);

    void FillAndStrokeRoundedRect(const D2D1_RECT_F& rect, float radius,
                                  const D2D1_COLOR_F& fill,
                                  const D2D1_COLOR_F& stroke,
                                  float strokeWidth = 1.0f);

    // ── Circle / ellipse ────────────────────────────────────────────────────
    void FillCircle(D2D1_POINT_2F center, float radius, const D2D1_COLOR_F& color);
    void StrokeCircle(D2D1_POINT_2F center, float radius,
                      const D2D1_COLOR_F& color, float strokeWidth = 1.0f);

    // ── Lines ───────────────────────────────────────────────────────────────
    void DrawLine(D2D1_POINT_2F start, D2D1_POINT_2F end,
                  const D2D1_COLOR_F& color, float strokeWidth = 1.0f);

    // ── Text ────────────────────────────────────────────────────────────────
    void DrawLabel(std::wstring_view text, const D2D1_RECT_F& rect,
                   IDWriteTextFormat* format, const D2D1_COLOR_F& color,
                   DWRITE_TEXT_ALIGNMENT halign  = DWRITE_TEXT_ALIGNMENT_LEADING,
                   DWRITE_PARAGRAPH_ALIGNMENT va = DWRITE_PARAGRAPH_ALIGNMENT_NEAR);

    // ── Status badge (pill + coloured dot + label) ───────────────────────────
    void DrawStatusBadge(const D2D1_RECT_F& rect, std::wstring_view label,
                         bool active);

    // ── Separator line ───────────────────────────────────────────────────────
    void DrawHSeparator(float x0, float x1, float y,
                        const D2D1_COLOR_F& color = Theme::BORDER);

    // ── Card container (surface card with thin border) ───────────────────────
    void DrawCard(const D2D1_RECT_F& rect, float radius = 8.0f);

    // ── Glow accent top-border for a card ────────────────────────────────────
    void DrawCardAccentTop(const D2D1_RECT_F& rect, float radius = 8.0f,
                           const D2D1_COLOR_F& accent = Theme::ACCENT);

private:
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> GetBrush(const D2D1_COLOR_F& color,
                                                           float opacity = 1.0f);

    ID2D1DeviceContext* ctx_;   // non-owning
    IDWriteFactory*     dw_;    // non-owning
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> scratch_brush_;
};

} // namespace audiostream::gui
