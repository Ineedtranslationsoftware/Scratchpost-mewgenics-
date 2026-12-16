struct StandGuardUse {
    void* guard;
    void* attacker;
    void* victim;
    ULONGLONG until;
};
constexpr ULONGLONG kStandGuardWindowMs = 2000;
StandGuardUse g_stand_guard_last = {};

struct StandGuardRound {
    void* guard;
    void* battle;
    int round;
    int used;
};
constexpr int kMaxStandGuardRounds = 16;
StandGuardRound g_stand_guard_rounds[kMaxStandGuardRounds] = {};
int g_stand_guard_round_next = 0;

StandGuardRound* StandGuardRoundEntry(void* guard) {
    void* battle = ReadBattleKey(guard);
    for (StandGuardRound& r : g_stand_guard_rounds) {
        if (r.guard == guard && r.battle == battle) return &r;
    }
    StandGuardRound& r = g_stand_guard_rounds[g_stand_guard_round_next];
    g_stand_guard_round_next = (g_stand_guard_round_next + 1) % kMaxStandGuardRounds;
    r = {guard, battle, -1, 0};
    return &r;
}

bool StandGuardUnitUp(void* unit) {
    int health = 0;
    return unit && ReadAt(unit, kCharacterCurrentHealthOffset, &health) && health > 0 &&
           IsReadableAddress(static_cast<const char*>(unit) + 0x4C2, 1) &&
           *(static_cast<const unsigned char*>(unit) + 0x4C2) == 0;
}

void* StandGuardHit(void* victim, const void* damage_instance) {
    if (g_stand_overlay_rule_count <= 0 || !victim || !damage_instance || !g_vanilla_character_is_enemy ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return nullptr;
    }
    const char* inst = static_cast<const char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(inst + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(inst + kDamageInstanceAmountOffset);
    if (amount <= 0 || (type != 1 && type != 2 && type != 4) || !StandGuardUnitUp(victim)) {
        return nullptr;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim) {
        return nullptr;
    }
    const ULONGLONG now = GetTickCount64();
    StandGuardUse& last = g_stand_guard_last;
    if (last.guard && last.attacker == attacker && now < last.until) {
        return last.victim == victim && StandGuardUnitUp(last.guard) ? last.guard : nullptr;
    }
    const unsigned char* inanimate = static_cast<const unsigned char*>(victim) + kCharacterBounceExcludedOffset;
    if (IsReadableAddress(inanimate, 1) && *inanimate != 0) {
        return nullptr;
    }
    for (StandOverlay& s : g_stand_overlays) {
        void* guard = s.owner;
        if (!s.renderer || s.twin || s.piece_owner != guard || guard == victim || !StandOverlayOwnerLive(s) ||
            !StandGuardUnitUp(guard) || g_vanilla_character_is_enemy(guard, victim, 0) ||
            !g_vanilla_character_is_enemy(guard, attacker, 0)) {
            continue;
        }
        const int per_round = StandPowerSum(guard, "guard_allies");
        if (per_round <= 0) {
            continue;
        }
        StandGuardRound* use = StandGuardRoundEntry(guard);
        const int round = BattleRound(guard);
        if (round != use->round) {
            use->round = round;
            use->used = 0;
        }
        if (use->used >= per_round || !SwapCharacterPositions(victim, guard)) {
            continue;
        }
        ++use->used;
        last = {guard, attacker, victim, now + kStandGuardWindowMs};
        StandOnTeleport(guard);
        return guard;
    }
    return nullptr;
}

bool AbilityIsTeleport(const void* ability) {
    const void* gon = ability && IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))
                          ? *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28)
                          : nullptr;
    for (int depth = 0; gon && depth < 6; ++depth) {
        char text[kIdBufSize] = {};
        if (GonHasField(gon, "template") && ReadGonFieldString(gon, "template", text, sizeof(text))) {
            return TextEquals(text, "teleport");
        }
        if (!GonHasField(gon, "variant_of") || !ReadGonFieldString(gon, "variant_of", text, sizeof(text))) {
            return false;
        }
        gon = AbilityDefinitionGon(text);
    }
    return false;
}
