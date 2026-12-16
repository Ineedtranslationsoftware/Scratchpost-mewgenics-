constexpr const char* kBrainOwner = "ClassGimmicks.BrainShells";

constexpr std::uint32_t kAnimAliasRva = 0x103DA0;
constexpr unsigned char kExpectedAnimAliasPrologue[] = {
    0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55,
};
constexpr std::uint32_t kAnimPlayRva = 0x9AA5B0;
constexpr unsigned char kExpectedAnimPlayPrologue[] = {
    0x4C, 0x89, 0x4C, 0x24, 0x20, 0x4C, 0x89, 0x44,
    0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x53,
};
constexpr std::uint32_t kAnimAliasFindRva = 0x91FF0;
constexpr unsigned char kExpectedAnimAliasFindPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x4C,
    0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr std::uint32_t kExtraTurnRva = 0x8E6D00;
constexpr unsigned char kExpectedExtraTurnPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83,
};
constexpr std::uint32_t kLoadMoveWeightsRva = 0x134F40;
constexpr unsigned char kExpectedLoadMoveWeightsPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x30, 0x01,
};
constexpr int kCharacterBrainOffset = 0x68;
constexpr int kBrainWeightsOffset = 0x50;
constexpr int kMovePresetTableOffset = 0x2F8;
constexpr std::uint32_t kCleanseRva = 0x2F75F0;
constexpr unsigned char kExpectedCleansePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x4C,
    0x89, 0x40, 0x18, 0x48, 0x89, 0x48, 0x08, 0x55,
};
constexpr int kCharacterAnimatorOffset = 0x58;
constexpr int kAnimatorAliasTableOffset = 0x78;
constexpr int kCharacterTakesTurnsOffset = 0xCD7;
constexpr int kCharacterDeadOffset = 0x4C2;
constexpr int kTurnManagerActingUnitOffset = 0x68;

using AnimAliasFn = void(__fastcall*)(void* character, const GameString* from,
                                      const GameString* to);
using AnimPlayFn = char(__fastcall*)(void* animator, GameString* name,
                                     GameString* fallback, void* callback,
                                     char flag, int value);
using AnimAliasFindFn = std::uint64_t(__fastcall*)(void* table,
                                                   const GameString* key,
                                                   std::uint64_t hash);
AnimAliasFn g_anim_alias = nullptr;
AnimPlayFn g_anim_play = nullptr;
AnimAliasFindFn g_anim_alias_find = nullptr;
using ExtraTurnFn = int(__fastcall*)(void* manager, void* unit, char flag);
ExtraTurnFn g_extra_turn = nullptr;
using CleanseFn = void(__fastcall*)(void* damage, void* target, void* source, int amount,
                                    const void* gon);
CleanseFn g_cleanse = nullptr;
using LoadMoveWeightsFn = void(__fastcall*)(void* brain, const GameString* name, void* weights);
LoadMoveWeightsFn g_load_move_weights = nullptr;

void __fastcall Hook_CharacterEndTurn(void* character);

constexpr int kMaxBrainRules = 4;
struct BrainRule {
    char brain_tag[48];
    char shell_tag[48];
    char look[16];
    char sleep[16];
    char sleep_start[16];
    char wake[16];
    int handoff;
    bool badges;
    char icon_dir[64];
    int icon_frames;
    int weapon_y;
};
BrainRule g_brain_rules[kMaxBrainRules] = {};
int g_brain_rule_count = 0;

constexpr int kMaxBrainShells = 12;
constexpr const char* kSleepKeys[3] = {"idle", "toidle", "weak"};
struct BrainShell {
    void* unit;
    std::uint64_t generation;
    char awake[3][16];
    bool asleep;
    int full_shield;
};
struct BrainState {
    void* battle;
    void* brain;
    std::uint64_t generation;
    int rule;
    bool on;
    bool passing;
    bool handoff;
    bool flicker;
    void* downed;
    char modules[32][40];
    int module_count;
    int flash_icon;
    char weapon_icon[112];
    ULONGLONG weapon_tick;
    void* active;
    BrainShell shells[kMaxBrainShells];
    int shell_count;
    void* round_first;
};
constexpr int kMaxBrains = 4;
BrainState g_brains[kMaxBrains] = {};
std::uint64_t g_brain_rng = 0;
volatile LONG g_brain_logs = 0;
volatile LONG g_logged_brain_block = 0;
volatile LONG g_logged_brain_other_board = 0;

void BrainLog(const char* text) {
    if (InterlockedIncrement(&g_brain_logs) <= 400) {
        Log(kBrainOwner, text);
    }
}

