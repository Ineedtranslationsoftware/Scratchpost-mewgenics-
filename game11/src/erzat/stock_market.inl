char g_stock_passive[96] = {};
int g_stock_discount[2] = {0, 0};
bool g_stock_rule = false;

constexpr int kStockHistory = 48;
int g_stock_price = 0;
int g_stock_history[kStockHistory] = {};
int g_stock_history_count = 0;
ULONGLONG g_stock_last_tick = 0;
int g_stock_wild_seconds = 0;
int g_stock_yen_noise = 0;
int g_stock_depression_seconds = 0;
int g_stock_depression_floor = -100;
bool g_stock_owner_turn = false;
ULONG g_stock_seed = 0;
struct StockOwner {
    void* character;
    void* grid;
    int tier;
};
StockOwner g_stock_owners[8] = {};

int StockRandom(int range) {
    if (!g_stock_seed) {
        g_stock_seed = static_cast<ULONG>(GetTickCount64()) | 1u;
    }
    g_stock_seed = g_stock_seed * 1103515245u + 12345u;
    return range > 0 ? static_cast<int>((g_stock_seed >> 16) % static_cast<ULONG>(range)) : 0;
}

void StockStep() {
    int step;
    if (g_stock_depression_seconds > 0) {
        --g_stock_depression_seconds;
        step = g_stock_price > g_stock_depression_floor ? -(20 + StockRandom(21))
                                                        : StockRandom(11) - 5;
    } else if (g_stock_price < -50) {
        step = 6 + StockRandom(10);
    } else if (g_stock_wild_seconds > 0) {
        --g_stock_wild_seconds;
        step = 15 + StockRandom(16);
        const bool toward_zero = StockRandom(10) < 7;
        const bool go_up = g_stock_price < 0 ? toward_zero : !toward_zero;
        if (!go_up) {
            step = -step;
        }
    } else {
        step = StockRandom(17) - 8;
        step -= g_stock_price / 6;
        const int roll = StockRandom(1000);
        if (roll < 10) {
            g_stock_depression_seconds = 6 + StockRandom(5);
            g_stock_depression_floor = -80 - StockRandom(71);
        } else if (roll < 60) {
            g_stock_wild_seconds = 3 + StockRandom(4);
        }
    }
    const int before = g_stock_price;
    g_stock_price += step;
    g_stock_yen_noise = StockRandom(1000);
    if (g_stock_price > 50) g_stock_price = 50;
    if (g_stock_price < -150) g_stock_price = -150;
    if (g_stock_depression_seconds <= 0 && before >= -50 && g_stock_price < -50) {
        g_stock_price = -50;
    }
    if (g_stock_history_count < kStockHistory) {
        g_stock_history[g_stock_history_count++] = g_stock_price;
    } else {
        MemoryCopyBytes(g_stock_history, g_stock_history + 1,
                        sizeof(int) * (kStockHistory - 1));
        g_stock_history[kStockHistory - 1] = g_stock_price;
    }
}

void StockTick() {
    const ULONGLONG now = GetTickCount64();
    if (!g_stock_last_tick) {
        g_stock_last_tick = now;
        return;
    }
    int steps = 0;
    while (now - g_stock_last_tick >= 1000 && steps < 5) {
        g_stock_last_tick += 1000;
        StockStep();
        ++steps;
    }
    if (now - g_stock_last_tick >= 1000) {
        g_stock_last_tick = now;
    }
}

void* StockOwnerNow(int* tier_out) {
    for (StockOwner& owner : g_stock_owners) {
        if (!owner.character) {
            continue;
        }
        void* grid = ReadBattleKey(owner.character);
        if (!grid || grid != owner.grid) {
            owner = {};
            continue;
        }
        if (tier_out) {
            *tier_out = owner.tier;
        }
        return owner.character;
    }
    return nullptr;
}

void RegisterStockOwner(void* character) {
    int level = 1;
    if (!g_stock_rule || !character ||
        !CharacterHasPassive(character, g_stock_passive, &level)) {
        return;
    }
    void* grid = ReadBattleKey(character);
    StockOwner* slot = nullptr;
    for (StockOwner& owner : g_stock_owners) {
        if (owner.character == character) {
            slot = &owner;
            break;
        }
        if (!slot && !owner.character) {
            slot = &owner;
        }
    }
    if (!slot) {
        slot = &g_stock_owners[0];
    }
    slot->character = character;
    slot->grid = grid;
    slot->tier = level >= 2 ? 1 : 0;
}

bool ErzatDeviceVisible();

bool StockTickerVisible() {
    return CombatScreenUp() && g_setting_stock_ticker && g_stock_rule && g_stock_owner_turn &&
           StockOwnerNow(nullptr) != nullptr && !ErzatDeviceVisible();
}

void ApplyStockMana(void* ability) {
    if (!g_stock_rule || !ability) {
        return;
    }
    void* caster = *reinterpret_cast<void* const*>(
        static_cast<const char*>(ability) + 0x10);
    if (!caster) {
        return;
    }
    int tier = -1;
    for (const StockOwner& owner : g_stock_owners) {
        if (owner.character == caster) {
            tier = owner.tier;
            break;
        }
    }
    if (tier < 0) {
        return;
    }
    char* base = static_cast<char*>(ability);
    if (*(base + 0x4B4)) {
        return;
    }
    int* mana = reinterpret_cast<int*>(base + 0x4C);
    if (*mana <= 0) {
        return;
    }
    const int price = g_stock_price < -50 ? -50 : g_stock_price;
    int cost = (*mana * (100 - price) + 50) / 100 - g_stock_discount[tier];
    *mana = cost < 1 ? 1 : cost;
}

