struct ErzatAnalogAssets {
    ErzatPix body, mask, needles[21], drums[10], lamps_on, buttons_on, portrait;
    ErzatPix glyphs[2][128];
    char weapon_ids[48][32];
    ErzatPix weapons[48];
    int weapon_count;
    ErzatLayoutEntry layout[128];
    int layout_count;
};
ErzatAnalogAssets* g_erzat_an = nullptr;
int g_erzat_side_page = 0;
unsigned int g_erzat_an_tex[3] = {};
unsigned char* g_erzat_an_out[2] = {};
int g_erzat_an_out_bytes[2] = {};
constexpr int kErzatCaseMax = 200 * 140;
unsigned char g_erzat_case[kErzatCaseMax * 4];
unsigned char g_erzat_side[kErzatGlassMax * 4];
unsigned char g_erzat_main[kErzatGlassMax * 4];

bool ErzatAnalogReady() {
    return g_erzat_an != nullptr;
}

const float* ErzatAL(const char* key, int need = 1) {
    static const float kZero[kErzatLayoutValues] = {};
    if (!g_erzat_an) return kZero;
    for (int i = 0; i < g_erzat_an->layout_count; ++i) {
        if (TextEquals(g_erzat_an->layout[i].key, key) && g_erzat_an->layout[i].n >= need) {
            return g_erzat_an->layout[i].v;
        }
    }
    return kZero;
}

void ErzatLoadAnalog(IWICImagingFactory* factory) {
    auto* a = static_cast<ErzatAnalogAssets*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(ErzatAnalogAssets)));
    if (!a) return;
    char rel[MAX_PATH];
    bool ok = ErzatDecode(factory, "ui/TaintedTinkerer/analog/body.png", &a->body);
    ok = ErzatDecode(factory, "ui/TaintedTinkerer/analog/screen_mask.png", &a->mask) && ok;
    ok = ErzatDecode(factory, "ui/TaintedTinkerer/analog/lamps_on.png", &a->lamps_on) && ok;
    ok = ErzatDecode(factory, "ui/TaintedTinkerer/analog/buttons_on.png", &a->buttons_on) && ok;
    ok = ErzatDecode(factory, "ui/TaintedTinkerer/analog/portrait_atlas.png", &a->portrait) && ok;
    for (int i = 0; i < 21; ++i) {
        wsprintfA(rel, "ui/TaintedTinkerer/analog/needle_%02d.png", i);
        ok = ErzatDecode(factory, rel, &a->needles[i]) && ok;
    }
    for (int i = 0; i < 10; ++i) {
        wsprintfA(rel, "ui/TaintedTinkerer/analog/drum_%d.png", i);
        ok = ErzatDecode(factory, rel, &a->drums[i]) && ok;
    }
    static const char* const kGlyphDirs[2] = {"glyphs", "glyphs_narrow"};
    for (int s = 0; s < 2; ++s) {
        for (int c = 0x20; c < 0x80; ++c) {
            wsprintfA(rel, "ui/TaintedTinkerer/analog/%s/%02x.png", kGlyphDirs[s], c);
            char full[MAX_PATH];
            if (BuildConfigPath(full, sizeof(full), rel) && GetFileAttributesA(full) != INVALID_FILE_ATTRIBUTES) {
                ErzatDecode(factory, rel, &a->glyphs[s][c]);
            }
        }
    }
    char pattern[MAX_PATH];
    if (BuildConfigPath(pattern, sizeof(pattern), "ui/TaintedTinkerer/analog/weapons/*.png")) {
        WIN32_FIND_DATAA found;
        HANDLE search = FindFirstFileA(pattern, &found);
        if (search != INVALID_HANDLE_VALUE) {
            do {
                if (a->weapon_count >= 48 || StringLength(found.cFileName) >= 36) continue;
                char* id = a->weapon_ids[a->weapon_count];
                CopyRuleText(id, 32, found.cFileName);
                for (char* p = id; *p; ++p) if (*p == '.') { *p = 0; break; }
                wsprintfA(rel, "ui/TaintedTinkerer/analog/weapons/%s", found.cFileName);
                if (ErzatDecode(factory, rel, &a->weapons[a->weapon_count])) ++a->weapon_count;
            } while (FindNextFileA(search, &found));
            FindClose(search);
        }
    }
    ErzatParseLayoutFile("ui/TaintedTinkerer/analog/layout.txt", a->layout, 128, &a->layout_count);
    ok = ok && a->layout_count > 0 && a->body.w * a->body.h <= kErzatCaseMax;
    if (ok) {
        g_erzat_an = a;
        Log(kOwner, "erzat analog: pictures loaded");
    } else {
        Log(kOwner, "erzat analog: missing pictures in ui/TaintedTinkerer/analog, using the wrist computer");
    }
}

