struct MirrorMover {
    void* object;
    BoardPosition anchor;
    int min_x, min_y, max_x, max_y;
    BoardPosition target;
    BoardPosition placed;
    bool done;
};

bool MirrorFootprintFree(const bool* claimed, int width, int height, int x, int y,
                         int w, int h) {
    if (x < 0 || y < 0 || x + w > width || y + h > height) {
        return false;
    }
    for (int yy = y; yy < y + h; ++yy) {
        for (int xx = x; xx < x + w; ++xx) {
            if (claimed[yy * width + xx]) {
                return false;
            }
        }
    }
    return true;
}

void MirrorClaimFootprint(bool* claimed, int width, int x, int y, int w, int h) {
    for (int yy = y; yy < y + h; ++yy) {
        for (int xx = x; xx < x + w; ++xx) {
            claimed[yy * width + xx] = true;
        }
    }
}

struct MirrorSlide {
    void* character;
    void* tactics;
    char* node;
    std::uint64_t tile;
    double from_x, from_y, to_x, to_y;
    bool spin;
    double pivot_x, pivot_y, fix_x, fix_y;
    double hop, rest_height;
    DWORD start;
    DWORD ms;
};
constexpr DWORD kMirrorSpinMs = 1500;
constexpr double kMirrorSpinTurn = -3.14159265358979;
constexpr int kMaxMirrorSlides = 128;
MirrorSlide g_mirror_slides[kMaxMirrorSlides] = {};
int g_mirror_slide_count = 0;
volatile LONG g_logged_mirror_node_differs = 0;

void DropMirrorSlide(int i) {
    MirrorSlide& slide = g_mirror_slides[i];
    if (slide.hop > 0.0 && IsWritableAddress(slide.node + 0x88, sizeof(double))) {
        *reinterpret_cast<double*>(slide.node + 0x88) = slide.rest_height;
    }
    g_mirror_slides[i] = g_mirror_slides[--g_mirror_slide_count];
}

char* CharacterPositionNode(void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<char*>(character) + 0x38, sizeof(void*))) {
        return nullptr;
    }
    char* node = *reinterpret_cast<char**>(static_cast<char*>(character) + 0x38);
    if (!node || !IsWritableAddress(node + 0x80, sizeof(double) * 3)) {
        return nullptr;
    }
    return node;
}

bool StepMirrorSlide(int i, DWORD now) {
    MirrorSlide& slide = g_mirror_slides[i];
    const char* tactics = static_cast<const char*>(slide.tactics);
    const bool same_tile =
        IsReadableAddress(tactics + kTacticsObjectPositionOffset, sizeof(std::uint64_t)) &&
        *reinterpret_cast<const std::uint64_t*>(tactics + kTacticsObjectPositionOffset) ==
            slide.tile;
    if (!IsWritableAddress(slide.node + 0x80, sizeof(double) * 3)) {
        g_mirror_slides[i] = g_mirror_slides[--g_mirror_slide_count];
        return false;
    }
    if (!same_tile) {
        DropMirrorSlide(i);
        return false;
    }
    double* x = reinterpret_cast<double*>(slide.node + 0x80);
    double* y = reinterpret_cast<double*>(slide.node + 0x90);
    const DWORD age = now - slide.start;
    if (age >= slide.ms) {
        *x = slide.to_x;
        *y = slide.to_y;
        DropMirrorSlide(i);
        return false;
    }
    double u = static_cast<double>(age) / slide.ms;
    if (slide.hop > 0.0) {
        *x = slide.from_x + (slide.to_x - slide.from_x) * u;
        *y = slide.from_y + (slide.to_y - slide.from_y) * u;
        *reinterpret_cast<double*>(slide.node + 0x88) =
            slide.rest_height + slide.hop * 4.0 * u * (1.0 - u);
        return true;
    }
    u = u * u * (3.0 - 2.0 * u);
    if (slide.spin) {
        const double c = std::cos(kMirrorSpinTurn * u);
        const double s = std::sin(kMirrorSpinTurn * u);
        const double rx = slide.from_x - slide.pivot_x;
        const double ry = slide.from_y - slide.pivot_y;
        *x = slide.pivot_x + rx * c - ry * s + slide.fix_x * u;
        *y = slide.pivot_y + rx * s + ry * c + slide.fix_y * u;
        return true;
    }
    *x = slide.from_x + (slide.to_x - slide.from_x) * u;
    *y = slide.from_y + (slide.to_y - slide.from_y) * u;
    return true;
}

void StepMirrorSlideFor(void* character) {
    for (int i = 0; i < g_mirror_slide_count; ++i) {
        if (g_mirror_slides[i].character == character) {
            StepMirrorSlide(i, GetTickCount());
            return;
        }
    }
}

void FinishMirrorSlides() {
    const DWORD now = GetTickCount();
    for (int i = g_mirror_slide_count - 1; i >= 0; --i) {
        if (now - g_mirror_slides[i].start >= g_mirror_slides[i].ms + 100) {
            StepMirrorSlide(i, now);
        }
    }
}

