constexpr std::uint32_t kDeathEventBuildRva = 0x128300;
constexpr unsigned char kExpectedDeathEventBuildPrologue[] = {
    0x48, 0xC7, 0x41, 0x38, 0x00, 0x00, 0x00, 0x00, 0x48, 0x8D, 0x05,
};
constexpr std::uint32_t kForEachPassiveRva = 0x11DE60;
constexpr unsigned char kExpectedForEachPassivePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57,
};
constexpr std::uint32_t kFunctionDestroyRva = 0x26F60;
constexpr unsigned char kExpectedFunctionDestroyPrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0xD9, 0x48, 0x8B, 0x49, 0x38, 0x48, 0x85, 0xC9,
};
using DeathEventBuildFn = void*(__fastcall*)(void* function, void* const* captures);
using ForEachPassiveFn = void(__fastcall*)(void* character, void* function);
using FunctionDestroyFn = void(__fastcall*)(void* function);
DeathEventBuildFn g_death_event_build = nullptr;
ForEachPassiveFn g_for_each_passive = nullptr;
FunctionDestroyFn g_function_destroy = nullptr;
struct DoubleDeathUnit {
    void* unit;
    void* battle;
};
constexpr int kMaxDoubleDeathUnits = 16;
DoubleDeathUnit g_double_death_units[kMaxDoubleDeathUnits] = {};
int g_double_death_next = 0;
int g_double_death_registered = 0;
int g_double_death_depth = 0;

void ForgetDoubleDeathUnit(void* unit) {
    for (DoubleDeathUnit& entry : g_double_death_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
            entry.battle = nullptr;
        }
    }
}

void RegisterDoubleDeathUnit(void* unit, void* battle) {
    if (!unit || !battle) {
        return;
    }
    ForgetDoubleDeathUnit(unit);
    g_double_death_units[g_double_death_next] = {unit, battle};
    g_double_death_next = (g_double_death_next + 1) % kMaxDoubleDeathUnits;
    ++g_double_death_registered;
    CardLog("card_sigil: registered a double-death summon");
}

void CardDeckOnUnitDied(void* unit);

void DoubleDeathOnUnitDied(void* unit) {
    if (!g_double_death_registered || !unit || g_double_death_depth > 8 ||
        !g_death_event_build || !g_for_each_passive || !g_function_destroy) {
        return;
    }
    const DeathSpot* noted = FindDeathSpot(unit);
    if (!noted || BloodValueOf(unit, noted->battle) <= 0) {
        return;
    }
    const DeathSpot spot = *noted;
    CharacterIsEnemyFn is_enemy = g_original_character_is_enemy;
    void* holder = nullptr;
    for (const DoubleDeathUnit& entry : g_double_death_units) {
        if (!entry.unit || entry.unit == unit || entry.battle != spot.battle ||
            !IsReadableAddress(static_cast<char*>(entry.unit) +
                                   kCharacterCurrentHealthOffset, sizeof(int)) ||
            *reinterpret_cast<const int*>(static_cast<char*>(entry.unit) +
                                          kCharacterCurrentHealthOffset) <= 0 ||
            (is_enemy && is_enemy(entry.unit, unit, 0))) {
            continue;
        }
        holder = entry.unit;
        break;
    }
    if (!holder) {
        return;
    }
    SigilFxFire(holder, "sigil_double_death");
    FxTile died = {};
    int grid_w = 0, grid_h = 0;
    if (ReadTacticsGridSize(holder, &grid_w, &grid_h) && grid_w > 0 && grid_h > 0) {
        died = {true, static_cast<float>(spot.tile.x), static_cast<float>(spot.tile.y), grid_w, grid_h};
    }
    ++g_double_death_depth;
    void* killer = spot.killer;
    void* killers = nullptr;
    void* captures[2] = {&killer, &killers};
    alignas(16) unsigned char event[0x40] = {};
    g_death_event_build(event, captures);
    g_for_each_passive(unit, event);
    g_function_destroy(event);
    CardDeckOnUnitDied(unit);
    GiveBattleBones(spot.battle, SigilCorpseBones(unit), "double death", &died,
                    killer ? killer : CorpseDestroyer(unit));
    --g_double_death_depth;
    CardLog("card_sigil: a summon died again (double death)");
}
