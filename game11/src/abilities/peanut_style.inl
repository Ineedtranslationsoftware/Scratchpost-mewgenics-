volatile LONG g_logged_peanut_target_valid_install_state = 0;
constexpr int kPeanutUnitCacheEntries = 8;
struct PeanutUnitCacheEntry {
    const void* ability;
    const void* caster;
    int count;
    BoardPosition positions[64];
};
PeanutUnitCacheEntry g_peanut_unit_cache[kPeanutUnitCacheEntries] = {};
int g_peanut_unit_cache_next = 0;

bool IsPeanutStyleUnit(const void* object, const void* caster_object,
                       BoardPosition* position) {
    if (!object || object == caster_object || !position ||
        !IsReadableAddress(static_cast<const char*>(object) +
                               kTacticsObjectCatDataOffset + sizeof(void*),
                           sizeof(void*)) ||
        !IsReadableAddress(static_cast<const char*>(object) +
                               kTacticsObjectTypeOffset + sizeof(char),
                           sizeof(char))) {
        return false;
    }

    if (*reinterpret_cast<const void* const*>(
            static_cast<const char*>(object) + kTacticsObjectCatDataOffset) ==
        nullptr) {
        return false;
    }
    if (*reinterpret_cast<const unsigned char*>(static_cast<const char*>(
            object) + kTacticsObjectTypeOffset) != 3) {
        return false;
    }

    if (IsReadableAddress(static_cast<const char*>(object) +
                              kTacticsObjectCharacterOffset + sizeof(void*),
                          sizeof(void*))) {
        const void* character = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(object) + kTacticsObjectCharacterOffset);
        if (character &&
            IsReadableAddress(static_cast<const char*>(character) +
                                  kCharacterCurrentHealthOffset + sizeof(int),
                              sizeof(int)) &&
            *reinterpret_cast<const int*>(static_cast<const char*>(character) +
                                          kCharacterCurrentHealthOffset) <= 0) {
            return false;
        }
    }

    return ReadTacticsPosition(object, position);
}

int CollectPeanutStyleUnits(const void* ability, const void* caster,
                            BoardPosition* positions, int capacity) {
    if (!ability || !positions || capacity <= 0 ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x20 +
                               sizeof(void*),
                           sizeof(void*))) {
        return 0;
    }

    const void* grid = nullptr;
    if (caster) {
        void* caster_tactics = FindCharacterTacticsObject(
            const_cast<void*>(caster));
        if (caster_tactics &&
            IsReadableAddress(static_cast<const char*>(caster_tactics) +
                                  kTacticsObjectGridOffset + sizeof(void*),
                              sizeof(void*))) {
            grid = *reinterpret_cast<const void* const*>(
                static_cast<const char*>(caster_tactics) +
                kTacticsObjectGridOffset);
        }
    }
    if (!grid && IsReadableAddress(static_cast<const char*>(ability) + 0x20 +
                                       sizeof(void*),
                                   sizeof(void*))) {
        grid = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(ability) + 0x20);
    }
    if (!grid || !IsReadableAddress(static_cast<const char*>(grid) +
                                        kGridHeightOffset + sizeof(int),
                                    sizeof(int))) {
        return 0;
    }

    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    if (width <= 0 || width > 64 || height <= 0 || height > 64 ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset +
                               sizeof(void*),
                           sizeof(void*))) {
        return 0;
    }

    const void* cells = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells) {
        return 0;
    }

    const void* caster_object = caster
                                    ? FindCharacterTacticsObject(
                                          const_cast<void*>(caster))
                                    : nullptr;
    int count = 0;
    for (int y = 0; y < height && count < capacity; ++y) {
        for (int x = 0; x < width && count < capacity; ++x) {
            const auto* cell = static_cast<const char*>(cells) +
                               (y * width + x) * kGridCellStride;
            if (!IsReadableAddress(cell + kGridCellObjectsOffset +
                                        sizeof(void*),
                                    sizeof(void*)) ||
                !IsReadableAddress(cell + kGridCellObjectCountOffset +
                                       sizeof(std::uint32_t),
                                   sizeof(std::uint32_t))) {
                continue;
            }

            const void** objects = *reinterpret_cast<const void***>(
                const_cast<char*>(cell) + kGridCellObjectsOffset);
            const std::uint32_t object_count = *reinterpret_cast<
                const std::uint32_t*>(cell + kGridCellObjectCountOffset);
            if (!objects || object_count > 128 ||
                (object_count != 0 && !IsReadableAddress(
                    objects, object_count * sizeof(void*)))) {
                continue;
            }

            for (std::uint32_t i = 0; i < object_count && count < capacity;
                 ++i) {
                BoardPosition position;
                if (IsPeanutStyleUnit(objects[i], caster_object, &position)) {
                    if (CustomRestrictionEnemiesOnly(ability)) {
                        if (!IsReadableAddress(static_cast<const char*>(objects[i]) +
                                                   kTacticsObjectCharacterOffset,
                                               sizeof(void*))) {
                            continue;
                        }
                        const void* character = *reinterpret_cast<const void* const*>(
                            static_cast<const char*>(objects[i]) + kTacticsObjectCharacterOffset);
                        if (!caster || !character ||
                            !IsReadableAddress(static_cast<const char*>(caster) + kCharacterFactionOffset, sizeof(int)) ||
                            !IsReadableAddress(static_cast<const char*>(character) + kCharacterFactionOffset, sizeof(int))) {
                            continue;
                        }
                        const int caster_side = *reinterpret_cast<const int*>(
                            static_cast<const char*>(caster) + kCharacterFactionOffset);
                        const int unit_side = *reinterpret_cast<const int*>(
                            static_cast<const char*>(character) + kCharacterFactionOffset);
                        if ((caster_side == 2) == (unit_side == 2)) {
                            continue;
                        }
                    }
                    positions[count++] = position;
                }
            }
        }
    }
    return count;
}

