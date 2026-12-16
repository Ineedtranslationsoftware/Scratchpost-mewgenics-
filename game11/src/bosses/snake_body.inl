constexpr int kMaxSnakeRules = 4;
constexpr int kMaxSnakes = 4;
constexpr int kMaxSnakeTiles = 160;
constexpr int kMaxSnakeStep = 32;
constexpr int kMaxSnakeBehind = 8;

struct SnakeRule {
    char head[kIdBufSize];
    char segment[kIdBufSize];
    char owner[kIdBufSize];
    char grow[kIdBufSize];
    char grow_corner[kIdBufSize];
    char grow_corner_top[kIdBufSize];
    char slither[kIdBufSize];
    char piece[3][kIdBufSize];
    bool pieces_read;
    int max;
    int start;
    int steps;
    int wrap_bonus;
};
SnakeRule g_snake_rules[kMaxSnakeRules] = {};
int g_snake_rule_count = 0;

struct SnakeBody {
    void* head;
    void* battle;
    int rule;
    BoardPosition tiles[kMaxSnakeTiles];
    BoardPosition tile_out[kMaxSnakeTiles];
    BoardPosition tile_face[kMaxSnakeTiles];
    int count;
    BoardPosition behind[kMaxSnakeBehind];
    BoardPosition behind_out[kMaxSnakeBehind];
    int behind_count;
    BoardPosition last_dir;
    int owed;
    bool started;
    bool slither_after_grow;
    bool grow_queued;
    bool tidy_queued;
};
SnakeBody g_snakes[kMaxSnakes] = {};
int g_snake_next = 0;
volatile LONG g_snake_logs = 0;
volatile LONG g_logged_snake_grow_fail = 0;
volatile LONG g_logged_snake_full = 0;
volatile LONG g_logged_snake_no_spot = 0;
volatile LONG g_logged_snake_names = 0;
volatile LONG g_logged_snake_transform = 0;

void SnakeLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_snake_logs) <= 80) {
        Log(kOwner, text);
    }
}

void BuildSnakeBodyRules() {
    g_snake_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_snake_rule_count < kMaxSnakeRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "snake_body") || !rule.passive[0]) {
            continue;
        }
        SnakeRule& r = g_snake_rules[g_snake_rule_count];
        r = {};
        CopyRuleText(r.head, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "segment", r.segment, kIdBufSize);
        GetRuleArg(rule.args, "owner", r.owner, kIdBufSize);
        GetRuleArg(rule.args, "grow", r.grow, kIdBufSize);
        GetRuleArg(rule.args, "grow_corner", r.grow_corner, kIdBufSize);
        GetRuleArg(rule.args, "grow_corner_top", r.grow_corner_top, kIdBufSize);
        GetRuleArg(rule.args, "slither", r.slither, kIdBufSize);
        r.steps = RuleArgInt(rule.args, "steps", 2);
        r.steps = r.steps < 1 ? 1 : (r.steps > 3 ? 3 : r.steps);
        r.wrap_bonus = RuleArgInt(rule.args, "wrap_bonus", 4);
        r.max = RuleArgInt(rule.args, "max", 60);
        r.max = r.max < 1 ? 1 : (r.max > kMaxSnakeTiles ? kMaxSnakeTiles : r.max);
        r.start = RuleArgInt(rule.args, "start", 4);
        r.start = r.start < 0 ? 0 : (r.start > r.max ? r.max : r.start);
        if (r.segment[0] && r.grow[0]) {
            ++g_snake_rule_count;
        }
    }
}

int SnakeHeadRule(void* unit) {
    for (int i = 0; unit && i < g_snake_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_snake_rules[i].head)) {
            return i;
        }
    }
    return -1;
}

int SnakePartRule(void* unit) {
    for (int i = 0; unit && i < g_snake_rule_count; ++i) {
        const SnakeRule& r = g_snake_rules[i];
        if (UnitHasRingTag(unit, r.head) || UnitHasRingTag(unit, r.segment) ||
            (r.owner[0] && UnitHasRingTag(unit, r.owner))) {
            return i;
        }
    }
    return -1;
}

SnakeBody* FindSnake(void* head, bool create) {
    void* battle = ReadBattleKey(head);
    for (SnakeBody& s : g_snakes) {
        if (s.head == head && s.battle == battle) {
            return &s;
        }
    }
    if (!create) {
        return nullptr;
    }
    SnakeBody& s = g_snakes[g_snake_next];
    g_snake_next = (g_snake_next + 1) % kMaxSnakes;
    s = {};
    s.head = head;
    s.battle = battle;
    s.rule = SnakeHeadRule(head);
    return &s;
}

SnakeBody* FindSnakeOnBoard(void* reference, int rule) {
    void* battle = ReadBattleKey(reference);
    for (SnakeBody& s : g_snakes) {
        if (s.head && s.battle == battle && s.rule == rule && FollowUpCharacterAlive(s.head)) {
            return &s;
        }
    }
    void* units[192];
    const int count = CollectBoardUnits(reference, units, 192);
    for (int i = 0; i < count; ++i) {
        if (!UnitIsDead(units[i]) && UnitHasRingTag(units[i], g_snake_rules[rule].head)) {
            return FindSnake(units[i], true);
        }
    }
    return nullptr;
}

