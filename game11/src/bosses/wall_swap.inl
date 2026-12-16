constexpr int kMaxWallSwapRules = 2;
constexpr int kMaxWallSwapLevels = 64;
constexpr int kMaxWallSwapWalls = 80;
constexpr int kMaxWallSwapKinds = 8;
constexpr int kMaxWallSwapBoards = 2;
constexpr int kWallSwapWarn = 1;
constexpr int kWallSwapStrike = 2;
constexpr int kWallSwapPlace = 3;
constexpr int kWallSwapMatchPercent = 60;

struct WallSwapKind {
    int spawn;
    char object[kSceneNameBuf];
};

struct WallSwapRule {
    char tag[kIdBufSize];
    char folder[96];
    char warn[kSceneNameBuf];
    char strike[kSceneNameBuf];
    char weather[kSceneNameBuf];
    char place[kMaxScenePlace][kSceneNameBuf];
    int place_count;
    WallSwapKind kinds[kMaxWallSwapKinds];
    int kind_count;
};
WallSwapRule g_wall_swap_rules[kMaxWallSwapRules] = {};
int g_wall_swap_rule_count = 0;

struct WallSwapLevel {
    int rule;
    char name[40];
    int partner;
    int count;
    signed char walls[kMaxWallSwapWalls][2];
    unsigned char kind[kMaxWallSwapWalls];
};
WallSwapLevel g_wall_swap_levels[kMaxWallSwapLevels] = {};
int g_wall_swap_level_count = 0;

struct WallSwapBoard {
    void* owner;
    std::uint64_t generation;
    const void* data;
    void* battle;
    int rule;
    int level;
    int landing_count;
    signed char landing[kMaxWallSwapWalls][2];
    unsigned char landing_kind[kMaxWallSwapWalls];
    int place_next;
    bool warned;
    bool weather;
};
WallSwapBoard g_wall_swap_boards[kMaxWallSwapBoards] = {};

void* g_wall_swap_reference = nullptr;
std::uint64_t g_wall_swap_reference_generation = 0;

volatile LONG g_wall_swap_logs = 0;
volatile LONG g_logged_wall_swap_no_board = 0;
volatile LONG g_logged_wall_swap_weather = 0;

void __fastcall Hook_CharacterEndMove(void* character, bool flag);

void WallSwapLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_wall_swap_logs) <= 120) {
        Log(kOwner, text);
    }
}

bool WallSwapReadU16(const unsigned char* d, DWORD size, DWORD at, int* out) {
    if (at + 2 > size) {
        return false;
    }
    *out = d[at] | (d[at + 1] << 8);
    return true;
}

bool WallSwapReadU32(const unsigned char* d, DWORD size, DWORD at, DWORD* out) {
    if (at + 4 > size) {
        return false;
    }
    *out = d[at] | (d[at + 1] << 8) | (d[at + 2] << 16) | (static_cast<DWORD>(d[at + 3]) << 24);
    return true;
}

