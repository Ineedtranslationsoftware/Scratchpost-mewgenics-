constexpr std::uint32_t kLawSweepPoopRva = 0x2EF9D0;
constexpr unsigned char kExpectedLawSweepPoop[] = {0x40,0x53,0x48,0x83,0xEC,0x50,0x48,0x8B,0xD9};
constexpr std::uint32_t kLawRemoveHouseCorpseRva = 0x1FF2E0;
constexpr unsigned char kExpectedLawRemoveHouseCorpse[] = {
    0x40,0x57,0x48,0x83,0xEC,0x30,0x48,0x8B,0x05,0x43,0xB9,0x1D,0x01,0x48,0x8B,0xF9,
};
constexpr std::uint32_t kLawFighterListKittenReturnRva = 0x1EAE9F;
using LawSweepPoopFn = bool(__fastcall*)(void*);
using LawRemoveHouseCorpseFn = void(__fastcall*)(void*);
LawSweepPoopFn g_law_sweep_poop = nullptr;
LawRemoveHouseCorpseFn g_law_remove_house_corpse = nullptr;
CoreKittenFn g_law_native_is_kitten = nullptr;

bool HouseLawValidCall(std::uintptr_t base, std::uint32_t next, std::uint32_t target) {
    const auto* call = reinterpret_cast<const unsigned char*>(base + next - 5);
    std::int32_t displacement = 0;
    return IsReadableAddress(call, 5) && *call == 0xE8 && ReadAt(call, 1, &displacement) &&
           static_cast<std::int64_t>(next) + displacement == target;
}

bool MoundGrateBlocksSweep();
bool __fastcall Hook_LawSweepPoop(void* piece) {
    return !MoundGrateBlocksSweep() && g_law_sweep_poop(piece);
}

bool __fastcall Hook_LawFighterIsKitten(const void* data) {
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
    if(caller==g_game_base+kMoundOldAgeKittenReturnRva && MoundAgeSkipNativeStage(data))return true;
    return MoundAgeKitten(data,g_law_native_is_kitten(data));
}

constexpr std::uint32_t kLawBeaniesRewardRva = 0x1D0ED0;
constexpr std::uint32_t kLawBeaniesRewardReturnRva = 0x8EFE2D;
constexpr unsigned char kExpectedLawBeaniesReward[] = {
    0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x54,0x24,0x10,0x55,0x56,0x57,0x41,0x54,
};
using LawBeaniesRewardFn = void(__fastcall*)(void*, void*);
LawBeaniesRewardFn g_law_beanies_reward = nullptr;

bool MoundBiohazardPlaced();
void __fastcall Hook_LawBeaniesReward(void* quests, void* quest) {
    const auto return_site = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base;
    if (return_site != kLawBeaniesRewardReturnRva || !MoundBiohazardPlaced()) {
        g_law_beanies_reward(quests, quest);
        return;
    }
    int* coins = HouseCoins();
    const int before = coins ? *coins : 0;
    g_law_beanies_reward(quests, quest);
    if (coins && HouseCoins() == coins && *coins > before) {
        *coins = before;
        Log(kOwner, "mound: Biohazard Waiver Box waived the Beanies coin payment");
    }
}

void InstallHouseLawResources(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip) return;
    if (PrologueMatches(base, kLawRemoveHouseCorpseRva, kExpectedLawRemoveHouseCorpse,
                        sizeof(kExpectedLawRemoveHouseCorpse))) {
        g_law_remove_house_corpse = reinterpret_cast<LawRemoveHouseCorpseFn>(base + kLawRemoveHouseCorpseRva);
    }
    void* original = nullptr;
    if (PrologueMatches(base, kLawSweepPoopRva, kExpectedLawSweepPoop, sizeof(kExpectedLawSweepPoop)) &&
        api.install_hook(kLawSweepPoopRva, 0, reinterpret_cast<void*>(&Hook_LawSweepPoop), &original, 40, kOwner)) {
        g_law_sweep_poop = reinterpret_cast<LawSweepPoopFn>(original);
    }
    original = nullptr;
    if (PrologueMatches(base, kLawBeaniesRewardRva, kExpectedLawBeaniesReward,
                        sizeof(kExpectedLawBeaniesReward)) &&
        HouseLawValidCall(base, kLawBeaniesRewardReturnRva, kLawBeaniesRewardRva) &&
        api.install_hook(kLawBeaniesRewardRva, 0, reinterpret_cast<void*>(&Hook_LawBeaniesReward),
                         &original, 40, kOwner)) {
        g_law_beanies_reward = reinterpret_cast<LawBeaniesRewardFn>(original);
    }
    original = nullptr;
    if (PrologueMatches(base, kCoreKittenRva, kExpectedCoreKitten, sizeof(kExpectedCoreKitten)) &&
        HouseLawValidCall(base, kLawFighterListKittenReturnRva, kCoreKittenRva) &&
        HouseLawValidCall(base, kHouseFightRollRva + 0x1D, kCoreKittenRva) &&
        HouseLawValidCall(base, kHouseFightRollRva + 0x2D, kCoreKittenRva) &&
        api.install_hook(kCoreKittenRva, 0, reinterpret_cast<void*>(&Hook_LawFighterIsKitten),
                         &original, 40, kOwner)) {
        g_law_native_is_kitten = reinterpret_cast<CoreKittenFn>(original);
    }
}
