constexpr int kCableMaxSide = 64;
constexpr int kCableMaxUnits = 4;
constexpr int kConductMaxSteps = 30;

struct CableRule {
    char cls[64];
    char status[48];
};
CableRule g_cable_rule = {};

struct CableNetwork {
    int battle;
    bool built;
    int width, height;
    unsigned char floor[kCableMaxSide * kCableMaxSide];
    unsigned char broken[kCableMaxSide * kCableMaxSide];
};
CableNetwork g_cables = {};

struct CableTile {
    void* tile;
    void* tactics;
    void* vtable;
    void* entity;
};
CableTile g_cable_tiles[kCableMaxSide * kCableMaxSide] = {};
void* g_cable_world = nullptr;
constexpr float kCableDarken = 0.35f;
void* g_cable_tile_reference = nullptr;
bool g_cable_retile_queued = false;
unsigned char g_cable_retile[kCableMaxSide * kCableMaxSide] = {};

struct CableUnit {
    void* unit;
    std::uint64_t generation;
    int x, y;
    bool under;
    bool moved;
    int dir_x, dir_y;
};
CableUnit g_cable_units[kCableMaxUnits] = {};
int g_cable_unit_count = 0;

struct ConductDrag {
    bool armed;
    bool dragging;
    int unit;
    int range;
    int count;
    signed char path[kConductMaxSteps + 1][2];
};
ConductDrag g_conduct = {};
WNDPROC g_conduct_prev = nullptr;
void* g_cable_view_unit = nullptr;
volatile LONG g_cable_logs = 0;

void CableLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_cable_logs) <= 80) {
        Log(kOwner, text);
    }
}

void BuildCableRules() {
    g_cable_rule = {};
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "cables") || !rule.passive[0]) {
            continue;
        }
        CopyRuleText(g_cable_rule.cls, sizeof(g_cable_rule.cls), rule.passive);
        if (!GetRuleArg(rule.args, "status", g_cable_rule.status, sizeof(g_cable_rule.status))) {
            Log(kOwner, "rules: cables needs status=; line ignored");
            g_cable_rule = {};
        }
        return;
    }
}

bool CableUnitOfClass(void* unit) {
    const char* cat = unit ? static_cast<const char*>(ShieldUnitCatData(unit)) : nullptr;
    return cat && g_cable_rule.cls[0] && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20) &&
           StdStringEquals(cat + kCatDataClassStringOffset, g_cable_rule.cls);
}

bool CableNetworkOn() {
    return g_cable_rule.cls[0] && g_cables.battle == g_temp_injury_battle && g_cables.built && g_cable_unit_count > 0;
}

bool CableFloor(int x, int y) {
    return x >= 0 && y >= 0 && x < g_cables.width && y < g_cables.height && g_cables.floor[y * kCableMaxSide + x];
}

bool CableLink(int ax, int ay, int bx, int by, int* cell, int* bit) {
    int dx = bx - ax, dy = by - ay;
    if (dx < -1 || dx > 1 || dy < -1 || dy > 1 || (dx == 0 && dy == 0)) {
        return false;
    }
    if (dy < 0 || (dy == 0 && dx < 0)) {
        ax = bx;
        ay = by;
        dx = -dx;
        dy = -dy;
    }
    *cell = ay * kCableMaxSide + ax;
    *bit = dy == 0 ? 0 : dx == 0 ? 1 : dx == 1 ? 2 : 3;
    return true;
}

bool CableLinkWhole(int ax, int ay, int bx, int by) {
    int cell = 0, bit = 0;
    return CableFloor(ax, ay) && CableFloor(bx, by) && CableLink(ax, ay, bx, by, &cell, &bit) &&
           !(g_cables.broken[cell] & (1 << bit));
}

CableUnit* CableUnitOf(void* unit) {
    for (int i = 0; i < g_cable_unit_count; ++i) {
        if (g_cable_units[i].unit == unit && CharacterGenerationIs(unit, g_cable_units[i].generation)) {
            return &g_cable_units[i];
        }
    }
    return nullptr;
}

bool CableTurnActive() {
    return CableNetworkOn() && g_panel_turn_unit && CableUnitOf(g_panel_turn_unit) && CombatScreenUp();
}

