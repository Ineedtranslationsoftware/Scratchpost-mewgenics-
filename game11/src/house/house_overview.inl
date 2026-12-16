bool PlaytestCapturesTab();
bool MoundOrderReady();
void MoundOrderTick(void* house, bool visible);
void CardHouseTick(void* house, bool visible);
void MoundTicketHouseTick(void* house, bool visible);
void CarrierHouseTick(void* house, bool visible);
void CarrierToggle(void* house, long long cat);
bool CarrierCanHold(long long cat);
extern bool g_carrier_owned;
extern long long g_carrier_cat;
bool MoundOrderAvailable();
int MoundOrderPrice(const int* lines);
int MoundOrderSentToday();
void MoundOrderSend(const int* lines);
int* HouseCoins();
void OverviewOrderCommit();
void HouseYardNotice(const char* text, const char* sfx);
long long SoapCurrentDay();
void OverviewOrderEditStart(int line);
void OverviewOrderEditKey(UINT message, WPARAM w);

constexpr int kOverviewNameSize = 40;
constexpr int kOverviewRows = 4;
constexpr int kOverviewGroupRows = 8;
constexpr int kOverviewLogRows = 5;
constexpr int kOverviewTraits = 8;
constexpr int kOverviewMaxIconTips = 80;
constexpr int kOverviewMaxHits = 200;
constexpr int kOverviewStats = 7;
constexpr ULONGLONG kOverviewRefreshMs = 250;
constexpr float kOverviewTabScale = 0.36f;
constexpr float kOverviewTabW = 183.0f, kOverviewTabH = 223.0f;
constexpr float kOverviewPanelX = 862.0f, kOverviewPanelY = 104.0f;
constexpr float kOverviewPanelW = 410.0f, kOverviewPanelH = 600.0f;
constexpr float kOverviewHouseX0 = 16.0f, kOverviewHouseX1 = 816.0f;
constexpr float kOverviewHouseY0 = 100.0f, kOverviewHouseY1 = 712.0f;
constexpr int kCatDataInjuryPenaltyOffset = 0x728;

enum OverviewUiIcon {
    kUiIconStr = 0, kUiIconDex, kUiIconCon, kUiIconInt, kUiIconSpd, kUiIconCha, kUiIconLck,
    kUiIconComfort, kUiIconStimulation, kUiIconHealth, kUiIconEvolution, kUiIconAppeal,
    kUiIconHouseSearch, kUiIconTools, kUiIconKey, kUiIconCloseChev,
};
enum OverviewSocialIcon {
    kSocialLover = 0, kSocialHater, kSocialCatFace, kSocialPawTag,
};

enum OverviewHitKind {
    kHitNone = 0, kHitCat, kHitAssign, kHitClear, kHitAuto, kHitPrev, kHitNext, kHitTitle, kHitRename,
    kHitRooms, kHitGroups, kHitRoomClaims, kHitGroup, kHitGroupList, kHitGroupRoom,
    kHitConnections, kHitConnectionRoom,
    kHitBuildDoor, kHitLockDoor, kHitUnlockDoor, kHitRemoveDoor, kHitBuildStairs, kHitRemoveStairs,
    kHitOpenGroupIcons, kHitSetGroupIcon, kHitCloseDrawer,
    kHitNightLog, kHitLogCat, kHitRiskTab,
    kHitOrder, kHitOrderLine, kHitOrderSend, kHitCarrier,
};
constexpr int kOverviewRoomNameMax = 22;

enum HouseRoomRiskBits : unsigned {
    kRiskTurfWar    = 1u << 0,
    kRiskExile      = 1u << 1,
    kRiskMeltdown   = 1u << 2,
    kRiskCheating   = 1u << 3,
    kRiskRivalFight = 1u << 4,
    kRiskTurfClash  = 1u << 5,
    kRiskRumorMill  = 1u << 6,
    kRiskCatCult    = 1u << 7,
    kRiskCabinFever = 1u << 8,
};
enum HouseRoomBonusBits : unsigned {
    kBonusAcademy   = 1u << 0,
    kBonusPolycule  = 1u << 1,
    kBonusMakeUp    = 1u << 2,
    kBonusItemGifts = 1u << 3,
};

constexpr int kOverviewLawRoles = 8;

struct OverviewRoom {
    char key[kRoomKeySize];
    double x, y;
    int width, height;
    int cats, sleepers;
    int comfort, stimulation, health, evolution, appeal;
    int claims;
    bool automatic;
    unsigned risk_bits;
    unsigned bonus_bits;
    int risk_count;
    char risk_target[kOverviewNameSize];
    char risk_rival_a[kOverviewNameSize];
    char risk_rival_b[kOverviewNameSize];
};

struct OverviewGroup {
    int id, members;
    int room;
    int icon;
};

struct OverviewTrait {
    char label[kOverviewNameSize];
    char name[kOverviewNameSize];
    unsigned char kind;
};

struct OverviewCat {
    long long id;
    char name[kOverviewNameSize];
    int group;
    int room;
    int stats[kOverviewStats];
    OverviewTrait traits[kOverviewTraits];
    int trait_count;
    bool food_risk;
    bool law_adult;
    long long approved_mate;
    char law_note[24];
    bool law_note_bad;
};

struct OverviewIconTip {
    float x0, y0, x1, y1;
    const char* name;
};

struct OverviewRoomLabel {
    char key[kRoomKeySize];
    char name[kOverviewRoomNameMax + 1];
};

struct OverviewHit {
    float x0, y0, x1, y1;
    int kind, value;
    long long id;
    char target[kRoomKeySize];
};

struct HouseOverview {
    bool on;
    float tab_x, tab_y;
    SRWLOCK lock;
    int desert_law, food_need, food_available;
    int moon_law, core_law, core_night, bunker_law;
    long long match_pick;
    char law_rooms[kOverviewLawRoles][kRoomKeySize];
    bool law_room_on[kOverviewLawRoles];
    char law_pills[2][96];
    OverviewRoom rooms[kRoomLimit];
    int room_count;
    OverviewCat cats[kRoomResidentLimit];
    int cat_count;
    OverviewGroup groups[kRoomResidentLimit];
    int group_count;
    char loves[kOverviewNameSize], hates[kOverviewNameSize];
    char sleeps[kRoomKeySize];
    ULONGLONG fill_tick;
    long long seen_serial;
    bool open, preselect;
    long long cat;
    char room[kRoomKeySize];
    int page;
    bool show_groups, room_claims, picking_icon;
    bool show_connections;
    bool show_log;
    bool show_order, order_available, paper_down;
    float paper_x, paper_y, paper_w, paper_h;
    double crate_x, crate_y;
    int order_vals[32];
    int order_edit, order_len;
    char order_text[8];
    int order_price, order_status, order_coins;
    int group;
    int action;
    long long action_cat;
    char action_room[kRoomKeySize];
    char action_target[kRoomKeySize];
    char action_name[kOverviewRoomNameMax + 1];
    int action_group, action_icon;
    int action_value;
    OverviewRoomLabel labels[kRoomLimit];
    int label_count;
    char labels_path[MAX_PATH * 2];
    bool editing;
    char edit_key[kRoomKeySize];
    char edit_text[kOverviewRoomNameMax + 1];
    int edit_len;
    bool cam_started, cam_ok;
    HouseCameraView cam_now, cam_native;
    double cam_a, cam_e, cam_d, cam_f;
    float range_l, range_r, range_b, range_t;
    HouseRoom connection_rooms[kRoomLimit];
    int connection_room_count;
    RoomConnection connections[kRoomConnectionLimit];
    HouseDoorMotion doors[kRoomDoorMotionLimit];
    unsigned door_rev;
    ULONGLONG connection_tick;
    float vx, vy, vw, vh;
    float tx0, ty0, tx1, ty1;
    float px0, py0, px1, py1;
    float cx0, cy0, cx1, cy1;
    float rx0, ry0, rx1, ry1;
    float rp0, rp1, rp2, rp3;
    float lx0, ly0, lx1, ly1;
    bool risk_pinned;
    float risk_card_t;
    OverviewHit hits[kOverviewMaxHits];
    int hit_count;
    OverviewIconTip tips[kOverviewMaxIconTips];
    int tip_count;
    long long want[kLiveHeads];
    char* want_data[kLiveHeads];
    int want_count;
    float mouse_x, mouse_y;
    bool down_inside;
    bool mouse_down;
    ULONGLONG anim_tick;
    float slide_t;
    float tab_hover_t;
    float page_pop_t;
    unsigned hover_id;
    unsigned frame_hover_id;
    float hover_t;
    bool tab_was_hovered;
    ULONGLONG last_hover_sfx;
    char check_room[kRoomKeySize];
    bool check_target;
    float check_t;
    const char* tip_last;
    float tip_t;
    SRWLOCK sfx_lock;
    const char* sfx_queue[6];
    int sfx_count;
    HWND window;
    WNDPROC previous_proc;
    bool tab_was_down;
};
HouseOverview g_overview = {};
volatile LONG g_logged_overview = 0;
volatile LONG g_logged_overview_wrap = 0;
volatile LONG g_logged_overview_camera = 0;

void OverviewQueueSfx(const char* group) {
    if (!g_setting_sounds || !g_character_play_sound || !group || !group[0]) {
        return;
    }
    HouseOverview& o = g_overview;
    AcquireSRWLockExclusive(&o.sfx_lock);
    bool dup = false;
    for (int i = 0; i < o.sfx_count; ++i) {
        if (TextEquals(o.sfx_queue[i], group)) {
            dup = true;
            break;
        }
    }
    if (!dup && o.sfx_count < 6) {
        o.sfx_queue[o.sfx_count++] = group;
    }
    ReleaseSRWLockExclusive(&o.sfx_lock);
}

void OverviewFlushSfx() {
    HouseOverview& o = g_overview;
    if (!g_setting_sounds || !g_character_play_sound) {
        return;
    }
    const char* batch[6] = {};
    int count = 0;
    AcquireSRWLockExclusive(&o.sfx_lock);
    count = o.sfx_count;
    for (int i = 0; i < count; ++i) batch[i] = o.sfx_queue[i];
    o.sfx_count = 0;
    ReleaseSRWLockExclusive(&o.sfx_lock);
    if (count <= 0) {
        return;
    }
    void* component = SwfScreenRenderer(kSwfScreenHouse);
    if (!component || !IsReadableAddress(static_cast<char*>(component) + 0x18, sizeof(void*)) ||
        !*reinterpret_cast<void**>(static_cast<char*>(component) + 0x18)) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        GameString name = {};
        SIZE_T len = 0;
        for (const char* c = batch[i]; *c && len < 15; ++c) {
            name.inline_or_ptr[len++] = *c;
        }
        name.size = len;
        name.capacity = 15;
        if (len > 0) {
            g_character_play_sound(component, &name);
        }
    }
}

void BuildHouseOverviewRules() {
    HouseOverview& o = g_overview;
    o.on = false;
    o.tab_x = 612.0f;
    o.tab_y = -8.0f;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "house_rooms")) {
            o.on = TextEquals(rule.passive, "on");
            o.tab_x = static_cast<float>(RuleArgInt(rule.args, "tab_x", 612));
            o.tab_y = static_cast<float>(RuleArgInt(rule.args, "tab_y", -8));
            g_live.heads_on = RuleArgInt(rule.args, "heads", 1) != 0;
        }
    }
}

bool HouseOverviewTabVisible() {
    const auto& s = g_house_rooms;
    return g_overview.on && g_setting_enable_wip && g_setting_house_overhaul && s.ready && s.loaded && s.room_count > 0 &&
           GetTickCount64() - s.snapshot_tick < 1000 && HouseScreenUp() && !NpcMapOpen();
}

bool HouseConnectionsVisible() {
    const auto& s = g_house_rooms;
    return g_overview.on && g_setting_enable_wip && g_setting_house_overhaul && s.ready && s.loaded &&
           s.room_count > 0 &&
           (SwfScreenRenderer(kSwfScreenHouseFrame) != nullptr ||
            SwfUiReadyHost(kSwfGen, kSwfScreenHouseFrame) != nullptr);
}

const char* OverviewRoomName(const char* key) {
    for (int i = 0; i < g_overview.label_count; ++i) {
        if (TextEquals(key, g_overview.labels[i].key)) {
            return g_overview.labels[i].name;
        }
    }
    static const char* const names[][2] = {
        {"Floor1_Large", "1st Floor Left"}, {"Floor1_Small", "1st Floor Right"},
        {"Floor2_Small", "2nd Floor Left"}, {"Floor2_Large", "2nd Floor Right"},
        {"Attic", "Attic"}, {"SmallAttic", "Attic"}, {"LargeAttic", "Attic"},
        {kAnnexLeft, "Side Room 1"}, {kAnnexRight, "Side Room 2"},
        {kFrontYard, "Front Yard"}, {kBackYard, "Back Yard"},
        {"Basement0", "Basement"}, {"Basement1", "Lower Basement"}, {"Basement2", "Deep Basement"},
        {"Basement3", "Basement 4"}, {"Basement4", "Basement 5"},
    };
    for (const auto& n : names) {
        if (TextEquals(key, n[0])) {
            return n[1];
        }
    }
    return key;
}

double OverviewRoomFurnitureStat(void* room, const char* stat_name) {
    const void* vtable = nullptr;
    CatTalkFurnitureFn get_furniture = nullptr;
    if (!room || !stat_name || !g_bond_stat_by_name || !ReadAt(room, 0, &vtable) ||
        !ReadAt(vtable, 0x118, &get_furniture) ||
        !IsExecutableAddress(reinterpret_cast<const void*>(get_furniture), 1)) {
        return 0.0;
    }
    void* furniture = get_furniture(room);
    GameString key = {};
    if (!furniture || !InitGameString(&key, stat_name)) {
        return 0.0;
    }
    const double value = g_bond_stat_by_name(furniture, &key);
    return value > -1000.0 && value < 1000.0 ? value : 0.0;
}

const char* OverviewCatData(long long id) {
    const char* data = HouseClassData(id);
    return data ? data : BondCatData(id);
}

void OverviewCatName(long long id, char* out, int cap) {
    lstrcpynA(out, "?", cap);
    const char* data = OverviewCatData(id);
    SIZE_T size = 0, wide_cap = 0;
    if (!data || !ReadAt(data + kCatDataNameOffset, 0x10, &size) ||
        !ReadAt(data + kCatDataNameOffset, 0x18, &wide_cap) || size == 0 || size > 60) {
        return;
    }
    const wchar_t* text = wide_cap > 7 ? *reinterpret_cast<const wchar_t* const*>(data + kCatDataNameOffset)
                                       : reinterpret_cast<const wchar_t*>(data + kCatDataNameOffset);
    if (!text || !IsReadableAddress(text, size * sizeof(wchar_t))) {
        return;
    }
    int n = 0;
    for (SIZE_T i = 0; i < size && n < cap - 1; ++i) {
        const wchar_t c = text[i];
        out[n++] = c >= 32 && c < 127 ? static_cast<char>(c) : '?';
    }
    out[n] = 0;
}

void OverviewCatStats(long long id, int* out) {
    const char* data = OverviewCatData(id);
    struct Seven { int v[kOverviewStats]; } base = {}, hurt = {};
    if (!data || !ReadAt(data, kCatDataBaseStatsOffset, &base) || !ReadAt(data, kCatDataInjuryPenaltyOffset, &hurt)) {
        for (int i = 0; i < kOverviewStats; ++i) out[i] = 0;
        return;
    }
    for (int i = 0; i < kOverviewStats; ++i) {
        const int v = base.v[i] + (hurt.v[i] > -100 && hurt.v[i] < 100 ? hurt.v[i] : 0);
        out[i] = v > -100 && v < 1000 ? v : 0;
    }
}

void OverviewWideToFont(const wchar_t* text, char* out, int cap) {
    int n = 0;
    for (; text && *text && n < cap - 1; ++text) {
        out[n++] = *text >= 32 && *text < 127 ? static_cast<char>(*text) : '?';
    }
    out[n] = 0;
}

void OverviewCatTraits(long long id, OverviewCat& c) {
    c.trait_count = 0;
    const char* data = OverviewCatData(id);
    if (!data) {
        return;
    }
    char sid[kIdBufSize];
    for (int i = 0; i < 4 && c.trait_count < kOverviewTraits; ++i) {
        if (!StdStringReadValue(data + kAbilityArrayOffset + i * 0x20, sid, sizeof(sid)) || !sid[0] ||
            TextEquals(sid, "None")) {
            continue;
        }
        OverviewTrait& t = c.traits[c.trait_count++];
        t.kind = 0;
        const void* meta = GonFieldNode(AbilityDefinitionGon(sid), "meta");
        char label[kIdBufSize] = {};
        if (!ReadGonFieldString(meta, "ability_icon", label, sizeof(label)) || !label[0]) {
            const int base = SplitSpellLevel(sid, nullptr);
            lstrcpynA(label, sid, base + 1 < kIdBufSize ? base + 1 : kIdBufSize);
        }
        lstrcpynA(t.label, label, sizeof(t.label));
        char key[kIdBufSize] = {};
        wchar_t wide[64];
        if (ReadGonFieldString(meta, "name", key, sizeof(key)) && LookupWideText(key, wide, 64)) {
            OverviewWideToFont(wide, t.name, sizeof(t.name));
        } else {
            lstrcpynA(t.name, sid, sizeof(t.name));
        }
    }
    const char* const* table = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    const bool passives_ok = IsReadableAddress(table, sizeof(void*)) && *table;
    for (int i = 0; i < 4 && c.trait_count < kOverviewTraits; ++i) {
        if (!StdStringReadValue(data + 0x910 + i * 0x28, sid, sizeof(sid)) || !sid[0] || TextEquals(sid, "None")) {
            continue;
        }
        OverviewTrait& t = c.traits[c.trait_count++];
        t.kind = i < 2 ? 1 : 2;
        const void* def = passives_ok ? GonFieldNode(*table + kSpawnDatabasePassivesOffset, sid) : nullptr;
        if (!ReadGonFieldString(def, "icon", t.label, sizeof(t.label)) || !t.label[0]) {
            lstrcpynA(t.label, sid, sizeof(t.label));
        }
        char key[kIdBufSize] = {};
        wchar_t wide[64];
        if (ReadGonFieldString(def, "name", key, sizeof(key)) && LookupWideText(key, wide, 64)) {
            OverviewWideToFont(wide, t.name, sizeof(t.name));
        } else {
            lstrcpynA(t.name, sid, sizeof(t.name));
        }
    }
}

int OverviewCatGroup(long long id) {
    if (!BondsReady()) {
        return 0;
    }
    const int i = BondIndex(id);
    return i >= 0 ? g_bonds.cats[i].group : 0;
}

int OverviewRoomIndex(const char* key) {
    for (int i = 0; i < g_overview.room_count; ++i) {
        if (TextEquals(key, g_overview.rooms[i].key)) {
            return i;
        }
    }
    return -1;
}

int OverviewCatIndex(long long id) {
    for (int i = 0; id && i < g_overview.cat_count; ++i) {
        if (g_overview.cats[i].id == id) {
            return i;
        }
    }
    return -1;
}

int OverviewGroupIndex(int id) {
    for (int i = 0; id > 0 && i < g_overview.group_count; ++i) {
        if (g_overview.groups[i].id == id) {
            return i;
        }
    }
    return -1;
}

bool OverviewShowsCat(const OverviewCat& cat, int room) {
    return g_overview.show_groups ? g_overview.group > 0 && cat.group == g_overview.group
                                  : room >= 0 && cat.room == room;
}

bool OverviewShowsGroup(const OverviewGroup& group, int room) {
    return !g_overview.room_claims || (room >= 0 && group.room == room);
}

int OverviewPageOf(int c, int r) {
    int n = 0;
    for (int i = 0; i < g_overview.cat_count && i < c; ++i) {
        n += g_overview.cats[i].room == r ? 1 : 0;
    }
    return n / kOverviewRows;
}

bool OverviewLabelsPath(char (&out)[MAX_PATH * 2]) {
    const char* rooms = g_house_rooms.save_path;
    const int n = lstrlenA(rooms);
    const int suffix = lstrlenA(".reat_rooms");
    if (n <= suffix || !TextEquals(rooms + n - suffix, ".reat_rooms") || n - suffix + 20 >= MAX_PATH * 2) {
        return false;
    }
    lstrcpynA(out, rooms, n - suffix + 1);
    lstrcatA(out, ".reat_room_names");
    return true;
}

void OverviewLoadLabels() {
    HouseOverview& o = g_overview;
    char path[MAX_PATH * 2];
    if (!OverviewLabelsPath(path) || TextEquals(path, o.labels_path)) {
        return;
    }
    lstrcpyA(o.labels_path, path);
    o.label_count = 0;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    static char text[8192];
    DWORD read = 0;
    ReadFile(file, text, sizeof(text) - 1, &read, nullptr);
    CloseHandle(file);
    text[read] = 0;
    for (char* line = text; *line && o.label_count < kRoomLimit;) {
        char* end = line;
        while (*end && *end != '\n' && *end != '\r') ++end;
        const char next = *end;
        *end = 0;
        char* tab = line;
        while (*tab && *tab != '\t') ++tab;
        if (*tab) {
            *tab = 0;
            OverviewRoomLabel& label = o.labels[o.label_count];
            int n = 0;
            for (const char* c = tab + 1; *c && n < kOverviewRoomNameMax; ++c) {
                if (*c >= 32 && *c < 127) label.name[n++] = *c;
            }
            label.name[n] = 0;
            if (RoomKeyValid(line) && n > 0) {
                lstrcpynA(label.key, line, sizeof(label.key));
                ++o.label_count;
            }
        }
        line = next ? end + 1 : end;
    }
}

