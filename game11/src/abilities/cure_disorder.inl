constexpr int kCatDataDisorderSlotsOffset = 0x960;
constexpr int kCatDataDisorderSlotCount = 2;
constexpr int kCatDataPassiveSlotSize = 0x28;
volatile LONG g_logged_cure_disorder = 0;

bool CureOneDisorder(void* caster) {
    char* cat = static_cast<char*>(ShieldUnitCatData(caster));
    if (!cat || !g_character_detach_passive || !g_string_assign ||
        !IsWritableAddress(cat + kCatDataDisorderSlotsOffset,
                           kCatDataDisorderSlotCount * kCatDataPassiveSlotSize)) {
        return false;
    }
    char* filled[kCatDataDisorderSlotCount];
    int count = 0;
    for (int i = 0; i < kCatDataDisorderSlotCount; ++i) {
        char* slot = cat + kCatDataDisorderSlotsOffset + i * kCatDataPassiveSlotSize;
        SIZE_T size = 0;
        if (StdStringData(slot, &size) && size > 0 && !StdStringEquals(slot, "None")) {
            filled[count++] = slot;
        }
    }
    if (count == 0) {
        return false;
    }
    char* slot = filled[CardRandom(count)];
    g_character_detach_passive(caster, slot);
    g_string_assign(slot, "None", 4);
    *reinterpret_cast<int*>(slot + 0x20) = 1;
    if (g_character_refresh_abilities) {
        g_character_refresh_abilities(caster);
    }
    InterlockedIncrement(&g_passive_cache_generation);
    LogOnce(&g_logged_cure_disorder, kOwner, "CureRandomDisorder: a disorder was cured");
    return true;
}
