constexpr std::uint32_t kTacticsGridDistanceMapRva = 0x8AE6B0;
constexpr std::uint32_t kTacticsGridAdvancedPathfindRva = 0x8AEC40;
constexpr std::uint32_t kBrainDrawAbilityAoeRva = 0x13AA50;
constexpr std::uint32_t kMoveAbilityGetPathRva = 0x7612E0;
constexpr std::uint32_t kCombatAnimationUpdateRva = 0x2A9020;
constexpr int kAnimTypeMove = 3;
constexpr int kAnimToTileOffset = 0xB0;
constexpr int kAnimFromTileOffset = 0xB8;
constexpr int kAnimSpeedOffset = 0x100;
constexpr int kAnimProgressOffset = 0x170;
constexpr int kAnimCharacterOffset = 0x180;
constexpr int kTacticsOffsetX = 0xA8;
constexpr int kTacticsOffsetY = 0xB8;
constexpr int kEdgeWrapMaxSide = 64;
constexpr int kWrapDashDelayMs = 150;
constexpr int kEdgeWrapMaxCells = kEdgeWrapMaxSide * kEdgeWrapMaxSide;

using TacticsGridDistanceMapFn = void*(__fastcall*)(void* grid, void* out, void* mover,
                                                    std::uint64_t start, bool mode);
using TacticsGridAdvancedPathfindFn = void*(__fastcall*)(void* grid, void* out, void* mover,
                                                         std::uint64_t start,
                                                         std::uint64_t end, int limit,
                                                         bool flag);
TacticsGridDistanceMapFn g_original_distance_map = nullptr;
TacticsGridAdvancedPathfindFn g_original_advanced_pathfind = nullptr;
using BrainDrawAbilityAoeFn = void(__fastcall*)(void* brain, void* ability, std::uint64_t target,
                                                std::uint64_t other, int mode);
BrainDrawAbilityAoeFn g_original_draw_ability_aoe = nullptr;
using MoveAbilityGetPathFn = void*(__fastcall*)(void* ability, void* out, std::uint64_t from,
                                                std::uint64_t to);
MoveAbilityGetPathFn g_original_move_get_path = nullptr;
using CombatAnimationUpdateFn = double(__fastcall*)(void* step, double dt);
CombatAnimationUpdateFn g_original_combat_animation_update = nullptr;

struct EdgeWrapTunnel {
    void* step;
    double walk_out, walk_in;
    double gap;
};
constexpr int kEdgeWrapMaxTunnels = 4;
EdgeWrapTunnel g_edge_wrap_tunnels[kEdgeWrapMaxTunnels] = {};

constexpr int kEdgeWrapMaxPieces = 4;
constexpr int kEdgeWrapMaxPieceTiles = 128;
struct EdgeWrapPreview {
    bool active;
    int phase;
    int piece_count;
    int piece_length[kEdgeWrapMaxPieces];
    std::uint64_t piece[kEdgeWrapMaxPieces][kEdgeWrapMaxPieceTiles];
};
EdgeWrapPreview g_edge_wrap_preview = {};

struct EdgeWrapPathValues {
    void* grid;
    void* mover;
    int width;
    int height;
    int cells[kEdgeWrapMaxCells * 3];
};
EdgeWrapPathValues g_edge_wrap_pv = {};

volatile LONG g_logged_edge_wrap_map = 0;
volatile LONG g_logged_edge_wrap_route = 0;
volatile LONG g_logged_edge_wrap_step = 0;
volatile LONG g_logged_edge_wrap_tunnel = 0;

constexpr int kMaxEdgeWrapPassives = 4;
char g_edge_wrap_passives[kMaxEdgeWrapPassives][kIdBufSize] = {};
char g_edge_wrap_tags[kMaxEdgeWrapPassives][kIdBufSize] = {};
int g_edge_wrap_passive_count = -1;
int g_edge_wrap_off = 8;
int g_edge_wrap_pace = 100;
int g_edge_wrap_delay = 600;

