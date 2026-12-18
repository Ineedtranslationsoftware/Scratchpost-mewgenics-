constexpr std::uint32_t kGenericBrainDecideRva = 0x8D4800;
constexpr unsigned char kExpectedGenericBrainDecidePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57,
};
constexpr std::uint32_t kGenericBrainVtableRva = 0xFBF0D0;
constexpr std::uint32_t kCharacterRefreshRva = 0x1078C0;
constexpr unsigned char kExpectedCharacterRefreshPrologue[] = {
    0x48, 0x8B, 0xC4, 0x44, 0x88, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x55, 0x53, 0x56, 0x57, 0x41,
};
using CharacterRefreshFn = void(__fastcall*)(void* unit, void* ability, char flag);
using AbilityCanUseFn = bool(__fastcall*)(void* ability, int flag);

constexpr int kClairBrain = 0x68;
constexpr int kClairTactics = 0x60;
constexpr int kClairTile = 0x48;
constexpr int kClairMoveAbility = 0xD0;
constexpr int kClairUnitData = 0x240;
constexpr int kClairMovePoints = 0xD10;
constexpr int kClairActPoints = 0xD14;
constexpr int kClairUsedTags = 0xD20;
constexpr int kClairTurnCounters = 0xD38;
constexpr int kClairTurnKind = 0xDF0;
constexpr int kClairBrainPending = 0x228;
constexpr int kClairBrainEndFace = 0x2B9;
constexpr int kClairPlayerBrainSelected = 0x3E0;
constexpr int kClairHovered = 0xE8;
constexpr int kClairDrawAim = 0x13;
constexpr int kClairDrawDanger = 0x14;
constexpr int kMaxClairLocks = 16;
constexpr int kClairLaserOrder = 4;
constexpr int kClairFacingTarget = 0x390;
constexpr int kClairAbilityLocked = 0x68;
constexpr int kClairAbilityCooldownCount = 0x6B0;
constexpr int kMaxClairAbilities = 64;

struct ClairStep {
    char id[kIdBufSize];
    std::uint64_t target;
    std::uint64_t facing;
    bool move;
};
struct ClairPlan {
    void* unit;
    std::uint64_t generation;
    void* battle;
    std::uint64_t origin;
    std::uint64_t pivot;
    int count;
    ClairStep steps[2];
    int order;
    std::uint64_t order_walk;
    std::uint64_t order_attack;
};
struct ClairLock {
    ClairPlan plan;
    bool active;
    bool done[2];
    bool walked;
    bool attacked;
    bool decided;
    bool noted;
    bool rescued;
};

char g_clair_class[64] = {};
char g_clair_status[48] = {};
char g_clair_names[kIdBufSize] = {};
bool g_clair_on = false;
char g_clair_order_passive[kIdBufSize] = {};
char g_clair_order_status[48] = {};
struct ClairPick {
    void* enemy;
    std::uint64_t generation;
    int order;
    int stage;
    std::uint64_t walk;
    bool right_was_down;
};
ClairPick g_clair_order_pick = {};
BoardPosition g_clair_aim_tile = {};
BoardPosition g_clair_aim_walk = {};
bool g_clair_aim_has_walk = false;
bool g_clair_aim_ok = false;
ULONGLONG g_clair_aim_tick = 0;
void* g_clair_order_unit = nullptr;
std::uint64_t g_clair_order_tile = 0;
BrainDecideFn g_original_generic_decide = nullptr;
BrainDecideFn g_clair_pick = nullptr;
CharacterRefreshFn g_clair_refresh = nullptr;
DrawAbilityAoeCallFn g_clair_draw = nullptr;
ClairLock g_clair_locks[kMaxClairLocks] = {};
ClairPlan g_clair_hover = {};
struct ClairCachedPlan {
    void* unit;
    std::uint64_t version;
    ClairPlan plan;
};
constexpr int kMaxClairCache = 24;
ClairCachedPlan g_clair_cache[kMaxClairCache] = {};
int g_clair_cache_next = 0;
void* g_clair_hover_unit = nullptr;
std::uint64_t g_clair_hover_version = 0;
ULONGLONG g_clair_hover_tick = 0;
std::uint64_t g_clair_version = 1;
void* g_clair_turn_unit = nullptr;
int g_clair_turn_serial = 0;
int g_clair_used_serial = -1;
bool g_clair_mouse_was_down = false;
void* g_clair_face_unit = nullptr;
std::uint64_t g_clair_face_generation = 0;
std::uint64_t g_clair_face_packed = 0;
std::uint64_t g_clair_face_saved = 0;
void* g_clair_face_saved_unit = nullptr;
ULONGLONG g_clair_face_until = 0;
bool g_clair_previewing = false;
volatile LONG g_clair_logs = 0;

void ClairLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_clair_logs) <= 120) {
        Log(kOwner, text);
    }
}

void ClairLogUnit(const char* what, void* unit) {
    char text[160];
    wsprintfA(text, "clairvoyant: %s (unit %p)", what, unit);
    ClairLog(text);
}

void BuildClairRules() {
    g_clair_on = false;
    g_clair_class[0] = g_clair_status[0] = g_clair_names[0] = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "clairvoyant")) {
            continue;
        }
        CopyRuleText(g_clair_class, sizeof(g_clair_class), rule.passive);
        if (!GetRuleArg(rule.args, "status", g_clair_status, sizeof(g_clair_status))) {
            g_clair_status[0] = 0;
        }
        if (!GetRuleArg(rule.args, "names", g_clair_names, sizeof(g_clair_names))) {
            g_clair_names[0] = 0;
        }
        if (!GetRuleArg(rule.args, "order_passive", g_clair_order_passive, sizeof(g_clair_order_passive))) {
            g_clair_order_passive[0] = 0;
        }
        if (!GetRuleArg(rule.args, "order_status", g_clair_order_status, sizeof(g_clair_order_status))) {
            g_clair_order_status[0] = 0;
        }
        g_clair_on = g_clair_class[0] != 0;
    }
}

char* ClairRandomState() {
    static int index = -2;
    if (index == -2) {
        index = -1;
        const char* base = reinterpret_cast<const char*>(g_game_base);
        const IMAGE_DOS_HEADER* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (base && IsReadableAddress(dos, sizeof(*dos)) && dos->e_magic == IMAGE_DOS_SIGNATURE) {
            const IMAGE_NT_HEADERS64* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
            if (IsReadableAddress(nt, sizeof(*nt))) {
                const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_TLS];
                const IMAGE_TLS_DIRECTORY64* tls =
                    dir.VirtualAddress ? reinterpret_cast<const IMAGE_TLS_DIRECTORY64*>(base + dir.VirtualAddress)
                                       : nullptr;
                if (tls && IsReadableAddress(tls, sizeof(*tls)) &&
                    IsReadableAddress(reinterpret_cast<const void*>(tls->AddressOfIndex), sizeof(DWORD))) {
                    index = static_cast<int>(*reinterpret_cast<const DWORD*>(tls->AddressOfIndex));
                }
            }
        }
    }
    if (index < 0) {
        return nullptr;
    }
    void** slots = reinterpret_cast<void**>(__readgsqword(0x58));
    if (!slots || !IsReadableAddress(slots + index, sizeof(void*))) {
        return nullptr;
    }
    char* block = static_cast<char*>(slots[index]);
    return block && IsWritableAddress(block + 0x178, 32) ? block + 0x178 : nullptr;
}

