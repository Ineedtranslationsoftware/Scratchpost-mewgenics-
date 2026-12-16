constexpr std::uint32_t kHouseFightRollRva = 0xD2B20;
constexpr std::uint32_t kHouseFightRollReturnRva = 0x1EB0A9;
constexpr unsigned char kExpectedHouseFightRoll[] = {
    0x48,0x89,0x5C,0x24,0x08,0x57,0x48,0x83,0xEC,0x30,0x0F,0x29,0x74,0x24,0x20,
};
constexpr std::uint32_t kMoonFirstInjuryRva = 0x1EBC2C;
constexpr std::uint32_t kMoonSecondInjuryRva = 0x1EBF20;
constexpr std::uint32_t kMoonFirstOtherRva = 0x1EBE46;
constexpr std::uint32_t kMoonSecondOtherRva = 0x1EC133;
constexpr std::uint32_t kMoonRandomInjuryRva = 0xD0690;
constexpr unsigned char kExpectedMoonFirstInjury[] = {
    0x41,0x83,0xFE,0x01,0x0F,0x85,0x10,0x02,0x00,0x00,0x49,0x8B,0xCD,0xE8,0x52,0x4A,0xEE,0xFF,
};
constexpr unsigned char kExpectedMoonSecondInjury[] = {
    0x83,0xFE,0x01,0x0F,0x85,0x0A,0x02,0x00,0x00,0x49,0x8B,0xCF,0xE8,0x5F,0x47,0xEE,0xFF,
};
using HouseFightRollFn = bool(__fastcall*)(void*, void*, double);
HouseFightRollFn g_house_fight_roll = nullptr;
bool g_moon_installed = false;

bool HouseLawMoonReady() {
    return g_moon_installed && HouseLawDesertReady();
}

bool __fastcall Hook_HouseLawFightRoll(void* cat, void* other, double comfort) {
    if(MoundRestNight()) return false;
    if (MoundCatAwayForNight(cat) || MoundCatAwayForNight(other) ||
        MoundBedRestSkipsInteraction(cat) || MoundBedRestSkipsInteraction(other) ||
        MoundRoomPolicyBlocksFight(cat, other) || MoundPedestalBlocksFight(cat, other) ||
        MoundPinBlocksPair(cat, other, false)) return false;
    if(MoundBreedingProtectsFight(cat,other)){MoundDiffuserSuppressedBrawl(cat,other,g_house_fight_roll(cat,other,comfort));return false;}
    const double factor = (MoundRingPair(cat, other) ? 2.0 : 1.0) * MoundStickyFightFactor();
    if (factor == 1.0) return g_house_fight_roll(cat, other, comfort);
    double effective = comfort;
    long long hated = -1;
    if (ReadAt(cat, kBondHatesOffset, &hated) && hated == BondDataId(other)) effective = (std::max)(comfort, -0.25);
    const double* previous = g_mound_ring_comfort;
    const double previous_factor = g_mound_fight_factor;
    g_mound_ring_comfort = &effective;
    g_mound_fight_factor = factor;
    const bool fought = g_house_fight_roll(cat, other, comfort);
    g_mound_ring_comfort = previous;
    g_mound_fight_factor = previous_factor;
    return fought;
}

bool __fastcall HouseLawFightInjury(int result, const void* cat) {
    return result == 1 || (result == 2 && MoundRingSparesLoser(cat));
}

struct MoonInjuryBridge {
    unsigned char* code;
    void* site;
    SIZE_T length;
};

