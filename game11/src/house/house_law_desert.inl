constexpr std::uint32_t kDesertFeedingRva = 0x1E90B4;
constexpr std::uint32_t kDesertRoundRva = 0xD4CB48;
constexpr std::uint32_t kDesertFedRva = 0x1E90C4;
constexpr std::uint32_t kDesertSearchFoodRva = 0x1E9130;
constexpr std::uint32_t kDesertMarkHungryRva = 0x1E91A8;
constexpr unsigned char kExpectedDesertFeeding[] = {
    0x0F, 0x28, 0xC6, 0xE8, 0x8C, 0x3A, 0xB6, 0x00, 0xF2, 0x0F, 0x2C, 0xD0, 0x85, 0xD2,
};
constexpr int kDesertRoomFoodOffset = 0x78;
constexpr std::uint64_t kDesertHungry = 4;

RoomNightFn g_desert_original_night = nullptr;
bool g_desert_ready = false;

bool HouseLawDesertReady() {
    return g_desert_ready;
}

std::uintptr_t DesertFeedStepBase(double multiplier, const void* house_cat, char* cat_data) {
    if(MoundRestNight() || MoundIsHibernating(cat_data)) return g_game_base+kDesertFedRva;
    if(MoundFoodPriorityHolds(multiplier, house_cat, cat_data)) return g_game_base+kDesertSearchFoodRva;
    if(MoundDroneFoodFree(cat_data) && (!g_mound_night || !g_mound_night->grate))return g_game_base+kDesertFedRva;
    if (!g_mound_night || !g_mound_night->grate || !house_cat || !cat_data ||
        !(multiplier > 0.0 && multiplier <= 1000000.0) || std::round(multiplier) <= 0) return 0;
    void* room = nullptr;
    if (ReadAt(house_cat, kHouseCatHolderOffset, &room) && MoundTryPoopMeal(room, cat_data))
        return g_game_base + kDesertFedRva;
    if(MoundDroneFoodFree(cat_data))return g_game_base+kDesertFedRva;
    return 0;
}

std::uintptr_t __fastcall DesertFeedStep(double multiplier, const void* house_cat, char* cat_data) {
    const std::uintptr_t next = DesertFeedStepBase(multiplier, house_cat, cat_data);
    if (next == g_game_base + kDesertFedRva) return next;
    if (MoundLockboxStarving(multiplier, house_cat, cat_data, next == g_game_base + kDesertSearchFoodRva) &&
        IsWritableAddress(cat_data + 0xBF8, sizeof(std::uint64_t))) {
        *reinterpret_cast<std::uint64_t*>(cat_data + 0xBF8) |= kDesertHungry;
    }
    return next;
}

void MoundFloodNight();
void MoundLampNightBegin(void* house);
void MoundLampNightFinish(void* house);
void LastItemsAfterNight(void* house);
void* __fastcall Hook_HouseLawsNight(void* house, void* report) {
    MoundNightPolicyEnter(house);
    const auto vacuum=MoundAreaGrid(house,23,2)?MoundEffectArea(12).item_uid:0;
    MoundFloodNight();
    HouseYardRestoreInventory();
    MoundSewersNight night{};
    night.house = house;
    night.litterbox = MoundSewersGrid(house, 1);
    night.grate = MoundSewersGrid(house, 2) != nullptr;
    night.throne = MoundSewersGrid(house, 3);
    HouseReworkEvent(house_rework::Event::NightBefore);
    if(!MoundRestNight()) MoundJunkyardNightBegin(house);
    else g_mound_flap_cat=0;
    MoundEasyNightBegin(house);
    PlateNight(house);
    MoundLampNightBegin(house);
    auto* previous = g_mound_night;
    g_mound_night = &night;
    void* result = g_desert_original_night(house, report);
    g_mound_night = previous;
    LastItemsAfterNight(house);
    MoundFinishSewersNight(night);
    MoundEasyNightFinish();
    MoundLampNightFinish(house);
    MoundCleaverDawn(house);
    if(vacuum)MoundRoombaDawn(house,vacuum);
    MoundJunkyardNightFinish();
    HouseReworkEvent(house_rework::Event::NightAfter);
    if (night.suppressed || night.redirected || night.meals) {
        char line[140];
        wsprintfA(line, "mound sewers: suppressed=%d redirected=%d poop meals=%d",
                  night.suppressed, night.redirected, night.meals);
        Log(kOwner, line);
    }
    MoundNightPolicyLeave();
    return result;
}

