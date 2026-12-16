constexpr int kMaxSceneRules = 2;
constexpr int kMaxScenes = 48;
constexpr int kMaxSceneCats = 6;
constexpr int kMaxSceneUnits = 40;
constexpr int kMaxSceneGroups = 10;
constexpr int kMaxSceneGroupTiles = 40;
constexpr int kMaxSceneBoards = 2;
constexpr int kMaxSceneSteps = 8;
constexpr int kMaxScenePlace = 8;
constexpr int kSceneNameBuf = 48;
constexpr int kSceneSetBuf = 16;
constexpr int kSceneSide = 64;
constexpr int kSceneAllies = 1;
constexpr int kRealTimeLeftOffset = 0xC8;
constexpr int kRealTimeArmedOffset = 0xD0;
constexpr ULONGLONG kSceneTimerPassMs = 500;

enum SceneGroupKind { kSceneBlast = 0, kSceneShot = 1, kSceneDash = 2 };

struct SceneUnit {
    char id[kSceneNameBuf];
    signed char x, y, dx, dy;
};

struct SceneGroup {
    int kind;
    char ability[kSceneNameBuf];
    signed char x, y, dx, dy;
    int tile_count;
    signed char tiles[kMaxSceneGroupTiles][2];
};

struct Scene {
    int rule;
    char set[kSceneSetBuf];
    char name[32];
    signed char boss[2];
    int cat_count;
    signed char cats[kMaxSceneCats][2];
    int unit_count;
    SceneUnit units[kMaxSceneUnits];
    int group_count;
    SceneGroup groups[kMaxSceneGroups];
};
Scene g_scenes[kMaxScenes] = {};
int g_scene_count = 0;

struct SceneRule {
    char tag[kIdBufSize];
    char first_set[kSceneSetBuf];
    char blast[kSceneNameBuf];
    char place[kMaxScenePlace][kSceneNameBuf];
    int place_count;
    char poses[kMaxScenePlace][kSceneNameBuf];
    int pose_count;
    char screen[kSceneNameBuf];
    char shader[16];
    char clock[kSceneNameBuf];
    int seconds;
    int black_ms;
    bool mute;
};
SceneRule g_scene_rules[kMaxSceneRules] = {};
int g_scene_rule_count = 0;

struct SceneBoard {
    void* owner;
    std::uint64_t generation;
    const void* data;
    void* battle;
    int rule;
    char set[kSceneSetBuf];
    int scene;
    int strike;
    int place_next;
    char pending_set[kSceneSetBuf];
    int pose;
    bool clocked;
    bool running;
};
SceneBoard g_scene_boards[kMaxSceneBoards] = {};

struct SceneStep {
    void* owner;
    std::uint64_t generation;
};
SceneStep g_scene_steps[kMaxSceneSteps] = {};
int g_scene_step_next = 0;

void* g_scene_timer_unit = nullptr;
ULONGLONG g_scene_timer_start = 0;
int g_scene_timer_seconds = 0;
bool g_scene_timer_up = false;
bool g_scene_timer_passed = false;
bool g_scene_timer_acted = false;
ULONGLONG g_scene_timer_up_tick = 0;

constexpr ULONGLONG kSceneBlackHoldMs = 8000;
constexpr ULONGLONG kSceneBlackFadeMs = 90;
ULONGLONG g_scene_black_until = 0;

void* g_scene_screen_owner = nullptr;
std::uint64_t g_scene_screen_generation = 0;
void* g_scene_screen_battle = nullptr;
int g_scene_screen_rule = -1;
void* g_scene_material = nullptr;
int g_scene_material_state = 0;
bool g_scene_pass_added = false;
float g_scene_gloom = 0.0f;
float g_scene_pace = 0.0f;
float g_scene_beat = 0.0f;
ULONGLONG g_scene_frame_tick = 0;
volatile LONG g_logged_scene_material = 0;
volatile LONG g_logged_scene_pass = 0;
volatile LONG g_logged_scene_mute = 0;

volatile LONG g_scene_logs = 0;
volatile LONG g_logged_scene_no_rtp = 0;

void SceneLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_scene_logs) <= 120) {
        Log(kOwner, text);
    }
}

bool SceneInt(const char* text, int* out) {
    if (!text || !*text) {
        return false;
    }
    bool negative = false;
    if (*text == '-') {
        negative = true;
        ++text;
    }
    int value = 0;
    if (*text < '0' || *text > '9') {
        return false;
    }
    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (*text - '0');
        ++text;
    }
    if (*text) {
        return false;
    }
    *out = negative ? -value : value;
    return true;
}

bool ScenePair(const char* text, int* x, int* y) {
    char left[16] = {};
    int i = 0;
    while (text[i] && text[i] != ',' && i < 15) {
        left[i] = text[i];
        ++i;
    }
    return text[i] == ',' && SceneInt(left, x) && SceneInt(text + i + 1, y);
}

bool SceneTileOk(int x, int y) {
    return x >= 0 && y >= 0 && x < kSceneSide && y < kSceneSide;
}

