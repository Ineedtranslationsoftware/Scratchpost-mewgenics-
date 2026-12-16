struct BoardPosition {
    int x;
    int y;
};

int ReadHealthPlusShield(void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<char*>(character) +
                               kCharacterCurrentHealthOffset, 8)) {
        return 0;
    }
    return *reinterpret_cast<const int*>(static_cast<char*>(character) +
                                         kCharacterCurrentHealthOffset) +
           *reinterpret_cast<const int*>(static_cast<char*>(character) + 0x4B4);
}

bool ReadBoardPosition(std::uint64_t packed, BoardPosition* out) {
    if (!out) {
        return false;
    }
    out->x = static_cast<int>(static_cast<std::uint32_t>(packed));
    out->y = static_cast<int>(static_cast<std::uint32_t>(packed >> 32));
    return true;
}

std::uint64_t PackBoardPosition(const BoardPosition& position) {
    return static_cast<std::uint64_t>(static_cast<std::uint32_t>(position.x)) |
           (static_cast<std::uint64_t>(static_cast<std::uint32_t>(position.y))
            << 32);
}

void* FindCharacterTacticsObject(void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kCharacterLiveTacticsObjectOffset,
                           sizeof(void*))) {
        return nullptr;
    }
    void* tactics_object = *reinterpret_cast<void**>(
        static_cast<char*>(character) + kCharacterLiveTacticsObjectOffset);
    if (!tactics_object ||
        !IsReadableAddress(static_cast<const char*>(tactics_object) +
                               kTacticsObjectPositionOffset,
                           sizeof(void*))) {
        return nullptr;
    }
    return tactics_object;
}

bool ReadTacticsObjectCharacter(const void* object, void** character);

bool ReadBoardCellObjects(void* reference_character, const BoardPosition& position,
                          const void* const** objects_out, std::uint32_t* count_out) {
    void* tactics = FindCharacterTacticsObject(reference_character);
    if (!tactics ||
        !IsReadableAddress(static_cast<const char*>(tactics) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        return false;
    }
    void* grid = *reinterpret_cast<void**>(
        static_cast<char*>(tactics) + kTacticsObjectGridOffset);
    if (!grid || position.x < 0 || position.y < 0 ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridWidthOffset +
                               sizeof(int),
                           sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridHeightOffset +
                               sizeof(int),
                           sizeof(int))) {
        return false;
    }
    const int width =
        *reinterpret_cast<const int*>(static_cast<const char*>(grid) +
                                      kGridWidthOffset);
    const int height =
        *reinterpret_cast<const int*>(static_cast<const char*>(grid) +
                                      kGridHeightOffset);
    if (position.x >= width || position.y >= height || width <= 0 ||
        width > 64 || height <= 0 || height > 64 ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset +
                               sizeof(void*),
                           sizeof(void*))) {
        return false;
    }
    const void* cells = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells) {
        return false;
    }
    const auto* cell = static_cast<const char*>(cells) +
                       (position.y * width + position.x) * kGridCellStride;
    if (!IsReadableAddress(cell + kGridCellObjectsOffset + sizeof(void*),
                            sizeof(void*)) ||
        !IsReadableAddress(cell + kGridCellObjectCountOffset +
                               sizeof(std::uint32_t),
                           sizeof(std::uint32_t))) {
        return false;
    }
    const void* const* objects = *reinterpret_cast<const void* const* const*>(
        cell + kGridCellObjectsOffset);
    const std::uint32_t object_count = *reinterpret_cast<const std::uint32_t*>(
        cell + kGridCellObjectCountOffset);
    if (!objects || object_count > 16 ||
        !IsReadableAddress(objects, object_count * sizeof(void*))) {
        return false;
    }
    *objects_out = objects;
    *count_out = object_count;
    return true;
}

int TacticsObjectLayer(const void* object) {
    if (!object ||
        !IsReadableAddress(static_cast<const char*>(object) +
                               kTacticsObjectTypeOffset + 1,
                           1)) {
        return -1;
    }
    return *reinterpret_cast<const unsigned char*>(
        static_cast<const char*>(object) + kTacticsObjectTypeOffset);
}