void InstallHouseLawDesert(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip) return;
    if (!PrologueMatches(base, kDesertFeedingRva, kExpectedDesertFeeding, sizeof(kExpectedDesertFeeding)) ||
        !(PrologueMatches(base, kHouseNightRva, kRoomNightBytes, sizeof(kRoomNightBytes)) ||
          IsMewjectorHookEntry(base, kHouseNightRva))) {
        Log(kOwner, "house_laws: Desert feeding bytes did not match");
        return;
    }
    void* original = nullptr;
    if (!api.install_hook(kHouseNightRva, 0, reinterpret_cast<void*>(&Hook_HouseLawsNight), &original, 40, kOwner) ||
        !original) {
        Log(kOwner, "house_laws: could not install Desert night hook");
        return;
    }
    g_desert_original_night = reinterpret_cast<RoomNightFn>(original);

    unsigned char bridge[] = {
        0x0F, 0x28, 0xC6,
        0x48, 0x8B, 0xD6,
        0x4C, 0x8B, 0xC3,
        0x48, 0xB8, 0,0,0,0,0,0,0,0,
        0xFF, 0xD0,
        0x48, 0x85, 0xC0,
        0x74, 0x02,
        0xFF, 0xE0,
        0x0F, 0x28, 0xC6,
        0x48, 0xB8, 0,0,0,0,0,0,0,0,
        0xFF, 0xD0,
        0,0,0,0,0,0,
        0xFF, 0x25, 0,0,0,0,
        0,0,0,0,0,0,0,0,
    };
    const auto step = reinterpret_cast<std::uintptr_t>(&DesertFeedStep);
    const auto round = base + kDesertRoundRva;
    const auto resume = base + kDesertFeedingRva + sizeof(kExpectedDesertFeeding);
    MemoryCopyBytes(bridge + 11, &step, sizeof(step));
    MemoryCopyBytes(bridge + 33, &round, sizeof(round));
    MemoryCopyBytes(bridge + 43, kExpectedDesertFeeding + 8, 6);
    MemoryCopyBytes(bridge + 55, &resume, sizeof(resume));

    unsigned char prefix[] = {
        0x0F,0x28,0xC6,
        0x48,0x8B,0xD3,
        0x48,0xB8,0,0,0,0,0,0,0,0,
        0xFF,0xD0,
        0x0F,0x28,0xF0
    };
    const auto food = reinterpret_cast<std::uintptr_t>(&MoundBedRestFood);
    MemoryCopyBytes(prefix+8,&food,sizeof(food));
    constexpr SIZE_T stub_size=sizeof(prefix)+sizeof(bridge);
    auto* stub = VirtualAlloc(nullptr, stub_size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!stub) {
        Log(kOwner, "house_laws: could not allocate Desert feeding bridge");
        return;
    }
    MemoryCopyBytes(stub,prefix,sizeof(prefix));
    MemoryCopyBytes(static_cast<unsigned char*>(stub)+sizeof(prefix), bridge, sizeof(bridge));
    DWORD old = 0;
    if (!VirtualProtect(stub, stub_size, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(stub, 0, MEM_RELEASE);
        return;
    }
    FlushInstructionCache(GetCurrentProcess(), stub, stub_size);
    unsigned char jump[] = {0xFF, 0x25, 0,0,0,0, 0,0,0,0,0,0,0,0};
    static_assert(sizeof(jump) == sizeof(kExpectedDesertFeeding));
    MemoryCopyBytes(jump + 6, &stub, sizeof(stub));
    auto* site = reinterpret_cast<void*>(base + kDesertFeedingRva);
    if (!VirtualProtect(site, sizeof(jump), PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(stub, 0, MEM_RELEASE);
        return;
    }
    MemoryCopyBytes(site, jump, sizeof(jump));
    DWORD ignore = 0;
    VirtualProtect(site, sizeof(jump), old, &ignore);
    FlushInstructionCache(GetCurrentProcess(), site, sizeof(jump));
    ForgetReadableRegions();
    g_desert_ready = true;
}
