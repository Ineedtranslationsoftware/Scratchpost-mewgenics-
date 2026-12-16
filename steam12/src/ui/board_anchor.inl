struct BoardCalibration {
    int cx, cy, tile, ratio, orient;
};
BoardCalibration g_board_calib = {0, 3, 167, 500, 7};
bool g_board_grid = false;
bool g_board_test = false;
void* g_panel_turn_unit = nullptr;

bool BoardTileToScreen(int width, int height, int grid_w, int grid_h, float tile_x,
                       float tile_y, float* sx, float* sy) {
    if (grid_w <= 0 || grid_h <= 0) {
        return false;
    }
    float a = tile_x - (grid_w - 1) * 0.5f;
    float b = tile_y - (grid_h - 1) * 0.5f;
    if (g_board_calib.orient & 1) {
        const float swap = a;
        a = b;
        b = swap;
    }
    if (g_board_calib.orient & 2) a = -a;
    if (g_board_calib.orient & 4) b = -b;
    const float tw = height * g_board_calib.tile / 1000.0f;
    const float th = tw * g_board_calib.ratio / 1000.0f;
    *sx = width * 0.5f + height * g_board_calib.cx / 1000.0f + (a - b) * tw * 0.5f;
    *sy = height * 0.5f + height * g_board_calib.cy / 1000.0f + (a + b) * th * 0.5f;
    return true;
}

struct UnitAnchor {
    float x, y, tile_w, tile_h;
    int grid_w, grid_h;
};
bool UnitCameraAnchor(void* unit, int width, int height, UnitAnchor* out);
bool UnitScreenAnchor(void* unit, int width, int height, UnitAnchor* out) {
    BoardPosition position = {};
    void* tactics = FindCharacterTacticsObject(unit);
    if (!tactics || !ReadTacticsGridSize(unit, &out->grid_w, &out->grid_h) ||
        !ReadTacticsPosition(tactics, &position)) {
        return false;
    }
    out->tile_w = height * g_board_calib.tile / 1000.0f;
    out->tile_h = out->tile_w * g_board_calib.ratio / 1000.0f;
    return BoardTileToScreen(width, height, out->grid_w, out->grid_h,
                             static_cast<float>(position.x), static_cast<float>(position.y),
                             &out->x, &out->y);
}

bool BoardTestVisible() {
    return g_board_test && g_panel_turn_unit && CombatScreenUp();
}

bool SoggyCatVisible() {
    return g_setting_soggy_cat && g_panel_turn_unit && CombatScreenUp();
}

void DrawSoggyCat(int width, int height) {
    UnitAnchor at = {};
    const OverlayImage* image = FindOverlayImage("ui/general/soggy_cat.png");
    if (!image || !(UnitCameraAnchor(g_panel_turn_unit, width, height, &at) ||
                    UnitScreenAnchor(g_panel_turn_unit, width, height, &at))) {
        return;
    }
    const float bob = std::sin((GetTickCount64() % 1000) / 1000.0f * 6.2831853f) *
                      height * 0.004f;
    const float w = at.tile_w * 0.9f;
    const float h = w * image->height / image->width;
    OverlayImageRect(image, at.x - w * 0.5f, at.y + at.tile_h * 0.25f - h + bob, w, h,
                     {1.0f, 1.0f, 1.0f, 1.0f});
}

void DrawBoardTest(int width, int height) {
    UnitAnchor at = {};
    if (!UnitScreenAnchor(g_panel_turn_unit, width, height, &at)) {
        return;
    }
    const int grid_w = at.grid_w;
    const int grid_h = at.grid_h;
    const float tw = at.tile_w;
    const float th = at.tile_h;
    const float line = height / 540.0f > 1.0f ? height / 540.0f : 1.0f;
    for (int y = 0; g_board_grid && y < grid_h; ++y) {
        for (int x = 0; x < grid_w; ++x) {
            float sx = 0.0f;
            float sy = 0.0f;
            BoardTileToScreen(width, height, grid_w, grid_h, static_cast<float>(x),
                              static_cast<float>(y), &sx, &sy);
            const OverlayColor c = x == 0 && y == 0 ? OverlayColor{1.0f, 0.3f, 0.3f, 0.9f}
                                                    : OverlayColor{1.0f, 1.0f, 1.0f, 0.35f};
            OverlayLine(sx, sy - th * 0.5f, sx + tw * 0.5f, sy, line, c);
            OverlayLine(sx + tw * 0.5f, sy, sx, sy + th * 0.5f, line, c);
            OverlayLine(sx, sy + th * 0.5f, sx - tw * 0.5f, sy, line, c);
            OverlayLine(sx - tw * 0.5f, sy, sx, sy - th * 0.5f, line, c);
        }
    }
    const float cx = at.x;
    const float cy = at.y;
    const OverlayColor glow = {0.3f, 1.0f, 0.9f, 0.55f};
    const OverlayColor clear = {0.3f, 1.0f, 0.9f, 0.0f};
    const float corner_x[5] = {cx, cx + tw * 0.5f, cx, cx - tw * 0.5f, cx};
    const float corner_y[5] = {cy - th * 0.5f, cy, cy + th * 0.5f, cy, cy - th * 0.5f};
    for (int i = 0; i < 4; ++i) {
        OverlayTriangle(cx, cy, glow, corner_x[i], corner_y[i], clear, corner_x[i + 1],
                        corner_y[i + 1], clear);
    }
}

void LogBoardCalibration() {
    char text[160];
    wsprintfA(text, "board_overlay_test on cx=%d cy=%d tile=%d ratio=%d orient=%d",
              g_board_calib.cx, g_board_calib.cy, g_board_calib.tile,
              g_board_calib.ratio, g_board_calib.orient);
    Log(kOwner, text);
}

void PollBoardCalibration(HDC dc) {
    static const int kKeys[7] = {'J', 'L', 'I', 'K', 'O', 'U', 'P'};
    static bool previous[7] = {};
    if (!g_board_test) {
        return;
    }
    HWND window = WindowFromDC(dc);
    const bool focus = window && GetForegroundWindow() == window;
    const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    const int step = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 10 : 2;
    bool changed = false;
    for (int i = 0; i < 7; ++i) {
        const bool down = focus && ctrl && (GetAsyncKeyState(kKeys[i]) & 0x8000) != 0;
        if (down && !previous[i]) {
            changed = true;
            switch (i) {
                case 0: g_board_calib.cx -= step; break;
                case 1: g_board_calib.cx += step; break;
                case 2: g_board_calib.cy -= step; break;
                case 3: g_board_calib.cy += step; break;
                case 4: g_board_calib.tile += step / 2; break;
                case 5: g_board_calib.tile -= step / 2; break;
                case 6: g_board_calib.orient = (g_board_calib.orient + 1) & 7; break;
            }
        }
        previous[i] = down;
    }
    if (g_board_calib.tile < 10) g_board_calib.tile = 10;
    if (changed) {
        LogBoardCalibration();
    }
}