void SceneParseLine(char** tokens, int count, int rule, Scene** current) {
    if (count == 0) {
        return;
    }
    const char* key = tokens[0];
    if (TextEquals(key, "scene")) {
        *current = nullptr;
        if (count < 3 || g_scene_count >= kMaxScenes) {
            return;
        }
        Scene& s = g_scenes[g_scene_count++];
        MemoryZeroBytes(&s, sizeof(s));
        s.rule = rule;
        s.boss[0] = s.boss[1] = -1;
        CopyRuleText(s.set, sizeof(s.set), tokens[1]);
        CopyRuleText(s.name, sizeof(s.name), tokens[2]);
        *current = &s;
        return;
    }
    Scene* s = *current;
    if (!s) {
        return;
    }
    int x = 0, y = 0, dx = 0, dy = 0;
    if (TextEquals(key, "boss") && count >= 3 && SceneInt(tokens[1], &x) && SceneInt(tokens[2], &y) &&
        SceneTileOk(x, y)) {
        s->boss[0] = static_cast<signed char>(x);
        s->boss[1] = static_cast<signed char>(y);
    } else if (TextEquals(key, "cat") && count >= 3 && s->cat_count < kMaxSceneCats &&
               SceneInt(tokens[1], &x) && SceneInt(tokens[2], &y) && SceneTileOk(x, y)) {
        s->cats[s->cat_count][0] = static_cast<signed char>(x);
        s->cats[s->cat_count][1] = static_cast<signed char>(y);
        ++s->cat_count;
    } else if (TextEquals(key, "unit") && count >= 4 && s->unit_count < kMaxSceneUnits &&
               SceneInt(tokens[2], &x) && SceneInt(tokens[3], &y) && SceneTileOk(x, y)) {
        SceneUnit& u = s->units[s->unit_count++];
        CopyRuleText(u.id, sizeof(u.id), tokens[1]);
        u.x = static_cast<signed char>(x);
        u.y = static_cast<signed char>(y);
        if (count >= 6 && SceneInt(tokens[4], &dx) && SceneInt(tokens[5], &dy)) {
            u.dx = static_cast<signed char>(dx);
            u.dy = static_cast<signed char>(dy);
        }
    } else if ((TextEquals(key, "blast") || TextEquals(key, "shot") || TextEquals(key, "dash")) &&
               s->group_count < kMaxSceneGroups) {
        SceneGroup& g = s->groups[s->group_count];
        MemoryZeroBytes(&g, sizeof(g));
        int first = 1;
        if (TextEquals(key, "blast")) {
            g.kind = kSceneBlast;
        } else {
            if (count < 7 || !SceneInt(tokens[1], &x) || !SceneInt(tokens[2], &y) || !SceneInt(tokens[3], &dx) ||
                !SceneInt(tokens[4], &dy)) {
                return;
            }
            g.kind = TextEquals(key, "shot") ? kSceneShot : kSceneDash;
            g.x = static_cast<signed char>(x);
            g.y = static_cast<signed char>(y);
            g.dx = static_cast<signed char>(dx);
            g.dy = static_cast<signed char>(dy);
            CopyRuleText(g.ability, sizeof(g.ability), tokens[5]);
            first = 6;
        }
        for (int i = first; i < count && g.tile_count < kMaxSceneGroupTiles; ++i) {
            if (ScenePair(tokens[i], &x, &y) && SceneTileOk(x, y)) {
                g.tiles[g.tile_count][0] = static_cast<signed char>(x);
                g.tiles[g.tile_count][1] = static_cast<signed char>(y);
                ++g.tile_count;
            }
        }
        if (g.tile_count > 0) {
            ++s->group_count;
        }
    }
}

void LoadSceneFile(const char* name, int rule) {
    char path[MAX_PATH + 64];
    if (!BuildConfigPath(path, sizeof(path), name)) {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        Log(kOwner, "scene_shift: scene file missing");
        return;
    }
    const DWORD size = GetFileSize(file, nullptr);
    if (size == 0 || size == INVALID_FILE_SIZE || size > 1024u * 1024u) {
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
    Scene* current = nullptr;
    char* line = buf;
    while (*line) {
        char* end = line;
        while (*end && *end != '\n' && *end != '\r') {
            ++end;
        }
        const char next = *end;
        *end = 0;
        char* tokens[kMaxSceneGroupTiles + 8];
        int count = 0;
        for (char* c = line; *c && *c != '#' && count < kMaxSceneGroupTiles + 8;) {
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
        SceneParseLine(tokens, count, rule, &current);
        line = next ? end + 1 : end;
    }
    HeapFree(GetProcessHeap(), 0, buf);
}

int SceneRuleList(const char* args, const char* key, char (*out)[kSceneNameBuf]) {
    char text[kMaxScenePlace * kSceneNameBuf] = {};
    GetRuleArg(args, key, text, sizeof(text));
    int count = 0;
    for (const char* c = text; *c && count < kMaxScenePlace;) {
        int n = 0;
        while (c[n] && c[n] != ',') {
            ++n;
        }
        if (n > 0 && n < kSceneNameBuf) {
            MemoryCopyBytes(out[count], c, n);
            out[count][n] = 0;
            ++count;
        }
        c += c[n] ? n + 1 : n;
    }
    return count;
}

void BuildSceneShiftRules() {
    g_scene_rule_count = 0;
    g_scene_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_scene_rule_count < kMaxSceneRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "scene_shift") || !rule.passive[0]) {
            continue;
        }
        SceneRule& r = g_scene_rules[g_scene_rule_count];
        r = {};
        CopyRuleText(r.tag, sizeof(r.tag), rule.passive);
        char file[MAX_PATH] = {};
        if (!GetRuleArg(rule.args, "file", file, sizeof(file)) || !file[0]) {
            continue;
        }
        if (!GetRuleArg(rule.args, "set", r.first_set, sizeof(r.first_set)) || !r.first_set[0]) {
            CopyRuleText(r.first_set, sizeof(r.first_set), "normal");
        }
        GetRuleArg(rule.args, "blast", r.blast, sizeof(r.blast));
        r.place_count = SceneRuleList(rule.args, "place", r.place);
        r.pose_count = SceneRuleList(rule.args, "poses", r.poses);
        GetRuleArg(rule.args, "screen", r.screen, sizeof(r.screen));
        GetRuleArg(rule.args, "shader", r.shader, sizeof(r.shader));
        GetRuleArg(rule.args, "clock", r.clock, sizeof(r.clock));
        r.seconds = RuleArgInt(rule.args, "seconds", 5);
        r.black_ms = RuleArgInt(rule.args, "black", 0);
        r.mute = RuleArgBool(rule.args, "mute", false);
        const int before = g_scene_count;
        LoadSceneFile(file, g_scene_rule_count);
        char text[160];
        wsprintfA(text, "scene_shift ready: %s, %d scene(s)", r.tag, g_scene_count - before);
        Log(kOwner, text);
        ++g_scene_rule_count;
    }
}

