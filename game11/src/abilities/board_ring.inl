constexpr ULONGLONG kBoardRingCacheMs = 250;
volatile LONG g_board_ring_logs = 0;
volatile LONG g_logged_board_ring_round = 0;
volatile LONG g_logged_board_ring_tag_scan = 0;

bool UnitHasRingTag(void* character, const char* tag) {
    if (character && tag && tag[0] == '@') return CharacterHasGonPart(character, tag, nullptr);
    if (!character || !tag || !tag[0]) {
        return false;
    }
    const void* gon = BulletUnitData(character);
    if (GonNodeType(gon) != 3) {
        LogOnce(&g_logged_board_ring_tag_scan, kOwner,
                "board_ring: a unit without readable data; its tags were scanned");
        return CharacterHasStrictTag(character, tag);
    }
    for (int depth = 0; depth < 4 && GonNodeType(gon) == 3; ++depth) {
        if (BulletPropertiesHaveTag(GonFieldNode(gon, "properties"), tag)) {
            return true;
        }
        gon = BulletParentData(gon);
    }
    return false;
}

int BoardRingOf(int x, int y, int w, int h) {
    return REAT::Board::BoardRingOf(x, y, w, h);
}

int BoardRingDeepest(int w, int h) {
    return REAT::Board::BoardRingDeepest(w, h);
}

bool BoardRingTileUnit(void* reference, const BoardPosition& at, void** unit_out,
                       void** object_out) {
    const void* const* objects = nullptr;
    std::uint32_t n = 0;
    if (!ReadBoardCellObjects(reference, at, &objects, &n)) {
        return false;
    }
    for (std::uint32_t k = 0; k < n; ++k) {
        if (TacticsObjectLayer(objects[k]) != kTacticsLayerCharacters) {
            continue;
        }
        void* unit = nullptr;
        if (!ReadTacticsObjectCharacter(objects[k], &unit) || !unit) {
            continue;
        }
        *unit_out = unit;
        *object_out = const_cast<void*>(objects[k]);
        return true;
    }
    return false;
}

bool BoardRingTileFree(void* reference, const BoardPosition& at) {
    void* unit = nullptr;
    void* object = nullptr;
    return !BoardRingTileUnit(reference, at, &unit, &object);
}

struct BoardRingCache {
    void* caster;
    void* battle;
    ULONGLONG tick;
    char tag[48];
    int ring;
};
BoardRingCache g_board_ring_cache = {};

int BoardRingNext(void* caster, const char* tag, int w, int h) {
    BoardRingCache& c = g_board_ring_cache;
    void* battle = ReadBattleKey(caster);
    if (c.caster == caster && c.battle == battle && TextEquals(c.tag, tag) &&
        GetTickCount64() - c.tick < kBoardRingCacheMs) {
        return c.ring;
    }
    const int deepest = BoardRingDeepest(w, h);
    int next = -1;
    for (int r = 0; r <= deepest && next < 0; ++r) {
        bool taken = false;
        for (int y = 0; y < h && !taken; ++y) {
            for (int x = 0; x < w && !taken; ++x) {
                if (BoardRingOf(x, y, w, h) != r) {
                    continue;
                }
                void* unit = nullptr;
                void* object = nullptr;
                taken = BoardRingTileUnit(caster, BoardPosition{x, y}, &unit, &object) &&
                        ReadHealthPlusShield(unit) > 0 && UnitHasRingTag(unit, tag);
            }
        }
        if (!taken) {
            next = r;
        }
    }
    c.caster = caster;
    c.battle = battle;
    c.tick = GetTickCount64();
    CopyRuleText(c.tag, sizeof(c.tag), tag);
    c.ring = next;
    return next;
}

int BoardRingTarget(void* caster, const AbilityKeywordInfo* k, int* w, int* h) {
    const bool fill = k->board_ring_fill[0] != 0;
    const char* tag = fill ? k->board_ring_fill : k->board_ring_middle;
    if (!caster || !tag[0] || !ReadTacticsGridSize(caster, w, h) || *w <= 0 || *h <= 0 ||
        *w > 64 || *h > 64) {
        return -1;
    }
    const int ring = BoardRingNext(caster, tag, *w, *h);
    if (fill) {
        return ring;
    }
    return ring < 0 ? -2 : -1;
}

int BoardRingTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out,
                   int capacity) {
    int w = 0;
    int h = 0;
    const int target = BoardRingTarget(caster, k, &w, &h);
    if (target == -1) {
        return 0;
    }
    const int deepest = BoardRingDeepest(w, h);
    const int count = REAT::Board::VisitTiles(w, h, target, capacity,
        [out](int index, int x, int y) { out[index] = PackBoardPosition(BoardPosition{x, y}); });
    if (g_log && InterlockedIncrement(&g_board_ring_logs) <= 20) {
        char text[160];
        wsprintfA(text, "board_ring: %s -> %s %d (%d tiles)",
                  k->board_ring_fill[0] ? k->board_ring_fill : k->board_ring_middle,
                  target >= 0 ? "ring" : "middle", target >= 0 ? target : deepest + 1, count);
        Log(kOwner, text);
    }
    return count;
}

bool BoardRingInsideTile(void* reference, const BoardPosition& from, int ring, int w,
                         int h, BoardPosition* out) {
    const int reach = w > h ? w : h;
    for (int d = 1; d <= reach; ++d) {
        bool found = false;
        int best_center = 0;
        for (int y = from.y - d; y <= from.y + d; ++y) {
            for (int x = from.x - d; x <= from.x + d; ++x) {
                const int dx = x > from.x ? x - from.x : from.x - x;
                const int dy = y > from.y ? y - from.y : from.y - y;
                if ((dx > dy ? dx : dy) != d || x < 0 || y < 0 || x >= w || y >= h ||
                    BoardRingOf(x, y, w, h) <= ring ||
                    !BoardRingTileFree(reference, BoardPosition{x, y})) {
                    continue;
                }
                const int cx = 2 * x - (w - 1);
                const int cy = 2 * y - (h - 1);
                const int center = (cx < 0 ? -cx : cx) + (cy < 0 ? -cy : cy);
                if (!found || center < best_center) {
                    found = true;
                    best_center = center;
                    *out = BoardPosition{x, y};
                }
            }
        }
        if (found) {
            return true;
        }
    }
    return false;
}

void DealBoardRingCrush(void* owner, const char* ability, void* victim, int amount) {
    void* source_object = FindCharacterTacticsObject(owner);
    if (!ability || !source_object || !g_original_receive_damage || !victim || amount <= 0 ||
        !IsReadableAddress(ability + kAbilityDamageInstanceOffset, kDamageInstanceBytes)) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryCopyBytes(instance, ability + kAbilityDamageInstanceOffset, kDamageInstanceBytes);
    *reinterpret_cast<void**>(instance) = source_object;
    *reinterpret_cast<void**>(instance + 0x08) = nullptr;
    *reinterpret_cast<void**>(instance + 0x10) = owner;
    *reinterpret_cast<void**>(instance + 0x18) = nullptr;
    *reinterpret_cast<const void**>(instance + 0x20) = ability;
    int* type = reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset);
    if (*type == 0) {
        *type = 2;
    }
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = amount;
    *reinterpret_cast<int*>(instance + kDamageInstanceKnockbackOffset) = 0;
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    instance[0x5C] = static_cast<unsigned char>(instance[0x5C] & ~0x20);
    g_original_receive_damage(victim, instance);
}

bool BoardRingSkipTile(void* ability, std::uint64_t tile) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (!k->board_ring_fill[0] && !k->board_ring_middle[0]) {
        return false;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition at;
    if (!caster || !ReadBoardPosition(tile, &at)) {
        return false;
    }
    void* unit = nullptr;
    void* object = nullptr;
    if (!BoardRingTileUnit(caster, at, &unit, &object)) {
        return false;
    }
    if (unit == caster) {
        return true;
    }
    if (!k->board_ring_fill[0]) {
        return false;
    }
    int w = 0;
    int h = 0;
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0, fw = 0, fh = 0;
    if (!ReadTacticsGridSize(caster, &w, &h) ||
        !ReadUnitFootprint(unit, &min_x, &min_y, &max_x, &max_y, &fw, &fh) ||
        min_x != max_x || min_y != max_y) {
        return true;
    }
    if (k->board_ring_crush > 0 && ReadHealthPlusShield(unit) > 0) {
        DealBoardRingCrush(caster, static_cast<const char*>(ability), unit,
                           k->board_ring_crush);
        if (ReadHealthPlusShield(unit) <= 0) {
            return true;
        }
    }
    BoardPosition to;
    if (!g_original_tactics_move ||
        !BoardRingInsideTile(caster, at, BoardRingOf(at.x, at.y, w, h), w, h, &to)) {
        return true;
    }
    MoveWithMirrorSlide(object, to);
    if (g_log && InterlockedIncrement(&g_board_ring_logs) <= 40) {
        char text[160];
        wsprintfA(text, "board_ring: crushed %d, moved a unit from %d,%d in to %d,%d",
                  k->board_ring_crush, at.x, at.y, to.x, to.y);
        Log(kOwner, text);
    }
    return false;
}

