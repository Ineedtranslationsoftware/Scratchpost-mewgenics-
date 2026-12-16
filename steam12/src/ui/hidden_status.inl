constexpr std::uint32_t kStatusBarIconRva = 0x836060;
constexpr std::uint32_t kStatusBarIcon2Rva = 0x835EB0;
constexpr std::uint32_t kStatusTooltipLineRva = 0x831620;
constexpr unsigned char kExpectedStatusBarIconPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x50, 0x48, 0x8B, 0x1A,
};
constexpr unsigned char kExpectedStatusBarIcon2Prologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x50, 0x48, 0x8B, 0x1A,
};
constexpr unsigned char kExpectedStatusTooltipLinePrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89,
                                                                0x54, 0x24, 0x10, 0x55, 0x56, 0x57};
constexpr int kMaxHiddenStatuses = 32;
constexpr int kMaxHiddenVtables = 64;

using StatusBarIconFn = void(__fastcall*)(void* captures, void** status_ptr);
using StatusTooltipLineFn = void(__fastcall*)(void* info, void* status, void* capture);
StatusBarIconFn g_original_status_bar_icon = nullptr;
StatusBarIconFn g_original_status_bar_icon2 = nullptr;
StatusTooltipLineFn g_original_status_tooltip_line = nullptr;
char g_hidden_statuses[kMaxHiddenStatuses][kIdBufSize] = {};
int g_hidden_status_count = 0;
struct HiddenVtable {
    const void* vtable;
    bool hidden;
};
HiddenVtable g_hidden_vtables[kMaxHiddenVtables] = {};
int g_hidden_vtable_count = 0;

void BuildHiddenStatusRules() {
    g_hidden_status_count = 0;
    g_hidden_vtable_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_hidden_status_count < kMaxHiddenStatuses; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "hidden_status") && g_gimmick_rules[i].passive[0]) {
            lstrcpynA(g_hidden_statuses[g_hidden_status_count++], g_gimmick_rules[i].passive, kIdBufSize);
        }
    }
}

bool StatusIsHidden(const void* status) {
    if (g_hidden_status_count == 0 || !status || !IsReadableAddress(status, sizeof(void*))) {
        return false;
    }
    const void* const* vtable = *reinterpret_cast<const void* const* const*>(status);
    if (!vtable) {
        return false;
    }
    for (int i = 0; i < g_hidden_vtable_count; ++i) {
        if (g_hidden_vtables[i].vtable == vtable) {
            return g_hidden_vtables[i].hidden;
        }
    }
    bool hidden = false;
    if (g_game_string_destroy && IsReadableAddress(vtable, sizeof(void*)) && vtable[0]) {
        GameString name = {};
        reinterpret_cast<ComponentGetNameFn>(const_cast<void*>(vtable[0]))(status, &name);
        for (int i = 0; i < g_hidden_status_count && !hidden; ++i) {
            hidden = StdStringEquals(&name, g_hidden_statuses[i]);
        }
        g_game_string_destroy(&name);
    }
    if (g_hidden_vtable_count < kMaxHiddenVtables) {
        g_hidden_vtables[g_hidden_vtable_count++] = {vtable, hidden};
    }
    return hidden;
}

void __fastcall Hook_StatusBarIcon(void* captures, void** status_ptr) {
    const void* status = (status_ptr && IsReadableAddress(status_ptr, sizeof(void*))) ? *status_ptr : nullptr;
    if (!StatusIsHidden(status) && g_original_status_bar_icon) {
        g_original_status_bar_icon(captures, status_ptr);
    }
}

void __fastcall Hook_StatusBarIcon2(void* captures, void** status_ptr) {
    const void* status = (status_ptr && IsReadableAddress(status_ptr, sizeof(void*))) ? *status_ptr : nullptr;
    if (!StatusIsHidden(status) && g_original_status_bar_icon2) {
        g_original_status_bar_icon2(captures, status_ptr);
    }
}

void __fastcall Hook_StatusTooltipLine(void* info, void* status, void* capture) {
    if (!StatusIsHidden(status) && g_original_status_tooltip_line) {
        g_original_status_tooltip_line(info, status, capture);
    }
}

bool InstallHiddenStatusHook(const MewjectorApi& api, std::uintptr_t game_base, std::uint32_t rva,
                             const unsigned char* prologue, SIZE_T prologue_size, void* hook,
                             void** original, const char* what) {
    char text[128];
    if (!PrologueMatches(game_base, rva, prologue, prologue_size) && !IsMewjectorHookEntry(game_base, rva)) {
        wsprintfA(text, "hidden_status: %s bytes did not match", what);
        Log(kOwner, text);
        return false;
    }
    void* found = nullptr;
    if (!api.install_hook(rva, 0, hook, &found, 30, kOwner) || !found || !IsExecutableAddress(found, 16)) {
        wsprintfA(text, "hidden_status: failed to install the %s hook", what);
        Log(kOwner, text);
        return false;
    }
    *original = found;
    return true;
}

void InstallHiddenStatusHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    if (g_hidden_status_count == 0) {
        return;
    }
    int n = 0;
    n += InstallHiddenStatusHook(api, game_base, kStatusBarIconRva, kExpectedStatusBarIconPrologue,
                                 sizeof(kExpectedStatusBarIconPrologue), reinterpret_cast<void*>(&Hook_StatusBarIcon),
                                 reinterpret_cast<void**>(&g_original_status_bar_icon), "status bar icon");
    n += InstallHiddenStatusHook(api, game_base, kStatusBarIcon2Rva, kExpectedStatusBarIcon2Prologue,
                                 sizeof(kExpectedStatusBarIcon2Prologue), reinterpret_cast<void*>(&Hook_StatusBarIcon2),
                                 reinterpret_cast<void**>(&g_original_status_bar_icon2), "status bar icon 2");
    n += InstallHiddenStatusHook(api, game_base, kStatusTooltipLineRva, kExpectedStatusTooltipLinePrologue,
                                 sizeof(kExpectedStatusTooltipLinePrologue),
                                 reinterpret_cast<void*>(&Hook_StatusTooltipLine),
                                 reinterpret_cast<void**>(&g_original_status_tooltip_line), "status tooltip");
    char text[128];
    wsprintfA(text, "installed hidden_status (%d statuses, %d of 3 hooks)", g_hidden_status_count, n);
    Log(kOwner, text);
}
