struct CatCounter {
    void* cat;
    void* battle;
    int rule;
    int count;
};
constexpr int kMaxCatCounters = 32;
CatCounter g_cat_counters[kMaxCatCounters] = {};
ULONGLONG g_cast_full_until = 0;
int g_cast_full_rule = -1;

CatCounter* FindCatCounter(void* key, void* battle, int rule, bool create) {
    CatCounter* free_slot = nullptr;
    for (CatCounter& c : g_cat_counters) {
        if (c.cat == key && c.rule == rule) {
            if (c.battle != battle) {
                c.battle = battle;
                c.count = 0;
            }
            return &c;
        }
        if (!free_slot && !c.cat) {
            free_slot = &c;
        }
    }
    if (!create) {
        return nullptr;
    }
    if (!free_slot) {
        free_slot = &g_cat_counters[0];
    }
    *free_slot = {key, battle, rule, 0};
    return free_slot;
}

int RuleAmount(int rule, int fallback) {
    return g_class_unlocks[rule].amount > 0 ? g_class_unlocks[rule].amount : fallback;
}

void CountCastForUnlock(const void* ability, void* caster) {
    if (!ability || !caster ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return;
    }
    const int rule = ClassUnlockRuleFor(caster, "casts");
    if (rule < 0) {
        return;
    }
    bool match = false;
    if (TextEquals(g_class_unlocks[rule].field, "lunaticui")) {
        match = AbilityKeywords(ability)->lunaticui;
    } else if (g_class_unlocks[rule].contains[0]) {
        const char* gon = *reinterpret_cast<const char* const*>(
            static_cast<const char*>(ability) + 0x28);
        char id[kIdBufSize] = {};
        if (!gon || !StdStringReadValue(gon + 0x88, id, sizeof(id))) {
            return;
        }
        const char* needle = g_class_unlocks[rule].contains;
        const SIZE_T n = StringLength(needle);
        for (const char* c = id; *c && !match; ++c) {
            match = StringLength(c) >= n && MemoryEquals(c, needle, n);
        }
    }
    void* cat = ShieldUnitCatData(caster);
    if (!match || !cat) {
        return;
    }
    CatCounter* counter = FindCatCounter(cat, nullptr, rule, true);
    ++counter->count;
    if (counter->count >= RuleAmount(rule, 4) && ConvertUnitForRule(caster, rule)) {
        g_cast_full_until = GetTickCount64() + 2500;
        g_cast_full_rule = rule;
        counter->cat = nullptr;
    }
}

void CountSelfHitForUnlock(void* unit) {
    const int rule = ClassUnlockRuleFor(unit, "self_hits");
    if (rule < 0) {
        return;
    }
    CatCounter* counter = FindCatCounter(unit, ReadBattleKey(unit), rule, true);
    ++counter->count;
    if (counter->count >= RuleAmount(rule, 3) && ConvertUnitForRule(unit, rule)) {
        counter->cat = nullptr;
    }
}

bool CastMeterVisible() {
    if (!g_setting_class_ui || !CombatScreenUp()) {
        return false;
    }
    if (GetTickCount64() < g_cast_full_until) {
        return true;
    }
    if (!g_panel_turn_unit) {
        return false;
    }
    return ClassUnlockRuleFor(g_panel_turn_unit, "casts") >= 0;
}

void DrawCastMeter(int width, int height) {
    int rule = -1;
    int done = 0;
    if (GetTickCount64() < g_cast_full_until) {
        rule = g_cast_full_rule;
        done = RuleAmount(rule, 4);
    } else {
        rule = ClassUnlockRuleFor(g_panel_turn_unit, "casts");
        if (rule < 0) {
            return;
        }
        if (CatCounter* c = FindCatCounter(ShieldUnitCatData(g_panel_turn_unit), nullptr,
                                           rule, false)) {
            done = c->count;
        }
    }
    const int needed = RuleAmount(rule, 4);
    if (done > needed) {
        done = needed;
    }
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float k = HudUnit(v);
    const float x0 = HudReadoutX(v);
    const int step = needed > 0 ? done * 8 / needed : 8;
    const int drop = HudDropFrame(HudAppearMs(kHudMoon, g_panel_turn_unit), kHudMoonFrames);
    if (drop >= 0) {
        HudPictureCell("ui/TaintedMage/drop_moon.png", x0, v.y, k, kHudDropPpu, drop, kHudMoonFrames, 0, 1);
    } else {
        HudPicture("ui/TaintedMage/moon_note.png", x0, v.y, k, step, 9);
    }
    EndShaderLayer();
}