void ErzatPartFrom(const ErzatPix& src, const char* key) {
    const float* r = ErzatAL(key, 4);
    if (!src.px) return;
    const int x0 = static_cast<int>(r[0]), y0 = static_cast<int>(r[1]);
    const int x1 = static_cast<int>(r[2]), y1 = static_cast<int>(r[3]);
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < src.h && y < g_ecv_h; ++y) {
        for (int x = x0 < 0 ? 0 : x0; x < x1 && x < src.w && x < g_ecv_w; ++x) {
            const unsigned char* s = src.px + (y * src.w + x) * 4;
            if (!s[3]) continue;
            unsigned char* d = g_ecv_px + (y * g_ecv_w + x) * 4;
            const int a = s[3];
            for (int c = 0; c < 3; ++c) d[c] = static_cast<unsigned char>((s[c] * a + d[c] * (255 - a)) / 255);
            if (d[3] < a) d[3] = static_cast<unsigned char>(a);
        }
    }
}

void ErzatWheels(const char* prefix, int value, int digits) {
    char key[24];
    for (int i = digits - 1; i >= 0; --i, value /= 10) {
        wsprintfA(key, "%s_%d", prefix, i);
        ErzatPartFrom(g_erzat_an->drums[value % 10], key);
    }
}

void ErzatTapeName(void* unit) {
    char name[48];
    ErzatReadName(unit, name, sizeof(name));
    const float* tape = ErzatAL("tape", 4);
    const float* rows = ErzatAL("name_rows", 2);
    const int space = static_cast<int>(ErzatAL("space_width")[0]) > 0 ? static_cast<int>(ErzatAL("space_width")[0]) : 3;
    const int room = static_cast<int>(tape[2] - tape[0]) - 2;
    int len = 0;
    while (name[len]) ++len;
    while (len > 0 && name[len - 1] == ' ') --len;
    auto width = [&](int set, int n) {
        int w = 0;
        for (int i = 0; i < n; ++i) {
            const unsigned char c = static_cast<unsigned char>(name[i]);
            const ErzatPix& g = g_erzat_an->glyphs[set][c < 128 ? c : ' '];
            w += (c == ' ' || !g.px) ? space : g.w;
            if (i + 1 < n) w += 1;
        }
        return w;
    };
    int set = 0;
    if (width(0, len) > room) set = 1;
    while (len > 0 && width(set, len) > room) --len;
    int pen = ErzatRound((tape[0] + tape[2]) / 2.0f - width(set, len) / 2.0f);
    for (int i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        const ErzatPix& g = g_erzat_an->glyphs[set][c < 128 ? c : ' '];
        if (c == ' ' || !g.px) {
            pen += space + 1;
            continue;
        }
        ErzatBlit(g, pen, static_cast<int>(rows[0]));
        pen += g.w + 1;
    }
}

