struct StandCdRule {
    char class_id[kIdBufSize];
    char list[kIdBufSize];
    char always[kIdBufSize];
    int first, every, offer, take;
};
constexpr int kMaxStandCdRules = 4;
StandCdRule g_stand_cd_rules[kMaxStandCdRules] = {};
int g_stand_cd_rule_count = -1;

constexpr int kStandCdDiscs = 4;
constexpr int kStandCdMaxDiscs = 96;
constexpr float kStandCdTrayPic = 446.0f;
constexpr float kStandCdDiscPic = 124.0f;
constexpr float kStandCdPlateW = 326.0f, kStandCdPlateH = 156.0f;
constexpr float kStandCdSlotR = 145.0f;
constexpr float kStandCdScale = 1.75f;
constexpr float kStandCdPlateScale = 1.4f;
constexpr float kStandCdFront = 0.0f;
constexpr float kStandCdTrayOut = -20.0f;
constexpr DWORD kStandCdBreakMs = 1300;
constexpr float kStandCdTextLeft = 26.0f, kStandCdNameBase = 30.0f, kStandCdNameRight = 300.0f;
constexpr float kStandCdPartSym = 20.0f;
constexpr float kStandCdTagGap = 6.0f, kStandCdTagH = 52.0f, kStandCdTagBase = 32.0f;
constexpr float kStandCdPip = 22.0f;

struct StandCdBreak {
    bool on;
    ULONGLONG start;
    float x, y, r;
    int seed;
};

struct StandCdPick {
    bool open;
    long long cat_id;
    int level;
    int rule;
    int count;
    char ids[kStandCdMaxDiscs][kIdBufSize];
    wchar_t names[kStandCdMaxDiscs][48];
    wchar_t descs[kStandCdMaxDiscs][kStandDescCap];
    const char* symbols[kStandCdMaxDiscs];
    wchar_t replaces[kStandCdMaxDiscs][48];
    bool taken[kStandCdMaxDiscs];
    int taken_count;
    float angle, target;
    int most_lines;
    int hovered;
    bool keys[5];
    ULONGLONG close_at;
    StandCdBreak breaks[kStandCdMaxDiscs];
    HWND window;
    WNDPROC previous_proc;
    float cx, cy, k;
};
StandCdPick g_stand_cd = {};

void LoadStandCdRules() {
    if (g_stand_cd_rule_count >= 0) {
        return;
    }
    g_stand_cd_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "stand_cd") || !rule.passive[0] ||
            g_stand_cd_rule_count >= kMaxStandCdRules) {
            continue;
        }
        StandCdRule& r = g_stand_cd_rules[g_stand_cd_rule_count++];
        lstrcpynA(r.class_id, rule.passive, sizeof(r.class_id));
        if (!GetRuleArg(rule.args, "list", r.list, sizeof(r.list))) r.list[0] = 0;
        if (!GetRuleArg(rule.args, "always", r.always, sizeof(r.always))) r.always[0] = 0;
        r.first = RuleArgInt(rule.args, "first", 2);
        r.every = RuleArgInt(rule.args, "every", 2);
        r.offer = RuleArgInt(rule.args, "offer", 4);
        r.take = RuleArgInt(rule.args, "take", 2);
        if (r.every < 1) r.every = 1;
        if (r.offer < 1 || r.offer > kStandCdDiscs) r.offer = kStandCdDiscs;
        if (r.take < 1 || r.take > r.offer) r.take = r.offer;
    }
}

void StandPieceName(const char* id, wchar_t* out, int cap) {
    char key[kIdBufSize] = {};
    if (!ReadGonFieldString(StandPassiveDefinition(id), "name", key, sizeof(key)) ||
        !StandLookupText(key, out, cap)) {
        StandWideFromAscii(id, out, cap);
    }
}

void StandCdRefreshReplaces() {
    StandCdPick& p = g_stand_cd;
    const StandCatPieces* store = StandStoreFor(p.cat_id, false);
    for (int i = 0; i < p.count; ++i) {
        p.replaces[i][0] = 0;
        for (int j = 0; store && p.symbols[i] && j < store->count; ++j) {
            const char* group = StandPieceGroup(store->ids[j]);
            if (group && lstrcmpA(group, p.symbols[i]) == 0 && lstrcmpA(store->ids[j], p.ids[i]) != 0) {
                StandPieceName(store->ids[j], p.replaces[i], 48);
            }
        }
    }
}

