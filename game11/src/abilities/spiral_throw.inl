#include "../reat/curve_steps.h"

constexpr const char* kSpiralOwner = "ClassGimmicks.SpiralThrow";
constexpr int kSpiralMaxPoints = 1024;
constexpr int kSpiralMaxTiles = 160;
constexpr int kSpiralMaxSatellites = 8;
constexpr int kSpiralMaxFlights = 16;
constexpr int kSpiralMaxHits = 32;
constexpr double kSpiralPi = 3.14159265358979323846;
constexpr double kSpiralPhi = 1.6180339887498949;
constexpr double kSpiralB = 0.30634896253003313;
constexpr double kSpiralStep = 0.1;

constexpr int kProjNameOffset = 0xC8;
constexpr int kProjStartXOffset = 0x130;
constexpr int kProjStartZOffset = 0x140;
constexpr int kProjEndXOffset = 0x148;
constexpr int kProjEndZOffset = 0x158;
constexpr int kProjDestTileOffset = 0x160;
constexpr int kProjHomeTileOffset = 0x168;
constexpr int kProjLastTileOffset = 0x178;
constexpr int kProjTraveledOffset = 0x188;
constexpr int kProjTotalOffset = 0x190;
constexpr int kProjExtraOffset = 0x1B0;
constexpr int kProjOutboundOffset = 0x1B9;
constexpr int kProjDoneOffset = 0x1BC;
constexpr int kProjPiercingOffset = 0x1E9;

struct SpiralConfig {
    int path_damage;
    int satellites;
    int satellite_damage;
    int satellite_range;
    int satellite_stacks;
    int target_stacks;
    char satellite_clip[16];
    char satellite_status[32];
    char target_status[32];
    bool steps_on;
    bool pierce;
    int walls;
    double length;
    int range;
    REAT::Attacks::Steps steps;
};

struct SpiralConfigState {
    const void* definition;
    SpiralConfig config;
    FormulaSet formulas;
};

SpiralConfigState g_spiral_configs[16] = {};

bool AbilityIsSpiral(const void* ability) {
    return ability && AbilityKeywords(ability)->spiral_throw;
}

int CurveCurl(const void* ability) {
    if (!ability) return REAT::Attacks::kCurveSpiral;
    return AbilityKeywords(ability)->curve_curl;
}

#include "../reat/spiral_throw_config.inl"

SpiralConfig WithSpiralFormulas(const void* ability, const FormulaSet& formulas, SpiralConfig config) {
    ApplyFormulas(ability, formulas, &config);
    if (config.steps_on) {
        config.length = config.range < REAT::Attacks::kStepMaxLength ? config.range
                                                                      : REAT::Attacks::kStepMaxLength;
    }
    return config;
}

SpiralConfig ReadSpiralConfig(const void* ability) {
    SpiralConfig defaults = {-1, 0, -1, 0, 1, 1, {}, {}, {}};
    defaults.pierce = true;
    defaults.length = 8.0;
    defaults.range = 8;
    const void* definition = AbilityDefinitionKey(ability);
    if (!definition) {
        return defaults;
    }
    for (const SpiralConfigState& state : g_spiral_configs) {
        if (state.definition == definition) {
            return WithSpiralFormulas(ability, state.formulas, state.config);
        }
    }
    SpiralConfig config = defaults;
    FormulaSet formulas = {};
    {
        FormulaScope scope(&config, sizeof(config), &formulas);
        REAT::Attacks::ReadSpiral(definition, config);
    }
    for (SpiralConfigState& state : g_spiral_configs) {
        if (!state.definition) {
            state.definition = definition;
            state.config = config;
            state.formulas = formulas;
            break;
        }
    }
    return WithSpiralFormulas(ability, formulas, config);
}

SpiralConfig GetSpiralConfig(const void* ability) {
    return ReadSpiralConfig(ability);
}

struct SpiralRoute {
    int count;
    double length;
    double x[kSpiralMaxPoints];
    double y[kSpiralMaxPoints];
    double s[kSpiralMaxPoints];
};

void SpiralRouteClear(SpiralRoute* route) {
    route->count = 0;
    route->length = 0.0;
}

bool SpiralRouteAdd(SpiralRoute* route, double x, double y) {
    const int n = route->count;
    double s = 0.0;
    if (n > 0) {
        const double dx = x - route->x[n - 1];
        const double dy = y - route->y[n - 1];
        const double step = std::sqrt(dx * dx + dy * dy);
        if (step < 1.0e-6) {
            return true;
        }
        s = route->s[n - 1] + step;
    }
    if (n >= kSpiralMaxPoints) {
        return false;
    }
    route->x[n] = x;
    route->y[n] = y;
    route->s[n] = s;
    route->count = n + 1;
    route->length = s;
    return true;
}

void SpiralRouteAt(const SpiralRoute* route, double s, double* x, double* y) {
    if (route->count <= 0) {
        *x = 0.0;
        *y = 0.0;
        return;
    }
    if (s <= 0.0 || route->count == 1) {
        *x = route->x[0];
        *y = route->y[0];
        return;
    }
    if (s >= route->length) {
        *x = route->x[route->count - 1];
        *y = route->y[route->count - 1];
        return;
    }
    int lo = 0;
    int hi = route->count - 1;
    while (hi - lo > 1) {
        const int mid = (lo + hi) / 2;
        if (route->s[mid] <= s) lo = mid; else hi = mid;
    }
    const double span = route->s[hi] - route->s[lo];
    const double t = span > 0.0 ? (s - route->s[lo]) / span : 0.0;
    *x = route->x[lo] + (route->x[hi] - route->x[lo]) * t;
    *y = route->y[lo] + (route->y[hi] - route->y[lo]) * t;
}

