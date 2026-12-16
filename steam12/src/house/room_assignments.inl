constexpr char kAnnexLeft[] = "REATAnnexLeft";
constexpr char kAnnexRight[] = "REATAnnexRight";
constexpr char kFrontYard[] = "REATFrontYard";
constexpr char kBackYard[] = "REATBackYard";

bool IsYardRoomKey(const char* key) {
    return key && (TextEquals(key, kFrontYard) || TextEquals(key, kBackYard));
}

bool IsYardRoomGrid(const void* grid) {
    if (!grid) return false;
    char key[32] = {};
    return StdStringReadValue(static_cast<const char*>(grid) + 0x40, key, sizeof(key)) && IsYardRoomKey(key);
}

void HouseYardRestoreInventory(void* specific_inventory);
constexpr int kRoomKeySize = 32;
constexpr int kRoomLimit = 32;
constexpr int kRoomResidentLimit = 512;
constexpr int kRoomConnectionLimit = kRoomLimit * 3;
constexpr int kHouseGroupIconCount = 19;
constexpr int kRoomTraversalLimit = 8;
constexpr int kRoomDoorMotionLimit = 8;
constexpr ULONGLONG kRoomDoorSwingMs = 420;
constexpr ULONGLONG kRoomDoorHoldMs = 450;
constexpr int kRoomGridComponent = 0x3EF;
constexpr int kCatDraggerComponent = 0x44B;
constexpr int kCatDraggerHeldOffset = 0x38;
constexpr int kRoomIdOffset = 0x40;
constexpr int kRoomWalkTargetOffset = 0xF0;
constexpr int kRoomGridWidthOffset = 0xF0;
constexpr int kHouseCatMomentTimerOffset = 0xC8;
constexpr int kAnimatorBusyOffset = 0x210;
constexpr int kDirectorSavePathOffset = 0x4B0;
constexpr unsigned kRoomSettingsVersion = 0x31524D52;
constexpr std::uint32_t kRoomUnlockedRva = 0x215360;
constexpr std::uint32_t kRoomAddCatRva = 0x2F8510;
constexpr unsigned char kRoomUnlockedBytes[] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x7C,0x24,0x20,0x48,0x89,0x54,0x24,0x10};
constexpr unsigned char kRoomAddCatBytes[] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xEC,0x20};
constexpr unsigned char kRoomNightBytes[] = {0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4C,0x24,0x08,0x55,0x53,0x56,0x57};

using RoomAddCatFn = void(__fastcall*)(void* room, void* cat);
using RoomUnlockedFn = bool(__fastcall*)(void* save, GameString* id);
using RoomNightFn = void*(__fastcall*)(void* house, void* report);
using RoomWalkableFn = bool(__fastcall*)(void* room, std::uint64_t cell);

struct NightRoomAssignment {
    long long id;
    char room[kRoomKeySize];
};

enum RoomConnectionKind { kRoomDoor = 1, kRoomStairs };
enum RoomConnectionSide { kRoomLeft, kRoomRight, kRoomAbove };

struct RoomConnection {
    char from[kRoomKeySize], to[kRoomKeySize];
    unsigned char kind, locked;
};

struct HouseGroupIcon {
    int group, icon;
};

struct HouseRoomSettings {
    unsigned version;
    long long day;
    NightRoomAssignment assignments[kRoomResidentLimit];
    char auto_rooms[kRoomLimit][kRoomKeySize];
    RoomConnection connections[kRoomConnectionLimit];
    HouseGroupIcon group_icons[kRoomResidentLimit];
};

struct HouseRoom {
    void* grid;
    char key[kRoomKeySize];
    double x, y;
    int width, height;
    int occupants;
};

struct HouseRoomResident {
    long long id;
    char* cat;
    char room[kRoomKeySize];
    bool held;
};

enum RoomTraversePhase {
    kTravNone = 0,
    kTravApproach,
    kTravDoorPush,
    kTravDoorCross,
    kTravLadderAlign,
    kTravLadderClimb,
    kTravLadderExit,
};

struct HouseRoomVisit {
    long long id;
    char* cat;
    char from[kRoomKeySize];
    char to[kRoomKeySize];
    char link_from[kRoomKeySize];
    char link_to[kRoomKeySize];
    unsigned char kind;
    unsigned char phase;
    bool transferred;
    bool door_opened;
    int x, y;
    int dir;
    double start_x, start_y;
    double end_x, end_y;
    double wall_x, ladder_x;
    ULONGLONG phase_start, expires;
};

struct HouseDoorMotion {
    char from[kRoomKeySize], to[kRoomKeySize];
    ULONGLONG start;
    ULONGLONG hold_until;
    int dir;
};

struct HouseRooms {
    bool ready, loaded, dirty;
    RoomAddCatFn add;
    RoomUnlockedFn original_unlocked;
    RoomNightFn original_night;
    CatTalkRoomRefreshFn refresh_comfort;
    char save_path[MAX_PATH * 2];
    HouseRoomSettings settings;
    void* house;
    void* dragger;
    void* held_layer_world;
    int held_layer;
    ULONGLONG snapshot_tick, visit_tick, frame_tick;
    int room_count, cat_count;
    HouseRoom rooms[kRoomLimit];
    HouseRoomResident cats[kRoomResidentLimit];
    HouseRoomVisit visits[kRoomTraversalLimit];
    HouseDoorMotion doors[kRoomDoorMotionLimit];
    unsigned door_rev;
    long long last_visitor;
};
HouseRooms g_house_rooms = {};
volatile LONG g_logged_annex = 0;
volatile LONG g_logged_room_visit = 0;

bool HouseRoomsWanted() {
    if (!g_setting_enable_wip || !g_setting_house_overhaul) {
        return false;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const auto& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "house_rooms")) {
            return TextEquals(rule.passive, "on");
        }
    }
    return false;
}

bool RoomKeyValid(const char* key) {
    for (int i = 0; i < kRoomKeySize; ++i) {
        const char c = key[i];
        if (!c) {
            return i != 0;
        }
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') && c != '_') {
            return false;
        }
    }
    return false;
}

NightRoomAssignment* RoomAssignment(long long id, bool create = false) {
    NightRoomAssignment* empty = nullptr;
    for (auto& a : g_house_rooms.settings.assignments) {
        if (a.id == id) {
            return &a;
        }
        if (a.id == 0 && !empty) {
            empty = &a;
        }
    }
    return create ? empty : nullptr;
}

bool RoomAssign(long long id, const char* key) {
    if (id <= 0 || (key && (!RoomKeyValid(key) || IsYardRoomKey(key)))) {
        return false;
    }
    auto* a = RoomAssignment(id, key != nullptr);
    if (!a) {
        return false;
    }
    if (key) {
        a->id = id;
        lstrcpynA(a->room, key, sizeof(a->room));
    } else {
        *a = {};
    }
    g_house_rooms.dirty = true;
    HouseReworkEvent(house_rework::Event::RoomAssignment, static_cast<std::uint64_t>(id), key);
    return true;
}

char* RoomAutoEntry(const char* key, bool create = false) {
    char* empty = nullptr;
    for (auto& entry : g_house_rooms.settings.auto_rooms) {
        if (TextEquals(entry, key)) {
            return entry;
        }
        if (!entry[0] && !empty) {
            empty = entry;
        }
    }
    return create ? empty : nullptr;
}

bool RoomSettingsPath(const void* director, char (&path)[MAX_PATH * 2]) {
    if (!director || !StdStringReadValue(static_cast<const char*>(director) + kDirectorSavePathOffset,
                                        path, sizeof(path) - sizeof(".reat_rooms"))) {
        return false;
    }
    const int end = lstrlenA(path);
    if (end < 4 || !TextEquals(path + end - 4, ".sav")) {
        return false;
    }
    lstrcpyA(path + end, ".reat_rooms");
    return true;
}

