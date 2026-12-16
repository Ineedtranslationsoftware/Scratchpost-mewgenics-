enum class ScourgeSource { Weather, Status, Health };
struct ScourgeSignal { ScourgeSource source; char id[64]; int bpm; };
ScourgeSignal g_scourge_signals[32] = {};
int g_scourge_signal_count = 0;
bool g_scourge_monitor_enabled = true;

void BuildScourgeSignals() {
    g_scourge_signal_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& r = g_gimmick_rules[i];
        if (!TextEquals(r.type, "scourge_signal")) continue;
        ScourgeSignal f = {};
        if (TextEquals(r.passive, "weather")) f.source = ScourgeSource::Weather;
        else if (TextEquals(r.passive, "status")) f.source = ScourgeSource::Status;
        else if (TextEquals(r.passive, "health")) f.source = ScourgeSource::Health;
        else continue;
        GetRuleArg(r.args, "id", f.id, sizeof(f.id));
        if (!f.id[0] && f.source != ScourgeSource::Health) continue;
        f.bpm = RuleArgInt(r.args, "bpm", 0);
        if (f.bpm <= 0) continue;
        if (f.bpm > 30) f.bpm = 30;
        if (g_scourge_signal_count == _countof(g_scourge_signals)) break;
        g_scourge_signals[g_scourge_signal_count++] = f;
    }
    BuildScourgeGauges();
}

constexpr int kScourgeBoxes = 2;
constexpr int kScourgePicks = 15;
constexpr int kScourgeSquare = 9;
constexpr int kScourgeForehead = 4, kScourgeFace = 7;
constexpr int kScourgeHeadSplit = 23;
constexpr int kScourgeTraceW = 90;
struct ScourgeMonitor {
    void* owner; long long cat_id; int battle;
    int action;
    int hp, max_hp, bpm, bleed, toxin;
    int shield, pain, food, heat, parasites;
    bool thirsty;
    int blood, water, awake;
    int stats[3], stat_mod[3], live[kInjurySlots]; ULONGLONG next_sample;
    float ox[3], oy, k;
    CardUiRect boxes[kScourgeBoxes];
    int focus, hover;
    int hover_box;
    int pressed_zone, pressed_slot;
    int pressed_box; ULONGLONG pressed_at;
    int target[kScourgePicks], choice[kScourgePicks];
    int kept; ULONGLONG kept_until;
    bool scars, alert;
    unsigned char trace[kSwTraceW * kSwTraceH];
    int trace_x, trace_y; float trace_wait, beat; ULONGLONG trace_at;
    float breath;
};
ScourgeMonitor g_scourge = {};
ULONGLONG g_scourge_clock = 0;
ULONGLONG ScourgeNow() { return g_scourge_clock ? g_scourge_clock : GetTickCount64(); }
constexpr int kScourgeClose = 0, kScourgeMode = 1, kScourgeRetain = 16;
constexpr ULONGLONG kScourgeKeptMs = 1100, kScourgePressMs = 120;
const char* const kScourgeZones[] = {"BODY", "PAWS", "ARMS", "THORAX", "FOREHEAD", "THIGHS", "ABDOMEN", "FACE", "ANKLES"};
const char* const kScourgeWounds[] = {"Broken Paw", "Torn Tendon", "Broken Rib", "Concussion",
    "Disfigured", "Broken Leg", "Jinxed", "Immolated", "Exsanguinated", "Poisoned", "Cursed",
    "Radiated"};
const char* const kScourgeAlerts[] = {"VITAL SIGNS\nCRITICAL", "TERMINATION\nIMMINENT", "SEEK MEDICAL\nATTENTION"};
const int kSocketSlot[] = {6, 7, 10, 8, 9, 11};
int ScourgePick(int slot) {
    static constexpr int picks[] = {1, 8, 3, 4, 7, 5, 9, 10, 12, 13, 11, 14};
    return slot >= 0 && slot < _countof(picks) ? picks[slot] : 6;
}
bool ScourgeCritical(int hp, int max_hp) { return hp > 0 && max_hp > 0 && hp <= max_hp / 4; }
constexpr float kScourgeBreathCalm = 16, kScourgeBreathFast = 60;
float ScourgeBreathRate(const ScourgeMonitor& m) {
    const float left = m.max_hp > 0 ? std::fmax(0.f, std::fmin(1.f, static_cast<float>(m.hp) / m.max_hp)) : 1.f;
    return kScourgeBreathFast - (kScourgeBreathFast - kScourgeBreathCalm) * left;
}
void ScourgeDerive(ScourgeMonitor& m) {
    auto share = [&m](int n) {
        n = m.max_hp > 0 ? n * 100 / m.max_hp : 0;
        return n < 0 ? 0 : n > 100 ? 100 : n;
    };
    const int health = share(m.hp);
    m.blood = share(m.hp - m.bleed - m.toxin);
    m.water = m.thirsty ? health : 100;
    int comfort = m.heat >= 37 ? (41 - m.heat) * 25 : (m.heat - 30) * 100 / 7;
    comfort = comfort < 0 ? 0 : comfort > 100 ? 100 : comfort;
    m.awake = (health + m.blood + m.water + m.food + 100 - share(m.pain) + comfort) / 6;
}

