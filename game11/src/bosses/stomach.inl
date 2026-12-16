constexpr int kMaxStomachRules = 2;
constexpr int kMaxStomachSpots = 8;
constexpr int kMaxStomachParked = 160;
constexpr int kMaxStomachUnits = 256;
constexpr int kMaxStomachFileUnits = 48;
constexpr int kMaxStomachZones = 4;
constexpr int kMaxStomachZoneTiles = 64;

struct StomachZone {
    char name[16];
    int tile_count;
    signed char tiles[kMaxStomachZoneTiles][2];
};
constexpr std::uint32_t kOffMapTileRva = 0xEFAB30;
constexpr int kLaunchOffScreenComponentId = 0x4B4;
constexpr std::uint32_t kLaunchLandRva = 0x18E390;
constexpr int kLaunchStacksOffset = 0x5C;
const unsigned char kExpectedLaunchLandPrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
                                                     0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55};
using LaunchLandFn = void(__fastcall*)(void* status);

struct StomachRule {
    char tag[kIdBufSize];
    int outside;
    int inside;
    int black_ms;
    char hook[kSceneNameBuf];
    char eject[kSceneNameBuf];
    bool fall;
    char place[kMaxScenePlace][kSceneNameBuf];
    int place_count;
    int spot_count;
    signed char spots[kMaxStomachSpots][2];
    int unit_count;
    SceneUnit units[kMaxStomachFileUnits];
    int zone_count;
    StomachZone zones[kMaxStomachZones];
    char in[kSceneNameBuf];
    char out[kSceneNameBuf];
    char warns[kMaxScenePlace][kSceneNameBuf];
    int warn_count;
    char strikes[kMaxScenePlace][kSceneNameBuf];
    int strike_count;
};
StomachRule g_stomach_rules[kMaxStomachRules] = {};
int g_stomach_rule_count = 0;

struct StomachParked {
    void* unit;
    std::uint64_t generation;
    BoardPosition tile;
};

struct StomachFight {
    void* owner;
    std::uint64_t generation;
    void* battle;
    int rule;
    int phase_round;
    int next_round;
    bool inside;
    bool queued;
    void* turn_unit;
    BoardPosition owner_tile;
    int hook_count;
    int hook_next;
    StomachParked hooks[kMaxStomachUnits];
    int place_next;
    bool landing;
    int fall_count;
    StomachParked falls[kMaxStomachUnits];
    int settle;
    int attack_next;
    int warned;
    int swallowed_count;
    StomachParked swallowed[kMaxStomachUnits];
    int parked_count;
    StomachParked parked[kMaxStomachParked];
};
StomachFight g_stomach = {};
constexpr int kStomachSettlePasses = 4;

volatile LONG g_stomach_logs = 0;
volatile LONG g_logged_stomach_offmap = 0;
volatile LONG g_logged_stomach_full = 0;

void StomachLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_stomach_logs) <= 80) {
        Log(kOwner, text);
    }
}

void StomachParseLine(char** tokens, int count, StomachRule& r) {
    int x = 0, y = 0;
    if (count >= 3 && TextEquals(tokens[0], "cat") && r.spot_count < kMaxStomachSpots &&
        SceneInt(tokens[1], &x) && SceneInt(tokens[2], &y) && SceneTileOk(x, y)) {
        r.spots[r.spot_count][0] = static_cast<signed char>(x);
        r.spots[r.spot_count][1] = static_cast<signed char>(y);
        ++r.spot_count;
    } else if (count >= 4 && TextEquals(tokens[0], "unit") && r.unit_count < kMaxStomachFileUnits &&
               SceneInt(tokens[2], &x) && SceneInt(tokens[3], &y) && SceneTileOk(x, y)) {
        SceneUnit& u = r.units[r.unit_count++];
        u = {};
        CopyRuleText(u.id, sizeof(u.id), tokens[1]);
        u.x = static_cast<signed char>(x);
        u.y = static_cast<signed char>(y);
    } else if (count >= 3 && TextEquals(tokens[0], "zone") && r.zone_count < kMaxStomachZones) {
        StomachZone& z = r.zones[r.zone_count++];
        z = {};
        CopyRuleText(z.name, sizeof(z.name), tokens[1]);
        for (int t = 2; t < count && z.tile_count < kMaxStomachZoneTiles; ++t) {
            if (ScenePair(tokens[t], &x, &y) && SceneTileOk(x, y)) {
                z.tiles[z.tile_count][0] = static_cast<signed char>(x);
                z.tiles[z.tile_count][1] = static_cast<signed char>(y);
                ++z.tile_count;
            }
        }
    }
}