bool CableTileEntity(void* entity) {
    if (!entity) {
        return false;
    }
    for (int y = 0; y < g_cables.height; ++y) {
        const CableTile* row = &g_cable_tiles[y * kCableMaxSide];
        for (int x = 0; x < g_cables.width; ++x) {
            if (row[x].entity == entity) {
                return true;
            }
        }
    }
    return false;
}

bool CableDarkenBefore(void* renderer, float** rgb, float* saved) {
    *rgb = nullptr;
    if (!renderer || !g_cable_world || !CableTurnActive()) {
        return false;
    }
    void* entity = nullptr;
    void* world = nullptr;
    char* clip = nullptr;
    if (!ReadAt(renderer, 0x18, &entity) || !entity || !ReadAt(entity, 0x08, &world) || world != g_cable_world ||
        CableTileEntity(entity) || !ReadAt(renderer, 0x80, &clip) || !clip ||
        !IsWritableAddress(clip + 0x78, 3 * sizeof(float))) {
        return false;
    }
    float* m = reinterpret_cast<float*>(clip + 0x78);
    for (int i = 0; i < 3; ++i) {
        saved[i] = m[i];
        m[i] *= kCableDarken;
    }
    *rgb = m;
    return true;
}

bool CableSkipsDraw(void* renderer) {
    if (g_cable_unit_count == 0 || !renderer || !CableNetworkOn()) {
        return false;
    }
    void* entity = nullptr;
    if (!ReadAt(renderer, 0x18, &entity) || !entity) {
        return false;
    }
    if (!CableTurnActive() && CableTileEntity(entity)) {
        return true;
    }
    for (int i = 0; i < g_cable_unit_count; ++i) {
        const CableUnit& c = g_cable_units[i];
        void* unit_entity = nullptr;
        if (c.under && c.unit && CharacterGenerationIs(c.unit, c.generation) && ReadAt(c.unit, 0x18, &unit_entity) &&
            unit_entity == entity) {
            return true;
        }
    }
    return false;
}

void CableArtName(int x, int y, char* out) {
    static const int fwd[4][2] = {{1, 0}, {0, 1}, {1, 1}, {-1, 1}};
    lstrcpyA(out, "REATCbl0000");
    for (int b = 0; b < 4; ++b) {
        const int nx = x + fwd[b][0], ny = y + fwd[b][1];
        if (!CableFloor(nx, ny)) continue;
        out[7 + b] = (g_cables.broken[y * kCableMaxSide + x] & (1 << b)) ? '2' : '1';
    }
}

bool CableTileStillOurs(const CableTile& t) {
    char removed = 1;
    return t.tile && t.vtable && IsReadableAddress(t.tile, sizeof(void*)) &&
           *reinterpret_cast<void* const*>(t.tile) == t.vtable && ReadAt(t.tactics, kHoleTacticsRemoved, &removed) &&
           !removed;
}

void RemoveCableTile(CableTile& t) {
    if (CableTileStillOurs(t)) {
        void** vtable = *reinterpret_cast<void***>(t.tile);
        if (vtable && IsExecutableAddress(vtable[0x168 / 8], 8)) {
            reinterpret_cast<HoleTileRemovedFn>(vtable[0x168 / 8])(t.tile);
        }
        reinterpret_cast<HoleTacticsRemoveFn>(g_game_base + kHoleTacticsRemoveRva)(t.tactics, true);
    }
    t = {};
}

