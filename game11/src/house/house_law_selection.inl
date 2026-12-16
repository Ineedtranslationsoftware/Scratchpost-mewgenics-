constexpr std::uint32_t kLawLitterGateRva = 0x1EA11A;
constexpr std::uint32_t kLawLitterSkipRva = 0x1EA788;
constexpr std::uint32_t kLawCreateKittenRva = 0xD8580;
constexpr std::uint32_t kLawCreateKittenReturnRva = 0x1EA160;
constexpr unsigned char kExpectedLawLitterGate[] = {
    0x48,0x8B,0x0D,0x0F,0x0B,0x1F,0x01,
    0x48,0x83,0xB9,0x80,0x05,0x00,0x00,0x00,
    0x75,0x0A,0xBB,0x01,0x00,0x00,0x00,0x89,0x5D,0x80,0xEB,0x08,
    0x85,0xDB,0x0F,0x84,0x4B,0x06,0x00,0x00,
};
constexpr unsigned char kExpectedLawCreateKitten[] = {
    0x48,0x89,0x5C,0x24,0x10,0x48,0x89,0x6C,0x24,0x18,0x56,0x57,0x41,0x55,0x41,0x56,
};
using LawCreateKittenFn = char*(__fastcall*)(void*, long long, long long, const void*);
LawCreateKittenFn g_law_create_kitten = nullptr;
bool g_law_selection_installed = false;

int __fastcall HouseLawLitterCount(int rolled, bool first_day,const void* a,const void* b,const void* furniture) {
    return MoundPlanLitter(rolled,first_day,a,b,furniture);
}

char* __fastcall Hook_LawCreateKitten(void* cats, long long mom, long long dad,
                                      const void* furniture) {
    return MoundCreateBirth(cats,mom,dad,furniture,g_law_create_kitten,reinterpret_cast<std::uintptr_t>(_ReturnAddress())==g_game_base+kLawCreateKittenReturnRva);
}

void InstallHouseLawNaturalSelection(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip || !g_original_breed ||
        !PrologueMatches(base, kLawLitterGateRva, kExpectedLawLitterGate, sizeof(kExpectedLawLitterGate)) ||
        !PrologueMatches(base, kLawCreateKittenRva, kExpectedLawCreateKitten, sizeof(kExpectedLawCreateKitten)) ||
        !HouseLawValidCall(base, kLawCreateKittenReturnRva, kLawCreateKittenRva)) return;

unsigned char bridge[]={0x8b,0xcb,0x4d,0x8b,0xc7,0x4d,0x8b,0xce,0x48,0xa1,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x33,0xd2,0x48,0x83,0xb8,0x80,0x5,0x0,0x0,0x0,0xf,0x94,0xc2,0x48,0x83,0xec,0x30,0x48,0x8b,0x45,0x88,0x48,0x89,0x44,0x24,0x20,0x48,0xb8,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0xff,0xd0,0x48,0x83,0xc4,0x30,0x8b,0xd8,0x89,0x5d,0x80,0x48,0xb9,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x48,0x8b,0x9,0x85,0xc0,0xf,0x84,0xe,0x0,0x0,0x0,0xff,0x25,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0xff,0x25,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0};
{const std::uintptr_t value=base+0x13dac30;MemoryCopyBytes(bridge+10,&value,8);}
{const std::uintptr_t value=reinterpret_cast<std::uintptr_t>(&HouseLawLitterCount);MemoryCopyBytes(bridge+46,&value,8);}
{const std::uintptr_t value=base+0x13dac30;MemoryCopyBytes(bridge+67,&value,8);}
{const std::uintptr_t value=base+0x1ea13d;MemoryCopyBytes(bridge+92,&value,8);}
{const std::uintptr_t value=base+0x1ea788;MemoryCopyBytes(bridge+106,&value,8);}
    auto* code = static_cast<unsigned char*>(
        VirtualAlloc(nullptr, sizeof(bridge), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) return;
    MemoryCopyBytes(code, bridge, sizeof(bridge));
    DWORD old = 0;
    if (!VirtualProtect(code, sizeof(bridge), PAGE_EXECUTE_READ, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return;
    }
    FlushInstructionCache(GetCurrentProcess(), code, sizeof(bridge));
    if(!InstallMoundBreedingAdapters(api,base)){VirtualFree(code,0,MEM_RELEASE);return;}
    void* original = nullptr;
    if (!api.install_hook(kLawCreateKittenRva, 0, reinterpret_cast<void*>(&Hook_LawCreateKitten),
                          &original, 40, kOwner) || !original) {
        VirtualFree(code, 0, MEM_RELEASE);
        return;
    }
    g_law_create_kitten = reinterpret_cast<LawCreateKittenFn>(original);
    auto* gate = reinterpret_cast<unsigned char*>(base + kLawLitterGateRva);
    if (!VirtualProtect(gate, sizeof(kExpectedLawLitterGate), PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(code, 0, MEM_RELEASE);
        return;
    }
    unsigned char jump[] = {0xFF,0x25,0,0,0,0,0,0,0,0,0,0,0,0};
    MemoryCopyBytes(jump + 6, &code, sizeof(code));
    MemoryCopyBytes(gate, jump, sizeof(jump));
    for (std::size_t i = sizeof(jump); i < sizeof(kExpectedLawLitterGate); ++i) gate[i] = 0x90;
    FlushInstructionCache(GetCurrentProcess(), gate, sizeof(kExpectedLawLitterGate));
    DWORD ignored = 0;
    VirtualProtect(gate, sizeof(kExpectedLawLitterGate), old, &ignored);
    g_law_selection_installed = true;
}