void BuildBrainShellRules() {
    g_brain_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "brain_shells")) {
            continue;
        }
        if (g_brain_rule_count >= kMaxBrainRules) {
            Log(kBrainOwner, "rules: too many brain_shells lines");
            break;
        }
        BrainRule& out = g_brain_rules[g_brain_rule_count];
        MemoryZeroBytes(&out, sizeof(out));
        if (!GetRuleArg(rule.args, "brain_tag", out.brain_tag, sizeof(out.brain_tag)) ||
            !GetRuleArg(rule.args, "shell_tag", out.shell_tag, sizeof(out.shell_tag)) ||
            !GetRuleArg(rule.args, "look", out.look, sizeof(out.look)) ||
            !out.brain_tag[0] || !out.shell_tag[0] || !out.look[0]) {
            Log(kBrainOwner, "rules: brain_shells needs brain_tag=, shell_tag= and look=");
            continue;
        }
        if (StringLength(out.look) + 7 > 15) {
            Log(kBrainOwner, "rules: brain_shells look= is too long (8 letters at most)");
            continue;
        }
        if (!GetRuleArg(rule.args, "sleep", out.sleep, sizeof(out.sleep)) || !out.sleep[0]) {
            CopyRuleText(out.sleep, sizeof(out.sleep), "sleepLoop");
        }
        if (!GetRuleArg(rule.args, "sleep_start", out.sleep_start, sizeof(out.sleep_start)) ||
            !out.sleep_start[0]) {
            CopyRuleText(out.sleep_start, sizeof(out.sleep_start), "sleepStart");
        }
        if (!GetRuleArg(rule.args, "wake", out.wake, sizeof(out.wake)) || !out.wake[0]) {
            CopyRuleText(out.wake, sizeof(out.wake), "sleepEnd");
        }
        char handoff[16] = {};
        if (GetRuleArg(rule.args, "handoff", handoff, sizeof(handoff))) {
            for (int i = 0; handoff[i] >= '0' && handoff[i] <= '9'; ++i) {
                out.handoff = out.handoff * 10 + (handoff[i] - '0');
            }
            out.handoff = out.handoff > 100 ? 100 : out.handoff;
        }
        char badges[8] = {};
        out.badges = !GetRuleArg(rule.args, "badges", badges, sizeof(badges)) ||
                     !TextEquals(badges, "off");
        if (!GetRuleArg(rule.args, "icon_dir", out.icon_dir, sizeof(out.icon_dir)) ||
            !out.icon_dir[0]) {
            CopyRuleText(out.icon_dir, sizeof(out.icon_dir), "ui/TaintedTinkerer/analog/weapons");
        }
        out.icon_frames = RuleArgInt(rule.args, "icon_frames", 16);
        out.icon_frames = out.icon_frames < 1 ? 1 : out.icon_frames;
        out.weapon_y = RuleArgInt(rule.args, "weapon_y", 95);
        ++g_brain_rule_count;
    }
    if (g_brain_rule_count > 0) {
        char text[96];
        wsprintfA(text, "rules: %d brain_shells line(s)", g_brain_rule_count);
        Log(kBrainOwner, text);
    }
}

void ResolveBrainShellFunctions(std::uintptr_t game_base) {
    if (PrologueMatches(game_base, kAnimAliasRva, kExpectedAnimAliasPrologue,
                        sizeof(kExpectedAnimAliasPrologue))) {
        g_anim_alias = reinterpret_cast<AnimAliasFn>(game_base + kAnimAliasRva);
    } else {
        Log(kBrainOwner, "animation alias function not found: brains keep their look");
    }
    if (PrologueMatches(game_base, kAnimPlayRva, kExpectedAnimPlayPrologue,
                        sizeof(kExpectedAnimPlayPrologue))) {
        g_anim_play = reinterpret_cast<AnimPlayFn>(game_base + kAnimPlayRva);
    } else {
        Log(kBrainOwner, "animation play function not found: no power on / off clips");
    }
    if (PrologueMatches(game_base, kAnimAliasFindRva, kExpectedAnimAliasFindPrologue,
                        sizeof(kExpectedAnimAliasFindPrologue))) {
        g_anim_alias_find = reinterpret_cast<AnimAliasFindFn>(game_base + kAnimAliasFindRva);
    } else {
        Log(kBrainOwner, "animation alias lookup not found: woken shells use plain idle");
    }
    if (PrologueMatches(game_base, kExtraTurnRva, kExpectedExtraTurnPrologue,
                        sizeof(kExpectedExtraTurnPrologue))) {
        g_extra_turn = reinterpret_cast<ExtraTurnFn>(game_base + kExtraTurnRva);
    } else {
        Log(kBrainOwner, "extra-turn function not found: shells can't hand their turn over");
    }
    if (PrologueMatches(game_base, kCleanseRva, kExpectedCleansePrologue,
                        sizeof(kExpectedCleansePrologue))) {
        g_cleanse = reinterpret_cast<CleanseFn>(game_base + kCleanseRva);
    } else {
        Log(kBrainOwner, "cleanse function not found: sleepers keep their debuffs");
    }
    if (PrologueMatches(game_base, kLoadMoveWeightsRva, kExpectedLoadMoveWeightsPrologue,
                        sizeof(kExpectedLoadMoveWeightsPrologue))) {
        g_load_move_weights = reinterpret_cast<LoadMoveWeightsFn>(game_base + kLoadMoveWeightsRva);
    } else {
        Log(kBrainOwner, "move weights loader not found: shells keep their own AI movement");
    }
}

bool MakeShortGameString(GameString* out, const char* text) {
    const SIZE_T length = StringLength(text);
    if (length > 15) {
        return false;
    }
    MemoryZeroBytes(out, sizeof(GameString));
    MemoryCopyBytes(out->inline_or_ptr, text, length);
    out->size = length;
    out->capacity = 15;
    return true;
}

bool UnitIsDead(const void* unit) {
    return unit && IsReadableAddress(static_cast<const char*>(unit) + kCharacterDeadOffset, 1) &&
           *(static_cast<const unsigned char*>(unit) + kCharacterDeadOffset) != 0;
}