bool OverviewSaveLabels() {
    const HouseOverview& o = g_overview;
    if (!o.labels_path[0]) {
        return false;
    }
    static char text[8192];
    int n = 0;
    for (int i = 0; i < o.label_count; ++i) {
        n += wsprintfA(text + n, "%s\t%s\r\n", o.labels[i].key, o.labels[i].name);
    }
    HANDLE file = CreateFileA(o.labels_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    const bool ok = WriteFile(file, text, n, &written, nullptr) && written == static_cast<DWORD>(n);
    CloseHandle(file);
    return ok;
}

void OverviewSetLabel(const char* key, const char* name) {
    HouseOverview& o = g_overview;
    int at = -1;
    for (int i = 0; i < o.label_count; ++i) {
        if (TextEquals(key, o.labels[i].key)) at = i;
    }
    if (!name[0]) {
        if (at >= 0) {
            o.labels[at] = o.labels[--o.label_count];
        }
    } else {
        if (at < 0 && o.label_count < kRoomLimit) {
            at = o.label_count++;
            lstrcpynA(o.labels[at].key, key, sizeof(o.labels[at].key));
        }
        if (at >= 0) {
            lstrcpynA(o.labels[at].name, name, sizeof(o.labels[at].name));
        }
    }
    if (!OverviewSaveLabels()) {
        Log(kOwner, "house_rooms: the room names could not be saved");
    }
}

bool OverviewIsConnectionAction(int action) {
    return action >= kHitBuildDoor && action <= kHitRemoveStairs;
}

void OverviewChangeConnection(int action, const char* room, const char* target) {
    const auto* from = FindHouseRoom(room);
    const auto* to = FindHouseRoom(target);
    if (!from || (!to && action != kHitRemoveStairs)) {
        return;
    }
    const int kind = action == kHitBuildStairs || action == kHitRemoveStairs ? kRoomStairs : kRoomDoor;
    if (kind == kRoomDoor && RoomConnectionFits(*to, *from, kind)) {
        const auto* right = from;
        from = to;
        to = right;
    }
    if (action == kHitBuildDoor || action == kHitBuildStairs) {
        RoomBuildConnection(*from, *to, kind);
    } else if (auto* link = RoomFindConnection(from->key, to ? to->key : target, kind)) {
        if (action == kHitRemoveDoor || action == kHitRemoveStairs) {
            *link = {};
        } else {
            link->locked = action == kHitLockDoor;
        }
        g_house_rooms.dirty = true;
    }
    if (!RoomSaveSettings()) {
        Log(kOwner, "house_rooms: the door or stair change could not be saved yet");
    }
}

void OverviewDoAction() {
    HouseOverview& o = g_overview;
    auto& s = g_house_rooms;
    const int action = o.action;
    o.action = 0;
    if (action == kHitOrderSend) {
        int lines[32];
        for (int i = 0; i < 32; ++i) lines[i] = o.order_vals[i] - 1;
        MoundOrderSend(lines);
        return;
    }
    if (action == kHitSetGroupIcon) {
        RoomSetGroupIcon(o.action_group, o.action_icon);
        if (!RoomSaveSettings()) Log(kOwner, "house_rooms: the group icon could not be saved yet");
        return;
    }
    if (OverviewIsConnectionAction(action)) {
        OverviewChangeConnection(action, o.action_room, o.action_target);
        return;
    }
    if (action == kHitRename) {
        if (FindHouseRoom(o.action_room)) {
            OverviewSetLabel(o.action_room, o.action_name);
        }
        return;
    }
    if (action == kHitCarrier) {
        CarrierToggle(g_radio.house, o.action_cat);
        return;
    }
    if (action == kHitAssign && FindRoomResident(o.action_cat) && FindHouseRoom(o.action_room)) {
        RoomAssign(o.action_cat, o.action_room);
    } else if (action == kHitClear && o.action_cat) {
        RoomAssign(o.action_cat, nullptr);
    } else if (action == kHitAuto && FindHouseRoom(o.action_room)) {
        const bool turn_on = RoomAutoEntry(o.action_room) == nullptr;
        char* entry = RoomAutoEntry(o.action_room, turn_on);
        if (!entry) {
            return;
        }
        if (turn_on) {
            lstrcpyA(entry, o.action_room);
            for (int i = 0; i < s.cat_count; ++i) {
                const auto& cat = s.cats[i];
                if (!cat.held && TextEquals(cat.room, o.action_room) && !RoomAssignment(cat.id)) {
                    RoomAssign(cat.id, o.action_room);
                }
            }
        } else {
            entry[0] = 0;
        }
        s.dirty = true;
    } else {
        return;
    }
    if (!RoomSaveSettings()) {
        Log(kOwner, "house_rooms: the menu's change could not be saved yet");
    }
}

int OverviewRoundStat(double v) {
    return static_cast<int>(v < 0.0 ? v - 0.5 : v + 0.5);
}

struct HouseRoomRiskSnap {
    char key[kRoomKeySize];
    int appeal;
    unsigned risk_bits;
    unsigned bonus_bits;
    int risk_count;
    char risk_target[kOverviewNameSize];
    char risk_rival_a[kOverviewNameSize];
    char risk_rival_b[kOverviewNameSize];
};
struct HouseCatUrgentSnap {
    long long id;
    unsigned char event;
};
struct HouseRiskCache {
    SRWLOCK lock;
    ULONGLONG tick;
    HouseRoomRiskSnap rooms[kRoomLimit];
    int room_count;
    HouseCatUrgentSnap cats[kRoomResidentLimit];
    int cat_count;
};
HouseRiskCache g_house_risks = {};

int HouseRiskBitCount(unsigned bits) {
    int n = 0;
    while (bits) {
        n += (bits & 1u) ? 1 : 0;
        bits >>= 1;
    }
    return n;
}

float HouseRiskPairBond(long long id_a, const char* da, int ba, long long id_b, const char* db, int bb) {
    if (BondsReady() && ba >= 0 && bb >= 0 && g_bonds.bond[ba][bb] != kNoBond) {
        return g_bonds.bond[ba][bb];
    }
    long long lv = -1, ht = -1;
    if (da) {
        if (ReadAt(da, kBondLovesOffset, &lv) && lv == id_b) return 60.0f;
        if (ReadAt(da, kBondHatesOffset, &ht) && ht == id_b) return -60.0f;
    }
    if (db) {
        if (ReadAt(db, kBondLovesOffset, &lv) && lv == id_a) return 60.0f;
        if (ReadAt(db, kBondHatesOffset, &ht) && ht == id_a) return -60.0f;
    }
    return 0.0f;
}

void HouseRiskRefresh(bool force) {
    const auto& s = g_house_rooms;
    if (!s.ready || s.room_count <= 0) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (!force && now - g_house_risks.tick < 500) {
        return;
    }
    g_house_risks.tick = now;

    static HouseRoomRiskSnap rsnaps[kRoomLimit];
    static HouseCatUrgentSnap csnaps[kRoomResidentLimit];
    int rcount = 0, ccount = 0;

    int room_claims[kRoomLimit] = {};
    if (BondsReady()) {
        int seen_groups[kRoomResidentLimit];
        int seen_n = 0;
        for (int i = 0; i < s.cat_count; ++i) {
            if (SoapIsCatEscaped(s.cats[i].id)) continue;
            const int grp = OverviewCatGroup(s.cats[i].id);
            if (grp <= 0) continue;
            bool dup = false;
            for (int k = 0; k < seen_n; ++k) {
                if (seen_groups[k] == grp) { dup = true; break; }
            }
            if (dup || seen_n >= kRoomResidentLimit) continue;
            seen_groups[seen_n++] = grp;
            void* terr = BondTerritoryOf(grp);
            for (int r = 0; terr && r < s.room_count && r < kRoomLimit; ++r) {
                if (s.rooms[r].grid == terr) {
                    ++room_claims[r];
                    break;
                }
            }
        }
    }

    const bool social_risks = !BondGracePeriod();
    const bool soap_on = g_house_soap.on && g_setting_house_soap_opera && g_house_soap.chance > 0;
    for (int r = 0; r < s.room_count && r < kRoomLimit; ++r) {
        const HouseRoom& h = s.rooms[r];
        HouseRoomRiskSnap snap = {};
        lstrcpynA(snap.key, h.key, sizeof(snap.key));

        double comfort = 0.0;
        if (ReadAt(h.grid, kBondRoomComfortOffset, &comfort) && comfort > -100.0 && comfort < 100.0) {
            comfort = comfort * 10.0 - 10.0;
        }
        const double stim = BondRoomStimulation(h.grid);
        const double evo = OverviewRoomFurnitureStat(h.grid, "Evolution");
        const double appeal = OverviewRoomFurnitureStat(h.grid, "Appeal");
        snap.appeal = OverviewRoundStat(appeal);

        long long r_ids[64];
        const char* r_data[64];
        int r_bidx[64];
        long long r_loves[64];
        int rn = 0;
        for (int i = 0; i < s.cat_count && rn < 64; ++i) {
            const HouseRoomResident& res = s.cats[i];
            if (res.held || SoapIsCatEscaped(res.id) || !TextEquals(res.room, h.key)) {
                continue;
            }
            r_ids[rn] = res.id;
            r_data[rn] = OverviewCatData(res.id);
            r_bidx[rn] = BondsReady() ? BondIndex(res.id) : -1;
            long long lv = -1;
            if (r_data[rn]) ReadAt(r_data[rn], kBondLovesOffset, &lv);
            r_loves[rn] = lv;
            ++rn;
        }

        unsigned risks = 0;
        unsigned bonuses = 0;
        int exile_idx = -1;
        bool has_rival[64] = {};
        bool in_cheat[64] = {};
        bool any_rival = false;
        bool has_lover_triangle = false;

        if (rn >= 2) {
            for (int a = 0; a < rn; ++a) {
                for (int b = a + 1; b < rn; ++b) {
                    const float pb = HouseRiskPairBond(r_ids[a], r_data[a], r_bidx[a], r_ids[b], r_data[b], r_bidx[b]);
                    if (pb <= -20.0f) {
                        has_rival[a] = has_rival[b] = true;
                        if (!any_rival) {
                            any_rival = true;
                            OverviewCatName(r_ids[a], snap.risk_rival_a, sizeof(snap.risk_rival_a));
                            OverviewCatName(r_ids[b], snap.risk_rival_b, sizeof(snap.risk_rival_b));
                        }
                    }
                }
            }
        }

        if (rn >= 3) {
            for (int a = 0; a < rn; ++a) {
                if (r_loves[a] <= 0) continue;
                for (int b = 0; b < rn; ++b) {
                    if (b != a && r_ids[b] == r_loves[a]) {
                        has_lover_triangle = true;
                        in_cheat[a] = in_cheat[b] = true;
                    }
                }
            }
        }

        if (social_risks && room_claims[r] >= 2) {
            risks |= kRiskTurfClash;
        }
        if (social_risks && any_rival && comfort < 3.0) {
            risks |= kRiskRivalFight;
        }

        if (soap_on && social_risks && rn > 0) {
            if (rn >= 6 && comfort <= 4.0) {
                risks |= kRiskTurfWar;
            }
            if (comfort <= -2.0 && rn >= 3) {
                risks |= kRiskMeltdown;
            }
            if (has_lover_triangle && comfort < 5.0) {
                risks |= kRiskCheating;
            }
            if (rn >= 4) {
                int worst_k = -1;
                float worst_avg = 999.0f;
                for (int k = 0; k < rn; ++k) {
                    float sum = 0.0f;
                    for (int j = 0; j < rn; ++j) {
                        if (j != k) sum += HouseRiskPairBond(r_ids[k], r_data[k], r_bidx[k], r_ids[j], r_data[j], r_bidx[j]);
                    }
                    const float avg = sum / static_cast<float>(rn - 1);
                    if (avg < worst_avg) {
                        worst_avg = avg;
                        worst_k = k;
                    }
                }
                if (worst_k >= 0 && worst_avg <= -12.0f && s.room_count >= 2) {
                    risks |= kRiskExile;
                    exile_idx = worst_k;
                    OverviewCatName(r_ids[worst_k], snap.risk_target, sizeof(snap.risk_target));
                } else if (stim >= 4.0 || rn >= 5) {
                    risks |= kRiskRumorMill;
                }
            }
            const bool spooky = evo >= 3.0 || std::strstr(h.key, "Attic") != nullptr || std::strstr(h.key, "Basement") != nullptr;
            if (spooky && rn >= 3) {
                risks |= kRiskCatCult;
            }
            if (rn <= 2 && comfort < 4.0 && appeal < 5.0) {
                risks |= kRiskCabinFever;
            }

        }
        if (soap_on && rn > 0) {
            if (stim >= 10.0) bonuses |= kBonusAcademy;
            if (social_risks && rn >= 3 && (appeal >= 8.0 || comfort >= 6.0 || (has_lover_triangle && comfort >= 5.0))) bonuses |= kBonusPolycule;
            if (social_risks && any_rival && comfort >= 3.0) bonuses |= kBonusMakeUp;
            if (rn >= 2 && appeal >= 10.0) bonuses |= kBonusItemGifts;
        }

        snap.risk_bits = risks;
        snap.bonus_bits = bonuses;
        snap.risk_count = HouseRiskBitCount(risks);
        rsnaps[rcount++] = snap;

        for (int k = 0; k < rn && ccount < kRoomResidentLimit; ++k) {
            CatTalkEvent ev = CatTalkEvent::None;
            if (k == exile_idx && (risks & kRiskExile)) {
                ev = CatTalkEvent::ExileRisk;
            } else if (risks & kRiskTurfWar) {
                ev = CatTalkEvent::TurfWar;
            } else if (risks & kRiskMeltdown) {
                ev = CatTalkEvent::CrampedRage;
            } else if ((risks & kRiskCheating) && in_cheat[k]) {
                ev = CatTalkEvent::CheatRisk;
            } else if ((risks & kRiskRivalFight) && has_rival[k]) {
                ev = CatTalkEvent::RivalRoom;
            } else if (risks & kRiskRumorMill) {
                ev = CatTalkEvent::RumorRisk;
            } else if (risks & kRiskCatCult) {
                ev = CatTalkEvent::CultRisk;
            } else if (risks & kRiskCabinFever) {
                ev = CatTalkEvent::CabinFever;
            }
            if (ev != CatTalkEvent::None) {
                csnaps[ccount++] = {r_ids[k], static_cast<unsigned char>(ev)};
            }
        }
    }

    AcquireSRWLockExclusive(&g_house_risks.lock);
    MemoryCopyBytes(g_house_risks.rooms, rsnaps, sizeof(rsnaps[0]) * rcount);
    g_house_risks.room_count = rcount;
    MemoryCopyBytes(g_house_risks.cats, csnaps, sizeof(csnaps[0]) * ccount);
    g_house_risks.cat_count = ccount;
    ReleaseSRWLockExclusive(&g_house_risks.lock);
}

CatTalkEvent HouseUrgentTalkEvent(std::uint64_t id, std::uint64_t roll) {
    if (!id) {
        return CatTalkEvent::None;
    }
    CatTalkEvent found = CatTalkEvent::None;
    AcquireSRWLockShared(&g_house_risks.lock);
    for (int i = 0; i < g_house_risks.cat_count; ++i) {
        if (static_cast<std::uint64_t>(g_house_risks.cats[i].id) == id) {
            found = static_cast<CatTalkEvent>(g_house_risks.cats[i].event);
            break;
        }
    }
    ReleaseSRWLockShared(&g_house_risks.lock);
    if (found == CatTalkEvent::None) {
        return CatTalkEvent::None;
    }
    int chance = 80;
    if (found == CatTalkEvent::ExileRisk) chance = 100;
    else if (found == CatTalkEvent::TurfWar || found == CatTalkEvent::CrampedRage || found == CatTalkEvent::CheatRisk) chance = 85;
    else if (found == CatTalkEvent::RivalRoom) chance = 80;
    else if (found == CatTalkEvent::RumorRisk) chance = 65;
    else if (found == CatTalkEvent::CultRisk || found == CatTalkEvent::CabinFever) chance = 60;
    const unsigned int pct = static_cast<unsigned int>(((roll * 2654435761ull) >> 16) % 100ull);
    return static_cast<int>(pct) < chance ? found : CatTalkEvent::None;
}

void HouseOverviewFill() {
    HouseOverview& o = g_overview;
    const auto& s = g_house_rooms;
    HouseRiskRefresh(true);
    static OverviewRoom rooms[kRoomLimit];
    static OverviewCat cats[kRoomResidentLimit];
    OverviewGroup groups[kRoomResidentLimit];
    int room_count = 0, cat_count = 0, group_count = 0;
    for (int i = 0; i < s.room_count && room_count < kRoomLimit; ++i) {
        const HouseRoom& h = s.rooms[i];
        OverviewRoom r = {};
        lstrcpynA(r.key, h.key, sizeof(r.key));
        r.x = h.x;
        r.y = h.y;
        r.width = h.width;
        r.height = h.height;
        double comfort = 0.0;
        if (ReadAt(h.grid, kBondRoomComfortOffset, &comfort) && comfort > -100.0 && comfort < 100.0) {
            r.comfort = OverviewRoundStat(comfort * 10.0 - 10.0);
        }
        r.stimulation = OverviewRoundStat(BondRoomStimulation(h.grid));
        r.health = OverviewRoundStat(OverviewRoomFurnitureStat(h.grid, "Health"));
        r.evolution = OverviewRoundStat(OverviewRoomFurnitureStat(h.grid, "Evolution"));
        r.automatic = RoomAutoEntry(h.key) != nullptr;
        AcquireSRWLockShared(&g_house_risks.lock);
        for (int k = 0; k < g_house_risks.room_count; ++k) {
            if (TextEquals(g_house_risks.rooms[k].key, r.key)) {
                const auto& rs = g_house_risks.rooms[k];
                r.appeal = rs.appeal;
                r.risk_bits = rs.risk_bits;
                r.bonus_bits = rs.bonus_bits;
                r.risk_count = rs.risk_count;
                lstrcpynA(r.risk_target, rs.risk_target, sizeof(r.risk_target));
                lstrcpynA(r.risk_rival_a, rs.risk_rival_a, sizeof(r.risk_rival_a));
                lstrcpynA(r.risk_rival_b, rs.risk_rival_b, sizeof(r.risk_rival_b));
                break;
            }
        }
        ReleaseSRWLockShared(&g_house_risks.lock);
        rooms[room_count++] = r;
    }
    for (int i = 0; i < s.cat_count && cat_count < kRoomResidentLimit; ++i) {
        const HouseRoomResident& resident = s.cats[i];
        if (SoapIsCatEscaped(resident.id)) continue;
        OverviewCat c = {};
        c.id = resident.id;
        OverviewCatName(resident.id, c.name, sizeof(c.name));
        OverviewCatStats(resident.id, c.stats);
        OverviewCatTraits(resident.id, c);
        c.group = OverviewCatGroup(resident.id);
        if (c.group > 0) {
            int g = 0;
            while (g < group_count && groups[g].id < c.group) {
                ++g;
            }
            if (g == group_count || groups[g].id != c.group) {
                for (int j = group_count++; j > g; --j) {
                    groups[j] = groups[j - 1];
                }
                groups[g] = {c.group, 0, -1, RoomGroupIcon(c.group)};
            }
            ++groups[g].members;
        }
        c.room = -1;
        for (int r = 0; !resident.held && r < room_count; ++r) {
            if (TextEquals(resident.room, rooms[r].key)) {
                c.room = r;
                ++rooms[r].cats;
            }
        }
        int at = cat_count++;
        for (; at > 0 && lstrcmpiA(cats[at - 1].name, c.name) > 0; --at) {
            cats[at] = cats[at - 1];
        }
        cats[at] = c;
    }
    for (int g = 0; g < group_count; ++g) {
        void* territory = BondTerritoryOf(groups[g].id);
        for (int r = 0; territory && r < room_count; ++r) {
            if (s.rooms[r].grid == territory) {
                groups[g].room = r;
                ++rooms[r].claims;
                break;
            }
        }
    }
    for (const auto& a : s.settings.assignments) {
        if (!a.id || !FindRoomResident(a.id)) {
            continue;
        }
        for (int r = 0; r < room_count; ++r) {
            if (TextEquals(a.room, rooms[r].key)) {
                ++rooms[r].sleepers;
            }
        }
    }

    AcquireSRWLockExclusive(&o.lock);
    OverviewLoadLabels();
    o.core_law = 0;
    o.bunker_law = 0;
    o.match_pick = 0;
    o.core_night = 0;
    o.moon_law = 0;
    o.desert_law = 0;
    o.food_need = 0;
    o.food_available = 0;
    for (int i = 0; i < kOverviewLawRoles; ++i) {
        o.law_room_on[i] = false;
        o.law_rooms[i][0] = 0;
    }
    o.law_pills[0][0] = o.law_pills[1][0] = 0;
    MemoryCopyBytes(o.rooms, rooms, sizeof(rooms[0]) * room_count);
    MemoryCopyBytes(o.cats, cats, sizeof(cats[0]) * cat_count);
    MemoryCopyBytes(o.groups, groups, sizeof(groups[0]) * group_count);
    o.room_count = room_count;
    o.cat_count = cat_count;
    o.group_count = group_count;
    const long long inspected = static_cast<long long>(g_cat_talk.cat_serial);
    if (o.preselect || inspected != o.seen_serial) {
        o.preselect = false;
        o.seen_serial = inspected;
        const int c = OverviewCatIndex(inspected);
        if (c >= 0 && !o.show_connections && !o.show_log) {
            o.cat = inspected;
            o.show_groups = false;
            o.picking_icon = false;
            o.page = 0;
            if (o.cats[c].room >= 0) {
                lstrcpynA(o.room, o.rooms[o.cats[c].room].key, sizeof(o.room));
                o.page = OverviewPageOf(c, o.cats[c].room);
            }
        }
    }
    if (OverviewRoomIndex(o.room) < 0 && room_count > 0) {
        lstrcpynA(o.room, o.rooms[0].key, sizeof(o.room));
        o.page = 0;
    }
    o.loves[0] = o.hates[0] = o.sleeps[0] = 0;
    if (OverviewCatIndex(o.cat) >= 0) {
        const char* data = OverviewCatData(o.cat);
        long long loves = -1, hates = -1;
        if (data && ReadAt(data, kBondLovesOffset, &loves) && loves > 0) {
            OverviewCatName(loves, o.loves, sizeof(o.loves));
        }
        if (data && ReadAt(data, kBondHatesOffset, &hates) && hates > 0) {
            OverviewCatName(hates, o.hates, sizeof(o.hates));
        }
        if (const auto* a = RoomAssignment(o.cat)) {
            lstrcpynA(o.sleeps, a->room, sizeof(o.sleeps));
        }
    }
    o.want_count = 0;
    if (o.show_connections) {
        ReleaseSRWLockExclusive(&o.lock);
        return;
    }
    auto want = [&](long long id) {
        if (o.want_count < kLiveHeads) {
            o.want_data[o.want_count] = const_cast<char*>(OverviewCatData(id));
            o.want[o.want_count++] = id;
        }
    };
    if (o.show_log) {
        AcquireSRWLockShared(&g_night_log.lock);
        const int total = g_night_log.count;
        const int pages = total > 0 ? (total + kOverviewLogRows - 1) / kOverviewLogRows : 1;
        if (o.page >= pages) o.page = pages - 1;
        if (o.page < 0) o.page = 0;
        for (int slot = 0; slot < kOverviewLogRows; ++slot) {
            const int idx = o.page * kOverviewLogRows + slot;
            if (idx >= total) break;
            const long long cid = g_night_log.entries[idx].cat_count > 0 ? g_night_log.entries[idx].cat_ids[0] : 0;
            if (cid > 0 && OverviewCatIndex(cid) >= 0) {
                want(cid);
            }
        }
        ReleaseSRWLockShared(&g_night_log.lock);
        ReleaseSRWLockExclusive(&o.lock);
        return;
    }
    if (!o.show_groups && OverviewCatIndex(o.cat) >= 0) {
        want(o.cat);
    }
    const int room = OverviewRoomIndex(o.room);
    if (o.show_groups && o.group > 0 && OverviewGroupIndex(o.group) < 0) {
        o.group = 0;
        o.picking_icon = false;
        o.page = 0;
    }
    const bool group_list = o.show_groups && o.group == 0;
    int count = 0;
    if (group_list) {
        for (int g = 0; g < group_count; ++g) {
            count += OverviewShowsGroup(o.groups[g], room) ? 1 : 0;
        }
    }
    for (int c = 0; c < o.cat_count; ++c) {
        count += OverviewShowsCat(o.cats[c], room) ? 1 : 0;
    }
    const int rows = group_list ? kOverviewGroupRows : kOverviewRows;
    const int pages = count > 0 ? (count + rows - 1) / rows : 1;
    if (o.page >= pages) {
        o.page = pages - 1;
    }
    for (int c = 0, n = 0; c < o.cat_count; ++c) {
        if (!OverviewShowsCat(o.cats[c], room)) {
            continue;
        }
        const int slot = n++ - o.page * kOverviewRows;
        if (slot >= 0 && slot < kOverviewRows) {
            want(o.cats[c].id);
        }
    }
    ReleaseSRWLockExclusive(&o.lock);
}

struct OverviewRange { float left, right, bottom, top; };

bool OverviewReadMatrix(void* camera, double* a, double* e, double* d, double* f) {
    alignas(16) float m[16] = {};
    g_camera_matrix(camera, m);
    const double w = m[15];
    if (!std::isfinite(w) || std::abs(w) < 1e-6 || std::abs(m[4]) > 1e-4 * std::abs(m[0]) ||
        std::abs(m[1]) > 1e-4 * std::abs(m[5])) {
        return false;
    }
    *a = m[0] / w;
    *d = m[5] / w;
    *e = m[12] / w;
    *f = m[13] / w;
    return std::isfinite(*a) && std::isfinite(*d) && std::abs(*a) > 1e-9 && std::abs(*d) > 1e-9;
}

bool OverviewReadRange(OverviewRange* range) {
    return ReadAt(reinterpret_cast<const void*>(g_game_base), kVirtualScreenRangeRva, range) &&
           range->right != range->left && range->bottom != range->top;
}

void OverviewStoreProjection(const OverviewRange& range, double a, double e, double d, double f) {
    auto& o = g_overview;
    AcquireSRWLockExclusive(&o.lock);
    o.cam_a = a;
    o.cam_e = e;
    o.cam_d = d;
    o.cam_f = f;
    o.range_l = range.left;
    o.range_r = range.right;
    o.range_b = range.bottom;
    o.range_t = range.top;
    o.cam_ok = true;
    ReleaseSRWLockExclusive(&o.lock);
}

void OverviewSyncConnections(bool force) {
    auto& o = g_overview;
    const auto& s = g_house_rooms;
    if (!force && o.connection_tick == s.snapshot_tick && o.door_rev == s.door_rev) {
        return;
    }
    AcquireSRWLockExclusive(&o.lock);
    o.connection_tick = s.snapshot_tick;
    o.door_rev = s.door_rev;
    o.connection_room_count = s.room_count;
    MemoryCopyBytes(o.connection_rooms, s.rooms, sizeof(s.rooms[0]) * s.room_count);
    MemoryCopyBytes(o.connections, s.settings.connections, sizeof(o.connections));
    MemoryCopyBytes(o.doors, s.doors, sizeof(o.doors));
    ReleaseSRWLockExclusive(&o.lock);
}

void OverviewCameraRelease() {
    HouseOverview& o = g_overview;
    auto& c = g_house_camera;
    if (!o.cam_started) {
        return;
    }
    o.cam_started = false;
    char* node = nullptr;
    if (c.camera && ReadAt(c.camera, 0x38, &node) && IsWritableAddress(node, 0xA8)) {
        WriteHouseCameraView(node, o.cam_native);
        c.overview = o.cam_native;
        c.x = o.cam_native.x;
        c.y = o.cam_native.y;
    }
}

void OverviewCameraFit() {
    HouseOverview& o = g_overview;
    auto& c = g_house_camera;
    char* node = nullptr;
    HouseCameraView now = {};
    OverviewRange range = {};
    double a = 0.0, e = 0.0, d = 0.0, f = 0.0;
    if (!c.ready || !c.camera || !g_camera_matrix || !ReadAt(c.camera, 0x38, &node) ||
        !IsWritableAddress(node, 0xA8) || !ReadHouseCameraView(node, &now) ||
        !OverviewReadRange(&range) || !OverviewReadMatrix(c.camera, &a, &e, &d, &f)) {
        o.cam_ok = false;
        LogOnce(&g_logged_overview_camera, kOwner, "house_rooms: the house menu can't move this camera");
        return;
    }
    if (!o.cam_started) {
        o.cam_started = true;
        o.cam_native = HouseCameraCustom() ? c.overview : now;
        o.cam_now = now;
    }
    const double px = a * now.sx, cx = e + a * now.x;
    const double py = d * now.sy, cy = f + d * now.y;
    double bx0 = 1e30, bx1 = -1e30, by0 = 1e30, by1 = -1e30;
    for (int i = 0; i < g_house_rooms.room_count; ++i) {
        const auto& r = g_house_rooms.rooms[i];
        if (r.x < bx0) bx0 = r.x;
        if (r.x + r.width > bx1) bx1 = r.x + r.width;
        if (r.y < by0) by0 = r.y;
        if (r.y + r.height > by1) by1 = r.y + r.height;
    }
    if (bx1 <= bx0 || by1 <= by0) {
        return;
    }
    auto vxs = [&](float stage) { return range.left + (range.right - range.left) * stage / 1280.0; };
    auto vys = [&](float stage) { return range.top + (range.bottom - range.top) * stage / 720.0; };
    const double tx0 = vxs(kOverviewHouseX0), tx1 = vxs(kOverviewHouseX1);
    const double ty0 = vys(kOverviewHouseY0), ty1 = vys(kOverviewHouseY1);
    const double ratio = now.sy / now.sx;
    double sx = std::abs(px) * (bx1 - bx0) / std::abs(tx1 - tx0);
    const double sx_for_y = std::abs(py) * (by1 - by0) / std::abs(ty1 - ty0) / ratio;
    if (sx_for_y > sx) sx = sx_for_y;
    const double sy = sx * ratio;
    const double a2 = px / sx, d2 = py / sy;
    HouseCameraView target = {(bx0 + bx1) * 0.5 - ((tx0 + tx1) * 0.5 - cx) / a2,
                              (by0 + by1) * 0.5 - ((ty0 + ty1) * 0.5 - cy) / d2, sx, sy};
    const double k = 0.28;
    o.cam_now.x += (target.x - o.cam_now.x) * k;
    o.cam_now.y += (target.y - o.cam_now.y) * k;
    o.cam_now.sx += (target.sx - o.cam_now.sx) * k;
    o.cam_now.sy += (target.sy - o.cam_now.sy) * k;
    WriteHouseCameraView(node, o.cam_now);
    if (!OverviewReadMatrix(c.camera, &a, &e, &d, &f)) {
        o.cam_ok = false;
        return;
    }
    OverviewStoreProjection(range, a, e, d, f);
}

bool KitVisible();
void KitTick(void*);
bool KitInput(HWND,UINT,WPARAM,LPARAM);
bool PickupPaperVisible() {
    return g_setting_enable_wip && g_overview.order_available && !g_overview.open &&
           !g_radio.open && HouseScreenUp() && !NpcMapOpen() && !PlaytestCapturesTab();
}

void HouseOverviewUpdate(void* house) {
    HouseSoapTickHouse(house);
    KitTick(house);
    HouseRiskRefresh(false);
    HouseOverview& o = g_overview;
    MoundOrderTick(house, house && HouseScreenUp() && !NpcMapOpen());
    CardHouseTick(house, house && HouseScreenUp() && !NpcMapOpen());
    MoundTicketHouseTick(house, house && HouseScreenUp() && !NpcMapOpen());
    CarrierHouseTick(house, house && HouseScreenUp() && !NpcMapOpen());
    if (PickupPaperVisible() || KitVisible()) {
        const auto& camera = g_house_camera;
        OverviewRange range = {};
        double a = 0, e = 0, d = 0, f = 0;
        if (camera.ready && camera.camera && g_camera_matrix && OverviewReadRange(&range) &&
            OverviewReadMatrix(camera.camera, &a, &e, &d, &f))
            OverviewStoreProjection(range, a, e, d, f);
    }
    if (o.show_order && PickupPaperVisible()) {
        AcquireSRWLockExclusive(&o.lock);
        if (o.action == kHitOrderSend) OverviewDoAction();
        int lines[32];
        for (int i = 0; i < 32; ++i) lines[i] = o.order_vals[i] - 1;
        if (o.order_edit) {
            int value = 0;
            for (int k = 0; k < o.order_len; ++k) value = value * 10 + o.order_text[k] - '0';
            lines[o.order_edit-1] = o.order_len ? value : -1;
        }
        o.order_price = MoundOrderPrice(lines);
        o.order_status = MoundOrderSentToday();
        const int* coins = HouseCoins();
        o.order_coins = coins ? *coins : 0;
        ReleaseSRWLockExclusive(&o.lock);
    }
    if (!o.on || !g_house_rooms.ready || !house) {
        return;
    }
    OverviewFlushSfx();
    const bool change = OverviewIsConnectionAction(o.action);
    const bool visible = HouseOverviewTabVisible();

    if (!visible || !o.open) {
        o.open = o.open && visible;
        if (!visible) {
            o.slide_t = 0.0f;
        }
        OverviewCameraRelease();
        const bool keep_live = visible && o.slide_t > 0.01f;
        OverviewLiveUpdate(keep_live, keep_live ? o.want : nullptr, keep_live ? o.want_data : nullptr,
                           keep_live ? o.want_count : 0);
        if (o.action) {
            AcquireSRWLockExclusive(&o.lock);
            OverviewDoAction();
            ReleaseSRWLockExclusive(&o.lock);
        }
        OverviewSyncConnections(change);
        const auto& camera = g_house_camera;
        OverviewRange range = {};
        double a = 0.0, e = 0.0, d = 0.0, f = 0.0;
        if (camera.ready && camera.camera && g_camera_matrix && OverviewReadRange(&range) &&
            OverviewReadMatrix(camera.camera, &a, &e, &d, &f)) {
            OverviewStoreProjection(range, a, e, d, f);
        }
        return;
    }
    OverviewCameraFit();
    const ULONGLONG now = GetTickCount64();
    if (o.action) {
        AcquireSRWLockExclusive(&o.lock);
        OverviewDoAction();
        ReleaseSRWLockExclusive(&o.lock);
    } else if (!o.preselect && static_cast<long long>(g_cat_talk.cat_serial) == o.seen_serial &&
               now - o.fill_tick < kOverviewRefreshMs) {
        OverviewSyncConnections(false);
        OverviewLiveUpdate(true, o.want, o.want_data, o.want_count);
        return;
    }
    OverviewSyncConnections(change);
    o.fill_tick = now;
    HouseOverviewFill();
    OverviewLiveUpdate(true, o.want, o.want_data, o.want_count);
    LogOnce(&g_logged_overview, kOwner, "house_rooms: the house menu opened");
}

void HouseOverviewSetOpen(bool open) {
    HouseOverview& o = g_overview;
    const bool changed = o.open != open;
    o.open = open;
    o.down_inside = false;
    o.mouse_down = false;
    if (open) {
        o.preselect = true;
        o.fill_tick = 0;
        o.show_groups = false;
        o.picking_icon = false;
        o.match_pick = 0;
        o.show_connections = false;
        o.show_log = false;
        o.risk_pinned = false;
        o.page = 0;
        o.page_pop_t = 0.0f;
        g_radio.open = false;
        auto& c = g_house_camera;
        if (HouseCameraCustom()) {
            c.reset = true;
            c.scale = 1.0;
            c.free = false;
            c.x = c.overview.x;
            c.y = c.overview.y;
            EndHouseCameraDrag();
        }
        if (changed) OverviewQueueSfx("DrawerOpen_Map");
    } else {
        o.hit_count = 0;
        o.editing = false;
        o.hover_id = 0;
        o.risk_pinned = false;
        o.rx0 = o.ry0 = o.rx1 = o.ry1 = -1.0f;
        o.rp0 = o.rp1 = o.rp2 = o.rp3 = -1.0f;
        if (changed) OverviewQueueSfx("DrawerClose_Map");
    }
}

bool OverviewWorldToWindow(double wx, double wy, float* x, float* y) {
    const HouseOverview& o = g_overview;
    if (!o.cam_ok || o.vw <= 0.0f || o.vh <= 0.0f) {
        return false;
    }
    const double vx = o.cam_a * wx + o.cam_e, vy = o.cam_d * wy + o.cam_f;
    *x = static_cast<float>(o.vx + (vx - o.range_l) / (o.range_r - o.range_l) * o.vw);
    *y = static_cast<float>(o.vy + (vy - o.range_t) / (o.range_b - o.range_t) * o.vh);
    return std::isfinite(*x) && std::isfinite(*y);
}

const bool g_overview_world_map_set = (g_swf_house_world_to_window = &OverviewWorldToWindow, true);

bool OverviewWindowToWorld(float x, float y, double* wx, double* wy) {
    const HouseOverview& o = g_overview;
    if (!o.cam_ok || o.vw <= 0.0f || o.vh <= 0.0f) {
        return false;
    }
    const double vx = o.range_l + (o.range_r - o.range_l) * (x - o.vx) / o.vw;
    const double vy = o.range_t + (o.range_b - o.range_t) * (y - o.vy) / o.vh;
    *wx = (vx - o.cam_e) / o.cam_a;
    *wy = (vy - o.cam_f) / o.cam_d;
    return std::isfinite(*wx) && std::isfinite(*wy);
}

int OverviewRoomAt(float x, float y) {
    const HouseOverview& o = g_overview;
    double wx = 0.0, wy = 0.0;
    if (!OverviewWindowToWorld(x, y, &wx, &wy)) {
        return -1;
    }
    for (int i = 0; i < o.room_count; ++i) {
        const OverviewRoom& r = o.rooms[i];
        if (wx >= r.x + 1.0 && wx < r.x + r.width - 1.0 && wy >= r.y + 1.0 && wy < r.y + r.height - 1.0) {
            return i;
        }
    }
    return -1;
}

bool OverviewIn(float x, float y, float x0, float y0, float x1, float y1) {
    return x1 > x0 && x >= x0 && x < x1 && y >= y0 && y < y1;
}

bool g_overview_eat_char = false;

void OverviewEditStart() {
    HouseOverview& o = g_overview;
    o.editing = true;
    lstrcpynA(o.edit_key, o.room, sizeof(o.edit_key));
    lstrcpynA(o.edit_text, OverviewRoomName(o.room), sizeof(o.edit_text));
    o.edit_len = lstrlenA(o.edit_text);
    OverviewQueueSfx("REATTabClick");
}

void OverviewEditEnd(bool keep) {
    HouseOverview& o = g_overview;
    if (!o.editing) {
        return;
    }
    o.editing = false;
    if (!keep) {
        OverviewQueueSfx("REATTabClose");
        return;
    }
    int a = 0, b = o.edit_len;
    while (a < b && o.edit_text[a] == ' ') ++a;
    while (b > a && o.edit_text[b - 1] == ' ') --b;
    AcquireSRWLockExclusive(&o.lock);
    o.action = kHitRename;
    lstrcpynA(o.action_room, o.edit_key, sizeof(o.action_room));
    lstrcpynA(o.action_name, o.edit_text + a, b - a + 1);
    if (TextEquals(o.action_name, OverviewRoomName(o.edit_key))) {
        o.action = 0;
    }
    ReleaseSRWLockExclusive(&o.lock);
    OverviewQueueSfx("REATTabClick");
}

void OverviewEditKey(UINT message, WPARAM w) {
    HouseOverview& o = g_overview;
    if (message == WM_KEYDOWN) {
        if (w == VK_RETURN || w == VK_ESCAPE) {
            OverviewEditEnd(w == VK_RETURN);
            g_overview_eat_char = true;
        } else if (w == VK_BACK) {
            if (o.edit_len > 0) o.edit_text[--o.edit_len] = 0;
            g_overview_eat_char = true;
        }
    } else if (message == WM_CHAR) {
        if (g_overview_eat_char) {
            g_overview_eat_char = false;
        } else if (w >= 32 && w < 127 && o.edit_len < kOverviewRoomNameMax) {
            o.edit_text[o.edit_len++] = static_cast<char>(w);
            o.edit_text[o.edit_len] = 0;
        }
    }
}

void OverviewClick(float x, float y) {
    HouseOverview& o = g_overview;
    for (int i = o.hit_count - 1; i >= 0; --i) {
        const OverviewHit& h = o.hits[i];
        if (!OverviewIn(x, y, h.x0, h.y0, h.x1, h.y1)) {
            continue;
        }
        if (h.kind == kHitCloseDrawer) {
            if (o.show_order) {
                OverviewOrderCommit();
                o.show_order = false;
                o.hit_count = 0;
            } else HouseOverviewSetOpen(false);
            return;
        }
        if (h.kind == kHitTitle) {
            OverviewEditStart();
            return;
        }
        if (h.kind == kHitOrderLine) {
            OverviewOrderEditStart(h.value);
            return;
        }
        if (h.kind == kHitOrderSend) {
            OverviewOrderCommit();
            AcquireSRWLockExclusive(&o.lock);
            o.action = kHitOrderSend;
            ReleaseSRWLockExclusive(&o.lock);
            OverviewQueueSfx("REATTabClick");
            return;
        }
        OverviewOrderCommit();
        o.show_order = false;
        AcquireSRWLockExclusive(&o.lock);
        if (h.kind != kHitOpenGroupIcons && h.kind != kHitSetGroupIcon) o.picking_icon = false;
        if (h.kind == kHitCat) {
            o.cat = h.id;
            if (o.show_groups) {
                o.show_groups = false;
                o.page = 0;
                o.page_pop_t = 0.0f;
                const int cat = OverviewCatIndex(h.id);
                if (cat >= 0 && o.cats[cat].room >= 0) {
                    const int room = o.cats[cat].room;
                    lstrcpynA(o.room, o.rooms[room].key, sizeof(o.room));
                    o.page = OverviewPageOf(cat, room);
                }
                OverviewQueueSfx("Paper_Appear");
            } else {
                OverviewQueueSfx("REATTabClick");
            }
        } else if (h.kind == kHitRiskTab) {
            o.risk_pinned = !o.risk_pinned;
            OverviewQueueSfx(o.risk_pinned ? "Paper_Appear" : "REATTabClose");
        } else if (h.kind == kHitRooms || h.kind == kHitGroupRoom) {
            const bool tab_change = o.show_groups || o.show_connections || o.show_log || h.kind == kHitGroupRoom;
            o.show_groups = false;
            o.show_connections = false;
            o.show_log = false;
            o.risk_pinned = false;
            o.page = 0;
            if (tab_change) o.page_pop_t = 0.0f;
            if (h.kind == kHitGroupRoom) {
                const int g = OverviewGroupIndex(h.value);
                if (g >= 0 && o.groups[g].room >= 0) {
                    lstrcpynA(o.room, o.rooms[o.groups[g].room].key, sizeof(o.room));
                }
            }
            OverviewQueueSfx(tab_change ? "Paper_Appear" : "REATTabClick");
        } else if (h.kind == kHitGroups || h.kind == kHitRoomClaims || h.kind == kHitGroupList) {
            o.show_groups = true;
            o.show_connections = false;
            o.show_log = false;
            o.risk_pinned = false;
            if (h.kind != kHitGroupList) {
                o.room_claims = h.kind == kHitRoomClaims;
            }
            o.group = h.kind == kHitRoomClaims && OverviewGroupIndex(h.value) >= 0 ? h.value : 0;
            o.page = 0;
            o.page_pop_t = 0.0f;
            OverviewQueueSfx(h.kind == kHitGroupList ? "REATTabClose" : "Paper_Appear");
        } else if (h.kind == kHitGroup && OverviewGroupIndex(h.value) >= 0) {
            if (!o.show_groups) {
                o.room_claims = false;
            }
            o.show_groups = true;
            o.show_connections = false;
            o.show_log = false;
            o.group = h.value;
            o.page = 0;
            o.page_pop_t = 0.0f;
            OverviewQueueSfx("Paper_Appear");
        } else if (h.kind == kHitOpenGroupIcons) {
            o.picking_icon = true;
            o.page_pop_t = 0.0f;
            OverviewQueueSfx("Paper_Appear");
        } else if (h.kind == kHitSetGroupIcon && OverviewGroupIndex(o.group) >= 0) {
            o.action_group = o.group;
            o.action_icon = h.value;
            o.action = kHitSetGroupIcon;
            o.picking_icon = false;
            o.page_pop_t = 0.0f;
            OverviewQueueSfx(h.value == 0 ? "REATTabClose" : "REATTabClick");
        } else if (h.kind == kHitConnections || h.kind == kHitConnectionRoom) {
            const bool tab_change = !o.show_connections || h.kind == kHitConnectionRoom;
            o.show_groups = false;
            o.show_connections = true;
            o.show_log = false;
            o.risk_pinned = false;
            o.page = 0;
            if (tab_change) o.page_pop_t = 0.0f;
            if (h.kind == kHitConnectionRoom && OverviewRoomIndex(h.target) >= 0) {
                lstrcpynA(o.room, h.target, sizeof(o.room));
            }
            OverviewQueueSfx(tab_change ? "Paper_Appear" : "REATTabClick");
        } else if (h.kind == kHitNightLog) {
            const bool tab_change = !o.show_log;
            o.show_groups = false;
            o.show_connections = false;
            o.show_log = true;
            o.risk_pinned = false;
            o.page = 0;
            if (tab_change) o.page_pop_t = 0.0f;
            OverviewQueueSfx(tab_change ? "Paper_Appear" : "REATTabClick");
        } else if (h.kind == kHitLogCat) {
            const int cat = OverviewCatIndex(h.id);
            if (cat >= 0) {
                o.cat = h.id;
                o.show_log = false;
                o.show_groups = false;
                o.show_connections = false;
                o.page = 0;
                if (o.cats[cat].room >= 0) {
                    const int room = o.cats[cat].room;
                    lstrcpynA(o.room, o.rooms[room].key, sizeof(o.room));
                    o.page = OverviewPageOf(cat, room);
                }
                o.page_pop_t = 0.0f;
                OverviewQueueSfx("Paper_Appear");
            }
        } else if (OverviewIsConnectionAction(h.kind)) {
            if (!o.action) {
                o.action = h.kind;
                lstrcpynA(o.action_room, o.room, sizeof(o.action_room));
                lstrcpynA(o.action_target, h.target, sizeof(o.action_target));
                if (h.kind == kHitBuildDoor || h.kind == kHitBuildStairs) {
                    OverviewQueueSfx("REATTabBuild");
                } else if (h.kind == kHitRemoveDoor || h.kind == kHitRemoveStairs) {
                    OverviewQueueSfx("REATTabClose");
                } else {
                    OverviewQueueSfx("REATTabClick");
                }
            }
        } else if (h.kind == kHitAssign || h.kind == kHitClear || h.kind == kHitAuto || h.kind == kHitCarrier) {
            o.action = h.kind;
            o.action_value = h.value;
            o.action_cat = o.cat;
            lstrcpynA(o.action_room, o.room, sizeof(o.action_room));
            OverviewQueueSfx(h.kind == kHitClear ? "REATTabClose" : "REATTabClick");
        } else if (h.kind == kHitPrev && o.page > 0) {
            --o.page;
            OverviewQueueSfx("REATTabPageL");
        } else if (h.kind == kHitNext) {
            ++o.page;
            OverviewQueueSfx("REATTabPageR");
        }
        o.fill_tick = 0;
        ReleaseSRWLockExclusive(&o.lock);
        return;
    }
}

void OverviewPickRoom(float x, float y) {
    HouseOverview& o = g_overview;
    AcquireSRWLockExclusive(&o.lock);
    const int r = OverviewRoomAt(x, y);
    if (o.risk_pinned) {
        o.risk_pinned = false;
    }
    if (r >= 0 && (o.show_groups || o.show_log || !TextEquals(o.room, o.rooms[r].key))) {
        lstrcpynA(o.room, o.rooms[r].key, sizeof(o.room));
        o.show_groups = false;
        o.show_log = false;
        o.picking_icon = false;
        o.risk_pinned = false;
        o.page = 0;
        o.page_pop_t = 0.0f;
        o.fill_tick = 0;
        OverviewQueueSfx("REATTabClick");
    }
    ReleaseSRWLockExclusive(&o.lock);
}

bool HouseYardFilterInput(HWND window, UINT message, WPARAM w, LPARAM l);
bool HouseYardFilterVisible();

bool MoundOfferInput(HWND window, UINT message, WPARAM w, LPARAM l);
bool MoundGearDragInput(HWND window, UINT message, WPARAM w, LPARAM l);

bool HouseOverviewInput(HWND window, UINT message, WPARAM w, LPARAM l) {
    if(PlaytestCapturesTab())return false;
    if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&(w==VK_TAB||w==VK_F8)&&(GetAsyncKeyState(VK_TAB)&0x8000)&&(GetAsyncKeyState(VK_F8)&0x8000))return false;
    if (KitInput(window,message,w,l))return true;
    if (!g_overview.show_order && MoundGearDragInput(window, message, w, l)) return true;
    if (!g_overview.show_order && !NativeDebugConsoleOpen() && MoundOfferInput(window, message, w, l)) return true;
    if (!g_overview.show_order && !NativeDebugConsoleOpen() && HouseYardFilterInput(window, message, w, l)) {
        return true;
    }
    HouseOverview& o = g_overview;
    if (message == WM_LBUTTONUP && o.paper_down) {
        o.paper_down = false;
        return true;
    }
    if (PickupPaperVisible() && !NativeDebugConsoleOpen()) {
        const float px = static_cast<short>(LOWORD(l)), py = static_cast<short>(HIWORD(l));
        if (message == WM_MOUSEMOVE) { o.mouse_x = px; o.mouse_y = py; }
        if (!o.show_order && message == WM_LBUTTONDOWN && o.paper_w > 0 &&
            OverviewIn(px, py, o.paper_x, o.paper_y, o.paper_x + o.paper_w, o.paper_y + o.paper_h)) {
            o.paper_down = true;
            o.hit_count = 0;
            o.show_order = true;
            OverviewQueueSfx("Paper_Appear");
            return true;
        }
        if (o.show_order) {
            if (message == WM_KEYDOWN && w == VK_ESCAPE) {
                OverviewOrderCommit();
                o.show_order = false;
                o.hit_count = 0;
                return true;
            }
            if (message == WM_LBUTTONDOWN) {
                o.paper_down = true;
                OverviewClick(px, py);
                return true;
            }
            if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) return true;
            if (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_CHAR) {
                if (!o.order_status) OverviewOrderEditKey(message, w);
                return true;
            }
        }
    }
    if (!o.on || NativeDebugConsoleOpen()) {
        return false;
    }
    if (!HouseOverviewTabVisible()) {
        if (o.open) {
            HouseOverviewSetOpen(false);
        }
        return false;
    }
    if (o.editing && !o.open) {
        OverviewEditEnd(false);
    }
    if (o.editing && (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_CHAR)) {
        OverviewEditKey(message, w);
        return true;
    }
    if (message == WM_CHAR && g_overview_eat_char) {
        g_overview_eat_char = false;
        return true;
    }
    if (message == WM_KEYDOWN) {
        if (w == VK_TAB) {
            return true;
        }
        if (w == VK_ESCAPE && o.open) {
            if (o.picking_icon) {
                o.picking_icon = false;
                OverviewQueueSfx("REATTabClose");
            } else {
                HouseOverviewSetOpen(false);
            }
            return true;
        }
        return false;
    }
    if (message == WM_CHAR && w == '\t') {
        return true;
    }
    const float x = static_cast<short>(LOWORD(l)), y = static_cast<short>(HIWORD(l));
    if (message == WM_MOUSEMOVE) {
        o.mouse_x = x;
        o.mouse_y = y;
        return false;
    }
    const bool down = message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK || message == WM_RBUTTONDOWN ||
                      message == WM_RBUTTONDBLCLK || message == WM_MBUTTONDOWN || message == WM_MBUTTONDBLCLK;
    const bool up = message == WM_LBUTTONUP || message == WM_RBUTTONUP || message == WM_MBUTTONUP;
    const bool middle = message == WM_MBUTTONDOWN || message == WM_MBUTTONDBLCLK || message == WM_MBUTTONUP;
    if (down || up) {
        if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) o.mouse_down = true;
        if (message == WM_LBUTTONUP) o.mouse_down = false;
        if (OverviewIn(x, y, o.tx0, o.ty0, o.tx1, o.ty1)) {
            if (message == WM_LBUTTONDOWN) {
                HouseOverviewSetOpen(!o.open);
            }
            return true;
        }
        const bool inside = o.open && (OverviewIn(x, y, o.px0, o.py0, o.px1, o.py1) ||
                                       OverviewIn(x, y, o.cx0, o.cy0, o.cx1, o.cy1) ||
                                       OverviewIn(x, y, o.rx0, o.ry0, o.rx1, o.ry1));
        if (down && o.editing) {
            OverviewEditEnd(true);
        }
        if (down) {
            o.down_inside = inside;
            if (inside) {
                if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) {
                    OverviewClick(x, y);
                }
                return true;
            }
            if (o.open && message == WM_LBUTTONDOWN) {
                OverviewPickRoom(x, y);
            }
            return o.open && middle;
        }
        const bool mine = inside || o.down_inside || (o.open && middle);
        o.down_inside = false;
        return mine;
    }
    if (message == WM_MOUSEWHEEL && o.open) {
        POINT pt = {static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l))};
        if (ScreenToClient(window, &pt) &&
            OverviewIn(static_cast<float>(pt.x), static_cast<float>(pt.y), o.lx0, o.ly0, o.lx1, o.ly1)) {
            AcquireSRWLockExclusive(&o.lock);
            if (GET_WHEEL_DELTA_WPARAM(w) < 0) {
                ++o.page;
                OverviewQueueSfx("REATTabPageR");
            } else if (o.page > 0) {
                --o.page;
                OverviewQueueSfx("REATTabPageL");
            }
            ReleaseSRWLockExclusive(&o.lock);
        }
        return true;
    }
    return false;
}

