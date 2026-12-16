constexpr int kMaxCrackPlans = 64;
constexpr int kMaxCrackTiles = 128;
constexpr int kMaxCrackBranches = 5;

struct CrackPlan {
    void* caster;
    std::uint64_t generation;
    void* battle;
    int ox, oy, dx, dy;
    bool fired;
    int fired_turn;
    int count;
    signed char tiles[kMaxCrackTiles][2];
};
CrackPlan g_crack_plans[kMaxCrackPlans] = {};
int g_crack_plan_next = 0;
volatile LONG g_crack_logs = 0;

int TurnCountOf(void* unit);

void CrackAdd(CrackPlan* p, int x, int y) {
    for (int i = 0; i < p->count; ++i) {
        if (p->tiles[i][0] == x && p->tiles[i][1] == y) {
            return;
        }
    }
    if (p->count < kMaxCrackTiles) {
        p->tiles[p->count][0] = static_cast<signed char>(x);
        p->tiles[p->count][1] = static_cast<signed char>(y);
        ++p->count;
    }
}

void CrackGrow(CrackPlan* p, int steps, int width, int height) {
    const int px = -p->dy;
    const int py = p->dx;
    int branches[kMaxCrackBranches] = {-1, 0, 1};
    int branch_count = 3;
    for (int step = 1; step <= steps; ++step) {
        int next[kMaxCrackBranches];
        int next_count = 0;
        for (int b = 0; b < branch_count; ++b) {
            int ways[2];
            int way_count = 0;
            const int roll = step == 1 ? 0 : NextBulletRandom(100);
            if (roll < 50) {
                ways[way_count++] = branches[b];
            } else if (roll < 85 || branch_count + next_count >= kMaxCrackBranches) {
                ways[way_count++] = branches[b] + (NextBulletRandom(2) ? 1 : -1);
            } else {
                ways[way_count++] = branches[b] - 1;
                ways[way_count++] = branches[b] + 1;
            }
            for (int w = 0; w < way_count; ++w) {
                const int x = p->ox + p->dx * step + px * ways[w];
                const int y = p->oy + p->dy * step + py * ways[w];
                if (x < 0 || y < 0 || x >= width || y >= height) {
                    continue;
                }
                bool seen = false;
                for (int s = 0; s < next_count; ++s) {
                    seen = seen || next[s] == ways[w];
                }
                if (!seen && next_count < kMaxCrackBranches) {
                    next[next_count++] = ways[w];
                }
            }
        }
        if (next_count == 0) {
            break;
        }
        for (int s = 0; s < next_count; ++s) {
            CrackAdd(p, p->ox + p->dx * step + px * next[s], p->oy + p->dy * step + py * next[s]);
            branches[s] = next[s];
        }
        branch_count = next_count;
    }
}

void CrackMirror(CrackPlan* p, int width, int height) {
    const int px = -p->dy;
    const int py = p->dx;
    const int forward = p->count;
    for (int i = 0; i < forward; ++i) {
        const int rx = p->tiles[i][0] - p->ox;
        const int ry = p->tiles[i][1] - p->oy;
        const int step = rx * p->dx + ry * p->dy;
        const int side = rx * px + ry * py;
        const int x = p->ox - p->dx * step + px * side;
        const int y = p->oy - p->dy * step + py * side;
        if (x >= 0 && y >= 0 && x < width && y < height) {
            CrackAdd(p, x, y);
        }
    }
}