MoonInjuryBridge BuildMoonInjuryBridge(std::uintptr_t base, std::uint32_t rva, std::size_t length,
                                     std::uint32_t other, unsigned char outcome, unsigned char cat) {
    unsigned char bridge[] = {
        0,0,0,
        0,0,0,
        0x48,0xB8, 0,0,0,0,0,0,0,0,
        0xFF,0xD0,
        0x84,0xC0,
        0x74,0x1D,
        0,0,0,
        0x48,0xB8, 0,0,0,0,0,0,0,0,
        0xFF,0xD0,
        0xFF,0x25,0,0,0,0,
        0,0,0,0,0,0,0,0,
        0xFF,0x25,0,0,0,0,
        0,0,0,0,0,0,0,0,
    };
    const auto use_injury = reinterpret_cast<std::uintptr_t>(&HouseLawFightInjury);
    const auto injury = base + kMoonRandomInjuryRva;
    const auto resume = base + rva + length;
    const auto alternative = base + other;
    bridge[0] = outcome < 8 ? 0x90 : 0x41;
    bridge[1] = 0x8B;
    bridge[2] = static_cast<unsigned char>(0xC8 + (outcome & 7));
    bridge[3] = 0x49;
    bridge[4] = 0x8B;
    bridge[5] = static_cast<unsigned char>(0xD0 + cat);
    bridge[22] = 0x49;
    bridge[23] = 0x8B;
    bridge[24] = static_cast<unsigned char>(0xC8 + cat);
    MemoryCopyBytes(bridge + 8, &use_injury, sizeof(use_injury));
    MemoryCopyBytes(bridge + 27, &injury, sizeof(injury));
    MemoryCopyBytes(bridge + 43, &resume, sizeof(resume));
    MemoryCopyBytes(bridge + 57, &alternative, sizeof(alternative));
    auto* code = static_cast<unsigned char*>(
        VirtualAlloc(nullptr, sizeof(bridge), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return {};
    MemoryCopyBytes(code, bridge, sizeof(bridge));
    DWORD old = 0;
    if (!VirtualProtect(code, sizeof(bridge), PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return {};
    }
    FlushInstructionCache(GetCurrentProcess(), code, sizeof(bridge));
    return {code, reinterpret_cast<void*>(base + rva), length};
}

void InstallHouseLawMoon(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip || !HouseLawDesertReady()) return;
    if (!PrologueMatches(base, kHouseFightRollRva, kExpectedHouseFightRoll, sizeof(kExpectedHouseFightRoll)) ||
        !PrologueMatches(base, kMoonFirstInjuryRva, kExpectedMoonFirstInjury, sizeof(kExpectedMoonFirstInjury)) ||
        !PrologueMatches(base, kMoonSecondInjuryRva, kExpectedMoonSecondInjury, sizeof(kExpectedMoonSecondInjury))) {
        Log(kOwner, "house_laws: Moon fight bytes did not match");
        return;
    }
    void* original = nullptr;
    if (!api.install_hook(kHouseFightRollRva, 0, reinterpret_cast<void*>(&Hook_HouseLawFightRoll),
                          &original, 40, kOwner) || !original) {
        Log(kOwner, "house_laws: could not install Moon fight roll");
        return;
    }
    g_house_fight_roll = reinterpret_cast<HouseFightRollFn>(original);
    const MoonInjuryBridge gates[] = {
        BuildMoonInjuryBridge(base, kMoonFirstInjuryRva, sizeof(kExpectedMoonFirstInjury), kMoonFirstOtherRva, 14, 5),
        BuildMoonInjuryBridge(base, kMoonSecondInjuryRva, sizeof(kExpectedMoonSecondInjury), kMoonSecondOtherRva, 6, 7),
    };
    DWORD protections[2] = {};
    int protected_count = 0;
    for (const auto& gate : gates) {
        if (!gate.code || !VirtualProtect(gate.site, gate.length, PAGE_EXECUTE_READWRITE, &protections[protected_count])) break;
        ++protected_count;
    }
    if (protected_count == 2) {
        for (const auto& gate : gates) {
            unsigned char jump[18] = {0xFF,0x25,0,0,0,0,0,0,0,0,0,0,0,0,0x90,0x90,0x90,0x90};
            MemoryCopyBytes(jump + 6, &gate.code, sizeof(gate.code));
            MemoryCopyBytes(gate.site, jump, gate.length);
            FlushInstructionCache(GetCurrentProcess(), gate.site, gate.length);
        }
        g_moon_installed = true;
    } else {
        for (const auto& gate : gates) {
            if (gate.code) VirtualFree(gate.code, 0, MEM_RELEASE);
        }
        Log(kOwner, "house_laws: could not install Moon injury branches");
    }
    while (protected_count) {
        --protected_count;
        const auto& gate = gates[protected_count];
        DWORD unused = 0;
        VirtualProtect(gate.site, gate.length, protections[protected_count], &unused);
    }
    ForgetReadableRegions();
}
