constexpr std::uint32_t kLawGiveFurnitureRva = 0x213A20;
constexpr unsigned char kExpectedLawGiveFurniture[] = {
    0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x54,0x24,0x10,0x55,0x56,0x57,0x41,0x54,0x41,0x55,
};
constexpr std::uint32_t kLawGiveFurnitureReturnRva = 0x911089;

constexpr std::uint32_t kMoundUnplaceFurnitureRva = 0x300140;
constexpr unsigned char kExpectedMoundUnplaceFurniture[] = {
    0x40,0x55,0x57,0x48,0x83,0xEC,0x28,0x48,0x8B,0x79,0x48,0x48,0x8B,0xE9,0x48,0x85,
};
using MoundUnplaceFn = void(__fastcall*)(void*);
MoundUnplaceFn g_mound_unplace = nullptr;

constexpr int kDirectorFurnitureOffset = 0x5A0;
constexpr int kLawFurnitureCapacityOffset = 0x38;
constexpr int kLawFurnitureCountOffset = 0x3C;
constexpr int kLawFurnitureItemsOffset = 0x40;
constexpr int kFurnitureEffectsDatabaseOffset = 0xD48;
constexpr int kMaxYardFurnitureRules = 128;
constexpr int kMaxYardStashedItems = 2048;

using LawGiveFurnitureFn = long long(__fastcall*)(void*, GameString*, unsigned char);
LawGiveFurnitureFn g_law_give_furniture = nullptr;

struct HouseYardState {
    int filter_mode;
    void* stashed_inventory;
    void* stashed_director;
    int stash_count;
    char* stashed[kMaxYardStashedItems];

    char rule_ids[kMaxYardFurnitureRules][64];
    int rule_count;

    unsigned char* scaled_clips[4];
    float base_sx[4];
    float base_sy[4];
    int scaled_count;

    int unplaced_yard;
    int unplaced_indoor;

    float bx0, by0, bx1, by1;
    float mx, my;
    bool mouse_down;
    char notice[160];
    ULONGLONG notice_tick;
    bool notice_good;
};
HouseYardState g_house_yard = {};

void BuildYardFurnitureRules() {
    auto& y = g_house_yard;
    y.rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && y.rule_count < kMaxYardFurnitureRules; ++i) {
        const auto& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "yard_furniture") && rule.passive[0]) {
            CopyRuleText(y.rule_ids[y.rule_count++], sizeof(y.rule_ids[0]), rule.passive);
        }
    }
}

const void* HouseFurnitureGonNode(const char* furniture) {
    if (!furniture || !furniture[0] || !g_game_base) return nullptr;
    const char* database = nullptr;
    if (!ReadAt(reinterpret_cast<const void*>(g_game_base), kSpawnDatabaseRva, &database) || !database) {
        return nullptr;
    }
    const void* node = GonFieldNode(database + kFurnitureEffectsDatabaseOffset, furniture);
    return GonNodeType(node) == 3 ? node : nullptr;
}

bool HouseLawFurnitureDefined(const char* furniture) {
    return HouseFurnitureGonNode(furniture) != nullptr;
}

bool IsSystemFloorMessId(const char* id) {
    return !id || !id[0] || TextEquals(id, "poop") || TextEquals(id, "corpse");
}

bool IsYardFurnitureId(const char* name) {
    if (!name || !name[0] || IsSystemFloorMessId(name)) return false;
    if (std::strncmp(name, "reat_yard_", 10) == 0 || std::strncmp(name, "REAT_yard_", 10) == 0) {
        return true;
    }
    for (int i = 0; i < g_house_yard.rule_count; ++i) {
        if (TextEquals(name, g_house_yard.rule_ids[i])) return true;
    }
    if (const void* node = HouseFurnitureGonNode(name)) {
        if (ReadGonBool(node, "yard", false) ||
            ReadGonBool(node, "yard_only", false) ||
            ReadGonBool(node, "outside", false)) {
            return true;
        }
    }
    return false;
}

