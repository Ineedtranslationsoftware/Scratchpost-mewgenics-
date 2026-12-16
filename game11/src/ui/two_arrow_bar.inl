constexpr int kMaxOptionBarItems = 12;
struct OptionBarRule {
    char passive[kIdBufSize];
    char label[24];
    int count;
    char options[kMaxOptionBarItems][48];
    char statuses[kMaxOptionBarItems][kIdBufSize];
};
ScratchpostList<OptionBarRule> g_option_bar_rules = {};
int& g_option_bar_count = g_option_bar_rules.count;

struct OptionBarUnitState {
    void* unit;
    void* battle;
    int rule;
    int active;
    int applied_status;
};
constexpr int kMaxOptionBarStates = 64;
OptionBarUnitState g_option_bar_states[kMaxOptionBarStates] = {};
int g_option_bar_state_next = 0;

int SplitOptionBarList(const char* text, char (*out)[48], int cap) {
    if (!text || !text[0] || cap <= 0) return 0;
    int count = 0;
    const char* p = text;
    while (*p && count < cap) {
        while (*p == ',' || *p == ' ') ++p;
        if (!*p) break;
        int n = 0;
        while (*p && *p != ',' && n < 47) out[count][n++] = *p++;
        while (n > 0 && out[count][n - 1] == ' ') --n;
        out[count][n] = 0;
        if (n > 0) ++count;
    }
    return count;
}

int SplitOptionBarIds(const char* text, char (*out)[kIdBufSize], int cap) {
    if (!text || !text[0] || cap <= 0) return 0;
    int count = 0;
    const char* p = text;
    while (*p && count < cap) {
        while (*p == ',' || *p == ' ') ++p;
        if (!*p) break;
        int n = 0;
        while (*p && *p != ',' && n < kIdBufSize - 1) out[count][n++] = *p++;
        while (n > 0 && out[count][n - 1] == ' ') --n;
        out[count][n] = 0;
        ++count;
    }
    return count;
}

void BuildOptionBarRules() {
    g_option_bar_rules.Clear();
    MemoryZeroBytes(g_option_bar_states, sizeof(g_option_bar_states));
    g_option_bar_state_next = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "option_bar") || !rule.passive[0]) continue;
        OptionBarRule out = {};
        CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
        if (!GetRuleArg(rule.args, "label", out.label, sizeof(out.label)) || !out.label[0]) {
            CopyRuleText(out.label, sizeof(out.label), "MODE");
        }
        char buf[512] = {};
        if (GetRuleArg(rule.args, "options", buf, sizeof(buf))) {
            out.count = SplitOptionBarList(buf, out.options, kMaxOptionBarItems);
        }
        char st_buf[512] = {};
        int st_n = 0;
        if (GetRuleArg(rule.args, "statuses", st_buf, sizeof(st_buf))) {
            st_n = SplitOptionBarIds(st_buf, out.statuses, kMaxOptionBarItems);
        }
        if (out.count <= 0) {
            out.count = st_n;
            for (int k = 0; k < out.count; ++k) {
                if (out.statuses[k][0]) CopyRuleText(out.options[k], sizeof(out.options[k]), out.statuses[k]);
                else wsprintfA(out.options[k], "Option %d", k + 1);
            }
        }
        if (out.count > 0) g_option_bar_rules.Push(out);
    }
}

OptionBarUnitState* FindOptionBarState(void* unit, int rule_idx, bool create) {
    if (!unit || rule_idx < 0 || rule_idx >= g_option_bar_count) return nullptr;
    void* battle = ReadBattleKey(unit);
    for (OptionBarUnitState& st : g_option_bar_states) {
        if (st.unit == unit && st.battle == battle && st.rule == rule_idx) return &st;
    }
    if (!create) return nullptr;
    OptionBarUnitState& slot = g_option_bar_states[g_option_bar_state_next];
    g_option_bar_state_next = (g_option_bar_state_next + 1) % kMaxOptionBarStates;
    slot = {unit, battle, rule_idx, 0, -1};
    return &slot;
}