bool ClairIsClairvoyant(void* unit) {
    const char* cat = unit ? static_cast<const char*>(ShieldUnitCatData(unit)) : nullptr;
    return g_clair_on && cat && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20) &&
           StdStringEquals(cat + kCatDataClassStringOffset, g_clair_class);
}

void* ClairBrain(void* unit) {
    void* brain = nullptr;
    return unit && ReadAt(unit, kClairBrain, &brain) && brain && IsReadableAddress(brain, 0x2C0) ? brain : nullptr;
}

bool ClairIsGenericBrain(void* brain) {
    return brain && *reinterpret_cast<void* const*>(brain) ==
                        reinterpret_cast<void*>(g_game_base + kGenericBrainVtableRva);
}

bool ClairEnemy(void* clairvoyant, void* unit) {
    if (!unit || unit == clairvoyant || UnitIsDead(unit) || !FollowUpCharacterAlive(unit) ||
        !IsReadableAddress(static_cast<const char*>(unit) + kCharacterFactionOffset, sizeof(int))) {
        return false;
    }
    const int faction = *reinterpret_cast<const int*>(static_cast<const char*>(unit) + kCharacterFactionOffset);
    return faction != 0 && !EscrybaSameTeam(clairvoyant, unit) && !VisionUnitHidden(unit) &&
           ClairIsGenericBrain(ClairBrain(unit));
}

void* ClairTactics(void* unit) {
    void* tactics = nullptr;
    return ReadAt(unit, kClairTactics, &tactics) && tactics &&
                   IsReadableAddress(static_cast<char*>(tactics) + kClairTile, sizeof(std::uint64_t))
               ? tactics
               : nullptr;
}

std::uint64_t ClairTileOf(void* unit) {
    void* tactics = ClairTactics(unit);
    return tactics ? *reinterpret_cast<const std::uint64_t*>(static_cast<char*>(tactics) + kClairTile) : 0;
}

bool ClairAbilityId(void* ability, char* out) {
    out[0] = 0;
    const char* gon = ability && IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))
                          ? *reinterpret_cast<const char* const*>(static_cast<const char*>(ability) + 0x28)
                          : nullptr;
    return gon && StdStringReadValue(gon + 0x88, out, kIdBufSize) && out[0];
}

void* ClairFindAbility(void* unit, const char* id) {
    if (!g_character_find_ability || !id || !id[0]) {
        return nullptr;
    }
    GameString name;
    void* found = nullptr;
    if (InitGameString(&name, id)) {
        found = g_character_find_ability(unit, &name, true);
        FreeGameString(&name);
    }
    return found;
}

bool ClairIsMove(void* unit, void* ability) {
    void* move = nullptr;
    if (ReadAt(unit, kClairMoveAbility, &move) && move == ability) {
        return true;
    }
    return IsReadableAddress(static_cast<const char*>(ability) + kAbilityRangeModeStorageOffset, sizeof(int)) &&
           *reinterpret_cast<const int*>(static_cast<const char*>(ability) + kAbilityRangeModeStorageOffset) == 1;
}

bool ClairCanUse(void* ability) {
    if (!ability || !IsReadableAddress(ability, sizeof(void*))) {
        return false;
    }
    void* const* vtable = *reinterpret_cast<void* const* const*>(ability);
    if (!vtable || !IsReadableAddress(vtable + 2, sizeof(void*))) {
        return false;
    }
    return reinterpret_cast<AbilityCanUseFn>(vtable[2])(ability, 0);
}

int ClairUnitPoints(void* unit, const char* field) {
    const void* gon = nullptr;
    ReadAt(unit, kClairUnitData, &gon);
    const void* props = gon ? GonFieldNode(gon, "properties") : nullptr;
    int value = 1;
    if (GonNodeType(props) == 3 && ReadGonSignedInt(props, field, 0, 100, &value)) {
        return value;
    }
    return 1;
}

void ClairMoveTo(void* tactics, std::uint64_t tile) {
    TacticsObjectMoveFn move = g_original_tactics_move
                                   ? g_original_tactics_move
                                   : reinterpret_cast<TacticsObjectMoveFn>(g_game_base + kTacticsObjectMoveRva);
    move(tactics, tile, true, false);
}

int ClairCollectAbilities(void* unit, void** out) {
    int n = 0;
    auto add = [&](void* ability) {
        if (!ability || n >= kMaxClairAbilities ||
            !IsWritableAddress(static_cast<char*>(ability) + kClairAbilityCooldownCount, sizeof(int)) ||
            !IsReadableAddress(static_cast<char*>(ability) + kClairAbilityLocked, 1)) {
            return;
        }
        for (int i = 0; i < n; ++i) {
            if (out[i] == ability) {
                return;
            }
        }
        out[n++] = ability;
    };
    const int singles[] = {0xD0, 0xD8, 0xE0};
    for (int off : singles) {
        void* a = nullptr;
        if (ReadAt(unit, off, &a)) {
            add(a);
        }
    }
    const int lists[][2] = {{0xF0, 0xEC}, {0x100, 0xFC}};
    for (const auto& l : lists) {
        void** items = nullptr;
        std::uint32_t count = 0;
        if (ReadAt(unit, l[0], &items) && ReadAt(unit, l[1], &count) && items && count < 256 &&
            IsReadableAddress(items, count * sizeof(void*))) {
            for (std::uint32_t i = 0; i < count; ++i) {
                add(items[i]);
            }
        }
    }
    return n;
}

struct ClairSaved {
    int move_points, act_points, turn_kind;
    void* tags_end;
    unsigned char counters[0x18];
    unsigned char pending[0x40];
    int pending_tail;
    unsigned char end_face;
    unsigned char random[32];
    bool random_ok;
    int ability_count;
    void* abilities[kMaxClairAbilities];
    int cooldowns[kMaxClairAbilities];
};