void StandCdAddDisc(const char* id) {
    StandCdPick& p = g_stand_cd;
    if (p.count >= kStandCdMaxDiscs) {
        return;
    }
    lstrcpynA(p.ids[p.count], id, kIdBufSize);
    const void* definition = StandPassiveDefinition(p.ids[p.count]);
    StandPieceName(p.ids[p.count], p.names[p.count], 48);
    char key[kIdBufSize] = {};
    if (!ReadGonFieldString(definition, "desc", key, sizeof(key)) ||
        !StandLookupText(key, p.descs[p.count], kStandDescCap)) {
        p.descs[p.count][0] = 0;
    }
    p.symbols[p.count] = StandPieceGroup(p.ids[p.count]);
    ++p.count;
}

bool StandCdLevelUp(void* screen, char flag) {
    LoadStandCdRules();
    if (g_stand_cd.open || g_stand_cd_rule_count <= 0 || flag || !screen ||
        !IsReadableAddress(static_cast<const char*>(screen) + 0xA0, sizeof(void*))) {
        return false;
    }
    const char* cat = *reinterpret_cast<const char* const*>(static_cast<const char*>(screen) + 0xA0);
    if (!cat || !IsReadableAddress(cat + 0xC10, 0x40) || !IsReadableAddress(cat + 0xC30, sizeof(int))) {
        return false;
    }
    int rule = -1;
    for (int i = 0; i < g_stand_cd_rule_count && rule < 0; ++i) {
        if (StdStringEquals(cat + kCatDataClassStringOffset, g_stand_cd_rules[i].class_id)) rule = i;
    }
    if (rule < 0) {
        return false;
    }
    const StandCdRule& r = g_stand_cd_rules[rule];
    const int level = *reinterpret_cast<const int*>(cat + 0xC30);
    if (level < r.first || (level - r.first) % r.every != 0) {
        return false;
    }
    StandCatPieces* store = StandStoreFor(StandCatId(cat), true);
    if (!store) {
        return false;
    }
    if (store->level_done == level) {
        return false;
    }
    static char list[128][kIdBufSize];
    int n = ReadGonStringList(StandPassiveDefinition(r.list), "stand_cd", list[0], kIdBufSize, 128);
    bool always = r.always[0] != 0;
    for (int j = 0; always && j < store->count; ++j) always = lstrcmpA(store->ids[j], r.always) != 0;
    for (int i = 0; i < n;) {
        bool owned = always && lstrcmpA(list[i], r.always) == 0;
        for (int j = 0; j < store->count; ++j) owned = owned || lstrcmpA(store->ids[j], list[i]) == 0;
        if (owned) {
            --n;
            if (i != n) lstrcpynA(list[i], list[n], kIdBufSize);
        } else {
            ++i;
        }
    }
    StandCdPick& p = g_stand_cd;
    const HWND window = p.window;
    const WNDPROC previous = p.previous_proc;
    MemoryZeroBytes(&p, sizeof(p));
    p.window = window;
    p.previous_proc = previous;
    p.cat_id = store->cat_id;
    p.level = level;
    p.rule = rule;
    p.hovered = -1;
    if (always) {
        StandCdAddDisc(r.always);
    }
    if (g_setting_spirit_debug) {
        for (int i = 0; i < n; ++i) StandCdAddDisc(list[i]);
    }
    while (!g_setting_spirit_debug && n > 0 && p.count < r.offer) {
        const int k = CardRandom(n);
        StandCdAddDisc(list[k]);
        --n;
        if (k != n) lstrcpynA(list[k], list[n], kIdBufSize);
    }
    p.angle = p.target = kStandCdFront;
    StandCdRefreshReplaces();
    p.open = p.count > 0;
    return p.open;
}

float StandCdFromFront(int i, float angle) {
    const int count = g_stand_cd.count;
    const float ring = count > kStandCdDiscs ? 90.0f * count : 360.0f;
    float a = std::fmod(angle + 90.0f * i - kStandCdFront, ring);
    if (a <= -ring * 0.5f) a += ring;
    if (a > ring * 0.5f) a -= ring;
    return a;
}

