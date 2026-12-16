constexpr std::uint32_t kAbilityValidDirectionsRva = 0x3A110;
constexpr unsigned char kExpectedAbilityValidDirectionsPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x10, 0x56,
};
constexpr int kRendererTransformOffset = 0x40;
constexpr int kDisplayNameOffset = 0x48;
constexpr int kCandleFlameMaxDepth = 4;
constexpr int kCandleFlameMaxNodes = 2048;
constexpr std::uint32_t kCandleFireBit = 1u << 2;
constexpr std::uint32_t kCandleWaterBit = 1u << 3;
constexpr std::uint32_t kCandleWindBit = 1u << 7;
constexpr int kMaxCandleSteerRules = 4;
constexpr int kMaxCandleUnits = 8;
constexpr ULONGLONG kCandleCenterCacheMs = 250;
constexpr int kCandleCornerDirection[4] = {3, 2, 0, 1};
const char* const kCandleSideNames[4] = {"+x", "+y", "-x", "-y"};

struct CandleSteerRule {
    char tag[kIdBufSize];
    char ability[kIdBufSize];
    bool start_lit;
    bool dark_dies;
    char flames[4][32];
};
CandleSteerRule g_candle_steer_rules[kMaxCandleSteerRules] = {};
int g_candle_steer_rule_count = 0;
bool g_candle_steer_any = false;

struct CandleUnit {
    void* unit;
    void* entity;
    void* battle;
    int rule;
    bool lit[4];
    int steer_logged;
};
CandleUnit g_candle_units[kMaxCandleUnits] = {};
int g_candle_unit_next = 0;
void* g_candle_scan_battle = nullptr;
volatile LONG g_candle_change_logs = 0;
volatile LONG g_candle_steer_logs = 0;
volatile LONG g_logged_candle_no_side = 0;
volatile LONG g_logged_candle_flames = 0;
volatile LONG g_logged_candle_no_flames = 0;

void BuildCandleSteerRules() {
    static const char* const kDefaultFlames[4] = {"flame_nr", "flame_nl", "flame_fr", "flame_fl"};
    g_candle_steer_rule_count = 0;
    g_candle_steer_any = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "candle_steer")) {
            continue;
        }
        if (g_candle_steer_rule_count >= kMaxCandleSteerRules) {
            Log(kOwner, "rules: too many candle_steer lines, the rest are ignored");
            break;
        }
        CandleSteerRule& out = g_candle_steer_rules[g_candle_steer_rule_count];
        out = {};
        CopyRuleText(out.tag, sizeof(out.tag), rule.passive);
        if (!GetRuleArg(rule.args, "ability", out.ability, sizeof(out.ability)) || !out.ability[0]) {
            Log(kOwner, "rules: candle_steer has no ability=; its candles still light and show");
        }
        char start[16] = {};
        out.start_lit = !(GetRuleArg(rule.args, "start", start, sizeof(start)) && TextEquals(start, "unlit"));
        char dark[16] = {};
        out.dark_dies = GetRuleArg(rule.args, "dark", dark, sizeof(dark)) && TextEquals(dark, "die");
        for (int c = 0; c < 4; ++c) {
            CopyRuleText(out.flames[c], sizeof(out.flames[c]), kDefaultFlames[c]);
        }
        char flames[200] = {};
        if (GetRuleArg(rule.args, "flames", flames, sizeof(flames)) && flames[0]) {
            int c = 0;
            const char* cursor = flames;
            while (c < 4) {
                const char* end = cursor;
                while (*end && *end != ',') {
                    ++end;
                }
                CopyRuleToken(out.flames[c], sizeof(out.flames[c]), cursor,
                              static_cast<SIZE_T>(end - cursor));
                ++c;
                if (!*end) {
                    break;
                }
                cursor = end + 1;
            }
            if (c < 4) {
                Log(kOwner, "rules: candle_steer flames= wants 4 names (near-right, near-left, far-right, "
                            "far-left); the missing ones keep their defaults");
            }
        }
        ++g_candle_steer_rule_count;
        g_candle_steer_any = true;
    }
}

int CandleSteerRuleFor(void* unit) {
    for (int i = 0; i < g_candle_steer_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_candle_steer_rules[i].tag)) {
            return i;
        }
    }
    return -1;
}