int UnitCon(void* unit) {
    if (!unit || !HealthFieldsReadable(unit)) {
        return 0;
    }
    return *reinterpret_cast<const int*>(static_cast<const char*>(unit) +
                                         kCharacterMaxHealthOffset) / 4;
}

int UnitConGained(void* unit, int rule) {
    const int con = UnitCon(unit);
    void* cat = ShieldUnitCatData(unit);
    if (con <= 0 || !cat) {
        return 0;
    }
    CatCounter* baseline = FindCatCounter(cat, nullptr, rule, true);
    if (baseline->count <= 0 || con < baseline->count) {
        baseline->count = con;
    }
    return con - baseline->count;
}

int CollectPlayerCats(void* reference, void** out, int max) {
    void* grid = ReadNativeAuraGrid(reference);
    if (!grid || !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset,
                                    sizeof(void*))) {
        return 0;
    }
    const int width = *reinterpret_cast<const int*>(static_cast<const char*>(grid) +
                                                    kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(static_cast<const char*>(grid) +
                                                     kGridHeightOffset);
    const char* cells = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells || width <= 0 || width > 64 || height <= 0 || height > 64) {
        return 0;
    }
    int count = 0;
    for (int c = 0; c < width * height && count < max; ++c) {
        const char* cell = cells + c * kGridCellStride;
        if (!IsReadableAddress(cell, kGridCellStride)) {
            continue;
        }
        const void* const* objects =
            *reinterpret_cast<const void* const* const*>(cell + kGridCellObjectsOffset);
        const std::uint32_t object_count =
            *reinterpret_cast<const std::uint32_t*>(cell + kGridCellObjectCountOffset);
        if (!objects || object_count > 16 ||
            !IsReadableAddress(objects, object_count * sizeof(void*))) {
            continue;
        }
        for (std::uint32_t i = 0; i < object_count && count < max; ++i) {
            void* unit = nullptr;
            if (!objects[i] || !ReadTacticsObjectCharacter(objects[i], &unit) || !unit ||
                !ShieldUnitCatData(unit) ||
                !IsReadableAddress(static_cast<const char*>(unit) + kCharacterFactionOffset,
                                   sizeof(int))) {
                continue;
            }
            const int faction = *reinterpret_cast<const int*>(
                static_cast<const char*>(unit) + kCharacterFactionOffset);
            bool seen = false;
            for (int k = 0; k < count; ++k) {
                seen = seen || out[k] == unit;
            }
            if ((faction == 0 || faction == 1) && !seen) {
                out[count++] = unit;
            }
        }
    }
    return count;
}

int TeamStatusStacks(void* reference, const char* status) {
    void* cats[16];
    const int n = CollectPlayerCats(reference, cats, 16);
    int total = 0;
    for (int i = 0; i < n; ++i) {
        int live = 0;
        total += ReadLiveStatusStacksByName(cats[i], status, &live)
                     ? live
                     : ReadTrackedStatusStacks(cats[i], status);
    }
    return total;
}

int TeamStatusStacksForReadout(void* reference, const char* status) {
    static void* last_reference = nullptr;
    static const char* last_status = nullptr;
    static ULONGLONG last_ms = 0;
    static int last_total = 0;
    const ULONGLONG now = GetTickCount64();
    if (reference != last_reference || status != last_status ||
        now - last_ms >= 250) {
        last_total = TeamStatusStacks(reference, status);
        last_reference = reference;
        last_status = status;
        last_ms = now;
    }
    return last_total;
}

volatile LONG g_parasite_count_logs = 0;
bool WeatherIsOn(void* unit, const char* weather);