int SceneRuleFor(void* character) {
    for (int i = 0; i < g_scene_rule_count; ++i) {
        if (BulletUnitHasTag(character, g_scene_rules[i].tag)) {
            return i;
        }
    }
    return -1;
}

SceneBoard* FindSceneBoard(void* owner) {
    std::uint64_t generation = 0;
    if (!owner || !ReadCharacterGeneration(owner, &generation)) {
        return nullptr;
    }
    void* battle = ReadBattleKey(owner);
    const void* data = BulletUnitData(owner);
    for (SceneBoard& b : g_scene_boards) {
        if (b.owner == owner && b.generation == generation && b.battle == battle && b.data == data) {
            return &b;
        }
    }
    return nullptr;
}

SceneBoard* SceneBoardOfBattle(void* reference) {
    void* battle = reference ? ReadBattleKey(reference) : nullptr;
    if (!battle) {
        return nullptr;
    }
    for (SceneBoard& b : g_scene_boards) {
        if (b.owner && b.battle == battle) {
            return &b;
        }
    }
    return nullptr;
}

SceneBoard* NewSceneBoard(void* owner, int rule) {
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(owner, &generation)) {
        return nullptr;
    }
    SceneBoard* slot = nullptr;
    for (SceneBoard& b : g_scene_boards) {
        if (!b.owner || !BulletUnitLive(b.owner, b.generation) || ReadBattleKey(b.owner) != b.battle ||
            BulletUnitData(b.owner) != b.data) {
            slot = &b;
            break;
        }
    }
    if (!slot) {
        slot = &g_scene_boards[0];
    }
    MemoryZeroBytes(slot, sizeof(SceneBoard));
    slot->owner = owner;
    slot->generation = generation;
    slot->data = BulletUnitData(owner);
    slot->battle = ReadBattleKey(owner);
    slot->rule = rule;
    slot->scene = -1;
    slot->strike = -1;
    slot->pose = -1;
    CopyRuleText(slot->set, sizeof(slot->set), g_scene_rules[rule].first_set);
    return slot;
}

const SceneUnit* SceneUnitAt(const Scene& s, int x, int y) {
    for (int i = 0; i < s.unit_count; ++i) {
        if (s.units[i].x == x && s.units[i].y == y) {
            return &s.units[i];
        }
    }
    return nullptr;
}

void* SceneAttacker(const SceneBoard& b, int group) {
    if (b.scene < 0 || group < 0 || group >= g_scenes[b.scene].group_count || !b.owner) {
        return nullptr;
    }
    const Scene& s = g_scenes[b.scene];
    const SceneGroup& g = s.groups[group];
    const SceneUnit* u = g.kind == kSceneBlast ? nullptr : SceneUnitAt(s, g.x, g.y);
    void* unit = u ? FindCharacterAtPosition(b.owner, BoardPosition{g.x, g.y}) : nullptr;
    int health = 0;
    if (!unit || unit == b.owner || !ReadAt(unit, kCharacterCurrentHealthOffset, &health) || health <= 0 ||
        !UnitIsNamed(unit, u->id)) {
        return nullptr;
    }
    return unit;
}

bool SceneAttackerLive(const SceneBoard& b, int group) {
    return SceneAttacker(b, group) != nullptr;
}

bool SceneGroupLive(const SceneBoard& b, int group) {
    if (b.scene < 0 || group < 0 || group >= g_scenes[b.scene].group_count) {
        return false;
    }
    return g_scenes[b.scene].groups[group].kind == kSceneBlast || SceneAttackerLive(b, group);
}

int PickScene(const SceneBoard& b) {
    int pool[kMaxScenes];
    int n = 0;
    for (int pass = 0; pass < 2 && n == 0; ++pass) {
        for (int i = 0; i < g_scene_count; ++i) {
            if (g_scenes[i].rule == b.rule && TextEquals(g_scenes[i].set, b.set) &&
                g_scenes[i].boss[0] >= 0 && (pass == 1 || i != b.scene)) {
                pool[n++] = i;
            }
        }
    }
    return n > 0 ? pool[NextBulletRandom(n)] : -1;
}

