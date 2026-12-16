constexpr const char* kRicochetOwner = "ClassGimmicks.Ricochet";
constexpr int kRicochetMaxBounces = 4;
constexpr int kRicochetDefaultBounces = 4;
constexpr int kRicochetMaxPathTiles = kRicochetMaxBounces + 1;

struct RicochetAoeProviderState {
    void** original_vtable;
    AbilityAoeProviderFn original;
    void** vtable;
};
RicochetAoeProviderState g_ricochet_aoe_provider_states[16] = {};
volatile LONG g_logged_ricochet_provider_full = 0;
StraightshotPathBuildFn g_original_straightshot_path_build = nullptr;
ProjectileUpdateFn g_original_projectile_update = nullptr;
AbilityApplyAtTileFn g_ability_apply_at_tile = nullptr;
volatile LONG g_logged_ricochet_hook = 0;
volatile LONG g_logged_ricochet_preview = 0;
volatile LONG g_logged_ricochet_preview_failure = 0;
volatile LONG g_logged_ricochet_advance = 0;
void* g_ricochet_chaining_projectile = nullptr;
void* g_ricochet_damage_ability = nullptr;
std::uint64_t g_ricochet_damage_selected = 0;
int g_ricochet_damage_bonus = 0;
void* g_ricochet_damage_caster = nullptr;
constexpr const char* kRicochetEdgeTag = "ricochet_edge";
constexpr int kRicochetObjectCacheSize = 128;

int UnitDataHasTag(void* unit, const char* tag);

struct RicochetEdgeObjectCacheEntry {
    const void* object;
    const void* character;
    const void* data;
    const void* cat_data;
    unsigned char layer;
    unsigned char is_static;
    bool flagged;
};

RicochetEdgeObjectCacheEntry g_ricochet_edge_object_cache[
    kRicochetObjectCacheSize] = {};
int g_ricochet_edge_object_cache_next = 0;

bool CatDataHasRicochetEdgeTag(const void* cat_data) {
    return CatDataHasLiteralTag(cat_data, kRicochetEdgeTag);
}

bool ObjectHasRicochetEdgeTag(const void* object) {
    if (!object ||
        !IsReadableAddress(static_cast<const char*>(object) +
                               kTacticsObjectTypeOffset,
                           1)) {
        return false;
    }
    const unsigned char layer = *reinterpret_cast<const unsigned char*>(
        static_cast<const char*>(object) + kTacticsObjectTypeOffset);
    if (layer == kTacticsLayerCharacters) {
        return false;
    }

    void* character = nullptr;
    if (IsReadableAddress(static_cast<const char*>(object) +
                              kTacticsObjectCharacterOffset,
                          sizeof(void*))) {
        character = *reinterpret_cast<void* const*>(
            static_cast<const char*>(object) + kTacticsObjectCharacterOffset);
    }
    const void* data = nullptr;
    unsigned char is_static = 0;
    if (character) {
        if (IsReadableAddress(static_cast<const char*>(character) +
                                  kStrictTagUnitDataOffset,
                              sizeof(void*))) {
            data = *reinterpret_cast<const void* const*>(
                static_cast<const char*>(character) + kStrictTagUnitDataOffset);
        }
        if (IsReadableAddress(static_cast<const char*>(character) +
                                  kCharacterStaticOffset,
                              1)) {
            is_static = *reinterpret_cast<const unsigned char*>(
                static_cast<const char*>(character) + kCharacterStaticOffset);
        }
    }

    const void* cat_data = nullptr;
    if (IsReadableAddress(static_cast<const char*>(object) +
                              kTacticsObjectCatDataOffset,
                          sizeof(void*))) {
        cat_data = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(object) + kTacticsObjectCatDataOffset);
    }

    for (int i = 0; i < kRicochetObjectCacheSize; ++i) {
        const RicochetEdgeObjectCacheEntry& entry =
            g_ricochet_edge_object_cache[i];
        if (entry.object == object && entry.character == character &&
            entry.data == data && entry.cat_data == cat_data &&
            entry.layer == layer && entry.is_static == is_static) {
            return entry.flagged;
        }
    }

    const bool flagged =
        (layer == kTacticsLayerAll && is_static != 0) ||
        (character && UnitDataHasTag(character, kRicochetEdgeTag) == 1) ||
        CatDataHasRicochetEdgeTag(cat_data);
    RicochetEdgeObjectCacheEntry& slot =
        g_ricochet_edge_object_cache[g_ricochet_edge_object_cache_next];
    slot = {object, character, data, cat_data, layer, is_static, flagged};
    g_ricochet_edge_object_cache_next =
        (g_ricochet_edge_object_cache_next + 1) % kRicochetObjectCacheSize;
    return flagged;
}

bool CellHasRicochetEdgeObject(const void* grid, int width, int height, int x,
                               int y) {
    if (!grid || x < 0 || y < 0 || x >= width || y >= height ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset,
                           sizeof(void*))) {
        return false;
    }
    const void* cells = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells) return false;
    const auto* cell = static_cast<const char*>(cells) +
                       (y * width + x) * kGridCellStride;
    if (!IsReadableAddress(cell, kGridCellStride)) {
        return false;
    }
    const void** objects = *reinterpret_cast<const void***>(
        const_cast<char*>(cell) + kGridCellObjectsOffset);
    const std::uint32_t object_count = *reinterpret_cast<const std::uint32_t*>(
        cell + kGridCellObjectCountOffset);
    if (!objects || object_count == 0 || object_count > 128 ||
        !IsReadableAddress(objects, object_count * sizeof(void*))) {
        return false;
    }
    for (std::uint32_t i = 0; i < object_count; ++i) {
        const void* object = objects[i];
        if (ObjectHasRicochetEdgeTag(object)) {
            return true;
        }
    }
    return false;
}

struct RicochetObjectCollision {
    bool found;
    double distance;
    bool hits_x;
    bool hits_y;
};