bool ClairComputePlan(void* unit, ClairPlan* plan) {
    ProfileScope profile_scope(kProfClairAsk);
    *plan = {};
    void* brain = ClairBrain(unit);
    void* tactics = ClairTactics(unit);
    char* u = static_cast<char*>(unit);
    char* br = static_cast<char*>(brain);
    if (!g_clair_pick || !brain || !tactics || !ClairIsGenericBrain(brain) ||
        !IsWritableAddress(u + kClairMovePoints, 8) || !IsWritableAddress(u + kClairUsedTags, 0x18) ||
        !IsWritableAddress(u + kClairTurnCounters, 0x18) || !IsWritableAddress(u + kClairTurnKind, 4) ||
        !IsWritableAddress(br + kClairBrainPending, 0x84) || !IsWritableAddress(br + kClairBrainEndFace, 1)) {
        return false;
    }
    plan->unit = unit;
    plan->battle = ReadBattleKey(unit);
    if (!ReadCharacterGeneration(unit, &plan->generation)) {
        return false;
    }
    plan->origin = plan->pivot = ClairTileOf(unit);
    ClairSaved s = {};
    s.move_points = *reinterpret_cast<int*>(u + kClairMovePoints);
    s.act_points = *reinterpret_cast<int*>(u + kClairActPoints);
    s.turn_kind = *reinterpret_cast<int*>(u + kClairTurnKind);
    s.tags_end = *reinterpret_cast<void**>(u + kClairUsedTags + 8);
    MemoryCopyBytes(s.counters, u + kClairTurnCounters, sizeof(s.counters));
    MemoryCopyBytes(s.pending, br + kClairBrainPending, sizeof(s.pending));
    s.pending_tail = *reinterpret_cast<int*>(br + kClairBrainPending + 0x80);
    s.end_face = static_cast<unsigned char>(br[kClairBrainEndFace]);
    char* random = ClairRandomState();
    s.random_ok = random != nullptr;
    if (random) {
        MemoryCopyBytes(s.random, random, sizeof(s.random));
    }
    *reinterpret_cast<int*>(u + kClairMovePoints) = ClairUnitPoints(unit, "move_points");
    *reinterpret_cast<int*>(u + kClairActPoints) = ClairUnitPoints(unit, "act_points");
    *reinterpret_cast<int*>(u + kClairTurnKind) = 0;
    *reinterpret_cast<void**>(u + kClairUsedTags + 8) = *reinterpret_cast<void**>(u + kClairUsedTags);
    for (int i = 0; i < 0x18; ++i) {
        u[kClairTurnCounters + i] = 0;
    }
    br[kClairBrainEndFace] = 0;
    s.ability_count = ClairCollectAbilities(unit, s.abilities);
    for (int i = 0; i < s.ability_count; ++i) {
        int* count = reinterpret_cast<int*>(static_cast<char*>(s.abilities[i]) + kClairAbilityCooldownCount);
        s.cooldowns[i] = *count;
        if (!static_cast<char*>(s.abilities[i])[kClairAbilityLocked]) {
            ++*count;
        }
    }
    BrainDecideFn ask = g_original_generic_decide ? g_original_generic_decide : g_clair_pick;
    g_clair_previewing = true;

    alignas(16) unsigned char action[0x88] = {};
    ask(brain, action, nullptr, nullptr);
    void* ability = *reinterpret_cast<void**>(action + 0x08);
    if (*reinterpret_cast<int*>(action) == 2 && ability) {
        ClairStep& first = plan->steps[0];
        first.target = *reinterpret_cast<std::uint64_t*>(action + 0x10);
        first.facing = *reinterpret_cast<std::uint64_t*>(action + 0x18);
        first.move = ClairIsMove(unit, ability);
        if (ClairAbilityId(ability, first.id)) {
            plan->count = 1;
        }
        if (plan->count == 1 && first.move) {
            plan->pivot = first.target;
            const bool moved = first.target != plan->origin;
            if (moved) {
                ClairMoveTo(tactics, first.target);
                if (g_clair_refresh) {
                    g_clair_refresh(unit, ability, 1);
                }
            }
            *reinterpret_cast<int*>(u + kClairMovePoints) = 0;
            ++*reinterpret_cast<int*>(u + kClairTurnCounters);
            ++*reinterpret_cast<int*>(u + kClairTurnCounters + 4);
            alignas(16) unsigned char second[0x88] = {};
            ask(brain, second, nullptr, nullptr);
            void* next = *reinterpret_cast<void**>(second + 0x08);
            if (*reinterpret_cast<int*>(second) == 2 && next && !ClairIsMove(unit, next) &&
                ClairAbilityId(next, plan->steps[1].id)) {
                plan->steps[1].target = *reinterpret_cast<std::uint64_t*>(second + 0x10);
                plan->steps[1].facing = *reinterpret_cast<std::uint64_t*>(second + 0x18);
                plan->count = 2;
            }
            if (moved) {
                ClairMoveTo(tactics, plan->origin);
                if (g_clair_refresh) {
                    g_clair_refresh(unit, ability, 1);
                }
            }
        }
    }
    g_clair_previewing = false;
    for (int i = 0; i < s.ability_count; ++i) {
        *reinterpret_cast<int*>(static_cast<char*>(s.abilities[i]) + kClairAbilityCooldownCount) = s.cooldowns[i];
    }
    *reinterpret_cast<int*>(u + kClairMovePoints) = s.move_points;
    *reinterpret_cast<int*>(u + kClairActPoints) = s.act_points;
    *reinterpret_cast<int*>(u + kClairTurnKind) = s.turn_kind;
    *reinterpret_cast<void**>(u + kClairUsedTags + 8) = s.tags_end;
    MemoryCopyBytes(u + kClairTurnCounters, s.counters, sizeof(s.counters));
    MemoryCopyBytes(br + kClairBrainPending, s.pending, sizeof(s.pending));
    *reinterpret_cast<int*>(br + kClairBrainPending + 0x80) = s.pending_tail;
    br[kClairBrainEndFace] = static_cast<char>(s.end_face);
    if (s.random_ok) {
        MemoryCopyBytes(random, s.random, sizeof(s.random));
    }
    return plan->count > 0;
}

bool ClairPlanLive(const ClairPlan& p) {
    return p.unit && (p.count > 0 || p.order > 0) && CharacterGenerationIs(p.unit, p.generation) && ReadBattleKey(p.unit) == p.battle &&
           !UnitIsDead(p.unit);
}

ClairLock* ClairLockOf(void* unit) {
    for (ClairLock& l : g_clair_locks) {
        if (l.plan.unit == unit && ClairPlanLive(l.plan)) {
            return &l;
        }
    }
    return nullptr;
}

void ClairLogDeadLock(void* unit) {
    for (const ClairLock& l : g_clair_locks) {
        if (l.plan.unit != unit || ClairPlanLive(l.plan)) {
            continue;
        }
        char text[200];
        wsprintfA(text, "clairvoyant: lock of %p not live: count %d generation %d battle %d dead %d", unit,
                  l.plan.count, CharacterGenerationIs(unit, l.plan.generation) ? 1 : 0,
                  ReadBattleKey(unit) == l.plan.battle ? 1 : 0, UnitIsDead(unit) ? 1 : 0);
        ClairLog(text);
    }
}

const char* ClairStatusFor(int order) {
    return order > 0 ? g_clair_order_status : g_clair_status;
}

void ClairRemoveStatus(void* unit, int order) {
    const char* status = ClairStatusFor(order);
    if (!status[0]) {
        return;
    }
    const void* gon = g_clair_names[0] ? AbilityDefinitionGon(g_clair_names) : nullptr;
    void* node = gon ? GetGonFieldValue(gon, order > 0 ? "commanded_status" : "foreseen_status") : nullptr;
    RemoveStatusThroughChain(unit, GonNodeType(node) ? node : nullptr, status, unit);
}

void ClairEndLock(ClairLock& l) {
    void* unit = l.plan.unit;
    const int order = l.plan.order;
    const bool live = ClairPlanLive(l.plan);
    l = {};
    if (live) {
        ClairRemoveStatus(unit, order);
    }
}