void ErzatAnalogCase(void* unit) {
    const ErzatAnalogAssets& a = *g_erzat_an;
    ErzatCanvas(g_erzat_case, a.body.w, a.body.h);
    MemoryCopyBytes(g_erzat_case, a.body.px, a.body.w * a.body.h * 4);
    int life = ReadHealthPlusShield(unit);
    int life_max = ErzatReadInt(unit, kCharacterMaxHealthOffset);
    if (IsShieldOnlyClassUnit(unit)) {
        life = ErzatReadInt(unit, kCharacterShieldOffset);
        life = life < 0 ? 0 : life;
        life_max = life_max * 3 / 4 > 0 ? life_max * 3 / 4 : life;
    }
    const int mana = ErzatReadInt(unit, 0xD18);
    const int max_mana = ErzatReadInt(unit, 0xD1C);
    auto needle = [](int now, int max) {
        float f = max > 0 ? static_cast<float>(now) / max : 0.0f;
        f = f < 0 ? 0 : f > 1 ? 1 : f;
        return ErzatRound(f * 20);
    };
    ErzatPartFrom(a.needles[needle(life, life_max)], "gauge_life");
    ErzatPartFrom(a.needles[needle(mana, max_mana)], "gauge_mana");
    auto clamp = [](int v, int hi) { return v < 0 ? 0 : v > hi ? hi : v; };
    ErzatWheels("drum_life", clamp(life, 99), 2);
    ErzatWheels("drum_mana", clamp(mana, 99), 2);
    ErzatWheels("drum_coin", clamp(ErzatReadCoins(unit), 9999), 4);
    const char* id = CurrentModuleId(unit);
    const bool locked = id && TextEquals(LockedModuleId(unit), id);
    int uses = 0, left = 0;
    if (ModuleUseEntry* use = FindModuleUse(unit, id, false)) {
        uses = use->uses;
        left = use->uses - use->used;
        if (left < 0) left = 0;
    }
    const int lit = (uses <= 0 || locked) ? 8 : (8 * left + uses - 1) / uses;
    char key[24];
    for (int i = 0; i < lit && i < 8; ++i) {
        wsprintfA(key, "lamp_%d", i);
        ErzatPartFrom(a.lamps_on, key);
    }
    ErzatPartFrom(a.buttons_on, g_erzat_side_page == 1 ? "button_1" : "button_0");
    ErzatTapeName(unit);
}

void ErzatSideCat(int w, int h, float seconds) {
    const float* pf = ErzatAL("portrait_frames", 5);
    const int frames = static_cast<int>(pf[0]), cols = static_cast<int>(pf[1]);
    const int cw = static_cast<int>(pf[2]), ch = static_cast<int>(pf[3]);
    if (frames <= 0 || cols <= 0 || !g_erzat_an->portrait.px) return;
    const int f = static_cast<int>(seconds * (pf[4] > 0 ? pf[4] : 12)) % frames;
    ErzatBlit(g_erzat_an->portrait, (w - cw) / 2, (h - ch) / 2, (f % cols) * cw, (f / cols) * ch, cw, ch);
}

void ErzatSideStocks(void* unit) {
    const float* r = ErzatAL("chart", 4);
    const float left = r[0], top = r[1], right = r[2], bottom = r[3];
    for (int gy = static_cast<int>(top); gy <= static_cast<int>(bottom); gy += 7)
        for (int gx = static_cast<int>(left); gx <= static_cast<int>(right); gx += 2) {
            if (gx < 0 || gy < 0 || gx >= g_ecv_w || gy >= g_ecv_h) continue;
            unsigned char* d = g_ecv_px + (gy * g_ecv_w + gx) * 4;
            d[0] = 56; d[1] = 42; d[2] = 8;
        }
    const bool owner = ErzatHasStocks(unit);
    const float base = top + (bottom - top) * 0.7f;
    auto y_of = [&](int v) {
        return v >= 0 ? base - v * (base - top) / 50.0f : base - v * (bottom - base) / 50.0f;
    };
    constexpr int kPoints = 12;
    const int n = owner ? (g_stock_history_count < kPoints ? g_stock_history_count : kPoints) : 0;
    const int first = g_stock_history_count - n;
    for (int i = 1; i < n; ++i) {
        const float xa = left + (right - left) * (i - 1) / (kPoints - 1);
        const float xb = left + (right - left) * i / (kPoints - 1);
        ErzatLine(xa, y_of(g_stock_history[first + i - 1]), xb, y_of(g_stock_history[first + i]));
    }
    char text[40];
    if (owner) {
        long long yen = static_cast<long long>(g_stock_price) * 48150 +
                        (g_stock_price >= 0 ? g_stock_yen_noise : -g_stock_yen_noise);
        const bool negative = yen < 0;
        if (negative) yen = -yen;
        char digits[24];
        int nd = 0;
        do { digits[nd++] = static_cast<char>('0' + yen % 10); yen /= 10; } while (yen > 0 && nd < 20);
        int pos = 0;
        text[pos++] = static_cast<char>(0xA5);
        if (negative) text[pos++] = '-';
        for (int i = nd - 1; i >= 0; --i) {
            text[pos++] = digits[i];
            if (i > 0 && i % 3 == 0) text[pos++] = ',';
        }
        text[pos] = 0;
    } else {
        CopyRuleText(text, sizeof(text), "NO DATA");
    }
    const float* yp = ErzatAL("yen", 2);
    ErzatText(text, 0, yp[0], yp[1]);
}

