bool g_retreat_after_hits_any = false;
volatile LONG g_retreat_after_hits_logs = 0;

struct RetreatAfterHitsState {
    void* character;
    void* battle;
    int hits;
    int min_x;
    int min_y;
};
constexpr int kMaxRetreatAfterHits = 8;
RetreatAfterHitsState g_retreat_after_hits[kMaxRetreatAfterHits] = {};

struct RetreatPendingForce {
    void* unit;
    void* battle;
    void* node;
};
RetreatPendingForce g_retreat_pending_forces[kMaxRetreatAfterHits] = {};
int g_retreat_pending_force_next = 0;

void SetupRetreatAfterHits() {
    g_retreat_after_hits_any = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        g_retreat_after_hits_any =
            g_retreat_after_hits_any ||
            TextEquals(g_gimmick_rules[i].type, "retreat_after_hits");
    }
}

int RetreatAfterHitsRule(void* character) {
    if (!g_retreat_after_hits_any || !character) {
        return -1;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "retreat_after_hits") && rule.passive[0] &&
            CharacterHasStrictTag(character, rule.passive)) {
            return i;
        }
    }
    return -1;
}

RetreatAfterHitsState* FindRetreatAfterHits(void* character, bool create) {
    void* battle = ReadBattleKey(character);
    for (RetreatAfterHitsState& state : g_retreat_after_hits) {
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
    for (RetreatAfterHitsState& state : g_retreat_after_hits) {
        if (!state.character || ReadBattleKey(state.character) != state.battle) {
            state = {character, battle, 0, -1, -1};
            return &state;
        }
    }
    return nullptr;
}

void RunRetreatForce(std::uintptr_t payload) {
    RetreatPendingForce& entry =
        g_retreat_pending_forces[payload % kMaxRetreatAfterHits];
    void* unit = entry.unit;
    void* node = entry.node;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) ||
        ReadBattleKey(unit) != battle) {
        return;
    }
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0, width = 0, height = 0;
    if (!ReadUnitFootprint(unit, &min_x, &min_y, &max_x, &max_y, &width,
                           &height)) {
        return;
    }
    if (DispatchEffectNode(unit, "ForceUseAbility", node)) {
        Log(kOwner, "retreat_after_hits: the unit cast its leave ability");
    } else {
        Log(kOwner, "retreat_after_hits: ForceUseAbility did not run");
    }
}

bool RetreatAfterHitsWatch(void* character, const void* damage_instance) {
    if (!g_retreat_after_hits_any || !character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(character) + 0x4C2)) {
        return false;
    }
    const int type = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) +
        kDamageInstanceTypeOffset);
    if (type == 3 || type == 5) {
        return false;
    }
    void* attacker_object = *reinterpret_cast<void* const*>(damage_instance);
    if (attacker_object &&
        attacker_object == FindCharacterTacticsObject(character)) {
        return false;
    }
    return RetreatAfterHitsRule(character) >= 0;
}

void RetreatAfterHitsCount(void* character, int before) {
    const int rule_index = RetreatAfterHitsRule(character);
    if (rule_index < 0 || ReadHealthPlusShield(character) >= before ||
        !FollowUpCharacterAlive(character)) {
        return;
    }
    RetreatAfterHitsState* state = FindRetreatAfterHits(character, true);
    if (!state) {
        return;
    }
    const GimmickRule& rule = g_gimmick_rules[rule_index];
    const int needed = RuleArgInt(rule.args, "hits", 3);
    ++state->hits;
    if (g_log && InterlockedIncrement(&g_retreat_after_hits_logs) <= 40) {
        char text[120];
        wsprintfA(text, "retreat_after_hits: hit %d of %d", state->hits, needed);
        Log(kOwner, text);
    }
    if (state->hits < needed) {
        return;
    }
    state->hits = 0;
    char ability[kIdBufSize] = {};
    if (!GetRuleArg(rule.args, "ability", ability, sizeof(ability))) {
        Log(kOwner, "retreat_after_hits: the rule has no ability=");
        return;
    }
    const void* gon = AbilityDefinitionGon(ability);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) == 0) {
        Log(kOwner, "retreat_after_hits: the leave ability has no self_force field");
        return;
    }
    const int slot = g_retreat_pending_force_next;
    g_retreat_pending_force_next = (slot + 1) % kMaxRetreatAfterHits;
    g_retreat_pending_forces[slot] = {character, ReadBattleKey(character), node};
    if (!QueueGameCallback(character, &RunRetreatForce,
                           static_cast<std::uintptr_t>(slot))) {
        RunRetreatForce(static_cast<std::uintptr_t>(slot));
    }
}

void RetreatAfterHitsAfterMove(void* character) {
    if (!g_retreat_after_hits_any || RetreatAfterHitsRule(character) < 0) {
        return;
    }
    RetreatAfterHitsState* state = FindRetreatAfterHits(character, true);
    if (!state) {
        return;
    }
    int min_x = -1, min_y = -1, max_x = 0, max_y = 0, width = 0, height = 0;
    if (!ReadUnitFootprint(character, &min_x, &min_y, &max_x, &max_y, &width,
                           &height)) {
        min_x = -1;
        min_y = -1;
    }
    if (min_x != state->min_x || min_y != state->min_y) {
        state->hits = 0;
        state->min_x = min_x;
        state->min_y = min_y;
    }
}
