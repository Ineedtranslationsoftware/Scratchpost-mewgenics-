constexpr std::uint32_t kMoveTowardsAppliedRva = 0x2D0B00;
constexpr unsigned char kExpectedMoveTowardsAppliedPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
CounterAttackAppliedFn g_move_towards_applied = nullptr;
BellistUnit g_clinger_units[kMaxBellistUnits] = {};
int g_clinger_next = 0;
int g_clinger_registered = 0;

void ForgetClingerUnit(void* unit) {
    for (BellistUnit& entry : g_clinger_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
            entry.battle = nullptr;
        }
    }
}

void RegisterClingerUnit(void* unit, void* battle, const void* node) {
    if (!g_move_towards_applied || !unit || !battle ||
        !IsReadableAddress(static_cast<char*>(unit) + 0x18, sizeof(void*))) {
        CardLog("card_sigil: sigil_cling is off (game code not found)");
        return;
    }
    ForgetClingerUnit(unit);
    BellistUnit& slot = g_clinger_units[g_clinger_next];
    g_clinger_next = (g_clinger_next + 1) % kMaxBellistUnits;
    MemoryZeroBytes(slot.status, sizeof(slot.status));
    *reinterpret_cast<void**>(slot.status + 0x18) =
        *reinterpret_cast<void**>(static_cast<char*>(unit) + 0x18);
    *reinterpret_cast<void**>(slot.status + 0x38) = unit;
    *reinterpret_cast<const void**>(slot.status + 0x68) = node;
    slot.unit = unit;
    slot.battle = battle;
    ++g_clinger_registered;
    CardLog("card_sigil: registered a clinger summon");
}

void ClingerOnSummon(void* summon) {
    if (!g_clinger_registered || !g_move_towards_applied || !summon) {
        return;
    }
    void* battle = ReadBattleKey(summon);
    void* summon_object = FindCharacterTacticsObject(summon);
    if (!battle || !summon_object) {
        return;
    }
    alignas(16) unsigned char hit[kDamageInstanceBytes] = {};
    *reinterpret_cast<void**>(hit) = summon_object;
    *reinterpret_cast<int*>(hit + kDamageInstanceTypeOffset) = 1;
    *reinterpret_cast<int*>(hit + kDamageInstanceAmountOffset) = 1;
    CharacterIsEnemyFn is_enemy = g_original_character_is_enemy;
    for (BellistUnit& entry : g_clinger_units) {
        if (!entry.unit || entry.unit == summon || entry.battle != battle ||
            !IsReadableAddress(static_cast<char*>(entry.unit) +
                                   kCharacterCurrentHealthOffset, sizeof(int)) ||
            *reinterpret_cast<const int*>(static_cast<char*>(entry.unit) +
                                          kCharacterCurrentHealthOffset) <= 0 ||
            (is_enemy && is_enemy(entry.unit, summon, 0))) {
            continue;
        }
        g_move_towards_applied(entry.status, hit);
        CardLog("card_sigil: a clinger walks toward the new summon");
    }
}
