constexpr std::uint32_t kTileInitRva = 0x89A010;
constexpr std::uint32_t kBlankTileBuilderRva = 0x2E8640;
constexpr std::uint32_t kHoleSceneNewEntityRva = 0x96B3E0;
constexpr std::uint32_t kHoleTacticsRemoveRva = 0x832B80;
constexpr std::uint32_t kHoleGridTileAtRva = 0x8AB870;
constexpr int kHoleVtableSlots = 55;
constexpr int kHoleTileTactics = 0x38;
constexpr int kHoleTileScene = 0x20;
constexpr int kHoleTileEnterCost = 0x78;
constexpr int kHoleTileExitCost = 0x7C;
constexpr int kHoleTileNameKey = 0xF0;
constexpr int kHoleTileDescKey = 0x110;
constexpr int kHoleTileMask = 0x130;
constexpr int kHoleTacticsRemoved = 0x60;
constexpr int kHoleTacticsLayer = 0x70;
constexpr int kHoleCharacterGrid = 0x80;
constexpr int kHoleSceneUnloading = 0x4B0;
constexpr int kHoleBlockedCost = 9999;
constexpr int kMaxHoles = 160;
constexpr int kMaxHolePending = 64;

using TileInitFn = void(__fastcall*)(void* tile, void* art);
using TileBuilderFn = void*(__fastcall*)(void* scene, void* entity);
using HoleNewEntityFn = void*(__fastcall*)(void* scene);
using HoleTacticsRemoveFn = void(__fastcall*)(void* tactics, bool flag);
using HoleGridTileAtFn = void*(__fastcall*)(void* grid, std::uint64_t position, char layer);
using HoleTileRemovedFn = void(__fastcall*)(void* tile);

TileInitFn g_original_tile_init = nullptr;
const char* g_hole_building_art = nullptr;
void** g_hole_vtable = nullptr;
void** g_hole_vtable_source = nullptr;

struct HoleRecord {
    void* battle;
    void* tile;
    void* tactics;
    void* vtable;
    int x, y;
    int round;
    bool honey;
    int rounds;
    bool ground;
    char under[24];
    bool dressed;
    bool temp_tile;
};

int g_active_temp_tile_rounds = 0;

constexpr std::uint32_t kChangeTileToRva = 0x89A700;
constexpr unsigned char kExpectedChangeTileToPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x50, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54,
};
using ChangeTileToFn = void*(__fastcall*)(void* old, void* name, char flag);
constexpr int kTileGrid = 0x40;
constexpr int kGridWidthCheck = 0xB8;
constexpr int kGridHeightCheck = 0xBC;
constexpr int kGridChangeHistory = 0xF0;
constexpr int kGridHistoryStride = 0xF8;
constexpr int kTacticsCellX = 0x48;
constexpr int kTacticsCellY = 0x4C;
int g_change_tile_state = 0;
HoleRecord g_holes[kMaxHoles] = {};

struct HolePending {
    void* caster;
    void* battle;
    int x, y;
    char art[16];
    bool honey;
    int rounds;
};

bool HoneyDressTile(void* tile);
bool HoneyStopsMover(void* mover);
const char* HoneyTileArt();
HolePending g_hole_pending[kMaxHolePending] = {};
int g_hole_pending_count = 0;
bool g_hole_pending_queued = false;
volatile LONG g_hole_logs = 0;

void HoleLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_hole_logs) <= 400) {
        Log(kOwner, text);
    }
}

void __fastcall Hook_TileInit(void* tile, void* art) {
    if (g_hole_building_art && art && IsWritableAddress(art, 0x20)) {
        auto* s = static_cast<unsigned char*>(art);
        const SIZE_T size = *reinterpret_cast<SIZE_T*>(s + 0x10);
        const SIZE_T cap = *reinterpret_cast<SIZE_T*>(s + 0x18);
        const SIZE_T len = StringLength(g_hole_building_art);
        if (cap <= 0x0F && size == 4 && MemoryEquals(s, "none", 4) && len > 0 && len <= 0x0F) {
            MemoryCopyBytes(s, g_hole_building_art, len);
            s[len] = 0;
            *reinterpret_cast<SIZE_T*>(s + 0x10) = len;
        }
    }
    if (g_original_tile_init) {
        g_original_tile_init(tile, art);
    }
}

void __fastcall HoleElementHook(void*, void*) {}
bool __fastcall HoleCanChange(void*, int) { return false; }