RicochetObjectCollision FindNearestInanimateCollision(
    const void* grid, int width, int height, const BoardPosition& source,
    double position_x, double position_y, double direction_x,
    double direction_y, signed char* edge_tiles) {
    RicochetObjectCollision nearest = {false, 1.0e30, false, false};
    constexpr double kCollisionEpsilon = 1.0e-6;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (x == source.x && y == source.y) {
                continue;
            }

            const double left = static_cast<double>(x);
            const double right = left + 1.0;
            const double top = static_cast<double>(y);
            const double bottom = top + 1.0;
            double entry_x = -1.0e30;
            double exit_x = 1.0e30;
            double entry_y = -1.0e30;
            double exit_y = 1.0e30;
            if (direction_x > 0.0) {
                entry_x = (left - position_x) / direction_x;
                exit_x = (right - position_x) / direction_x;
            } else if (direction_x < 0.0) {
                entry_x = (right - position_x) / direction_x;
                exit_x = (left - position_x) / direction_x;
            } else if (position_x < left || position_x > right) {
                continue;
            }
            if (direction_y > 0.0) {
                entry_y = (top - position_y) / direction_y;
                exit_y = (bottom - position_y) / direction_y;
            } else if (direction_y < 0.0) {
                entry_y = (bottom - position_y) / direction_y;
                exit_y = (top - position_y) / direction_y;
            } else if (position_y < top || position_y > bottom) {
                continue;
            }

            const double entry = entry_x > entry_y ? entry_x : entry_y;
            const double exit = exit_x < exit_y ? exit_x : exit_y;
            if (entry <= kCollisionEpsilon || entry >= exit ||
                entry >= nearest.distance) {
                continue;
            }
            signed char& edge = edge_tiles[y * width + x];
            if (edge < 0) {
                edge = CellHasRicochetEdgeObject(grid, width, height, x, y) ? 1 : 0;
            }
            if (!edge) continue;
            nearest = {true, entry,
                       direction_x != 0.0 &&
                           entry_x >= entry_y - kCollisionEpsilon,
                       direction_y != 0.0 &&
                           entry_y >= entry_x - kCollisionEpsilon};
        }
    }
    return nearest;
}

bool AbilityIsRicochet(const void* ability) {
    return ability && AbilityKeywords(ability)->ricochet;
}

int RicochetSegmentSteps(const BoardPosition& from, const BoardPosition& to) {
    const int absolute_x = to.x > from.x ? to.x - from.x : from.x - to.x;
    const int absolute_y = to.y > from.y ? to.y - from.y : from.y - to.y;
    return absolute_x > absolute_y ? absolute_x : absolute_y;
}

BoardPosition RicochetSegmentTile(const BoardPosition& from, const BoardPosition& to, int step,
                                  int steps) {
    const int delta_x = to.x - from.x;
    const int delta_y = to.y - from.y;
    const int absolute_x = delta_x < 0 ? -delta_x : delta_x;
    const int absolute_y = delta_y < 0 ? -delta_y : delta_y;
    return {from.x + (delta_x < 0 ? -(absolute_x * step / steps) : absolute_x * step / steps),
            from.y + (delta_y < 0 ? -(absolute_y * step / steps) : absolute_y * step / steps)};
}

bool ReadRicochetCasterTile(void* ability, void** caster, BoardPosition* tile) {
    *caster = AbilityCaster(ability);
    void* tactics = FindCharacterTacticsObject(*caster);
    return tactics && ReadTacticsPosition(tactics, tile);
}

bool InstallRicochetAoeProviderVtable(void* ability);

bool EnableRicochetPreview(void* ability) {
    if (!ability ||
        (!AbilityIsRicochet(ability) && !AbilityIsShotgun(ability) && !AbilityIsSpiral(ability)) ||
        !InstallRicochetAoeProviderVtable(ability) ||
        !IsWritableAddress(static_cast<void*>(static_cast<char*>(ability) + 0x16F),
                           sizeof(unsigned char))) {
        return false;
    }
    *reinterpret_cast<unsigned char*>(static_cast<char*>(ability) + 0x16F) = 1;
    return true;
}

struct RicochetConfig {
    int bounces;
    int angle_step;
    bool edges;
    bool objects;
    int damage_change;
    bool stop_on_hit;
    int length_base;
    int length_per;
    char length_status[64];
};

struct RicochetConfigState {
    const void* definition;
    RicochetConfig config;
    FormulaSet formulas;
};

RicochetConfigState g_ricochet_config_states[32] = {};

#include "../reat/ricochet_config.inl"

RicochetConfig GetRicochetConfig(void* ability) {
    RicochetConfig defaults = {kRicochetDefaultBounces, 0, true, true, 0,
                               false};
    if (!ability) {
        return defaults;
    }
    const void* definition = AbilityDefinitionKey(ability);
    if (!definition) {
        return defaults;
    }
    for (const RicochetConfigState& state : g_ricochet_config_states) {
        if (state.definition == definition) {
            RicochetConfig config = state.config;
            ApplyFormulas(ability, state.formulas, &config);
            return config;
        }
    }

    RicochetConfig config = defaults;
    FormulaSet formulas = {};
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                          sizeof(void*))) {
        const void* gon = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(ability) + 0x28);
        FormulaScope scope(&config, sizeof(config), &formulas);
        REAT::Attacks::ReadRicochet(gon, config);
    }

    for (RicochetConfigState& state : g_ricochet_config_states) {
        if (!state.definition) {
            state.definition = definition;
            state.config = config;
            state.formulas = formulas;
            break;
        }
    }
    ApplyFormulas(ability, formulas, &config);
    return config;
}