void SetCableTile(int x, int y) {
    CableTile& slot = g_cable_tiles[y * kCableMaxSide + x];
    void* old = slot.tile;
    RemoveCableTile(slot);
    void* reference = g_cable_tile_reference;
    void* grid = reference ? HoleGrid(reference) : nullptr;
    if (!grid || !g_game_base || !g_original_tile_init || !CableFloor(x, y)) {
        return;
    }
    auto tile_at = reinterpret_cast<HoleGridTileAtFn>(g_game_base + kHoleGridTileAtRva);
    const std::uint64_t packed = PackBoardPosition(BoardPosition{x, y});
    void* ground = tile_at(grid, packed, 0);
    void* trap = tile_at(grid, packed, 1);
    void* scene = nullptr;
    char unloading = 1;
    if (!ground || (trap && trap != old) || !ReadAt(ground, kHoleTileScene, &scene) || !scene ||
        !ReadAt(scene, kHoleSceneUnloading, &unloading) || unloading) {
        return;
    }
    auto new_entity = reinterpret_cast<HoleNewEntityFn>(g_game_base + kHoleSceneNewEntityRva);
    auto build_blank = reinterpret_cast<TileBuilderFn>(g_game_base + kBlankTileBuilderRva);
    void* entity = new_entity(scene);
    if (!entity) {
        return;
    }
    char art[16];
    CableArtName(x, y, art);
    g_hole_building_art = art;
    void* tile = build_blank(scene, entity);
    g_hole_building_art = nullptr;
    void* tactics = nullptr;
    if (!tile || !ReadAt(tile, kHoleTileTactics, &tactics) || !tactics ||
        !IsWritableAddress(static_cast<char*>(tactics) + kHoleTacticsLayer, 1)) {
        return;
    }
    if (void** vtable = HoleVtableFor(*reinterpret_cast<void***>(tile))) {
        *reinterpret_cast<void***>(tile) = vtable;
    }
    SetTileString(tile, kHoleTileNameKey, "TILE_REATCABLE_NAME");
    SetTileString(tile, kHoleTileDescKey, "TILE_REATCABLE_DESC");
    static_cast<char*>(tactics)[kHoleTacticsLayer] = 1;
    TacticsObjectMoveFn move = g_original_tactics_move
                                   ? g_original_tactics_move
                                   : reinterpret_cast<TacticsObjectMoveFn>(g_game_base + kTacticsObjectMoveRva);
    move(tactics, packed, false, false);
    slot = {tile, tactics, *reinterpret_cast<void**>(tile), entity};
    if (!g_cable_world) {
        ReadAt(entity, 0x08, &g_cable_world);
    }
}

void RunCableRetile(std::uintptr_t) {
    g_cable_retile_queued = false;
    if (!CableNetworkOn()) {
        MemoryZeroBytes(g_cable_retile, sizeof(g_cable_retile));
        return;
    }
    for (int y = 0; y < g_cables.height; ++y) {
        for (int x = 0; x < g_cables.width; ++x) {
            if (g_cable_retile[y * kCableMaxSide + x]) {
                g_cable_retile[y * kCableMaxSide + x] = 0;
                SetCableTile(x, y);
            }
        }
    }
}

bool CableCellHasGround(void* reference, int x, int y) {
    void* grid = HoleGrid(reference);
    if (!grid || !g_game_base) {
        return false;
    }
    auto tile_at = reinterpret_cast<HoleGridTileAtFn>(g_game_base + kHoleGridTileAtRva);
    return tile_at(grid, PackBoardPosition(BoardPosition{x, y}), 0) != nullptr;
}