bool OptionBarSelect(void* unit, int rule_idx, int opt_idx) {
    if (!unit || rule_idx < 0 || rule_idx >= g_option_bar_count) return false;
    const OptionBarRule& r = g_option_bar_rules[rule_idx];
    if (opt_idx < 0 || opt_idx >= r.count) return false;
    OptionBarUnitState* st = FindOptionBarState(unit, rule_idx, true);
    if (!st) return false;
    const int old_status = st->applied_status;
    st->active = opt_idx;
    if (old_status >= 0 && old_status < r.count && old_status != opt_idx &&
        r.statuses[old_status][0] && !TextEquals(r.statuses[old_status], "none")) {
        const int have = ReadUnitStatusStacksAny(unit, r.statuses[old_status]);
        if (have > 0 && DispatchVanillaEffect(unit, r.statuses[old_status], -1, unit)) {
            TrackStatusEffect(unit, r.statuses[old_status], -1);
        }
    }
    if (r.statuses[opt_idx][0] && !TextEquals(r.statuses[opt_idx], "none") && !TextEquals(r.statuses[opt_idx], "-")) {
        if (old_status != opt_idx) {
            DispatchStatusThroughChain(unit, r.statuses[opt_idx], 1, unit);
        }
        st->applied_status = opt_idx;
    } else {
        st->applied_status = -1;
    }
    if (g_character_refresh_abilities) g_character_refresh_abilities(unit);
    return true;
}

enum TwoArrowKind : int {
    kTwoArrowNone = 0,
    kTwoArrowOptionBar = 1,
    kTwoArrowSpellDeck = 2,
};

struct TwoArrowItem {
    int kind;
    int a;
    int b;
    char tag[24];
    char label[56];
};

constexpr int kMaxTwoArrowItems = 32;
struct TwoArrowBarState {
    TwoArrowItem items[kMaxTwoArrowItems];
    int count;
    int index;
    float x0, y0, x1, y1;
    float left_x1, right_x0;
    int hover_part;
    int pending_step;
    bool mouse_was_down;
};
TwoArrowBarState g_two_arrow = {};

void TwoArrowPush(TwoArrowBarState& s, int kind, int a, int b, const char* tag, const char* label) {
    if (s.count >= kMaxTwoArrowItems) return;
    TwoArrowItem& it = s.items[s.count++];
    it = {};
    it.kind = kind;
    it.a = a;
    it.b = b;
    if (tag) CopyRuleText(it.tag, sizeof(it.tag), tag);
    if (label) CopyRuleText(it.label, sizeof(it.label), label);
}

void TwoArrowRefreshItems() {
    TwoArrowBarState& s = g_two_arrow;
    s.count = 0;
    if (!CombatScreenUp()) return;
    void* unit = g_panel_turn_unit;
    if (!unit || UnitIsDead(unit)) return;

    for (int r = 0; r < g_option_bar_count; ++r) {
        const OptionBarRule& rule = g_option_bar_rules[r];
        if (!CharacterHasPassive(unit, rule.passive, nullptr)) continue;
        for (int o = 0; o < rule.count; ++o) {
            TwoArrowPush(s, kTwoArrowOptionBar, r, o, rule.label, rule.options[o]);
        }
    }

    int off = 0, vis = 0, tot = 0;
    char lbl[24] = {};
    if (SpellDeckOverflowFor(unit, &off, &vis, &tot, lbl, sizeof(lbl))) {
        char text[56];
        wsprintfA(text, "%d-%d / %d", off + 1, (off + vis <= tot ? off + vis : tot), tot);
        TwoArrowPush(s, kTwoArrowSpellDeck, off, tot, lbl, text);
    }

    if (s.count <= 0) s.index = 0;
    else {
        if (s.index < 0) s.index = 0;
        if (s.index >= s.count) s.index = s.count - 1;
    }
}