bool BuildRicochetWaypointsRaw(void* ability, std::uint64_t selected,
                               std::uint64_t* output,
                               std::uint32_t* output_count,
                               BoardPosition* motion_vector) {
    if (!ability || !output || !output_count ||
        !AbilityIsRicochet(ability)) {
        return false;
    }
    *output_count = 0;

    void* tactics = FindCharacterTacticsObject(AbilityCaster(ability));
    BoardPosition source;
    BoardPosition target;
    if (!tactics || !ReadTacticsPosition(tactics, &source) ||
        !ReadBoardPosition(selected, &target)) {
        return false;
    }
    const RicochetConfig config = GetRicochetConfig(ability);

    void* grid = nullptr;
    if (IsReadableAddress(static_cast<const char*>(tactics) +
                              kTacticsObjectGridOffset,
                          sizeof(void*))) {
        grid = *reinterpret_cast<void**>(static_cast<char*>(tactics) +
                                         kTacticsObjectGridOffset);
    }
    if (!grid && IsReadableAddress(static_cast<const char*>(ability) + 0x20,
                                   sizeof(void*))) {
        grid = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x20);
    }
    if (!grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridWidthOffset,
                           sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridHeightOffset,
                           sizeof(int))) {
        return false;
    }
    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    if (width <= 0 || width > 64 || height <= 0 || height > 64) {
        return false;
    }

    int step_x = target.x > source.x ? 1 : target.x < source.x ? -1 : 0;
    int step_y = target.y > source.y ? 1 : target.y < source.y ? -1 : 0;
    if (step_x == 0 && step_y == 0 &&
        !ReadTacticsObjectFacingVector(tactics, &step_x, &step_y)) {
        return false;
    }
    int aim_x = target.x - source.x;
    int aim_y = target.y - source.y;
    bool snapped_to_step = false;
    double snapped_x = 0.0;
    double snapped_y = 0.0;
    if (config.angle_step == 45) {
        const int absolute_x = aim_x < 0 ? -aim_x : aim_x;
        const int absolute_y = aim_y < 0 ? -aim_y : aim_y;
        if (absolute_x > absolute_y * 2) {
            aim_y = 0;
        } else if (absolute_y > absolute_x * 2) {
            aim_x = 0;
        } else {
            aim_x = aim_x < 0 ? -1 : aim_x > 0 ? 1 : 0;
            aim_y = aim_y < 0 ? -1 : aim_y > 0 ? 1 : 0;
        }
    } else if (config.angle_step > 0 && (aim_x != 0 || aim_y != 0)) {
        constexpr double kPi = 3.14159265358979323846;
        const double step = static_cast<double>(config.angle_step);
        const double degrees = std::atan2(static_cast<double>(aim_y),
                                          static_cast<double>(aim_x)) *
                               180.0 / kPi;
        const double snapped = std::floor(degrees / step + 0.5) * step;
        snapped_x = std::cos(snapped * kPi / 180.0);
        snapped_y = std::sin(snapped * kPi / 180.0);
        if (std::fabs(snapped_x) < 1.0e-9) snapped_x = 0.0;
        if (std::fabs(snapped_y) < 1.0e-9) snapped_y = 0.0;
        snapped_to_step = true;
        const double abs_x = std::fabs(snapped_x);
        const double abs_y = std::fabs(snapped_y);
        if (abs_x == 0.0 || abs_y == 0.0 || std::fabs(abs_x - abs_y) < 1.0e-9) {
            aim_x = snapped_x < 0.0 ? -1 : snapped_x > 0.0 ? 1 : 0;
            aim_y = snapped_y < 0.0 ? -1 : snapped_y > 0.0 ? 1 : 0;
        } else {
            aim_x = static_cast<int>(std::floor(snapped_x * 20.0 + 0.5));
            aim_y = static_cast<int>(std::floor(snapped_y * 20.0 + 0.5));
        }
    }
    double direction_x = snapped_to_step ? snapped_x
                                         : static_cast<double>(aim_x);
    double direction_y = snapped_to_step ? snapped_y
                                         : static_cast<double>(aim_y);
    if (direction_x == 0.0 && direction_y == 0.0) {
        direction_x = static_cast<double>(step_x);
        direction_y = static_cast<double>(step_y);
        aim_x = step_x;
        aim_y = step_y;
    }
    if (direction_x == 0.0 && direction_y == 0.0) {
        return false;
    }
    if (motion_vector) {
        *motion_vector = {aim_x, aim_y};
        if (motion_vector->x == 0 && motion_vector->y == 0) {
            *motion_vector = {step_x, step_y};
        }
    }

    double position_x = static_cast<double>(source.x) + 0.5;
    double position_y = static_cast<double>(source.y) + 0.5;
    signed char edge_tiles[64 * 64];
    std::memset(edge_tiles, -1, static_cast<SIZE_T>(width) * height);
    int bounces = 0;
    while (*output_count < static_cast<std::uint32_t>(config.bounces + 1) &&
           *output_count < kRicochetMaxPathTiles) {
        double distance_x = 1.0e30;
        double distance_y = 1.0e30;
        if (direction_x > 0.0) {
            distance_x = (static_cast<double>(width) - position_x) / direction_x;
        } else if (direction_x < 0.0) {
            distance_x = (0.0 - position_x) / direction_x;
        }
        if (direction_y > 0.0) {
            distance_y = (static_cast<double>(height) - position_y) / direction_y;
        } else if (direction_y < 0.0) {
            distance_y = (0.0 - position_y) / direction_y;
        }
        double distance = distance_x < distance_y ? distance_x : distance_y;
        if (distance <= 0.0 || distance >= 1.0e30) {
            return *output_count != 0;
        }

        bool hits_x = distance_x <= distance_y;
        bool hits_y = distance_y <= distance_x;
        const RicochetObjectCollision object_collision =
            config.objects
                ? FindNearestInanimateCollision(grid, width, height, source,
                                                position_x, position_y,
                                                direction_x, direction_y,
                                                edge_tiles)
                : RicochetObjectCollision{false, 1.0e30, false, false};
        const bool hits_object = object_collision.found &&
                                 object_collision.distance < distance;
        if (hits_object) {
            distance = object_collision.distance;
            hits_x = object_collision.hits_x;
            hits_y = object_collision.hits_y;
        }

        double hit_x = position_x + direction_x * distance;
        double hit_y = position_y + direction_y * distance;
        if (hits_object) {
            hit_x -= direction_x * 1.0e-6;
            hit_y -= direction_y * 1.0e-6;
        }
        BoardPosition endpoint = {
            static_cast<int>(hit_x), static_cast<int>(hit_y)};
        if (endpoint.x < 0) endpoint.x = 0;
        if (endpoint.x >= width) endpoint.x = width - 1;
        if (endpoint.y < 0) endpoint.y = 0;
        if (endpoint.y >= height) endpoint.y = height - 1;
        if (!hits_object && hits_x) {
            endpoint.x = direction_x > 0.0 ? width - 1 : 0;
        }
        if (!hits_object && hits_y) {
            endpoint.y = direction_y > 0.0 ? height - 1 : 0;
        }
        output[(*output_count)++] = PackBoardPosition(endpoint);
        if (bounces >= config.bounces) {
            break;
        }
        if (!hits_object && !config.edges) {
            break;
        }

        position_x += direction_x * distance;
        position_y += direction_y * distance;
        if (config.angle_step > 0 && config.angle_step < 90 &&
            hits_x != hits_y &&
            ((direction_x == 0.0) != (direction_y == 0.0))) {
            double along = 1.0;
            double across = 1.0;
            if (config.angle_step != 45) {
                constexpr double kPi = 3.14159265358979323846;
                const double radians =
                    static_cast<double>(config.angle_step) * kPi / 180.0;
                along = std::cos(radians);
                across = std::sin(radians);
            }
            if (hits_x) {
                direction_x = direction_x > 0.0 ? -along : along;
                direction_y = position_y < static_cast<double>(height) * 0.5
                                  ? across
                                  : -across;
            } else {
                direction_y = direction_y > 0.0 ? -along : along;
                direction_x = position_x < static_cast<double>(width) * 0.5
                                  ? across
                                  : -across;
            }
        } else {
            if (hits_x) direction_x = -direction_x;
            if (hits_y) direction_y = -direction_y;
        }
        ++bounces;
    }
    return *output_count != 0;
}