void CablesTurnBegin(void* character) {
    if (!g_cable_rule.cls[0] || !character) {
        return;
    }
    g_conduct = {};
    if (g_cables.battle != g_temp_injury_battle) {
        MemoryZeroBytes(&g_cables, sizeof(g_cables));
        MemoryZeroBytes(g_cable_units, sizeof(g_cable_units));
        MemoryZeroBytes(g_cable_tiles, sizeof(g_cable_tiles));
        MemoryZeroBytes(g_cable_retile, sizeof(g_cable_retile));
        g_cable_unit_count = 0;
        g_cable_view_unit = nullptr;
        g_cable_tile_reference = nullptr;
        g_cables.battle = g_temp_injury_battle;
    }
    if (g_cables.built) {
        CableUnit* own = CableUnitOf(character);
        if (own) {
            own->moved = false;
        }
        if (own && own->under && g_character_refresh_abilities) {
            g_character_refresh_abilities(character);
            InterlockedIncrement(&g_passive_cache_generation);
        }
        return;
    }
    g_cables.built = true;
    int width = 0, height = 0;
    if (!ForecastBoardSize(character, &width, &height)) {
        CableLog("cables: the board size can't be read");
        return;
    }
    g_cables.width = width < kCableMaxSide ? width : kCableMaxSide;
    g_cables.height = height < kCableMaxSide ? height : kCableMaxSide;
    for (int y = 0; y < g_cables.height; ++y) {
        for (int x = 0; x < g_cables.width; ++x) {
            g_cables.floor[y * kCableMaxSide + x] = CableCellHasGround(character, x, y) ? 1 : 0;
        }
    }
    constexpr int kMaxUnits = 192;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(character, units, kMaxUnits);
    for (int i = 0; i < n && g_cable_unit_count < kCableMaxUnits; ++i) {
        BoardPosition at = {};
        void* o = units[i] ? FindCharacterTacticsObject(units[i]) : nullptr;
        if (!o || UnitIsDead(units[i]) || !ReadTacticsPosition(o, &at) || !CableFloor(at.x, at.y)) {
            continue;
        }
        if (!CableUnitOfClass(units[i])) {
            if (!g_cable_view_unit) {
                g_cable_view_unit = units[i];
            }
            continue;
        }
        CableUnit& c = g_cable_units[g_cable_unit_count];
        c = {};
        if (!ReadCharacterGeneration(units[i], &c.generation)) {
            continue;
        }
        c.unit = units[i];
        c.x = at.x;
        c.y = at.y;
        ++g_cable_unit_count;
    }
    if (g_cable_unit_count > 0) {
        g_cable_tile_reference = character;
        int laid = 0;
        for (int y = 0; y < g_cables.height; ++y) {
            for (int x = 0; x < g_cables.width; ++x) {
                SetCableTile(x, y);
                laid += g_cable_tiles[y * kCableMaxSide + x].tile ? 1 : 0;
            }
        }
        char text[64];
        wsprintfA(text, "cables: %d cable tiles laid", laid);
        CableLog(text);
    }
    for (int i = 0; i < g_cable_unit_count; ++i) {
        CableUnit& c = g_cable_units[i];
        DispatchStatusThroughChain(c.unit, g_cable_rule.status, 1, c.unit);
        if (StomachMove(c.unit, StomachOffMapTile(), false)) {
            c.under = true;
        }
        if (g_character_refresh_abilities) {
            g_character_refresh_abilities(c.unit);
        }
    }
    InterlockedIncrement(&g_passive_cache_generation);
    char text[96];
    wsprintfA(text, "cables: %dx%d board, %d unit(s) went under", g_cables.width, g_cables.height, g_cable_unit_count);
    CableLog(text);
}

void ConductArm(CableUnit* c, void* ability) {
    int range = 0;
    ReadAt(ability, 0xDC, &range);
    g_conduct = {};
    g_conduct.armed = true;
    g_conduct.unit = static_cast<int>(c - g_cable_units);
    g_conduct.range = range < 1 ? 4 : range > kConductMaxSteps ? kConductMaxSteps : range;
    g_conduct.count = 1;
    g_conduct.path[0][0] = static_cast<signed char>(c->x);
    g_conduct.path[0][1] = static_cast<signed char>(c->y);
    char text[160];
    wsprintfA(text, "cables: Conduct, drag up to %d steps from (%d, %d)", g_conduct.range, c->x, c->y);
    CableLog(text);
}

void __fastcall Hook_CharacterEndMove(void* character, bool flag);
void* CableViewUnit();

bool CableDive(CableUnit& c) {
    BoardPosition at = {};
    void* o = FindCharacterTacticsObject(c.unit);
    if (!o || !ReadTacticsPosition(o, &at) || !CableFloor(at.x, at.y)) {
        return false;
    }
    c.x = at.x;
    c.y = at.y;
    DispatchStatusThroughChain(c.unit, g_cable_rule.status, 1, c.unit);
    if (!StomachMove(c.unit, StomachOffMapTile(), false)) {
        return false;
    }
    c.under = true;
    if (g_character_refresh_abilities) {
        g_character_refresh_abilities(c.unit);
    }
    InterlockedIncrement(&g_passive_cache_generation);
    CableLog("cables: dived back into the cables");
    return true;
}

void CablePush(void* unit, void* reference, int dx, int dy, int tiles) {
    void* object = FindCharacterTacticsObject(unit);
    BoardPosition at = {};
    if (!object || !g_original_tactics_move || !ReadTacticsPosition(object, &at) || (dx == 0 && dy == 0)) {
        return;
    }
    BoardPosition to = at;
    for (int k = 0; k < tiles; ++k) {
        const BoardPosition next{to.x + dx, to.y + dy};
        if (!CableFloor(next.x, next.y) || FindBlockerAtPosition(reference, next)) {
            break;
        }
        to = next;
    }
    if (to.x == at.x && to.y == at.y) {
        return;
    }
    g_original_tactics_move(object, PackBoardPosition(to), true, true);
    if (!UnitIsDead(unit)) {
        Hook_CharacterEndMove(unit, true);
    }
}

