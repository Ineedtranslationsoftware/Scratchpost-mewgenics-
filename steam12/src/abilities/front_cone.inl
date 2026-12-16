constexpr const char* kConeProbeOwner = "ClassGimmicks.ConeProbe";
TacticsObjectDirectionFn g_vanilla_tactics_direction = nullptr;

volatile LONG g_cone_probe_calls = 0;
volatile LONG g_cone_probe_valid_calls = 0;
volatile LONG g_cone_move_facing_logs = 0;
volatile LONG g_cone_cache_logs = 0;
volatile LONG g_cone_faction_logs = 0;

struct ConeUnit {
    void* character;
    BoardPosition position;
    int facing;
};

void LogConeMoveFacing(const void* object, const BoardPosition& before,
                       const BoardPosition& after, int before_facing,
                       int after_facing) {
    if (!g_log || !object ||
        InterlockedIncrement(&g_cone_move_facing_logs) > 64) {
        return;
    }
    unsigned char type = 0xFF;
    if (!IsReadableAddress(static_cast<const char*>(object) +
                               kTacticsObjectTypeOffset + sizeof(type),
                           sizeof(type)) ||
        (type = *reinterpret_cast<const unsigned char*>(
             static_cast<const char*>(object) + kTacticsObjectTypeOffset)) !=
            3) {
        return;
    }
    void* character = nullptr;
    ReadTacticsObjectCharacter(object, &character);
    char message[320];
    message[0] = 0;
    SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                "move_facing object=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       reinterpret_cast<std::uintptr_t>(object));
    cursor = AppendText(message, cursor, sizeof(message), " character=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       reinterpret_cast<std::uintptr_t>(character));
    cursor = AppendText(message, cursor, sizeof(message), " from=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       static_cast<std::uintptr_t>(before.x));
    cursor = AppendText(message, cursor, sizeof(message), ",");
    cursor = AppendHex(message, cursor, sizeof(message),
                       static_cast<std::uintptr_t>(before.y));
    cursor = AppendText(message, cursor, sizeof(message), " to=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       static_cast<std::uintptr_t>(after.x));
    cursor = AppendText(message, cursor, sizeof(message), ",");
    cursor = AppendHex(message, cursor, sizeof(message),
                       static_cast<std::uintptr_t>(after.y));
    cursor = AppendText(message, cursor, sizeof(message), " raw_before=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       static_cast<std::uintptr_t>(before_facing));
    cursor = AppendText(message, cursor, sizeof(message), " raw_after=");
    AppendHex(message, cursor, sizeof(message),
              static_cast<std::uintptr_t>(after_facing));
    Log(kConeProbeOwner, message);
}

void LogConeFaction(const void* character, bool is_enemy) {
    if (!g_log || !character ||
        InterlockedIncrement(&g_cone_faction_logs) > 32) {
        return;
    }
    char message[384];
    message[0] = 0;
    SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                "faction character=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       reinterpret_cast<std::uintptr_t>(character));
    static const int kFactionOffsets[] = {0x350, 0x354, 0x358, 0x35C};
    for (int offset : kFactionOffsets) {
        cursor = AppendText(message, cursor, sizeof(message), " +");
        cursor = AppendHex(message, cursor, sizeof(message),
                           static_cast<std::uintptr_t>(offset));
        cursor = AppendText(message, cursor, sizeof(message), "=");
        if (IsReadableAddress(static_cast<const char*>(character) + offset +
                                  sizeof(std::uint32_t),
                              sizeof(std::uint32_t))) {
            cursor = AppendHex(
                message, cursor, sizeof(message),
                *reinterpret_cast<const std::uint32_t*>(
                    static_cast<const char*>(character) + offset));
        } else {
            cursor = AppendText(message, cursor, sizeof(message), "?");
        }
    }
    cursor = AppendText(message, cursor, sizeof(message), " enemy=");
    AppendHex(message, cursor, sizeof(message), is_enemy ? 1 : 0);
    Log(kConeProbeOwner, message);
}

int CollectConeUnits(void* caster, ConeUnit* units, int capacity) {
    if (!caster || !units || capacity <= 0) {
        return 0;
    }
    void* caster_object = FindCharacterTacticsObject(caster);
    if (!caster_object ||
        !IsReadableAddress(static_cast<const char*>(caster_object) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        return 0;
    }
    void* grid = *reinterpret_cast<void**>(
        static_cast<char*>(caster_object) + kTacticsObjectGridOffset);
    if (!grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridHeightOffset +
                               sizeof(int),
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
            if (!objects || object_count > 16 ||
                (object_count != 0 && !IsReadableAddress(
                    objects, object_count * sizeof(void*)))) {
                continue;
            }
            for (std::uint32_t i = 0; i < object_count && count < capacity;
                 ++i) {
                const void* object = objects[i];
                unsigned char type = 0xFF;
                if (!object ||
                    !IsReadableAddress(static_cast<const char*>(object) +
                                           kTacticsObjectTypeOffset +
                                               sizeof(type),
                                       sizeof(type)) ||
                    (type = *reinterpret_cast<const unsigned char*>(
                         static_cast<const char*>(object) +
                         kTacticsObjectTypeOffset)) != 3) {
                    continue;
                }
                void* character = nullptr;
                BoardPosition position;
                if (!ReadTacticsObjectCharacter(object, &character) ||
                     character == caster ||
                     !ReadTacticsPosition(object, &position)) {
                    continue;
                }
                const bool is_enemy =
                    g_vanilla_character_is_enemy &&
                    g_vanilla_character_is_enemy(caster, character, 0);
                if (!is_enemy) {
                    continue;
                }
                int facing = 0;
                if (!ReadTacticsObjectFacing(object, &facing)) {
                    continue;
                }
                units[count].character = character;
                units[count].position = position;
                units[count].facing = facing;
                ++count;
            }
        }
    }
    return count;
}

bool ConeContainsTile(const BoardPosition& origin,
                      const BoardPosition& candidate, int facing,
                      int distance) {
    return REAT::Targeting::ConeContainsTile(origin, candidate, facing, distance);
}

constexpr int kConeCacheBoardSize = 10;
constexpr int kMaxConeCaches = 16;
struct ConeCache {
    const void* ability;
    void* caster;
    int distance;
    bool built;
    bool source_blocked;
    unsigned char blocked[kConeCacheBoardSize][kConeCacheBoardSize];
};
ConeCache g_cone_caches[kMaxConeCaches] = {};

void ClearConeCaches() {
    for (int i = 0; i < kMaxConeCaches; ++i) {
        g_cone_caches[i].ability = nullptr;
        g_cone_caches[i].caster = nullptr;
        g_cone_caches[i].distance = 0;
        g_cone_caches[i].built = false;
        g_cone_caches[i].source_blocked = false;
    }
}

ConeCache* FindConeCache(const void* ability, void* caster, int distance) {
    ConeCache* free_cache = nullptr;
    for (int i = 0; i < kMaxConeCaches; ++i) {
        ConeCache& cache = g_cone_caches[i];
        if (cache.ability == ability && cache.caster == caster &&
            cache.distance == distance) {
            return &cache;
        }
        if (!free_cache && !cache.ability) {
            free_cache = &cache;
        }
    }
    if (!free_cache) {
        free_cache = &g_cone_caches[0];
    }
    free_cache->ability = ability;
    free_cache->caster = caster;
    free_cache->distance = distance;
    free_cache->built = false;
    free_cache->source_blocked = false;
    return free_cache;
}

void InvalidateConeCache(const void* ability, void* caster, int distance) {
    if (!ability || !caster || distance <= 0) {
        return;
    }
    ConeCache* cache = FindConeCache(ability, caster, distance);
    cache->built = false;
    cache->source_blocked = false;
}

void BuildConeCache(ConeCache* cache) {
    if (!cache || cache->built) {
        return;
    }
    for (int y = 0; y < kConeCacheBoardSize; ++y) {
        for (int x = 0; x < kConeCacheBoardSize; ++x) {
            cache->blocked[y][x] = 0;
        }
    }
    cache->source_blocked = false;
    cache->built = true;
    if (UnitIsStealthed(cache->caster)) {
        return;
    }
    ConeUnit units[64];
    const int unit_count = CollectConeUnits(cache->caster, units, 64);
    for (int i = 0; i < unit_count; ++i) {
        if (UnitIsStealthed(units[i].character)) {
            continue;
        }
        for (int y = 0; y < kConeCacheBoardSize; ++y) {
            for (int x = 0; x < kConeCacheBoardSize; ++x) {
                BoardPosition candidate = {x, y};
                if (!ConeContainsTile(units[i].position, candidate,
                                      units[i].facing, cache->distance)) {
                    continue;
                }
                cache->blocked[y][x] = 1;
            }
        }
    }
    void* tactics = FindCharacterTacticsObject(cache->caster);
    BoardPosition source;
    if (tactics && ReadTacticsPosition(tactics, &source) &&
        source.x >= 0 && source.x < kConeCacheBoardSize && source.y >= 0 &&
        source.y < kConeCacheBoardSize) {
        cache->source_blocked = cache->blocked[source.y][source.x] != 0;
    }
}

bool ConeRestrictionAllows(void* ability, void* caster,
                           const BoardPosition& candidate,
                           std::uint64_t reference, int distance) {
    if (distance <= 0 || !caster) {
        return true;
    }
    ConeCache* cache = FindConeCache(ability, caster, distance);
    (void)reference;
    BuildConeCache(cache);
    if (candidate.x < 0 || candidate.x >= kConeCacheBoardSize ||
        candidate.y < 0 || candidate.y >= kConeCacheBoardSize) {
        return true;
    }
    return cache->blocked[candidate.y][candidate.x] == 0;
}

bool ReadProbeWord(const void* base, int offset, std::uintptr_t* value) {
    if (!base || !value || offset < 0 ||
        !IsReadableAddress(static_cast<const char*>(base) + offset +
                               sizeof(std::uintptr_t),
                           sizeof(std::uintptr_t))) {
        return false;
    }
    *value = *reinterpret_cast<const std::uintptr_t*>(
        static_cast<const char*>(base) + offset);
    return true;
}

void LogProbeWords(const char* label, const void* base, const int* offsets,
                   int count) {
    if (!label || !base || !offsets || count <= 0) {
        return;
    }
    char message[512];
    message[0] = 0;
    SIZE_T position = AppendText(message, 0, sizeof(message), label);
    for (int i = 0; i < count; ++i) {
        position = AppendText(message, position, sizeof(message), " +");
        position = AppendHex(message, position, sizeof(message),
                             static_cast<std::uintptr_t>(offsets[i]));
        position = AppendText(message, position, sizeof(message), "=");
        std::uintptr_t value = 0;
        if (ReadProbeWord(base, offsets[i], &value)) {
            position = AppendHex(message, position, sizeof(message), value);
        } else {
            position = AppendText(message, position, sizeof(message), "?");
        }
    }
    Log(kConeProbeOwner, message);
}

void LogConeProbeObject(const void* object) {
    if (!object) {
        return;
    }
    BoardPosition position;
    const bool has_position = ReadTacticsPosition(object, &position);
    void* character = nullptr;
    if (IsReadableAddress(static_cast<const char*>(object) +
                              kTacticsObjectCharacterOffset + sizeof(void*),
                          sizeof(void*))) {
        character = *reinterpret_cast<void* const*>(
            static_cast<const char*>(object) + kTacticsObjectCharacterOffset);
    }
    unsigned char type = 0xFF;
    if (IsReadableAddress(static_cast<const char*>(object) +
                              kTacticsObjectTypeOffset + sizeof(type),
                          sizeof(type))) {
        type = *reinterpret_cast<const unsigned char*>(
            static_cast<const char*>(object) + kTacticsObjectTypeOffset);
    }

    char message[320];
    message[0] = 0;
    SIZE_T cursor = AppendText(message, 0, sizeof(message), "object=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       reinterpret_cast<std::uintptr_t>(object));
    cursor = AppendText(message, cursor, sizeof(message), " character=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       reinterpret_cast<std::uintptr_t>(character));
    cursor = AppendText(message, cursor, sizeof(message), " type=");
    cursor = AppendHex(message, cursor, sizeof(message), type);
    cursor = AppendText(message, cursor, sizeof(message), " pos=");
    if (has_position) {
        cursor = AppendHex(message, cursor, sizeof(message),
                           static_cast<std::uintptr_t>(position.x));
        cursor = AppendText(message, cursor, sizeof(message), ",");
        cursor = AppendHex(message, cursor, sizeof(message),
                           static_cast<std::uintptr_t>(position.y));
    } else {
        cursor = AppendText(message, cursor, sizeof(message), "?");
    }
    Log(kConeProbeOwner, message);

    static const int kObjectOffsets[] = {
        0x48, 0x50, 0x58, 0x60, 0x68, 0x70, 0x78, 0x80, 0x88, 0x90, 0x98,
        0xA0,
    };
    LogProbeWords("object words", object, kObjectOffsets,
                  static_cast<int>(sizeof(kObjectOffsets) /
                                   sizeof(kObjectOffsets[0])));
    static const int kObjectClassifierOffsets[] = {
        0x00, 0x08, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40,
        0x60, 0x68, 0x70, 0x78, 0x80, 0x88, 0x90, 0x98, 0xA0,
    };
    LogProbeWords("object classifier", object, kObjectClassifierOffsets,
                  static_cast<int>(sizeof(kObjectClassifierOffsets) /
                                   sizeof(kObjectClassifierOffsets[0])));
    if (character) {
        static const int kCharacterOffsets[] = {
            0x18, 0x20, 0x28, 0x30, 0x38, 0x40, 0x48, 0x50, 0x58, 0x60,
            0x68, 0x70, 0x78, 0x80,
        };
        LogProbeWords("character words", character, kCharacterOffsets,
                      static_cast<int>(sizeof(kCharacterOffsets) /
                                       sizeof(kCharacterOffsets[0])));
        static const int kCharacterClassifierOffsets[] = {
            0x00, 0x08, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40,
            0x48, 0x50, 0x58, 0x60, 0x68, 0x70, 0x78, 0x80,
        };
        LogProbeWords("character classifier", character,
                      kCharacterClassifierOffsets,
                      static_cast<int>(sizeof(kCharacterClassifierOffsets) /
                                       sizeof(kCharacterClassifierOffsets[0])));
        static const int kCharacterTailOffsets[] = {
            0x88, 0x90, 0x98, 0xA0, 0xA8, 0xB0, 0xB8, 0xC0, 0xC8, 0xD0,
            0xD8, 0xE0, 0xE8, 0xF0, 0xF8, 0x100, 0x108, 0x110, 0x118,
            0x120,
        };
        LogProbeWords("character tail", character, kCharacterTailOffsets,
                      static_cast<int>(sizeof(kCharacterTailOffsets) /
                                       sizeof(kCharacterTailOffsets[0])));
    }
}

void LogConeProbe(void* ability) {
    if (!AbilityKeywords(ability)->debug_probe) {
        return;
    }
    if (InterlockedIncrement(&g_cone_probe_calls) > 32) {
        return;
    }

    const char* probe_id = "debug_probe";

    void* caster = nullptr;
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x10 +
                              sizeof(void*),
                          sizeof(void*))) {
        caster = *reinterpret_cast<void**>(static_cast<char*>(ability) +
                                           0x10);
    }
    const int target_cone = LookupFrontConeRestrictionDistance(ability, false);
    const int source_cone = LookupFrontConeRestrictionDistance(ability, true);
    char message[320];
    message[0] = 0;
    SIZE_T cursor = AppendText(message, 0, sizeof(message), "id=");
    cursor = AppendText(message, cursor, sizeof(message), probe_id);
    cursor = AppendText(message, cursor, sizeof(message), " ability=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       reinterpret_cast<std::uintptr_t>(ability));
    cursor = AppendText(message, cursor, sizeof(message), " caster=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       reinterpret_cast<std::uintptr_t>(caster));
    cursor = AppendText(message, cursor, sizeof(message), " target_cone=");
    cursor = AppendHex(message, cursor, sizeof(message),
                       static_cast<std::uintptr_t>(target_cone));
    cursor = AppendText(message, cursor, sizeof(message), " source_cone=");
    AppendHex(message, cursor, sizeof(message),
              static_cast<std::uintptr_t>(source_cone));
    Log(kConeProbeOwner, message);

    static const int kAbilityOffsets[] = {0x10, 0x18, 0x20, 0x28, 0x30,
                                          0x38, 0x40, 0x48, 0x50, 0x58};
    LogProbeWords("ability words", ability, kAbilityOffsets,
                  static_cast<int>(sizeof(kAbilityOffsets) /
                                   sizeof(kAbilityOffsets[0])));

    const auto* list = static_cast<const char*>(ability) +
                       kAbilityTargetListOffset;
    if (IsReadableAddress(list + 8, sizeof(void*)) &&
        IsReadableAddress(list + 4, sizeof(std::uint32_t))) {
        const std::uint32_t count =
            *reinterpret_cast<const std::uint32_t*>(list + 4);
        std::uint64_t* targets = *reinterpret_cast<std::uint64_t* const*>(
            list + 8);
        char target_message[160];
        target_message[0] = 0;
        cursor = AppendText(target_message, 0, sizeof(target_message),
                             "target_list count=");
        cursor = AppendHex(target_message, cursor, sizeof(target_message),
                           count);
        cursor = AppendText(target_message, cursor, sizeof(target_message),
                             " ptr=");
        AppendHex(target_message, cursor, sizeof(target_message),
                  reinterpret_cast<std::uintptr_t>(targets));
        Log(kConeProbeOwner, target_message);
        if (targets && count <= 128 &&
            IsReadableAddress(targets, count * sizeof(std::uint64_t))) {
            for (std::uint32_t i = 0; i < count; ++i) {
                BoardPosition target_position;
                if (!ReadBoardPosition(targets[i], &target_position)) {
                    continue;
                }
                char target_line[192];
                target_line[0] = 0;
                cursor = AppendText(target_line, 0, sizeof(target_line),
                                     "target[");
                cursor = AppendHex(target_line, cursor, sizeof(target_line), i);
                cursor = AppendText(target_line, cursor, sizeof(target_line),
                                    "] ptr=");
                cursor = AppendHex(target_line, cursor, sizeof(target_line),
                                   targets[i]);
                cursor = AppendText(target_line, cursor, sizeof(target_line),
                                    " pos=");
                cursor = AppendHex(target_line, cursor, sizeof(target_line),
                                   static_cast<std::uintptr_t>(
                                       target_position.x));
                cursor = AppendText(target_line, cursor, sizeof(target_line),
                                    ",");
                AppendHex(target_line, cursor, sizeof(target_line),
                          static_cast<std::uintptr_t>(target_position.y));
                Log(kConeProbeOwner, target_line);
            }
        }
    }

    if (!caster) {
        return;
    }
    void* tactics = FindCharacterTacticsObject(caster);
    if (!tactics ||
        !IsReadableAddress(static_cast<const char*>(tactics) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        Log(kConeProbeOwner, "caster had no readable tactics grid");
        return;
    }
    void* grid = *reinterpret_cast<void**>(static_cast<char*>(tactics) +
                                           kTacticsObjectGridOffset);
    if (!grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridHeightOffset +
                               sizeof(int),
                           sizeof(int))) {
        Log(kConeProbeOwner, "caster grid was null or unreadable");
        return;
    }
    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    char grid_message[160];
    grid_message[0] = 0;
    cursor = AppendText(grid_message, 0, sizeof(grid_message), "grid=");
    cursor = AppendHex(grid_message, cursor, sizeof(grid_message),
                       reinterpret_cast<std::uintptr_t>(grid));
    cursor = AppendText(grid_message, cursor, sizeof(grid_message), " size=");
    cursor = AppendHex(grid_message, cursor, sizeof(grid_message),
                       static_cast<std::uintptr_t>(width));
    cursor = AppendText(grid_message, cursor, sizeof(grid_message), "x");
    AppendHex(grid_message, cursor, sizeof(grid_message),
              static_cast<std::uintptr_t>(height));
    Log(kConeProbeOwner, grid_message);
    if (width <= 0 || width > 64 || height <= 0 || height > 64 ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset +
                               sizeof(void*),
                           sizeof(void*))) {
        return;
    }
    const void* cells = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells) {
        return;
    }
    LogConeProbeObject(tactics);
    int logged_objects = 0;
    int animated_objects = 0;
    const void* first_non_animated = nullptr;
    for (int y = 0; y < height && logged_objects < 32; ++y) {
        for (int x = 0; x < width && logged_objects < 32; ++x) {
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
            if (!objects || object_count > 16 ||
                (object_count != 0 && !IsReadableAddress(
                    objects, object_count * sizeof(void*)))) {
                continue;
            }
            for (std::uint32_t i = 0; i < object_count && logged_objects < 32;
                 ++i) {
                if (objects[i]) {
                    unsigned char type = 0xFF;
                    if (IsReadableAddress(
                            static_cast<const char*>(objects[i]) +
                                kTacticsObjectTypeOffset + sizeof(type),
                            sizeof(type))) {
                        type = *reinterpret_cast<const unsigned char*>(
                            static_cast<const char*>(objects[i]) +
                            kTacticsObjectTypeOffset);
                    }
                    if (type == 3) {
                        LogConeProbeObject(objects[i]);
                        ++logged_objects;
                        ++animated_objects;
                    } else if (!first_non_animated) {
                        first_non_animated = objects[i];
                    }
                }
            }
        }
    }
    char summary[160];
    summary[0] = 0;
    cursor = AppendText(summary, 0, sizeof(summary), "animated_objects=");
    cursor = AppendHex(summary, cursor, sizeof(summary),
                       static_cast<std::uintptr_t>(animated_objects));
    cursor = AppendText(summary, cursor, sizeof(summary), " first_other=");
    AppendHex(summary, cursor, sizeof(summary),
              reinterpret_cast<std::uintptr_t>(first_non_animated));
    Log(kConeProbeOwner, summary);
    if (animated_objects == 0 && first_non_animated) {
        LogConeProbeObject(first_non_animated);
    }
}

void LogConeProbeTargetValid(void* ability, std::uint64_t target,
                             std::uint64_t reference, bool result) {
    if (!AbilityKeywords(ability)->debug_probe) {
        return;
    }
    if (InterlockedIncrement(&g_cone_probe_valid_calls) > 128) {
        return;
    }
    const char* probe_id = "debug_probe";
    BoardPosition target_position;
    BoardPosition reference_position;
    const bool has_target = ReadBoardPosition(target, &target_position);
    const bool has_reference = ReadBoardPosition(reference, &reference_position);
    char message[320];
    message[0] = 0;
    SIZE_T cursor = AppendText(message, 0, sizeof(message), "id=");
    cursor = AppendText(message, cursor, sizeof(message), probe_id);
    cursor = AppendText(message, cursor, sizeof(message), " valid=");
    cursor = AppendHex(message, cursor, sizeof(message), result ? 1 : 0);
    cursor = AppendText(message, cursor, sizeof(message), " target=");
    cursor = AppendHex(message, cursor, sizeof(message), target);
    cursor = AppendText(message, cursor, sizeof(message), " reference=");
    cursor = AppendHex(message, cursor, sizeof(message), reference);
    cursor = AppendText(message, cursor, sizeof(message), " target_pos=");
    if (has_target) {
        cursor = AppendHex(message, cursor, sizeof(message),
                           static_cast<std::uintptr_t>(target_position.x));
        cursor = AppendText(message, cursor, sizeof(message), ",");
        cursor = AppendHex(message, cursor, sizeof(message),
                           static_cast<std::uintptr_t>(target_position.y));
    } else {
        cursor = AppendText(message, cursor, sizeof(message), "?");
    }
    cursor = AppendText(message, cursor, sizeof(message), " reference_pos=");
    if (has_reference) {
        cursor = AppendHex(message, cursor, sizeof(message),
                           static_cast<std::uintptr_t>(reference_position.x));
        cursor = AppendText(message, cursor, sizeof(message), ",");
        AppendHex(message, cursor, sizeof(message),
                  static_cast<std::uintptr_t>(reference_position.y));
    } else {
        AppendText(message, cursor, sizeof(message), "?");
    }
    Log(kConeProbeOwner, message);
}

bool ConeSourceRestrictionAllowed(const void* ability) {
    const int distance = LookupFrontConeRestrictionDistance(ability, true);
    if (distance <= 0 || !ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10 +
                               sizeof(void*),
                           sizeof(void*))) {
        return true;
    }
    void* caster = *reinterpret_cast<void**>(
        static_cast<char*>(const_cast<void*>(ability)) + 0x10);
    void* tactics = FindCharacterTacticsObject(caster);
    BoardPosition source;
    if (!tactics || !ReadTacticsPosition(tactics, &source)) {
        return true;
    }
    return ConeRestrictionAllows(const_cast<void*>(ability), caster, source,
                                 PackBoardPosition(source), distance);
}
