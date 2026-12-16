void SinLowHealthCheck(void* unit);

struct KillHealPending {
    void* caster;
    std::uint64_t caster_generation;
    void* battle;
    int amount;
};
constexpr int kMaxKillHealPending = 8;
KillHealPending g_kill_heal_pending[kMaxKillHealPending] = {};
int g_kill_heal_next = 0;
volatile LONG g_kill_heal_logs = 0;

const AbilityKeywordInfo* KillHealKeywords(const void* damage_instance) {
    if (!damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return nullptr;
    }
    void* ability = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(damage_instance) +
                                                    kDamageInstanceAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x30)) {
        return nullptr;
    }
    const AbilityKeywordInfo* info = AbilityKeywords(ability);
    return info && info->kill_heal_per_max_health > 0 ? info : nullptr;
}

int KillHealBefore(void* character, const void* damage_instance) {
    if (!character || !KillHealKeywords(damage_instance)) {
        return 0;
    }
    int health = 0;
    return ReadAt(character, kCharacterCurrentHealthOffset, &health) && health > 0 ? health : 0;
}

void RunKillHeal(std::uintptr_t payload) {
    KillHealPending& entry = g_kill_heal_pending[payload % kMaxKillHealPending];
    void* caster = entry.caster;
    const int amount = entry.amount;
    const bool same = caster && CharacterGenerationIs(caster, entry.caster_generation) &&
                      ReadBattleKey(caster) == entry.battle;
    entry = {};
    if (!same || !FollowUpCharacterAlive(caster) || UnitIsDead(caster)) {
        return;
    }
    if (amount > 0) {
        DispatchVanillaEffect(caster, "HealthGain", amount, caster);
    }
    SinLowHealthCheck(caster);
}

void KillHealAfter(void* character, const void* damage_instance, int before) {
    const AbilityKeywordInfo* info = KillHealKeywords(damage_instance);
    int after = 1;
    if (!info || before <= 0 || !ReadAt(character, kCharacterCurrentHealthOffset, &after) || after > 0) {
        return;
    }
    void* caster = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(damage_instance) + 0x10);
    if (!caster || caster == character) {
        return;
    }
    int max_health = 0;
    ReadAt(character, kCharacterMaxHealthOffset, &max_health);
    const int amount = REAT::Care::HealAmount(0, info->kill_heal_per_max_health, max_health);
    const int slot = g_kill_heal_next;
    g_kill_heal_next = (slot + 1) % kMaxKillHealPending;
    KillHealPending entry = {caster, 0, ReadBattleKey(caster), amount};
    if (!ReadCharacterGeneration(caster, &entry.caster_generation)) {
        return;
    }
    g_kill_heal_pending[slot] = entry;
    if (g_log && InterlockedIncrement(&g_kill_heal_logs) <= 24) {
        char text[96];
        wsprintfA(text, "kill_heal: downed a unit with %d max health, heal %d", max_health, amount);
        Log(kOwner, text);
    }
    if (!QueueGameCallback(caster, &RunKillHeal, static_cast<std::uintptr_t>(slot))) {
        RunKillHeal(static_cast<std::uintptr_t>(slot));
    }
}
