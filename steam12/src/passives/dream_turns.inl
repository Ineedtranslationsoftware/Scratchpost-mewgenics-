constexpr int kMaxDreamRules = 2;
constexpr int kMaxDreamUnits = 16;
constexpr int kDreamSpellSlots = 4;
constexpr int kDreamFadeMs = 500;

struct DreamRule {
    char owner[kIdBufSize];
    char cls[64];
    char status[kIdBufSize];
    char screen[kIdBufSize];
    char shader[16];
    int dream_damage;
    int awake_damage;
    int wake;
};
DreamRule g_dream_rules[kMaxDreamRules] = {};
int g_dream_rule_count = 0;

struct DreamUnit {
    void* unit;
    void* battle;
    int rule;
    bool asleep;
    bool dreaming;
    bool dreamed_this_turn;
    bool entered;
    bool friends_cast;
    bool held;
};
DreamUnit g_dream_units[kMaxDreamUnits] = {};
void BuildDreamFriendsRules();
void DreamFriendsOnStart(void* character, DreamUnit* dreamer);
void DreamFriendsDismiss(void* reference);
bool DreamFriendsWaiting(void* reference);
bool DreamFriendUnit(void* unit);
bool DreamFriendRestricted(void* unit);
void DreamFriendsAnyTurnBegin(void* character);
constexpr int kMaxDreamAlwaysRules = 2;
char g_dream_always[kMaxDreamAlwaysRules][kIdBufSize] = {};
int g_dream_always_count = 0;
volatile LONG g_logged_dream_enter = 0;
volatile LONG g_logged_dream_exit = 0;

constexpr int kMaxSleepLockRules = 2;
constexpr int kMaxSleepLockUnits = 16;
struct SleepLockUnit {
    void* unit;
    void* battle;
    int stacks;
};
struct SleepLockRule {
    char status[kIdBufSize];
    char marker[kIdBufSize];
    bool wake_on_hit;
    int damage_per;
};
SleepLockRule g_sleep_lock[kMaxSleepLockRules] = {};
int g_sleep_lock_count = 0;
SleepLockUnit g_sleep_lock_units[kMaxSleepLockUnits] = {};
volatile LONG g_logged_sleep_lock = 0;
volatile LONG g_logged_sleep_lock_wake = 0;
volatile LONG g_logged_sleep_lock_drop = 0;
volatile LONG g_logged_sleep_lock_tick = 0;
void SleepLockQueueDrop(void* unit);
constexpr int kMaxRestedRules = 2;
constexpr int kMaxRestedUnits = 16;
struct RestedRule {
    char status[kIdBufSize];
    char marker[kIdBufSize];
};
struct RestedUnit {
    void* unit;
    void* battle;
};
RestedRule g_rested_rules[kMaxRestedRules] = {};
int g_rested_count = 0;
RestedUnit g_rested_units[kMaxRestedUnits] = {};
volatile LONG g_logged_rested = 0;
void* volatile g_dream_screen_unit = nullptr;
volatile ULONGLONG g_dream_screen_start = 0;
volatile ULONGLONG g_dream_screen_end = 0;
std::uint64_t g_dream_random = 0;
volatile LONG g_logged_dream_sleep = 0;
volatile LONG g_logged_dream_turn = 0;
volatile LONG g_logged_dream_wake = 0;
volatile LONG g_logged_dream_swap = 0;
volatile LONG g_logged_dream_block = 0;
volatile LONG g_logged_dream_keep_sleep = 0;

constexpr std::uint32_t kSleepOnHitRva = 0xA1970;
constexpr unsigned char kExpectedSleepOnHitPrologue[] = {
    0x40, 0x53, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00,
    0x00, 0x83, 0xBA, 0x90, 0x00, 0x00, 0x00, 0x00,
};
using SleepOnHitFn = void(__fastcall*)(void* status, const void* damage_instance);
SleepOnHitFn g_original_sleep_on_hit = nullptr;
constexpr std::size_t kSleepStacksLostSlot = 0x558;

volatile LONG g_logged_sleeper_wake = 0;
bool ConsumeStatusHitWakes(void* victim, const void* damage_instance);

void BuildDreamRules() {
    g_dream_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_dream_rule_count < kMaxDreamRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "dream_turns")) {
            continue;
        }
        DreamRule& out = g_dream_rules[g_dream_rule_count];
        out = {};
        CopyRuleText(out.owner, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "class", out.cls, sizeof(out.cls));
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        GetRuleArg(rule.args, "screen", out.screen, sizeof(out.screen));
        GetRuleArg(rule.args, "shader", out.shader, sizeof(out.shader));
        out.dream_damage = RuleArgInt(rule.args, "dream_damage", 150);
        out.awake_damage = RuleArgInt(rule.args, "awake_damage", 100);
        out.wake = RuleArgInt(rule.args, "wake", 50);
        ++g_dream_rule_count;
    }
    g_dream_always_count = 0;
    g_sleep_lock_count = 0;
    g_rested_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "dream_always") && g_dream_always_count < kMaxDreamAlwaysRules) {
            CopyRuleText(g_dream_always[g_dream_always_count++], kIdBufSize, rule.passive);
        } else if (TextEquals(rule.type, "sleep_lock") && g_sleep_lock_count < kMaxSleepLockRules) {
            SleepLockRule& out = g_sleep_lock[g_sleep_lock_count++];
            out = {};
            CopyRuleText(out.status, kIdBufSize, rule.passive);
            GetRuleArg(rule.args, "marker", out.marker, sizeof(out.marker));
            char flag[16] = {};
            out.wake_on_hit = GetRuleArg(rule.args, "wake_on_hit", flag, sizeof(flag)) &&
                              TextEquals(flag, "true");
            out.damage_per = RuleArgInt(rule.args, "damage_per", 0);
        } else if (TextEquals(rule.type, "rested_turn") && g_rested_count < kMaxRestedRules) {
            RestedRule& out = g_rested_rules[g_rested_count++];
            out = {};
            CopyRuleText(out.status, kIdBufSize, rule.passive);
            GetRuleArg(rule.args, "marker", out.marker, sizeof(out.marker));
        }
    }
    for (DreamUnit& unit : g_dream_units) {
        unit = {};
    }
    for (SleepLockUnit& unit : g_sleep_lock_units) {
        unit = {};
    }
    for (RestedUnit& unit : g_rested_units) {
        unit = {};
    }
    g_dream_screen_unit = nullptr;
    BuildDreamFriendsRules();
}

