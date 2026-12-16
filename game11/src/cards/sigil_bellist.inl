constexpr std::uint32_t kCounterAttackAppliedRva = 0x2C3060;
constexpr unsigned char kExpectedCounterAttackAppliedPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x70, 0x18, 0x48, 0x89, 0x78, 0x20, 0x55,
};
using CounterAttackAppliedFn = void(__fastcall*)(void* status,
                                                  const void* damage_instance);
CounterAttackAppliedFn g_counter_attack_applied = nullptr;
struct BellistUnit {
    void* unit;
    void* battle;
    alignas(16) unsigned char status[0x100];
    bool neighbors;
    bool chime_keeper;
};
constexpr int kMaxBellistUnits = 16;
BellistUnit g_bellist_units[kMaxBellistUnits] = {};
int g_bellist_next = 0;
int g_bellist_registered = 0;
volatile LONG g_bellist_logs = 0;

void ForgetBellistUnit(void* unit) {
    for (BellistUnit& entry : g_bellist_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
            entry.battle = nullptr;
        }
    }
}

BellistUnit* BellistSlot(void* unit, void* battle, const void* node) {
    if (!g_counter_attack_applied || !unit || !battle ||
        !IsReadableAddress(static_cast<char*>(unit) + 0x18, sizeof(void*))) {
        CardLog("card_sigil: sigil_counter_neighbors / card_chime_keeper is off (game code not found)");
        return nullptr;
    }
    BellistUnit* slot = nullptr;
    for (BellistUnit& entry : g_bellist_units) {
        if (entry.unit == unit) {
            slot = &entry;
            break;
        }
    }
    if (!slot) {
        slot = &g_bellist_units[g_bellist_next];
        g_bellist_next = (g_bellist_next + 1) % kMaxBellistUnits;
        slot->neighbors = false;
        slot->chime_keeper = false;
    } else if (slot->battle != battle) {
        slot->neighbors = false;
        slot->chime_keeper = false;
    }
    MemoryZeroBytes(slot->status, sizeof(slot->status));
    *reinterpret_cast<void**>(slot->status + 0x18) =
        *reinterpret_cast<void**>(static_cast<char*>(unit) + 0x18);
    *reinterpret_cast<void**>(slot->status + 0x38) = unit;
    *reinterpret_cast<const void**>(slot->status + 0x68) = node;
    slot->unit = unit;
    slot->battle = battle;
    ++g_bellist_registered;
    return slot;
}

void RegisterBellistUnit(void* unit, void* battle, const void* node) {
    BellistUnit* slot = BellistSlot(unit, battle, node);
    if (slot) {
        slot->neighbors = true;
        CardLog("card_sigil: registered a counter-neighbors summon");
    }
}

void RegisterChimeKeeper(void* unit, void* battle, const void* node) {
    BellistUnit* slot = BellistSlot(unit, battle, node);
    if (slot) {
        slot->chime_keeper = true;
        CardLog("card_sigil: registered a chime keeper summon");
    }
}

bool IsChimeSummon(void* unit);

void BellistOnUnitHit(void* victim, const void* damage_instance) {
    if (!g_bellist_registered || !g_counter_attack_applied || !victim ||
        !damage_instance) {
        return;
    }
    void* battle = ReadBattleKey(victim);
    void* attacker_object = *reinterpret_cast<void* const*>(damage_instance);
    void* attacker = nullptr;
    void* victim_object = FindCharacterTacticsObject(victim);
    BoardPosition victim_tile;
    if (!battle || !attacker_object || !victim_object ||
        !ReadTacticsObjectCharacter(attacker_object, &attacker) || !attacker ||
        !ReadTacticsPosition(victim_object, &victim_tile)) {
        return;
    }
    CharacterIsEnemyFn is_enemy = g_original_character_is_enemy;
    const bool victim_chime = IsChimeSummon(victim);
    for (BellistUnit& entry : g_bellist_units) {
        if (!entry.unit || entry.battle != battle || entry.unit == victim ||
            entry.unit == attacker ||
            !IsReadableAddress(static_cast<char*>(entry.unit) +
                                   kCharacterCurrentHealthOffset, sizeof(int)) ||
            *reinterpret_cast<const int*>(static_cast<char*>(entry.unit) +
                                          kCharacterCurrentHealthOffset) <= 0) {
            continue;
        }
        void* object = FindCharacterTacticsObject(entry.unit);
        BoardPosition tile;
        if (!object || !ReadTacticsPosition(object, &tile)) {
            continue;
        }
        const int dx = tile.x - victim_tile.x;
        const int dy = tile.y - victim_tile.y;
        const bool beside = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) == 1;
        const bool guarded = entry.chime_keeper && victim_chime && is_enemy &&
                             !is_enemy(entry.unit, victim, 0);
        if (!(entry.neighbors && beside) && !guarded) {
            continue;
        }
        if (!is_enemy || !is_enemy(entry.unit, attacker, 0)) {
            if (g_log && InterlockedIncrement(&g_bellist_logs) <= 20) {
                Log(kOwner, "sigil_counter_neighbors: a neighbor was hit by a non-enemy; no counter");
            }
            continue;
        }
        unsigned char stamp[8];
        MemoryCopyBytes(stamp, entry.status + 0xC8, sizeof(stamp));
        g_counter_attack_applied(entry.status, damage_instance);
        if (!MemoryEquals(stamp, entry.status + 0xC8, sizeof(stamp))) {
            SigilFxFire(entry.unit, "sigil_counter_neighbors");
        }
        if (g_log && InterlockedIncrement(&g_bellist_logs) <= 20) {
            Log(kOwner, "sigil_counter_neighbors: a neighbor was hit by an enemy, the game's counterattack code ran");
        }
    }
}