void** HoleVtableFor(void** source) {
    if (g_hole_vtable && g_hole_vtable_source == source) {
        return g_hole_vtable;
    }
    if (g_hole_vtable || !source || !IsReadableAddress(source - 1, (kHoleVtableSlots + 1) * sizeof(void*))) {
        return g_hole_vtable_source == source ? g_hole_vtable : nullptr;
    }
    void** block = static_cast<void**>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (kHoleVtableSlots + 1) * sizeof(void*)));
    if (!block) {
        return nullptr;
    }
    for (int i = 0; i <= kHoleVtableSlots; ++i) {
        block[i] = source[i - 1];
    }
    block[1 + 0x150 / 8] = reinterpret_cast<void*>(&HoleElementHook);
    block[1 + 0x170 / 8] = reinterpret_cast<void*>(&HoleCanChange);
    g_hole_vtable = block + 1;
    g_hole_vtable_source = source;
    return g_hole_vtable;
}

void* HoleGrid(void* character) {
    void* grid = nullptr;
    return ReadAt(character, kHoleCharacterGrid, &grid) ? grid : nullptr;
}

HoleRecord* FindHole(void* battle, int x, int y) {
    for (HoleRecord& h : g_holes) {
        if (h.tile && h.battle == battle && h.x == x && h.y == y) {
            return &h;
        }
    }
    return nullptr;
}

bool HoleStillOurs(const HoleRecord& h) {
    char removed = 1;
    return h.tile && h.vtable && IsReadableAddress(h.tile, sizeof(void*)) &&
           *reinterpret_cast<void* const*>(h.tile) == h.vtable && ReadAt(h.tactics, kHoleTacticsRemoved, &removed) &&
           !removed;
}

void SetTileString(void* tile, int offset, const char* text) {
    if (g_string_assign && IsWritableAddress(static_cast<char*>(tile) + offset, 0x20)) {
        g_string_assign(static_cast<char*>(tile) + offset, text, StringLength(text));
    }
}

void TakeHoleAway(HoleRecord& h);
bool g_change_tile_hooked = false;

bool TileClassName(const void* tile, char* out, int cap) {
    void* const* vtable = nullptr;
    if (!tile || cap < 2 || !ReadAt(tile, 0, &vtable) || !vtable || !IsReadableAddress(vtable - 1, sizeof(void*))) {
        return false;
    }
    const unsigned char* locator = static_cast<const unsigned char*>(vtable[-1]);
    if (!locator || !IsReadableAddress(locator, 0x18)) {
        return false;
    }
    const std::uint32_t type_rva = *reinterpret_cast<const std::uint32_t*>(locator + 0x0C);
    const std::uint32_t self_rva = *reinterpret_cast<const std::uint32_t*>(locator + 0x14);
    const char* name = reinterpret_cast<const char*>(reinterpret_cast<std::uintptr_t>(locator) - self_rva + type_rva + 0x10);
    if (!IsReadableAddress(name, 48) || name[0] != '.' || name[1] != '?' || name[2] != 'A' || name[3] != 'V') {
        return false;
    }
    int n = 0;
    for (const char* p = name + 4; *p && *p != '@' && n < cap - 1 && n < 40; ++p) {
        out[n++] = *p;
    }
    out[n] = 0;
    return n > 0;
}

void ClearTileChangeHistory(void* tile) {
    char* grid = nullptr;
    char* tactics = nullptr;
    if (!ReadAt(tile, kTileGrid, &grid) || !grid || !ReadAt(tile, kHoleTileTactics, &tactics) || !tactics ||
        !IsReadableAddress(grid + kGridChangeHistory, 0x10) || !IsReadableAddress(tactics + kTacticsCellX, 8)) {
        return;
    }
    const int x = *reinterpret_cast<int*>(tactics + kTacticsCellX);
    const int y = *reinterpret_cast<int*>(tactics + kTacticsCellY);
    const unsigned w = *reinterpret_cast<unsigned*>(grid + kGridWidthCheck);
    const unsigned h = *reinterpret_cast<unsigned*>(grid + kGridHeightCheck);
    const int stride = *reinterpret_cast<int*>(grid + kGridHistoryStride);
    char* entries = *reinterpret_cast<char**>(grid + kGridChangeHistory);
    if (x < 0 || y < 0 || static_cast<unsigned>(x) >= w || static_cast<unsigned>(y) >= h || stride <= 0 || !entries) {
        return;
    }
    char* e = entries + static_cast<std::uintptr_t>(stride * y + x) * 0x18;
    if (IsWritableAddress(e, 0x18)) {
        *reinterpret_cast<unsigned*>(e + 4) = 0;
        e[0x10] = 0;
    }
}

