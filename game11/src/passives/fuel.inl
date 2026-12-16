constexpr int kMaxFuelRules = 4;
constexpr int kMaxFuelStates = 16;

struct FuelRule {
    char owner[kIdBufSize];
    char cls[64];
    int start;
    int per_turn;
    int max;
    char status[kIdBufSize];
    char die[kIdBufSize];
    int explode_at;
    char explode[kIdBufSize];
    int explode_amount;
    char meter[96];
};
FuelRule g_fuel_rules[kMaxFuelRules] = {};
int g_fuel_rule_count = 0;

struct FuelState {
    void* character;
    void* battle;
    int rule;
    int value;
    int status_given;
    bool dying;
    bool exploding;
};
FuelState g_fuel_states[kMaxFuelStates] = {};

volatile LONG g_logged_fuel_turn = 0;
volatile LONG g_logged_fuel_change = 0;
volatile LONG g_logged_fuel_cost = 0;
volatile LONG g_logged_fuel_blocked = 0;
volatile LONG g_logged_fuel_status = 0;
volatile LONG g_logged_fuel_empty = 0;
volatile LONG g_logged_fuel_explode = 0;
volatile LONG g_fuel_logs = 0;

void BuildFuelRules() {
    g_fuel_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_fuel_rule_count < kMaxFuelRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "fuel")) {
            continue;
        }
        FuelRule& out = g_fuel_rules[g_fuel_rule_count];
        out = {};
        CopyRuleText(out.owner, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "class", out.cls, sizeof(out.cls));
        out.start = RuleArgInt(rule.args, "start", 7);
        out.per_turn = RuleArgInt(rule.args, "per_turn", 1);
        out.max = RuleArgInt(rule.args, "max", 0);
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        if (!GetRuleArg(rule.args, "die", out.die, sizeof(out.die)) || !out.die[0] ||
            TextEquals(out.die, "DieViolently")) {
            CopyIdStringInto(out.die, sizeof(out.die), "Die");
        }
        out.explode_at = RuleArgInt(rule.args, "explode_at", 0);
        if (!GetRuleArg(rule.args, "explode", out.explode, sizeof(out.explode)) || !out.explode[0]) {
            CopyIdStringInto(out.explode, sizeof(out.explode), "ExplodeCharacter");
        }
        out.explode_amount = RuleArgInt(rule.args, "explode_amount", 5);
        GetRuleArg(rule.args, "meter", out.meter, sizeof(out.meter));
        out.start = out.start < 1 ? 1 : out.start;
        out.max = out.max < 0 ? 0 : out.max;
        out.explode_at = out.explode_at < 0 ? 0 : out.explode_at;
        ++g_fuel_rule_count;
    }
    for (FuelState& state : g_fuel_states) {
        state = {};
    }
}