int FindDreamRule(void* character) {
    if (g_dream_rule_count == 0 || !character ||
        !IsReadableAddress(static_cast<const char*>(character) + kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return -1;
    }
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
    const bool class_readable = cat && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20);
    for (int i = 0; i < g_dream_rule_count; ++i) {
        const DreamRule& rule = g_dream_rules[i];
        if (rule.cls[0] &&
            (!class_readable || !StdStringEquals(cat + kCatDataClassStringOffset, rule.cls))) {
            continue;
        }
        if (!TextEquals(rule.owner, "*") && !OwnerHasId(character, rule.owner)) {
            continue;
        }
        return i;
    }
    return -1;
}

DreamUnit* FindDreamUnit(void* character, bool create) {
    if (!character || g_dream_rule_count == 0) {
        return nullptr;
    }
    void* battle = ReadBattleKey(character);
    for (DreamUnit& entry : g_dream_units) {
        if (entry.unit == character) {
            if (!MeterOwnerEnabled(character, g_dream_rules[entry.rule].owner)) return nullptr;
            if (entry.battle != battle) {
                const int rule = entry.rule;
                entry = {};
                entry.unit = character;
                entry.battle = battle;
                entry.rule = rule;
            }
            return &entry;
        }
    }
    if (!create) {
        return nullptr;
    }
    const int rule = FindDreamRule(character);
    if (rule < 0) {
        return nullptr;
    }
    for (DreamUnit& entry : g_dream_units) {
        if (!entry.unit) {
            entry = {};
            entry.unit = character;
            entry.battle = battle;
            entry.rule = rule;
            return &entry;
        }
    }
    return nullptr;
}

int SleepStacksNow(void* unit) {
    int live = 0;
    return ReadLiveStatusStacksByName(unit, "Sleep", &live) ? live : ReadStatusStacks(unit, "Sleep");
}

bool UnitAsleepForDream(void* unit) {
    if (!unit) {
        return false;
    }
    const DreamUnit* dreamer = FindDreamUnit(unit, false);
    return (dreamer && dreamer->asleep) || SleepStacksNow(unit) > 0;
}

bool DreamSpellsAlways(void* unit) {
    for (int i = 0; i < g_dream_always_count; ++i) {
        if (DukePassiveLevel(unit, g_dream_always[i]) > 0) {
            return true;
        }
    }
    return false;
}

bool DreamRoll(int percent) {
    if (percent >= 100) {
        return true;
    }
    if (percent <= 0) {
        return false;
    }
    if (!g_dream_random) {
        g_dream_random = GetTickCount64() | 1;
    }
    g_dream_random = g_dream_random * 6364136223846793005ull + 1442695040888963407ull;
    return static_cast<int>((g_dream_random >> 33) % 100) < percent;
}

bool SetCatSpellSlotId(void* unit, int index, const char* new_id) {
    if (!g_string_assign || index < 0 || index >= kDreamSpellSlots ||
        !IsReadableAddress(static_cast<char*>(unit) + kTacticsObjectCatDataOffset, sizeof(void*))) {
        return false;
    }
    char* cat = *reinterpret_cast<char**>(static_cast<char*>(unit) + kTacticsObjectCatDataOffset);
    if (!cat || !IsWritableAddress(cat + kAbilityArrayOffset, kDreamSpellSlots * 0x20) ||
        !IsWritableAddress(cat + kCatDataSpellBaseOffset, kDreamSpellSlots * 0x20)) {
        return false;
    }
    char* slot = cat + kAbilityArrayOffset + index * 0x20;
    char* base_slot = cat + kCatDataSpellBaseOffset + index * 0x20;
    char old_id[kIdBufSize] = {};
    char base_held[kIdBufSize] = {};
    StdStringReadValue(slot, old_id, sizeof(old_id));
    StdStringReadValue(base_slot, base_held, sizeof(base_held));
    if (SameSpellFamily(old_id, base_held)) {
        char new_base[kIdBufSize];
        BaseSpellId(new_id, new_base, sizeof(new_base));
        g_string_assign(base_slot, new_base, StringLength(new_base));
    }
    g_string_assign(slot, new_id, StringLength(new_id));
    return true;
}

void SwapDreamSpells(void* unit, bool to_dream, bool refresh) {
    const char* field = to_dream ? "dream_version" : "dream_of";
    const char* spell_field = to_dream || (refresh && DreamSpellsAlways(unit)) ? "dream_version"
                                                                               : "dream_of";
    bool changed = false;
    for (int i = 0; i < kDreamSpellSlots; ++i) {
        void* ability = CharacterSpellAt(unit, i);
        const void* gon = ability ? DukeAbilityGon(ability) : nullptr;
        char id[kIdBufSize] = {};
        if (!gon || !GonHasField(gon, spell_field) ||
            !ReadGonFieldString(gon, spell_field, id, sizeof(id)) || !id[0]) {
            continue;
        }
        changed = SetCatSpellSlotId(unit, i, id) || changed;
    }
    if (changed && refresh && g_character_refresh_abilities) {
        g_character_refresh_abilities(unit);
    }
    if (refresh && IsReadableAddress(static_cast<char*>(unit) + 0xD8, sizeof(void*))) {
        const void* basic = *reinterpret_cast<void* const*>(static_cast<char*>(unit) + 0xD8);
        const void* gon = basic ? DukeAbilityGon(basic) : nullptr;
        char id[kIdBufSize] = {};
        if (gon && GonHasField(gon, field) && ReadGonFieldString(gon, field, id, sizeof(id)) && id[0]) {
            const void* target = AbilityDefinitionGon(id);
            void* node = target ? GonFieldNode(target, "dream_id") : nullptr;
            if (GonNodeType(node) != 0) {
                DispatchEffectNode(unit, "TransformBasicAttack", node);
                changed = true;
            }
        }
    }
    if (changed) {
        LogOnce(&g_logged_dream_swap, kOwner,
                to_dream ? "dream_turns: spells turned into their dream versions"
                         : "dream_turns: dream spells turned back");
    }
}