bool StandCdDiscShown(int i) {
    return g_stand_cd.count <= kStandCdDiscs || std::fabs(StandCdFromFront(i, g_stand_cd.angle)) < 179.0f;
}

int StandCdFrontDisc() {
    const StandCdPick& p = g_stand_cd;
    for (int i = 0; i < p.count; ++i) {
        if (!p.taken[i] && std::fabs(StandCdFromFront(i, p.target)) < 1.0f) return i;
    }
    return -1;
}

float StandCdCloseness(int i) {
    const float c = 1.0f - std::fabs(StandCdFromFront(i, g_stand_cd.angle)) / 90.0f;
    return c > 0 ? c : 0;
}

void StandCdDiscSpot(int i, float* x, float* y, float* r) {
    const StandCdPick& p = g_stand_cd;
    const float a = (p.angle + 90.0f * i) * 0.0174532925f;
    *x = p.cx + std::cos(a) * kStandCdSlotR * p.k;
    *y = p.cy - std::sin(a) * kStandCdSlotR * p.k;
    *r = kStandCdDiscPic * 0.5f * p.k * (0.88f + 0.22f * StandCdCloseness(i));
}

void StandCdTake(int i) {
    StandCdPick& p = g_stand_cd;
    if (!p.open || i < 0 || i >= p.count || p.taken[i] || i != StandCdFrontDisc()) {
        return;
    }
    StandCatPieces* store = StandStoreFor(p.cat_id, true);
    if (!store) {
        return;
    }
    StandStoreAddPiece(store, p.ids[i]);
    StandCdRefreshReplaces();
    StandCdBreak& b = p.breaks[i];
    b.on = true;
    b.start = GetTickCount64();
    StandCdDiscSpot(i, &b.x, &b.y, &b.r);
    b.seed = static_cast<int>(b.start & 0x7FFF) + i * 97;
    p.taken[i] = true;
    ++p.taken_count;
    const StandCdRule& r = g_stand_cd_rules[p.rule];
    if (p.taken_count >= r.take || p.taken_count >= p.count) {
        store->level_done = p.level;
        p.close_at = b.start + kStandCdBreakMs + 150;
    }
    SaveStandStore();
}

void StandCdTurn(int notches) {
    if (!g_stand_cd.close_at) g_stand_cd.target += 90.0f * notches;
}

int StandCdDiscAt(int mx, int my) {
    const StandCdPick& p = g_stand_cd;
    for (int i = 0; i < p.count; ++i) {
        float x, y, r;
        StandCdDiscSpot(i, &x, &y, &r);
        const float dx = mx - x, dy = my - y;
        if (!p.taken[i] && StandCdDiscShown(i) && dx * dx + dy * dy <= r * r) return i;
    }
    return -1;
}

void StandCdClick(int mx, int my) {
    StandCdPick& p = g_stand_cd;
    const int i = StandCdDiscAt(mx, my);
    if (i < 0 || p.close_at) {
        return;
    }
    if (i == StandCdFrontDisc()) {
        StandCdTake(i);
    } else {
        p.target -= StandCdFromFront(i, p.target);
    }
}

LRESULT CALLBACK StandCdWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    StandCdPick& p = g_stand_cd;
    if (p.open) {
        switch (message) {
            case WM_MOUSEWHEEL:
                StandCdTurn(GET_WHEEL_DELTA_WPARAM(w) < 0 ? -1 : 1);
                return 0;
            case WM_MOUSEMOVE:
                p.hovered = StandCdDiscAt(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)));
                return 0;
            case WM_LBUTTONUP:
                StandCdClick(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)));
                return 0;
            case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
            case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
            case WM_MBUTTONDOWN: case WM_MBUTTONUP:
            case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR:
            case WM_SYSKEYDOWN: case WM_SYSKEYUP:
                return 0;
            default:
                break;
        }
    }
    return CallWindowProcW(p.previous_proc, window, message, w, l);
}

bool StandCdPickVisible() {
    return g_stand_cd.open;
}