bool UnitHasRingTag(void* character, const char* tag);

bool EdgeWrapOwner(void* character) {
    if (g_edge_wrap_passive_count < 0) {
        int count = 0;
        for (int i = 0; i < g_gimmick_rule_count && count < kMaxEdgeWrapPassives; ++i) {
            if (TextEquals(g_gimmick_rules[i].type, "edge_wrap")) {
                if (count == 0) {
                    g_edge_wrap_off = RuleArgInt(g_gimmick_rules[i].args, "off", 8);
                    g_edge_wrap_off = g_edge_wrap_off < 1 ? 1 : (g_edge_wrap_off > 40 ? 40 : g_edge_wrap_off);
                    g_edge_wrap_pace = RuleArgInt(g_gimmick_rules[i].args, "pace", 100);
                    g_edge_wrap_pace = g_edge_wrap_pace < 25 ? 25 : (g_edge_wrap_pace > 1000 ? 1000 : g_edge_wrap_pace);
                    g_edge_wrap_delay = RuleArgInt(g_gimmick_rules[i].args, "delay", 600);
                    g_edge_wrap_delay = g_edge_wrap_delay < 0 ? 0 : (g_edge_wrap_delay > 10000 ? 10000 : g_edge_wrap_delay);
                }
                CopyRuleText(g_edge_wrap_passives[count], kIdBufSize,
                             g_gimmick_rules[i].passive);
                g_edge_wrap_tags[count][0] = 0;
                GetRuleArg(g_gimmick_rules[i].args, "tag", g_edge_wrap_tags[count], kIdBufSize);
                ++count;
            }
        }
        g_edge_wrap_passive_count = count;
    }
    for (int i = 0; character && i < g_edge_wrap_passive_count; ++i) {
        if ((g_edge_wrap_passives[i][0] != '*' && CharacterHasPassive(character, g_edge_wrap_passives[i], nullptr)) ||
            (g_edge_wrap_tags[i][0] && UnitHasRingTag(character, g_edge_wrap_tags[i]))) {
            return true;
        }
    }
    return false;
}

void EdgeWrapCachePathValues(void* grid, const void* path_values, void* mover) {
    if (!path_values || !IsReadableAddress(path_values, 0x10) || !EdgeWrapOwner(mover)) {
        return;
    }
    const int* cells = *reinterpret_cast<const int* const*>(path_values);
    const int width = *reinterpret_cast<const int*>(static_cast<const char*>(path_values) + 8);
    const int height = *reinterpret_cast<const int*>(static_cast<const char*>(path_values) + 0xC);
    if (!cells || width <= 0 || height <= 0 || width > kEdgeWrapMaxSide ||
        height > kEdgeWrapMaxSide ||
        !IsReadableAddress(cells, static_cast<SIZE_T>(width) * height * 12)) {
        return;
    }
    for (int i = 0; i < width * height * 3; ++i) {
        g_edge_wrap_pv.cells[i] = cells[i];
    }
    g_edge_wrap_pv.grid = grid;
    g_edge_wrap_pv.mover = mover;
    g_edge_wrap_pv.width = width;
    g_edge_wrap_pv.height = height;
}

struct EdgeWrapHeapEntry {
    int cost;
    int cell;
    int parent;
};
constexpr int kEdgeWrapHeapSize = kEdgeWrapMaxCells * 5;
EdgeWrapHeapEntry g_edge_wrap_heap[kEdgeWrapHeapSize];
int g_edge_wrap_heap_count = 0;
int g_edge_wrap_dist[kEdgeWrapMaxCells];
int g_edge_wrap_parent[kEdgeWrapMaxCells];