int FindFuelRule(void* character) {
    if (g_fuel_rule_count == 0 || !character ||
        !IsReadableAddress(static_cast<const char*>(character) + kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return -1;
    }
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
    const bool class_readable = cat && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20);
    for (int i = 0; i < g_fuel_rule_count; ++i) {
        const FuelRule& rule = g_fuel_rules[i];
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

void ResetFuelState(FuelState* state, void* character, void* battle, int rule) {
    *state = {};
    state->character = character;
    state->battle = battle;
    state->rule = rule;
    state->value = g_fuel_rules[rule].start;
    if (g_fuel_rules[rule].max > 0 && state->value > g_fuel_rules[rule].max) {
        state->value = g_fuel_rules[rule].max;
    }
}

FuelState* FindFuelState(void* character, bool create) {
    if (!character || g_fuel_rule_count == 0) {
        return nullptr;
    }
    void* battle = ReadBattleKey(character);
    for (FuelState& state : g_fuel_states) {
        if (state.character != character) {
            continue;
        }
        if (!MeterOwnerEnabled(character, g_fuel_rules[state.rule].owner)) return nullptr;
        if (state.battle != battle) {
            if (!create) {
                return nullptr;
            }
            const int rule = FindFuelRule(character);
            if (rule < 0) {
                state = {};
                return nullptr;
            }
            ResetFuelState(&state, character, battle, rule);
        }
        return &state;
    }
    if (!create) {
        return nullptr;
    }
    const int rule = FindFuelRule(character);
    if (rule < 0) {
        return nullptr;
    }
    FuelState* slot = nullptr;
    for (FuelState& state : g_fuel_states) {
        if (!state.character) {
            slot = &state;
            break;
        }
    }
    if (!slot) {
        for (FuelState& state : g_fuel_states) {
            if (state.battle != battle) {
                slot = &state;
                break;
            }
        }
    }
    if (!slot) {
        return nullptr;
    }
    ResetFuelState(slot, character, battle, rule);
    return slot;
}

void LogFuel(const char* what, const FuelState* state) {
    if (!g_log || !state || InterlockedIncrement(&g_fuel_logs) > 64) {
        return;
    }
    char text[128];
    wsprintfA(text, "fuel: %s (now %d)", what, state->value);
    Log(kOwner, text);
}

void FuelSyncStatus(FuelState* state, void* character) {
    const FuelRule& rule = g_fuel_rules[state->rule];
    if (!rule.status[0]) {
        return;
    }
    const int want = state->value > 0 ? state->value : 0;
    const int delta = want - state->status_given;
    if (delta != 0) {
        DispatchStatusThroughChain(character, rule.status, delta, character);
    }
    state->status_given = want;
    LogOnce(&g_logged_fuel_status, kOwner, "fuel: the fuel changed its status= stacks");
}

void RunFuelDie(std::uintptr_t payload) {
    void* character = reinterpret_cast<void*>(payload);
    FuelState* state = FindFuelState(character, false);
    if (!state) {
        return;
    }
    state->dying = false;
    if (state->value > 0 || !FollowUpCharacterAlive(character)) {
        return;
    }
    DispatchVanillaEffect(character, g_fuel_rules[state->rule].die, 1, character);
    LogOnce(&g_logged_fuel_empty, kOwner, "fuel: out of fuel, die= given");
    LogFuel("empty, the owner dies", state);
}

void RunFuelExplode(std::uintptr_t payload) {
    void* character = reinterpret_cast<void*>(payload);
    FuelState* state = FindFuelState(character, false);
    if (!state) {
        return;
    }
    state->exploding = false;
    const FuelRule& rule = g_fuel_rules[state->rule];
    if (rule.explode_at <= 0 || state->value < rule.explode_at ||
        !FollowUpCharacterAlive(character)) {
        return;
    }
    DispatchDirectStatus(character, rule.explode, rule.explode_amount > 0 ? rule.explode_amount : 1,
                         character, nullptr);
    LogOnce(&g_logged_fuel_explode, kOwner, "fuel: explode_at reached, explode= given");
    LogFuel("full, the owner explodes", state);
}

void FuelAdd(FuelState* state, void* character, int delta) {
    if (!state || !character || delta == 0) {
        return;
    }
    const FuelRule& rule = g_fuel_rules[state->rule];
    int value = state->value + delta;
    value = value < 0 ? 0 : value;
    if (rule.max > 0 && value > rule.max) {
        value = rule.max;
    }
    state->value = value;
    FuelSyncStatus(state, character);
    if (rule.explode_at > 0 && value >= rule.explode_at && !state->exploding) {
        state->exploding = true;
        if (!QueueGameCallback(character, &RunFuelExplode,
                               reinterpret_cast<std::uintptr_t>(character))) {
            RunFuelExplode(reinterpret_cast<std::uintptr_t>(character));
        }
        return;
    }
    if (value > 0 || state->dying) {
        return;
    }
    state->dying = true;
    if (!QueueGameCallback(character, &RunFuelDie, reinterpret_cast<std::uintptr_t>(character))) {
        RunFuelDie(reinterpret_cast<std::uintptr_t>(character));
    }
}

void FuelTurnBegin(void* character) {
    if (g_fuel_rule_count == 0 || !character) {
        return;
    }
    FuelState* state = FindFuelState(character, true);
    if (state) {
        FuelSyncStatus(state, character);
    }
}

void FuelTurnEnd(void* character) {
    if (g_fuel_rule_count == 0 || !character) {
        return;
    }
    FuelState* state = FindFuelState(character, true);
    if (!state || g_fuel_rules[state->rule].per_turn == 0) {
        return;
    }
    FuelAdd(state, character, -g_fuel_rules[state->rule].per_turn);
    LogOnce(&g_logged_fuel_turn, kOwner, "fuel: a turn ended, per_turn burned");
    LogFuel("turn end", state);
}

bool FuelCostBlocked(void* ability, void* caster) {
    if (g_fuel_rule_count == 0 || !ability || !caster) {
        return false;
    }
    const int cost = AbilityKeywords(ability)->fuel_cost;
    if (cost <= 0) {
        return false;
    }
    FuelState* state = FindFuelState(caster, false);
    if (!state || state->value >= cost) {
        return false;
    }
    LogOnce(&g_logged_fuel_blocked, kOwner, "fuel: an ability was greyed out, not enough fuel");
    return true;
}

void ChangeFuelBy(void* caster, int amount) {
    FuelState* state = FindFuelState(caster, true);
    const int change = state ? REAT::Board::FuelChange(amount, state->value) : 0;
    if (change != 0) {
        FuelAdd(state, caster, change);
        LogOnce(&g_logged_fuel_change, kOwner, "fuel: an ability changed the fuel");
        LogFuel(change > 0 ? "ability added" : "ability took away", state);
    }
}

void FuelAfterTrigger(void* ability) {
    if (g_fuel_rule_count == 0 || !ability) {
        return;
    }
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (keywords->fuel_cost <= 0 && keywords->fuel_change == 0) {
        return;
    }
    void* caster = AbilityCaster(ability);
    FuelState* state = FindFuelState(caster, true);
    if (!state) {
        return;
    }
    if (keywords->fuel_cost > 0) {
        FuelAdd(state, caster, -keywords->fuel_cost);
        LogOnce(&g_logged_fuel_cost, kOwner, "fuel: an ability's fuel_cost was paid");
        LogFuel("cost paid", state);
    }
    ChangeFuelBy(caster, keywords->fuel_change);
}
