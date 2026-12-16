constexpr int kMaxHungerRules = 4;
constexpr int kMaxHungerMods = 8;
constexpr int kMaxHungerStates = 16;
constexpr int kMaxFrenzyHitUnits = 16;
constexpr int kHungerNumberCols = 10;
constexpr int kHungerNumberCells = 101;
constexpr float kHungerNumberX = 0.84f;
constexpr float kHungerNumberY = 0.80f;

struct HungerRule {
    char owner[kIdBufSize];
    char cls[64];
    int per_turn;
    int max;
    int damage_every;
    char percent_status[kIdBufSize];
    char turn[kIdBufSize];
    char status[kIdBufSize];
    int status_stacks;
    int attacks;
    int moves;
    char end[kIdBufSize];
    char meter[96];
    int frames;
    int spin;
    int spin_ms;
    int corner;
    int hud_x;
    int hud_y;
    int scale;
    int throb;
    int spread;
    int corpse_score;
};
HungerRule g_hunger_rules[kMaxHungerRules] = {};
int g_hunger_rule_count = 0;

struct HungerMod {
    char passive[kIdBufSize];
    int floor[2];
    int damage[2];
    int turn_cap[2];
    int below[2];
    int below_every;
    char below_plus[kIdBufSize];
    char below_minus[2][kIdBufSize];
    int below_attack_at;
    char below_attack[2][kIdBufSize];
    char below_plain[kIdBufSize];
    int below_immobile[2];
    int extra_every[2];
};

struct HungerStarve {
    char passive[kIdBufSize];
    char status[2][kIdBufSize];
};
constexpr int kMaxHungerStarves = 4;
HungerStarve g_hunger_starves[kMaxHungerStarves] = {};
int g_hunger_starve_count = 0;
HungerMod g_hunger_mods[kMaxHungerMods] = {};
int g_hunger_mod_count = 0;

struct HungerState {
    void* character;
    void* battle;
    int rule;
    int value;
    bool pending;
    bool frenzy;
    int pending_round;
    int damage_up;
    int percent_given;
    bool starve;
    char starve_status[kIdBufSize];
    int below_plus_given;
    int below_minus_given;
    char below_minus_status[kIdBufSize];
    void* frenzy_hit[kMaxFrenzyHitUnits];
    int frenzy_hit_count[kMaxFrenzyHitUnits];
};
HungerState g_hunger_states[kMaxHungerStates] = {};

void* g_corner_meter_unit = nullptr;

volatile LONG g_logged_hunger_turn = 0;
volatile LONG g_logged_hunger_full = 0;
volatile LONG g_logged_hunger_frenzy = 0;
volatile LONG g_logged_hunger_frenzy_end = 0;
volatile LONG g_logged_hunger_change = 0;
volatile LONG g_logged_hunger_damage_up = 0;
volatile LONG g_logged_hunger_damage_up_lost = 0;
volatile LONG g_logged_hunger_percent = 0;
volatile LONG g_logged_hunger_starve = 0;
volatile LONG g_logged_hunger_end_missing = 0;
volatile LONG g_logged_hunger_spread = 0;
volatile LONG g_logged_hunger_corpse = 0;
volatile LONG g_hunger_logs = 0;

