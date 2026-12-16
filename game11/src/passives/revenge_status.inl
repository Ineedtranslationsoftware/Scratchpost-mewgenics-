constexpr int kMaxRevengeStatusRules = 8;

struct RevengeStatusRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    char per[kIdBufSize];
    int every[2];
    int sign;
};
RevengeStatusRule g_revenge_status_rules[kMaxRevengeStatusRules] = {};
int g_revenge_status_rule_count = 0;

struct RevengeStatusUse {
    void* unit;
    void* attacker;
    ULONGLONG until;
};
constexpr int kMaxRevengeStatusUses = 16;
RevengeStatusUse g_revenge_status_uses[kMaxRevengeStatusUses] = {};
int g_revenge_status_next = 0;
volatile LONG g_logged_revenge_status = 0;

void BuildRevengeStatusRules() {
    g_revenge_status_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_revenge_status_rule_count < kMaxRevengeStatusRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "revenge_status")) {
            continue;
        }
        RevengeStatusRule& out = g_revenge_status_rules[g_revenge_status_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        GetRuleArg(rule.args, "per", out.per, sizeof(out.per));
        out.every[0] = RuleArgInt(rule.args, "every1", 5);
        out.every[1] = RuleArgInt(rule.args, "every2", out.every[0]);
        out.sign = RuleArgInt(rule.args, "sign", 1) < 0 ? -1 : 1;
        if (!out.status[0] || !out.per[0] || out.every[0] < 1 || out.every[1] < 1) {
            continue;
        }
        ++g_revenge_status_rule_count;
    }
    for (RevengeStatusUse& use : g_revenge_status_uses) {
        use = {};
    }
}

void RevengeStatusOnHit(void* victim, const void* damage_instance) {
    if (g_revenge_status_rule_count <= 0 || !StandRealHit(victim, damage_instance)) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim || !FindCharacterTacticsObject(attacker) || !g_vanilla_character_is_enemy ||
        !g_vanilla_character_is_enemy(victim, attacker, 0)) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    RevengeStatusUse* use = nullptr;
    for (RevengeStatusUse& u : g_revenge_status_uses) {
        if (u.unit == victim) use = &u;
    }
    if (use && use->attacker == attacker && now < use->until) {
        return;
    }
    bool gave = false;
    for (int i = 0; i < g_revenge_status_rule_count; ++i) {
        const RevengeStatusRule& rule = g_revenge_status_rules[i];
        int level = 1;
        if (!CharacterHasPassive(victim, rule.passive, &level)) {
            continue;
        }
        const int every = rule.every[level >= 2 ? 1 : 0];
        const int stacks = ReadStatusStacks(victim, rule.per) / every;
        if (stacks <= 0) {
            continue;
        }
        DispatchStatusThroughChain(attacker, rule.status, rule.sign * stacks, victim);
        gave = true;
    }
    if (!gave) {
        return;
    }
    if (!use) {
        use = &g_revenge_status_uses[g_revenge_status_next];
        g_revenge_status_next = (g_revenge_status_next + 1) % kMaxRevengeStatusUses;
    }
    *use = {victim, attacker, now + kStandReactWindowMs};
    LogOnce(&g_logged_revenge_status, kOwner, "revenge_status: an attacker got the owner's revenge status");
}