void SceneAddTile(std::uint64_t* out, int capacity, int* count, int x, int y) {
    const std::uint64_t packed = PackBoardPosition(BoardPosition{x, y});
    for (int i = 0; i < *count; ++i) {
        if (out[i] == packed) {
            return;
        }
    }
    if (*count < capacity) {
        out[(*count)++] = packed;
    }
}

SceneBoard* SceneBoardOfCaster(void* caster) {
    for (SceneBoard& b : g_scene_boards) {
        if (!b.owner) {
            continue;
        }
        if (b.owner == caster) {
            return FindSceneBoard(caster);
        }
        if (b.strike >= 0 && SceneAttacker(b, b.strike) == caster) {
            return &b;
        }
    }
    return nullptr;
}

int StomachPlaceTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out, int capacity);

int SceneTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out, int capacity) {
    SceneBoard* b = SceneBoardOfCaster(caster);
    if (!b || b->scene < 0 || !out) {
        return StomachPlaceTiles(caster, k, out, capacity);
    }
    const Scene& s = g_scenes[b->scene];
    int count = 0;
    if (k->scene_place) {
        for (int i = 0; i < s.unit_count; ++i) {
            if (TextEquals(s.units[i].id, k->scene_place_object)) {
                SceneAddTile(out, capacity, &count, s.units[i].x, s.units[i].y);
            }
        }
    } else if (k->scene_warn) {
        for (int g = 0; g < s.group_count; ++g) {
            if (!SceneGroupLive(*b, g)) {
                continue;
            }
            for (int t = 0; t < s.groups[g].tile_count; ++t) {
                SceneAddTile(out, capacity, &count, s.groups[g].tiles[t][0], s.groups[g].tiles[t][1]);
            }
        }
    } else if (k->scene_strike == 1 && b->strike >= 0 && b->strike < s.group_count) {
        const SceneGroup& g = s.groups[b->strike];
        for (int t = 0; t < g.tile_count; ++t) {
            SceneAddTile(out, capacity, &count, g.tiles[t][0], g.tiles[t][1]);
        }
    }
    return count;
}

int QueueSceneStep(void* owner, QueuedCallbackRun run) {
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(owner, &generation)) {
        return -1;
    }
    const int slot = g_scene_step_next;
    g_scene_step_next = (slot + 1) % kMaxSceneSteps;
    g_scene_steps[slot] = {owner, generation};
    if (!QueueGameCallback(owner, run, static_cast<std::uintptr_t>(slot))) {
        run(static_cast<std::uintptr_t>(slot));
    }
    return slot;
}

SceneBoard* TakeSceneStep(std::uintptr_t payload) {
    SceneStep& step = g_scene_steps[payload % kMaxSceneSteps];
    void* owner = step.owner;
    const std::uint64_t generation = step.generation;
    step = {};
    if (!owner || !BulletUnitLive(owner, generation)) {
        return nullptr;
    }
    return FindSceneBoard(owner);
}

void RunSceneShiftDelete(std::uintptr_t payload);

bool SceneCastGroup(SceneBoard& b, int index) {
    const SceneGroup& g = g_scenes[b.scene].groups[index];
    if (g.kind == kSceneBlast) {
        const SceneRule& r = g_scene_rules[b.rule];
        return r.blast[0] && CastUnitAbilityAt(b.owner, r.blast, BoardPosition{g.tiles[0][0], g.tiles[0][1]});
    }
    void* unit = SceneAttacker(b, index);
    if (!unit) {
        return false;
    }
    BoardPosition at;
    if (!ReadTacticsPosition(FindCharacterTacticsObject(unit), &at)) {
        return false;
    }
    const BoardPosition dir = {g.dx, g.dy};
    return CastUnitAbilityAt(unit, g.ability, BoardPosition{at.x + g.dx, at.y + g.dy}, &dir);
}

void RunSceneStrike(std::uintptr_t payload) {
    SceneBoard* b = TakeSceneStep(payload);
    if (!b) {
        return;
    }
    if (b->scene >= 0) {
        const Scene& s = g_scenes[b->scene];
        for (++b->strike; b->strike < s.group_count; ++b->strike) {
            if (SceneCastGroup(*b, b->strike)) {
                char text[128];
                wsprintfA(text, "scene_shift: %s danger %d went off", s.name, b->strike);
                SceneLog(text);
                QueueSceneStep(b->owner, &RunSceneStrike);
                return;
            }
        }
    }
    b->strike = -1;
    QueueSceneStep(b->owner, &RunSceneShiftDelete);
}

bool SceneKeeps(void* owner, void* unit) {
    int faction = -1;
    return unit == owner || (ReadAt(unit, kCharacterFactionOffset, &faction) && faction == kSceneAllies);
}

void RunSceneShiftPlace(std::uintptr_t payload);

void RunSceneShiftDelete(std::uintptr_t payload) {
    SceneBoard* b = TakeSceneStep(payload);
    if (!b) {
        return;
    }
    const int next = PickScene(*b);
    if (next < 0) {
        b->running = false;
        SceneLog("scene_shift: no scene in the set; the board stays");
        return;
    }
    if (g_scene_rules[b->rule].black_ms > 0) {
        g_scene_black_until = GetTickCount64() + kSceneBlackHoldMs;
    }
    b->scene = next;
    b->strike = -1;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(b->owner, units, kMaxUnits);
    int deleted = 0;
    for (int i = 0; i < n; ++i) {
        if (!SceneKeeps(b->owner, units[i]) &&
            DispatchVanillaEffect(units[i], "DeleteObject", 1, b->owner)) {
            ++deleted;
        }
    }
    char text[128];
    wsprintfA(text, "scene_shift: %d unit(s) gone for %s", deleted, g_scenes[next].name);
    SceneLog(text);
    QueueSceneStep(b->owner, &RunSceneShiftPlace);
}