bool RoomSaveSettings() {
    auto& s = g_house_rooms;
    if (!s.dirty) {
        return true;
    }
    char temporary[MAX_PATH * 2 + 8];
    wsprintfA(temporary, "%s.tmp", s.save_path);
    HANDLE file = CreateFileA(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    const bool ok = WriteFile(file, &s.settings, sizeof(s.settings), &written, nullptr) &&
                    written == sizeof(s.settings) && FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok || !MoveFileExA(temporary, s.save_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileA(temporary);
        return false;
    }
    s.dirty = false;
    return true;
}

int RoomGroupIcon(int group) {
    for (const auto& mark : g_house_rooms.settings.group_icons) {
        if (group > 0 && mark.group == group) return mark.icon;
    }
    return 0;
}

void RoomSetGroupIcon(int group, int icon) {
    auto& s = g_house_rooms;
    if (!s.loaded || group <= 0 || icon < 0 || icon > kHouseGroupIconCount) return;
    HouseGroupIcon* empty = nullptr;
    for (auto& mark : s.settings.group_icons) {
        if (mark.group == group) {
            if (mark.icon != icon) {
                mark = icon ? HouseGroupIcon{group, icon} : HouseGroupIcon{};
                s.dirty = true;
            }
            return;
        }
        if (!mark.group && !empty) empty = &mark;
    }
    if (icon && empty) {
        *empty = {group, icon};
        s.dirty = true;
    }
}

bool RoomLoadSettings() {
    auto& s = g_house_rooms;
    const void* director = PostCreatorDirector();
    char path[MAX_PATH * 2];
    long long day = -1;
    if (!ReadAt(director, kBondDayOffset, &day) || day < 0 || !RoomSettingsPath(director, path)) {
        return false;
    }
    if (!s.loaded || !TextEquals(path, s.save_path) || day < s.settings.day) {
        if (s.loaded && !TextEquals(path, s.save_path) && !RoomSaveSettings()) {
            Log(kOwner, "house_rooms: a previous campaign's room changes could not be saved");
        }
        lstrcpyA(s.save_path, path);
        HouseRoomSettings disk = {};
        HANDLE file = CreateFileA(s.save_path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD read = 0;
        if (file != INVALID_HANDLE_VALUE) {
            ReadFile(file, &disk, sizeof(disk), &read, nullptr);
            CloseHandle(file);
        }
        s.settings = {};
        constexpr DWORD legacy_size = offsetof(HouseRoomSettings, connections);
        constexpr DWORD connections_size = offsetof(HouseRoomSettings, group_icons);
        if ((read == legacy_size || read == connections_size || read == sizeof(disk)) &&
            disk.version == kRoomSettingsVersion && disk.day >= 0 && disk.day <= day) {
            for (auto& a : disk.assignments) {
                if (a.id <= 0 || !RoomKeyValid(a.room) || IsYardRoomKey(a.room)) {
                    a = {};
                }
            }
            for (auto& entry : disk.auto_rooms) {
                if (!RoomKeyValid(entry) || IsYardRoomKey(entry)) {
                    entry[0] = 0;
                }
            }
            for (auto& link : disk.connections) {
                if ((link.kind != kRoomDoor && link.kind != kRoomStairs) || link.locked > 1 ||
                    !RoomKeyValid(link.from) || !RoomKeyValid(link.to) || TextEquals(link.from, link.to)) {
                    link = {};
                }
            }
            for (auto& mark : disk.group_icons) {
                if (mark.group <= 0 || mark.icon < 1 || mark.icon > kHouseGroupIconCount) mark = {};
            }
            s.settings = disk;
        }
        s.settings.version = kRoomSettingsVersion;
        s.loaded = true;
        s.dirty = false;
        s.cat_count = 0;
        std::memset(s.visits, 0, sizeof(s.visits));
        std::memset(s.doors, 0, sizeof(s.doors));
        ++s.door_rev;
    }
    s.settings.day = day;
    return true;
}

bool HouseRoomComponents(void* house, int type, void* const** items, int* count) {
    void* entity = nullptr;
    void* scene = nullptr;
    return ReadAt(house, 0x18, &entity) && ReadAt(entity, 0x08, &scene) &&
           ComponentList(scene, type, items, count);
}

HouseRoom* FindHouseRoom(const char* key) {
    for (int i = 0; i < g_house_rooms.room_count; ++i) {
        auto& room = g_house_rooms.rooms[i];
        if (TextEquals(key, room.key)) {
            return &room;
        }
    }
    return nullptr;
}

bool RoomConnectionFits(const HouseRoom& from, const HouseRoom& to, int kind) {
    if (from.grid == to.grid || IsYardRoomKey(from.key) || IsYardRoomKey(to.key)) {
        return false;
    }
    if (kind == kRoomDoor) {
        const double gap = to.x - (from.x + from.width);
        return gap >= -1.1 && gap <= 2.1 && std::abs(to.y - from.y) <= 0.5;
    }
    const double gap = to.y - (from.y + from.height);
    const double left = from.x > to.x ? from.x : to.x;
    const double right = from.x + from.width < to.x + to.width ? from.x + from.width : to.x + to.width;
    return gap >= -1.1 && gap <= 2.1 && right - left >= 5.0;
}

bool RoomConnectionCandidate(const HouseRoom& room, const HouseRoom& neighbor, int side) {
    if (side == kRoomLeft) {
        return RoomConnectionFits(neighbor, room, kRoomDoor);
    }
    return RoomConnectionFits(room, neighbor, side == kRoomAbove ? kRoomStairs : kRoomDoor);
}

RoomConnection* RoomFindConnection(const char* from, const char* to, int kind) {
    for (auto& link : g_house_rooms.settings.connections) {
        if (link.kind == kind && TextEquals(link.from, from) && TextEquals(link.to, to)) {
            return &link;
        }
    }
    return nullptr;
}

bool RoomBuildConnection(const HouseRoom& from, const HouseRoom& to, int kind) {
    if (!RoomConnectionFits(from, to, kind) || RoomFindConnection(from.key, to.key, kind)) {
        return false;
    }
    RoomConnection* empty = nullptr;
    for (auto& link : g_house_rooms.settings.connections) {
        if (link.kind == 0 && !empty) {
            empty = &link;
        } else if (link.kind == kRoomDoor && kind == kRoomDoor &&
                   (TextEquals(link.from, from.key) || TextEquals(link.to, to.key))) {
            return false;
        }
    }
    if (!empty) {
        return false;
    }
    lstrcpynA(empty->from, from.key, sizeof(empty->from));
    lstrcpynA(empty->to, to.key, sizeof(empty->to));
    empty->kind = static_cast<unsigned char>(kind);
    empty->locked = 0;
    g_house_rooms.dirty = true;
    return true;
}

struct RoomConnectionPosition {
    double from_x, from_y, to_x, to_y;
};

double RoomLadderAnchorX(const HouseRoom& from, const HouseRoom& to) {
    if (TextEquals(from.key, "Basement1") && TextEquals(to.key, "Basement0")) {
        return from.width > 40 ? 26.0 : 10.0;
    }
    if (TextEquals(from.key, "Basement0")) {
        if (TextEquals(to.key, "Floor1_Large")) return 3.2;
        if (TextEquals(to.key, "Floor1_Small")) return 23.8;
        if (TextEquals(to.key, kAnnexLeft)) return 47.2;
    }
    if (TextEquals(from.key, "Floor1_Large")) {
        if (TextEquals(to.key, "Floor2_Small")) return 6.0;
        if (TextEquals(to.key, "SmallAttic")) return 6.5;
    }
    if (TextEquals(from.key, "Floor1_Small") && TextEquals(to.key, "Floor2_Large")) {
        return 27.0;
    }
    if (TextEquals(from.key, kAnnexLeft) && TextEquals(to.key, kAnnexRight)) {
        return 42.2;
    }
    if (TextEquals(from.key, "Floor2_Small")) {
        return 8.6;
    }
    if (TextEquals(from.key, "Floor2_Large")) {
        return 23.8;
    }
    if (TextEquals(from.key, kAnnexRight)) {
        return 39.0;
    }
    const double left = (from.x > to.x ? from.x : to.x) + 2.2;
    const double right = (from.x + from.width < to.x + to.width ? from.x + from.width : to.x + to.width) - 2.2;
    return right > left ? (left + right) * 0.5 : (from.x + from.width * 0.5);
}

RoomConnectionPosition RoomConnectionPositionOf(const HouseRoom& from, const HouseRoom& to, int kind) {
    if (kind == kRoomDoor) {
        return {from.x + from.width - 2.0, from.y + 1.0, to.x + 1.0, to.y + 1.0};
    }
    const double lx = RoomLadderAnchorX(from, to);
    return {lx, from.y + 1.0, lx, to.y + 1.0};
}

const RoomConnection* RoomPassage(const HouseRoom& a, const HouseRoom& b, bool* forward) {
    for (const auto& link : g_house_rooms.settings.connections) {
        if (!link.kind || link.locked) {
            continue;
        }
        if (TextEquals(link.from, a.key) && TextEquals(link.to, b.key) && RoomConnectionFits(a, b, link.kind)) {
            *forward = true;
            return &link;
        }
        if (TextEquals(link.from, b.key) && TextEquals(link.to, a.key) && RoomConnectionFits(b, a, link.kind)) {
            *forward = false;
            return &link;
        }
    }
    return nullptr;
}

bool MoundDoorsOff();

bool RoomRouteExists(const HouseRoom& from, const HouseRoom& to) {
    if (IsYardRoomKey(from.key) || IsYardRoomKey(to.key)) return false;
    if (MoundDoorsOff()) return true;
    const auto& s = g_house_rooms;
    bool seen[kRoomLimit] = {};
    const HouseRoom* pending[kRoomLimit] = {&from};
    seen[&from - s.rooms] = true;
    for (int head = 0, tail = 1; head < tail; ++head) {
        if (pending[head] == &to) {
            return true;
        }
        for (int i = 0; i < s.room_count; ++i) {
            bool forward = false;
            if (!seen[i] && RoomPassage(*pending[head], s.rooms[i], &forward)) {
                seen[i] = true;
                pending[tail++] = &s.rooms[i];
            }
        }
    }
    return false;
}

HouseRoomResident* FindRoomResident(long long id) {
    for (int i = 0; i < g_house_rooms.cat_count; ++i) {
        auto& resident = g_house_rooms.cats[i];
        if (resident.id == id) {
            return &resident;
        }
    }
    return nullptr;
}

bool HouseRoomSnapshot(void* house) {
    auto& s = g_house_rooms;
    s.room_count = 0;
    void* const* entries = nullptr;
    int count = 0;
    if (!HouseRoomComponents(house, kRoomGridComponent, &entries, &count)) {
        return false;
    }
    for (int i = 0; i < count && s.room_count < kRoomLimit; ++i) {
        auto* grid = static_cast<char*>(entries[i]);
        void* transform = nullptr;
        unsigned char dying = 1;
        HouseRoom room = {};
        if (!ReadAt(grid, kComponentDying, &dying) || dying ||
            !StdStringReadValue(grid + kRoomIdOffset, room.key, sizeof(room.key)) ||
            !RoomKeyValid(room.key) || !ReadAt(grid, 0x38, &transform) ||
            !ReadAt(transform, 0x80, &room.x) || !ReadAt(transform, 0x88, &room.y) ||
            !std::isfinite(room.x) || !std::isfinite(room.y) ||
            !ReadAt(grid, kRoomGridWidthOffset, &room.width) ||
            !ReadAt(grid, kRoomGridHeightOffset, &room.height) ||
            room.width < 3 || room.width > 128 || room.height < 3 || room.height > 64) {
            continue;
        }
        room.grid = grid;
        ReadAt(grid, kRoomCatCountOffset, &room.occupants);
        s.rooms[s.room_count++] = room;
    }
    return s.room_count > 0;
}

bool RoomCatLocation(char* cat, long long* id, HouseRoom** room) {
    void* grid = nullptr;
    if (!IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] ||
        !cat[kHouseCatHomeOffset] || !ReadAt(cat, kHouseCatIdOffset, id) || *id <= 0 ||
        !ReadAt(cat, kHouseCatHolderOffset, &grid)) {
        return false;
    }
    *room = nullptr;
    for (int i = 0; i < g_house_rooms.room_count; ++i) {
        auto& candidate = g_house_rooms.rooms[i];
        if (candidate.grid == grid) {
            *room = &candidate;
            break;
        }
    }
    return true;
}

void RoomResidentsSnapshot(void* house, bool allow_auto) {
    auto& s = g_house_rooms;
    void* const* entries = nullptr;
    int count = 0;
    if (!HouseRoomComponents(house, kHouseCatComponentType, &entries, &count)) {
        s.cat_count = 0;
        return;
    }
    HouseRoomResident next[kRoomResidentLimit];
    int n = 0;
    for (int i = 0; i < count && n < kRoomResidentLimit; ++i) {
        auto* cat = static_cast<char*>(entries[i]);
        long long id = 0;
        HouseRoom* room = nullptr;
        if (!RoomCatLocation(cat, &id, &room)) {
            continue;
        }
        const auto* before = FindRoomResident(id);
        const bool held = HouseCatIsHeld(cat) || cat[kHouseCatHeldOffset] != 0;
        const char* current = held ? (before ? before->room : "") : (room ? room->key : "");
        if (allow_auto && room && !held && !IsYardRoomKey(room->key) && RoomAutoEntry(room->key) &&
            (!before || !TextEquals(before->room, room->key)) && !RoomAssignment(id)) {
            RoomAssign(id, room->key);
        }
        const char* prev_room_ev = (before && before->room[0]) ? before->room : "Outside";
        const char* curr_room_ev = current[0] ? current : "Outside";
        if (before && !held && !TextEquals(prev_room_ev, curr_room_ev))
            HouseReworkEvent(house_rework::Event::RoomChanged, static_cast<std::uint64_t>(id), curr_room_ev);
        auto& resident = next[n++];
        resident.id = id;
        resident.cat = cat;
        resident.held = held;
        lstrcpynA(resident.room, current, sizeof(resident.room));
    }
    std::memcpy(s.cats, next, sizeof(next[0]) * n);
    s.cat_count = n;
}

bool RoomFindTile(const HouseRoom& room, int preferred, int radius, int* x, int* y) {
    const void* vtable = nullptr;
    RoomWalkableFn walkable = nullptr;
    if (!ReadAt(room.grid, 0, &vtable) || !ReadAt(vtable, 0x108, &walkable) ||
        !IsExecutableAddress(reinterpret_cast<const void*>(walkable), 16)) {
        return false;
    }
    for (int row = 1; row < room.height - 1; ++row) {
        for (int distance = 0; distance <= radius; ++distance) {
            const int cols[] = {preferred - distance, preferred + distance};
            for (int i = 0; i < (distance ? 2 : 1); ++i) {
                const int col = cols[i];
                if (col < 1 || col >= room.width - 1) {
                    continue;
                }
                const auto cell = (static_cast<std::uint64_t>(row) << 32) | static_cast<unsigned>(col);
                if (walkable(room.grid, cell)) {
                    *x = col;
                    *y = row;
                    return true;
                }
            }
        }
    }
    return false;
}

double RoomCenter(const HouseRoom& room) {
    return room.x + 0.5 * room.width;
}

bool RoomTransfer(char* cat, const HouseRoom& from, const HouseRoom& to, long long id, bool night,
                  int preferred = 0) {
    char* transform = nullptr;
    char* body = nullptr;
    int x = 0, y = 0;
    if (from.grid == to.grid || IsYardRoomKey(to.key) || !ReadAt(cat, 0x40, &transform) ||
        !IsWritableAddress(transform, 0xC9) ||
        !ReadAt(cat, kHouseCatBodyOffset, &body) ||
        !IsWritableAddress(body, kBodyOnGroundOffset + 1) ||
        !IsWritableAddress(cat + kHouseCatStateOffset, sizeof(int))) {
        return false;
    }
    if (night) {
        preferred = RoomCenter(from) < RoomCenter(to) ? 1 : to.width - 2;
    }
    if (!RoomFindTile(to, preferred, night ? to.width : 2, &x, &y)) {
        if (!night) {
            return false;
        }
        x = to.width / 2;
        y = to.height / 2;
    }
    auto* position = reinterpret_cast<double*>(transform + 0x80);
    const double old_x = position[0], old_y = position[1];
    position[0] = to.x + x;
    position[1] = to.y + y + 0.1;
    g_house_rooms.add(to.grid, cat);
    void* actual = nullptr;
    if (!ReadAt(cat, kHouseCatHolderOffset, &actual) || actual != to.grid) {
        position[0] = old_x;
        position[1] = old_y;
        return false;
    }
    transform[0xC8] = 1;
    *reinterpret_cast<double*>(body + kBodySpeedXOffset) = 0.0;
    *reinterpret_cast<double*>(body + kBodySpeedYOffset) = 0.0;
    body[kBodyOnGroundOffset] = 0;
    *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 0;
    if (auto* cached = HouseClassRoomCat(id)) {
        cached->room = to.grid;
    }
    if (night) {
        void* affected[] = {from.grid, to.grid};
        for (void* room : affected) {
            auto* day = static_cast<char*>(room) + kRoomComfortDayOffset;
            if (IsWritableAddress(day, sizeof(long long))) {
                *reinterpret_cast<long long*>(day) = -1;
            }
        }
    }
    return true;
}

bool HouseCatIsHeld(const void* house_cat) {
    if (!house_cat) return false;
    void* dragger = g_house_rooms.dragger;
    if (!dragger || !ComponentActive(dragger)) {
        void* entity = nullptr;
        void* scene = nullptr;
        void* const* items = nullptr;
        int count = 0;
        if (ReadAt(house_cat, 0x18, &entity) && entity && ReadAt(entity, 0x08, &scene) && scene &&
            ComponentList(scene, kCatDraggerComponent, &items, &count) && count > 0 && items[0]) {
            dragger = items[0];
            g_house_rooms.dragger = dragger;
        } else {
            return false;
        }
    }
    void* held = nullptr;
    return ReadAt(dragger, kCatDraggerHeldOffset, &held) && held == house_cat;
}

bool HouseRoomCatSuppressPhysics(const void* house_cat) {
    if (!house_cat || HouseCatIsHeld(house_cat)) return false;
    for (const auto& v : g_house_rooms.visits) {
        if (v.id && v.cat == house_cat && v.phase >= kTravDoorPush) {
            return true;
        }
    }
    return HouseBugCatInAir(house_cat);
}

bool HouseRoomTryCatchBasement(void* house_cat, double x, double y) {
    auto& s = g_house_rooms;
    if (!s.ready || !s.add || !house_cat) return false;
    char* cat = static_cast<char*>(house_cat);
    char* transform = nullptr;
    if (!ReadAt(cat, 0x40, &transform) || !transform || !IsWritableAddress(transform, 0xC9)) {
        return false;
    }
    for (int i = 0; i < s.room_count; ++i) {
        const auto& r = s.rooms[i];
        if (r.y >= -0.5 || IsYardRoomKey(r.key)) continue;
        if (x >= r.x + 0.7 && x <= r.x + r.width - 0.7 &&
            y >= r.y + 0.5 && y <= r.y + r.height - 0.35) {
            auto* pos = reinterpret_cast<double*>(transform + 0x80);
            const double old_x = pos[0], old_y = pos[1];
            double cx = x;
            double cy = y;
            if (cx < r.x + 1.15) cx = r.x + 1.15;
            if (cx > r.x + r.width - 1.15) cx = r.x + r.width - 1.15;
            if (cy < r.y + 1.05) cy = r.y + 1.05;
            if (cy > r.y + r.height - 1.2) cy = r.y + r.height - 1.2;
            pos[0] = cx;
            pos[1] = cy;
            s.add(r.grid, cat);
            void* actual = nullptr;
            if (ReadAt(cat, kHouseCatHolderOffset, &actual) && actual == r.grid) {
                transform[0xC8] = 1;
                long long id = 0;
                if (ReadAt(cat, kHouseCatIdOffset, &id)) {
                    if (auto* cached = HouseClassRoomCat(id)) cached->room = r.grid;
                }
                return true;
            }
            pos[0] = old_x;
            pos[1] = old_y;
        }
    }
    return false;
}

void HouseRoomAfterCatUpdate(void* house_cat) {
    if (!house_cat) return;
    char* cat = static_cast<char*>(house_cat);
    auto& s = g_house_rooms;
    if (HouseCatIsHeld(cat)) {
        void* transform = nullptr;
        void* renderer = nullptr;
        double y = 0.0;
        if (ReadAt(cat, 0x40, &transform) && transform && ReadAt(transform, 0x88, &y) && y < 1.2 &&
            ReadAt(cat, 0x48, &renderer) && renderer && g_swf.set_layer) {
            void* world = SwfRendererWorld(renderer);
            if (world && world != s.held_layer_world) {
                s.held_layer_world = world;
                s.held_layer = 23;
                const unsigned long long cam20 = SwfLayerCameras(world, 20);
                if (cam20) {
                    int found = -1;
                    for (int layer = 24; layer <= 31; ++layer) {
                        if (SwfLayerCameras(world, layer) == cam20) { found = layer; break; }
                    }
                    if (found < 0) {
                        for (int layer = 24; layer <= 31; ++layer) {
                            if ((SwfLayerCameras(world, layer) & cam20) != 0) { found = layer; break; }
                        }
                    }
                    if (found >= 24) s.held_layer = found;
                }
            }
            int cur_layer = 0;
            if (s.held_layer >= 23 && ReadAt(renderer, kSwfRendererLayer, &cur_layer) && cur_layer != s.held_layer) {
                g_swf.set_layer(renderer, s.held_layer);
            }
        }
        return;
    }
    if (HouseRoomCatSuppressPhysics(cat)) {
        if (IsWritableAddress(cat + kHouseCatStateOffset, sizeof(int))) {
            *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 2;
        }
        if (IsWritableAddress(cat + kHouseCatTimerOffset, sizeof(double))) {
            *reinterpret_cast<double*>(cat + kHouseCatTimerOffset) = 5.0;
        }
        if (IsWritableAddress(cat + kHouseCatMomentTimerOffset, sizeof(double))) {
            *reinterpret_cast<double*>(cat + kHouseCatMomentTimerOffset) = 0.0;
        }
        void* renderer = nullptr;
        int cur_layer = 0;
        if (g_swf.set_layer && ReadAt(cat, 0x48, &renderer) && renderer &&
            ReadAt(renderer, kSwfRendererLayer, &cur_layer) && cur_layer != 16) {
            g_swf.set_layer(renderer, 16);
        }
    }
}

bool RoomTransferKeepPos(char* cat, const HouseRoom& from, const HouseRoom& to, long long id) {
    char* transform = nullptr;
    if (from.grid == to.grid || IsYardRoomKey(to.key) || !g_house_rooms.add || !ReadAt(cat, 0x40, &transform) ||
        !IsWritableAddress(transform, 0xC9)) {
        return false;
    }
    auto* pos = reinterpret_cast<double*>(transform + 0x80);
    const double saved_x = pos[0], saved_y = pos[1];
    double test_x = saved_x;
    double test_y = saved_y;
    if (test_x < to.x + 1.1) test_x = to.x + 1.1;
    if (test_x > to.x + to.width - 1.1) test_x = to.x + to.width - 1.1;
    if (test_y < to.y + 1.05) test_y = to.y + 1.05;
    if (test_y > to.y + to.height - 1.2) test_y = to.y + to.height - 1.2;
    pos[0] = test_x;
    pos[1] = test_y;
    g_house_rooms.add(to.grid, cat);
    pos[0] = saved_x;
    pos[1] = saved_y;
    transform[0xC8] = 1;
    void* actual = nullptr;
    if (!ReadAt(cat, kHouseCatHolderOffset, &actual) || actual != to.grid) {
        return false;
    }
    if (auto* cached = HouseClassRoomCat(id)) {
        cached->room = to.grid;
    }
    return true;
}

bool RoomCatAnimatorBusy(const char* cat) {
    void* animator = nullptr;
    unsigned char busy = 0;
    return ReadAt(cat, kHouseCatAnimatorOffset, &animator) && animator &&
           ReadAt(animator, kAnimatorBusyOffset, &busy) && busy != 0;
}

void RoomCatSetFacing(char* cat, int dir) {
    void* animator = nullptr;
    if (dir != 0 && ReadAt(cat, kHouseCatAnimatorOffset, &animator) && animator &&
        IsWritableAddress(static_cast<char*>(animator) + kAnimatorFacingOffset, sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(animator) + kAnimatorFacingOffset) = dir > 0 ? 1 : -1;
    }
}

void RoomCatPlayClip(char* cat, const char* label, const char* fallback) {
    void* animator = nullptr;
    if (!ReadAt(cat, kHouseCatAnimatorOffset, &animator) || !animator) return;
    if (label && label[0] && HouseCatHasPose(animator, label)) {
        HouseClassPlay(cat, label);
    } else if (fallback && fallback[0]) {
        HouseClassPlay(cat, fallback);
    }
}

void RoomTouchDoorMotion(const char* from, const char* to, int dir, ULONGLONG now, ULONGLONG hold_ms) {
    auto& s = g_house_rooms;
    HouseDoorMotion* slot = nullptr;
    for (auto& d : s.doors) {
        if (d.start && TextEquals(d.from, from) && TextEquals(d.to, to)) {
            const ULONGLONG end_close = d.hold_until + kRoomDoorSwingMs;
            if (now < d.hold_until) {
                if (now + hold_ms > d.hold_until) {
                    d.hold_until = now + hold_ms;
                    ++s.door_rev;
                }
                return;
            }
            if (now < end_close) {
                const ULONGLONG remain = end_close - now;
                d.start = now > remain ? now - remain : 1;
                d.hold_until = now + (kRoomDoorSwingMs - remain) + hold_ms;
                ++s.door_rev;
                return;
            }
            slot = &d;
            break;
        }
    }
    if (!slot) {
        for (auto& d : s.doors) {
            if (!d.start || now >= d.hold_until + kRoomDoorSwingMs) {
                slot = &d;
                break;
            }
        }
    }
    if (!slot) slot = &s.doors[0];
    lstrcpynA(slot->from, from, sizeof(slot->from));
    lstrcpynA(slot->to, to, sizeof(slot->to));
    slot->start = now;
    slot->hold_until = now + kRoomDoorSwingMs + hold_ms;
    slot->dir = dir >= 0 ? 1 : -1;
    ++s.door_rev;
}

bool RoomCatIsScheduled(long long id) {
    for (const auto& v : g_house_rooms.visits) {
        if (v.id == id && v.phase != kTravNone) return true;
    }
    return HouseBugCatBusy(id) || HouseBoxCatBusy(id);
}

bool MoundRoomLocksHouseCat(const void* house_cat);
void MoundRoomPolicyRefresh(void* house);
bool RoomCatCanVisit(const HouseRoomResident& resident, bool start) {
    const char* cat = resident.cat;
    const char* body = nullptr;
    int state = 0;
    unsigned char grounded = 0;
    if (!ReadAt(cat, kHouseCatBodyOffset, &body) || !ReadAt(body, kBodyOnGroundOffset, &grounded) ||
        !grounded || HouseCatIsHeld(cat) || cat[kHouseCatHeldOffset] || cat[kHouseCatFlungOffset] ||
        !ReadAt(cat, kHouseCatStateOffset, &state) || (start ? state != 2 : state != 2 && state != 7)) {
        return false;
    }
    const int bond = BondIndex(resident.id);
    const auto* rule = HouseClassRuleOfHouseCat(cat);
    return !MoundRoomLocksHouseCat(cat) && !(bond >= 0 && BondYoungKitten(bond)) &&
           !(rule && (rule->unseen_only || rule->blink || rule->loner_walk)) &&
           !HouseClassCeilingActive(resident.id);
}

bool RoomVisitTiles(const HouseRoom& from, const HouseRoom& to, int* x, int* y, int* arrival) {
    bool forward = false;
    const RoomConnection* link = RoomPassage(from, to, &forward);
    if (!link) {
        return false;
    }
    const auto pos = forward ? RoomConnectionPositionOf(from, to, link->kind)
                             : RoomConnectionPositionOf(to, from, link->kind);
    const double entrance = forward ? pos.from_x : pos.to_x;
    const double exit = forward ? pos.to_x : pos.from_x;
    *arrival = static_cast<int>(std::round(exit - to.x));
    return RoomFindTile(from, static_cast<int>(std::round(entrance - from.x)), 2, x, y);
}

HouseRoom* RoomVisitDestination(const HouseRoom& from, int* x, int* y) {
    HouseRoom* pick = nullptr;
    int options = 0;
    for (int i = 0; i < g_house_rooms.room_count; ++i) {
        auto& to = g_house_rooms.rooms[i];
        int sx = 0, sy = 0, preferred = 0, dx = 0, dy = 0;
        if (RoomVisitTiles(from, to, &sx, &sy, &preferred) && RoomFindTile(to, preferred, 3, &dx, &dy) &&
            HouseClassRoll(++options) == 0) {
            pick = &to;
            *x = sx;
            *y = sy;
        }
    }
    return pick;
}

void RoomReleaseTraversal(HouseRoomVisit& v) {
    if (v.cat && v.phase >= kTravDoorPush && IsWritableAddress(v.cat + kHouseCatStateOffset, sizeof(int))) {
        *reinterpret_cast<int*>(v.cat + kHouseCatStateOffset) = 2;
        if (IsWritableAddress(v.cat + kHouseCatTimerOffset, sizeof(double))) {
            *reinterpret_cast<double*>(v.cat + kHouseCatTimerOffset) = 1.5;
        }
        char* body = nullptr;
        if (ReadAt(v.cat, kHouseCatBodyOffset, &body) && body &&
            IsWritableAddress(body + kBodySpeedXOffset, kBodyOnGroundOffset - kBodySpeedXOffset + 1)) {
            *reinterpret_cast<double*>(body + kBodySpeedXOffset) = 0.0;
            *reinterpret_cast<double*>(body + kBodySpeedYOffset) = 0.0;
            body[kBodyOnGroundOffset] = 1;
        }
    }
    v = {};
}

void RoomAdvanceTraversals(ULONGLONG now, double dt) {
    auto& s = g_house_rooms;
    for (auto& v : s.visits) {
        if (!v.id || v.phase == kTravNone) continue;
        auto* resident = FindRoomResident(v.id);
        auto* from = FindHouseRoom(v.from);
        auto* to = FindHouseRoom(v.to);
        if (!resident || !resident->cat || !from || !to || resident->cat[kComponentDying] ||
            HouseCatIsHeld(resident->cat) || resident->cat[kHouseCatFlungOffset] ||
            MoundRoomLocksHouseCat(resident->cat)) {
            RoomReleaseTraversal(v);
            continue;
        }
        v.cat = resident->cat;
        char* cat = v.cat;
        char* transform = nullptr;
        if (!ReadAt(cat, 0x40, &transform) || !transform || !IsWritableAddress(transform, 0xC9)) {
            RoomReleaseTraversal(v);
            continue;
        }
        auto* pos = reinterpret_cast<double*>(transform + 0x80);

        if (v.phase == kTravApproach) {
            bool forward = false;
            const RoomConnection* link = RoomPassage(*from, *to, &forward);
            if (!link || now >= v.expires || !TextEquals(resident->room, v.from) || !RoomCatCanVisit(*resident, false)) {
                v = {};
                continue;
            }
            const auto cpos = forward ? RoomConnectionPositionOf(*from, *to, link->kind)
                                      : RoomConnectionPositionOf(*to, *from, link->kind);
            const double target_x = from->x + v.x + 0.5;
            const double floor_y = from->y + 1.0;
            int cell[2] = {};
            const bool by_cell = HouseClassCatCell(cat, cell) &&
                                 std::abs(cell[0] - v.x) <= 1 && std::abs(cell[1] - v.y) <= 1;
            const bool by_pos = std::abs(pos[0] - target_x) <= 0.95 && std::abs(pos[1] - floor_y) <= 0.55;
            if (!by_cell && !by_pos) {
                int state = 0;
                if (ReadAt(cat, kHouseCatStateOffset, &state) && state == 2 &&
                    IsWritableAddress(cat + kRoomWalkTargetOffset, 2 * sizeof(int))) {
                    auto* target = reinterpret_cast<int*>(cat + kRoomWalkTargetOffset);
                    target[0] = v.x;
                    target[1] = v.y;
                    *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 7;
                }
                continue;
            }
            v.kind = link->kind;
            lstrcpynA(v.link_from, link->from, sizeof(v.link_from));
            lstrcpynA(v.link_to, link->to, sizeof(v.link_to));
            v.dir = forward ? 1 : -1;
            v.start_x = pos[0];
            v.start_y = floor_y;
            v.end_y = to->y + 1.0;
            v.transferred = false;
            v.door_opened = false;
            v.phase_start = now;
            v.expires = now + 9000;

            int arrival_col = static_cast<int>(std::round((forward ? cpos.to_x : cpos.from_x) - to->x));
            int dx = arrival_col, dy = 1;
            if (!RoomFindTile(*to, arrival_col, 3, &dx, &dy)) {
                dx = arrival_col < 1 ? 1 : (arrival_col >= to->width - 1 ? to->width - 2 : arrival_col);
            }

            if (link->kind == kRoomDoor) {
                const auto& left_r = forward ? *from : *to;
                const auto& right_r = forward ? *to : *from;
                v.wall_x = (left_r.x + left_r.width + right_r.x) * 0.5 - 0.06;
                double dest_x = to->x + dx + 0.5;
                if (v.dir > 0 && dest_x < v.wall_x + 1.35) dest_x = v.wall_x + 1.35;
                if (v.dir < 0 && dest_x > v.wall_x - 1.35) dest_x = v.wall_x - 1.35;
                v.end_x = dest_x;
                v.phase = kTravDoorPush;
                RoomCatSetFacing(cat, v.dir);
                RoomCatPlayClip(cat, "REATdoorPush", "swat");
            } else {
                v.ladder_x = cpos.from_x;
                double dest_x = to->x + dx + 0.5;
                if (std::abs(dest_x - v.ladder_x) < 0.75) {
                    const double step_dir = (v.ladder_x > to->x + to->width * 0.5) ? -1.0 : 1.0;
                    dest_x = v.ladder_x + step_dir * 1.15;
                    if (dest_x < to->x + 1.2) dest_x = to->x + 1.2;
                    if (dest_x > to->x + to->width - 1.2) dest_x = to->x + to->width - 1.2;
                }
                v.end_x = dest_x;
                v.phase = kTravLadderAlign;
                RoomCatSetFacing(cat, v.ladder_x >= pos[0] ? 1 : -1);
                RoomCatPlayClip(cat, "walk", "walk");
            }
            continue;
        }

        if (now >= v.expires) {
            if (!v.transferred) RoomTransferKeepPos(cat, *from, *to, v.id);
            RoomReleaseTraversal(v);
            continue;
        }

        const ULONGLONG age = now - v.phase_start;

        if (v.phase == kTravDoorPush) {
            bool forward = false;
            if (!v.door_opened && !RoomPassage(*from, *to, &forward)) {
                RoomReleaseTraversal(v);
                continue;
            }
            pos[1] = v.start_y;
            transform[0xC8] = 1;
            RoomCatSetFacing(cat, v.dir);
            if (!v.door_opened && age >= 150) {
                v.door_opened = true;
                RoomTouchDoorMotion(v.link_from, v.link_to, v.dir, now, 1100);
            }
            if (age >= 480) {
                v.phase = kTravDoorCross;
                v.phase_start = now;
                RoomCatPlayClip(cat, "walk", "walk");
            }
            continue;
        }

        if (v.phase == kTravDoorCross) {
            RoomTouchDoorMotion(v.link_from, v.link_to, v.dir, now, 360);
            RoomCatSetFacing(cat, v.dir);
            if (!RoomCatAnimatorBusy(cat)) {
                RoomCatPlayClip(cat, "walk", "walk");
            }
            const double speed = 3.8;
            const double delta = v.end_x - pos[0];
            const double step = speed * dt;
            if (std::abs(delta) <= step) {
                pos[0] = v.end_x;
            } else {
                pos[0] += (delta > 0.0 ? step : -step);
            }
            pos[1] = v.start_y;
            transform[0xC8] = 1;
            if (!v.transferred && ((v.dir > 0 && pos[0] >= v.wall_x + 0.65) ||
                                   (v.dir < 0 && pos[0] <= v.wall_x - 0.65))) {
                v.transferred = RoomTransferKeepPos(cat, *from, *to, v.id);
            }
            if (std::abs(pos[0] - v.end_x) <= 0.05) {
                if (!v.transferred) RoomTransferKeepPos(cat, *from, *to, v.id);
                s.last_visitor = v.id;
                LogOnce(&g_logged_room_visit, kOwner, "house_rooms: a cat walked through a door");
                RoomReleaseTraversal(v);
            }
            continue;
        }

        if (v.phase == kTravLadderAlign) {
            if (!RoomCatAnimatorBusy(cat)) {
                RoomCatPlayClip(cat, "walk", "walk");
            }
            const double delta = v.ladder_x - pos[0];
            const double step = 3.6 * dt;
            if (std::abs(delta) <= step || age > 700) {
                pos[0] = v.ladder_x;
                pos[1] = v.start_y;
                transform[0xC8] = 1;
                v.phase = kTravLadderClimb;
                v.phase_start = now;
                RoomCatSetFacing(cat, (v.id & 1) ? 1 : -1);
                RoomCatPlayClip(cat, v.dir > 0 ? "REATclimbUp" : "REATclimbDown", "walk");
            } else {
                RoomCatSetFacing(cat, delta >= 0.0 ? 1 : -1);
                pos[0] += (delta > 0.0 ? step : -step);
                pos[1] = v.start_y;
                transform[0xC8] = 1;
            }
            continue;
        }

        if (v.phase == kTravLadderClimb) {
            if (!RoomCatAnimatorBusy(cat)) {
                RoomCatPlayClip(cat, v.dir > 0 ? "REATclimbUp" : "REATclimbDown", "walk");
            }
            const double climb_speed = v.dir > 0 ? 3.2 : 2.8;
            const double delta = v.end_y - pos[1];
            const double step = climb_speed * dt;
            pos[0] = v.ladder_x;
            if (std::abs(delta) <= step) {
                pos[1] = v.end_y;
                transform[0xC8] = 1;
                v.transferred = RoomTransferKeepPos(cat, *from, *to, v.id);
                v.phase = kTravLadderExit;
                v.phase_start = now;
                RoomCatSetFacing(cat, v.end_x >= pos[0] ? 1 : -1);
                RoomCatPlayClip(cat, "walk", "walk");
            } else {
                pos[1] += (delta > 0.0 ? step : -step);
                transform[0xC8] = 1;
            }
            continue;
        }

        if (v.phase == kTravLadderExit) {
            if (!RoomCatAnimatorBusy(cat)) {
                RoomCatPlayClip(cat, "walk", "walk");
            }
            const double delta = v.end_x - pos[0];
            const double step = 3.6 * dt;
            if (std::abs(delta) <= step || age > 900) {
                pos[0] = v.end_x;
                pos[1] = v.end_y;
                transform[0xC8] = 1;
                if (!v.transferred) RoomTransferKeepPos(cat, *from, *to, v.id);
                s.last_visitor = v.id;
                LogOnce(&g_logged_room_visit, kOwner, "house_rooms: a cat climbed a ladder");
                RoomReleaseTraversal(v);
            } else {
                RoomCatSetFacing(cat, delta >= 0.0 ? 1 : -1);
                pos[0] += (delta > 0.0 ? step : -step);
                pos[1] = v.end_y;
                transform[0xC8] = 1;
            }
        }
    }
}

void RoomRoamTick(ULONGLONG now) {
    auto& s = g_house_rooms;
    if (now < s.visit_tick || s.cat_count == 0 || s.room_count < 2) {
        return;
    }
    int active = 0;
    HouseRoomVisit* free_slot = nullptr;
    for (auto& v : s.visits) {
        if (v.id && v.phase != kTravNone) {
            ++active;
        } else if (!free_slot) {
            free_slot = &v;
        }
    }
    if (active >= 4 || !free_slot) {
        s.visit_tick = now + 2000;
        return;
    }
    s.visit_tick = now + 2600 + HouseClassRoll(2600);
    const int start = HouseClassRoll(s.cat_count);
    for (int i = 0; i < s.cat_count; ++i) {
        const auto& cat = s.cats[(start + i) % s.cat_count];
        auto* from = FindHouseRoom(cat.room);
        if (!from || RoomCatIsScheduled(cat.id) || (s.cat_count > 1 && cat.id == s.last_visitor) ||
            !RoomCatCanVisit(cat, true) || !IsWritableAddress(cat.cat + kRoomWalkTargetOffset, 2 * sizeof(int))) {
            continue;
        }
        int sx = 0, sy = 0;
        auto* to = RoomVisitDestination(*from, &sx, &sy);
        if (!to) {
            continue;
        }
        *free_slot = {};
        free_slot->id = cat.id;
        free_slot->cat = cat.cat;
        free_slot->phase = kTravApproach;
        free_slot->x = sx;
        free_slot->y = sy;
        free_slot->expires = now + 14000;
        lstrcpynA(free_slot->from, from->key, sizeof(free_slot->from));
        lstrcpynA(free_slot->to, to->key, sizeof(free_slot->to));
        auto* target = reinterpret_cast<int*>(cat.cat + kRoomWalkTargetOffset);
        target[0] = sx;
        target[1] = sy;
        *reinterpret_cast<int*>(cat.cat + kHouseCatStateOffset) = 7;
        return;
    }
    s.last_visitor = 0;
}

constexpr std::uint16_t kGroundStoneChar = 622;
struct RoomGroundCut {
    void* renderer;
    unsigned char* root;
    unsigned char* stone;
    unsigned char* shape;
    unsigned char* clip;
    unsigned char* border;
    int variant;
    int state;
    char name[24];
    char border_name[28];
};
RoomGroundCut g_ground_cut = {};
volatile LONG g_logged_ground_cut_off = 0;

void RoomUpdateGroundCut() {
    auto& g = g_ground_cut;
    if (g.state == 0) {
        const auto base = g_game_base;
        const bool ok = base &&
            (PrologueMatches(base, kCreateClipRva, kExpectedCreateClipPrologue, sizeof(kExpectedCreateClipPrologue)) ||
             IsMewjectorHookEntry(base, kCreateClipRva)) &&
            (PrologueMatches(base, kAddChildRva, kExpectedAddChildPrologue, sizeof(kExpectedAddChildPrologue)) ||
             IsMewjectorHookEntry(base, kAddChildRva)) &&
            (PrologueMatches(base, kCopyPlacementRva, kExpectedCopyPlacementPrologue,
                             sizeof(kExpectedCopyPlacementPrologue)) ||
             IsMewjectorHookEntry(base, kCopyPlacementRva));
        g.state = ok ? 1 : -1;
        if (!ok) Log(kOwner, "house_rooms: the clip code didn't match; the ground stays over the basements");
    }
    if (g.state != 1) return;
    const auto* low = FindHouseRoom("Basement0");
    const auto* deep = FindHouseRoom("Basement1");
    const int mask = (low ? 1 : 0) | (deep ? 2 : 0);
    const bool wide = (low && low->width > 40) || (deep && deep->width > 40);
    const int variant = mask ? mask + (wide ? 3 : 0) : 0;
    void* renderer = SwfScreenRenderer(kSwfScreenGround);
    if (renderer != g.renderer) {
        const int state = g.state;
        g = {};
        g.state = state;
        g.renderer = renderer;
    }
    if (!renderer) return;
    if (!g.stone) {
        unsigned char* root = nullptr;
        std::uint16_t stone_char = 0;
        if (!ReadAt(renderer, kSwfRendererClip, &root) || !root || ClipChildCount(root) <= 1) return;
        unsigned char* stone = ClipChildren(root)[1];
        if (!stone || !ReadAt(stone, 0x0C, &stone_char) || stone_char != kGroundStoneChar || ClipChildCount(stone) <= 1 ||
            !ClipChildren(stone)[1]) {
            LogOnce(&g_logged_ground_cut_off, kOwner, "house_rooms: the ground's stone isn't where it was; it stays whole");
            g.state = -1;
            return;
        }
        g.root = root;
        g.stone = stone;
        g.shape = ClipChildren(stone)[1];
    }
    if (variant != g.variant) {
        if (g.clip) SetClipVisible(g.clip, false);
        if (g.border) SetClipVisible(g.border, false);
        g.clip = nullptr;
        g.border = nullptr;
        g.variant = variant;
        if (variant) {
            GameString symbol;
            char symbol_name[28];
            const char size_ch = variant > 3 ? 'L' : 'S';
            const int mask_num = (variant - 1) % 3 + 1;
            wsprintfA(symbol_name, "REATGroundCut%c%d", size_ch, mask_num);
            unsigned char* clip = InitGameString(&symbol, symbol_name)
                ? reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol) : nullptr;
            if (!clip || !IsWritableAddress(clip, kDoMatrix + 0x18)) {
                LogOnce(&g_logged_ground_cut_off, kOwner, "house_rooms: REATGroundCut is missing (reatHouseRooms.swf)");
            } else {
                reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(clip, g.shape);
                wsprintfA(g.name, "reatgroundcut%d", variant);
                *reinterpret_cast<const char**>(clip + kDoName) = g.name;
                reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(g.stone, clip, false);
                SetClipVisible(clip, true);
                g.clip = clip;
                char text[200];
                const auto* at = low ? low : deep;
                wsprintfA(text, "house_rooms: the ground is cut over the basements (%s; Basement0/1 %d %d; first at %d, %d, "
                          "%d x %d; the cut assumes 1, -6 / 1, -12)", symbol_name, low ? 1 : 0, deep ? 1 : 0,
                          static_cast<int>(at->x), static_cast<int>(at->y), at->width, at->height);
                Log(kOwner, text);
            }
            wsprintfA(symbol_name, "REATBasementBorder%c%d", size_ch, mask_num);
            GameString bsym;
            unsigned char* border = g.root && InitGameString(&bsym, symbol_name)
                ? reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &bsym) : nullptr;
            if (border && IsWritableAddress(border, kSwfDoColor + 8 * sizeof(float))) {
                reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(border, g.stone);
                const float neutral[8] = {1, 1, 1, 1, 0, 0, 0, 0};
                std::memcpy(border + kSwfDoColor, neutral, sizeof(neutral));
                float* bm = reinterpret_cast<float*>(border + kDoMatrix);
                bm[0] = bm[1] = 1.0f;
                bm[2] = bm[3] = bm[4] = bm[5] = 0.0f;
                wsprintfA(g.border_name, "reatbasementborder%d", variant);
                *reinterpret_cast<const char**>(border + kDoName) = g.border_name;
                reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(g.root, border, false);
                SetClipVisible(border, true);
                g.border = border;
            }
        }
    }
    SetClipVisible(g.shape, !g.clip);
}