void ErzatMainScreen(void* unit, float seconds) {
    const ErzatAssets& e = *g_erzat;
    const ErzatAnalogAssets& a = *g_erzat_an;
    auto part = [&](int p, const char* key) {
        const float* at = ErzatAL(key, 2);
        ErzatBlitCentered(e.parts[p], at[0], at[1]);
    };
    for (int t = 0; t < 3; ++t) {
        char key[16];
        wsprintfA(key, "tiles_%d", t);
        part(kPartTile, key);
    }
    part(kPartStarburst, "bonus_star");
    part(kPartPlate, "name_plate");
    const char* id = CurrentModuleId(unit);
    const float* wf = ErzatAL("weapon_frames", 4);
    const int frames = static_cast<int>(wf[0]), cw = static_cast<int>(wf[1]), chh = static_cast<int>(wf[2]);
    for (int i = 0; id && frames > 0 && i < a.weapon_count; ++i) {
        if (!TextEquals(a.weapon_ids[i], id)) continue;
        const int f = static_cast<int>(seconds * (wf[3] > 0 ? wf[3] : 10)) % frames;
        const float* wp = ErzatAL("weapon", 2);
        ErzatBlit(a.weapons[i], ErzatRound(wp[0] - cw / 2.0f), ErzatRound(wp[1] - chh / 2.0f), f * cw, 0, cw, chh);
        break;
    }
    const char* name = "NONE";
    int size = 2;
    for (int i = 0; id && i < e.name_count; ++i) {
        if (TextEquals(e.name_ids[i], id)) {
            name = e.names[i];
            size = e.name_sizes[i];
            break;
        }
    }
    const float* np = ErzatAL("module_name", 2);
    ErzatText(name, size, np[0], np[1]);
    int symbols[12];
    const int count = id ? ModuleUpgradeSymbols(unit, id, symbols, 12) : 0;
    const int first = count > 3 ? (static_cast<int>(seconds / 1.5f) * 3) % count : 0;
    for (int t = 0; t < 3 && t < count; ++t) {
        char key[16];
        wsprintfA(key, "tiles_%d", t);
        const float* tp = ErzatAL(key, 2);
        ErzatIconWithRim(e.upgrades[symbols[(first + t) % count]], tp[0], tp[1]);
    }
    const int all = ModuleAllDamage(unit);
    if (all) {
        char text[12];
        wsprintfA(text, "+%d", all);
        const float* bp = ErzatAL("bonus", 2);
        ErzatText(text, 1, bp[0], bp[1]);
    }
    if (id && TextEquals(LockedModuleId(unit), id)) {
        const float* lp = ErzatAL("lock", 2);
        ErzatIconWithRim(e.upgrades[kSymLock], lp[0], lp[1]);
    }
}

void ErzatAnalogScreen(int which, const unsigned char* src, int w, int h, int scale, float seconds,
                       const char* rect_key) {
    const int bytes = w * scale * h * scale * 4;
    if (g_erzat_an_out_bytes[which] < bytes) {
        if (g_erzat_an_out[which]) HeapFree(GetProcessHeap(), 0, g_erzat_an_out[which]);
        g_erzat_an_out[which] = static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), 0, bytes));
        g_erzat_an_out_bytes[which] = g_erzat_an_out[which] ? bytes : 0;
    }
    if (!g_erzat_an_out[which]) return;
    const float* r = ErzatAL(rect_key, 4);
    ErzatGlassInto(src, w, h, scale, seconds, g_erzat_an->mask, static_cast<int>(r[0]), static_cast<int>(r[1]),
                   g_erzat_an_out[which]);
    ErzatUpload(&g_erzat_an_tex[1 + which], w * scale, h * scale, g_erzat_an_out[which]);
}