struct SceneMove {
    void* unit;
    void* object;
    BoardPosition to;
    bool done;
};

bool SceneIsKeeperMove(const SceneMove* moves, int count, void* unit) {
    for (int i = 0; i < count; ++i) {
        if (moves[i].unit == unit) {
            return true;
        }
    }
    return false;
}

void SceneMoveKeepers(SceneBoard& b, const Scene& s) {
    int width = 0, height = 0;
    if (!g_original_tactics_move || !ReadTacticsGridSize(b.owner, &width, &height)) {
        return;
    }
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    static unsigned char used[kSceneSide * kSceneSide];
    MemoryZeroBytes(used, sizeof(used));
    used[s.boss[1] * kSceneSide + s.boss[0]] = 1;
    for (int i = 0; i < s.cat_count; ++i) used[s.cats[i][1] * kSceneSide + s.cats[i][0]] = 1;
    for (int i = 0; i < s.unit_count; ++i) used[s.units[i].y * kSceneSide + s.units[i].x] = 1;
    for (int g = 0; g < s.group_count; ++g) {
        for (int t = 0; t < s.groups[g].tile_count; ++t) {
            used[s.groups[g].tiles[t][1] * kSceneSide + s.groups[g].tiles[t][0]] = 1;
        }
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(b.owner, units, kMaxUnits);
    static void* living[kMaxUnits];
    static void* downed[kMaxUnits];
    int living_count = 0, downed_count = 0;
    for (int i = 0; i < n; ++i) {
        if (units[i] == b.owner || !SceneKeeps(b.owner, units[i])) {
            continue;
        }
        if (UnitIsDead(units[i])) {
            downed[downed_count++] = units[i];
        } else {
            living[living_count++] = units[i];
        }
    }
    for (int i = living_count - 1; i > 0; --i) {
        const int j = NextBulletRandom(i + 1);
        void* t = living[i];
        living[i] = living[j];
        living[j] = t;
    }
    static SceneMove moves[kMaxUnits + 1];
    int count = 0;
    moves[count++] = {b.owner, FindCharacterTacticsObject(b.owner), BoardPosition{s.boss[0], s.boss[1]}, false};
    int cat = 0;
    for (int k = 0; k < living_count + downed_count && count < kMaxUnits; ++k) {
        void* unit = k < living_count ? living[k] : downed[k - living_count];
        BoardPosition to = {-1, -1};
        if (k < living_count && cat < s.cat_count) {
            to = BoardPosition{s.cats[cat][0], s.cats[cat][1]};
            ++cat;
        } else {
            int best = 1 << 30;
            for (int y = 0; y < height; ++y) {
                for (int x = 0; x < width; ++x) {
                    if (used[y * kSceneSide + x]) {
                        continue;
                    }
                    int d = 1 << 30;
                    for (int c = 0; c < s.cat_count; ++c) {
                        const int dc = (x > s.cats[c][0] ? x - s.cats[c][0] : s.cats[c][0] - x) +
                                       (y > s.cats[c][1] ? y - s.cats[c][1] : s.cats[c][1] - y);
                        if (dc < d) d = dc;
                    }
                    if (d < best) {
                        best = d;
                        to = BoardPosition{x, y};
                    }
                }
            }
            if (to.x < 0) {
                continue;
            }
            used[to.y * kSceneSide + to.x] = 1;
        }
        moves[count++] = {unit, FindCharacterTacticsObject(unit), to, false};
    }
    for (int pass = 0; pass < 16; ++pass) {
        bool progress = false;
        bool left = false;
        for (int i = 0; i < count; ++i) {
            SceneMove& m = moves[i];
            BoardPosition at;
            if (m.done || !m.object || !ReadTacticsPosition(m.object, &at)) {
                m.done = true;
                continue;
            }
            if (at.x == m.to.x && at.y == m.to.y) {
                m.done = progress = true;
                continue;
            }
            if (!FindBlockerAtPosition(m.unit, m.to)) {
                g_original_tactics_move(m.object, PackBoardPosition(m.to), true, true);
                m.done = progress = true;
                continue;
            }
            left = true;
        }
        if (!left) {
            break;
        }
        if (progress) {
            continue;
        }
        for (int i = 0; i < count; ++i) {
            SceneMove& m = moves[i];
            if (m.done) {
                continue;
            }
            void* blocker = FindBlockerAtPosition(m.unit, m.to);
            if (blocker && SceneIsKeeperMove(moves, count, blocker)) {
                SwapCharacterPositions(m.unit, blocker);
            } else {
                m.done = true;
                SceneLog("scene_shift: a spot was still taken; a unit stayed put");
            }
            break;
        }
    }
}

bool ScenePlaceObject(const char* ability, char* out, int capacity) {
    const void* gon = AbilityDefinitionGon(ability);
    const void* spawn = gon ? GonFieldNode(gon, "spawn") : nullptr;
    return GonNodeType(spawn) == 3 && ReadGonFieldString(spawn, "object", out, capacity) && out[0];
}

bool SceneHasUnitsOf(const Scene& s, const char* id) {
    for (int i = 0; i < s.unit_count; ++i) {
        if (TextEquals(s.units[i].id, id)) {
            return true;
        }
    }
    return false;
}

void RunScenePlaceNext(std::uintptr_t payload);

void RunSceneShiftPlace(std::uintptr_t payload) {
    SceneBoard* b = TakeSceneStep(payload);
    if (!b || b->scene < 0) {
        return;
    }
    SceneMoveKeepers(*b, g_scenes[b->scene]);
    b->place_next = 0;
    QueueSceneStep(b->owner, &RunScenePlaceNext);
}

void FinishScenePlace(SceneBoard& b) {
    const Scene& s = g_scenes[b.scene];
    const SceneRule& r = g_scene_rules[b.rule];
    int found = 0;
    for (int i = 0; i < s.unit_count; ++i) {
        void* unit = FindBlockerAtPosition(b.owner, BoardPosition{s.units[i].x, s.units[i].y});
        if (!unit || unit == b.owner || !UnitIsNamed(unit, s.units[i].id)) {
            continue;
        }
        ++found;
        if (s.units[i].dx || s.units[i].dy) {
            BoardRingFace(unit, BoardPosition{s.units[i].dx, s.units[i].dy});
        }
    }
    if (r.pose_count > 0 && TextEquals(b.set, r.first_set)) {
        int pick = NextBulletRandom(r.pose_count);
        if (r.pose_count > 1 && pick == b.pose) {
            pick = (pick + 1 + NextBulletRandom(r.pose_count - 1)) % r.pose_count;
        }
        if (CastUnitAbilityAt(b.owner, r.poses[pick], BoardPosition{s.boss[0], s.boss[1]})) {
            b.pose = pick;
        }
    }
    if (r.black_ms > 0) {
        g_scene_black_until = GetTickCount64() + static_cast<ULONGLONG>(r.black_ms);
    }
    b.running = false;
    char text[160];
    wsprintfA(text, "scene_shift: board is now %s (%s), %d of %d unit(s) in place", s.name, s.set, found,
              s.unit_count);
    SceneLog(text);
}

void RunScenePlaceNext(std::uintptr_t payload) {
    SceneBoard* b = TakeSceneStep(payload);
    if (!b || b->scene < 0) {
        return;
    }
    const Scene& s = g_scenes[b->scene];
    const SceneRule& r = g_scene_rules[b->rule];
    while (b->place_next < r.place_count) {
        const char* ability = r.place[b->place_next++];
        char object[kSceneNameBuf] = {};
        if (!ScenePlaceObject(ability, object, sizeof(object)) || !SceneHasUnitsOf(s, object)) {
            continue;
        }
        if (CastUnitAbilityAt(b->owner, ability, BoardPosition{s.boss[0], s.boss[1]})) {
            QueueSceneStep(b->owner, &RunScenePlaceNext);
            return;
        }
        char text[128];
        wsprintfA(text, "scene_shift: the owner has no %s; those units are missing", ability);
        SceneLog(text);
    }
    FinishScenePlace(*b);
}

void RunSceneTurn(std::uintptr_t payload) {
    SceneBoard* b = TakeSceneStep(payload);
    if (!b) {
        return;
    }
    b->strike = -1;
    const SceneRule& r = g_scene_rules[b->rule];
    if (!b->clocked && r.clock[0]) {
        b->clocked = true;
        BoardPosition at;
        if (!ReadTacticsPosition(FindCharacterTacticsObject(b->owner), &at) ||
            !CastUnitAbilityAt(b->owner, r.clock, at)) {
            SceneLog("scene_shift: the owner could not cast its clock; the cats aren't timed");
        }
    }
    QueueSceneStep(b->owner, b->scene >= 0 ? &RunSceneStrike : &RunSceneShiftDelete);
}

void SceneTimerTurnBegin(void* character);
void NoteSceneScreenOwner(void* owner, int rule);
bool TakeScenePendingSet(SceneBoard& b);

void SceneTurnBegin(void* character) {
    if (g_scene_rule_count == 0 || !character) {
        return;
    }
    SceneTimerTurnBegin(character);
    const int rule = SceneRuleFor(character);
    if (rule < 0) {
        return;
    }
    SceneBoard* b = FindSceneBoard(character);
    if (!b) {
        b = NewSceneBoard(character, rule);
    }
    if (!b) {
        return;
    }
    NoteSceneScreenOwner(character, rule);
    TakeScenePendingSet(*b);
    b->running = true;
    QueueSceneStep(character, &RunSceneTurn);
}

void SceneShiftNowOnTrigger(void* ability, void* caster) {
    if (g_scene_rule_count == 0 || !caster) {
        return;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (!k->scene_shift_now[0]) {
        return;
    }
    SceneBoard* b = FindSceneBoard(caster);
    const int rule = SceneRuleFor(caster);
    if (!b && rule >= 0) {
        b = NewSceneBoard(caster, rule);
    }
    if (b) {
        CopyRuleText(b->pending_set, sizeof(b->pending_set), k->scene_shift_now);
    }
}

bool TakeScenePendingSet(SceneBoard& b) {
    if (!b.pending_set[0]) {
        return false;
    }
    CopyRuleText(b.set, sizeof(b.set), b.pending_set);
    b.pending_set[0] = 0;
    char text[96];
    wsprintfA(text, "scene_shift: set is now %s", b.set);
    SceneLog(text);
    return true;
}

void SceneShiftNowAfterApply(void* ability) {
    if (g_scene_rule_count == 0 || !AbilityKeywords(ability)->scene_shift_now[0]) {
        return;
    }
    void* caster = AbilityCaster(ability);
    SceneBoard* b = caster ? FindSceneBoard(caster) : nullptr;
    if (!b || !TakeScenePendingSet(*b) || b->running) {
        return;
    }
    b->running = true;
    QueueSceneStep(caster, &RunSceneShiftDelete);
}

bool SceneWarnApplyAtTile(void* ability) {
    return g_scene_rule_count > 0 && AbilityKeywords(ability)->scene_warn;
}

bool SceneStrikeDamage(void* victim, const void* damage_instance, int* amount) {
    if (g_scene_rule_count == 0 || !victim || !damage_instance || !amount) {
        return false;
    }
    const void* ability = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(damage_instance) + kDamageInstanceAbilityOffset);
    if (!ability || AbilityKeywords(ability)->scene_strike == 0) {
        return false;
    }
    int max_health = 0;
    if (!ReadAt(victim, kCharacterMaxHealthOffset, &max_health) || max_health <= 0) {
        return false;
    }
    *amount = (max_health + 1) / 2;
    return true;
}

void SceneTimerTurnBegin(void* character) {
    g_scene_timer_unit = nullptr;
    g_scene_timer_up = false;
    g_scene_timer_passed = false;
    g_scene_timer_acted = false;
    int faction = -1;
    if (!ReadAt(character, kCharacterFactionOffset, &faction) || faction != kSceneAllies) {
        return;
    }
    SceneBoard* b = SceneBoardOfBattle(character);
    if (!b) {
        return;
    }
    g_scene_timer_unit = character;
    g_scene_timer_start = GetTickCount64();
    g_scene_timer_seconds = g_scene_rules[b->rule].seconds;
}

void SceneTimerNoteAction(void* character) {
    if (character && character == g_scene_timer_unit && !g_scene_timer_up && !g_scene_timer_passed) {
        g_scene_timer_acted = true;
    }
}

bool SceneTimerAction(void* passive, void* out) {
    void* unit = g_current_turn_character;
    char* p = static_cast<char*>(passive);
    if (!unit || unit != g_scene_timer_unit || !p || !out ||
        !IsWritableAddress(p + kRealTimeLeftOffset, 0x10)) {
        return false;
    }
    double* left = reinterpret_cast<double*>(p + kRealTimeLeftOffset);
    if (g_scene_timer_acted) {
        g_scene_timer_acted = false;
        g_scene_timer_start = GetTickCount64();
        *left = static_cast<double>(g_scene_timer_seconds);
    }
    const double remaining =
        static_cast<double>(g_scene_timer_seconds) - (GetTickCount64() - g_scene_timer_start) / 1000.0;
    if (*left > remaining) {
        *left = remaining > 0.0 ? remaining : 0.0;
    }
    if (*left > 0.0) {
        return false;
    }
    if (!g_scene_timer_passed && !g_scene_timer_up) {
        g_scene_timer_up = true;
        g_scene_timer_up_tick = GetTickCount64();
    }
    *(p + kRealTimeArmedOffset) = 0;
    MemoryZeroBytes(out, 0x21 * sizeof(std::uint32_t));
    return true;
}

void SceneTimerMenuUpdate() {
    if (!g_scene_timer_up || g_scene_timer_passed) {
        return;
    }
    g_scene_timer_up = false;
    void* unit = g_scene_timer_unit;
    if (!unit || unit != g_current_turn_character || UnitIsDead(unit) ||
        GetTickCount64() - g_scene_timer_up_tick > kSceneTimerPassMs || IsPendingFollowUp(unit) ||
        !g_turn_manager_getter) {
        return;
    }
    void* manager = g_turn_manager_getter(unit);
    if (!manager || !IsWritableAddress(static_cast<char*>(manager) + kTurnManagerActingUnitOffset,
                                       sizeof(void*))) {
        return;
    }
    void** acting = reinterpret_cast<void**>(static_cast<char*>(manager) + kTurnManagerActingUnitOffset);
    if (*acting != unit) {
        return;
    }
    g_scene_timer_passed = true;
    Hook_CharacterEndTurn(unit);
    *acting = nullptr;
    SceneLog("scene_shift: out of time, the turn passed");
}

void SceneTimerCheckMissing() {
    if (g_scene_timer_unit && !g_scene_timer_up && !g_scene_timer_passed &&
        g_scene_timer_unit == g_current_turn_character &&
        GetTickCount64() - g_scene_timer_start > static_cast<ULONGLONG>(g_scene_timer_seconds) * 1000 + 3000) {
        LogOnce(&g_logged_scene_no_rtp, kOwner,
                "scene_shift: a timed cat has no RealTimePressure_OneUnit countdown; its turn isn't timed");
    }
}

void NoteSceneScreenOwner(void* owner, int rule) {
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(owner, &generation)) {
        return;
    }
    g_scene_screen_owner = owner;
    g_scene_screen_generation = generation;
    g_scene_screen_battle = ReadBattleKey(owner);
    g_scene_screen_rule = rule;
    const SceneRule& r = g_scene_rules[rule];
    if (g_scene_pass_added || g_scene_material_state <= 0 || !r.screen[0]) {
        return;
    }
    const void* gon = AbilityDefinitionGon(r.screen);
    void* node = gon ? GonFieldNode(gon, "scene_screen") : nullptr;
    if (GonNodeType(node) != 3) {
        LogOnce(&g_logged_scene_pass, kOwner, "scene_shift: the screen ability has no scene_screen block");
        return;
    }
    g_scene_pass_added = DispatchEffectNode(owner, "ApplyPassives", node);
    if (g_scene_pass_added) {
        LogOnce(&g_logged_scene_pass, kOwner, "scene_shift: the heartbeat pass was added to the battle");
    }
}