void RunDreamWake(std::uintptr_t payload) {
    void* unit = reinterpret_cast<void*>(payload);
    if (unit && FollowUpCharacterAlive(unit)) {
        SwapDreamSpells(unit, false, true);
    }
}

void EndDreamScreen(void* unit) {
    if (g_dream_screen_unit == unit) {
        g_dream_screen_end = GetTickCount64();
        g_dream_screen_unit = nullptr;
    }
}

void RemoveDreamMarker(void* unit, const DreamRule& rule) {
    if (!rule.status[0]) {
        return;
    }
    const void* gon = rule.screen[0] ? AbilityDefinitionGon(rule.screen) : nullptr;
    void* node = gon && GonHasField(gon, "dream_marker") ? GonFieldNode(gon, "dream_marker") : nullptr;
    RemoveStatusThroughChain(unit, node, rule.status, unit);
}

void WakeDreamer(void* unit, DreamUnit* dreamer) {
    const bool was_held = dreamer->held;
    const bool had_friends = was_held || dreamer->friends_cast;
    dreamer->held = false;
    dreamer->asleep = false;
    RemoveDreamMarker(unit, g_dream_rules[dreamer->rule]);
    SleepLockQueueDrop(unit);
    if (dreamer->dreaming) {
        dreamer->dreaming = false;
        EndDreamScreen(unit);
        if (was_held) {
        } else if (!QueueGameCallback(unit, &RunDreamWake, reinterpret_cast<std::uintptr_t>(unit))) {
            SwapDreamSpells(unit, false, true);
        }
    }
    if (had_friends) {
        DreamFriendsDismiss(unit);
    }
}

volatile LONG g_logged_dream_sleep_in = 0;

void FallAsleepForDream(void* unit, DreamUnit* dreamer) {
    if (!dreamer->asleep) {
        dreamer->asleep = true;
        const DreamRule& rule = g_dream_rules[dreamer->rule];
        if (rule.status[0]) {
            DispatchStatusThroughChain(unit, rule.status, 1, unit);
        }
    }
    LogOnce(&g_logged_dream_sleep_in, kOwner, "dream_turns: Sleep on the owner became its own sleep");
}

bool DreamTakesSleep(const char* status_id, void* target, int amount) {
    if (g_dream_rule_count == 0 || amount <= 0 || !target || !TextEquals(status_id, "Sleep")) {
        return false;
    }
    DreamUnit* dreamer = FindDreamUnit(target, true);
    if (!dreamer) {
        return false;
    }
    FallAsleepForDream(target, dreamer);
    return true;
}

void DreamTakeLiveSleep(void* character) {
    if (g_dream_rule_count == 0 || !character || !g_status_remove) {
        return;
    }
    char* s = FindLiveStatusByName(character, "Sleep");
    DreamUnit* dreamer = s ? FindDreamUnit(character, true) : nullptr;
    if (!dreamer || !IsWritableAddress(s + kStatusStacksOffset, sizeof(int)) ||
        !IsReadableAddress(s, sizeof(void*))) {
        return;
    }
    void* const* vtable = *reinterpret_cast<void* const* const*>(s);
    if (!vtable || !IsReadableAddress(vtable + kSleepStacksLostSlot / sizeof(void*), sizeof(void*))) {
        return;
    }
    int* stacks = reinterpret_cast<int*>(s + kStatusStacksOffset);
    if (*stacks > 0) {
        *stacks = 0;
        reinterpret_cast<StatusCallFn>(vtable[kSleepStacksLostSlot / sizeof(void*)])(s);
    }
    if (*stacks == 0) {
        g_status_remove(s);
    }
    FallAsleepForDream(character, dreamer);
}

constexpr std::uint32_t kShaderMaterialRva = 0x9E0790;
constexpr unsigned char kExpectedShaderMaterialPrologue[] = {
    0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x57,
};
constexpr std::uint32_t kMaterialSetFloatRva = 0x9E3700;
constexpr unsigned char kExpectedMaterialSetFloatPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40,
};
using ShaderMaterialFn = void*(__fastcall*)(void* app, void* key, void* file);
using MaterialSetFloatFn = void(__fastcall*)(void* material, void* name, float value);
constexpr int kCharacterComponentType = 0x1F9;
constexpr float kDreamGhostAlpha = 0.25f;
constexpr int kMaxDreamGhosts = 96;
constexpr ULONGLONG kDreamGhostScanMs = 150;

constexpr std::uint32_t kRendererDrawRva = 0x99C5C0;
constexpr unsigned char kExpectedRendererDrawPrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0x48, 0x83, 0xE9, 0x80, 0x48, 0x83, 0x39,
};
using RendererDrawFn = void(__fastcall*)(void* renderer);
RendererDrawFn g_original_renderer_draw = nullptr;

struct DreamGhost {
    void* unit;
    void* renderer;
    void* clip;
};
ULONGLONG g_dream_ghost_scan = 0;
float g_dream_ghost_factor = 1.0f;
ShaderMaterialFn g_shader_material = nullptr;
MaterialSetFloatFn g_material_set_float = nullptr;
void* g_dream_material = nullptr;
int g_dream_material_state = 0;
bool g_dream_screen_added = false;
void* g_dream_ghost_world = nullptr;
DreamGhost g_dream_ghosts[kMaxDreamGhosts] = {};
int g_dream_ghost_count = 0;
volatile LONG g_logged_dream_material = 0;
volatile LONG g_logged_dream_pass = 0;
volatile LONG g_logged_dream_ghost = 0;

void MakeGameString(unsigned char* at, const char* text) {
    MemoryZeroBytes(at, 0x20);
    *reinterpret_cast<std::uint64_t*>(at + 0x18) = 15;
    g_string_assign(at, text, StringLength(text));
}