bool WallSwapReadLevel(const char* path, const WallSwapRule& r, WallSwapLevel* lv) {
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    const DWORD size = GetFileSize(file, nullptr);
    if (size < 36 || size == INVALID_FILE_SIZE || size > 256u * 1024u) {
        CloseHandle(file);
        return false;
    }
    unsigned char* d = static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), 0, size));
    if (!d) {
        CloseHandle(file);
        return false;
    }
    DWORD read = 0;
    const BOOL ok = ReadFile(file, d, size, &read, nullptr);
    CloseHandle(file);
    bool good = false;
    DWORD width = 0, height = 0, records = 0;
    if (ok && read == size && WallSwapReadU32(d, size, 4, &width) && WallSwapReadU32(d, size, 8, &height) &&
        WallSwapReadU32(d, size, 16, &records) && width > 0 && height > 0 && width <= 64 && height <= 64) {
        DWORD at = 36;
        good = true;
        for (int s = 0; s < 2 && good; ++s) {
            DWORD len = 0;
            good = WallSwapReadU32(d, size, at, &len) && len < 256;
            at += 4 + len;
        }
        at += 8 + width * height * 2;
        for (DWORD i = 0; good && i < records; ++i) {
            int x = 0, y = 0, id = 0, wave = 0;
            if (!WallSwapReadU16(d, size, at, &x) || !WallSwapReadU16(d, size, at + 2, &y) ||
                !WallSwapReadU16(d, size, at + 4, &id) || !WallSwapReadU16(d, size, at + 6, &wave)) {
                good = false;
                break;
            }
            at += 8;
            if (id == 0xFFFF) {
                int n = 0;
                if (!WallSwapReadU16(d, size, at, &n)) {
                    good = false;
                    break;
                }
                at += 2 + 4 * static_cast<DWORD>(n);
                continue;
            }
            for (int k = 0; k < r.kind_count; ++k) {
                if (r.kinds[k].spawn == id && x < kSceneSide && y < kSceneSide && lv->count < kMaxWallSwapWalls) {
                    lv->walls[lv->count][0] = static_cast<signed char>(x);
                    lv->walls[lv->count][1] = static_cast<signed char>(y);
                    lv->kind[lv->count] = static_cast<unsigned char>(k);
                    ++lv->count;
                    break;
                }
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, d);
    return good;
}

void WallSwapLinkPartners(int rule) {
    for (int i = 0; i < g_wall_swap_level_count; ++i) {
        WallSwapLevel& a = g_wall_swap_levels[i];
        if (a.rule != rule) {
            continue;
        }
        a.partner = -1;
        const int len = static_cast<int>(StringLength(a.name));
        const char last = len >= 2 ? a.name[len - 1] : 0;
        if ((last != 'a' && last != 'b') || a.name[len - 2] < '0' || a.name[len - 2] > '9') {
            continue;
        }
        char want[40];
        lstrcpynA(want, a.name, sizeof(want));
        want[len - 1] = last == 'a' ? 'b' : 'a';
        for (int j = 0; j < g_wall_swap_level_count; ++j) {
            if (g_wall_swap_levels[j].rule == rule && TextEquals(g_wall_swap_levels[j].name, want)) {
                a.partner = j;
                break;
            }
        }
    }
}

void WallSwapLoadFolder(int rule) {
    const WallSwapRule& r = g_wall_swap_rules[rule];
    char pattern[MAX_PATH];
    if (!FolderLevelDiskPath(r.folder, "\\*.lvl", pattern, sizeof(pattern))) {
        return;
    }
    WIN32_FIND_DATAA found{};
    HANDLE find = FindFirstFileA(pattern, &found);
    if (find == INVALID_HANDLE_VALUE) {
        Log(kOwner, "wall_swap: the level folder has no levels");
        return;
    }
    do {
        const SIZE_T len = StringLength(found.cFileName);
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || len <= 4 || len - 4 >= 40 ||
            g_wall_swap_level_count >= kMaxWallSwapLevels) {
            continue;
        }
        char rel[MAX_PATH];
        char path[MAX_PATH];
        wsprintfA(rel, "%s\\%s", r.folder, found.cFileName);
        if (!FolderLevelDiskPath(rel, "", path, sizeof(path))) {
            continue;
        }
        WallSwapLevel& lv = g_wall_swap_levels[g_wall_swap_level_count];
        MemoryZeroBytes(&lv, sizeof(lv));
        lv.rule = rule;
        lv.partner = -1;
        MemoryCopyBytes(lv.name, found.cFileName, len - 4);
        lv.name[len - 4] = 0;
        if (WallSwapReadLevel(path, r, &lv)) {
            ++g_wall_swap_level_count;
        }
    } while (FindNextFileA(find, &found));
    FindClose(find);
    WallSwapLinkPartners(rule);
}

