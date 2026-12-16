struct StandMarkHealUse {
    void* attacker;
    void* victim;
    ULONGLONG until;
};
constexpr ULONGLONG kStandMarkHealWindowMs = 2000;
constexpr int kMaxStandMarkHealUses = 8;
StandMarkHealUse g_stand_mark_heal_uses[kMaxStandMarkHealUses] = {};
int g_stand_mark_heal_next = 0;

void StandMarkHealAttacker(void* victim, const void* damage_instance) {
    if (!victim || !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return;
    }
    const char* inst = static_cast<const char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(inst + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(inst + kDamageInstanceAmountOffset);
    if (amount <= 0 || (type != 1 && type != 2 && type != 4) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim || FindStandOverlay(attacker)) {
        return;
    }
    int heal = 0;
    for (const StandOrder& o : g_stand_orders) {
        if (o.used && o.target == victim && StandOrderUnitLive(o.owner, o.owner_generation) &&
            StandUnitIsFoe(o.owner, victim)) {
            heal = StandPowerSum(o.owner, "mark_heal_attacker");
            if (heal > 0) break;
        }
    }
    if (heal <= 0) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    for (const StandMarkHealUse& u : g_stand_mark_heal_uses) {
        if (u.attacker == attacker && u.victim == victim && now < u.until) {
            return;
        }
    }
    g_stand_mark_heal_uses[g_stand_mark_heal_next] = {attacker, victim, now + kStandMarkHealWindowMs};
    g_stand_mark_heal_next = (g_stand_mark_heal_next + 1) % kMaxStandMarkHealUses;
    DispatchVanillaEffect(attacker, "HealthGain", heal, attacker);
}
