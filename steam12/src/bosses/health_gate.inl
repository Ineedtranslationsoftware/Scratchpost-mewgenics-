constexpr int kMaxHealthGateRules = 4;
constexpr int kMaxHealthGateLines = 8;
constexpr int kMaxHealthGateUnits = 8;
constexpr int kHealthGatePad = 1000000;
constexpr int kHealthGateRealUnit = 0x4C2;

struct HealthGateRule {
    char tag[kIdBufSize];
    int lines[kMaxHealthGateLines];
    int line_count;
    bool shield;
    char cast[kMaxHealthGateLines][kIdBufSize];
    int cast_count;
    char flee[kIdBufSize];
    char status[kIdBufSize];
    char marker[kIdBufSize];
    int block;
};
HealthGateRule g_health_gate_rules[kMaxHealthGateRules] = {};
int g_health_gate_rule_count = 0;
int g_health_gate_build = 0;

struct HealthGateUnit {
    void* unit;
    void* battle;
    std::uint64_t generation;
    int rule;
    int reached;
    bool padded;
    bool recounting;
    bool blocked;
    unsigned block_turn;
    int block_round;
    int block_turns_left;
    void* attacker;
    std::uint64_t attacker_generation;
};
HealthGateUnit g_health_gate_units[kMaxHealthGateUnits] = {};
int g_health_gate_unit_next = 0;
volatile LONG g_health_gate_logs = 0;
volatile LONG g_logged_health_gate_cast = 0;

void CarriedBombOwnerGate(void* unit);
const void* CarriedBombFilter(void* character, const void* damage_instance, unsigned char* copy);
void HealthGateShowStatus(HealthGateUnit& g);

void HealthGateLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_health_gate_logs) <= 80) {
        Log(kOwner, text);
    }
}

int SplitRuleList(const char* text, char out[][kIdBufSize], int max) {
    int n = 0;
    while (*text && n < max) {
        SIZE_T length = 0;
        while (text[length] && text[length] != ',') {
            ++length;
        }
        if (length > 0 && length < kIdBufSize) {
            MemoryCopyBytes(out[n], text, length);
            out[n][length] = 0;
            ++n;
        }
        text += length;
        if (*text == ',') {
            ++text;
        }
    }
    return n;
}

void BuildHealthGateRules() {
    g_health_gate_rule_count = 0;
    ++g_health_gate_build;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "health_gate")) {
            continue;
        }
        if (g_health_gate_rule_count >= kMaxHealthGateRules) {
            Log(kOwner, "rules: too many health_gate lines, the rest are ignored");
            break;
        }
        HealthGateRule& out = g_health_gate_rules[g_health_gate_rule_count];
        out = {};
        CopyRuleText(out.tag, sizeof(out.tag), rule.passive);
        char text[512] = {};
        char parts[kMaxHealthGateLines][kIdBufSize] = {};
        if (GetRuleArg(rule.args, "lines", text, sizeof(text))) {
            const int n = SplitRuleList(text, parts, kMaxHealthGateLines);
            for (int p = 0; p < n; ++p) {
                int value = 0;
                for (const char* c = parts[p]; *c >= '0' && *c <= '9' && value < 1000000; ++c) {
                    value = value * 10 + (*c - '0');
                }
                if (value > 0) {
                    out.lines[out.line_count++] = value;
                }
            }
        }
        out.shield = RuleArgBool(rule.args, "shield", false);
        if (GetRuleArg(rule.args, "cast", text, sizeof(text))) {
            out.cast_count = SplitRuleList(text, out.cast, kMaxHealthGateLines);
        }
        GetRuleArg(rule.args, "flee", out.flee, sizeof(out.flee));
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        GetRuleArg(rule.args, "marker", out.marker, sizeof(out.marker));
        char block[16] = {};
        GetRuleArg(rule.args, "block", block, sizeof(block));
        out.block = TextEquals(block, "round") ? 2 : TextEquals(block, "turn") ? 1 : 0;
        bool falling = true;
        for (int p = 1; p < out.line_count; ++p) {
            falling = falling && out.lines[p] < out.lines[p - 1];
        }
        if (!out.tag[0] || (out.line_count == 0 && !out.shield) || !falling) {
            Log(kOwner, "rules: health_gate needs a tag and lines= from high to low (or shield=true); line ignored");
            continue;
        }
        ++g_health_gate_rule_count;
    }
}