void CheckTurnUnlocks(void* unit) {
    if (g_class_unlock_count <= 0 || !unit) {
        return;
    }
    int rule = ClassUnlockRuleFor(unit, "con_gain");
    if (rule >= 0 && UnitConGained(unit, rule) >= RuleAmount(rule, 12)) {
        ConvertUnitForRule(unit, rule);
        return;
    }
    rule = ClassUnlockRuleFor(unit, "parasites");
    if (rule >= 0 && g_class_unlocks[rule].field[0]) {
        const int stacks = TeamStatusStacks(unit, g_class_unlocks[rule].field);
        if (g_log && InterlockedIncrement(&g_parasite_count_logs) <= 40) {
            char text[160];
            wsprintfA(text, "class_unlock (parasites): team has %d of %d %s", stacks,
                      RuleAmount(rule, 3), g_class_unlocks[rule].field);
            Log(kOwner, text);
        }
        if (stacks >= RuleAmount(rule, 3)) {
            ConvertUnitForRule(unit, rule);
        }
        return;
    }
    rule = ClassUnlockRuleFor(unit, "weather");
    if (rule >= 0 && g_class_unlocks[rule].field[0] && WeatherIsOn(unit, g_class_unlocks[rule].field)) {
        ConvertUnitForRule(unit, rule);
    }
}

bool StoneVisible() {
    if (!g_setting_class_ui || !CombatScreenUp()) {
        return false;
    }
    return g_panel_turn_unit && ClassUnlockRuleFor(g_panel_turn_unit, "con_gain") >= 0;
}

bool GrowthVisible() {
    if (!g_setting_class_ui || !CombatScreenUp()) {
        return false;
    }
    if (!g_panel_turn_unit) {
        return false;
    }
    const int rule = ClassUnlockRuleFor(g_panel_turn_unit, "parasites");
    return rule >= 0 && g_class_unlocks[rule].field[0];
}

void DrawSunStone(int width, int height) {
    const int rule = ClassUnlockRuleFor(g_panel_turn_unit, "con_gain");
    if (rule < 0) {
        return;
    }
    const int needed = RuleAmount(rule, 12);
    int carved = UnitConGained(g_panel_turn_unit, rule) * 12 / (needed > 0 ? needed : 12);
    if (carved > 12) {
        carved = 12;
    }
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float k = HudUnit(v);
    const int drop = HudDropFrame(HudAppearMs(kHudStone, g_panel_turn_unit), kHudStoneFrames);
    if (drop >= 0) {
        HudPictureCell("ui/TaintedTank/drop_stone.png", HudReadoutX(v), v.y, k, kHudDropPpu, drop,
                       kHudStoneFrames, 0, 1);
    } else {
        HudPicture("ui/TaintedTank/sun_stone.png", HudReadoutX(v), v.y, k, carved, 13);
    }
    EndShaderLayer();
}

float OverlaySin(float x) {
    const float pi = 3.14159265f;
    x -= static_cast<float>(static_cast<int>(x / (2.0f * pi))) * 2.0f * pi;
    if (x > pi) x -= 2.0f * pi;
    if (x < -pi) x += 2.0f * pi;
    const float a = x < 0.0f ? -x : x;
    const float v = 16.0f * a * (pi - a) / (5.0f * pi * pi - 4.0f * a * (pi - a));
    return x < 0.0f ? -v : v;
}

void DrawGrowth(int width, int height) {
    const int rule = ClassUnlockRuleFor(g_panel_turn_unit, "parasites");
    if (rule < 0) {
        return;
    }
    const int needed = RuleAmount(rule, 3);
    int stacks = TeamStatusStacksForReadout(g_panel_turn_unit, g_class_unlocks[rule].field);
    if (stacks > needed) {
        stacks = needed;
    }
    const float t = static_cast<float>(GetTickCount64() % 600000) / 1000.0f;
    int shown = 9 * stacks / (needed > 0 ? needed : 3);
    shown = shown > 9 ? 9 : shown;
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float k = HudUnit(v);
    const float size = 1.0f + 0.03f * OverlaySin(t * 1.4f);
    const float hang_x = HudReadoutX(v) + 20.0f * k;
    const int drop = HudDropFrame(HudAppearMs(kHudGrowth, g_panel_turn_unit), kHudGrowthFrames);
    if (drop >= 0) {
        HudPictureCell("ui/TaintedDruid/drop_growth.png", hang_x - 22.0f * k, v.y, k, kHudDropPpu, drop,
                       kHudGrowthFrames, 0, 1);
    } else {
        HudPicture("ui/TaintedDruid/growth.png", hang_x - 22.0f * k * size, v.y, k * size, shown, 10);
    }
    EndShaderLayer();
}