struct CableBurst {
    int unit;
    int damage;
};
CableBurst g_cable_burst = {-1, 0};

void RunCableBurst(std::uintptr_t) {
    const CableBurst b = g_cable_burst;
    g_cable_burst = {-1, 0};
    if (b.unit < 0 || b.unit >= g_cable_unit_count) {
        return;
    }
    CableUnit& c = g_cable_units[b.unit];
    void* reference = CableViewUnit();
    if (!c.unit || !CharacterGenerationIs(c.unit, c.generation) || UnitIsDead(c.unit) || !c.under || !reference) {
        return;
    }
    const BoardPosition at{c.x, c.y};
    void* above = FindCharacterAtPosition(reference, at);
    if (above && above != c.unit && !UnitIsDead(above)) {
        if (b.damage > 0) {
            DealReflectedDamage(above, c.unit, b.damage);
        }
        if (!UnitIsDead(above)) {
            static const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}, {1, -1}, {-1, 1}};
            int dx = c.dir_x, dy = c.dir_y;
            if (dx == 0 && dy == 0) {
                const int* d = dirs[NextEvolveRandom() % 8];
                dx = d[0];
                dy = d[1];
            }
            CablePush(above, reference, dx, dy, 2);
        }
    }
    BoardPosition up = at;
    if (FindBlockerAtPosition(reference, at)) {
        bool found = false;
        for (int r = 1; r <= 1 && !found; ++r) {
            for (int dy = -r; dy <= r && !found; ++dy) {
                for (int dx = -r; dx <= r && !found; ++dx) {
                    const BoardPosition p{at.x + dx, at.y + dy};
                    if ((dx || dy) && CableFloor(p.x, p.y) && !FindBlockerAtPosition(reference, p)) {
                        up = p;
                        found = true;
                    }
                }
            }
        }
        if (!found) {
            CableLog("cables: burst, but no free tile to come up on: stays under");
            return;
        }
    }
    if (!StomachMove(c.unit, PackBoardPosition(up), true)) {
        return;
    }
    c.under = false;
    c.x = up.x;
    c.y = up.y;
    RemoveStatusThroughChain(c.unit, nullptr, g_cable_rule.status, c.unit);
    if (g_character_refresh_abilities) {
        g_character_refresh_abilities(c.unit);
    }
    InterlockedIncrement(&g_passive_cache_generation);
    char text[96];
    wsprintfA(text, "cables: burst out at (%d, %d)%s", up.x, up.y, above ? ", hit what stood there" : "");
    CableLog(text);
}