bool HealthGateRealUnit(const void* unit) {
    return unit && IsReadableAddress(static_cast<const char*>(unit) + kHealthGateRealUnit, 1) &&
           !*(static_cast<const unsigned char*>(unit) + kHealthGateRealUnit);
}

int HealthGateRuleOf(void* unit) {
    if (g_health_gate_rule_count <= 0 || !unit) {
        return -1;
    }
    const void* data = BulletUnitData(unit);
    if (!data) {
        return -1;
    }
    struct Entry {
        const void* data;
        int build;
        int rule;
    };
    static Entry cache[256] = {};
    Entry& entry = cache[(reinterpret_cast<std::uintptr_t>(data) >> 4) % 256];
    if (entry.data == data && entry.build == g_health_gate_build) {
        return entry.rule;
    }
    entry = {data, g_health_gate_build, -1};
    for (int i = 0; i < g_health_gate_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_health_gate_rules[i].tag)) {
            entry.rule = i;
            break;
        }
    }
    return entry.rule;
}

HealthGateUnit* HealthGateTrack(void* unit, int rule, bool create) {
    void* battle = ReadBattleKey(unit);
    std::uint64_t generation = 0;
    if (!battle || !ReadCharacterGeneration(unit, &generation)) {
        return nullptr;
    }
    for (HealthGateUnit& g : g_health_gate_units) {
        if (g.unit == unit && g.battle == battle && g.generation == generation) {
            return &g;
        }
    }
    if (!create) {
        return nullptr;
    }
    HealthGateUnit& g = g_health_gate_units[g_health_gate_unit_next];
    g_health_gate_unit_next = (g_health_gate_unit_next + 1) % kMaxHealthGateUnits;
    g = {};
    g.unit = unit;
    g.battle = battle;
    g.generation = generation;
    g.rule = rule;
    return &g;
}

bool HealthGateNext(const HealthGateUnit& g, bool* shield, int* line) {
    const HealthGateRule& rule = g_health_gate_rules[g.rule];
    int index = g.reached;
    *shield = false;
    if (rule.shield) {
        if (index == 0) {
            *shield = true;
            return true;
        }
        --index;
    }
    if (index >= rule.line_count) {
        return false;
    }
    *line = rule.lines[index];
    return true;
}

bool ForceCastOwned(void* unit, const char* id, const BoardPosition& target, const BoardPosition* facing = nullptr) {
    if (!g_character_find_ability || !unit || !id || !id[0]) {
        return false;
    }
    GameString name;
    void* ability = nullptr;
    if (InitGameString(&name, id)) {
        ability = g_character_find_ability(unit, &name, true);
        FreeGameString(&name);
    }
    if (!ability) {
        LogOnce(&g_logged_health_gate_cast, kOwner, "forced cast: the unit doesn't own the ability; nothing was cast");
        return false;
    }
    if (IsReadableAddress(static_cast<char*>(ability) + kAbilityChargeOffset, sizeof(int))) {
        TurnModeHoldCharge(ability, TurnModeCharge(ability));
    }
    return CastUnitAbilityAt(unit, id, target, facing);
}

int HealthGateFarTile(void* unit, BoardPosition at, int dx, int dy, BoardPosition* out) {
    int width = 0, height = 0, best = 0;
    if (!ReadTacticsGridSize(unit, &width, &height) || (dx == 0 && dy == 0)) {
        return 0;
    }
    for (int step = 1; step < 64; ++step) {
        const BoardPosition p{at.x + dx * step, at.y + dy * step};
        if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) {
            break;
        }
        if (DukeTileFree(unit, p)) {
            *out = p;
            best = step;
        }
    }
    return best;
}