void HouseRoomsUpdate(void* house) {
    auto& s = g_house_rooms;
    const ULONGLONG now = GetTickCount64();
    if (!s.ready) {
        return;
    }
    if (s.house != house) {
        s.house = house;
        s.dragger = nullptr;
        s.held_layer_world = nullptr;
        s.held_layer = 0;
        std::memset(s.visits, 0, sizeof(s.visits));
        std::memset(s.doors, 0, sizeof(s.doors));
        ++s.door_rev;
        s.visit_tick = now + 2800;
        s.frame_tick = now;
        s.snapshot_tick = 0;
    }
    void* const* draggers = nullptr;
    int dcount = 0;
    if (HouseRoomComponents(house, kCatDraggerComponent, &draggers, &dcount) && dcount > 0) {
        s.dragger = draggers[0];
    }
    double dt = s.frame_tick && now >= s.frame_tick ? (now - s.frame_tick) * 0.001 : (1.0 / 60.0);
    if (dt < 0.001) dt = 0.001;
    if (dt > 0.05) dt = 0.05;
    s.frame_tick = now;

    if (s.room_count > 0 && s.cat_count > 0) {
        RoomAdvanceTraversals(now, dt);
    }

    if (now - s.snapshot_tick < 350) {
        return;
    }
    s.snapshot_tick = now;
    if (!HouseRoomSnapshot(house) || !RoomLoadSettings()) {
        if (!s.loaded) {
            s.room_count = s.cat_count = 0;
        }
        return;
    }
    if (FindHouseRoom(kAnnexLeft) && FindHouseRoom(kAnnexRight)) {
        LogOnce(&g_logged_annex, kOwner, "house_rooms: both annex rooms loaded");
    }
    RoomResidentsSnapshot(house, true);
    RoomUpdateGroundCut();
    RoomRoamTick(now);
    if (!RoomSaveSettings()) {
        Log(kOwner, "house_rooms: could not save room assignments");
    }
}