LRESULT CALLBACK HouseOverviewWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (HouseOverviewInput(window, message, w, l)) {
        return 0;
    }
    return CallWindowProcW(g_overview.previous_proc, window, message, w, l);
}

void PollHouseOverview(HDC dc) {
    HouseOverview& o = g_overview;
    if (!o.window && dc && (HouseYardFilterVisible() || PickupPaperVisible())) {
        HWND window = WindowFromDC(dc);
        if (window) {
            o.previous_proc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&HouseOverviewWndProc)));
            if (o.previous_proc) {
                o.window = window;
            }
        }
    }
    if (!o.on || !g_setting_enable_wip || !g_house_rooms.ready || !HouseScreenUp() || !dc) {
        o.tab_was_down = false;
        return;
    }
    HWND window = WindowFromDC(dc);
    if (window && !o.window) {
        o.previous_proc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&HouseOverviewWndProc)));
        if (o.previous_proc) {
            o.window = window;
            LogOnce(&g_logged_overview_wrap, kOwner, "house_rooms: the house menu listens to the game window");
        }
    }
    const bool tab = window && GetForegroundWindow() == window && (GetAsyncKeyState(VK_TAB) & 0x8000) != 0;
    if (!o.show_order && !PlaytestCapturesTab() && tab && !o.tab_was_down && !o.editing && HouseOverviewTabVisible() && !NativeDebugConsoleOpen()) {
        HouseOverviewSetOpen(!o.open);
    }
    o.tab_was_down = tab;
}