struct BoardRingPieces {
    const void* gon;
    char tag[48];
    char corner[kIdBufSize];
    char top[kIdBufSize];
    char tip[kIdBufSize];
};
BoardRingPieces g_board_ring_pieces = {};
struct BoardRingSwap {
    bool active;
    void* spawner;
    char name[kIdBufSize];
};
BoardRingSwap g_board_ring_swap = {};
volatile LONG g_board_ring_piece_logs = 0;

void BoardRingNotePieces(void* ability) {
    if (!ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28);
    if (!gon || gon == g_board_ring_pieces.gon) {
        return;
    }
    BoardRingPieces p = {};
    p.gon = gon;
    CopyRuleText(p.tag, sizeof(p.tag), AbilityKeywords(ability)->board_ring_fill);
    REAT::Board::ReadPieces(gon, p);
    if (p.tag[0] && (p.corner[0] || p.top[0] || p.tip[0])) {
        g_board_ring_pieces = p;
    }
}

int BoardRingRole(int x, int y, int w, int h, int innermost, BoardPosition* dir) {
    const int r = BoardRingOf(x, y, w, h);
    const int lo = r, hx = w - 1 - r, hy = h - 1 - r;
    if (x == lo && y == lo) {
        *dir = r == innermost ? BoardPosition{0, -1} : BoardPosition{1, 0};
        return r == innermost ? 3 : 1;
    }
    if (x == lo && y == hy) { *dir = {0, -1}; return 1; }
    if (x == hx && y == lo) { *dir = {-1, 0}; return 1; }
    if (x == hx && y == hy) { *dir = {0, -1}; return 2; }
    int best = x;
    *dir = {1, 0};
    if (w - 1 - x < best) { best = w - 1 - x; *dir = {-1, 0}; }
    if (y < best) { best = y; *dir = {0, 1}; }
    if (h - 1 - y < best) { *dir = {0, -1}; }
    return 0;
}

const char* BoardRingPieceName(int role) {
    const BoardRingPieces& p = g_board_ring_pieces;
    const char* name = role == 1 ? p.corner : role == 2 ? p.top : role == 3 ? p.tip : nullptr;
    return name && name[0] ? name : nullptr;
}

const char* BoardRingPieceField(int role) {
    return role == 1 ? "board_ring_corner" : role == 2 ? "board_ring_corner_top" : "board_ring_tip";
}

bool UnitIsNamed(void* unit, const char* name) {
    const char* gon = static_cast<const char*>(BulletUnitData(unit));
    return gon && name && name[0] && StdStringEquals(gon + 0x88, name);
}

void BoardRingFace(void* unit, const BoardPosition& dir) {
    char* lock = static_cast<char*>(unit) + kCharacterLockOrientationOffset;
    if (!IsWritableAddress(lock, sizeof(std::uint64_t))) {
        return;
    }
    const std::uint64_t packed = PackBoardPosition(dir);
    if (*reinterpret_cast<std::uint64_t*>(lock) == packed) {
        return;
    }
    *reinterpret_cast<std::uint64_t*>(lock) = packed;
    if (g_character_face) {
        g_character_face(unit, packed, 0, 0);
    }
}