void ClearPeanutUnitCache() {
    for (int i = 0; i < kPeanutUnitCacheEntries; ++i) {
        g_peanut_unit_cache[i].ability = nullptr;
        g_peanut_unit_cache[i].caster = nullptr;
        g_peanut_unit_cache[i].count = 0;
    }
    g_peanut_unit_cache_next = 0;
}

int CollectCachedPeanutStyleUnits(const void* ability, const void* caster,
                                  BoardPosition* positions, int capacity) {
    if (!positions || capacity <= 0) {
        return 0;
    }
    for (int i = 0; i < kPeanutUnitCacheEntries; ++i) {
        PeanutUnitCacheEntry& entry = g_peanut_unit_cache[i];
        if (entry.ability == ability && entry.caster == caster) {
            const int count = entry.count < capacity ? entry.count : capacity;
            for (int j = 0; j < count; ++j) {
                positions[j] = entry.positions[j];
            }
            return count;
        }
    }

    PeanutUnitCacheEntry& entry =
        g_peanut_unit_cache[g_peanut_unit_cache_next];
    g_peanut_unit_cache_next =
        (g_peanut_unit_cache_next + 1) % kPeanutUnitCacheEntries;
    entry.ability = ability;
    entry.caster = caster;
    entry.count = CollectPeanutStyleUnits(ability, caster, entry.positions,
                                          64);
    const int count = entry.count < capacity ? entry.count : capacity;
    for (int j = 0; j < count; ++j) {
        positions[j] = entry.positions[j];
    }
    return count;
}

bool PeanutStyleDestinationAllowed(const BoardPosition& destination,
                                   const BoardPosition* units, int unit_count,
                                   int minimum_distance) {
    return REAT::Targeting::PeanutStyleDestinationAllowed(destination, units, unit_count, minimum_distance);
}

bool __fastcall Hook_AbilityTargetValid(void* ability,
                                           std::uint64_t target,
                                           std::uint64_t reference);

void InstallAbilityTargetValidHook(void* ability) {
    if (!ability || g_original_ability_target_valid || !g_install_hook ||
        !g_game_base || !IsReadableAddress(ability, sizeof(void*))) {
        return;
    }

    void** vtable = *reinterpret_cast<void***>(ability);
    if (!vtable || !IsReadableAddress(
                       vtable + kAbilityTargetValidVtableOffset / sizeof(void*),
                       sizeof(void*))) {
        return;
    }

    const SIZE_T slot = kAbilityTargetValidVtableOffset / sizeof(void*);
    auto target_valid = reinterpret_cast<AbilityTargetValidFn>(vtable[slot]);
    const auto target_address = reinterpret_cast<std::uintptr_t>(target_valid);
    if (!IsExecutableAddress(target_valid, 16) || target_address < g_game_base ||
        target_address - g_game_base > 0xFFFFFFFFu) {
        return;
    }

    void* original = nullptr;
    if (g_install_hook(static_cast<std::uint32_t>(target_address - g_game_base),
                       0, reinterpret_cast<void*>(&Hook_AbilityTargetValid),
                       &original, 30, kSculptureOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_ability_target_valid =
            reinterpret_cast<AbilityTargetValidFn>(original);
        LogOnce(&g_logged_peanut_target_valid_install_state, kSculptureOwner,
                "installed Ability::TargetIsValid code hook");
    } else {
        LogOnce(&g_logged_peanut_target_valid_install_state, kSculptureOwner,
                "failed to install Ability::TargetIsValid code hook");
    }
}

bool PeanutStyleTriggerAllowed(const void* ability, const void* turn_action) {
    const int minimum_distance = CustomRestrictionDistance(ability);
    if (minimum_distance == 0 || !turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10,
                           sizeof(std::uint64_t))) {
        return true;
    }

    const std::uint64_t raw_destination = *reinterpret_cast<const std::uint64_t*>(
        static_cast<const char*>(turn_action) + 0x10);
    BoardPosition destination;
    if (!ReadBoardPosition(raw_destination, &destination)) {
        return true;
    }

    const void* caster = nullptr;
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x10 +
                              sizeof(void*),
                          sizeof(void*))) {
        caster = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(ability) + 0x10);
    }
    BoardPosition units[64];
    const int unit_count =
        CollectCachedPeanutStyleUnits(ability, caster, units, 64);
    return PeanutStyleDestinationAllowed(destination, units, unit_count,
                                          minimum_distance);
}