void ClairDrawPlan(const ClairPlan& p) {
    void* brain = ClairBrain(p.unit);
    void* tactics = ClairTactics(p.unit);
    if (!g_clair_draw || !brain || !tactics) {
        return;
    }
    const std::uint64_t here = ClairTileOf(p.unit);
    for (int i = 0; i < p.count; ++i) {
        const ClairStep& step = p.steps[i];
        void* ability = ClairFindAbility(p.unit, step.id);
        if (!ability) {
            continue;
        }
        if (step.move) {
            g_clair_draw(brain, ability, step.target, step.facing, kClairDrawAim);
            continue;
        }
        const bool away = p.pivot != here;
        if (away) {
            ClairMoveTo(tactics, p.pivot);
        }
        g_clair_draw(brain, ability, step.target, step.facing, kClairDrawDanger);
        if (away) {
            ClairMoveTo(tactics, here);
        }
    }
}

void* ClairHoveredUnit(void* input) {
    void* hovered = nullptr;
    if (!input || !ReadAt(input, kClairHovered, &hovered) || !hovered) {
        return nullptr;
    }
    void* character = nullptr;
    if (!FindCharacterTacticsObject(hovered) && ReadTacticsObjectCharacter(hovered, &character) && character) {
        return character;
    }
    return hovered;
}

bool ClairSpellPicked(void* clairvoyant) {
    void* brain = ClairBrain(clairvoyant);
    void* picked = nullptr;
    return brain && IsReadableAddress(static_cast<char*>(brain) + kClairPlayerBrainSelected, sizeof(void*)) &&
           ReadAt(brain, kClairPlayerBrainSelected, &picked) && picked;
}

void ClairLockUnit(void* clairvoyant, const ClairPlan& plan) {
    ClairLock* slot = nullptr;
    for (ClairLock& l : g_clair_locks) {
        if (!ClairPlanLive(l.plan)) {
            slot = &l;
            break;
        }
    }
    if (!slot) {
        return;
    }
    *slot = {};
    slot->plan = plan;
    g_clair_used_serial = g_clair_turn_serial;
    if (ClairStatusFor(plan.order)[0]) {
        DispatchStatusThroughChain(plan.unit, ClairStatusFor(plan.order), 1, clairvoyant);
    }
    if (g_clair_face_saved_unit == clairvoyant && ReadCharacterGeneration(clairvoyant, &g_clair_face_generation)) {
        g_clair_face_unit = clairvoyant;
        g_clair_face_packed = g_clair_face_saved;
        g_clair_face_until = 0;
    }
    char text[200];
    BoardPosition a{}, b{};
    ReadBoardPosition(plan.steps[0].target, &a);
    ReadBoardPosition(plan.count > 1 ? plan.steps[1].target : 0, &b);
    wsprintfA(text, "clairvoyant: locked %p: %d step(s): %s%s (%d,%d) then %s (%d,%d)", plan.unit, plan.count,
              plan.steps[0].move ? "walk " : "", plan.steps[0].id, a.x, a.y, plan.count > 1 ? plan.steps[1].id : "-",
              b.x, b.y);
    ClairLog(text);
}

bool ClairMouseTile(void* reference, BoardPosition* out) {
    HWND window = GetActiveWindow();
    RECT rc = {};
    POINT mouse = {};
    if (!window || !GetClientRect(window, &rc) || !GetCursorPos(&mouse) || !ScreenToClient(window, &mouse)) {
        return false;
    }
    ForecastCam cam = {};
    if (!ForecastReadCam(reference, rc.right - rc.left, rc.bottom - rc.top, &cam)) {
        return false;
    }
    const float mx = static_cast<float>(mouse.x), my = static_cast<float>(mouse.y);
    for (int y = 0; y < cam.gh; ++y) {
        for (int x = 0; x < cam.gw; ++x) {
            const BoardPosition t{x, y};
            float xs[4], ys[4];
            if (ForecastTileCorners(cam, t, xs, ys) && ForecastPointInQuad(mx, my, xs, ys)) {
                *out = t;
                return true;
            }
        }
    }
    return false;
}

constexpr int kCharacterUnitTypeOffset = 0xCF4;
bool ClairUnitIsBoss(void* unit) {
    int type = 0;
    return unit && ReadAt(unit, kCharacterUnitTypeOffset, &type) && type == 2;
}

int ClairOrderTier(void* clairvoyant) {
    int level = 0;
    return g_clair_order_passive[0] && CharacterHasPassive(clairvoyant, g_clair_order_passive, &level) ? level : 0;
}

void ClairDrawFrom(void* unit, void* ability, std::uint64_t from, std::uint64_t target, int mode,
                   std::uint64_t facing_packed = 0) {
    void* brain = ClairBrain(unit);
    void* tactics = ClairTactics(unit);
    if (!g_clair_draw || !brain || !tactics || !ability) {
        return;
    }
    const std::uint64_t here = ClairTileOf(unit);
    BoardPosition a{}, b{};
    ReadBoardPosition(from ? from : here, &a);
    ReadBoardPosition(target, &b);
    BoardPosition facing{};
    if ((b.x - a.x < 0 ? a.x - b.x : b.x - a.x) >= (b.y - a.y < 0 ? a.y - b.y : b.y - a.y)) {
        facing.x = b.x < a.x ? -1 : 1;
    } else {
        facing.y = b.y < a.y ? -1 : 1;
    }
    const bool away = from && from != here;
    if (away) {
        ClairMoveTo(tactics, from);
    }
    g_clair_draw(brain, ability, target, facing_packed ? facing_packed : PackBoardPosition(facing), mode);
    if (away) {
        ClairMoveTo(tactics, here);
    }
}

void ClairOrderUnit(void* clairvoyant, void* enemy, int order, std::uint64_t walk, std::uint64_t attack) {
    ClairPlan plan = {};
    plan.unit = enemy;
    plan.battle = ReadBattleKey(enemy);
    if (!ReadCharacterGeneration(enemy, &plan.generation)) {
        return;
    }
    plan.origin = plan.pivot = ClairTileOf(enemy);
    plan.order = order;
    plan.order_walk = walk;
    plan.order_attack = attack;
    ClairLockUnit(clairvoyant, plan);
}

bool ClairClassNameHas(const void* object, const char* part) {
    void* const* vtable = nullptr;
    if (!object || !ReadAt(object, 0, &vtable) || !vtable || !IsReadableAddress(vtable - 1, sizeof(void*))) {
        return false;
    }
    const unsigned char* locator = static_cast<const unsigned char*>(vtable[-1]);
    if (!locator || !IsReadableAddress(locator, 0x18)) {
        return false;
    }
    const std::uint32_t type_rva = *reinterpret_cast<const std::uint32_t*>(locator + 0x0C);
    const std::uint32_t self_rva = *reinterpret_cast<const std::uint32_t*>(locator + 0x14);
    const char* name = reinterpret_cast<const char*>(reinterpret_cast<std::uintptr_t>(locator) - self_rva + type_rva + 0x10);
    constexpr int kMax = 96;
    if (!IsReadableAddress(name, kMax)) {
        return false;
    }
    for (int i = 0; i < kMax && name[i]; ++i) {
        int k = 0;
        while (part[k] && i + k < kMax && name[i + k] == part[k]) {
            ++k;
        }
        if (!part[k]) {
            return true;
        }
    }
    return false;
}