bool TwoArrowBarVisible() {
    TwoArrowRefreshItems();
    return g_two_arrow.count > 0;
}

void PollTwoArrowBar(HDC dc) {
    TwoArrowBarState& s = g_two_arrow;
    const bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    const bool clicked = down && !s.mouse_was_down;
    s.mouse_was_down = down;

    TwoArrowRefreshItems();
    if (s.count <= 0) { s.hover_part = 0; return; }
    if (s.pending_step != 0) {
        const int delta = s.pending_step;
        s.pending_step = 0;
        if (s.items[s.index].kind == kTwoArrowSpellDeck) {
            SpellDeckStepOffset(g_panel_turn_unit, delta);
        } else if (s.count > 1) {
            s.index = (s.index + delta + s.count) % s.count;
            if (s.items[s.index].kind == kTwoArrowOptionBar) {
                OptionBarSelect(g_panel_turn_unit, s.items[s.index].a, s.items[s.index].b);
            }
        }
    }

    HWND wnd = dc ? WindowFromDC(dc) : nullptr;
    POINT pt = {};
    s.hover_part = 0;
    if (wnd && s.x1 > s.x0 && s.y1 > s.y0 && GetCursorPos(&pt) && ScreenToClient(wnd, &pt)) {
        const float mx = static_cast<float>(pt.x);
        const float my = static_cast<float>(pt.y);
        if (mx >= s.x0 && mx <= s.x1 && my >= s.y0 && my <= s.y1) {
            if (mx <= s.left_x1) s.hover_part = 1;
            else if (mx >= s.right_x0) s.hover_part = 3;
            else s.hover_part = 2;
        }
    }
    if (clicked && s.hover_part != 0) {
        if (s.hover_part == 1) s.pending_step = -1;
        else if (s.hover_part == 3) s.pending_step = +1;
        else if (s.hover_part == 2 && s.items[s.index].kind == kTwoArrowOptionBar) {
            OptionBarSelect(g_panel_turn_unit, s.items[s.index].a, s.items[s.index].b);
        }
    }
}

const unsigned char* TwoArrowFallbackGlyph(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    static const unsigned char kLetters[26][7] = {
        {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E},
        {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E},
        {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10},
        {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},
        {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0C},
        {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},
        {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11},
        {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},
        {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},
        {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
        {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04},
        {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}, {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11},
        {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F},
    };
    static const unsigned char kColon[7]  = {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00};
    static const unsigned char kSlash[7]  = {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10};
    static const unsigned char kLParen[7] = {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02};
    static const unsigned char kRParen[7] = {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08};
    static const unsigned char kUnderscore[7] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F};
    if (ch >= 'A' && ch <= 'Z') return kLetters[ch - 'A'];
    if (const unsigned char* d = StockGlyph(ch)) return d;
    if (ch == ':') return kColon;
    if (ch == '/') return kSlash;
    if (ch == '(') return kLParen;
    if (ch == ')') return kRParen;
    if (ch == '_') return kUnderscore;
    return nullptr;
}

void DrawTwoArrowFallbackText(float cx, float cy, float px, const char* text, OverlayColor col) {
    if (!text || !text[0]) return;
    int len = 0;
    while (text[len]) ++len;
    const float total_w = static_cast<float>(len) * 6.0f * px;
    float x = cx - total_w * 0.5f;
    const float y0 = cy - 3.5f * px;
    for (int i = 0; i < len; ++i, x += 6.0f * px) {
        const unsigned char* rows = TwoArrowFallbackGlyph(text[i]);
        if (!rows) continue;
        for (int r = 0; r < 7; ++r) {
            for (int c = 0; c < 5; ++c) {
                if (rows[r] & (0x10 >> c)) GradientRect(x + c * px, y0 + r * px, px, px, col, col, col, col);
            }
        }
    }
}