void EdgeWrapHeapPush(int cost, int cell, int parent) {
    if (g_edge_wrap_heap_count >= kEdgeWrapHeapSize) {
        return;
    }
    int i = g_edge_wrap_heap_count++;
    while (i > 0) {
        const int up = (i - 1) / 2;
        if (g_edge_wrap_heap[up].cost <= cost) {
            break;
        }
        g_edge_wrap_heap[i] = g_edge_wrap_heap[up];
        i = up;
    }
    g_edge_wrap_heap[i] = {cost, cell, parent};
}

EdgeWrapHeapEntry EdgeWrapHeapPop() {
    const EdgeWrapHeapEntry top = g_edge_wrap_heap[0];
    const EdgeWrapHeapEntry last = g_edge_wrap_heap[--g_edge_wrap_heap_count];
    int i = 0;
    for (;;) {
        int child = i * 2 + 1;
        if (child >= g_edge_wrap_heap_count) {
            break;
        }
        if (child + 1 < g_edge_wrap_heap_count &&
            g_edge_wrap_heap[child + 1].cost < g_edge_wrap_heap[child].cost) {
            ++child;
        }
        if (last.cost <= g_edge_wrap_heap[child].cost) {
            break;
        }
        g_edge_wrap_heap[i] = g_edge_wrap_heap[child];
        i = child;
    }
    if (g_edge_wrap_heap_count > 0) {
        g_edge_wrap_heap[i] = last;
    }
    return top;
}

void EdgeWrapSearch(int sx, int sy, int cap) {
    const int width = g_edge_wrap_pv.width;
    const int height = g_edge_wrap_pv.height;
    const int* pv = g_edge_wrap_pv.cells;
    static const int kSteps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int i = 0; i < width * height; ++i) {
        g_edge_wrap_dist[i] = -1;
        g_edge_wrap_parent[i] = -1;
    }
    g_edge_wrap_heap_count = 0;
    EdgeWrapHeapPush(0, sy * width + sx, -1);
    while (g_edge_wrap_heap_count > 0) {
        const EdgeWrapHeapEntry entry = EdgeWrapHeapPop();
        if (g_edge_wrap_dist[entry.cell] != -1) {
            continue;
        }
        g_edge_wrap_dist[entry.cell] = entry.cost;
        g_edge_wrap_parent[entry.cell] = entry.parent;
        const int x = entry.cell % width;
        const int y = entry.cell / width;
        for (const auto& step : kSteps) {
            const int nx = (x + step[0] + width) % width;
            const int ny = (y + step[1] + height) % height;
            const int next = ny * width + nx;
            if (next == entry.cell || g_edge_wrap_dist[next] != -1) {
                continue;
            }
            const int cost = pv[next * 3] + pv[entry.cell * 3 + 1] + entry.cost;
            if (cap > 0 && cost > cap) {
                continue;
            }
            EdgeWrapHeapPush(cost, next, entry.cell);
        }
    }
}

bool EdgeWrapCacheFits(void* grid, void* mover, int width, int height) {
    return g_edge_wrap_pv.grid == grid && g_edge_wrap_pv.mover == mover &&
           g_edge_wrap_pv.width == width && g_edge_wrap_pv.height == height;
}

bool EdgeWrapIsWrapStep(int ax, int ay, int bx, int by, int width, int height) {
    const int dx = ax > bx ? ax - bx : bx - ax;
    const int dy = ay > by ? ay - by : by - ay;
    return (dy == 0 && width > 2 && dx == width - 1) ||
           (dx == 0 && height > 2 && dy == height - 1);
}

BoardPosition EdgeWrapOffBoard(const BoardPosition& edge_tile, const BoardPosition& across,
                               int width, int height) {
    BoardPosition off = edge_tile;
    if (edge_tile.y == across.y) {
        off.x = edge_tile.x == 0 ? -1 : width;
    } else {
        off.y = edge_tile.y == 0 ? -1 : height;
    }
    return off;
}