void BoardRingTidyCoils(void* reference) {
    const BoardRingPieces& p = g_board_ring_pieces;
    int w = 0;
    int h = 0;
    if (!p.gon || !p.tag[0] || !reference || !ReadTacticsGridSize(reference, &w, &h) || w <= 0 ||
        h <= 0 || w > 64 || h > 64) {
        return;
    }
    struct Coil { void* unit; int x; int y; };
    Coil coils[128];
    int n = 0;
    int innermost = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            void* unit = nullptr;
            void* object = nullptr;
            if (!BoardRingTileUnit(reference, BoardPosition{x, y}, &unit, &object) ||
                ReadHealthPlusShield(unit) <= 0 || !UnitHasRingTag(unit, p.tag) || n >= 128) {
                continue;
            }
            coils[n++] = {unit, x, y};
            const int r = BoardRingOf(x, y, w, h);
            if (r > innermost) innermost = r;
        }
    }
    for (int i = 0; i < n; ++i) {
        BoardPosition dir;
        const int role = BoardRingRole(coils[i].x, coils[i].y, w, h, innermost, &dir);
        const char* want = BoardRingPieceName(role);
        const bool wrong_tip = role != 3 && UnitIsNamed(coils[i].unit, p.tip);
        if ((want && !UnitIsNamed(coils[i].unit, want)) || (wrong_tip && !want)) {
            void* node = GetGonFieldValue(p.gon, want ? BoardRingPieceField(role) : "board_ring_corner");
            const bool done = node && DispatchEffectNode(coils[i].unit, "TransformNow", node);
            if (g_log && InterlockedIncrement(&g_board_ring_piece_logs) <= 40) {
                char text[200];
                wsprintfA(text, "board_ring: the coil on %d,%d becomes %s%s", coils[i].x, coils[i].y,
                          want ? want : p.corner, done ? "" : " (TransformNow did not run)");
                Log(kOwner, text);
            }
            continue;
        }
        BoardRingFace(coils[i].unit, dir);
    }
}

bool g_board_ring_tidy_queued = false;

void RunBoardRingTidy(std::uintptr_t reference) {
    g_board_ring_tidy_queued = false;
    void* unit = reinterpret_cast<void*>(reference);
    if (unit && ReadHealthPlusShield(unit) > 0) {
        BoardRingTidyCoils(unit);
    }
}

void QueueBoardRingTidy(void* reference) {
    if (!g_board_ring_pieces.gon || !reference || g_board_ring_tidy_queued) {
        return;
    }
    g_board_ring_tidy_queued = true;
    if (!QueueGameCallback(reference, &RunBoardRingTidy, reinterpret_cast<std::uintptr_t>(reference))) {
        RunBoardRingTidy(reinterpret_cast<std::uintptr_t>(reference));
    }
}

void BoardRingBeforeSpawn(void* ability, std::uint64_t tile) {
    g_board_ring_swap.active = false;
    if (!AbilityKeywords(ability)->board_ring_fill[0]) {
        return;
    }
    BoardRingNotePieces(ability);
    void* caster = AbilityCaster(ability);
    BoardPosition at;
    int w = 0;
    int h = 0;
    if (!g_board_ring_pieces.gon || !caster || !ReadBoardPosition(tile, &at) ||
        !ReadTacticsGridSize(caster, &w, &h)) {
        return;
    }
    BoardPosition dir;
    const char* name = BoardRingPieceName(BoardRingRole(at.x, at.y, w, h, BoardRingOf(at.x, at.y, w, h), &dir));
    if (name) {
        g_board_ring_swap.active = true;
        g_board_ring_swap.spawner = caster;
        CopyRuleText(g_board_ring_swap.name, sizeof(g_board_ring_swap.name), name);
    }
}

void BoardRingSpawnSwap(void* spawner, void* name) {
    if (!g_board_ring_swap.active || spawner != g_board_ring_swap.spawner || !name || !g_string_assign) {
        return;
    }
    g_board_ring_swap.active = false;
    g_string_assign(name, g_board_ring_swap.name, StringLength(g_board_ring_swap.name));
    if (g_log && InterlockedIncrement(&g_board_ring_piece_logs) <= 40) {
        char text[160];
        wsprintfA(text, "board_ring: a corner of the ring spawns %s", g_board_ring_swap.name);
        Log(kOwner, text);
    }
}

