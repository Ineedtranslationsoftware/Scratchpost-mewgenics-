constexpr std::uint32_t kClassListRva = 0x2406A0;
constexpr unsigned char kExpectedClassListPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr std::uint32_t kItemAuxInitRva = 0x2EFD10;
constexpr unsigned char kExpectedItemAuxInitPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr std::uint32_t kAbilityPoolByNameRva = 0x7D7C10;
constexpr unsigned char kExpectedAbilityPoolByNamePrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C,
    0x24, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54,
};
constexpr std::uint32_t kPassivePoolByNameRva = 0x7D8740;
constexpr unsigned char kExpectedPassivePoolByNamePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55,
};
constexpr std::uint32_t kSwapAttackEventRva = 0x947A00;
constexpr unsigned char kExpectedSwapAttackEventPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x48,
};
constexpr int kClassNameStride = 0x20;
constexpr int kMaxRollSkipClasses = 64;
constexpr std::uint32_t kButchQuestSetupRva = 0x3C8810;
constexpr unsigned char kExpectedButchQuestSetupPrologue[] = {
    0x48, 0x8B, 0xC4, 0x89, 0x50, 0x10, 0x48, 0x89,
    0x48, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54,
};

using ClassListFn = long long*(__fastcall*)(void* registry, long long* out, char with_jester);
using RollPickerFn = void(__fastcall*)(void* self);
using PoolByNameFn = void*(__fastcall*)(void* pools, void* name);
using ButchQuestSetupFn = void(__fastcall*)(void* director, int act);
ClassListFn g_original_class_list = nullptr;
RollPickerFn g_original_item_aux_init = nullptr;
RollPickerFn g_original_swap_attack_event = nullptr;
PoolByNameFn g_original_ability_pool_by_name = nullptr;
PoolByNameFn g_original_passive_pool_by_name = nullptr;
ButchQuestSetupFn g_original_butch_quest_setup = nullptr;
char g_roll_skip_class[kMaxRollSkipClasses][kIdBufSize] = {};
int g_roll_skip_class_count = 0;
int g_roll_depth = 0;
DWORD g_roll_thread = 0;
volatile LONG g_roll_skip_logs = 0;
int g_butch_quest_depth = 0;
DWORD g_butch_quest_thread = 0;
std::uint64_t g_butch_class_random = 0;
volatile LONG g_butch_class_logs = 0;

int ButchClassRoll(int range) {
    if (!g_butch_class_random) {
        LARGE_INTEGER counter = {};
        QueryPerformanceCounter(&counter);
        g_butch_class_random = static_cast<std::uint64_t>(counter.QuadPart) ^
                               (GetTickCount64() << 17) ^ 0xA0761D6478BD642Full;
    }
    g_butch_class_random ^= g_butch_class_random << 13;
    g_butch_class_random ^= g_butch_class_random >> 7;
    g_butch_class_random ^= g_butch_class_random << 17;
    return static_cast<int>(g_butch_class_random % static_cast<std::uint64_t>(range));
}

bool ButchClassPrefix(const char* name, const char* prefix) {
    return name && std::strncmp(name, prefix, StringLength(prefix)) == 0;
}

void FilterButchClassList(long long* list) {
    if (!IsReadableAddress(list, 3 * sizeof(long long))) return;
    char* begin = reinterpret_cast<char*>(list[0]);
    char* end = reinterpret_cast<char*>(list[1]);
    if (!begin || end <= begin || (end - begin) % kClassNameStride != 0 ||
        !IsReadableAddress(begin, static_cast<SIZE_T>(end - begin))) return;

    int tainted_count = 0;
    int normal_count = 0;
    for (char* entry = begin; entry < end; entry += kClassNameStride) {
        char name[kIdBufSize] = {};
        StdStringReadValue(entry, name, sizeof(name));
        if (ButchClassPrefix(name, "Tainted")) ++tainted_count;
        else if (!ButchClassPrefix(name, "Tarnished")) ++normal_count;
    }
    if (!tainted_count && !normal_count) return;
    const int chosen = tainted_count ? ButchClassRoll(tainted_count) : -1;
    int tainted_index = 0;
    bool hermit_available = false;
    for (char* entry = begin; entry < end; entry += kClassNameStride) {
        char name[kIdBufSize] = {};
        StdStringReadValue(entry, name, sizeof(name));
        if (ButchClassPrefix(name, "Tainted") && tainted_index++ == chosen) {
            hermit_available = TextEquals(name, "TaintedHunter");
            break;
        }
    }

    char* write = begin;
    tainted_index = 0;
    int kept = 0;
    const int total = static_cast<int>((end - begin) / kClassNameStride);
    for (char* entry = begin; entry < end; entry += kClassNameStride) {
        char name[kIdBufSize] = {};
        StdStringReadValue(entry, name, sizeof(name));
        const bool tainted = ButchClassPrefix(name, "Tainted");
        const bool drop = ButchClassPrefix(name, "Tarnished") ||
                          (tainted && tainted_index++ != chosen) ||
                          (hermit_available && (TextEquals(name, "Druid") ||
                                                TextEquals(name, "Necromancer")));
        if (drop) {
            FreeGameString(reinterpret_cast<GameString*>(entry));
            continue;
        }
        if (write != entry) MemoryCopyBytes(write, entry, kClassNameStride);
        write += kClassNameStride;
        ++kept;
    }
    list[1] = reinterpret_cast<long long>(write);
    if (g_log && InterlockedIncrement(&g_butch_class_logs) <= 12) {
        char message[160];
        wsprintfA(message, "ButchJobs: %d of %d classes eligible; Hermit candidate %s",
                  kept, total, hermit_available ? "yes" : "no");
        Log(kOwner, message);
    }
}