void* HouseFurnitureInventoryPtr() {
    void* director = PostCreatorDirector();
    void* inventory = nullptr;
    if (!director || !ReadAt(director, kDirectorFurnitureOffset, &inventory) || !inventory) return nullptr;
    return inventory;
}

bool HouseLawFurnitureMatches(const char* piece, const char* name, void** grid) {
    const char* data = nullptr;
    return piece && IsReadableAddress(piece, kPieceDataOffset + sizeof(data)) && !piece[kComponentDying] &&
           ReadAt(piece, kPieceRoomOffset, grid) && *grid &&
           ReadAt(piece, kPieceDataOffset, &data) && data && StdStringEquals(data + 8, name);
}

void* HouseLawFurnitureGrid(void* house, const char* name) {
    void* const* pieces = nullptr;
    int count = 0;
    if (!HouseRoomComponents(house, kFurniturePieceType, &pieces, &count)) return nullptr;
    for (int i = 0; i < count; ++i) {
        void* grid = nullptr;
        if (HouseLawFurnitureMatches(static_cast<const char*>(pieces[i]), name, &grid)) return grid;
    }
    return nullptr;
}

void HouseYardNotice(const char* text, const char* sfx) {
    if (text && text[0]) {
        lstrcpynA(g_house_yard.notice, text, sizeof(g_house_yard.notice));
        g_house_yard.notice_tick = GetTickCount64();
        g_house_yard.notice_good = false;
    }
    if (sfx && sfx[0]) {
        OverviewQueueSfx(sfx);
    }
}

bool HouseYardNoticeVisible() {
    return g_house_yard.notice[0] && HouseScreenUp() && !NpcMapOpen();
}

void HouseYardQueueRewardNotice(const char* item_name, bool is_yard) {
    if (!item_name || !item_name[0]) return;
    wsprintfA(g_house_yard.notice,
              is_yard ? "New Yard Furniture: %s (open Furniture Drawer & place in Front Yard!)"
                      : "New House Furniture: %s (ready in your Furniture Drawer!)",
              item_name);
    g_house_yard.notice_good = true;
    g_house_yard.notice_tick = 0;
}

void HouseYardRestoreInventory(void* specific_inventory) {
    auto& y = g_house_yard;
    if (y.stash_count <= 0) {
        y.stashed_inventory = nullptr;
        return;
    }
    void* director = PostCreatorDirector();
    void* inv = specific_inventory ? specific_inventory : HouseFurnitureInventoryPtr();
    if (!inv || inv != y.stashed_inventory || (director && y.stashed_director && director != y.stashed_director)) {
        y.stash_count = 0;
        y.stashed_inventory = nullptr;
        y.stashed_director = nullptr;
        return;
    }
    std::uint32_t cap = 0, count = 0;
    char** items = nullptr;
    if (!ReadAt(inv, kLawFurnitureCapacityOffset, &cap) ||
        !ReadAt(inv, kLawFurnitureCountOffset, &count) ||
        !ReadAt(inv, kLawFurnitureItemsOffset, &items) ||
        count > cap || cap > 32768 || !items ||
        !IsWritableAddress(static_cast<char*>(inv) + kLawFurnitureCountOffset, sizeof(std::uint32_t)) ||
        !IsWritableAddress(items, static_cast<SIZE_T>(cap) * sizeof(char*))) {
        return;
    }
    int restored = 0;
    while (y.stash_count > 0 && count < cap) {
        char* ptr = y.stashed[--y.stash_count];
        bool already = false;
        for (std::uint32_t i = 0; i < count; ++i) {
            if (items[i] == ptr) { already = true; break; }
        }
        if (!already && ptr) {
            items[count++] = ptr;
            ++restored;
        }
    }
    *reinterpret_cast<std::uint32_t*>(static_cast<char*>(inv) + kLawFurnitureCountOffset) = count;
    if (y.stash_count == 0) {
        y.stashed_inventory = nullptr;
        y.stashed_director = nullptr;
    }
    (void)restored;
}

long long __fastcall Hook_LawGiveFurniture(void* inventory, GameString* name, unsigned char rare) {
    HouseYardRestoreInventory(inventory);
    return g_law_give_furniture ? g_law_give_furniture(inventory, name, rare) : 0;
}