void* UnitAnimator(void* unit) {
    if (!unit || !IsReadableAddress(static_cast<char*>(unit) + kCharacterAnimatorOffset, sizeof(void*))) {
        return nullptr;
    }
    void* animator = *reinterpret_cast<void**>(static_cast<char*>(unit) + kCharacterAnimatorOffset);
    return animator && IsReadableAddress(animator, 0x300) ? animator : nullptr;
}

void AliasAnimation(void* unit, const char* from, const char* to) {
    GameString a, b;
    if (!g_anim_alias || !UnitAnimator(unit)) {
        return;
    }
    if (InitGameString(&a, from)) {
        if (InitGameString(&b, to)) {
            g_anim_alias(unit, &a, &b);
            FreeGameString(&b);
        }
        FreeGameString(&a);
    }
}

bool ReadAnimationAlias(void* unit, const char* key, char* out, SIZE_T capacity) {
    void* animator = UnitAnimator(unit);
    GameString k;
    if (!g_anim_alias_find || !animator || !MakeShortGameString(&k, key)) {
        return false;
    }
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (SIZE_T i = 0; key[i]; ++i) {
        h = (h ^ static_cast<unsigned char>(key[i])) * 0x100000001b3ull;
    }
    std::uint64_t high = 0;
    const std::uint64_t low = _umul128(0xde5fb9d2630458e9ull, h, &high);
    void* table = static_cast<char*>(animator) + kAnimatorAliasTableOffset;
    const std::uint64_t slot = g_anim_alias_find(table, &k, high + low);
    if (slot == ~0ull || slot > 100000) {
        return false;
    }
    const char* slots = *reinterpret_cast<const char* const*>(static_cast<char*>(table) + 8);
    if (!slots) {
        return false;
    }
    return StdStringReadValue(slots + slot * 0x40 + 0x20, out, capacity) && out[0];
}

constexpr int kAnimatorStateOffset = 0x100;

void RefreshAnimation(void* unit) {
    void* animator = UnitAnimator(unit);
    int* state = animator ? reinterpret_cast<int*>(static_cast<char*>(animator) +
                                                   kAnimatorStateOffset)
                          : nullptr;
    if (state && IsWritableAddress(state, sizeof(int))) {
        *state = -1;
    }
}

bool TryPlayAnimation(void* unit, const char* name) {
    void* animator = UnitAnimator(unit);
    GameString n, fallback;
    if (!g_anim_play || !animator || !MakeShortGameString(&n, name) ||
        !MakeShortGameString(&fallback, "_DEFAULT")) {
        return false;
    }
    alignas(16) unsigned char callback[0x48] = {};
    return g_anim_play(animator, &n, &fallback, callback, 0, 0) != 0;
}

void PlayAnimation(void* unit, const char* name) {
    if (!TryPlayAnimation(unit, name)) {
        RefreshAnimation(unit);
        char text[96];
        wsprintfA(text, "clip %s refused (busy or missing): state refreshed instead", name);
        BrainLog(text);
    }
}

void SetTakesTurns(void* unit, bool takes) {
    char* flag = static_cast<char*>(unit) + kCharacterTakesTurnsOffset;
    if (IsWritableAddress(flag, 1)) {
        *flag = takes ? 1 : 0;
    }
}

void CleanseUnit(void* unit) {
    if (g_cleanse && unit && !UnitIsDead(unit)) {
        g_cleanse(nullptr, unit, unit, 0, nullptr);
    }
}

int BrainRandom(int n) {
    if (n <= 1) {
        return 0;
    }
    if (!g_brain_rng) {
        g_brain_rng = GetTickCount64() | 1;
    }
    g_brain_rng ^= g_brain_rng << 13;
    g_brain_rng ^= g_brain_rng >> 7;
    g_brain_rng ^= g_brain_rng << 17;
    return static_cast<int>(g_brain_rng % static_cast<std::uint64_t>(n));
}

void UnitLogName(void* unit, char* out, SIZE_T capacity) {
    out[0] = 0;
    StdStringReadValue(static_cast<const char*>(unit) + 0x248, out, capacity);
    if (!out[0]) {
        CopyRuleText(out, capacity, "?");
    }
}

constexpr int kCharacterGonOffset = 0x240;

int GonListHasText(const void* list, const char* text) {
    if (!list) {
        return -1;
    }
    char value[64] = {};
    GameString read;
    const int type = GonNodeType(list);
    if (type != 3 && type != 4) {
        if (!ReadGonValueString(list, &read)) {
            return -1;
        }
        StdStringReadValue(&read, value, sizeof(value));
        if (g_game_string_destroy) {
            g_game_string_destroy(&read);
        }
        return TextEquals(value, text) ? 1 : 0;
    }
    if (!g_gon_begin || !g_gon_end) {
        return -1;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || end < begin || end - begin > kGonValueStride * 64) {
        return -1;
    }
    for (std::uintptr_t entry = begin; entry < end; entry += kGonValueStride) {
        if (!ReadGonValueString(reinterpret_cast<const void*>(entry), &read)) {
            continue;
        }
        value[0] = 0;
        StdStringReadValue(&read, value, sizeof(value));
        if (g_game_string_destroy) {
            g_game_string_destroy(&read);
        }
        if (TextEquals(value, text)) {
            return 1;
        }
    }
    return 0;
}