void MoveWithMirrorSlide(void* object, const BoardPosition& to,
                         const BoardPosition* spin_to = nullptr, bool leap = false) {
    void* character = nullptr;
    char* node = ReadTacticsObjectCharacter(object, &character)
                     ? CharacterPositionNode(character)
                     : nullptr;
    if (node && IsReadableAddress(static_cast<char*>(object) + 0x40, sizeof(void*)) &&
        *reinterpret_cast<char**>(static_cast<char*>(object) + 0x40) != node) {
        LogOnce(&g_logged_mirror_node_differs, kOwner,
                "ability_mirror_board: the unit's position node is not the move's node; no slide");
        node = nullptr;
    }
    for (int i = 0; i < g_mirror_slide_count; ++i) {
        if (g_mirror_slides[i].character == character) {
            DropMirrorSlide(i);
            break;
        }
    }
    double from_x = 0.0;
    double from_y = 0.0;
    if (node) {
        from_x = *reinterpret_cast<double*>(node + 0x80);
        from_y = *reinterpret_cast<double*>(node + 0x90);
    }
    g_original_tactics_move(object, PackBoardPosition(to), true, true);
    if (!node) {
        return;
    }
    if (g_mirror_slide_count >= kMaxMirrorSlides) {
        return;
    }
    MirrorSlide& slide = g_mirror_slides[g_mirror_slide_count++];
    slide.character = character;
    slide.tactics = object;
    slide.node = node;
    slide.tile = PackBoardPosition(to);
    slide.from_x = from_x;
    slide.from_y = from_y;
    slide.to_x = *reinterpret_cast<double*>(node + 0x80);
    slide.to_y = *reinterpret_cast<double*>(node + 0x90);
    slide.spin = spin_to != nullptr;
    slide.hop = 0.0;
    slide.rest_height = *reinterpret_cast<double*>(node + 0x88);
    const double dx = slide.to_x > from_x ? slide.to_x - from_x : from_x - slide.to_x;
    const double dy = slide.to_y > from_y ? slide.to_y - from_y : from_y - slide.to_y;
    const int tiles = static_cast<int>(dx > dy ? dx : dy);
    if (slide.spin) {
        slide.fix_x = static_cast<double>(to.x - spin_to->x);
        slide.fix_y = static_cast<double>(to.y - spin_to->y);
        slide.pivot_x = (from_x + slide.to_x - slide.fix_x) * 0.5;
        slide.pivot_y = (from_y + slide.to_y - slide.fix_y) * 0.5;
        slide.ms = kMirrorSpinMs;
    } else if (leap) {
        const double hop = 0.9 + 0.15 * tiles;
        slide.hop = hop > 2.0 ? 2.0 : hop;
        const int ms = 300 + 50 * tiles;
        slide.ms = static_cast<DWORD>(ms > 650 ? 650 : ms);
    } else {
        const int ms = 260 + 40 * tiles;
        slide.ms = static_cast<DWORD>(ms > 650 ? 650 : ms);
    }
    slide.start = GetTickCount();
    *reinterpret_cast<double*>(node + 0x80) = from_x;
    *reinterpret_cast<double*>(node + 0x90) = from_y;
}

