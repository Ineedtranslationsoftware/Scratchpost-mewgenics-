constexpr int kMaxRetaliationRules = 4;
char g_retaliation_passive[kMaxRetaliationRules][kIdBufSize] = {};
int g_retaliation_percent[kMaxRetaliationRules][2] = {};
int g_retaliation_count = 0;

constexpr int kMaxHitConsumeRules = 4;
char g_hit_consume_passive[kMaxHitConsumeRules][kIdBufSize] = {};
char g_hit_consume_status[kMaxHitConsumeRules][kIdBufSize] = {};
int g_hit_consume_min_level[kMaxHitConsumeRules] = {};
int g_hit_consume_count = 0;

volatile LONG g_logged_hit_consume = 0;

bool CharacterOwnsMissGainPassive(void* character) {
    for (int i = 0; i < g_hit_consume_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(character, g_hit_consume_passive[i], &level) &&
            level >= g_hit_consume_min_level[i]) {
            return true;
        }
    }
    return false;
}

struct DamagerPair {
    void* holder;
    void* damager;
};
constexpr int kMaxDamagerPairs = 128;
DamagerPair g_damager_pairs[kMaxDamagerPairs] = {};
int g_damager_pair_next = 0;

bool CharacterOwnsRetaliationPassive(void* character) {
    for (int i = 0; i < g_retaliation_count; ++i) {
        if (CharacterHasPassive(character, g_retaliation_passive[i], nullptr)) {
            return true;
        }
    }
    return false;
}

bool HasDamagedPair(void* holder, void* damager) {
    for (const DamagerPair& pair : g_damager_pairs) {
        if (pair.holder == holder && pair.damager == damager) {
            return true;
        }
    }
    return false;
}

void RecordDamager(void* holder, void* damager) {
    if (HasDamagedPair(holder, damager)) {
        return;
    }
    g_damager_pairs[g_damager_pair_next] = {holder, damager};
    g_damager_pair_next = (g_damager_pair_next + 1) % kMaxDamagerPairs;
}

int RetaliationPercent(void* attacker, void* victim) {
    if (g_retaliation_count == 0 || !HasDamagedPair(attacker, victim)) {
        return 0;
    }
    for (int i = 0; i < g_retaliation_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(attacker, g_retaliation_passive[i], &level)) {
            return g_retaliation_percent[i][level >= 2 ? 1 : 0];
        }
    }
    return 0;
}

void ConsumeStatusesOnHit(void* attacker) {
    for (int i = 0; i < g_hit_consume_count; ++i) {
        const char* status = g_hit_consume_status[i];
        int level = 1;
        if (!CharacterHasPassive(attacker, g_hit_consume_passive[i], &level) ||
            level < g_hit_consume_min_level[i]) {
            continue;
        }
        const int tracked = ReadTrackedStatusStacks(attacker, status);
        if (tracked <= 0) {
            continue;
        }
        LogOnce(&g_logged_hit_consume, kOwner,
                "hit_consume: a landed attack removed the unit's stacks");
        if (DispatchVanillaEffect(attacker, status, -tracked)) {
            TrackStatusEffect(attacker, status, -tracked);
        }
    }
}