void* ChangeTileByName(void* old, const char* name) {
    if (g_change_tile_state == 0) {
        g_change_tile_state = PrologueMatches(g_game_base, kChangeTileToRva, kExpectedChangeTileToPrologue,
                                              sizeof(kExpectedChangeTileToPrologue)) ||
                                      IsMewjectorHookEntry(g_game_base, kChangeTileToRva)
                                  ? 1
                                  : -1;
        if (g_change_tile_state < 0) {
            HoleLog("honey_trail: ChangeTile bytes did not match; honey stays on the trap layer");
        }
    }
    if (g_change_tile_state < 0 || !old || !g_string_assign) {
        return nullptr;
    }
    ClearTileChangeHistory(old);
    alignas(8) unsigned char s[0x20];
    MakeGameString(s, name);
    void* made = reinterpret_cast<ChangeTileToFn>(g_game_base + kChangeTileToRva)(old, s, 0);
    return made && made != old ? made : nullptr;
}

bool HoneyOnGround(void* ground, HoleRecord* slot, void* battle, void* caster, int x, int y, int rounds) {
    if (g_change_tile_hooked) {
        HoleRecord* made = ChangeTileByName(ground, "HoneyTile") ? FindHole(battle, x, y) : nullptr;
        if (made && made->honey) {
            made->round = BattleRound(caster);
            made->rounds = rounds;
            return true;
        }
    }
    char under[24] = {};
    if (!TileClassName(ground, under, sizeof(under)) || TextEquals(under, "OilTile")) {
        return false;
    }
    void* tile = ChangeTileByName(ground, "OilTile");
    void* tactics = nullptr;
    char text[112];
    if (!tile || !ReadAt(tile, kHoleTileTactics, &tactics) || !tactics) {
        wsprintfA(text, "honey_trail: the %s at (%d, %d) would not change; honey on the trap layer", under, x, y);
        HoleLog(text);
        return false;
    }
    SetTileString(tile, kHoleTileNameKey, "TILE_REAT_HONEYTILE_NAME");
    SetTileString(tile, kHoleTileDescKey, "TILE_REAT_HONEYTILE_DESC");
    HoneyDressTile(tile);
    *slot = {battle, tile, tactics, *reinterpret_cast<void**>(tile), x, y, BattleRound(caster), true, rounds, true};
    lstrcpynA(slot->under, under, sizeof(slot->under));
    wsprintfA(text, "honey_trail: honey ground at (%d, %d) over a %s, round %d", x, y, under, BattleRound(caster));
    HoleLog(text);
    return true;
}

constexpr std::uint32_t kSpawnTileRva = 0x502B40;
constexpr unsigned char kExpectedSpawnTilePrologue[] = {
    0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48,
};
using SpawnTileFn = void*(__fastcall*)(void* name, void* scene);
ChangeTileToFn g_original_change_tile_to = nullptr;
SpawnTileFn g_original_spawn_tile = nullptr;
bool g_honey_making = false;
int HoneyTileRounds();

void FreeTileName(void* name) {
    if (g_game_string_destroy) {
        g_game_string_destroy(name);
    }
}

void* TileBattleKey(const void* tile) {
    const char* grid = nullptr;
    if (!ReadAt(tile, kTileGrid, &grid) || !grid || !IsReadableAddress(grid + 8, sizeof(int))) {
        return nullptr;
    }
    return reinterpret_cast<void*>(0x100000000ull | *reinterpret_cast<const std::uint32_t*>(grid + 8));
}

bool TileCell(const void* tile, int* x, int* y) {
    const char* tactics = nullptr;
    return ReadAt(tile, kHoleTileTactics, &tactics) && tactics && ReadAt(tactics, kTacticsCellX, x) &&
           ReadAt(tactics, kTacticsCellY, y);
}

int TileRoundNow(void* battle) {
    void* unit = g_current_turn_character;
    return unit && battle && ReadBattleKey(unit) == battle ? BattleRound(unit) : -1;
}

HoleRecord* FreeHoleRecord(void* battle) {
    for (HoleRecord& h : g_holes) {
        if (!h.tile || (battle && h.battle && h.battle != battle)) {
            return &h;
        }
    }
    return nullptr;
}