void* FindCharacterAtPosition(void* reference_character,
                              const BoardPosition& position) {
    const void* const* objects = nullptr;
    std::uint32_t object_count = 0;
    if (!ReadBoardCellObjects(reference_character, position, &objects,
                              &object_count)) {
        return nullptr;
    }
    for (std::uint32_t i = 0; i < object_count; ++i) {
        const void* object = objects[i];
        if (TacticsObjectLayer(object) != kTacticsLayerCharacters) {
            continue;
        }
        void* character = nullptr;
        if (ReadTacticsObjectCharacter(object, &character)) {
            return character;
        }
    }
    return nullptr;
}

void* FindBlockerAtPosition(void* reference_character,
                            const BoardPosition& position) {
    const void* const* objects = nullptr;
    std::uint32_t object_count = 0;
    if (!ReadBoardCellObjects(reference_character, position, &objects,
                              &object_count)) {
        return nullptr;
    }
    void* piece = nullptr;
    for (std::uint32_t i = 0; i < object_count; ++i) {
        const void* object = objects[i];
        const int layer = TacticsObjectLayer(object);
        void* character = nullptr;
        if ((layer != kTacticsLayerCharacters && layer != kTacticsLayerAll) ||
            !ReadTacticsObjectCharacter(object, &character)) {
            continue;
        }
        if (layer == kTacticsLayerCharacters) {
            return character;
        }
        if (!piece) {
            piece = character;
        }
    }
    return piece;
}

bool ReadTacticsGridSize(void* reference_character, int* width_out,
                          int* height_out) {
    void* tactics = FindCharacterTacticsObject(reference_character);
    if (!tactics || !width_out || !height_out ||
        !IsReadableAddress(static_cast<const char*>(tactics) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        return false;
    }
    void* grid = *reinterpret_cast<void**>(
        static_cast<char*>(tactics) + kTacticsObjectGridOffset);
    if (!grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridWidthOffset +
                               sizeof(int),
                           sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridHeightOffset +
                               sizeof(int),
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
    *width_out = width;
    *height_out = height;
    return true;
}

bool ReadTacticsObjectCharacter(const void* object, void** character) {
    if (!object || !character ||
        !IsReadableAddress(static_cast<const char*>(object) +
                               kTacticsObjectCharacterOffset + sizeof(void*),
                           sizeof(void*))) {
        return false;
    }
    *character = *reinterpret_cast<void* const*>(
        static_cast<const char*>(object) + kTacticsObjectCharacterOffset);
    return *character != nullptr;
}

bool ReadTacticsObjectFacingVector(const void* object, int* x, int* y) {
    if (!object || !x || !y) {
        return false;
    }
    void* character = nullptr;
    if (!ReadTacticsObjectCharacter(object, &character) ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kCharacterFacingOffset + sizeof(int) * 2,
                           sizeof(int) * 2)) {
        return false;
    }

    *x = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterFacingOffset);
    *y = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterFacingOffset +
        sizeof(int));
    return (*x == 0 && (*y == -1 || *y == 1)) ||
           (*y == 0 && (*x == -1 || *x == 1));
}

bool ReadTacticsObjectFacing(const void* object, int* facing) {
    if (!facing) {
        return false;
    }
    int x = 0;
    int y = 0;
    if (!ReadTacticsObjectFacingVector(object, &x, &y)) {
        return false;
    }
    if (x == 0 && y == -1) {
        *facing = 0;
    } else if (x == 1 && y == 0) {
        *facing = 1;
    } else if (x == 0 && y == 1) {
        *facing = 2;
    } else if (x == -1 && y == 0) {
        *facing = 3;
    } else {
        return false;
    }
    return true;
}

bool ReadTacticsPosition(const void* object, BoardPosition* out) {
    if (!object || !out ||
        !IsReadableAddress(static_cast<const char*>(object) +
                               kTacticsObjectPositionOffset,
                           sizeof(std::uint64_t))) {
        return false;
    }
    return ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(
                                 static_cast<const char*>(object) +
                                 kTacticsObjectPositionOffset),
                             out);
}