void LoadDreamMaterial() {
    const char* key = nullptr;
    for (int i = 0; i < g_dream_rule_count && !key; ++i) {
        if (g_dream_rules[i].screen[0] && g_dream_rules[i].shader[0]) {
            key = g_dream_rules[i].shader;
        }
    }
    g_dream_material_state = -1;
    void* app = nullptr;
    if (!key) {
        return;
    }
    if (!g_string_assign || !g_game_base ||
        !PrologueMatches(g_game_base, kShaderMaterialRva, kExpectedShaderMaterialPrologue,
                         sizeof(kExpectedShaderMaterialPrologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetFloatRva, kExpectedMaterialSetFloatPrologue,
                         sizeof(kExpectedMaterialSetFloatPrologue)) ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), kAppGlobalRva, &app) || !app) {
        Log(kOwner, "dream_turns: shader call bytes did not match; the old dream wash is used");
        return;
    }
    g_shader_material = reinterpret_cast<ShaderMaterialFn>(g_game_base + kShaderMaterialRva);
    g_material_set_float = reinterpret_cast<MaterialSetFloatFn>(g_game_base + kMaterialSetFloatRva);
    char file[32];
    wsprintfA(file, "%s.shader", key);
    alignas(8) unsigned char key_text[0x20];
    alignas(8) unsigned char file_text[0x20];
    MakeGameString(key_text, key);
    MakeGameString(file_text, file);
    g_dream_material = g_shader_material(app, key_text, file_text);
    g_dream_material_state = g_dream_material ? 1 : -1;
    LogOnce(&g_logged_dream_material, kOwner,
            g_dream_material ? "dream_turns: dream shader loaded"
                             : "dream_turns: dream shader did not load; the old dream wash is used");
}

void AddDreamScreen(void* character, const DreamRule& rule) {
    if (g_dream_screen_added || g_dream_material_state <= 0 || !rule.screen[0]) {
        return;
    }
    const void* gon = AbilityDefinitionGon(rule.screen);
    void* node = gon ? GonFieldNode(gon, "dream_screen") : nullptr;
    if (GonNodeType(node) != 3) {
        LogOnce(&g_logged_dream_pass, kOwner, "dream_turns: the screen ability has no dream_screen block");
        return;
    }
    g_dream_screen_added = DispatchEffectNode(character, "ApplyPassives", node);
    if (g_dream_screen_added) {
        LogOnce(&g_logged_dream_pass, kOwner, "dream_turns: the dream shader pass was added to the battle");
    }
}

void SetDreamUniform(const char* name, float value) {
    alignas(8) unsigned char text[0x20];
    WriteShortGonString(text, name);
    g_material_set_float(g_dream_material, text, value);
}

char* RendererRootClip(void* renderer) {
    char* clip = nullptr;
    void* back = nullptr;
    if (!renderer || !ReadAt(renderer, 0x80, &clip) || !clip || !ReadAt(clip, 0x40, &back) ||
        back != renderer || !IsWritableAddress(clip + 0x84, sizeof(float))) {
        return nullptr;
    }
    return clip;
}

void RemoveDreamGhost(int index) {
    g_dream_ghosts[index] = g_dream_ghosts[--g_dream_ghost_count];
}

void ScanDreamGhosts(void* const* units, int count) {
    for (int i = g_dream_ghost_count - 1; i >= 0; --i) {
        if (UnitAsleepForDream(g_dream_ghosts[i].unit)) {
            RemoveDreamGhost(i);
        }
    }
    void* wanted[kMaxDreamGhosts];
    void* entities[kMaxDreamGhosts];
    int wanted_count = 0;
    void* dreamer = g_dream_screen_unit;
    for (int u = 0; u < count && g_dream_ghost_count + wanted_count < kMaxDreamGhosts; ++u) {
        void* unit = units[u];
        void* entity = nullptr;
        if (!unit || unit == dreamer || !ComponentActive(unit) || UnitAsleepForDream(unit) ||
            !ReadAt(unit, 0x18, &entity) || !entity) {
            continue;
        }
        bool known = false;
        for (int i = 0; i < g_dream_ghost_count && !known; ++i) {
            known = g_dream_ghosts[i].unit == unit;
        }
        if (!known) {
            wanted[wanted_count] = unit;
            entities[wanted_count++] = entity;
        }
    }
    void* const* renderers = nullptr;
    int renderer_count = 0;
    if (wanted_count == 0 ||
        !ComponentList(g_dream_ghost_world, kRendererComponentType, &renderers, &renderer_count)) {
        return;
    }
    for (int r = 0; r < renderer_count && g_dream_ghost_count < kMaxDreamGhosts; ++r) {
        void* owner = nullptr;
        if (!renderers[r] || !ReadAt(renderers[r], 0x18, &owner) || !owner) {
            continue;
        }
        int w = 0;
        while (w < wanted_count && entities[w] != owner) {
            ++w;
        }
        if (w == wanted_count || !ComponentActive(renderers[r])) {
            continue;
        }
        if (char* clip = RendererRootClip(renderers[r])) {
            g_dream_ghosts[g_dream_ghost_count++] = {wanted[w], renderers[r], clip};
        }
    }
}

void UpdateDreamGhosts(float amount) {
    void* const* units = nullptr;
    int count = 0;
    if (amount <= 0.0f || !g_dream_ghost_world ||
        !ComponentList(g_dream_ghost_world, kCharacterComponentType, &units, &count)) {
        g_dream_ghost_count = 0;
        g_dream_ghost_scan = 0;
        g_dream_ghost_factor = 1.0f;
        return;
    }
    for (int i = g_dream_ghost_count - 1; i >= 0; --i) {
        bool listed = false;
        for (int u = 0; u < count && !listed; ++u) {
            listed = units[u] == g_dream_ghosts[i].unit;
        }
        if (!listed || !ComponentActive(g_dream_ghosts[i].unit)) {
            RemoveDreamGhost(i);
        }
    }
    const ULONGLONG now = GetTickCount64();
    if (g_dream_ghost_scan == 0 || now - g_dream_ghost_scan >= kDreamGhostScanMs) {
        g_dream_ghost_scan = now;
        ScanDreamGhosts(units, count);
    }
    for (int i = g_dream_ghost_count - 1; i >= 0; --i) {
        if (RendererRootClip(g_dream_ghosts[i].renderer) != g_dream_ghosts[i].clip) {
            RemoveDreamGhost(i);
        }
    }
    g_dream_ghost_factor = 1.0f - (1.0f - kDreamGhostAlpha) * amount;
}