void RememberHoney(HoleRecord* slot, void* tile, void* battle, int x, int y, int round, int rounds, const char* under) {
    void* tactics = nullptr;
    ReadAt(tile, kHoleTileTactics, &tactics);
    SetTileString(tile, kHoleTileNameKey, "TILE_REAT_HONEYTILE_NAME");
    SetTileString(tile, kHoleTileDescKey, "TILE_REAT_HONEYTILE_DESC");
    *slot = {battle, tile, tactics, *reinterpret_cast<void**>(tile), x, y, round, true, rounds, true};
    lstrcpynA(slot->under, under, sizeof(slot->under));
    slot->dressed = HoneyDressTile(tile);
}

void* HoneyByName(void* old, void* name, char flag) {
    void* battle = TileBattleKey(old);
    int x = -1, y = -1;
    char under[24] = {};
    HoleRecord* there = battle && TileCell(old, &x, &y) ? FindHole(battle, x, y) : nullptr;
    if (there && HoleStillOurs(*there)) {
        if (there->honey) {
            there->round = TileRoundNow(battle);
            there->rounds = HoneyTileRounds();
        }
        FreeTileName(name);
        return old;
    }
    HoleRecord* slot = there ? there : FreeHoleRecord(battle);
    if (!battle || !slot || x < 0 || y < 0 || !g_string_assign || !TileClassName(old, under, sizeof(under))) {
        FreeTileName(name);
        return old;
    }
    if (TextEquals(under, "OilTile")) {
        void* blank = ChangeTileByName(old, "BlankTile");
        if (!blank) {
            FreeTileName(name);
            return old;
        }
        old = blank;
    }
    ClearTileChangeHistory(old);
    g_string_assign(name, "OilTile", 7);
    g_honey_making = true;
    void* tile = g_original_change_tile_to(old, name, flag);
    g_honey_making = false;
    if (!tile || tile == old) {
        return old;
    }
    RememberHoney(slot, tile, battle, x, y, TileRoundNow(battle), HoneyTileRounds(), under);
    char text[96];
    wsprintfA(text, "tile HoneyTile: honey at (%d, %d) over a %s", x, y, under);
    HoleLog(text);
    return tile;
}

void QueueHolePending(void* caster, int x, int y, const char* art, bool honey, int rounds);

void* __fastcall Hook_ChangeTileTo(void* old, void* name, char flag) {
    if (old && name && StdStringEqualsLiteral(name, "HoneyTile", 9)) {
        return HoneyByName(old, name, flag);
    }
    if (old && name && StdStringEqualsLiteral(name, "HoleTile", 8)) {
        int x = -1, y = -1;
        void* unit = g_current_turn_character;
        if (unit && TileCell(old, &x, &y) && ReadBattleKey(unit) == TileBattleKey(old)) {
            QueueHolePending(unit, x, y, "ShadowTile", false, 0);
        }
        FreeTileName(name);
        return old;
    }
    if (g_active_temp_tile_rounds > 0 && old && name) {
        void* battle = TileBattleKey(old);
        int x = -1, y = -1;
        char under[24] = {};
        const bool have_info = battle && TileCell(old, &x, &y) && TileClassName(old, under, sizeof(under));
        void* tile = g_original_change_tile_to(old, name, flag);
        if (have_info && tile && tile != old) {
            HoleRecord* slot = FindHole(battle, x, y);
            if (!slot) slot = FreeHoleRecord(battle);
            void* tactics = nullptr;
            if (slot && ReadAt(tile, kHoleTileTactics, &tactics) && tactics) {
                if (slot->tile && HoleStillOurs(*slot) && slot->temp_tile && slot->under[0]) {
                    lstrcpynA(under, slot->under, sizeof(under));
                }
                *slot = {battle, tile, tactics, *reinterpret_cast<void**>(tile), x, y,
                         TileRoundNow(battle), false, g_active_temp_tile_rounds, true, {}, false, true};
                lstrcpynA(slot->under, under, sizeof(slot->under));
            }
        }
        return tile;
    }
    return g_original_change_tile_to(old, name, flag);
}

void* __fastcall Hook_SpawnTile(void* name, void* scene) {
    if (!name || !g_string_assign || !StdStringEqualsLiteral(name, "HoneyTile", 9)) {
        return g_original_spawn_tile(name, scene);
    }
    g_string_assign(name, "OilTile", 7);
    g_honey_making = true;
    void* tile = g_original_spawn_tile(name, scene);
    g_honey_making = false;
    void* battle = tile ? TileBattleKey(tile) : nullptr;
    HoleRecord* slot = tile ? FreeHoleRecord(battle) : nullptr;
    if (slot) {
        RememberHoney(slot, tile, battle, -1, -1, 0, 0, "BlankTile");
        HoleLog("tile HoneyTile: honey from the level");
    }
    return tile;
}