void CandleLitText(const CandleUnit& unit, char* out, SIZE_T capacity) {
    SIZE_T at = 0;
    out[0] = 0;
    for (int d = 0; d < 4; ++d) {
        if (unit.lit[d]) {
            at = AppendText(out, at, capacity, at ? " " : "");
            at = AppendText(out, at, capacity, kCandleSideNames[d]);
        }
    }
    if (at == 0) {
        AppendText(out, 0, capacity, "none");
    }
}

CandleUnit* FindCandleUnit(void* unit, bool create) {
    if (!g_candle_steer_any || !unit) {
        return nullptr;
    }
    void* battle = nullptr;
    for (CandleUnit& c : g_candle_units) {
        if (c.unit == unit) {
            battle = ReadBattleKey(unit);
            if (c.battle == battle && battle) {
                return &c;
            }
            break;
        }
    }
    if (!create) {
        return nullptr;
    }
    if (!battle) {
        battle = ReadBattleKey(unit);
    }
    const int rule = battle ? CandleSteerRuleFor(unit) : -1;
    if (rule < 0) {
        return nullptr;
    }
    CandleUnit* slot = nullptr;
    for (CandleUnit& c : g_candle_units) {
        if (!c.unit || c.unit == unit || c.battle != battle) {
            slot = &c;
            break;
        }
    }
    if (!slot) {
        slot = &g_candle_units[g_candle_unit_next];
        g_candle_unit_next = (g_candle_unit_next + 1) % kMaxCandleUnits;
    }
    void* entity = nullptr;
    ReadAt(unit, 0x18, &entity);
    const bool lit = g_candle_steer_rules[rule].start_lit;
    *slot = {unit, entity, battle, rule, {lit, lit, lit, lit}, -1};
    if (g_log && InterlockedIncrement(&g_candle_change_logs) <= 120) {
        char text[160];
        wsprintfA(text, "candle_steer %s: a candle unit in this battle, every candle %s",
                  g_candle_steer_rules[rule].tag, lit ? "lit" : "out");
        Log(kOwner, text);
    }
    return slot;
}

void CandleSteerTurnBegin(void* character) {
    if (!g_candle_steer_any || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (!battle) {
        return;
    }
    if (battle != g_candle_scan_battle) {
        g_candle_scan_battle = battle;
        for (CandleUnit& c : g_candle_units) {
            if (c.unit && c.battle != battle) {
                c = {};
            }
        }
        void* units[64];
        const int count = CollectBoardUnits(character, units, 64);
        for (int i = 0; i < count; ++i) {
            if (!UnitIsDead(units[i])) {
                FindCandleUnit(units[i], true);
            }
        }
        return;
    }
    FindCandleUnit(character, true);
}

int CandleDirectionOf(int dx, int dy) {
    if (dx == 0 && dy == 0) {
        return -1;
    }
    const int ax = dx < 0 ? -dx : dx;
    const int ay = dy < 0 ? -dy : dy;
    if (ax >= ay) {
        return dx > 0 ? 0 : 2;
    }
    return dy > 0 ? 1 : 3;
}

bool CandleUnitCenter2(void* unit, int* cx2, int* cy2) {
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0, width = 0, height = 0;
    if (!unit || !ReadUnitFootprint(unit, &min_x, &min_y, &max_x, &max_y, &width, &height)) {
        return false;
    }
    *cx2 = min_x + max_x;
    *cy2 = min_y + max_y;
    return true;
}

struct CandleCenterCache {
    void* unit;
    void* battle;
    std::uint64_t position;
    ULONGLONG tick;
    int cx2;
    int cy2;
};
CandleCenterCache g_candle_center_cache = {};

bool CandleCasterCenter2(void* unit, int* cx2, int* cy2) {
    CandleCenterCache& c = g_candle_center_cache;
    void* tactics = FindCharacterTacticsObject(unit);
    std::uint64_t position = 0;
    if (!tactics || !ReadAt(tactics, kTacticsObjectPositionOffset, &position)) {
        return false;
    }
    void* battle = ReadBattleKey(unit);
    const ULONGLONG now = GetTickCount64();
    if (c.unit == unit && c.battle == battle && c.position == position &&
        now - c.tick < kCandleCenterCacheMs) {
        *cx2 = c.cx2;
        *cy2 = c.cy2;
        return true;
    }
    if (!CandleUnitCenter2(unit, cx2, cy2)) {
        return false;
    }
    c = {unit, battle, position, now, *cx2, *cy2};
    return true;
}

struct CandleSteerWatchState {
    int side;
    bool light;
    const char* element;
    void* attacker;
};

bool CandleSteerWatch(void* character, const void* damage_instance, CandleSteerWatchState* watch) {
    watch->side = -1;
    if (!g_candle_steer_any || !character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(character) + 0x4C2)) {
        return false;
    }
    const unsigned char* instance = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(instance + kDamageInstanceTypeOffset);
    const std::uint32_t elements =
        *reinterpret_cast<const std::uint32_t*>(instance + kDamageInstanceElementsOffset);
    if (type == 5 || (elements & (kCandleFireBit | kCandleWaterBit | kCandleWindBit)) == 0 ||
        !FindCandleUnit(character, true)) {
        return false;
    }
    void* attacker = CoilRingsHitter(damage_instance);
    int vx = 0, vy = 0, ax = 0, ay = 0;
    const int side = attacker && attacker != character && CandleUnitCenter2(character, &vx, &vy) &&
                             CandleUnitCenter2(attacker, &ax, &ay)
                         ? CandleDirectionOf(ax - vx, ay - vy)
                         : -1;
    if (side < 0) {
        LogOnce(&g_logged_candle_no_side, kOwner,
                "candle_steer: an element hit with no attacker on the board left the candles alone");
        return false;
    }
    watch->side = side;
    watch->light = (elements & kCandleWaterBit) == 0 && (elements & kCandleFireBit) != 0;
    watch->element = (elements & kCandleWaterBit) ? "water" : watch->light ? "fire" : "wind";
    watch->attacker = attacker;
    return true;
}