const OverlayColor kOverviewWhite = {1.0f, 1.0f, 1.0f, 1.0f};
const OverlayColor kOverviewInk = {0.15f, 0.14f, 0.14f, 1.0f};
const OverlayColor kOverviewSoftInk = {0.26f, 0.24f, 0.23f, 0.72f};
const OverlayColor kOverviewDimInk = {0.30f, 0.28f, 0.27f, 0.48f};
const OverlayColor kOverviewRedInk = {0.66f, 0.18f, 0.16f, 1.0f};

OverlayColor OverviewGroupColor(int group) {
    static const OverlayColor colors[] = {
        {0.62f, 0.22f, 0.18f, 1.0f}, {0.18f, 0.36f, 0.62f, 1.0f}, {0.22f, 0.48f, 0.26f, 1.0f},
        {0.68f, 0.48f, 0.10f, 1.0f}, {0.46f, 0.26f, 0.56f, 1.0f}, {0.14f, 0.48f, 0.48f, 1.0f},
        {0.52f, 0.34f, 0.20f, 1.0f}, {0.72f, 0.34f, 0.50f, 1.0f},
    };
    if (group <= 0) {
        return {0.45f, 0.45f, 0.45f, 1.0f};
    }
    return colors[(group - 1) % (sizeof(colors) / sizeof(colors[0]))];
}

float OverviewClamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

float OverviewEaseOutCubic(float t) {
    const float u = 1.0f - OverviewClamp01(t);
    return 1.0f - u * u * u;
}

float OverviewJitter(unsigned seed, int i) {
    unsigned h = seed * 2654435761u + static_cast<unsigned>(i) * 40503u + 0x9E3779B9u;
    h ^= h >> 13;
    h *= 0x5BD1E995u;
    h ^= h >> 15;
    return static_cast<float>(h & 0xFFFF) / 65535.0f * 2.0f - 1.0f;
}

void OverviewSprite(const char* path, int cols, int rows, int cell, float x, float y, float w, float h,
                    OverlayColor tint = kOverviewWhite, bool flip_x = false) {
    if (w <= 0.0f || h <= 0.0f) return;
    if (SwfUiCell(path, cell, flip_x ? x + w : x, y, flip_x ? -w : w, h, tint)) {
        return;
    }
    if (const auto* image = FindOverlayImage(path)) {
        const int col = cols > 0 ? cell % cols : 0;
        const int row = cols > 0 ? cell / cols : 0;
        float u0 = cols > 0 ? static_cast<float>(col) / cols : 0.0f;
        float u1 = cols > 0 ? static_cast<float>(col + 1) / cols : 1.0f;
        const float v0 = rows > 0 ? static_cast<float>(row) / rows : 0.0f;
        const float v1 = rows > 0 ? static_cast<float>(row + 1) / rows : 1.0f;
        if (flip_x) {
            const float tmp = u0;
            u0 = u1;
            u1 = tmp;
        }
        OverlayImagePart(image, u0, v0, u1, v1, x, y, w, h, tint);
    }
}

void OverviewSpriteRot(const char* path, int cols, int rows, int cell, float cx, float cy, float w, float h,
                       float rad, OverlayColor tint = kOverviewWhite, bool flip_x = false) {
    if (std::fabs(rad) < 0.0005f) {
        OverviewSprite(path, cols, rows, cell, cx - w * 0.5f, cy - h * 0.5f, w, h, tint, flip_x);
        return;
    }
    const OverlayImage* image = FindOverlayImage(path);
    if (!image || image->width <= 0) {
        OverviewSprite(path, cols, rows, cell, cx - w * 0.5f, cy - h * 0.5f, w, h, tint, flip_x);
        return;
    }
    const int col = cols > 0 ? cell % cols : 0;
    const int row = cols > 0 ? cell / cols : 0;
    float u0 = cols > 0 ? static_cast<float>(col) / cols : 0.0f;
    float u1 = cols > 0 ? static_cast<float>(col + 1) / cols : 1.0f;
    const float v0 = rows > 0 ? static_cast<float>(row) / rows : 0.0f;
    const float v1 = rows > 0 ? static_cast<float>(row + 1) / rows : 1.0f;
    if (flip_x) {
        const float tmp = u0;
        u0 = u1;
        u1 = tmp;
    }
    const float ca = std::cos(rad), sa = std::sin(rad);
    const float hw = w * 0.5f, hh = h * 0.5f;
    auto rot = [&](float lx, float ly, float u, float v) -> OverlayPoint {
        return {cx + lx * ca - ly * sa, cy + lx * sa + ly * ca, u, v, tint};
    };
    const OverlayPoint tl = rot(-hw, -hh, u0, v0);
    const OverlayPoint tr = rot(hw, -hh, u1, v0);
    const OverlayPoint br = rot(hw, hh, u1, v1);
    const OverlayPoint bl = rot(-hw, hh, u0, v1);
    if (SwfUiImageQuad(image, tl, tr, br, bl)) {
        return;
    }
    OverlayTexturedTriangle(image->texture, tl, tr, br);
    OverlayTexturedTriangle(image->texture, tl, br, bl);
}

void OverviewUiIconDraw(int icon, float x, float y, float size, OverlayColor tint = kOverviewInk, bool flip_x = false) {
    OverviewSprite("ui/general/house_ui_icons.png", 16, 1, icon, x, y, size, size, tint, flip_x);
}

void OverviewSocialDraw(int icon, float x, float y, float size, OverlayColor tint = kOverviewWhite) {
    OverviewSprite("ui/general/house_ui_social.png", 4, 1, icon, x, y, size, size, tint);
}

constexpr float kOverviewInkCellPx = 24.0f, kOverviewInkLinePx = 5.5f;
void OverviewStroke(float x0, float y0, float x1, float y1, float w, OverlayColor ink, int variant) {
    const float dx = x1 - x0, dy = y1 - y0;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.5f) {
        return;
    }
    const OverlayImage* image = FindOverlayImage("ui/general/house_ink.png");
    if (!image || image->width <= 0) {
        OverlayLine(x0, y0, x1, y1, w, ink);
        return;
    }
    const float half = w * kOverviewInkCellPx / kOverviewInkLinePx * 0.5f;
    const float nx = -dy / length * half, ny = dx / length * half;
    const int cell = ((variant % 4) + 4) % 4;
    const float v0 = cell / 4.0f, v1 = (cell + 1) / 4.0f;
    const OverlayPoint tl = {x0 + nx, y0 + ny, 0.0f, v0, ink};
    const OverlayPoint tr = {x1 + nx, y1 + ny, 1.0f, v0, ink};
    const OverlayPoint br = {x1 - nx, y1 - ny, 1.0f, v1, ink};
    const OverlayPoint bl = {x0 - nx, y0 - ny, 0.0f, v1, ink};
    if (SwfUiImageQuad(image, tl, tr, br, bl)) {
        return;
    }
    OverlayTexturedTriangle(image->texture, tl, tr, br);
    OverlayTexturedTriangle(image->texture, tl, br, bl);
}

void OverviewScribbleLine(float x0, float y0, float x1, float y1, float w, OverlayColor ink, unsigned seed) {
    const float dx = x1 - x0, dy = y1 - y0;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.5f) {
        return;
    }
    const float ux = dx / length, uy = dy / length;
    for (int k = 0; k < 2; ++k) {
        if (k == 1 && length < 18.0f * w) {
            break;
        }
        const float past0 = w * (k ? -0.15f * length / w * (0.5f + 0.5f * OverviewJitter(seed, 9)) : 1.6f + OverviewJitter(seed, 1));
        const float past1 = w * (k ? -0.1f * length / w * (0.5f + 0.5f * OverviewJitter(seed, 10)) : 1.6f + OverviewJitter(seed, 2));
        const float side0 = OverviewJitter(seed, k * 8 + 3) * w * 0.7f;
        const float side1 = OverviewJitter(seed, k * 8 + 4) * w * 0.7f;
        OverviewStroke(x0 - ux * past0 - uy * side0, y0 - uy * past0 + ux * side0,
                       x1 + ux * past1 - uy * side1, y1 + uy * past1 + ux * side1, w * (k ? 0.6f : 1.0f),
                       k ? WithAlpha(ink, ink.a * 0.8f) : ink, static_cast<int>(seed) + k);
    }
}

void OverviewScribbleRect(float x0, float y0, float x1, float y1, float w, OverlayColor ink, unsigned seed) {
    OverviewScribbleLine(x0, y0, x1, y0, w, ink, seed);
    OverviewScribbleLine(x1, y0, x1, y1, w, ink, seed + 1);
    OverviewScribbleLine(x1, y1, x0, y1, w, ink, seed + 2);
    OverviewScribbleLine(x0, y1, x0, y0, w, ink, seed + 3);
}

void OverviewAddHit(float x0, float y0, float x1, float y1, int kind, int value = 0, long long id = 0,
                    const char* target = nullptr) {
    HouseOverview& o = g_overview;
    if (!o.open && !o.show_order) return;
    if (o.hit_count < kOverviewMaxHits) {
        auto& hit = o.hits[o.hit_count++];
        hit = {x0, y0, x1, y1, kind, value, id, {}};
        if (target) lstrcpynA(hit.target, target, sizeof(hit.target));
    }
}

void OverviewAddTip(float x0, float y0, float x1, float y1, const char* name) {
    HouseOverview& o = g_overview;
    if (!o.open || !name || !name[0]) return;
    if (o.tip_count < kOverviewMaxIconTips) {
        o.tips[o.tip_count++] = {x0, y0, x1, y1, name};
    }
}

bool OverviewHover(float x0, float y0, float x1, float y1) {
    return (g_overview.open || g_overview.show_order) && OverviewIn(g_overview.mouse_x, g_overview.mouse_y, x0, y0, x1, y1);
}

float OverviewHoverTrack(unsigned widget_id, bool hovered) {
    HouseOverview& o = g_overview;
    if (!hovered) {
        return 0.0f;
    }
    o.frame_hover_id = widget_id;
    return o.hover_id == widget_id ? OverviewEaseOutCubic(o.hover_t) : 0.25f;
}

void OverviewText(float x, float y, float size, const char* text, OverlayColor color, float room = 0.0f,
                  bool centered = false) {
    char cut[120];
    const char* shown = text;
    if (room > 0.0f && GameFontWidth(text, size) > room) {
        const float smaller = size * room / GameFontWidth(text, size);
        size = smaller > size * 0.7f ? smaller : size * 0.7f;
        if (GameFontWidth(text, size) > room) {
            int n = 0;
            for (; text[n] && n < 116; ++n) {
                cut[n] = text[n];
            }
            do {
                --n;
                cut[n] = '.';
                cut[n + 1] = '.';
                cut[n + 2] = 0;
            } while (n > 0 && GameFontWidth(cut, size) > room);
            shown = cut;
        }
    }
    GameFontText(x, y, size, shown, color, centered);
}

void OverviewGroupMark(int icon, float x, float y, float size, OverlayColor tint = kOverviewInk) {
    if (icon < 1 || icon > kHouseGroupIconCount) return;
    OverviewSprite("ui/general/house_group_icons.png", kHouseGroupIconCount, 1, icon - 1, x, y, size, size, tint);
}

float OverviewPaperButton(float x, float cy, float s, const char* text, int kind, bool usable, float max_w,
                          int value = 0, const char* target = nullptr, int ui_icon = -1, float min_w = 0.0f,
                          bool centered_box = false, float fixed_w = 0.0f) {
    const float icon_sz = ui_icon >= 0 ? 15.0f * s : 0.0f;
    const float icon_gap = ui_icon >= 0 ? 5.0f * s : 0.0f;
    const float pad_x = 12.0f * s;
    float font_sz = 14.0f * s;
    const float avail_text = (fixed_w > 0.0f ? fixed_w : max_w) - pad_x * 2.0f - icon_sz - icon_gap;
    if (avail_text > 8.0f && GameFontWidth(text, font_sz) > avail_text) {
        const float shrunk = font_sz * avail_text / GameFontWidth(text, font_sz);
        font_sz = shrunk > font_sz * 0.72f ? shrunk : font_sz * 0.72f;
    }
    const float tw = GameFontWidth(text, font_sz);
    float w = fixed_w > 0.0f ? fixed_w : (tw + icon_sz + icon_gap + pad_x * 2.0f);
    if (w < min_w) w = min_w;
    if (w > max_w) w = max_w;
    const float h = 26.0f * s;
    const float x0 = centered_box ? x - w * 0.5f : x;
    const float y0 = cy - h * 0.5f;
    const bool hov = usable && OverviewHover(x0, y0, x0 + w, y0 + h);
    const unsigned wid = static_cast<unsigned>(kind * 4099 + value * 131 + (target ? target[0] * 17 : 0));
    const float pop = OverviewHoverTrack(wid, hov);
    const bool down = hov && g_overview.mouse_down;
    const int frame = !usable ? 0 : (down ? 2 : (hov ? 1 : 0));
    const float scale = !usable ? 1.0f : (down ? 0.95f : (1.0f + 0.045f * pop));
    const float tilt = hov && !down ? (0.012f * pop * ((kind & 1) ? 1.0f : -1.0f)) : 0.0f;
    const OverlayColor bg_tint = usable ? kOverviewWhite : OverlayColor{0.86f, 0.87f, 0.89f, 0.58f};
    const OverlayColor ink = usable ? kOverviewInk : kOverviewDimInk;
    OverviewSpriteRot("ui/general/house_ui_btn.png", 1, 3, frame, x0 + w * 0.5f, cy, w * scale, h * scale, tilt, bg_tint);
    const float content_w = icon_sz + icon_gap + tw;
    const float cx = x0 + (w - content_w) * 0.5f;
    const float draw_cy = cy + (down ? 1.0f * s : 0.0f);
    if (ui_icon >= 0) {
        OverviewUiIconDraw(ui_icon, cx, draw_cy - icon_sz * 0.5f, icon_sz, ink);
    }
    OverviewText(cx + icon_sz + icon_gap, draw_cy, font_sz, text, ink, w - pad_x - icon_sz - icon_gap);
    if (usable) {
        OverviewAddHit(x0, y0, x0 + w, y0 + h, kind, value, 0, target);
    }
    return x0 + w;
}

void OverviewModeTab(float x, float y, float w, float h, float s, const char* label, int kind, bool active,
                     int ui_icon, int social_icon = -1) {
    const bool hov = OverviewHover(x, y, x + w, y + h);
    const unsigned wid = static_cast<unsigned>(kind * 8191 + 7);
    const float pop = OverviewHoverTrack(wid, hov && !active);
    const float lift = active ? -2.5f * s : (-1.8f * pop * s);
    const float scale = active ? 1.02f : (1.0f + 0.03f * pop);
    const float cy = y + h * 0.5f + lift;
    OverviewSpriteRot("ui/general/house_ui_card.png", 3, 1, active ? 2 : 1, x + w * 0.5f, cy, w * scale, h * scale,
                      0.0f, kOverviewWhite);
    const float icon_sz = 14.0f * s;
    const float gap = 3.5f * s;
    float font_sz = 12.5f * s;
    const float avail = w - 18.0f * s - icon_sz - gap;
    if (avail > 8.0f && GameFontWidth(label, font_sz) > avail) {
        font_sz *= avail / GameFontWidth(label, font_sz);
    }
    const float tw = GameFontWidth(label, font_sz);
    const float start_x = x + (w - (icon_sz + gap + tw)) * 0.5f;
    const OverlayColor ink = active ? kOverviewInk : kOverviewSoftInk;
    if (social_icon >= 0) {
        OverviewSocialDraw(social_icon, start_x, cy - icon_sz * 0.5f, icon_sz,
                           WithAlpha(kOverviewWhite, active ? 1.0f : 0.82f));
    } else if (ui_icon >= 0) {
        OverviewUiIconDraw(ui_icon, start_x, cy - icon_sz * 0.5f, icon_sz, ink);
    }
    GameFontText(start_x + icon_sz + gap, cy, font_sz, label, ink);
    OverviewAddHit(x, y, x + w, y + h, kind);
}

