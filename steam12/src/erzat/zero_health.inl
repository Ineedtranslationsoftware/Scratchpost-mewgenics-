struct ZeroHealthEntry {
    void* character;
    int current;
    int maximum;
};
constexpr int kMaxZeroHealthEntries = 32;
ZeroHealthEntry g_zero_health[kMaxZeroHealthEntries] = {};
volatile LONG g_logged_zero_health = 0;
volatile LONG g_zero_health_diag_logs = 0;
volatile LONG g_logged_restore_health = 0;

bool HealthFieldsReadable(void* character) {
    return character &&
           IsReadableAddress(static_cast<const char*>(character) +
                                 kCharacterCurrentHealthOffset,
                             sizeof(int)) &&
           IsReadableAddress(static_cast<const char*>(character) +
                                 kCharacterMaxHealthOffset,
                             sizeof(int));
}

void ApplyZeroHealth(void* caster) {
    if (!HealthFieldsReadable(caster)) {
        return;
    }
    int* current = reinterpret_cast<int*>(static_cast<char*>(caster) +
                                          kCharacterCurrentHealthOffset);
    int* maximum = reinterpret_cast<int*>(static_cast<char*>(caster) +
                                          kCharacterMaxHealthOffset);
    ZeroHealthEntry* slot = nullptr;
    for (int i = 0; i < kMaxZeroHealthEntries; ++i) {
        if (g_zero_health[i].character == caster) {
            slot = &g_zero_health[i];
            break;
        }
        if (!slot && !g_zero_health[i].character) {
            slot = &g_zero_health[i];
        }
    }
    if (slot && (*current > 0 || *maximum > 0)) {
        slot->character = caster;
        slot->current = *current;
        slot->maximum = *maximum;
    }
    if (g_log && InterlockedIncrement(&g_zero_health_diag_logs) <= 20 &&
        IsReadableAddress(static_cast<const char*>(caster) +
                              kCharacterCurrentHealthOffset + sizeof(int),
                          sizeof(int))) {
        char text[160];
        wsprintfA(text, "zero_health diag: health %d max %d shield %d before zeroing",
                  *current, *maximum,
                  *reinterpret_cast<const int*>(static_cast<const char*>(caster) +
                                                kCharacterCurrentHealthOffset +
                                                sizeof(int)));
        Log(kOwner, text);
    }
    *current = 0;
    *maximum = 0;
    LogOnce(&g_logged_zero_health, kOwner,
            "zero_health: set a shield-only unit's health to 0");
}

void ApplyRestoreHealth(void* caster) {
    if (!HealthFieldsReadable(caster)) {
        return;
    }
    for (int i = 0; i < kMaxZeroHealthEntries; ++i) {
        if (g_zero_health[i].character != caster) {
            continue;
        }
        *reinterpret_cast<int*>(static_cast<char*>(caster) +
                                kCharacterMaxHealthOffset) =
            g_zero_health[i].maximum;
        *reinterpret_cast<int*>(static_cast<char*>(caster) +
                                kCharacterCurrentHealthOffset) =
            g_zero_health[i].current;
        g_zero_health[i].character = nullptr;
        LogOnce(&g_logged_restore_health, kOwner,
                "restore_health: gave a shield-only unit its health back");
        return;
    }
}
