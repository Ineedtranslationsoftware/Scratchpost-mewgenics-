constexpr std::uint32_t kMonkStanceSwitchRva = 0x261DD0;
constexpr unsigned char kExpectedMonkStanceSwitchPrologue[] = {
    0x40, 0x55, 0x53, 0x56, 0x57, 0x41, 0x56, 0x48,
    0x8D, 0x6C, 0x24, 0xC9, 0x48, 0x81, 0xEC, 0xF0,
};
constexpr int kMonkStancesUnitOffset = 0x38;
using MonkStanceSwitchFn = char(__fastcall*)(void* stances, int stance);

constexpr int kMaxStanceLooks = 8;
struct StanceLookRule {
    char cls[48];
    char clip[32];
};
struct StanceLook {
    StanceLookRule rules[kMaxStanceLooks];
    int count;
    MonkStanceSwitchFn original;
    void* quiet_animator;
    const StanceLookRule* quiet_rule;
};
StanceLook g_stance_look = {};
volatile LONG g_stance_look_logs = 0;

void BuildStanceLookRules() {
    StanceLook& s = g_stance_look;
    s.count = 0;
    for (int i = 0; i < g_gimmick_rule_count && s.count < kMaxStanceLooks; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "stance_look")) {
            continue;
        }
        StanceLookRule& out = s.rules[s.count];
        MemoryZeroBytes(&out, sizeof(out));
        if (!GetRuleArg(rule.args, "class", out.cls, sizeof(out.cls)) || !out.cls[0]) {
            continue;
        }
        GetRuleArg(rule.args, "clip", out.clip, sizeof(out.clip));
        ++s.count;
    }
    if (s.count > 0) {
        char text[64];
        wsprintfA(text, "rules: %d stance_look line(s)", s.count);
        Log(kOwner, text);
    }
}

const StanceLookRule* StanceLookRuleOf(void* unit) {
    const char* base = static_cast<const char*>(unit);
    if (!unit || !IsReadableAddress(base + kTacticsObjectCatDataOffset, sizeof(void*))) {
        return nullptr;
    }
    const char* cat = *reinterpret_cast<const char* const*>(base + kTacticsObjectCatDataOffset);
    if (!cat || !IsReadableAddress(cat + kCatDataClassStringOffset, 0x20)) {
        return nullptr;
    }
    for (int i = 0; i < g_stance_look.count; ++i) {
        if (StdStringEquals(cat + kCatDataClassStringOffset, g_stance_look.rules[i].cls)) {
            return &g_stance_look.rules[i];
        }
    }
    return nullptr;
}

bool OverwriteGameStringInPlace(GameString* s, const char* text) {
    const SIZE_T length = StringLength(text);
    if (!s || !IsWritableAddress(s, sizeof(GameString)) || length > s->capacity) {
        return false;
    }
    char* data = s->capacity > 0x0F ? *reinterpret_cast<char**>(s->inline_or_ptr) : s->inline_or_ptr;
    if (!data || !IsWritableAddress(data, length + 1)) {
        return false;
    }
    MemoryCopyBytes(data, text, length);
    data[length] = 0;
    s->size = length;
    return true;
}

void StanceLookPlay(void* animator, GameString* name) {
    StanceLook& s = g_stance_look;
    if (!s.quiet_animator || animator != s.quiet_animator ||
        !(StdStringEquals(name, "MonkMeleeToRanged") || StdStringEquals(name, "MonkRangedToMelee"))) {
        return;
    }
    OverwriteGameStringInPlace(name, s.quiet_rule && s.quiet_rule->clip[0] ? s.quiet_rule->clip : "REATnoClip");
}

char __fastcall Hook_MonkStanceSwitch(void* stances, int stance) {
    StanceLook& s = g_stance_look;
    void* unit = nullptr;
    const StanceLookRule* rule = nullptr;
    if (stances && IsReadableAddress(static_cast<char*>(stances) + kMonkStancesUnitOffset, sizeof(void*))) {
        unit = *reinterpret_cast<void**>(static_cast<char*>(stances) + kMonkStancesUnitOffset);
        rule = StanceLookRuleOf(unit);
    }
    if (!rule || s.quiet_animator) {
        return s.original(stances, stance);
    }
    char idle[48] = {};
    const bool had_idle = ReadAnimationAlias(unit, "idle", idle, sizeof(idle));
    s.quiet_animator = UnitAnimator(unit);
    s.quiet_rule = rule;
    const char changed = s.original(stances, stance);
    s.quiet_animator = nullptr;
    s.quiet_rule = nullptr;
    if (changed) {
        AliasAnimation(unit, "idle", had_idle ? idle : "idle");
        if (InterlockedIncrement(&g_stance_look_logs) <= 5) {
            char text[128];
            wsprintfA(text, "stance_look: a %s switched stance and kept its idle %s", rule->cls,
                      had_idle ? idle : "idle");
            Log(kOwner, text);
        }
    }
    return changed;
}

void InstallStanceLookHook(const MewjectorApi& api, std::uintptr_t game_base) {
    StanceLook& s = g_stance_look;
    if (s.count == 0) {
        return;
    }
    if (!PrologueMatches(game_base, kMonkStanceSwitchRva, kExpectedMonkStanceSwitchPrologue,
                         sizeof(kExpectedMonkStanceSwitchPrologue)) ||
        !g_anim_alias || !g_anim_alias_find) {
        Log(kOwner, "stance switch / animation alias bytes did not match; stance_look off");
        s.count = 0;
        return;
    }
    void* original = nullptr;
    if (api.install_hook(kMonkStanceSwitchRva, 0, reinterpret_cast<void*>(&Hook_MonkStanceSwitch), &original, 30,
                         kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        s.original = reinterpret_cast<MonkStanceSwitchFn>(original);
        Log(kOwner, "installed stance_look");
    } else {
        Log(kOwner, "failed to install the stance switch hook; stance_look off");
        s.count = 0;
    }
}
