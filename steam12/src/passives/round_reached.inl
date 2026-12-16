constexpr int kTurnManagerComponent = 0x4be;
constexpr int kTurnManagerRoundOffset = 0x158;

void* TurnManagerIn(void* world) {
    char* lists = nullptr;
    int count = 0;
    void* const* items = nullptr;
    void* manager = nullptr;
    if (!ReadAt(world, 0x20, &lists) || !lists) {
        return nullptr;
    }
    const char* entry = lists + kTurnManagerComponent * 0x10;
    if (!ReadAt(entry, 0x0C, &count) || count <= 0 || count > 64 ||
        !ReadAt(entry, 0x10, &items) || !ReadAt(items, 0, &manager)) {
        return nullptr;
    }
    return manager;
}

int BattleRound(void* unit) {
    void* entity = nullptr;
    void* world = nullptr;
    char* lists = nullptr;
    if (!ReadAt(unit, 0x18, &entity) || !ReadAt(entity, 0x08, &world)) {
        return -1;
    }
    void* manager = nullptr;
    if (g_turn_manager_getter && ReadAt(world, 0x20, &lists) && lists &&
        IsReadableAddress(lists + 0x8550, sizeof(void*))) {
        manager = g_turn_manager_getter(unit);
        if (manager && !IsReadableAddress(static_cast<char*>(manager) + kTurnManagerRoundOffset, sizeof(int))) {
            manager = nullptr;
        }
    }
    if (!manager) {
        manager = TurnManagerIn(world);
    }
    if (!manager) {
        void* parent = nullptr;
        void* root = nullptr;
        if (ReadAt(world, 0x00, &parent) && ReadAt(parent, 0x18, &root)) {
            manager = TurnManagerIn(root);
        }
    }
    int round = -1;
    if (!manager || !ReadAt(manager, kTurnManagerRoundOffset, &round) || round < 0 ||
        round > 100000) {
        return -1;
    }
    return round;
}

struct RoundReachedGrant {
    void* unit;
    void* battle;
    int rule;
};
constexpr int kMaxRoundReachedGrants = 32;
RoundReachedGrant g_round_grants[kMaxRoundReachedGrants] = {};
int g_round_grant_next = 0;
volatile LONG g_round_reached_logs = 0;

void CheckRoundReached(void* unit) {
    if (!unit) {
        return;
    }
    int round = -2;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        int level = 1;
        if (!TextEquals(rule.type, "round_reached") ||
            !CharacterHasPassive(unit, rule.passive, &level)) {
            continue;
        }
        if (round == -2) {
            round = BattleRound(unit);
        }
        const int needed = RuleArgInt(rule.args, "round", 10);
        if (g_log && InterlockedIncrement(&g_round_reached_logs) <= 40) {
            char text[160];
            wsprintfA(text, "round_reached %s: a turn begins in round %d (needs %d)",
                      rule.passive, round, needed);
            Log(kOwner, text);
        }
        if (round < needed) {
            continue;
        }
        void* battle = ReadBattleKey(unit);
        bool given = false;
        for (const RoundReachedGrant& g : g_round_grants) {
            given = given || (g.unit == unit && g.battle == battle && g.rule == i);
        }
        if (given) {
            continue;
        }
        g_round_grants[g_round_grant_next] = {unit, battle, i};
        g_round_grant_next = (g_round_grant_next + 1) % kMaxRoundReachedGrants;
        char status[kIdBufSize] = {};
        if (!GetRuleArg(rule.args, "status", status, sizeof(status)) || !status[0]) {
            continue;
        }
        const int amount1 = RuleArgInt(rule.args, "amount1", 1);
        const int amount = level >= 2 ? RuleArgInt(rule.args, "amount2", amount1) : amount1;
        DispatchStatusThroughChain(unit, status, amount, unit);
        char text[160];
        wsprintfA(text, "round_reached %s: round %d, gave %d %s", rule.passive, round, amount,
                  status);
        Log(kOwner, text);
    }
}
