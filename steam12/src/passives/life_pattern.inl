constexpr int kMaxLifeRules = 4;
constexpr int kMaxLifeSeeds = 16;
constexpr int kLifeMaxSide = 64;
constexpr int kMaxLifeBoards = 4;
constexpr int kMaxLifeShapeCells = 12;
constexpr int kMaxLifeTurnSteps = 8;

struct LifeShape {
    const char* name;
    int count;
    signed char cells[kMaxLifeShapeCells][2];
};
const LifeShape kLifeShapes[] = {
    {"blinker", 3, {{0, 0}, {1, 0}, {2, 0}}},
    {"toad", 6, {{1, 0}, {2, 0}, {3, 0}, {0, 1}, {1, 1}, {2, 1}}},
    {"beacon", 6, {{0, 0}, {1, 0}, {0, 1}, {3, 2}, {2, 3}, {3, 3}}},
    {"glider", 5, {{1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}}},
    {"lwss", 9, {{1, 0}, {4, 0}, {0, 1}, {0, 2}, {4, 2}, {0, 3}, {1, 3}, {2, 3}, {3, 3}}},
    {"rpent", 5, {{1, 0}, {2, 0}, {0, 1}, {1, 1}, {1, 2}}},
    {"acorn", 7, {{1, 0}, {3, 1}, {0, 2}, {1, 2}, {4, 2}, {5, 2}, {6, 2}}},
    {"diehard", 7, {{6, 0}, {0, 1}, {1, 1}, {1, 2}, {5, 2}, {6, 2}, {7, 2}}},
    {"heart", 11, {{1, 0}, {3, 0}, {0, 1}, {1, 1}, {2, 1}, {3, 1}, {4, 1}, {1, 2}, {2, 2}, {3, 2},
                   {2, 3}}},
};
constexpr int kLifeShapeCount = static_cast<int>(sizeof(kLifeShapes) / sizeof(kLifeShapes[0]));

struct LifeRule {
    char owner_tag[kIdBufSize];
    int seeds[kMaxLifeSeeds];
    int seed_count;
    int every;
    int start;
    int max;
    bool wrap;
};
LifeRule g_life_rules[kMaxLifeRules] = {};
int g_life_rule_count = 0;

struct LifeBoard {
    void* owner;
    std::uint64_t owner_generation;
    const void* owner_data;
    void* battle;
    int rule;
    int width;
    int height;
    int turns;
    int next_seed;
    unsigned char cells[kLifeMaxSide * kLifeMaxSide];
};
LifeBoard g_life_boards[kMaxLifeBoards] = {};

struct LifeTurnStep {
    void* owner;
    std::uint64_t generation;
};
LifeTurnStep g_life_turn_steps[kMaxLifeTurnSteps] = {};
int g_life_turn_step_next = 0;
volatile LONG g_life_logs = 0;
volatile LONG g_logged_life_no_ability = 0;

void LifeLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_life_logs) <= 80) {
        Log(kOwner, text);
    }
}

int LifeShapeIndex(const char* name) {
    for (int i = 0; i < kLifeShapeCount; ++i) {
        if (TextEquals(kLifeShapes[i].name, name)) {
            return i;
        }
    }
    return -1;
}

void SetupLifePatterns(std::uintptr_t game_base) {
    (void)game_base;
    g_life_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_life_rule_count < kMaxLifeRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "life_pattern") || !rule.passive[0]) {
            continue;
        }
        LifeRule& r = g_life_rules[g_life_rule_count];
        r = {};
        CopyRuleText(r.owner_tag, sizeof(r.owner_tag), rule.passive);
        char text[256] = {};
        if (!GetRuleArg(rule.args, "seeds", text, sizeof(text)) || !text[0]) {
            CopyRuleText(text, sizeof(text), "heart,rpent,glider,acorn,lwss,toad,diehard,beacon");
        }
        char name[32] = {};
        int length = 0;
        for (const char* c = text;; ++c) {
            if (*c == ',' || *c == 0) {
                name[length] = 0;
                const int shape = length > 0 ? LifeShapeIndex(name) : -1;
                if (shape >= 0 && r.seed_count < kMaxLifeSeeds) {
                    r.seeds[r.seed_count++] = shape;
                }
                length = 0;
                if (*c == 0) {
                    break;
                }
            } else if (length < static_cast<int>(sizeof(name)) - 1) {
                name[length++] = *c;
            }
        }
        if (r.seed_count == 0) {
            r.seeds[0] = LifeShapeIndex("rpent");
            r.seed_count = 1;
        }
        r.every = RuleArgInt(rule.args, "every", 2);
        r.start = RuleArgInt(rule.args, "start", 2);
        if (r.start < 0) r.start = 0;
        if (r.start > 8) r.start = 8;
        r.max = RuleArgInt(rule.args, "max", 30);
        if (GetRuleArg(rule.args, "wrap", text, sizeof(text))) {
            r.wrap = TextEquals(text, "1") || TextEquals(text, "true");
        }
        ++g_life_rule_count;
    }
    if (g_life_rule_count > 0) {
        char text[96];
        wsprintfA(text, "life_pattern ready: %d rule(s)", g_life_rule_count);
        Log(kOwner, text);
    }
}