void CandleFlamesBeforeDraw(void* renderer);
bool StomachSkipsDraw(void* renderer);
bool VisionSkipsDraw(void* renderer);
bool CableSkipsDraw(void* renderer);
bool HoneyAmbushSkipsDraw(void* renderer);
bool CableDarkenBefore(void* renderer, float** rgb, float* saved);

void __fastcall Hook_RendererDraw(void* renderer) {
    float* alpha = nullptr;
    float own = 1.0f;
    float* cable_rgb = nullptr;
    float cable_saved[3] = {1.0f, 1.0f, 1.0f};
  {
    ProfileScope profile_scope(kProfRendererDraw);
    if (StomachSkipsDraw(renderer)) {
        return;
    }
    if (VisionSkipsDraw(renderer)) {
        return;
    }
    if (CableSkipsDraw(renderer)) {
        return;
    }
    if (HoneyAmbushSkipsDraw(renderer)) {
        return;
    }
    CableDarkenBefore(renderer, &cable_rgb, cable_saved);
    MinibossQuoteBeforeDraw(renderer);
    CandleFlamesBeforeDraw(renderer);
    if (g_dream_ghost_count > 0 && g_dream_ghost_factor < 1.0f) {
        for (int i = 0; i < g_dream_ghost_count; ++i) {
            if (g_dream_ghosts[i].renderer != renderer) {
                continue;
            }
            char* clip = nullptr;
            if (ReadAt(renderer, 0x80, &clip) && clip == g_dream_ghosts[i].clip) {
                alpha = reinterpret_cast<float*>(clip + 0x84);
                own = *alpha;
                *alpha = own * g_dream_ghost_factor;
                LogOnce(&g_logged_dream_ghost, kOwner, "dream_turns: an awake unit was drawn see-through");
            }
            break;
        }
    }
  }
    if (g_original_renderer_draw) {
        g_original_renderer_draw(renderer);
    }
    if (alpha) {
        *alpha = own;
    }
    if (cable_rgb) {
        for (int i = 0; i < 3; ++i) {
            cable_rgb[i] = cable_saved[i];
        }
    }
}

void StartDream(void* character, DreamUnit* dreamer) {
    const DreamRule& rule = g_dream_rules[dreamer->rule];
    if (!dreamer->asleep) {
        dreamer->asleep = true;
        if (rule.status[0]) {
            DispatchStatusThroughChain(character, rule.status, 1, character);
        }
    }
    dreamer->dreaming = true;
    dreamer->dreamed_this_turn = true;
    SwapDreamSpells(character, true, true);
    AddDreamScreen(character, rule);
    void* entity = nullptr;
    if (ReadAt(character, 0x18, &entity)) {
        ReadAt(entity, 0x08, &g_dream_ghost_world);
    }
    g_dream_screen_start = GetTickCount64();
    g_dream_screen_end = 0;
    g_dream_screen_unit = character;
    DreamFriendsOnStart(character, dreamer);
}

void DreamTurnBegin(void* character) {
    DreamFriendsAnyTurnBegin(character);
    DreamUnit* dreamer = FindDreamUnit(character, true);
    if (!dreamer) {
        return;
    }
    dreamer->dreamed_this_turn = false;
    dreamer->friends_cast = false;
    if (!dreamer->asleep) {
        dreamer->dreaming = false;
        SwapDreamSpells(character, false, true);
        return;
    }
    StartDream(character, dreamer);
    LogOnce(&g_logged_dream_turn, kOwner, "dream_turns: a dream turn started");
}

void RunDreamSwitchGain(std::uintptr_t payload);
void QueueDreamSwitchGain(void* unit);

void RunDreamEnter(std::uintptr_t payload) {
    void* unit = reinterpret_cast<void*>(payload);
    DreamUnit* dreamer = unit && FollowUpCharacterAlive(unit) ? FindDreamUnit(unit, false) : nullptr;
    if (dreamer && !dreamer->dreaming) {
        StartDream(unit, dreamer);
        RunDreamSwitchGain(payload);
        LogOnce(&g_logged_dream_enter, kOwner, "dream_turns: dream_enter started a dream mid-turn");
    }
}

void DreamAbilityOnTrigger(void* ability, void* caster) {
    const void* gon = g_dream_rule_count > 0 && ability && caster ? DukeAbilityGon(ability) : nullptr;
    if (!gon) {
        return;
    }
    const bool enter = GonHasField(gon, "dream_enter");
    if (!enter && !GonHasField(gon, "dream_exit")) {
        return;
    }
    DreamUnit* dreamer = FindDreamUnit(caster, true);
    if (!dreamer) {
        return;
    }
    if (enter) {
        dreamer->entered = true;
        if (!QueueGameCallback(caster, &RunDreamEnter, reinterpret_cast<std::uintptr_t>(caster))) {
            RunDreamEnter(reinterpret_cast<std::uintptr_t>(caster));
        }
    } else if (dreamer->asleep) {
        WakeDreamer(caster, dreamer);
        QueueDreamSwitchGain(caster);
        LogOnce(&g_logged_dream_exit, kOwner, "dream_turns: dream_exit woke the caster up");
    }
}

bool DreamAbilityBlocked(const void* ability, void* caster) {
    const DreamUnit* dreamer =
        g_dream_rule_count > 0 && ability && caster ? FindDreamUnit(caster, false) : nullptr;
    const void* gon = dreamer ? DukeAbilityGon(ability) : nullptr;
    if (!gon) {
        return false;
    }
    if (GonHasField(gon, "dream_enter")) {
        return dreamer->entered || dreamer->dreaming;
    }
    if (GonHasField(gon, "dream_exit")) {
        int uncontrollable = 0;
        ReadLiveStatusStacksByName(caster, "Uncontrollable", &uncontrollable);
        return !dreamer->dreaming || uncontrollable > 0;
    }
    return false;
}