bool PlaceHole(void* caster, int x, int y, const char* art, bool honey = false, int rounds = 0) {
    if (!g_game_base || !caster || !g_original_tile_init) {
        return false;
    }
    void* battle = ReadBattleKey(caster);
    if (HoleRecord* old = FindHole(battle, x, y)) {
        if (HoleStillOurs(*old)) {
            if (old->honey == honey) {
                old->round = BattleRound(caster);
                return true;
            }
            if (honey) {
                return true;
            }
            TakeHoleAway(*old);
        }
        *old = {};
    }
    HoleRecord* slot = nullptr;
    for (HoleRecord& h : g_holes) {
        if (!h.tile || h.battle != battle) {
            slot = &h;
            break;
        }
    }
    void* grid = HoleGrid(caster);
    if (!grid || !slot) {
        HoleLog(!slot ? "HoleTile: no free Hole slot" : "HoleTile: no grid on the caster");
        return false;
    }
    auto tile_at = reinterpret_cast<HoleGridTileAtFn>(g_game_base + kHoleGridTileAtRva);
    const std::uint64_t packed = PackBoardPosition(BoardPosition{x, y});
    void* ground = tile_at(grid, packed, 0);
    void* scene = nullptr;
    char unloading = 1;
    if (!ground || !ReadAt(ground, kHoleTileScene, &scene) || !scene ||
        !ReadAt(scene, kHoleSceneUnloading, &unloading) || unloading) {
        HoleLog(!ground ? "HoleTile: no ground tile on that cell" : "HoleTile: the scene can't be read");
        return false;
    }
    if (honey && HoneyOnGround(ground, slot, battle, caster, x, y, rounds)) {
        return true;
    }
    auto new_entity = reinterpret_cast<HoleNewEntityFn>(g_game_base + kHoleSceneNewEntityRva);
    auto build_blank = reinterpret_cast<TileBuilderFn>(g_game_base + kBlankTileBuilderRva);
    void* entity = new_entity(scene);
    if (!entity) {
        HoleLog("HoleTile: the scene gave no new entity");
        return false;
    }
    g_hole_building_art = art && art[0] ? art : nullptr;
    void* tile = build_blank(scene, entity);
    g_hole_building_art = nullptr;
    void* tactics = nullptr;
    if (!tile || !ReadAt(tile, kHoleTileTactics, &tactics) || !tactics ||
        !IsWritableAddress(static_cast<char*>(tactics) + kHoleTacticsLayer, 1) ||
        !IsWritableAddress(static_cast<char*>(tile) + kHoleTileEnterCost, 8)) {
        HoleLog("HoleTile: the BlankTile builder gave nothing usable");
        return false;
    }
    if (void** vtable = HoleVtableFor(*reinterpret_cast<void***>(tile))) {
        *reinterpret_cast<void***>(tile) = vtable;
    }
    if (!honey) {
        *reinterpret_cast<int*>(static_cast<char*>(tile) + kHoleTileEnterCost) = kHoleBlockedCost;
        *reinterpret_cast<int*>(static_cast<char*>(tile) + kHoleTileExitCost) = 0;
    }
    if (IsWritableAddress(static_cast<char*>(tile) + kHoleTileMask, 8)) {
        *reinterpret_cast<std::uint64_t*>(static_cast<char*>(tile) + kHoleTileMask) = 0;
    }
    SetTileString(tile, kHoleTileNameKey, honey ? "TILE_REAT_HONEYTILE_NAME" : "TILE_HOLETILE_NAME");
    SetTileString(tile, kHoleTileDescKey, honey ? "TILE_REAT_HONEYTILE_DESC" : "TILE_HOLETILE_DESC");
    if (honey) {
        HoneyDressTile(tile);
    }
    static_cast<char*>(tactics)[kHoleTacticsLayer] = 1;
    TacticsObjectMoveFn move = g_original_tactics_move
                                   ? g_original_tactics_move
                                   : reinterpret_cast<TacticsObjectMoveFn>(g_game_base + kTacticsObjectMoveRva);
    move(tactics, packed, false, false);
    *slot = {battle, tile, tactics, *reinterpret_cast<void**>(tile), x, y, BattleRound(caster), honey, rounds};
    char text[96];
    wsprintfA(text, honey ? "honey_trail: honey at (%d, %d), round %d" : "HoleTile: a Hole at (%d, %d), round %d", x, y,
              BattleRound(caster));
    HoleLog(text);
    return true;
}