int LifeRuleFor(void* character) {
    for (int i = 0; i < g_life_rule_count; ++i) {
        if (BulletUnitHasTag(character, g_life_rules[i].owner_tag)) {
            return i;
        }
    }
    return -1;
}

LifeBoard* FindLifeBoard(void* owner) {
    std::uint64_t generation = 0;
    if (!owner || !ReadCharacterGeneration(owner, &generation)) {
        return nullptr;
    }
    void* battle = ReadBattleKey(owner);
    const void* data = BulletUnitData(owner);
    for (LifeBoard& b : g_life_boards) {
        if (b.owner == owner && b.owner_generation == generation && b.battle == battle &&
            b.owner_data == data) {
            return &b;
        }
    }
    return nullptr;
}

LifeBoard* NewLifeBoard(void* owner, int rule) {
    int width = 0;
    int height = 0;
    std::uint64_t generation = 0;
    if (!ReadTacticsGridSize(owner, &width, &height) || width <= 0 || height <= 0 ||
        !ReadCharacterGeneration(owner, &generation)) {
        return nullptr;
    }
    if (width > kLifeMaxSide) width = kLifeMaxSide;
    if (height > kLifeMaxSide) height = kLifeMaxSide;
    LifeBoard* slot = nullptr;
    for (LifeBoard& b : g_life_boards) {
        if (!b.owner || !BulletUnitLive(b.owner, b.owner_generation) ||
            ReadBattleKey(b.owner) != b.battle || BulletUnitData(b.owner) != b.owner_data) {
            slot = &b;
            break;
        }
    }
    if (!slot) {
        slot = &g_life_boards[0];
    }
    MemoryZeroBytes(slot, sizeof(LifeBoard));
    slot->owner = owner;
    slot->owner_generation = generation;
    slot->owner_data = BulletUnitData(owner);
    slot->battle = ReadBattleKey(owner);
    slot->rule = rule;
    slot->width = width;
    slot->height = height;
    return slot;
}

void LifeBlockedMask(const LifeBoard& b, unsigned char* blocked) {
    MemoryZeroBytes(blocked, kLifeMaxSide * kLifeMaxSide);
    int min_x = 0, min_y = 0, max_x = -1, max_y = -1, w = 0, h = 0;
    if (ReadUnitFootprint(b.owner, &min_x, &min_y, &max_x, &max_y, &w, &h)) {
        for (int y = min_y; y <= max_y; ++y) {
            for (int x = min_x; x <= max_x; ++x) {
                if (x >= 0 && y >= 0 && x < b.width && y < b.height) {
                    blocked[y * kLifeMaxSide + x] = 1;
                }
            }
        }
    }
    for (int y = 0; y < b.height; ++y) {
        for (int x = 0; x < b.width; ++x) {
            const void* const* objects = nullptr;
            std::uint32_t count = 0;
            if (!ReadBoardCellObjects(b.owner, BoardPosition{x, y}, &objects, &count)) {
                continue;
            }
            for (std::uint32_t i = 0; i < count; ++i) {
                if (TacticsObjectLayer(objects[i]) == kTacticsLayerAll) {
                    blocked[y * kLifeMaxSide + x] = 1;
                    break;
                }
            }
        }
    }
}

int LifePopulation(const LifeBoard& b) {
    int count = 0;
    for (int y = 0; y < b.height; ++y) {
        for (int x = 0; x < b.width; ++x) {
            count += b.cells[y * kLifeMaxSide + x] ? 1 : 0;
        }
    }
    return count;
}