int SelfHitsThisBattle(void* unit, int* rule_out) {
    const int rule = ClassUnlockRuleFor(unit, "self_hits");
    *rule_out = rule;
    if (rule < 0) {
        return 0;
    }
    CatCounter* c = FindCatCounter(unit, ReadBattleKey(unit), rule, false);
    return c ? c->count : 0;
}

bool ClothVisible() {
    if (!g_setting_class_ui || !CombatScreenUp()) {
        return false;
    }
    return g_panel_turn_unit && ClassUnlockRuleFor(g_panel_turn_unit, "self_hits") >= 0;
}

void DrawCloth(int width, int height) {
    int rule = -1;
    const int hits = SelfHitsThisBattle(g_panel_turn_unit, &rule);
    if (rule < 0) {
        return;
    }
    const int needed = RuleAmount(rule, 3);
    const int shown = hits < needed ? hits : needed;
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float k = HudUnit(v);
    const float x0 = HudReadoutX(v);
    const int drop = HudDropFrame(HudAppearMs(kHudCloth, g_panel_turn_unit), kHudClothFrames);
    if (drop >= 0) {
        HudPictureCell("ui/TaintedFighter/drop_cloth.png", x0, v.y, k, kHudDropPpu, drop, kHudClothFrames, 0, 1);
        EndShaderLayer();
        return;
    }
    int lashes = needed > 0 ? shown * 3 / needed : shown;
    if (shown > 0 && lashes < 1) {
        lashes = 1;
    }
    lashes = lashes > 3 ? 3 : lashes;
    HudPicture("ui/TaintedFighter/cloth.png", x0, v.y, k, lashes, 4);
    EndShaderLayer();
}

bool ClassCodeEchoVisible() {
    if (!g_setting_class_ui) {
        return false;
    }
    if (g_class_code.progress > 0 || GetTickCount64() < g_class_code.granted_until) {
        return true;
    }
    return CombatScreenUp() && g_panel_turn_unit && ClassUnlockRuleFor(g_panel_turn_unit, "code") >= 0;
}

constexpr int kEchoScreenW = 140;
constexpr int kEchoScreenH = 17;
constexpr int kEchoScreenAt = 6;
constexpr int kEchoDropAbove = 41;
unsigned char g_echo_screen[kEchoScreenW * kEchoScreenH * 4];
unsigned char* g_echo_out = nullptr;
int g_echo_out_bytes = 0;
unsigned int g_echo_texture = 0;

bool DrawAnalogEcho(const GameView& v, const char* text, bool cursor, int width, int height) {
    if (!ErzatAssetsReady()) {
        return false;
    }
    const float* place = ErzatAnalogReady() ? ErzatAL("place", 3) : ErzatLayout("place", 3);
    const float* size = ErzatAnalogReady() ? ErzatAL("device_size", 2) : ErzatLayout("device_size", 2);
    const float k = v.h / 1080.0f;
    int s = ErzatRound(place[2] * k);
    s = s < 1 ? 1 : s;
    const int bytes = kEchoScreenW * s * kEchoScreenH * s * 4;
    if (g_echo_out_bytes < bytes) {
        if (g_echo_out) HeapFree(GetProcessHeap(), 0, g_echo_out);
        g_echo_out = static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), 0, bytes));
        g_echo_out_bytes = g_echo_out ? bytes : 0;
    }
    if (!g_echo_out) {
        return false;
    }
    char line[100];
    lstrcpynA(line, text, 96);
    if (cursor) {
        lstrcatA(line, "#");
    }
    ErzatCanvas(g_echo_screen, kEchoScreenW, kEchoScreenH);
    MemoryZeroBytes(g_echo_screen, sizeof(g_echo_screen));
    ErzatText(line, 2, 4.0f, kEchoScreenH / 2.0f, 2);
    const float seconds = (GetTickCount64() % 3600000ULL) / 1000.0f;
    const ErzatPix no_mask = {nullptr, 0, 0};
    ErzatGlassInto(g_echo_screen, kEchoScreenW, kEchoScreenH, s, seconds, no_mask, 0, 0,
                   g_echo_out);
    if (!BeginShaderLayer(width, height)) {
        return false;
    }
    ClipToGameView(v, height);
    const OverlayImage* casing = FindOverlayImage("ui/TaintedTinkerer/px_echo_case.png");
    if (!casing) {
        EndShaderLayer();
        return false;
    }
    ErzatUpload(&g_echo_texture, kEchoScreenW * s, kEchoScreenH * s, g_echo_out);
    const float x = HudReadoutX(v);
    float y = v.y + ErzatRound(place[1] * k);
    if (ErzatDeviceVisible()) {
        y += size[1] * s + 2 * s;
    }
    const int drop = HudDropFrame(HudAppearMs(kHudEcho, nullptr), kHudEchoFrames);
    if (drop >= 0) {
        if (const OverlayImage* frames = FindOverlayImage("ui/TaintedTinkerer/px_echo_drop.png")) {
            const float cw = frames->width / static_cast<float>(kHudEchoFrames);
            OverlayImagePart(frames, static_cast<float>(drop) / kHudEchoFrames, 0.0f,
                             static_cast<float>(drop + 1) / kHudEchoFrames, 1.0f, x,
                             y - kEchoDropAbove * s, cw * s, static_cast<float>(frames->height * s),
                             {1.0f, 1.0f, 1.0f, 1.0f});
        }
        EndShaderLayer();
        return true;
    }
    const OverlayImage screen = {"", g_echo_texture, kEchoScreenW * s, kEchoScreenH * s, false};
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    OverlayImageRect(&screen, x + kEchoScreenAt * s, y + kEchoScreenAt * s,
                     static_cast<float>(kEchoScreenW * s), static_cast<float>(kEchoScreenH * s),
                     white);
    OverlayImageRect(casing, x, y, static_cast<float>(casing->width * s),
                     static_cast<float>(casing->height * s), white);
    EndShaderLayer();
    return true;
}