void TakeHoleAway(HoleRecord& h) {
    if (h.ground) {
        if (HoleStillOurs(h)) {
            const char* back = h.under[0] ? h.under : "BlankTile";
            char text[96];
            if (TextEquals(back, "OilTile")) {
                if (void* blank = ChangeTileByName(h.tile, "BlankTile")) {
                    ChangeTileByName(blank, back);
                }
                h = {};
                return;
            }
            wsprintfA(text, ChangeTileByName(h.tile, back) ? "honey_trail: honey at (%d, %d) dried back to %s"
                                                           : "honey_trail: honey at (%d, %d) would not turn back to %s",
                      h.x, h.y, back);
            HoleLog(text);
        }
        h = {};
        return;
    }
    if (HoleStillOurs(h)) {
        void** vtable = *reinterpret_cast<void***>(h.tile);
        if (vtable && IsExecutableAddress(vtable[0x168 / 8], 8)) {
            reinterpret_cast<HoleTileRemovedFn>(vtable[0x168 / 8])(h.tile);
        }
        reinterpret_cast<HoleTacticsRemoveFn>(g_game_base + kHoleTacticsRemoveRva)(h.tactics, true);
        char text[80];
        wsprintfA(text, "HoleTile: the Hole at (%d, %d) closed", h.x, h.y);
        HoleLog(text);
    }
    h = {};
}

void RunHolePending(std::uintptr_t) {
    g_hole_pending_queued = false;
    const int n = g_hole_pending_count;
    g_hole_pending_count = 0;
    for (int i = 0; i < n; ++i) {
        const HolePending& e = g_hole_pending[i];
        if (UnitIsDead(e.caster) || ReadBattleKey(e.caster) != e.battle) {
            HoleLog("HoleTile: the caster is gone, no Hole");
            continue;
        }
        PlaceHole(e.caster, e.x, e.y, e.art, e.honey, e.rounds);
    }
}

void HoleBattleEnd() {
    if (g_hole_pending_count > 0) {
        HoleLog("HoleTile: battle over, waiting Holes dropped");
    }
    g_hole_pending_count = 0;
}

void HoleAfterApply(void* ability, std::uint64_t tile) {
    const AbilityKeywordInfo* k = ability ? AbilityKeywords(ability) : nullptr;
    if (k && k->change_tile_rounds > 0) {
        BoardPosition at = {};
        void* by = AbilityCaster(ability);
        HoleRecord* laid = by && ReadBoardPosition(tile, &at) ? FindHole(ReadBattleKey(by), at.x, at.y) : nullptr;
        if (laid && laid->honey && HoleStillOurs(*laid)) {
            laid->rounds = k->change_tile_rounds;
        }
    }
}

void QueueHolePending(void* caster, int x, int y, const char* art, bool honey, int rounds) {
    if (g_hole_pending_count >= kMaxHolePending) {
        return;
    }
    for (int i = 0; i < g_hole_pending_count; ++i) {
        if (g_hole_pending[i].x == x && g_hole_pending[i].y == y) {
            return;
        }
    }
    HolePending& e = g_hole_pending[g_hole_pending_count++];
    e.caster = caster;
    e.battle = ReadBattleKey(caster);
    e.x = x;
    e.y = y;
    lstrcpynA(e.art, art, sizeof(e.art));
    e.honey = honey;
    e.rounds = rounds;
    char text[96];
    wsprintfA(text, honey ? "HoneyTile: (%d, %d) hit, honey goes there after the action"
                          : "HoleTile: (%d, %d) hit, a Hole goes there after the action", x, y);
    HoleLog(text);
    if (!g_hole_pending_queued) {
        g_hole_pending_queued = QueueGameCallback(caster, &RunHolePending, 0);
        if (!g_hole_pending_queued) {
            RunHolePending(0);
        }
    }
}