bool BuildRicochetWaypointsStopCut(void* ability, std::uint64_t selected,
                                   std::uint64_t* output,
                                   std::uint32_t* output_count,
                                   BoardPosition* motion_vector) {
    if (!BuildRicochetWaypointsRaw(ability, selected, output, output_count,
                                   motion_vector)) {
        return false;
    }
    const RicochetConfig config = GetRicochetConfig(ability);
    if (!config.stop_on_hit || !g_vanilla_character_is_enemy) {
        return true;
    }
    void* caster = nullptr;
    BoardPosition segment_start;
    if (!ReadRicochetCasterTile(ability, &caster, &segment_start)) {
        return true;
    }
    for (std::uint32_t i = 0; i < *output_count; ++i) {
        BoardPosition endpoint;
        if (!ReadBoardPosition(output[i], &endpoint)) {
            return true;
        }
        const int steps = RicochetSegmentSteps(segment_start, endpoint);
        for (int step = 1; step <= steps; ++step) {
            const BoardPosition tile = RicochetSegmentTile(segment_start, endpoint, step, steps);
            void* occupant = FindCharacterAtPosition(caster, tile);
            if (occupant && occupant != caster &&
                g_vanilla_character_is_enemy(caster, occupant, 0)) {
                output[i] = PackBoardPosition(tile);
                *output_count = i + 1;
                return true;
            }
        }
        segment_start = endpoint;
    }
    return true;
}

volatile LONG g_logged_ricochet_length = 0;
bool BuildRicochetWaypoints(void* ability, std::uint64_t selected,
                            std::uint64_t* output,
                            std::uint32_t* output_count,
                            BoardPosition* motion_vector) {
    if (!BuildRicochetWaypointsStopCut(ability, selected, output, output_count,
                                       motion_vector)) {
        return false;
    }
    const RicochetConfig config = GetRicochetConfig(ability);
    if (config.length_base <= 0) {
        return true;
    }
    void* caster = nullptr;
    BoardPosition segment_start;
    if (!ReadRicochetCasterTile(ability, &caster, &segment_start)) {
        return true;
    }
    int limit = config.length_base;
    if (caster && config.length_per > 0 && config.length_status[0]) {
        const int stacks = ReadTrackedStatusStacks(caster, config.length_status);
        if (stacks > 0) {
            limit += config.length_per * stacks;
        }
    }
    int used = 0;
    for (std::uint32_t i = 0; i < *output_count; ++i) {
        BoardPosition endpoint;
        if (!ReadBoardPosition(output[i], &endpoint)) {
            return true;
        }
        const int steps = RicochetSegmentSteps(segment_start, endpoint);
        if (used + steps > limit) {
            const int remaining = limit - used;
            if (remaining <= 0 || steps <= 0) {
                if (i == 0) {
                    return true;
                }
                *output_count = i;
                return true;
            }
            output[i] = PackBoardPosition(RicochetSegmentTile(segment_start, endpoint, remaining, steps));
            *output_count = i + 1;
            LogOnce(&g_logged_ricochet_length, kRicochetOwner,
                    "ricochet_length cut the shot short");
            return true;
        }
        used += steps;
        segment_start = endpoint;
    }
    return true;
}

struct RicochetPathState {
    void* ability;
    std::uint32_t count;
    std::uint64_t waypoints[kRicochetMaxPathTiles];
    ULONGLONG stored;
};

constexpr ULONGLONG kRicochetPathLifeMs = 20000;
RicochetPathState g_ricochet_path_states[8] = {};

void StoreRicochetPath(void* ability, const std::uint64_t* waypoints,
                       std::uint32_t count) {
    if (!ability || !waypoints || count == 0 ||
        count > kRicochetMaxPathTiles) {
        return;
    }
    RicochetPathState* slot = nullptr;
    for (RicochetPathState& state : g_ricochet_path_states) {
        if (state.ability == ability) {
            slot = &state;
            break;
        }
        if (!slot && state.ability == nullptr) {
            slot = &state;
        }
    }
    if (!slot) slot = &g_ricochet_path_states[0];
    slot->ability = ability;
    slot->count = count;
    slot->stored = GetTickCount64();
    volatile std::uint64_t* destination = slot->waypoints;
    const volatile std::uint64_t* source = waypoints;
    for (std::uint32_t i = 0; i < count; ++i) {
        destination[i] = source[i];
    }
}

void ClearRicochetPath(RicochetPathState* state) {
    if (!state) return;
    state->ability = nullptr;
    state->count = 0;
}