void ErzatAnalogPlacement(const GameView& v, int* x, int* y, int* scale) {
    const float* p = ErzatAL("place", 3);
    const float k = v.h / 1080.0f;
    const int s = ErzatRound(p[2] * k);
    *scale = s < 1 ? 1 : s;
    *x = ErzatRound(v.x + p[0] * k);
    *y = ErzatRound(v.y + p[1] * k);
}

void DrawErzatAnalog(void* unit, int width, int height) {
    static void* shown_unit = nullptr;
    static ULONGLONG last_draw = 0;
    const ULONGLONG now = GetTickCount64();
    const bool has_stocks = ErzatHasStocks(unit);
    if (unit != shown_unit || now - last_draw > 500) {
        g_erzat_side_page = has_stocks ? 1 : 0;
    } else if (g_erzat_side_page == 1 && !has_stocks) {
        g_erzat_side_page = 0;
    }
    shown_unit = unit;
    last_draw = now;
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float seconds = (now % 3600000ULL) / 1000.0f;
    int x = 0, y = 0, s = 3;
    ErzatAnalogPlacement(v, &x, &y, &s);
    const float* side = ErzatAL("side_screen", 4);
    const float* main_r = ErzatAL("main_screen", 4);
    const int sw = static_cast<int>(side[2]), sh = static_cast<int>(side[3]);
    const int mw = static_cast<int>(main_r[2]), mh = static_cast<int>(main_r[3]);
    if (sw * sh <= kErzatGlassMax && sw > 0 && sh > 0) {
        ErzatCanvas(g_erzat_side, sw, sh);
        MemoryZeroBytes(g_erzat_side, sw * sh * 4);
        if (g_erzat_side_page == 1) ErzatSideStocks(unit);
        else ErzatSideCat(sw, sh, seconds);
        ErzatAnalogScreen(0, g_erzat_side, sw, sh, s, seconds, "side_screen");
    }
    if (mw * mh <= kErzatGlassMax && mw > 0 && mh > 0) {
        ErzatCanvas(g_erzat_main, mw, mh);
        MemoryZeroBytes(g_erzat_main, mw * mh * 4);
        ErzatMainScreen(unit, seconds);
        ErzatAnalogScreen(1, g_erzat_main, mw, mh, s, seconds, "main_screen");
    }
    ErzatAnalogCase(unit);
    const int cw = g_erzat_an->body.w, ch = g_erzat_an->body.h;
    ErzatUpload(&g_erzat_an_tex[0], cw, ch, g_erzat_case);
    ErzatCanvas(g_erzat_screen, kErzatScreen, kErzatScreen);
    const OverlayColor white = {1, 1, 1, 1};
    const OverlayImage side_img = {"", g_erzat_an_tex[1], sw * s, sh * s, false};
    const OverlayImage main_img = {"", g_erzat_an_tex[2], mw * s, mh * s, false};
    const OverlayImage case_img = {"", g_erzat_an_tex[0], cw, ch, false};
    OverlayImageRect(&side_img, static_cast<float>(x + side[0] * s), static_cast<float>(y + side[1] * s),
                     static_cast<float>(sw * s), static_cast<float>(sh * s), white);
    OverlayImageRect(&main_img, static_cast<float>(x + main_r[0] * s), static_cast<float>(y + main_r[1] * s),
                     static_cast<float>(mw * s), static_cast<float>(mh * s), white);
    OverlayImageRect(&case_img, static_cast<float>(x), static_cast<float>(y), static_cast<float>(cw * s),
                     static_cast<float>(ch * s), white);
    EndShaderLayer();
    LogOnce(&g_logged_erzat_draw, kOwner, "erzat analog: drew the device");
}

bool PollErzatAnalog(int mouse_x, int mouse_y, const GameView& v) {
    int x = 0, y = 0, s = 3;
    ErzatAnalogPlacement(v, &x, &y, &s);
    for (int i = 0; i < 2; ++i) {
        char key[16];
        wsprintfA(key, "button_%d", i);
        const float* r = ErzatAL(key, 4);
        if (mouse_x >= x + r[0] * s && mouse_x < x + r[2] * s && mouse_y >= y + r[1] * s &&
            mouse_y < y + r[3] * s) {
            if (i == 1 && !ErzatHasStocks(g_panel_turn_unit)) return true;
            g_erzat_side_page = i;
            return true;
        }
    }
    return false;
}