bool SnakeAlive(const SnakeBody& s) {
    return s.head && ReadBattleKey(s.head) == s.battle && FollowUpCharacterAlive(s.head) && s.rule >= 0 &&
           s.rule < g_snake_rule_count;
}

bool SnakeSameTile(const BoardPosition& a, const BoardPosition& b) {
    return a.x == b.x && a.y == b.y;
}

bool SnakeHasTile(const BoardPosition* tiles, int count, const BoardPosition& p) {
    for (int i = 0; i < count; ++i) {
        if (SnakeSameTile(tiles[i], p)) {
            return true;
        }
    }
    return false;
}

void* SnakePieceAt(const SnakeBody& s, const SnakeRule& r, const BoardPosition& p) {
    void* piece = FindCharacterAtPosition(s.head, p);
    return piece && piece != s.head && !UnitIsDead(piece) && UnitHasRingTag(piece, r.segment) ? piece : nullptr;
}

int SnakeOrderTailFirst(void* head, void** parts, int count) {
    const SnakeBody* s = FindSnake(head, false);
    if (!s || s->count <= 0) {
        return count;
    }
    int rank[kMaxSharedHealthParts];
    for (int i = 0; i < count; ++i) {
        BoardPosition at{};
        rank[i] = -1;
        if (ReadTacticsPosition(FindCharacterTacticsObject(parts[i]), &at)) {
            for (int t = 0; t < s->count; ++t) {
                if (SnakeSameTile(s->tiles[t], at)) {
                    rank[i] = t;
                    break;
                }
            }
        }
    }
    for (int i = 1; i < count; ++i) {
        void* unit = parts[i];
        const int r = rank[i];
        int j = i - 1;
        for (; j >= 0 && rank[j] > r; --j) {
            parts[j + 1] = parts[j];
            rank[j + 1] = rank[j];
        }
        parts[j + 1] = unit;
        rank[j + 1] = r;
    }
    return count;
}

BoardPosition SnakeTileIn(const SnakeBody& s, int i) {
    return i > 0 ? BoardPosition{-s.tile_out[i - 1].x, -s.tile_out[i - 1].y} : BoardPosition{0, 0};
}

int SnakePieceShape(const BoardPosition& in, const BoardPosition& out, BoardPosition* face) {
    const bool tail = in.x == 0 && in.y == 0;
    if (tail || (in.x == -out.x && in.y == -out.y)) {
        *face = out.x != 0 ? BoardPosition{0, -1} : BoardPosition{1, 0};
        return 0;
    }
    const int sx = in.x + out.x;
    const int sy = in.y + out.y;
    if (sx > 0 && sy > 0) { *face = {1, 0}; return 1; }
    if (sx > 0 && sy < 0) { *face = {0, -1}; return 1; }
    if (sx < 0 && sy > 0) { *face = {-1, 0}; return 1; }
    *face = {0, -1};
    return 2;
}

bool SnakeReadPieceName(void* head, const char* grow, char* out) {
    out[0] = 0;
    if (!grow || !grow[0] || !g_character_find_ability) {
        return false;
    }
    GameString name;
    void* ability = nullptr;
    if (InitGameString(&name, grow)) {
        ability = g_character_find_ability(head, &name, true);
        FreeGameString(&name);
    }
    if (!ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28);
    const void* spawn = gon ? GonFieldNode(gon, "spawn") : nullptr;
    return spawn && ReadGonFieldString(spawn, "object", out, kIdBufSize) && out[0];
}

void SnakeReadPieceNames(void* head, SnakeRule& r) {
    if (r.pieces_read || !head) {
        return;
    }
    const char* grows[3] = {r.grow, r.grow_corner[0] ? r.grow_corner : r.grow,
                            r.grow_corner_top[0] ? r.grow_corner_top : r.grow};
    bool all = true;
    for (int i = 0; i < 3; ++i) {
        all = SnakeReadPieceName(head, grows[i], r.piece[i]) && all;
    }
    r.pieces_read = all;
    if (!all) {
        LogOnce(&g_logged_snake_names, kOwner, "snake_body: a grow ability's spawn object wasn't found; pieces keep their shape");
    }
}

void* SnakeTransform(void* unit, const char* name) {
    const char* owner_at = static_cast<const char*>(unit) + 0x20;
    if (!IsReadableAddress(owner_at, sizeof(void*))) {
        return nullptr;
    }
    const char* owner = *reinterpret_cast<char* const*>(owner_at);
    if (!owner || !IsReadableAddress(owner + 0x4B0, 1) || owner[0x4B0] != 0) {
        return nullptr;
    }
    TransformUnitFn transform = TransformUnitCall();
    GameString text;
    if (!transform || !InitGameString(&text, name)) {
        LogOnce(&g_logged_snake_transform, kOwner, "snake_body: no transform; a piece keeps the wrong shape");
        return nullptr;
    }
    return transform(unit, &text, 1, 1, 0);
}