bool BuildSpiralShape(double cx, double cy, double tx, double ty, double radius, int turn,
                      double b, SpiralRoute* out) {
    SpiralRouteClear(out);
    const double dx = cx - tx;
    const double dy = cy - ty;
    const double d = std::sqrt(dx * dx + dy * dy);
    if (d < 0.5) {
        return false;
    }
    if (b <= 0.0) {
        int steps = static_cast<int>(d / 0.25) + 1;
        if (steps > 120) steps = 120;
        SpiralRouteAdd(out, cx, cy);
        for (int i = 1; i < steps; ++i) {
            if (!SpiralRouteAdd(out, cx + (tx - cx) * i / steps, cy + (ty - cy) * i / steps)) {
                return false;
            }
        }
        return SpiralRouteAdd(out, tx, ty);
    }
    const double k = std::sqrt(1.0 + b * b);
    double r0 = radius;
    double entry = std::atan2(dy, dx);
    SpiralRouteAdd(out, cx, cy);
    if (radius >= d) {
        r0 = d;
    } else {
        const double mu = (-r0 * b + std::sqrt(r0 * r0 * b * b + (1.0 + b * b) * (d * d - r0 * r0))) /
                          (1.0 + b * b);
        entry -= std::atan2(-mu * turn, r0 + mu * b);
        const double ex = tx + r0 * std::cos(entry);
        const double ey = ty + r0 * std::sin(entry);
        const double run = std::sqrt((ex - cx) * (ex - cx) + (ey - cy) * (ey - cy));
        int steps = static_cast<int>(run / 0.25) + 1;
        if (steps > 60) steps = 60;
        for (int i = 1; i < steps; ++i) {
            SpiralRouteAdd(out, cx + (ex - cx) * i / steps, cy + (ey - cy) * i / steps);
        }
    }
    double theta = 0.0;
    for (;;) {
        const double r = r0 * std::exp(-b * theta);
        if (r < 0.04) {
            break;
        }
        const double angle = entry + turn * theta;
        if (!SpiralRouteAdd(out, tx + r * std::cos(angle), ty + r * std::sin(angle))) {
            return false;
        }
        double step = kSpiralStep / (r * k);
        if (step > 0.35) step = 0.35;
        theta += step;
    }
    return SpiralRouteAdd(out, tx, ty);
}

bool AddGoldenArc(SpiralRoute* out, double ax, double ay, double bx, double by, int turn) {
    const double dx = bx - ax;
    const double dy = by - ay;
    const double d = std::sqrt(dx * dx + dy * dy);
    if (d < 1.0e-6) {
        return SpiralRouteAdd(out, bx, by);
    }
    const double kr = -1.0;
    const double ki = turn / kSpiralPhi;
    const double kn = std::sqrt(kr * kr + ki * ki);
    const double nx = dx / d;
    const double ny = dy / d;
    const double ux = (nx * kr + ny * ki) / kn;
    const double uy = (ny * kr - nx * ki) / kn;
    const double r0 = d / kn;
    const double ox = ax - r0 * ux;
    const double oy = ay - r0 * uy;
    const double arc = d * 1.25;
    int steps = static_cast<int>(arc / kSpiralStep) + 2;
    if (steps > 120) steps = 120;
    for (int i = 1; i <= steps; ++i) {
        const double theta = (kSpiralPi / 2.0) * i / steps;
        const double r = r0 * std::pow(kSpiralPhi, -2.0 * theta / kSpiralPi);
        const double c = std::cos(turn * theta);
        const double s = std::sin(turn * theta);
        if (!SpiralRouteAdd(out, ox + r * (ux * c - uy * s), oy + r * (ux * s + uy * c))) {
            return false;
        }
    }
    return true;
}

bool SpiralTileHasWall(void* reference, const BoardPosition& tile) {
    const void* const* objects = nullptr;
    std::uint32_t count = 0;
    if (!ReadBoardCellObjects(reference, tile, &objects, &count)) {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        if (TacticsObjectLayer(objects[i]) == kTacticsLayerAll) {
            return true;
        }
    }
    return false;
}

constexpr ULONGLONG kSpiralWallMapMs = 3000;
constexpr int kSpiralPlanSlots = 512;

struct SpiralWallMap {
    const void* grid;
    int width;
    int height;
    ULONGLONG built;
    unsigned generation;
    unsigned char wall[64 * 64];
};

struct SpiralPlan {
    unsigned generation;
    std::uint64_t from;
    std::uint64_t to;
    int curl;
    bool ok;
    double radius;
    int turn;
};

SpiralWallMap g_spiral_walls = {};
SpiralPlan g_spiral_plans[kSpiralPlanSlots] = {};