void BuildHungerRules() {
    g_hunger_rule_count = 0;
    g_hunger_mod_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_hunger_mod_count < kMaxHungerMods; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "hunger_mod")) {
            continue;
        }
        HungerMod& mod = g_hunger_mods[g_hunger_mod_count];
        mod = {};
        CopyRuleText(mod.passive, kIdBufSize, rule.passive);
        mod.floor[0] = RuleArgInt(rule.args, "floor1", 0);
        mod.floor[1] = RuleArgInt(rule.args, "floor2", mod.floor[0]);
        mod.damage[0] = RuleArgInt(rule.args, "damage1", 1);
        mod.damage[1] = RuleArgInt(rule.args, "damage2", mod.damage[0]);
        mod.turn_cap[0] = RuleArgInt(rule.args, "turn_cap1", 0);
        mod.turn_cap[1] = RuleArgInt(rule.args, "turn_cap2", mod.turn_cap[0]);
        mod.below[0] = RuleArgInt(rule.args, "below1", 0);
        mod.below[1] = RuleArgInt(rule.args, "below2", mod.below[0]);
        mod.below_every = RuleArgInt(rule.args, "below_every", 10);
        mod.below_every = mod.below_every < 1 ? 1 : mod.below_every;
        GetRuleArg(rule.args, "below_plus", mod.below_plus, sizeof(mod.below_plus));
        GetRuleArg(rule.args, "below_minus1", mod.below_minus[0], sizeof(mod.below_minus[0]));
        GetRuleArg(rule.args, "below_minus2", mod.below_minus[1], sizeof(mod.below_minus[1]));
        mod.below_attack_at = RuleArgInt(rule.args, "below_attack_at", 0);
        GetRuleArg(rule.args, "below_attack1", mod.below_attack[0], sizeof(mod.below_attack[0]));
        GetRuleArg(rule.args, "below_attack2", mod.below_attack[1], sizeof(mod.below_attack[1]));
        if (!mod.below_attack[1][0]) {
            CopyIdStringInto(mod.below_attack[1], sizeof(mod.below_attack[1]), mod.below_attack[0]);
        }
        GetRuleArg(rule.args, "below_plain", mod.below_plain, sizeof(mod.below_plain));
        mod.below_immobile[0] = RuleArgInt(rule.args, "below_immobile1", 0);
        mod.below_immobile[1] = RuleArgInt(rule.args, "below_immobile2", 0);
        mod.extra_every[0] = RuleArgInt(rule.args, "extra_every1", 0);
        mod.extra_every[1] = RuleArgInt(rule.args, "extra_every2", mod.extra_every[0]);
        ++g_hunger_mod_count;
    }
    g_hunger_starve_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_hunger_starve_count < kMaxHungerStarves; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "hunger_starve")) {
            continue;
        }
        HungerStarve& starve = g_hunger_starves[g_hunger_starve_count];
        starve = {};
        CopyRuleText(starve.passive, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "status1", starve.status[0], sizeof(starve.status[0]));
        GetRuleArg(rule.args, "status2", starve.status[1], sizeof(starve.status[1]));
        ++g_hunger_starve_count;
    }
    for (int i = 0; i < g_gimmick_rule_count && g_hunger_rule_count < kMaxHungerRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "hunger")) {
            continue;
        }
        HungerRule& out = g_hunger_rules[g_hunger_rule_count];
        out = {};
        CopyRuleText(out.owner, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "class", out.cls, sizeof(out.cls));
        out.per_turn = RuleArgInt(rule.args, "per_turn", 25);
        out.max = RuleArgInt(rule.args, "max", 100);
        out.damage_every = RuleArgInt(rule.args, "damage_every", 20);
        GetRuleArg(rule.args, "percent_status", out.percent_status, sizeof(out.percent_status));
        GetRuleArg(rule.args, "turn", out.turn, sizeof(out.turn));
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        out.status_stacks = RuleArgInt(rule.args, "status_stacks", 1);
        out.attacks = RuleArgInt(rule.args, "attacks", 0);
        out.moves = RuleArgInt(rule.args, "moves", 0);
        GetRuleArg(rule.args, "end", out.end, sizeof(out.end));
        GetRuleArg(rule.args, "meter", out.meter, sizeof(out.meter));
        out.frames = RuleArgInt(rule.args, "frames", 1);
        char corner[24] = {};
        GetRuleArg(rule.args, "corner", corner, sizeof(corner));
        out.corner = TextEquals(corner, "top_right")      ? 1
                     : TextEquals(corner, "bottom_left")  ? 2
                     : TextEquals(corner, "bottom_right") ? 3
                                                          : 0;
        out.hud_x = RuleArgInt(rule.args, "x", 30);
        out.hud_y = RuleArgInt(rule.args, "y", 385);
        out.scale = RuleArgInt(rule.args, "scale", 100);
        out.throb = RuleArgInt(rule.args, "throb", 7);
        out.spread = RuleArgInt(rule.args, "spread", 100);
        out.spread = out.spread < 0 ? 0 : (out.spread > 100 ? 100 : out.spread);
        out.corpse_score = RuleArgInt(rule.args, "corpse_score", 0);
        if (out.frames < 1) {
            out.frames = 1;
        }
        out.spin = RuleArgInt(rule.args, "spin", 1);
        out.spin = out.spin < 1 ? 1 : out.spin;
        out.spin_ms = RuleArgInt(rule.args, "spin_ms", 120);
        out.spin_ms = out.spin_ms < 10 ? 10 : out.spin_ms;
        out.scale = out.scale < 10 ? 10 : out.scale;
        if (out.max <= 0) {
            out.max = 100;
        }
        ++g_hunger_rule_count;
    }
    for (HungerState& state : g_hunger_states) {
        state = {};
    }
}

int FindHungerRule(void* character) {
    if (g_hunger_rule_count == 0 || !character ||
        !IsReadableAddress(static_cast<const char*>(character) + kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return -1;
    }
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
    const bool class_readable = cat && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20);
    for (int i = 0; i < g_hunger_rule_count; ++i) {
        const HungerRule& rule = g_hunger_rules[i];
        if (rule.cls[0] &&
            (!class_readable || !StdStringEquals(cat + kCatDataClassStringOffset, rule.cls))) {
            continue;
        }
        if (!TextEquals(rule.owner, "*") && !OwnerHasId(character, rule.owner)) {
            continue;
        }
        return i;
    }
    return -1;
}