void HealthGateFlee(HealthGateUnit& g) {
    const HealthGateRule& rule = g_health_gate_rules[g.rule];
    BoardPosition at{}, from{};
    if (!rule.flee[0] || !ForecastUnitTile(g.unit, &at)) {
        return;
    }
    int ax = 0, ay = 0;
    if (g.attacker && CharacterGenerationIs(g.attacker, g.attacker_generation) && ForecastUnitTile(g.attacker, &from)) {
        ax = at.x > from.x ? 1 : at.x < from.x ? -1 : 0;
        ay = at.y > from.y ? 1 : at.y < from.y ? -1 : 0;
    }
    const bool wide = std::abs(at.x - from.x) >= std::abs(at.y - from.y);
    const BoardPosition ways[] = {
        wide ? BoardPosition{ax, 0} : BoardPosition{0, ay},
        wide ? BoardPosition{0, ay} : BoardPosition{ax, 0},
        wide ? BoardPosition{0, 1} : BoardPosition{1, 0},
        wide ? BoardPosition{0, -1} : BoardPosition{-1, 0},
        wide ? BoardPosition{-ax, 0} : BoardPosition{0, -ay},
    };
    BoardPosition best{}, tile{};
    int most = 0;
    for (const BoardPosition& way : ways) {
        const int steps = HealthGateFarTile(g.unit, at, way.x, way.y, &tile);
        if (steps > most) {
            most = steps;
            best = tile;
        }
        if (most >= 3) {
            break;
        }
    }
    if (most > 0) {
        ForceCastOwned(g.unit, rule.flee, best);
    }
}

void RunHealthGateCast(std::uintptr_t slot) {
    HealthGateUnit& g = g_health_gate_units[slot % kMaxHealthGateUnits];
    if (!g.unit || !CharacterGenerationIs(g.unit, g.generation) || ReadBattleKey(g.unit) != g.battle ||
        UnitIsDead(g.unit) || g.rule < 0 || g.rule >= g_health_gate_rule_count) {
        return;
    }
    const HealthGateRule& rule = g_health_gate_rules[g.rule];
    BoardPosition at{};
    if (g.blocked) {
        HealthGateShowStatus(g);
    }
    if (rule.cast_count > 0 && g.reached > 0 && ForecastUnitTile(g.unit, &at)) {
        const int index = g.reached - 1 < rule.cast_count ? g.reached - 1 : rule.cast_count - 1;
        ForceCastOwned(g.unit, rule.cast[index], at);
    }
    HealthGateFlee(g);
}

void HealthGateShowStatus(HealthGateUnit& g) {
    const HealthGateRule& rule = g_health_gate_rules[g.rule];
    int have = 0;
    if (rule.status[0] && (!ReadLiveStatusStacksByName(g.unit, rule.status, &have) || have <= 0)) {
        DispatchStatusThroughChain(g.unit, rule.status, 1, g.unit);
    }
}

void HealthGateReach(HealthGateUnit& g, void* attacker) {
    const HealthGateRule& rule = g_health_gate_rules[g.rule];
    ++g.reached;
    g.attacker = attacker;
    g.attacker_generation = 0;
    if (attacker) {
        ReadCharacterGeneration(attacker, &g.attacker_generation);
    }
    if (rule.block) {
        g.blocked = true;
        g.block_turn = g_turn_number;
        g.block_round = BattleRound(g.unit);
        g.block_turns_left = 12;
    }
    char text[160];
    wsprintfA(text, "health_gate: %s reached line %d (health %d)", rule.tag, g.reached, ReadCurrentHealth(g.unit));
    HealthGateLog(text);
    CarriedBombOwnerGate(g.unit);
    const std::uintptr_t slot = static_cast<std::uintptr_t>(&g - g_health_gate_units);
    if (!QueueGameCallback(g.unit, &RunHealthGateCast, slot)) {
        RunHealthGateCast(slot);
    }
}