int WallSwapParseKinds(const char* args, WallSwapKind* out) {
    char text[kMaxWallSwapKinds * (kSceneNameBuf + 8)] = {};
    GetRuleArg(args, "walls", text, sizeof(text));
    int count = 0;
    for (const char* c = text; *c && count < kMaxWallSwapKinds;) {
        int n = 0;
        while (c[n] && c[n] != ',') {
            ++n;
        }
        int colon = 0;
        while (colon < n && c[colon] != ':') {
            ++colon;
        }
        char number[12] = {};
        if (colon > 0 && colon < 11 && colon < n - 1 && n - colon - 1 < kSceneNameBuf) {
            MemoryCopyBytes(number, c, colon);
            int id = 0;
            if (SceneInt(number, &id) && id > 0) {
                out[count].spawn = id;
                MemoryCopyBytes(out[count].object, c + colon + 1, n - colon - 1);
                out[count].object[n - colon - 1] = 0;
                ++count;
            }
        }
        c += c[n] ? n + 1 : n;
    }
    return count;
}

void BuildWallSwapRules() {
    g_wall_swap_rule_count = 0;
    g_wall_swap_level_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_wall_swap_rule_count < kMaxWallSwapRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "wall_swap") || !rule.passive[0]) {
            continue;
        }
        WallSwapRule& r = g_wall_swap_rules[g_wall_swap_rule_count];
        r = {};
        CopyRuleText(r.tag, sizeof(r.tag), rule.passive);
        if (!GetRuleArg(rule.args, "folder", r.folder, sizeof(r.folder)) || !r.folder[0] ||
            !GetRuleArg(rule.args, "warn", r.warn, sizeof(r.warn)) || !r.warn[0] ||
            !GetRuleArg(rule.args, "strike", r.strike, sizeof(r.strike)) || !r.strike[0]) {
            Log(kOwner, "wall_swap: a rule needs folder=, warn= and strike=");
            continue;
        }
        for (int c = 0; r.folder[c]; ++c) {
            if (r.folder[c] == '/') {
                r.folder[c] = '\\';
            }
        }
        GetRuleArg(rule.args, "weather", r.weather, sizeof(r.weather));
        r.place_count = SceneRuleList(rule.args, "place", r.place);
        r.kind_count = WallSwapParseKinds(rule.args, r.kinds);
        const int before = g_wall_swap_level_count;
        WallSwapLoadFolder(g_wall_swap_rule_count);
        int pairs = 0;
        for (int l = before; l < g_wall_swap_level_count; ++l) {
            if (g_wall_swap_levels[l].partner >= 0) {
                ++pairs;
            }
        }
        char text[200];
        wsprintfA(text, "wall_swap ready: %s, %d wall kind(s), %d level(s), %d with a partner", r.tag, r.kind_count,
                  g_wall_swap_level_count - before, pairs);
        Log(kOwner, text);
        ++g_wall_swap_rule_count;
    }
}

int WallSwapRuleFor(void* character) {
    for (int i = 0; i < g_wall_swap_rule_count; ++i) {
        if (BulletUnitHasTag(character, g_wall_swap_rules[i].tag)) {
            return i;
        }
    }
    return -1;
}

WallSwapBoard* FindWallSwapBoard(void* owner) {
    std::uint64_t generation = 0;
    if (!owner || !ReadCharacterGeneration(owner, &generation)) {
        return nullptr;
    }
    void* battle = ReadBattleKey(owner);
    const void* data = BulletUnitData(owner);
    for (WallSwapBoard& b : g_wall_swap_boards) {
        if (b.owner == owner && b.generation == generation && b.battle == battle && b.data == data) {
            return &b;
        }
    }
    return nullptr;
}

WallSwapBoard* NewWallSwapBoard(void* owner, int rule) {
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(owner, &generation)) {
        return nullptr;
    }
    WallSwapBoard* slot = nullptr;
    for (WallSwapBoard& b : g_wall_swap_boards) {
        if (!b.owner || !BulletUnitLive(b.owner, b.generation) || ReadBattleKey(b.owner) != b.battle ||
            BulletUnitData(b.owner) != b.data) {
            slot = &b;
            break;
        }
    }
    if (!slot) {
        slot = &g_wall_swap_boards[0];
    }
    MemoryZeroBytes(slot, sizeof(WallSwapBoard));
    slot->owner = owner;
    slot->generation = generation;
    slot->data = BulletUnitData(owner);
    slot->battle = ReadBattleKey(owner);
    slot->rule = rule;
    slot->level = -1;
    return slot;
}