bool SceneScreenOwnerLive() {
    void* owner = g_scene_screen_owner;
    if (!owner) {
        return false;
    }
    if (!BulletUnitLive(owner, g_scene_screen_generation) || ReadBattleKey(owner) != g_scene_screen_battle) {
        g_scene_screen_owner = nullptr;
        return false;
    }
    return true;
}

void LoadSceneMaterial() {
    g_scene_material_state = -1;
    const char* key = nullptr;
    for (int i = 0; i < g_scene_rule_count && !key; ++i) {
        if (g_scene_rules[i].screen[0] && g_scene_rules[i].shader[0]) {
            key = g_scene_rules[i].shader;
        }
    }
    void* app = nullptr;
    if (!key || !g_string_assign || !g_game_base ||
        !PrologueMatches(g_game_base, kShaderMaterialRva, kExpectedShaderMaterialPrologue,
                         sizeof(kExpectedShaderMaterialPrologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetFloatRva, kExpectedMaterialSetFloatPrologue,
                         sizeof(kExpectedMaterialSetFloatPrologue)) ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), kAppGlobalRva, &app) || !app) {
        if (key) {
            Log(kOwner, "scene_shift: shader call bytes did not match; no heartbeat screen");
        }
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
    g_scene_material = g_shader_material(app, key_text, file_text);
    g_scene_material_state = g_scene_material ? 1 : -1;
    LogOnce(&g_logged_scene_material, kOwner,
            g_scene_material ? "scene_shift: heartbeat shader loaded" : "scene_shift: heartbeat shader did not load");
}

