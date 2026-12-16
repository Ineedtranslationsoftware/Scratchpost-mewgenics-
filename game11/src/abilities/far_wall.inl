volatile LONG g_far_wall_logs = 0;

struct FarWalls {
    int width;
    int height;
    int far_x;
    int far_y;
};

bool ReadFarWalls(void* reference_character, FarWalls* out) {
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(reference_character, &width, &height)) {
        return false;
    }
    auto screen_y = [&](float x, float y) {
        float a = x - (width - 1) * 0.5f;
        float b = y - (height - 1) * 0.5f;
        if (g_board_calib.orient & 1) {
            const float swap = a;
            a = b;
            b = swap;
        }
        if (g_board_calib.orient & 2) a = -a;
        if (g_board_calib.orient & 4) b = -b;
        return a + b;
    };
    const float mid_x = (width - 1) * 0.5f;
    const float mid_y = (height - 1) * 0.5f;
    out->width = width;
    out->height = height;
    out->far_x = screen_y(static_cast<float>(width - 1), mid_y) < screen_y(0.0f, mid_y) ? width - 1 : 0;
    out->far_y = screen_y(mid_x, static_cast<float>(height - 1)) < screen_y(mid_x, 0.0f) ? height - 1 : 0;
    return true;
}

int FarWallSide(const FarWalls& walls, const BoardPosition& tile) {
    return REAT::Board::FarWallSide(walls, tile);
}

bool FarWallUnitIsEnemy(void* caster, void* unit) {
    int caster_faction = 0;
    int unit_faction = 0;
    if (!unit || unit == caster || !ReadAt(caster, kCharacterFactionOffset, &caster_faction) ||
        !ReadAt(unit, kCharacterFactionOffset, &unit_faction) || ReadHealthPlusShield(unit) <= 0) {
        return false;
    }
    return (caster_faction == 2) != (unit_faction == 2);
}

int FarWallLineEnemies(void* caster, const FarWalls& walls, const BoardPosition& tile, int side) {
    void* counted[32] = {};
    int count = 0;
    for (int y = 0; y < walls.height; ++y) {
        for (int x = 0; x < walls.width; ++x) {
            const bool in_line = side == 1 ? (y >= tile.y - 1 && y <= tile.y + 1)
                                           : (x >= tile.x - 1 && x <= tile.x + 1);
            if (!in_line) {
                continue;
            }
            const void* const* objects = nullptr;
            std::uint32_t n = 0;
            if (!ReadBoardCellObjects(caster, BoardPosition{x, y}, &objects, &n)) {
                continue;
            }
            for (std::uint32_t k = 0; k < n; ++k) {
                if (TacticsObjectLayer(objects[k]) != kTacticsLayerCharacters) {
                    continue;
                }
                void* unit = nullptr;
                if (!ReadTacticsObjectCharacter(objects[k], &unit) || !FarWallUnitIsEnemy(caster, unit)) {
                    continue;
                }
                bool seen = false;
                for (int c = 0; c < count; ++c) {
                    seen = seen || counted[c] == unit;
                }
                if (!seen && count < 32) {
                    counted[count++] = unit;
                }
            }
        }
    }
    return count;
}

struct FarWallCache {
    void* caster;
    void* battle;
    ULONGLONG tick;
    FarWalls walls;
    int line_x[64];
    int line_y[64];
    int best_x;
    int best_y;
};
FarWallCache g_far_wall_cache = {};
constexpr ULONGLONG kFarWallCacheMs = 250;

const FarWallCache* FarWallCounts(void* caster) {
    FarWallCache& c = g_far_wall_cache;
    void* battle = ReadBattleKey(caster);
    if (c.caster == caster && c.battle == battle && GetTickCount64() - c.tick < kFarWallCacheMs) {
        return &c;
    }
    FarWalls walls;
    if (!ReadFarWalls(caster, &walls) || walls.width > 64 || walls.height > 64) {
        return nullptr;
    }
    c.caster = caster;
    c.battle = battle;
    c.tick = GetTickCount64();
    c.walls = walls;
    c.best_x = c.best_y = 0;
    for (int i = 0; i < 64; ++i) {
        c.line_x[i] = c.line_y[i] = -1;
    }
    for (int i = 1; i <= walls.height - 2; ++i) {
        const BoardPosition t{walls.far_x, i};
        if (FarWallSide(walls, t) == 1) {
            c.line_x[i] = FarWallLineEnemies(caster, walls, t, 1);
            if (c.line_x[i] > c.best_x) c.best_x = c.line_x[i];
        }
    }
    for (int i = 1; i <= walls.width - 2; ++i) {
        const BoardPosition t{i, walls.far_y};
        if (FarWallSide(walls, t) == 2) {
            c.line_y[i] = FarWallLineEnemies(caster, walls, t, 2);
            if (c.line_y[i] > c.best_y) c.best_y = c.line_y[i];
        }
    }
    if (g_log && InterlockedIncrement(&g_far_wall_logs) <= 30) {
        char text[200];
        wsprintfA(text, "target_far_wall: board %dx%d, far walls x=%d and y=%d, best lines hold %d / %d enemies",
                  walls.width, walls.height, walls.far_x, walls.far_y, c.best_x, c.best_y);
        Log(kOwner, text);
    }
    return &c;
}