constexpr int kRicochetFlightTiles = kRicochetMaxPathTiles * 64;
constexpr int kRicochetMaxFlights = 4;
constexpr ULONGLONG kRicochetFlightClaimMs = 2500;
constexpr ULONGLONG kRicochetFlightIdleMs = 1500;
constexpr int kProjectileEntityOffset = 0xA8;
constexpr int kProjectileEntityXOffset = 0x80;
constexpr int kProjectileEntityZOffset = 0x90;
constexpr int kProjectileFinishedOffset = 0x1BC;

struct RicochetFlight {
    void* ability;
    void* caster;
    void* battle;
    std::uint64_t identity;
    void* projectile;
    int count;
    int next;
    int segment;
    int damage_change;
    ULONGLONG created;
    ULONGLONG seen;
    std::uint64_t tiles[kRicochetFlightTiles];
    std::uint8_t segments[kRicochetFlightTiles];
    std::uint64_t generation;
};
RicochetFlight g_ricochet_flights[kRicochetMaxFlights] = {};
bool ReadCharacterGeneration(const void* character, std::uint64_t* out);
bool CharacterGenerationIs(const void* character, std::uint64_t generation);
bool g_ricochet_own_apply = false;
volatile LONG g_logged_ricochet_flight = 0;
volatile LONG g_logged_ricochet_flight_flush = 0;

bool RicochetHoldsNativeHit(const void* ability) {
    if (g_ricochet_own_apply || !ability) {
        return false;
    }
    for (const RicochetFlight& f : g_ricochet_flights) {
        if (f.ability == ability) {
            return true;
        }
    }
    return false;
}

void RicochetHitTile(RicochetFlight& f, int index) {
    BoardPosition tile;
    if (!ReadBoardPosition(f.tiles[index], &tile) || !FindCharacterAtPosition(f.caster, tile)) {
        return;
    }
    g_ricochet_damage_caster = f.caster;
    g_ricochet_damage_bonus = f.damage_change * f.segments[index];
    g_ricochet_own_apply = true;
    g_ability_apply_at_tile(f.ability, f.tiles[index], UINT64_MAX, false);
    g_ricochet_own_apply = false;
    g_ricochet_damage_bonus = 0;
    g_ricochet_damage_caster = nullptr;
}

void RicochetHitUpTo(RicochetFlight& f, int last) {
    if (last > f.count) {
        last = f.count;
    }
    if (!f.caster || !CharacterGenerationIs(f.caster, f.generation) || ReadBattleKey(f.caster) != f.battle) {
        f.next = last;
        return;
    }
    while (f.ability && f.next < last) {
        RicochetHitTile(f, f.next++);
    }
}

void EndRicochetFlight(RicochetFlight& f) {
    RicochetHitUpTo(f, f.count);
    f.ability = nullptr;
    f.projectile = nullptr;
}

void RicochetDropCaster(void* character) {
    for (RicochetFlight& f : g_ricochet_flights) {
        if (f.ability && f.caster == character) {
            f.ability = nullptr;
            f.projectile = nullptr;
            f.caster = nullptr;
        }
    }
}

int RicochetSegmentEnd(const RicochetFlight& f) {
    int end = f.next;
    while (end < f.count && f.segments[end] <= f.segment) {
        ++end;
    }
    return end;
}

RicochetFlight* RicochetFlightOf(void* projectile) {
    const char* p = static_cast<const char*>(projectile);
    if (!p || !IsReadableAddress(p + kProjectileBounceIdentityOffset, sizeof(std::uint64_t)) ||
        !IsReadableAddress(p + kProjectileAbilityOffset, sizeof(void*))) {
        return nullptr;
    }
    const std::uint64_t identity = *reinterpret_cast<const std::uint64_t*>(p + kProjectileBounceIdentityOffset);
    const void* fired_by = *reinterpret_cast<const void* const*>(p + kProjectileAbilityOffset);
    for (RicochetFlight& f : g_ricochet_flights) {
        if (f.ability && f.projectile &&
            (f.projectile == projectile || (f.identity && f.identity == identity))) {
            return &f;
        }
    }
    for (RicochetFlight& f : g_ricochet_flights) {
        if (f.ability && !f.projectile && fired_by == f.ability) {
            f.projectile = projectile;
            f.identity = identity;
            LogOnce(&g_logged_ricochet_flight, kRicochetOwner, "ricochet hits land as the arrow passes");
            return &f;
        }
    }
    return nullptr;
}

void RicochetFlightReach(RicochetFlight& f, void* projectile) {
    const char* p = static_cast<const char*>(projectile);
    if (!IsReadableAddress(p + kProjectileEntityOffset, sizeof(void*))) {
        return;
    }
    const char* entity = *reinterpret_cast<const char* const*>(p + kProjectileEntityOffset);
    if (!entity || !IsReadableAddress(entity + kProjectileEntityXOffset, sizeof(double) * 3)) {
        return;
    }
    const double x = *reinterpret_cast<const double*>(entity + kProjectileEntityXOffset);
    const double z = *reinterpret_cast<const double*>(entity + kProjectileEntityZOffset);
    const std::uint64_t here = PackBoardPosition(
        {static_cast<int>(std::floor(x)), static_cast<int>(std::floor(z))});
    const int end = RicochetSegmentEnd(f);
    for (int j = f.next; j < end; ++j) {
        if (f.tiles[j] == here) {
            RicochetHitUpTo(f, j + 1);
            return;
        }
    }
}

void RicochetFlightBounced(void* projectile, void* next_projectile) {
    for (RicochetFlight& f : g_ricochet_flights) {
        if (f.ability && f.projectile == projectile) {
            RicochetHitUpTo(f, RicochetSegmentEnd(f));
            ++f.segment;
            f.projectile = next_projectile;
            f.seen = GetTickCount64();
            return;
        }
    }
}

void RicochetFlightsTick() {
    const ULONGLONG now = GetTickCount64();
    for (RicochetFlight& f : g_ricochet_flights) {
        if (f.ability && ((!f.projectile && now - f.created > kRicochetFlightClaimMs) ||
                          (f.projectile && now - f.seen > kRicochetFlightIdleMs))) {
            LogOnce(&g_logged_ricochet_flight_flush, kRicochetOwner,
                    "a ricochet arrow never finished its route; the rest of its hits landed at once");
            EndRicochetFlight(f);
        }
    }
}