int SnakeGlideIndex(void* unit) {
    for (int i = 0; i < g_mirror_slide_count; ++i) {
        if (g_mirror_slides[i].character == unit) {
            return i;
        }
    }
    return -1;
}

bool SnakeStopGlide(void* unit, double* x, double* y, DWORD* left_ms) {
    const int i = SnakeGlideIndex(unit);
    if (i < 0) {
        return false;
    }
    const MirrorSlide& g = g_mirror_slides[i];
    const DWORD age = GetTickCount() - g.start;
    *x = *reinterpret_cast<const double*>(g.node + 0x80);
    *y = *reinterpret_cast<const double*>(g.node + 0x90);
    *left_ms = age < g.ms ? g.ms - age : 0;
    DropMirrorSlide(i);
    return true;
}

void SnakeGlideFrom(void* unit, double from_x, double from_y, DWORD ms) {
    void* object = FindCharacterTacticsObject(unit);
    char* node = CharacterPositionNode(unit);
    BoardPosition at{};
    if (!object || !node || ms == 0 || !ReadTacticsPosition(object, &at) ||
        !IsReadableAddress(static_cast<char*>(object) + 0x40, sizeof(void*)) ||
        *reinterpret_cast<char**>(static_cast<char*>(object) + 0x40) != node ||
        !IsReadableAddress(static_cast<char*>(object) + kTacticsObjectPositionOffset, sizeof(std::uint64_t))) {
        return;
    }
    double to_x = *reinterpret_cast<double*>(node + 0x80);
    double to_y = *reinterpret_cast<double*>(node + 0x90);
    const int old = SnakeGlideIndex(unit);
    if (old >= 0) {
        to_x = g_mirror_slides[old].to_x;
        to_y = g_mirror_slides[old].to_y;
        DropMirrorSlide(old);
    }
    if (to_x - at.x > 2.0 || at.x - to_x > 2.0 || to_y - at.y > 2.0 || at.y - to_y > 2.0 ||
        g_mirror_slide_count >= kMaxMirrorSlides) {
        return;
    }
    MirrorSlide& g = g_mirror_slides[g_mirror_slide_count++];
    g = {};
    g.character = unit;
    g.tactics = object;
    g.node = node;
    g.tile = *reinterpret_cast<const std::uint64_t*>(static_cast<char*>(object) + kTacticsObjectPositionOffset);
    g.from_x = from_x;
    g.from_y = from_y;
    g.to_x = to_x;
    g.to_y = to_y;
    g.rest_height = *reinterpret_cast<double*>(node + 0x88);
    g.start = GetTickCount();
    g.ms = ms;
    *reinterpret_cast<double*>(node + 0x80) = from_x;
    *reinterpret_cast<double*>(node + 0x90) = from_y;
}

void SnakeGlide(void* unit, int off_x, int off_y) {
    char* node = CharacterPositionNode(unit);
    if (!node || (off_x == 0 && off_y == 0)) {
        return;
    }
    double to_x = *reinterpret_cast<double*>(node + 0x80);
    double to_y = *reinterpret_cast<double*>(node + 0x90);
    const int old = SnakeGlideIndex(unit);
    if (old >= 0) {
        to_x = g_mirror_slides[old].to_x;
        to_y = g_mirror_slides[old].to_y;
    }
    const int ax = off_x < 0 ? -off_x : off_x;
    const int ay = off_y < 0 ? -off_y : off_y;
    const int tiles = ax > ay ? ax : ay;
    const int ms = 260 + 40 * tiles;
    SnakeGlideFrom(unit, to_x - off_x, to_y - off_y, static_cast<DWORD>(ms > 650 ? 650 : ms));
}

void SnakeFacePieces(SnakeBody& s, const SnakeRule& r) {
    for (int i = 0; i < s.count; ++i) {
        void* piece = SnakePieceAt(s, r, s.tiles[i]);
        if (piece) {
            BoardRingFace(piece, s.tile_face[i]);
        }
    }
}

void SnakeReshape(SnakeBody& s, SnakeRule& r, int i) {
    if (i < 0 || i >= s.count) {
        return;
    }
    void* piece = SnakePieceAt(s, r, s.tiles[i]);
    BoardPosition face{};
    const int shape = SnakePieceShape(SnakeTileIn(s, i), s.tile_out[i], &face);
    s.tile_face[i] = face;
    if (!piece) {
        return;
    }
    SnakeReadPieceNames(s.head, r);
    const char* want = r.pieces_read ? r.piece[shape] : nullptr;
    if (want && want[0] && !UnitIsNamed(piece, want)) {
        double x = 0.0;
        double y = 0.0;
        DWORD left = 0;
        const bool gliding = SnakeStopGlide(piece, &x, &y, &left);
        void* now = SnakeTransform(piece, want);
        if (!now) {
            now = SnakePieceAt(s, r, s.tiles[i]);
        }
        if (now && gliding && left > 0) {
            SnakeGlideFrom(now, x, y, left);
        }
        char text[160];
        wsprintfA(text, "snake_body: the piece at (%d,%d) becomes %s%s", s.tiles[i].x, s.tiles[i].y, want,
                  now ? "" : " (no unit after the transform)");
        SnakeLog(text);
        piece = now;
    }
    if (piece) {
        BoardRingFace(piece, face);
    }
}

