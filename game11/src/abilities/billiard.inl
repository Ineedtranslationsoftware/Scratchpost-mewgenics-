BounceDashProviderFn g_original_bounce_dash_provider = nullptr;
BounceDashBonkResizeFn g_bounce_dash_bonk_resize = nullptr;
BounceDashCollisionFn g_bounce_dash_collision = nullptr;
void* g_pending_billiard_ability = nullptr;
std::uint64_t g_pending_billiard_target = 0;
volatile LONG g_logged_billiard_path_entry = 0;
volatile LONG g_logged_billiard_path_rewrite = 0;

#pragma pack(push, 1)
struct BilliardBonkPoint {
    std::uint64_t position;
    std::uint64_t vector_a;
    std::uint64_t vector_b;
    std::uint32_t flag;
};
#pragma pack(pop)
static_assert(sizeof(BilliardBonkPoint) == 0x1C, "bonkpt layout changed");

bool RewriteBilliardProviderRoute(void* ability, std::uint32_t* path,
                                  std::uint64_t native_source,
                                  std::uint32_t max_range,
                                  std::uint32_t max_bounces) {
    if (!ability || !path || !AbilityHasDirection360(ability) ||
        !g_bounce_dash_bonk_resize ||
        !IsWritableAddress(path, sizeof(std::uint32_t) * 4) ||
        g_pending_billiard_ability != ability) {
        return false;
    }

    void* caster = nullptr;
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                          sizeof(void*))) {
        caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    }
    void* tactics = FindCharacterTacticsObject(caster);
    void* grid = nullptr;
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x20,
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
    const int board_width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int board_height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    if (board_width <= 0 || board_width > 64 || board_height <= 0 ||
        board_height > 64) {
        return false;
    }
    const auto in_bounds = [board_width, board_height](const BoardPosition& p) {
        return p.x >= 0 && p.x < board_width && p.y >= 0 &&
               p.y < board_height;
    };

    BoardPosition source;
    BoardPosition target;
    if ((!ReadBoardPosition(native_source, &source) || !in_bounds(source)) &&
        (!tactics || !ReadTacticsPosition(tactics, &source))) {
        return false;
    }
    if (!in_bounds(source)) {
        return false;
    }
    bool have_target =
        ReadBoardPosition(g_pending_billiard_target, &target) &&
        in_bounds(target);
    if (!have_target &&
        IsReadableAddress(static_cast<const char*>(ability) + 0x6DC,
                          sizeof(std::uint64_t))) {
        have_target = ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(
                                            static_cast<const char*>(ability) +
                                            0x6DC),
                                        &target) &&
                      in_bounds(target);
    }
    if (!have_target &&
        IsReadableAddress(static_cast<const char*>(ability) + 0x628,
                          sizeof(std::uint64_t))) {
        have_target = ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(
                                            static_cast<const char*>(ability) +
                                            0x628),
                                        &target) &&
                      in_bounds(target);
    }
    if (!have_target) {
        return false;
    }

    const int delta_x = target.x - source.x;
    const int delta_y = target.y - source.y;
    const int absolute_x = delta_x < 0 ? -delta_x : delta_x;
    const int absolute_y = delta_y < 0 ? -delta_y : delta_y;
    const int major = absolute_x > absolute_y ? absolute_x : absolute_y;
    if (major <= 0) {
        return false;
    }

    BilliardBonkPoint points[128];
    std::uint32_t point_count = 0;
    int x = source.x;
    int y = source.y;
    int direction_x = delta_x < 0 ? -1 : 1;
    int direction_y = delta_y < 0 ? -1 : 1;
    int error_x = 0;
    int error_y = 0;
    std::uint32_t bounces = 0;
    const int steps = max_range == 0 ? major :
                      (max_range > 128 ? 128 : static_cast<int>(max_range));
    for (int step = 0; step < steps && point_count < 128; ++step) {
        int next_x = x;
        int next_y = y;
        error_x += absolute_x;
        if (error_x >= major) {
            next_x += direction_x;
            error_x -= major;
        }
        error_y += absolute_y;
        if (error_y >= major) {
            next_y += direction_y;
            error_y -= major;
        }

        const bool x_out = next_x < 0 || next_x >= board_width;
        const bool y_out = next_y < 0 || next_y >= board_height;
        const std::uint64_t next_tile = PackBoardPosition({next_x, next_y});
        const bool blocked = !x_out && !y_out && g_bounce_dash_collision &&
                             g_bounce_dash_collision(ability, next_tile);
        if (x_out || y_out || blocked) {
            if (bounces >= max_bounces) {
                break;
            }
            bool reflect_x = x_out;
            bool reflect_y = y_out;
            if (blocked) {
                const bool blocked_x =
                    g_bounce_dash_collision(ability,
                                            PackBoardPosition({x + direction_x,
                                                               y}));
                const bool blocked_y =
                    g_bounce_dash_collision(ability,
                                            PackBoardPosition({x,
                                                               y + direction_y}));
                reflect_x = blocked_x && !blocked_y;
                reflect_y = blocked_y && !blocked_x;
                if (!reflect_x && !reflect_y) {
                    reflect_x = true;
                    reflect_y = true;
                }
            }
            if (reflect_x) {
                direction_x = -direction_x;
            }
            if (reflect_y) {
                direction_y = -direction_y;
            }
            ++bounces;
            if (point_count == 0) {
                points[point_count].position = PackBoardPosition({x, y});
                ++point_count;
            }
            points[point_count - 1].vector_a =
                PackBoardPosition({direction_x, direction_y});
            points[point_count - 1].vector_b =
                PackBoardPosition({direction_x, direction_y});
            points[point_count - 1].flag = 1;
            continue;
        }

        x = next_x;
        y = next_y;
        if (point_count == 0 ||
            points[point_count - 1].position != PackBoardPosition({x, y})) {
            points[point_count].position = PackBoardPosition({x, y});
            points[point_count].vector_a =
                PackBoardPosition({direction_x, direction_y});
            points[point_count].vector_b =
                PackBoardPosition({direction_x, direction_y});
            points[point_count].flag = 0;
            ++point_count;
        }
    }
    if (point_count == 0) {
        return false;
    }

    g_bounce_dash_bonk_resize(path, point_count);
    auto* destination = *reinterpret_cast<BilliardBonkPoint**>(path + 2);
    if (!destination ||
        !IsWritableAddress(destination,
                           point_count * sizeof(BilliardBonkPoint))) {
        return false;
    }
    for (std::uint32_t i = 0; i < point_count; ++i) {
        MemoryCopyBytes(&destination[i], &points[i], sizeof(BilliardBonkPoint));
    }
    path[1] = point_count;
    return true;
}

