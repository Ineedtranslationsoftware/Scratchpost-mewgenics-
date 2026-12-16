constexpr int kMaxVisionRules = 2;
constexpr int kMaxVisionUnits = 64;
constexpr ULONGLONG kVisionRefreshMs = 100;
constexpr int kVisionEnemies = 2;

struct VisionRule {
    char tag[kIdBufSize];
    char door[kSceneNameBuf];
    char window[kSceneNameBuf];
    bool seen_turn;
};
VisionRule g_vision_rules[kMaxVisionRules] = {};
int g_vision_rule_count = 0;

struct VisionBattle {
    void* owner;
    std::uint64_t generation;
    void* battle;
    int rule;
    bool counted;
    bool windows_done;
    bool doors_done;
    int window_count;
    signed char windows[kMaxVisionUnits][2];
    int asleep_count;
    void* asleep[kMaxVisionUnits];
    std::uint64_t asleep_generation[kMaxVisionUnits];
    int alerted_count;
    void* alerted[kMaxVisionUnits];
    std::uint64_t alerted_generation[kMaxVisionUnits];
};
VisionBattle g_vision = {};

void* g_mirage_dark_entity = nullptr;
void PollMirageDark();
void* g_vision_hidden[kMaxVisionUnits] = {};
int g_vision_hidden_count = 0;
ULONGLONG g_vision_tick = 0;
void* g_vision_doors_battle = nullptr;

volatile LONG g_vision_logs = 0;

void VisionLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_vision_logs) <= 60) {
        Log(kOwner, text);
    }
}

void BuildVisionRules() {
    g_vision_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_vision_rule_count < kMaxVisionRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "vision") || !rule.passive[0]) {
            continue;
        }
        VisionRule& r = g_vision_rules[g_vision_rule_count];
        r = {};
        CopyRuleText(r.tag, sizeof(r.tag), rule.passive);
        GetRuleArg(rule.args, "door", r.door, sizeof(r.door));
        GetRuleArg(rule.args, "window", r.window, sizeof(r.window));
        char flag[16] = {};
        r.seen_turn = GetRuleArg(rule.args, "seen_turn", flag, sizeof(flag)) && TextEquals(flag, "true");
        char text[160];
        wsprintfA(text, "vision ready: %s (door %s, window %s%s)", r.tag, r.door[0] ? r.door : "none",
                  r.window[0] ? r.window : "none", r.seen_turn ? ", seen_turn" : "");
        Log(kOwner, text);
        ++g_vision_rule_count;
    }
}

bool VisionOn() {
    if (g_vision_rule_count == 0 || !g_vision.owner) {
        return false;
    }
    if (!BulletUnitLive(g_vision.owner, g_vision.generation) || ReadBattleKey(g_vision.owner) != g_vision.battle) {
        g_vision.owner = nullptr;
        g_vision_hidden_count = 0;
        return false;
    }
    return true;
}

int VisionFaction(void* unit) {
    int faction = -1;
    return ReadAt(unit, kCharacterFactionOffset, &faction) ? faction : -1;
}

bool VisionAlive(void* unit) {
    int health = 0;
    return unit && ReadAt(unit, kCharacterCurrentHealthOffset, &health) && health > 0 && !UnitIsDead(unit);
}

bool VisionIsPiece(void* unit) {
    const unsigned char* p = static_cast<const unsigned char*>(unit);
    return !IsReadableAddress(p + kCharacterStaticOffset, 1) || p[kCharacterStaticOffset] != 0 ||
           !IsReadableAddress(p + kCharacterBounceExcludedOffset, 1) || p[kCharacterBounceExcludedOffset] != 0;
}

bool VisionEnemy(void* unit) {
    return unit && unit != g_vision.owner && VisionFaction(unit) == kVisionEnemies && VisionAlive(unit) &&
           !VisionIsPiece(unit);
}

bool VisionWatcher(void* unit) {
    const VisionRule& r = g_vision_rules[g_vision.rule];
    return VisionFaction(unit) == kSceneAllies && VisionAlive(unit) && !VisionIsPiece(unit) &&
           !(r.door[0] && UnitIsNamed(unit, r.door));
}

bool VisionAlerted(void* unit) {
    for (int i = 0; i < g_vision.alerted_count; ++i) {
        if (g_vision.alerted[i] == unit && CharacterGenerationIs(unit, g_vision.alerted_generation[i])) {
            return true;
        }
    }
    return false;
}

