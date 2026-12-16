constexpr int kMaxStatusLeechRules = 32;
struct StatusLeechRule {
    char gate[kIdBufSize];
    char status[kIdBufSize];
    int percent;
};
StatusLeechRule g_status_leech_rules[kMaxStatusLeechRules] = {};
int g_status_leech_rule_count = 0;
volatile LONG g_logged_status_leech = 0;

struct StatusLeechWatch {
    void* attacker;
    int percent;
    int health;
};

void BuildStatusLeechRules() {
    g_status_leech_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_status_leech_rule_count < kMaxStatusLeechRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "status_leech")) {
            continue;
        }
        StatusLeechRule& out = g_status_leech_rules[g_status_leech_rule_count];
        out = {};
        ReadWatchedStatus(rule, out.status, out.gate);
        out.percent = RuleArgInt(rule.args, "percent", 0);
        if (out.status[0] && out.percent > 0) {
            ++g_status_leech_rule_count;
        } else {
            Log(kOwner, "rules: status_leech needs a status and percent=; line ignored");
        }
    }
}

StatusLeechWatch StatusLeechBefore(void* victim, const void* damage_instance) {
    StatusLeechWatch watch = {};
    if (g_status_leech_rule_count == 0 || !victim || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return watch;
    }
    const char* inst = static_cast<const char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(inst + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(inst + kDamageInstanceAmountOffset);
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (amount <= 0 || (type != 1 && type != 2 && type != 4) || !attacker || attacker == victim) {
        return watch;
    }
    int percent = 0;
    for (int i = 0; i < g_status_leech_rule_count; ++i) {
        int stacks = 0;
        if (WatchedStatusEnabled(victim, g_status_leech_rules[i].gate) &&
            ReadLiveStatusStacksByName(victim, g_status_leech_rules[i].status, &stacks) && stacks > 0) {
            percent += stacks * g_status_leech_rules[i].percent;
        }
    }
    int health = 0;
    if (percent <= 0 || !ReadAt(victim, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return watch;
    }
    watch.attacker = attacker;
    watch.percent = percent;
    watch.health = health;
    return watch;
}

void StatusLeechAfter(void* victim, const StatusLeechWatch& watch) {
    int after = 0;
    int attacker_health = 0;
    if (watch.percent <= 0 || !ReadAt(victim, kCharacterCurrentHealthOffset, &after) || after >= watch.health ||
        !FindCharacterTacticsObject(watch.attacker) ||
        !ReadAt(watch.attacker, kCharacterCurrentHealthOffset, &attacker_health) || attacker_health <= 0) {
        return;
    }
    const int lost = watch.health - (after < 0 ? 0 : after);
    int heal = lost > 0x3fffffff / watch.percent ? 0x3fffffff / 100 : lost * watch.percent / 100;
    if (heal < 1) {
        heal = 1;
    }
    DispatchVanillaEffect(watch.attacker, "HealthGain", heal, watch.attacker);
    LogOnce(&g_logged_status_leech, kOwner, "status_leech: a hit on a marked unit healed its attacker");
}