bool HouseYardInventoryHasUid(const void* inventory, long long uid) {
    if (!inventory || uid <= 0) return false;
    std::uint32_t count = 0;
    const char* const* items = nullptr;
    if (!ReadAt(inventory, kLawFurnitureCountOffset, &count) || count == 0 || count > 32768 ||
        !ReadAt(inventory, kLawFurnitureItemsOffset, &items) || !items ||
        !IsReadableAddress(items, static_cast<SIZE_T>(count) * sizeof(*items))) {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        long long item_uid = 0;
        if (items[i] && ReadAt(items[i], 0, &item_uid) && item_uid == uid) return true;
    }
    return false;
}

void HouseYardSyncInventory(void* house) {
    auto& y = g_house_yard;
    void* director = PostCreatorDirector();
    void* inv = HouseFurnitureInventoryPtr();
    if (!house || !inv || !HouseScreenUp() || NpcMapOpen()) {
        HouseYardRestoreInventory();
        return;
    }
    if (y.stashed_inventory && y.stashed_inventory != inv) {
        y.stash_count = 0;
        y.stashed_inventory = nullptr;
        y.stashed_director = nullptr;
    }

    const char* placed_ptrs[512];
    long long placed_uids[512];
    int placed_n = 0;
    void* const* pieces = nullptr;
    int piece_count = 0;
    if (HouseRoomComponents(house, kFurniturePieceType, &pieces, &piece_count)) {
        for (int i = 0; i < piece_count && placed_n < 512; ++i) {
            const char* piece = static_cast<const char*>(pieces[i]);
            void* grid = nullptr;
            const char* data = nullptr;
            if (!piece || !IsReadableAddress(piece, kPieceDataOffset + 8) || piece[kComponentDying] ||
                !ReadAt(piece, kPieceRoomOffset, &grid) || !grid ||
                !ReadAt(piece, kPieceDataOffset, &data) || !data) {
                continue;
            }
            long long uid = 0;
            ReadAt(data, 0, &uid);
            placed_ptrs[placed_n] = data;
            placed_uids[placed_n] = uid;
            ++placed_n;
        }
    }

    auto is_placed = [&](const char* rec) -> bool {
        if (!rec) return false;
        long long uid = 0;
        ReadAt(rec, 0, &uid);
        for (int i = 0; i < placed_n; ++i) {
            if (placed_ptrs[i] == rec || (uid > 0 && placed_uids[i] == uid)) return true;
        }
        return false;
    };

    if (y.filter_mode == kYardFilterAll) {
        HouseYardRestoreInventory(inv);
    }

    std::uint32_t cap = 0, count = 0;
    char** items = nullptr;
    if (!ReadAt(inv, kLawFurnitureCapacityOffset, &cap) ||
        !ReadAt(inv, kLawFurnitureCountOffset, &count) ||
        !ReadAt(inv, kLawFurnitureItemsOffset, &items) ||
        count > cap || cap > 32768 || (count > 0 && (!items || !IsWritableAddress(items, count * sizeof(char*)))) ||
        !IsWritableAddress(static_cast<char*>(inv) + kLawFurnitureCountOffset, sizeof(std::uint32_t))) {
        return;
    }

    int yard_total = 0, indoor_total = 0;
    auto count_record = [&](const char* rec) {
        if (!rec || is_placed(rec)) return;
        char id[64] = {};
        if (!StdStringReadValue(rec + 8, id, sizeof(id)) || IsSystemFloorMessId(id)) return;
        if (IsYardFurnitureId(id)) ++yard_total;
        else ++indoor_total;
    };

    for (std::uint32_t i = 0; i < count; ++i) count_record(items[i]);
    for (int i = 0; i < y.stash_count; ++i) count_record(y.stashed[i]);
    y.unplaced_yard = yard_total;
    y.unplaced_indoor = indoor_total;

    if (y.filter_mode == kYardFilterAll) return;

    HouseYardRestoreInventory(inv);
    return;
    const bool want_yard = (y.filter_mode == kYardFilterYardOnly);
    std::uint32_t write_idx = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        char* rec = items[i];
        char id[64] = {};
        if (!rec || is_placed(rec) || !StdStringReadValue(rec + 8, id, sizeof(id)) || IsSystemFloorMessId(id)) {
            items[write_idx++] = rec;
            continue;
        }
        const bool is_yard = IsYardFurnitureId(id);
        if (is_yard == want_yard || y.stash_count >= kMaxYardStashedItems) {
            items[write_idx++] = rec;
        } else {
            y.stashed[y.stash_count++] = rec;
            y.stashed_inventory = inv;
            y.stashed_director = director;
        }
    }
    if (write_idx != count) {
        *reinterpret_cast<std::uint32_t*>(static_cast<char*>(inv) + kLawFurnitureCountOffset) = write_idx;
    }
}