const SpiralWallMap* SpiralWalls(void* reference) {
    void* tactics = FindCharacterTacticsObject(reference);
    if (!tactics ||
        !IsReadableAddress(static_cast<char*>(tactics) + kTacticsObjectGridOffset, sizeof(void*))) {
        return nullptr;
    }
    const void* grid = *reinterpret_cast<void* const*>(static_cast<char*>(tactics) +
                                                        kTacticsObjectGridOffset);
    const ULONGLONG now = GetTickCount64();
    if (grid && grid == g_spiral_walls.grid && now - g_spiral_walls.built < kSpiralWallMapMs) {
        return &g_spiral_walls;
    }
    int width = 0;
    int height = 0;
    if (!grid || !ReadTacticsGridSize(reference, &width, &height)) {
        return nullptr;
    }
    g_spiral_walls.grid = grid;
    g_spiral_walls.width = width;
    g_spiral_walls.height = height;
    g_spiral_walls.built = now;
    if (++g_spiral_walls.generation == 0) g_spiral_walls.generation = 1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            g_spiral_walls.wall[y * width + x] = SpiralTileHasWall(reference, {x, y}) ? 1 : 0;
        }
    }
    return &g_spiral_walls;
}

bool SpiralRouteIsClear(const SpiralWallMap* walls, const SpiralRoute* route) {
    int last_x = -1000;
    int last_y = -1000;
    for (int i = 1; i < route->count; ++i) {
        const double x0 = route->x[i - 1];
        const double y0 = route->y[i - 1];
        const double x1 = route->x[i];
        const double y1 = route->y[i];
        const double span = route->s[i] - route->s[i - 1];
        const int steps = static_cast<int>(span / 0.1) + 1;
        for (int j = 1; j <= steps; ++j) {
            const int tx = static_cast<int>(std::floor(x0 + (x1 - x0) * j / steps));
            const int ty = static_cast<int>(std::floor(y0 + (y1 - y0) * j / steps));
            if (tx == last_x && ty == last_y) {
                continue;
            }
            last_x = tx;
            last_y = ty;
            if (tx < 0 || ty < 0 || tx >= walls->width || ty >= walls->height ||
                walls->wall[ty * walls->width + tx]) {
                return false;
            }
        }
    }
    return true;
}

SpiralPlan* FindSpiralPlan(unsigned generation, std::uint64_t from, std::uint64_t to, int curl,
                           bool* found) {
    const std::uint64_t key = (from * 0x9E3779B97F4A7C15ULL ^ to) + static_cast<std::uint64_t>(curl);
    const unsigned slot = static_cast<unsigned>(key ^ (key >> 29)) % kSpiralPlanSlots;
    SpiralPlan* free_slot = nullptr;
    for (int probe = 0; probe < 8; ++probe) {
        SpiralPlan& plan = g_spiral_plans[(slot + probe) % kSpiralPlanSlots];
        if (plan.generation == generation && plan.from == from && plan.to == to &&
            plan.curl == curl) {
            *found = true;
            return &plan;
        }
        if (!free_slot && plan.generation != generation) free_slot = &plan;
    }
    *found = false;
    return free_slot ? free_slot : &g_spiral_plans[slot];
}

volatile LONG g_logged_spiral_route = 0;
bool PlanSpiralRoute(void* reference, const BoardPosition& from, const BoardPosition& to, int curl,
                     SpiralRoute* scratch, double* radius_out, int* turn_out) {
    const SpiralWallMap* walls = reference ? SpiralWalls(reference) : nullptr;
    if (!walls) {
        return false;
    }
    bool found = false;
    SpiralPlan* plan = FindSpiralPlan(walls->generation, PackBoardPosition(from),
                                      PackBoardPosition(to), curl, &found);
    if (!found) {
        plan->generation = walls->generation;
        plan->from = PackBoardPosition(from);
        plan->to = PackBoardPosition(to);
        plan->curl = curl;
        plan->ok = false;
        const double b = REAT::Attacks::CurveB(curl);
        const double cx = from.x + 0.5;
        const double cy = from.y + 0.5;
        const double tx = to.x + 0.5;
        const double ty = to.y + 0.5;
        const double d = std::sqrt((tx - cx) * (tx - cx) + (ty - cy) * (ty - cy));
        static const double kRadii[] = {3.5, 3.0, 2.5, 2.0, 1.5, 1.0};
        bool tried_whole = false;
        for (double radius : kRadii) {
            if (plan->ok) break;
            if (radius >= d) {
                if (tried_whole) continue;
                tried_whole = true;
            }
            for (int turn = 1; turn >= -1 && !plan->ok; turn -= 2) {
                if (BuildSpiralShape(cx, cy, tx, ty, radius, turn, b, scratch) &&
                    SpiralRouteIsClear(walls, scratch)) {
                    plan->ok = true;
                    plan->radius = radius;
                    plan->turn = turn;
                    LogOnce(&g_logged_spiral_route, kSpiralOwner, "built a golden spiral route");
                }
            }
        }
    }
    *radius_out = plan->radius;
    *turn_out = plan->turn;
    return plan->ok;
}

bool BuildSpiralRoute(void* reference, const BoardPosition& from, const BoardPosition& to, int curl,
                      SpiralRoute* out) {
    double radius = 0.0;
    int turn = 1;
    if (!PlanSpiralRoute(reference, from, to, curl, out, &radius, &turn)) {
        SpiralRouteClear(out);
        return false;
    }
    return BuildSpiralShape(from.x + 0.5, from.y + 0.5, to.x + 0.5, to.y + 0.5, radius, turn,
                            REAT::Attacks::CurveB(curl), out);
}

