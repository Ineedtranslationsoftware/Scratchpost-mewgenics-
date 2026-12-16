bool g_hit_counter_rule = false;

constexpr int kMaxHitCounters = 8;
struct HitCounterState {
    void* character;
    void* battle;
    int hits;
};
HitCounterState g_hit_counters[kMaxHitCounters] = {};
volatile LONG g_health_cost_depth = 0;
volatile LONG g_logged_hit_counter = 0;

const GimmickRule* FindHitCounterRule(void* character) {
    if (!g_hit_counter_rule || !character) {
        return nullptr;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "hit_counter") &&
            CharacterHasPassive(character, g_gimmick_rules[i].passive, nullptr)) {
            return &g_gimmick_rules[i];
        }
    }
    return nullptr;
}

HitCounterState* FindHitCounter(void* character, bool create) {
    void* battle = ReadBattleKey(character);
    for (HitCounterState& state : g_hit_counters) {
        if (state.character == character) {
            if (state.battle != battle) {
                state.battle = battle;
                state.hits = 0;
            }
            return &state;
        }
    }
    if (!create) {
        return nullptr;
    }
    for (HitCounterState& state : g_hit_counters) {
        if (!state.character || ReadBattleKey(state.character) != state.battle) {
            state.character = character;
            state.battle = battle;
            state.hits = 0;
            return &state;
        }
    }
    return nullptr;
}

void CountHitForHitCounter(void* character, const GimmickRule* rule) {
    HitCounterState* state = FindHitCounter(character, true);
    const int cap = RuleArgInt(rule->args, "cap", 6);
    if (!state || state->hits >= cap) {
        return;
    }
    char status[kIdBufSize] = {};
    if (!GetRuleArg(rule->args, "status", status, sizeof(status))) {
        return;
    }
    ++state->hits;
    DispatchVanillaEffect(character, status, 1);
    LogOnce(&g_logged_hit_counter, kOwner, "hit_counter: counted a hit");
}

void ResetFullHitCounter(void* character) {
    const GimmickRule* rule = FindHitCounterRule(character);
    HitCounterState* state = rule ? FindHitCounter(character, false) : nullptr;
    if (state && state->hits >= RuleArgInt(rule->args, "cap", 6)) {
        state->hits = 0;
    }
}
