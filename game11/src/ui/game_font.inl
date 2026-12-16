#include "game_font_metrics.inl"

constexpr float kGameFontCapMiddle = 0.42f;

float GameFontWidth(const char* text, float size) {
    float w = 0.0f;
    for (const char* c = text; *c; ++c) {
        const int i = static_cast<unsigned char>(*c) - kGameFontFirst;
        w += (i >= 0 && i < kGameFontCols * kGameFontRows ? kGameFontAdvance[i] : 0.5f) * size;
    }
    return w;
}

bool GameFontText(float x, float y, float size, const char* text, OverlayColor color, bool centered = false) {
    const OverlayImage* font = FindOverlayImage("ui/general/game_font.png");
    if (!font || font->width <= 0) {
        return false;
    }
    if (centered) {
        x -= GameFontWidth(text, size) * 0.5f;
    }
    const float k = size / kGameFontEm;
    const float top = y + kGameFontCapMiddle * size - kGameFontBaseline * k;
    for (const char* c = text; *c; ++c) {
        const int i = static_cast<unsigned char>(*c) - kGameFontFirst;
        if (i < 0 || i >= kGameFontCols * kGameFontRows) {
            x += 0.5f * size;
            continue;
        }
        if (*c != ' ') {
            const float u0 = static_cast<float>(i % kGameFontCols) / kGameFontCols;
            const float v0 = static_cast<float>(i / kGameFontCols) / kGameFontRows;
            OverlayImagePart(font, u0, v0, u0 + 1.0f / kGameFontCols, v0 + 1.0f / kGameFontRows,
                             x - kGameFontOriginX * k, top, kGameFontCell * k, kGameFontCell * k, color);
        }
        x += kGameFontAdvance[i] * size;
    }
    return true;
}