const unsigned char* StockGlyph(char c) {
    static const unsigned char kDigits[10][7] = {
        {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
        {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
        {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
        {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
        {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
    };
    static const unsigned char kMinus[7] = {0, 0, 0, 0x1F, 0, 0, 0};
    static const unsigned char kPlus[7] = {0, 0x04, 0x04, 0x1F, 0x04, 0x04, 0};
    static const unsigned char kComma[7] = {0, 0, 0, 0, 0x06, 0x04, 0x08};
    static const unsigned char kYen[7] = {0x11, 0x0A, 0x04, 0x1F, 0x04, 0x1F, 0x04};
    if (c >= '0' && c <= '9') return kDigits[c - '0'];
    switch (c) {
        case '-': return kMinus;
        case '+': return kPlus;
        case ',': return kComma;
        case 'Y': return kYen;
        default: return nullptr;
    }
}

void DrawStockText(int h, int x, int y, int px, const char* text, float r,
                   float g, float b) {
    for (const char* c = text; *c; ++c, x += px * 6) {
        const unsigned char* rows = StockGlyph(*c);
        if (!rows) {
            continue;
        }
        const int code = static_cast<unsigned char>(*c) - 32;
        if (code > 0 && code < 96 &&
            SwfUiCell("gen/stock_font.png", code, static_cast<float>(x), static_cast<float>(y), 8.0f * px,
                      8.0f * px, {r, g, b, 1.0f})) {
            continue;
        }
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (rows[row] & (0x10 >> col)) {
                    OverlayRect(h, x + col * px, y + row * px, px, px, r, g, b);
                }
            }
        }
    }
}

void StockLine(int h, int xa, int ya, int xb, int yb, int t, float r, float g,
               float b) {
    const int dx = xb - xa;
    const int dy = yb - ya;
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;
    int steps = (adx > ady ? adx : ady) / (t > 1 ? t / 2 : 1);
    if (steps < 1) {
        steps = 1;
    }
    for (int i = 0; i <= steps; ++i) {
        const int x = xa + dx * i / steps;
        const int y = ya + dy * i / steps;
        OverlayRect(h, x - t / 2, y - t / 2, t, t, r, g, b);
    }
}

void DrawStockTicker(int width, int height) {
    StockTick();
    constexpr int kPoints = 12;
    const GameView v = GameViewBox(width, height);
    const int vh = static_cast<int>(v.h);
    const int area_w = vh * 26 / 100;
    const int area_h = vh * 22 / 100;
    const int t = vh / 400 > 1 ? vh / 400 : 1;
    const int px = vh / 270 > 1 ? vh / 270 : 1;
    const int x0 = static_cast<int>(v.x + v.w) - area_w - vh / 30;
    const int y0 = static_cast<int>(v.y) + vh / 30;
    const float axis_r = 0.25f, axis_g = 0.95f, axis_b = 0.25f;
    const bool up = g_stock_history_count < 2 ||
                    g_stock_history[g_stock_history_count - 1] >=
                        g_stock_history[g_stock_history_count - 2];
    const float r = up ? 0.25f : 0.95f;
    const float g = up ? 0.95f : 0.12f;
    const float b = up ? 0.25f : 0.12f;
    const int top = y0 + t * 2;
    const int bottom = y0 + area_h - t * 2;
    const int base = top + (bottom - top) * 70 / 100;
    auto y_of = [&](int v) {
        return v >= 0 ? base - v * (base - top) / 50 : base - v * (bottom - base) / 50;
    };
    OverlayRect(height, x0, y_of(0), area_w, t, 0.1f, 0.4f, 0.12f);
    OverlayRect(height, x0, y_of(0), t, y0 + area_h - y_of(0), axis_r, axis_g,
                axis_b);
    OverlayRect(height, x0, y0 + area_h - t, area_w, t, axis_r, axis_g, axis_b);
    const int n = g_stock_history_count < kPoints ? g_stock_history_count : kPoints;
    const int first = g_stock_history_count - n;
    const int spacing = (area_w - t * 4) / (kPoints - 1);
    for (int i = 1; i < n; ++i) {
        const int xa = x0 + t * 2 + (i - 1) * spacing;
        const int xb = x0 + t * 2 + i * spacing;
        StockLine(height, xa, y_of(g_stock_history[first + i - 1]), xb,
                  y_of(g_stock_history[first + i]), t, r, g, b);
    }
    long long yen = static_cast<long long>(g_stock_price) * 48150 +
                    (g_stock_price >= 0 ? g_stock_yen_noise : -g_stock_yen_noise);
    const bool negative = yen < 0;
    if (negative) {
        yen = -yen;
    }
    char digits[24];
    int nd = 0;
    do {
        digits[nd++] = static_cast<char>('0' + yen % 10);
        yen /= 10;
    } while (yen > 0 && nd < 20);
    char text[40];
    int pos = 0;
    text[pos++] = 'Y';
    if (negative) {
        text[pos++] = '-';
    }
    for (int i = nd - 1; i >= 0; --i) {
        text[pos++] = digits[i];
        if (i > 0 && i % 3 == 0) {
            text[pos++] = ',';
        }
    }
    text[pos] = 0;
    DrawStockText(height, x0 + t * 6, y0 + area_h - t * 3 - px * 7, px, text, r, g, b);
}
