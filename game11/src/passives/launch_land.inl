constexpr int kMaxLaunchLandRules = 4;
constexpr int kLaunchFromOffset = 0xF0;
constexpr int kLaunchOwnerOffset = 0x38;

char g_launch_land_tags[kMaxLaunchLandRules][kIdBufSize] = {};
int g_launch_land_count = 0;
LaunchLandFn g_original_launch_land = nullptr;
volatile LONG g_logged_launch_land = 0;

void BuildLaunchLandRules() {
    g_launch_land_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_launch_land_count < kMaxLaunchLandRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "launch_land_double") && rule.passive[0]) {
            CopyRuleText(g_launch_land_tags[g_launch_land_count++], kIdBufSize, rule.passive);
        }
    }
}

void LaunchLandDouble(void* status) {
    char* s = static_cast<char*>(status);
    if (g_launch_land_count == 0 || !s || !IsReadableAddress(s + kLaunchOwnerOffset, sizeof(void*)) ||
        !IsReadableAddress(s + kLaunchFromOffset, sizeof(std::uint64_t)) ||
        !IsWritableAddress(s + kLaunchStacksOffset, sizeof(int))) {
        return;
    }
    void* unit = *reinterpret_cast<void**>(s + kLaunchOwnerOffset);
    int* stacks = reinterpret_cast<int*>(s + kLaunchStacksOffset);
    if (!unit || *stacks <= 0) {
        return;
    }
    const std::uint64_t from = *reinterpret_cast<const std::uint64_t*>(s + kLaunchFromOffset);
    const BoardPosition tile{static_cast<int>(static_cast<std::uint32_t>(from)),
                             static_cast<int>(static_cast<std::uint32_t>(from >> 32))};
    void* below = FindCharacterAtPosition(unit, tile);
    if (!below || below == unit || !FollowUpCharacterAlive(below)) {
        return;
    }
    for (int i = 0; i < g_launch_land_count; ++i) {
        if (BulletUnitHasTag(below, g_launch_land_tags[i])) {
            *stacks *= 2;
            LogOnce(&g_logged_launch_land, kOwner, "launch_land_double: a unit fell where a tagged unit stands");
            return;
        }
    }
}

void __fastcall Hook_LaunchLand(void* status) {
    LaunchLandDouble(status);
    if (g_original_launch_land) {
        g_original_launch_land(status);
    }
}

void InstallLaunchLandHook(const MewjectorApi& api, std::uintptr_t game_base) {
    if (!PrologueMatches(game_base, kLaunchLandRva, kExpectedLaunchLandPrologue, sizeof(kExpectedLaunchLandPrologue)) &&
        !IsMewjectorHookEntry(game_base, kLaunchLandRva)) {
        Log(kOwner, "launch_land_double: landing bytes did not match; the rule is off");
        return;
    }
    void* original = nullptr;
    if (!api.install_hook(kLaunchLandRva, 0, reinterpret_cast<void*>(&Hook_LaunchLand), &original, 30, kOwner) ||
        !original || !IsExecutableAddress(original, 16)) {
        Log(kOwner, "launch_land_double: the landing hook could not go in; the rule is off");
        return;
    }
    g_original_launch_land = reinterpret_cast<LaunchLandFn>(original);
    Log(kOwner, "installed the landing hook (launch_land_double)");
}