CardUiRect ScourgeWindowBox(const ScourgeMonitor& m, const SwBox& b) {
    return {m.ox[b.side] + b.x * m.k, m.oy + b.y * m.k, b.w * m.k, b.h * m.k};
}
float ScourgeHeadSplitY(const ScourgeMonitor& m, const SwLimb& head) {
    const float s = m.k * 3;
    return m.oy + std::floor((head.box.y + head.box.h / 2) * m.k - head.middle.h * s / 2 + .5f) + kScourgeHeadSplit * s;
}
int ScourgeHitZone(const ScourgeMonitor& m, int x, int y) {
    if (m.k <= 0) return 0;
    for (const SwLimb& limb : kSwLimbs)
        if (ScourgeWindowBox(m, limb.hover).Contains(static_cast<float>(x), static_cast<float>(y)))
            return limb.zone == kScourgeForehead && y >= ScourgeHeadSplitY(m, limb) ? kScourgeFace : limb.zone;
    return 0;
}
WNDPROC g_scourge_prev = nullptr;

void OpenScourgeMonitor(void* unit) {
    if (!g_scourge_monitor_enabled || !unit || unit != g_panel_turn_unit || !CombatScreenUp()) return;
    void* cat = ShieldUnitCatData(unit);
    const TempInjuryRule* r = TempInjuryRuleForCat(cat);
    if (!r || !TextEquals(r->cls, "TarnishedFighter")) return;
    char path[MAX_PATH];
    if (!BuildConfigPath(path, sizeof(path), "ui/TarnishedFighter/monitor.png") ||
        GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) return;
    g_scourge = {};
    g_scourge.owner = unit;
    g_scourge.cat_id = TempInjuryCatId(cat);
    g_scourge.battle = g_temp_injury_battle;
    g_scourge.action = g_scourge.hover_box = g_scourge.pressed_slot = g_scourge.pressed_box = g_scourge.kept = -1;
    g_scourge.trace_y = kSwTraceH / 2;
    g_scourge.food = kScourgeFed;
    g_scourge.heat = 37;
    for (int& i : g_scourge.target) i = -1;
}

void* ScourgeLiveCat() {
    const ScourgeMonitor& m = g_scourge;
    if (!m.owner || !m.cat_id || m.battle != g_temp_injury_battle || !CombatScreenUp() ||
        m.owner != g_panel_turn_unit || UnitIsDead(g_panel_turn_unit)) return nullptr;
    void* cat = ShieldUnitCatData(g_panel_turn_unit);
    return TempInjuryCatId(cat) == m.cat_id ? cat : nullptr;
}

bool ScourgeMonitorVisible() { return g_scourge.owner != nullptr; }

void SampleScourgeMonitor() {
    ScourgeMonitor& m = g_scourge;
    const ULONGLONG now = GetTickCount64();
    if (now < m.next_sample) return;
    m.next_sample = now + 100;
    m.hp = ReadCurrentHealth(m.owner); m.max_hp = ReadMaxHealth(m.owner);
    int total = 0;
    for (int i = 0; i < g_scourge_signal_count; ++i) {
        const ScourgeSignal& f = g_scourge_signals[i];
        int pulse = 0;
        if (f.source == ScourgeSource::Weather) pulse = WeatherIsOn(m.owner, f.id) ? f.bpm : 0;
        else if (f.source == ScourgeSource::Status) pulse = ReadStatusStacks(m.owner, f.id) > 0 ? f.bpm : 0;
        else if (m.max_hp > 0 && m.hp >= 0 && m.hp < m.max_hp)
            pulse = static_cast<int>((m.max_hp - m.hp) * static_cast<double>(f.bpm) / m.max_hp + 0.5);
        total += pulse;
    }
    m.bpm = 72 + (total > 30 ? 30 : total);
    if (!g_scourge_panels) return;
    m.bleed = ReadStatusStacks(m.owner, "Bleed"); m.toxin = ReadStatusStacks(m.owner, "Poison");
    const int all = ReadStatusStacks(m.owner, "AllStatsUp");
    const char* mods[] = {"StrengthUp", "ConstitutionUp", "IntelligenceUp"};
    for (int j = 0; j < 3; ++j) m.stat_mod[j] = all + ReadStatusStacks(m.owner, mods[j]);
    void* cat = ShieldUnitCatData(m.owner);
    if (cat && IsReadableAddress(static_cast<char*>(cat) + kCatDataBaseStatsOffset, 7 * sizeof(int))) {
        if (const int* stats = CatBaseStats(cat)) { m.stats[0] = stats[0]; m.stats[1] = stats[2]; m.stats[2] = stats[3]; }
    }
    m.shield = ReadHealthPlusShield(m.owner) - m.hp;
    if (m.shield < 0) m.shield = 0;
    const ScourgeBody* body = ScourgeBodyOf(m.owner, false);
    m.pain = body ? body->hurt + body->hurt_before : 0;
    m.food = body ? body->food : kScourgeFed;
    m.heat = ScourgeTemperature(m.owner);
    m.thirsty = ScourgeThirstyHere();
    m.parasites = g_scourge_infection[0] ? ReadStatusStacks(m.owner, g_scourge_infection) : 0;
    ScourgeDerive(m);
}

