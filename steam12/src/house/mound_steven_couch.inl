constexpr std::uint32_t kStevenSaveScumRva = 0x9017D0;
constexpr unsigned char kExpectedStevenSaveScumPrologue[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x55,
                                                             0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56};
constexpr int kStevenSaveScumCountOffset = 0xE0;
constexpr int kStevenCouchFreeScums = 2;
constexpr std::uint32_t kStevenScumNameRva = 0x115A988;
constexpr std::uint32_t kStevenScumHouseBossNameRva = 0x115AA00;
using StevenSaveScumFn = void(__fastcall*)(void* scum, int kind);
StevenSaveScumFn g_original_steven_save_scum = nullptr;

bool MoundPlacedNow(int group, int choice);
long long SoapCurrentDay();

bool MoundCouchReady() { return g_original_steven_save_scum != nullptr && g_original_start_adventure_body != nullptr; }

void MoundCouchFlag(char* out, long long day) { wsprintfA(out, "REATCouchRun_%I64d", day); }

void MoundCouchRememberRun() {
    if (!MoundCouchReady() || !MoundPlacedNow(15, 2)) return;
    const long long day = SoapCurrentDay();
    if (day < 0) return;
    char flag[48];
    MoundCouchFlag(flag, day);
    SaveSetFlag(flag);
    Log(kOwner, "steven couch: noted for this run");
}

bool MoundCouchThisRun() {
    const long long day = SoapCurrentDay();
    if (day < 0) return false;
    char flag[48];
    MoundCouchFlag(flag, day);
    return SaveHasFlag(flag);
}

bool StevenScumSwapDigit(char from, char to) {
    static const char* const kStem[2] = {"steven_savescum_", "steven_savescum_houseboss_"};
    char* digit[2] = {};
    for (int i = 0; i < 2; ++i) {
        char* name = reinterpret_cast<char*>(g_game_base + (i ? kStevenScumHouseBossNameRva : kStevenScumNameRva));
        const int len = lstrlenA(kStem[i]);
        if (!g_game_base || !IsReadableAddress(name, len + 2) || std::memcmp(name, kStem[i], len) != 0 ||
            name[len] != from || name[len + 1] != 0) {
            return false;
        }
        digit[i] = name + len;
    }
    for (char* d : digit) {
        DWORD old = 0, unused = 0;
        if (!VirtualProtect(d, 1, PAGE_READWRITE, &old)) continue;
        *d = to;
        VirtualProtect(d, 1, old, &unused);
    }
    return true;
}

void __fastcall Hook_StevenSaveScum(void* scum, int kind) {
    char* count_at = static_cast<char*>(scum) + kStevenSaveScumCountOffset;
    if (!g_setting_enable_wip || !scum || !IsWritableAddress(count_at, sizeof(int)) || !MoundCouchThisRun()) {
        g_original_steven_save_scum(scum, kind);
        return;
    }
    int* count = reinterpret_cast<int*>(count_at);
    const int real = *count + 1;
    const int counted = real <= kStevenCouchFreeScums + 1 ? 1 : real - kStevenCouchFreeScums;
    *count = counted - 1;
    const char scene = real == 2 ? '5' : (real == 3 ? '6' : 0);
    const bool swapped = scene && StevenScumSwapDigit('1', scene);
    g_original_steven_save_scum(scum, kind);
    if (swapped) StevenScumSwapDigit(scene, '1');
    *count = real;
    char line[96];
    wsprintfA(line, "steven couch: savescum %d counted as %d", real, counted);
    Log(kOwner, line);
}

void InstallMoundStevenCouch(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip || !g_original_start_adventure_body ||
        !(PrologueMatches(base, kStevenSaveScumRva, kExpectedStevenSaveScumPrologue, sizeof(kExpectedStevenSaveScumPrologue)) ||
          IsMewjectorHookEntry(base, kStevenSaveScumRva))) {
        Log(kOwner, "steven couch: savescum bytes did not match; couch off");
        return;
    }
    void* original = nullptr;
    if (api.install_hook(kStevenSaveScumRva, 0, reinterpret_cast<void*>(&Hook_StevenSaveScum), &original, 40, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_steven_save_scum = reinterpret_cast<StevenSaveScumFn>(original);
        Log(kOwner, "steven couch: installed savescum hook");
    }
}