int SpiralRouteTiles(const SpiralRoute* route, const BoardPosition& skip, std::uint64_t* out,
                     int capacity) {
    int count = 0;
    for (int i = 1; i < route->count && count < capacity; ++i) {
        const double x0 = route->x[i - 1];
        const double y0 = route->y[i - 1];
        const double span = route->s[i] - route->s[i - 1];
        const int steps = static_cast<int>(span / 0.1) + 1;
        for (int j = 1; j <= steps && count < capacity; ++j) {
            const BoardPosition tile = {
                static_cast<int>(std::floor(x0 + (route->x[i] - x0) * j / steps)),
                static_cast<int>(std::floor(y0 + (route->y[i] - y0) * j / steps))};
            if (tile.x == skip.x && tile.y == skip.y) continue;
            const std::uint64_t packed = PackBoardPosition(tile);
            bool seen = false;
            for (int k = count - 1; k >= 0 && !seen; --k) seen = out[k] == packed;
            if (!seen) out[count++] = packed;
        }
    }
    return count;
}

void* SpiralCaster(const void* ability) {
    if (!ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x10, sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void* const*>(static_cast<const char*>(ability) + 0x10);
}

bool SpiralCasterTile(const void* ability, BoardPosition* out) {
    void* tactics = FindCharacterTacticsObject(SpiralCaster(ability));
    return tactics && ReadTacticsPosition(tactics, out);
}

bool BuildStepsRoute(void* reference, const SpiralConfig& config, const BoardPosition& from,
                     const BoardPosition& to, SpiralRoute* out) {
    SpiralRouteClear(out);
    const SpiralWallMap* walls = reference ? SpiralWalls(reference) : nullptr;
    if (!walls || (from.x == to.x && from.y == to.y)) {
        return false;
    }
    const double heading = std::atan2(static_cast<double>(to.y - from.y),
                                      static_cast<double>(to.x - from.x));
    auto blocked = [walls](int x, int y) {
        if (x < 0 || y < 0 || x >= walls->width || y >= walls->height) return 2;
        return walls->wall[y * walls->width + x] ? 1 : 0;
    };
    auto emit = [out](double x, double y) { return SpiralRouteAdd(out, x, y); };
    REAT::Attacks::WalkSteps(config.steps, from.x + 0.5, from.y + 0.5, heading, config.length,
                             static_cast<REAT::Attacks::Walls>(config.walls), blocked, emit);
    return out->count >= 2 && out->length >= 0.5;
}

int CurveKey(const void* ability, const SpiralConfig& config) {
    if (!config.steps_on) {
        return CurveCurl(ability);
    }
    std::uint32_t hash = 2166136261u;
    auto mix = [&hash](const void* data, SIZE_T size) {
        const unsigned char* bytes = static_cast<const unsigned char*>(data);
        for (SIZE_T i = 0; i < size; ++i) hash = (hash ^ bytes[i]) * 16777619u;
    };
    mix(&config.steps.count, sizeof(config.steps.count));
    mix(config.steps.step, sizeof(config.steps.step[0]) * config.steps.count);
    mix(&config.walls, sizeof(config.walls));
    mix(&config.length, sizeof(config.length));
    return static_cast<int>(hash | 0x40000000u);
}

bool BuildCurveRoute(void* ability, const BoardPosition& from, const BoardPosition& to,
                     SpiralRoute* out) {
    void* caster = SpiralCaster(ability);
    const SpiralConfig config = GetSpiralConfig(ability);
    if (config.steps_on) {
        return BuildStepsRoute(caster, config, from, to, out);
    }
    return BuildSpiralRoute(caster, from, to, CurveCurl(ability), out);
}

SpiralRoute g_spiral_scratch_route = {};

volatile LONG g_logged_spiral_blocked = 0;
bool SpiralTargetAllowed(void* ability, std::uint64_t target) {
    if (!AbilityIsSpiral(ability)) {
        return true;
    }
    BoardPosition from;
    BoardPosition to;
    double radius = 0.0;
    int turn = 1;
    const SpiralConfig config = GetSpiralConfig(ability);
    if (config.steps_on) {
        void* caster = SpiralCaster(ability);
        const SpiralWallMap* walls = caster ? SpiralWalls(caster) : nullptr;
        if (!walls || !SpiralCasterTile(ability, &from) || !ReadBoardPosition(target, &to)) {
            return false;
        }
        bool found = false;
        SpiralPlan* plan = FindSpiralPlan(walls->generation, PackBoardPosition(from), target,
                                          CurveKey(ability, config), &found);
        if (!found) {
            plan->generation = walls->generation;
            plan->from = PackBoardPosition(from);
            plan->to = target;
            plan->curl = CurveKey(ability, config);
            plan->ok = BuildStepsRoute(caster, config, from, to, &g_spiral_scratch_route);
        }
        return plan->ok;
    }
    if (SpiralCasterTile(ability, &from) && ReadBoardPosition(target, &to) &&
        PlanSpiralRoute(SpiralCaster(ability), from, to, CurveCurl(ability), &g_spiral_scratch_route,
                        &radius, &turn)) {
        return true;
    }
    LogOnce(&g_logged_spiral_blocked, kSpiralOwner, "a wall or the board edge blocks a spiral");
    return false;
}

struct SpiralPreviewCache {
    unsigned generation;
    std::uint64_t from;
    std::uint64_t to;
    int curl;
    std::uint32_t count;
    std::uint64_t tiles[kSpiralMaxTiles];
};

SpiralPreviewCache g_spiral_preview = {};
volatile LONG g_logged_spiral_preview = 0;
void WriteSpiralPreview(void* ability, std::uint32_t* result, std::uint64_t selected) {
    if (!result || !g_custom_vector_assign || !IsWritableAddress(result, sizeof(std::uint32_t) * 4)) {
        return;
    }
    std::uint32_t path[4] = {kSpiralMaxTiles, 0, 0, 0};
    *reinterpret_cast<std::uint64_t**>(path + 2) = g_spiral_preview.tiles;
    void* caster = SpiralCaster(ability);
    BoardPosition from;
    BoardPosition to;
    const SpiralWallMap* walls = caster ? SpiralWalls(caster) : nullptr;
    if (walls && SpiralCasterTile(ability, &from) && ReadBoardPosition(selected, &to)) {
        const SpiralConfig config = GetSpiralConfig(ability);
        const int curl = CurveKey(ability, config);
        if (g_spiral_preview.generation != walls->generation ||
            g_spiral_preview.from != PackBoardPosition(from) || g_spiral_preview.to != selected ||
            g_spiral_preview.curl != curl) {
            g_spiral_preview.generation = walls->generation;
            g_spiral_preview.from = PackBoardPosition(from);
            g_spiral_preview.to = selected;
            g_spiral_preview.curl = curl;
            g_spiral_preview.count = 0;
            if (BuildCurveRoute(ability, from, to, &g_spiral_scratch_route)) {
                g_spiral_preview.count = static_cast<std::uint32_t>(SpiralRouteTiles(
                    &g_spiral_scratch_route, from, g_spiral_preview.tiles, kSpiralMaxTiles));
                if (config.steps_on && !config.pierce) {
                    for (std::uint32_t i = 0; i < g_spiral_preview.count; ++i) {
                        BoardPosition tile;
                        void* unit = ReadBoardPosition(g_spiral_preview.tiles[i], &tile)
                                         ? FindCharacterAtPosition(caster, tile) : nullptr;
                        if (unit && unit != caster) {
                            g_spiral_preview.count = i + 1;
                            break;
                        }
                    }
                }
                LogOnce(&g_logged_spiral_preview, kSpiralOwner, "showed a spiral aim preview");
            }
        }
        path[1] = g_spiral_preview.count;
    }
    g_custom_vector_assign(result, path);
}

void RewriteSpiralShotRecords(void* ability, std::uint32_t* result, std::uint64_t selected) {
    if (!result || !IsReadableAddress(result, sizeof(std::uint32_t) * 4)) {
        return;
    }
    const std::uint32_t count = result[1];
    std::uint64_t* records = *reinterpret_cast<std::uint64_t**>(result + 2);
    if (count == 0 || count > result[0] || !records ||
        !IsWritableAddress(records, sizeof(std::uint64_t) * 3)) {
        return;
    }
    void* tactics = FindCharacterTacticsObject(SpiralCaster(ability));
    BoardPosition from;
    BoardPosition to;
    if (!tactics || !ReadTacticsPosition(tactics, &from) || !ReadBoardPosition(selected, &to)) {
        return;
    }
    records[1] = PackBoardPosition({to.x - from.x, to.y - from.y});
    records[2] = selected;
    result[1] = 1;
}

struct SpiralSatellitePlan {
    BoardPosition tile;
    void* unit;
    bool self;
    double angle;
};

struct SpiralFlight {
    void* projectile;
    std::uint64_t identity;
    void* ability;
    void* caster;
    void* target;
    BoardPosition target_tile;
    int role;
    int leg;
    bool target_hit;
    bool released;
    bool steps;
    bool pierce;
    double end_at;
    bool boomerang;
    double last_out;
    double turn_at;
    void* landed;
    int satellite_count;
    SpiralSatellitePlan plans[kSpiralMaxSatellites];
    int hit_count;
    void* hits[kSpiralMaxHits];
    ULONGLONG seen;
    SpiralRoute route;
};

SpiralFlight g_spiral_flights[kSpiralMaxFlights] = {};

struct SpiralHitContext {
    bool active;
    bool satellite;
    void* caster;
    int amount;
    void* landed;
};

SpiralHitContext g_spiral_hit = {};

bool SpiralHitDamage(void* character, int* amount) {
    if (!g_spiral_hit.active || !character || character == g_spiral_hit.caster) {
        return false;
    }
    g_spiral_hit.landed = character;
    if (g_spiral_hit.amount < 0) {
        return false;
    }
    *amount = g_spiral_hit.amount;
    return true;
}

SpiralFlight* FindSpiralFlight(void* projectile) {
    if (!IsReadableAddress(static_cast<char*>(projectile) + kProjectileBounceIdentityOffset,
                           sizeof(std::uint64_t))) {
        return nullptr;
    }
    const std::uint64_t identity = *reinterpret_cast<const std::uint64_t*>(
        static_cast<const char*>(projectile) + kProjectileBounceIdentityOffset);
    for (SpiralFlight& flight : g_spiral_flights) {
        if (flight.projectile == projectile && flight.identity == identity) {
            return &flight;
        }
    }
    return nullptr;
}

SpiralFlight* NewSpiralFlight(void* projectile) {
    SpiralFlight* slot = nullptr;
    for (SpiralFlight& flight : g_spiral_flights) {
        if (!flight.projectile) {
            slot = &flight;
            break;
        }
        if (!slot || flight.seen < slot->seen) {
            slot = &flight;
        }
    }
    slot->projectile = projectile;
    slot->identity = *reinterpret_cast<const std::uint64_t*>(
        static_cast<const char*>(projectile) + kProjectileBounceIdentityOffset);
    slot->leg = 0;
    slot->target_hit = false;
    slot->released = false;
    slot->steps = false;
    slot->pierce = true;
    slot->end_at = 0.0;
    slot->boomerang = true;
    slot->last_out = 0.0;
    slot->turn_at = 0.0;
    slot->landed = nullptr;
    slot->satellite_count = 0;
    slot->hit_count = 0;
    slot->seen = GetTickCount64();
    SpiralRouteClear(&slot->route);
    return slot;
}

bool SpiralAlreadyHit(SpiralFlight* flight, void* unit) {
    for (int i = 0; i < flight->hit_count; ++i) {
        if (flight->hits[i] == unit) return true;
    }
    return false;
}

void SpiralRememberHit(SpiralFlight* flight, void* unit) {
    if (unit && !SpiralAlreadyHit(flight, unit) && flight->hit_count < kSpiralMaxHits) {
        flight->hits[flight->hit_count++] = unit;
    }
}

bool SpiralUnitIsAlive(void* unit) {
    const char* p = static_cast<const char*>(unit);
    return unit && IsReadableAddress(p + kCharacterCurrentHealthOffset, sizeof(int)) &&
           *reinterpret_cast<const int*>(p + kCharacterCurrentHealthOffset) > 0;
}

bool SpiralUnitCanBeLockedOn(void* unit) {
    const char* p = static_cast<const char*>(unit);
    return SpiralUnitIsAlive(unit) && IsReadableAddress(p + kCharacterBounceExcludedOffset, 2) &&
           p[kCharacterBounceExcludedOffset] == 0 &&
           p[kCharacterStaticOffset] == 0;
}

void PlanSpiralSatellites(SpiralFlight* ball, const SpiralConfig& config) {
    ball->satellite_count = 0;
    int width = 0;
    int height = 0;
    const int wanted = config.satellites;
    if (wanted <= 0 || !ReadTacticsGridSize(ball->caster, &width, &height)) {
        return;
    }
    constexpr int kMaxCandidates = 64;
    void* units[kMaxCandidates] = {};
    BoardPosition tiles[kMaxCandidates] = {};
    int distances[kMaxCandidates] = {};
    int found = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width && found < kMaxCandidates; ++x) {
            void* unit = FindCharacterAtPosition(ball->caster, {x, y});
            if (!unit || unit == ball->caster || unit == ball->target ||
                !SpiralUnitCanBeLockedOn(unit)) {
                continue;
            }
            bool duplicate = false;
            for (int i = 0; i < found && !duplicate; ++i) duplicate = units[i] == unit;
            if (duplicate) continue;
            BoardPosition at = {x, y};
            void* tactics = FindCharacterTacticsObject(unit);
            if (tactics) ReadTacticsPosition(tactics, &at);
            const int dx = at.x - ball->target_tile.x;
            const int dy = at.y - ball->target_tile.y;
            const int distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            if (config.satellite_range > 0 && distance > config.satellite_range) continue;
            units[found] = unit;
            tiles[found] = at;
            distances[found] = distance;
            ++found;
        }
    }
    for (int n = 0; n < wanted && n < kSpiralMaxSatellites; ++n) {
        int best = -1;
        for (int i = 0; i < found; ++i) {
            if (units[i] && (best < 0 || distances[i] < distances[best])) best = i;
        }
        SpiralSatellitePlan& plan = ball->plans[ball->satellite_count++];
        plan.angle = 2.0 * kSpiralPi * n / wanted;
        if (best >= 0) {
            plan.tile = tiles[best];
            plan.unit = units[best];
            plan.self = false;
            units[best] = nullptr;
        } else {
            plan.tile = ball->target_tile;
            plan.unit = ball->target;
            plan.self = true;
        }
    }
}