void LoadStomachFile(const char* name, StomachRule& r) {
    char path[MAX_PATH + 64];
    if (!BuildConfigPath(path, sizeof(path), name)) {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        Log(kOwner, "stomach: stomach file missing");
        return;
    }
    const DWORD size = GetFileSize(file, nullptr);
    if (size == 0 || size == INVALID_FILE_SIZE || size > 64u * 1024u) {
        CloseHandle(file);
        return;
    }
    char* buf = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size + 1));
    if (!buf) {
        CloseHandle(file);
        return;
    }
    DWORD read = 0;
    const BOOL ok = ReadFile(file, buf, size, &read, nullptr);
    CloseHandle(file);
    if (!ok) {
        HeapFree(GetProcessHeap(), 0, buf);
        return;
    }
    buf[read] = 0;
    char* line = buf;
    while (*line) {
        char* end = line;
        while (*end && *end != '\n' && *end != '\r') {
            ++end;
        }
        const char next = *end;
        *end = 0;
        char* tokens[kMaxStomachZoneTiles + 4];
        int count = 0;
        for (char* c = line; *c && *c != '#' && count < kMaxStomachZoneTiles + 4;) {
            while (*c == ' ' || *c == '\t') {
                ++c;
            }
            if (!*c || *c == '#') {
                break;
            }
            tokens[count++] = c;
            while (*c && *c != ' ' && *c != '\t' && *c != '#') {
                ++c;
            }
            if (*c == '#') {
                *c = 0;
                break;
            }
            if (*c) {
                *c++ = 0;
            }
        }
        StomachParseLine(tokens, count, r);
        line = next ? end + 1 : end;
    }
    HeapFree(GetProcessHeap(), 0, buf);
}

void BuildStomachRules() {
    g_stomach_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_stomach_rule_count < kMaxStomachRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "stomach") || !rule.passive[0]) {
            continue;
        }
        StomachRule& r = g_stomach_rules[g_stomach_rule_count];
        r = {};
        CopyRuleText(r.tag, sizeof(r.tag), rule.passive);
        char file[MAX_PATH] = {};
        if (!GetRuleArg(rule.args, "file", file, sizeof(file)) || !file[0]) {
            continue;
        }
        r.outside = RuleArgInt(rule.args, "outside", 2);
        r.inside = RuleArgInt(rule.args, "inside", 1);
        if (r.outside < 1) r.outside = 1;
        if (r.inside < 1) r.inside = 1;
        r.black_ms = RuleArgInt(rule.args, "black", 0);
        GetRuleArg(rule.args, "hook", r.hook, sizeof(r.hook));
        GetRuleArg(rule.args, "eject", r.eject, sizeof(r.eject));
        r.fall = RuleArgBool(rule.args, "fall", false);
        r.place_count = SceneRuleList(rule.args, "place", r.place);
        GetRuleArg(rule.args, "in", r.in, sizeof(r.in));
        GetRuleArg(rule.args, "out", r.out, sizeof(r.out));
        r.warn_count = SceneRuleList(rule.args, "warns", r.warns);
        r.strike_count = SceneRuleList(rule.args, "strikes", r.strikes);
        LoadStomachFile(file, r);
        char text[160];
        wsprintfA(text, "stomach ready: %s, %d round(s) out, %d in, %d cat spot(s), %d unit(s), %d zone(s)", r.tag,
                  r.outside, r.inside, r.spot_count, r.unit_count, r.zone_count);
        Log(kOwner, text);
        ++g_stomach_rule_count;
    }
}