bool TryAdvanceRicochetProjectile(void* projectile) {
    if (!projectile || projectile == g_ricochet_chaining_projectile ||
        !g_projectile_bounce ||
        !IsReadableAddress(static_cast<const char*>(projectile) +
                               kProjectileSearchOriginOffset,
                           sizeof(std::uint64_t))) {
        return false;
    }

    if (IsReadableAddress(static_cast<const char*>(projectile) + kProjectileAbilityOffset,
                          sizeof(void*))) {
        const void* fired_by = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(projectile) + kProjectileAbilityOffset);
        if (fired_by && !AbilityIsRicochet(fired_by)) {
            return false;
        }
    }
    const std::uint64_t current = *reinterpret_cast<const std::uint64_t*>(
        static_cast<const char*>(projectile) + kProjectileSearchOriginOffset);
    const ULONGLONG now = GetTickCount64();
    RicochetPathState* state = nullptr;
    for (RicochetPathState& candidate : g_ricochet_path_states) {
        if (candidate.ability && now - candidate.stored > kRicochetPathLifeMs) {
            ClearRicochetPath(&candidate);
            continue;
        }
        if (candidate.ability && candidate.count >= 2 &&
            candidate.waypoints[0] == current) {
            state = &candidate;
            break;
        }
    }
    if (!state) return false;

    g_ricochet_chaining_projectile = projectile;
    void* next_projectile =
        g_projectile_bounce(projectile, state->waypoints[1]);
    g_ricochet_chaining_projectile = nullptr;
    if (g_log && InterlockedCompareExchange(&g_logged_ricochet_advance, 1, 0) == 0) {
        char message[224];
        message[0] = 0;
        SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                    "cosmetic bounce current=");
        cursor = AppendHex(message, cursor, sizeof(message), current);
        cursor = AppendText(message, cursor, sizeof(message), " target=");
        cursor = AppendHex(message, cursor, sizeof(message),
                           state->waypoints[1]);
        cursor = AppendText(message, cursor, sizeof(message), " result=");
        AppendHex(message, cursor, sizeof(message),
                  reinterpret_cast<std::uintptr_t>(next_projectile));
        Log(kRicochetOwner, message);
    }
    if (!next_projectile) return false;
    RicochetFlightBounced(projectile, next_projectile);

    for (std::uint32_t i = 1; i < state->count; ++i) {
        state->waypoints[i - 1] = state->waypoints[i];
    }
    --state->count;
    state->stored = now;
    if (state->count < 2) ClearRicochetPath(state);
    return true;
}

bool BurstBeforeProjectileUpdate(void* projectile);
void BurstAfterProjectileUpdate(void* projectile);

void __fastcall Hook_ProjectileUpdate(void* projectile) {
    ProjectileUpdateFn original = g_original_projectile_update;
    const bool spiral = SpiralBeforeProjectileUpdate(projectile);
    const bool twin = !spiral && TwinBeforeProjectileUpdate(projectile);
    const bool split = !spiral && !twin && SplitBeforeProjectileUpdate(projectile);
    const bool burst = BurstBeforeProjectileUpdate(projectile);
    const bool edge = EdgeBeforeProjectileUpdate(projectile);
    RicochetFlight* flight = spiral || twin || split ? nullptr : RicochetFlightOf(projectile);
    if (original) original(projectile);
    if (spiral) SpiralAfterProjectileUpdate(projectile);
    if (twin) TwinAfterProjectileUpdate(projectile);
    if (split) SplitAfterProjectileUpdate(projectile);
    if (burst) BurstAfterProjectileUpdate(projectile);
    if (edge) EdgeAfterProjectileUpdate();
    if (flight && flight->ability && flight->projectile == projectile) {
        flight->seen = GetTickCount64();
        RicochetFlightReach(*flight, projectile);
    }
    TryAdvanceRicochetProjectile(projectile);
    const char* p = static_cast<const char*>(projectile);
    if (flight && flight->ability && flight->projectile == projectile &&
        IsReadableAddress(p + kProjectileFinishedOffset, sizeof(int)) &&
        *reinterpret_cast<const int*>(p + kProjectileFinishedOffset) != 0) {
        EndRicochetFlight(*flight);
    }
}

bool StartRicochetFlight(void* ability, std::uint64_t selected);

void VisionWindowShotPath(void* ability, std::uint32_t* path);

std::uint32_t* __fastcall Hook_StraightshotPathBuild(
    void* ability, std::uint32_t* path, std::uint64_t selected,
    std::uint64_t reference) {
    StraightshotPathBuildFn original = g_original_straightshot_path_build;
    std::uint32_t* result = original ? original(ability, path, selected, reference)
                                      : path;
    if (ability && AbilityIsShotgun(ability)) {
        RewriteShotgunRecords(ability, result, selected);
        return result;
    }
    if (ability && AbilityIsSpiral(ability)) {
        RewriteSpiralShotRecords(ability, result, selected);
        return result;
    }
    if (!ability ||
        (!AbilityIsRicochet(ability))) {
        VisionWindowShotPath(ability, result);
        return result;
    }

    StartRicochetFlight(ability, selected);
    std::uint64_t waypoints[kRicochetMaxPathTiles];
    std::uint32_t waypoint_count = 0;
    BoardPosition motion_vector;
    if (!BuildRicochetWaypoints(ability, selected, waypoints,
                                &waypoint_count, &motion_vector) ||
        waypoint_count == 0 ||
        !result ||
        !IsReadableAddress(result, sizeof(std::uint32_t) * 4)) {
        return result;
    }
    const std::uint32_t previous_count = result[1];
    std::uint64_t* records = *reinterpret_cast<std::uint64_t**>(result + 2);
    if (previous_count == 0 || previous_count > result[0] || !records ||
        !IsWritableAddress(records, sizeof(std::uint64_t) * 3)) {
        return result;
    }
    records[1] = PackBoardPosition(motion_vector);
    records[2] = waypoints[0];
    result[1] = 1;
    StoreRicochetPath(ability, waypoints, waypoint_count);
    if (g_log && InterlockedCompareExchange(&g_logged_ricochet_hook, 1, 0) == 0) {
        char message[256];
        message[0] = 0;
        SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                    "cosmetic projectile path selected=");
        cursor = AppendHex(message, cursor, sizeof(message), selected);
        cursor = AppendText(message, cursor, sizeof(message), " first=");
        cursor = AppendHex(message, cursor, sizeof(message), waypoints[0]);
        cursor = AppendText(message, cursor, sizeof(message), " next=");
        if (waypoint_count > 1) {
            AppendHex(message, cursor, sizeof(message), waypoints[1]);
        } else {
            AppendText(message, cursor, sizeof(message), "none");
        }
        Log(kRicochetOwner, message);
    }
    return result;
}