float ScourgeHeartHeight(float t) {
    const int n = _countof(kSwHeart);
    const float first = kSwHeart[0].time, last = kSwHeart[n - 1].time;
    while (t > last) t -= last - first;
    while (t < first) t += last - first;
    int i = 0;
    while (i < n - 2 && t > kSwHeart[i + 1].time) ++i;
    const SwKey& a = kSwHeart[i];
    const SwKey& b = kSwHeart[i + 1];
    const float span = b.time - a.time, u = span > 0 ? (t - a.time) / span : 0, u2 = u * u, u3 = u2 * u;
    return (2 * u3 - 3 * u2 + 1) * a.value + (u3 - 2 * u2 + u) * a.out * span +
           (-2 * u3 + 3 * u2) * b.value + (u3 - u2) * b.in * span;
}

void AdvanceScourgeTrace(ScourgeMonitor& m, float seconds) {
    const int width = g_scourge_panels ? kSwTraceW : kScourgeTraceW;
    const float rate = m.bpm / 60.f;
    m.beat += seconds * rate;
    if (m.beat > 1) m.beat = (m.beat > 1.2f ? 1.2f : m.beat) - 1;
    m.trace_wait += seconds;
    if (m.trace_wait > .1f) m.trace_wait = .1f;
    auto glow = [&m, width](int x, int y) {
        if (x < 0 || x >= width || y < 0 || y >= kSwTraceH) return;
        unsigned char& p = m.trace[y * kSwTraceW + x];
        if (p < 50) p = 50;
    };
    while (m.trace_wait > .028f) {
        m.trace_x = (m.trace_x + 1) % width;
        const float height = ScourgeHeartHeight(m.beat - (m.trace_wait - .028f) * rate);
        int to = static_cast<int>(std::floor((height + 1) * .5f * (kSwTraceH - 1) + .5f));
        to = to < 0 ? 0 : to >= kSwTraceH ? kSwTraceH - 1 : to;
        const int low = to < m.trace_y ? to : m.trace_y, high = to < m.trace_y ? m.trace_y : to;
        for (int y = low; y <= high; ++y) {
            m.trace[y * kSwTraceW + m.trace_x] = 255;
            glow(m.trace_x, y + 1); glow(m.trace_x, y - 1); glow(m.trace_x + 1, y); glow(m.trace_x - 1, y);
        }
        for (unsigned char& p : m.trace) p = static_cast<unsigned char>(p * .985f);
        m.trace_y = to;
        m.trace_wait -= .028f;
    }
}

void ScourgePoint(int x, int y) {
    ScourgeMonitor& m = g_scourge;
    m.hover = ScourgeHitZone(m, x, y);
    for (int g = 0; g < 6 && !m.hover && m.k > 0; ++g)
        if (ScourgeWindowBox(m, kSwSockets[g].box).Contains(static_cast<float>(x), static_cast<float>(y)))
            m.hover = kScourgeSquare + g;
    m.hover_box = -1;
    for (int i = 0; i < kScourgeBoxes; ++i)
        if (m.boxes[i].w > 0 && m.boxes[i].Contains(static_cast<float>(x), static_cast<float>(y))) m.hover_box = i;
}