struct VisionSeenTurn {
    void* unit;
    std::uint64_t generation;
};
constexpr int kMaxVisionSeenTurns = 16;
VisionSeenTurn g_vision_seen_turns[kMaxVisionSeenTurns] = {};
volatile LONG g_logged_vision_seen_turn = 0;

void RunVisionSeenTurn(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxVisionSeenTurns)) {
        return;
    }
    const VisionSeenTurn p = g_vision_seen_turns[payload];
    g_vision_seen_turns[payload] = {};
    if (!p.unit || !CharacterGenerationIs(p.unit, p.generation) || !VisionOn() || !VisionAlive(p.unit)) {
        return;
    }
    DispatchVanillaEffect(p.unit, "TakeExtraTurn", 1);
    LogOnce(&g_logged_vision_seen_turn, kOwner, "vision: a spotted enemy got its extra turn");
}

void QueueVisionSeenTurn(void* unit, std::uint64_t generation) {
    for (int k = 0; k < kMaxVisionSeenTurns; ++k) {
        if (g_vision_seen_turns[k].unit) {
            continue;
        }
        g_vision_seen_turns[k] = {unit, generation};
        if (!QueueGameCallback(unit, &RunVisionSeenTurn, static_cast<std::uintptr_t>(k))) {
            g_vision_seen_turns[k] = {};
        }
        return;
    }
}

void VisionAlert(void* unit, bool first_check) {
    std::uint64_t generation = 0;
    if (VisionAlerted(unit) || g_vision.alerted_count >= kMaxVisionUnits || !ReadCharacterGeneration(unit, &generation)) {
        return;
    }
    g_vision.alerted[g_vision.alerted_count] = unit;
    g_vision.alerted_generation[g_vision.alerted_count] = generation;
    ++g_vision.alerted_count;
    if (!first_check && g_vision_rules[g_vision.rule].seen_turn) {
        QueueVisionSeenTurn(unit, generation);
    }
    for (int i = 0; i < g_vision.asleep_count; ++i) {
        if (g_vision.asleep[i] == unit) {
            SetTakesTurns(unit, true);
            g_vision.asleep[i] = g_vision.asleep[--g_vision.asleep_count];
            g_vision.asleep_generation[i] = g_vision.asleep_generation[g_vision.asleep_count];
            break;
        }
    }
    VisionLog("vision: an enemy saw the cats and is awake");
}

void VisionSleep(void* unit) {
    std::uint64_t generation = 0;
    if (VisionAlerted(unit) || g_vision.asleep_count >= kMaxVisionUnits || !ReadCharacterGeneration(unit, &generation)) {
        return;
    }
    for (int i = 0; i < g_vision.asleep_count; ++i) {
        if (g_vision.asleep[i] == unit) {
            return;
        }
    }
    SetTakesTurns(unit, false);
    CancelRoundTurns(unit);
    g_vision.asleep[g_vision.asleep_count] = unit;
    g_vision.asleep_generation[g_vision.asleep_count] = generation;
    ++g_vision.asleep_count;
}

bool VisionTileBlocks(void* reference, const VisionRule& r, int x, int y) {
    void* piece = WallSwapPieceAt(reference, x, y);
    if (piece && !(r.window[0] && UnitIsNamed(piece, r.window))) {
        return true;
    }
    if (!r.door[0]) {
        return false;
    }
    void* unit = FindCharacterAtPosition(reference, BoardPosition{x, y});
    return unit && UnitIsNamed(unit, r.door) && VisionAlive(unit);
}

bool VisionLine(const unsigned char* blocks, int width, int ax, int ay, int bx, int by) {
    const int dx = bx - ax, dy = by - ay;
    const int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    const int steps = (adx > ady ? adx : ady) * 8;
    for (int i = 1; i < steps; ++i) {
        const double t = static_cast<double>(i) / steps;
        const double px = ax + 0.5 + dx * t;
        const double py = ay + 0.5 + dy * t;
        const int tx = static_cast<int>(px), ty = static_cast<int>(py);
        if ((tx == ax && ty == ay) || (tx == bx && ty == by)) {
            continue;
        }
        if (blocks[ty * kSceneSide + tx]) {
            return false;
        }
    }
    return true;
}