std::uint64_t ClairDashStop(void* unit, std::uint64_t from, const BoardPosition& dir, int range, bool past_units) {
    BoardPosition at{};
    int width = 0, height = 0;
    if (!ReadBoardPosition(from, &at) || !ReadTacticsGridSize(unit, &width, &height)) {
        return from;
    }
    BoardPosition stop = at;
    for (int step = 1; step <= range; ++step) {
        const BoardPosition next{at.x + dir.x * step, at.y + dir.y * step};
        if (next.x < 0 || next.y < 0 || next.x >= width || next.y >= height) {
            break;
        }
        void* blocker = FindBlockerAtPosition(unit, next);
        if (blocker && blocker != unit) {
            int kind = 0;
            ReadAt(blocker, 0xCF4, &kind);
            if (!past_units || kind == 4) {
                break;
            }
            continue;
        }
        stop = next;
    }
    return PackBoardPosition(stop);
}

void* ClairAbilityForTile(void* unit, std::uint64_t from, std::uint64_t tile, bool check_use, std::uint64_t* target,
                          std::uint64_t* facing) {
    BoardPosition a{}, t{};
    if (!ReadBoardPosition(from, &a) || !ReadBoardPosition(tile, &t)) {
        return nullptr;
    }
    void* list[kMaxClairAbilities] = {};
    int n = 0;
    void* basic = nullptr;
    if (ReadAt(unit, 0xD8, &basic) && basic) {
        list[n++] = basic;
    }
    void** spells = nullptr;
    std::uint32_t count = 0;
    if (ReadAt(unit, 0xF0, &spells) && ReadAt(unit, 0xEC, &count) && spells && count < 64 &&
        IsReadableAddress(spells, count * sizeof(void*))) {
        for (std::uint32_t i = 0; i < count && n < kMaxClairAbilities; ++i) {
            if (spells[i] && spells[i] != basic) {
                list[n++] = spells[i];
            }
        }
    }
    const int dx = t.x - a.x, dy = t.y - a.y;
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    for (int i = 0; i < n; ++i) {
        void* ab = list[i];
        int mode = 0, lo = 0, hi = 0, area = 0;
        if (!ReadAt(ab, kAbilityTargetModeOffset, &mode) || !ReadAt(ab, 0xD8, &lo) || !ReadAt(ab, 0xDC, &hi) ||
            !ReadAt(ab, 0xFC, &area) || ClairIsMove(unit, ab) || (check_use && !ClairCanUse(ab))) {
            continue;
        }
        BoardPosition dir{dx == 0 ? 0 : (dx < 0 ? -1 : 1), dy == 0 ? 0 : (dy < 0 ? -1 : 1)};
        if (mode == 0) {
            const int d = ax + ay;
            if (d < lo || d > hi) {
                continue;
            }
            *target = tile;
            if (ax >= ay) {
                dir.y = 0;
            } else {
                dir.x = 0;
            }
            *facing = PackBoardPosition(dir);
            return ab;
        }
        if (mode == 1 || mode == 2) {
            const bool straight = (dx == 0) != (dy == 0);
            const bool diagonal = mode == 2 && ax == ay && ax > 0;
            const bool dash = ClairClassNameHas(ab, "Dash");
            const bool line = ClairClassNameHas(ab, "StraightShot") || ClairClassNameHas(ab, "Laser");
            const int reach = dash ? (hi >= 1 && hi <= 30 ? hi : 10) : line ? 30 : (area > 1 ? area : 1);
            const int d = ax > ay ? ax : ay;
            if ((!straight && !diagonal) || d < 1 || d > reach) {
                continue;
            }
            *target = dash ? ClairDashStop(unit, from, dir, reach,
                                           ClairClassNameHas(ab, "Trample") || ClairClassNameHas(ab, "Pierce"))
                           : from;
            *facing = PackBoardPosition(dir);
            return ab;
        }
    }
    return nullptr;
}

bool ClairPickStep(void* clairvoyant, bool pressed) {
    ClairPick& p = g_clair_order_pick;
    if (!p.enemy) {
        return false;
    }
    const bool right = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    const bool right_pressed = right && !p.right_was_down;
    p.right_was_down = right;
    if (right_pressed || !CharacterGenerationIs(p.enemy, p.generation) || UnitIsDead(p.enemy)) {
        p = {};
        ClairLog("clairvoyant: the order was dropped");
        return true;
    }
    BoardPosition tile{};
    if (!ClairMouseTile(clairvoyant, &tile)) {
        return true;
    }
    const std::uint64_t packed = PackBoardPosition(tile);
    void* move = nullptr;
    ReadAt(p.enemy, kClairMoveAbility, &move);
    g_clair_aim_tile = tile;
    g_clair_aim_tick = GetTickCount64();
    g_clair_aim_has_walk = p.stage == 2 && p.walk != 0;
    if (g_clair_aim_has_walk) {
        ReadBoardPosition(p.walk, &g_clair_aim_walk);
    }
    if (p.stage == 1) {
        g_clair_aim_ok = true;
        ClairDrawFrom(p.enemy, move, 0, packed, kClairDrawAim);
        if (pressed) {
            p.walk = packed;
            p.stage = 2;
        }
    } else {
        std::uint64_t aim = 0, facing = 0;
        const std::uint64_t from = p.walk ? p.walk : ClairTileOf(p.enemy);
        void* use = ClairAbilityForTile(p.enemy, from, packed, false, &aim, &facing);
        g_clair_aim_ok = use != nullptr;
        if (use) {
            ClairDrawFrom(p.enemy, use, p.walk, aim, kClairDrawDanger, facing);
        }
        if (pressed) {
            ClairOrderUnit(clairvoyant, p.enemy, p.order, p.walk, packed);
            ClairLog(p.order == 2 ? "clairvoyant: an enemy got a walk + attack order"
                                  : "clairvoyant: an enemy got an attack order (no walking)");
            p = {};
        }
    }
    return true;
}

