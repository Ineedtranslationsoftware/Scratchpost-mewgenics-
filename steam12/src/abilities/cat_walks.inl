void* g_pending_cat_walks_object = nullptr;
std::uint64_t g_pending_cat_walks_endpoint = 0;
bool g_pending_cat_walks_move = false;
bool g_pending_cat_walks_stop_at_units = false;
volatile LONG g_roll_to_units_logs = 0;

constexpr const char* kObstacleLineOfSightFieldName =
    "must_have_obstacle_line_of_sight";

constexpr std::uint64_t kLineOfSightRestrictionBit = 0x80ULL;

bool AbilityHasCatWalks(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    void* target = GetGonFieldValue(gon, "target");
    return GonValueIsTrue(GetGonFieldValue(target, kCatWalksFieldName));
}

bool AbilityHasDirection360(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    void* target = GetGonFieldValue(gon, "target");
    return GonValueIsTrue(GetGonFieldValue(target, "direction360"));
}

bool AbilityHasObstacleLineOfSight(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    return GonValueIsTrue(GetGonFieldValue(
        gon, kObstacleLineOfSightFieldName));
}

bool ObstacleLineOfSightAllowed(void* ability, std::uint64_t target,
                                std::uint64_t reference) {
    if (!AbilityHasObstacleLineOfSight(ability)) {
        return true;
    }
    if (!g_original_ability_target_valid ||
        !IsReadableAddress(static_cast<const char*>(ability) +
                               kAbilityRestrictionFlagsOffset,
                           sizeof(std::uint64_t))) {
        return false;
    }

    auto* flags = reinterpret_cast<std::uint64_t*>(
        static_cast<char*>(ability) + kAbilityRestrictionFlagsOffset);
    const std::uint64_t previous_flags = *flags;
    *flags = previous_flags | kLineOfSightRestrictionBit;
    const bool visible = g_original_ability_target_valid(ability, target,
                                                          reference);
    *flags = previous_flags;
    return visible;
}

bool IsCatWalksExecution(const void* ability) {
    return AbilityHasCatWalks(ability);
}

struct CatWalksLine {
    int x, y, end_x, end_y, dx, dy, step_x, step_y, error;
};

CatWalksLine StartCatWalksLine(const BoardPosition& start, const BoardPosition& end) {
    CatWalksLine line;
    line.x = start.x;
    line.y = start.y;
    line.end_x = end.x;
    line.end_y = end.y;
    line.dx = end.x > start.x ? end.x - start.x : start.x - end.x;
    line.dy = end.y > start.y ? end.y - start.y : start.y - end.y;
    line.step_x = start.x < end.x ? 1 : -1;
    line.step_y = start.y < end.y ? 1 : -1;
    line.error = line.dx - line.dy;
    return line;
}

bool NextCatWalksStep(CatWalksLine* line) {
    if (line->x == line->end_x && line->y == line->end_y) {
        return false;
    }
    const int twice_error = line->error * 2;
    if (twice_error > -line->dy) {
        line->error -= line->dy;
        line->x += line->step_x;
    }
    if (twice_error < line->dx) {
        line->error += line->dx;
        line->y += line->step_y;
    }
    return true;
}

bool CatWalksSqueezes(void* mover, int from_x, int from_y, int to_x, int to_y) {
    if (from_x == to_x || from_y == to_y) {
        return false;
    }
    void* side_a = FindBlockerAtPosition(mover, BoardPosition{to_x, from_y});
    void* side_b = FindBlockerAtPosition(mover, BoardPosition{from_x, to_y});
    return side_a && side_a != mover && side_b && side_b != mover;
}

bool CatWalksTargetAllowed(void* ability, std::uint64_t target) {
    if (!AbilityHasCatWalks(ability) ||
        !IsReadableAddress(static_cast<const char*>(ability) + kAbilityTargetModeOffset,
                           sizeof(int)) ||
        *reinterpret_cast<const int*>(static_cast<const char*>(ability) +
                                      kAbilityTargetModeOffset) != 0 ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10, sizeof(void*))) {
        return true;
    }
    void* caster = *reinterpret_cast<void* const*>(static_cast<const char*>(ability) + 0x10);
    void* tactics = FindCharacterTacticsObject(caster);
    BoardPosition start;
    BoardPosition end;
    if (!tactics || !ReadTacticsPosition(tactics, &start) || !ReadBoardPosition(target, &end) ||
        (start.x == end.x && start.y == end.y)) {
        return true;
    }
    const bool stop_at_units = AbilityKeywords(ability)->roll_to_units;
    CatWalksLine line = StartCatWalksLine(start, end);
    int from_x = start.x;
    int from_y = start.y;
    for (int steps = 0; steps < 64 && NextCatWalksStep(&line); ++steps) {
        if (CatWalksSqueezes(caster, from_x, from_y, line.x, line.y)) {
            return false;
        }
        const BoardPosition at{line.x, line.y};
        void* unit = FindCharacterAtPosition(caster, at);
        if (unit && unit != caster) {
            return stop_at_units && steps > 0 && line.x == end.x && line.y == end.y;
        }
        void* piece = FindBlockerAtPosition(caster, at);
        if (piece && piece != caster) {
            return false;
        }
        from_x = line.x;
        from_y = line.y;
    }
    return true;
}