void OverviewRibbon(float x, float cy, float w, float h, float scale = 1.0f, OverlayColor tint = kOverviewWhite) {
    OverviewSprite("ui/general/house_ui_ribbon.png", 1, 1, 0, x + w * (1.0f - scale) * 0.5f,
                   cy - h * scale * 0.5f, w * scale, h * scale, tint);
}

const OverlayColor kOverviewGreenInk = {0.16f, 0.44f, 0.21f, 1.0f};
const OverlayColor kOverviewAmberInk = {0.58f, 0.34f, 0.08f, 1.0f};

void OverviewRoomRiskTabLabel(const OverviewRoom& r, char* out, int cap, bool compact) {
    if (r.risk_count > 0) {
        const char* top = "Risk";
        if (r.risk_bits & kRiskTurfWar) top = "Turf War";
        else if (r.risk_bits & kRiskExile) top = "Exile Risk";
        else if (r.risk_bits & kRiskMeltdown) top = "Meltdown";
        else if (r.risk_bits & kRiskCheating) top = "Cheating";
        else if (r.risk_bits & kRiskRivalFight) top = "Fight Risk";
        else if (r.risk_bits & kRiskTurfClash) top = "Turf Clash";
        else if (r.risk_bits & kRiskRumorMill) top = "Rumor Mill";
        else if (r.risk_bits & kRiskCatCult) top = "Cult Risk";
        else if (r.risk_bits & kRiskCabinFever) top = "Cabin Fever";
        if (compact && r.risk_count > 1) {
            wsprintfA(out, "! %d Risks", r.risk_count);
        } else if (r.risk_count > 1) {
            wsprintfA(out, "! %s +%d", top, r.risk_count - 1);
        } else {
            wsprintfA(out, "! %s", top);
        }
        return;
    }
    if (r.bonus_bits != 0 && !compact) {
        const char* bname = (r.bonus_bits & kBonusAcademy) ? "Academy"
                          : (r.bonus_bits & kBonusPolycule) ? "Polycule"
                          : (r.bonus_bits & kBonusMakeUp) ? "Make Up" : "Item Gifts";
        wsprintfA(out, "Safe (%s)", bname);
        return;
    }
    lstrcpynA(out, "No risks", cap);
}

void OverviewDrawOutlines(float s, float alpha) {
    HouseOverview& o = g_overview;
    if (alpha <= 0.02f) return;
    const bool over_panel = OverviewIn(o.mouse_x, o.mouse_y, o.px0, o.py0, o.px1, o.py1) ||
                            OverviewIn(o.mouse_x, o.mouse_y, o.cx0, o.cy0, o.cx1, o.cy1) ||
                            OverviewIn(o.mouse_x, o.mouse_y, o.rx0, o.ry0, o.rx1, o.ry1);
    const int hover = (o.open && !over_panel) ? OverviewRoomAt(o.mouse_x, o.mouse_y) : -1;
    const int group = o.show_groups ? OverviewGroupIndex(o.group) : -1;
    const int territory = group >= 0 ? o.groups[group].room : -1;
    const unsigned boil = static_cast<unsigned>((GetTickCount64() / 240ULL) & 3ULL);
    for (int i = 0; i < o.room_count; ++i) {
        const OverviewRoom& r = o.rooms[i];
        const bool picked = o.show_groups ? i == territory || (o.room_claims && group < 0 && TextEquals(r.key, o.room))
                                          : TextEquals(r.key, o.room);
        if (!picked && i != hover) {
            continue;
        }
        float x0, y0, x1, y1;
        if (!OverviewWorldToWindow(r.x + 1.0, r.y + r.height - 1.0, &x0, &y0) ||
            !OverviewWorldToWindow(r.x + r.width - 1.0, r.y + 1.0, &x1, &y1)) {
            return;
        }
        const float left = x0 < x1 ? x0 : x1, right = x0 < x1 ? x1 : x0;
        const float top = y0 < y1 ? y0 : y1, bottom = y0 < y1 ? y1 : y0;
        const OverlayColor base_ink = i == territory ? OverviewGroupColor(o.group) : kOverviewInk;
        const OverlayColor ink = WithAlpha(base_ink, (picked ? 0.92f : 0.55f) * alpha);
        const unsigned seed = static_cast<unsigned>(i * 31 + 7) + (picked ? boil * 4u : 0u);
        OverviewScribbleRect(left, top, right, bottom, (picked ? 3.2f : 1.8f) * s, ink, seed);
        const char* rname = OverviewRoomName(r.key);
        const float tsz = (picked ? 13.0f : 11.5f) * s;
        float tag_w = GameFontWidth(rname, tsz) + 34.0f * s;
        const float max_tag = (right - left) > 90.0f * s ? (right - left) : 90.0f * s;
        if (tag_w > max_tag) tag_w = max_tag;
        if (tag_w < 78.0f * s) tag_w = 78.0f * s;
        const float tag_h = (picked ? 24.0f : 21.0f) * s;
        const float tag_x = (left + right - tag_w) * 0.5f;
        const float tag_cy = top + 2.0f * s;
        const float tag_a = (picked ? 0.96f : 0.80f) * alpha;
        OverviewRibbon(tag_x, tag_cy, tag_w, tag_h, 1.0f, WithAlpha(kOverviewWhite, tag_a));
        OverviewText((left + right) * 0.5f, tag_cy - 3.0f * s, tsz, rname, WithAlpha(base_ink, tag_a),
                     tag_w - 28.0f * s, true);

        if (picked && !o.show_groups && TextEquals(r.key, o.room)) {
            char rlbl[48];
            OverviewRoomRiskTabLabel(r, rlbl, sizeof(rlbl), false);
            const float rsz = 12.0f * s;
            float rw = GameFontWidth(rlbl, rsz) + 22.0f * s;
            if (rw < 76.0f * s) rw = 76.0f * s;
            if (rw > 210.0f * s) rw = 210.0f * s;
            const float rh = 23.0f * s;
            float rx = (left + right - rw) * 0.5f;
            const float max_rx = o.px0 - 52.0f * s - rw;
            if (rx > max_rx) rx = max_rx;
            if (rx < o.vx + 8.0f * s) rx = o.vx + 8.0f * s;
            float ry = bottom - rh * 0.45f;
            if (ry + rh > o.vy + o.vh - 8.0f * s) ry = o.vy + o.vh - rh - 8.0f * s;
            if (ry < o.vy + 34.0f * s) ry = o.vy + 34.0f * s;

            o.rx0 = rx;
            o.ry0 = ry;
            o.rx1 = rx + rw;
            o.ry1 = ry + rh;
            const bool rhov = OverviewHover(o.rx0, o.ry0, o.rx1, o.ry1);
            const float rpop = OverviewHoverTrack(10901u, rhov);
            const float rsc = 1.0f + 0.045f * rpop;
            const float rcx = rx + rw * 0.5f, rcy = ry + rh * 0.5f;
            const OverlayColor paper_tint = r.risk_count > 0
                ? OverlayColor{1.0f, 0.89f, 0.87f, 0.96f * alpha}
                : (r.bonus_bits != 0 ? OverlayColor{0.92f, 0.98f, 0.92f, 0.95f * alpha}
                                     : OverlayColor{0.96f, 0.97f, 0.98f, 0.92f * alpha});
            const OverlayColor txt_col = r.risk_count > 0
                ? WithAlpha(kOverviewRedInk, 0.98f * alpha)
                : (r.bonus_bits != 0 ? WithAlpha(kOverviewGreenInk, 0.96f * alpha)
                                     : WithAlpha(kOverviewSoftInk, 0.94f * alpha));
            OverviewSprite("ui/general/house_ui_card.png", 3, 1, 2,
                           rcx - rw * rsc * 0.5f, rcy - rh * rsc * 0.5f, rw * rsc, rh * rsc, paper_tint);
            OverviewText(rcx, rcy, rsz * rsc, rlbl, txt_col, rw - 14.0f * s, true);
            OverviewAddHit(o.rx0, o.ry0, o.rx1, o.ry1, kHitRiskTab);
        }
    }
}

const HouseRoom* OverviewConnectionRoom(const char* key) {
    const auto& o = g_overview;
    for (int i = 0; i < o.connection_room_count; ++i) {
        if (TextEquals(o.connection_rooms[i].key, key)) return &o.connection_rooms[i];
    }
    return nullptr;
}

void OverviewDrawConnectionArt() {
    const auto& o = g_overview;
    if (o.connection_room_count <= 0) return;
    const ULONGLONG now = GetTickCount64();
    constexpr double kHouseCellPx = 30.0;
    constexpr int kDoorFrames = 16;
    constexpr double kDoorCellH = 6.50;
    constexpr double kDoorPostFromLeft = 4.00;
    constexpr double kDoorPostFromRight = 1.50;
    constexpr double kDoorFloorMargin = 7.0 / 54.0;
    constexpr double kLadderWidth = 1.75;
    constexpr double kLadderTopOverhang = 0.90;
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    for (const auto& link : o.connections) {
        if (!link.kind) continue;
        const auto* from = OverviewConnectionRoom(link.from);
        const auto* to = OverviewConnectionRoom(link.to);
        if (!from || !to || !RoomConnectionFits(*from, *to, link.kind)) continue;

        const auto pos = RoomConnectionPositionOf(*from, *to, link.kind);
        double left = pos.from_x - kLadderWidth * 0.5;
        double right = pos.from_x + kLadderWidth * 0.5;
        double bottom = pos.from_y;
        double top = pos.to_y + kLadderTopOverhang;
        const char* sprite = "ui/general/house_ladder.png";
        int frame = 0;
        bool flip_right = false;

        if (link.kind == kRoomDoor) {
            const double center = (from->x + from->width + to->x) * 0.5 - 0.06;
            const double inner_h = static_cast<double>(from->height < to->height ? from->height : to->height) - 2.0;
            const double scale = inner_h < 6.5 ? (inner_h - 0.35) / 6.05 : 1.0;
            const double h_world = kDoorCellH * (scale > 0.55 ? scale : 0.55);
            const double w_scale = h_world / kDoorCellH;
            bottom = (pos.from_y + pos.to_y) * 0.5 - kDoorFloorMargin * w_scale;
            top = bottom + h_world;
            sprite = link.locked ? "ui/general/house_door_locked.png" : "ui/general/house_door_opening.png";
            if (!link.locked) {
                for (const auto& motion : o.doors) {
                    if (!motion.start || !TextEquals(motion.from, link.from) || !TextEquals(motion.to, link.to)) {
                        continue;
                    }
                    const ULONGLONG open_end = motion.start + kRoomDoorSwingMs;
                    const ULONGLONG close_end = motion.hold_until + kRoomDoorSwingMs;
                    if (now < close_end) {
                        flip_right = motion.dir > 0;
                        if (now < open_end) {
                            frame = static_cast<int>((now - motion.start) * (kDoorFrames - 1) / kRoomDoorSwingMs);
                        } else if (now < motion.hold_until) {
                            frame = kDoorFrames - 1;
                        } else {
                            frame = static_cast<int>((close_end - now) * (kDoorFrames - 1) / kRoomDoorSwingMs);
                        }
                        if (frame < 0) frame = 0;
                        if (frame >= kDoorFrames) frame = kDoorFrames - 1;
                    }
                    break;
                }
            }
            if (!flip_right) {
                left = center - kDoorPostFromLeft * w_scale;
                right = center + kDoorPostFromRight * w_scale;
            } else {
                left = center - kDoorPostFromRight * w_scale;
                right = center + kDoorPostFromLeft * w_scale;
            }
        }

        const float x0 = static_cast<float>(left * kHouseCellPx);
        const float y0 = static_cast<float>(-top * kHouseCellPx);
        const float x1 = static_cast<float>(right * kHouseCellPx);
        const float y1 = static_cast<float>(-bottom * kHouseCellPx);
        if (x1 > x0 && y1 > y0) {
            if (link.kind == kRoomDoor) {
                if (!flip_right) {
                    SwfUiCell(sprite, frame, x0, y0, x1 - x0, y1 - y0, white);
                } else {
                    SwfUiCell(sprite, frame, x1, y0, -(x1 - x0), y1 - y0, white);
                }
            } else {
                const float w_px = x1 - x0;
                const float h_px = y1 - y0;
                const float top_h = w_px * (98.0f / 128.0f);
                const float bot_h = w_px * (94.0f / 128.0f);
                if (h_px <= top_h + bot_h + 2.0f) {
                    SwfUiCell("ui/general/house_ladder.png", 0, x0, y0, w_px, h_px, white);
                } else {
                    SwfUiCell("ui/general/house_ladder_top.png", 0, x0, y0, w_px, top_h + 0.6f, white);
                    SwfUiCell("ui/general/house_ladder_bottom.png", 0, x0, y1 - bot_h - 0.6f, w_px, bot_h + 0.6f, white);
                    const float mid_top = y0 + top_h;
                    const float mid_span = (y1 - bot_h) - mid_top;
                    const float unit = w_px * (76.0f / 128.0f);
                    int count = static_cast<int>(std::lround(mid_span / unit));
                    if (count < 1) count = 1;
                    const float step = mid_span / static_cast<float>(count);
                    for (int k = 0; k < count; ++k) {
                        SwfUiCell("ui/general/house_ladder_tile.png", k & 1, x0, mid_top + k * step - 0.3f,
                                  w_px, step + 0.8f, white);
                    }
                }
            }
        }
    }
}

void DrawHouseConnections() {
    HouseOverview& o = g_overview;
    AcquireSRWLockShared(&o.lock);
    SwfUiUse(kSwfGen, kSwfScreenHouseFrame, kSwfBandBoard);
    OverviewDrawConnectionArt();
    SwfUiDone();
    ReleaseSRWLockShared(&o.lock);
}

void OverviewDrawDoors(const HouseRoom& from, float x0, float x1, float& y, float s) {
    const auto& o = g_overview;
    for (int side = kRoomLeft; side <= kRoomRight; ++side) {
        const HouseRoom* neighbor = nullptr;
        const RoomConnection* door = nullptr;
        for (int i = 0; i < o.connection_room_count; ++i) {
            const auto& candidate = o.connection_rooms[i];
            if (RoomConnectionCandidate(from, candidate, side)) {
                neighbor = &candidate;
                break;
            }
        }
        if (neighbor) {
            const char* left = side == kRoomLeft ? neighbor->key : from.key;
            const char* right = side == kRoomLeft ? from.key : neighbor->key;
            for (const auto& link : o.connections) {
                if (link.kind == kRoomDoor && TextEquals(link.from, left) && TextEquals(link.to, right)) {
                    door = &link;
                    break;
                }
            }
        }
        const float card_h = neighbor ? 96.0f * s : 52.0f * s;
        OverviewSprite("ui/general/house_ui_row.png", 1, 2, 0, x0 - 4.0f * s, y, (x1 - x0) + 8.0f * s, card_h);
        const float hy = y + 16.0f * s;
        GameFontText(x0 + 6.0f * s, hy, 15.0f * s, side == kRoomLeft ? "Left Wall" : "Right Wall", kOverviewInk);
        if (door) {
            const char* state = door->locked ? "Locked" : "Open";
            const float sw = GameFontWidth(state, 13.0f * s);
            if (door->locked) {
                OverviewUiIconDraw(kUiIconKey, x1 - sw - 24.0f * s, hy - 8.0f * s, 15.0f * s, kOverviewRedInk);
            }
            GameFontText(x1 - sw - 6.0f * s, hy, 13.0f * s, state, door->locked ? kOverviewRedInk : kOverviewSoftInk);
        }
        if (!neighbor) {
            GameFontText(x0 + 6.0f * s, y + 36.0f * s, 13.0f * s, "Outside Wall", kOverviewSoftInk);
        } else {
            const float row1 = y + 43.0f * s;
            OverviewPaperButton(x0 + 6.0f * s, row1, s, OverviewRoomName(neighbor->key), kHitConnectionRoom, true,
                                (x1 - x0) - 12.0f * s, 0, neighbor->key, kUiIconAppeal);
            const float row2 = y + 74.0f * s;
            if (door) {
                const float end = OverviewPaperButton(x0 + 6.0f * s, row2, s, door->locked ? "Unlock" : "Lock",
                    door->locked ? kHitUnlockDoor : kHitLockDoor, true, 120.0f * s, 0, neighbor->key, kUiIconKey,
                    96.0f * s);
                OverviewPaperButton(end + 10.0f * s, row2, s, "Remove", kHitRemoveDoor, true, 110.0f * s, 0,
                                    neighbor->key, -1, 86.0f * s);
            } else {
                OverviewPaperButton(x0 + 6.0f * s, row2, s, "Build Door", kHitBuildDoor, true, 150.0f * s, 0,
                                    neighbor->key, kUiIconTools, 124.0f * s);
            }
        }
        y += card_h + 10.0f * s;
    }
}

void OverviewDrawLadders(const HouseRoom& from, float x0, float x1, float y, float s) {
    const auto& o = g_overview;
    int above[8] = {};
    int above_count = 0;
    for (int i = 0; i < o.connection_room_count && above_count < 8; ++i) {
        if (RoomConnectionCandidate(from, o.connection_rooms[i], kRoomAbove)) {
            above[above_count++] = i;
        }
    }
    const float card_h = above_count > 0 ? (32.0f + above_count * 36.0f) * s : 56.0f * s;
    OverviewSprite("ui/general/house_ui_row.png", 1, 2, 0, x0 - 4.0f * s, y, (x1 - x0) + 8.0f * s, card_h);
    GameFontText(x0 + 6.0f * s, y + 16.0f * s, 15.0f * s, "Upstairs", kOverviewInk);
    if (above_count == 0) {
        GameFontText(x0 + 6.0f * s, y + 38.0f * s, 13.0f * s, "No Room Above", kOverviewSoftInk);
        return;
    }
    float ry = y + 44.0f * s;
    for (int a = 0; a < above_count; ++a) {
        const auto& upper = o.connection_rooms[above[a]];
        bool built = false;
        for (const auto& link : o.connections) {
            if (link.kind == kRoomStairs && TextEquals(link.from, from.key) && TextEquals(link.to, upper.key)) {
                built = true;
                break;
            }
        }
        OverviewPaperButton(x0 + 6.0f * s, ry, s, OverviewRoomName(upper.key), kHitConnectionRoom, true,
                            (x1 - x0) - 156.0f * s, 0, upper.key, kUiIconAppeal);
        OverviewPaperButton(x1 - 142.0f * s, ry, s, built ? "Remove" : "Build Ladder",
                            built ? kHitRemoveStairs : kHitBuildStairs, true, 136.0f * s, 0, upper.key,
                            built ? -1 : kUiIconTools, 112.0f * s);
        ry += 35.0f * s;
    }
}

void OverviewDrawConnections(float x0, float x1, float y, float s) {
    const auto& o = g_overview;
    const auto* room = OverviewConnectionRoom(o.room);
    if (!room) {
        OverviewRibbon(x0, y + 18.0f * s, x1 - x0, 38.0f * s);
        OverviewText((x0 + x1) * 0.5f, y + 14.0f * s, 18.0f * s, "Select a room", kOverviewSoftInk, x1 - x0 - 48.0f * s, true);
        return;
    }
    OverviewRibbon(x0, y + 18.0f * s, x1 - x0, 38.0f * s);
    OverviewText((x0 + x1) * 0.5f, y + 14.0f * s, 19.5f * s, OverviewRoomName(room->key), kOverviewInk,
                 x1 - x0 - 54.0f * s, true);
    y += 46.0f * s;
    OverviewDrawDoors(*room, x0, x1, y, s);
    OverviewDrawLadders(*room, x0, x1, y, s);
}