void SetSceneUniform(const char* name, float value) {
    alignas(8) unsigned char text[0x20];
    WriteShortGonString(text, name);
    g_material_set_float(g_scene_material, text, value);
}

void SceneMusicMute(bool mute) {
    if (mute) {
        AttachCollarMusic();
        LogOnce(&g_logged_scene_mute, kOwner, "scene_shift: music muted for the fight");
    }
    InterlockedExchange(&g_scene_music_mute, mute ? 1 : 0);
}

void PollSceneScreen() {
    if (g_scene_rule_count == 0) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    const float dt = g_scene_frame_tick && now > g_scene_frame_tick
                         ? static_cast<float>(now - g_scene_frame_tick) / 1000.0f : 0.0f;
    g_scene_frame_tick = now;
    if (!CombatScreenUp()) {
        g_scene_pass_added = false;
        g_scene_screen_owner = nullptr;
        g_scene_gloom = 0.0f;
        g_scene_black_until = 0;
        if (g_scene_music_mute) {
            SceneMusicMute(false);
        }
        return;
    }
    if (g_scene_material_state == 0) {
        LoadSceneMaterial();
    }
    const bool on = SceneScreenOwnerLive();
    const int rule = g_scene_screen_rule;
    const bool mute = on && rule >= 0 && rule < g_scene_rule_count && g_scene_rules[rule].mute;
    if (mute != (g_scene_music_mute != 0)) {
        SceneMusicMute(mute);
    }
    g_scene_gloom = on ? (g_scene_gloom + dt > 1.0f ? 1.0f : g_scene_gloom + dt)
                       : (g_scene_gloom - dt / 1.5f < 0.0f ? 0.0f : g_scene_gloom - dt / 1.5f);
    bool harder = false;
    if (on) {
        if (SceneBoard* b = FindSceneBoard(g_scene_screen_owner)) {
            harder = !TextEquals(b->set, g_scene_rules[b->rule].first_set);
        }
    }
    g_scene_pace = harder ? (g_scene_pace + dt > 1.0f ? 1.0f : g_scene_pace + dt)
                          : (g_scene_pace - dt < 0.0f ? 0.0f : g_scene_pace - dt);
    const float bpm = 60.0f + 26.0f * g_scene_pace;
    g_scene_beat += dt * bpm / 60.0f;
    g_scene_beat -= static_cast<float>(static_cast<int>(g_scene_beat));
    if (g_scene_material_state > 0) {
        SetSceneUniform("timer", static_cast<float>(now % 3600000ull) / 1000.0f);
        SetSceneUniform("gloom", g_scene_pass_added ? g_scene_gloom : 0.0f);
        SetSceneUniform("beat", g_scene_beat);
        SetSceneUniform("pace", g_scene_pace);
    }
}

bool SceneBlackVisible() {
    return g_scene_black_until > GetTickCount64() && CombatScreenUp();
}

void DrawSceneBlack(int width, int height) {
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG left = g_scene_black_until > now ? g_scene_black_until - now : 0;
    const float a = left >= kSceneBlackFadeMs ? 1.0f : static_cast<float>(left) / kSceneBlackFadeMs;
    const OverlayColor black = {0.0f, 0.0f, 0.0f, a};
    GradientRect(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), black, black, black, black);
}