void VisionSetWindowCollision(void* reference, int width, int height) {
    const VisionRule& r = g_vision_rules[g_vision.rule];
    g_vision.windows_done = true;
    if (!r.window[0]) {
        return;
    }
    unsigned char wall_flags = 0;
    int windows = 0, set = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const void* const* objects = nullptr;
                std::uint32_t count = 0;
                if (!ReadBoardCellObjects(reference, BoardPosition{x, y}, &objects, &count)) {
                    continue;
                }
                for (std::uint32_t i = 0; i < count; ++i) {
                    unsigned char* object = static_cast<unsigned char*>(const_cast<void*>(objects[i]));
                    void* unit = nullptr;
                    if (!object || !IsWritableAddress(object + 0x61, 1) ||
                        !ReadTacticsObjectCharacter(object, &unit) || !unit) {
                        continue;
                    }
                    if (pass == 0) {
                        if (!wall_flags && TacticsObjectLayer(object) == kTacticsLayerAll && object[0x61]) {
                            wall_flags = object[0x61];
                        }
                    } else if (UnitIsNamed(unit, r.window)) {
                        ++windows;
                        if (g_vision.window_count < kMaxVisionUnits) {
                            g_vision.windows[g_vision.window_count][0] = static_cast<signed char>(x);
                            g_vision.windows[g_vision.window_count][1] = static_cast<signed char>(y);
                            ++g_vision.window_count;
                        }
                        if (!object[0x61] && wall_flags) {
                            object[0x61] = wall_flags;
                            ++set;
                        }
                    }
                }
            }
        }
    }
    char text[128];
    wsprintfA(text, "vision: %d window(s), %d given a wall's walking block (flags %d)", windows, set, wall_flags);
    VisionLog(text);
}

constexpr int kVisionStepBlocked = 0x4E1E;
volatile LONG g_logged_window_paths = 0;

void VisionBlockWindowPaths(const void* path_values) {
    if (!VisionOn() || g_vision.window_count == 0 || !path_values || !IsReadableAddress(path_values, 0x10)) {
        return;
    }
    int* cells = *reinterpret_cast<int* const*>(path_values);
    const int width = *reinterpret_cast<const int*>(static_cast<const char*>(path_values) + 8);
    const int height = *reinterpret_cast<const int*>(static_cast<const char*>(path_values) + 0xC);
    if (!cells || width <= 0 || height <= 0 || width > kSceneSide || height > kSceneSide ||
        !IsWritableAddress(cells, static_cast<SIZE_T>(width) * height * 12)) {
        return;
    }
    for (int i = 0; i < g_vision.window_count; ++i) {
        const int x = g_vision.windows[i][0], y = g_vision.windows[i][1];
        if (x >= 0 && y >= 0 && x < width && y < height) {
            cells[(y * width + x) * 3] = kVisionStepBlocked;
        }
    }
    LogOnce(&g_logged_window_paths, kOwner, "vision: window tiles blocked in a path build");
}

bool VisionTileHasAdjStuff(void* reference, const VisionRule& r, int width, int height, int x, int y) {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return true;
    }
    if (WallSwapPieceAt(reference, x, y)) {
        return true;
    }
    const void* const* objects = nullptr;
    std::uint32_t count = 0;
    if (!ReadBoardCellObjects(reference, BoardPosition{x, y}, &objects, &count)) {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        void* unit = nullptr;
        if (!objects[i] || !ReadTacticsObjectCharacter(objects[i], &unit) || !unit) {
            continue;
        }
        if (r.window[0] && UnitIsNamed(unit, r.window)) {
            return true;
        }
        if (TacticsObjectLayer(objects[i]) == kTacticsLayerCharacters &&
            (VisionIsPiece(unit) || (r.door[0] && UnitIsNamed(unit, r.door) && VisionAlive(unit)))) {
            return true;
        }
    }
    return false;
}

void VisionOrientDoors(void* reference, const VisionRule& r) {
    if (!reference || !r.door[0]) {
        return;
    }
    int width = 0, height = 0;
    if (!ReadTacticsGridSize(reference, &width, &height) || width <= 0 || height <= 0) {
        return;
    }
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    static constexpr BoardPosition kDirs[4] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}};
    int turned = 0;
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        BoardPosition at{};
        if (!unit || !UnitIsNamed(unit, r.door) || !VisionAlive(unit) ||
            !ReadTacticsPosition(FindCharacterTacticsObject(unit), &at)) {
            continue;
        }
        int best_score = -1;
        BoardPosition best_dir = kDirs[0];
        for (const BoardPosition& d : kDirs) {
            const bool adj_front = VisionTileHasAdjStuff(reference, r, width, height, at.x + d.x, at.y + d.y);
            const bool adj_back = VisionTileHasAdjStuff(reference, r, width, height, at.x - d.x, at.y - d.y);
            const bool adj_s1 = VisionTileHasAdjStuff(reference, r, width, height, at.x - d.y, at.y + d.x);
            const bool adj_s2 = VisionTileHasAdjStuff(reference, r, width, height, at.x + d.y, at.y - d.x);
            const int score = (adj_front ? 0 : 100) + (adj_back ? 0 : 20) +
                              10 * ((adj_s1 ? 1 : 0) + (adj_s2 ? 1 : 0));
            if (score > best_score) {
                best_score = score;
                best_dir = d;
            }
        }
        BoardRingFace(unit, best_dir);
        ++turned;
    }
    if (turned > 0) {
        char text[96];
        wsprintfA(text, "vision: oriented %d door(s) toward open side", turned);
        VisionLog(text);
    }
}