void OverviewDrawRoom(float x0, float x1, float* y, float s, float dt) {
    HouseOverview& o = g_overview;
    const int i = OverviewRoomIndex(o.room);
    if (i < 0) {
        return;
    }
    const OverviewRoom& r = o.rooms[i];
    const float w = x1 - x0;
    const float rib_cy = *y + 18.0f * s;
    const float rib_h = 38.0f * s;
    if (o.editing && TextEquals(o.edit_key, r.key)) {
        OverviewRibbon(x0, rib_cy, w, rib_h, 1.02f);
        char shown[kOverviewRoomNameMax + 2];
        wsprintfA(shown, "%s%s", o.edit_text, (GetTickCount64() / 450) % 2 ? "|" : " ");
        OverviewText((x0 + x1) * 0.5f, rib_cy - 4.0f * s, 18.5f * s, shown, kOverviewInk, w - 62.0f * s, true);
        const char* hint = "Enter to save";
        GameFontText(x1 - GameFontWidth(hint, 11.0f * s) - 4.0f * s, rib_cy + 18.0f * s, 11.0f * s, hint, kOverviewSoftInk);
    } else {
        const bool hov = OverviewHover(x0 + 10.0f * s, rib_cy - rib_h * 0.45f, x1 - 10.0f * s, rib_cy + rib_h * 0.45f);
        const float pop = OverviewHoverTrack(10101u, hov);
        OverviewRibbon(x0, rib_cy, w, rib_h, 1.0f + 0.025f * pop);
        OverviewText((x0 + x1) * 0.5f, rib_cy - 4.0f * s, 19.5f * s, OverviewRoomName(r.key), kOverviewInk,
                     w - 62.0f * s, true);
        if (hov) {
            const char* hint = "Rename";
            GameFontText(x1 - GameFontWidth(hint, 11.0f * s) - 18.0f * s, rib_cy + 14.0f * s, 11.0f * s, hint,
                         kOverviewSoftInk);
        }
        OverviewAddHit(x0 + 10.0f * s, rib_cy - rib_h * 0.45f, x1 - 10.0f * s, rib_cy + rib_h * 0.45f, kHitTitle);
    }

    *y += 42.0f * s;
    const float stat_h = 24.0f * s;
    OverviewSprite("ui/general/house_ui_row.png", 1, 2, 0, x0 - 2.0f * s, *y, w + 4.0f * s, stat_h);
    const int room_icons[4] = {kUiIconComfort, kUiIconStimulation, kUiIconHealth, kUiIconEvolution};
    const int room_vals[4] = {r.comfort, r.stimulation, r.health, r.evolution};
    const char* const room_tips[4] = {
        r.comfort <= 4 ? "Comfort (Low, fights and drama risk)" : "Comfort (Calms fights and helps polycules)",
        r.stimulation >= 10 ? "Stimulation (Academy active, can learn moves)" : "Stimulation (10+ lets cats learn new moves)",
        "Health (Keeps fights safer and heals faster)",
        (r.evolution >= 3 || std::strstr(r.key, "Attic") || std::strstr(r.key, "Basement"))
            ? "Mutation (Cult risk with 3+ cats)" : "Mutation (3+ sparks midnight cat cults)",
    };
    const float col_w = w / 4.0f;
    const float stat_cy = *y + stat_h * 0.5f;
    const float stat_ic = 16.0f * s;
    for (int k = 0; k < 4; ++k) {
        const float cx = x0 + k * col_w + 8.0f * s;
        char num[16];
        wsprintfA(num, "%d", room_vals[k]);
        OverviewUiIconDraw(room_icons[k], cx, stat_cy - stat_ic * 0.5f, stat_ic, kOverviewInk);
        OverviewText(cx + stat_ic + 5.0f * s, stat_cy, 13.5f * s, num, kOverviewInk, col_w - stat_ic - 14.0f * s);
        OverviewAddTip(cx - 4.0f * s, *y, x0 + (k + 1) * col_w - 4.0f * s, *y + stat_h, room_tips[k]);
    }

    *y += 37.0f * s;
    const float cat_ic = 18.0f * s;
    OverviewSocialDraw(kSocialCatFace, x0 + 2.0f * s, *y - cat_ic * 0.5f, cat_ic);
    char counts[48];
    wsprintfA(counts, "%d %s, %d Sleep", r.cats, r.cats == 1 ? "Cat" : "Cats", r.sleepers);
    OverviewText(x0 + cat_ic + 7.0f * s, *y, 13.5f * s, counts, kOverviewInk, 175.0f * s);
    OverviewAddTip(x0, *y - 10.0f * s, x0 + 178.0f * s, *y + 10.0f * s, "Cats here and assigned sleepers");

    if (r.claims > 0) {
        int single_group = 0;
        char claim_txt[48];
        wsprintfA(claim_txt, "%d Groups", r.claims);
        if (r.claims == 1) {
            for (int g = 0; g < o.group_count; ++g) {
                if (o.groups[g].room == i) {
                    wsprintfA(claim_txt, "Group %d", o.groups[g].id);
                    single_group = o.groups[g].id;
                    break;
                }
            }
        }
        const float bw = 152.0f * s;
        OverviewPaperButton(x1 - bw, *y, s, claim_txt, kHitRoomClaims, true, bw, single_group, nullptr, -1, 108.0f * s,
                            false, bw);
    } else {
        const char* unclaimed = "Unclaimed";
        GameFontText(x1 - GameFontWidth(unclaimed, 13.0f * s) - 4.0f * s, *y, 13.0f * s, unclaimed, kOverviewSoftInk);
    }

    *y += 28.0f * s;
    if (!TextEquals(o.check_room, r.key)) {
        lstrcpynA(o.check_room, r.key, sizeof(o.check_room));
        o.check_target = r.automatic;
        o.check_t = r.automatic ? 1.0f : 0.0f;
    } else if (o.check_target != r.automatic) {
        o.check_target = r.automatic;
    }
    const float chk_speed = o.check_target ? 6.5f : 7.0f;
    if (o.check_target && o.check_t < 1.0f) {
        o.check_t = OverviewClamp01(o.check_t + dt * chk_speed);
    } else if (!o.check_target && o.check_t > 0.0f) {
        o.check_t = OverviewClamp01(o.check_t - dt * chk_speed);
    }
    const float bs = 22.0f * s;
    const float by0 = *y - bs * 0.5f;
    const bool chk_hov = OverviewHover(x0, by0 - 2.0f * s, x1, by0 + bs + 2.0f * s);
    const float chk_pop = OverviewHoverTrack(10202u, chk_hov);
    int chk_frame = 0;
    if (o.check_target) {
        if (o.check_t >= 0.99f) chk_frame = chk_hov ? 5 : 4;
        else if (o.check_t < 0.45f) chk_frame = 2;
        else chk_frame = 3;
    } else {
        if (o.check_t <= 0.01f) chk_frame = chk_hov ? 1 : 0;
        else if (o.check_t > 0.55f) chk_frame = 6;
        else chk_frame = 7;
    }
    char pill_lbl[40];
    OverviewRoomRiskTabLabel(r, pill_lbl, sizeof(pill_lbl), true);
    const float psz = 12.0f * s;
    float pill_w = GameFontWidth(pill_lbl, psz) + 18.0f * s;
    if (pill_w < 74.0f * s) pill_w = 74.0f * s;
    if (pill_w > 134.0f * s) pill_w = 134.0f * s;
    const float pill_h = 22.0f * s;
    const float pill_x = x1 - pill_w;
    const float pill_y = *y - pill_h * 0.5f;
    o.rp0 = pill_x;
    o.rp1 = pill_y;
    o.rp2 = pill_x + pill_w;
    o.rp3 = pill_y + pill_h;
    const bool phov = OverviewHover(o.rp0, o.rp1, o.rp2, o.rp3);
    const float ppop = OverviewHoverTrack(10902u, phov);
    const float psc = 1.0f + 0.045f * ppop;
    const float pcx = pill_x + pill_w * 0.5f, pcy = *y;
    const OverlayColor pill_tint = r.risk_count > 0
        ? OverlayColor{1.0f, 0.89f, 0.87f, 1.0f}
        : (r.bonus_bits != 0 ? OverlayColor{0.92f, 0.98f, 0.92f, 1.0f} : kOverviewWhite);
    const OverlayColor pill_col = r.risk_count > 0
        ? kOverviewRedInk : (r.bonus_bits != 0 ? kOverviewGreenInk : kOverviewSoftInk);
    OverviewSprite("ui/general/house_ui_card.png", 3, 1, 2,
                   pcx - pill_w * psc * 0.5f, pcy - pill_h * psc * 0.5f, pill_w * psc, pill_h * psc, pill_tint);
    OverviewText(pcx, pcy, psz * psc, pill_lbl, pill_col, pill_w - 10.0f * s, true);
    OverviewAddHit(o.rp0, o.rp1, o.rp2, o.rp3, kHitRiskTab);

    const float auto_right = pill_x - 8.0f * s;
    const float chk_sz = bs * (1.0f + 0.08f * chk_pop);
    OverviewSprite("ui/general/house_ui_checkbox.png", 8, 1, chk_frame,
                   x0 + (bs - chk_sz) * 0.5f, *y - chk_sz * 0.5f, chk_sz, chk_sz);
    if (IsYardRoomKey(r.key)) {
        OverviewText(x0 + 2.0f * s, *y, 13.0f * s, "Outside 5x5 Yard (Yard Furniture Only)", kOverviewSoftInk,
                     auto_right - (x0 + 2.0f * s));
    } else {
        OverviewText(x0 + bs + 7.0f * s, *y, 13.5f * s, "Auto Assign New Cats", kOverviewInk,
                     auto_right - (x0 + bs + 7.0f * s));
        OverviewAddHit(x0, by0 - 2.0f * s, auto_right, by0 + bs + 2.0f * s, kHitAuto);
    }
    *y += 14.0f * s;
}

void OverviewDrawCat(float x0, float x1, float* y, float s) {
    HouseOverview& o = g_overview;
    const float w = x1 - x0;
    const int c = OverviewCatIndex(o.cat);
    if (c < 0) {
        const float empty_h = 54.0f * s;
        OverviewSprite("ui/general/house_ui_row.png", 1, 2, 0, x0 - 2.0f * s, *y, w + 4.0f * s, empty_h);
        const float mid_y = *y + empty_h * 0.5f;
        const float ic = 20.0f * s;
        const char* prompt = "Select a cat";
        const float pw = GameFontWidth(prompt, 15.0f * s);
        const float sx = (x0 + x1 - (ic + 8.0f * s + pw)) * 0.5f;
        OverviewSocialDraw(kSocialCatFace, sx, mid_y - ic * 0.5f, ic, WithAlpha(kOverviewWhite, 0.55f));
        GameFontText(sx + ic + 8.0f * s, mid_y, 15.0f * s, prompt, kOverviewSoftInk);
        *y += empty_h + 6.0f * s;
        return;
    }
    const OverviewCat& cat = o.cats[c];
    const float card_h = 114.0f * s;
    OverviewSprite("ui/general/house_ui_row.png", 1, 2, 0, x0 - 2.0f * s, *y, w + 4.0f * s, card_h);

    const float port = 44.0f * s;
    const float px = x0 + 4.0f * s;
    const float py = *y + 6.0f * s;
    OverviewSprite("ui/general/house_ui_card.png", 3, 1, 1, px, py, port, port);
    const int cat_group = OverviewGroupIndex(cat.group);
    if (!OverviewLiveHead(cat.id, px + port * 0.5f, py + port * 0.54f, 34.0f * s) &&
        !g_live.heads_on && cat_group >= 0 && o.groups[cat_group].icon) {
        OverviewGroupMark(o.groups[cat_group].icon, px + 11.0f * s, py + 11.0f * s, 22.0f * s);
    }

    const float info_x = px + port + 8.0f * s;
    const float name_y = *y + 17.0f * s;
    float right_edge = x1 - 4.0f * s;
    if (cat.group > 0) {
        char grp_txt[24];
        wsprintfA(grp_txt, "Group %d", cat.group);
        const float gw = GameFontWidth(grp_txt, 12.5f * s);
        const float mk = (cat_group >= 0 && o.groups[cat_group].icon) ? 14.0f * s : 0.0f;
        const float gx = right_edge - gw - (mk > 0.0f ? mk + 4.0f * s : 0.0f);
        const OverlayColor gcol = OverviewGroupColor(cat.group);
        const bool ghov = OverviewHover(gx - 4.0f * s, name_y - 9.0f * s, right_edge + 3.0f * s, name_y + 9.0f * s);
        OverviewHoverTrack(static_cast<unsigned>(20300 + cat.group), ghov);
        if (mk > 0.0f) {
            OverviewGroupMark(o.groups[cat_group].icon, gx, name_y - mk * 0.5f, mk, gcol);
        }
        GameFontText(gx + (mk > 0.0f ? mk + 4.0f * s : 0.0f), name_y, 12.5f * s, grp_txt, gcol);
        OverviewScribbleLine(gx, name_y + 7.5f * s, right_edge, name_y + 7.5f * s, (ghov ? 1.8f : 1.1f) * s, gcol, 603);
        OverviewAddHit(gx - 4.0f * s, name_y - 9.0f * s, right_edge + 3.0f * s, name_y + 9.0f * s, kHitGroup, cat.group);
        right_edge = gx - 8.0f * s;
    }
    OverviewText(info_x, name_y, 18.0f * s, cat.name, kOverviewInk, right_edge - info_x);

    const float r1_y = *y + 39.0f * s;
    const float r2_y = *y + 58.0f * s;
    const float col_mid = info_x + (x1 - info_x) * 0.50f;
    GameFontText(info_x, r1_y, 12.0f * s, "Room", kOverviewSoftInk);
    OverviewText(info_x + 42.0f * s, r1_y, 12.5f * s,
                 cat.room >= 0 ? OverviewRoomName(o.rooms[cat.room].key) : "Held",
                 kOverviewInk, col_mid - info_x - 46.0f * s);
    GameFontText(info_x, r2_y, 12.0f * s, "Sleeps", kOverviewSoftInk);
    OverviewText(info_x + 42.0f * s, r2_y, 12.5f * s,
                 o.sleeps[0] ? OverviewRoomName(o.sleeps) : "Any Room",
                 o.sleeps[0] ? kOverviewInk : kOverviewSoftInk, col_mid - info_x - 46.0f * s);

    const float soc_ic = 17.0f * s;
    const float soc_w = x1 - col_mid - soc_ic - 8.0f * s;
    char rel[56];
    OverviewSocialDraw(kSocialLover, col_mid, r1_y - soc_ic * 0.5f, soc_ic,
                       o.loves[0] ? kOverviewWhite : WithAlpha(kOverviewWhite, 0.42f));
    if (o.loves[0]) {
        wsprintfA(rel, "Loves %s", o.loves);
        OverviewText(col_mid + soc_ic + 4.0f * s, r1_y, 12.5f * s, rel, kOverviewInk, soc_w);
    } else {
        OverviewText(col_mid + soc_ic + 4.0f * s, r1_y, 12.0f * s, "No Lover", kOverviewDimInk, soc_w);
    }
    OverviewSocialDraw(kSocialHater, col_mid, r2_y - soc_ic * 0.5f, soc_ic,
                       o.hates[0] ? kOverviewWhite : WithAlpha(kOverviewWhite, 0.42f));
    if (o.hates[0]) {
        wsprintfA(rel, "Hates %s", o.hates);
        OverviewText(col_mid + soc_ic + 4.0f * s, r2_y, 12.5f * s, rel, kOverviewInk, soc_w);
    } else {
        OverviewText(col_mid + soc_ic + 4.0f * s, r2_y, 12.0f * s, "No Rival", kOverviewDimInk, soc_w);
    }

    const float btn_y = *y + 92.0f * s;
    const int room = OverviewRoomIndex(o.room);
    char assign[64] = "Sleep Here";
    if (room >= 0) {
        wsprintfA(assign, "Sleep in %s", OverviewRoomName(o.room));
    }
    const bool assigned_here = o.sleeps[0] && TextEquals(o.sleeps, o.room);
    const float clear_w = 88.0f * s;
    const float carrier_w = g_carrier_owned ? 108.0f * s : 0.0f;
    const float assign_w = w - clear_w - 16.0f * s - (g_carrier_owned ? carrier_w + 4.0f * s : 0.0f);
    if (g_carrier_owned)
        OverviewPaperButton(x1 - clear_w - carrier_w - 8.0f * s, btn_y, s, g_carrier_cat == cat.id ? "Let Out" : "In Carrier", kHitCarrier,
                            g_carrier_cat == cat.id || CarrierCanHold(cat.id), carrier_w, 0, nullptr, -1, carrier_w, false, carrier_w);
    OverviewPaperButton(x0 + 4.0f * s, btn_y, s, assign, kHitAssign,
                        room >= 0 && !IsYardRoomKey(o.room) && !assigned_here, assign_w, 0, nullptr,
                        kUiIconComfort, assign_w, false, assign_w);
    OverviewPaperButton(x1 - clear_w - 4.0f * s, btn_y, s, "Clear", kHitClear, o.sleeps[0] != 0, clear_w, 0, nullptr,
                        -1, clear_w, false, clear_w);
    *y += card_h + 6.0f * s;

}

void OverviewDrawPager(float x1, float y, float s, int count, int rows) {
    HouseOverview& o = g_overview;
    const int pages = count > 0 ? (count + rows - 1) / rows : 1;
    if (o.page >= pages) {
        o.page = pages - 1;
    }
    if (pages <= 1) {
        return;
    }
    char page[16];
    wsprintfA(page, "%d / %d", o.page + 1, pages);
    const float paw = 20.0f * s;
    const float pw = GameFontWidth(page, 13.0f * s);
    const float rx = x1 - paw;
    const float mid = rx - 6.0f * s - pw * 0.5f;
    const float lx = mid - pw * 0.5f - 6.0f * s - paw;
    GameFontText(mid, y, 13.0f * s, page, kOverviewInk, true);

    const bool can_l = o.page > 0;
    const bool can_r = o.page + 1 < pages;
    const bool hov_l = can_l && OverviewHover(lx - 3.0f * s, y - paw * 0.6f, lx + paw + 3.0f * s, y + paw * 0.6f);
    const bool hov_r = can_r && OverviewHover(rx - 3.0f * s, y - paw * 0.6f, rx + paw + 3.0f * s, y + paw * 0.6f);
    const float pop_l = OverviewHoverTrack(30101u, hov_l);
    const float pop_r = OverviewHoverTrack(30102u, hov_r);
    const bool down_l = hov_l && g_overview.mouse_down;
    const bool down_r = hov_r && g_overview.mouse_down;
    const float sz_l = paw * (down_l ? 0.90f : (1.0f + 0.14f * pop_l));
    const float sz_r = paw * (down_r ? 0.90f : (1.0f + 0.14f * pop_r));
    OverviewSprite("ui/general/house_ui_paw.png", 3, 1, down_l ? 2 : (hov_l ? 1 : 0),
                   lx + (paw - sz_l) * 0.5f, y - sz_l * 0.5f, sz_l, sz_l,
                   can_l ? kOverviewWhite : WithAlpha(kOverviewWhite, 0.35f), false);
    OverviewSprite("ui/general/house_ui_paw.png", 3, 1, down_r ? 2 : (hov_r ? 1 : 0),
                   rx + (paw - sz_r) * 0.5f, y - sz_r * 0.5f, sz_r, sz_r,
                   can_r ? kOverviewWhite : WithAlpha(kOverviewWhite, 0.35f), true);
    if (can_l) OverviewAddHit(lx - 3.0f * s, y - paw * 0.6f, lx + paw + 3.0f * s, y + paw * 0.6f, kHitPrev);
    if (can_r) OverviewAddHit(rx - 3.0f * s, y - paw * 0.6f, rx + paw + 3.0f * s, y + paw * 0.6f, kHitNext);
}

void OverviewDrawRows(float x0, float x1, float y0, float y1, float s) {
    HouseOverview& o = g_overview;
    const int room = OverviewRoomIndex(o.room);
    int count = 0;
    for (int c = 0; c < o.cat_count; ++c) {
        count += OverviewShowsCat(o.cats[c], room) ? 1 : 0;
    }
    o.lx0 = x0;
    o.ly0 = y0;
    o.lx1 = x1;
    o.ly1 = y1;
    const float hdr_y = y0 + 9.0f * s;
    OverviewSocialDraw(kSocialCatFace, x0, hdr_y - 8.0f * s, 16.0f * s);
    GameFontText(x0 + 21.0f * s, hdr_y, 14.5f * s, o.show_groups ? "Members" : "Cats", kOverviewSoftInk);
    OverviewDrawPager(x1, hdr_y, s, count, kOverviewRows);
    if (count == 0) {
        GameFontText((x0 + x1) * 0.5f, y0 + 42.0f * s, 14.0f * s, "No cats here", kOverviewSoftInk, true);
        return;
    }
    const float list_top = y0 + 22.0f * s;
    const float row_h = (y1 - list_top) / kOverviewRows;
    const float port = 42.0f * s;
    const float text_x = x0 + port + 12.0f * s;
    const float stat_w = (x1 - text_x) / kOverviewStats;
    const float stat_ic = 12.5f * s;
    int n = 0;
    for (int c = 0; c < o.cat_count; ++c) {
        const OverviewCat& cat = o.cats[c];
        if (!OverviewShowsCat(cat, room)) {
            continue;
        }
        const int slot = n++ - o.page * kOverviewRows;
        if (slot < 0 || slot >= kOverviewRows) {
            continue;
        }
        const float ry0 = list_top + slot * row_h;
        const float ry1 = ry0 + row_h - 3.0f * s;
        const bool selected = cat.id == o.cat;
        const bool hov = OverviewHover(x0 - 3.0f * s, ry0, x1 + 3.0f * s, ry1);
        OverviewHoverTrack(static_cast<unsigned>(40000 + slot), hov);
        if (selected) {
            OverviewSprite("ui/general/house_ui_row.png", 1, 2, 1, x0 - 3.0f * s, ry0, (x1 - x0) + 6.0f * s,
                           ry1 - ry0, kOverviewWhite);
        } else if (hov) {
            OverviewSprite("ui/general/house_ui_row.png", 1, 2, 1, x0 - 3.0f * s, ry0, (x1 - x0) + 6.0f * s,
                           ry1 - ry0, WithAlpha(kOverviewWhite, 0.72f));
        } else if ((slot & 1) == 0) {
            OverviewSprite("ui/general/house_ui_row.png", 1, 2, 0, x0 - 3.0f * s, ry0, (x1 - x0) + 6.0f * s,
                           ry1 - ry0, WithAlpha(kOverviewWhite, 0.85f));
        }

        const float px = x0 + 3.0f * s;
        const float py = ry0 + (ry1 - ry0 - port) * 0.5f;
        OverviewSprite("ui/general/house_ui_card.png", 3, 1, selected ? 1 : 0, px, py, port, port);
        OverviewLiveHead(cat.id, px + port * 0.5f, py + port * 0.54f, 34.0f * s);

        const float name_y = ry0 + (ry1 - ry0) * 0.19f;
        float name_x = text_x;
        const int row_group = OverviewGroupIndex(cat.group);
        if (row_group >= 0 && o.groups[row_group].icon) {
            OverviewGroupMark(o.groups[row_group].icon, text_x, name_y - 6.5f * s, 13.0f * s,
                              OverviewGroupColor(cat.group));
            name_x += 16.0f * s;
        }
        const bool food_warning = cat.food_risk && !o.show_groups;
        const char* note = food_warning ? "Hunger risk" : !o.show_groups && cat.law_note[0] ? cat.law_note : nullptr;
        const float note_w = note ? GameFontWidth(note, 12.0f * s) + 6.0f * s : 0.0f;
        const float name_room = (o.show_groups ? (x1 - text_x) * 0.56f : x1 - text_x) - (name_x - text_x) - note_w;
        OverviewText(name_x, name_y, 15.0f * s, cat.name, kOverviewInk, name_room);
        if (note) {
            GameFontText(x1 - note_w + 2.0f * s, name_y, 12.0f * s, note,
                         food_warning || cat.law_note_bad ? kOverviewRedInk : kOverviewGreenInk);
        }
        if (o.show_groups) {
            const char* location = cat.room >= 0 ? OverviewRoomName(o.rooms[cat.room].key) : "Held";
            OverviewText(text_x + (x1 - text_x) * 0.58f, name_y, 11.5f * s, location, kOverviewSoftInk,
                         (x1 - text_x) * 0.42f);
        }

        const float stat_y = ry0 + (ry1 - ry0) * 0.48f;
        for (int k = 0; k < kOverviewStats; ++k) {
            const float sx = text_x + k * stat_w;
            char val[12];
            wsprintfA(val, "%d", cat.stats[k]);
            OverviewUiIconDraw(kUiIconStr + k, sx, stat_y - stat_ic * 0.5f, stat_ic, kOverviewInk);
            OverviewText(sx + stat_ic + 2.5f * s, stat_y, 12.0f * s, val, kOverviewInk, stat_w - stat_ic - 3.0f * s);
        }

        const float icon = 17.0f * s;
        const float icon_y = ry0 + (ry1 - ry0) * 0.65f;
        float icon_x = text_x;
        for (int k = 0; k < cat.trait_count; ++k) {
            const OverviewTrait& tr = cat.traits[k];
            if (k > 0 && tr.kind != cat.traits[k - 1].kind) {
                icon_x += 6.0f * s;
            }
            if (icon_x + icon > x1) {
                break;
            }
            const float icon_h = tr.kind == 0 ? (icon * 57.0f / 64.0f) : (icon * 42.0f / 64.0f);
            const float draw_y = tr.kind == 0 ? icon_y : (icon_y + (icon * 57.0f / 64.0f - icon_h) * 0.5f);
            const bool ihov = OverviewHover(icon_x, draw_y, icon_x + icon, draw_y + icon_h);
            const float ipop = ihov ? OverviewHoverTrack(static_cast<unsigned>(60000 + slot * 32 + k), true) : 0.0f;
            if (OverviewLiveIcon(tr.kind == 0 ? 0 : 1, tr.label, icon_x, draw_y, icon, tr.kind == 2, ipop)) {
                OverviewAddTip(icon_x, draw_y, icon_x + icon, draw_y + icon_h, tr.name);
            }
            icon_x += icon + 3.0f * s;
        }
        OverviewAddHit(x0 - 3.0f * s, ry0, x1 + 3.0f * s, ry1, kHitCat, c, cat.id);
    }
}

