struct StandDodgeUse {
    void* unit;
    void* battle;
    int round;
    int used;
    void* attacker;
    ULONGLONG until;
};
constexpr int kMaxStandDodgeUses = 16;
constexpr ULONGLONG kStandDodgeWindowMs = 2000;
StandDodgeUse g_stand_dodge_uses[kMaxStandDodgeUses] = {};
int g_stand_dodge_next = 0;

StandDodgeUse* StandDodgeEntry(void* unit, void* battle) {
    for (StandDodgeUse& u : g_stand_dodge_uses) {
        if (u.unit == unit && u.battle == battle) return &u;
    }
    StandDodgeUse& u = g_stand_dodge_uses[g_stand_dodge_next];
    g_stand_dodge_next = (g_stand_dodge_next + 1) % kMaxStandDodgeUses;
    u = {};
    u.unit = unit;
    u.battle = battle;
    u.round = -1;
    return &u;
}

bool StandDodgeHit(void* character, const void* damage_instance) {
    if (!character || !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return false;
    }
    const char* inst = static_cast<const char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(inst + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(inst + kDamageInstanceAmountOffset);
    if (amount <= 0 || type == 3 || type == 5) {
        return false;
    }
    if (!IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(character) + 0x4C2) != 0) {
        return false;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == character || !FindCharacterTacticsObject(attacker)) {
        return false;
    }
    const int per_round = StandPowerSum(character, "dodge_behind");
    if (per_round <= 0) {
        return false;
    }
    StandDodgeUse* use = StandDodgeEntry(character, ReadBattleKey(character));
    const ULONGLONG now = GetTickCount64();
    if (use->attacker == attacker && now < use->until) {
        return true;
    }
    const int round = BattleRound(character);
    if (round != use->round) {
        use->round = round;
        use->used = 0;
    }
    if (use->used >= per_round) {
        return false;
    }
    void* object = FindCharacterTacticsObject(character);
    void* attacker_object = FindCharacterTacticsObject(attacker);
    BoardPosition at, from;
    int width = 0, height = 0;
    if (!object || !ReadTacticsPosition(attacker_object, &at) || !ReadTacticsPosition(object, &from) ||
        !ReadTacticsGridSize(character, &width, &height) || !g_original_tactics_move) {
        return false;
    }
    int facing[2] = {0, 0};
    ReadAt(attacker, kCharacterFacingOffset, &facing[0]);
    ReadAt(attacker, kCharacterFacingOffset + 4, &facing[1]);
    int fx = facing[0] > 0 ? 1 : facing[0] < 0 ? -1 : 0;
    int fy = facing[1] > 0 ? 1 : facing[1] < 0 ? -1 : 0;
    if (!fx && !fy) {
        const int dx = from.x - at.x, dy = from.y - at.y;
        if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) fx = dx > 0 ? 1 : dx < 0 ? -1 : 0;
        else fy = dy > 0 ? 1 : -1;
    }
    BoardPosition behind = {at.x - fx, at.y - fy};
    for (int k = 0; k < 4 && FindCharacterAtPosition(character, behind) == attacker; ++k) {
        behind = {behind.x - fx, behind.y - fy};
    }
    if ((!fx && !fy) || behind.x < 0 || behind.y < 0 || behind.x >= width || behind.y >= height ||
        FindBlockerAtPosition(character, behind)) {
        return false;
    }
    g_original_tactics_move(object, PackBoardPosition(behind), true, true);
    WriteStandFacing(character, fx, fy);
    ++use->used;
    use->attacker = attacker;
    use->until = now + kStandDodgeWindowMs;
    StandOnTeleport(character);
    return true;
}