void BoardRingAfterApply(void* ability, std::uint64_t tile) {
    g_board_ring_swap.active = false;
    if (!AbilityKeywords(ability)->board_ring_fill[0]) {
        return;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition at;
    void* unit = nullptr;
    void* object = nullptr;
    int w = 0;
    int h = 0;
    if (!caster || !ReadBoardPosition(tile, &at) || !ReadTacticsGridSize(caster, &w, &h) ||
        !BoardRingTileUnit(caster, at, &unit, &object) || unit == caster) {
        return;
    }
    if (g_board_ring_pieces.gon) {
        BoardPosition dir;
        BoardRingRole(at.x, at.y, w, h, BoardRingOf(at.x, at.y, w, h), &dir);
        BoardRingFace(unit, dir);
        QueueBoardRingTidy(caster);
    } else {
        LandingFacingAfterMove(unit);
    }
}

int g_board_ring_noted_round = -1;

void BoardRingNoteRound(void* character) {
    const int round = character ? BattleRound(character) : -1;
    if (round >= 0) {
        g_board_ring_noted_round = round;
    }
}

struct TurnEveryCount {
    void* unit;
    void* battle;
    int turns;
    int total;
};
constexpr int kMaxTurnEveryCounts = 64;
TurnEveryCount g_turn_every_counts[kMaxTurnEveryCounts] = {};
int g_turn_every_next = 0;

TurnEveryCount* FindTurnEveryCount(void* unit, bool create) {
    void* battle = ReadBattleKey(unit);
    for (TurnEveryCount& c : g_turn_every_counts) {
        if (c.unit == unit && c.battle == battle) {
            return &c;
        }
    }
    if (!create) {
        return nullptr;
    }
    TurnEveryCount& c = g_turn_every_counts[g_turn_every_next];
    g_turn_every_next = (g_turn_every_next + 1) % kMaxTurnEveryCounts;
    c = {unit, battle, 0, 0};
    return &c;
}

void TurnEveryNoteTurn(void* character) {
    TurnEveryCount* c = character ? FindTurnEveryCount(character, true) : nullptr;
    if (c) {
        ++c->turns;
        ++c->total;
    }
}

struct TurnGroupState {
    void* unit;
    void* battle;
    char group[24];
    int last_turn;
    void* last_ability;
    void* members[6];
};
constexpr int kMaxTurnGroups = 16;
TurnGroupState g_turn_groups[kMaxTurnGroups] = {};
int g_turn_group_next = 0;

int TurnCountOf(void* unit) {
    const TurnEveryCount* c = FindTurnEveryCount(unit, false);
    return c ? c->total : 0;
}

TurnGroupState* FindTurnGroup(void* unit, const char* group, bool create) {
    void* battle = ReadBattleKey(unit);
    for (TurnGroupState& g : g_turn_groups) {
        if (g.unit == unit && g.battle == battle && TextEquals(g.group, group)) {
            return &g;
        }
    }
    if (!create) {
        return nullptr;
    }
    TurnGroupState& g = g_turn_groups[g_turn_group_next];
    g_turn_group_next = (g_turn_group_next + 1) % kMaxTurnGroups;
    g = {};
    g.unit = unit;
    g.battle = battle;
    g.last_turn = -1000;
    lstrcpynA(g.group, group, sizeof(g.group));
    return &g;
}

bool TurnSlotOpen(const AbilityKeywordInfo* k, int turn) {
    return REAT::Timing::SlotOpen(turn, k->turn_cycle, k->turn_slot);
}

struct TurnRandomPick {
    void* unit;
    void* battle;
    char group[24];
    int turn;
    void* ability;
    void* last_used;
};
constexpr int kMaxTurnRandomPicks = 16;
TurnRandomPick g_turn_random_picks[kMaxTurnRandomPicks] = {};
int g_turn_random_next = 0;

TurnRandomPick* FindTurnRandomPick(void* unit, const char* group, bool create) {
    void* battle = ReadBattleKey(unit);
    for (TurnRandomPick& p : g_turn_random_picks) {
        if (p.unit == unit && p.battle == battle && TextEquals(p.group, group)) {
            return &p;
        }
    }
    if (!create) {
        return nullptr;
    }
    TurnRandomPick& p = g_turn_random_picks[g_turn_random_next];
    g_turn_random_next = (g_turn_random_next + 1) % kMaxTurnRandomPicks;
    p = {};
    p.unit = unit;
    p.battle = battle;
    p.turn = -1000;
    lstrcpynA(p.group, group, sizeof(p.group));
    return &p;
}

bool TurnRandomOut(void* ability, void* caster, const AbilityKeywordInfo* k, int turn) {
    if (!k->turn_random[0]) {
        return false;
    }
    const TurnRandomPick* p = FindTurnRandomPick(caster, k->turn_random, false);
    return p && p->turn == turn && p->ability != ability;
}

struct TurnModeLog {
    void* ability;
    int turn;
    int out;
};
TurnModeLog g_turn_mode_logs[24] = {};
int g_turn_mode_log_next = 0;
volatile LONG g_turn_mode_log_lines = 0;

void TurnModeNote(void* ability, int turn, bool out, const char* why, const char* where) {
    if (!g_log) {
        return;
    }
    TurnModeLog* slot = nullptr;
    for (TurnModeLog& e : g_turn_mode_logs) {
        if (e.ability == ability) {
            slot = &e;
        }
    }
    if (!slot) {
        slot = &g_turn_mode_logs[g_turn_mode_log_next];
        g_turn_mode_log_next = (g_turn_mode_log_next + 1) % 24;
    } else if (slot->turn == turn && slot->out == (out ? 1 : 0)) {
        return;
    }
    *slot = {ability, turn, out ? 1 : 0};
    if (InterlockedIncrement(&g_turn_mode_log_lines) > 200) {
        return;
    }
    char id[kIdBufSize] = {};
    AbilityIdText(ability, id, sizeof(id));
    char text[220];
    wsprintfA(text, "turn_mode %s: turn %d -> %s (%s; %s)", id, turn, out ? "out" : "usable", why, where);
    Log(kOwner, text);
}

bool TurnModeBlocked(void* ability, void* caster, const char* where) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (!caster || (k->turn_cycle <= 1 && !k->turn_group[0] && !k->turn_random[0])) {
        return false;
    }
    const int turn = TurnCountOf(caster);
    if (!TurnSlotOpen(k, turn)) {
        TurnModeNote(ability, turn, true, "not its turn", where);
        return true;
    }
    if (TurnRandomOut(ability, caster, k, turn)) {
        TurnModeNote(ability, turn, true, "not picked this turn", where);
        return true;
    }
    if (!k->turn_group[0]) {
        TurnModeNote(ability, turn, false, "its turn", where);
        return false;
    }
    TurnGroupState* g = FindTurnGroup(caster, k->turn_group, true);
    if (!g) {
        return false;
    }
    bool known = false;
    int free_slot = -1;
    for (int i = 0; i < 6; ++i) {
        if (g->members[i] == ability) {
            known = true;
        } else if (!g->members[i] && free_slot < 0) {
            free_slot = i;
        }
    }
    if (!known && free_slot >= 0) {
        g->members[free_slot] = ability;
    }
    if (g->last_turn == turn) {
        TurnModeNote(ability, turn, true, "its group went off this turn", where);
        return true;
    }
    if (k->no_repeat && g->last_ability == ability && REAT::Restrictions::PreviousSlot(g->last_turn, turn, k->turn_cycle)) {
        for (void* other : g->members) {
            if (other && other != ability && TurnSlotOpen(AbilityKeywords(other), turn) &&
                (!g_original_ability_availability || g_original_ability_availability(other))) {
                TurnModeNote(ability, turn, true, "used last time", where);
                return true;
            }
        }
    }
    TurnModeNote(ability, turn, false, "its turn", where);
    return false;
}