void BuildSatelliteRoute(const SpiralSatellitePlan& plan, const BoardPosition& from,
                         SpiralRoute* out) {
    const double fx = from.x + 0.5;
    const double fy = from.y + 0.5;
    SpiralRouteClear(out);
    SpiralRouteAdd(out, fx, fy);
    if (plan.self) {
        const double vx = fx + 1.6 * std::cos(plan.angle);
        const double vy = fy + 1.6 * std::sin(plan.angle);
        AddGoldenArc(out, fx, fy, vx, vy, 1);
        AddGoldenArc(out, vx, vy, fx, fy, 1);
        return;
    }
    AddGoldenArc(out, fx, fy, plan.tile.x + 0.5, plan.tile.y + 0.5, 1);
}

void WriteProjectileDouble(void* projectile, int offset, double value) {
    *reinterpret_cast<double*>(static_cast<char*>(projectile) + offset) = value;
}

double ReadProjectileDouble(const void* projectile, int offset) {
    return *reinterpret_cast<const double*>(static_cast<const char*>(projectile) + offset);
}

volatile LONG g_logged_spiral_ball = 0;
volatile LONG g_logged_spiral_ball_fail = 0;
SpiralFlight* StartSpiralBall(void* projectile, void* ability) {
    const char* p = static_cast<const char*>(projectile);
    BoardPosition from;
    BoardPosition dest;
    ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(p + kProjDestTileOffset), &dest);
    void* caster = SpiralCaster(ability);
    SpiralFlight* flight = NewSpiralFlight(projectile);
    if (!caster || !SpiralCasterTile(ability, &from) ||
        !BuildCurveRoute(ability, from, dest, &flight->route)) {
        flight->projectile = nullptr;
        LogOnce(&g_logged_spiral_ball_fail, kSpiralOwner,
                "a spiral projectile had no route; it flies straight");
        return nullptr;
    }
    flight->ability = ability;
    flight->caster = caster;
    flight->role = 1;
    flight->end_at = flight->route.length;
    flight->boomerang = p[kProjOutboundOffset] != 0;
    const SpiralConfig config = GetSpiralConfig(ability);
    if (config.steps_on) {
        double ex = 0.0;
        double ey = 0.0;
        SpiralRouteAt(&flight->route, flight->route.length, &ex, &ey);
        dest = {static_cast<int>(std::floor(ex)), static_cast<int>(std::floor(ey))};
        *reinterpret_cast<std::uint64_t*>(static_cast<char*>(projectile) + kProjDestTileOffset) =
            PackBoardPosition(dest);
        static_cast<char*>(projectile)[kProjPiercingOffset] = 1;
        flight->steps = true;
        flight->pierce = config.pierce;
    }
    flight->target_tile = dest;
    flight->target = flight->steps ? nullptr : FindCharacterAtPosition(caster, dest);
    SpiralRememberHit(flight, caster);
    PlanSpiralSatellites(flight, config);
    WriteProjectileDouble(projectile, kProjTotalOffset, flight->route.length);
    if (g_log && InterlockedCompareExchange(&g_logged_spiral_ball, 1, 0) == 0) {
        char message[224];
        message[0] = 0;
        SIZE_T at = AppendText(message, 0, sizeof(message), "spiral ball out: route x100=");
        at = AppendHex(message, at, sizeof(message),
                       static_cast<std::uint64_t>(flight->route.length * 100.0));
        at = AppendText(message, at, sizeof(message), " satellites=");
        at = AppendHex(message, at, sizeof(message), static_cast<std::uint64_t>(flight->satellite_count));
        at = AppendText(message, at, sizeof(message), " outbound=");
        at = AppendHex(message, at, sizeof(message), static_cast<unsigned char>(p[kProjOutboundOffset]));
        at = AppendText(message, at, sizeof(message), " piercing=");
        AppendHex(message, at, sizeof(message), static_cast<unsigned char>(p[kProjPiercingOffset]));
        Log(kSpiralOwner, message);
    }
    return flight;
}

