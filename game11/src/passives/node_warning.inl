constexpr std::uint32_t kMapNodeClickRva = 0x228700;
constexpr unsigned char kExpectedMapNodeClickPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x56, 0x57,
    0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xEC, 0xC0,
};
constexpr std::uint32_t kYesNoPromptRva = 0x77DD30;
constexpr unsigned char kExpectedYesNoPromptPrologue[] = {
    0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x48,
    0x89, 0x50, 0x10, 0x48, 0x89, 0x48, 0x08, 0x53,
};
constexpr std::uint32_t kMapNodeYesCopyRva = 0x228350;
constexpr unsigned char kExpectedMapNodeYesCopyTail[] = {
    0x48, 0x89, 0x02, 0x48, 0x8B, 0x41, 0x08, 0x48,
    0x89, 0x42, 0x08, 0x48, 0x8B, 0xC2, 0xC3,
};
constexpr std::uint32_t kMapNodeYesCallRva = 0x228320;
constexpr int kMapNodeNameOffset = 0x30;
constexpr int kMapNodeMapOffset = 0x170;
constexpr int kMapTargetHolderOffset = 0xA0;
constexpr int kMapTargetNodeOffset = 0x60;
using MapNodeClickFn = void(__fastcall*)(void* click_callback);
using YesNoPromptFn = void(__fastcall*)(void* text, void* on_yes,
                                        void* on_no, void* screen);
MapNodeClickFn g_original_map_node_click = nullptr;
YesNoPromptFn g_yes_no_prompt = nullptr;
std::uintptr_t g_map_node_yes_vftable = 0;
bool g_node_warning_any = false;
volatile LONG g_node_warning_logs = 0;
volatile LONG g_logged_node_warning_text = 0;

bool SetupNodeWarnings(std::uintptr_t game_base) {
    g_node_warning_any = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        g_node_warning_any = g_node_warning_any ||
                             TextEquals(g_gimmick_rules[i].type, "node_warning") ||
                             TextEquals(g_gimmick_rules[i].type, "node_confirm");
    }
    if (!g_node_warning_any) {
        return false;
    }
    g_node_warning_any = false;
    if (!PrologueMatches(game_base, kYesNoPromptRva,
                         kExpectedYesNoPromptPrologue,
                         sizeof(kExpectedYesNoPromptPrologue))) {
        Log(kOwner, "node_warning: YesNoPrompt bytes did not match; no node warnings");
        return false;
    }
    const SIZE_T copy_size = 7 + sizeof(kExpectedMapNodeYesCopyTail);
    if (!IsRvaInsideImage(game_base, kMapNodeYesCopyRva, copy_size)) {
        Log(kOwner, "node_warning: the Yes action's copy function is missing; no node warnings");
        return false;
    }
    const auto* copy =
        reinterpret_cast<const unsigned char*>(game_base + kMapNodeYesCopyRva);
    if (!IsExecutableAddress(copy, copy_size) || copy[0] != 0x48 ||
        copy[1] != 0x8D || copy[2] != 0x05 ||
        !MemoryEquals(copy + 7, kExpectedMapNodeYesCopyTail,
                      sizeof(kExpectedMapNodeYesCopyTail))) {
        Log(kOwner, "node_warning: the Yes action's copy bytes did not match; no node warnings");
        return false;
    }
    std::int32_t displacement = 0;
    MemoryCopyBytes(&displacement, copy + 3, sizeof(displacement));
    const std::uintptr_t vftable = static_cast<std::uintptr_t>(
        static_cast<std::intptr_t>(game_base + kMapNodeYesCopyRva + 7) +
        displacement);
    const auto* slots = reinterpret_cast<const std::uintptr_t*>(vftable);
    if (!IsReadableAddress(slots, 6 * sizeof(std::uintptr_t)) ||
        slots[2] != game_base + kMapNodeYesCallRva) {
        Log(kOwner, "node_warning: the Yes action's vftable did not match; no node warnings");
        return false;
    }
    g_map_node_yes_vftable = vftable;
    g_yes_no_prompt = reinterpret_cast<YesNoPromptFn>(game_base + kYesNoPromptRva);
    g_node_warning_any = true;
    return true;
}

int NodeWarningRule(const void* node) {
    const char* name = static_cast<const char*>(node) + kMapNodeNameOffset;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if ((TextEquals(rule.type, "node_warning") ||
             TextEquals(rule.type, "node_confirm")) && rule.passive[0] &&
            StdStringEquals(name, rule.passive)) {
            return i;
        }
    }
    return -1;
}

bool ShowNodeWarning(void* node, const GimmickRule& rule) {
    char key[128] = {};
    if (!GetRuleArg(rule.args, "text", key, sizeof(key)) || !key[0]) {
        LogOnce(&g_logged_node_warning_text, kOwner,
                "node_warning: the rule has no text=");
        return false;
    }
    char* map = *reinterpret_cast<char* const*>(static_cast<char*>(node) +
                                                kMapNodeMapOffset);
    if (!map || !IsReadableAddress(map + kMapTargetHolderOffset, sizeof(void*))) {
        return false;
    }
    char* holder = *reinterpret_cast<char* const*>(map + kMapTargetHolderOffset);
    if (!holder || !IsReadableAddress(holder + kMapTargetNodeOffset, sizeof(void*))) {
        return false;
    }
    if (*reinterpret_cast<void* const*>(holder + kMapTargetNodeOffset) == node) {
        return false;
    }
    if (!g_string_assign) {
        return false;
    }
    GameString text;
    InitGameString(&text);
    g_string_assign(&text, key, StringLength(key));
    alignas(16) std::uintptr_t on_yes[8] = {};
    on_yes[0] = g_map_node_yes_vftable;
    on_yes[1] = reinterpret_cast<std::uintptr_t>(node);
    on_yes[7] = reinterpret_cast<std::uintptr_t>(on_yes);
    alignas(16) std::uintptr_t on_no[8] = {};
    g_yes_no_prompt(&text, on_yes, on_no, nullptr);
    if (g_log && InterlockedIncrement(&g_node_warning_logs) <= 40) {
        char line[220];
        wsprintfA(line, "node_warning: %s clicked, asked %s", rule.passive, key);
        Log(kOwner, line);
    }
    return true;
}

void __fastcall Hook_MapNodeClick(void* click_callback) {
    if (g_node_warning_any && IsReadableAddress(click_callback, 0x10)) {
        void* node = *reinterpret_cast<void* const*>(
            static_cast<char*>(click_callback) + 8);
        if (node && IsReadableAddress(node, kMapNodeMapOffset + sizeof(void*))) {
            const int rule = NodeWarningRule(node);
            if (rule >= 0 && ShowNodeWarning(node, g_gimmick_rules[rule])) {
                return;
            }
        }
    }
    if (g_original_map_node_click) {
        g_original_map_node_click(click_callback);
    }
}