struct HungerModValues {
    int floor;
    int damage;
    int turn_cap;
    int extra_every;
};

HungerModValues HungerModsFor(void* character, int rule) {
    const int max = g_hunger_rules[rule].max;
    HungerModValues out = {0, 1, max, 0};
    for (int i = 0; i < g_hunger_mod_count; ++i) {
        int level = 1;
        if (!CharacterHasPassive(character, g_hunger_mods[i].passive, &level)) {
            continue;
        }
        const HungerMod& mod = g_hunger_mods[i];
        const int tier = level >= 2 ? 1 : 0;
        const int floor = mod.floor[tier] * max / 100;
        out.floor = floor > out.floor ? floor : out.floor;
        out.damage = mod.damage[tier] > out.damage ? mod.damage[tier] : out.damage;
        if (mod.extra_every[tier] > 0 &&
            (out.extra_every == 0 || mod.extra_every[tier] < out.extra_every)) {
            out.extra_every = mod.extra_every[tier];
        }
        if (mod.turn_cap[tier] > 0) {
            const int cap = mod.turn_cap[tier] * max / 100;
            out.turn_cap = cap < out.turn_cap ? cap : out.turn_cap;
        }
    }
    out.floor = out.floor >= max ? max - 1 : out.floor;
    return out;
}

int HungerFloor(void* character, int rule) {
    return HungerModsFor(character, rule).floor;
}

const HungerMod* HungerBelowMod(void* character, int* tier) {
    for (int i = 0; i < g_hunger_mod_count; ++i) {
        int level = 1;
        if (!CharacterHasPassive(character, g_hunger_mods[i].passive, &level)) {
            continue;
        }
        const int t = level >= 2 ? 1 : 0;
        if (g_hunger_mods[i].below[t] > 0) {
            if (tier) *tier = t;
            return &g_hunger_mods[i];
        }
    }
    return nullptr;
}

int HungerLowest(void* character, int rule) {
    const int floor = HungerFloor(character, rule);
    if (floor > 0) {
        return floor;
    }
    int tier = 0;
    const HungerMod* mod = HungerBelowMod(character, &tier);
    return mod ? -(mod->below[tier] * g_hunger_rules[rule].max / 100) : 0;
}

const HungerStarve* HungerStarveFor(void* character, int* tier) {
    for (int i = 0; i < g_hunger_starve_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(character, g_hunger_starves[i].passive, &level)) {
            if (tier) *tier = level >= 2 ? 1 : 0;
            return &g_hunger_starves[i];
        }
    }
    return nullptr;
}

HungerState* FindHungerState(void* character, bool create) {
    if (!character || g_hunger_rule_count == 0) {
        return nullptr;
    }
    void* battle = ReadBattleKey(character);
    for (HungerState& state : g_hunger_states) {
        if (state.character != character) {
            continue;
        }
        if (!MeterOwnerEnabled(character, g_hunger_rules[state.rule].owner)) return nullptr;
        if (state.battle != battle) {
            if (!create) {
                return nullptr;
            }
            const int rule = FindHungerRule(character);
            if (rule < 0) {
                state = {};
                return nullptr;
            }
            state = {};
            state.character = character;
            state.battle = battle;
            state.rule = rule;
            state.value = HungerFloor(character, rule);
        }
        return &state;
    }
    if (!create) {
        return nullptr;
    }
    const int rule = FindHungerRule(character);
    if (rule < 0) {
        return nullptr;
    }
    HungerState* slot = nullptr;
    for (HungerState& state : g_hunger_states) {
        if (!state.character) {
            slot = &state;
            break;
        }
    }
    if (!slot) {
        for (HungerState& state : g_hunger_states) {
            if (state.battle != battle) {
                slot = &state;
                break;
            }
        }
    }
    if (!slot) {
        return nullptr;
    }
    *slot = {};
    slot->character = character;
    slot->battle = battle;
    slot->rule = rule;
    slot->value = HungerFloor(character, rule);
    return slot;
}

void LogHunger(const char* what, const HungerState* state) {
    if (!g_log || !state || InterlockedIncrement(&g_hunger_logs) > 64) {
        return;
    }
    char text[160];
    wsprintfA(text, "hunger: %s (now %d%s%s)", what, state->value,
              state->pending ? ", bonus turn waiting" : "",
              state->frenzy ? ", frenzy" : "");
    Log(kOwner, text);
}

bool HungerIsRepeatTurn(void* character) {
    if (!character || !g_turn_manager_getter) {
        return false;
    }
    void* manager = g_turn_manager_getter(character);
    if (!manager || !IsReadableAddress(static_cast<char*>(manager) + 0x118, 0x18)) {
        return false;
    }
    TurnNode* sentinel = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    TurnNode* current = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x128);
    if (!sentinel || !current) {
        return false;
    }
    int guard = 0;
    for (TurnNode* node = sentinel->next; node && node != sentinel && node != current;
         node = node->next) {
        if (++guard > 256 || !IsReadableAddress(node, sizeof(TurnNode))) {
            return false;
        }
        if (node->kind != 7 && node->character == character) {
            return true;
        }
    }
    return false;
}