void ClairAfterInput(void* input) {
    if (!g_clair_on) {
        return;
    }
    ProfileScope profile_scope(kProfClairHover);
    if (g_clair_face_unit) {
        const ULONGLONG now = GetTickCount64();
        const char* c = static_cast<const char*>(g_clair_face_unit);
        if (!CharacterGenerationIs(g_clair_face_unit, g_clair_face_generation) ||
            (g_clair_face_until && now >= g_clair_face_until) ||
            !IsReadableAddress(c + kCharacterFacingOffset, 0x10)) {
            g_clair_face_unit = nullptr;
        } else {
            if (!g_clair_face_until && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) {
                g_clair_face_until = now + 600;
            }
            if (g_character_face &&
                (*reinterpret_cast<const std::uint64_t*>(c + kCharacterFacingOffset) != g_clair_face_packed ||
                 *reinterpret_cast<const std::uint64_t*>(c + kClairFacingTarget) != g_clair_face_packed)) {
                g_character_face(g_clair_face_unit, g_clair_face_packed, 0, 0);
            }
        }
    }
    void* clairvoyant = g_panel_turn_unit;
    if (!clairvoyant || clairvoyant != g_clair_turn_unit || !TacticalViewHeld()) {
        g_clair_mouse_was_down = true;
        return;
    }
    const bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    const bool pressed = down && !g_clair_mouse_was_down;
    g_clair_mouse_was_down = down;
    if (!down && IsReadableAddress(static_cast<char*>(clairvoyant) + kCharacterFacingOffset, sizeof(std::uint64_t))) {
        g_clair_face_saved = *reinterpret_cast<std::uint64_t*>(static_cast<char*>(clairvoyant) + kCharacterFacingOffset);
        g_clair_face_saved_unit = clairvoyant;
    }
    if (ClairPickStep(clairvoyant, pressed)) {
        return;
    }
    void* hovered = ClairHoveredUnit(input);
    if (!ClairEnemy(clairvoyant, hovered)) {
        return;
    }
    if (ClairLock* lock = ClairLockOf(hovered)) {
        if (lock->plan.order == 0) {
            ClairDrawPlan(lock->plan);
        } else if (lock->plan.order == 2 || lock->plan.order == 3) {
            void* move = nullptr;
            void* attack = nullptr;
            ReadAt(hovered, kClairMoveAbility, &move);
            ReadAt(hovered, 0xD8, &attack);
            if (lock->plan.order == 2) {
                ClairDrawFrom(hovered, move, 0, lock->plan.order_walk, kClairDrawAim);
            }
            const std::uint64_t from = lock->plan.order == 2 ? lock->plan.order_walk : ClairTileOf(hovered);
            std::uint64_t aim = 0, facing = 0;
            if (void* use = ClairAbilityForTile(hovered, from, lock->plan.order_attack, false, &aim, &facing)) {
                ClairDrawFrom(hovered, use, lock->plan.order == 2 ? lock->plan.order_walk : 0, aim, kClairDrawDanger,
                              facing);
            }
            (void)attack;
        }
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (g_clair_hover_unit != hovered || g_clair_hover_version != g_clair_version) {
        ClairCachedPlan* cached = nullptr;
        for (ClairCachedPlan& c : g_clair_cache) {
            if (c.unit == hovered && c.version == g_clair_version) {
                cached = &c;
                break;
            }
        }
        if (cached) {
            g_clair_hover = cached->plan;
            g_clair_hover_unit = hovered;
            g_clair_hover_version = g_clair_version;
        } else if (g_clair_hover_unit != hovered || now - g_clair_hover_tick > 150) {
            ClairComputePlan(hovered, &g_clair_hover);
            ClairCachedPlan& c = g_clair_cache[g_clair_cache_next];
            g_clair_cache_next = (g_clair_cache_next + 1) % kMaxClairCache;
            c = {hovered, g_clair_version, g_clair_hover};
            g_clair_hover_tick = now;
            g_clair_hover_unit = hovered;
            g_clair_hover_version = g_clair_version;
        }
    }
    if (!ClairPlanLive(g_clair_hover)) {
        return;
    }
    ClairDrawPlan(g_clair_hover);
    if (pressed && g_clair_used_serial != g_clair_turn_serial && !ClairSpellPicked(clairvoyant) &&
        GetActiveWindow()) {
        const int tier = ClairUnitIsBoss(hovered) ? 0 : ClairOrderTier(clairvoyant);
        if (tier >= 1) {
            g_clair_order_pick = {};
            g_clair_order_pick.enemy = hovered;
            g_clair_order_pick.order = tier >= 2 ? 2 : 3;
            g_clair_order_pick.stage = tier >= 2 ? 1 : 2;
            g_clair_order_pick.right_was_down = true;
            if (!ReadCharacterGeneration(hovered, &g_clair_order_pick.generation)) {
                g_clair_order_pick = {};
            }
            ClairLog(tier >= 2 ? "clairvoyant: picking an order: its walk tile, then its attack tile"
                               : "clairvoyant: picking an order: its attack tile");
        } else {
            ClairLockUnit(clairvoyant, g_clair_hover);
        }
    }
}

bool ClairAimMarkVisible() {
    return g_clair_order_pick.enemy && g_clair_turn_unit && TacticalViewHeld() &&
           GetTickCount64() - g_clair_aim_tick < 250;
}

void ClairMarkTile(const ForecastCam& cam, const BoardPosition& t, OverlayColor fill, OverlayColor edge, float line,
                   bool cross) {
    float xs[4], ys[4];
    if (t.x < 0 || t.y < 0 || t.x >= cam.gw || t.y >= cam.gh || !ForecastTileCorners(cam, t, xs, ys)) {
        return;
    }
    OverlayTriangle(xs[0], ys[0], fill, xs[1], ys[1], fill, xs[2], ys[2], fill);
    OverlayTriangle(xs[0], ys[0], fill, xs[2], ys[2], fill, xs[3], ys[3], fill);
    for (int k = 0; k < 4; ++k) {
        OverlayLine(xs[k], ys[k], xs[(k + 1) % 4], ys[(k + 1) % 4], line, edge);
    }
    if (cross) {
        const float mx[4] = {(xs[0] + xs[1]) / 2, (xs[1] + xs[2]) / 2, (xs[2] + xs[3]) / 2, (xs[3] + xs[0]) / 2};
        const float my[4] = {(ys[0] + ys[1]) / 2, (ys[1] + ys[2]) / 2, (ys[2] + ys[3]) / 2, (ys[3] + ys[0]) / 2};
        OverlayLine(mx[0], my[0], mx[2], my[2], line, edge);
        OverlayLine(mx[1], my[1], mx[3], my[3], line, edge);
    }
}

void DrawClairAimMark(int width, int height) {
    ForecastCam cam = {};
    if (!ForecastReadCam(g_clair_turn_unit, width, height, &cam) || !BeginShaderLayer(width, height)) {
        return;
    }
    const float line = height / 400.0f;
    if (g_clair_aim_has_walk) {
        ClairMarkTile(cam, g_clair_aim_walk, {0.35f, 0.7f, 1.0f, 0.22f}, {0.45f, 0.8f, 1.0f, 0.85f}, line, false);
    }
    const OverlayColor fill = g_clair_aim_ok ? OverlayColor{1.0f, 0.25f, 0.2f, 0.25f} : OverlayColor{0.6f, 0.6f, 0.6f, 0.2f};
    const OverlayColor edge = g_clair_aim_ok ? OverlayColor{1.0f, 0.35f, 0.3f, 0.95f} : OverlayColor{0.8f, 0.8f, 0.8f, 0.8f};
    ClairMarkTile(cam, g_clair_aim_tile, fill, edge, line, true);
    EndShaderLayer();
}

void ClairTurnBegin(void* unit) {
    if (!g_clair_on || !unit) {
        return;
    }
    ++g_clair_version;
    g_clair_hover_unit = nullptr;
    g_clair_turn_unit = ClairIsClairvoyant(unit) ? unit : nullptr;
    if (g_clair_turn_unit) {
        ++g_clair_turn_serial;
    }
    if (ClairLock* lock = ClairLockOf(unit)) {
        lock->active = true;
        lock->done[0] = lock->done[1] = false;
        lock->decided = lock->noted = lock->rescued = false;
        ClairLogUnit("a locked unit's turn starts", unit);
    } else {
        ClairLogDeadLock(unit);
    }
}

void ClairDropStrayStatuses(void* reference) {
    constexpr int kMaxUnits = 192;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    for (int order = 0; order <= 1; ++order) {
        const char* status = ClairStatusFor(order);
        if (!status[0]) {
            continue;
        }
        for (int i = 0; i < n; ++i) {
            int stacks = 0;
            if (units[i] && !UnitIsDead(units[i]) && ReadLiveStatusStacksByName(units[i], status, &stacks) &&
                stacks > 0 && !ClairLockOf(units[i])) {
                ClairLogDeadLock(units[i]);
                ClairLogUnit("a Foreseen / Commanded status with no live lock comes off", units[i]);
                ClairRemoveStatus(units[i], order);
            }
        }
    }
}

void ClairTurnEnd(void* unit) {
    if (!g_clair_on || !unit) {
        return;
    }
    ++g_clair_version;
    if (g_clair_turn_unit == unit) {
        g_clair_turn_unit = nullptr;
        g_clair_order_pick = {};
    }
    if (ClairLock* lock = ClairLockOf(unit)) {
        if (lock->active) {
            ClairLogUnit("a locked unit's turn ends", unit);
            ClairEndLock(*lock);
        }
    }
    ClairDropStrayStatuses(unit);
}

void ClairOnTrigger() {
    ++g_clair_version;
}

bool ClairShiftedAim(const BoardPosition& here, const BoardPosition& planned, const BoardPosition& aim, int width,
                     int height, BoardPosition* out) {
    BoardPosition a{aim.x + here.x - planned.x, aim.y + here.y - planned.y};
    if (a.x < 0 || a.y < 0 || a.x >= width || a.y >= height) {
        return false;
    }
    *out = a;
    return true;
}

bool ClairFillStep(void* unit, ClairLock& l, int i, unsigned char* out) {
    const ClairStep& step = l.plan.steps[i];
    void* ability = ClairFindAbility(unit, step.id);
    if (!ability) {
        ClairLog("clairvoyant: step skipped, the unit has no such ability now");
        return false;
    }
    std::uint64_t target = step.target;
    if (step.move) {
        if (g_clair_refresh) {
            g_clair_refresh(unit, ability, 1);
        }
        if (!ClairCanUse(ability)) {
            ClairLog("clairvoyant: walk skipped, its move can't be used now");
            return false;
        }
        const char* list = static_cast<const char*>(ability) + kAbilityTargetListOffset;
        BoardPosition want{};
        ReadBoardPosition(step.target, &want);
        bool found = false;
        bool listed = false;
        int best = 1 << 30;
        if (IsReadableAddress(list, 0x10)) {
            const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(list + 4);
            const std::uint64_t* tiles = *reinterpret_cast<const std::uint64_t* const*>(list + 8);
            if (tiles && count > 0 && count < 64 * 64 && IsReadableAddress(tiles, count * sizeof(std::uint64_t))) {
                listed = true;
                for (std::uint32_t k = 0; k < count; ++k) {
                    BoardPosition at{};
                    if (!ReadBoardPosition(tiles[k], &at)) {
                        continue;
                    }
                    const int d = (at.x > want.x ? at.x - want.x : want.x - at.x) +
                                  (at.y > want.y ? at.y - want.y : want.y - at.y);
                    if (d < best) {
                        best = d;
                        target = tiles[k];
                        found = true;
                    }
                }
            }
        }
        if (!found && listed) {
            ClairLog("clairvoyant: walk skipped, no tile it can reach");
            return false;
        }
        if (!listed) {
            ClairLog("clairvoyant: walk: no reachable-tile list, it tries the planned tile");
        }
    } else {
        if (!ClairCanUse(ability)) {
            ClairLog("clairvoyant: ability skipped, it can't be used now");
            return false;
        }
        BoardPosition here{}, planned{}, aim{};
        if (ReadBoardPosition(ClairTileOf(unit), &here) && ReadBoardPosition(l.plan.pivot, &planned) &&
            ReadBoardPosition(step.target, &aim)) {
            int width = 0, height = 0;
            BoardPosition shifted{};
            if (!ReadTacticsGridSize(unit, &width, &height) ||
                !ClairShiftedAim(here, planned, aim, width, height, &shifted)) {
                ClairLog("clairvoyant: ability skipped, its shifted tile is off the board");
                return false;
            }
            target = PackBoardPosition(shifted);
        }
    }
    for (int k = 0; k < 0x88; ++k) {
        out[k] = 0;
    }
    *reinterpret_cast<int*>(out) = 2;
    *reinterpret_cast<void**>(out + 0x08) = ability;
    *reinterpret_cast<std::uint64_t*>(out + 0x10) = target;
    *reinterpret_cast<std::uint64_t*>(out + 0x18) = step.facing;
    return true;
}

void ClairEndTurnAction(unsigned char* out) {
    for (int k = 0; k < 0x88; ++k) {
        out[k] = 0;
    }
    *reinterpret_cast<int*>(out) = 3;
}

void* ClairOrderDecide(void* brain, void* unit, ClairLock& l, unsigned char* out, void* a3, void* a4) {
    BrainDecideFn original = g_original_generic_decide;
    if (l.plan.order == 2 && !l.walked) {
        l.walked = true;
        void* move = nullptr;
        ReadAt(unit, kClairMoveAbility, &move);
        if (move && ClairCanUse(move) && l.plan.order_walk != ClairTileOf(unit)) {
            BoardPosition a{}, b{};
            ReadBoardPosition(ClairTileOf(unit), &a);
            ReadBoardPosition(l.plan.order_walk, &b);
            BoardPosition facing{};
            if ((b.x - a.x < 0 ? a.x - b.x : b.x - a.x) >= (b.y - a.y < 0 ? a.y - b.y : b.y - a.y)) {
                facing.x = b.x < a.x ? -1 : 1;
            } else {
                facing.y = b.y < a.y ? -1 : 1;
            }
            for (int k = 0; k < 0x88; ++k) {
                out[k] = 0;
            }
            *reinterpret_cast<int*>(out) = 2;
            *reinterpret_cast<void**>(out + 0x08) = move;
            *reinterpret_cast<std::uint64_t*>(out + 0x10) = l.plan.order_walk;
            *reinterpret_cast<std::uint64_t*>(out + 0x18) = PackBoardPosition(facing);
            ClairLogUnit("an ordered enemy walks to its tile", unit);
            return out;
        }
    }
    const bool aimed = l.plan.order == 2 || l.plan.order == 3;
    if (aimed && l.attacked) {
        ClairEndTurnAction(out);
        ClairLogUnit("an ordered enemy's order is done, its turn ends", unit);
        return out;
    }
    if (IsWritableAddress(static_cast<char*>(unit) + kClairMovePoints, sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(unit) + kClairMovePoints) = 0;
    }
    if (aimed) {
        g_clair_order_unit = unit;
        g_clair_order_tile = l.plan.order_attack;
    }
    if (original) {
        original(brain, out, a3, a4);
    }
    g_clair_order_unit = nullptr;
    void* ability = *reinterpret_cast<void**>(out + 0x08);
    const int type = *reinterpret_cast<int*>(out);
    if (type == 2 && ability && ClairIsMove(unit, ability)) {
        ClairEndTurnAction(out);
        ClairLogUnit("a held / ordered enemy wanted to move: its turn ends", unit);
        return out;
    }
    if (aimed && type == 2 && ability) {
        BoardPosition aim{}, want{};
        ReadBoardPosition(*reinterpret_cast<std::uint64_t*>(out + 0x10), &aim);
        ReadBoardPosition(l.plan.order_attack, &want);
        int area = 0;
        ReadAt(ability, 0xFC, &area);
        const int d = (aim.x > want.x ? aim.x - want.x : want.x - aim.x) + (aim.y > want.y ? aim.y - want.y : want.y - aim.y);
        if (d <= (area > 0 ? area : 0)) {
            l.attacked = true;
            ClairLogUnit("an ordered enemy uses its pick on its tile", unit);
            return out;
        }
    }
    if (aimed) {
        std::uint64_t aim = 0, facing = 0;
        void* use = ClairAbilityForTile(unit, ClairTileOf(unit), l.plan.order_attack, true, &aim, &facing);
        l.attacked = true;
        if (!use) {
            ClairEndTurnAction(out);
            ClairLogUnit("an ordered enemy has nothing that reaches its tile: its turn ends", unit);
            return out;
        }
        for (int k = 0; k < 0x88; ++k) {
            out[k] = 0;
        }
        *reinterpret_cast<int*>(out) = 2;
        *reinterpret_cast<void**>(out + 0x08) = use;
        *reinterpret_cast<std::uint64_t*>(out + 0x10) = aim;
        *reinterpret_cast<std::uint64_t*>(out + 0x18) = facing;
        ClairLogUnit("an ordered enemy hits its tile (nothing there for its AI)", unit);
    }
    return out;
}

double ClairOrderScore(void* decider, void* touched, double score) {
    if (!g_clair_order_unit || decider != g_clair_order_unit || !touched) {
        return score;
    }
    BoardPosition tile{};
    ReadBoardPosition(g_clair_order_tile, &tile);
    void* there = FindCharacterAtPosition(decider, tile);
    return touched == there ? score + 1000.0 : score - 1000.0;
}

void* ClairLockedDecide(void* brain, void* unit, ClairLock& lock, unsigned char* out, void* a3, void* a4) {
    if (lock.plan.order > 0 && lock.plan.order != kClairLaserOrder) {
        return ClairOrderDecide(brain, unit, lock, out, a3, a4);
    }
    for (int i = 0; i < lock.plan.count; ++i) {
        if (lock.done[i]) {
            continue;
        }
        lock.done[i] = true;
        if (ClairFillStep(unit, lock, i, out)) {
            ClairLog(lock.plan.steps[i].move ? "clairvoyant: a locked enemy walks its foreseen walk"
                                             : "clairvoyant: a locked enemy uses its foreseen ability");
            return out;
        }
    }
    ClairEndTurnAction(out);
    ClairLogUnit("decide: the plan is done, its turn ends", unit);
    return out;
}

volatile LONG g_logged_clair_decide = 0;
void* __fastcall Hook_ClairGenericDecide(void* brain, void* out, void* a3, void* a4) {
    BrainDecideFn original = g_original_generic_decide;
    if (g_clair_on && !g_clair_previewing) {
        LogOnce(&g_logged_clair_decide, kOwner, "clairvoyant: GenericBrain decide reached (a unit's own turn)");
    }
    void* unit = nullptr;
    if (g_clair_on && brain && out && IsReadableAddress(static_cast<char*>(brain) + 0x38, sizeof(void*))) {
        unit = *reinterpret_cast<void**>(static_cast<char*>(brain) + 0x38);
    }
    ClairLock* lock = unit ? ClairLockOf(unit) : nullptr;
    if (lock && !lock->active) {
        ClairLogUnit("decide: a locked unit decides but its locked turn isn't on", unit);
    }
    if (lock && lock->active && IsWritableAddress(out, 0x88)) {
        lock->decided = true;
        return ClairLockedDecide(brain, unit, *lock, static_cast<unsigned char*>(out), a3, a4);
    }
    return original ? original(brain, out, a3, a4) : out;
}

int ClairBrainUpdateBefore(void* brain) {
    if (!g_clair_on || !brain || !IsReadableAddress(static_cast<char*>(brain) + kClairBrainPending, sizeof(int))) {
        return -1;
    }
    return *reinterpret_cast<int*>(static_cast<char*>(brain) + kClairBrainPending);
}

void ClairBrainUpdateAfter(void* brain, void* out, int pending) {
    void* unit = nullptr;
    if (!g_clair_on || g_clair_previewing || !brain || !out || !IsWritableAddress(out, 0x88) ||
        !ReadAt(brain, 0x38, &unit) || !unit) {
        return;
    }
    ClairLock* lock = ClairLockOf(unit);
    if (!lock || !lock->active) {
        return;
    }
    unsigned char* action = static_cast<unsigned char*>(out);
    const int type = *reinterpret_cast<int*>(action);
    if (type >= 2 && !lock->noted) {
        lock->noted = true;
        char text[200];
        wsprintfA(text, "clairvoyant: brain update of a locked unit: waiting %d, result %d, decide asked %d (unit %p)",
                  pending, type, lock->decided ? 1 : 0, unit);
        ClairLog(text);
    }
    if (type != 3 || lock->decided || lock->rescued) {
        return;
    }
    lock->rescued = true;
    ClairLogUnit("the game ended a locked unit's turn without asking its AI: the lock decides", unit);
    ClairLockedDecide(brain, unit, *lock, action, nullptr, nullptr);
}

void InstallClairvoyantHooks(MewjectorApi& api, std::uintptr_t game_base) {
    if (!PrologueMatches(game_base, kGenericBrainDecideRva, kExpectedGenericBrainDecidePrologue,
                         sizeof(kExpectedGenericBrainDecidePrologue)) ||
        !PrologueMatches(game_base, kBrainAiDecideRva, kExpectedBrainAiDecidePrologue,
                         sizeof(kExpectedBrainAiDecidePrologue))) {
        Log(kOwner, "clairvoyant: brain bytes did not match; off");
        return;
    }
    g_clair_pick = reinterpret_cast<BrainDecideFn>(game_base + kBrainAiDecideRva);
    if (PrologueMatches(game_base, kCharacterRefreshRva, kExpectedCharacterRefreshPrologue,
                        sizeof(kExpectedCharacterRefreshPrologue)) ||
        IsMewjectorHookEntry(game_base, kCharacterRefreshRva)) {
        g_clair_refresh = reinterpret_cast<CharacterRefreshFn>(game_base + kCharacterRefreshRva);
    }
    if (PrologueMatches(game_base, kBrainDrawAbilityAoeRva, kExpectedDrawAbilityAoePrologue,
                        sizeof(kExpectedDrawAbilityAoePrologue)) ||
        IsMewjectorHookEntry(game_base, kBrainDrawAbilityAoeRva)) {
        g_clair_draw = reinterpret_cast<DrawAbilityAoeCallFn>(game_base + kBrainDrawAbilityAoeRva);
    }
    if (!g_character_face && PrologueMatches(game_base, kCharacterFaceRva, kExpectedCharacterFacePrologue,
                                             sizeof(kExpectedCharacterFacePrologue))) {
        g_character_face = reinterpret_cast<CharacterFaceFn>(game_base + kCharacterFaceRva);
    }
    void* orig = nullptr;
    if (api.install_hook(kGenericBrainDecideRva, 0, reinterpret_cast<void*>(&Hook_ClairGenericDecide), &orig, 30,
                         kOwner) &&
        orig && IsExecutableAddress(orig, 16)) {
        g_original_generic_decide = reinterpret_cast<BrainDecideFn>(orig);
        Log(kOwner, "clairvoyant: GenericBrain decide hook in");
    } else {
        Log(kOwner, "clairvoyant: GenericBrain decide hook could not go in; locks do nothing");
    }
}
