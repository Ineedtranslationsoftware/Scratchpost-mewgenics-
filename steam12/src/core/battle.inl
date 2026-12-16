void* ReadBattleKey(void* holder);

bool SameBattleOrReset(void** recorded_grid, void* character) {
    void* grid = ReadBattleKey(character);
    if (!grid) {
        return true;
    }
    if (*recorded_grid && *recorded_grid != grid) {
        *recorded_grid = grid;
        return false;
    }
    *recorded_grid = grid;
    return true;
}

volatile ULONGLONG g_combat_menu_tick = 0;
constexpr ULONGLONG kCombatMenuAliveMs = 1500;

bool CombatScreenUp() {
    return GetTickCount64() - g_combat_menu_tick < kCombatMenuAliveMs;
}

void* ReadNativeAuraGrid(void* holder);

void* ReadBattleKey(void* holder) {
    void* grid = ReadNativeAuraGrid(holder);
    if (!grid || !IsReadableAddress(static_cast<const char*>(grid) + 0x8,
                                    sizeof(int))) {
        return grid;
    }
    const std::uint32_t serial =
        *reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(grid) + 0x8);
    return reinterpret_cast<void*>(0x100000000ull | serial);
}