void DrawTwoArrowBar(int width, int height) {
    TwoArrowBarState& s = g_two_arrow;
    if (s.count <= 0 || width <= 0 || height <= 0) return;
    if (s.index < 0 || s.index >= s.count) s.index = 0;
    const TwoArrowItem& it = s.items[s.index];

    const GameView v = GameViewBox(width, height);
    const float bar_h = v.h * 0.044f < 28.0f ? 28.0f : (v.h * 0.044f > 44.0f ? 44.0f : v.h * 0.044f);
    const float arrow_w = bar_h * 1.15f;
    const float center_w = bar_h * 6.8f;
    const float total_w = arrow_w * 2.0f + center_w;
    const float x0 = v.x + (v.w - total_w) * 0.5f;
    const float y0 = v.y + v.h * 0.775f - bar_h;

    s.x0 = x0; s.y0 = y0; s.x1 = x0 + total_w; s.y1 = y0 + bar_h;
    s.left_x1 = x0 + arrow_w; s.right_x0 = x0 + arrow_w + center_w;

    const OverlayColor bg = {0.06f, 0.06f, 0.08f, 0.88f};
    const bool left_hi = s.hover_part == 1;
    const bool mid_hi = s.hover_part == 2 && it.kind == kTwoArrowOptionBar;
    const bool right_hi = s.hover_part == 3;
    const OverlayColor lc = {left_hi ? 0.34f : 0.18f, left_hi ? 0.30f : 0.17f, left_hi ? 0.22f : 0.15f, 0.94f};
    const OverlayColor mc = {mid_hi ? 0.26f : 0.13f, mid_hi ? 0.25f : 0.13f, mid_hi ? 0.20f : 0.14f, 0.94f};
    const OverlayColor rc = {right_hi ? 0.34f : 0.18f, right_hi ? 0.30f : 0.17f, right_hi ? 0.22f : 0.15f, 0.94f};

    GradientRect(x0 - 2.0f, y0 - 2.0f, total_w + 4.0f, bar_h + 4.0f, bg, bg, bg, bg);
    GradientRect(x0, y0, arrow_w - 2.0f, bar_h, lc, lc, lc, lc);
    GradientRect(s.left_x1, y0, center_w, bar_h, mc, mc, mc, mc);
    GradientRect(s.right_x0 + 2.0f, y0, arrow_w - 2.0f, bar_h, rc, rc, rc, rc);

    const OverlayColor arrow_col = {0.98f, 0.94f, 0.80f, 1.0f};
    const float cy = y0 + bar_h * 0.5f;
    const float ah = bar_h * 0.26f;
    const float aw = arrow_w * 0.22f;
    const float lcx = x0 + (arrow_w - 2.0f) * 0.5f;
    const float rcx = s.right_x0 + 2.0f + (arrow_w - 2.0f) * 0.5f;
    OverlayTriangle(lcx - aw, cy, arrow_col, lcx + aw, cy - ah, arrow_col, lcx + aw, cy + ah, arrow_col);
    OverlayTriangle(rcx + aw, cy, arrow_col, rcx - aw, cy - ah, arrow_col, rcx - aw, cy + ah, arrow_col);

    char center_text[96];
    if (it.kind == kTwoArrowSpellDeck) wsprintfA(center_text, "%s: %s", it.tag, it.label);
    else if (s.count > 1) wsprintfA(center_text, "%s: %s (%d/%d)", it.tag, it.label, s.index + 1, s.count);
    else wsprintfA(center_text, "%s: %s", it.tag, it.label);
    const OverlayColor tc = {0.98f, 0.96f, 0.88f, 1.0f};
    const float center_x = s.left_x1 + center_w * 0.5f;
    if (!GameFontText(center_x, cy, bar_h * 0.54f, center_text, tc, true)) {
        DrawTwoArrowFallbackText(center_x, cy, bar_h >= 34.0f ? 2.0f : 1.5f, center_text, tc);
    }
}