void LifeStep(LifeBoard& b, const unsigned char* blocked, bool wrap) {
    static unsigned char next[kLifeMaxSide * kLifeMaxSide];
    for (int y = 0; y < b.height; ++y) {
        for (int x = 0; x < b.width; ++x) {
            int neighbours = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (!dx && !dy) {
                        continue;
                    }
                    int nx = x + dx;
                    int ny = y + dy;
                    if (wrap) {
                        nx = (nx + b.width) % b.width;
                        ny = (ny + b.height) % b.height;
                    } else if (nx < 0 || ny < 0 || nx >= b.width || ny >= b.height) {
                        continue;
                    }
                    neighbours += b.cells[ny * kLifeMaxSide + nx] ? 1 : 0;
                }
            }
            const int i = y * kLifeMaxSide + x;
            const bool alive = b.cells[i] != 0;
            next[i] = !blocked[i] && (neighbours == 3 || (alive && neighbours == 2)) ? 1 : 0;
        }
    }
    for (int y = 0; y < b.height; ++y) {
        for (int x = 0; x < b.width; ++x) {
            b.cells[y * kLifeMaxSide + x] = next[y * kLifeMaxSide + x];
        }
    }
}

int LifeSideToward(void* owner) {
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0, w = 0, h = 0;
    if (!ReadUnitFootprint(owner, &min_x, &min_y, &max_x, &max_y, &w, &h)) {
        return NextBulletRandom(4);
    }
    const int cx2 = min_x + max_x;
    const int cy2 = min_y + max_y;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(owner, units, kMaxUnits);
    int best = -1;
    int best_dx = 0;
    int best_dy = 0;
    for (int i = 0; i < n; ++i) {
        BoardPosition at;
        if (!CatsSideVictim(owner, units[i]) ||
            !ReadTacticsPosition(FindCharacterTacticsObject(units[i]), &at)) {
            continue;
        }
        const int dx = 2 * at.x - cx2;
        const int dy = 2 * at.y - cy2;
        const int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (best < 0 || d < best) {
            best = d;
            best_dx = dx;
            best_dy = dy;
        }
    }
    if (best < 0) {
        return NextBulletRandom(4);
    }
    const int ax = best_dx < 0 ? -best_dx : best_dx;
    const int ay = best_dy < 0 ? -best_dy : best_dy;
    return ax > ay ? (best_dx > 0 ? 1 : 3) : (best_dy > 0 ? 2 : 0);
}

void LifeStamp(LifeBoard& b, const unsigned char* blocked, int shape, int side, bool wrap) {
    if (shape < 0 || shape >= kLifeShapeCount) {
        return;
    }
    const LifeShape& s = kLifeShapes[shape];
    const int k = NextBulletRandom(8);
    int xs[kMaxLifeShapeCells] = {};
    int ys[kMaxLifeShapeCells] = {};
    int min_x = 1000, min_y = 1000, max_x = -1000, max_y = -1000;
    for (int i = 0; i < s.count; ++i) {
        int x = s.cells[i][0];
        int y = s.cells[i][1];
        if (k & 4) {
            x = -x;
        }
        for (int r = 0; r < (k & 3); ++r) {
            const int t = x;
            x = -y;
            y = t;
        }
        xs[i] = x;
        ys[i] = y;
        if (x < min_x) min_x = x;
        if (y < min_y) min_y = y;
        if (x > max_x) max_x = x;
        if (y > max_y) max_y = y;
    }
    const int w = max_x - min_x + 1;
    const int h = max_y - min_y + 1;
    int fx0 = 0, fy0 = 0, fx1 = 0, fy1 = 0, bw = 0, bh = 0;
    if (!ReadUnitFootprint(b.owner, &fx0, &fy0, &fx1, &fy1, &bw, &bh)) {
        return;
    }
    const int cx = (fx0 + fx1 + 1) / 2;
    const int cy = (fy0 + fy1 + 1) / 2;
    int ax = 0;
    int ay = 0;
    switch (side & 3) {
        case 0: ax = cx - w / 2; ay = fy0 - h; break;
        case 1: ax = fx1 + 1; ay = cy - h / 2; break;
        case 2: ax = cx - w / 2; ay = fy1 + 1; break;
        default: ax = fx0 - w; ay = cy - h / 2; break;
    }
    for (int i = 0; i < s.count; ++i) {
        int x = ax + xs[i] - min_x;
        int y = ay + ys[i] - min_y;
        if (wrap) {
            x = ((x % b.width) + b.width) % b.width;
            y = ((y % b.height) + b.height) % b.height;
        } else if (x < 0 || y < 0 || x >= b.width || y >= b.height) {
            continue;
        }
        if (!blocked[y * kLifeMaxSide + x]) {
            b.cells[y * kLifeMaxSide + x] = 1;
        }
    }
}

