constexpr int kAbilityChargeOffset = 0x50;
constexpr int kAbilityRequiresReloadOffset = 0x68;
constexpr int kAbilityChargeCounterOffset = 0x6B0;
volatile LONG g_logged_reload_ability = 0;

void ReloadOneAbility(void* caster, const char* id) {
    if (!g_character_find_ability) {
        return;
    }
    GameString text;
    if (!InitGameString(&text, id)) {
        return;
    }
    void* ability = g_character_find_ability(caster, &text, true);
    FreeGameString(&text);
    char* base = static_cast<char*>(ability);
    if (!ability || !IsReadableAddress(base + kAbilityChargeCounterOffset, sizeof(int)) ||
        !*(base + kAbilityRequiresReloadOffset)) {
        return;
    }
    const int charge = *reinterpret_cast<const int*>(base + kAbilityChargeOffset);
    int* counter = reinterpret_cast<int*>(base + kAbilityChargeCounterOffset);
    if (*counter < charge) {
        *counter = charge;
    }
    LogOnce(&g_logged_reload_ability, kOwner, "ReloadSpell: a requires_reload spell was reloaded");
}

void ReloadSpellAndUpgrade(void* caster, const char* id) {
    if (!caster || !id || !id[0]) {
        return;
    }
    ReloadOneAbility(caster, id);
    char upgraded[kIdBufSize + 2];
    lstrcpynA(upgraded, id, kIdBufSize);
    lstrcatA(upgraded, "2");
    ReloadOneAbility(caster, upgraded);
}
