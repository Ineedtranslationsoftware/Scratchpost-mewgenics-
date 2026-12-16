constexpr int kMaxBlitzPlans = 128;
constexpr int kMaxBlitzHops = 4;
constexpr int kMaxBlitzLine = 24;
constexpr int kMaxBlitzEchoes = 24;

struct BlitzHop {
    int sx, sy;
    int dx, dy;
    int count;
    signed char tiles[kMaxBlitzLine][2];
};

struct BlitzPlan {
    void* caster;
    std::uint64_t generation;
    void* battle;
    int ax, ay, ox, oy;
    int length;
    bool fired;
    int fired_turn;
    int made_turn;
    ULONGLONG used;
    int hop_count;
    BlitzHop hops[kMaxBlitzHops];
};
BlitzPlan g_blitz_plans[kMaxBlitzPlans] = {};

struct BlitzEcho {
    void* battle;
    int ix, iy;
    BlitzHop line;
    bool live;
    void* owner;
    std::uint64_t owner_generation;
    int round;
    int born_turn;
    bool drill;
};
BlitzEcho g_blitz_echoes[kMaxBlitzEchoes] = {};
int g_blitz_echo_next = 0;

struct BlitzRun {
    void* caster;
    std::uint64_t generation;
    char land[48], image[48], cut[48], end[48];
    int hop_count;
    BlitzHop hops[kMaxBlitzHops];
    int hop;
    int phase;
    int cutting;
};
BlitzRun g_blitz_run = {};
volatile LONG g_blitz_logs = 0;

bool UnitIsDead(const void* unit);
bool TileHoldsAnyUnit(void* reference, const BoardPosition& p);
bool ForceCastOwned(void* unit, const char* id, const BoardPosition& target,
                    const BoardPosition* facing);
bool DrillOwner(void* unit);

void LogBlitz(const char* text) {
    if (g_log && InterlockedIncrement(&g_blitz_logs) <= 80) {
        Log(kOwner, text);
    }
}

bool BlitzBlocked(void* ref, int x, int y, int width, int height) {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return true;
    }
    const void* const* objects = nullptr;
    std::uint32_t count = 0;
    if (!ReadBoardCellObjects(ref, BoardPosition{x, y}, &objects, &count)) {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        if (TacticsObjectLayer(objects[i]) == kTacticsLayerAll) {
            return true;
        }
    }
    return false;
}

void* BlitzFoeAt(void* caster, int faction, int x, int y) {
    void* unit = FindCharacterAtPosition(caster, BoardPosition{x, y});
    int other = -1;
    if (unit && unit != caster && !UnitIsDead(unit) && ReadAt(unit, kCharacterFactionOffset, &other) &&
        CandleFactionsOppose(faction, other)) {
        return unit;
    }
    return nullptr;
}

bool BlitzFree(void* caster, int x, int y) {
    return !FindBlockerAtPosition(caster, BoardPosition{x, y}) && !TileHoldsAnyUnit(caster, BoardPosition{x, y});
}

int BlitzSign(int v) {
    return v > 0 ? 1 : (v < 0 ? -1 : 0);
}

void BlitzAddLineTile(BlitzHop* h, void* ref, int x, int y, int width, int height) {
    if ((x == h->sx && y == h->sy) || (x == h->dx && y == h->dy) || BlitzBlocked(ref, x, y, width, height)) {
        return;
    }
    for (int i = 0; i < h->count; ++i) {
        if (h->tiles[i][0] == x && h->tiles[i][1] == y) {
            return;
        }
    }
    if (h->count < kMaxBlitzLine) {
        h->tiles[h->count][0] = static_cast<signed char>(x);
        h->tiles[h->count][1] = static_cast<signed char>(y);
        ++h->count;
    }
}

void BlitzTrace(BlitzHop* h, void* ref, int x0, int y0, int x1, int y1, int width, int height) {
    const int ddx = x1 > x0 ? x1 - x0 : x0 - x1;
    const int ddy = y1 > y0 ? y1 - y0 : y0 - y1;
    const int sx = BlitzSign(x1 - x0), sy = BlitzSign(y1 - y0);
    int err = ddx - ddy;
    int x = x0, y = y0;
    for (int guard = 0; guard < 64; ++guard) {
        BlitzAddLineTile(h, ref, x, y, width, height);
        if (x == x1 && y == y1) {
            break;
        }
        const int e2 = err * 2;
        if (e2 > -ddy) {
            err -= ddy;
            x += sx;
        }
        if (e2 < ddx) {
            err += ddx;
            y += sy;
        }
    }
}