void __fastcall Hook_ButchQuestSetup(void* director, int act) {
    const DWORD thread = GetCurrentThreadId();
    if (!g_butch_quest_depth) g_butch_quest_thread = thread;
    const bool entered = g_butch_quest_thread == thread;
    if (entered) ++g_butch_quest_depth;
    if (g_original_butch_quest_setup) g_original_butch_quest_setup(director, act);
    if (entered) --g_butch_quest_depth;
}

void BuildRandomRollRules() {
    g_roll_skip_class_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_roll_skip_class_count < kMaxRollSkipClasses; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "random_roll_skip_class") &&
            g_gimmick_rules[i].passive[0]) {
            lstrcpynA(g_roll_skip_class[g_roll_skip_class_count++], g_gimmick_rules[i].passive,
                      kIdBufSize);
        }
    }
}

bool RollSkipsClass(const char* name) {
    if (!name || !name[0]) {
        return false;
    }
    for (int i = 0; i < g_roll_skip_class_count; ++i) {
        const char* pattern = g_roll_skip_class[i];
        const SIZE_T length = StringLength(pattern);
        if (length > 1 && pattern[length - 1] == '*') {
            SIZE_T k = 0;
            while (k + 1 < length && name[k] == pattern[k]) {
                ++k;
            }
            if (k + 1 == length) {
                return true;
            }
        } else if (TextEquals(name, pattern)) {
            return true;
        }
    }
    return false;
}

struct RandomRollScope {
    bool entered = false;
    RandomRollScope() {
        const DWORD thread = GetCurrentThreadId();
        if (g_roll_depth == 0) {
            g_roll_thread = thread;
        }
        if (g_roll_thread == thread) {
            ++g_roll_depth;
            entered = true;
        }
    }
    ~RandomRollScope() {
        if (entered) {
            --g_roll_depth;
        }
    }
};

void FilterRollClassList(long long* list) {
    if (!IsReadableAddress(list, 3 * sizeof(long long))) {
        return;
    }
    char* begin = reinterpret_cast<char*>(list[0]);
    char* end = reinterpret_cast<char*>(list[1]);
    if (!begin || end <= begin || (end - begin) % kClassNameStride != 0 ||
        !IsReadableAddress(begin, static_cast<SIZE_T>(end - begin))) {
        return;
    }
    int kept = 0;
    int total = 0;
    for (char* entry = begin; entry < end; entry += kClassNameStride) {
        char name[kIdBufSize] = {};
        StdStringReadValue(entry, name, sizeof(name));
        ++total;
        if (!RollSkipsClass(name)) {
            ++kept;
        }
    }
    if (kept == 0 || kept == total) {
        return;
    }
    char* write = begin;
    for (char* entry = begin; entry < end; entry += kClassNameStride) {
        char name[kIdBufSize] = {};
        StdStringReadValue(entry, name, sizeof(name));
        if (RollSkipsClass(name)) {
            FreeGameString(reinterpret_cast<GameString*>(entry));
            continue;
        }
        if (write != entry) {
            MemoryCopyBytes(write, entry, kClassNameStride);
        }
        write += kClassNameStride;
    }
    list[1] = reinterpret_cast<long long>(write);
    if (g_log && InterlockedIncrement(&g_roll_skip_logs) <= 6) {
        char text[128];
        wsprintfA(text, "random_roll_skip_class: random class pick from %d of %d classes", kept, total);
        Log(kOwner, text);
    }
}

long long* __fastcall Hook_ClassList(void* registry, long long* out, char with_jester) {
    ClassListFn original = g_original_class_list;
    if (!original) {
        return out;
    }
    long long* result = original(registry, out, with_jester);
    if (g_butch_quest_depth > 0 && g_butch_quest_thread == GetCurrentThreadId() && out) {
        FilterButchClassList(out);
    } else if (g_roll_depth > 0 && g_roll_thread == GetCurrentThreadId() && out) {
        FilterRollClassList(out);
    }
    return result;
}

void __fastcall Hook_ItemAuxInit(void* item) {
    RandomRollScope scope;
    if (g_original_item_aux_init) {
        g_original_item_aux_init(item);
    }
}

void __fastcall Hook_SwapAttackEvent(void* self) {
    RandomRollScope scope;
    if (g_original_swap_attack_event) {
        g_original_swap_attack_event(self);
    }
}

void* __fastcall Hook_AbilityPoolByName(void* pools, void* name) {
    RandomRollScope scope;
    return g_original_ability_pool_by_name ? g_original_ability_pool_by_name(pools, name) : nullptr;
}

