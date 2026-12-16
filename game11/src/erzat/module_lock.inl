struct ModuleLock {
    void* character;
    void* grid;
    char id[32];
};
ModuleLock g_module_locks[8] = {};
void* g_pending_module_v2 = nullptr;

const char* LockedModuleId(void* character) {
    if (!character) {
        return "";
    }
    for (const ModuleLock& lock : g_module_locks) {
        if (lock.character == character && lock.id[0]) {
            void* grid = ReadBattleKey(character);
            if (grid && lock.grid && grid != lock.grid) {
                return "";
            }
            return lock.id;
        }
    }
    return "";
}

void LockModule(void* character, const char* id) {
    if (!character || !id || !id[0]) {
        return;
    }
    ModuleLock* slot = nullptr;
    void* grid = ReadBattleKey(character);
    for (ModuleLock& lock : g_module_locks) {
        if (lock.character == character) {
            slot = &lock;
            break;
        }
        if (!slot && (!lock.character ||
                      (grid && lock.grid && lock.grid != grid))) {
            slot = &lock;
        }
    }
    if (!slot) {
        slot = &g_module_locks[0];
    }
    *slot = {};
    slot->character = character;
    slot->grid = grid;
    CopyIdStringInto(slot->id, sizeof(slot->id), id);
}

volatile LONG g_module_lock_logs = 0;
void RunPendingModuleV2(void* character) {
    if (!character || g_pending_module_v2 != character) {
        return;
    }
    g_pending_module_v2 = nullptr;
    CurrentModule* current = FindCurrentModule(character, false);
    if (!current || !current->id[0] || !current->install_id[0] ||
        !g_character_find_ability) {
        return;
    }
    GameString id;
    if (!InitGameString(&id, current->install_id)) {
        return;
    }
    void* ability = g_character_find_ability(character, &id, true);
    FreeGameString(&id);
    if (!ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                                       sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    void* swap = GonFieldNode(gon, "module_v2_swap");
    void* craft = GonFieldNode(gon, "module_v2_craft");
    const int swap_ok = GonNodeHasPool(swap);
    const int craft_ok = GonNodeHasPool(craft);
    if (swap_ok) {
        DispatchEffectNode(character, "SwapWeapon", swap);
    }
    if (craft_ok) {
        DispatchEffectNode(character, "Craft", craft);
    }
    if (g_log && InterlockedIncrement(&g_module_lock_logs) <= 20) {
        char text[200];
        wsprintfA(text, "module %s: locked and upgraded to V2 via %s (swap %d, craft %d)",
                  current->id, current->install_id, swap_ok, craft_ok);
        Log(kOwner, text);
    }
}