void HungerSyncPercent(HungerState* state, void* character) {
    const HungerRule& rule = g_hunger_rules[state->rule];
    if (!rule.percent_status[0]) {
        return;
    }
    const int want = state->value > 0 ? state->value * 100 / rule.max : 0;
    const int delta = want - state->percent_given;
    if (delta != 0) {
        DispatchStatusThroughChain(character, rule.percent_status, delta, character);
    }
    state->percent_given = want;
    LogOnce(&g_logged_hunger_percent, kOwner, "hunger: the meter changed its percent_status stacks");
}

volatile LONG g_logged_hunger_attack = 0;
volatile LONG g_logged_hunger_attack_no_id = 0;
void HungerBelowAttackSync(void* character) {
    HungerState* state = FindHungerState(character, false);
    int tier = 0;
    const HungerMod* mod = state ? HungerBelowMod(character, &tier) : nullptr;
    if (!mod || mod->below_attack_at <= 0 || !mod->below_plain[0]) {
        return;
    }
    const int at = -(mod->below_attack_at * g_hunger_rules[state->rule].max / 100);
    const char* want = state->value <= at && mod->below_attack[tier][0] ? mod->below_attack[tier] : mod->below_plain;
    char current[kIdBufSize] = {};
    const void* basic = *reinterpret_cast<void* const*>(static_cast<char*>(character) + 0xD8);
    if (!basic || !DukeAbilityId(basic, current, sizeof(current)) || TextEquals(current, want)) {
        return;
    }
    if (!TextEquals(current, mod->below_plain) && !TextEquals(current, mod->below_attack[0]) &&
        !TextEquals(current, mod->below_attack[1])) {
        return;
    }
    const void* gon = AbilityDefinitionGon(want);
    void* node = gon ? GonFieldNode(gon, "hunger_attack_id") : nullptr;
    if (GonNodeType(node) == 0) {
        LogOnce(&g_logged_hunger_attack_no_id, kOwner, "hunger: a below_attack ability has no hunger_attack_id field");
        return;
    }
    DispatchEffectNode(character, "TransformBasicAttack", node);
    LogOnce(&g_logged_hunger_attack, kOwner, "hunger: the basic attack changed with the meter under 0");
}

void RunHungerBelowAttackSync(std::uintptr_t payload) {
    void* character = reinterpret_cast<void*>(payload);
    if (character && FollowUpCharacterAlive(character)) {
        HungerBelowAttackSync(character);
    }
}

volatile LONG g_logged_hunger_below = 0;
void HungerSyncBelow(HungerState* state, void* character) {
    int tier = 0;
    const HungerMod* mod = HungerBelowMod(character, &tier);
    if (!mod && state->below_plus_given == 0 && state->below_minus_given == 0) {
        return;
    }
    const int max = g_hunger_rules[state->rule].max;
    const int steps = (mod && state->value < 0) ? (-state->value * 100 / max) / mod->below_every : 0;
    if (mod && mod->below_plus[0]) {
        const int delta = steps - state->below_plus_given;
        if (delta != 0) {
            DispatchStatusThroughChain(character, mod->below_plus, delta, character);
            state->below_plus_given = steps;
        }
    }
    const char* minus = mod ? mod->below_minus[tier] : "";
    if (minus[0] && !state->below_minus_status[0]) {
        CopyIdStringInto(state->below_minus_status, sizeof(state->below_minus_status), minus);
    }
    if (state->below_minus_status[0]) {
        const int want = minus[0] ? steps : 0;
        const int delta = want - state->below_minus_given;
        if (delta != 0) {
            DispatchStatusThroughChain(character, state->below_minus_status, -delta, character);
            state->below_minus_given = want;
        }
    }
    if (mod && mod->below_attack_at > 0 &&
        !QueueGameCallback(character, &RunHungerBelowAttackSync, reinterpret_cast<std::uintptr_t>(character))) {
        HungerBelowAttackSync(character);
    }
    LogOnce(&g_logged_hunger_below, kOwner, "hunger: the meter under 0 changed its stacks");
}