std::uint32_t* RewriteRicochetAoePath(void* ability,
                                      std::uint32_t* path,
                                      std::uint64_t selected,
                                      std::uint8_t* segment_out = nullptr) {
    if (!ability || !path ||
         (!AbilityIsRicochet(ability)) ||
         !IsReadableAddress(path, sizeof(std::uint32_t) * 4) ||
         !IsWritableAddress(path, sizeof(std::uint32_t) * 4)) {
        return path;
    }

    std::uint64_t waypoints[kRicochetMaxPathTiles];
    std::uint32_t waypoint_count = 0;
    BoardPosition motion_vector;
    if (!BuildRicochetWaypoints(ability, selected, waypoints,
                                &waypoint_count, &motion_vector) ||
        waypoint_count == 0) {
        if (g_log && InterlockedCompareExchange(&g_logged_ricochet_preview_failure,
                                                 1, 0) == 0) {
            Log(kRicochetOwner, "AOE path could not build Ricochet waypoints");
        }
        return path;
    }

    void* caster = nullptr;
    BoardPosition start;
    if (!ReadRicochetCasterTile(ability, &caster, &start)) return path;

    const std::uint32_t capacity = path[0];
    std::uint64_t* targets = *reinterpret_cast<std::uint64_t**>(path + 2);
    if (capacity == 0 || capacity > kRicochetMaxPathTiles * 64 || !targets ||
        !IsWritableAddress(targets, capacity * sizeof(std::uint64_t))) {
        return path;
    }

    std::uint32_t count = 0;
    BoardPosition segment_start = start;
    for (std::uint32_t i = 0; i < waypoint_count && count < capacity; ++i) {
        BoardPosition endpoint;
        if (!ReadBoardPosition(waypoints[i], &endpoint)) return path;
        const int steps = RicochetSegmentSteps(segment_start, endpoint);
        if (steps == 0) continue;

        for (int step = 1; step <= steps && count < capacity; ++step) {
            const std::uint64_t packed =
                PackBoardPosition(RicochetSegmentTile(segment_start, endpoint, step, steps));
            if (count == 0 || targets[count - 1] != packed) {
                if (segment_out) {
                    segment_out[count] = static_cast<std::uint8_t>(i);
                }
                targets[count++] = packed;
            }
        }
        segment_start = endpoint;
    }
    path[1] = count;
    if (g_log && InterlockedCompareExchange(&g_logged_ricochet_preview, 1, 0) == 0) {
        char message[256];
        message[0] = 0;
        SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                    "AOE path selected=");
        cursor = AppendHex(message, cursor, sizeof(message), selected);
        cursor = AppendText(message, cursor, sizeof(message), " count=");
        cursor = AppendHex(message, cursor, sizeof(message), count);
        cursor = AppendText(message, cursor, sizeof(message), " first=");
        if (count != 0) {
            cursor = AppendHex(message, cursor, sizeof(message), targets[0]);
        } else {
            cursor = AppendText(message, cursor, sizeof(message), "?");
        }
        cursor = AppendText(message, cursor, sizeof(message), " last=");
        if (count != 0) {
            AppendHex(message, cursor, sizeof(message), targets[count - 1]);
        } else {
            AppendText(message, cursor, sizeof(message), "?");
        }
        Log(kRicochetOwner, message);
    }
    return path;
}

std::uint32_t* __fastcall Hook_RicochetAoeProvider(
    void* ability, std::uint32_t* path, std::uint64_t selected,
    std::uint64_t reference) {
    AbilityAoeProviderFn original = nullptr;
    void** current_vtable =
        ability && IsReadableAddress(ability, sizeof(void*))
            ? *reinterpret_cast<void***>(ability)
            : nullptr;
    for (const RicochetAoeProviderState& state :
         g_ricochet_aoe_provider_states) {
        if (state.vtable && state.vtable == current_vtable) {
            original = state.original;
            break;
        }
    }
    if (!original && current_vtable &&
        IsReadableAddress(current_vtable, 2 * sizeof(void*))) {
        for (const RicochetAoeProviderState& state :
             g_ricochet_aoe_provider_states) {
            if (state.vtable && state.original_vtable[0] == current_vtable[0] &&
                state.original_vtable[1] == current_vtable[1]) {
                original = state.original;
                break;
            }
        }
    }
    if (ability && AbilityIsShotgun(ability)) {
        std::uint32_t* native = original ? original(ability, path, selected, reference) : path;
        std::uint64_t cone_tiles[kRicochetMaxPathTiles * 64];
        std::uint32_t cone_path[4] = {kRicochetMaxPathTiles * 64, 0, 0, 0};
        *reinterpret_cast<std::uint64_t**>(cone_path + 2) = cone_tiles;
        RewriteShotgunAoePath(ability, cone_path, selected);
        if (cone_path[1] != 0 && native && IsWritableAddress(native, sizeof(std::uint32_t) * 4) &&
            g_custom_vector_assign) {
            g_custom_vector_assign(native, cone_path);
        }
        return native;
    }
    auto* range_flag = ability
                           ? static_cast<unsigned char*>(static_cast<void*>(
                                 static_cast<char*>(ability) +
                                 kAbilityRangeExcludesBlockingOffset))
                           : nullptr;
    unsigned char previous_range_flag = 0;
    bool changed_range_flag = false;
    if (range_flag && IsReadableAddress(range_flag, sizeof(*range_flag)) &&
        IsWritableAddress(range_flag, sizeof(*range_flag))) {
        previous_range_flag = *range_flag;
        *range_flag = 1;
        changed_range_flag = true;
    }
    std::uint32_t* result = original ? original(ability, path, selected, reference)
                                     : path;
    if (ability && AbilityIsSpiral(ability)) {
        WriteSpiralPreview(ability, result, selected);
        if (changed_range_flag) *range_flag = previous_range_flag;
        return result;
    }
    if (!ability ||
        (!AbilityIsRicochet(ability))) {
        if (changed_range_flag) *range_flag = previous_range_flag;
        return result;
    }

    std::uint64_t overlay_tiles[kRicochetMaxPathTiles * 64];
    std::uint32_t overlay_path[4] = {
        kRicochetMaxPathTiles * 64, 0, 0, 0};
    *reinterpret_cast<std::uint64_t**>(overlay_path + 2) = overlay_tiles;
    std::uint32_t* full_route =
        RewriteRicochetAoePath(ability, overlay_path, selected);
    if (full_route && full_route[1] != 0 &&
        full_route[1] <= kRicochetMaxPathTiles * 64 && result &&
        IsWritableAddress(result, sizeof(std::uint32_t) * 4) &&
        g_custom_vector_assign) {
        g_custom_vector_assign(result, overlay_path);
    } else {
        result = RewriteRicochetAoePath(ability, result, selected);
    }
    if (changed_range_flag) *range_flag = previous_range_flag;
    return result;
}