int UnitDataHasTag(void* unit, const char* tag) {
    const char* field = static_cast<const char*>(unit) + kCharacterGonOffset;
    if (!unit || !IsReadableAddress(field, sizeof(void*))) {
        return -1;
    }
    const void* gon = *reinterpret_cast<const void* const*>(field);
    const char* const* table = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    for (int depth = 0; depth < 4 && GonNodeType(gon) == 3; ++depth) {
        const void* properties = GonFieldNode(gon, "properties");
        if (GonNodeType(properties) == 3) {
            const void* tags = GonFieldNode(properties, "tag");
            if (GonNodeType(tags) != 0) {
                return GonListHasText(tags, tag);
            }
        }
        char parent[kIdBufSize] = {};
        if (!ReadGonFieldString(gon, "variant_of", parent, sizeof(parent)) || !parent[0] ||
            !IsReadableAddress(table, sizeof(void*)) || !*table) {
            return -1;
        }
        gon = GonFieldNode(*table + 0x38, parent);
    }
    return -1;
}

const void* UnitDataField(void* unit, const char* name) {
    const char* field = static_cast<const char*>(unit) + kCharacterGonOffset;
    if (!unit || !IsReadableAddress(field, sizeof(void*))) {
        return nullptr;
    }
    const void* gon = *reinterpret_cast<const void* const*>(field);
    const char* const* table = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    for (int depth = 0; depth < 4 && GonNodeType(gon) == 3; ++depth) {
        const void* node = GonFieldNode(gon, name);
        if (GonNodeType(node) != 0) {
            return node;
        }
        char parent[kIdBufSize] = {};
        if (!ReadGonFieldString(gon, "variant_of", parent, sizeof(parent)) || !parent[0] ||
            !IsReadableAddress(table, sizeof(void*)) || !*table) {
            return nullptr;
        }
        gon = GonFieldNode(*table + 0x38, parent);
    }
    return nullptr;
}

int ReadGonTextList(const void* list, char (*out)[40], int capacity) {
    if (!list || !g_gon_begin || !g_gon_end) {
        return 0;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || end < begin || end - begin > kGonValueStride * 64) {
        return 0;
    }
    int n = 0;
    for (std::uintptr_t entry = begin; entry < end && n < capacity; entry += kGonValueStride) {
        GameString read;
        if (!ReadGonValueString(reinterpret_cast<const void*>(entry), &read)) {
            continue;
        }
        out[n][0] = 0;
        StdStringReadValue(&read, out[n], 40);
        if (g_game_string_destroy) {
            g_game_string_destroy(&read);
        }
        n += out[n][0] ? 1 : 0;
    }
    return n;
}

volatile LONG g_brain_tag_logs = 0;

bool UnitHasBrainTag(void* unit, const char* tag, bool* exact) {
    const int data = UnitDataHasTag(unit, tag);
    if (exact) {
        *exact = data >= 0;
    }
    if (InterlockedIncrement(&g_brain_tag_logs) <= 40) {
        char name[64];
        UnitLogName(unit, name, sizeof(name));
        char text[192];
        wsprintfA(text, "tag %s on %s: %s", tag, name,
                  data > 0 ? "yes (unit data)" : data == 0 ? "no (unit data)" : "no tag list, scan used");
        BrainLog(text);
    }
    return data >= 0 ? data > 0 : CharacterHasStrictTag(unit, tag);
}

BrainState* FindBrainState(void* unit) {
    for (BrainState& s : g_brains) {
        if (s.brain && s.brain == unit) {
            return &s;
        }
    }
    return nullptr;
}

BrainState* FindShellState(void* unit, int* index) {
    for (BrainState& s : g_brains) {
        for (int k = 0; s.brain && k < s.shell_count; ++k) {
            if (s.shells[k].unit == unit) {
                if (index) {
                    *index = k;
                }
                return &s;
            }
        }
    }
    return nullptr;
}

const char* BrainGoneReason(const BrainState& s, void* battle) {
    if (!CharacterGenerationIs(s.brain, s.generation)) {
        return "freed";
    }
    if (UnitIsDead(s.brain)) {
        return "dead";
    }
    if (s.battle != battle && ReadBattleKey(s.brain) != s.battle) {
        return "its fight is over";
    }
    return nullptr;
}

bool ShellLive(const BrainShell& shell) {
    return shell.unit && CharacterGenerationIs(shell.unit, shell.generation) &&
           !UnitIsDead(shell.unit);
}

int LivingShellCount(BrainState& s) {
    int n = 0;
    for (int k = 0; k < s.shell_count; ++k) {
        n += ShellLive(s.shells[k]) ? 1 : 0;
    }
    return n;
}

void ApplyBrainLook(BrainState& s) {
    const BrainRule& rule = g_brain_rules[s.rule];
    char label[16];
    const char* parts[8][3] = {{"idle", "Idle", "Off"},       {"toidle", "Start", "Off"},
                               {"weak", "Weak", "Off"},       {"hit", "Hit", "HitOff"},
                               {"hithard", "Hit", "HitOff"},  {"knockback", "Hit", "HitOff"},
                               {"walk", "Roll", "RollOff"},   {"StartTurn", "Start", "Off"}};
    for (auto& part : parts) {
        wsprintfA(label, "%s%s", rule.look, s.on ? part[1] : part[2]);
        AliasAnimation(s.brain, part[0], label);
    }
    static const char* const kClasses[] = {"Butcher", "Colorless", "Druid", "Fighter", "Healer",
                                           "Hunter", "Jester", "Mage", "MonkRanged", "Monk",
                                           "Necromancer", "Psychic", "Tank", "Thief", "Tinkerer"};
    wsprintfA(label, "%s%s", rule.look, s.on ? "Start" : "Off");
    for (const char* cls : kClasses) {
        char from[32];
        wsprintfA(from, "%sStartTurn", cls);
        AliasAnimation(s.brain, from, label);
    }
}