void HouseYardSetFilter(int mode) {
    if (mode < kYardFilterAll || mode > kYardFilterIndoorOnly) mode = kYardFilterAll;
    if (g_house_yard.filter_mode == mode) return;
    HouseYardRestoreInventory();
    g_house_yard.filter_mode = mode;
    if (g_radio.house && HouseScreenUp()) {
        HouseYardSyncInventory(g_radio.house);
    }
}

int HouseYardGetFilter() {
    return g_house_yard.filter_mode;
}

void HouseYardCounts(int* out_yard, int* out_indoor) {
    if (out_yard) *out_yard = g_house_yard.unplaced_yard;
    if (out_indoor) *out_indoor = g_house_yard.unplaced_indoor;
}

bool HouseYardGiveTestFurniture(const char* id) {
    if (!id || !id[0] || !g_law_give_furniture || !HouseLawFurnitureDefined(id)) return false;
    void* inv = HouseFurnitureInventoryPtr();
    if (!inv) return false;
    HouseYardRestoreInventory(inv);
    GameString key = {};
    if (!InitGameString(&key, id)) return false;
    const bool ok = g_law_give_furniture(inv, &key, 0) > 0;
    if (ok && g_radio.house && HouseScreenUp()) {
        HouseYardSyncInventory(g_radio.house);
    }
    return ok;
}

int HouseYardPieceCells(char* piece, int* out, int cap, bool body_only = false) {
    int n = 0;
    void* room = nullptr;
    const unsigned char* shape = nullptr;
    if (!g_bond_piece_cell || !piece || cap < 4 || !ReadAt(piece, kPieceRoomOffset, &room) || !room ||
        !ReadAt(piece, kPieceShapeOffset, &shape) || !IsReadableAddress(shape, kPieceShapeSize * kPieceShapeSize)) {
        return 0;
    }
    for (int y = 0; y < kPieceShapeSize && n + 4 <= cap; ++y) {
        for (int x = 0; x < kPieceShapeSize && n + 4 <= cap; ++x) {
            const auto tile = shape[y * kPieceShapeSize + x];
            if (!tile || (body_only && tile == 3)) continue;
            int cell[2] = {};
            g_bond_piece_cell(piece, cell, static_cast<std::uint32_t>(x) | (static_cast<std::uint64_t>(y) << 32), room);
            out[n++] = cell[0];
            out[n++] = cell[1];
        }
    }
    return n;
}
constexpr int kYardOverlapCells = 4 * kPieceShapeSize * kPieceShapeSize;

