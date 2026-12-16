constexpr std::uint32_t kButchDepartRva = 0xAE360;
constexpr unsigned char kExpectedButchDepartPrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x7C,
                                                          0x24, 0x20, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xC0};
constexpr std::uint32_t kTrenchMaxParty = 5;
struct ButchDepartCats {
    void* box;
    std::uint32_t count, capacity;
    std::uint64_t* ids;
};
using ButchDepartFn = void(__fastcall*)(ButchDepartCats* depart);
ButchDepartFn g_original_butch_depart = nullptr;

long long MoundTrenchRookie();
void MoundTrenchUsed();

bool MoundTrenchReady() { return g_original_butch_depart != nullptr; }

bool MoundTrenchHouseBossNext() {
    std::uint64_t name_size = 0;
    int days = -1;
    const void* progression = PostCreatorProgression();
    return ReadAt(progression, kCatTalkHouseBossNameOffset + 0x10, &name_size) && name_size &&
           ReadAt(progression, kCatTalkHouseBossDaysOffset, &days) && days == 0;
}

void MoundFloodChargeFood(std::uint32_t cats);
#include "mound_mirror.inl"
#include "mound_lab.inl"
void __fastcall Hook_ButchDepart(ButchDepartCats* depart) {
    MoundMirrorDepart(depart);
    LabDepart(depart);
    if (depart && IsReadableAddress(depart, sizeof(*depart))) {
        const long long extra = g_setting_enable_wip ? MoundTrenchRookie() : 0;
        MoundFloodChargeFood(depart->count + (extra && depart->count < kTrenchMaxParty ? 1u : 0u));
    }
    const long long rookie = g_setting_enable_wip ? MoundTrenchRookie() : 0;
    if (!rookie || !depart || !IsReadableAddress(depart, sizeof(*depart)) || depart->count == 0 ||
        depart->count >= kTrenchMaxParty || !IsReadableAddress(depart->ids, depart->count * sizeof(std::uint64_t)) ||
        MoundTrenchHouseBossNext()) {
        g_original_butch_depart(depart);
        return;
    }
    std::uint64_t ids[kTrenchMaxParty] = {};
    for (std::uint32_t i = 0; i < depart->count; ++i) {
        ids[i] = depart->ids[i];
        if (ids[i] == static_cast<std::uint64_t>(rookie)) {
            g_original_butch_depart(depart);
            return;
        }
    }
    ids[depart->count] = static_cast<std::uint64_t>(rookie);
    ButchDepartCats longer = *depart;
    longer.count = longer.capacity = depart->count + 1;
    longer.ids = ids;
    g_original_butch_depart(&longer);
    MoundTrenchUsed();
    char line[96];
    wsprintfA(line, "trenchcoat: cat %I64d rides along as cat %u", rookie, longer.count);
    Log(kOwner, line);
}

void InstallMoundTrenchcoat(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip ||
        !(PrologueMatches(base, kButchDepartRva, kExpectedButchDepartPrologue, sizeof(kExpectedButchDepartPrologue)) ||
          IsMewjectorHookEntry(base, kButchDepartRva))) {
        Log(kOwner, "trenchcoat: depart bytes did not match; rack off");
        return;
    }
    void* original = nullptr;
    if (api.install_hook(kButchDepartRva, 0, reinterpret_cast<void*>(&Hook_ButchDepart), &original, 40, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_butch_depart = reinterpret_cast<ButchDepartFn>(original);
        Log(kOwner, "trenchcoat: installed depart hook");
    }
}