volatile LONG g_logged_spiral_satellites = 0;
void ReleaseSpiralSatellites(void* projectile, SpiralFlight* ball) {
    const SpiralConfig config = GetSpiralConfig(ball->ability);
    if (ball->satellite_count <= 0 || !g_projectile_bounce) {
        return;
    }
    char* name = static_cast<char*>(projectile) + kProjNameOffset;
    unsigned char saved[32];
    const SIZE_T length = StringLength(config.satellite_clip);
    const bool swap = length > 0 && length <= 15;
    if (swap) {
        MemoryCopyBytes(saved, name, sizeof(saved));
        MemoryZeroBytes(name, 16);
        MemoryCopyBytes(name, config.satellite_clip, length);
        *reinterpret_cast<std::uint64_t*>(name + 0x10) = length;
        *reinterpret_cast<std::uint64_t*>(name + 0x18) = 15;
    }
    int sent = 0;
    for (int i = 0; i < ball->satellite_count; ++i) {
        const SpiralSatellitePlan& plan = ball->plans[i];
        void* satellite = g_projectile_bounce(projectile, PackBoardPosition(plan.tile));
        if (!satellite || !IsWritableAddress(static_cast<char*>(satellite) + kProjStartXOffset,
                                             kProjPiercingOffset - kProjStartXOffset + 1)) {
            continue;
        }
        SpiralFlight* flight = NewSpiralFlight(satellite);
        flight->ability = ball->ability;
        flight->caster = ball->caster;
        flight->role = 2;
        flight->target = plan.unit;
        flight->target_tile = plan.tile;
        BuildSatelliteRoute(plan, ball->target_tile, &flight->route);
        char* s = static_cast<char*>(satellite);
        s[kProjOutboundOffset] = 0;
        s[kProjPiercingOffset] = 0;
        WriteProjectileDouble(satellite, kProjTotalOffset, flight->route.length);
        ++sent;
    }
    if (swap) {
        MemoryCopyBytes(name, saved, sizeof(saved));
    }
    if (sent) {
        LogOnce(&g_logged_spiral_satellites, kSpiralOwner, "sent spiral satellites out of the target");
    }
}