void TurnModeChargesAfterUse(void* ability, void* caster, const char* group);

void TurnModeOnTrigger(void* ability, void* caster) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (caster && k->turn_random[0]) {
        if (TurnRandomPick* p = FindTurnRandomPick(caster, k->turn_random, true)) {
            p->last_used = ability;
        }
    }
    if (!caster || !k->turn_group[0]) {
        return;
    }
    if (TurnGroupState* g = FindTurnGroup(caster, k->turn_group, true)) {
        g->last_turn = TurnCountOf(caster);
        g->last_ability = ability;
        TurnModeChargesAfterUse(ability, caster, k->turn_group);
        if (g_log && InterlockedIncrement(&g_turn_mode_log_lines) <= 200) {
            char id[kIdBufSize] = {};
            AbilityIdText(ability, id, sizeof(id));
            char text[160];
            wsprintfA(text, "turn_mode %s: went off on turn %d (group %s)", id, g->last_turn, k->turn_group);
            Log(kOwner, text);
        }
    }
}

void TurnEveryOnTrigger(void* ability, void* caster) {
    TurnModeOnTrigger(ability, caster);
    if (AbilityKeywords(ability)->turn_every <= 0 || !caster) {
        return;
    }
    TurnEveryCount* c = FindTurnEveryCount(caster, true);
    if (c) {
        c->turns = 0;
    }
}