void CablesAfterTrigger(void* ability, void* caster) {
    if (!ability || !caster || !IsReadableAddress(ability, 0x30)) {
        return;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    CableUnit* c = CableUnitOf(caster);
    if (k->burst) {
        if (!c || !c->under) {
            return;
        }
        int damage = 0;
        ReadAt(ability, 0x210 + static_cast<int>(kDamageInstanceAmountOffset), &damage);
        g_cable_burst = {static_cast<int>(c - g_cable_units), damage};
        if (!QueueGameCallback(caster, &RunCableBurst, 0)) {
            RunCableBurst(0);
        }
        return;
    }
    if (!k->conduct) {
        return;
    }
    if (!c) {
        CableLog("cables: Conduct went off but its caster isn't a cable unit");
        return;
    }
    if (c->moved) {
        CableLog("cables: Conduct again, but it already moved this turn");
        return;
    }
    if (!c->under && !CableDive(*c)) {
        CableLog("cables: Conduct on the surface, but it could not dive");
        return;
    }
    ConductArm(c, ability);
}

void* CableViewUnit() {
    if (g_cable_view_unit && !UnitIsDead(g_cable_view_unit) && FindCharacterTacticsObject(g_cable_view_unit)) {
        BoardPosition at = {};
        if (ReadTacticsPosition(FindCharacterTacticsObject(g_cable_view_unit), &at) && at.x >= 0 && at.y >= 0) {
            return g_cable_view_unit;
        }
    }
    g_cable_view_unit = nullptr;
    void* from = g_panel_turn_unit && !CableUnitOf(g_panel_turn_unit) ? g_panel_turn_unit : nullptr;
    if (!from) {
        for (int i = 0; i < g_cable_unit_count && !from; ++i) {
            from = g_cable_units[i].unit;
        }
    }
    if (!from) {
        return nullptr;
    }
    constexpr int kMaxUnits = 192;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(from, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        BoardPosition at = {};
        void* o = units[i] ? FindCharacterTacticsObject(units[i]) : nullptr;
        if (o && !UnitIsDead(units[i]) && ReadTacticsPosition(o, &at) && at.x >= 0 && at.y >= 0) {
            g_cable_view_unit = units[i];
            return units[i];
        }
    }
    return nullptr;
}

bool CableTileAt(HWND window, int mx, int my, BoardPosition* out) {
    RECT rc = {};
    ForecastCam cam = {};
    void* view = CableViewUnit();
    if (!window || !view || !GetClientRect(window, &rc) ||
        !ForecastReadCam(view, rc.right - rc.left, rc.bottom - rc.top, &cam)) {
        return false;
    }
    for (int y = 0; y < cam.gh && y < g_cables.height; ++y) {
        for (int x = 0; x < cam.gw && x < g_cables.width; ++x) {
            float xs[4], ys[4];
            if (ForecastTileCorners(cam, BoardPosition{x, y}, xs, ys) &&
                ForecastPointInQuad(static_cast<float>(mx), static_cast<float>(my), xs, ys)) {
                *out = BoardPosition{x, y};
                return true;
            }
        }
    }
    return false;
}

bool ConductPathUses(int ax, int ay, int bx, int by) {
    for (int i = 1; i < g_conduct.count; ++i) {
        const int px = g_conduct.path[i - 1][0], py = g_conduct.path[i - 1][1];
        const int qx = g_conduct.path[i][0], qy = g_conduct.path[i][1];
        if ((px == ax && py == ay && qx == bx && qy == by) || (px == bx && py == by && qx == ax && qy == ay)) {
            return true;
        }
    }
    return false;
}

void ConductFollow(const BoardPosition& t) {
    for (int i = 0; i < g_conduct.count - 1; ++i) {
        if (g_conduct.path[i][0] == t.x && g_conduct.path[i][1] == t.y) {
            g_conduct.count = i + 1;
            return;
        }
    }
    for (int guard = 0; guard < kConductMaxSteps && g_conduct.count - 1 < g_conduct.range; ++guard) {
        const int ex = g_conduct.path[g_conduct.count - 1][0], ey = g_conduct.path[g_conduct.count - 1][1];
        if (ex == t.x && ey == t.y) {
            return;
        }
        const int nx = ex + (t.x > ex) - (t.x < ex), ny = ey + (t.y > ey) - (t.y < ey);
        if (!CableLinkWhole(ex, ey, nx, ny) || ConductPathUses(ex, ey, nx, ny)) {
            return;
        }
        g_conduct.path[g_conduct.count][0] = static_cast<signed char>(nx);
        g_conduct.path[g_conduct.count][1] = static_cast<signed char>(ny);
        ++g_conduct.count;
    }
}

void ConductCommit() {
    CableUnit& c = g_cable_units[g_conduct.unit];
    if (g_conduct.count > 1 && c.unit && CharacterGenerationIs(c.unit, c.generation)) {
        c.moved = true;
        for (int i = 1; i < g_conduct.count; ++i) {
            int cell = 0, bit = 0;
            if (CableLink(g_conduct.path[i - 1][0], g_conduct.path[i - 1][1], g_conduct.path[i][0],
                          g_conduct.path[i][1], &cell, &bit)) {
                g_cables.broken[cell] = static_cast<unsigned char>(g_cables.broken[cell] | (1 << bit));
                g_cable_retile[cell] = 1;
            }
        }
        if (!g_cable_retile_queued) {
            g_cable_retile_queued = QueueGameCallback(c.unit, &RunCableRetile, 0);
            if (!g_cable_retile_queued) {
                RunCableRetile(0);
            }
        }
        c.x = g_conduct.path[g_conduct.count - 1][0];
        c.y = g_conduct.path[g_conduct.count - 1][1];
        c.dir_x = c.x - g_conduct.path[g_conduct.count - 2][0];
        c.dir_y = c.y - g_conduct.path[g_conduct.count - 2][1];
        char text[96];
        wsprintfA(text, "cables: conducted %d step(s) to (%d, %d)", g_conduct.count - 1, c.x, c.y);
        CableLog(text);
    }
    g_conduct = {};
}

LRESULT CALLBACK ConductWndProc(HWND window, UINT msg, WPARAM w, LPARAM l) {
    if (!g_conduct.armed) {
        return CallWindowProcW(g_conduct_prev, window, msg, w, l);
    }
    switch (msg) {
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
            g_conduct.dragging = true;
            g_conduct.count = 1;
            BoardPosition t = {};
            if (CableTileAt(window, static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)), &t)) {
                ConductFollow(t);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            BoardPosition t = {};
            if (g_conduct.dragging &&
                CableTileAt(window, static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)), &t)) {
                ConductFollow(t);
            }
            return 0;
        }
        case WM_LBUTTONUP:
            if (g_conduct.dragging) {
                ConductCommit();
            }
            return 0;
        case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK:
            CableLog("cables: Conduct dropped, it stays where it is");
            g_conduct = {};
            return 0;
        case WM_KEYDOWN:
            if (w == VK_ESCAPE) {
                g_conduct = {};
                return 0;
            }
            break;
        default:
            if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) return 0;
            break;
    }
    return CallWindowProcW(g_conduct_prev, window, msg, w, l);
}