bool InstallRicochetAoeProviderVtable(void* ability) {
    if (!ability || !IsReadableAddress(ability, sizeof(void*)) ||
        !IsWritableAddress(ability, sizeof(void*))) {
        return false;
    }
    void** current_vtable = *reinterpret_cast<void***>(ability);
    const SIZE_T slot = kAbilityAoeProviderVtableOffset / sizeof(void*);
    if (!current_vtable || slot >= kRicochetVtableSlots) {
        return false;
    }
    constexpr int kStateCount = static_cast<int>(
        sizeof(g_ricochet_aoe_provider_states) /
        sizeof(g_ricochet_aoe_provider_states[0]));
    for (int i = 0; i < kStateCount; ++i) {
        RicochetAoeProviderState& state = g_ricochet_aoe_provider_states[i];
        if (!state.vtable) {
            continue;
        }
        if (state.vtable == current_vtable) {
            return true;
        }
        if (state.original_vtable == current_vtable) {
            *reinterpret_cast<void***>(ability) = state.vtable;
            return true;
        }
    }
    if (!IsReadableAddress(current_vtable,
                           kRicochetVtableSlots * sizeof(void*)) ||
        current_vtable[slot] ==
            reinterpret_cast<void*>(&Hook_RicochetAoeProvider)) {
        return false;
    }
    auto original = reinterpret_cast<AbilityAoeProviderFn>(current_vtable[slot]);
    if (!IsExecutableAddress(reinterpret_cast<void*>(original), 16)) {
        return false;
    }
    int state_slot = -1;
    for (int i = 0; i < kStateCount; ++i) {
        if (!g_ricochet_aoe_provider_states[i].vtable) {
            state_slot = i;
            break;
        }
    }
    if (state_slot < 0) {
        LogOnce(&g_logged_ricochet_provider_full, kRicochetOwner,
                "no free Ricochet overlay slot for another ability class");
        return false;
    }

    void** replacement = static_cast<void**>(HeapAlloc(
        GetProcessHeap(), HEAP_ZERO_MEMORY,
        kRicochetVtableSlots * sizeof(void*)));
    if (!replacement) {
        return false;
    }
    for (SIZE_T i = 0; i < kRicochetVtableSlots; ++i) {
        replacement[i] = current_vtable[i];
    }
    replacement[slot] = reinterpret_cast<void*>(&Hook_RicochetAoeProvider);
    g_ricochet_aoe_provider_states[state_slot] = {
        current_vtable, original, replacement};
    *reinterpret_cast<void***>(ability) = replacement;
    Log(kRicochetOwner, "installed custom Ricochet overlay provider");
    return true;
}

bool StartRicochetFlight(void* ability, std::uint64_t selected) {
    if (!ability || !g_ability_apply_at_tile || !AbilityIsRicochet(ability)) {
        return false;
    }
    if (g_ricochet_damage_ability == ability && g_ricochet_damage_selected == selected) {
        return true;
    }
    RicochetFlight* slot = nullptr;
    for (RicochetFlight& f : g_ricochet_flights) {
        if (f.ability == ability) {
            EndRicochetFlight(f);
        }
    }
    for (RicochetFlight& f : g_ricochet_flights) {
        if (!f.ability) {
            slot = &f;
            break;
        }
    }
    if (!slot) {
        slot = &g_ricochet_flights[0];
        for (RicochetFlight& f : g_ricochet_flights) {
            if (f.created < slot->created) {
                slot = &f;
            }
        }
        EndRicochetFlight(*slot);
    }
    std::uint32_t path[4] = {kRicochetFlightTiles, 0, 0, 0};
    *reinterpret_cast<std::uint64_t**>(path + 2) = slot->tiles;
    std::uint32_t* result = RewriteRicochetAoePath(ability, path, selected, slot->segments);
    if (!result || result[1] == 0 || result[1] > static_cast<std::uint32_t>(kRicochetFlightTiles)) {
        return false;
    }
    g_ricochet_damage_ability = ability;
    g_ricochet_damage_selected = selected;
    slot->caster = AbilityCaster(ability);
    slot->generation = 0;
    ReadCharacterGeneration(slot->caster, &slot->generation);
    slot->battle = ReadBattleKey(slot->caster);
    slot->identity = 0;
    slot->projectile = nullptr;
    slot->count = static_cast<int>(result[1]);
    slot->next = 0;
    slot->segment = 0;
    slot->damage_change = GetRicochetConfig(ability).damage_change;
    slot->created = slot->seen = GetTickCount64();
    slot->ability = ability;
    return true;
}