void RefreshVision() {
    g_vision_hidden_count = 0;
    if (!VisionOn()) {
        return;
    }
    void* reference = g_vision.owner;
    int width = 0, height = 0;
    if (!ReadTacticsGridSize(reference, &width, &height) || width <= 0 || height <= 0) {
        return;
    }
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    if (!g_vision.windows_done) {
        VisionSetWindowCollision(reference, width, height);
    }
    const VisionRule& r = g_vision_rules[g_vision.rule];
    if (!g_vision.doors_done) {
        g_vision.doors_done = true;
        g_vision_doors_battle = g_vision.battle;
        VisionOrientDoors(reference, r);
    }
    static unsigned char blocks[kSceneSide * kSceneSide];
    MemoryZeroBytes(blocks, sizeof(blocks));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            blocks[y * kSceneSide + x] = VisionTileBlocks(reference, r, x, y) ? 1 : 0;
        }
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    BoardPosition watchers[kMaxVisionUnits];
    int watcher_count = 0;
    for (int i = 0; i < n && watcher_count < kMaxVisionUnits; ++i) {
        BoardPosition at{};
        if (VisionWatcher(units[i]) && ReadTacticsPosition(FindCharacterTacticsObject(units[i]), &at)) {
            watchers[watcher_count++] = at;
        }
    }
    const bool first_check = !g_vision.counted;
    if (!g_vision.counted) {
        g_vision.counted = true;
        int enemies = 0, blocking = 0;
        for (int i = 0; i < n; ++i) {
            enemies += VisionEnemy(units[i]) ? 1 : 0;
        }
        for (int t = 0; t < kSceneSide * kSceneSide; ++t) {
            blocking += blocks[t];
        }
        char text[128];
        wsprintfA(text, "vision: %d watcher(s), %d enemies, %d tile(s) block sight", watcher_count, enemies, blocking);
        VisionLog(text);
    }
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        if (!VisionEnemy(unit)) {
            continue;
        }
        BoardPosition anchor{};
        if (!ReadTacticsPosition(FindCharacterTacticsObject(unit), &anchor)) {
            continue;
        }
        BoardPosition foot[49];
        const int foot_count = WallSwapFootprint(unit, reference, anchor, width, height, foot);
        bool seen = false;
        for (int w = 0; w < watcher_count && !seen; ++w) {
            for (int f = 0; f < foot_count && !seen; ++f) {
                const int x = anchor.x + foot[f].x, y = anchor.y + foot[f].y;
                seen = VisionLine(blocks, width, watchers[w].x, watchers[w].y, x, y);
            }
        }
        if (seen) {
            VisionAlert(unit, first_check);
            continue;
        }
        void* entity = nullptr;
        if (g_vision_hidden_count < kMaxVisionUnits && ReadAt(unit, 0x18, &entity) && entity) {
            g_vision_hidden[g_vision_hidden_count++] = entity;
        }
    }
}

struct VisionPush {
    void* unit;
    std::uint64_t generation;
};
constexpr int kMaxVisionPushes = 8;
VisionPush g_vision_pushes[kMaxVisionPushes] = {};
volatile LONG g_logged_window_push = 0;

bool VisionIsWindowTile(int x, int y) {
    for (int i = 0; i < g_vision.window_count; ++i) {
        if (g_vision.windows[i][0] == x && g_vision.windows[i][1] == y) {
            return true;
        }
    }
    return false;
}