bool LivingTaggedOnBoard(void* reference, const char* tag) {
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    if (n == 0) {
        return true;
    }
    for (int i = 0; i < n; ++i) {
        char* unit = static_cast<char*>(units[i]);
        if (IsReadableAddress(unit + kCharacterCurrentHealthOffset, sizeof(int)) &&
            *reinterpret_cast<const int*>(unit + kCharacterCurrentHealthOffset) > 0 &&
            UnitHasRingTag(units[i], tag)) {
            return true;
        }
    }
    return false;
}

bool StomachSwitching();

bool BoardRingTargetAllowed(void* ability) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (k->stomach_quiet && StomachSwitching()) {
        return false;
    }
    const bool ring = k->board_ring_fill[0] || k->board_ring_middle[0];
    if (k->round_every <= 0 && k->turn_every <= 0 && !ring && !k->requires_absent[0] && k->turn_cycle <= 1 &&
        !k->turn_group[0] && !k->turn_random[0]) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    if (!caster) {
        return true;
    }
    void* primed = nullptr;
    if (ReadAt(caster, kCharacterPrimedAbilityOffset, &primed) && primed == ability) {
        return true;
    }
    const auto present = [caster](const char* tag) { return LivingTaggedOnBoard(caster, tag); };
    if (REAT::Restrictions::BlockedByTag(k->requires_absent, present)) {
        return false;
    }
    if (TurnModeBlocked(ability, caster, "AI target check")) {
        return false;
    }
    if (k->round_every > 0) {
        int round = BattleRound(caster);
        if (round < 0) {
            round = g_board_ring_noted_round;
        }
        if (round < 0) {
            LogOnce(&g_logged_board_ring_round, kOwner,
                    "round_every: the round count could not be read; the ability waits");
            return false;
        }
        const int first = REAT::Timing::First(k->round_first);
        bool open = REAT::Timing::RoundOpen(round, k->round_every, first, k->round_invert);
        open = REAT::Restrictions::RoundOrAbsent(open, k->ready_when_absent, present);
        static int logged_round = -1;
        if (g_log && round != logged_round) {
            logged_round = round;
            char text[120];
            wsprintfA(text, "round_every: round %d (every %d from %d) -> %s", round,
                      k->round_every, first, open ? "can be cast" : "waits");
            Log(kOwner, text);
        }
        if (!open) {
            return false;
        }
    }
    if (k->turn_every > 0) {
        const TurnEveryCount* c = FindTurnEveryCount(caster, false);
        const int turns = c ? c->turns : 0;
        static int logged_turns = -1;
        const bool open = REAT::Timing::WaitOver(turns, k->turn_every);
        if (g_log && turns != logged_turns) {
            logged_turns = turns;
            char text[120];
            wsprintfA(text, "turn_every: %d of %d turns since the last one -> %s", turns, k->turn_every,
                      open ? "can be cast" : "waits");
            Log(kOwner, text);
        }
        if (!open) {
            return false;
        }
    }
    if (ring) {
        int w = 0;
        int h = 0;
        return BoardRingTarget(caster, k, &w, &h) != -1;
    }
    return true;
}

int UnitSquareSide(void* character) {
    const void* gon = BulletUnitData(character);
    for (int depth = 0; depth < 4 && GonNodeType(gon) == 3; ++depth) {
        char size[16] = {};
        if (ReadGonFieldString(GonFieldNode(gon, "properties"), "size", size, sizeof(size)) &&
            size[0]) {
            int n = 0;
            for (const char* c = size; *c >= '0' && *c <= '9'; ++c) {
                n = n * 10 + (*c - '0');
            }
            return n > 0 && n < 16 ? n : 1;
        }
        gon = BulletParentData(gon);
    }
    return 1;
}

bool BoardRingAvoidAllowed(void* ability, std::uint64_t target) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (!k->board_ring_avoid[0]) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition at;
    int w = 0;
    int h = 0;
    if (!caster || !ReadBoardPosition(target, &at) || !ReadTacticsGridSize(caster, &w, &h)) {
        return true;
    }
    const int ring = BoardRingNext(caster, k->board_ring_avoid, w, h);
    if (ring < 0) {
        return true;
    }
    const int reach = (UnitSquareSide(caster) - 1) / 2;
    for (int dy = -reach; dy <= reach; ++dy) {
        for (int dx = -reach; dx <= reach; ++dx) {
            const int x = at.x + dx;
            const int y = at.y + dy;
            if (x >= 0 && y >= 0 && x < w && y < h && BoardRingOf(x, y, w, h) == ring) {
                return false;
            }
        }
    }
    return true;
}