bool BlitzTileTaken(const BlitzPlan* p, int x, int y) {
    for (int i = 0; i < p->hop_count; ++i) {
        if ((p->hops[i].dx == x && p->hops[i].dy == y) || (p->hops[i].sx == x && p->hops[i].sy == y)) {
            return true;
        }
    }
    return false;
}

bool BlitzOnLine(const BlitzPlan* p, int x, int y) {
    for (int i = 0; i < p->hop_count; ++i) {
        for (int t = 0; t < p->hops[i].count; ++t) {
            if (p->hops[i].tiles[t][0] == x && p->hops[i].tiles[t][1] == y) {
                return true;
            }
        }
    }
    return false;
}

bool BlitzHopThrough(BlitzPlan* p, void* caster, int sx, int sy, int tx, int ty, int width, int height,
                     BlitzHop* out) {
    const int dx = tx - sx, dy = ty - sy;
    const int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    int stx = BlitzSign(dx), sty = BlitzSign(dy);
    if (adx >= ady * 2) {
        sty = 0;
    } else if (ady >= adx * 2) {
        stx = 0;
    }
    if (stx == 0 && sty == 0) {
        return false;
    }
    for (int k = 1; k <= 3; ++k) {
        const int bx = tx + stx * k, by = ty + sty * k;
        if (BlitzBlocked(caster, bx, by, width, height)) {
            return false;
        }
        if (!BlitzFree(caster, bx, by) || BlitzTileTaken(p, bx, by)) {
            continue;
        }
        MemoryZeroBytes(out, sizeof(BlitzHop));
        out->sx = sx;
        out->sy = sy;
        out->dx = bx;
        out->dy = by;
        BlitzTrace(out, caster, sx, sy, tx, ty, width, height);
        BlitzTrace(out, caster, tx, ty, bx, by, width, height);
        return out->count > 0;
    }
    return false;
}

void BlitzMake(BlitzPlan* p, void* caster, int length) {
    int width = 0, height = 0, faction = -1;
    ReadTacticsGridSize(caster, &width, &height);
    ReadAt(caster, kCharacterFactionOffset, &faction);
    p->hop_count = 0;
    if (!BlitzFoeAt(caster, faction, p->ax, p->ay)) {
        return;
    }
    BlitzHop hop = {};
    if (!BlitzHopThrough(p, caster, p->ox, p->oy, p->ax, p->ay, width, height, &hop)) {
        return;
    }
    p->hops[p->hop_count++] = hop;
    while (p->hop_count < length && p->hop_count < kMaxBlitzHops) {
        const int fx = p->hops[p->hop_count - 1].dx, fy = p->hops[p->hop_count - 1].dy;
        int best = 1 << 30;
        BlitzHop best_hop = {};
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (!BlitzFoeAt(caster, faction, x, y) || BlitzOnLine(p, x, y)) {
                    continue;
                }
                const int d = (x > fx ? x - fx : fx - x) + (y > fy ? y - fy : fy - y);
                if (d >= best || !BlitzHopThrough(p, caster, fx, fy, x, y, width, height, &hop)) {
                    continue;
                }
                best = d;
                best_hop = hop;
            }
        }
        if (best == (1 << 30)) {
            break;
        }
        p->hops[p->hop_count++] = best_hop;
    }
}