void SnakePushBehind(SnakeBody& s, const BoardPosition& p, const BoardPosition& out) {
    if (s.behind_count >= kMaxSnakeBehind) {
        for (int i = 1; i < kMaxSnakeBehind; ++i) {
            s.behind[i - 1] = s.behind[i];
            s.behind_out[i - 1] = s.behind_out[i];
        }
        s.behind_count = kMaxSnakeBehind - 1;
    }
    s.behind[s.behind_count] = p;
    s.behind_out[s.behind_count] = out;
    ++s.behind_count;
}

bool SnakeSpotFree(const SnakeBody& s, const BoardPosition& p, const BoardPosition& head_at) {
    return !SnakeSameTile(p, head_at) && !SnakeHasTile(s.tiles, s.count, p) && !FindBlockerAtPosition(s.head, p);
}

bool SnakeTailSpot(SnakeBody& s, BoardPosition* spot, BoardPosition* out) {
    void* tactics = FindCharacterTacticsObject(s.head);
    BoardPosition head_at{};
    int w = 0;
    int h = 0;
    if (!tactics || !ReadTacticsPosition(tactics, &head_at) || !ReadTacticsGridSize(s.head, &w, &h) || w <= 0 ||
        h <= 0) {
        return false;
    }
    const bool wrap = EdgeWrapOwner(s.head);
    const BoardPosition ref = s.count > 0 ? s.tiles[0] : head_at;
    const BoardPosition ref_out = s.count > 0 ? s.tile_out[0] : s.last_dir;
    if (s.behind_count > 0) {
        const BoardPosition b = s.behind[s.behind_count - 1];
        const BoardPosition bo = s.behind_out[s.behind_count - 1];
        --s.behind_count;
        const BoardPosition next{(b.x + bo.x + w) % w, (b.y + bo.y + h) % h};
        if (SnakeSameTile(next, ref) && SnakeSpotFree(s, b, head_at)) {
            *spot = b;
            *out = bo;
            return true;
        }
        s.behind_count = 0;
    }
    StatueEnemies cats;
    if (!CollectStatueEnemies(s.head, nullptr, &cats)) {
        cats.count = 0;
    }
    static const int kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int best = -1;
    for (int d = 0; d < 4; ++d) {
        BoardPosition q{ref.x + kDirs[d][0], ref.y + kDirs[d][1]};
        if (q.x < 0 || q.y < 0 || q.x >= w || q.y >= h) {
            if (!wrap) {
                continue;
            }
            q.x = (q.x + w) % w;
            q.y = (q.y + h) % h;
        }
        if (!SnakeSpotFree(s, q, head_at)) {
            continue;
        }
        int score = StatueEnemyDistance(cats, q);
        if ((ref_out.x != 0 || ref_out.y != 0) && kDirs[d][0] == -ref_out.x && kDirs[d][1] == -ref_out.y) {
            score += 10000;
        }
        if (score > best) {
            best = score;
            *spot = q;
            *out = BoardPosition{-kDirs[d][0], -kDirs[d][1]};
        }
    }
    return best >= 0;
}

void RunSnakeSlither(std::uintptr_t payload);

void QueueSnakeSlither(SnakeBody& s) {
    const std::uintptr_t slot = static_cast<std::uintptr_t>(&s - g_snakes);
    if (!QueueGameCallback(s.head, &RunSnakeSlither, slot)) {
        RunSnakeSlither(slot);
    }
}

void RunSnakeGrow(std::uintptr_t payload) {
    SnakeBody& s = g_snakes[payload % kMaxSnakes];
    s.grow_queued = false;
    if (!SnakeAlive(s)) {
        s.owed = 0;
        return;
    }
    SnakeRule& r = g_snake_rules[s.rule];
    SnakeFacePieces(s, r);
    if (s.count + s.owed > r.max) {
        s.owed = r.max > s.count ? r.max - s.count : 0;
        LogOnce(&g_logged_snake_full, kOwner, "snake_body: the body is at its max; no more pieces");
    }
    bool cast = false;
    BoardPosition spot{};
    BoardPosition out{};
    if (s.owed > 0 && s.count < kMaxSnakeTiles && SnakeTailSpot(s, &spot, &out)) {
        void* tactics = FindCharacterTacticsObject(s.head);
        int fx = 0;
        int fy = 0;
        const bool faced = tactics && ReadTacticsObjectFacingVector(tactics, &fx, &fy);
        const BoardPosition facing{fx, fy};
        if (CastUnitAbilityAt(s.head, r.grow, spot, faced ? &facing : nullptr)) {
            for (int i = s.count; i > 0; --i) {
                s.tiles[i] = s.tiles[i - 1];
                s.tile_out[i] = s.tile_out[i - 1];
                s.tile_face[i] = s.tile_face[i - 1];
            }
            s.tiles[0] = spot;
            s.tile_out[0] = out;
            SnakePieceShape(BoardPosition{0, 0}, out, &s.tile_face[0]);
            ++s.count;
            --s.owed;
            cast = true;
            SnakeReshape(s, r, 1);
            char text[140];
            wsprintfA(text, "snake_body: a piece at the tail (%d,%d), body %d long, %d more owed", spot.x, spot.y,
                      s.count, s.owed);
            SnakeLog(text);
        } else {
            LogOnce(&g_logged_snake_grow_fail, kOwner, "snake_body: the head has no grow ability; no piece");
            s.owed = 0;
        }
    } else if (s.owed > 0) {
        LogOnce(&g_logged_snake_no_spot, kOwner, "snake_body: no free tile behind the tail; the piece waits for a move");
    }
    if (cast) {
        s.grow_queued = QueueGameCallback(s.head, &RunSnakeGrow, payload);
        if (s.grow_queued) {
            return;
        }
    }
    SharedHealthTurnBegin(s.head);
    if (s.slither_after_grow) {
        s.slither_after_grow = false;
        QueueSnakeSlither(s);
    }
}