void HoleTurnBegin(void* character) {
    if (!character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (g_hole_pending_count > 0 && g_hole_pending[0].battle != battle) {
        g_hole_pending_count = 0;
    }
    if (g_hole_pending_count > 0) {
        RunHolePending(0);
    }
    const int round = BattleRound(character);
    for (HoleRecord& h : g_holes) {
        if (!h.tile) {
            continue;
        }
        if (h.honey && h.ground && HoleStillOurs(h)) {
            if (!h.battle) {
                h.battle = TileBattleKey(h.tile);
            }
            if (h.battle == battle) {
                if (h.x < 0 && !TileCell(h.tile, &h.x, &h.y)) {
                    h.x = h.y = -1;
                }
                if (!h.dressed) {
                    h.dressed = HoneyDressTile(h.tile);
                }
                if (h.round < 0) {
                    h.round = round;
                }
            }
        }
        if (h.battle != battle) {
            h = {};
        } else if (h.honey || h.temp_tile) {
            if (h.temp_tile && h.round < 0) {
                h.round = round;
            }
            if (h.rounds > 0 && round > 0 && h.round > 0 && round >= h.round + h.rounds) {
                TakeHoleAway(h);
            }
        } else if (round > 0 && h.round > 0 && round > h.round) {
            TakeHoleAway(h);
        }
    }
}

volatile LONG g_logged_hole_block = 0;

void HoleBlockPaths(const void* path_values, void* mover) {
    if (!path_values || !IsReadableAddress(path_values, 0x10)) {
        return;
    }
    void* battle = mover ? ReadBattleKey(mover) : nullptr;
    int* cells = nullptr;
    int width = 0, height = 0;
    bool any = false;
    const bool honey_stops = HoneyStopsMover(mover);
    BoardPosition at{-1, -1};
    void* mover_tactics = mover ? FindCharacterTacticsObject(mover) : nullptr;
    if (!mover_tactics || !ReadTacticsPosition(mover_tactics, &at)) {
        at = {-1, -1};
    }
    for (const HoleRecord& h : g_holes) {
        if (!h.tile || h.temp_tile || (battle && h.battle != battle) || (h.honey && !honey_stops)) {
            continue;
        }
        if (!any) {
            cells = *reinterpret_cast<int* const*>(path_values);
            width = *reinterpret_cast<const int*>(static_cast<const char*>(path_values) + 8);
            height = *reinterpret_cast<const int*>(static_cast<const char*>(path_values) + 0xC);
            if (!cells || width <= 0 || height <= 0 || width > 64 || height > 64 ||
                !IsWritableAddress(cells, static_cast<SIZE_T>(width) * height * 12)) {
                return;
            }
            any = true;
        }
        if (h.x >= 0 && h.y >= 0 && h.x < width && h.y < height) {
            if (!h.honey) {
                cells[(h.y * width + h.x) * 3] = 0x4E1E;
            } else if (h.x != at.x || h.y != at.y) {
                cells[(h.y * width + h.x) * 3 + 1] = 0x4E1E;
            }
        }
    }
    if (any) {
        LogOnce(&g_logged_hole_block, kOwner, "HoleTile: Hole cells blocked in a path build");
    }
}

constexpr std::uint32_t kAbilityApplyAtFromRva = 0x431D0;
using AbilityApplyAtFromFn = std::uint64_t(__fastcall*)(void* ability, std::uint64_t source, std::uint64_t target,
                                                         std::uint64_t tile, std::uint64_t extra, std::uint64_t unit,
                                                         std::uint64_t flag);
AbilityApplyAtFromFn g_original_apply_at_from = nullptr;

constexpr std::uint32_t kOilTileTarredRva = 0x2B86F0;
constexpr unsigned char kExpectedOilTileTarredPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x55, 0x48, 0x8D, 0xAC, 0x24, 0x50,
};
using OilTileTarredFn = void(__fastcall*)(void* tile, void* character);
OilTileTarredFn g_original_oil_tile_tarred = nullptr;
volatile LONG g_logged_honey_no_tar = 0;

bool HoneyGroundTile(const void* tile) {
    for (const HoleRecord& h : g_holes) {
        if (h.honey && h.ground && h.tile == tile && HoleStillOurs(h)) {
            return true;
        }
    }
    return false;
}

void __fastcall Hook_OilTileTarred(void* tile, void* character) {
    if (g_honey_making || (tile && HoneyGroundTile(tile))) {
        LogOnce(&g_logged_honey_no_tar, kOwner, "honey_trail: a unit on honey, no Tarred");
        return;
    }
    if (g_original_oil_tile_tarred) {
        g_original_oil_tile_tarred(tile, character);
    }
}

void ExplosiveAttackBeforeApply(void* ability, std::uint64_t tile);
void ExplosiveAttackAfterApply(void* ability);

