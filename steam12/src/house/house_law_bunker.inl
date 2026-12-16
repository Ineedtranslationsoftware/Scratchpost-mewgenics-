constexpr std::uint32_t kBunkerStrayQuotaRva = 0x1F9160;
constexpr std::uint32_t kBunkerStrayCleanupRva = 0x1F9257;
constexpr unsigned char kExpectedBunkerStrayQuota[] = {
    0x45,0x85,0xF6,0x0F,0x8E,0xEE,0x00,0x00,0x00,0x48,0x8D,0x45,0x8F,0x48,0x89,0x44,0x24,0x40,
};
thread_local int g_bunker_stray_count = -1;
thread_local int g_clinic_quota_room = 0;
thread_local int g_clinic_expected = 0;
bool g_bunker_stray_installed = false;

bool HouseLawBunkerReady() {
    return g_bunker_stray_installed && g_house_soap.original_generate_strays;
}

long long __fastcall HouseLawBunkerQuota(long long normal) {
    const auto base = g_bunker_stray_count >= 0 ? g_bunker_stray_count : normal;
    if (!g_clinic_quota_room) return base;
    const int quota = static_cast<int>(base);
    if (quota >= g_clinic_quota_room-1) return base;
    g_clinic_expected = quota > 0 ? quota+1 : 1;
    return g_clinic_expected;
}

void InstallHouseLawBunker(std::uintptr_t base) {
    if (!g_setting_enable_wip) return;
    if (!PrologueMatches(base, kBunkerStrayQuotaRva, kExpectedBunkerStrayQuota, sizeof(kExpectedBunkerStrayQuota))) {
        Log(kOwner, "house_laws: Bunker stray bytes did not match");
        return;
    }
    unsigned char code[] = {
        0x49,0x8B,0xCE,
        0x48,0xB8,0,0,0,0,0,0,0,0,
        0xFF,0xD0,
        0x4C,0x8B,0xF0,
        0x4C,0x89,0x74,0x24,0x48,
        0x90,0x90,0x90,
        0x45,0x85,0xF6,
        0x7E,0x17,
        0x48,0x8D,0x45,0x8F,
        0x48,0x89,0x44,0x24,0x40,
        0xFF,0x25,0,0,0,0,
        0,0,0,0,0,0,0,0,
        0xFF,0x25,0,0,0,0,
        0,0,0,0,0,0,0,0,
    };
    const auto quota = reinterpret_cast<std::uintptr_t>(&HouseLawBunkerQuota);
    const auto resume = base + kBunkerStrayQuotaRva + sizeof(kExpectedBunkerStrayQuota);
    const auto cleanup = base + kBunkerStrayCleanupRva;
    MemoryCopyBytes(code + 5, &quota, sizeof(quota));
    MemoryCopyBytes(code + 46, &resume, sizeof(resume));
    MemoryCopyBytes(code + 60, &cleanup, sizeof(cleanup));
    auto* stub = VirtualAlloc(nullptr, sizeof(code), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!stub) return;
    MemoryCopyBytes(stub, code, sizeof(code));
    DWORD old = 0;
    if (!VirtualProtect(stub, sizeof(code), PAGE_EXECUTE_READ, &old)) {
        VirtualFree(stub, 0, MEM_RELEASE);
        return;
    }
    FlushInstructionCache(GetCurrentProcess(), stub, sizeof(code));

    unsigned char jump[sizeof(kExpectedBunkerStrayQuota)] = {0xFF,0x25,0,0,0,0};
    for (std::size_t i = 14; i < sizeof(jump); ++i) jump[i] = 0x90;
    MemoryCopyBytes(jump + 6, &stub, sizeof(stub));
    auto* site = reinterpret_cast<void*>(base + kBunkerStrayQuotaRva);
    if (!VirtualProtect(site, sizeof(jump), PAGE_EXECUTE_READWRITE, &old)) {
        VirtualFree(stub, 0, MEM_RELEASE);
        return;
    }
    MemoryCopyBytes(site, jump, sizeof(jump));
    DWORD unused = 0;
    VirtualProtect(site, sizeof(jump), old, &unused);
    FlushInstructionCache(GetCurrentProcess(), site, sizeof(jump));
    ForgetReadableRegions();
    g_bunker_stray_installed = true;
}