void DreamTurnEnd(void* character) {
    DreamUnit* dreamer = FindDreamUnit(character, false);
    if (!dreamer) {
        return;
    }
    const DreamRule& rule = g_dream_rules[dreamer->rule];
    if (dreamer->dreamed_this_turn && dreamer->dreaming && dreamer->friends_cast &&
        DreamFriendsWaiting(character)) {
        dreamer->held = true;
    } else if (dreamer->dreamed_this_turn) {
        if (dreamer->asleep) {
            dreamer->asleep = false;
            RemoveDreamMarker(character, rule);
        }
        if (dreamer->dreaming) {
            dreamer->dreaming = false;
            SwapDreamSpells(character, false, true);
        }
        EndDreamScreen(character);
        if (dreamer->friends_cast) {
            DreamFriendsDismiss(character);
        }
    } else if (!dreamer->asleep) {
        dreamer->asleep = true;
        if (rule.status[0]) {
            DispatchStatusThroughChain(character, rule.status, 1, character);
        }
        LogOnce(&g_logged_dream_sleep, kOwner, "dream_turns: fell asleep at the end of the turn");
    }
    dreamer->dreamed_this_turn = false;
    DreamTakeLiveSleep(character);
}

void DreamBattleEnd(void* character) {
    DreamUnit* dreamer = FindDreamUnit(character, false);
    if (!dreamer) {
        return;
    }
    SwapDreamSpells(character, false, false);
    EndDreamScreen(character);
    *dreamer = {};
}

bool DreamHitKeepsSleep(const void* damage_instance) {
    if (g_dream_rule_count == 0 || !damage_instance) {
        return false;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    const DreamUnit* dreamer = FindDreamUnit(attacker, false);
    return (dreamer && dreamer->dreaming) || DreamFriendUnit(attacker);
}

bool SleepLockHitWakes(void* victim, const void* damage_instance) {
    if (g_sleep_lock_count == 0 || !victim || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return false;
    }
    const auto* hit = static_cast<const unsigned char*>(damage_instance);
    const int amount = *reinterpret_cast<const int*>(hit + kDamageInstanceAmountOffset);
    const int kind = *reinterpret_cast<const int*>(hit + kDamageInstanceTypeOffset);
    if (amount <= 0 || kind == 3 || kind == 5) {
        return false;
    }
    for (int i = 0; i < g_sleep_lock_count; ++i) {
        int live = 0;
        if (g_sleep_lock[i].wake_on_hit &&
            ReadLiveStatusStacksByName(victim, g_sleep_lock[i].status, &live) && live > 0) {
            return true;
        }
    }
    return false;
}

void SleepLockDropIfAwake(void* unit) {
    if (g_sleep_lock_count == 0 || !unit || UnitAsleepForDream(unit)) {
        return;
    }
    for (int i = 0; i < g_sleep_lock_count; ++i) {
        const SleepLockRule& rule = g_sleep_lock[i];
        int live = 0;
        if (!rule.marker[0] || !ReadLiveStatusStacksByName(unit, rule.status, &live) || live <= 0) {
            continue;
        }
        const void* gon = AbilityDefinitionGon(rule.marker);
        void* node = gon && GonHasField(gon, "sleep_lock_marker") ? GonFieldNode(gon, "sleep_lock_marker")
                                                                 : nullptr;
        if (node) {
            RemoveStatusThroughChain(unit, node, rule.status, unit);
        } else {
            DispatchStatusThroughChain(unit, rule.status, -live, unit);
        }
        LogOnce(&g_logged_sleep_lock_drop, kOwner, "sleep_lock: a woken unit lost its status");
    }
}

void RunSleepLockDrop(std::uintptr_t payload) {
    void* unit = reinterpret_cast<void*>(payload);
    if (unit && FollowUpCharacterAlive(unit)) {
        SleepLockDropIfAwake(unit);
    }
}

void SleepLockQueueDrop(void* unit) {
    if (g_sleep_lock_count == 0 || !unit) {
        return;
    }
    for (int i = 0; i < g_sleep_lock_count; ++i) {
        int live = 0;
        if (g_sleep_lock[i].marker[0] &&
            ReadLiveStatusStacksByName(unit, g_sleep_lock[i].status, &live) && live > 0) {
            QueueGameCallback(unit, &RunSleepLockDrop, reinterpret_cast<std::uintptr_t>(unit));
            return;
        }
    }
}

void SleepLockTurnTick(void* character) {
    if (g_sleep_lock_count == 0 || !character || !g_original_receive_damage) {
        return;
    }
    if (!UnitAsleepForDream(character)) {
        SleepLockDropIfAwake(character);
        return;
    }
    int amount = 0;
    for (int i = 0; i < g_sleep_lock_count; ++i) {
        int live = 0;
        if (g_sleep_lock[i].damage_per > 0 &&
            ReadLiveStatusStacksByName(character, g_sleep_lock[i].status, &live) && live > 0) {
            amount += live / g_sleep_lock[i].damage_per;
        }
    }
    void* source_object = amount > 0 ? FindCharacterTacticsObject(character) : nullptr;
    if (!source_object) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, kDamageInstanceBytes);
    *reinterpret_cast<void**>(instance) = source_object;
    *reinterpret_cast<void**>(instance + 0x10) = character;
    *reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset) = 5;
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = amount;
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    instance[0x5C] = static_cast<unsigned char>(instance[0x5C] & ~0x20);
    GatedReceiveDamage(character, instance);
    LogOnce(&g_logged_sleep_lock_tick, kOwner, "sleep_lock: damage_per hit a sleeper");
}