struct CandleDarkDeath {
    void* unit;
    void* attacker;
    void* battle;
};
constexpr int kMaxCandleDarkDeaths = 4;
CandleDarkDeath g_candle_dark_deaths[kMaxCandleDarkDeaths] = {};
int g_candle_dark_death_next = 0;

void RunCandleDarkDeath(std::uintptr_t slot) {
    CandleDarkDeath& death = g_candle_dark_deaths[slot % kMaxCandleDarkDeaths];
    const CandleDarkDeath d = death;
    death = {};
    if (!d.unit || ReadBattleKey(d.unit) != d.battle || UnitIsDead(d.unit)) {
        return;
    }
    const bool attacker_here = d.attacker && ReadBattleKey(d.attacker) == d.battle && !UnitIsDead(d.attacker);
    DispatchVanillaEffect(d.unit, "Die", 1, attacker_here ? d.attacker : d.unit);
}

void CandleSteerAfterHit(void* character, const CandleSteerWatchState& watch, bool missed) {
    if (watch.side < 0 || missed) {
        return;
    }
    CandleUnit* unit = FindCandleUnit(character, false);
    if (!unit || unit->lit[watch.side] == watch.light) {
        return;
    }
    unit->lit[watch.side] = watch.light;
    const CandleSteerRule& rule = g_candle_steer_rules[unit->rule];
    const bool dark = !unit->lit[0] && !unit->lit[1] && !unit->lit[2] && !unit->lit[3];
    if (g_log && InterlockedIncrement(&g_candle_change_logs) <= 120) {
        char lit[32];
        CandleLitText(*unit, lit, sizeof(lit));
        char text[220];
        wsprintfA(text, "candle_steer %s: a %s hit from the %s side %s that candle (lit now: %s)%s", rule.tag,
                  watch.element ? watch.element : "?", kCandleSideNames[watch.side],
                  watch.light ? "lit" : "put out", lit, dark && rule.dark_dies ? ", it dies" : "");
        Log(kOwner, text);
    }
    if (!dark || !rule.dark_dies || UnitIsDead(character)) {
        return;
    }
    const int slot = g_candle_dark_death_next;
    g_candle_dark_death_next = (slot + 1) % kMaxCandleDarkDeaths;
    g_candle_dark_deaths[slot] = {character, watch.attacker, ReadBattleKey(character)};
    if (!QueueGameCallback(character, &RunCandleDarkDeath, static_cast<std::uintptr_t>(slot))) {
        RunCandleDarkDeath(static_cast<std::uintptr_t>(slot));
    }
}

CandleUnit* CandleUnitForAbility(void* ability) {
    void* caster = ability ? AbilityCaster(ability) : nullptr;
    CandleUnit* unit = caster ? FindCandleUnit(caster, false) : nullptr;
    if (!unit) {
        return nullptr;
    }
    const char* id = g_candle_steer_rules[unit->rule].ability;
    if (!id[0] || !AbilityHasId(ability, id)) {
        return nullptr;
    }
    void* primed = nullptr;
    if (ReadAt(caster, kCharacterPrimedAbilityOffset, &primed) && primed == ability) {
        return nullptr;
    }
    return unit;
}