void EdgeWrapSplitPreview(const BoardPosition& from, const std::uint64_t* tiles, int count,
                          int width, int height) {
    EdgeWrapPreview& preview = g_edge_wrap_preview;
    preview.piece_count = 0;
    int length = 0;
    BoardPosition previous = from;
    for (int i = 0; i < count; ++i) {
        BoardPosition tile;
        ReadBoardPosition(tiles[i], &tile);
        if (EdgeWrapIsWrapStep(previous.x, previous.y, tile.x, tile.y, width, height)) {
            if (preview.piece_count >= kEdgeWrapMaxPieces - 1 ||
                length >= kEdgeWrapMaxPieceTiles - 2) {
                preview.piece_count = 0;
                return;
            }
            const BoardPosition exit_off = EdgeWrapOffBoard(previous, tile, width, height);
            preview.piece[preview.piece_count][length++] = PackBoardPosition(exit_off);
            preview.piece_length[preview.piece_count++] = length;
            length = 0;
            const BoardPosition enter_off = EdgeWrapOffBoard(tile, previous, width, height);
            preview.piece[preview.piece_count][length++] = PackBoardPosition(enter_off);
        }
        if (length >= kEdgeWrapMaxPieceTiles) {
            preview.piece_count = 0;
            return;
        }
        preview.piece[preview.piece_count][length++] = tiles[i];
        previous = tile;
    }
    preview.piece_length[preview.piece_count++] = length;
}

struct EdgeWrapCamera {
    float m[16];
    float left, right, top, bottom;
    float margin;
    int grid_w, grid_h;
};

bool EdgeWrapReadCamera(void* unit, EdgeWrapCamera* out) {
    if (!unit || !CameraAnchorReady()) {
        return false;
    }
    int renderers = 0;
    void* renderer = UnitRenderer(unit, &renderers);
    int cameras = 0;
    void* camera = renderer ? CameraForRenderer(renderer, &cameras) : nullptr;
    float range[4] = {};
    if (!camera || !ReadTacticsGridSize(unit, &out->grid_w, &out->grid_h) ||
        !IsReadableAddress(reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva),
                           sizeof(range))) {
        return false;
    }
    alignas(16) float m[16] = {};
    g_camera_matrix(camera, m);
    MemoryCopyBytes(out->m, m, sizeof(m));
    MemoryCopyBytes(range, reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva),
                    sizeof(range));
    out->left = range[0] < range[1] ? range[0] : range[1];
    out->right = range[0] < range[1] ? range[1] : range[0];
    out->top = range[2] < range[3] ? range[2] : range[3];
    out->bottom = range[2] < range[3] ? range[3] : range[2];
    const float per_unit = m[0] < 0 ? -m[0] : m[0];
    out->margin = 2.0f * (2.0f * kBoardIsoScale * per_unit);
    return out->right > out->left && out->bottom > out->top;
}

bool EdgeWrapOffScreen(const EdgeWrapCamera& cam, double bx, double bz) {
    const float x = static_cast<float>(bx - bz) * kBoardIsoScale;
    const float y = static_cast<float>(cam.grid_w + cam.grid_h - bx - bz) * kBoardIsoScale * 0.5f;
    float w = cam.m[3] * x + cam.m[7] * y + cam.m[15];
    if (w == 0.0f) {
        w = 1.0f;
    }
    const float vx = (cam.m[0] * x + cam.m[4] * y + cam.m[12]) / w;
    const float vy = (cam.m[1] * x + cam.m[5] * y + cam.m[13]) / w;
    return vx < cam.left - cam.margin || vx > cam.right + cam.margin ||
           vy < cam.top - cam.margin || vy > cam.bottom + cam.margin;
}

double EdgeWrapTilesToOffScreen(const EdgeWrapCamera* cam, int x, int y, int dx, int dy) {
    if (!cam) {
        return static_cast<double>(g_edge_wrap_off);
    }
    for (double s = 0.25; s <= 40.0; s += 0.25) {
        if (EdgeWrapOffScreen(*cam, x + 0.5 + dx * s, y + 0.5 + dy * s)) {
            return s;
        }
    }
    return static_cast<double>(g_edge_wrap_off);
}

