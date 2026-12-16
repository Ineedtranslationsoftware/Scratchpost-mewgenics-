constexpr std::uint32_t kHouseBreedRollRva = 0xD7940;
constexpr std::uint32_t kHouseBreedFirstReturnRva = 0x1F3434;
constexpr std::uint32_t kHouseBreedSecondReturnRva = 0x1F3464;
constexpr std::uint32_t kCoreKittenRva = 0xD7FD0;
constexpr unsigned char kExpectedHouseBreedRoll[] = {0x48,0x83,0xEC,0x38,0x0F,0x29,0x74,0x24,0x20,0x0F,0x28,0xF2,0x0F,0x28,0xD3};
constexpr unsigned char kExpectedCoreKitten[] = {0x40,0x53,0x48,0x83,0xEC,0x40,0x8B,0x05,0xF4,0x54,0xE3,0x00,0x48,0x8D,0x54,0x24};
using HouseBreedRollFn = bool(__fastcall*)(void*, void*, double, double);
using CoreKittenFn = bool(__fastcall*)(const void*);
HouseBreedRollFn g_house_breed_roll = nullptr;
CoreKittenFn g_core_is_kitten = nullptr;

bool HouseLawCoreReady() {
    return g_house_breed_roll && g_core_is_kitten;
}

bool __fastcall Hook_HouseLawBreedRoll(void* cat, void* other, double comfort, double furniture) {
    if (MoundCatAwayForNight(cat) || MoundCatAwayForNight(other) ||
        MoundWorkerSkipsBreeding(cat) || MoundWorkerSkipsBreeding(other) ||
        MoundBedRestSkipsInteraction(cat) || MoundBedRestSkipsInteraction(other) ||
        MoundPinBlocksPair(cat, other, true)) return false;
    const double factor = MoundStickyKittenFactor();
    if (factor == 1.0) return MoundBreedingRoll(cat,other,comfort,furniture);
    const double previous = g_mound_breed_factor;
    g_mound_breed_factor = factor;
    const bool bred = MoundBreedingRoll(cat,other,comfort,furniture);
    g_mound_breed_factor = previous;
    return bred;
}

void InstallHouseLawCore(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip) return;
    if (!PrologueMatches(base, kHouseBreedRollRva, kExpectedHouseBreedRoll, sizeof(kExpectedHouseBreedRoll)) ||
        !PrologueMatches(base, kCoreKittenRva, kExpectedCoreKitten, sizeof(kExpectedCoreKitten))) {
        Log(kOwner, "house_laws: Core breeding or age bytes did not match");
        return;
    }
    void* original = nullptr;
    if (!api.install_hook(kHouseBreedRollRva, 0, reinterpret_cast<void*>(&Hook_HouseLawBreedRoll),
                          &original, 40, kOwner) || !original) {
        Log(kOwner, "house_laws: could not install Core breeding roll");
        return;
    }
    g_house_breed_roll = reinterpret_cast<HouseBreedRollFn>(original);
    g_core_is_kitten = reinterpret_cast<CoreKittenFn>(base + kCoreKittenRva);
}
