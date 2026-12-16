struct ErzatPix {
    unsigned char* px;
    int w, h;
};

constexpr int kErzatLayoutValues = 6;

struct ErzatLayoutEntry {
    char key[32];
    float v[kErzatLayoutValues];
    int n;
};

enum ErzatPart { kPartPorthole, kPartPlate, kPartPlateShort, kPartGaugeFace, kPartCoin,
                 kPartCounter, kPartTile, kPartStarburst, kPartScope, kPartHeart, kPartDrop,
                 kPartShield, kErzatPartCount };

struct ErzatAssets {
    ErzatPix parts[kErzatPartCount];
    ErzatPix needles[21];
    ErzatPix cartridge[2];
    ErzatPix arrow[2];
    ErzatPix font[3][256];
    ErzatPix upgrades[kSymCount];
    char weapon_ids[48][32];
    ErzatPix weapons[48];
    int weapon_count;
    ErzatPix portrait;
    ErzatPix mask;
    ErzatLayoutEntry layout[96];
    int layout_count;
    char name_ids[48][32];
    char names[48][24];
    int name_sizes[48];
    int name_count;
};
ErzatAssets* g_erzat = nullptr;
volatile LONG g_erzat_load_state = 0;
int g_erzat_page = 0;
unsigned int g_erzat_screen_texture = 0;
bool g_erzat_mouse_was_down = false;
volatile LONG g_logged_erzat_ready = 0;
volatile LONG g_logged_erzat_draw = 0;

const char* const kErzatPartFiles[kErzatPartCount] = {
    "porthole", "plate", "plate_short", "gauge_face", "coin", "counter", "tile", "starburst",
    "scope", "heart", "drop", "shield"};

const char* const kErzatSymbolFiles[kSymCount] = {
    "damage", "hot", "zap", "element", "multi", "knock", "spread", "lock", "ice", "water",
    "grass", "earth", "wind", "holy", "gravity", "range", "targets", "ignore_shield",
    "cant_miss", "pierce", "aim", "crit", "ignore_immunity", "full_force", "boomerang"};

constexpr float kErzatBright[3] = {255, 210, 60};
constexpr float kErzatBg[3] = {18, 12, 3};

bool ErzatDecode(IWICImagingFactory* factory, const char* relative, ErzatPix* out) {
    char full[MAX_PATH];
    out->px = nullptr;
    out->w = out->h = 0;
    if (!BuildConfigPath(full, sizeof(full), relative)) {
        return false;
    }
    out->px = DecodePngWith(factory, full, &out->w, &out->h);
    return out->px != nullptr;
}