void* __fastcall Hook_TacticsGridDistanceMap(void* grid, void* out, void* mover,
                                             std::uint64_t start, bool mode) {
    TacticsGridDistanceMapFn original = g_original_distance_map;
    void* result = original ? original(grid, out, mover, start, mode) : out;
    if (!out || !IsReadableAddress(out, 0x10) || !EdgeWrapOwner(mover)) {
        return result;
    }
    auto* dist = *reinterpret_cast<std::uint32_t**>(out);
    const int width = *reinterpret_cast<const int*>(static_cast<char*>(out) + 8);
    const int height = *reinterpret_cast<const int*>(static_cast<char*>(out) + 0xC);
    BoardPosition from;
    if (!dist || !ReadBoardPosition(start, &from) || from.x < 0 || from.y < 0 ||
        from.x >= width || from.y >= height || !EdgeWrapCacheFits(grid, mover, width, height) ||
        !IsWritableAddress(dist, static_cast<SIZE_T>(width) * height * 4)) {
        return result;
    }
    EdgeWrapSearch(from.x, from.y, 0);
    int changed = 0;
    for (int i = 0; i < width * height; ++i) {
        if (g_edge_wrap_dist[i] >= 0 &&
            static_cast<std::uint32_t>(g_edge_wrap_dist[i]) < dist[i]) {
            dist[i] = static_cast<std::uint32_t>(g_edge_wrap_dist[i]);
            ++changed;
        }
    }
    (void)changed;
    LogOnce(&g_logged_edge_wrap_map, kOwner,
            "edge_wrap: walking distances now go across the board edges");
    return result;
}

void* __fastcall Hook_TacticsGridAdvancedPathfind(void* grid, void* out, void* mover,
                                                  std::uint64_t start, std::uint64_t end,
                                                  int limit, bool flag) {
    TacticsGridAdvancedPathfindFn original = g_original_advanced_pathfind;
    void* result = original ? original(grid, out, mover, start, end, limit, flag) : out;
    if (!out || !IsReadableAddress(out, 0x10) || !EdgeWrapOwner(mover) ||
        !g_custom_vector_assign) {
        return result;
    }
    const int width = g_edge_wrap_pv.width;
    const int height = g_edge_wrap_pv.height;
    BoardPosition from;
    BoardPosition to;
    if (!ReadBoardPosition(start, &from) || !ReadBoardPosition(end, &to) ||
        g_edge_wrap_pv.grid != grid || g_edge_wrap_pv.mover != mover || from.x < 0 ||
        from.y < 0 || to.x < 0 || to.y < 0 || from.x >= width || from.y >= height ||
        to.x >= width || to.y >= height) {
        return result;
    }
    const int cap = limit > 0 && limit < 0x3FFFFFFF ? limit * 2 : 0;
    EdgeWrapSearch(from.x, from.y, cap);
    const int goal = to.y * width + to.x;
    if (g_edge_wrap_dist[goal] < 0) {
        return result;
    }
    static int route[kEdgeWrapMaxCells];
    int length = 0;
    for (int cell = goal; cell != -1 && cell != from.y * width + from.x &&
                          length < kEdgeWrapMaxCells;
         cell = g_edge_wrap_parent[cell]) {
        route[length++] = cell;
    }
    bool wraps = false;
    int previous = from.y * width + from.x;
    for (int i = length - 1; i >= 0; --i) {
        wraps = wraps || EdgeWrapIsWrapStep(previous % width, previous / width,
                                            route[i] % width, route[i] / width, width,
                                            height);
        previous = route[i];
    }
    if (!wraps) {
        return result;
    }
    const auto* header = static_cast<const std::uint32_t*>(out);
    const std::uint32_t native_count = header[1];
    const std::uint64_t* native_tiles = *reinterpret_cast<std::uint64_t* const*>(header + 2);
    long long native_cost = -1;
    if (native_count > 0 && native_tiles &&
        IsReadableAddress(native_tiles, native_count * sizeof(std::uint64_t))) {
        native_cost = 0;
        int last = from.y * width + from.x;
        for (std::uint32_t i = 0; i < native_count; ++i) {
            BoardPosition tile;
            if (!ReadBoardPosition(native_tiles[i], &tile) || tile.x < 0 || tile.y < 0 ||
                tile.x >= width || tile.y >= height) {
                native_cost = -1;
                break;
            }
            const int cell = tile.y * width + tile.x;
            native_cost += g_edge_wrap_pv.cells[cell * 3] + g_edge_wrap_pv.cells[last * 3 + 1];
            last = cell;
        }
    }
    if (native_cost >= 0 && native_cost <= g_edge_wrap_dist[goal]) {
        return result;
    }
    static std::uint64_t tiles[kEdgeWrapMaxCells];
    std::uint32_t vector[4] = {static_cast<std::uint32_t>(kEdgeWrapMaxCells), 0, 0, 0};
    *reinterpret_cast<std::uint64_t**>(vector + 2) = tiles;
    for (int i = length - 1; i >= 0; --i) {
        tiles[vector[1]++] = PackBoardPosition({route[i] % width, route[i] / width});
    }
    if (g_edge_wrap_preview.active) {
        if (g_edge_wrap_preview.phase == 0) {
            EdgeWrapSplitPreview(from, tiles, static_cast<int>(vector[1]), width, height);
        }
        const int phase = g_edge_wrap_preview.phase;
        if (phase < g_edge_wrap_preview.piece_count) {
            vector[1] = static_cast<std::uint32_t>(g_edge_wrap_preview.piece_length[phase]);
            *reinterpret_cast<std::uint64_t**>(vector + 2) = g_edge_wrap_preview.piece[phase];
        }
    }
    g_custom_vector_assign(out, vector);
    LogOnce(&g_logged_edge_wrap_route, kOwner, "edge_wrap: a route goes across the board edge");
    return result;
}

