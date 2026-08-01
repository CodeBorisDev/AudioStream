#pragma once

#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <string_view>

namespace audiostream::gui {

// Color palette constants for the dark theme
// Color palette constants supporting Dark and Light theme modes
namespace Theme {
    inline bool g_is_dark = true;

    inline void SetDarkTheme(bool isDark) { g_is_dark = isDark; }
    inline bool IsDark() { return g_is_dark; }

    inline D2D1_COLOR_F Bg() {
        return g_is_dark ? D2D1_COLOR_F{0.059f, 0.059f, 0.059f, 1.0f}   // #0F0F0F
                         : D2D1_COLOR_F{0.940f, 0.940f, 0.960f, 1.0f};  // Light BG #F0F0F5
    }

    inline D2D1_COLOR_F Surface() {
        return g_is_dark ? D2D1_COLOR_F{0.102f, 0.102f, 0.102f, 1.0f}   // #1A1A1A
                         : D2D1_COLOR_F{1.000f, 1.000f, 1.000f, 1.0f};  // Light Surface #FFFFFF
    }

    inline D2D1_COLOR_F Elevated() {
        return g_is_dark ? D2D1_COLOR_F{0.145f, 0.145f, 0.145f, 1.0f}
                         : D2D1_COLOR_F{0.900f, 0.900f, 0.920f, 1.0f};
    }

    inline D2D1_COLOR_F Border() {
        return g_is_dark ? D2D1_COLOR_F{0.196f, 0.196f, 0.196f, 1.0f}
                         : D2D1_COLOR_F{0.820f, 0.820f, 0.840f, 1.0f};
    }

    inline D2D1_COLOR_F Text() {
        return g_is_dark ? D2D1_COLOR_F{0.933f, 0.933f, 0.933f, 1.0f}   // #EEEEEE
                         : D2D1_COLOR_F{0.100f, 0.100f, 0.120f, 1.0f};  // Light Text #1A1A1E
    }

    inline D2D1_COLOR_F TextMuted() {
        return g_is_dark ? D2D1_COLOR_F{0.500f, 0.500f, 0.500f, 1.0f}
                         : D2D1_COLOR_F{0.450f, 0.450f, 0.480f, 1.0f};
    }

    constexpr D2D1_COLOR_F ACCENT      = {0.000f, 0.471f, 0.843f, 1.0f}; // #0078D7
    constexpr D2D1_COLOR_F ACCENT_SOFT = {0.000f, 0.471f, 0.843f, 0.15f};
    constexpr D2D1_COLOR_F SUCCESS     = {0.133f, 0.773f, 0.369f, 1.0f}; // #22C55E
    constexpr D2D1_COLOR_F DANGER      = {0.937f, 0.267f, 0.267f, 1.0f}; // #EF4444

    inline D2D1_COLOR_F BtnNormal() {
        return g_is_dark ? D2D1_COLOR_F{0.180f, 0.180f, 0.180f, 1.0f}
                         : D2D1_COLOR_F{0.920f, 0.920f, 0.940f, 1.0f};
    }

    inline D2D1_COLOR_F BtnHover() {
        return g_is_dark ? D2D1_COLOR_F{0.220f, 0.220f, 0.220f, 1.0f}
                         : D2D1_COLOR_F{0.850f, 0.850f, 0.880f, 1.0f};
    }

    inline D2D1_COLOR_F BtnPress() {
        return g_is_dark ? D2D1_COLOR_F{0.140f, 0.140f, 0.140f, 1.0f}
                         : D2D1_COLOR_F{0.780f, 0.780f, 0.820f, 1.0f};
    }

    constexpr D2D1_COLOR_F CLOSE_HOVER = {0.780f, 0.110f, 0.110f, 1.0f};

    inline D2D1_COLOR_F Titlebar() {
        return g_is_dark ? D2D1_COLOR_F{0.078f, 0.078f, 0.078f, 1.0f}
                         : D2D1_COLOR_F{0.880f, 0.880f, 0.900f, 1.0f};
    }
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
                        const D2D1_COLOR_F& color = Theme::Border());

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