volatile LONG g_logged_spiral_return = 0;
void BeginSpiralReturn(void* projectile, SpiralFlight* flight) {
    flight->leg = 1;
    flight->turn_at = flight->last_out < flight->end_at ? flight->last_out : flight->end_at;
    if (flight->turn_at < 0.5) flight->turn_at = flight->end_at;
    SpiralRememberHit(flight, flight->target);
    WriteProjectileDouble(projectile, kProjTotalOffset, flight->turn_at);
    LogOnce(&g_logged_spiral_return, kSpiralOwner, "spiral ball on its way back");
}

void SpiralFlightPosition(const SpiralFlight* flight, double traveled, double* x, double* y) {
    if (flight->role == 1 && flight->leg == 1) {
        SpiralRouteAt(&flight->route, flight->turn_at - traveled, x, y);
        return;
    }
    if (flight->role == 1 && traveled > flight->end_at) traveled = flight->end_at;
    SpiralRouteAt(&flight->route, traveled, x, y);
}

volatile LONG g_logged_steps_stop = 0;
bool SpiralAllowHit(SpiralFlight* flight, const BoardPosition& tile, int* amount) {
    void* unit = FindCharacterAtPosition(flight->caster, tile);
    const SpiralConfig config = GetSpiralConfig(flight->ability);
    if (!unit) return config.path_damage != 0;
    if (SpiralAlreadyHit(flight, unit)) return false;
    if (flight->steps) {
        if (config.path_damage == 0) return false;
        SpiralRememberHit(flight, unit);
        *amount = config.path_damage;
        if (!flight->pierce && flight->leg == 0) {
            flight->end_at = flight->last_out;
            WriteProjectileDouble(flight->projectile, kProjTotalOffset, flight->end_at);
            *reinterpret_cast<std::uint64_t*>(static_cast<char*>(flight->projectile) +
                                              kProjDestTileOffset) = PackBoardPosition(tile);
            LogOnce(&g_logged_steps_stop, kSpiralOwner, "a curve_steps shot stopped on the first unit");
        }
        return true;
    }
    if (unit == flight->target) {
        SpiralRememberHit(flight, unit);
        flight->target_hit = true;
        *amount = -1;
        return true;
    }
    if (config.path_damage == 0) return false;
    SpiralRememberHit(flight, unit);
    *amount = config.path_damage;
    return true;
}