void ErzatParseLayoutFile(const char* relative, ErzatLayoutEntry* table, int cap, int* count) {
    char path[MAX_PATH];
    if (!BuildConfigPath(path, sizeof(path), relative)) {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    char buf[8192];
    DWORD got = 0;
    ReadFile(file, buf, sizeof(buf) - 1, &got, nullptr);
    CloseHandle(file);
    buf[got] = 0;
    char* line = buf;
    while (*line && *count < cap) {
        char* end = line;
        while (*end && *end != '\n' && *end != '\r') ++end;
        const char saved = *end;
        *end = 0;
        if (*line && *line != '#') {
            ErzatLayoutEntry& e = table[*count];
            int k = 0;
            const char* p = line;
            while (*p && *p != ' ' && k < 31) e.key[k++] = *p++;
            e.key[k] = 0;
            e.n = 0;
            while (*p && e.n < kErzatLayoutValues) {
                while (*p == ' ') ++p;
                if (!*p) break;
                bool neg = false;
                if (*p == '-') { neg = true; ++p; }
                double value = 0;
                while (*p >= '0' && *p <= '9') value = value * 10 + (*p++ - '0');
                if (*p == '.') {
                    ++p;
                    double scale = 0.1;
                    while (*p >= '0' && *p <= '9') { value += (*p++ - '0') * scale; scale *= 0.1; }
                }
                while (*p && *p != ' ') ++p;
                e.v[e.n++] = static_cast<float>(neg ? -value : value);
            }
            ++*count;
        }
        *end = saved;
        line = end;
        while (*line == '\n' || *line == '\r') ++line;
    }
}

void ErzatParseLayout(ErzatAssets* a) {
    ErzatParseLayoutFile("ui/TaintedTinkerer/layout.txt", a->layout, 96, &a->layout_count);
}

void ErzatParseNames(ErzatAssets* a) {
    char path[MAX_PATH];
    if (!BuildConfigPath(path, sizeof(path), "ui/TaintedTinkerer/module_names.txt")) return;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    char buf[4096];
    DWORD got = 0;
    ReadFile(file, buf, sizeof(buf) - 1, &got, nullptr);
    CloseHandle(file);
    buf[got] = 0;
    char* line = buf;
    while (*line && a->name_count < 48) {
        char* end = line;
        while (*end && *end != '\n' && *end != '\r') ++end;
        const char saved = *end;
        *end = 0;
        char* p = line;
        int k = 0;
        char* id = a->name_ids[a->name_count];
        while (*p && *p != ' ' && k < 31) id[k++] = *p++;
        id[k] = 0;
        while (*p == ' ') ++p;
        int size = 0;
        while (*p >= '0' && *p <= '9') size = size * 10 + (*p++ - '0');
        while (*p == ' ') ++p;
        if (id[0] && size >= 11 && size <= 13 && *p) {
            CopyRuleText(a->names[a->name_count], 24, p);
            a->name_sizes[a->name_count] = size - 11;
            ++a->name_count;
        }
        *end = saved;
        line = end;
        while (*line == '\n' || *line == '\r') ++line;
    }
}

const float* ErzatLayout(const char* key, int need = 1) {
    static const float kZero[kErzatLayoutValues] = {};
    if (!g_erzat) return kZero;
    for (int i = 0; i < g_erzat->layout_count; ++i) {
        if (TextEquals(g_erzat->layout[i].key, key) && g_erzat->layout[i].n >= need) {
            return g_erzat->layout[i].v;
        }
    }
    return kZero;
}

void ErzatLoadAnalog(IWICImagingFactory* factory);

DWORD WINAPI ErzatLoadThread(void*) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* factory = nullptr;
    auto* a = static_cast<ErzatAssets*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(ErzatAssets)));
    bool ok = a && SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                              IID_PPV_ARGS(&factory)));
    if (ok) {
        char rel[MAX_PATH];
        for (int i = 0; i < kErzatPartCount; ++i) {
            wsprintfA(rel, "ui/TaintedTinkerer/part_%s.png", kErzatPartFiles[i]);
            ok = ErzatDecode(factory, rel, &a->parts[i]) && ok;
        }
        for (int i = 0; i < 21; ++i) {
            wsprintfA(rel, "ui/TaintedTinkerer/needle_%02d.png", i);
            ok = ErzatDecode(factory, rel, &a->needles[i]) && ok;
        }
        ok = ErzatDecode(factory, "ui/TaintedTinkerer/cartridge_lit.png", &a->cartridge[0]) && ok;
        ok = ErzatDecode(factory, "ui/TaintedTinkerer/cartridge_spent.png", &a->cartridge[1]) && ok;
        ok = ErzatDecode(factory, "ui/TaintedTinkerer/arrow_up.png", &a->arrow[0]) && ok;
        ok = ErzatDecode(factory, "ui/TaintedTinkerer/arrow_down.png", &a->arrow[1]) && ok;
        ok = ErzatDecode(factory, "ui/TaintedTinkerer/portrait_atlas.png", &a->portrait) && ok;
        ok = ErzatDecode(factory, "ui/TaintedTinkerer/screen_mask.png", &a->mask) && ok;
        static const int kSizes[3] = {11, 12, 13};
        for (int s = 0; s < 3; ++s) {
            for (int c = 0x20; c < 256; ++c) {
                wsprintfA(rel, "ui/TaintedTinkerer/font_%d/%02x.png", kSizes[s], c);
                char full[MAX_PATH];
                if (BuildConfigPath(full, sizeof(full), rel) &&
                    GetFileAttributesA(full) != INVALID_FILE_ATTRIBUTES) {
                    ErzatDecode(factory, rel, &a->font[s][c]);
                }
            }
        }
        for (int i = 0; i < kSymCount; ++i) {
            wsprintfA(rel, "ui/TaintedTinkerer/upgrades/%s.png", kErzatSymbolFiles[i]);
            ErzatDecode(factory, rel, &a->upgrades[i]);
        }
        char pattern[MAX_PATH];
        if (BuildConfigPath(pattern, sizeof(pattern), "ui/TaintedTinkerer/weapons/*.png")) {
            WIN32_FIND_DATAA found;
            HANDLE search = FindFirstFileA(pattern, &found);
            if (search != INVALID_HANDLE_VALUE) {
                do {
                    if (a->weapon_count >= 48 || StringLength(found.cFileName) >= 36) continue;
                    char* id = a->weapon_ids[a->weapon_count];
                    CopyRuleText(id, 32, found.cFileName);
                    for (char* p = id; *p; ++p) if (*p == '.') { *p = 0; break; }
                    wsprintfA(rel, "ui/TaintedTinkerer/weapons/%s", found.cFileName);
                    if (ErzatDecode(factory, rel, &a->weapons[a->weapon_count])) ++a->weapon_count;
                } while (FindNextFileA(search, &found));
                FindClose(search);
            }
        }
        ErzatParseLayout(a);
        ErzatParseNames(a);
        ok = ok && a->layout_count > 0;
        if (ok && g_setting_erzat_analog) ErzatLoadAnalog(factory);
    }
    if (factory) factory->Release();
    if (init == S_OK || init == S_FALSE) CoUninitialize();
    if (ok) {
        g_erzat = a;
        InterlockedExchange(&g_erzat_load_state, 2);
        Log(kOwner, "erzat device: pictures loaded");
    } else {
        InterlockedExchange(&g_erzat_load_state, 3);
        Log(kOwner, "erzat device: missing pictures in ui/TaintedTinkerer, using the classic panel");
    }
    return 0;
}