void HungerSyncDamageUp(HungerState* state, void* character) {
    if (!state || !character) {
        return;
    }
    HungerSyncPercent(state, character);
    HungerSyncBelow(state, character);
    const HungerRule& rule = g_hunger_rules[state->rule];
    const HungerModValues mods = HungerModsFor(character, state->rule);
    int want = rule.damage_every > 0 && state->value > 0
                   ? state->value / rule.damage_every * mods.damage
                   : 0;
    if (mods.extra_every > 0 && state->value > 0 && rule.max > 0) {
        want += state->value * 100 / rule.max / mods.extra_every;
    }
    int delta = want - state->damage_up;
    if (delta == 0) {
        return;
    }
    if (delta < 0) {
        const int have = ReadStatusStacks(character, "DamageUp");
        if (have < state->damage_up) {
            state->damage_up = have > 0 ? have : 0;
            LogOnce(&g_logged_hunger_damage_up_lost, kOwner,
                    "hunger: some of the meter's Damage Up was gone, took back only the rest");
            delta = want - state->damage_up;
        }
    }
    if (delta != 0) {
        DispatchStatusThroughChain(character, "DamageUp", delta, character);
    }
    state->damage_up = want;
    LogOnce(&g_logged_hunger_damage_up, kOwner, "hunger: the meter changed its Damage Up stacks");
}

void HungerAdd(HungerState* state, void* character, int delta) {
    if (!state || !character || delta == 0) {
        return;
    }
    const HungerRule& rule = g_hunger_rules[state->rule];
    if (state->pending || state->frenzy) {
        return;
    }
    const int lowest = HungerLowest(character, state->rule);
    const int before = state->value;
    int value = state->value + delta;
    value = value < lowest ? lowest : (value > rule.max ? rule.max : value);
    state->value = value;
    HungerSyncDamageUp(state, character);
    if (value < rule.max) {
        int tier = 0;
        const HungerStarve* starve = (before > 0 && value <= 0) ? HungerStarveFor(character, &tier) : nullptr;
        if (!starve) {
            return;
        }
        state->pending = true;
        state->starve = true;
        CopyIdStringInto(state->starve_status, sizeof(state->starve_status), starve->status[tier]);
        state->pending_round = BattleRound(character);
        if (rule.turn[0]) {
            DispatchVanillaEffect(character, rule.turn, 1, character);
        }
        LogOnce(&g_logged_hunger_starve, kOwner, "hunger: the meter hit 0 with hunger_starve, bonus turn given");
        LogHunger("starving", state);
        return;
    }
    state->pending = true;
    state->starve = false;
    state->starve_status[0] = '\0';
    state->pending_round = BattleRound(character);
    if (rule.turn[0]) {
        DispatchVanillaEffect(character, rule.turn, 1, character);
    }
    LogOnce(&g_logged_hunger_full, kOwner, "hunger: the meter is full, bonus turn given");
    LogHunger("full", state);
}

void HungerClearFrenzyHits(HungerState* state) {
    for (int i = 0; i < kMaxFrenzyHitUnits; ++i) {
        state->frenzy_hit[i] = nullptr;
        state->frenzy_hit_count[i] = 0;
    }
}

void HungerTurnBegin(void* character, int turn_kind) {
    if (g_hunger_rule_count == 0 || !character) {
        return;
    }
    HungerState* state = FindHungerState(character, true);
    if (!state) {
        return;
    }
    g_corner_meter_unit = character;
    const HungerRule& rule = g_hunger_rules[state->rule];
    const bool repeat = HungerIsRepeatTurn(character);
    if (state->pending && g_log && InterlockedIncrement(&g_hunger_logs) <= 64) {
        char text[160];
        wsprintfA(text, "hunger: turn while the bonus turn waits: turn_kind=%d repeat=%d round=%d full_in_round=%d",
                  turn_kind, repeat ? 1 : 0, BattleRound(character), state->pending_round);
        Log(kOwner, text);
    }
    if (state->pending && !repeat && state->pending_round >= 0 &&
        BattleRound(character) > state->pending_round) {
        state->pending = false;
        if (!state->starve) {
            state->value = HungerFloor(character, state->rule);
        }
        state->starve = false;
        state->starve_status[0] = '\0';
        HungerSyncDamageUp(state, character);
        LogHunger("the bonus turn never came, meter emptied", state);
    }
    if (state->pending && repeat) {
        state->pending = false;
        state->frenzy = true;
        HungerClearFrenzyHits(state);
        if (rule.status[0] && rule.status_stacks != 0) {
            DispatchStatusThroughChain(character, rule.status, rule.status_stacks, character);
        }
        if (state->starve && state->starve_status[0]) {
            DispatchStatusThroughChain(character, state->starve_status, 1, character);
        }
        if (rule.attacks > 0) {
            DispatchStatusThroughChain(character, "Quivered", rule.attacks, character);
        }
        if (rule.moves > 0) {
            DispatchStatusThroughChain(character, "MoveQuivered", rule.moves, character);
        }
        LogOnce(&g_logged_hunger_frenzy, kOwner, "hunger: the frenzy turn started");
        LogHunger("frenzy turn", state);
        return;
    }
    const int cap = HungerModsFor(character, state->rule).turn_cap;
    int grow = rule.per_turn;
    if (grow > 0 && state->value + grow > cap) {
        grow = state->value >= cap ? 0 : cap - state->value;
    }
    HungerAdd(state, character, grow);
    HungerSyncDamageUp(state, character);
    int tier = 0;
    const HungerMod* below = HungerBelowMod(character, &tier);
    if (below && below->below_immobile[tier] > 0 &&
        state->value <= -(below->below_immobile[tier] * rule.max / 100)) {
        DispatchStatusThroughChain(character, "Immobile", 1, character);
    }
    LogOnce(&g_logged_hunger_turn, kOwner, "hunger: a turn started, the meter grew");
    LogHunger("turn start", state);
}

