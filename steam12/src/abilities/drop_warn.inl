constexpr int kMaxDropPlans = 8;
constexpr int kMaxDropTiles = 24;

struct DropPlan {
    void* caster;
    std::uint64_t generation;
    void* battle;
    bool fired;
    int count;
    signed char tiles[kMaxDropTiles][2];
};
DropPlan g_drop_plans[kMaxDropPlans] = {};
int g_drop_plan_next = 0;

volatile LONG g_drop_logs = 0;

void DropLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_drop_logs) <= 60) {
        Log(kOwner, text);
    }
}

DropPlan* FindDropPlan(void* caster) {
    std::uint64_t generation = 0;
    if (!caster || !ReadCharacterGeneration(caster, &generation)) {
        return nullptr;
    }
    void* battle = ReadBattleKey(caster);
    for (DropPlan& p : g_drop_plans) {
        if (p.caster == caster && p.generation == generation && p.battle == battle) {
            return &p;
        }
    }
    return nullptr;
}

bool DropTileTaken(const DropPlan* skip, int x, int y) {
    for (const DropPlan& p : g_drop_plans) {
        if (&p == skip || !p.caster || p.fired || !BulletUnitLive(p.caster, p.generation)) {
            continue;
        }
        for (int i = 0; i < p.count; ++i) {
            if (p.tiles[i][0] == x && p.tiles[i][1] == y) {
                return true;
            }
        }
    }
    return false;
}

DropPlan* NewDropPlan(void* caster, int n) {
    std::uint64_t generation = 0;
    int width = 0, height = 0;
    if (!ReadCharacterGeneration(caster, &generation) || !ReadTacticsGridSize(caster, &width, &height) ||
        width <= 0 || height <= 0) {
        return nullptr;
    }
    DropPlan* p = FindDropPlan(caster);
    if (!p) {
        p = &g_drop_plans[g_drop_plan_next];
        g_drop_plan_next = (g_drop_plan_next + 1) % kMaxDropPlans;
    }
    MemoryZeroBytes(p, sizeof(DropPlan));
    p->caster = caster;
    p->generation = generation;
    p->battle = ReadBattleKey(caster);
    if (width > kSceneSide) width = kSceneSide;
    if (height > kSceneSide) height = kSceneSide;
    static signed char free_tiles[kSceneSide * kSceneSide][2];
    int free_count = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (!FindBlockerAtPosition(caster, BoardPosition{x, y}) && !DropTileTaken(p, x, y)) {
                free_tiles[free_count][0] = static_cast<signed char>(x);
                free_tiles[free_count][1] = static_cast<signed char>(y);
                ++free_count;
            }
        }
    }
    if (n > kMaxDropTiles) n = kMaxDropTiles;
    while (p->count < n && free_count > 0) {
        const int pick = NextBulletRandom(free_count);
        p->tiles[p->count][0] = free_tiles[pick][0];
        p->tiles[p->count][1] = free_tiles[pick][1];
        ++p->count;
        free_tiles[pick][0] = free_tiles[free_count - 1][0];
        free_tiles[pick][1] = free_tiles[free_count - 1][1];
        --free_count;
    }
    char text[96];
    wsprintfA(text, "drop_warn: %d drop tile(s) picked", p->count);
    DropLog(text);
    return p;
}

int DropTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out, int capacity) {
    if (!caster || !k || !out) {
        return 0;
    }
    DropPlan* p = FindDropPlan(caster);
    int count = 0;
    if (k->drop_warn > 0) {
        if (!p || p->fired) {
            p = NewDropPlan(caster, k->drop_warn);
        }
        for (int i = 0; p && i < p->count; ++i) {
            SceneAddTile(out, capacity, &count, p->tiles[i][0], p->tiles[i][1]);
        }
        return count;
    }
    if (!p) {
        return 0;
    }
    const int last = k->drop_land_from + k->drop_land;
    for (int i = k->drop_land_from; i < last && i < p->count; ++i) {
        if (!FindBlockerAtPosition(caster, BoardPosition{p->tiles[i][0], p->tiles[i][1]})) {
            SceneAddTile(out, capacity, &count, p->tiles[i][0], p->tiles[i][1]);
        }
    }
    return count;
}

void DropWarnOnTrigger(void* ability, void* caster) {
    if (!ability || !caster || AbilityKeywords(ability)->drop_warn <= 0) {
        return;
    }
    if (DropPlan* p = FindDropPlan(caster)) {
        p->fired = true;
    }
}

bool DropWarnApplyAtTile(void* ability) {
    return AbilityKeywords(ability)->drop_warn > 0;
}