int CrackTiles(void* caster, const AbilityKeywordInfo* k, const std::uint32_t* native, std::uint64_t selected,
               std::uint64_t* out, int capacity) {
    std::uint64_t generation = 0;
    int width = 0, height = 0;
    if (!caster || !k || !out || !native || !IsReadableAddress(native, sizeof(std::uint32_t) * 4) ||
        !ReadCharacterGeneration(caster, &generation) || !ReadTacticsGridSize(caster, &width, &height)) {
        return 0;
    }
    const std::uint32_t native_count = native[1];
    const std::uint64_t* native_tiles = *reinterpret_cast<const std::uint64_t* const*>(native + 2);
    if (native_count == 0 || native_count > 256 || !native_tiles ||
        !IsReadableAddress(native_tiles, native_count * sizeof(std::uint64_t))) {
        return 0;
    }
    BoardPosition first = {}, second = {}, from = {};
    ReadBoardPosition(native_tiles[0], &first);
    int dx = 0, dy = 0;
    if (native_count >= 2) {
        ReadBoardPosition(native_tiles[1], &second);
        dx = second.x - first.x;
        dy = second.y - first.y;
    }
    if (std::abs(dx) + std::abs(dy) != 1) {
        void* tactics = FindCharacterTacticsObject(caster);
        if (!tactics || !ReadTacticsPosition(tactics, &from)) {
            return 0;
        }
        dx = first.x - from.x;
        dy = first.y - from.y;
        if (std::abs(dx) >= std::abs(dy)) {
            dx = dx > 0 ? 1 : -1;
            dy = 0;
        } else {
            dy = dy > 0 ? 1 : -1;
            dx = 0;
        }
    }
    int ox = first.x - dx;
    int oy = first.y - dy;
    if (k->crack_from_target) {
        BoardPosition aim = {};
        ReadBoardPosition(selected, &aim);
        dx = dy = 0;
        for (std::uint32_t i = 0; i < native_count && dx == 0 && dy == 0; ++i) {
            BoardPosition p = {};
            ReadBoardPosition(native_tiles[i], &p);
            if (p.y == aim.y && p.x != aim.x) {
                dx = p.x > aim.x ? 1 : -1;
            } else if (p.x == aim.x && p.y != aim.y) {
                dy = p.y > aim.y ? 1 : -1;
            }
        }
        if (dx == 0 && dy == 0) {
            return 0;
        }
        ox = aim.x;
        oy = aim.y;
    }
    void* battle = ReadBattleKey(caster);
    const int turn = TurnCountOf(caster);
    CrackPlan* p = nullptr;
    for (CrackPlan& c : g_crack_plans) {
        if (c.caster == caster && c.generation == generation && c.battle == battle && c.ox == ox &&
            c.oy == oy && c.dx == dx && c.dy == dy) {
            p = &c;
        }
    }
    if (!p || (p->fired && p->fired_turn != turn)) {
        if (!p) {
            p = &g_crack_plans[g_crack_plan_next];
            g_crack_plan_next = (g_crack_plan_next + 1) % kMaxCrackPlans;
        }
        MemoryZeroBytes(p, sizeof(CrackPlan));
        p->caster = caster;
        p->generation = generation;
        p->battle = battle;
        p->ox = ox;
        p->oy = oy;
        p->dx = dx;
        p->dy = dy;
        CrackGrow(p, k->crack_path, width, height);
        if (k->crack_mirror) {
            CrackMirror(p, width, height);
        }
        if (g_log && InterlockedIncrement(&g_crack_logs) <= 40) {
            char text[120];
            wsprintfA(text, "crack_path: new crack from (%d, %d) way (%d, %d), %d tiles", ox, oy, dx, dy, p->count);
            Log(kOwner, text);
        }
    }
    int count = 0;
    for (int i = 0; i < p->count; ++i) {
        SceneAddTile(out, capacity, &count, p->tiles[i][0], p->tiles[i][1]);
    }
    return count;
}

void CrackOnTrigger(void* ability, void* caster) {
    if (!ability || !caster || AbilityKeywords(ability)->crack_path <= 0) {
        return;
    }
    const int turn = TurnCountOf(caster);
    for (CrackPlan& c : g_crack_plans) {
        if (c.caster == caster && !c.fired) {
            c.fired = true;
            c.fired_turn = turn;
        }
    }
}
