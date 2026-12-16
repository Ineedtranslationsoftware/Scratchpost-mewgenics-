struct CastCountState {
    void* caster;
    void* battle;
    const void* ability_key;
    int count;
};
constexpr int kMaxCastCounts = 32;
CastCountState g_cast_counts[kMaxCastCounts] = {};
int g_cast_count_next = 0;

struct CastCountPending {
    void* unit;
    void* battle;
    void* node;
};
constexpr int kMaxCastCountPending = 8;
CastCountPending g_cast_count_pending[kMaxCastCountPending] = {};
int g_cast_count_pending_next = 0;
volatile LONG g_logged_cast_count = 0;
volatile LONG g_logged_cast_count_missing = 0;

CastCountState* FindCastCount(void* caster, const void* ability_key) {
    void* battle = ReadBattleKey(caster);
    for (CastCountState& state : g_cast_counts) {
        if (state.caster == caster && state.ability_key == ability_key) {
            if (state.battle != battle) {
                state.battle = battle;
                state.count = 0;
            }
            return &state;
        }
    }
    CastCountState& state = g_cast_counts[g_cast_count_next];
    g_cast_count_next = (g_cast_count_next + 1) % kMaxCastCounts;
    state = {caster, battle, ability_key, 0};
    return &state;
}

void RunCastCountForce(std::uintptr_t payload) {
    CastCountPending& entry = g_cast_count_pending[payload % kMaxCastCountPending];
    void* unit = entry.unit;
    void* node = entry.node;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
        return;
    }
    DispatchEffectNode(unit, "ForceUseAbility", node);
}

void CastCountOnTrigger(void* ability, void* caster) {
    if (!ability || !caster) {
        return;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (k->cast_count <= 0 || !k->cast_count_ability[0]) {
        return;
    }
    CastCountState* state = FindCastCount(caster, AbilityDefinitionKey(ability));
    if (!REAT::Board::CountReached(state->count, k->cast_count)) {
        return;
    }
    const void* gon = AbilityDefinitionGon(k->cast_count_ability);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) == 0) {
        LogOnce(&g_logged_cast_count_missing, kOwner,
                "cast_count: the cast ability is missing or has no self_force field");
        return;
    }
    const int slot = g_cast_count_pending_next;
    g_cast_count_pending_next = (slot + 1) % kMaxCastCountPending;
    g_cast_count_pending[slot] = {caster, ReadBattleKey(caster), node};
    if (!QueueGameCallback(caster, &RunCastCountForce, static_cast<std::uintptr_t>(slot))) {
        RunCastCountForce(static_cast<std::uintptr_t>(slot));
    }
    LogOnce(&g_logged_cast_count, kOwner, "cast_count: the count was reached, follow-up cast queued");
}