bool ErzatAssetsReady() {
    const LONG state = InterlockedCompareExchange(&g_erzat_load_state, 0, 0);
    if (state == 2) return true;
    if (state == 0 && InterlockedCompareExchange(&g_erzat_load_state, 1, 0) == 0) {
        HANDLE thread = CreateThread(nullptr, 0, ErzatLoadThread, nullptr, 0, nullptr);
        if (thread) CloseHandle(thread); else InterlockedExchange(&g_erzat_load_state, 3);
    }
    return false;
}

bool ErzatDeviceVisible() {
    void* unit = g_panel_turn_unit;
    return g_setting_erzat_device && unit && CombatScreenUp() && IsShieldOnlyClassUnit(unit) &&
           ErzatAssetsReady();
}

bool ErzatHasStocks(void* unit) {
    return g_stock_rule && unit && StockOwnerNow(nullptr) == unit;
}

int ErzatReadInt(void* unit, int offset) {
    const char* p = static_cast<const char*>(unit) + offset;
    return IsReadableAddress(p, 4) ? *reinterpret_cast<const int*>(p) : 0;
}

void ErzatReadName(void* unit, char* out, int cap) {
    out[0] = 0;
    const char* base = static_cast<const char*>(unit) + 0x290;
    if (!IsReadableAddress(base, 0x20)) return;
    const unsigned long long size = *reinterpret_cast<const unsigned long long*>(base + 0x10);
    const unsigned long long capacity = *reinterpret_cast<const unsigned long long*>(base + 0x18);
    const wchar_t* text = capacity > 7 ? *reinterpret_cast<const wchar_t* const*>(base)
                                       : reinterpret_cast<const wchar_t*>(base);
    if (size == 0 || size > 40 || !IsReadableAddress(text, size * 2)) return;
    int n = 0;
    for (unsigned long long i = 0; i < size && n < cap - 1; ++i) {
        wchar_t c = text[i];
        if (c >= 'a' && c <= 'z') c = static_cast<wchar_t>(c - 'a' + 'A');
        const bool have = c < 256 && g_erzat && g_erzat->font[2][c].px;
        out[n++] = have ? static_cast<char>(c) : ' ';
    }
    out[n] = 0;
}

int ErzatReadCoins(void* unit) {
    const char* flag = static_cast<const char*>(unit) + 0xC94;
    if (!IsReadableAddress(flag, 1) || *flag == 0) {
        return ErzatReadInt(unit, 0xC90);
    }
    auto* exe = reinterpret_cast<const char*>(GetModuleHandleA(nullptr));
    const char* slot = exe + 0x13C7560;
    if (!IsReadableAddress(slot, 8)) return 0;
    const char* purse = *reinterpret_cast<const char* const*>(slot);
    return purse && IsReadableAddress(purse + 0x148, 4) ? *reinterpret_cast<const int*>(purse + 0x148) : 0;
}

constexpr int kErzatScreen = 85;
unsigned char g_erzat_screen[kErzatScreen * kErzatScreen * 4];
unsigned char* g_ecv_px = g_erzat_screen;
int g_ecv_w = kErzatScreen, g_ecv_h = kErzatScreen;

void ErzatCanvas(unsigned char* px, int w, int h) {
    g_ecv_px = px;
    g_ecv_w = w;
    g_ecv_h = h;
}

int ErzatRound(float v) {
    const float f = std::floor(v);
    const float d = v - f;
    if (d > 0.5f) return static_cast<int>(f) + 1;
    if (d < 0.5f) return static_cast<int>(f);
    const int i = static_cast<int>(f);
    return (i % 2 == 0) ? i : i + 1;
}

void ErzatBlit(const ErzatPix& p, int x, int y, int sx = 0, int sy = 0, int w = -1, int h = -1,
               float dim = 1.0f) {
    if (!p.px) return;
    if (w < 0) w = p.w;
    if (h < 0) h = p.h;
    for (int j = 0; j < h; ++j) {
        const int ty = y + j;
        if (ty < 0 || ty >= g_ecv_h) continue;
        for (int i = 0; i < w; ++i) {
            const int tx = x + i;
            if (tx < 0 || tx >= g_ecv_w) continue;
            const unsigned char* s = p.px + ((sy + j) * p.w + (sx + i)) * 4;
            if (!s[3]) continue;
            unsigned char* d = g_ecv_px + (ty * g_ecv_w + tx) * 4;
            const int a = s[3];
            for (int c = 0; c < 3; ++c) {
                d[c] = static_cast<unsigned char>((s[c] * dim * a + d[c] * (255 - a)) / 255);
            }
        }
    }
}

void ErzatBlitCentered(const ErzatPix& p, float cx, float cy) {
    ErzatBlit(p, ErzatRound(cx - p.w / 2.0f), ErzatRound(cy - p.h / 2.0f));
}