void QueueSnakeGrow(SnakeBody& s, bool run_now_ok) {
    if (s.grow_queued) {
        return;
    }
    const std::uintptr_t slot = static_cast<std::uintptr_t>(&s - g_snakes);
    s.grow_queued = QueueGameCallback(s.head, &RunSnakeGrow, slot);
    if (!s.grow_queued && run_now_ok) {
        RunSnakeGrow(slot);
    }
}

void RunSnakeTidy(std::uintptr_t payload) {
    SnakeBody& s = g_snakes[payload % kMaxSnakes];
    s.tidy_queued = false;
    if (!SnakeAlive(s)) {
        return;
    }
    SnakeRule& r = g_snake_rules[s.rule];
    for (int i = 0; i < s.count; ++i) {
        SnakeReshape(s, r, i);
    }
    QueueSnakeGrow(s, true);
}

void QueueSnakeTidy(SnakeBody& s) {
    if (s.tidy_queued) {
        return;
    }
    const std::uintptr_t slot = static_cast<std::uintptr_t>(&s - g_snakes);
    s.tidy_queued = QueueGameCallback(s.head, &RunSnakeTidy, slot);
    if (!s.tidy_queued) {
        RunSnakeTidy(slot);
    }
}

void SnakeFollow(SnakeBody& s, const SnakeRule& r, const BoardPosition* left, const BoardPosition* left_out, int k) {
    static void* units[kMaxSnakeTiles];
    int keep = 0;
    for (int i = 0; i < s.count; ++i) {
        void* piece = SnakePieceAt(s, r, s.tiles[i]);
        if (!piece) {
            ++s.owed;
            continue;
        }
        units[keep] = piece;
        s.tiles[keep] = s.tiles[i];
        s.tile_out[keep] = s.tile_out[i];
        s.tile_face[keep] = s.tile_face[i];
        ++keep;
    }
    s.count = keep;
    const int n = s.count;
    if (n == 0) {
        for (int j = 0; j < k; ++j) {
            SnakePushBehind(s, left[j], left_out[j]);
        }
        return;
    }
    static BoardPosition all[kMaxSnakeTiles + kMaxSnakeStep];
    static BoardPosition all_out[kMaxSnakeTiles + kMaxSnakeStep];
    for (int i = 0; i < n; ++i) {
        all[i] = s.tiles[i];
        all_out[i] = s.tile_out[i];
    }
    for (int j = 0; j < k; ++j) {
        all[n + j] = left[j];
        all_out[n + j] = left_out[j];
    }
    const int total = n + k;
    for (int c = 0; c < k; ++c) {
        SnakePushBehind(s, all[c], all_out[c]);
    }
    const int freed = k < n ? k : n;
    const int first_new = total - freed;
    for (int i = n - 1; i >= 0; --i) {
        const int c = k + i;
        void* unit = c < n ? units[c] : units[c - first_new];
        if (c >= n) {
            double x = 0.0;
            double y = 0.0;
            DWORD left_ms = 0;
            SnakeStopGlide(unit, &x, &y, &left_ms);
            void* object = FindCharacterTacticsObject(unit);
            if (!object || !g_original_tactics_move) {
                continue;
            }
            g_original_tactics_move(object, PackBoardPosition(all[c]), true, true);
        }
        int ox = 0;
        int oy = 0;
        for (int m = c - k; m < c; ++m) {
            ox += all_out[m].x;
            oy += all_out[m].y;
        }
        SnakeGlide(unit, ox, oy);
    }
    for (int i = 0; i < n; ++i) {
        s.tiles[i] = all[k + i];
        s.tile_out[i] = all_out[k + i];
        SnakePieceShape(SnakeTileIn(s, i), s.tile_out[i], &s.tile_face[i]);
    }
}

bool SnakeStepWatch(void* step) {
    if (g_snake_rule_count == 0 || !step) {
        return false;
    }
    const char* bytes = static_cast<const char*>(step);
    if (!IsReadableAddress(bytes, kAnimDoneOffset + 1) || *reinterpret_cast<const int*>(bytes) != kAnimTypeMove ||
        bytes[kAnimNoMoveOffset] != 0 || bytes[kAnimDoneOffset] != 0) {
        return false;
    }
    void* unit = *reinterpret_cast<void* const*>(bytes + kAnimCharacterOffset);
    return unit && SnakeHeadRule(unit) >= 0;
}