int WallSwapBoardIndex(const WallSwapBoard* b) {
    return static_cast<int>(b - g_wall_swap_boards);
}

WallSwapBoard* TakeWallSwapStep(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxWallSwapBoards)) {
        return nullptr;
    }
    WallSwapBoard& b = g_wall_swap_boards[payload];
    if (!b.owner || !BulletUnitLive(b.owner, b.generation) || ReadBattleKey(b.owner) != b.battle) {
        return nullptr;
    }
    return &b;
}

void QueueWallSwapStep(WallSwapBoard& b, QueuedCallbackRun run) {
    const std::uintptr_t payload = static_cast<std::uintptr_t>(WallSwapBoardIndex(&b));
    if (!QueueGameCallback(b.owner, run, payload)) {
        run(payload);
    }
}

void* WallSwapReference(const WallSwapBoard& b) {
    int w = 0, h = 0;
    if (ReadTacticsGridSize(b.owner, &w, &h) && w > 0 && h > 0) {
        return b.owner;
    }
    void* ref = g_wall_swap_reference;
    if (ref && BulletUnitLive(ref, g_wall_swap_reference_generation) && ReadBattleKey(ref) == b.battle &&
        ReadTacticsGridSize(ref, &w, &h) && w > 0 && h > 0) {
        return ref;
    }
    return nullptr;
}

void* WallSwapPieceAt(void* reference, int x, int y) {
    const void* const* objects = nullptr;
    std::uint32_t count = 0;
    if (!ReadBoardCellObjects(reference, BoardPosition{x, y}, &objects, &count)) {
        return nullptr;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        void* character = nullptr;
        if (TacticsObjectLayer(objects[i]) == kTacticsLayerAll && ReadTacticsObjectCharacter(objects[i], &character) &&
            character) {
            return character;
        }
    }
    return nullptr;
}

bool WallSwapLevelHas(const WallSwapLevel& lv, int x, int y) {
    for (int i = 0; i < lv.count; ++i) {
        if (lv.walls[i][0] == x && lv.walls[i][1] == y) {
            return true;
        }
    }
    return false;
}

int WallSwapMatchLevel(const WallSwapBoard& b, void* reference) {
    int width = 0, height = 0;
    if (!reference || !ReadTacticsGridSize(reference, &width, &height)) {
        return -1;
    }
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    static unsigned char live[kSceneSide * kSceneSide];
    MemoryZeroBytes(live, sizeof(live));
    int live_count = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (WallSwapPieceAt(reference, x, y)) {
                live[y * kSceneSide + x] = 1;
                ++live_count;
            }
        }
    }
    int best = -1;
    int best_score = -1;
    for (int i = 0; i < g_wall_swap_level_count; ++i) {
        const WallSwapLevel& lv = g_wall_swap_levels[i];
        if (lv.rule != b.rule || lv.partner < 0) {
            continue;
        }
        int both = 0;
        for (int w = 0; w < lv.count; ++w) {
            const int x = lv.walls[w][0], y = lv.walls[w][1];
            if (x < width && y < height && live[y * kSceneSide + x]) {
                ++both;
            }
        }
        const int either = live_count + lv.count - both;
        const int score = either > 0 ? both * 100 / either : 0;
        if (score > best_score) {
            best_score = score;
            best = i;
        }
    }
    char text[160];
    wsprintfA(text, "wall_swap: the board is %s (%d in 100 alike, %d walls on it)",
              best >= 0 ? g_wall_swap_levels[best].name : "none", best_score, live_count);
    WallSwapLog(text);
    return best_score >= kWallSwapMatchPercent ? best : -1;
}

int WallSwapLanding(int from, int to, signed char (*tiles)[2], unsigned char* kinds, int capacity) {
    if (from < 0 || to < 0) {
        return 0;
    }
    const WallSwapLevel& a = g_wall_swap_levels[from];
    const WallSwapLevel& z = g_wall_swap_levels[to];
    int count = 0;
    for (int i = 0; i < z.count && count < capacity; ++i) {
        if (!WallSwapLevelHas(a, z.walls[i][0], z.walls[i][1])) {
            tiles[count][0] = z.walls[i][0];
            tiles[count][1] = z.walls[i][1];
            if (kinds) {
                kinds[count] = z.kind[i];
            }
            ++count;
        }
    }
    return count;
}

