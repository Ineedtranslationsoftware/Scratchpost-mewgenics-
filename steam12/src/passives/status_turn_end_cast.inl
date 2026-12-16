constexpr int kMaxStatusTurnEndCastRules = 4;
struct StatusTurnEndCastRule {
    char status[kIdBufSize];
    char cast[kIdBufSize];
};
StatusTurnEndCastRule g_status_turn_end_cast_rules[kMaxStatusTurnEndCastRules] = {};
int g_status_turn_end_cast_rule_count = 0;

struct StatusTurnEndCastPending {
    void* unit;
    void* battle;
    void* node;
};
constexpr int kMaxStatusTurnEndCastPending = 16;
StatusTurnEndCastPending g_status_turn_end_cast_pending[kMaxStatusTurnEndCastPending] = {};
int g_status_turn_end_cast_pending_next = 0;
volatile LONG g_logged_status_turn_end_cast = 0;
volatile LONG g_logged_status_turn_end_cast_missing = 0;

void BuildStatusTurnEndCastRules() {
    g_status_turn_end_cast_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_status_turn_end_cast_rule_count < kMaxStatusTurnEndCastRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "status_turn_end_cast")) {
            continue;
        }
        StatusTurnEndCastRule& out = g_status_turn_end_cast_rules[g_status_turn_end_cast_rule_count];
        out = {};
        CopyRuleText(out.status, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "cast", out.cast, sizeof(out.cast));
        if (out.status[0] && out.cast[0]) {
            ++g_status_turn_end_cast_rule_count;
        }
    }
    if (g_log && g_status_turn_end_cast_rule_count > 0) {
        char text[80];
        wsprintfA(text, "status_turn_end_cast: %d rule(s) loaded", g_status_turn_end_cast_rule_count);
        Log(kOwner, text);
    }
}

void RunStatusTurnEndCast(std::uintptr_t payload) {
    StatusTurnEndCastPending& entry =
        g_status_turn_end_cast_pending[payload % kMaxStatusTurnEndCastPending];
    void* unit = entry.unit;
    void* node = entry.node;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
        return;
    }
    DispatchEffectNode(unit, "ForceUseAbility", node);
}

void StatusTurnEndCast(void* character) {
    if (g_status_turn_end_cast_rule_count == 0 || !character || UnitIsDead(character) ||
        !FollowUpCharacterAlive(character)) {
        return;
    }
    for (int r = 0; r < g_status_turn_end_cast_rule_count; ++r) {
        const StatusTurnEndCastRule& rule = g_status_turn_end_cast_rules[r];
        int stacks = 0;
        if (!ReadLiveStatusStacksByName(character, rule.status, &stacks)) {
            stacks = ReadStatusStacks(character, rule.status);
        }
        if (stacks <= 0) {
            continue;
        }
        const void* gon = AbilityDefinitionGon(rule.cast);
        void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
        if (GonNodeType(node) == 0) {
            LogOnce(&g_logged_status_turn_end_cast_missing, kOwner,
                    "status_turn_end_cast: the cast ability is missing or has no self_force field");
            continue;
        }
        const int slot = g_status_turn_end_cast_pending_next;
        g_status_turn_end_cast_pending_next = (slot + 1) % kMaxStatusTurnEndCastPending;
        g_status_turn_end_cast_pending[slot] = {character, ReadBattleKey(character), node};
        if (!QueueGameCallback(character, &RunStatusTurnEndCast, static_cast<std::uintptr_t>(slot))) {
            RunStatusTurnEndCast(static_cast<std::uintptr_t>(slot));
        }
        LogOnce(&g_logged_status_turn_end_cast, kOwner,
                "status_turn_end_cast: a unit with the status cast its ability at turn end");
    }
}