struct HungerPendingEnd {
    void* unit;
    void* battle;
    void* node;
};
HungerPendingEnd g_hunger_pending_ends[kMaxHungerStates] = {};
int g_hunger_pending_end_next = 0;

void RunHungerEnd(std::uintptr_t payload) {
    HungerPendingEnd& entry = g_hunger_pending_ends[payload % kMaxHungerStates];
    void* unit = entry.unit;
    void* node = entry.node;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
        return;
    }
    DispatchEffectNode(unit, "ForceUseAbility", node);
}

void HungerTurnEnd(void* character) {
    if (g_hunger_rule_count == 0 || !character) {
        return;
    }
    HungerState* state = FindHungerState(character, false);
    if (!state || !state->frenzy) {
        return;
    }
    const HungerRule& rule = g_hunger_rules[state->rule];
    state->frenzy = false;
    if (state->starve) {
        if (state->starve_status[0]) {
            DispatchStatusThroughChain(character, state->starve_status, -1, character);
        }
        state->starve = false;
        state->starve_status[0] = '\0';
    } else {
        state->value = HungerFloor(character, state->rule);
    }
    HungerSyncDamageUp(state, character);
    HungerClearFrenzyHits(state);
    LogOnce(&g_logged_hunger_frenzy_end, kOwner, "hunger: the frenzy turn ended, meter empty");
    LogHunger("frenzy over", state);
    if (!rule.end[0]) {
        return;
    }
    const void* gon = AbilityDefinitionGon(rule.end);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) == 0) {
        LogOnce(&g_logged_hunger_end_missing, kOwner,
                "hunger: the end= ability is missing or has no self_force field");
        return;
    }
    const int slot = g_hunger_pending_end_next;
    g_hunger_pending_end_next = (slot + 1) % kMaxHungerStates;
    g_hunger_pending_ends[slot].unit = character;
    g_hunger_pending_ends[slot].battle = ReadBattleKey(character);
    g_hunger_pending_ends[slot].node = node;
    if (!QueueGameCallback(character, &RunHungerEnd, static_cast<std::uintptr_t>(slot))) {
        RunHungerEnd(static_cast<std::uintptr_t>(slot));
    }
}

void ChangeHungerBy(void* caster, int change);

void HungerAfterTrigger(void* ability) {
    if (g_hunger_rule_count == 0 || !ability) {
        return;
    }
    const void* gon = DukeAbilityGon(ability);
    if (!gon || !GonHasField(gon, "hunger_change")) {
        return;
    }
    int change = 0;
    if (!ReadGonSignedInt(gon, "hunger_change", -1000, 1000, &change) || change == 0) {
        return;
    }
    ChangeHungerBy(AbilityCaster(ability), change);
}

void ChangeHungerBy(void* caster, int change) {
    HungerState* state = change != 0 && g_hunger_rule_count > 0 ? FindHungerState(caster, true) : nullptr;
    if (!state) {
        return;
    }
    if (change <= -g_hunger_rules[state->rule].max) {
        change = state->value > 0 ? -state->value : 0;
        if (change == 0) {
            return;
        }
    }
    HungerAdd(state, caster, change);
    LogOnce(&g_logged_hunger_change, kOwner, "hunger: an ability changed the meter");
    LogHunger(change > 0 ? "ability added" : "ability took away", state);
}

constexpr int kHungerCorpseFlagOffset = 0x4C2;

bool HungerIsCorpse(const void* character) {
    const char* flag = static_cast<const char*>(character) + kHungerCorpseFlagOffset;
    return IsReadableAddress(flag, 1) && *flag != 0;
}

void HungerNoteFrenzyHit(HungerState* state, void* victim) {
    if (!victim || HungerIsCorpse(victim)) {
        return;
    }
    int free_slot = -1;
    for (int i = 0; i < kMaxFrenzyHitUnits; ++i) {
        if (state->frenzy_hit[i] == victim) {
            ++state->frenzy_hit_count[i];
            return;
        }
        if (!state->frenzy_hit[i] && free_slot < 0) {
            free_slot = i;
        }
    }
    if (free_slot >= 0) {
        state->frenzy_hit[free_slot] = victim;
        state->frenzy_hit_count[free_slot] = 1;
    }
}