void PlayBrainClip(BrainState& s, const char* clip) {
    char label[16];
    wsprintfA(label, "%s%s", g_brain_rules[s.rule].look, clip);
    PlayAnimation(s.brain, label);
}

void PlayBrainIcon(BrainState& s, int index) {
    char clip[16];
    wsprintfA(clip, "Icon%d", index);
    PlayBrainClip(s, clip);
}

bool ArmActiveShell(BrainState& s, bool later) {
    if (s.module_count <= 0 || !s.active) {
        return false;
    }
    const int index = BrainRandom(s.module_count);
    const void* ability = AbilityDefinitionGon(s.modules[index]);
    void* node = ability ? GonFieldNode(ability, "force_basic_attack_id") : nullptr;
    char icon[40] = {};
    s.weapon_icon[0] = 0;
    s.weapon_tick = GetTickCount64();
    if (ability && ReadGonFieldString(ability, "brain_icon", icon, sizeof(icon)) && icon[0]) {
        wsprintfA(s.weapon_icon, "%s/%s.png", g_brain_rules[s.rule].icon_dir, icon);
    }
    char text[256];
    if (GonNodeType(node) != 0) {
        DispatchEffectNode(s.active, "TransformBasicAttack", node);
        char now[48] = "?";
        const char* slot = static_cast<const char*>(s.active) + 0xD8;
        const void* attack = IsReadableAddress(slot, sizeof(void*)) ? *reinterpret_cast<const void* const*>(slot) : nullptr;
        const char* gon = attack && IsReadableAddress(static_cast<const char*>(attack) + 0x28, sizeof(void*))
                              ? *reinterpret_cast<const char* const*>(static_cast<const char*>(attack) + 0x28)
                              : nullptr;
        if (gon && IsReadableAddress(gon + 0x88, sizeof(GameString))) {
            StdStringReadValue(gon + 0x88, now, sizeof(now));
        }
        char preset[48] = {};
        const char* moved = "";
        const char* const* table = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
        const char* brain_field = static_cast<const char*>(s.active) + kCharacterBrainOffset;
        void* brain = IsReadableAddress(brain_field, sizeof(void*)) ? *reinterpret_cast<void* const*>(brain_field) : nullptr;
        if (g_load_move_weights && brain && IsWritableAddress(static_cast<char*>(brain) + kBrainWeightsOffset, 0x40) &&
            ReadGonFieldString(ability, "brain_move_weights", preset, sizeof(preset)) && preset[0] &&
            IsReadableAddress(table, sizeof(void*)) && *table &&
            GonNodeType(GonFieldNode(*table + kMovePresetTableOffset, preset)) != 0) {
            GameString name;
            if (InitGameString(&name, preset)) {
                g_load_move_weights(brain, &name, static_cast<char*>(brain) + kBrainWeightsOffset);
                FreeGameString(&name);
                moved = preset;
            }
        } else if (preset[0]) {
            moved = "(unknown move preset: kept)";
        }
        wsprintfA(text, "shell armed with %s (icon %d), basic attack now %s, moves %s", s.modules[index], index,
                  now, moved[0] ? moved : "as before");
    } else {
        wsprintfA(text, "weapon %s has no force_basic_attack_id: shell keeps its attack", s.modules[index]);
    }
    BrainLog(text);
    if (later) {
        s.flash_icon = index;
    } else {
        PlayBrainIcon(s, index);
    }
    return true;
}

void CancelRoundTurns(void* unit) {
    if (!g_turn_manager_getter) {
        return;
    }
    void* manager = g_turn_manager_getter(unit);
    if (!manager || !IsReadableAddress(static_cast<char*>(manager) + 0x118, 0x18)) {
        return;
    }
    TurnNode* sentinel = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    TurnNode* current = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x128);
    int guard = 0;
    for (TurnNode* node = sentinel ? sentinel->next : nullptr; node && node != sentinel;
         node = node->next) {
        if (++guard > 256 || !IsWritableAddress(node, sizeof(TurnNode))) {
            return;
        }
        if (node != current && node->character == unit) {
            node->kind = 7;
        }
    }
}

void PutShellToSleep(BrainState& s, BrainShell& shell) {
    SetTakesTurns(shell.unit, false);
    CancelRoundTurns(shell.unit);
    if (!shell.asleep) {
        shell.asleep = true;
        for (const char* key : kSleepKeys) {
            AliasAnimation(shell.unit, key, g_brain_rules[s.rule].sleep);
        }
        PlayAnimation(shell.unit, g_brain_rules[s.rule].sleep_start);
        CleanseUnit(shell.unit);
    }
}