void CandleSteerFilterDirections(void* ability, std::uint32_t* out) {
    if (!g_candle_steer_any || !out || !IsWritableAddress(out, 0x10)) {
        return;
    }
    CandleUnit* unit = CandleUnitForAbility(ability);
    if (!unit) {
        return;
    }
    const std::uint32_t count = out[1];
    std::uint64_t* entries = *reinterpret_cast<std::uint64_t**>(out + 2);
    if (count == 0 || count > 16 || !entries ||
        !IsWritableAddress(entries, count * sizeof(std::uint64_t))) {
        return;
    }
    std::uint32_t kept = 0;
    int kept_mask = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition d = {};
        ReadBoardPosition(entries[i], &d);
        const int dir = CandleDirectionOf(d.x, d.y);
        if (dir < 0 || unit->lit[dir]) {
            entries[kept++] = entries[i];
            if (dir >= 0) {
                kept_mask |= 1 << dir;
            }
        }
    }
    out[1] = kept;
    if (kept_mask != unit->steer_logged && g_log && InterlockedIncrement(&g_candle_steer_logs) <= 40) {
        unit->steer_logged = kept_mask;
        char text[200];
        if (kept == 0) {
            wsprintfA(text, "candle_steer %s: no lit candle, %s has no way to go",
                      g_candle_steer_rules[unit->rule].tag, g_candle_steer_rules[unit->rule].ability);
        } else {
            char lit[32];
            CandleLitText(*unit, lit, sizeof(lit));
            wsprintfA(text, "candle_steer %s: %s keeps %u of %u directions (lit: %s)",
                      g_candle_steer_rules[unit->rule].tag, g_candle_steer_rules[unit->rule].ability,
                      kept, count, lit);
        }
        Log(kOwner, text);
    }
}

bool CandleSteerTargetAllowed(void* ability, std::uint64_t target, std::uint64_t reference) {
    if (!g_candle_steer_any) {
        return true;
    }
    CandleUnit* unit = CandleUnitForAbility(ability);
    int mode = -1;
    if (!unit || !ReadAt(ability, kAbilityTargetModeOffset, &mode)) {
        return true;
    }
    BoardPosition at = {};
    if (mode == 1 || mode == 2) {
        ReadBoardPosition(reference, &at);
        const int dir = CandleDirectionOf(at.x, at.y);
        return dir < 0 || unit->lit[dir];
    }
    if (mode != 0) {
        return true;
    }
    int cx2 = 0, cy2 = 0;
    ReadBoardPosition(target, &at);
    if (!CandleCasterCenter2(unit->unit, &cx2, &cy2)) {
        return true;
    }
    const int dir = CandleDirectionOf(at.x * 2 - cx2, at.y * 2 - cy2);
    return dir >= 0 && unit->lit[dir];
}

constexpr std::uint32_t kCharacterCancelPrimedRva = 0x11B7A0;
constexpr unsigned char kExpectedCharacterCancelPrimedPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x60,
};
using CharacterCancelPrimedFn = void(__fastcall*)(void* character);
CharacterCancelPrimedFn g_character_cancel_primed = nullptr;
volatile LONG g_logged_candle_no_cancel = 0;

bool CandleFactionsOppose(int a, int b) {
    const bool player_a = a == 0 || a == 1;
    const bool player_b = b == 0 || b == 1;
    return (player_a && b == 2) || (player_b && a == 2);
}

int CandleLaneFoes(void* character, int dir) {
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0, width = 0, height = 0;
    int faction = -1;
    if (!ReadUnitFootprint(character, &min_x, &min_y, &max_x, &max_y, &width, &height) ||
        !ReadAt(character, kCharacterFactionOffset, &faction)) {
        return 0;
    }
    void* units[64];
    const int count = CollectBoardUnits(character, units, 64);
    int foes = 0;
    for (int i = 0; i < count; ++i) {
        int other = -1;
        int ux0 = 0, uy0 = 0, ux1 = 0, uy1 = 0, uw = 0, uh = 0;
        if (units[i] == character || UnitIsDead(units[i]) ||
            !ReadAt(units[i], kCharacterFactionOffset, &other) || !CandleFactionsOppose(faction, other) ||
            !ReadUnitFootprint(units[i], &ux0, &uy0, &ux1, &uy1, &uw, &uh)) {
            continue;
        }
        const bool rows = uy0 <= max_y && uy1 >= min_y;
        const bool columns = ux0 <= max_x && ux1 >= min_x;
        const bool in_lane = dir == 0   ? rows && ux1 > max_x
                             : dir == 1 ? columns && uy1 > max_y
                             : dir == 2 ? rows && ux0 < min_x
                                        : columns && uy0 < min_y;
        if (in_lane) {
            ++foes;
        }
    }
    return foes;
}