void HouseRoomsPrepareNight(void* house) {
    HouseYardRestoreInventory(nullptr);
    auto& s = g_house_rooms;
    int moved = 0, unavailable = 0;
    if (s.ready && HouseRoomSnapshot(house) && RoomLoadSettings()) {
        for (auto& v : s.visits) RoomReleaseTraversal(v);
        RoomResidentsSnapshot(house, true);
        MoundRoomPolicyRefresh(house);
        for (int i = 0; i < s.cat_count; ++i) {
            const auto& resident = s.cats[i];
            const auto* assignment = RoomAssignment(resident.id);
            if (!assignment || resident.held || MoundRoomLocksHouseCat(resident.cat)) {
                continue;
            }
            auto* from = FindHouseRoom(resident.room);
            auto* to = FindHouseRoom(assignment->room);
            if (!from || !to || IsYardRoomKey(to->key)) {
                ++unavailable;
            } else if (from != to) {
                if (RoomRouteExists(*from, *to) && RoomTransfer(resident.cat, *from, *to, resident.id, true)) {
                    ++moved;
                } else {
                    ++unavailable;
                }
            }
        }
        if (moved && s.refresh_comfort) {
            for (int i = 0; i < s.room_count; ++i) {
                s.refresh_comfort(s.rooms[i].grid);
            }
        }
        RoomSaveSettings();
        char line[120];
        wsprintfA(line, "house_rooms: %d cats returned to assigned rooms before night, %d unavailable", moved, unavailable);
        Log(kOwner, line);
    }

}