void ErzatText(const char* text, int size, float x, float cy, int align = 0) {
    if (!g_erzat || !text) return;
    const ErzatPix* glyphs[48];
    int n = 0;
    int width = 0;
    const int height = 11 + size;
    for (const unsigned char* c = reinterpret_cast<const unsigned char*>(text); *c && n < 48; ++c) {
        const ErzatPix* g = &g_erzat->font[size][*c];
        glyphs[n++] = g;
        width += (*c == ' ' || !g->px) ? (height + 2) / 4 : g->w;
    }
    if (!n) return;
    width += n - 1;
    const int left = align == 1   ? ErzatRound(x - width)
                     : align == 2 ? ErzatRound(x)
                                  : ErzatRound(x - width / 2.0f);
    const int top = ErzatRound(cy - height / 2.0f);
    for (int pass = 0; pass < 2; ++pass) {
        int pen = left;
        for (int i = 0; i < n; ++i) {
            const ErzatPix* g = glyphs[i];
            const unsigned char ch = static_cast<unsigned char>(text[i]);
            if (ch == ' ' || !g->px) {
                pen += (height + 2) / 4 + 1;
                continue;
            }
            if (pass == 0) {
                for (int j = 0; j < g->h; ++j)
                    for (int k = 0; k < g->w; ++k) {
                        if (!g->px[(j * g->w + k) * 4 + 3]) continue;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx) {
                                const int tx = pen + k + dx, ty = top + j + dy;
                                if (tx < 0 || ty < 0 || tx >= g_ecv_w || ty >= g_ecv_h) continue;
                                unsigned char* d = g_ecv_px + (ty * g_ecv_w + tx) * 4;
                                d[0] = d[1] = d[2] = 0;
                            }
                    }
            } else {
                ErzatBlit(*g, pen, top);
            }
            pen += g->w + 1;
        }
    }
}

void ErzatPlot(int x, int y, float a) {
    if (x < 0 || y < 0 || x >= g_ecv_w || y >= g_ecv_h || a <= 0) return;
    unsigned char* d = g_ecv_px + (y * g_ecv_w + x) * 4;
    if (a > 1) a = 1;
    for (int c = 0; c < 3; ++c) d[c] = static_cast<unsigned char>(kErzatBright[c] * a + d[c] * (1 - a));
}

void ErzatLine(float x0, float y0, float x1, float y1) {
    const bool steep = std::fabs(y1 - y0) > std::fabs(x1 - x0);
    if (steep) { float t = x0; x0 = y0; y0 = t; t = x1; x1 = y1; y1 = t; }
    if (x0 > x1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    const float dx = x1 - x0;
    const float gradient = dx == 0 ? 1 : (y1 - y0) / dx;
    float y = y0;
    for (int x = static_cast<int>(std::floor(x0)); x <= static_cast<int>(std::ceil(x1)); ++x) {
        const float f = y - std::floor(y);
        const int yi = static_cast<int>(std::floor(y));
        if (steep) { ErzatPlot(yi, x, 1 - f); ErzatPlot(yi + 1, x, f); }
        else { ErzatPlot(x, yi, 1 - f); ErzatPlot(x, yi + 1, f); }
        y += gradient;
    }
}

void ErzatIconWithRim(const ErzatPix& icon, float cx, float cy) {
    if (!icon.px) return;
    const int x0 = ErzatRound(cx - icon.w / 2.0f), y0 = ErzatRound(cy - icon.h / 2.0f);
    for (int j = 0; j < icon.h; ++j)
        for (int k = 0; k < icon.w; ++k) {
            if (!icon.px[(j * icon.w + k) * 4 + 3]) continue;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int tx = x0 + k + dx, ty = y0 + j + dy;
                    if (tx < 0 || ty < 0 || tx >= g_ecv_w || ty >= g_ecv_h) continue;
                    unsigned char* d = g_ecv_px + (ty * g_ecv_w + tx) * 4;
                    d[0] = d[1] = d[2] = 0;
                }
        }
    ErzatBlitCentered(icon, cx, cy);
}

const ErzatPix* ErzatWeapon(const char* module_id) {
    if (!g_erzat || !module_id) return nullptr;
    for (int i = 0; i < g_erzat->weapon_count; ++i) {
        if (TextEquals(g_erzat->weapon_ids[i], module_id)) return &g_erzat->weapons[i];
    }
    return nullptr;
}

void ErzatPart(int part, const char* key) {
    const float* at = ErzatLayout(key, 2);
    ErzatBlitCentered(g_erzat->parts[part], at[0], at[1]);
}