void DrawClassCodeEcho(int width, int height) {
    const float gr = 0.25f, gg = 0.95f, gb = 0.25f;
    const GameView v = GameViewBox(width, height);
    const int vh = static_cast<int>(v.h);
    const int u = vh * g_setting_ui_scale / 23000 > 1 ? vh * g_setting_ui_scale / 23000 : 1;
    const int x0 = static_cast<int>(HudReadoutX(v));
    const int y0 = static_cast<int>(v.y) + vh * 2 / 100 + (ModulePanelVisible() ? 32 * u : 0);
    char text[96];
    int pos = 0;
    if (GetTickCount64() < g_class_code.granted_until) {
        lstrcpyA(text, "C:\\>ZUGRIFF GEWAEHRT");
    } else {
        text[pos++] = 'C';
        text[pos++] = ':';
        text[pos++] = '\\';
        text[pos++] = '>';
        for (int i = 0; g_class_code.typed[i] && pos < 90; ++i) {
            text[pos++] = g_class_code.typed[i];
            text[pos++] = ' ';
        }
        text[pos] = 0;
    }
    const bool cursor = pos > 0 && (GetTickCount64() / 500) % 2 == 0;
    if (DrawAnalogEcho(v, text, cursor, width, height)) {
        return;
    }
    if (BeginShaderLayer(width, height)) {
        ClipToGameView(v, height);
        const OverlayColor green = {gr, gg, gb, 1.0f};
        const bool drawn = HudText("ui/TaintedTinkerer/echo_font.png", x0, y0, u, text, green);
        if (drawn && cursor) {
            HudText("ui/TaintedTinkerer/echo_font.png", x0 + 6 * u * pos, y0, u, "#", green);
        }
        EndShaderLayer();
        if (drawn) {
            return;
        }
    }
    PanelText(height, x0, y0, u, text, gr, gg, gb);
    if (cursor) {
        PanelText(height, x0 + 6 * u * pos, y0, u, "#", gr, gg, gb);
    }
}

struct LastHit {
    void* target;
    void* source;
    ULONGLONG tick;
};
constexpr int kMaxLastHits = 64;
constexpr ULONGLONG kLastHitWindowMs = 10000;
LastHit g_last_hits[kMaxLastHits] = {};
int g_last_hit_next = 0;
bool g_unlock_counts_corpses = false;

void NoteLastHit(void* target, void* source) {
    if (!target || !source || target == source) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    for (LastHit& hit : g_last_hits) {
        if (hit.target == target) {
            hit.source = source;
            hit.tick = now;
            return;
        }
    }
    g_last_hits[g_last_hit_next] = {target, source, now};
    g_last_hit_next = (g_last_hit_next + 1) % kMaxLastHits;
}