void WakeShell(BrainState& s, int index) {
    s.active = s.shells[index].unit;
    for (int k = 0; k < s.shell_count; ++k) {
        BrainShell& shell = s.shells[k];
        if (!ShellLive(shell)) {
            continue;
        }
        if (k == index) {
            SetTakesTurns(shell.unit, true);
            int* current = reinterpret_cast<int*>(static_cast<char*>(shell.unit) +
                                                  kCharacterCurrentHealthOffset);
            const int* maximum = reinterpret_cast<const int*>(static_cast<char*>(shell.unit) +
                                                              kCharacterMaxHealthOffset);
            if (IsWritableAddress(current, sizeof(int)) && IsReadableAddress(maximum, sizeof(int)) &&
                *maximum > 0 && *current < *maximum) {
                *current = *maximum;
            }
            int* shield = ShieldField(shell.unit);
            if (shield && IsWritableAddress(shield, sizeof(int)) && *shield < shell.full_shield) {
                *shield = shell.full_shield;
            }
            if (shell.asleep) {
                shell.asleep = false;
                for (int i = 0; i < 3; ++i) {
                    AliasAnimation(shell.unit, kSleepKeys[i], shell.awake[i]);
                }
                PlayAnimation(shell.unit, g_brain_rules[s.rule].wake);
            }
        } else {
            PutShellToSleep(s, shell);
        }
    }
    char name[64];
    UnitLogName(s.active, name, sizeof(name));
    char text[160];
    wsprintfA(text, "active shell: %s (%d living)", name, LivingShellCount(s));
    BrainLog(text);
}

bool WakeRandomShell(BrainState& s, void* exclude = nullptr) {
    int living[kMaxBrainShells];
    int n = 0;
    for (int k = 0; k < s.shell_count; ++k) {
        if (ShellLive(s.shells[k]) && s.shells[k].unit != exclude) {
            living[n++] = k;
        }
    }
    if (n == 0) {
        s.active = nullptr;
        return false;
    }
    WakeShell(s, living[BrainRandom(n)]);
    return true;
}

void AddShell(BrainState& s, void* unit) {
    for (int k = 0; k < s.shell_count; ++k) {
        if (s.shells[k].unit == unit) {
            return;
        }
    }
    if (s.shell_count >= kMaxBrainShells) {
        return;
    }
    BrainShell& shell = s.shells[s.shell_count++];
    MemoryZeroBytes(&shell, sizeof(shell));
    shell.unit = unit;
    ReadCharacterGeneration(unit, &shell.generation);
    if (const int* shield = ShieldField(unit)) {
        shell.full_shield = *shield > 0 ? *shield : 0;
    }
    for (int i = 0; i < 3; ++i) {
        if (!ReadAnimationAlias(unit, kSleepKeys[i], shell.awake[i], sizeof(shell.awake[i]))) {
            CopyRuleText(shell.awake[i], sizeof(shell.awake[i]), kSleepKeys[i]);
        }
    }
    if (s.active && s.active != unit) {
        PutShellToSleep(s, shell);
    }
}

BrainState* AddBrain(void* unit, int rule, void* battle) {
    for (BrainState& s : g_brains) {
        if (!s.brain) {
            MemoryZeroBytes(&s, sizeof(s));
            s.brain = unit;
            s.rule = rule;
            s.battle = battle;
            ReadCharacterGeneration(unit, &s.generation);
            s.on = false;
            s.flash_icon = -1;
            s.module_count = ReadGonTextList(UnitDataField(unit, "brain_modules"), s.modules, 32);
            ApplyBrainLook(s);
            if (s.module_count == 0) {
                PlayBrainClip(s, "TurnOff");
            }
            char text[96];
            wsprintfA(text, "brain found: starts switched off, %d weapon(s)", s.module_count);
            BrainLog(text);
            return &s;
        }
    }
    return nullptr;
}

void ScanTurnList(void* any_unit, void* battle) {
    if (!g_turn_manager_getter) {
        return;
    }
    void* manager = g_turn_manager_getter(any_unit);
    if (!manager || !IsReadableAddress(static_cast<char*>(manager) + 0x118, 0x18)) {
        return;
    }
    TurnNode* sentinel = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    void* units[64];
    int count = 0;
    int guard = 0;
    for (TurnNode* node = sentinel ? sentinel->next : nullptr; node && node != sentinel;
         node = node->next) {
        if (++guard > 256 || !IsReadableAddress(node, sizeof(TurnNode))) {
            break;
        }
        void* unit = node->character;
        bool seen = false;
        for (int i = 0; i < count; ++i) {
            seen = seen || units[i] == unit;
        }
        if (unit && !seen && count < 64 && !UnitIsDead(unit)) {
            units[count++] = unit;
        }
    }
    for (int r = 0; r < g_brain_rule_count; ++r) {
        for (int i = 0; i < count; ++i) {
            bool exact = false;
            if (FindBrainState(units[i]) || FindShellState(units[i], nullptr) ||
                !UnitHasBrainTag(units[i], g_brain_rules[r].brain_tag, &exact)) {
                continue;
            }
            if (!exact && UnitHasBrainTag(units[i], g_brain_rules[r].shell_tag, nullptr)) {
                continue;
            }
            AddBrain(units[i], r, battle);
        }
    }
    for (BrainState& s : g_brains) {
        if (!s.brain) {
            continue;
        }
        for (int i = 0; i < count; ++i) {
            if (!FindShellState(units[i], nullptr) && !FindBrainState(units[i]) &&
                UnitHasBrainTag(units[i], g_brain_rules[s.rule].shell_tag, nullptr)) {
                AddShell(s, units[i]);
            }
        }
        if (!s.active && !s.on && LivingShellCount(s) > 0) {
            int index = -1;
            for (int k = 0; k < s.shell_count; ++k) {
                if (s.shells[k].unit == any_unit && ShellLive(s.shells[k])) {
                    index = k;
                }
            }
            if (index >= 0) {
                WakeShell(s, index);
            } else {
                WakeRandomShell(s);
            }
            ArmActiveShell(s, false);
        }
    }
}