void SnakeAfterStep(void* step) {
    const char* bytes = static_cast<const char*>(step);
    if (!IsReadableAddress(bytes, kAnimDoneOffset + 1) || bytes[kAnimDoneOffset] == 0) {
        return;
    }
    void* unit = *reinterpret_cast<void* const*>(bytes + kAnimCharacterOffset);
    BoardPosition from;
    BoardPosition to;
    int width = 0;
    int height = 0;
    if (!unit || !FollowUpCharacterAlive(unit) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(bytes + kAnimFromTileOffset), &from) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(bytes + kAnimToTileOffset), &to) ||
        (from.x == to.x && from.y == to.y) || !ReadTacticsGridSize(unit, &width, &height)) {
        return;
    }
    SnakeBody* s = FindSnake(unit, true);
    if (!s || s->rule < 0) {
        return;
    }
    const int dx = to.x - from.x;
    const int dy = to.y - from.y;
    const int ax = dx < 0 ? -dx : dx;
    const int ay = dy < 0 ? -dy : dy;
    const bool line = ax == 0 || ay == 0 || ax == ay;
    const int sx = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
    const int sy = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
    BoardPosition left[kMaxSnakeStep];
    BoardPosition left_out[kMaxSnakeStep];
    int k = 0;
    auto add = [&](const BoardPosition& p, const BoardPosition& out) {
        if (k < kMaxSnakeStep && !SnakeHasTile(s->tiles, s->count, p) && !SnakeHasTile(left, k, p)) {
            left[k] = p;
            left_out[k++] = out;
        }
    };
    if (EdgeWrapIsWrapStep(from.x, from.y, to.x, to.y, width, height) && EdgeWrapOwner(unit)) {
        add(from, BoardPosition{-sx, -sy});
    } else if (line) {
        const int n = ax > ay ? ax : ay;
        for (int i = 0; i < n; ++i) {
            add(BoardPosition{from.x + sx * i, from.y + sy * i}, BoardPosition{sx, sy});
        }
    } else {
        add(from, BoardPosition{sx, sy});
    }
    if (k == 0) {
        return;
    }
    s->last_dir = left_out[k - 1];
    SnakeFollow(*s, g_snake_rules[s->rule], left, left_out, k);
    QueueSnakeTidy(*s);
}

void SnakeEndMove(void* character) {
    if (g_snake_rule_count == 0 || !character) {
        return;
    }
    SnakeBody* s = FindSnake(character, false);
    if (s) {
        QueueSnakeTidy(*s);
    }
}

void* SnakeHitWatch(void* victim, const void* damage_instance) {
    if (g_snake_rule_count == 0 || !g_vanilla_character_is_enemy || !StandRealHit(victim, damage_instance)) {
        return nullptr;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim || SnakePartRule(attacker) < 0 || SnakePartRule(victim) >= 0 ||
        !g_vanilla_character_is_enemy(attacker, victim, 0)) {
        return nullptr;
    }
    return attacker;
}

void SnakeAfterHit(void* attacker, bool missed) {
    const int rule = missed || !attacker ? -1 : SnakePartRule(attacker);
    if (rule < 0) {
        return;
    }
    SnakeBody* s = FindSnakeOnBoard(attacker, rule);
    if (!s) {
        return;
    }
    if (s->count + s->owed >= g_snake_rules[rule].max) {
        LogOnce(&g_logged_snake_full, kOwner, "snake_body: the body is at its max; no more pieces");
        return;
    }
    ++s->owed;
    char text[100];
    wsprintfA(text, "snake_body: a hit landed, %d pieces owed", s->owed);
    SnakeLog(text);
    QueueSnakeGrow(*s, false);
}

struct SnakeSlitherPick {
    BoardPosition path[4];
    int length;
    int score;
    bool found;
};

bool SnakeTileClosed(const SnakeBody& s, const BoardPosition& start, const BoardPosition* path, int length,
                     const BoardPosition& p, int w, int h) {
    if (p.x < 0 || p.y < 0 || p.x >= w || p.y >= h) {
        return true;
    }
    if (SnakeSameTile(p, path[length - 1])) {
        return true;
    }
    const int n = s.count;
    const int total = n + length;
    for (int c = 0; c < total; ++c) {
        const BoardPosition& q = c < n ? s.tiles[c] : (c == n ? start : path[c - n - 1]);
        if (SnakeSameTile(q, p)) {
            return c >= total - n;
        }
    }
    return FindBlockerAtPosition(s.head, p) != nullptr;
}