bool VisionFreeSpot(void* unit, void* reference, int width, int height, const BoardPosition& from,
                    const BoardPosition* foot, int foot_count, BoardPosition* out) {
    int best = 1 << 30;
    for (int ty = 0; ty < height; ++ty) {
        for (int tx = 0; tx < width; ++tx) {
            bool fits = true;
            for (int f = 0; f < foot_count && fits; ++f) {
                const int x = tx + foot[f].x, y = ty + foot[f].y;
                if (x < 0 || y < 0 || x >= width || y >= height || VisionIsWindowTile(x, y)) {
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

void RunVisionWindowPush(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxVisionPushes)) {
        return;
    }
    VisionPush push = g_vision_pushes[payload];
    g_vision_pushes[payload] = {};
    void* unit = push.unit;
    if (!unit || !CharacterGenerationIs(unit, push.generation) || !VisionOn() || !g_original_tactics_move) {
        return;
    }
    void* reference = g_vision.owner;
    int width = 0, height = 0;
    void* object = FindCharacterTacticsObject(unit);
    BoardPosition anchor{};
    if (!object || !ReadTacticsPosition(object, &anchor) || !ReadTacticsGridSize(reference, &width, &height)) {
        return;
    }
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    BoardPosition foot[49];
    const int foot_count = WallSwapFootprint(unit, reference, anchor, width, height, foot);
    bool on_window = false;
    for (int f = 0; f < foot_count && !on_window; ++f) {
        on_window = VisionIsWindowTile(anchor.x + foot[f].x, anchor.y + foot[f].y);
    }
    BoardPosition to{};
    if (!on_window || !VisionFreeSpot(unit, reference, width, height, anchor, foot, foot_count, &to)) {
        return;
    }
    g_original_tactics_move(object, PackBoardPosition(to), true, true);
    if (!UnitIsDead(unit)) {
        Hook_CharacterEndMove(unit, true);
    }
    LogOnce(&g_logged_window_push, kOwner, "vision: a unit on a window was pushed out");
}

void VisionCheckWindows() {
    if (!VisionOn() || g_vision.window_count == 0) {
        return;
    }
    void* reference = g_vision.owner;
    for (int i = 0; i < g_vision.window_count; ++i) {
        void* unit = FindCharacterAtPosition(reference, BoardPosition{g_vision.windows[i][0], g_vision.windows[i][1]});
        std::uint64_t generation = 0;
        if (!unit || unit == g_vision.owner || !ReadCharacterGeneration(unit, &generation)) {
            continue;
        }
        int slot = -1;
        bool queued = false;
        for (int k = 0; k < kMaxVisionPushes; ++k) {
            if (g_vision_pushes[k].unit == unit) {
                queued = true;
                break;
            }
            if (slot < 0 && !g_vision_pushes[k].unit) {
                slot = k;
            }
        }
        if (queued || slot < 0) {
            continue;
        }
        g_vision_pushes[slot] = {unit, generation};
        if (!QueueGameCallback(unit, &RunVisionWindowPush, static_cast<std::uintptr_t>(slot))) {
            g_vision_pushes[slot] = {};
        }
    }
}

void PollVision() {
    PollMirageDark();
    if (g_vision_rule_count == 0 || !g_vision.owner) {
        return;
    }
    if (!CombatScreenUp()) {
        g_vision_hidden_count = 0;
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (now - g_vision_tick >= kVisionRefreshMs) {
        g_vision_tick = now;
        RefreshVision();
        VisionCheckWindows();
    }
}

bool VisionEntityHidden(void* entity) {
    if (entity && entity == g_mirage_dark_entity) {
        return true;
    }
    for (int i = 0; entity && i < g_vision_hidden_count; ++i) {
        if (g_vision_hidden[i] == entity) {
            return true;
        }
    }
    return false;
}

bool VisionSkipsDraw(void* renderer) {
    if ((g_vision_hidden_count == 0 && !g_mirage_dark_entity) || !renderer) {
        return false;
    }
    void* entity = nullptr;
    if (!ReadAt(renderer, 0x18, &entity) || !entity) {
        return false;
    }
    if (VisionEntityHidden(entity)) {
        return true;
    }
    void* acting = g_current_turn_character;
    void* acting_entity = nullptr;
    return acting && ReadAt(acting, 0x18, &acting_entity) && VisionEntityHidden(acting_entity) &&
           StdStringEquals(static_cast<char*>(renderer) + 0xD8, "CurrentTurnIndicator");
}

bool VisionUnitHidden(void* unit) {
    void* entity = nullptr;
    return unit && (g_vision_hidden_count > 0 || g_mirage_dark_entity) && ReadAt(unit, 0x18, &entity) &&
           VisionEntityHidden(entity);
}

constexpr std::uint32_t kTacticalMarkerLabelRva = 0x122B70;
constexpr unsigned char kTacticalMarkerLabelPrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
                                                          0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x55};
constexpr int kCharacterLookOffset = 0x98;
constexpr int kLookTacticalOffset = 0xD1;
using TacticalMarkerLabelFn = void*(__fastcall*)(void* unit, void* out);
TacticalMarkerLabelFn g_original_tactical_marker_label = nullptr;
int g_vision_tactical_ready = 0;
volatile LONG g_logged_tactical_hide = 0;

void* __fastcall Hook_TacticalMarkerLabel(void* unit, void* out) {
    void* result = g_original_tactical_marker_label(unit, out);
    if (!result || !VisionUnitHidden(unit) || !IsWritableAddress(result, sizeof(GameString))) {
        return result;
    }
    GameString* label = static_cast<GameString*>(result);
    char* text = label->capacity > 0x0F ? *reinterpret_cast<char**>(label->inline_or_ptr) : label->inline_or_ptr;
    if (text && IsWritableAddress(text, 1)) {
        label->size = 0;
        text[0] = 0;
    }
    char* look = nullptr;
    if (ReadAt(unit, kCharacterLookOffset, &look) && look && IsWritableAddress(look + kLookTacticalOffset, 1)) {
        look[kLookTacticalOffset] = 0;
    }
    LogOnce(&g_logged_tactical_hide, kOwner, "vision: a hidden enemy got no Tactical View marker");
    return result;
}

constexpr std::uint32_t kGridBlockerAtRva = 0x8CB530;
using GridBlockerAtFn = void*(__fastcall*)(void* grid, std::uint64_t tile, unsigned char layer);

void VisionWindowShotPath(void* ability, std::uint32_t* path) {
    if (!VisionOn() || !ability || !path || !g_game_base || !IsReadableAddress(path, sizeof(std::uint32_t) * 4)) {
        return;
    }
    const VisionRule& r = g_vision_rules[g_vision.rule];
    void* caster = nullptr;
    void* grid = nullptr;
    int range = 0;
    unsigned char piercing = 0;
    if (!r.window[0] || !ReadAt(ability, 0x10, &caster) || !caster || !ReadAt(ability, 0x20, &grid) || !grid ||
        !ReadAt(ability, 0xFC, &range) || !ReadAt(ability, 0x17A, &piercing) || piercing) {
        return;
    }
    void* caster_object = nullptr;
    unsigned char layer = 0;
    int width = 0, height = 0;
    BoardPosition from{};
    if (!ReadAt(caster, 0x60, &caster_object) || !caster_object ||
        !ReadAt(caster_object, 0x70, &layer) || !ReadAt(grid, 0xB8, &width) || !ReadAt(grid, 0xBC, &height) ||
        !ReadTacticsPosition(caster_object, &from)) {
        return;
    }
    auto blocker_at = reinterpret_cast<GridBlockerAtFn>(g_game_base + kGridBlockerAtRva);
    const std::uint32_t count = path[1];
    int* records = *reinterpret_cast<int**>(path + 2);
    if (!records || count == 0 || count > path[0] || !IsWritableAddress(records, count * 24)) {
        return;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        int* rec = records + i * 6;
        const int dx = rec[0], dy = rec[1];
        int x = rec[4], y = rec[5];
        if ((dx == 0 && dy == 0) || x < 0 || y < 0 || x >= width || y >= height) {
            continue;
        }
        void* at = blocker_at(grid, PackBoardPosition(BoardPosition{x, y}), layer);
        if (!at || !UnitIsNamed(at, r.window)) {
            continue;
        }
        for (;;) {
            const int nx = x + dx, ny = y + dy;
            const int adx = nx > from.x ? nx - from.x : from.x - nx;
            const int ady = ny > from.y ? ny - from.y : from.y - ny;
            if (nx < 0 || ny < 0 || nx >= width || ny >= height || (adx > ady ? adx : ady) > range) {
                break;
            }
            x = nx;
            y = ny;
            void* next = blocker_at(grid, PackBoardPosition(BoardPosition{x, y}), layer);
            if (next && next != caster && !UnitIsNamed(next, r.window)) {
                break;
            }
        }
        rec[4] = x;
        rec[5] = y;
    }
}

constexpr std::uint32_t kHoverPickReturnRvas[] = {0x83A1E5, 0x83A216};
constexpr unsigned char kGridBlockerAtPrologue[] = {0x48, 0x8B, 0xC2, 0x45, 0x0F, 0xB6, 0xC8, 0x48,
                                                    0xC1, 0xE8, 0x20, 0x4C, 0x8B, 0xC1, 0x85, 0xD2};
GridBlockerAtFn g_original_grid_blocker_at = nullptr;
volatile LONG g_logged_hover_hide = 0;

void* __fastcall Hook_GridBlockerAt(void* grid, std::uint64_t tile, unsigned char layer) {
    void* found = g_original_grid_blocker_at(grid, tile, layer);
    if (!found || g_vision_hidden_count == 0) {
        return found;
    }
    const std::uintptr_t back = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base;
    if ((back == kHoverPickReturnRvas[0] || back == kHoverPickReturnRvas[1]) && VisionUnitHidden(found)) {
        LogOnce(&g_logged_hover_hide, kOwner, "vision: hovering a hidden enemy shows nothing");
        return nullptr;
    }
    return found;
}

bool InstallVisionHook(std::uint32_t rva, const unsigned char* prologue, SIZE_T prologue_size, void* hook,
                       void** original, const char* what) {
    char text[160];
    if (!PrologueMatches(g_game_base, rva, prologue, prologue_size) && !IsMewjectorHookEntry(g_game_base, rva)) {
        wsprintfA(text, "vision: %s bytes did not match; left as the game has it", what);
        Log(kOwner, text);
        return false;
    }
    void* out = nullptr;
    if (!g_install_hook(rva, 0, hook, &out, 30, kOwner) || !out || !IsExecutableAddress(out, 16)) {
        wsprintfA(text, "vision: %s hook could not go in", what);
        Log(kOwner, text);
        return false;
    }
    *original = out;
    wsprintfA(text, "vision: %s hook in", what);
    Log(kOwner, text);
    return true;
}

void InstallVisionTactical() {
    if (g_vision_tactical_ready != 0 || !g_install_hook || !g_game_base) {
        return;
    }
    g_vision_tactical_ready = 1;
    void* original = nullptr;
    if (InstallVisionHook(kTacticalMarkerLabelRva, kTacticalMarkerLabelPrologue, sizeof(kTacticalMarkerLabelPrologue),
                          reinterpret_cast<void*>(&Hook_TacticalMarkerLabel), &original, "Tactical View marker")) {
        g_original_tactical_marker_label = reinterpret_cast<TacticalMarkerLabelFn>(original);
    }
    original = nullptr;
    if (InstallVisionHook(kGridBlockerAtRva, kGridBlockerAtPrologue, sizeof(kGridBlockerAtPrologue),
                          reinterpret_cast<void*>(&Hook_GridBlockerAt), &original, "hover")) {
        g_original_grid_blocker_at = reinterpret_cast<GridBlockerAtFn>(original);
    }
}

void VisionSleepUnseen() {
    if (!VisionOn()) {
        return;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(g_vision.owner, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        if (VisionEnemy(units[i]) && !VisionAlerted(units[i])) {
            VisionSleep(units[i]);
        }
    }
}

void RunVisionPass(std::uintptr_t payload) {
    void* unit = reinterpret_cast<void*>(payload);
    if (VisionOn() && VisionEnemy(unit) && !VisionAlerted(unit)) {
        DispatchVanillaEffect(unit, "EndTurn", 1);
    }
}

void VisionTurnBegin(void* character) {
    if (g_vision_rule_count == 0 || !character) {
        return;
    }
    for (int i = 0; i < g_vision_rule_count; ++i) {
        if (!BulletUnitHasTag(character, g_vision_rules[i].tag)) {
            continue;
        }
        std::uint64_t generation = 0;
        void* battle = ReadBattleKey(character);
        if (!ReadCharacterGeneration(character, &generation)) {
            return;
        }
        if (g_vision.owner != character || g_vision.generation != generation || g_vision.battle != battle) {
            MemoryZeroBytes(&g_vision, sizeof(g_vision));
            MemoryZeroBytes(g_vision_seen_turns, sizeof(g_vision_seen_turns));
            g_vision.owner = character;
            g_vision.generation = generation;
            g_vision.battle = battle;
            g_vision.rule = i;
            VisionLog("vision: on for this battle");
            InstallVisionTactical();
        }
        RefreshVision();
        VisionSleepUnseen();
        return;
    }
    if (!VisionOn() || ReadBattleKey(character) != g_vision.battle) {
        void* battle = ReadBattleKey(character);
        if (battle && battle != g_vision_doors_battle && g_vision_rules[0].door[0]) {
            g_vision_doors_battle = battle;
            VisionOrientDoors(character, g_vision_rules[0]);
        }
        return;
    }
    RefreshVision();
    VisionSleepUnseen();
    if (!VisionEnemy(character)) {
        return;
    }
    if (!VisionAlerted(character) &&
        !QueueGameCallback(character, &RunVisionPass, reinterpret_cast<std::uintptr_t>(character))) {
        RunVisionPass(reinterpret_cast<std::uintptr_t>(character));
    }
}

bool LosTileBlocks(void* reference, int x, int y) {
    void* piece = WallSwapPieceAt(reference, x, y);
    const VisionRule* r = g_vision_rule_count > 0 ? &g_vision_rules[0] : nullptr;
    if (piece && !(r && r->window[0] && UnitIsNamed(piece, r->window))) {
        return true;
    }
    if (!r || !r->door[0]) {
        return false;
    }
    void* unit = FindCharacterAtPosition(reference, BoardPosition{x, y});
    return unit && UnitIsNamed(unit, r->door) && VisionAlive(unit);
}

void LosBuildBlocks(void* reference, int width, int height, unsigned char* blocks) {
    MemoryZeroBytes(blocks, kSceneSide * kSceneSide);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            blocks[y * kSceneSide + x] = LosTileBlocks(reference, x, y) ? 1 : 0;
        }
    }
}

volatile LONG g_logged_los_format = 0;
volatile LONG g_logged_los_filter = 0;

void LosFilterAoe(void* caster, std::uint32_t* result) {
    if (!caster || !result || !g_custom_vector_assign || !IsReadableAddress(result, sizeof(std::uint32_t) * 4)) {
        return;
    }
    const std::uint32_t count = result[1];
    const std::uint64_t* data = *reinterpret_cast<std::uint64_t* const*>(result + 2);
    BoardPosition from{};
    int width = 0, height = 0;
    if (count == 0 || count > result[0] || count > 256 || !data || !IsReadableAddress(data, count * 8) ||
        !ReadTacticsPosition(FindCharacterTacticsObject(caster), &from) ||
        !ReadTacticsGridSize(caster, &width, &height) || width <= 0 || height <= 0) {
        return;
    }
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    if (from.x < 0 || from.y < 0 || from.x >= width || from.y >= height) {
        return;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p{};
        if (!ReadBoardPosition(data[i], &p) || p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) {
            LogOnce(&g_logged_los_format, kOwner, "los_only: this ability's area isn't a tile list; left as it is");
            return;
        }
    }
    static unsigned char blocks[kSceneSide * kSceneSide];
    LosBuildBlocks(caster, width, height, blocks);
    static std::uint64_t kept[256];
    int n = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p{};
        ReadBoardPosition(data[i], &p);
        if (VisionLine(blocks, width, from.x, from.y, p.x, p.y)) {
            kept[n++] = data[i];
        }
    }
    if (n == static_cast<int>(count)) {
        return;
    }
    std::uint32_t vector[4] = {static_cast<std::uint32_t>(n), static_cast<std::uint32_t>(n), 0, 0};
    *reinterpret_cast<std::uint64_t**>(vector + 2) = kept;
    g_custom_vector_assign(result, vector);
    LogOnce(&g_logged_los_filter, kOwner, "los_only: an area lost the tiles its caster can't see");
}

volatile LONG g_logged_los_skip = 0;

bool VisionLosSkipTile(void* ability, std::uint64_t tile) {
    if (!ability || !AbilityKeywords(ability)->los_only) {
        return false;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition to{}, from{};
    int width = 0, height = 0;
    if (!caster || !ReadBoardPosition(tile, &to) || !ReadTacticsPosition(FindCharacterTacticsObject(caster), &from) ||
        !ReadTacticsGridSize(caster, &width, &height) || width <= 0 || height <= 0) {
        return false;
    }
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    if (from.x < 0 || from.y < 0 || from.x >= width || from.y >= height || to.x < 0 || to.y < 0 ||
        to.x >= width || to.y >= height) {
        return false;
    }
    static unsigned char blocks[kSceneSide * kSceneSide];
    LosBuildBlocks(caster, width, height, blocks);
    if (VisionLine(blocks, width, from.x, from.y, to.x, to.y)) {
        return false;
    }
    LogOnce(&g_logged_los_skip, kOwner, "los_only: a hit on a tile out of the caster's sight landed on cover");
    return true;
}