void ArmCatWalksMove(const void* ability, const void* turn_action) {
    if (!IsCatWalksExecution(ability) ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x18,
                           sizeof(void*))) {
        return;
    }
    void* caster = nullptr;
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                          sizeof(void*))) {
        caster = *reinterpret_cast<void**>(
            static_cast<char*>(const_cast<void*>(ability)) + 0x10);
    }
    void* tactics = FindCharacterTacticsObject(caster);
    if (!tactics) {
        return;
    }
    std::uint64_t endpoint = 0;
    if (turn_action &&
        IsReadableAddress(static_cast<const char*>(turn_action) + 0x18,
                          sizeof(std::uint64_t))) {
        endpoint = *reinterpret_cast<const std::uint64_t*>(
            static_cast<const char*>(turn_action) + 0x10);
    } else if (IsReadableAddress(static_cast<const char*>(ability) + 0x628,
                                 sizeof(std::uint64_t))) {
        endpoint = *reinterpret_cast<const std::uint64_t*>(
            static_cast<const char*>(ability) + 0x620);
    } else {
        return;
    }
    BoardPosition start;
    BoardPosition end;
    if (AbilityKeywords(ability)->roll_to_units && turn_action &&
        IsWritableAddress(static_cast<char*>(const_cast<void*>(turn_action)) + 0x10, sizeof(std::uint64_t)) &&
        ReadTacticsPosition(tactics, &start) && ReadBoardPosition(endpoint, &end)) {
        void* unit = FindCharacterAtPosition(caster, end);
        if (unit && unit != caster) {
            BoardPosition stop = start;
            CatWalksLine line = StartCatWalksLine(start, end);
            for (int steps = 0; steps < 64 && NextCatWalksStep(&line); ++steps) {
                void* on = FindCharacterAtPosition(caster, BoardPosition{line.x, line.y});
                if (on && on != caster) {
                    break;
                }
                stop = BoardPosition{line.x, line.y};
            }
            if (stop.x != start.x || stop.y != start.y) {
                const std::uint64_t old_endpoint = endpoint;
                endpoint = PackBoardPosition(stop);
                *reinterpret_cast<std::uint64_t*>(static_cast<char*>(const_cast<void*>(turn_action)) + 0x10) =
                    endpoint;
                char* stored = static_cast<char*>(const_cast<void*>(ability)) + 0x620;
                if (IsWritableAddress(stored, sizeof(std::uint64_t)) &&
                    *reinterpret_cast<std::uint64_t*>(stored) == old_endpoint) {
                    *reinterpret_cast<std::uint64_t*>(stored) = endpoint;
                }
                if (g_log && InterlockedIncrement(&g_roll_to_units_logs) <= 20) {
                    char text[128];
                    wsprintfA(text, "roll_to_units: unit at (%d, %d), the roll ends at (%d, %d)", end.x, end.y,
                              stop.x, stop.y);
                    Log(kOwner, text);
                }
            }
        }
    }
    g_pending_cat_walks_object = tactics;
    g_pending_cat_walks_endpoint = endpoint;
    g_pending_cat_walks_move = true;
    g_pending_cat_walks_stop_at_units = AbilityKeywords(ability)->roll_to_units;
}

bool SplitCatWalksMove(void* object, std::uint64_t position, bool flag_a,
                       bool flag_b, TacticsObjectMoveFn original) {
    if (!object || !original || !g_pending_cat_walks_move ||
        object != g_pending_cat_walks_object ||
        position != g_pending_cat_walks_endpoint) {
        return false;
    }

    g_pending_cat_walks_move = false;
    g_pending_cat_walks_object = nullptr;
    const bool stop_at_units = g_pending_cat_walks_stop_at_units;
    g_pending_cat_walks_stop_at_units = false;
    void* mover = nullptr;
    if (stop_at_units) {
        ReadTacticsObjectCharacter(object, &mover);
    }

    BoardPosition start;
    BoardPosition end;
    if (!ReadTacticsPosition(object, &start) ||
        !ReadBoardPosition(position, &end)) {
        original(object, position, flag_a, flag_b);
        return true;
    }
    if (start.x == end.x && start.y == end.y) {
        original(object, position, flag_a, flag_b);
        return true;
    }

    if (!mover) {
        ReadTacticsObjectCharacter(object, &mover);
    }
    CatWalksLine line = StartCatWalksLine(start, end);
    int generated = 0;
    while (generated < 64 && NextCatWalksStep(&line)) {
        const int x = line.x;
        const int y = line.y;
        if (mover && CatWalksSqueezes(mover, start.x, start.y, x, y)) {
            break;
        }
        if (stop_at_units && mover) {
            void* blocker = FindCharacterAtPosition(mover, BoardPosition{x, y});
            if (blocker && blocker != mover) {
                break;
            }
        }
        const std::uint64_t packed = PackBoardPosition({x, y});
        original(object, packed, flag_a, flag_b);
        BoardPosition actual;
        if (!ReadTacticsPosition(object, &actual) || actual.x != x || actual.y != y) {
            break;
        }
        start = actual;
        ++generated;
    }
    return true;
}