void HouseYardValidatePlacedFurniture(void* house) {
    if (!house || !g_mound_unplace || !g_entity_remove) return;
    if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) return;

    void* const* pieces = nullptr;
    int count = 0;
    if (!HouseRoomComponents(house, kFurniturePieceType, &pieces, &count) || count <= 0) return;

    void* inv = nullptr;
    static int cells_i[kYardOverlapCells], cells_j[kYardOverlapCells];
    constexpr int kSettledCap = 512;
    static void* settled[kSettledCap];
    static int settled_count = 0;
    void* seen[kSettledCap];
    int seen_count = 0;
    auto is_settled = [](void* p) {
        for (int k = 0; k < settled_count; ++k) {
            if (settled[k] == p) return true;
        }
        return false;
    };
    for (int i = 0; i < count; ++i) {
        char* piece = static_cast<char*>(pieces[i]);
        void* grid = nullptr;
        const char* data = nullptr;
        char id[64] = {};
        if (!piece || !IsReadableAddress(piece, kPieceDataOffset + 8) || piece[kComponentDying] != 0 ||
            !ReadAt(piece, kPieceRoomOffset, &grid) || !grid ||
            !ReadAt(piece, kPieceDataOffset, &data) || !data ||
            !StdStringReadValue(data + 8, id, sizeof(id)) || IsSystemFloorMessId(id)) {
            continue;
        }
        const bool yard_piece = IsYardFurnitureId(id);
        const bool in_yard = IsYardRoomGrid(grid);
        bool overlap = false;
        if (yard_piece && in_yard) {
            const int cells = HouseYardPieceCells(piece, cells_i, kYardOverlapCells, true);
            const bool piece_settled = is_settled(piece);
            for (int j = 0; j < count && !overlap; ++j) {
                char* other = static_cast<char*>(pieces[j]);
                void* other_grid = nullptr;
                if (j == i || !other || !IsReadableAddress(other, kPieceDataOffset + 8) || other[kComponentDying] != 0 ||
                    !ReadAt(other, kPieceRoomOffset, &other_grid) || other_grid != grid) {
                    continue;
                }
                const bool other_settled = is_settled(other);
                if ((piece_settled && !other_settled) || (piece_settled == other_settled && j > i)) continue;
                const int other_cells = HouseYardPieceCells(other, cells_j, kYardOverlapCells, true);
                for (int a = 0; a < cells && !overlap; a += 2) {
                    for (int b = 0; b < other_cells && !overlap; b += 2) {
                        overlap = cells_i[a] == cells_j[b] && cells_i[a + 1] == cells_j[b + 1];
                    }
                }
            }
        }
        if (yard_piece == in_yard && !overlap && !TextEquals(id,"reat_mound_glowing_tap_water")) {
            if (seen_count < kSettledCap) seen[seen_count++] = piece;
            continue;
        }

        if (!inv) {
            inv = HouseFurnitureInventoryPtr();
            HouseYardRestoreInventory(inv);
        }
        if (!inv) continue;

        long long uid = 0;
        unsigned char rare = 0;
        ReadAt(data, 0, &uid);
        ReadAt(data, 0x28, &rare);
        if (rare > 1) rare = 0;

        if (!HouseYardInventoryHasUid(inv, uid) ||
            !IsWritableAddress(piece + kPieceDataOffset, sizeof(void*))) {
            if (seen_count < kSettledCap) seen[seen_count++] = piece;
            continue;
        }
        g_mound_unplace(piece);
        *reinterpret_cast<const char**>(piece + kPieceDataOffset) = nullptr;
        g_entity_remove(piece);
        if (g_house_rooms.refresh_comfort) g_house_rooms.refresh_comfort(grid);
        else if (g_house_class.original_comfort) g_house_class.original_comfort(grid);

        char log_line[160];
        wsprintfA(log_line, "house_yard: returned misplaced %s furniture '%s' to inventory",
                  yard_piece == in_yard ? "overlapping" : (yard_piece ? "yard" : "indoor"), id);
        Log(kOwner, log_line);
        HouseYardNotice(TextEquals(id,"reat_mound_glowing_tap_water") ? "Use the water in House Items" : overlap ? "Something is already there (returned to inventory)"
                                : (yard_piece ? "Yard furniture returned to inventory (place in Yard!)"
                                              : "Indoor furniture returned to inventory (Yard is for Yard items!)"),
                        "REATTabClose");
    }
    MemoryCopyBytes(settled, seen, sizeof(void*) * seen_count);
    settled_count = seen_count;
}