void CandleSteerPrimedUpdate(void* character) {
    if (!g_candle_steer_any || !character) {
        return;
    }
    void* primed = nullptr;
    if (!ReadAt(character, kCharacterPrimedAbilityOffset, &primed) || !primed) {
        return;
    }
    CandleUnit* unit = FindCandleUnit(character, false);
    int mode = -1;
    if (!unit || !g_candle_steer_rules[unit->rule].ability[0] ||
        !AbilityHasId(primed, g_candle_steer_rules[unit->rule].ability) ||
        !ReadAt(primed, kAbilityTargetModeOffset, &mode) || (mode != 1 && mode != 2)) {
        return;
    }
    char* offset_at = static_cast<char*>(character) + kCharacterPrimedOffsetOffset;
    BoardPosition offset{};
    if (!IsWritableAddress(offset_at, sizeof(std::uint64_t)) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(offset_at), &offset)) {
        return;
    }
    const int dir = CandleDirectionOf(offset.x, offset.y);
    if (dir < 0 || unit->lit[dir]) {
        return;
    }
    static const int kTurns[3] = {1, 3, 2};
    int best = -1;
    int best_foes = -1;
    for (int turn : kTurns) {
        const int d = (dir + turn) % 4;
        if (!unit->lit[d]) {
            continue;
        }
        const int foes = CandleLaneFoes(character, d);
        if (foes > best_foes) {
            best = d;
            best_foes = foes;
        }
    }
    const CandleSteerRule& rule = g_candle_steer_rules[unit->rule];
    char text[200];
    if (best < 0) {
        if (!g_character_cancel_primed) {
            LogOnce(&g_logged_candle_no_cancel, kOwner,
                    "candle_steer: no lit candle but CancelPrimed is unavailable; the primed ability keeps its way");
            return;
        }
        g_character_cancel_primed(character);
        if (g_log && InterlockedIncrement(&g_candle_change_logs) <= 120) {
            wsprintfA(text, "candle_steer %s: no lit candle, the primed %s was called off", rule.tag,
                      rule.ability);
            Log(kOwner, text);
        }
        return;
    }
    static const int kStepX[4] = {1, 0, -1, 0};
    static const int kStepY[4] = {0, 1, 0, -1};
    const int ax = offset.x < 0 ? -offset.x : offset.x;
    const int ay = offset.y < 0 ? -offset.y : offset.y;
    const int reach = ax > ay ? ax : ay;
    *reinterpret_cast<std::uint64_t*>(offset_at) =
        PackBoardPosition(BoardPosition{kStepX[best] * reach, kStepY[best] * reach});
    if (g_log && InterlockedIncrement(&g_candle_change_logs) <= 120) {
        wsprintfA(text, "candle_steer %s: the %s candle is out, the primed %s turned to %s (%d foes in line)",
                  rule.tag, kCandleSideNames[dir], rule.ability, kCandleSideNames[best], best_foes);
        Log(kOwner, text);
    }
}

using DisplayTypeFn = int(__fastcall*)(const void* object);
std::uintptr_t g_candle_image_end = 0;

bool CandleInGameImage(const void* p) {
    if (!g_candle_image_end) {
        DWORD size = 0;
        g_candle_image_end = g_game_base && ReadPeImageSize(g_game_base, &size) ? g_game_base + size : 1;
    }
    const auto at = reinterpret_cast<std::uintptr_t>(p);
    return at > g_game_base && at < g_candle_image_end;
}

int CandleDisplayType(const void* object) {
    const void* const* vtable = nullptr;
    if (!ReadAt(object, 0, &vtable) || !CandleInGameImage(vtable) ||
        !IsReadableAddress(vtable, sizeof(void*)) || !CandleInGameImage(vtable[0])) {
        return 0;
    }
    return reinterpret_cast<DisplayTypeFn>(const_cast<void*>(vtable[0]))(object);
}