void ForceSleepWake(void* status, const void* damage_instance, bool any_kind = false) {
    char* s = static_cast<char*>(status);
    if (!s || !IsWritableAddress(s + 0x5C, sizeof(int)) || !IsReadableAddress(s, sizeof(void*)) ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return;
    }
    const auto* hit = static_cast<const unsigned char*>(damage_instance);
    const int amount = *reinterpret_cast<const int*>(hit + kDamageInstanceAmountOffset);
    const unsigned kind = *reinterpret_cast<const unsigned*>(hit + kDamageInstanceTypeOffset);
    if (amount <= 0 || (((kind - 1u) & 0xFFFFFFF4u) != 0 && !any_kind)) {
        return;
    }
    void* const* vtable = *reinterpret_cast<void* const* const*>(s);
    if (!vtable || !IsReadableAddress(vtable + kSleepStacksLostSlot / sizeof(void*), sizeof(void*))) {
        return;
    }
    int* stacks = reinterpret_cast<int*>(s + 0x5C);
    if (*stacks > 0) {
        *stacks = 0;
        reinterpret_cast<StatusCallFn>(vtable[kSleepStacksLostSlot / sizeof(void*)])(status);
    }
    if (*stacks == 0) {
        g_status_remove(status);
    }
    LogOnce(&g_logged_sleeper_wake, kOwner, "sleeper_damage: a hit woke the sleeper up");
}

void UnitReactionNoteSleepHit(void* sleeper);

void __fastcall Hook_SleepOnHit(void* status, const void* damage_instance) {
    void* sleeper = status && IsReadableAddress(static_cast<char*>(status) + 0x38, sizeof(void*))
                        ? *reinterpret_cast<void**>(static_cast<char*>(status) + 0x38)
                        : nullptr;
    UnitReactionNoteSleepHit(sleeper);
    if (g_status_remove && SleepLockHitWakes(sleeper, damage_instance)) {
        ForceSleepWake(status, damage_instance, true);
        SleepLockQueueDrop(sleeper);
        LogOnce(&g_logged_sleep_lock_wake, kOwner, "sleep_lock: wake_on_hit woke a sleeper");
        return;
    }
    if (g_status_remove && ConsumeStatusHitWakes(sleeper, damage_instance)) {
        ForceSleepWake(status, damage_instance);
        SleepLockQueueDrop(sleeper);
        return;
    }
    if (DreamHitKeepsSleep(damage_instance)) {
        LogOnce(&g_logged_dream_keep_sleep, kOwner, "dream_turns: a dream hit left a sleeper asleep");
        return;
    }
    SleepOnHitFn original = g_original_sleep_on_hit;
    if (original) {
        original(status, damage_instance);
        SleepLockQueueDrop(sleeper);
    }
}

void DreamWakeOnHit(void* victim, const void* damage_instance) {
    DreamUnit* dreamer = FindDreamUnit(victim, false);
    if (!dreamer || !dreamer->asleep || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return;
    }
    const bool jerk = ConsumeStatusHitWakes(victim, damage_instance) ||
                      SleepLockHitWakes(victim, damage_instance);
    if (!jerk && DreamHitKeepsSleep(damage_instance)) {
        return;
    }
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    const int kind = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + 0x8C);
    if (amount <= 0 || kind == 3 || kind == 5 ||
        (!jerk && !DreamRoll(g_dream_rules[dreamer->rule].wake))) {
        return;
    }
    WakeDreamer(victim, dreamer);
    LogOnce(&g_logged_dream_wake, kOwner, "dream_turns: a hit woke the sleeper up");
}

const void* DreamDamageFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (g_dream_rule_count == 0 || !victim || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    const DreamUnit* dreamer = FindDreamUnit(attacker, false);
    int percent = 100;
    if (dreamer) {
        const DreamRule& rule = g_dream_rules[dreamer->rule];
        percent = rule.awake_damage;
        if (dreamer->dreaming) {
            percent = (victim == attacker || UnitAsleepForDream(victim)) ? rule.dream_damage : 0;
        }
    } else if (DreamFriendRestricted(attacker) && victim != attacker && !UnitAsleepForDream(victim)) {
        percent = 0;
    } else {
        return damage_instance;
    }
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    const int kind = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceTypeOffset);
    if (percent == 100 || amount <= 0 || kind == 3 || kind == 5) {
        return damage_instance;
    }
    MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) =
        percent <= 0 ? 0 : (amount * percent + 99) / 100;
    return buffer;
}

bool DreamBlocksEffect(void* source, void* target) {
    if (g_dream_rule_count == 0 || !source || !target || source == target) {
        return false;
    }
    const DreamUnit* dreamer = FindDreamUnit(source, false);
    if (!((dreamer && dreamer->dreaming) || DreamFriendRestricted(source)) || UnitAsleepForDream(target)) {
        return false;
    }
    LogOnce(&g_logged_dream_block, kOwner, "dream_turns: an effect on an awake unit was dropped");
    return true;
}

bool DreamFilterActive(const void* ability) {
    if (g_dream_rule_count == 0) {
        return false;
    }
    void* caster = AbilityCaster(ability);
    const DreamUnit* dreamer = FindDreamUnit(caster, false);
    return (dreamer && dreamer->dreaming) || DreamFriendRestricted(caster);
}

bool DreamTileAllowed(void* caster, const BoardPosition& destination) {
    void* unit = FindCharacterAtPosition(caster, destination);
    return !unit || unit == caster || UnitAsleepForDream(unit);
}

bool SleepLocked(void* unit) {
    for (int i = 0; i < g_sleep_lock_count; ++i) {
        int stacks = 0;
        if (ReadLiveStatusStacksByName(unit, g_sleep_lock[i].status, &stacks) && stacks > 0) {
            return true;
        }
    }
    return false;
}

void SleepLockTurnBegin(void* character) {
    if (g_sleep_lock_count == 0 || !character || !SleepLocked(character)) {
        return;
    }
    char* sleep = FindLiveStatusByName(character, "Sleep");
    int* stacks = sleep ? reinterpret_cast<int*>(sleep + kStatusStacksOffset) : nullptr;
    if (!stacks || !IsWritableAddress(stacks, sizeof(int)) || *stacks <= 0) {
        return;
    }
    void* battle = ReadBattleKey(character);
    SleepLockUnit* slot = nullptr;
    for (SleepLockUnit& entry : g_sleep_lock_units) {
        if (entry.unit == character) {
            slot = &entry;
            break;
        }
        if (!slot && (!entry.unit || entry.battle != battle)) {
            slot = &entry;
        }
    }
    if (!slot) {
        return;
    }
    *slot = {character, battle, *stacks};
    *stacks += 1;
    LogOnce(&g_logged_sleep_lock, kOwner, "sleep_lock: a sleeper's Sleep was kept from running down");
}

