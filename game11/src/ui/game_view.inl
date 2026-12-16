struct GameView {
    float x, y, w, h;
};

GameView GameViewBox(int width, int height) {
    void* app = nullptr;
    int bx = -1, by = -1;
    if (g_game_base && ReadAt(reinterpret_cast<const void*>(g_game_base), kAppGlobalRva, &app) &&
        ReadAt(app, kAppBorderXOffset, &bx) && ReadAt(app, kAppBorderYOffset, &by) && bx >= 0 &&
        by >= 0 && 2 * bx < width && 2 * by < height) {
        return {static_cast<float>(bx), static_cast<float>(by), static_cast<float>(width - 2 * bx),
                static_cast<float>(height - 2 * by)};
    }
    GameView v = {0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)};
    if (width * 9 > height * 16) {
        v.w = height * 16.0f / 9.0f;
        v.x = (width - v.w) * 0.5f;
    } else {
        v.h = width * 9.0f / 16.0f;
        v.y = (height - v.h) * 0.5f;
    }
    return v;
}

void ClipToGameView(const GameView& v, int height) {
    FlushOverlayShapes();
    const int x0 = static_cast<int>(std::floor(v.x + 0.5f));
    const int y0 = static_cast<int>(std::floor(v.y + 0.5f));
    const int x1 = static_cast<int>(std::floor(v.x + v.w + 0.5f));
    const int y1 = static_cast<int>(std::floor(v.y + v.h + 0.5f));
    g_gl.enable(kGlScissorTest);
    g_gl.scissor(x0, height - y1, x1 - x0, y1 - y0);
}

constexpr float kHudPpu = 4.0f;
constexpr float kHudMargin = 6.0f;

float HudUnit(const GameView& v) {
    return v.h * 0.7f / 694.0f * g_setting_ui_scale / 100.0f;
}

float HudReadoutX(const GameView& v) {
    return std::floor(v.x + v.h * 0.36f + 0.5f);
}

enum HudSlot { kHudMoon, kHudStone, kHudGrowth, kHudCloth, kHudSkull, kHudEcho, kHudSlotCount };
struct HudFirstShow {
    void* cat;
    ULONGLONG since;
};
constexpr int kHudFirstShows = 16;
HudFirstShow g_hud_first_show[kHudSlotCount][kHudFirstShows] = {};

float HudAppearMs(int slot, void* unit) {
    void* cat = unit ? ShieldUnitCatData(unit) : nullptr;
    if (unit && !cat) {
        cat = unit;
    }
    const ULONGLONG now = GetTickCount64();
    HudFirstShow* oldest = &g_hud_first_show[slot][0];
    for (HudFirstShow& e : g_hud_first_show[slot]) {
        if (e.since && e.cat == cat) {
            return static_cast<float>(now - e.since);
        }
        if (!e.since || (oldest->since && e.since < oldest->since)) {
            oldest = &e;
        }
    }
    *oldest = {cat, now};
    return 0.0f;
}

constexpr int kHudMoonFrames = 24;
constexpr int kHudStoneFrames = 15;
constexpr int kHudGrowthFrames = 24;
constexpr int kHudClothFrames = 15;
constexpr int kHudEchoFrames = 12;
constexpr float kHudDropFrameMs = 1000.0f / 30.0f;
constexpr float kHudDropPpu = 2.0f;

int HudDropFrame(float ms, int frames) {
    const int frame = static_cast<int>(ms / kHudDropFrameMs);
    return frame < frames ? frame : -1;
}

bool SwfUiImageQuad(const OverlayImage* image, OverlayPoint tl, OverlayPoint tr, OverlayPoint br,
                    OverlayPoint bl);

void OverlayImagePart(const OverlayImage* image, float u0, float v0, float u1, float v1, float x,
                      float y, float w, float h, OverlayColor tint) {
    const OverlayPoint tl = {x, y, u0, v0, tint};
    const OverlayPoint tr = {x + w, y, u1, v0, tint};
    const OverlayPoint br = {x + w, y + h, u1, v1, tint};
    const OverlayPoint bl = {x, y + h, u0, v1, tint};
    if (SwfUiImageQuad(image, tl, tr, br, bl)) {
        return;
    }
    OverlayTexturedTriangle(image->texture, tl, tr, br);
    OverlayTexturedTriangle(image->texture, tl, br, bl);
}

bool HudPicture(const char* file, float x, float y, float unit, int frame = 0, int frames = 1,
                OverlayColor tint = {1.0f, 1.0f, 1.0f, 1.0f}) {
    const OverlayImage* image = FindOverlayImage(file);
    if (!image || image->width <= 0 || frames <= 0) {
        return false;
    }
    const float w = image->width / static_cast<float>(frames) / kHudPpu * unit;
    const float h = image->height / kHudPpu * unit;
    const float m = kHudMargin * unit;
    OverlayImagePart(image, static_cast<float>(frame) / frames, 0.0f,
                     static_cast<float>(frame + 1) / frames, 1.0f, x - m, y - m, w, h, tint);
    return true;
}

bool HudPictureCell(const char* file, float x, float y, float unit, float ppu, int col, int cols,
                    int row, int rows) {
    const OverlayImage* image = FindOverlayImage(file);
    if (!image || image->width <= 0 || cols <= 0 || rows <= 0) {
        return false;
    }
    const float w = image->width / static_cast<float>(cols) / ppu * unit;
    const float h = image->height / static_cast<float>(rows) / ppu * unit;
    const float m = kHudMargin * unit;
    OverlayImagePart(image, static_cast<float>(col) / cols, static_cast<float>(row) / rows,
                     static_cast<float>(col + 1) / cols, static_cast<float>(row + 1) / rows,
                     x - m, y - m, w, h, {1.0f, 1.0f, 1.0f, 1.0f});
    return true;
}

bool HudText(const char* font_file, int x, int y, int u, const char* text, OverlayColor c) {
    const OverlayImage* font = FindOverlayImage(font_file);
    if (!font || font->width <= 0) {
        return false;
    }
    const int s = (u + 1) / 2;
    const OverlayColor shadow = {0.02f, 0.05f, 0.03f, c.a};
    for (int pass = 0; pass < 2; ++pass) {
        int cx = x + (pass == 0 ? s : 0);
        const int cy = y + (pass == 0 ? s : 0);
        for (const char* ch = text; *ch; ++ch, cx += 6 * u) {
            const int code = static_cast<unsigned char>(*ch) - 32;
            if (code <= 0 || code >= 96) {
                continue;
            }
            const float u0 = (code % 16) / 16.0f;
            const float v0 = (code / 16) / 6.0f;
            OverlayImagePart(font, u0, v0, u0 + 1.0f / 16.0f, v0 + 1.0f / 6.0f,
                             static_cast<float>(cx), static_cast<float>(cy),
                             static_cast<float>(6 * u), static_cast<float>(8 * u),
                             pass == 0 ? shadow : c);
        }
    }
    return true;
}