LRESULT CALLBACK ScourgeWndProc(HWND window, UINT msg, WPARAM w, LPARAM l) {
    ScourgeMonitor& m = g_scourge;
    if (!m.owner) return CallWindowProcW(g_scourge_prev, window, msg, w, l);
    const bool busy = m.kept_until != 0;
    switch (msg) {
        case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_LBUTTONUP: {
            ScourgePoint(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)));
            if (msg == WM_MOUSEMOVE || busy) return 0;
            const int slot = m.hover ? m.target[m.hover] : -1;
            if (msg == WM_LBUTTONUP) {
                if (m.pressed_zone && m.hover == m.pressed_zone && slot >= 0 && slot == m.pressed_slot)
                    m.action = kScourgeRetain + slot;
                m.pressed_zone = 0;
                m.pressed_slot = -1;
            } else if (m.hover_box >= 0) {
                m.action = m.pressed_box = m.hover_box;
                m.pressed_at = ScourgeNow();
            } else if (m.hover) {
                m.focus = m.hover;
                m.pressed_zone = slot >= 0 ? m.hover : 0;
                m.pressed_slot = slot;
            }
            return 0;
        }
        case WM_MOUSEWHEEL: case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: {
            const int z = m.hover ? m.hover : m.focus;
            if (z && !busy) {
                m.choice[z] += msg == WM_MOUSEWHEEL && GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1;
                m.focus = z;
                m.pressed_zone = 0;
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (w == VK_ESCAPE) m.action = kScourgeClose;
            return 0;
        case WM_KEYUP: case WM_CHAR:
            return 0;
        default:
            if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) return 0;
            break;
    }
    return CallWindowProcW(g_scourge_prev, window, msg, w, l);
}

void PollScourgeMonitor(HDC dc) {
    ScourgeMonitor& m = g_scourge;
    if (!m.owner) return;
    void* cat = ScourgeLiveCat();
    if (!cat || m.action == kScourgeClose) { m = {}; return; }
    HWND window = WindowFromDC(dc);
    if (!g_scourge_prev && window) g_scourge_prev = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ScourgeWndProc)));
    if (!g_scourge_prev) { m = {}; return; }
    POINT mouse = {};
    if (window && GetCursorPos(&mouse) && ScreenToClient(window, &mouse)) ScourgePoint(mouse.x, mouse.y);
    const int action = m.action;
    m.action = -1;
    if (m.kept_until) {
        if (GetTickCount64() < m.kept_until) return;
        m.kept = -1;
        m.kept_until = 0;
    }
    if (action == kScourgeMode) m.scars = !m.scars;
    TempInjuryCat* e = FindTempInjuryCat(m.cat_id);
    const int* counts = TempInjuryCounts(cat);
    const bool battle = e && counts && e->battle == m.battle;
    const int slot = action - kScourgeRetain;
    if (battle && slot >= 0 && slot < kInjurySlots && KeepBattleInjury(*e, slot, counts[slot])) {
        TempInjuryLog("kept one battle injury, slot", m.cat_id, slot);
        m.kept = slot;
        m.kept_until = GetTickCount64() + kScourgeKeptMs;
        m.focus = ScourgePick(slot);
    }
}

