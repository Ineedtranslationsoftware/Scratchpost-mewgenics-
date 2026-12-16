const char* ModuleCodeName(const char* module_id) {
    if (!module_id || !module_id[0]) {
        return nullptr;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "module_code") &&
            TextEquals(g_gimmick_rules[i].passive, module_id)) {
            return g_gimmick_rules[i].args;
        }
    }
    return nullptr;
}

bool ModulePanelVisible() {
    void* unit = g_panel_turn_unit;
    if (!g_setting_module_panel || !unit || !CombatScreenUp() || ErzatDeviceVisible()) {
        return false;
    }
    const char* code = ModuleCodeName(CurrentModuleId(unit));
    return code && code[0];
}

const unsigned char* PanelGlyph(char c) {
    static const unsigned char kLetters[26][7] = {
        {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, {0x1E,0x11,0x1E,0x11,0x11,0x11,0x1E},
        {0x0F,0x10,0x10,0x10,0x10,0x10,0x0F}, {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},
        {0x1F,0x10,0x1E,0x10,0x10,0x10,0x1F}, {0x1F,0x10,0x1E,0x10,0x10,0x10,0x10},
        {0x0F,0x10,0x10,0x13,0x11,0x11,0x0F}, {0x11,0x11,0x11,0x1F,0x11,0x11,0x11},
        {0x1F,0x04,0x04,0x04,0x04,0x04,0x1F}, {0x01,0x01,0x01,0x01,0x01,0x11,0x0E},
        {0x11,0x12,0x1C,0x12,0x11,0x11,0x11}, {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},
        {0x11,0x1B,0x15,0x11,0x11,0x11,0x11}, {0x11,0x19,0x15,0x13,0x11,0x11,0x11},
        {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},
        {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, {0x1E,0x11,0x11,0x1E,0x12,0x11,0x11},
        {0x0F,0x10,0x0E,0x01,0x01,0x11,0x0E}, {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},
        {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, {0x11,0x11,0x11,0x11,0x11,0x0A,0x04},
        {0x11,0x11,0x11,0x11,0x15,0x1B,0x11}, {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11},
        {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F},
    };
    static const unsigned char kSlash[7] = {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
    static const unsigned char kBackslash[7] = {0x10,0x08,0x08,0x04,0x02,0x02,0x01};
    static const unsigned char kColon[7] = {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00};
    static const unsigned char kGreater[7] = {0x10,0x08,0x04,0x02,0x04,0x08,0x10};
    static const unsigned char kOpen[7] = {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E};
    static const unsigned char kClose[7] = {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E};
    static const unsigned char kDot[7] = {0x00,0x00,0x00,0x04,0x00,0x00,0x00};
    static const unsigned char kBlock[7] = {0x1F,0x1F,0x1F,0x1F,0x1F,0x1F,0x1F};
    static const unsigned char kParenOpen[7] = {0x02,0x04,0x08,0x08,0x08,0x04,0x02};
    static const unsigned char kParenClose[7] = {0x08,0x04,0x02,0x02,0x02,0x04,0x08};
    static const unsigned char kBang[7] = {0x04,0x04,0x04,0x04,0x04,0x00,0x04};
    static const unsigned char kPercent[7] = {0x18,0x19,0x02,0x04,0x08,0x13,0x03};
    static const unsigned char kUnderscore[7] = {0x00,0x00,0x00,0x00,0x00,0x00,0x1F};
    static const unsigned char kQuestion[7] = {0x0E,0x11,0x01,0x02,0x04,0x00,0x04};
    static const unsigned char kEquals[7] = {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00};
    static const unsigned char kQuote[7] = {0x04,0x04,0x08,0x00,0x00,0x00,0x00};
    switch (c) {
        case '\\': return kBackslash;
        case ':': return kColon;
        case '>': return kGreater;
        case '[': return kOpen;
        case ']': return kClose;
        case '.': return kDot;
        case '#': return kBlock;
        case '(': return kParenOpen;
        case ')': return kParenClose;
        case '!': return kBang;
        case '%': return kPercent;
        case '_': return kUnderscore;
        case '?': return kQuestion;
        case '=': return kEquals;
        case '\'': return kQuote;
        default: break;
    }
    if (c >= 'a' && c <= 'z') {
        c = static_cast<char>(c - 'a' + 'A');
    }
    if (c >= 'A' && c <= 'Z') {
        return kLetters[c - 'A'];
    }
    if (c == '/') {
        return kSlash;
    }
    return StockGlyph(c);
}

void PanelTextPass(int h, int x, int y, int u, const char* text, float r, float g,
                   float b) {
    const bool clips = SwfUiActive();
    for (const char* c = text; *c; ++c, x += u * 6) {
        const unsigned char* rows = PanelGlyph(*c);
        const int code = static_cast<unsigned char>(*c) - 32;
        if (clips && rows && code > 0 && code < 96 &&
            SwfUiCell("gen/panel_font.png", code, static_cast<float>(x), static_cast<float>(y), 8.0f * u, 8.0f * u,
                      {r, g, b, 1.0f})) {
            continue;
        }
        const int wide = *c == '#' ? u : 0;
        for (int row = 0; rows && row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (rows[row] & (0x10 >> col)) {
                    OverlayRect(h, x + col * u, y + row * u, u + (col == 4 ? wide : 0), u,
                                r, g, b);
                }
            }
        }
    }
}

void PanelText(int h, int x, int y, int u, const char* text, float r, float g,
               float b) {
    const int s = (u + 1) / 2;
    PanelTextPass(h, x + s, y + s, u, text, 0.02f, 0.05f, 0.03f);
    PanelTextPass(h, x, y, u, text, r, g, b);
}

enum PanelSymbol { kSymDamage, kSymHot, kSymZap, kSymElement, kSymMulti,
                   kSymKnock, kSymSpread, kSymLock, kSymIce, kSymWater,
                   kSymGrass, kSymEarth, kSymWind, kSymHoly, kSymGravity,
                   kSymRange, kSymTargets, kSymIgnoreShield, kSymCantMiss,
                   kSymPierce, kSymAim, kSymCrit, kSymIgnoreImmunity,
                   kSymFullForce, kSymBoomerang, kSymCount };
void PanelSymbolPass(int h, int x, int y, int u, int symbol, float r, float g,
                     float b);
void PanelSymbolAt(int h, int x, int y, int u, int symbol, float r, float g,
                   float b) {
    const int s = (u + 1) / 2;
    PanelSymbolPass(h, x + s, y + s, u, symbol, 0.02f, 0.05f, 0.03f);
    PanelSymbolPass(h, x, y, u, symbol, r, g, b);
}

void PanelSymbolPass(int h, int x, int y, int u, int symbol, float r, float g,
                     float b) {
    static const unsigned char kSymbols[kSymCount][7] = {
        {0x08,0x08,0x08,0x7F,0x08,0x08,0x08},
        {0x08,0x14,0x14,0x22,0x49,0x5D,0x3E},
        {0x06,0x0C,0x18,0x3E,0x0C,0x18,0x30},
        {0x08,0x1C,0x3E,0x7F,0x3E,0x1C,0x08},
        {0x41,0x22,0x14,0x08,0x14,0x22,0x41},
        {0x08,0x04,0x7E,0x01,0x7E,0x04,0x08},
        {0x49,0x2A,0x1C,0x7F,0x1C,0x2A,0x49},
        {0x1C,0x22,0x22,0x7F,0x77,0x77,0x7F},
        {0x08,0x2A,0x1C,0x77,0x1C,0x2A,0x08},
        {0x08,0x08,0x1C,0x3E,0x3E,0x3E,0x1C},
        {0x03,0x0E,0x1E,0x3C,0x38,0x50,0x40},
        {0x00,0x08,0x1C,0x1E,0x3F,0x7F,0x7F},
        {0x7C,0x02,0x7C,0x00,0x7E,0x01,0x7E},
        {0x08,0x08,0x3E,0x08,0x08,0x08,0x08},
        {0x08,0x08,0x08,0x3E,0x1C,0x08,0x7F},
        {0x00,0x44,0x42,0x7F,0x42,0x44,0x00},
        {0x63,0x63,0x00,0x00,0x1C,0x1C,0x00},
        {0x7F,0x43,0x45,0x49,0x32,0x14,0x08},
        {0x1C,0x22,0x41,0x49,0x41,0x22,0x1C},
        {0x10,0x14,0x12,0x7F,0x12,0x14,0x10},
        {0x08,0x08,0x00,0x6B,0x00,0x08,0x08},
        {0x1C,0x1C,0x1C,0x08,0x08,0x00,0x08},
        {0x1C,0x23,0x45,0x49,0x51,0x62,0x1C},
        {0x48,0x24,0x12,0x09,0x12,0x24,0x48},
        {0x1E,0x01,0x01,0x21,0x7E,0x20,0x00},
    };
    if (SwfUiCell("gen/panel_symbols.png", symbol, static_cast<float>(x), static_cast<float>(y), 8.0f * u,
                  8.0f * u, {r, g, b, 1.0f})) {
        return;
    }
    for (int row = 0; row < 7; ++row) {
        for (int col = 0; col < 7; ++col) {
            if (kSymbols[symbol][row] & (0x40 >> col)) {
                OverlayRect(h, x + col * u, y + row * u, u, u, r, g, b);
            }
        }
    }
}

int ModuleUpgradeSymbols(void* unit, const char* id, int* symbols, int cap) {
    int count = 0;
    if (ModuleUpgradeEntry* ups = FindModuleUpgrades(unit, id, false)) {
        for (int i = 0; i < ups->count && i < 16; ++i) {
            const ModuleUpgrade& up = ups->upgrades[i];
            const bool fire = ((up.elements[0] >> 2) & 1) != 0;
            const bool zap = ((up.elements[0] >> 1) & 1) != 0;
            const std::uint32_t e0 = up.elements[0];
            const bool own = (e0 & 0x201F8u) != 0;
            const bool other = ((e0 & ~(0x6u | 0x201F8u | (1u << 22))) | up.elements[1]) != 0;
            const int parts[][2] = {
                {up.damage > 0, kSymDamage}, {fire, kSymHot}, {zap, kSymZap},
                {((e0 >> 5) & 1) != 0, kSymIce}, {((e0 >> 3) & 1) != 0, kSymWater},
                {((e0 >> 4) & 1) != 0, kSymGrass}, {((e0 >> 6) & 1) != 0, kSymEarth},
                {((e0 >> 7) & 1) != 0, kSymWind}, {((e0 >> 8) & 1) != 0, kSymHoly},
                {((e0 >> 17) & 1) != 0, kSymGravity},
                {other && !fire && !zap && !own, kSymElement}, {up.hits > 0, kSymMulti},
                {up.knockback > 0, kSymKnock}, {up.aoe > 0, kSymSpread},
                {up.range > 0, kSymRange}, {up.targets > 0, kSymTargets},
                {up.ignore_shield, kSymIgnoreShield}, {up.cant_miss, kSymCantMiss},
                {up.shot_pierce, kSymPierce}, {up.shot_targeted, kSymAim},
                {up.crit > 0, kSymCrit}, {up.ignore_immunity, kSymIgnoreImmunity},
                {up.full_force, kSymFullForce}, {up.shot_boomerang, kSymBoomerang}};
            for (const auto& part : parts) {
                if (part[0] && count < cap) {
                    symbols[count++] = part[1];
                }
            }
        }
    }
    return count;
}

int ModuleAllDamage(void* unit) {
    int all_damage = 0;
    void* key = ReadBattleKey(unit);
    for (const ModuleAllBonus& all : g_module_all_bonus) {
        if (all.character == unit && (!key || !all.grid || all.grid == key)) {
            all_damage = all.damage;
        }
    }
    return all_damage;
}

void DrawModulePanel(int width, int height) {
    void* unit = g_panel_turn_unit;
    const char* id = CurrentModuleId(unit);
    const char* code = ModuleCodeName(id);
    if (!code) {
        return;
    }
    const float gr = 0.25f, gg = 0.95f, gb = 0.25f;
    const float dr = 0.10f, dg = 0.40f, db = 0.12f;
    const GameView v = GameViewBox(width, height);
    const int vh = static_cast<int>(v.h);
    const int u = vh * g_setting_ui_scale / 23000 > 1
                      ? vh * g_setting_ui_scale / 23000
                      : 1;
    const int x0 = static_cast<int>(HudReadoutX(v));
    const int y0 = static_cast<int>(v.y) + vh * 2 / 100;
    const int line = 10 * u;
    char text[48];
    wsprintfA(text, "C:\\>%s", code);
    PanelText(height, x0, y0, u, text, gr, gg, gb);
    if ((GetTickCount64() / 500) % 2 == 0) {
        PanelText(height, x0 + 6 * u * lstrlenA(text), y0, u, "#", gr, gg, gb);
    }
    const bool locked = TextEquals(LockedModuleId(unit), id);
    int uses = 0;
    int left = 0;
    if (ModuleUseEntry* use = FindModuleUse(unit, id, false)) {
        uses = use->uses;
        left = use->uses - use->used;
        if (left < 0) {
            left = 0;
        }
    }
    constexpr int kCells = 8;
    const int full = (uses <= 0 || locked) ? kCells : (kCells * left + uses - 1) / uses;
    char filled[kCells + 1] = {};
    char empty[kCells + 1] = {};
    for (int i = 0; i < full; ++i) {
        filled[i] = '#';
    }
    for (int i = 0; i < kCells - full; ++i) {
        empty[i] = '.';
    }
    const int y1 = y0 + line;
    PanelText(height, x0, y1, u, "[", gr, gg, gb);
    PanelText(height, x0 + 6 * u, y1, u, filled, gr, gg, gb);
    PanelText(height, x0 + 6 * u * (1 + full), y1, u, empty, gr, gg, gb);
    PanelText(height, x0 + 6 * u * (1 + kCells), y1, u, "]", gr, gg, gb);
    const int after_bar = x0 + 6 * u * (kCells + 3);
    if (locked) {
        PanelSymbolAt(height, after_bar, y1, u, kSymLock, gr, gg, gb);
    } else if (uses > 0) {
        wsprintfA(text, "%d/%d", left, uses);
        PanelText(height, after_bar, y1, u, text, gr, gg, gb);
    }
    int symbols[12];
    const int count = ModuleUpgradeSymbols(unit, id, symbols, 12);
    const int all_damage = ModuleAllDamage(unit);
    const int y2 = y1 + line;
    PanelText(height, x0, y2, u, "UPG", gr, gg, gb);
    int x = x0 + 6 * u * 4;
    if (count == 0 && all_damage == 0) {
        PanelText(height, x, y2, u, "NONE", dr, dg, db);
        return;
    }
    for (int i = 0; i < count && i < 8; ++i, x += 8 * u) {
        PanelSymbolAt(height, x, y2, u, symbols[i], gr, gg, gb);
    }
    if (all_damage) {
        wsprintfA(text, "+%d", all_damage);
        PanelText(height, x + 2 * u, y2, u, text, gr, gg, gb);
    }
}