int LifeHit(LifeBoard& b) {
    const char* ability = BulletPathAbilityOf(b.owner, true);
    if (!ability) {
        LogOnce(&g_logged_life_no_ability, kOwner,
                "life_pattern: no life_pattern attack on the owner; its cells hurt nobody");
        return 0;
    }
    constexpr int kMaxLifeVictims = 32;
    void* victims[kMaxLifeVictims] = {};
    int victim_count = 0;
    for (int y = 0; y < b.height; ++y) {
        for (int x = 0; x < b.width; ++x) {
            if (!b.cells[y * kLifeMaxSide + x]) {
                continue;
            }
            const void* const* objects = nullptr;
            std::uint32_t count = 0;
            if (!ReadBoardCellObjects(b.owner, BoardPosition{x, y}, &objects, &count)) {
                continue;
            }
            for (std::uint32_t i = 0; i < count && victim_count < kMaxLifeVictims; ++i) {
                void* unit = nullptr;
                if (TacticsObjectLayer(objects[i]) != kTacticsLayerCharacters ||
                    !ReadTacticsObjectCharacter(objects[i], &unit) || !CatsSideVictim(b.owner, unit)) {
                    continue;
                }
                bool known = false;
                for (int k = 0; k < victim_count && !known; ++k) {
                    known = victims[k] == unit;
                }
                if (!known) {
                    victims[victim_count++] = unit;
                }
            }
        }
    }
    for (int i = 0; i < victim_count; ++i) {
        DealOwnerAbilityHit(b.owner, ability, victims[i], 0, 0, "life_pattern: a live cell");
    }
    return victim_count;
}

constexpr int kLifeStartSides[4] = {0, 2, 1, 3};

void RunLifeTurn(std::uintptr_t payload) {
    LifeTurnStep& step = g_life_turn_steps[payload % kMaxLifeTurnSteps];
    void* owner = step.owner;
    const std::uint64_t generation = step.generation;
    step = {};
    if (!owner || !BulletUnitLive(owner, generation)) {
        return;
    }
    const int rule = LifeRuleFor(owner);
    if (rule < 0) {
        return;
    }
    const LifeRule& r = g_life_rules[rule];
    LifeBoard* b = FindLifeBoard(owner);
    if (!b) {
        b = NewLifeBoard(owner, rule);
    }
    if (!b) {
        return;
    }
    static unsigned char blocked[kLifeMaxSide * kLifeMaxSide];
    LifeBlockedMask(*b, blocked);
    int hits = 0;
    if (b->turns > 0) {
        hits = LifeHit(*b);
        if (!BulletUnitLive(owner, generation) || FindLifeBoard(owner) != b) {
            return;
        }
        LifeStep(*b, blocked, r.wrap);
    }
    if (b->turns == 0) {
        const int toward = LifeSideToward(owner);
        for (int i = 0; i < r.start; ++i) {
            LifeStamp(*b, blocked, r.seeds[b->next_seed % r.seed_count],
                      (toward + kLifeStartSides[i % 4]) % 4, r.wrap);
            ++b->next_seed;
        }
    } else if (r.every > 0 && b->turns % r.every == 0 && LifePopulation(*b) < r.max) {
        LifeStamp(*b, blocked, r.seeds[b->next_seed % r.seed_count], LifeSideToward(owner), r.wrap);
        ++b->next_seed;
    }
    ++b->turns;
    char text[160];
    wsprintfA(text, "life_pattern: owner turn %d: %d hit, %d cells live now", b->turns, hits,
              LifePopulation(*b));
    LifeLog(text);
}

void LifeTurnBegin(void* character) {
    if (g_life_rule_count == 0 || !character || LifeRuleFor(character) < 0) {
        return;
    }
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(character, &generation)) {
        return;
    }
    const int slot = g_life_turn_step_next;
    g_life_turn_step_next = (slot + 1) % kMaxLifeTurnSteps;
    g_life_turn_steps[slot] = {character, generation};
    if (!QueueGameCallback(character, &RunLifeTurn, static_cast<std::uintptr_t>(slot))) {
        RunLifeTurn(static_cast<std::uintptr_t>(slot));
    }
}

int LifeTiles(void* owner, std::uint64_t* out, int capacity) {
    LifeBoard* b = FindLifeBoard(owner);
    if (!b || !out) {
        return 0;
    }
    int count = 0;
    for (int y = 0; y < b->height; ++y) {
        for (int x = 0; x < b->width && count < capacity; ++x) {
            if (b->cells[y * kLifeMaxSide + x]) {
                out[count++] = PackBoardPosition(BoardPosition{x, y});
            }
        }
    }
    return count;
}
