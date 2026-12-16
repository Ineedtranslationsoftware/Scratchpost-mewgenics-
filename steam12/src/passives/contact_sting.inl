struct ContactStingUse {
    void* unit;
    void* attacker;
    ULONGLONG until;
};
ContactStingUse g_contact_sting_last = {};
volatile LONG g_logged_contact_sting = 0;
volatile LONG g_logged_contact_sting_knock = 0;

bool ContactStingLiveHit(void* victim, const void* damage_instance, int* type) {
    if (!victim || !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return false;
    }
    const char* inst = static_cast<const char*>(damage_instance);
    *type = *reinterpret_cast<const int*>(inst + kDamageInstanceTypeOffset);
    return *reinterpret_cast<const int*>(inst + kDamageInstanceAmountOffset) > 0;
}

bool ContactStingNear(void* a, void* b) {
    void* at = FindCharacterTacticsObject(a);
    void* bt = FindCharacterTacticsObject(b);
    BoardPosition pa = {}, pb = {};
    return at && bt && ReadTacticsPosition(at, &pa) && ReadTacticsPosition(bt, &pb) &&
           std::abs(pa.x - pb.x) <= 1 && std::abs(pa.y - pb.y) <= 1;
}

bool ContactStingRepeat(void* owner, void* other) {
    const ULONGLONG now = GetTickCount64();
    if (g_contact_sting_last.unit == owner && g_contact_sting_last.attacker == other &&
        now < g_contact_sting_last.until) {
        return true;
    }
    g_contact_sting_last = {owner, other, now + kStandReactWindowMs};
    return false;
}

void ContactStingGive(const GimmickRule& rule, void* target, void* owner) {
    const bool stack = RuleArgBool(rule.args, "stack", true);
    ForecastList list;
    ForecastTierList(rule.args, "give", 1, &list);
    for (int g = 0; g < list.count; ++g) {
        for (int i = 0; i < list.groups[g].count; ++i) {
            const ForecastItem& item = list.groups[g].items[i];
            if (!stack && MarkStacks(target, item.name) > 0) {
                continue;
            }
            DispatchStatusThroughChain(target, item.name, item.amount, owner);
        }
    }
}

void ContactStingKnock(void* victim) {
    void* vt = FindCharacterTacticsObject(victim);
    BoardPosition v = {};
    if (!vt || !ReadTacticsPosition(vt, &v)) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "contact_sting") || !RuleArgBool(rule.args, "knock", false) ||
            UnitHasRingTag(victim, rule.passive)) {
            continue;
        }
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                void* owner = (dx || dy) ? FindCharacterAtPosition(victim, BoardPosition{v.x + dx, v.y + dy})
                                         : nullptr;
                if (!owner || owner == victim || !FollowUpCharacterAlive(owner) ||
                    !UnitHasRingTag(owner, rule.passive) || ContactStingRepeat(owner, victim)) {
                    continue;
                }
                ContactStingGive(rule, victim, owner);
                LogOnce(&g_logged_contact_sting_knock, kOwner,
                        "contact_sting: a unit knocked against the owner got its statuses");
                return;
            }
        }
    }
}

void ContactStingOnHit(void* victim, const void* damage_instance) {
    int type = 0;
    if (!ContactStingLiveHit(victim, damage_instance, &type)) {
        return;
    }
    if (type == 10) {
        ContactStingKnock(victim);
        return;
    }
    if (type != 1 && type != 2 && type != 4 && type != 12) {
        return;
    }
    const GimmickRule* rule = nullptr;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "contact_sting") &&
            UnitHasRingTag(victim, g_gimmick_rules[i].passive)) {
            rule = &g_gimmick_rules[i];
            break;
        }
    }
    if (!rule || (type == 12 && !RuleArgBool(rule->args, "trample", false))) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim) {
        return;
    }
    const void* ability = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(damage_instance) + kDamageInstanceAbilityOffset);
    if (ability && DukeAbilityIsBasicAttack(attacker, ability) && !RuleArgBool(rule->args, "basic", false)) {
        return;
    }
    if (!ContactStingNear(attacker, victim) || ContactStingRepeat(victim, attacker)) {
        return;
    }
    ContactStingGive(*rule, attacker, victim);
    LogOnce(&g_logged_contact_sting, kOwner, "contact_sting: a neighbour's hit gave it the owner's statuses");
}