void MoundNightPolicyEnter(void* house);
void MoundNightPolicyLeave();
void* __fastcall Hook_HouseRoomsNight(void* house,void* report){
    MoundNightPolicyEnter(house);
    void* result=g_house_rooms.original_night(house,report);
    MoundNightPolicyLeave();
    return result;
}

bool g_yard_outside_ready = false;

void __fastcall Hook_RoomAddCat(void* room, void* cat) {
    if (IsYardRoomGrid(room)) {
        return;
    }
    if (g_house_rooms.add) {
        g_house_rooms.add(room, cat);
    }
}

bool __fastcall Hook_HouseRoomUnlocked(void* save, GameString* id) {
    auto& s = g_house_rooms;
    if (id && id->capacity == 0xF) {
        if (g_yard_outside_ready && (StdStringEquals(id, kFrontYard) || StdStringEquals(id, kBackYard))) {
            InitGameString(id, "Floor1_Large");
        } else if (s.ready && (StdStringEquals(id, kAnnexLeft) || StdStringEquals(id, kAnnexRight))) {
            InitGameString(id, "Basement1");
        }
    }
    return s.original_unlocked(save, id);
}

void InstallHouseRoomHooks(const MewjectorApi& api, std::uintptr_t base) {
    auto& s = g_house_rooms;
    const bool add_ok = PrologueMatches(base, kRoomAddCatRva, kRoomAddCatBytes, sizeof(kRoomAddCatBytes)) ||
                        IsMewjectorHookEntry(base, kRoomAddCatRva);
    const bool unlock_ok = PrologueMatches(base, kRoomUnlockedRva, kRoomUnlockedBytes, sizeof(kRoomUnlockedBytes)) ||
                           IsMewjectorHookEntry(base, kRoomUnlockedRva);
    if (add_ok && unlock_ok) {
        void* orig_add = nullptr;
        void* unlock = nullptr;
        if (api.install_hook(kRoomAddCatRva, 0, reinterpret_cast<void*>(&Hook_RoomAddCat), &orig_add, 30, kOwner) &&
            orig_add &&
            api.install_hook(kRoomUnlockedRva, 0, reinterpret_cast<void*>(&Hook_HouseRoomUnlocked), &unlock, 30, kOwner) &&
            unlock) {
            s.add = reinterpret_cast<RoomAddCatFn>(orig_add);
            s.original_unlocked = reinterpret_cast<RoomUnlockedFn>(unlock);
            g_yard_outside_ready = true;
            Log(kOwner, "house_yard: Front/Back Yard unlocked and cats in yard resolve as Outside");
        }
    }
    if (!HouseRoomsWanted()) {
        return;
    }
    if (!g_original_house_update || !g_yard_outside_ready ||
        !PrologueMatches(base, kHouseNightRva, kRoomNightBytes, sizeof(kRoomNightBytes))) {
        Log(kOwner, "house_rooms: unsupported house routines; room management off");
        return;
    }
    void* night = nullptr;
    if (!api.install_hook(kHouseNightRva, 0, reinterpret_cast<void*>(&Hook_HouseRoomsNight), &night, 30, kOwner) || !night) {
        Log(kOwner, "house_rooms: could not install the night hook");
        return;
    }
    s.original_night = reinterpret_cast<RoomNightFn>(night);
    if (PrologueMatches(base, kRoomComfortRva, kExpectedCatTalkRoomRefreshPrologue,
                        sizeof(kExpectedCatTalkRoomRefreshPrologue)) || IsMewjectorHookEntry(base, kRoomComfortRva)) {
        s.refresh_comfort = reinterpret_cast<CatTalkRoomRefreshFn>(base + kRoomComfortRva);
    }
    s.ready = true;
    Log(kOwner, "house_rooms: installed annex, roaming, night assignments and the house menu");
}
