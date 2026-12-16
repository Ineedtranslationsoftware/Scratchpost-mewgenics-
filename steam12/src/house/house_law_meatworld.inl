constexpr std::uint32_t kBirthDefectPassiveRva = 0xC8670;
constexpr std::uint32_t kBirthDefectReturnRva = 0xAE0B8;
constexpr unsigned char kExpectedBirthDefectPassivePrologue[] = {
    0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x18,0x57,0x48,0x81,0xEC,0x90,0x00,0x00,0x00,
};
constexpr unsigned char kExpectedMeatworldMutatePrologue[] = {
    0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x4C,0x89,0x44,0x24,0x18,0x55,0x57,
};
using BirthDefectPassiveFn = std::uint64_t(__fastcall*)(void*, const void*);
CatMutatePieceFn g_original_meatworld_mutate = nullptr;
BirthDefectPassiveFn g_original_meatworld_defect = nullptr;

bool HouseLawMeatworldReady() {
    return HouseLawCareReady() && g_cat_mutations && g_house_soap.mutate_piece &&
           g_original_meatworld_mutate && g_original_meatworld_defect;
}

char __fastcall Hook_MeatworldMutate(void* cat, int part, void* tag) {
    if(MoundPureFleshNight()) return 0;
    return g_original_meatworld_mutate(cat, part, tag);
}

std::uint64_t __fastcall Hook_MeatworldBirthDefect(void* child, const void* pool) {
    if(MoundPureFleshNight()) return 0;
    return g_original_meatworld_defect(child, pool);
}

void InstallHouseLawMeatworld(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip || !HouseLawCareReady()) return;
    if (!PrologueMatches(base, kCatMutatePieceRva, kExpectedMeatworldMutatePrologue,
                         sizeof(kExpectedMeatworldMutatePrologue)) ||
        !PrologueMatches(base, kBirthDefectPassiveRva, kExpectedBirthDefectPassivePrologue,
                         sizeof(kExpectedBirthDefectPassivePrologue))) {
        Log(kOwner, "house_laws: Meatworld mutation or birth-defect bytes did not match");
        return;
    }
    void* original = nullptr;
    if (api.install_hook(kCatMutatePieceRva, 0, reinterpret_cast<void*>(&Hook_MeatworldMutate),
                         &original, 40, kOwner) && original) {
        g_original_meatworld_mutate = reinterpret_cast<CatMutatePieceFn>(original);
    }
    original = nullptr;
    if (api.install_hook(kBirthDefectPassiveRva, 0, reinterpret_cast<void*>(&Hook_MeatworldBirthDefect),
                         &original, 40, kOwner) && original) {
        g_original_meatworld_defect = reinterpret_cast<BirthDefectPassiveFn>(original);
    }
}