BlitzPlan* BlitzPlanFor(void* caster, int ax, int ay, int length, bool make) {
    std::uint64_t generation = 0;
    BoardPosition here = {};
    void* tactics = FindCharacterTacticsObject(caster);
    if (!caster || !ReadCharacterGeneration(caster, &generation) || !tactics || !ReadTacticsPosition(tactics, &here)) {
        return nullptr;
    }
    void* battle = ReadBattleKey(caster);
    const int turn = TurnCountOf(caster);
    BlitzPlan* p = nullptr;
    BlitzPlan* oldest = &g_blitz_plans[0];
    for (BlitzPlan& c : g_blitz_plans) {
        if (c.caster == caster && c.generation == generation && c.battle == battle && c.ax == ax && c.ay == ay &&
            c.length == length && (c.fired || (c.ox == here.x && c.oy == here.y))) {
            p = &c;
        }
        if (c.used < oldest->used) {
            oldest = &c;
        }
    }
    const bool stale = p && ((p->fired && p->fired_turn != turn) || (!p->fired && turn - p->made_turn > 1));
    if (!p || stale) {
        if (!make) {
            return nullptr;
        }
        if (!p) {
            p = oldest;
        }
        MemoryZeroBytes(p, sizeof(BlitzPlan));
        p->caster = caster;
        p->generation = generation;
        p->battle = battle;
        p->ax = ax;
        p->ay = ay;
        p->ox = here.x;
        p->oy = here.y;
        p->length = length;
        p->made_turn = turn;
        BlitzMake(p, caster, length);
        if (g_log && InterlockedIncrement(&g_blitz_logs) <= 80) {
            char text[160];
            int tiles = 0;
            for (int i = 0; i < p->hop_count; ++i) {
                tiles += p->hops[i].count;
            }
            wsprintfA(text, "blitz_path: chain aimed at (%d, %d) from (%d, %d): %d blink(s), %d tile(s)", ax, ay,
                      here.x, here.y, p->hop_count, tiles);
            Log(kOwner, text);
        }
    }
    p->used = GetTickCount64();
    return p;
}

int BlitzTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t selected, std::uint64_t* out, int capacity) {
    BoardPosition aim = {};
    ReadBoardPosition(selected, &aim);
    BlitzPlan* p = BlitzPlanFor(caster, aim.x, aim.y, k->blitz_path, true);
    if (!p) {
        return 0;
    }
    int count = 0;
    for (int i = 0; i < p->hop_count; ++i) {
        for (int t = 0; t < p->hops[i].count; ++t) {
            SceneAddTile(out, capacity, &count, p->hops[i].tiles[t][0], p->hops[i].tiles[t][1]);
        }
    }
    return count;
}

int BlitzEchoTiles(void* caster, std::uint64_t* out, int capacity) {
    const BlitzHop* line = nullptr;
    if (caster == g_blitz_run.caster && g_blitz_run.cutting >= 0) {
        line = &g_blitz_run.hops[g_blitz_run.cutting];
    } else {
        BoardPosition here = {};
        void* tactics = FindCharacterTacticsObject(caster);
        if (!tactics || !ReadTacticsPosition(tactics, &here)) {
            return 0;
        }
        void* battle = ReadBattleKey(caster);
        for (const BlitzEcho& e : g_blitz_echoes) {
            if (e.live && e.battle == battle && e.ix == here.x && e.iy == here.y) {
                line = &e.line;
            }
        }
    }
    int count = 0;
    for (int i = 0; line && i < line->count; ++i) {
        SceneAddTile(out, capacity, &count, line->tiles[i][0], line->tiles[i][1]);
    }
    return count;
}

void BlitzRememberEcho(void* owner, int ix, int iy, const BlitzHop& line) {
    void* battle = ReadBattleKey(owner);
    BlitzEcho* e = nullptr;
    for (BlitzEcho& c : g_blitz_echoes) {
        if (c.live && c.battle == battle && c.ix == ix && c.iy == iy) {
            e = &c;
        }
    }
    if (!e) {
        e = &g_blitz_echoes[g_blitz_echo_next];
        g_blitz_echo_next = (g_blitz_echo_next + 1) % kMaxBlitzEchoes;
    }
    e->battle = battle;
    e->ix = ix;
    e->iy = iy;
    e->line = line;
    e->live = true;
    e->owner = owner;
    e->owner_generation = 0;
    ReadCharacterGeneration(owner, &e->owner_generation);
    e->round = BattleRound(owner);
    e->born_turn = TurnCountOf(owner);
    e->drill = DrillOwner(owner);
}