void ErzatPageStats(void* unit, float seconds) {
    const ErzatAssets& a = *g_erzat;
    const float* pf = ErzatLayout("portrait_frames", 5);
    const int frames = static_cast<int>(pf[0]), cols = static_cast<int>(pf[1]);
    const int cw = static_cast<int>(pf[2]), ch = static_cast<int>(pf[3]);
    if (frames > 0 && cols > 0 && a.portrait.px) {
        const int f = static_cast<int>(seconds * (pf[4] > 0 ? pf[4] : 12)) % frames;
        const float* at = ErzatLayout("portrait", 2);
        ErzatBlit(a.portrait, ErzatRound(at[0] - cw / 2.0f), ErzatRound(at[1] - ch / 2.0f),
                  (f % cols) * cw, (f / cols) * ch, cw, ch);
    }
    ErzatPart(kPartPorthole, "porthole");
    ErzatPart(kPartPlate, "name_plate");
    char name[48];
    ErzatReadName(unit, name, sizeof(name));
    const float* at = ErzatLayout("name", 2);
    ErzatText(name, 2, at[0], at[1]);
    int life = ReadHealthPlusShield(unit);
    int life_max = ErzatReadInt(unit, kCharacterMaxHealthOffset);
    int life_part = kPartHeart;
    if (IsShieldOnlyClassUnit(unit)) {
        life = ErzatReadInt(unit, kCharacterShieldOffset);
        life = life < 0 ? 0 : life;
        life_max = life_max * 3 / 4 > 0 ? life_max * 3 / 4 : life;
        life_part = kPartShield;
    }
    const int mana = ErzatReadInt(unit, 0xD18);
    const int max_mana = ErzatReadInt(unit, 0xD1C);
    const struct { const char* gauge; const char* icon; const char* value; int part, now, max; } gauges[2] = {
        {"gauge_hp", "hp_icon", "hp_value", life_part, life, life_max},
        {"gauge_mp", "mp_icon", "mp_value", kPartDrop, mana, max_mana}};
    for (const auto& g : gauges) {
        float frac = g.max > 0 ? static_cast<float>(g.now) / g.max : 0.0f;
        frac = frac < 0 ? 0 : frac > 1 ? 1 : frac;
        ErzatPart(kPartGaugeFace, g.gauge);
        const float* gp = ErzatLayout(g.gauge, 2);
        ErzatBlitCentered(a.needles[ErzatRound(frac * 20)], gp[0], gp[1]);
        ErzatPart(g.part, g.icon);
        char text[16];
        wsprintfA(text, "%d", g.now);
        const float* vp = ErzatLayout(g.value, 2);
        int width = 0;
        for (const char* c = text; *c; ++c) width += a.font[0][static_cast<unsigned char>(*c)].w + 1;
        ErzatText(text, 0, vp[0] + width / 2.0f, vp[1]);
    }
    ErzatPart(kPartCoin, "coin");
    ErzatPart(kPartCounter, "counter");
    char coins[8];
    int value = ErzatReadCoins(unit);
    value = value < 0 ? 0 : value > 9999 ? 9999 : value;
    wsprintfA(coins, "%04d", value);
    for (int i = 0; i < 4; ++i) {
        char key[24];
        wsprintfA(key, "counter_digits_%d", i);
        const float* dp = ErzatLayout(key, 2);
        const char digit[2] = {coins[i], 0};
        ErzatText(digit, 1, dp[0], dp[1]);
    }
}

void ErzatPageItems(void* unit, float seconds) {
    const ErzatAssets& a = *g_erzat;
    ErzatPart(kPartPlate, "module_plate");
    for (int t = 0; t < 3; ++t) {
        char key[16];
        wsprintfA(key, "tiles_%d", t);
        ErzatPart(kPartTile, key);
    }
    ErzatPart(kPartStarburst, "bonus_star");
    const char* id = CurrentModuleId(unit);
    if (const ErzatPix* weapon = ErzatWeapon(id)) {
        const float* wp = ErzatLayout("weapon", 2);
        ErzatBlitCentered(*weapon, wp[0], wp[1]);
    }
    const char* name = "NONE";
    int size = 2;
    for (int i = 0; id && i < a.name_count; ++i) {
        if (TextEquals(a.name_ids[i], id)) {
            name = a.names[i];
            size = a.name_sizes[i];
            break;
        }
    }
    const float* np = ErzatLayout("module_name", 2);
    ErzatText(name, size, np[0], np[1]);
    const bool locked = id && TextEquals(LockedModuleId(unit), id);
    int uses = 0, left = 0;
    if (ModuleUseEntry* use = FindModuleUse(unit, id, false)) {
        uses = use->uses;
        left = use->uses - use->used;
        if (left < 0) left = 0;
    }
    const float* cp = ErzatLayout("cartridges", 2);
    const int slots = static_cast<int>(ErzatLayout("cartridge_slots")[0]);
    const float step = ErzatLayout("cartridge_step")[0];
    const int full = (uses <= 0 || locked) ? slots : (slots * left + uses - 1) / uses;
    for (int i = 0; i < slots; ++i) {
        ErzatBlitCentered(a.cartridge[i < full ? 0 : 1], cp[0] + i * step, cp[1]);
    }
    const float* up = ErzatLayout("uses_right", 2);
    if (locked) {
        ErzatBlitCentered(a.upgrades[kSymLock], up[0] - 5, up[1]);
    } else if (uses > 0) {
        char text[16];
        wsprintfA(text, "%d/%d", left, uses);
        ErzatText(text, 1, up[0], up[1], 1);
    }
    int symbols[12];
    const int count = id ? ModuleUpgradeSymbols(unit, id, symbols, 12) : 0;
    const int first = count > 3 ? (static_cast<int>(seconds / 1.5f) * 3) % count : 0;
    for (int t = 0; t < 3 && t < count; ++t) {
        char key[16];
        wsprintfA(key, "tiles_%d", t);
        const float* tp = ErzatLayout(key, 2);
        ErzatIconWithRim(a.upgrades[symbols[(first + t) % count]], tp[0], tp[1]);
    }
    const int all = ModuleAllDamage(unit);
    if (all) {
        char text[12];
        wsprintfA(text, "+%d", all);
        const float* bp = ErzatLayout("bonus", 2);
        ErzatText(text, 1, bp[0], bp[1]);
    }
}