struct FarWallPick {
    void* caster;
    void* battle;
    void* unit;
    int min_x;
    int min_y;
    int max_x;
    int max_y;
};
constexpr int kMaxFarWallPicks = 4;
FarWallPick g_far_wall_picks[kMaxFarWallPicks] = {};
int g_far_wall_pick_next = 0;

void FarWallTurnBegin(void* character) {
    for (FarWallPick& pick : g_far_wall_picks) {
        if (pick.caster == character) {
            pick.unit = nullptr;
        }
    }
}

const FarWallPick* FarWallRandomTarget(void* caster, const FarWalls& walls) {
    void* battle = ReadBattleKey(caster);
    FarWallPick* pick = nullptr;
    for (FarWallPick& p : g_far_wall_picks) {
        if (p.caster == caster) {
            pick = &p;
            break;
        }
    }
    if (pick && pick->battle == battle && pick->unit &&
        FollowUpCharacterAlive(pick->unit)) {
        return pick;
    }
    if (!pick) {
        pick = &g_far_wall_picks[g_far_wall_pick_next];
        g_far_wall_pick_next = (g_far_wall_pick_next + 1) % kMaxFarWallPicks;
    }
    *pick = {caster, battle, nullptr, 0, 0, 0, 0};
    void* foes[32] = {};
    int count = 0;
    for (int y = 0; y < walls.height; ++y) {
        for (int x = 0; x < walls.width; ++x) {
            const void* const* objects = nullptr;
            std::uint32_t n = 0;
            if (!ReadBoardCellObjects(caster, BoardPosition{x, y}, &objects, &n)) {
                continue;
            }
            for (std::uint32_t k = 0; k < n; ++k) {
                if (TacticsObjectLayer(objects[k]) != kTacticsLayerCharacters) {
                    continue;
                }
                void* unit = nullptr;
                if (!ReadTacticsObjectCharacter(objects[k], &unit) ||
                    !FarWallUnitIsEnemy(caster, unit)) {
                    continue;
                }
                unsigned char inanimate = 0;
                if (ReadAt(unit, kCharacterBounceExcludedOffset, &inanimate) && inanimate) {
                    continue;
                }
                bool seen = false;
                for (int c = 0; c < count; ++c) {
                    seen = seen || foes[c] == unit;
                }
                if (!seen && count < 32) {
                    foes[count++] = unit;
                }
            }
        }
    }
    if (count == 0) {
        return nullptr;
    }
    void* chosen = foes[NextLandingFacingRandom(count)];
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0, width = 0, height = 0;
    if (!ReadUnitFootprint(chosen, &min_x, &min_y, &max_x, &max_y, &width, &height)) {
        return nullptr;
    }
    *pick = {caster, battle, chosen, min_x, min_y, max_x, max_y};
    if (g_log && InterlockedIncrement(&g_far_wall_logs) <= 30) {
        char name[96] = {};
        StdStringReadValue(static_cast<const char*>(chosen) + 0x248, name, sizeof(name));
        char text[200];
        wsprintfA(text, "target_far_wall: random pick %s at %d,%d (of %d foes)",
                  name[0] ? name : "?", min_x, min_y, count);
        Log(kOwner, text);
    }
    return pick;
}

bool FarWallLineCrossesPick(const FarWallPick& pick, const BoardPosition& tile, int side) {
    return REAT::Board::FarWallLineCrossesPick(pick, tile, side);
}

bool FarWallTargetAllowed(void* ability, std::uint64_t target) {
    const int walls_allowed = AbilityKeywords(ability)->target_far_wall;
    if (!walls_allowed ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10, sizeof(void*))) {
        return true;
    }
    void* caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    BoardPosition tile;
    if (!caster || !ReadBoardPosition(target, &tile)) {
        return true;
    }
    const FarWallCache* c = FarWallCounts(caster);
    if (!c) {
        LogOnce(&g_far_wall_logs, kOwner, "target_far_wall: the board could not be read, nothing filtered");
        return true;
    }
    const int side = FarWallSide(c->walls, tile);
    if (side == 0 || !(walls_allowed & side)) {
        return false;
    }
    void* primed = nullptr;
    if (ReadAt(caster, kCharacterPrimedAbilityOffset, &primed) && primed == ability) {
        return true;
    }
    if (AbilityKeywords(ability)->target_far_wall_random) {
        const FarWallPick* pick = FarWallRandomTarget(caster, c->walls);
        if (pick) {
            return FarWallLineCrossesPick(*pick, tile, side);
        }
    }
    int best = 0;
    if (walls_allowed & 1) best = c->best_x;
    if ((walls_allowed & 2) && c->best_y > best) best = c->best_y;
    const int here = side == 1 ? c->line_x[tile.y] : c->line_y[tile.x];
    return here >= best;
}