void CleanseSleepers(BrainState& s) {
    for (int k = 0; k < s.shell_count; ++k) {
        if (ShellLive(s.shells[k]) && s.shells[k].asleep) {
            CleanseUnit(s.shells[k].unit);
        }
    }
    if (!s.on) {
        CleanseUnit(s.brain);
    }
}

void CheckBrainRound(BrainState& s) {
    if (!g_turn_manager_getter) {
        return;
    }
    void* manager = g_turn_manager_getter(s.brain);
    if (!manager || !IsReadableAddress(static_cast<char*>(manager) + 0x118, 0x18)) {
        return;
    }
    TurnNode* sentinel = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    if (!sentinel || !IsReadableAddress(sentinel, sizeof(TurnNode)) || sentinel->next == s.round_first) {
        return;
    }
    s.round_first = sentinel->next;
    int turns = 0;
    int guard = 0;
    for (TurnNode* node = sentinel->next; node && node != sentinel; node = node->next) {
        if (++guard > 256 || !IsReadableAddress(node, sizeof(TurnNode))) {
            break;
        }
        turns += node->character == s.brain && node->kind != 7 ? 1 : 0;
    }
    const char* flag = static_cast<const char*>(s.brain) + kCharacterTakesTurnsOffset;
    const bool takes = IsReadableAddress(flag, 1) && *flag != 0;
    if (!takes) {
        SetTakesTurns(s.brain, true);
    }
    int asleep = 0;
    for (int k = 0; k < s.shell_count; ++k) {
        asleep += ShellLive(s.shells[k]) && s.shells[k].asleep ? 1 : 0;
    }
    char text[192];
    wsprintfA(text, "new round: brain %s, %d turn(s) for it%s, %d shell(s) living, %d asleep",
              s.on ? "on" : "off", turns, takes ? "" : " (had lost its turns: given back)",
              LivingShellCount(s), asleep);
    BrainLog(text);
}

bool BrainShellsBeforeBeginTurn(void* character) {
    if (g_brain_rule_count == 0 || !character || UnitIsDead(character)) {
        return false;
    }
    void* battle = ReadBattleKey(character);
    bool here = false;
    bool elsewhere = false;
    for (BrainState& s : g_brains) {
        const char* gone = s.brain ? BrainGoneReason(s, battle) : nullptr;
        if (gone) {
            s.brain = nullptr;
            char text[96];
            wsprintfA(text, "brain gone (%s): forgotten", gone);
            BrainLog(text);
        }
        if (s.brain) {
            here = here || s.battle == battle;
            elsewhere = elsewhere || s.battle != battle;
        }
    }
    if (elsewhere && !here) {
        LogOnce(&g_logged_brain_other_board, kBrainOwner,
                "turn on another board (AI copies?) left alone");
        return false;
    }
    const bool known = FindBrainState(character) != nullptr;
    ScanTurnList(character, battle);
    for (BrainState& s : g_brains) {
        if (s.brain && s.battle == battle) {
            CheckBrainRound(s);
            CleanseSleepers(s);
        }
    }
    bool skip = false;
    if (BrainState* own = FindBrainState(character)) {
        const int living = LivingShellCount(*own);
        if (own->handoff) {
            own->handoff = false;
            own->passing = true;
            skip = true;
            if (!own->on && living > 1) {
                WakeRandomShell(*own, own->active);
                if (!ArmActiveShell(*own, true)) {
                    own->flicker = true;
                }
            }
            BrainLog("brain extra turn (handed over): flickered on, changed into another shell, passed");
        } else if (own->on) {
            BrainLog(living > 0 ? "brain turn: on, acts (turns off when the turn ends)"
                                : "brain turn: on for good (no shells left), acts");
        } else if (living == 0) {
            own->on = true;
            ApplyBrainLook(*own);
            PlayBrainClip(*own, "TurnOn");
            BrainLog("brain turn: no shells left, switched on for good, acts");
        } else {
            own->passing = true;
            skip = true;
            if (known) {
                BrainLog("brain turn: off, passed");
            }
        }
    }
    BrainState* shell_state = FindShellState(character, nullptr);
    if (shell_state && shell_state->active == character && !shell_state->on &&
        !shell_state->handoff && g_extra_turn && g_turn_manager_getter &&
        LivingShellCount(*shell_state) > 1) {
        const int chance = g_brain_rules[shell_state->rule].handoff;
        if (chance > 0 && BrainRandom(100) < chance) {
            void* manager = g_turn_manager_getter(shell_state->brain);
            if (manager && IsReadableAddress(static_cast<char*>(manager) + 0x118, 0x18) &&
                g_extra_turn(manager, shell_state->brain, 0) >= 0) {
                shell_state->handoff = true;
                BrainLog("active shell handed its turn to the brain (extra turn next)");
                return true;
            }
        }
    }
    return skip || (shell_state && shell_state->active != character);
}