void SleepLockTurnEnd(void* character) {
    for (SleepLockUnit& entry : g_sleep_lock_units) {
        if (!entry.unit || entry.unit != character) {
            continue;
        }
        const int before = entry.stacks;
        const bool same_battle = entry.battle == ReadBattleKey(character);
        entry = {};
        char* sleep = same_battle ? FindLiveStatusByName(character, "Sleep") : nullptr;
        int* stacks = sleep ? reinterpret_cast<int*>(sleep + kStatusStacksOffset) : nullptr;
        if (stacks && IsWritableAddress(stacks, sizeof(int)) && *stacks > before) {
            *stacks = before;
        }
    }
}

void RestedTurnBegin(void* character) {
    if (g_rested_count == 0 || !character) {
        return;
    }
    for (RestedUnit& entry : g_rested_units) {
        if (entry.unit == character) {
            entry = {};
        }
    }
    if (UnitAsleepForDream(character)) {
        return;
    }
    bool holds = false;
    for (int i = 0; i < g_rested_count && !holds; ++i) {
        int live = 0;
        holds = ReadLiveStatusStacksByName(character, g_rested_rules[i].status, &live) && live > 0;
    }
    if (!holds) {
        return;
    }
    void* battle = ReadBattleKey(character);
    RestedUnit* slot = nullptr;
    for (RestedUnit& entry : g_rested_units) {
        if (entry.unit == character) {
            slot = &entry;
            break;
        }
        if (!slot && (!entry.unit || entry.battle != battle)) {
            slot = &entry;
        }
    }
    if (slot) {
        *slot = {character, battle};
    }
}

void RestedTurnEnd(void* character) {
    for (RestedUnit& entry : g_rested_units) {
        if (!entry.unit || entry.unit != character) {
            continue;
        }
        const bool same_battle = entry.battle == ReadBattleKey(character);
        entry = {};
        if (!same_battle || UnitAsleepForDream(character)) {
            return;
        }
        for (int i = 0; i < g_rested_count; ++i) {
            const RestedRule& rule = g_rested_rules[i];
            int live = 0;
            if (!ReadLiveStatusStacksByName(character, rule.status, &live) || live <= 0) {
                continue;
            }
            const void* gon = rule.marker[0] ? AbilityDefinitionGon(rule.marker) : nullptr;
            void* node = gon && GonHasField(gon, "rested_marker") ? GonFieldNode(gon, "rested_marker")
                                                                 : nullptr;
            if (node) {
                RemoveStatusThroughChain(character, node, rule.status, character);
            } else {
                DispatchStatusThroughChain(character, rule.status, -live, character);
            }
            LogOnce(&g_logged_rested, kOwner, "rested_turn: a rested turn is over, the status came off");
        }
        return;
    }
}

bool DreamFilterVisible() {
    if (!CombatScreenUp()) {
        return false;
    }
    if (g_dream_screen_unit) {
        return true;
    }
    return g_dream_screen_end && GetTickCount64() - g_dream_screen_end < kDreamFadeMs;
}

float DreamScreenAmount() {
    if (!DreamFilterVisible()) {
        return 0.0f;
    }
    const ULONGLONG now = GetTickCount64();
    if (g_dream_screen_unit) {
        const float t = static_cast<float>(now - g_dream_screen_start);
        return t < 700.0f ? t / 700.0f : 1.0f;
    }
    const float t = static_cast<float>(now - g_dream_screen_end);
    return t >= kDreamFadeMs ? 0.0f : 1.0f - t / kDreamFadeMs;
}

bool DreamWashVisible() {
    return g_dream_material_state < 0 && DreamFilterVisible();
}

void PollDreamScreen() {
    if (g_dream_rule_count == 0) {
        return;
    }
    if (!CombatScreenUp()) {
        g_dream_screen_added = false;
        g_dream_ghost_world = nullptr;
        g_dream_ghost_count = 0;
        g_dream_ghost_scan = 0;
        return;
    }
    if (g_dream_material_state == 0) {
        LoadDreamMaterial();
    }
    const float amount = DreamScreenAmount();
    if (g_dream_material_state > 0) {
        SetDreamUniform("timer", static_cast<float>(GetTickCount64() % 3600000ull) / 1000.0f);
        SetDreamUniform("dream", g_dream_screen_added ? amount : 0.0f);
    }
    if (amount > 0.0f || g_dream_ghost_count > 0) {
        UpdateDreamGhosts(amount);
    }
}

void DrawDreamFilter(int width, int height) {
    const ULONGLONG now = GetTickCount64();
    const float a = DreamScreenAmount();
    if (a <= 0.0f) {
        return;
    }
    const float seconds = static_cast<float>(now % 600000ull) / 1000.0f;
    const float breathe = 0.82f + 0.18f * std::sin(seconds * 1.2f);
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    const OverlayColor wash = {0.62f, 0.52f, 0.92f, 0.12f * a};
    GradientRect(0.0f, 0.0f, w, h, wash, wash, wash, wash);
    const float band = 0.24f * (w < h ? w : h);
    const OverlayColor edge = {0.28f, 0.16f, 0.52f, 0.50f * a * breathe};
    const OverlayColor none = {0.28f, 0.16f, 0.52f, 0.0f};
    GradientRect(0.0f, 0.0f, w, band, edge, edge, none, none);
    GradientRect(0.0f, h - band, w, band, none, none, edge, edge);
    GradientRect(0.0f, 0.0f, band, h, edge, none, none, edge);
    GradientRect(w - band, 0.0f, band, h, none, edge, edge, none);
    const OverlayColor glow = {0.95f, 0.85f, 1.0f, 0.10f * a * breathe};
    const OverlayColor glow_none = {0.95f, 0.85f, 1.0f, 0.0f};
    GradientRect(0.0f, 0.0f, w, h * 0.45f, glow, glow, glow_none, glow_none);
}