void* DamageInstanceAttacker(const void* damage_instance) {
    if (!damage_instance || !IsReadableAddress(damage_instance, sizeof(void*))) {
        return nullptr;
    }
    void* object = *reinterpret_cast<void* const*>(damage_instance);
    if (!object) {
        return nullptr;
    }
    void* converted = nullptr;
    if (ReadTacticsObjectCharacter(object, &converted) && converted &&
        FindCharacterTacticsObject(converted) == object) {
        return converted;
    }
    return FindCharacterTacticsObject(object) ? object : nullptr;
}

void* LastHitSource(void* target) {
    const ULONGLONG now = GetTickCount64();
    for (const LastHit& hit : g_last_hits) {
        if (hit.target == target && now - hit.tick <= kLastHitWindowMs) {
            return hit.source;
        }
    }
    return nullptr;
}

void CreditCorpsePop(void* corpse) {
    if (!g_unlock_counts_corpses || !corpse) {
        return;
    }
    void* popper = LastHitSource(corpse);
    if (!popper) {
        popper = g_panel_turn_unit;
    }
    if (!popper || popper == corpse) {
        return;
    }
    const int rule = ClassUnlockRuleFor(popper, "corpses");
    if (rule < 0) {
        return;
    }
    CatCounter* counter = FindCatCounter(popper, ReadBattleKey(popper), rule, true);
    ++counter->count;
    char text[96];
    wsprintfA(text, "class_unlock (corpses): %d destroyed this battle", counter->count);
    Log(kOwner, text);
    if (counter->count >= RuleAmount(rule, 5) && ConvertUnitForRule(popper, rule)) {
        counter->cat = nullptr;
    }
}

int CorpsesThisBattle(void* unit, int* rule_out) {
    const int rule = ClassUnlockRuleFor(unit, "corpses");
    *rule_out = rule;
    if (rule < 0) {
        return 0;
    }
    CatCounter* c = FindCatCounter(unit, ReadBattleKey(unit), rule, false);
    return c ? c->count : 0;
}

bool CorpseSkullVisible() {
    if (!g_setting_class_ui || !CombatScreenUp() || !g_panel_turn_unit) {
        return false;
    }
    return ClassUnlockRuleFor(g_panel_turn_unit, "corpses") >= 0;
}

void DrawCorpseSkull(int width, int height) {
    int rule = -1;
    const int done = CorpsesThisBattle(g_panel_turn_unit, &rule);
    if (rule < 0) {
        return;
    }
    constexpr float kSkullLanternRaise = 32.0f;
    const int needed = RuleAmount(rule, 5);
    int lit = needed > 0 ? done * 5 / needed : 0;
    lit = lit < 0 ? 0 : lit > 5 ? 5 : lit;
    const int pose = static_cast<int>((GetTickCount64() / 140) % 2);
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float k = HudUnit(v);
    constexpr int kSwingFrames = 84, kSwingCols = 7, kSwingRows = 12, kSwingFps = 24;
    const float ms = HudAppearMs(kHudSkull, g_panel_turn_unit);
    const float x0 = HudReadoutX(v);
    const int swing = static_cast<int>(ms * kSwingFps / 1000.0f);
    const OverlayImage* frames =
        swing < kSwingFrames ? FindOverlayImage("ui/TaintedNecromancer/drop_skull.png") : nullptr;
    if (frames) {
        const int col = swing % kSwingCols;
        const int row = swing / kSwingCols;
        const int rows = kSwingRows;
        OverlayImagePart(frames, static_cast<float>(col) / kSwingCols, static_cast<float>(row) / rows,
                         static_cast<float>(col + 1) / kSwingCols,
                         static_cast<float>(row + 1) / rows, x0 + (25.0f - 130.0f) * k,
                         v.y - 6.0f * k, 260.0f * k, 100.0f * k, {1.0f, 1.0f, 1.0f, 1.0f});
    } else {
        HudPicture("ui/TaintedNecromancer/skull_lantern.png", x0, v.y - kSkullLanternRaise * k, k, lit * 2 + pose,
                   12);
    }
    EndShaderLayer();
}