void DrawScourgeFace(const GameView& v, const int* available, const TempInjuryCat* e) {
    ScourgeMonitor& m = g_scourge;
    const float fit = std::fmin(v.w / 1920.f, v.h / 1080.f) * std::fmin(1.f, g_setting_ui_scale / 100.f);
    float s = std::floor(fit * 3 + .001f);
    if (s < 1) s = 1;
    const float k = s / 3;
    m.k = k;
    m.ox[0] = std::floor(v.x);
    m.ox[1] = std::floor(v.x + v.w / 2) - 320 * s;
    m.ox[2] = std::floor(v.x + v.w) - 640 * s;
    m.oy = std::floor(v.y + (v.h - 360 * s) / 2);
    const OverlayImage* atlas = FindOverlayImage("ui/TarnishedFighter/monitor.png");
    const OverlayImage* font = FindOverlayImage("ui/TarnishedFighter/font.png");
    const OverlayImage* icons = FindOverlayImage("ui/TarnishedFighter/sockets.png");
    const OverlayColor white{1, 1, 1, 1}, black{0, 0, 0, 1}, green{.184f, .878f, .506f, 1},
        amber{1, .75f, .39f, 1}, rust{.76f, .34f, .16f, 1}, scar{.48f, .42f, .58f, 1}, scar_lit{.68f, .60f, .82f, 1};
    auto color = [](const SwColor& c) { return OverlayColor{c.r, c.g, c.b, c.a}; };
    const OverlayColor ink = color(kSwInk), ink_alert = color(kSwInkAlert);
    const ULONGLONG now = ScourgeNow();
    const bool blink = std::sin(now * .02) > 0;
    const bool kept = m.kept_until != 0 && m.kept >= 0;
    auto snap = [](float a) { return std::floor(a + .5f); };

    auto part = [&](const SwBox& b, const SwCell& c, float px, float py, float pw, float ph, OverlayColor tint, bool flip) {
        const float x = m.ox[b.side] + snap((b.x + b.w / 2) * k - c.w * s / 2);
        const float y = m.oy + snap((b.y + b.h / 2) * k - c.h * s / 2);
        if (atlas && pw > 0 && ph > 0) {
            const float u0 = flip ? c.x + c.w - px : c.x + px, u1 = flip ? u0 - pw : u0 + pw;
            OverlayImagePart(atlas, u0 / kSwAtlasW, (c.y + py) / kSwAtlasH, u1 / kSwAtlasW, (c.y + py + ph) / kSwAtlasH,
                             x + px * s, y + py * s, pw * s, ph * s, tint);
        }
        return CardUiRect{x, y, c.w * s, c.h * s};
    };
    auto cell = [&](const SwBox& b, const SwCell& c, OverlayColor tint, bool flip = false) {
        return part(b, c, 0, 0, c.w, c.h, tint, flip);
    };
    auto fill_right = [&](const SwBox& b, const SwCell& c, float amount) {
        part(b, c, 0, 0, snap(std::fmax(0.f, std::fmin(1.f, amount)) * c.w), c.h, white, false);
    };
    auto fill_up = [&](const SwBox& b, const SwCell& c, float amount, bool flip = false) {
        const float rows = snap(std::fmax(0.f, std::fmin(1.f, amount)) * c.h);
        part(b, c, 0, c.h - rows, c.w, rows, white, flip);
    };

    const float f = std::fmax(1.f, snap(kSwFontSize * k));
    auto glyph = [](char ch) -> const SwGlyph& { return kSwGlyphs[(ch >= 32 && ch <= 126 ? ch : '?') - 32]; };
    auto measure = [&](const char* from, const char* to) {
        float w = 0;
        for (; from < to; ++from) w += glyph(*from).advance * f;
        return w;
    };
    auto put = [&](float x, float y, const char* from, const char* to, OverlayColor c) {
        for (; font && from < to; ++from) {
            const SwGlyph& g = glyph(*from);
            const int i = static_cast<int>(&g - kSwGlyphs);
            const float u = (i % 16) * 8.f, t = (i / 16) * 8.f;
            if (g.w > 0) OverlayImagePart(font, u / font->width, t / font->height, (u + g.w) / font->width,
                                          (t + g.h) / font->height, x + g.bx * f, y - g.by * f, g.w * f, g.h * f, c);
            x += g.advance * f;
        }
    };
    auto text = [&](const SwText& t, const char* str, OverlayColor c, int strip = -1) {
        if (!str || !*str) return;
        int lines = 1;
        for (const char* p = str; *p; ++p) lines += *p == '\n';
        const float step = t.step * k, rise = kSwFontAscent * f, drop = kSwFontDescent * f;
        const float bx = m.ox[t.box.side] + t.box.x * k, by = m.oy + t.box.y * k, bw = t.box.w * k, bh = t.box.h * k;
        float base = t.valign == 0 ? by + rise : t.valign == 2 ? by + bh - drop - step * (lines - 1)
                                               : by + (bh - (rise + drop + step * (lines - 1))) / 2 + rise;
        for (const char* p = str;; base += step) {
            const char* end = p;
            while (*end && *end != '\n') ++end;
            const float width = measure(p, end);
            const float x = snap(t.halign == 0 ? bx : t.halign == 1 ? bx + (bw - width) / 2 : bx + bw - width);
            if (strip >= 0) CardRect(x - 2 * f, snap(base) - 6 * f, width + 3 * f, 9 * f, black);
            if (strip != 0) put(x, snap(base), p, end, c);
            if (!*end) break;
            p = end + 1;
        }
    };
    auto readout = [&](const SwText& t, const char* str, bool alarm = false) {
        if (!alarm || blink) text(t, str, alarm ? ink_alert : ink);
    };
    auto frame = [&](const CardUiRect& r, OverlayColor c) {
        CardRect(r.x, r.y, r.w, s, c); CardRect(r.x, r.y + r.h - s, r.w, s, c);
        CardRect(r.x, r.y + s, s, r.h - 2 * s, c); CardRect(r.x + r.w - s, r.y + s, s, r.h - 2 * s, c);
    };
    auto over = [&](int box) { return !kept && m.hover_box == box; };
    auto button_tint = [&](const SwButton& b, int box) {
        return color(m.pressed_box == box && now - m.pressed_at < kScourgePressMs ? b.down : over(box) ? b.over : b.normal);
    };
    char line[96];
    auto number = [&](const char* fmt, int a, int b = 0) { wsprintfA(line, fmt, a, b); return line; };

    if (atlas) OverlayImagePart(atlas, swc::veil.x / static_cast<float>(kSwAtlasW), swc::veil.y / static_cast<float>(kSwAtlasH),
                                (swc::veil.x + 1.f) / kSwAtlasW, (swc::veil.y + swc::veil.h) / static_cast<float>(kSwAtlasH),
                                v.x, v.y, v.w, v.h, {0, 0, 0, kSwVeil});
    cell(kSwDollScreen, swc::dollScreen, white);

    int wounds[kScourgePicks] = {}, old[kScourgePicks] = {}, kinds[kScourgePicks] = {}, lists[kScourgePicks][kInjurySlots] = {};
    for (int i = 0; i < kInjurySlots; ++i) {
        const int zone = ScourgePick(i);
        if (available[i]) lists[zone][kinds[zone]++] = i;
        wounds[zone] += available[i];
        old[zone] += m.live[i] > available[i] ? m.live[i] - available[i] : 0;
    }
    for (int z = 1; z < kScourgePicks; ++z) {
        const int n = kinds[z];
        if (n) m.choice[z] = (m.choice[z] % n + n) % n;
        m.target[z] = n ? lists[z][m.choice[z]] : -1;
    }
    const int focus = kept ? ScourgePick(m.kept) : m.hover ? m.hover : m.focus;

    auto inside_of = [&](int z) {
        if (kept && z == focus) return (now / 110) % 2 ? white : amber;
        if (wounds[z]) return z == m.pressed_zone ? white : z == focus ? amber : rust;
        if (m.scars && old[z]) return z == focus ? scar_lit : scar;
        if (z == focus) return Shade(green, .35f);
        return black;
    };
    for (const SwLimb& limb : kSwLimbs) {
        const int z = limb.zone;
        cell(limb.box, limb.outline, white, limb.flip);
        if (z == kScourgeForehead) {
            const SwCell& c = limb.middle;
            part(limb.box, c, 0, 0, c.w, kScourgeHeadSplit, inside_of(kScourgeForehead), limb.flip);
            part(limb.box, c, 0, kScourgeHeadSplit, c.w, static_cast<float>(c.h - kScourgeHeadSplit), inside_of(kScourgeFace), limb.flip);
        } else {
            cell(limb.box, limb.middle, inside_of(z), limb.flip);
        }
    }
    if (m.live[4] > 0) cell(kSwDisfigured, swc::disfiguredExpWound, white);

    if (!g_scourge_panels) {
        constexpr SwText bpm_text{{627, 138, 270, 26, 1}, 0, 1, 30};
        readout(bpm_text, number("%d BPM", m.bpm), ScourgeCritical(m.hp, m.max_hp));
        const float tx = m.ox[1] + snap(627 * k), ty = m.oy + snap(166 * k);
        for (int row = 0; row < kSwTraceH; ++row)
            for (int col = 0; col < kScourgeTraceW; ++col)
                if (const int lit = m.trace[row * kSwTraceW + col]; lit > 5)
                    CardRect(tx + col * s, ty + (kSwTraceH - 1 - row) * s, s, s,
                             {kSwTraceInk.r, kSwTraceInk.g, kSwTraceInk.b, lit / 255.f});
    }

    MemoryZeroBytes(m.boxes, sizeof(m.boxes));
    m.alert = ScourgeCritical(m.hp, m.max_hp);
    if (g_scourge_panels) {
        cell(swb::ComputerBack, swc::computerBack, white);
        readout(swt::ExperimentTitle_Species, "SCOURGE");
        readout(swt::ExperimentTitle_BodyStat, "WOUND MONITOR");
        cell(swb::StatMenu_Background, swc::screenStatic, white);
        readout(swt::StatMenu_VITALS, "UNI-HEALTH v2.07");
        fill_right(swb::StatMenu_BrainBar, swc::barBrain, m.max_hp > 0 ? static_cast<float>(m.hp) / m.max_hp : 0);
        if (m.max_hp > 0) readout(swt::StatMenu_BrainText, number("%d/%d", m.hp, m.max_hp), m.alert);
        const int pain_share = m.max_hp > 0 ? m.pain * 100 / m.max_hp : 0;
        readout(swt::StatMenu_ConscText, number("%d%%", m.awake), m.awake < 40);
        readout(swt::StatMenu_PainText, number("%d", m.pain), pain_share > 75);
        fill_up(swb::StatMenu_BloodFill, swc::barBlood, m.blood / 100.f);
        readout(swt::StatMenu_BloodText, number("%d%%", m.blood), m.blood < 25);
        readout(swt::StatMenu_ImmuneText, number("%d", m.shield));
        fill_up(swb::StatMenu_TempFill, swc::barThermometer, (m.heat - 28) * .08f);
        readout(swt::StatMenu_TempText, number("%dC", m.heat), m.heat < 30 || m.heat > 41);
        fill_right(swb::StatMenu_WaterFill, swc::barWater, m.water / 100.f);
        readout(swt::StatMenu_WaterText, number("%d", m.water), m.water < 10);
        fill_right(swb::StatMenu_FoodFill, swc::barFood, m.food / 100.f);
        readout(swt::StatMenu_FoodText, number("%d", m.food), m.food < 10);
        const float air = .5f - .5f * std::cos(m.breath * 6.2831853f);
        fill_up(swb::StatMenu_LungFill1, swc::lungFill, air);
        fill_up(swb::StatMenu_LungFill2, swc::lungFill, air, true);
        readout(swt::StatMenu_RRText, number("%d/M", static_cast<int>(ScourgeBreathRate(m) + .5f)));
        readout(swt::StatMenu_OxyText, number("%d%%", 95 + static_cast<int>(air * 4 + .5f)));
        if (m.bleed > 0) readout(swt::StatMenu_BleedText, number("%d", m.bleed));
        if (m.toxin > 0) {
            cell(swb::StatMenu_ToxinFill, swc::toxinOutlineDither, white);
            cell(swb::StatMenu_ToxinBack, swc::toxinOutline, white);
            readout(swt::StatMenu_OpiateText1, number("%d", m.toxin));
        }
        if (m.live[11] > 0) cell(swb::StatMenu_RadFill, swc::radFill, white);
        readout(swt::StatMenu_RadText, number("%d", m.live[11]));
        readout(swt::StatMenu_BPMText, number("%d", m.bpm));
        {
            const float tx = m.ox[0] + snap(swb::StatMenu_ECG.x * k), ty = m.oy + snap(swb::StatMenu_ECG.y * k);
            for (int row = 0; row < kSwTraceH; ++row)
                for (int col = 0; col < kSwTraceW; ++col)
                    if (const int lit = m.trace[row * kSwTraceW + col]; lit > 5)
                        CardRect(tx + col * s, ty + (kSwTraceH - 1 - row) * s, s, s,
                                 {kSwTraceInk.r, kSwTraceInk.g, kSwTraceInk.b, lit / 255.f});
        }

        cell(swb::LimbView_Background, swc::screenSmallStatic, white);
        if (focus >= kScourgeSquare) {
            lstrcpynA(line, kScourgeWounds[kSocketSlot[focus - kScourgeSquare]], sizeof(line));
            CharUpperA(line);
            readout(swt::LimbView_LimbName, line);
        } else {
            readout(swt::LimbView_LimbName, kScourgeZones[focus]);
        }
        readout(swt::LimbView_InfectionText, m.parasites > 0 ? number("%d", m.parasites) : "-");
        {
            constexpr int broken[] = {0, 2, 5};
            bool bone = false;
            for (int i : broken) bone |= m.live[i] > 0 && (!focus || ScourgePick(i) == focus);
            if (bone) cell(swb::LimbView_FracDislocImage, swc::fracturedBone, white);
        }
        m.boxes[kScourgeMode] = cell(swb::ModeToggle, m.scars ? swc::modearmor : swc::modewound, button_tint(kSwModeButton, kScourgeMode));

        cell(swb::SkillsBack, swc::screenSkills, white);
        cell(swb::SkillsBack_Image, swc::screenSkillsGlow, white);
        const SwText* levels[] = {&swt::SkillsBack_LVStrength, &swt::SkillsBack_LVRes, &swt::SkillsBack_LVInt};
        for (int j = 0; j < 3; ++j) readout(*levels[j], number("%d", m.stats[j] + m.stat_mod[j]));
    }

    for (int g = 0; g < 6; ++g) {
        const int pick = kScourgeSquare + g, slot = kSocketSlot[g];
        const bool lit = wounds[pick] > 0, older = m.scars && old[pick] > 0, flash = kept && pick == focus;
        const CardUiRect box = cell(kSwSockets[g].box, kSwSockets[g].cell,
                                    lit || older || flash ? white : OverlayColor{1, 1, 1, .1f});
        if (icons) {
            const float iw = icons->width / 6.f, ih = static_cast<float>(icons->height);
            const float show = lit || flash ? 1.f : older ? .8f : m.live[slot] > 0 ? .5f : .3f;
            OverlayImagePart(icons, g / 6.f, 0, (g + 1) / 6.f, 1, box.x + snap((box.w - iw * s) / 2),
                             box.y + snap((box.h - ih * s) / 2), iw * s, ih * s, {1, 1, 1, show});
        }
        if (lit || older) {
            number("%d", lit ? wounds[pick] : old[pick]);
            const float w = measure(line, line + lstrlenA(line)) + f;
            CardRect(box.x + box.w - s - w, box.y + box.h - s - 7 * f, w, 7 * f, black);
            put(box.x + box.w - s - w + f, box.y + box.h - s - f, line, line + lstrlenA(line),
                !lit ? scar_lit : pick == focus ? amber : white);
        }
        if (flash) frame(box, (now / 110) % 2 ? white : amber);
        else if (lit) frame(box, pick == m.pressed_zone ? white : pick == focus ? amber : rust);
        else if (older) frame(box, pick == focus ? scar_lit : scar);
        else if (pick == focus) frame(box, Shade(green, .35f));
    }

    constexpr SwText hint{{480, 915, 960, 18, 1}, 1, 1, 30}, hint2{{480, 936, 960, 18, 1}, 1, 1, 30},
        hint3{{480, 957, 960, 18, 1}, 1, 1, 30};
    const int slot = focus ? m.target[focus] : -1;
    auto wound_name = [&](int i) {
        return i >= 0 && i < _countof(kScourgeWounds) ? kScourgeWounds[i] : e && i >= 0 ? e->names[i] : "Wound";
    };
    int fresh = 0;
    for (int z = 1; z < kScourgePicks; ++z) fresh += wounds[z];
    char more[48] = "", next[48] = "";
    OverlayColor tone = white;
    if (kept) {
        wsprintfA(line, "%s is permanent now", wound_name(m.kept));
        tone = amber;
    } else if (slot >= 0) {
        wsprintfA(line, "%s x%d", wound_name(slot), available[slot]);
        tone = amber;
        lstrcpyA(more, "Click to keep one");
        if (kinds[focus] > 1) wsprintfA(next, "%d of %d. Wheel for the next", m.choice[focus] + 1, kinds[focus]);
    } else {
        lstrcpyA(line, fresh ? "Click a wound to keep it" : "No temporary wounds here");
    }
    CharUpperA(line);
    CharUpperA(more);
    CharUpperA(next);
    text(hint, line, tone);
    text(hint2, more, white);
    text(hint3, next, white);
    if (g_scourge_panels && m.alert) {
        cell(swb::PanelCritical, swc::criticalpanelpiece, white);
        if (blink) text(swt::PanelCritical_Text, kScourgeAlerts[now / 1000 % 3], color(kSwCriticalInk));
    }

    constexpr SwBox close_by_screen{kSwDollScreen.x + kSwDollScreen.w + 18, kSwDollScreen.y + kSwDollScreen.h - swb::CloseButton.h,
                                    swb::CloseButton.w, swb::CloseButton.h, kSwDollScreen.side};
    const SwBox& close_box = g_scourge_panels ? swb::CloseButton : close_by_screen;
    m.boxes[kScourgeClose] = cell(close_box, swc::woundview, button_tint(kSwCloseButton, kScourgeClose));
    const SwText close{{close_box.x + 108, close_box.y, 300, close_box.h, close_box.side}, 0, 1, 30};
    text(close, "CLOSE [ESC]", over(kScourgeClose) ? amber : white, 1);
}

void DrawScourgeMonitor(int width, int height) {
    ScourgeMonitor& m = g_scourge;
    void* cat = ScourgeLiveCat();
    if (!cat) return;
    if (!BeginShaderLayer(width, height)) { m = {}; return; }
    const GameView v = GameViewBox(width, height);
    ClipToGameView(v, height);
    {
        SampleScourgeMonitor();
        const ULONGLONG now = GetTickCount64();
        const float passed = m.trace_at ? (now - m.trace_at) / 1000.f : 0.f;
        AdvanceScourgeTrace(m, passed);
        m.breath += (passed > .1f ? .1f : passed) * ScourgeBreathRate(m) / 60;
        m.breath -= std::floor(m.breath);
        m.trace_at = now;
    }
    TempInjuryCat* e = FindTempInjuryCat(m.cat_id);
    const int* counts = TempInjuryCounts(cat);
    int available[kInjurySlots] = {};
    for (int i = 0; i < kInjurySlots; ++i) m.live[i] = counts ? counts[i] : 0;
    for (int i = 0; e && counts && e->battle == m.battle && i < kInjurySlots; ++i)
        available[i] = RemainingBattleInjuries(*e, i, counts[i]);
    DrawScourgeFace(v, available, e);
    EndShaderLayer();
}