bool EdgeWrapMoveStep(void* object, std::uint64_t position, bool flag_a, bool flag_b,
                      TacticsObjectMoveFn original) {
    (void)object;
    (void)position;
    (void)flag_a;
    (void)flag_b;
    (void)original;
    return false;
}

void ExplosiveAttackPreviewPass(void* brain, void* ability, std::uint64_t target, std::uint64_t other, int mode,
                                DragPreviewDrawFn original);

void __fastcall Hook_BrainDrawAbilityAoe(void* brain, void* ability, std::uint64_t target,
                                         std::uint64_t other, int mode) {
    BrainDrawAbilityAoeFn original = g_original_draw_ability_aoe;
    if (!original) {
        return;
    }
    if (g_edge_wrap_preview.active) {
        original(brain, ability, target, other, mode);
        return;
    }
    g_edge_wrap_preview.active = true;
    g_edge_wrap_preview.phase = 0;
    g_edge_wrap_preview.piece_count = 0;
    original(brain, ability, target, other, mode);
    const int pieces = g_edge_wrap_preview.piece_count;
    for (int phase = 1; phase < pieces; ++phase) {
        g_edge_wrap_preview.phase = phase;
        original(brain, ability, target, other, mode);
    }
    g_edge_wrap_preview = {};
    DragAroundPreviewPasses(brain, ability, target, other, mode, original);
    ExplosiveAttackPreviewPass(brain, ability, target, other, mode, original);
}

