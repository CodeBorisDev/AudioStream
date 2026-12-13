#include "gui/ui_renderer.h"

namespace audiostream::gui {

UIRenderer::UIRenderer(ID2D1DeviceContext* ctx, IDWriteFactory* dwrite)
    : ctx_(ctx), dw_(dwrite) {
    ctx_->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &scratch_brush_);
}

// ── Private helper ────────────────────────────────────────────────────────────
Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>
UIRenderer::GetBrush(const D2D1_COLOR_F& color, float opacity) {
    scratch_brush_->SetColor(color);
    scratch_brush_->SetOpacity(opacity);
    return scratch_brush_;
}

// ── Rounded rect fill ─────────────────────────────────────────────────────────
void UIRenderer::FillRoundedRect(const D2D1_RECT_F& rect, float radius,
                                  const D2D1_COLOR_F& color, float opacity) {
    auto rr = D2D1::RoundedRect(rect, radius, radius);
    ctx_->FillRoundedRectangle(rr, GetBrush(color, opacity).Get());
}

// ── Rounded rect stroke ───────────────────────────────────────────────────────
void UIRenderer::StrokeRoundedRect(const D2D1_RECT_F& rect, float radius,
                                    const D2D1_COLOR_F& color, float strokeWidth) {
    auto rr = D2D1::RoundedRect(rect, radius, radius);
    ctx_->DrawRoundedRectangle(rr, GetBrush(color).Get(), strokeWidth);
}

// ── Fill + stroke combined ────────────────────────────────────────────────────
void UIRenderer::FillAndStrokeRoundedRect(const D2D1_RECT_F& rect, float radius,
                                           const D2D1_COLOR_F& fill,
                                           const D2D1_COLOR_F& stroke,
                                           float strokeWidth) {
    auto rr = D2D1::RoundedRect(rect, radius, radius);
    ctx_->FillRoundedRectangle(rr, GetBrush(fill).Get());
    ctx_->DrawRoundedRectangle(rr, GetBrush(stroke).Get(), strokeWidth);
}

// ── Filled circle ─────────────────────────────────────────────────────────────
void UIRenderer::FillCircle(D2D1_POINT_2F center, float radius,
                              const D2D1_COLOR_F& color) {
    auto ellipse = D2D1::Ellipse(center, radius, radius);
    ctx_->FillEllipse(ellipse, GetBrush(color).Get());
}

// ── Stroked circle ────────────────────────────────────────────────────────────
void UIRenderer::StrokeCircle(D2D1_POINT_2F center, float radius,
                               const D2D1_COLOR_F& color, float strokeWidth) {
    auto ellipse = D2D1::Ellipse(center, radius, radius);
    ctx_->DrawEllipse(ellipse, GetBrush(color).Get(), strokeWidth);
}

// ── Line ─────────────────────────────────────────────────────────────────────
void UIRenderer::DrawLine(D2D1_POINT_2F start, D2D1_POINT_2F end,
                           const D2D1_COLOR_F& color, float strokeWidth) {
    ctx_->DrawLine(start, end, GetBrush(color).Get(), strokeWidth);
}

// ── Text label ────────────────────────────────────────────────────────────────
void UIRenderer::DrawLabel(std::wstring_view text, const D2D1_RECT_F& rect,
                            IDWriteTextFormat* format, const D2D1_COLOR_F& color,
                            DWRITE_TEXT_ALIGNMENT halign,
                            DWRITE_PARAGRAPH_ALIGNMENT va) {
    format->SetTextAlignment(halign);
    format->SetParagraphAlignment(va);
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

    DWRITE_TRIMMING trimming{};
    trimming.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;
    Microsoft::WRL::ComPtr<IDWriteInlineObject> ellipsis;
    if (dw_ && SUCCEEDED(dw_->CreateEllipsisTrimmingSign(format, &ellipsis))) {
        format->SetTrimming(&trimming, ellipsis.Get());
    } else {
        format->SetTrimming(&trimming, nullptr);
    }

    ctx_->DrawText(text.data(), static_cast<UINT32>(text.length()),
                   format, rect, GetBrush(color).Get(),
                   D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

// ── Status badge (pill with dot) ─────────────────────────────────────────────
void UIRenderer::DrawStatusBadge(const D2D1_RECT_F& rect, std::wstring_view label,
                                  bool active) {
    D2D1_COLOR_F dotColor   = active ? Theme::SUCCESS : Theme::TextMuted();
    D2D1_COLOR_F badgeFill  = active
        ? D2D1_COLOR_F{0.133f, 0.773f, 0.369f, 0.12f}
        : D2D1_COLOR_F{0.5f,   0.5f,   0.5f,   0.10f};
    D2D1_COLOR_F badgeBorder = active
        ? D2D1_COLOR_F{0.133f, 0.773f, 0.369f, 0.35f}
        : D2D1_COLOR_F{0.5f,   0.5f,   0.5f,   0.25f};

    // Pill background
    auto rr = D2D1::RoundedRect(rect, 12.0f, 12.0f);
    ctx_->FillRoundedRectangle(rr, GetBrush(badgeFill).Get());
    ctx_->DrawRoundedRectangle(rr, GetBrush(badgeBorder).Get(), 1.0f);

    // Indicator dot
    float cy = (rect.top + rect.bottom) * 0.5f;
    float cx = rect.left + 14.0f;
    FillCircle({cx, cy}, 4.0f, dotColor);

    // Badge label text
    D2D1_RECT_F textRect = D2D1::RectF(rect.left + 24.0f, rect.top, rect.right - 6.0f, rect.bottom);
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmt;
    if (dw_) {
        dw_->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                              DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                              12.0f, L"en-us", &fmt);
        if (fmt) {
            DrawLabel(label, textRect, fmt.Get(), active ? Theme::SUCCESS : Theme::TextMuted(),
                      DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
    }
}

// ── Horizontal separator ─────────────────────────────────────────────────────
void UIRenderer::DrawHSeparator(float x0, float x1, float y,
                                 const D2D1_COLOR_F& color) {
    DrawLine({x0, y}, {x1, y}, color, 1.0f);
}

// ── Card ─────────────────────────────────────────────────────────────────────
void UIRenderer::DrawCard(const D2D1_RECT_F& rect, float radius) {
    FillAndStrokeRoundedRect(rect, radius, Theme::Surface(), Theme::Border(), 1.0f);
}

// ── Card accent top border ────────────────────────────────────────────────────
void UIRenderer::DrawCardAccentTop(const D2D1_RECT_F& rect, float radius,
                                    const D2D1_COLOR_F& accent) {
    DrawCard(rect, radius);
    // Draw a 2px top accent line clipped to the card corners
    D2D1_RECT_F topLine = D2D1::RectF(rect.left + radius, rect.top,
                                       rect.right - radius, rect.top + 2.0f);
    FillRoundedRect(topLine, 1.0f, accent);
}

} // namespace audiostream::gui