bool SpiralBeforeProjectileUpdate(void* projectile) {
    if (!projectile ||
        !IsReadableAddress(static_cast<char*>(projectile) + kProjectileAbilityOffset, sizeof(void*))) {
        return false;
    }
    void* ability = *reinterpret_cast<void**>(static_cast<char*>(projectile) + kProjectileAbilityOffset);
    if (!AbilityIsSpiral(ability) ||
        !IsWritableAddress(static_cast<char*>(projectile) + kProjStartXOffset,
                           kProjPiercingOffset - kProjStartXOffset + 1)) {
        return false;
    }
    SpiralFlight* flight = FindSpiralFlight(projectile);
    if (!flight) {
        flight = StartSpiralBall(projectile, ability);
        if (!flight) return false;
    }
    flight->seen = GetTickCount64();
    char* p = static_cast<char*>(projectile);
    const double traveled = ReadProjectileDouble(projectile, kProjTraveledOffset);
    if (flight->role == 1) {
        if (flight->leg == 0 && flight->boomerang && p[kProjOutboundOffset] == 0) {
            BeginSpiralReturn(projectile, flight);
        } else if (flight->leg == 0) {
            flight->last_out = traveled;
        }
    }
    double x = 0.0;
    double y = 0.0;
    SpiralFlightPosition(flight, ReadProjectileDouble(projectile, kProjTraveledOffset), &x, &y);
    WriteProjectileDouble(projectile, kProjStartXOffset, x);
    WriteProjectileDouble(projectile, kProjEndXOffset, x);
    WriteProjectileDouble(projectile, kProjStartZOffset, y);
    WriteProjectileDouble(projectile, kProjEndZOffset, y);
    if (flight->role == 2) {
        g_spiral_hit = {true, true, flight->caster, GetSpiralConfig(ability).satellite_damage, nullptr};
        return true;
    }
    g_spiral_hit = {true, false, flight->caster, -1, nullptr};
    const BoardPosition tile = {static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y))};
    int* last = reinterpret_cast<int*>(p + kProjLastTileOffset);
    if (tile.x != last[0] || tile.y != last[1]) {
        int amount = -1;
        if (SpiralAllowHit(flight, tile, &amount)) {
            g_spiral_hit.amount = amount;
        } else {
            last[0] = tile.x;
            last[1] = tile.y;
        }
    }
    return true;
}

void SpiralAfterProjectileUpdate(void* projectile) {
    void* landed = g_spiral_hit.landed;
    g_spiral_hit = {};
    SpiralFlight* flight = FindSpiralFlight(projectile);
    if (!flight) return;
    const char* p = static_cast<const char*>(projectile);
    if (flight->role == 1 && flight->leg == 0 && !flight->released &&
        (flight->target_hit ||
         ReadProjectileDouble(projectile, kProjTraveledOffset) >= flight->end_at)) {
        flight->released = true;
        ReleaseSpiralSatellites(projectile, flight);
    }
    if (flight->role == 1 && landed && landed == flight->target && !flight->landed) {
        flight->landed = landed;
        const SpiralConfig config = GetSpiralConfig(flight->ability);
        if (config.target_status[0] && SpiralUnitIsAlive(landed)) {
            DispatchStatusThroughChain(landed, config.target_status, config.target_stacks,
                                       flight->caster);
        }
    }
    if (flight->role == 2 && landed && !flight->landed) {
        flight->landed = landed;
        const SpiralConfig config = GetSpiralConfig(flight->ability);
        if (config.satellite_status[0] && SpiralUnitIsAlive(landed)) {
            DispatchStatusThroughChain(landed, config.satellite_status, config.satellite_stacks,
                                       flight->caster);
        }
    }
    if (IsReadableAddress(p + kProjDoneOffset, sizeof(int)) &&
        *reinterpret_cast<const int*>(p + kProjDoneOffset) != 0) {
        flight->projectile = nullptr;
    }
}
