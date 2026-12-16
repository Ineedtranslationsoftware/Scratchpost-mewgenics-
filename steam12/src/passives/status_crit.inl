constexpr int kMaxStatusCritRules = 32;
struct StatusCritRule {
    char gate[kIdBufSize];
    char status[kIdBufSize];
    int per;
};
StatusCritRule g_status_crit_rules[kMaxStatusCritRules] = {};
int g_status_crit_rule_count = 0;
volatile LONG g_logged_status_crit = 0;

void BuildStatusCritRules() {
    g_status_crit_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_status_crit_rule_count < kMaxStatusCritRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "status_crit")) {
            continue;
        }
        StatusCritRule& out = g_status_crit_rules[g_status_crit_rule_count];
        out = {};
        ReadWatchedStatus(rule, out.status, out.gate);
        out.per = RuleArgInt(rule.args, "per", 0);
        if (out.status[0] && out.per != 0) {
            ++g_status_crit_rule_count;
        }
    }
}

const void* StatusCritDamageFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (g_status_crit_rule_count == 0 || !victim || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    double bonus = 0.0;
    for (int i = 0; i < g_status_crit_rule_count; ++i) {
        int stacks = 0;
        if (WatchedStatusEnabled(victim, g_status_crit_rules[i].gate) &&
            ReadLiveStatusStacksByName(victim, g_status_crit_rules[i].status, &stacks) && stacks > 0) {
            bonus += stacks * g_status_crit_rules[i].per / 100.0;
        }
    }
    if (bonus == 0.0) {
        return damage_instance;
    }
    if (buffer != damage_instance) {
        MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    }
    double chance = 0.0;
    MemoryCopyBytes(&chance, buffer + kDamageInstanceCritChanceOffset, sizeof(chance));
    chance += bonus;
    MemoryCopyBytes(buffer + kDamageInstanceCritChanceOffset, &chance, sizeof(chance));
    LogOnce(&g_logged_status_crit, kOwner, "status_crit: a hit on a marked unit got more crit chance");
    return buffer;
}

volatile LONG g_logged_crit_on_status = 0;

const void* AbilityStatusCritFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (!victim || !damage_instance || !buffer || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const void* ability = *reinterpret_cast<const void* const*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x30)) {
        return damage_instance;
    }
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28);
    if (!gon || !IsReadableAddress(static_cast<const char*>(gon) + 0x88, sizeof(GameString))) {
        return damage_instance;
    }
    const char* status = AbilityKeywords(ability)->crit_on_status;
    int stacks = 0;
    if (!status[0] || !ReadLiveStatusStacksByName(victim, status, &stacks) || stacks <= 0) {
        return damage_instance;
    }
    if (buffer != damage_instance) {
        MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    }
    const double chance = 1.0;
    MemoryCopyBytes(buffer + kDamageInstanceCritChanceOffset, &chance, sizeof(chance));
    LogOnce(&g_logged_crit_on_status, kOwner, "crit_on_status: a hit on a unit with the status was made a crit");
    return buffer;
}