bool CandleDisplayFlips(const unsigned char* object) {
    float m[4] = {};
    if (!IsReadableAddress(object + kDisplayMatrixOffset, sizeof(m))) {
        return false;
    }
    MemoryCopyBytes(m, object + kDisplayMatrixOffset, sizeof(m));
    return m[0] * m[1] - m[2] * m[3] < 0.0f;
}

bool CandleTransformFlips(void* renderer) {
    const char* transform = nullptr;
    double scale[4] = {};
    if (!ReadAt(renderer, kRendererTransformOffset, &transform) || !transform ||
        !ReadAt(transform, 0x98, &scale[0]) || !ReadAt(transform, 0xA0, &scale[1]) ||
        !ReadAt(transform, 0xB8, &scale[2]) || !ReadAt(transform, 0xC0, &scale[3])) {
        return false;
    }
    return scale[0] * scale[1] * scale[2] * scale[3] < 0.0;
}

int CandleFlameCorner(const unsigned char* object, const CandleSteerRule& rule) {
    const char* name = nullptr;
    if (!ReadAt(object, kDisplayNameOffset, &name) || !name) {
        return -1;
    }
    for (int c = 0; c < 4; ++c) {
        const SIZE_T length = StringLength(rule.flames[c]);
        if (length && IsReadableAddress(name, length + 1) &&
            MemoryEquals(name, rule.flames[c], length) && name[length] == 0) {
            return c;
        }
    }
    return -1;
}

struct CandleFlameWalk {
    const CandleSteerRule* rule;
    const CandleUnit* unit;
    int nodes;
    int found;
};

void CandleFlameVisit(unsigned char* clip, int depth, bool flipped, CandleFlameWalk* walk) {
    std::uint32_t count = 0;
    const void* const* slots = ClipSlots(clip, &count);
    if (!slots) {
        return;
    }
    const bool mirrored = flipped != CandleDisplayFlips(clip);
    for (std::uint32_t i = 0; i < count && walk->nodes < kCandleFlameMaxNodes; ++i) {
        auto* child = static_cast<unsigned char*>(const_cast<void*>(slots[i]));
        if (!child) {
            continue;
        }
        ++walk->nodes;
        const int corner = CandleFlameCorner(child, *walk->rule);
        if (corner >= 0) {
            const int screen = mirrored ? (corner ^ 1) : corner;
            const bool lit = walk->unit->lit[kCandleCornerDirection[screen]];
            unsigned char* flags = child + kDisplayFlagsOffset;
            if (IsWritableAddress(flags, 1)) {
                const unsigned char want = lit ? static_cast<unsigned char>(*flags | kDisplayVisibleBit)
                                               : static_cast<unsigned char>(*flags & ~kDisplayVisibleBit);
                if (want != *flags) {
                    *flags = want;
                }
            }
            ++walk->found;
            continue;
        }
        if (depth + 1 < kCandleFlameMaxDepth) {
            const int type = CandleDisplayType(child);
            if (type == 1 || type == 2) {
                CandleFlameVisit(child, depth + 1, mirrored, walk);
            }
        }
    }
}

void CandleFlamesBeforeDraw(void* renderer) {
    if (!g_candle_steer_any || !renderer) {
        return;
    }
    void* entity = nullptr;
    if (!ReadAt(renderer, 0x18, &entity) || !entity) {
        return;
    }
    for (CandleUnit& unit : g_candle_units) {
        if (!unit.unit || unit.entity != entity) {
            continue;
        }
        void* unit_entity = nullptr;
        if (!ReadAt(unit.unit, 0x18, &unit_entity) || unit_entity != entity) {
            unit = {};
            continue;
        }
        unsigned char* root = nullptr;
        if (!ReadAt(renderer, kRendererRootClipOffset, &root) || !root) {
            return;
        }
        const int type = CandleDisplayType(root);
        if (type != 1 && type != 2) {
            return;
        }
        CandleFlameWalk walk = {&g_candle_steer_rules[unit.rule], &unit, 0, 0};
        CandleFlameVisit(root, 0, CandleTransformFlips(renderer), &walk);
        if (walk.found > 0) {
            LogOnce(&g_logged_candle_flames, kOwner, "candle_steer: flame instances found and set");
        } else if (FollowUpCharacterAlive(unit.unit)) {
            LogOnce(&g_logged_candle_no_flames, kOwner,
                    "candle_steer: no instance with a flames= name in the unit's clip");
        }
        return;
    }
}