void HouseYardSyncRoomVisualsAndCamera(void* house) {
    if (!house) return;
    static void* s_house = nullptr;
    static ULONGLONG s_tick = 0;
    static double s_min_yard_x = 1e30;
    const ULONGLONG now_tick = GetTickCount64();
    if (house == s_house && s_tick && now_tick - s_tick < 250) {
        if (s_min_yard_x < 1e20 && IsWritableAddress(static_cast<char*>(house) + kHouseCameraBoundsOffset, sizeof(double))) {
            double* left_bound = reinterpret_cast<double*>(static_cast<char*>(house) + kHouseCameraBoundsOffset);
            if (std::isfinite(*left_bound) && *left_bound > s_min_yard_x - 2.0) *left_bound = s_min_yard_x - 2.0;
        }
        return;
    }
    s_house = house;
    s_tick = now_tick;
    s_min_yard_x = 1e30;
    void* house_entity = nullptr;
    void* scene = nullptr;
    if (!ReadAt(house, 0x18, &house_entity) || !house_entity || !ReadAt(house_entity, 0x08, &scene) || !scene) return;

    void* const* grids = nullptr;
    int grid_count = 0;
    if (!ComponentList(scene, kRoomGridComponent, &grids, &grid_count)) return;

    double min_yard_x = 1e30;
    for (int i = 0; i < grid_count; ++i) {
        char* grid = static_cast<char*>(grids[i]);
        unsigned char dying = 1;
        char key[kRoomKeySize] = {};
        void* tr = nullptr;
        double gx = 0.0, gy = 0.0;
        int gw = 0, gh = 0;
        if (!grid || !ReadAt(grid, kComponentDying, &dying) || dying ||
            !StdStringReadValue(grid + kRoomIdOffset, key, sizeof(key)) || !IsYardRoomKey(key) ||
            !ReadAt(grid, 0x38, &tr) || !tr || !ReadAt(tr, 0x80, &gx) || !ReadAt(tr, 0x88, &gy) ||
            !ReadAt(grid, kRoomGridWidthOffset, &gw) || !ReadAt(grid, kRoomGridHeightOffset, &gh)) {
            continue;
        }
        if (gx < min_yard_x) min_yard_x = gx;

        void* grid_ent = nullptr;
        ReadAt(grid, 0x18, &grid_ent);

        void* const* renderers = nullptr;
        int ren_count = 0;
        if (!ComponentList(scene, kRendererComponentType, &renderers, &ren_count)) continue;
        for (int r = 0; r < ren_count; ++r) {
            char* ren = static_cast<char*>(renderers[r]);
            int layer = -1;
            if (!ren || !ComponentActive(ren) || !ReadAt(ren, kSwfRendererLayer, &layer) || layer != 10) continue;

            void* ren_ent = nullptr;
            ReadAt(ren, 0x18, &ren_ent);
            bool match = (grid_ent && ren_ent == grid_ent);
            if (!match) {
                const bool known_clip =
                    StdStringEquals(ren + kRendererClipNameOffset, "RoomBackgroundSmallF1") ||
                    StdStringEquals(ren + kRendererClipNameOffset, "REATRoomFrontYard") ||
                    StdStringEquals(ren + kRendererClipNameOffset, "REATRoomBackYard");
                if (!known_clip) continue;
                void* rtr = nullptr;
                double rx = 0.0, ry = 0.0;
                if ((ReadAt(ren, kSwfRendererTransform, &rtr) || ReadAt(ren, 0x38, &rtr)) && rtr &&
                    ReadAt(rtr, 0x80, &rx) && ReadAt(rtr, 0x88, &ry)) {
                    match = std::abs(rx - gx) <= 2.5 && std::abs(ry - gy) <= 2.5;
                }
            }
            if (!match) continue;

            unsigned char* root = nullptr;
            if (ReadAt(ren, kSwfRendererClip, &root) && root) {
                SetClipVisible(root, false);
            }
            break;
        }
    }

    s_min_yard_x = min_yard_x;
    if (min_yard_x < 1e20 && IsWritableAddress(static_cast<char*>(house) + kHouseCameraBoundsOffset, sizeof(double))) {
        double* left_bound = reinterpret_cast<double*>(static_cast<char*>(house) + kHouseCameraBoundsOffset);
        if (std::isfinite(*left_bound) && *left_bound > min_yard_x - 2.0) {
            *left_bound = min_yard_x - 2.0;
        }
    }
}