void* __fastcall Hook_MoveAbilityGetPath(void* ability, void* out, std::uint64_t from,
                                         std::uint64_t to) {
    MoveAbilityGetPathFn original = g_original_move_get_path;
    void* result = original ? original(ability, out, from, to) : out;
    const EdgeWrapPreview& preview = g_edge_wrap_preview;
    if (preview.active && preview.phase > 0 && preview.phase < preview.piece_count && out &&
        g_custom_vector_assign) {
        std::uint32_t vector[4] = {static_cast<std::uint32_t>(kEdgeWrapMaxPieceTiles),
                                   static_cast<std::uint32_t>(preview.piece_length[preview.phase]),
                                   0, 0};
        *reinterpret_cast<const std::uint64_t**>(vector + 2) = preview.piece[preview.phase];
        g_custom_vector_assign(out, vector);
    }
    return result;
}

void* EdgeWrapAnimCharacter(void* step) {
    return IsReadableAddress(static_cast<char*>(step) + kAnimCharacterOffset, sizeof(void*))
               ? *reinterpret_cast<void**>(static_cast<char*>(step) + kAnimCharacterOffset)
               : nullptr;
}

bool WrapDashStep(void* character, const BoardPosition& from, const BoardPosition& to,
                  BoardPosition* dir);
bool StepHurtWatch(void* step);
void StepHurtAfterUpdate(void* step);
bool WalkAcheWatch(void* step);
void WalkAcheAfterStep(void* step);
bool SnakeStepWatch(void* step);
void SnakeAfterStep(void* step);
bool HoneyTrailWatch(void* step);
void HoneyTrailAfterStep(void* step);
bool EnemyCardsStepWatch(void* step);
void EnemyCardsAfterStep(void* step);