void MirrorBoardAroundMiddle(const void* gon, void* caster) {
    if (!ReadGonBool(gon, "ability_mirror_board", false)) {
        return;
    }
    void* caster_object = FindCharacterTacticsObject(caster);
    if (!g_original_tactics_move || !caster_object ||
        !IsReadableAddress(static_cast<const char*>(caster_object) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        CardLog("ability_mirror_board: no caster on the board or no move function");
        return;
    }
    const char* grid = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(caster_object) + kTacticsObjectGridOffset);
    if (!grid || !IsReadableAddress(grid + kGridCellsOffset, sizeof(void*)) ||
        !IsReadableAddress(grid + kGridWidthOffset, sizeof(int) * 2)) {
        CardLog("ability_mirror_board: no board");
        return;
    }
    const int width = *reinterpret_cast<const int*>(grid + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(grid + kGridHeightOffset);
    const char* cells = *reinterpret_cast<const char* const*>(grid + kGridCellsOffset);
    if (!cells || width <= 0 || width > 64 || height <= 0 || height > 64 ||
        !IsReadableAddress(cells, width * height * kGridCellStride)) {
        CardLog("ability_mirror_board: board size unreadable");
        return;
    }

    constexpr int kMaxMovers = 128;
    static MirrorMover movers[kMaxMovers];
    static bool claimed[64 * 64];
    int count = 0;
    int fixed_tiles = 0;
    MemoryZeroBytes(claimed, sizeof(claimed));
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const char* cell = cells + (y * width + x) * kGridCellStride;
            const std::uint32_t object_count = *reinterpret_cast<const std::uint32_t*>(
                cell + kGridCellObjectCountOffset);
            void* const* objects = *reinterpret_cast<void* const* const*>(
                cell + kGridCellObjectsOffset);
            if (!objects || object_count == 0 || object_count > 16 ||
                !IsReadableAddress(objects, object_count * sizeof(void*))) {
                continue;
            }
            for (std::uint32_t i = 0; i < object_count; ++i) {
                void* object = objects[i];
                const int layer = TacticsObjectLayer(object);
                void* unit = nullptr;
                if (layer == kTacticsLayerAll && ReadTacticsObjectCharacter(object, &unit)) {
                    claimed[y * width + x] = true;
                    ++fixed_tiles;
                    continue;
                }
                if (layer != kTacticsLayerCharacters) {
                    continue;
                }
                if (ReadTacticsObjectCharacter(object, &unit) &&
                    IsReadableAddress(static_cast<const char*>(unit) + kCharacterStaticOffset, 1) &&
                    *(static_cast<const unsigned char*>(unit) + kCharacterStaticOffset) != 0) {
                    claimed[y * width + x] = true;
                    ++fixed_tiles;
                    continue;
                }
                int found = -1;
                for (int m = 0; m < count; ++m) {
                    if (movers[m].object == object) {
                        found = m;
                        break;
                    }
                }
                if (found >= 0) {
                    MirrorMover& mover = movers[found];
                    if (x < mover.min_x) mover.min_x = x;
                    if (y < mover.min_y) mover.min_y = y;
                    if (x > mover.max_x) mover.max_x = x;
                    if (y > mover.max_y) mover.max_y = y;
                    continue;
                }
                BoardPosition anchor;
                if (count >= kMaxMovers || !ReadTacticsPosition(object, &anchor)) {
                    claimed[y * width + x] = true;
                    continue;
                }
                MirrorMover& mover = movers[count++];
                mover.object = object;
                mover.anchor = anchor;
                mover.min_x = mover.max_x = x;
                mover.min_y = mover.max_y = y;
                mover.done = false;
            }
        }
    }

    for (int m = 0; m < count; ++m) {
        MirrorMover& mover = movers[m];
        mover.target.x = (width - 1) - mover.max_x;
        mover.target.y = (height - 1) - mover.max_y;
    }
    int on_mirror = 0;
    for (int pass = 0; pass < 3; ++pass) {
        for (int m = 0; m < count; ++m) {
            MirrorMover& mover = movers[m];
            const int w = mover.max_x - mover.min_x + 1;
            const int h = mover.max_y - mover.min_y + 1;
            const bool big = w * h > 1;
            const bool inside = mover.target.x >= 0 && mover.target.y >= 0 &&
                                mover.target.x + w <= width &&
                                mover.target.y + h <= height;
            if (mover.done || (pass == 0 && !big) || (pass == 1 && !inside)) {
                continue;
            }
            mover.done = true;
            if (MirrorFootprintFree(claimed, width, height, mover.target.x,
                                    mover.target.y, w, h)) {
                mover.placed = mover.target;
                ++on_mirror;
            } else {
                bool placed = false;
                for (int r = 1; r <= width + height && !placed; ++r) {
                    for (int dy = -r; dy <= r && !placed; ++dy) {
                        const int rest = r - (dy < 0 ? -dy : dy);
                        for (int side = 0; side < 2 && !placed; ++side) {
                            const int dx = side ? rest : -rest;
                            if (side && rest == 0) {
                                break;
                            }
                            const int x = mover.target.x + dx;
                            const int y = mover.target.y + dy;
                            if (MirrorFootprintFree(claimed, width, height, x, y, w, h)) {
                                mover.placed.x = x;
                                mover.placed.y = y;
                                placed = true;
                            }
                        }
                    }
                }
                if (!placed) {
                    mover.placed.x = mover.min_x;
                    mover.placed.y = mover.min_y;
                }
            }
            MirrorClaimFootprint(claimed, width, mover.placed.x, mover.placed.y, w, h);
        }
    }

    int moved = 0;
    for (int m = 0; m < count; ++m) {
        MirrorMover& mover = movers[m];
        const int dx = mover.placed.x - mover.min_x;
        const int dy = mover.placed.y - mover.min_y;
        if (dx == 0 && dy == 0) {
            continue;
        }
        const BoardPosition to = {mover.anchor.x + dx, mover.anchor.y + dy};
        const BoardPosition mirror = {mover.anchor.x + mover.target.x - mover.min_x,
                                      mover.anchor.y + mover.target.y - mover.min_y};
        MoveWithMirrorSlide(mover.object, to, &mirror);
        ++moved;
    }
    char text[192];
    wsprintfA(text,
              "ability_mirror_board: %dx%d board, %d units, %d moved, %d on their mirror spot, "
              "%d tiles of static map pieces kept",
              width, height, count, moved, on_mirror, fixed_tiles);
    CardLog(text);
}