double HungerAiScoreAdjust(void* decider, void* touched, int hits, double score) {
    if (g_hunger_rule_count == 0 || !decider || !touched || touched == decider) {
        return score;
    }
    HungerState* state = nullptr;
    for (HungerState& candidate : g_hunger_states) {
        if (candidate.frenzy && candidate.character == decider &&
            MeterOwnerEnabled(decider, g_hunger_rules[candidate.rule].owner)) {
            state = &candidate;
            break;
        }
    }
    if (!state || state->battle != ReadBattleKey(decider)) {
        return score;
    }
    const HungerRule& rule = g_hunger_rules[state->rule];
    if (HungerIsCorpse(touched)) {
        if (rule.corpse_score <= 0 || hits <= 0) {
            return score;
        }
        LogOnce(&g_logged_hunger_corpse, kOwner,
                "hunger: the frenzy AI scored an attack on a corpse up");
        return score + rule.corpse_score;
    }
    if (rule.spread >= 100 || score <= 0.0) {
        return score;
    }
    for (int i = 0; i < kMaxFrenzyHitUnits; ++i) {
        if (state->frenzy_hit[i] != touched) {
            continue;
        }
        const double keep = rule.spread / 100.0;
        for (int n = 0; n < state->frenzy_hit_count[i] && n < 8; ++n) {
            score *= keep;
        }
        LogOnce(&g_logged_hunger_spread, kOwner,
                "hunger: the frenzy AI scored a unit it already hit down");
        break;
    }
    return score;
}

void HungerNoteDamage(void* victim, const void* damage_instance) {
    if (g_hunger_rule_count == 0 || !victim || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return;
    }
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (amount <= 0 || (type != 1 && type != 2 && type != 4 && type != 11 && type != 12)) {
        return;
    }
    void* source = DukeDamageSource(damage_instance);
    if (!source || source == victim) {
        return;
    }
    HungerState* state = FindHungerState(source, false);
    if (state && state->frenzy) {
        HungerNoteFrenzyHit(state, victim);
    }
}

void* g_hunger_hud_unit = nullptr;
void* g_hunger_hud_battle = nullptr;
double g_hunger_throb_phase = 0.0;
ULONGLONG g_hunger_throb_tick = 0;

bool HungerStateLive(const HungerState& state, void* battle) {
    return state.character && battle && state.battle == battle &&
           ReadBattleKey(state.character) == battle && DukeAlive(state.character) &&
           MeterOwnerEnabled(state.character, g_hunger_rules[state.rule].owner) &&
           g_hunger_rules[state.rule].meter[0];
}

void* CornerMeterBattle() {
    if (g_panel_turn_unit) {
        g_hunger_hud_battle = ReadBattleKey(g_panel_turn_unit);
    }
    return g_hunger_hud_battle;
}

const HungerState* HungerHudState() {
    void* battle = CornerMeterBattle();
    if (!battle || !g_corner_meter_unit || g_panel_turn_unit != g_corner_meter_unit) {
        return nullptr;
    }
    for (const HungerState& state : g_hunger_states) {
        if (state.character == g_corner_meter_unit && HungerStateLive(state, battle)) {
            g_hunger_hud_unit = state.character;
            return &state;
        }
    }
    return nullptr;
}

bool HungerMeterVisible() {
    return g_hunger_rule_count > 0 && g_setting_class_ui && CombatScreenUp() &&
           HungerHudState() != nullptr;
}

float HungerBeat(double phase) {
    const float p = static_cast<float>(phase - std::floor(phase));
    const float a = (p - 0.08f) / 0.07f;
    const float b = (p - 0.30f) / 0.07f;
    return std::exp(-a * a) + 0.55f * std::exp(-b * b);
}