void OverviewDrawGroupIconPicker(const OverviewGroup& group, float x0, float x1, float y, float s) {
    const float w = x1 - x0;
    OverviewRibbon(x0, y + 18.0f * s, w - 98.0f * s, 36.0f * s);
    OverviewText(x0 + (w - 98.0f * s) * 0.5f, y + 14.0f * s, 18.0f * s, "Tag Icon", kOverviewInk,
                 w - 138.0f * s, true);
    OverviewPaperButton(x1 - 92.0f * s, y + 18.0f * s, s, "Back", kHitGroup, true, 92.0f * s, group.id, nullptr, -1,
                        84.0f * s, false, 92.0f * s);

    const float grid_top = y + 48.0f * s;
    const float cell = w / 5.0f;
    const float tile_h = 54.0f * s;
    for (int slot = 0; slot <= kHouseGroupIconCount; ++slot) {
        const bool clear = slot == kHouseGroupIconCount;
        const int value = clear ? 0 : slot + 1;
        const float left = x0 + (slot % 5) * cell + 5.0f * s;
        const float top = grid_top + (slot / 5) * (tile_h + 6.0f * s);
        const float tw = cell - 10.0f * s;
        const float th = tile_h;
        const bool sel = group.icon == value;
        const bool hov = OverviewHover(left, top, left + tw, top + th);
        const float pop = OverviewHoverTrack(static_cast<unsigned>(70000 + slot), hov);
        const float scale = (hov && g_overview.mouse_down) ? 0.93f : (1.0f + 0.07f * pop + (sel ? 0.03f : 0.0f));
        const float cx = left + tw * 0.5f, cy = top + th * 0.5f;
        OverviewSpriteRot("ui/general/house_ui_card.png", 3, 1, sel ? 1 : 0, cx, cy, tw * scale, th * scale,
                          hov ? 0.025f * pop : 0.0f, kOverviewWhite);
        if (clear) {
            GameFontText(cx, cy, 12.5f * s, "None", sel ? kOverviewInk : kOverviewSoftInk, true);
        } else {
            const float mark = 28.0f * s * (1.0f + 0.06f * pop);
            OverviewGroupMark(value, cx - mark * 0.5f, cy - mark * 0.5f, mark,
                              sel ? OverviewGroupColor(group.id) : kOverviewInk);
        }
        OverviewAddHit(left, top, left + tw, top + th, kHitSetGroupIcon, value);
    }
}

void OverviewDrawGroups(float x0, float x1, float y, float bottom, float s) {
    HouseOverview& o = g_overview;
    const float w = x1 - x0;
    const int selected = OverviewGroupIndex(o.group);
    if (selected >= 0) {
        const OverviewGroup& group = o.groups[selected];
        if (o.picking_icon) {
            OverviewDrawGroupIconPicker(group, x0, x1, y, s);
            return;
        }
        const float rib_cy = y + 18.0f * s;
        OverviewRibbon(x0, rib_cy, w, 38.0f * s);
        char title[32];
        wsprintfA(title, "Group %d", group.id);
        const float tw = GameFontWidth(title, 20.0f * s);
        const float mk = group.icon ? 20.0f * s : 0.0f;
        const float tx = (x0 + x1 - (tw + (mk > 0.0f ? mk + 6.0f * s : 0.0f))) * 0.5f;
        if (group.icon) {
            OverviewGroupMark(group.icon, tx, rib_cy - mk * 0.5f - 4.0f * s, mk, OverviewGroupColor(group.id));
        }
        GameFontText(tx + (mk > 0.0f ? mk + 6.0f * s : 0.0f), rib_cy - 4.0f * s, 19.5f * s, title,
                     OverviewGroupColor(group.id));

        const float act_y = y + 52.0f * s;
        OverviewPaperButton(x0, act_y, s, "Back", kHitGroupList, true, 92.0f * s, 0, nullptr, -1, 82.0f * s);
        OverviewPaperButton(x0 + 98.0f * s, act_y, s, "Tag Icon", kHitOpenGroupIcons, true, 108.0f * s, 0, nullptr,
                            -1, 96.0f * s);
        if (group.room >= 0) {
            OverviewPaperButton(x0 + 212.0f * s, act_y, s, OverviewRoomName(o.rooms[group.room].key), kHitGroupRoom,
                                true, x1 - (x0 + 212.0f * s), group.id, nullptr, kUiIconAppeal);
        } else {
            const char* none = "Unclaimed";
            GameFontText(x1 - GameFontWidth(none, 13.0f * s) - 2.0f * s, act_y, 13.0f * s, none, kOverviewSoftInk);
        }
        OverviewScribbleLine(x0, act_y + 18.0f * s, x1, act_y + 18.0f * s, 1.3f * s, kOverviewSoftInk, 419);
        OverviewDrawRows(x0, x1, act_y + 24.0f * s, bottom, s);
        return;
    }

    const int room = OverviewRoomIndex(o.room);
    const char* heading = o.room_claims && room >= 0 ? OverviewRoomName(o.rooms[room].key) : "Groups";
    OverviewRibbon(x0, y + 18.0f * s, w, 38.0f * s);
    OverviewText((x0 + x1) * 0.5f, y + 14.0f * s, 19.5f * s, heading, kOverviewInk, w - 54.0f * s, true);
    y += 46.0f * s;
    if (o.room_claims) {
        GameFontText(x0 + 2.0f * s, y, 13.5f * s, "Claimed Here", kOverviewSoftInk);
    }
    int count = 0;
    for (int i = 0; i < o.group_count; ++i) {
        count += OverviewShowsGroup(o.groups[i], room) ? 1 : 0;
    }
    OverviewDrawPager(x1, y, s, count, kOverviewGroupRows);
    o.lx0 = x0;
    o.lx1 = x1;
    o.ly0 = y;
    o.ly1 = bottom;
    if (count == 0) {
        GameFontText((x0 + x1) * 0.5f, y + 38.0f * s, 14.5f * s,
                     o.room_claims ? "Unclaimed" : "No groups yet", kOverviewSoftInk, true);
        return;
    }
    y += 16.0f * s;
    const float row_h = 46.0f * s;
    for (int i = 0, n = 0; i < o.group_count; ++i) {
        const OverviewGroup& group = o.groups[i];
        if (!OverviewShowsGroup(group, room)) {
            continue;
        }
        const int slot = n++ - o.page * kOverviewGroupRows;
        if (slot < 0 || slot >= kOverviewGroupRows) {
            continue;
        }
        const float top = y + slot * row_h, end = top + row_h - 3.0f * s, mid = (top + end) * 0.5f;
        const bool hov = OverviewHover(x0 - 3.0f * s, top, x1 + 3.0f * s, end);
        OverviewHoverTrack(static_cast<unsigned>(50000 + slot), hov);
        OverviewSprite("ui/general/house_ui_row.png", 1, 2, hov ? 1 : 0, x0 - 3.0f * s, top, w + 6.0f * s, end - top,
                       hov ? kOverviewWhite : WithAlpha(kOverviewWhite, (slot & 1) ? 0.55f : 0.85f));
        const float box = 30.0f * s;
        OverviewSprite("ui/general/house_ui_card.png", 3, 1, 0, x0 + 4.0f * s, mid - box * 0.5f, box, box);
        if (group.icon) {
            OverviewGroupMark(group.icon, x0 + 10.0f * s, mid - 9.0f * s, 18.0f * s, OverviewGroupColor(group.id));
        } else {
            OverviewSocialDraw(kSocialPawTag, x0 + 10.0f * s, mid - 9.0f * s, 18.0f * s,
                               WithAlpha(kOverviewWhite, 0.65f));
        }
        char label[40];
        wsprintfA(label, "Group %d", group.id);
        OverviewText(x0 + 42.0f * s, mid, 15.5f * s, label, OverviewGroupColor(group.id), 94.0f * s);
        OverviewSocialDraw(kSocialCatFace, x0 + 138.0f * s, mid - 8.0f * s, 16.0f * s);
        wsprintfA(label, "%d", group.members);
        OverviewText(x0 + 158.0f * s, mid, 13.5f * s, label, kOverviewSoftInk, 36.0f * s);
        const char* claim = group.room >= 0 ? OverviewRoomName(o.rooms[group.room].key) : "Unclaimed";
        OverviewText(x0 + 196.0f * s, mid, 13.5f * s, claim, group.room >= 0 ? kOverviewInk : kOverviewSoftInk,
                     x1 - (x0 + 196.0f * s) - 4.0f * s);
        OverviewAddHit(x0 - 3.0f * s, top, x1 + 3.0f * s, end, kHitGroup, group.id);
    }
}

int OverviewDrawWrappedText(float x, float y, float max_w, float line_h, float size, const char* text,
                            OverlayColor color, int max_lines) {
    if (!text || !text[0] || max_w <= 12.0f || max_lines <= 0) return 0;
    const char* p = text;
    int lines = 0;
    while (*p && lines < max_lines) {
        while (*p == ' ') ++p;
        if (!*p) break;
        char line[240] = {};
        int len = 0;
        int last_space_len = -1;
        const char* last_space_p = nullptr;
        const char* cur = p;
        while (*cur && len < static_cast<int>(sizeof(line)) - 4) {
            line[len++] = *cur;
            line[len] = 0;
            if (*cur == ' ') {
                last_space_len = len - 1;
                last_space_p = cur + 1;
            }
            if (GameFontWidth(line, size) > max_w) {
                if (last_space_len > 0) {
                    len = last_space_len;
                    line[len] = 0;
                    cur = last_space_p;
                } else {
                    if (len > 1) --len;
                    line[len] = 0;
                }
                break;
            }
            ++cur;
        }
        while (len > 0 && line[len - 1] == ' ') line[--len] = 0;
        const char* next = cur;
        while (*next == ' ') ++next;
        if (lines == max_lines - 1 && *next) {
            while (len > 1) {
                char probe[244] = {};
                MemoryCopyBytes(probe, line, static_cast<SIZE_T>(len));
                probe[len] = '.'; probe[len + 1] = '.'; probe[len + 2] = 0;
                if (GameFontWidth(probe, size) <= max_w) {
                    lstrcpynA(line, probe, sizeof(line));
                    break;
                }
                --len;
            }
        }
        GameFontText(x, y + lines * line_h, size, line, color);
        ++lines;
        p = next;
    }
    return lines;
}

void OverviewDrawLogFallbackIcon(const NightLogEntry& e, float x, float y, float sz) {
    const char* a = e.anim;
    const bool romance = std::strstr(a, "breed") || std::strstr(a, "Breed") || std::strstr(a, "hump") ||
                         std::strstr(a, "poly") || std::strstr(a, "Poly") || std::strstr(a, "Lover") ||
                         std::strstr(a, "friendship") || std::strstr(a, "birth") || std::strstr(a, "Birth");
    const bool conflict = std::strstr(a, "fight") || std::strstr(a, "Fight") || std::strstr(a, "enraged") ||
                          std::strstr(a, "Cheat") || std::strstr(a, "turf") || std::strstr(a, "Turf") ||
                          std::strstr(a, "rumor") || std::strstr(a, "Rumor") || std::strstr(a, "starv") ||
                          std::strstr(a, "die") || std::strstr(a, "Die") || std::strstr(a, "cannibal");
    const bool mutate = std::strstr(a, "mutat") || std::strstr(a, "Mutat") || std::strstr(a, "Cult") ||
                        std::strstr(a, "cult") || std::strstr(a, "disorder") || std::strstr(a, "Disorder");
    const bool heal = std::strstr(a, "cure") || std::strstr(a, "Cure") || std::strstr(a, "heal") ||
                      std::strstr(a, "Heal");
    const bool learn = std::strstr(a, "learn") || std::strstr(a, "Learn");
    const bool outside = TextEquals(e.room_bg, "outside") || std::strstr(a, "goodbye") || std::strstr(a, "Exile");
    if (romance) OverviewSocialDraw(kSocialLover, x, y, sz);
    else if (conflict) OverviewSocialDraw(kSocialHater, x, y, sz);
    else if (mutate) OverviewUiIconDraw(kUiIconEvolution, x, y, sz, kOverviewInk);
    else if (heal) OverviewUiIconDraw(kUiIconHealth, x, y, sz, kOverviewInk);
    else if (learn) OverviewUiIconDraw(kUiIconStimulation, x, y, sz, kOverviewInk);
    else if (outside) OverviewUiIconDraw(kUiIconAppeal, x, y, sz, kOverviewInk);
    else OverviewUiIconDraw(kUiIconHouseSearch, x, y, sz, kOverviewInk);
}

int OverviewMeasureWrappedLines(float max_w, float size, const char* text, int max_lines) {
    if (!text || !text[0] || max_w <= 12.0f || max_lines <= 0) return 0;
    const char* p = text;
    int lines = 0;
    while (*p && lines < max_lines) {
        while (*p == ' ') ++p;
        if (!*p) break;
        char line[240] = {};
        int len = 0, last_space_len = -1;
        const char* last_space_p = nullptr;
        const char* cur = p;
        while (*cur && len < static_cast<int>(sizeof(line)) - 4) {
            line[len++] = *cur;
            line[len] = 0;
            if (*cur == ' ') { last_space_len = len - 1; last_space_p = cur + 1; }
            if (GameFontWidth(line, size) > max_w) {
                cur = last_space_len > 0 ? last_space_p : cur;
                break;
            }
            ++cur;
        }
        while (*cur == ' ') ++cur;
        ++lines;
        p = cur;
    }
    return lines;
}

constexpr int kOverviewOrderLines = 32;
void OverviewOrderCommit() {
    HouseOverview& o = g_overview;
    if (!o.order_edit) return;
    int value = 0;
    for (int i = 0; i < o.order_len; ++i) value = value * 10 + (o.order_text[i] - '0');
    o.order_vals[o.order_edit - 1] = o.order_len ? value + 1 : 0;
    o.order_edit = 0;
}
void OverviewOrderEditStart(int line) {
    HouseOverview& o = g_overview;
    OverviewOrderCommit();
    if (line < 0 || line >= kOverviewOrderLines) return;
    o.order_edit = line + 1;
    o.order_len = 0;
    o.order_text[0] = 0;
    if (o.order_vals[line] > 0) {
        wsprintfA(o.order_text, "%d", o.order_vals[line] - 1);
        o.order_len = lstrlenA(o.order_text);
    }
}
void OverviewOrderEditKey(UINT message, WPARAM w) {
    auto& o = g_overview;
    if (message != WM_KEYDOWN || !o.show_order || o.order_status) return;
    constexpr int path[] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,26,16,17,18,19,20,21,22,23,24,25,27,28,29,30,31,32};
    if (w == VK_RETURN || w == VK_TAB) {
        int next = 0;
        while (next < kOverviewOrderLines && path[next] != o.order_edit) ++next;
        OverviewOrderEditStart(path[(next + (o.order_edit ? 1 : 0)) % kOverviewOrderLines] - 1);
        return;
    }
    if (w >= VK_NUMPAD0 && w <= VK_NUMPAD9) w = '0' + w - VK_NUMPAD0;
    if (w >= '0' && w <= '9') {
        if (!o.order_edit) OverviewOrderEditStart(0);
        if (o.order_len < 4) {
            o.order_text[o.order_len++] = static_cast<char>(w);
            o.order_text[o.order_len] = 0;
        }
    } else if (w == VK_BACK && o.order_edit && o.order_len) {
        o.order_text[--o.order_len] = 0;
    } else if (w == VK_DELETE && o.order_edit) {
        o.order_len = 0;
        o.order_text[0] = 0;
    }
}

void OverviewDrawOrder(float x, float y, float s) {
    auto& o = g_overview;
    const bool sent = o.order_status != 0;
    const OverlayColor blue = {0.13f,0.26f,0.40f,1.0f};
    const auto rule = WithAlpha(blue,0.57f);
    unsigned seed = 920;
    auto line = [&](float a,float b,float c,float d,float weight=0.85f) {
        OverviewScribbleLine(x+a*s,y+b*s,x+c*s,y+d*s,weight*s,rule,seed++);
    };
    auto label = [&](float a,float b,float size,const char* text,float width,bool center=false) {
        OverviewText(x+a*s,y+b*s,size*s,text,blue,width*s,center);
    };
    auto field = [&](int id,float a,float b,float width,float height) {
        const float l=x+a*s,t=y+b*s,r=l+width*s,base=t+height*s;
        const bool focus = !sent && o.order_edit == id;
        const bool hover = !sent && OverviewHover(l,t,r,base);
        char text[12] = {};
        if (focus) wsprintfA(text,"%s%s",o.order_text,(GetTickCount64()/450)%2 ? "|" : " ");
        else if (o.order_vals[id-1]) wsprintfA(text,"%d",o.order_vals[id-1]-1);
        if (focus || hover)
            OverviewScribbleRect(l+s,t+s,r-s,base-s,(focus?1.6f:0.9f)*s,focus?kOverviewRedInk:blue,1000+id*4);
        OverviewScribbleLine(l,base,r,base,s,focus?kOverviewRedInk:rule,1200+id);
        OverviewText((l+r)/2,(t+base)/2,17*s,text,kOverviewInk,(width-4)*s,true);
        if (!sent) OverviewAddHit(l,t,r,base,kHitOrderLine,id-1);
    };

    OverviewSocialDraw(kSocialCatFace,x,y+3*s,40*s);
    label(52,23,24,"Feline Pickup Order",300);
    line(365,0,365,47);
    label(430,11,11,"DELIVERY",122,true);
    label(430,32,16,"Next morning",126,true);
    line(0,51,500,51,1.8f); line(0,55,500,55);
    label(0,78,14,"Sex",46); field(1,47,63,54,24);
    label(150,78,14,"Preference",95); field(2,247,63,55,24);
    label(350,78,14,"Age",50); field(3,391,63,58,24); label(456,78,13,"days",44);
    label(0,127,14,"Base stats",105);
    const char* stats[] = {"STR","DEX","CON","INT","SPD","CHA","LCK"};
    line(0,141,500,141); line(0,162,500,162);
    for (int i=0;i<7;++i) {
        const float a=i*500.f/7, w=500.f/7;
        line(a,141,a,190); label(a+w/2,151,12,stats[i],w-5,true);
        field(4+i,a,163,w,27);
    }
    line(500,141,500,190);
    label(0,212,16,"Coat & build",214);
    label(252,212,16,"Paired features",240);
    line(0,226,500,226); line(232,202,232,405);
    const char* single[] = {"Colour","Pattern","Body","Head","Tail","Mouth"};
    for (int i=0;i<6;++i) {
        label(4,244+i*29,14,single[i],115);
        field(i==5?26:11+i,124,230+i*29,92,24);
    }
    label(375,243,12,"A",68,true); label(461,243,12,"B",68,true);
    const char* pairs[] = {"Legs","Arms","Eyes","Brows","Ears"};
    for (int i=0;i<5;++i) {
        label(252,273+i*29,14,pairs[i],80);
        field(16+2*i,340,259+i*29,70,24);
        field(17+2*i,426,259+i*29,70,24);
    }
    line(0,416,500,416);
    label(0,434,16,"Training",125);
    label(4,463,14,"Abilities",108); label(4,497,14,"Passives",108);
    for (int i=0;i<4;++i) field(27+i,121+i*96,448,86,26);
    for (int i=0;i<2;++i) field(31+i,121+i*96,482,86,26);
    OverviewSocialDraw(kSocialPawTag,x+422*s,y+482*s,31*s);
    for (int i=0;i<25;++i) line(i*20,527,i*20+10,527);
    char total[48],cash[48];
    wsprintfA(total,"%d coins",o.order_price); wsprintfA(cash,"On hand   %d coins",o.order_coins);
    label(0,550,13,"TOTAL DUE",112);
    OverviewText(x+118*s,y+550*s,20*s,total,!sent && o.order_price>o.order_coins?kOverviewRedInk:kOverviewInk,136*s);
    line(0,567,255,567); label(0,584,13,cash,250);
    if (sent || !MoundOrderReady()) {
        OverviewText(x+383*s,y+563*s,18*s,sent?"Order sent":"Delivery unavailable",
                     sent?kOverviewGreenInk:kOverviewRedInk,214*s,true);
    } else {
        OverviewRibbon(x+284*s,y+563*s,210*s,40*s);
        OverviewText(x+389*s,y+560*s,17*s,"Send order",kOverviewInk,164*s,true);
        OverviewAddHit(x+284*s,y+543*s,x+494*s,y+583*s,kHitOrderSend);
    }
}

void OverviewDrawNightLog(float x0, float x1, float y, float bottom, float s) {
    HouseOverview& o = g_overview;
    const float w = x1 - x0;
    OverviewRibbon(x0, y + 18.0f * s, w, 38.0f * s);
    OverviewText((x0 + x1) * 0.5f, y + 14.0f * s, 19.5f * s, "Last Night", kOverviewInk, w - 54.0f * s, true);
    y += 46.0f * s;

    AcquireSRWLockShared(&g_night_log.lock);
    const int count = g_night_log.count;
    char hdr[64] = {};
    if (count == 0) {
        lstrcpynA(hdr, "Quiet Night", sizeof(hdr));
    } else if (g_escaped_cat.cat_id > 0 && g_escaped_cat.nights_until_return > 0) {
        wsprintfA(hdr, "%d %s, 1 Missing", count, count == 1 ? "Event" : "Events");
    } else {
        wsprintfA(hdr, "%d %s", count, count == 1 ? "Event" : "Events");
    }
    OverviewUiIconDraw(kUiIconHouseSearch, x0 + 1.0f * s, y - 7.5f * s, 15.0f * s, kOverviewInk);
    OverviewText(x0 + 20.0f * s, y, 13.5f * s, hdr, kOverviewSoftInk, 210.0f * s);
    OverviewDrawPager(x1, y, s, count, kOverviewLogRows);
    o.lx0 = x0;
    o.lx1 = x1;
    o.ly0 = y;
    o.ly1 = bottom;

    if (count == 0) {
        const float empty_y = y + 24.0f * s;
        const float empty_h = 84.0f * s;
        OverviewSprite("ui/general/house_ui_row.png", 1, 2, 0, x0 - 2.0f * s, empty_y, w + 4.0f * s, empty_h);
        OverviewSocialDraw(kSocialCatFace, (x0 + x1) * 0.5f - 11.0f * s, empty_y + 12.0f * s, 22.0f * s,
                           WithAlpha(kOverviewWhite, 0.55f));
        GameFontText((x0 + x1) * 0.5f, empty_y + 46.0f * s, 14.5f * s, "Quiet night last night.", kOverviewInk, true);
        GameFontText((x0 + x1) * 0.5f, empty_y + 66.0f * s, 12.0f * s, "Pass a day to see events here.",
                     kOverviewSoftInk, true);
        ReleaseSRWLockShared(&g_night_log.lock);
        return;
    }

    const float list_top = y + 18.0f * s;
    const float row_h = (bottom - list_top) / kOverviewLogRows;
    const float box = 40.0f * s;
    for (int slot = 0; slot < kOverviewLogRows; ++slot) {
        const int idx = o.page * kOverviewLogRows + slot;
        if (idx >= count) break;
        const NightLogEntry& e = g_night_log.entries[idx];
        const float ry0 = list_top + slot * row_h;
        const float ry1 = ry0 + row_h - 4.0f * s;
        const long long primary_cat = e.cat_count > 0 ? e.cat_ids[0] : 0;
        const int cat_idx = primary_cat > 0 ? OverviewCatIndex(primary_cat) : -1;
        const bool clickable = cat_idx >= 0;
        const bool hov = clickable && OverviewHover(x0 - 3.0f * s, ry0, x1 + 3.0f * s, ry1);
        if (clickable) OverviewHoverTrack(static_cast<unsigned>(80000 + slot), hov);

        OverviewSprite("ui/general/house_ui_row.png", 1, 2, hov ? 1 : 0, x0 - 3.0f * s, ry0, w + 6.0f * s, ry1 - ry0,
                       hov ? kOverviewWhite : WithAlpha(kOverviewWhite, (slot & 1) ? 0.68f : 0.90f));

        const float px = x0 + 4.0f * s;
        const float py = ry0 + (ry1 - ry0 - box) * 0.5f;
        OverviewSprite("ui/general/house_ui_card.png", 3, 1, hov ? 1 : 0, px, py, box, box);
        if (clickable) {
            OverviewLiveHead(primary_cat, px + box * 0.5f, py + box * 0.54f, 32.0f * s);
        } else {
            OverviewDrawLogFallbackIcon(e, px + 9.0f * s, py + 9.0f * s, 22.0f * s);
        }

        const float tx = px + box + 8.0f * s;
        const float tw = x1 - tx - 6.0f * s;
        const float sz1 = 12.6f * s, sz2 = 12.0f * s;
        const float lh1 = 14.5f * s, lh2 = 14.0f * s;
        const int max1 = e.after[0] ? 2 : 3;
        const int n1 = e.before[0] ? OverviewMeasureWrappedLines(tw, sz1, e.before, max1) : 0;
        const int max2 = n1 <= 1 ? 2 : 2;
        const int n2 = e.after[0] ? OverviewMeasureWrappedLines(tw, sz2, e.after, max2) : 0;
        const float gap_y = (n1 > 0 && n2 > 0) ? 3.5f * s : 0.0f;
        const float block_h = (n1 > 0 ? (n1 - 1) * lh1 : 0.0f) + (n2 > 0 ? (n2 - 1) * lh2 : 0.0f) +
                              ((n1 > 0 && n2 > 0) ? lh1 : 0.0f) + gap_y;
        const float start_y = (ry0 + ry1) * 0.5f - block_h * 0.5f;
        int used = 0;
        if (e.before[0]) {
            used = OverviewDrawWrappedText(tx, start_y, tw, lh1, sz1, e.before, kOverviewInk, max1);
        }
        if (e.after[0]) {
            const float ay = used > 0 ? (start_y + used * lh1 + gap_y) : start_y;
            OverviewDrawWrappedText(tx, ay, tw, lh2, sz2, e.after, kOverviewSoftInk, max2);
        }

        if (clickable) {
            OverviewAddHit(x0 - 3.0f * s, ry0, x1 + 3.0f * s, ry1, kHitLogCat, cat_idx, primary_cat);
            OverviewAddTip(px, py, px + box, py + box, o.cats[cat_idx].name);
        }
    }
    ReleaseSRWLockShared(&g_night_log.lock);
}