void ErzatPageData(void* unit) {
    const ErzatAssets& a = *g_erzat;
    ErzatPart(kPartScope, "scope");
    const bool owner = g_stock_rule && StockOwnerNow(nullptr) == unit;
    const float* sc = ErzatLayout("scope", 2);
    const float* r = ErzatLayout("scope_inner", 4);
    const float left = sc[0] + r[0], top = sc[1] + r[1], right = sc[0] + r[2], bottom = sc[1] + r[3];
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
        const bool up = g_stock_history_count < 2 ||
                        g_stock_history[g_stock_history_count - 1] >= g_stock_history[g_stock_history_count - 2];
        const float* ap = ErzatLayout("arrow", 2);
        ErzatBlitCentered(a.arrow[up ? 0 : 1], ap[0], ap[1]);
    } else {
        CopyRuleText(text, sizeof(text), "NO DATA");
    }
    ErzatPart(kPartPlateShort, "yen_plate");
    const float* yp = ErzatLayout("yen", 2);
    ErzatText(text, 2, yp[0], yp[1]);
}

void ErzatBlur(float* img, float* tmp, int w, int h, float sigma) {
    int r = static_cast<int>(sigma + 0.5f);
    if (r < 1) r = 1;
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {
            for (int c = 0; c < 3; ++c) {
                float sum = 0;
                for (int x = -r; x <= r; ++x) sum += img[(y * w + (x < 0 ? 0 : x >= w ? w - 1 : x)) * 3 + c];
                for (int x = 0; x < w; ++x) {
                    tmp[(y * w + x) * 3 + c] = sum / (2 * r + 1);
                    const int add = x + r + 1 >= w ? w - 1 : x + r + 1;
                    const int sub = x - r < 0 ? 0 : x - r;
                    sum += img[(y * w + add) * 3 + c] - img[(y * w + sub) * 3 + c];
                }
            }
        }
        for (int x = 0; x < w; ++x) {
            for (int c = 0; c < 3; ++c) {
                float sum = 0;
                for (int y = -r; y <= r; ++y) sum += tmp[((y < 0 ? 0 : y >= h ? h - 1 : y) * w + x) * 3 + c];
                for (int y = 0; y < h; ++y) {
                    img[(y * w + x) * 3 + c] = sum / (2 * r + 1);
                    const int add = y + r + 1 >= h ? h - 1 : y + r + 1;
                    const int sub = y - r < 0 ? 0 : y - r;
                    sum += tmp[(add * w + x) * 3 + c] - tmp[(sub * w + x) * 3 + c];
                }
            }
        }
    }
}

unsigned char* g_erzat_out = nullptr;
float* g_erzat_glow = nullptr;
int g_erzat_out_scale = 0;
constexpr int kErzatGlassMax = 128 * 128;