std::uint32_t* __fastcall Hook_BounceDashProvider(
    void* ability, std::uint32_t* path, std::uint64_t source,
    std::uint64_t reference, std::uint64_t route_reference,
    std::uint32_t range, std::uint32_t bounces) {
    BounceDashProviderFn original = g_original_bounce_dash_provider;
    std::uint64_t effective_direction = route_reference;
    if (AbilityHasDirection360(ability)) {
        LogOnce(&g_logged_billiard_path_entry, kOwner,
                "Billiard direct bonk-path hook entered");
        BoardPosition source_position;
        BoardPosition target_position;
        if (ReadBoardPosition(source, &source_position) &&
            ReadBoardPosition(g_pending_billiard_target, &target_position) &&
            source_position.x >= 0 && source_position.x < 64 &&
            source_position.y >= 0 && source_position.y < 64 &&
            target_position.x >= 0 && target_position.x < 64 &&
            target_position.y >= 0 && target_position.y < 64) {
            const int delta_x = target_position.x - source_position.x;
            const int delta_y = target_position.y - source_position.y;
            effective_direction = PackBoardPosition({
                delta_x < 0 ? -1 : (delta_x > 0 ? 1 : 0),
                delta_y < 0 ? -1 : (delta_y > 0 ? 1 : 0)});
            LogOnce(&g_logged_billiard_path_rewrite, kOwner,
                    "Billiard native bounce direction selected");
        }
    }
    std::uint32_t* result = original
                                ? original(ability, path, source, reference,
                                           effective_direction, range, bounces)
                                : path;
    return result;
}
