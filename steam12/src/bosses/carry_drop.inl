constexpr int kMaxCarryDrops = 8;
struct CarryDropPending {
    void* unit;
    void* battle;
    char ability[kIdBufSize];
};
CarryDropPending g_carry_drop_pending[kMaxCarryDrops] = {};
int g_carry_drop_next = 0;
volatile LONG g_logged_carry_drop = 0;
volatile LONG g_logged_carry_drop_fail = 0;
volatile LONG g_logged_carry_drop_tile = 0;

const GimmickRule* CarryDropRuleFor(void* unit) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "carry_drop") && UnitHasRingTag(unit, rule.passive)) {
            return &rule;
        }
    }
    return nullptr;
}

bool CarryDropWatch(void* victim, const void* damage_instance) {
    if (!StandRealHit(victim, damage_instance) || !NativeCharacterHasStatus(victim, kConsumingStatusComponentId) ||
        !CarryDropRuleFor(victim)) {
        return false;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    return attacker && attacker != victim && !NativeCharacterHasStatus(attacker, kConsumedStatusComponentId);
}

void RunCarryDrop(std::uintptr_t payload) {
    CarryDropPending& entry = g_carry_drop_pending[payload % kMaxCarryDrops];
    const CarryDropPending d = entry;
    entry = {};
    if (!d.unit || ReadBattleKey(d.unit) != d.battle || !FollowUpCharacterAlive(d.unit) ||
        !NativeCharacterHasStatus(d.unit, kConsumingStatusComponentId)) {
        return;
    }
    void* ability = BasicGrabShakeAbility(d.unit, d.ability);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0, w = 0, h = 0;
    if (!ability || !ReadUnitFootprint(d.unit, &x0, &y0, &x1, &y1, &w, &h)) {
        LogOnce(&g_logged_carry_drop_fail, kOwner, "carry_drop: the unit has no such throw; it keeps holding on");
        return;
    }
    BoardPosition tiles[32];
    int n = 0;
    for (int y = y0; y <= y1 && n < 30; ++y) {
        tiles[n++] = BoardPosition{x0 - 1, y};
        tiles[n++] = BoardPosition{x1 + 1, y};
    }
    for (int x = x0; x <= x1 && n < 30; ++x) {
        tiles[n++] = BoardPosition{x, y0 - 1};
        tiles[n++] = BoardPosition{x, y1 + 1};
    }
    const int first = n ? static_cast<int>(NextUnitReactionRandom() % n) : 0;
    for (int i = 0; i < n; ++i) {
        const BoardPosition& tile = tiles[(first + i) % n];
        if (DukeTileFree(d.unit, tile)) {
            CastAbilityObjectAt(d.unit, ability, tile);
            LogOnce(&g_logged_carry_drop, kOwner, "carry_drop: a hit made the carrier let go");
            return;
        }
    }
    LogOnce(&g_logged_carry_drop_tile, kOwner, "carry_drop: no free tile beside the carrier; it keeps holding on");
}

void CarryDropAfterHit(void* victim, bool missed) {
    const GimmickRule* rule = missed || !FollowUpCharacterAlive(victim) ? nullptr : CarryDropRuleFor(victim);
    if (!rule) {
        return;
    }
    for (const CarryDropPending& p : g_carry_drop_pending) {
        if (p.unit == victim) {
            return;
        }
    }
    const int slot = g_carry_drop_next;
    g_carry_drop_next = (slot + 1) % kMaxCarryDrops;
    CarryDropPending& entry = g_carry_drop_pending[slot];
    entry = {victim, ReadBattleKey(victim), {}};
    GetRuleArg(rule->args, "ability", entry.ability, sizeof(entry.ability));
    if (!entry.ability[0] || !QueueGameCallback(victim, &RunCarryDrop, static_cast<std::uintptr_t>(slot))) {
        entry = {};
    }
}