void HouseYardUpdate(void* house) {
    if (!g_setting_enable_wip) return;
    HouseYardSyncRoomVisualsAndCamera(house);
    static bool s_was_down = false;
    static ULONGLONG s_validate_tick = 0;
    const bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    const ULONGLONG now = GetTickCount64();
    if (!down && (s_was_down || now - s_validate_tick >= 500)) {
        s_validate_tick = now;
        HouseYardValidatePlacedFurniture(house);
    }
    s_was_down = down;
    if (HouseYardFilterVisible() || g_house_yard.filter_mode != kYardFilterAll || g_house_yard.stash_count > 0) {
        HouseYardSyncInventory(house);
    }
}

bool HouseYardFilterVisible() {
    return false;
}

bool HouseYardFilterInput(HWND window, UINT message, WPARAM w, LPARAM l) {
    (void)window;
    if (message == WM_KEYDOWN && w == VK_ESCAPE) {
        HouseYardRestoreInventory();
        return false;
    }
    if (message == WM_CLOSE || message == WM_DESTROY) {
        HouseYardRestoreInventory();
        return false;
    }
    if (!HouseYardFilterVisible()) return false;

    auto& y = g_house_yard;
    if (message == WM_MOUSEMOVE) {
        y.mx = static_cast<short>(LOWORD(l));
        y.my = static_cast<short>(HIWORD(l));
        return false;
    }
    const bool ldown = message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK;
    const bool rdown = message == WM_RBUTTONDOWN || message == WM_RBUTTONDBLCLK;
    const bool up = message == WM_LBUTTONUP || message == WM_RBUTTONUP;
    if (ldown || rdown || up) {
        const float mx = static_cast<short>(LOWORD(l));
        const float my = static_cast<short>(HIWORD(l));
        y.mx = mx;
        y.my = my;
        const bool inside = y.bx1 > y.bx0 && OverviewIn(mx, my, y.bx0, y.by0, y.bx1, y.by1);
        if (ldown || rdown) {
            y.mouse_down = inside;
            if (inside) {
                if (rdown) {
                    HouseYardSetFilter(kYardFilterAll);
                } else {
                    const int next = (y.filter_mode + 1) % 3;
                    HouseYardSetFilter(next);
                }
                OverviewQueueSfx("REATTabClick");
                return true;
            }
            return false;
        }
        const bool was = y.mouse_down;
        y.mouse_down = false;
        return inside || was;
    }
    return false;
}

void DrawHouseYardToastBanner(const GameView& v, float s) {
    auto& y = g_house_yard;
    if (!y.notice[0] || !HouseScreenUp() || NpcMapOpen()) return;
    const ULONGLONG now = GetTickCount64();
    if (y.notice_tick == 0) {
        y.notice_tick = now;
        if (y.notice_good) OverviewQueueSfx("REATTabClick");
    }
    const ULONGLONG duration = y.notice_good ? 4200ULL : 2800ULL;
    if (now - y.notice_tick >= duration) {
        y.notice[0] = 0;
        return;
    }
    const float nw = GameFontWidth(y.notice, 13.0f * s) + 32.0f * s;
    const float hit = y.notice_good ? 0.0f :
        (1.0f - static_cast<float>(now - y.notice_tick) / 300.0f);
    const float shake = hit > 0.0f ? hit * 9.0f * s : 0.0f;
    const float nx = v.x + (v.w - nw) * 0.5f + shake * std::sin(static_cast<float>(now) * 0.18f);
    const float ny = v.y + 44.0f * s + shake * 0.4f * std::sin(static_cast<float>(now) * 0.27f);
    const float nh = 30.0f * s;
    const OverlayColor card_tint = y.notice_good
        ? OverlayColor{0.90f, 0.98f, 0.88f, 0.97f}
        : OverlayColor{1.0f, 0.90f, 0.88f, 0.96f};
    if (const auto* img = FindOverlayImage("ui/general/house_ui_card.png")) {
        OverlayImagePart(img, 2.0f / 3.0f, 0.0f, 1.0f, 1.0f, nx, ny, nw, nh, card_tint);
    } else {
        CardRect(nx, ny, nw, nh, card_tint);
    }
    GameFontText(nx + nw * 0.5f, ny + nh * 0.5f, 13.0f * s, y.notice,
                 y.notice_good ? kOverviewGreenInk : kOverviewRedInk, true);
    if (hit > 0.0f) {
        const OverlayColor flash = {0.72f, 0.12f, 0.10f, hit * 0.75f};
        CardRect(v.x, v.y, v.w, 4.0f * s, flash);
        CardRect(v.x, v.y + v.h - 4.0f * s, v.w, 4.0f * s, flash);
    }
}