void RunBlitzStep(std::uintptr_t) {
    BlitzRun& r = g_blitz_run;
    std::uint64_t generation = 0;
    if (!r.caster || UnitIsDead(r.caster) || !ReadCharacterGeneration(r.caster, &generation) ||
        generation != r.generation) {
        r = {};
        return;
    }
    r.cutting = -1;
    while (r.hop < r.hop_count) {
        const BlitzHop& h = r.hops[r.hop];
        const int phase = r.phase;
        r.phase = (r.phase + 1) % 3;
        if (r.phase == 0) {
            ++r.hop;
        }
        bool cast = false;
        if (phase == 0 && r.land[0] && BlitzFree(r.caster, h.dx, h.dy)) {
            cast = ForceCastOwned(r.caster, r.land, BoardPosition{h.dx, h.dy}, nullptr);
        } else if (phase == 1 && r.image[0] && BlitzFree(r.caster, h.sx, h.sy)) {
            BlitzRememberEcho(r.caster, h.sx, h.sy, h);
            cast = ForceCastOwned(r.caster, r.image, BoardPosition{h.sx, h.sy}, nullptr);
        } else if (phase == 2 && r.cut[0]) {
            BoardPosition here = {};
            void* tactics = FindCharacterTacticsObject(r.caster);
            if (tactics && ReadTacticsPosition(tactics, &here)) {
                r.cutting = static_cast<int>(&h - r.hops);
                cast = ForceCastOwned(r.caster, r.cut, here, nullptr);
                if (!cast) {
                    r.cutting = -1;
                }
            }
        }
        if (g_log && InterlockedIncrement(&g_blitz_logs) <= 80) {
            static const char* const kPhase[3] = {"land on", "image on", "cut from"};
            char text[120];
            wsprintfA(text, "blitz_path: blink %d %s (%d, %d): %s", static_cast<int>(&h - r.hops) + 1, kPhase[phase],
                      phase == 1 ? h.sx : h.dx, phase == 1 ? h.sy : h.dy, cast ? "cast" : "skipped");
            Log(kOwner, text);
        }
        if (cast) {
            if (!QueueGameCallback(r.caster, &RunBlitzStep, 0)) {
                LogBlitz("blitz_path: no game queue; the rest of the Blitz is dropped");
                r = {};
            }
            return;
        }
    }
    if (r.end[0]) {
        BoardPosition here = {};
        void* tactics = FindCharacterTacticsObject(r.caster);
        if (tactics && ReadTacticsPosition(tactics, &here)) {
            ForceCastOwned(r.caster, r.end, here, nullptr);
        }
    }
    LogBlitz("blitz_path: done");
    r = {};
}

void BlitzOnTrigger(void* ability, void* caster, void* turn_action) {
    if (!ability || !caster) {
        return;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (k->blitz_path <= 0) {
        return;
    }
    const int turn = TurnCountOf(caster);
    BlitzPlan* p = nullptr;
    if (turn_action && IsReadableAddress(static_cast<char*>(turn_action) + 0x10, sizeof(std::uint64_t))) {
        BoardPosition aim = {};
        ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(static_cast<char*>(turn_action) + 0x10), &aim);
        for (BlitzPlan& c : g_blitz_plans) {
            if (c.caster == caster && !c.fired && c.ax == aim.x && c.ay == aim.y && c.length == k->blitz_path &&
                (!p || c.used > p->used)) {
                p = &c;
            }
        }
        if (!p) {
            p = BlitzPlanFor(caster, aim.x, aim.y, k->blitz_path, true);
            if (p && p->fired) {
                p = nullptr;
            }
        }
    }
    if (!p) {
        for (BlitzPlan& c : g_blitz_plans) {
            if (c.caster == caster && !c.fired && (!p || c.used > p->used)) {
                p = &c;
            }
        }
    }
    for (BlitzPlan& c : g_blitz_plans) {
        if (c.caster == caster && !c.fired) {
            c.fired = true;
            c.fired_turn = turn;
        }
    }
    if (!p || p->hop_count == 0) {
        LogBlitz("blitz_path: went off with no chain found");
        return;
    }
    BlitzRun& r = g_blitz_run;
    r = {};
    r.caster = caster;
    ReadCharacterGeneration(caster, &r.generation);
    lstrcpynA(r.land, k->blitz_land, sizeof(r.land));
    lstrcpynA(r.image, k->blitz_image, sizeof(r.image));
    lstrcpynA(r.cut, k->blitz_cut, sizeof(r.cut));
    lstrcpynA(r.end, k->blitz_end, sizeof(r.end));
    r.hop_count = p->hop_count;
    for (int i = 0; i < p->hop_count; ++i) {
        r.hops[i] = p->hops[i];
    }
    r.cutting = -1;
    if (!QueueGameCallback(caster, &RunBlitzStep, 0)) {
        RunBlitzStep(0);
    }
    if (g_log && InterlockedIncrement(&g_blitz_logs) <= 80) {
        char text[120];
        wsprintfA(text, "blitz_path: went off from (%d, %d), %d blink(s)", p->ox, p->oy, p->hop_count);
        Log(kOwner, text);
    }
}