double EdgeWrapAnimationUpdate(void* step, double dt) {
    CombatAnimationUpdateFn original = g_original_combat_animation_update;
    if (!original) {
        return 0.0;
    }
    auto* bytes = static_cast<char*>(step);
    if (!step || !IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) ||
        *reinterpret_cast<const int*>(bytes) != kAnimTypeMove) {
        return original(step, dt);
    }
    void* character = EdgeWrapAnimCharacter(step);
    BoardPosition from;
    BoardPosition to;
    int width = 0;
    int height = 0;
    const bool tiles_read =
        character && ReadBoardPosition(*reinterpret_cast<std::uint64_t*>(bytes + kAnimFromTileOffset), &from) &&
        ReadBoardPosition(*reinterpret_cast<std::uint64_t*>(bytes + kAnimToTileOffset), &to) &&
        ReadTacticsGridSize(character, &width, &height);
    BoardPosition dash_dir{};
    const bool dash_step = tiles_read && WrapDashStep(character, from, to, &dash_dir);
    const bool edge_step =
        dash_step ||
        (tiles_read && EdgeWrapIsWrapStep(from.x, from.y, to.x, to.y, width, height) && EdgeWrapOwner(character));
    if (!edge_step) {
        return original(step, dt);
    }
    const bool along_x = from.y == to.y;
    const int span = along_x ? to.x - from.x : to.y - from.y;
    const int exit_dir = span > 0 ? -1 : 1;
    int move_x = along_x ? exit_dir : 0;
    int move_y = along_x ? 0 : exit_dir;
    int distance = span < 0 ? -span : span;
    double margin = 0.0;
    if (dash_step) {
        move_x = dash_dir.x;
        move_y = dash_dir.y;
        const int dx = to.x > from.x ? to.x - from.x : from.x - to.x;
        const int dy = to.y > from.y ? to.y - from.y : from.y - to.y;
        distance = dx > dy ? dx : dy;
        margin = 1.5;
    }
    EdgeWrapTunnel* tunnel = nullptr;
    for (EdgeWrapTunnel& entry : g_edge_wrap_tunnels) {
        if (entry.step == step) {
            tunnel = &entry;
            break;
        }
    }
    auto* progress = reinterpret_cast<double*>(bytes + kAnimProgressOffset);
    if (!tunnel) {
        for (EdgeWrapTunnel& entry : g_edge_wrap_tunnels) {
            if (!entry.step) {
                tunnel = &entry;
                break;
            }
        }
        if (!tunnel) {
            tunnel = &g_edge_wrap_tunnels[0];
        }
        EdgeWrapCamera camera = {};
        const EdgeWrapCamera* cam = EdgeWrapReadCamera(character, &camera) ? &camera : nullptr;
        tunnel->step = step;
        tunnel->walk_out = EdgeWrapTilesToOffScreen(cam, from.x, from.y, move_x, move_y) + margin;
        tunnel->walk_in = EdgeWrapTilesToOffScreen(cam, to.x, to.y, -move_x, -move_y) + margin;
        auto* speed = reinterpret_cast<double*>(bytes + kAnimSpeedOffset);
        if (distance > 0 && *speed > 0.0 && *speed < 1000.0) {
            const double pace = dash_step ? 1.0 : g_edge_wrap_pace / 100.0;
            const int delay = dash_step ? kWrapDashDelayMs : g_edge_wrap_delay;
            tunnel->gap = delay / 1000.0 * *speed * pace;
            *speed *= distance / (tunnel->walk_out + tunnel->gap + tunnel->walk_in) * pace;
        }
    }
    const double walk_out = tunnel->walk_out;
    const double walk_in = tunnel->walk_in;
    const double gap = tunnel->gap;
    const double left_over = original(step, dt);
    const double p = *progress < 0.0 ? 0.0 : (*progress > 1.0 ? 1.0 : *progress);
    if (p >= 1.0) {
        *tunnel = {};
        return left_over;
    }
    char* node = CharacterPositionNode(character);
    void* tactics = IsReadableAddress(static_cast<char*>(character) + 0x60, sizeof(void*))
                        ? *reinterpret_cast<void**>(static_cast<char*>(character) + 0x60)
                        : nullptr;
    if (!node || !tactics ||
        !IsReadableAddress(static_cast<char*>(tactics) + kTacticsOffsetX, 0x18)) {
        return left_over;
    }
    const double off_x = *reinterpret_cast<double*>(static_cast<char*>(tactics) + kTacticsOffsetX);
    const double off_y = *reinterpret_cast<double*>(static_cast<char*>(tactics) + kTacticsOffsetY);
    const double walked = p * (walk_out + gap + walk_in);
    double x = 0.0;
    double y = 0.0;
    if (walked < walk_out + gap) {
        const double out = walked < walk_out ? walked : walk_out;
        x = from.x + off_x + move_x * out;
        y = from.y + off_y + move_y * out;
    } else {
        const double left = walk_in - (walked - walk_out - gap);
        x = to.x + off_x - move_x * left;
        y = to.y + off_y - move_y * left;
    }
    *reinterpret_cast<double*>(node + 0x80) = x;
    *reinterpret_cast<double*>(node + 0x90) = y;
    LogOnce(&g_logged_edge_wrap_tunnel, kOwner,
            "edge_wrap: a unit walks off the screen and back in across the board");
    return left_over;
}

constexpr double kSkipAnimationsScale = 1000.0;

double __fastcall Hook_CombatAnimationUpdate(void* step, double dt) {
    const bool step_hurt = StepHurtWatch(step);
    const bool walk_ache = WalkAcheWatch(step);
    const bool snake_step = SnakeStepWatch(step);
    const bool honey_step = HoneyTrailWatch(step);
    const bool card_step = EnemyCardsStepWatch(step);
    const double scale = g_setting_skip_animations ? kSkipAnimationsScale : 1.0;
    const double left_over = EdgeWrapAnimationUpdate(step, dt * scale) / scale;
    if (step_hurt) {
        StepHurtAfterUpdate(step);
    }
    if (walk_ache) {
        WalkAcheAfterStep(step);
    }
    if (snake_step) {
        SnakeAfterStep(step);
    }
    if (honey_step) {
        HoneyTrailAfterStep(step);
    }
    if (card_step) {
        EnemyCardsAfterStep(step);
    }
    return left_over;
}