void PollStandCdPick(HDC dc) {
    StandCdPick& p = g_stand_cd;
    if (!p.open) {
        return;
    }
    HWND window = WindowFromDC(dc);
    if (window && !p.window) {
        p.previous_proc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&StandCdWndProc)));
        if (p.previous_proc) {
            p.window = window;
        }
    }
    const bool focus = window && GetForegroundWindow() == window;
    const int keys[5] = {g_key_card_left, g_key_card_right, g_key_card_pick, VK_UP, VK_DOWN};
    for (int k = 0; k < 5; ++k) {
        const bool down = focus && keys[k] && (GetAsyncKeyState(keys[k]) & 0x8000) != 0;
        if (down && !p.keys[k]) {
            if (k == 0 || k == 3) StandCdTurn(1);
            if (k == 1 || k == 4) StandCdTurn(-1);
            if (k == 2) StandCdTake(StandCdFrontDisc());
        }
        p.keys[k] = down;
    }
    p.angle += (p.target - p.angle) * 0.22f;
    if (std::fabs(p.target - p.angle) < 0.2f) p.angle = p.target;
    if (p.close_at && GetTickCount64() >= p.close_at) {
        p.open = false;
    }
}

float StandCdRand(int seed, int n) {
    unsigned int h = static_cast<unsigned int>(seed) * 2654435761u ^ static_cast<unsigned int>(n) * 40503u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return (h & 0xFFFF) / 65536.0f;
}

void DrawStandCdBreak(const StandCdBreak& b, const OverlayImage* disc, float k) {
    const float t = (GetTickCount64() - b.start) / 1000.0f;
    if (t > kStandCdBreakMs / 1000.0f) {
        return;
    }
    for (int j = 0; j < 6; ++j) {
        const float delay = 0.04f * j;
        const float s = t - delay;
        if (s < 0) continue;
        const float life = 1.15f;
        if (s > life) continue;
        const float f = s / life;
        const float ang = StandCdRand(b.seed, 50 + j) * 6.2832f;
        const float dist = b.r * (0.2f + 0.9f * f) * (0.6f + 0.6f * StandCdRand(b.seed, 60 + j));
        const float x = b.x + std::cos(ang) * dist;
        const float y = b.y + std::sin(ang) * dist - 70.0f * k * s;
        const float size = b.r * (0.9f + 1.6f * f) * (0.8f + 0.4f * StandCdRand(b.seed, 70 + j));
        char path[48];
        wsprintfA(path, "ui/TaintedMonk/pick_smoke_%d.png", j % 3);
        const OverlayImage* puff = FindOverlayImage(path);
        if (!puff) continue;
        const float alpha = 0.85f * (1.0f - f) * (f < 0.1f ? f / 0.1f : 1.0f);
        const float turn = (StandCdRand(b.seed, 80 + j) - 0.5f) * 90.0f * f;
        const float r = turn * 0.0174532925f, co = std::cos(r), si = std::sin(r), h = size * 0.5f;
        const OverlayColor c = {1, 1, 1, alpha};
        auto corner = [&](float dx, float dy, float u, float v) {
            return OverlayPoint{x + dx * co + dy * si, y - dx * si + dy * co, u, v, c};
        };
        const OverlayPoint tl = corner(-h, -h, 0, 0), tr = corner(h, -h, 1, 0);
        const OverlayPoint br = corner(h, h, 1, 1), bl = corner(-h, h, 0, 1);
        if (SwfUiImageQuad(puff, tl, tr, br, bl)) {
            continue;
        }
        OverlayTexturedTriangle(puff->texture, tl, tr, br);
        OverlayTexturedTriangle(puff->texture, tl, br, bl);
    }
    if (!disc) {
        return;
    }
    if (t < 0.07f) {
        const OverlayColor flash = {1.6f, 1.6f, 1.7f, 1};
        OverlayImageRect(disc, b.x - b.r, b.y - b.r, 2 * b.r, 2 * b.r, flash);
        return;
    }
    const float s = t - 0.07f;
    const float alpha = s < 0.75f ? 1.0f : 1.0f - (s - 0.75f) / 0.45f;
    if (alpha <= 0) return;
    const int shards = 9;
    for (int j = 0; j < shards; ++j) {
        const float a0 = (j + (StandCdRand(b.seed, j) - 0.5f) * 0.4f) * 6.2832f / shards;
        const float a1 = (j + 1 + (StandCdRand(b.seed, j + 1) - 0.5f) * 0.4f) * 6.2832f / shards;
        const float am = (a0 + a1) * 0.5f;
        const float inner = 0.12f + 0.15f * StandCdRand(b.seed, 20 + j);
        const float pts[4][2] = {{std::cos(am) * inner, std::sin(am) * inner},
                                 {std::cos(a0), std::sin(a0)},
                                 {std::cos(am) * 1.0f, std::sin(am) * 1.0f},
                                 {std::cos(a1), std::sin(a1)}};
        const float speed = (230.0f + 160.0f * StandCdRand(b.seed, 30 + j)) * k;
        const float vx = std::cos(am) * speed, vy = std::sin(am) * speed - 160.0f * k;
        const float ox = vx * s, oy = vy * s + 900.0f * k * s * s;
        const float spin = (StandCdRand(b.seed, 40 + j) - 0.5f) * 10.0f * s;
        const float co = std::cos(spin), si = std::sin(spin);
        const float gx = (pts[0][0] + pts[1][0] + pts[2][0] + pts[3][0]) * 0.25f;
        const float gy = (pts[0][1] + pts[1][1] + pts[2][1] + pts[3][1]) * 0.25f;
        OverlayPoint q[4];
        for (int m = 0; m < 4; ++m) {
            const float lx = (pts[m][0] - gx) * b.r, ly = (pts[m][1] - gy) * b.r;
            const float px = b.x + gx * b.r + ox + lx * co - ly * si;
            const float py = b.y + gy * b.r + oy + lx * si + ly * co;
            q[m] = {px, py, 0.5f + pts[m][0] * 0.484f, 0.5f + pts[m][1] * 0.484f, {1, 1, 1, alpha}};
        }
        OverlayTexturedTriangle(disc->texture, q[0], q[1], q[2]);
        OverlayTexturedTriangle(disc->texture, q[0], q[2], q[3]);
    }
}