void DrawHouseYardFilter(int width, int height) {
    auto& y = g_house_yard;
    const GameView v = GameViewBox(width, height);
    const float s = v.w / 1280.0f;
    DrawHouseYardToastBanner(v, s);
    if (!HouseYardFilterVisible()) {
        y.bx0 = y.by0 = y.bx1 = y.by1 = -1.0f;
        return;
    }

    char label[64];
    if (y.filter_mode == kYardFilterYardOnly) {
        wsprintfA(label, "Furn: Yard (%d)", y.unplaced_yard);
    } else if (y.filter_mode == kYardFilterIndoorOnly) {
        wsprintfA(label, "Furn: Indoor (%d)", y.unplaced_indoor);
    } else {
        wsprintfA(label, "Furn: All (%d)", y.unplaced_yard + y.unplaced_indoor);
    }

    const float bw = 132.0f * s;
    const float bh = 28.0f * s;
    const float bx = v.x + 468.0f * s;
    const float by = v.y + 8.0f * s;
    y.bx0 = bx; y.by0 = by; y.bx1 = bx + bw; y.by1 = by + bh;

    const bool hover = OverviewIn(y.mx, y.my, bx, by, bx + bw, by + bh);
    const bool active = y.filter_mode != kYardFilterAll;
    if (const auto* img = FindOverlayImage("ui/general/house_ui_card.png")) {
        const int cell = (active || hover) ? 1 : 2;
        const float u0 = static_cast<float>(cell) / 3.0f;
        const float u1 = static_cast<float>(cell + 1) / 3.0f;
        OverlayImagePart(img, u0, 0.0f, u1, 1.0f, bx, by, bw, bh, kOverviewWhite);
    } else {
        CardRect(bx, by, bw, bh, {0.95f, 0.93f, 0.89f, 0.95f});
    }
    const OverlayColor ink = y.filter_mode == kYardFilterYardOnly ? kOverviewGreenInk : kOverviewInk;
    GameFontText(bx + bw * 0.5f, by + bh * 0.5f, 13.0f * s, label, ink, true);

}

void InstallHouseLawFurniture(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip) return;
    if (PrologueMatches(base, kMoundUnplaceFurnitureRva, kExpectedMoundUnplaceFurniture,
                        sizeof(kExpectedMoundUnplaceFurniture)))
        g_mound_unplace = reinterpret_cast<MoundUnplaceFn>(base + kMoundUnplaceFurnitureRva);
    if (PrologueMatches(base, kLawGiveFurnitureRva, kExpectedLawGiveFurniture, sizeof(kExpectedLawGiveFurniture)) &&
        HouseLawValidCall(base, kLawGiveFurnitureReturnRva, kLawGiveFurnitureRva)) {
        void* original = nullptr;
        if (api.install_hook(kLawGiveFurnitureRva, 0, reinterpret_cast<void*>(&Hook_LawGiveFurniture),
                             &original, 40, kOwner) && original) {
            g_law_give_furniture = reinterpret_cast<LawGiveFurnitureFn>(original);
        } else {
            g_law_give_furniture = reinterpret_cast<LawGiveFurnitureFn>(base + kLawGiveFurnitureRva);
        }
    }
    Log(kOwner, "house_yard: installed Yard furniture validation and inventory filter");
}