void ErzatGlassInto(const unsigned char* src, int w, int h, int scale, float seconds,
                    const ErzatPix& mask, int mask_x, int mask_y, unsigned char* out) {
    if (!g_erzat_glow) {
        g_erzat_glow = static_cast<float*>(
            HeapAlloc(GetProcessHeap(), 0, sizeof(float) * kErzatGlassMax * 3 * 3));
    }
    if (!out || !g_erzat_glow || w * h > kErzatGlassMax) return;
    const int W = w * scale, H = h * scale;
    float* glow = g_erzat_glow;
    float* wide = glow + kErzatGlassMax * 3;
    float* tmp = wide + kErzatGlassMax * 3;
    for (int i = 0; i < w * h; ++i) {
        const unsigned char* s = src + i * 4;
        const int lum = s[0] > s[1] ? (s[0] > s[2] ? s[0] : s[2]) : (s[1] > s[2] ? s[1] : s[2]);
        float k = (lum - 150) / 80.0f;
        k = k < 0 ? 0 : k > 1 ? 1 : k;
        for (int c = 0; c < 3; ++c) glow[i * 3 + c] = wide[i * 3 + c] = s[c] * k;
    }
    ErzatBlur(glow, tmp, w, h, 1.6f);
    ErzatBlur(wide, tmp, w, h, 5.0f);
    const float band_at = std::fmod(seconds * 0.25f, 1.4f) * 2 - 1.2f;
    const float edge = 7.0f * scale;
    for (int y = 0; y < H; ++y) {
        const float ny = (y + 0.5f) / H * 2 - 1;
        const float band = 0.06f * std::exp(-((ny - band_at) * (ny - band_at)) / 0.02f) * 0.35f;
        const float scan = (y % scale) == scale - 1 ? 0.72f : 1.0f;
        float sy = (y + 0.5f) / scale - 0.5f;
        sy = sy < 0 ? 0 : sy > h - 1 ? h - 1 : sy;
        const int y0 = static_cast<int>(sy);
        const int y1 = y0 + 1 < h ? y0 + 1 : y0;
        const float fy = sy - y0;
        const float shade_y = y / edge > 1 ? 1 : y / edge;
        for (int x = 0; x < W; ++x) {
            const float nx = (x + 0.5f) / W * 2 - 1;
            float vig = 1.08f - 0.35f * std::pow(nx * nx + ny * ny, 1.4f);
            vig = vig < 0.45f ? 0.45f : vig > 1 ? 1 : vig;
            float shade = shade_y * (x / (edge * 0.8f) > 1 ? 1 : x / (edge * 0.8f));
            shade = 0.35f + 0.65f * std::pow(shade, 0.7f);
            float sx = (x + 0.5f) / scale - 0.5f;
            sx = sx < 0 ? 0 : sx > w - 1 ? w - 1 : sx;
            const int x0 = static_cast<int>(sx);
            const int x1 = x0 + 1 < w ? x0 + 1 : x0;
            const float fx = sx - x0;
            const unsigned char* a = src + ((y / scale) * w + x / scale) * 4;
            unsigned char* o = out + (y * W + x) * 4;
            for (int c = 0; c < 3; ++c) {
                auto bil = [&](const float* m) {
                    const float t = m[(y0 * w + x0) * 3 + c] * (1 - fx) + m[(y0 * w + x1) * 3 + c] * fx;
                    const float b = m[(y1 * w + x0) * 3 + c] * (1 - fx) + m[(y1 * w + x1) * 3 + c] * fx;
                    return t * (1 - fy) + b * fy;
                };
                float v = kErzatBg[c] + a[c] * 0.92f + bil(glow) * 0.9f + bil(wide) * 0.45f;
                v *= scan;
                v *= vig;
                v += kErzatBright[c] * band;
                v *= shade;
                o[c] = static_cast<unsigned char>(v < 0 ? 0 : v > 255 ? 255 : v);
            }
            int mx = mask_x + x / scale, my = mask_y + y / scale;
            o[3] = (mask.px && mx < mask.w && my < mask.h) ? mask.px[(my * mask.w + mx) * 4] : 255;
        }
    }
}

void ErzatGlass(int scale, float seconds) {
    const int W = kErzatScreen * scale;
    if (g_erzat_out_scale != scale) {
        if (g_erzat_out) HeapFree(GetProcessHeap(), 0, g_erzat_out);
        g_erzat_out = static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), 0, W * W * 4));
        g_erzat_out_scale = scale;
    }
    const float* sr = ErzatLayout("screen_rect", 4);
    ErzatGlassInto(g_erzat_screen, kErzatScreen, kErzatScreen, scale, seconds, g_erzat->mask,
                   static_cast<int>(sr[0]), static_cast<int>(sr[1]), g_erzat_out);
}

void ErzatUpload(unsigned int* texture, int w, int h, const unsigned char* px) {
    int saved_texture = 0, saved_alignment = 4, saved_row_length = 0, saved_unpack = 0;
    g_gl.get_integerv(kGlTextureBinding2D, &saved_texture);
    g_gl.get_integerv(0x0CF5, &saved_alignment);
    g_gl.get_integerv(0x0CF2, &saved_row_length);
    g_gl.get_integerv(0x88EF, &saved_unpack);
    g_sh.bind_buffer(0x88EC, 0);
    g_sh.pixel_storei(0x0CF5, 4);
    g_sh.pixel_storei(0x0CF2, 0);
    if (!*texture) {
        g_sh.gen_textures(1, texture);
    }
    g_sh.bind_texture(kGlTexture2D, *texture);
    g_sh.tex_image_2d(kGlTexture2D, 0, 0x8058, w, h, 0, 0x1908, 0x1401, px);
    g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2600);
    g_sh.tex_parameteri(kGlTexture2D, 0x2800, 0x2600);
    g_sh.tex_parameteri(kGlTexture2D, 0x2802, 0x812F);
    g_sh.tex_parameteri(kGlTexture2D, 0x2803, 0x812F);
    GlStep("erzat: screen upload");
    g_sh.bind_texture(kGlTexture2D, static_cast<unsigned int>(saved_texture));
    g_sh.pixel_storei(0x0CF5, saved_alignment);
    g_sh.pixel_storei(0x0CF2, saved_row_length);
    g_sh.bind_buffer(0x88EC, static_cast<unsigned int>(saved_unpack));
}

void ErzatUploadScreen(int W) {
    ErzatUpload(&g_erzat_screen_texture, W, W, g_erzat_out);
}

void ErzatPlacement(const GameView& v, int* x, int* y, int* scale) {
    const float* p = ErzatLayout("place", 3);
    const float k = v.h / 1080.0f;
    int s = ErzatRound(p[2] * k);
    *scale = s < 1 ? 1 : s;
    *x = ErzatRound(v.x + p[0] * k);
    *y = ErzatRound(v.y + p[1] * k);
}