int SnakeSlitherScore(const SnakeBody& s, const SnakeRule& r, const StatueEnemies& cats, const BoardPosition& start,
                      const BoardPosition* path, int length, bool wrapped, int turns, int w, int h) {
    int score = 0;
    for (int c = 0; c < cats.count; ++c) {
        for (int oy = -1; oy <= 1; ++oy) {
            for (int ox = -1; ox <= 1; ++ox) {
                if (ox == 0 && oy == 0) {
                    continue;
                }
                const BoardPosition q{cats.at[c].x + ox, cats.at[c].y + oy};
                if (!SnakeTileClosed(s, start, path, length, q, w, h)) {
                    score -= (ox == 0 || oy == 0) ? 10 : 5;
                }
            }
        }
    }
    const BoardPosition end = path[length - 1];
    int nearest = 1 << 20;
    for (int c = 0; c < cats.count; ++c) {
        int dx = end.x > cats.at[c].x ? end.x - cats.at[c].x : cats.at[c].x - end.x;
        int dy = end.y > cats.at[c].y ? end.y - cats.at[c].y : cats.at[c].y - end.y;
        if (EdgeWrapOwner(s.head)) {
            dx = dx < w - dx ? dx : w - dx;
            dy = dy < h - dy ? dy : h - dy;
        }
        nearest = dx + dy < nearest ? dx + dy : nearest;
    }
    score -= 5 * nearest;
    score += wrapped ? r.wrap_bonus * 10 : 0;
    score += turns * 5;
    score += static_cast<int>(NextUnitReactionRandom() % 4);
    return score;
}

void SnakeSlitherSearch(const SnakeBody& s, const SnakeRule& r, const StatueEnemies& cats, const BoardPosition& start,
                        BoardPosition* path, int length, bool wrapped, int turns, int last_dir, bool wrap, int w,
                        int h, SnakeSlitherPick* best) {
    static const int kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    if (length > 0) {
        const int score = SnakeSlitherScore(s, r, cats, start, path, length, wrapped, turns, w, h);
        if (!best->found || score > best->score) {
            best->found = true;
            best->score = score;
            best->length = length;
            for (int i = 0; i < length; ++i) {
                best->path[i] = path[i];
            }
        }
    }
    if (length >= r.steps) {
        return;
    }
    const BoardPosition from = length ? path[length - 1] : start;
    for (int d = 0; d < 4; ++d) {
        BoardPosition next{from.x + kDirs[d][0], from.y + kDirs[d][1]};
        bool crossed = false;
        if (next.x < 0 || next.y < 0 || next.x >= w || next.y >= h) {
            if (!wrap) {
                continue;
            }
            next.x = (next.x + w) % w;
            next.y = (next.y + h) % h;
            crossed = true;
        }
        if (SnakeSameTile(next, start) || SnakeHasTile(path, length, next) || FindBlockerAtPosition(s.head, next)) {
            continue;
        }
        path[length] = next;
        SnakeSlitherSearch(s, r, cats, start, path, length + 1, wrapped || crossed,
                           turns + (last_dir >= 0 && last_dir != d ? 1 : 0), d, wrap, w, h, best);
    }
}

void RunSnakeSlither(std::uintptr_t payload) {
    SnakeBody& s = g_snakes[payload % kMaxSnakes];
    if (!SnakeAlive(s)) {
        return;
    }
    const SnakeRule& r = g_snake_rules[s.rule];
    void* tactics = FindCharacterTacticsObject(s.head);
    BoardPosition start{};
    int w = 0;
    int h = 0;
    StatueEnemies cats;
    if (!r.slither[0] || !tactics || !ReadTacticsPosition(tactics, &start) || !ReadTacticsGridSize(s.head, &w, &h) ||
        !CollectStatueEnemies(s.head, nullptr, &cats) || cats.count == 0) {
        return;
    }
    BoardPosition path[4] = {};
    SnakeSlitherPick best = {};
    SnakeSlitherSearch(s, r, cats, start, path, 0, false, 0, -1, EdgeWrapOwner(s.head), w, h, &best);
    if (!best.found) {
        SnakeLog("snake_body: slither, boxed in; the AI moves it");
        return;
    }
    const BoardPosition end = best.path[best.length - 1];
    if (!CastUnitAbilityAt(s.head, r.slither, end)) {
        SnakeLog("snake_body: slither, the head has no such move");
        return;
    }
    char text[140];
    wsprintfA(text, "snake_body: slither (%d,%d) -> (%d,%d), %d tiles, score %d", start.x, start.y, end.x, end.y,
              best.length, best.score);
    SnakeLog(text);
}

void SnakeReleaseCorpses(void* reference);
void SnakeHoldCorpses(void* head);

void SnakeTurnBegin(void* character) {
    if (g_snake_rule_count == 0 || !character) {
        return;
    }
    SnakeReleaseCorpses(character);
    const int rule = SnakeHeadRule(character);
    if (rule < 0) {
        return;
    }
    SnakeBody* s = FindSnake(character, true);
    if (!s) {
        return;
    }
    SnakeHoldCorpses(character);
    const SnakeRule& r = g_snake_rules[rule];
    if (!s->started) {
        s->started = true;
        s->owed += r.start;
        if (s->owed > 0) {
            s->slither_after_grow = r.slither[0] != 0;
            QueueSnakeGrow(*s, true);
            return;
        }
    }
    if (r.slither[0]) {
        QueueSnakeSlither(*s);
    }
}