void DrawStomachPicture(const HungerRule& rule, float level, bool full, int percent,
                        int width, int height) {
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    char file[128];
    wsprintfA(file, "%s.png", rule.meter);
    const OverlayImage* image = FindOverlayImage(file);
    if (!image || image->width <= 0) {
        EndShaderLayer();
        return;
    }
    level = full ? 1.0f : (level < 0.0f ? 0.0f : (level > 1.0f ? 1.0f : level));
    const int frames = rule.frames;
    int frame = static_cast<int>(level * (frames - 1) + 0.5f);
    frame = frame < 0 ? 0 : (frame > frames - 1 ? frames - 1 : frame);

    const ULONGLONG now = GetTickCount64();
    const double dt = g_hunger_throb_tick ? static_cast<double>(now - g_hunger_throb_tick) : 0.0;
    g_hunger_throb_tick = now;
    const double period = 1400.0 - 950.0 * level;
    g_hunger_throb_phase += (dt > 200.0 ? 200.0 : dt) / period;
    if (g_hunger_throb_phase > 1000.0) {
        g_hunger_throb_phase -= 1000.0;
    }
    const float beat = HungerBeat(g_hunger_throb_phase);

    const float k = HudUnit(v);
    const float px = k * rule.scale / 100.0f;
    const int rows = rule.spin;
    const int angle = static_cast<int>((now / static_cast<ULONGLONG>(rule.spin_ms)) % rows);
    const float frame_w = image->width / static_cast<float>(frames);
    const float frame_h = image->height / static_cast<float>(rows);
    const float w = std::floor(frame_w * px + 0.5f);
    const float h = std::floor(frame_h * px + 0.5f);
    const float off_x = rule.hud_x * k;
    const float off_y = rule.hud_y * k;
    const float left = (rule.corner == 1 || rule.corner == 3) ? v.x + v.w - off_x - w : v.x + off_x;
    const float top = (rule.corner >= 2) ? v.y + v.h - off_y - h : v.y + off_y;
    const float s = 1.0f + rule.throb / 100.0f * beat;
    const float cx = left + w * 0.5f;
    const float cy = top + h * 0.5f;
    const OverlayColor tint = full ? OverlayColor{1.0f, 1.0f - 0.35f * beat, 1.0f - 0.35f * beat, 1.0f}
                                   : OverlayColor{1.0f, 1.0f, 1.0f, 1.0f};
    const float u0 = static_cast<float>(frame) / frames;
    const float v0 = static_cast<float>(angle) / rows;
    OverlayImagePart(image, u0, v0, u0 + 1.0f / frames, v0 + 1.0f / rows, cx - w * s * 0.5f,
                     cy - h * s * 0.5f, w * s, h * s, tint);

    const bool negative = !full && percent < 0;
    char number_file[128];
    wsprintfA(number_file, negative ? "%s_number_neg.png" : "%s_number.png", rule.meter);
    const OverlayImage* number = FindOverlayImage(number_file);
    if (number && number->width > 0) {
        if (negative) {
            percent = -percent > 100 ? 100 : -percent;
        }
        percent = full ? 100 : (percent < 0 ? 0 : (percent > 100 ? 100 : percent));
        const int number_rows = (kHungerNumberCells + kHungerNumberCols - 1) / kHungerNumberCols;
        const float cell_w = number->width / static_cast<float>(kHungerNumberCols);
        const float cell_h = number->height / static_cast<float>(number_rows);
        float npx = std::floor(px + 0.5f);
        npx = npx < 1.0f ? 1.0f : npx;
        const float nw = cell_w * npx;
        const float nh = cell_h * npx;
        const float nx = std::floor(left + w * kHungerNumberX - nw * 0.5f);
        const float ny = std::floor(top + h * kHungerNumberY - nh * 0.5f);
        const float n_u0 = static_cast<float>(percent % kHungerNumberCols) / kHungerNumberCols;
        const float n_v0 = static_cast<float>(percent / kHungerNumberCols) / number_rows;
        OverlayImagePart(number, n_u0, n_v0, n_u0 + 1.0f / kHungerNumberCols,
                         n_v0 + 1.0f / number_rows, nx, ny, nw, nh, tint);
    }
    EndShaderLayer();
}

void DrawHungerMeter(int width, int height) {
    const HungerState* state = HungerHudState();
    if (!state) {
        return;
    }
    const HungerRule& rule = g_hunger_rules[state->rule];
    const bool full = (state->pending || state->frenzy) && !state->starve;
    const int percent = state->value >= 0 ? (state->value * 100 + rule.max / 2) / rule.max
                                          : -((-state->value * 100 + rule.max / 2) / rule.max);
    DrawStomachPicture(rule, static_cast<float>(state->value) / rule.max, full, percent, width, height);
}

int FirstHungerMeterRule() {
    for (int i = 0; i < g_hunger_rule_count; ++i) {
        if (g_hunger_rules[i].meter[0]) {
            return i;
        }
    }
    return -1;
}

bool EatUnlockStomachVisible() {
    return g_setting_class_ui && CombatScreenUp() && g_panel_turn_unit &&
           FirstHungerMeterRule() >= 0 && ClassUnlockRuleFor(g_panel_turn_unit, "eats") >= 0;
}

void DrawEatUnlockStomach(int width, int height) {
    const int meter = FirstHungerMeterRule();
    const int rule = ClassUnlockRuleFor(g_panel_turn_unit, "eats");
    if (meter < 0 || rule < 0) {
        return;
    }
    CatCounter* counter = FindCatCounter(g_panel_turn_unit, ReadBattleKey(g_panel_turn_unit), rule, false);
    const int eaten = counter ? counter->count : 0;
    const int needed = RuleAmount(rule, 5);
    const float level = needed > 0 ? static_cast<float>(eaten) / needed : 0.0f;
    DrawStomachPicture(g_hunger_rules[meter], level, eaten >= needed,
                       needed > 0 ? eaten * 100 / needed : 0, width, height);
}