WallSwapBoard* WallSwapBoardOfCaster(void* caster) {
    for (WallSwapBoard& b : g_wall_swap_boards) {
        if (b.owner && b.owner == caster) {
            return FindWallSwapBoard(caster);
        }
    }
    return nullptr;
}

int WallSwapTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out, int capacity) {
    WallSwapBoard* b = WallSwapBoardOfCaster(caster);
    if (!b || !k || !out || b->level < 0) {
        return 0;
    }
    int count = 0;
    if (k->wall_swap == kWallSwapWarn) {
        static signed char next[kMaxWallSwapWalls][2];
        const int n = WallSwapLanding(b->level, g_wall_swap_levels[b->level].partner, next, nullptr,
                                      kMaxWallSwapWalls);
        for (int i = 0; i < n; ++i) {
            SceneAddTile(out, capacity, &count, next[i][0], next[i][1]);
        }
    } else if (k->wall_swap == kWallSwapStrike) {
        for (int i = 0; i < b->landing_count; ++i) {
            SceneAddTile(out, capacity, &count, b->landing[i][0], b->landing[i][1]);
        }
    } else if (k->wall_swap == kWallSwapPlace) {
        const WallSwapRule& r = g_wall_swap_rules[b->rule];
        void* reference = WallSwapReference(*b);
        for (int i = 0; i < b->landing_count; ++i) {
            const int kind = b->landing_kind[i];
            if (kind < r.kind_count && TextEquals(r.kinds[kind].object, k->wall_swap_object) &&
                (!reference ||
                 !FindBlockerAtPosition(reference, BoardPosition{b->landing[i][0], b->landing[i][1]}))) {
                SceneAddTile(out, capacity, &count, b->landing[i][0], b->landing[i][1]);
            }
        }
    }
    return count;
}

void RunWallSwapWarn(std::uintptr_t payload) {
    WallSwapBoard* b = TakeWallSwapStep(payload);
    if (!b) {
        return;
    }
    const WallSwapRule& r = g_wall_swap_rules[b->rule];
    if (g_character_cancel_primed) {
        g_character_cancel_primed(b->owner);
    }
    b->warned = b->level >= 0 && CastUnitAbilityAt(b->owner, r.warn, BoardPosition{0, 0}, nullptr, true);
    if (!b->warned) {
        WallSwapLog("wall_swap: the owner could not warn (no board read, or no warn ability)");
    }
}

void RunWallSwapPlace(std::uintptr_t payload) {
    WallSwapBoard* b = TakeWallSwapStep(payload);
    if (!b) {
        return;
    }
    const WallSwapRule& r = g_wall_swap_rules[b->rule];
    while (b->place_next < r.place_count) {
        const char* ability = r.place[b->place_next++];
        char object[kSceneNameBuf] = {};
        if (!ScenePlaceObject(ability, object, sizeof(object))) {
            continue;
        }
        bool wanted = false;
        for (int i = 0; i < b->landing_count && !wanted; ++i) {
            const int kind = b->landing_kind[i];
            wanted = kind < r.kind_count && TextEquals(r.kinds[kind].object, object);
        }
        if (!wanted) {
            continue;
        }
        if (CastUnitAbilityAt(b->owner, ability, BoardPosition{b->landing[0][0], b->landing[0][1]})) {
            QueueWallSwapStep(*b, &RunWallSwapPlace);
            return;
        }
        char text[128];
        wsprintfA(text, "wall_swap: the owner has no %s; those walls are missing", ability);
        WallSwapLog(text);
    }
    char text[128];
    wsprintfA(text, "wall_swap: the board is now %s (%d new wall(s))", g_wall_swap_levels[b->level].name,
              b->landing_count);
    WallSwapLog(text);
    QueueWallSwapStep(*b, &RunWallSwapWarn);
}