void* __fastcall Hook_PassivePoolByName(void* pools, void* name) {
    RandomRollScope scope;
    return g_original_passive_pool_by_name ? g_original_passive_pool_by_name(pools, name) : nullptr;
}

bool InstallRollHook(const MewjectorApi& api, std::uintptr_t game_base, std::uint32_t rva,
                     const unsigned char* prologue, SIZE_T prologue_size, void* hook,
                     void** original, const char* what) {
    if (!PrologueMatches(game_base, rva, prologue, prologue_size) &&
        !IsMewjectorHookEntry(game_base, rva)) {
        char text[128];
        wsprintfA(text, "random_roll_skip_class: %s bytes did not match", what);
        Log(kOwner, text);
        return false;
    }
    void* found = nullptr;
    if (!api.install_hook(rva, 0, hook, &found, 30, kOwner) || !found ||
        !IsExecutableAddress(found, 16)) {
        char text[128];
        wsprintfA(text, "random_roll_skip_class: failed to install the %s hook", what);
        Log(kOwner, text);
        return false;
    }
    *original = found;
    return true;
}

volatile LONG g_roll_class_list_pending = 0;

void TryInstallRollClassListHook() {
    if (InterlockedCompareExchange(&g_roll_class_list_pending, 0, 1) != 1 || !g_install_hook || !g_game_base) {
        return;
    }
    if (!PrologueMatches(g_game_base, kClassListRva, kExpectedClassListPrologue, sizeof(kExpectedClassListPrologue)) &&
        !IsMewjectorHookEntry(g_game_base, kClassListRva)) {
        Log(kOwner, "random_roll_skip_class: class list bytes did not match");
        return;
    }
    void* found = nullptr;
    if (!g_install_hook(kClassListRva, 0, reinterpret_cast<void*>(&Hook_ClassList), &found, 30, kOwner) || !found ||
        !IsExecutableAddress(found, 16)) {
        Log(kOwner, "random_roll_skip_class: failed to install the class list hook");
        return;
    }
    g_original_class_list = reinterpret_cast<ClassListFn>(found);
    char text[128];
    wsprintfA(text, "installed random_roll_skip_class class list hook (%d classes or prefixes)", g_roll_skip_class_count);
    Log(kOwner, text);
}

void InstallRandomRollHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    if (PrologueMatches(game_base, kButchQuestSetupRva, kExpectedButchQuestSetupPrologue,
                        sizeof(kExpectedButchQuestSetupPrologue))) {
        void* original_butch = nullptr;
        if (api.install_hook(kButchQuestSetupRva, 0, reinterpret_cast<void*>(&Hook_ButchQuestSetup),
                             &original_butch, 30, kOwner) && original_butch &&
            IsExecutableAddress(original_butch, 16)) {
            g_original_butch_quest_setup = reinterpret_cast<ButchQuestSetupFn>(original_butch);
            Log(kOwner, "installed ButchJobs class roster scope");
        } else {
            Log(kOwner, "ButchJobs class roster scope hook failed");
        }
    } else {
        Log(kOwner, "ButchJobs setup bytes did not match; class roster rules off");
    }
    int pickers = 0;
    if (g_roll_skip_class_count > 0) {
        pickers += InstallRollHook(api, game_base, kItemAuxInitRva, kExpectedItemAuxInitPrologue,
                                   sizeof(kExpectedItemAuxInitPrologue),
                                   reinterpret_cast<void*>(&Hook_ItemAuxInit),
                                   reinterpret_cast<void**>(&g_original_item_aux_init), "item aux init");
        pickers += InstallRollHook(api, game_base, kAbilityPoolByNameRva,
                                   kExpectedAbilityPoolByNamePrologue,
                                   sizeof(kExpectedAbilityPoolByNamePrologue),
                                   reinterpret_cast<void*>(&Hook_AbilityPoolByName),
                                   reinterpret_cast<void**>(&g_original_ability_pool_by_name),
                                   "ability pool");
        pickers += InstallRollHook(api, game_base, kPassivePoolByNameRva,
                                   kExpectedPassivePoolByNamePrologue,
                                   sizeof(kExpectedPassivePoolByNamePrologue),
                                   reinterpret_cast<void*>(&Hook_PassivePoolByName),
                                   reinterpret_cast<void**>(&g_original_passive_pool_by_name),
                                   "passive pool");
        pickers += InstallRollHook(api, game_base, kSwapAttackEventRva, kExpectedSwapAttackEventPrologue,
                                   sizeof(kExpectedSwapAttackEventPrologue),
                                   reinterpret_cast<void*>(&Hook_SwapAttackEvent),
                                   reinterpret_cast<void**>(&g_original_swap_attack_event),
                                   "swap basic attack event");
    }
    if (pickers == 0 && !g_original_butch_quest_setup) {
        return;
    }
    InterlockedExchange(&g_roll_class_list_pending, 1);
    char text[128];
    wsprintfA(text, "installed %d of 4 random class pickers; class list hook on first frame", pickers);
    Log(kOwner, text);
}