std::uint64_t StomachOffMapTile() {
    static std::uint64_t tile = 0;
    if (tile) {
        return tile;
    }
    std::uint64_t value = 0;
    BoardPosition p{};
    if (g_game_base && ReadAt(reinterpret_cast<const void*>(g_game_base), kOffMapTileRva, &value) &&
        ReadBoardPosition(value, &p) && p.x < -100 && p.y < -100) {
        tile = value;
    } else {
        tile = PackBoardPosition(BoardPosition{-4000, -4000});
        LogOnce(&g_logged_stomach_offmap, kOwner, "stomach: the off-map tile read wrong; using -4000,-4000");
    }
    return tile;
}

bool StomachCatSide(void* unit) {
    int faction = -1;
    return ReadAt(unit, kCharacterFactionOffset, &faction) && faction == kSceneAllies;
}

bool StomachOwnerKnown() {
    return g_stomach.owner && CharacterGenerationIs(g_stomach.owner, g_stomach.generation) &&
           FindCharacterTacticsObject(g_stomach.owner) && ReadBattleKey(g_stomach.owner) == g_stomach.battle;
}

int StomachParkedIndex(void* unit) {
    for (int i = 0; i < g_stomach.parked_count; ++i) {
        if (g_stomach.parked[i].unit == unit) {
            return i;
        }
    }
    return -1;
}

bool StomachMove(void* unit, std::uint64_t tile, bool onto_board) {
    void* object = FindCharacterTacticsObject(unit);
    if (!object || !g_original_tactics_move) {
        return false;
    }
    g_original_tactics_move(object, tile, true, onto_board);
    return true;
}

bool StomachNearestFree(void* reference, int width, int height, const unsigned char* used,
                        const BoardPosition* anchors, int anchor_count, BoardPosition* out) {
    int best = 1 << 30;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (used[y * kSceneSide + x] || FindBlockerAtPosition(reference, BoardPosition{x, y})) {
                continue;
            }
            int d = 1 << 30;
            for (int a = 0; a < anchor_count; ++a) {
                const int da = (x > anchors[a].x ? x - anchors[a].x : anchors[a].x - x) +
                               (y > anchors[a].y ? y - anchors[a].y : anchors[a].y - y);
                if (da < d) d = da;
            }
            if (d < best) {
                best = d;
                *out = BoardPosition{x, y};
            }
        }
    }
    return best < (1 << 30);
}

void StomachPlaceCats(void* reference, void** cats, int count, const signed char (*spots)[2], int spot_count,
                      const BoardPosition* anchors, int anchor_count, int width, int height) {
    static unsigned char used[kSceneSide * kSceneSide];
    MemoryZeroBytes(used, sizeof(used));
    int spot = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < count; ++i) {
            if (UnitIsDead(cats[i]) != (pass == 1)) {
                continue;
            }
            BoardPosition to{-1, -1};
            while (spot < spot_count && to.x < 0) {
                const BoardPosition s{spots[spot][0], spots[spot][1]};
                ++spot;
                if (s.x < width && s.y < height && !used[s.y * kSceneSide + s.x] &&
                    !FindBlockerAtPosition(reference, s)) {
                    to = s;
                }
            }
            if (to.x < 0 && !StomachNearestFree(reference, width, height, used, anchors, anchor_count, &to)) {
                StomachLog("stomach: no free tile left; a cat stayed off the board");
                continue;
            }
            used[to.y * kSceneSide + to.x] = 1;
            StomachMove(cats[i], PackBoardPosition(to), true);
        }
    }
}

void* StomachBoardReference();

bool StomachBoardSize(int* width, int* height) {
    void* reference = g_stomach.inside ? StomachBoardReference()
                                       : (g_stomach.turn_unit ? g_stomach.turn_unit : g_stomach.owner);
    if (!ReadTacticsGridSize(reference, width, height)) {
        return false;
    }
    if (*width > kSceneSide) *width = kSceneSide;
    if (*height > kSceneSide) *height = kSceneSide;
    return true;
}

void RunStomachSettle(std::uintptr_t);
void RunStomachLock(std::uintptr_t);
void StomachAttackStep();

bool StomachHasUnitsOf(const StomachRule& r, const char* id) {
    for (int i = 0; i < r.unit_count; ++i) {
        if (TextEquals(r.units[i].id, id)) {
            return true;
        }
    }
    return false;
}

int StomachPlaceTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out, int capacity) {
    if (!k || !k->scene_place || !out || !g_stomach.inside || caster != g_stomach.owner || g_stomach.rule < 0 ||
        g_stomach.rule >= g_stomach_rule_count) {
        return 0;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    int count = 0;
    for (int i = 0; i < r.unit_count; ++i) {
        if (TextEquals(r.units[i].id, k->scene_place_object)) {
            SceneAddTile(out, capacity, &count, r.units[i].x, r.units[i].y);
        }
    }
    return count;
}

int StomachZoneTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out, int capacity) {
    if (!k || !k->stomach_zone[0] || !out || !g_stomach.inside || caster != g_stomach.owner || g_stomach.rule < 0 ||
        g_stomach.rule >= g_stomach_rule_count) {
        return 0;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    int count = 0;
    for (int z = 0; z < r.zone_count; ++z) {
        if (!TextEquals(r.zones[z].name, k->stomach_zone)) {
            continue;
        }
        for (int t = 0; t < r.zones[z].tile_count; ++t) {
            SceneAddTile(out, capacity, &count, r.zones[z].tiles[t][0], r.zones[z].tiles[t][1]);
        }
    }
    return count;
}

void RunStomachPlace(std::uintptr_t) {
    if (!StomachOwnerKnown() || !g_stomach.inside) {
        return;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    while (g_stomach.place_next < r.place_count) {
        const char* ability = r.place[g_stomach.place_next++];
        char object[kSceneNameBuf] = {};
        if (!ScenePlaceObject(ability, object, sizeof(object)) || !StomachHasUnitsOf(r, object)) {
            continue;
        }
        if (CastUnitAbilityAt(g_stomach.owner, ability, g_stomach.owner_tile)) {
            if (!QueueGameCallback(g_stomach.owner, &RunStomachPlace, 0)) {
                RunStomachPlace(0);
            }
            return;
        }
        char text[128];
        wsprintfA(text, "stomach: the owner has no %s; those units are missing", ability);
        StomachLog(text);
    }
    if (r.black_ms > 0) {
        g_scene_black_until = GetTickCount64() + static_cast<ULONGLONG>(r.black_ms);
    }
    StomachAttackStep();
}

void RunStomachWarn(std::uintptr_t) {
    if (!StomachOwnerKnown() || !g_stomach.inside) {
        return;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    if (r.warn_count <= 0) {
        return;
    }
    if (g_character_cancel_primed) {
        g_character_cancel_primed(g_stomach.owner);
    }
    const int w = g_stomach.attack_next % r.warn_count;
    if (CastUnitAbilityAt(g_stomach.owner, r.warns[w], g_stomach.owner_tile, nullptr, true)) {
        g_stomach.warned = w;
        g_stomach.attack_next = (w + 1) % r.warn_count;
    } else {
        g_stomach.warned = -1;
        StomachLog("stomach: the owner has no warn ability");
    }
}

void StomachAttackStep() {
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    const int w = g_stomach.warned;
    g_stomach.warned = -1;
    if (w >= 0 && w < r.strike_count && CastUnitAbilityAt(g_stomach.owner, r.strikes[w], g_stomach.owner_tile)) {
        if (!QueueGameCallback(g_stomach.owner, &RunStomachWarn, 0)) {
            RunStomachWarn(0);
        }
        return;
    }
    RunStomachWarn(0);
}

void RunStomachAttack(std::uintptr_t) {
    if (StomachOwnerKnown() && g_stomach.inside) {
        StomachAttackStep();
    }
}

void RunStomachLock(std::uintptr_t) {
    g_stomach.queued = false;
    if (!StomachOwnerKnown() || g_stomach.inside) {
        return;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    void* owner = g_stomach.owner;
    int width = 0, height = 0;
    if (!g_original_tactics_move || !StomachBoardSize(&width, &height)) {
        StomachLog("stomach: no board size; the cats stay out");
        return;
    }
    if (r.black_ms > 0) {
        g_scene_black_until = GetTickCount64() + kSceneBlackHoldMs;
    }
    static void* units[kMaxStomachUnits];
    static void* cats[kMaxStomachUnits];
    const int n = CollectBoardUnits(owner, units, kMaxStomachUnits);
    int cat_count = 0;
    g_stomach.parked_count = 0;
    const std::uint64_t off = StomachOffMapTile();
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        if (StomachCatSide(unit)) {
            cats[cat_count++] = unit;
            continue;
        }
        if (g_stomach.parked_count >= kMaxStomachParked) {
            LogOnce(&g_logged_stomach_full, kOwner, "stomach: too many units to set aside; some stayed");
            continue;
        }
        BoardPosition at{};
        std::uint64_t generation = 0;
        void* object = FindCharacterTacticsObject(unit);
        if (!object || !ReadTacticsPosition(object, &at) || !ReadCharacterGeneration(unit, &generation)) {
            continue;
        }
        if (unit == owner) {
            g_stomach.owner_tile = at;
        }
        g_stomach.parked[g_stomach.parked_count++] = {unit, generation, at};
        g_original_tactics_move(object, off, true, false);
    }
    g_stomach.swallowed_count = 0;
    for (int i = 0; i < cat_count; ++i) {
        std::uint64_t generation = 0;
        if (ReadCharacterGeneration(cats[i], &generation)) {
            g_stomach.swallowed[g_stomach.swallowed_count++] = {cats[i], generation, BoardPosition{}};
        }
        StomachMove(cats[i], off, false);
    }
    g_stomach.attack_next = 0;
    g_stomach.warned = -1;
    BoardPosition anchors[kMaxStomachSpots];
    for (int i = 0; i < r.spot_count; ++i) {
        anchors[i] = BoardPosition{r.spots[i][0], r.spots[i][1]};
    }
    const BoardPosition middle{width / 2, height / 2};
    StomachPlaceCats(owner, cats, cat_count, r.spots, r.spot_count, r.spot_count ? anchors : &middle,
                     r.spot_count ? r.spot_count : 1, width, height);
    g_stomach.inside = true;
    g_stomach.phase_round = g_stomach.next_round;
    if (g_stomach.turn_unit && g_stomach.turn_unit != owner && StomachParkedIndex(g_stomach.turn_unit) >= 0) {
        DispatchVanillaEffect(g_stomach.turn_unit, "EndTurn", 1);
    }
    if (r.in[0] && !CastUnitAbilityAt(owner, r.in, g_stomach.owner_tile)) {
        StomachLog("stomach: the owner has no in ability");
    }
    char text[128];
    wsprintfA(text, "stomach: swallowed %d cat-side unit(s), %d set aside (round %d)", cat_count,
              g_stomach.parked_count, g_stomach.phase_round);
    StomachLog(text);
    g_stomach.place_next = 0;
    RunStomachPlace(0);
}

void RunStomachEjectReturn(std::uintptr_t);

void RunStomachSettle(std::uintptr_t) {
    if (!StomachOwnerKnown() || g_stomach.inside) {
        g_stomach.queued = false;
        return;
    }
    QueuedCallbackRun next = g_stomach.settle-- > 0 ? &RunStomachSettle : &RunStomachLock;
    if (!QueueGameCallback(g_stomach.owner, next, 0)) {
        next(0);
    }
}

void* StomachLaunchStatus(void* character) {
    if (!character || !g_native_status_component_query || !g_native_game_free ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x18, sizeof(void*))) {
        return nullptr;
    }
    void* container = *reinterpret_cast<void**>(static_cast<char*>(character) + 0x18);
    if (!container) {
        return nullptr;
    }
    NativeComponentVector components = {};
    g_native_status_component_query(container, reinterpret_cast<std::uint32_t*>(&components),
                                    kLaunchOffScreenComponentId, nullptr);
    void* found = nullptr;
    if (components.count <= 128 && components.data &&
        IsReadableAddress(components.data, components.count * sizeof(void*))) {
        void** entries = static_cast<void**>(components.data);
        for (std::uint32_t i = 0; i < components.count && !found; ++i) {
            const char* c = static_cast<const char*>(entries[i]);
            if (c && IsReadableAddress(c + kStatusComponentDisabledOffset, 1) &&
                IsReadableAddress(c + kLaunchStacksOffset, sizeof(int)) && c[kStatusComponentDisabledOffset] == 0) {
                found = entries[i];
            }
        }
    }
    if (components.data) {
        g_native_game_free(components.data);
    }
    return found;
}

void RunStomachLand(std::uintptr_t) {
    const bool callable = g_game_base && PrologueMatches(g_game_base, kLaunchLandRva, kExpectedLaunchLandPrologue,
                                                         sizeof(kExpectedLaunchLandPrologue));
    auto land = reinterpret_cast<LaunchLandFn>(g_game_base + kLaunchLandRva);
    int landed = 0;
    for (int i = 0; i < g_stomach.fall_count; ++i) {
        const StomachParked& f = g_stomach.falls[i];
        if (!f.unit || !CharacterGenerationIs(f.unit, f.generation)) {
            continue;
        }
        void* status = callable ? StomachLaunchStatus(f.unit) : nullptr;
        if (!status) {
            continue;
        }
        *reinterpret_cast<int*>(static_cast<char*>(status) + kLaunchStacksOffset) = 0;
        land(status);
        ++landed;
    }
    char text[96];
    wsprintfA(text, "stomach: %d of %d cat(s) fell back in", landed, g_stomach.fall_count);
    StomachLog(text);
    g_stomach.fall_count = 0;
    g_stomach.landing = false;
}

void RunStomachHook(std::uintptr_t) {
    if (!StomachOwnerKnown() || g_stomach.inside) {
        g_stomach.queued = false;
        return;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    while (g_stomach.hook_next < g_stomach.hook_count) {
        const StomachParked& h = g_stomach.hooks[g_stomach.hook_next++];
        BoardPosition at{};
        void* object = h.unit && CharacterGenerationIs(h.unit, h.generation) ? FindCharacterTacticsObject(h.unit) : nullptr;
        if (!object || UnitIsDead(h.unit) || !ReadTacticsPosition(object, &at) ||
            !CastUnitAbilityAt(g_stomach.owner, r.hook, at)) {
            continue;
        }
        if (!QueueGameCallback(g_stomach.owner, &RunStomachHook, 0)) {
            RunStomachHook(0);
        }
        return;
    }
    g_stomach.settle = kStomachSettlePasses;
    RunStomachSettle(0);
}

void* StomachBoardReference() {
    for (int i = 0; i < g_stomach.swallowed_count; ++i) {
        const StomachParked& c = g_stomach.swallowed[i];
        BoardPosition at{};
        void* object = c.unit && CharacterGenerationIs(c.unit, c.generation) ? FindCharacterTacticsObject(c.unit)
                                                                             : nullptr;
        if (object && ReadTacticsPosition(object, &at) && at.x >= 0 && at.y >= 0) {
            return c.unit;
        }
    }
    return g_stomach.turn_unit ? g_stomach.turn_unit : g_stomach.owner;
}

void RunStomachEjectClear(std::uintptr_t) {
    if (!StomachOwnerKnown() || !g_stomach.inside) {
        g_stomach.queued = false;
        return;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    if (r.black_ms > 0) {
        g_scene_black_until = GetTickCount64() + kSceneBlackHoldMs;
    }
    void* reference = StomachBoardReference();
    static void* units[kMaxStomachUnits];
    const int n = CollectBoardUnits(reference, units, kMaxStomachUnits);
    int deleted = 0;
    for (int i = 0; i < n; ++i) {
        if (!StomachCatSide(units[i]) && StomachParkedIndex(units[i]) < 0 &&
            DispatchVanillaEffect(units[i], "DeleteObject", 1, g_stomach.owner)) {
            ++deleted;
        }
    }
    char text[96];
    wsprintfA(text, "stomach: %d unit(s) of the stomach gone", deleted);
    StomachLog(text);
    if (!QueueGameCallback(reference, &RunStomachEjectReturn, 0)) {
        RunStomachEjectReturn(0);
    }
}

void RunStomachEjectReturn(std::uintptr_t) {
    g_stomach.queued = false;
    if (!StomachOwnerKnown() || !g_stomach.inside) {
        return;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    int width = 0, height = 0;
    if (!g_original_tactics_move || !StomachBoardSize(&width, &height)) {
        StomachLog("stomach: no board size; the cats stay in");
        return;
    }
    void* reference = StomachBoardReference();
    static void* units[kMaxStomachUnits];
    static void* cats[kMaxStomachUnits];
    const int n = CollectBoardUnits(reference, units, kMaxStomachUnits);
    int cat_count = 0;
    const std::uint64_t off = StomachOffMapTile();
    for (int i = 0; i < n; ++i) {
        if (StomachCatSide(units[i])) {
            cats[cat_count++] = units[i];
            StomachMove(units[i], off, false);
        }
    }
    static unsigned char none[kSceneSide * kSceneSide];
    MemoryZeroBytes(none, sizeof(none));
    int back = 0;
    for (int i = 0; i < g_stomach.parked_count; ++i) {
        const StomachParked& p = g_stomach.parked[i];
        if (!p.unit || !CharacterGenerationIs(p.unit, p.generation) || !FindCharacterTacticsObject(p.unit)) {
            continue;
        }
        BoardPosition to = p.tile;
        if (FindBlockerAtPosition(reference, to) &&
            !StomachNearestFree(reference, width, height, none, &p.tile, 1, &to)) {
            continue;
        }
        if (StomachMove(p.unit, PackBoardPosition(to), true)) {
            ++back;
        }
    }
    if (g_character_cancel_primed) {
        g_character_cancel_primed(g_stomach.owner);
    }
    g_stomach.warned = -1;
    if (r.out[0] && !CastUnitAbilityAt(g_stomach.owner, r.out, g_stomach.owner_tile)) {
        StomachLog("stomach: the owner has no out ability");
    }
    const BoardPosition o = g_stomach.owner_tile;
    const BoardPosition anchors[4] = {o, BoardPosition{o.x + 1, o.y}, BoardPosition{o.x, o.y + 1},
                                      BoardPosition{o.x + 1, o.y + 1}};
    StomachPlaceCats(reference, cats, cat_count, nullptr, 0, anchors, 4, width, height);
    g_stomach.inside = false;
    g_stomach.phase_round = g_stomach.next_round;
    g_stomach.parked_count = 0;
    if (r.black_ms > 0) {
        g_scene_black_until = GetTickCount64() +
                              (r.eject[0] || r.fall ? kSceneBlackFadeMs : static_cast<ULONGLONG>(r.black_ms));
    }
    char text[128];
    wsprintfA(text, "stomach: spat out %d cat-side unit(s), %d unit(s) back (round %d)", cat_count, back,
              g_stomach.phase_round);
    StomachLog(text);
    if (r.eject[0] && cat_count > 0 && !CastUnitAbilityAt(g_stomach.owner, r.eject, g_stomach.owner_tile)) {
        StomachLog("stomach: the owner has no eject ability; the cats just stand there");
    }
    if (r.fall && cat_count > 0) {
        g_stomach.fall_count = 0;
        for (int i = 0; i < cat_count && g_stomach.fall_count < kMaxStomachUnits; ++i) {
            std::uint64_t generation = 0;
            if (!UnitIsDead(cats[i]) && ReadCharacterGeneration(cats[i], &generation) &&
                DispatchVanillaEffect(cats[i], "LaunchOffScreen", 1, g_stomach.owner)) {
                g_stomach.falls[g_stomach.fall_count++] = {cats[i], generation, BoardPosition{}};
            }
        }
        g_stomach.landing = true;
        if (!QueueGameCallback(reference, &RunStomachLand, 0)) {
            RunStomachLand(0);
        }
    }
}

void RunStomachPass(std::uintptr_t payload) {
    const int i = static_cast<int>(payload);
    if (!g_stomach.inside || i < 0 || i >= g_stomach.parked_count) {
        return;
    }
    const StomachParked& p = g_stomach.parked[i];
    if (p.unit && CharacterGenerationIs(p.unit, p.generation)) {
        DispatchVanillaEffect(p.unit, "EndTurn", 1);
    }
}

void StomachTurnBegin(void* character) {
    if (g_stomach_rule_count == 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (!battle) {
        return;
    }
    if (g_stomach.battle && g_stomach.battle != battle) {
        MemoryZeroBytes(&g_stomach, sizeof(g_stomach));
    }
    if (g_stomach.battle != battle || !StomachOwnerKnown()) {
        int rule = -1;
        for (int i = 0; i < g_stomach_rule_count && rule < 0; ++i) {
            if (BulletUnitHasTag(character, g_stomach_rules[i].tag)) {
                rule = i;
            }
        }
        std::uint64_t generation = 0;
        const int round = rule >= 0 ? BattleRound(character) : -1;
        if (round < 0 || !ReadCharacterGeneration(character, &generation)) {
            return;
        }
        MemoryZeroBytes(&g_stomach, sizeof(g_stomach));
        g_stomach.owner = character;
        g_stomach.generation = generation;
        g_stomach.battle = battle;
        g_stomach.rule = rule;
        g_stomach.phase_round = round;
        char text[96];
        wsprintfA(text, "stomach: %s found (round %d)", g_stomach_rules[rule].tag, round);
        StomachLog(text);
        return;
    }
    if (g_stomach.queued) {
        return;
    }
    const int parked = g_stomach.inside ? StomachParkedIndex(character) : -1;
    const int round = BattleRound(character);
    if (round < 0) {
        return;
    }
    const StomachRule& r = g_stomach_rules[g_stomach.rule];
    if (UnitIsDead(g_stomach.owner) || ReadCurrentHealth(g_stomach.owner) <= 0) {
        return;
    }
    const bool own_turn = character == g_stomach.owner;
    QueuedCallbackRun run = nullptr;
    if (own_turn && g_stomach.inside && round >= g_stomach.phase_round + r.inside) {
        run = &RunStomachEjectClear;
    } else if (own_turn && g_stomach.inside) {
        if (!QueueGameCallback(character, &RunStomachAttack, 0)) {
            RunStomachAttack(0);
        }
        return;
    } else if (own_turn && !g_stomach.inside && round >= g_stomach.phase_round + r.outside) {
        run = &RunStomachLock;
        g_stomach.hook_count = 0;
        g_stomach.hook_next = 0;
        if (r.hook[0]) {
            static void* units[kMaxStomachUnits];
            const int n = CollectBoardUnits(character, units, kMaxStomachUnits);
            for (int i = 0; i < n && g_stomach.hook_count < kMaxStomachUnits; ++i) {
                std::uint64_t generation = 0;
                if (StomachCatSide(units[i]) && !UnitIsDead(units[i]) && ReadCharacterGeneration(units[i], &generation)) {
                    g_stomach.hooks[g_stomach.hook_count++] = {units[i], generation, BoardPosition{}};
                }
            }
            run = &RunStomachHook;
        }
    }
    if (run) {
        g_stomach.queued = true;
        g_stomach.next_round = round;
        g_stomach.turn_unit = character;
        if (!QueueGameCallback(character, run, 0)) {
            run(0);
        }
        return;
    }
    if (character == g_stomach.owner) {
        return;
    }
    if (parked >= 0 && !QueueGameCallback(character, &RunStomachPass, static_cast<std::uintptr_t>(parked))) {
        RunStomachPass(static_cast<std::uintptr_t>(parked));
    }
}

bool StomachSkipsDraw(void* renderer) {
    if (!g_stomach.inside || g_stomach.parked_count == 0 || !renderer) {
        return false;
    }
    static ULONGLONG checked_tick = 0;
    static bool fight_on = false;
    const ULONGLONG now = GetTickCount64();
    if (now != checked_tick) {
        checked_tick = now;
        fight_on = CombatScreenUp() && StomachOwnerKnown();
    }
    if (!fight_on) {
        return false;
    }
    void* entity = nullptr;
    if (!ReadAt(renderer, 0x18, &entity) || !entity) {
        return false;
    }
    for (int i = 0; i < g_stomach.parked_count; ++i) {
        void* unit_entity = nullptr;
        const StomachParked& p = g_stomach.parked[i];
        if (p.unit && CharacterGenerationIs(p.unit, p.generation) && ReadAt(p.unit, 0x18, &unit_entity) &&
            unit_entity == entity) {
            return true;
        }
    }
    return false;
}

bool StomachSwitching() {
    return g_stomach_rule_count > 0 && (g_stomach.queued || g_stomach.landing);
}