bool WallSwapIsLanding(const WallSwapBoard& b, int x, int y) {
    for (int i = 0; i < b.landing_count; ++i) {
        if (b.landing[i][0] == x && b.landing[i][1] == y) {
            return true;
        }
    }
    return false;
}

int WallSwapFootprint(void* unit, void* reference, const BoardPosition& anchor, int width, int height,
                      BoardPosition* out) {
    int n = 0;
    for (int dy = -3; dy <= 3; ++dy) {
        for (int dx = -3; dx <= 3; ++dx) {
            const BoardPosition p = {anchor.x + dx, anchor.y + dy};
            if (p.x >= 0 && p.y >= 0 && p.x < width && p.y < height && n < 49 &&
                FindCharacterAtPosition(reference, p) == unit) {
                out[n++] = BoardPosition{dx, dy};
            }
        }
    }
    if (n == 0) {
        out[n++] = BoardPosition{0, 0};
    }
    return n;
}

bool WallSwapFreeSpot(const WallSwapBoard& b, void* unit, void* reference, int width, int height,
                      const BoardPosition& from, const BoardPosition* foot, int foot_count,
                      const unsigned char* taken, BoardPosition* out) {
    int best = 1 << 30;
    for (int ty = 0; ty < height; ++ty) {
        for (int tx = 0; tx < width; ++tx) {
            bool fits = true;
            for (int f = 0; f < foot_count && fits; ++f) {
                const int x = tx + foot[f].x, y = ty + foot[f].y;
                if (x < 0 || y < 0 || x >= width || y >= height || taken[y * kSceneSide + x] ||
                    WallSwapIsLanding(b, x, y)) {
                    fits = false;
                    break;
                }
                void* blocker = FindBlockerAtPosition(reference, BoardPosition{x, y});
                fits = !blocker || blocker == unit;
            }
            if (!fits) {
                continue;
            }
            const int d = (tx > from.x ? tx - from.x : from.x - tx) + (ty > from.y ? ty - from.y : from.y - ty);
            if (d > 0 && d < best) {
                best = d;
                *out = BoardPosition{tx, ty};
            }
        }
    }
    return best < (1 << 30);
}

void RunWallSwapClear(std::uintptr_t payload) {
    WallSwapBoard* b = TakeWallSwapStep(payload);
    if (!b) {
        return;
    }
    void* reference = WallSwapReference(*b);
    int width = 0, height = 0;
    if (!reference || !ReadTacticsGridSize(reference, &width, &height) || !g_original_tactics_move) {
        WallSwapLog("wall_swap: no board to swap on");
        return;
    }
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    static unsigned char taken[kSceneSide * kSceneSide];
    MemoryZeroBytes(taken, sizeof(taken));
    void* done[kMaxWallSwapWalls] = {};
    int moved = 0;
    for (int i = 0; i < b->landing_count; ++i) {
        const BoardPosition at{b->landing[i][0], b->landing[i][1]};
        void* unit = FindCharacterAtPosition(reference, at);
        bool seen = false;
        for (int k = 0; k < moved && !seen; ++k) {
            seen = done[k] == unit;
        }
        if (!unit || unit == b->owner || seen) {
            continue;
        }
        void* object = FindCharacterTacticsObject(unit);
        BoardPosition anchor{};
        if (!object || !ReadTacticsPosition(object, &anchor)) {
            continue;
        }
        BoardPosition foot[49];
        const int foot_count = WallSwapFootprint(unit, reference, anchor, width, height, foot);
        BoardPosition to{};
        if (!WallSwapFreeSpot(*b, unit, reference, width, height, anchor, foot, foot_count, taken, &to)) {
            WallSwapLog("wall_swap: a unit on a new wall's tile had nowhere to go");
            continue;
        }
        for (int f = 0; f < foot_count; ++f) {
            taken[(to.y + foot[f].y) * kSceneSide + to.x + foot[f].x] = 1;
        }
        g_original_tactics_move(object, PackBoardPosition(to), true, true);
        if (!UnitIsDead(unit)) {
            Hook_CharacterEndMove(unit, true);
        }
        done[moved++] = unit;
    }
    const int from = b->level;
    const int to = g_wall_swap_levels[from].partner;
    const WallSwapLevel& old_level = g_wall_swap_levels[from];
    const WallSwapLevel& new_level = g_wall_swap_levels[to];
    int gone = 0;
    for (int i = 0; i < old_level.count; ++i) {
        const int x = old_level.walls[i][0], y = old_level.walls[i][1];
        if (WallSwapLevelHas(new_level, x, y)) {
            continue;
        }
        void* piece = WallSwapPieceAt(reference, x, y);
        if (piece && DispatchVanillaEffect(piece, "DeleteObject", 1, b->owner)) {
            ++gone;
        }
    }
    b->level = to;
    b->place_next = 0;
    char text[160];
    wsprintfA(text, "wall_swap: %s -> %s, %d unit(s) moved off, %d wall(s) gone", old_level.name, new_level.name,
              moved, gone);
    WallSwapLog(text);
    QueueWallSwapStep(*b, &RunWallSwapPlace);
}