void PollConduct(HDC dc) {
    if (!g_conduct.armed) {
        return;
    }
    if (!CableNetworkOn() || !CombatScreenUp()) {
        g_conduct = {};
        return;
    }
    HWND window = WindowFromDC(dc);
    if (!g_conduct_prev && window) {
        g_conduct_prev = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ConductWndProc)));
    }
    if (!g_conduct_prev) {
        g_conduct = {};
    }
}

bool CablesVisible() {
    return CableNetworkOn() && CombatScreenUp();
}

void DrawCables(int width, int height);

void CablesFrameEnd(HDC) {}

volatile LONG g_logged_cable_no_view = 0, g_logged_cable_no_cam = 0, g_logged_cable_drawn = 0;
void DrawCables(int width, int height) {
    ForecastCam cam = {};
    void* view = CableViewUnit();
    if (!view) {
        LogOnce(&g_logged_cable_no_view, kOwner, "cables: no unit on the board to read the camera through");
        return;
    }
    if (!ForecastReadCam(view, width, height, &cam)) {
        LogOnce(&g_logged_cable_no_cam, kOwner, "cables: the camera could not be read");
        return;
    }
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    LogOnce(&g_logged_cable_drawn, kOwner, "cables: the spot / path marks were drawn");
    const float frame = height / 360.0f;
    const float path_line = height / 60.0f;
    auto centre = [&](int x, int y, float* sx, float* sy) {
        return ForecastBoardToWindow(cam, x + 0.5f, y + 0.5f, sx, sy);
    };
    for (int i = 0; i < g_cable_unit_count; ++i) {
        const CableUnit& c = g_cable_units[i];
        if (c.under && c.unit && CharacterGenerationIs(c.unit, c.generation) && !UnitIsDead(c.unit)) {
            ClairMarkTile(cam, BoardPosition{c.x, c.y}, {1.0f, 0.85f, 0.2f, 0.25f}, {1.0f, 0.9f, 0.3f, 0.95f},
                          frame, false);
        }
    }
    if (g_conduct.armed && g_conduct.count > 1) {
        for (int i = 1; i < g_conduct.count; ++i) {
            float ax = 0, ay = 0, bx = 0, by = 0;
            if (centre(g_conduct.path[i - 1][0], g_conduct.path[i - 1][1], &ax, &ay) &&
                centre(g_conduct.path[i][0], g_conduct.path[i][1], &bx, &by)) {
                OverlayLine(ax, ay, bx, by, path_line, {1.0f, 0.95f, 0.4f, 0.95f});
            }
        }
        const BoardPosition end{g_conduct.path[g_conduct.count - 1][0], g_conduct.path[g_conduct.count - 1][1]};
        ClairMarkTile(cam, end, {1.0f, 0.95f, 0.4f, 0.3f}, {1.0f, 1.0f, 0.6f, 1.0f}, frame, true);
    }
    EndShaderLayer();
}
