bool RewriteDirection360TargetList(void* ability) {
    if (!AbilityHasDirection360(ability) ||
        !IsReadableAddress(static_cast<const char*>(ability) +
                               kAbilityTargetListOffset,
                           sizeof(std::uint32_t) * 4) ||
        !g_custom_vector_assign) {
        return false;
    }

    void* caster = nullptr;
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                          sizeof(void*))) {
        caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    }
    void* tactics = FindCharacterTacticsObject(caster);
    BoardPosition source;
    if (!tactics || !ReadTacticsPosition(tactics, &source)) {
        return false;
    }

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
    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    if (width <= 0 || width > 64 || height <= 0 || height > 64) {
        return false;
    }

    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    const void* target = GetGonFieldValue(gon, "target");
    int min_range = 1;
    int max_range = 20;
    ReadNamedInteger(target, "min_range", 0, 64, &min_range);
    ReadNamedInteger(target, "max_range", 1, 64, &max_range);

    static std::uint64_t tiles[64 * 64];
    std::uint32_t vector[4] = {64 * 64, 0, 0, 0};
    *reinterpret_cast<std::uint64_t**>(vector + 2) = tiles;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const int dx = x - source.x;
            const int dy = y - source.y;
            const int distance_x = dx < 0 ? -dx : dx;
            const int distance_y = dy < 0 ? -dy : dy;
            const int distance = distance_x > distance_y ? distance_x
                                                          : distance_y;
            if (distance < min_range || distance > max_range) {
                continue;
            }
            tiles[vector[1]++] = PackBoardPosition({x, y});
        }
    }
    if (vector[1] == 0) {
        return false;
    }

    void* destination = static_cast<void*>(static_cast<char*>(ability) +
                                           kAbilityTargetListOffset);
    g_custom_vector_assign(destination, vector);
    return true;
}