void BrainShellsBeforeEndTurn(void* character) {
    if (g_brain_rule_count == 0 || !character) {
        return;
    }
    BrainState* own = FindBrainState(character);
    if (!own) {
        return;
    }
    if (own->passing) {
        own->passing = false;
        return;
    }
    if (!own->on || LivingShellCount(*own) == 0) {
        return;
    }
    own->on = false;
    ApplyBrainLook(*own);
    CleanseUnit(own->brain);
    if (!WakeRandomShell(*own, own->downed)) {
        WakeRandomShell(*own);
    }
    own->downed = nullptr;
    if (!ArmActiveShell(*own, false)) {
        PlayBrainClip(*own, "TurnOff");
    }
    BrainLog("brain turn over: switched off, next shell woken (acts next round)");
}

void BrainShellsAfterBeginTurn(void* character, bool skip) {
    if (g_brain_rule_count == 0) {
        return;
    }
    if (BrainState* own = FindBrainState(character)) {
        if (own->flash_icon >= 0) {
            PlayBrainIcon(*own, own->flash_icon);
            own->flash_icon = -1;
        } else if (own->flicker) {
            own->flicker = false;
            PlayBrainClip(*own, "Command");
        }
    }
    if (!skip || !g_turn_manager_getter) {
        return;
    }
    void* manager = g_turn_manager_getter(character);
    if (!manager || !IsWritableAddress(static_cast<char*>(manager) + kTurnManagerActingUnitOffset,
                                       sizeof(void*))) {
        return;
    }
    void** acting = reinterpret_cast<void**>(static_cast<char*>(manager) + kTurnManagerActingUnitOffset);
    if (*acting != character) {
        return;
    }
    Hook_CharacterEndTurn(character);
    *acting = nullptr;
    BrainLog(FindBrainState(character) ? "brain: turn passed" : "shell: turn passed");
}

bool BrainShellsRefuseDeath(void* character) {
    if (g_brain_rule_count == 0 || !character || UnitIsDead(character)) {
        return false;
    }
    int index = -1;
    BrainState* s = FindShellState(character, &index);
    if (!s || index < 0 || !CharacterGenerationIs(s->brain, s->generation) || UnitIsDead(s->brain)) {
        return false;
    }
    int* current = reinterpret_cast<int*>(static_cast<char*>(character) +
                                          kCharacterCurrentHealthOffset);
    const int* maximum = reinterpret_cast<const int*>(static_cast<char*>(character) +
                                                      kCharacterMaxHealthOffset);
    int* shield = ShieldField(character);
    if (!IsWritableAddress(current, sizeof(int)) || !IsReadableAddress(maximum, sizeof(int))) {
        return false;
    }
    BrainShell& shell = s->shells[index];
    if ((shell.full_shield > 0 || *maximum <= 0) && shield && IsWritableAddress(shield, sizeof(int))) {
        *shield = 1;
    } else {
        *current = 1;
    }
    PutShellToSleep(*s, shell);
    if (s->active == character) {
        s->active = nullptr;
        s->downed = character;
        s->on = true;
        ApplyBrainLook(*s);
        PlayBrainClip(*s, "TurnOn");
        BrainLog("active shell downed (not dead): asleep at 1, brain switched on");
    } else {
        BrainLog("sleeping shell would have died: kept at 1");
    }
    return true;
}

void BrainShellsOnDie(void* character) {
    if (g_brain_rule_count == 0 || !character || UnitIsDead(character)) {
        return;
    }
    for (BrainState& s : g_brains) {
        if (!s.brain) {
            continue;
        }
        if (s.brain == character) {
            for (int k = 0; k < s.shell_count; ++k) {
                if (ShellLive(s.shells[k])) {
                    PutShellToSleep(s, s.shells[k]);
                }
            }
            s.active = nullptr;
            s.brain = nullptr;
            BrainLog("brain died: every shell deactivated");
            continue;
        }
        int index = -1;
        for (int k = 0; k < s.shell_count; ++k) {
            if (s.shells[k].unit == character) {
                index = k;
            }
        }
        if (index < 0) {
            continue;
        }
        const bool was_active = s.active == character;
        s.shells[index] = s.shells[s.shell_count - 1];
        --s.shell_count;
        if (was_active) {
            s.active = nullptr;
            if (CharacterGenerationIs(s.brain, s.generation)) {
                s.on = true;
                ApplyBrainLook(s);
                PlayBrainClip(s, "TurnOn");
                BrainLog("active shell died: brain switched on");
            }
        }
    }
}

alignas(8) unsigned char g_brain_damage_copy[kDamageInstanceBytes];

const void* BrainShellsFilterDamage(void* character, const void* damage_instance) {
    if (g_brain_rule_count == 0 || !character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const BrainState* state = FindBrainState(character);
    if (!state) {
        for (const BrainState& s : g_brains) {
            if (s.brain && !s.on && UnitDataHasTag(character, g_brain_rules[s.rule].brain_tag) > 0) {
                state = &s;
                break;
            }
        }
    }
    bool blocked = state && !state->on;
    if (!state) {
        int index = -1;
        if (const BrainState* shells = FindShellState(character, &index)) {
            blocked = shells->shells[index].asleep;
        }
    }
    if (!blocked) {
        return damage_instance;
    }
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    if (amount <= 0) {
        return damage_instance;
    }
    MemoryCopyBytes(g_brain_damage_copy, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(g_brain_damage_copy + kDamageInstanceAmountOffset) = 0;
    LogOnce(&g_logged_brain_block, kBrainOwner, "off brain / sleeping shell: hit blocked");
    return g_brain_damage_copy;
}
