int CollectBoardUnits(void* reference, void** out, int max) {
    void* grid = ReadNativeAuraGrid(reference);
    if (!grid || !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset, sizeof(void*))) {
        return 0;
    }
    const int width = *reinterpret_cast<const int*>(static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(static_cast<const char*>(grid) + kGridHeightOffset);
    const char* cells = *reinterpret_cast<const char* const*>(static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells || width <= 0 || width > 64 || height <= 0 || height > 64) {
        return 0;
    }
    int count = 0;
    for (int c = 0; c < width * height && count < max; ++c) {
        const char* cell = cells + c * kGridCellStride;
        if (!IsReadableAddress(cell, kGridCellStride)) {
            continue;
        }
        const void* const* objects = *reinterpret_cast<const void* const* const*>(cell + kGridCellObjectsOffset);
        const std::uint32_t object_count = *reinterpret_cast<const std::uint32_t*>(cell + kGridCellObjectCountOffset);
        if (!objects || object_count > 16 || !IsReadableAddress(objects, object_count * sizeof(void*))) {
            continue;
        }
        for (std::uint32_t i = 0; i < object_count && count < max; ++i) {
            void* unit = nullptr;
            if (!objects[i] || !ReadTacticsObjectCharacter(objects[i], &unit) || !unit) {
                continue;
            }
            bool seen = false;
            for (int k = 0; k < count && !seen; ++k) seen = out[k] == unit;
            if (!seen) {
                out[count++] = unit;
            }
        }
    }
    return count;
}

void StandBattleStartTagStatus(void* owner, const void* power) {
    const void* block = GonNodeType(power) == 3 ? GonFieldNode(power, "battle_start_tag_status") : nullptr;
    char tag[kIdBufSize] = {};
    char status[kIdBufSize] = {};
    int stacks = 1;
    if (GonNodeType(block) != 3 || !ReadGonFieldString(block, "tag", tag, sizeof(tag)) || !tag[0] ||
        !ReadGonFieldString(block, "status", status, sizeof(status)) || !status[0]) {
        return;
    }
    if (!ReadGonSignedInt(block, "stacks", 1, 99, &stacks)) stacks = 1;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(owner, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        if (UnitDataHasTag(units[i], tag) > 0) {
            DispatchStatusThroughChain(units[i], status, stacks, owner);
        }
    }
}

void StandBattleStartTopFoeStatus(void* owner, const void* power) {
    const void* block = GonNodeType(power) == 3 ? GonFieldNode(power, "battle_start_top_foe_status") : nullptr;
    char status[kIdBufSize] = {};
    int stacks = 1;
    if (GonNodeType(block) != 3 || !ReadGonFieldString(block, "status", status, sizeof(status)) || !status[0]) {
        return;
    }
    if (!ReadGonSignedInt(block, "stacks", 1, 99, &stacks)) stacks = 1;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(owner, units, kMaxUnits);
    void* top = nullptr;
    int top_health = 0;
    for (int i = 0; i < n; ++i) {
        int health = 0;
        const unsigned char* inanimate = static_cast<const unsigned char*>(units[i]) + kCharacterBounceExcludedOffset;
        if (!StandUnitIsFoe(owner, units[i]) || !ReadAt(units[i], kCharacterCurrentHealthOffset, &health) ||
            health <= top_health || (IsReadableAddress(inanimate, 1) && *inanimate != 0)) {
            continue;
        }
        top = units[i];
        top_health = health;
    }
    if (top) {
        DispatchStatusThroughChain(top, status, stacks, owner);
    }
}

void StandBattleStartFoesStatus(void* owner, const void* power) {
    const void* block = GonNodeType(power) == 3 ? GonFieldNode(power, "battle_start_foes_status") : nullptr;
    char status[kIdBufSize] = {};
    int stacks = 1;
    if (GonNodeType(block) != 3 || !ReadGonFieldString(block, "status", status, sizeof(status)) || !status[0]) {
        return;
    }
    if (!ReadGonSignedInt(block, "stacks", 1, 99, &stacks)) stacks = 1;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(owner, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        int health = 0;
        const unsigned char* inanimate = static_cast<const unsigned char*>(units[i]) + kCharacterBounceExcludedOffset;
        if (StandUnitIsFoe(owner, units[i]) && ReadAt(units[i], kCharacterCurrentHealthOffset, &health) &&
            health > 0 && !(IsReadableAddress(inanimate, 1) && *inanimate != 0)) {
            DispatchStatusThroughChain(units[i], status, stacks, owner);
        }
    }
}

void StandBattleStartOwnerStatus(void* owner, const void* power) {
    const void* block = GonNodeType(power) == 3 ? GonFieldNode(power, "battle_start_owner_status") : nullptr;
    char status[kIdBufSize] = {};
    int stacks = 1;
    if (GonNodeType(block) != 3 || !ReadGonFieldString(block, "status", status, sizeof(status)) || !status[0]) {
        return;
    }
    if (!ReadGonSignedInt(block, "stacks", 1, 99, &stacks)) stacks = 1;
    DispatchStatusThroughChain(owner, status, stacks, owner);
}