void HealthGateUnblock(HealthGateUnit& g) {
    const HealthGateRule& rule = g_health_gate_rules[g.rule];
    g.blocked = false;
    int have = 0;
    if (rule.status[0] && !UnitIsDead(g.unit) && ReadLiveStatusStacksByName(g.unit, rule.status, &have) && have > 0) {
        const void* gon = rule.marker[0] ? AbilityDefinitionGon(rule.marker) : nullptr;
        void* node = gon && GonHasField(gon, "health_gate_status") ? GonFieldNode(gon, "health_gate_status") : nullptr;
        RemoveStatusThroughChain(g.unit, node, rule.status, g.unit);
    }
    HealthGateLog("health_gate: a unit can be hurt again");
}

const void* HealthGateFilter(void* character, const void* damage_instance, unsigned char* copy) {
    if (g_health_gate_rule_count <= 0 || !HealthGateRealUnit(character) || HealthGateRuleOf(character) < 0 ||
        !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    HealthGateUnit* g = HealthGateTrack(character, -1, false);
    if (!g || !g->blocked ||
        *reinterpret_cast<const int*>(static_cast<const char*>(damage_instance) + kDamageInstanceAmountOffset) <= 0) {
        return damage_instance;
    }
    MemoryCopyBytes(copy, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(copy + kDamageInstanceAmountOffset) = 0;
    return copy;
}

struct HealthGateWatch {
    HealthGateUnit* g;
    int health;
};

HealthGateWatch HealthGateBefore(void* character) {
    HealthGateWatch watch = {};
    if (g_health_gate_rule_count <= 0 || !HealthGateRealUnit(character)) {
        return watch;
    }
    const int rule = HealthGateRuleOf(character);
    char* base = static_cast<char*>(character);
    if (rule < 0 || UnitIsDead(character) || !IsWritableAddress(base + kCharacterCurrentHealthOffset, sizeof(int)) ||
        !IsWritableAddress(base + kCharacterMaxHealthOffset, sizeof(int))) {
        return watch;
    }
    HealthGateUnit* g = HealthGateTrack(character, rule, true);
    bool shield = false;
    int line = 0;
    if (!g || g->padded || g->blocked || !HealthGateNext(*g, &shield, &line)) {
        return watch;
    }
    int* current = reinterpret_cast<int*>(base + kCharacterCurrentHealthOffset);
    int* maximum = reinterpret_cast<int*>(base + kCharacterMaxHealthOffset);
    if (*current <= 0 || *current > kHealthGatePad || *maximum > kHealthGatePad) {
        return watch;
    }
    watch.g = g;
    watch.health = *current;
    g->padded = true;
    *current += kHealthGatePad;
    *maximum += kHealthGatePad;
    return watch;
}

void HealthGateAfter(void* character, const HealthGateWatch& watch, void* attacker) {
    if (!watch.g) {
        return;
    }
    HealthGateUnit& g = *watch.g;
    g.padded = false;
    char* base = static_cast<char*>(character);
    int* current = reinterpret_cast<int*>(base + kCharacterCurrentHealthOffset);
    int* maximum = reinterpret_cast<int*>(base + kCharacterMaxHealthOffset);
    int health = 0;
    if (*maximum >= kHealthGatePad) {
        *maximum -= kHealthGatePad;
        health = *current - kHealthGatePad;
    } else {
        if (*current <= *maximum) {
            HealthGateLog("health_gate: the health loan was lost inside a hit; that hit took nothing");
        }
        health = *current > *maximum ? *current - kHealthGatePad : *current < watch.health ? *current : watch.health;
    }
    if (UnitIsDead(character)) {
        *current = health < 0 ? health : 0;
        return;
    }
    const HealthGateRule& rule = g_health_gate_rules[g.rule];
    bool shield = false, reached = false;
    int line = 0;
    if (HealthGateNext(g, &shield, &line)) {
        if (shield) {
            int left = 0;
            if (ReadAt(character, kCharacterShieldOffset, &left) && left <= 0) {
                health = watch.health;
                reached = true;
            } else if (rule.line_count > 0 && watch.health > rule.lines[0] && health < rule.lines[0]) {
                health = rule.lines[0];
            }
        } else if (health <= line) {
            const int floor = watch.health < line ? watch.health : line;
            if (health < floor) {
                health = floor;
            }
            reached = true;
        }
    }
    if (health < 1) {
        health = 1;
    }
    *current = health;
    if (reached) {
        HealthGateReach(g, attacker);
    }
}

CharacterRefreshFn g_original_recompute_stats = nullptr;
volatile LONG g_logged_health_gate_recount = 0;

void RecountOriginal(void* unit, void* ability, char flag) {
    int delirium_keep = 0;
    const bool delirium = DeliriumRecountBefore(unit, &delirium_keep);
    if (g_original_recompute_stats) {
        g_original_recompute_stats(unit, ability, flag);
    }
    if (delirium) {
        DeliriumRecountAfter(unit, delirium_keep);
    }
}

void __fastcall Hook_CharacterRecomputeStats(void* unit, void* ability, char flag) {
    HealthGateUnit* g = nullptr;
    if (g_health_gate_rule_count > 0 && unit) {
        for (HealthGateUnit& slot : g_health_gate_units) {
            if (slot.unit == unit && slot.padded && !slot.recounting) {
                g = &slot;
                break;
            }
        }
    }
    char* base = static_cast<char*>(unit);
    int* current = g ? reinterpret_cast<int*>(base + kCharacterCurrentHealthOffset) : nullptr;
    int* maximum = g ? reinterpret_cast<int*>(base + kCharacterMaxHealthOffset) : nullptr;
    if (!g || !IsWritableAddress(current, sizeof(int)) || !IsWritableAddress(maximum, sizeof(int)) ||
        *current < kHealthGatePad / 2) {
        RecountOriginal(unit, ability, flag);
        return;
    }
    LogOnce(&g_logged_health_gate_recount, kOwner, "health_gate: a stat recount inside a hit ran on the real health");
    const int real = *current - kHealthGatePad;
    const int shown = real < 1 ? 1 : real;
    *current = shown;
    if (*maximum >= kHealthGatePad / 2) {
        *maximum -= kHealthGatePad;
    }
    g->recounting = true;
    RecountOriginal(unit, ability, flag);
    g->recounting = false;
    *current += kHealthGatePad + (real - shown);
    *maximum += kHealthGatePad;
}

void GatedReceiveDamage(void* character, const void* damage_instance) {
    if (!g_original_receive_damage) {
        return;
    }
    alignas(8) unsigned char copy[kDamageInstanceBytes];
    damage_instance = HealthGateFilter(character, damage_instance, copy);
    alignas(8) unsigned char chase_copy[kDamageInstanceBytes];
    damage_instance = CarriedBombFilter(character, damage_instance, chase_copy);
    const HealthGateWatch watch = HealthGateBefore(character);
    g_original_receive_damage(character, damage_instance);
    HealthGateAfter(character, watch, DamageInstanceAttacker(damage_instance));
}

void HealthGateTurnBegin(void* character) {
    if (g_health_gate_rule_count <= 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    for (HealthGateUnit& g : g_health_gate_units) {
        if (!g.unit || g.battle != battle || !g.blocked || !CharacterGenerationIs(g.unit, g.generation)) {
            continue;
        }
        const HealthGateRule& rule = g_health_gate_rules[g.rule];
        bool over = rule.block == 1 && g_turn_number != g.block_turn;
        if (rule.block == 2) {
            const int round = BattleRound(g.unit);
            over = round > 0 && g.block_round > 0 ? round != g.block_round : --g.block_turns_left <= 0;
        }
        if (over) {
            HealthGateUnblock(g);
        } else if (g.unit == character) {
            HealthGateShowStatus(g);
        }
    }
    const int rule = HealthGateRealUnit(character) ? HealthGateRuleOf(character) : -1;
    if (rule < 0 || UnitIsDead(character)) {
        return;
    }
    HealthGateUnit* g = HealthGateTrack(character, rule, true);
    bool shield = false;
    int line = 0;
    if (g && !g->blocked && HealthGateNext(*g, &shield, &line) && !shield && ReadCurrentHealth(character) > 0 &&
        ReadCurrentHealth(character) <= line) {
        HealthGateReach(*g, nullptr);
    }
}