std::uint64_t __fastcall Hook_AbilityApplyAtFrom(void* ability, std::uint64_t source, std::uint64_t target,
                                                 std::uint64_t tile, std::uint64_t extra, std::uint64_t unit,
                                                 std::uint64_t flag) {
    if (ability && AbilityKeywords(ability)->blitz_path > 0) {
        return 0;
    }
    ExplosiveAttackBeforeApply(ability, target);
    const std::uint64_t result =
        g_original_apply_at_from ? g_original_apply_at_from(ability, source, target, tile, extra, unit, flag) : 0;
    HoleAfterApply(ability, tile);
    DrillAfterApply(ability, tile);
    ExplosiveAttackAfterApply(ability);
    return result;
}

void InstallHoleTileHook(const MewjectorApi& api, std::uintptr_t game_base) {
    if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kAbilityApplyAtFromRva), 16)) {
        void* original = nullptr;
        if (api.install_hook(kAbilityApplyAtFromRva, 0, reinterpret_cast<void*>(&Hook_AbilityApplyAtFrom), &original,
                             30, kOwner) &&
            original && IsExecutableAddress(original, 16)) {
            g_original_apply_at_from = reinterpret_cast<AbilityApplyAtFromFn>(original);
            Log(kOwner, "installed the spell area apply hook (HoleTile)");
        } else {
            Log(kOwner, "failed to install the spell area apply hook (HoleTile)");
        }
    }
    if (PrologueMatches(game_base, kChangeTileToRva, kExpectedChangeTileToPrologue, sizeof(kExpectedChangeTileToPrologue))) {
        void* original = nullptr;
        if (api.install_hook(kChangeTileToRva, 0, reinterpret_cast<void*>(&Hook_ChangeTileTo), &original, 30, kOwner) &&
            original && IsExecutableAddress(original, 16)) {
            g_original_change_tile_to = reinterpret_cast<ChangeTileToFn>(original);
            g_change_tile_hooked = true;
            Log(kOwner, "installed the ChangeTile hook (HoneyTile, HoleTile)");
        } else {
            Log(kOwner, "failed to install the ChangeTile hook (HoneyTile, HoleTile)");
        }
    } else {
        Log(kOwner, "ChangeTile didn't match; HoneyTile and HoleTile are unknown to the game's keywords");
    }
    if (PrologueMatches(game_base, kSpawnTileRva, kExpectedSpawnTilePrologue, sizeof(kExpectedSpawnTilePrologue))) {
        void* original = nullptr;
        if (api.install_hook(kSpawnTileRva, 0, reinterpret_cast<void*>(&Hook_SpawnTile), &original, 30, kOwner) &&
            original && IsExecutableAddress(original, 16)) {
            g_original_spawn_tile = reinterpret_cast<SpawnTileFn>(original);
            Log(kOwner, "installed the level tile hook (HoneyTile)");
        } else {
            Log(kOwner, "failed to install the level tile hook (HoneyTile)");
        }
    } else {
        Log(kOwner, "the level tile function didn't match; no honey in levels");
    }
    if (PrologueMatches(game_base, kOilTileTarredRva, kExpectedOilTileTarredPrologue,
                        sizeof(kExpectedOilTileTarredPrologue))) {
        void* original = nullptr;
        if (api.install_hook(kOilTileTarredRva, 0, reinterpret_cast<void*>(&Hook_OilTileTarred), &original, 30,
                             kOwner) &&
            original && IsExecutableAddress(original, 16)) {
            g_original_oil_tile_tarred = reinterpret_cast<OilTileTarredFn>(original);
            Log(kOwner, "installed the Tar tile touch hook (honey gives no Tarred)");
        } else {
            Log(kOwner, "failed to install the Tar tile touch hook (honey gives no Tarred)");
        }
    } else {
        Log(kOwner, "honey_trail: the Tar tile touch didn't match; honey still gives Tarred");
    }
    if (!IsExecutableAddress(reinterpret_cast<void*>(game_base + kTileInitRva), 16)) {
        Log(kOwner, "HoleTile: tile init unavailable");
        return;
    }
    void* original = nullptr;
    if (api.install_hook(kTileInitRva, 0, reinterpret_cast<void*>(&Hook_TileInit), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_tile_init = reinterpret_cast<TileInitFn>(original);
        Log(kOwner, "installed the tile init hook (HoleTile)");
    } else {
        Log(kOwner, "failed to install the tile init hook (HoleTile)");
    }
}