void SendWallSwapWeather(WallSwapBoard& b) {
    b.weather = true;
    const WallSwapRule& r = g_wall_swap_rules[b.rule];
    if (!r.weather[0]) {
        return;
    }
    const void* gon = AbilityDefinitionGon(r.weather);
    void* node = gon ? GetGonFieldValue(gon, "wall_swap_weather") : nullptr;
    const bool sent = node && DispatchEffectNode(b.owner, "EnableWeather", node);
    LogOnce(&g_logged_wall_swap_weather, kOwner,
            sent ? "wall_swap: the weather went out" : "wall_swap: the weather ability has no wall_swap_weather");
}

void RunWallSwapTurn(std::uintptr_t payload) {
    WallSwapBoard* b = TakeWallSwapStep(payload);
    if (!b) {
        return;
    }
    if (!b->weather) {
        SendWallSwapWeather(*b);
    }
    void* reference = WallSwapReference(*b);
    if (!reference) {
        WallSwapLog("wall_swap: no unit to read the board from yet; this turn only waits");
        b->warned = false;
        return;
    }
    const int level = WallSwapMatchLevel(*b, reference);
    if (level < 0) {
        LogOnce(&g_logged_wall_swap_no_board, kOwner,
                "wall_swap: the board isn't one of the folder's pairs; no swaps this fight");
        b->level = -1;
        b->warned = false;
        return;
    }
    b->level = level;
    const bool swap = b->warned;
    b->warned = false;
    if (!swap) {
        QueueWallSwapStep(*b, &RunWallSwapWarn);
        return;
    }
    b->landing_count = WallSwapLanding(level, g_wall_swap_levels[level].partner, b->landing, b->landing_kind,
                                       kMaxWallSwapWalls);
    const WallSwapRule& r = g_wall_swap_rules[b->rule];
    if (b->landing_count > 0 &&
        !CastUnitAbilityAt(b->owner, r.strike, BoardPosition{b->landing[0][0], b->landing[0][1]})) {
        WallSwapLog("wall_swap: the owner has no strike ability; nothing was hit");
    }
    QueueWallSwapStep(*b, &RunWallSwapClear);
}

void WallSwapTurnBegin(void* character) {
    if (g_wall_swap_rule_count == 0 || !character) {
        return;
    }
    const int rule = WallSwapRuleFor(character);
    if (rule < 0) {
        std::uint64_t generation = 0;
        if (ReadCharacterGeneration(character, &generation)) {
            g_wall_swap_reference = character;
            g_wall_swap_reference_generation = generation;
        }
        return;
    }
    WallSwapBoard* b = FindWallSwapBoard(character);
    if (!b) {
        b = NewWallSwapBoard(character, rule);
    }
    if (b) {
        QueueWallSwapStep(*b, &RunWallSwapTurn);
    }
}

bool WallSwapWarnApplyAtTile(void* ability) {
    return g_wall_swap_rule_count > 0 && AbilityKeywords(ability)->wall_swap == kWallSwapWarn;
}