constexpr int kSnakeStepBlocked = 0x4E1E;
volatile LONG g_logged_snake_block = 0;

void SnakeBlockBodyPaths(const void* path_values, void* mover) {
    if (g_snake_rule_count == 0 || !mover || !path_values || !IsReadableAddress(path_values, 0x10)) {
        return;
    }
    SnakeBody* s = FindSnake(mover, false);
    if (!s && SnakeHeadRule(mover) < 0) {
        return;
    }
    int* cells = *reinterpret_cast<int* const*>(path_values);
    const int width = *reinterpret_cast<const int*>(static_cast<const char*>(path_values) + 8);
    const int height = *reinterpret_cast<const int*>(static_cast<const char*>(path_values) + 0xC);
    if (!cells || width <= 0 || height <= 0 || width > 64 || height > 64 ||
        !IsWritableAddress(cells, static_cast<SIZE_T>(width) * height * 12)) {
        return;
    }
    for (int i = 0; s && i < s->count; ++i) {
        const BoardPosition& p = s->tiles[i];
        if (p.x >= 0 && p.y >= 0 && p.x < width && p.y < height) {
            cells[(p.y * width + p.x) * 3] = kSnakeStepBlocked;
        }
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const void* const* objects = nullptr;
            std::uint32_t n = 0;
            if (!ReadBoardCellObjects(mover, BoardPosition{x, y}, &objects, &n)) {
                continue;
            }
            for (std::uint32_t k = 0; k < n; ++k) {
                void* unit = nullptr;
                if (TacticsObjectLayer(objects[k]) == kTacticsLayerCharacters &&
                    ReadTacticsObjectCharacter(objects[k], &unit) && unit && unit != mover) {
                    cells[(y * width + x) * 3] = kSnakeStepBlocked;
                    break;
                }
            }
        }
    }
    LogOnce(&g_logged_snake_block, kOwner, "snake_body: the head's body, units and corpses blocked in a path build");
}

constexpr int kMaxSnakeCorpses = 64;
struct SnakeCorpseHold {
    void* battle;
    unsigned char* objects[kMaxSnakeCorpses];
    unsigned char flags[kMaxSnakeCorpses];
    int count;
};
SnakeCorpseHold g_snake_corpse_hold = {};
volatile LONG g_logged_snake_corpses = 0;

void SnakeReleaseCorpses(void* reference) {
    SnakeCorpseHold& hold = g_snake_corpse_hold;
    if (hold.count == 0) {
        return;
    }
    int w = 0;
    int h = 0;
    if (hold.battle == ReadBattleKey(reference) && ReadTacticsGridSize(reference, &w, &h) && w > 0 && h > 0 &&
        w <= 64 && h <= 64) {
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const void* const* objects = nullptr;
                std::uint32_t n = 0;
                if (!ReadBoardCellObjects(reference, BoardPosition{x, y}, &objects, &n)) {
                    continue;
                }
                for (std::uint32_t k = 0; k < n; ++k) {
                    for (int i = 0; i < hold.count; ++i) {
                        void* unit = nullptr;
                        if (objects[k] == hold.objects[i] && ReadTacticsObjectCharacter(objects[k], &unit) && unit &&
                            UnitIsDead(unit) && IsWritableAddress(hold.objects[i] + 0x61, 1)) {
                            hold.objects[i][0x61] = hold.flags[i];
                        }
                    }
                }
            }
        }
    }
    hold.count = 0;
}

void SnakeHoldCorpses(void* head) {
    SnakeCorpseHold& hold = g_snake_corpse_hold;
    const unsigned char* own = static_cast<const unsigned char*>(FindCharacterTacticsObject(head));
    int w = 0;
    int h = 0;
    if (!own || !IsReadableAddress(own + 0x61, 1) || !ReadTacticsGridSize(head, &w, &h) || w <= 0 || h <= 0 ||
        w > 64 || h > 64) {
        return;
    }
    const unsigned char flag = own[0x61] ? own[0x61] : 1;
    hold.battle = ReadBattleKey(head);
    hold.count = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const void* const* objects = nullptr;
            std::uint32_t n = 0;
            if (!ReadBoardCellObjects(head, BoardPosition{x, y}, &objects, &n)) {
                continue;
            }
            for (std::uint32_t k = 0; k < n && hold.count < kMaxSnakeCorpses; ++k) {
                unsigned char* object = static_cast<unsigned char*>(const_cast<void*>(objects[k]));
                void* unit = nullptr;
                if (TacticsObjectLayer(object) != kTacticsLayerCharacters || !ReadTacticsObjectCharacter(object, &unit) ||
                    !unit || !UnitIsDead(unit) || !IsWritableAddress(object + 0x61, 1) || object[0x61] != 0) {
                    continue;
                }
                hold.objects[hold.count] = object;
                hold.flags[hold.count] = object[0x61];
                ++hold.count;
                object[0x61] = flag;
            }
        }
    }
    if (hold.count > 0) {
        char text[120];
        wsprintfA(text, "snake_body: %d corpse(s) block the head this turn (collision %d)", hold.count, flag);
        LogOnce(&g_logged_snake_corpses, kOwner, text);
    }
}