void ErzatReloadLayoutIfChanged() {
    static ULONGLONG last_check = 0;
    static FILETIME last_write = {};
    const ULONGLONG now = GetTickCount64();
    if (now - last_check < 1000) return;
    last_check = now;
    char path[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!BuildConfigPath(path, sizeof(path), "ui/TaintedTinkerer/layout.txt") ||
        !GetFileAttributesExA(path, GetFileExInfoStandard, &info)) {
        return;
    }
    if (last_write.dwLowDateTime == 0 && last_write.dwHighDateTime == 0) {
        last_write = info.ftLastWriteTime;
        return;
    }
    if (CompareFileTime(&info.ftLastWriteTime, &last_write) != 0) {
        last_write = info.ftLastWriteTime;
        g_erzat->layout_count = 0;
        ErzatParseLayout(g_erzat);
        Log(kOwner, "erzat device: layout.txt reloaded");
    }
}

bool ErzatAnalogReady();
void DrawErzatAnalog(void* unit, int width, int height);

void DrawErzatDevice(int width, int height) {
    void* unit = g_panel_turn_unit;
    if (!g_erzat || !unit) {
        return;
    }
    if (ErzatAnalogReady()) {
        DrawErzatAnalog(unit, width, height);
        return;
    }
    ErzatReloadLayoutIfChanged();
    static void* shown_unit = nullptr;
    static ULONGLONG last_draw = 0;
    const ULONGLONG now = GetTickCount64();
    const bool has_stocks = ErzatHasStocks(unit);
    if (unit != shown_unit || now - last_draw > 500) {
        g_erzat_page = has_stocks ? 2 : 0;
    } else if (g_erzat_page == 2 && !has_stocks) {
        g_erzat_page = 0;
    }
    shown_unit = unit;
    last_draw = now;
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float seconds = (now % 3600000ULL) / 1000.0f;
    ErzatCanvas(g_erzat_screen, kErzatScreen, kErzatScreen);
    MemoryZeroBytes(g_erzat_screen, sizeof(g_erzat_screen));
    if (g_erzat_page == 0) ErzatPageStats(unit, seconds);
    else if (g_erzat_page == 1) ErzatPageItems(unit, seconds);
    else ErzatPageData(unit);
    int x = 0, y = 0, s = 3;
    ErzatPlacement(v, &x, &y, &s);
    ErzatGlass(s, seconds);
    const int W = kErzatScreen * s;
    ErzatUploadScreen(W);
    const float* sr = ErzatLayout("screen_rect", 4);
    const float* ds = ErzatLayout("device_size", 2);
    const OverlayImage screen = {"", g_erzat_screen_texture, W, W, false};
    const OverlayColor white = {1, 1, 1, 1};
    OverlayImageRect(&screen, static_cast<float>(x + sr[0] * s), static_cast<float>(y + sr[1] * s),
                     static_cast<float>(W), static_cast<float>(W), white);
    static const char* const kDevice[3] = {"ui/TaintedTinkerer/device_stats.png", "ui/TaintedTinkerer/device_items.png",
                                           "ui/TaintedTinkerer/device_data.png"};
    OverlayImageRect(FindOverlayImage(kDevice[g_erzat_page]), static_cast<float>(x),
                     static_cast<float>(y), ds[0] * s, ds[1] * s, white);
    OverlayImageRect(FindOverlayImage("ui/TaintedTinkerer/glass.png"), static_cast<float>(x),
                     static_cast<float>(y), ds[0] * s, ds[1] * s, white);
    EndShaderLayer();
    LogOnce(&g_logged_erzat_draw, kOwner, "erzat device: drew the device");
}

bool PollErzatAnalog(int mouse_x, int mouse_y, const GameView& v);

void PollErzatDevice(HDC dc) {
    const bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    const bool pressed = down && !g_erzat_mouse_was_down;
    g_erzat_mouse_was_down = down;
    if (!pressed || !ErzatDeviceVisible()) return;
    HWND window = WindowFromDC(dc);
    RECT client = {};
    POINT mouse = {};
    if (!window || !GetClientRect(window, &client) || !GetCursorPos(&mouse) ||
        !ScreenToClient(window, &mouse)) {
        return;
    }
    const GameView v = GameViewBox(client.right - client.left, client.bottom - client.top);
    if (ErzatAnalogReady()) {
        PollErzatAnalog(mouse.x, mouse.y, v);
        return;
    }
    int x = 0, y = 0, s = 3;
    ErzatPlacement(v, &x, &y, &s);
    static const char* const kDots[3] = {"dot_stats", "dot_items", "dot_data"};
    for (int i = 0; i < 3; ++i) {
        const float* r = ErzatLayout(kDots[i], 4);
        if (mouse.x >= x + r[0] * s && mouse.x < x + r[2] * s && mouse.y >= y + r[1] * s &&
            mouse.y < y + r[3] * s) {
            if (i == 2 && !ErzatHasStocks(g_panel_turn_unit)) return;
            g_erzat_page = i;
            return;
        }
    }
}