void DrawPickupPaper(int width, int height) {
    auto& o = g_overview;
    const GameView v = GameViewBox(width, height);
    const float s = v.w / 1280.0f;
    o.vx = v.x; o.vy = v.y; o.vw = v.w; o.vh = v.h;
    o.paper_w = 0;
    if (!o.show_order) {
        float x = 0, y = 0;
        if (!OverviewWorldToWindow(o.crate_x, o.crate_y, &x, &y)) return;
        const float w = 23*s, h = 35*s;
        y -= h;
        if (x < v.x || x+w > v.x+v.w || y < v.y || y+h > v.y+v.h) return;
        o.paper_x = x; o.paper_y = y; o.paper_w = w; o.paper_h = h;
        OverviewSprite("ui/general/house_panel.png", 1, 1, 0, x, y, w, h);
        OverviewSocialDraw(kSocialPawTag, x + 5*s, y + 4*s, 13*s);
        for (int i = 0; i < 3; ++i)
            OverviewScribbleLine(x+5*s, y+(20+4*i)*s, x+(i==2?13:18)*s, y+(20+4*i)*s, s, kOverviewInk, 920+i);
        if (OverviewIn(o.mouse_x, o.mouse_y, x, y, x+w, y+h))
            GameFontText(x+w/2, y-10*s, 14*s, "Pickup Order", kOverviewWhite, true);
        return;
    }
    AcquireSRWLockShared(&o.lock);
    o.hit_count = 0;
    const float x = v.x + 350*s, y = v.y + 18*s;
    OverviewSprite("ui/general/house_panel.png", 1, 1, 0, x, y, 580*s, 684*s);
    OverviewDrawOrder(x+40*s, y+39*s, s);
    OverviewSprite("ui/general/house_ui_drawer_tab.png", 1, 1, 0, x+567*s, y+30*s, 42*s, 38*s);
    GameFontText(x+588*s, y+49*s, 18*s, "X", kOverviewInk, true);
    OverviewAddHit(x+567*s, y+30*s, x+609*s, y+68*s, kHitCloseDrawer);
    ReleaseSRWLockShared(&o.lock);
}

void DrawHouseOverview(int width, int height) {
    HouseOverview& o = g_overview;
    const GameView v = GameViewBox(width, height);
    const float s = v.w / 1280.0f;
    auto X = [&](float stage) { return v.x + stage * s; };
    auto Y = [&](float stage) { return v.y + stage * s; };
    o.vx = v.x;
    o.vy = v.y;
    o.vw = v.w;
    o.vh = v.h;

    const ULONGLONG now = GetTickCount64();
    float dt = o.anim_tick ? static_cast<float>(now - o.anim_tick) * 0.001f : 0.016f;
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.05f) dt = 0.05f;
    o.anim_tick = now;

    if (o.open) {
        o.slide_t = OverviewClamp01(o.slide_t + dt / 0.21f);
    } else {
        o.slide_t = OverviewClamp01(o.slide_t - dt / 0.17f);
    }
    o.page_pop_t = OverviewClamp01(o.page_pop_t + dt / 0.14f);
    o.hover_t = OverviewClamp01(o.hover_t + dt / 0.085f);

    const float tab_w = std::floor(kOverviewTabW * kOverviewTabScale * s);
    const float tab_h = std::floor(kOverviewTabH * kOverviewTabScale * s);
    const float base_tx = std::floor(X(o.tab_x));
    const float base_ty = std::floor(Y(o.tab_y));
    const bool tab_hov = OverviewIn(o.mouse_x, o.mouse_y, base_tx, base_ty, base_tx + tab_w, base_ty + tab_h + 6.0f * s);
    if (tab_hov && !o.tab_was_hovered && now - o.last_hover_sfx >= 55) {
        OverviewQueueSfx("Map_Node_Hover");
        o.last_hover_sfx = now;
    }
    o.tab_was_hovered = tab_hov;
    const float tab_goal = (tab_hov || o.open) ? 1.0f : 0.0f;
    o.tab_hover_t += (tab_goal - o.tab_hover_t) * OverviewClamp01(dt * 14.0f);
    const float tab_dip = 5.0f * o.tab_hover_t * s;
    const float tab_rot = tab_hov ? (0.032f * o.tab_hover_t) : (o.open ? -0.015f : 0.0f);

    o.tx0 = base_tx;
    o.ty0 = base_ty;
    o.tx1 = base_tx + tab_w;
    o.ty1 = base_ty + tab_h + tab_dip;
    OverviewSpriteRot("ui/general/radio_tab.png", 1, 1, 0, base_tx + tab_w * 0.5f, base_ty + tab_h * 0.5f + tab_dip,
                      tab_w, tab_h, tab_rot, kOverviewWhite);
    const float tab_ic = 24.0f * s;
    OverviewUiIconDraw(kUiIconHouseSearch, base_tx + (tab_w - tab_ic) * 0.5f, base_ty + tab_h * 0.28f + tab_dip,
                       tab_ic, kOverviewInk);
    GameFontText(base_tx + tab_w * 0.5f, base_ty + tab_h * 0.72f + tab_dip, 15.0f * s, "House", kOverviewInk, true);

    if (!o.open && o.slide_t <= 0.001f) {
        o.hit_count = 0;
        o.cx0 = o.cy0 = o.cx1 = o.cy1 = -1.0f;
        o.rx0 = o.ry0 = o.rx1 = o.ry1 = -1.0f;
        o.rp0 = o.rp1 = o.rp2 = o.rp3 = -1.0f;
        OverviewLiveBegin();
        OverviewLiveEnd();
        return;
    }

    AcquireSRWLockShared(&o.lock);
    o.hit_count = 0;
    o.tip_count = 0;
    o.frame_hover_id = 0;
    o.lx0 = o.lx1 = o.ly0 = o.ly1 = -1.0f;
    o.rx0 = o.ry0 = o.rx1 = o.ry1 = -1.0f;
    o.rp0 = o.rp1 = o.rp2 = o.rp3 = -1.0f;
    OverviewLiveBegin();

    const float ease = OverviewEaseOutCubic(o.slide_t);
    const float slide_stage_x = kOverviewPanelX + (1.0f - ease) * (1280.0f + 56.0f - kOverviewPanelX);
    o.px0 = X(slide_stage_x);
    o.py0 = Y(kOverviewPanelY);
    o.px1 = o.px0 + kOverviewPanelW * s;
    o.py1 = o.py0 + kOverviewPanelH * s;

    OverviewDrawOutlines(s, ease);

    const float close_w = 44.0f * s, close_h = 38.0f * s;
    const float close_x = o.px0 - close_w + 8.0f * s;
    const float close_y = o.py0 + 22.0f * s;
    o.cx0 = close_x;
    o.cy0 = close_y;
    o.cx1 = close_x + close_w;
    o.cy1 = close_y + close_h;
    const bool close_hov = OverviewHover(o.cx0, o.cy0, o.cx1, o.cy1);
    const float close_pop = OverviewHoverTrack(10001u, close_hov);
    const float close_nudge = -3.0f * close_pop * s;
    OverviewSprite("ui/general/house_ui_drawer_tab.png", 1, 1, 0, close_x + close_nudge, close_y, close_w, close_h);
    const float chev_sz = 19.0f * s;
    OverviewUiIconDraw(kUiIconCloseChev, close_x + close_nudge + 9.0f * s, close_y + (close_h - chev_sz) * 0.5f,
                       chev_sz, kOverviewInk, true);
    OverviewAddHit(o.cx0, o.cy0, o.cx1, o.cy1, kHitCloseDrawer);
    OverviewAddTip(o.cx0, o.cy0, o.cx1, o.cy1, "Close");

    OverviewSprite("ui/general/house_panel.png", 1, 1, 0, o.px0, o.py0, o.px1 - o.px0, o.py1 - o.py0, kOverviewWhite);

    const float x0 = X(slide_stage_x + 23.0f);
    const float x1 = X(slide_stage_x + kOverviewPanelW - 23.0f);
    const float tab_y = Y(kOverviewPanelY + 20.0f);
    const float tab_bh = 30.0f * s;
    const float gap = 4.0f * s;
    const float w_rooms = 80.0f * s;
    const float w_groups = 86.0f * s;
    const float w_doors = 82.0f * s;
    const float w_log = (x1 - x0) - w_rooms - w_groups - w_doors - gap * 3.0f;
    OverviewModeTab(x0, tab_y, w_rooms, tab_bh, s, "Rooms", kHitRooms,
                    !o.show_groups && !o.show_connections && !o.show_log && !o.show_order, kUiIconAppeal);
    OverviewModeTab(x0 + w_rooms + gap, tab_y, w_groups, tab_bh, s, "Groups", kHitGroups, o.show_groups, -1,
                    kSocialPawTag);
    const float doors_x = x0 + w_rooms + w_groups + gap * 2.0f;
    OverviewModeTab(doors_x, tab_y, w_doors, tab_bh, s, "Doors", kHitConnections, o.show_connections, kUiIconTools);
    OverviewAddTip(doors_x, tab_y, doors_x + w_doors, tab_y + tab_bh, "Doors & Ladders");
    OverviewModeTab(doors_x + w_doors + gap, tab_y, w_log, tab_bh, s, "Night Log", kHitNightLog, o.show_log,
                    kUiIconHouseSearch);
    const float pop_ease = OverviewEaseOutCubic(o.page_pop_t);
    const float pop_dy = (1.0f - pop_ease) * 8.0f * s;
    const float bottom = Y(kOverviewPanelY + kOverviewPanelH - 20.0f);
    float y = Y(kOverviewPanelY + 56.0f) + pop_dy;
    if (o.bunker_law) {
        const char* door = o.bunker_law == 1 ? "Door Open   Two strays each morning" : "Door Closed   Matchmaker enabled";
        GameFontText((x0 + x1) * 0.5f, y + 7.0f * s, 12.0f * s, door, kOverviewInk, true);
        y += 19.0f * s;
    }
    if (o.core_law == 2) {
        const char* label = o.core_night == 3 ? "1   2   REST   No food tonight"
                          : o.core_night == 2 ? "1   [2]   REST" : "[1]   2   REST";
        GameFontText((x0 + x1) * 0.5f, y + 7.0f * s, 12.0f * s, label, kOverviewGreenInk, true);
        y += 19.0f * s;
    }
    for (const auto& pill : o.law_pills) {
        if (!pill[0]) continue;
        GameFontText((x0 + x1) * 0.5f, y + 7.0f * s, 12.0f * s, pill, kOverviewInk, true);
        y += 19.0f * s;
    }
    if (o.desert_law) {
        char food[96];
        wsprintfA(food, "Needs %d food tonight (est.)   %d available", o.food_need, o.food_available);
        const bool shortage = o.food_need > o.food_available;
        GameFontText((x0 + x1) * 0.5f, y + 7.0f * s, 12.0f * s, food,
                     shortage && o.desert_law == 2 ? kOverviewRedInk : kOverviewInk, true);
        y += 19.0f * s;
    }
    if (o.show_connections) {
        OverviewDrawConnections(x0, x1, y, s);
    } else if (o.show_groups) {
        OverviewDrawGroups(x0, x1, y, bottom, s);
    } else if (o.show_log) {
        OverviewDrawNightLog(x0, x1, y, bottom, s);
    } else {
        OverviewDrawRoom(x0, x1, &y, s, dt);
        OverviewScribbleLine(x0, y, x1, y, 1.2f * s, WithAlpha(kOverviewInk, 0.35f), 409);
        y += 8.0f * s;
        OverviewDrawCat(x0, x1, &y, s);
        OverviewScribbleLine(x0, y, x1, y, 1.2f * s, WithAlpha(kOverviewInk, 0.35f), 419);
        OverviewDrawRows(x0, x1, y + 4.0f * s, bottom, s);
    }

    const bool hov_room_risk = o.rx1 > o.rx0 && OverviewHover(o.rx0, o.ry0, o.rx1, o.ry1);
    const bool hov_pill_risk = o.rp2 > o.rp0 && OverviewHover(o.rp0, o.rp1, o.rp2, o.rp3);
    const int risk_room_idx = OverviewRoomIndex(o.room);
    const bool show_risk_card = risk_room_idx >= 0 && !o.show_groups &&
                                (hov_room_risk || hov_pill_risk || o.risk_pinned);
    if (show_risk_card) {
        o.risk_card_t = OverviewClamp01(o.risk_card_t + dt / 0.09f);
        const OverviewRoom& rr = o.rooms[risk_room_idx];
        struct RiskRow { char text[84]; OverlayColor color; };
        RiskRow rows[14] = {};
        int rrows = 0;
        auto add_row = [&](const char* txt, OverlayColor col) {
            if (rrows < 14 && txt && txt[0]) {
                lstrcpynA(rows[rrows].text, txt, sizeof(rows[rrows].text));
                rows[rrows].color = col;
                ++rrows;
            }
        };
        if (o.moon_law == 2) add_row("No Fights   Bond changes x2", kOverviewGreenInk);
        if (o.moon_law != 2 && (rr.risk_bits & kRiskTurfWar)) add_row("! Turf War  6+ cats and low Comfort", kOverviewRedInk);
        if (rr.risk_bits & kRiskExile) {
            char line[84];
            if (rr.risk_target[0]) wsprintfA(line, "! Exile Risk  %s is hated here", rr.risk_target);
            else lstrcpynA(line, "! Exile Risk  Hated outsider in room", sizeof(line));
            add_row(line, kOverviewRedInk);
        }
        if (rr.risk_bits & kRiskMeltdown) add_row("! Meltdown  3+ cats and negative Comfort", kOverviewRedInk);
        if (rr.risk_bits & kRiskCheating) add_row("! Cheating  Lovers + 3rd cat, Comfort under 5", kOverviewRedInk);
        if (rr.risk_bits & kRiskRivalFight) {
            char line[84];
            if (rr.risk_rival_a[0] && rr.risk_rival_b[0]) wsprintfA(line, "! Fight Risk  %s and %s hate each other", rr.risk_rival_a, rr.risk_rival_b);
            else lstrcpynA(line, "! Fight Risk  Rivals in a low Comfort room", sizeof(line));
            add_row(line, kOverviewRedInk);
        }
        if (rr.risk_bits & kRiskTurfClash) add_row("! Turf Clash  Multiple groups claim this room", kOverviewAmberInk);
        if (rr.risk_bits & kRiskRumorMill) add_row("! Rumor Mill  4+ cats, gossip spreading", kOverviewAmberInk);
        if (rr.risk_bits & kRiskCatCult) add_row("! Cult Risk  3+ cats in dark or Mutation room", kOverviewAmberInk);
        if (rr.risk_bits & kRiskCabinFever) add_row("! Cabin Fever  Empty dull room", kOverviewAmberInk);
        if (rrows == 0) {
            add_row("No risks tonight", kOverviewSoftInk);
        }
        if (rr.bonus_bits & kBonusAcademy) add_row("+ Academy  Stimulation 10+, can learn moves", kOverviewGreenInk);
        if (rr.bonus_bits & kBonusPolycule) add_row("+ Polycule  Cozy room forms polycules", kOverviewGreenInk);
        if (rr.bonus_bits & kBonusMakeUp) add_row("+ Make Up  Cozy room flips rivals to lovers", kOverviewGreenInk);
        if (rr.bonus_bits & kBonusItemGifts) add_row("+ Item Gifts  High Appeal drops trash items", kOverviewGreenInk);

        const float hsz = 13.5f * s;
        const float rsz = 12.0f * s;
        const char* hdr = rr.risk_count > 0 ? "Room Risks" : "Room Status";
        float cw = GameFontWidth(hdr, hsz) + 28.0f * s;
        for (int k = 0; k < rrows; ++k) {
            const float wline = GameFontWidth(rows[k].text, rsz) + 26.0f * s;
            if (wline > cw) cw = wline;
        }
        if (cw < 200.0f * s) cw = 200.0f * s;
        if (cw > 340.0f * s) cw = 340.0f * s;
        const float row_h = 18.0f * s;
        const float ch = 30.0f * s + rrows * row_h + 10.0f * s;

        float bx = 0.0f, by = 0.0f;
        if (hov_pill_risk) {
            bx = o.px1 - 12.0f * s - cw;
            by = o.rp1 - ch - 8.0f * s;
            if (by < o.vy + 10.0f * s) by = o.rp3 + 8.0f * s;
        } else if (o.rx1 > o.rx0) {
            bx = (o.rx0 + o.rx1 - cw) * 0.5f;
            by = o.ry0 - ch - 8.0f * s;
            if (by < o.vy + 10.0f * s) by = o.ry1 + 8.0f * s;
        } else {
            bx = o.px1 - 12.0f * s - cw;
            by = o.py0 + 180.0f * s;
        }
        if (bx + cw > o.vx + o.vw - 10.0f * s) bx = o.vx + o.vw - 10.0f * s - cw;
        if (bx < o.vx + 10.0f * s) bx = o.vx + 10.0f * s;
        if (by + ch > o.vy + o.vh - 10.0f * s) by = o.vy + o.vh - 10.0f * s - ch;
        if (by < o.vy + 10.0f * s) by = o.vy + 10.0f * s;

        const float cs = 0.90f + 0.10f * OverviewEaseOutCubic(o.risk_card_t);
        const float ccx = bx + cw * 0.5f, ccy = by + ch * 0.5f;
        OverviewSprite("ui/general/house_ui_card.png", 3, 1, 2,
                       ccx - cw * cs * 0.5f, ccy - ch * cs * 0.5f, cw * cs, ch * cs, kOverviewWhite);
        const float tx = bx + 13.0f * s;
        const float hy = by + 15.0f * s;
        GameFontText(tx, hy, hsz, hdr, rr.risk_count > 0 ? kOverviewRedInk : kOverviewInk);
        OverviewScribbleLine(tx, hy + 10.0f * s, bx + cw - 13.0f * s, hy + 10.0f * s, 1.0f * s,
                             WithAlpha(kOverviewInk, 0.30f), 919);
        for (int k = 0; k < rrows; ++k) {
            const float ly = by + 35.0f * s + k * row_h;
            OverviewText(tx, ly, rsz, rows[k].text, rows[k].color, cw - 24.0f * s);
        }
    } else {
        o.risk_card_t = 0.0f;
    }

    const OverviewIconTip* active_tip = nullptr;
    for (int i = 0; !show_risk_card && i < o.tip_count; ++i) {
        const OverviewIconTip& tip = o.tips[i];
        if (OverviewHover(tip.x0, tip.y0, tip.x1, tip.y1) && tip.name && tip.name[0]) {
            active_tip = &tip;
            break;
        }
    }
    if (active_tip) {
        if (o.tip_last != active_tip->name) {
            o.tip_last = active_tip->name;
            o.tip_t = 0.0f;
        }
        o.tip_t = OverviewClamp01(o.tip_t + dt / 0.09f);
        const float ts = 0.88f + 0.12f * OverviewEaseOutCubic(o.tip_t);
        const float fsz = 13.5f * s;
        const float tw = GameFontWidth(active_tip->name, fsz) + 20.0f * s;
        const float th = 26.0f * s;
        float bx = (active_tip->x0 + active_tip->x1) * 0.5f - tw * 0.5f;
        if (bx + tw > o.px1 - 6.0f * s) bx = o.px1 - 6.0f * s - tw;
        if (bx < o.vx + 8.0f * s) bx = o.vx + 8.0f * s;
        float by = active_tip->y0 - th - 6.0f * s;
        if (by < o.vy + 8.0f * s) by = active_tip->y1 + 6.0f * s;
        const float cx = bx + tw * 0.5f, cy = by + th * 0.5f;
        OverviewSprite("ui/general/house_ui_card.png", 3, 1, 2, cx - tw * ts * 0.5f, cy - th * ts * 0.5f, tw * ts,
                       th * ts, kOverviewWhite);
        GameFontText(cx, cy, fsz * ts, active_tip->name, kOverviewInk, true);
    } else {
        o.tip_last = nullptr;
        o.tip_t = 0.0f;
    }

    if (o.frame_hover_id != o.hover_id) {
        o.hover_id = o.frame_hover_id;
        o.hover_t = 0.0f;
        if (o.frame_hover_id != 0 && now - o.last_hover_sfx >= 55) {
            OverviewQueueSfx("Map_Node_Hover");
            o.last_hover_sfx = now;
        }
    }

    OverviewLiveEnd();
    ReleaseSRWLockShared(&o.lock);
}