void DrawStandCdPick(int width, int height) {
    StandCdPick& p = g_stand_cd;
    const GameView v = GameViewBox(width, height);
    p.k = kStandCardWidthUnits * HudUnit(v) / kStandCardW * kStandCdScale;
    const float k = p.k;
    const float tray = kStandCdTrayPic * k;
    p.cx = v.x - kStandCdTrayOut * k;
    p.cy = v.y + v.h * 0.5f;
    ClipToGameView(v, height);
    const OverlayColor dim = {0, 0, 0, 0.6f};
    OverlayQuad(v.x, v.y, dim, v.x + v.w, v.y, dim, v.x + v.w, v.y + v.h, dim, v.x, v.y + v.h, dim);
    StandImageTurned(FindOverlayImage("ui/TaintedMonk/pick_disc.png"), p.cx, p.cy, tray, p.angle);
    const OverlayImage* disc = FindOverlayImage("ui/TaintedMonk/pick_cd.png");
    const int front = StandCdFrontDisc();
    for (int i = 0; i < p.count; ++i) {
        if (p.taken[i] || !StandCdDiscShown(i)) continue;
        float x, y, r;
        StandCdDiscSpot(i, &x, &y, &r);
        const float scale = r / (kStandCdDiscPic * 0.5f * k);
        const float lit = 0.32f + 0.68f * StandCdCloseness(i);
        const OverlayColor tint = {lit, lit, lit * 1.04f, 1};
        if (disc) OverlayImageRect(disc, x - r, y - r, 2 * r, 2 * r, tint);
        if (p.symbols[i]) {
            char path[64];
            wsprintfA(path, "ui/TaintedMonk/sym_%s.png", p.symbols[i]);
            const OverlayImage* sym = FindOverlayImage(path);
            const float size = 26.0f * k * scale;
            if (sym) {
                OverlayImageRect(sym, x - size * 0.5f, y - 38.0f * k * scale - size * 0.5f, size, size,
                                 tint);
            }
        }
        DrawStandEngraved(p.names[i], 48, x, y + 28.0f * k * scale, k * scale, 96.0f, true, tint);
    }
    for (int i = 0; i < p.count; ++i) {
        if (p.breaks[i].on) DrawStandCdBreak(p.breaks[i], disc, k);
    }
    const float pk = k / kStandCdScale * kStandCdPlateScale;
    if (p.most_lines <= 0) {
        p.most_lines = 1;
        for (int i = 0; i < p.count; ++i) {
            const int n = DrawStandWrapped(p.descs[i], 0, 0, pk, 272.0f, 19.0f, kStandPlateMaxLines, false);
            if (n > p.most_lines) p.most_lines = n;
        }
    }
    const int most_lines = p.most_lines;
    float plate_h = 64.0f + (most_lines - 1) * 19.0f + 35.0f;
    if (plate_h < kStandCdPlateH) plate_h = kStandCdPlateH;
    const float pw = kStandCdPlateW * pk, ph = plate_h * pk;
    const float px = p.cx + tray * 0.5f + 20.0f * k, py = p.cy - ph * 0.5f;
    const OverlayImage* plate = FindOverlayImage("ui/TaintedMonk/pick_plaque.png");
    StandPlate9(plate, px, py, pw, ph, kStandPlateBorder, pk);
    const int shown = front >= 0 ? front : -1;
    if (shown >= 0) {
        LoadStandLetters(g_stand_engrave, "ui/TaintedMonk/engrave.txt");
        const wchar_t* part = StandPartWord(p.symbols[shown]);
        float name_room = kStandCdNameRight - kStandCdTextLeft;
        if (part) {
            const float word = StandTextWidth(g_stand_engrave, part, 32);
            const float word_x = kStandCdNameRight - word;
            DrawStandEngraved(part, 32, px + word_x * pk, py + kStandCdNameBase * pk, pk, word, false);
            const float sym_x = word_x - 4.0f - kStandCdPartSym;
            DrawStandSymbol(p.symbols[shown], px + sym_x * pk, py + (kStandCdNameBase - 5.0f) * pk,
                              kStandCdPartSym * pk, {1, 1, 1, 1});
            name_room = sym_x - 10.0f - kStandCdTextLeft;
        }
        DrawStandName(p.names[shown], px + kStandCdTextLeft * pk, py + kStandCdNameBase * pk, pk * 0.85f,
                      name_room / 0.85f);
        DrawStandWrapped(p.descs[shown], px + kStandCdTextLeft * pk, py + 64.0f * pk, pk, 272.0f, 19.0f,
                         kStandPlateMaxLines);
        if (p.replaces[shown][0]) {
            const float tx = px, ty = py + ph + kStandCdTagGap * pk;
            StandPlate9(plate, tx, ty, pw, kStandCdTagH * pk, kStandPlateBorder, pk);
            static wchar_t replaces_word[32];
            if (!replaces_word[0]) StandUiText("REAT_STAND_UI_REPLACES", "Replaces", replaces_word, 32);
            const float base = ty + kStandCdTagBase * pk;
            float pen = kStandCdTextLeft;
            const float word = StandTextWidth(g_stand_engrave, replaces_word, 32);
            DrawStandEngraved(replaces_word, 32, tx + pen * pk, base, pk, word, false);
            pen += word + 10.0f;
            DrawStandSymbol(p.symbols[shown], tx + pen * pk, base - 5.0f * pk, kStandCdPartSym * pk,
                              {1, 1, 1, 1});
            pen += kStandCdPartSym + 6.0f;
            DrawStandEngraved(p.replaces[shown], 48, tx + pen * pk, base, pk, kStandCdNameRight - pen, false);
        }
    }
    const int take = g_stand_cd_rules[p.rule].take;
    for (int i = 0; disc && i < take; ++i) {
        const float s = kStandCdPip * pk;
        const float x = px + pw - (kStandPlateBorder + (take - i) * (kStandCdPip + 4.0f) - 4.0f) * pk;
        const float y = py - s - 4.0f * pk;
        const float lit = i < p.taken_count ? 0.3f : 1.0f;
        OverlayImageRect(disc, x, y, s, s, {lit, lit, lit * 1.04f, 1});
    }
}
