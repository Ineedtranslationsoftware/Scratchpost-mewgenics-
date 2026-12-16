constexpr std::uint32_t kNpcMapUpdateRva = 0x277A30;
constexpr unsigned char kExpectedNpcMapUpdatePrologue[] = {
    0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41,
};
constexpr std::uint32_t kNpcMapHomeRva = 0x27E540;
constexpr unsigned char kExpectedNpcMapHomePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B,
};
constexpr std::uint32_t kCatMutationsRva = 0xCC300;
constexpr unsigned char kExpectedCatMutationsPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x33,
};
constexpr std::uint32_t kWideSetTextRva = 0x51B80;
constexpr unsigned char kExpectedWideSetTextPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x41,
};
constexpr std::uint32_t kEntityRemoveRva = 0x94EBA0;
constexpr unsigned char kExpectedEntityRemovePrologue[] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x71, 0x18, 0x48, 0x85, 0xF6, 0x0F, 0x84, 0xFC,
};
constexpr std::uint32_t kHolderDropRva = 0x2E89C0;
constexpr unsigned char kExpectedHolderDropPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x01, 0x48, 0x8B, 0xFA,
};
constexpr std::uint32_t kRegisterButtonRva = 0x97C070;
constexpr unsigned char kExpectedRegisterButtonPrologue[] = {
    0x4C, 0x89, 0x4C, 0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55,
};
constexpr std::uint32_t kHousePurseRva = 0x13DA9A0;
constexpr int kHousePurseCoinsOffset = 0xB4;
constexpr int kDrawerMenuPanelOffset = 0x50;
constexpr int kNpcMapPanelOffset = 0x38;
constexpr int kNpcMapPipeOffset = 0x41;
constexpr int kNpcMapCatOffset = 0x48;
constexpr int kNpcMapCatSerialOffset = 0x50;
constexpr int kHouseCatHomeOffset = 0x88;
constexpr int kHouseCatHolderOffset = 0xE8;
constexpr int kCatDataNameOffset = 0x18;
constexpr int kCatDataBaseStatsOffset = 0x6F0;
constexpr int kCatDataDeadOffset = 0x7AC;
constexpr int kCatDataFlagsOffset = 0xBF8;
constexpr int kCatBaseStatCount = 7;
constexpr int kCatBaseStatCap = 7;
constexpr int kMaxJohnCats = 2048;
constexpr std::size_t kDoColourMult = 0x78;
enum NpcWho { kNpcNobody = 0, kNpcJohn, kNpcLeslie, kNpcCatPile };

using NpcMapUpdateFn = void(__fastcall*)(void* drawer);
using NpcMapHomeFn = void(__fastcall*)(void* lambda);
using CatMutationsFn = void*(__fastcall*)(void* cat_data, void* out);
using WideSetTextFn = void*(__fastcall*)(void* wide_string, const wchar_t* text, SIZE_T length);
using EntityRemoveFn = void(__fastcall*)(void* component);
using HolderDropFn = void(__fastcall*)(void* holder, void* cat);
using RegisterButtonFn = void*(__fastcall*)(void* menu_panel, GameString* name, GameString* label, void* function);
NpcMapUpdateFn g_original_npc_map_update = nullptr;
NpcMapHomeFn g_npc_map_home = nullptr;
CatMutationsFn g_cat_mutations = nullptr;
WideSetTextFn g_wide_set_text = nullptr;
EntityRemoveFn g_entity_remove = nullptr;
HolderDropFn g_holder_drop = nullptr;
CatByIdFn g_npc_cat_by_id = nullptr;
RegisterButtonFn g_register_button = nullptr;

struct NpcPerson {
    bool on;
    float x, y;
    unsigned char* clip;
    int slot;
    ULONGLONG tried_tick;
    char name[16];
};

struct NpcPeople {
    NpcPerson john, leslie, catpile;
    int john_cost;
    bool john_once;
    int catpile_bond_min;
    int catpile_friends_min;
    void* drawer;
    void* panel;
    unsigned char* map;
    int attaches;
    bool pipe;
    void* cat;
    std::uint64_t cat_serial;
    bool john_takes, leslie_takes, catpile_takes;
    volatile LONG clicked;
    long long john_cats[kMaxJohnCats];
    int john_count;
    int leslie_cats;
    char save_path[MAX_PATH * 2];
};
NpcPeople g_npc_people = {};
volatile LONG g_logged_npc_people_seen = 0;
volatile LONG g_logged_npc_people_drawer = 0;
volatile LONG g_logged_npc_people_clip = 0;
volatile LONG g_npc_people_logs = 0;
void LeslieOpenShop(void* drawer);
void CatPileOpenOffice(void* drawer);
bool JohnListOwnsClip(const unsigned char* clip);
bool JohnListShown();
void JohnListOpen();
void JohnListClicked(LONG code);
void JohnListFrame(void* panel, unsigned char* map, float units, bool can_show);

void BuildNpcPeopleRules() {
    NpcPeople& p = g_npc_people;
    p.john = {};
    p.leslie = {};
    p.catpile = {};
    p.john_cost = 10;
    p.john_once = false;
    p.catpile_bond_min = 40;
    p.catpile_friends_min = 1;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "npc_john")) {
            p.john.on = TextEquals(rule.passive, "on");
            p.john.x = static_cast<float>(RuleArgInt(rule.args, "x", -1340));
            p.john.y = static_cast<float>(RuleArgInt(rule.args, "y", -40));
            p.john_cost = RuleArgInt(rule.args, "cost", 10);
            p.john_once = RuleArgInt(rule.args, "once", 0) != 0;
        } else if (TextEquals(rule.type, "npc_leslie")) {
            p.leslie.on = TextEquals(rule.passive, "on");
            p.leslie.x = static_cast<float>(RuleArgInt(rule.args, "x", -890));
            p.leslie.y = static_cast<float>(RuleArgInt(rule.args, "y", -110));
        } else if (TextEquals(rule.type, "npc_catpile")) {
            p.catpile.on = TextEquals(rule.passive, "on");
            p.catpile.x = static_cast<float>(RuleArgInt(rule.args, "x", -900));
            p.catpile.y = static_cast<float>(RuleArgInt(rule.args, "y", 145));
            p.catpile_bond_min = RuleArgInt(rule.args, "bond_min", 40);
            p.catpile_friends_min = RuleArgInt(rule.args, "friends_min", 1);
        }
    }
    if (p.john_cost < 0) {
        p.john_cost = 0;
    }
}

bool NpcPeopleOn() {
    return (g_npc_people.john.on || g_npc_people.leslie.on || g_npc_people.catpile.on) &&
           g_original_npc_map_update != nullptr;
}

bool NpcPeoplePath(char* out, int cap) {
    char path[MAX_PATH * 2];
    if (!CardSavePath(path, sizeof(path))) {
        return false;
    }
    const int n = lstrlenA(path);
    const int suffix = lstrlenA(".reat_cards");
    if (n <= suffix || lstrcmpiA(path + n - suffix, ".reat_cards") != 0 || n + 2 >= cap) {
        return false;
    }
    lstrcpyA(path + n - suffix, ".reat_npcs");
    lstrcpynA(out, path, cap);
    return true;
}

void LoadNpcPeople() {
    NpcPeople& p = g_npc_people;
    char path[MAX_PATH * 2];
    if (!NpcPeoplePath(path, sizeof(path)) || lstrcmpiA(path, p.save_path) == 0) {
        return;
    }
    lstrcpyA(p.save_path, path);
    p.john_count = 0;
    p.leslie_cats = 0;
    char* text = ReadCardFile(path);
    for (const char* line = text; line && *line;) {
        const bool john = MemoryEquals(line, "john", 4);
        const bool leslie = MemoryEquals(line, "leslie", 6);
        const char* c = line + (john ? 4 : leslie ? 6 : 0);
        while (*c && *c != '\n') {
            while (*c == ' ' || *c == '\r') ++c;
            if (*c < '0' || *c > '9') {
                break;
            }
            long long v = 0;
            while (*c >= '0' && *c <= '9') v = v * 10 + (*c++ - '0');
            if (john && p.john_count < kMaxJohnCats) {
                p.john_cats[p.john_count++] = v;
            } else if (leslie) {
                p.leslie_cats = static_cast<int>(v);
            }
        }
        while (*c && *c != '\n') ++c;
        line = *c ? c + 1 : c;
    }
    if (text) {
        HeapFree(GetProcessHeap(), 0, text);
    }
}

void SaveNpcPeople() {
    const NpcPeople& p = g_npc_people;
    if (!p.save_path[0]) {
        return;
    }
    const SIZE_T cap = 64 + static_cast<SIZE_T>(p.john_count) * 22;
    char* out = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, cap));
    if (!out) {
        return;
    }
    int used = wsprintfA(out, "leslie %d\njohn", p.leslie_cats);
    for (int i = 0; i < p.john_count; ++i) {
        used += wsprintfA(out + used, " %I64d", p.john_cats[i]);
    }
    used += wsprintfA(out + used, "\n");
    HANDLE file = CreateFileA(p.save_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                              nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, out, static_cast<DWORD>(used), &written, nullptr);
        CloseHandle(file);
    }
    HeapFree(GetProcessHeap(), 0, out);
}

void* NpcCatData(void* cat) {
    void* progress = nullptr;
    void* cats = nullptr;
    std::uint64_t id = 0;
    if (!g_npc_cat_by_id || !cat ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &progress) ||
        !progress || !ReadAt(progress, kProgressCatsOffset, &cats) || !cats ||
        !ReadAt(cat, kHouseCatIdOffset, &id)) {
        return nullptr;
    }
    void* data = g_npc_cat_by_id(cats, id);
    return data && IsWritableAddress(data, kCatDataFlagsOffset + 8) ? data : nullptr;
}

int* HouseCoins() {
    char* purse = nullptr;
    if (!ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kHousePurseRva), &purse) || !purse ||
        !IsWritableAddress(purse + kHousePurseCoinsOffset, sizeof(int))) {
        return nullptr;
    }
    return reinterpret_cast<int*>(purse + kHousePurseCoinsOffset);
}

int* CatBaseStats(void* cat_data) {
    int* stats = reinterpret_cast<int*>(static_cast<char*>(cat_data) + kCatDataBaseStatsOffset);
    for (int i = 0; i < kCatBaseStatCount; ++i) {
        if (stats[i] < 0 || stats[i] > 40) {
            return nullptr;
        }
    }
    return stats;
}

bool JohnHadCat(std::uint64_t id) {
    const NpcPeople& p = g_npc_people;
    for (int i = 0; i < p.john_count; ++i) {
        if (static_cast<std::uint64_t>(p.john_cats[i]) == id) {
            return true;
        }
    }
    return false;
}

int CatMutationCount(void* cat_data) {
    struct {
        unsigned int cap, count;
        void* items;
    } list = {};
    g_cat_mutations(cat_data, &list);
    return static_cast<int>(list.count);
}

void NpcPeopleLookAtCat(void* drawer) {
    NpcPeople& p = g_npc_people;
    char pipe = 0;
    void* cat = nullptr;
    std::uint64_t serial = 0, own = 0;
    ReadAt(drawer, kNpcMapPipeOffset, &pipe);
    ReadAt(drawer, kNpcMapCatOffset, &cat);
    ReadAt(drawer, kNpcMapCatSerialOffset, &serial);
    const bool there = pipe && cat && ReadAt(cat, -8, &own) && own == serial;
    if (!there) {
        p.pipe = false;
        p.cat = nullptr;
        return;
    }
    if (p.pipe && p.cat == cat && p.cat_serial == serial) {
        return;
    }
    p.pipe = true;
    p.cat = cat;
    p.cat_serial = serial;
    p.john_takes = p.leslie_takes = p.catpile_takes = false;
    LoadNpcPeople();
    char* data = static_cast<char*>(NpcCatData(cat));
    if (!data || data[kCatDataDeadOffset]) {
        return;
    }
    std::uint64_t id = 0;
    ReadAt(cat, kHouseCatIdOffset, &id);
    p.john_takes = CatBaseStats(data) && !(p.john_once && JohnHadCat(id));
    p.leslie_takes = CatMutationCount(data) == 0;
    p.catpile_takes = false;
    if (InterlockedIncrement(&g_npc_people_logs) <= 40) {
        char text[128];
        wsprintfA(text, "npc people: a cat is in the pipe (John %d, Leslie %d, Mound %d)", p.john_takes ? 1 : 0,
                  p.leslie_takes ? 1 : 0, p.catpile_takes ? 1 : 0);
        Log(kOwner, text);
    }
}

void NpcMapClose(void* drawer) {
    void* lambda[2] = {nullptr, drawer};
    g_npc_map_home(lambda);
}

enum JohnResult { kJohnDone = 0, kJohnNoCoins, kJohnCant };

int JohnnifyHouseCat(void* house_cat) {
    NpcPeople& p = g_npc_people;
    char* data = static_cast<char*>(NpcCatData(house_cat));
    int* coins = HouseCoins();
    int* stats = data ? CatBaseStats(data) : nullptr;
    std::uint64_t id = 0;
    if (!data || !coins || !stats || data[kCatDataDeadOffset] || !ReadAt(house_cat, kHouseCatIdOffset, &id)) {
        return kJohnCant;
    }
    LoadNpcPeople();
    if (p.john_once && JohnHadCat(id)) {
        return kJohnCant;
    }
    if (*coins < p.john_cost) {
        return kJohnNoCoins;
    }
    for (int round = 0; round < 2; ++round) {
        int open[kCatBaseStatCount];
        int count = 0;
        for (int i = 0; i < kCatBaseStatCount; ++i) {
            if (stats[i] < kCatBaseStatCap) {
                open[count++] = i;
            }
        }
        if (count == 0) {
            break;
        }
        ++stats[open[CardRandom(count)]];
    }
    const char* name = data + kCatDataNameOffset;
    SIZE_T size = 0, cap = 0;
    ReadAt(name, 0x10, &size);
    ReadAt(name, 0x18, &cap);
    const wchar_t* old = cap > 7 ? *reinterpret_cast<const wchar_t* const*>(name)
                                 : reinterpret_cast<const wchar_t*>(name);
    wchar_t next[72] = L"John ";
    if (size <= 60 && old && IsReadableAddress(old, (size + 1) * sizeof(wchar_t))) {
        MemoryCopyBytes(next + 5, old, size * sizeof(wchar_t));
        next[5 + size] = 0;
        g_wide_set_text(data + kCatDataNameOffset, next, 5 + size);
    }
    *coins -= p.john_cost;
    if (!JohnHadCat(id) && p.john_count < kMaxJohnCats) {
        p.john_cats[p.john_count++] = static_cast<long long>(id);
        SaveNpcPeople();
    }
    Log(kOwner, "npc_john: a cat was johnnified");
    return kJohnDone;
}

void JohnTakesCat(void* drawer) {
    NpcPeople& p = g_npc_people;
    if (!p.pipe || !p.cat || !p.john_takes) {
        return;
    }
    if (JohnnifyHouseCat(p.cat) != kJohnDone) {
        return;
    }
    p.cat = nullptr;
    NpcMapClose(drawer);
}

void LeslieTakesCat(void* drawer) {
    NpcPeople& p = g_npc_people;
    if (!p.pipe || !p.cat || !p.leslie_takes) {
        return;
    }
    char* data = static_cast<char*>(NpcCatData(p.cat));
    char* cat = static_cast<char*>(p.cat);
    void* holder = nullptr;
    if (!data || !IsWritableAddress(cat + kHouseCatHomeOffset, 1) ||
        !ReadAt(cat, kHouseCatHolderOffset, &holder) ||
        !IsWritableAddress(static_cast<char*>(drawer) + kNpcMapCatOffset, 16)) {
        return;
    }
    *reinterpret_cast<std::uint64_t*>(data + kCatDataFlagsOffset) |= 1;
    cat[kHouseCatHomeOffset] = 0;
    if (holder) {
        g_holder_drop(holder, cat);
    }
    g_entity_remove(cat);
    *reinterpret_cast<void**>(static_cast<char*>(drawer) + kNpcMapCatOffset) = nullptr;
    *reinterpret_cast<std::uint64_t*>(static_cast<char*>(drawer) + kNpcMapCatSerialOffset) = 0;
    p.pipe = false;
    p.cat = nullptr;
    ++p.leslie_cats;
    SaveNpcPeople();
    Log(kOwner, "npc_leslie: Leslie kept a cat");
    NpcMapClose(drawer);
}

void CatPileTakesCat(void* drawer) {
    NpcPeople& p = g_npc_people;
    if (!p.pipe || !p.cat || !p.catpile_takes) {
        return;
    }
    char* data = static_cast<char*>(NpcCatData(p.cat));
    char* cat = static_cast<char*>(p.cat);
    void* holder = nullptr;
    if (!data || !IsWritableAddress(cat + kHouseCatHomeOffset, 1) ||
        !ReadAt(cat, kHouseCatHolderOffset, &holder) ||
        !IsWritableAddress(static_cast<char*>(drawer) + kNpcMapCatOffset, 16)) {
        return;
    }
    *reinterpret_cast<std::uint64_t*>(data + kCatDataFlagsOffset) |= 1;
    cat[kHouseCatHomeOffset] = 0;
    if (holder) {
        g_holder_drop(holder, cat);
    }
    g_entity_remove(cat);
    *reinterpret_cast<void**>(static_cast<char*>(drawer) + kNpcMapCatOffset) = nullptr;
    *reinterpret_cast<std::uint64_t*>(static_cast<char*>(drawer) + kNpcMapCatSerialOffset) = 0;
    p.pipe = false;
    p.cat = nullptr;
    NpcMapClose(drawer);
}

struct NpcClick {
    virtual NpcClick* Copy(void* where) const {
        MemoryCopyBytes(where, this, sizeof(NpcClick));
        return static_cast<NpcClick*>(where);
    }
    virtual NpcClick* Move(void* where) {
        MemoryCopyBytes(where, this, sizeof(NpcClick));
        return static_cast<NpcClick*>(where);
    }
    virtual void Call() { InterlockedExchange(&g_npc_people.clicked, who); }
    virtual const void* TargetType() const { return nullptr; }
    virtual void DeleteThis(bool) {}
    virtual const void* Get() const { return nullptr; }
    LONG who = kNpcNobody;
};

struct GameFunction {
    void* storage[7];
    void* callable;
};

bool NpcPeopleOwnsClip(const unsigned char* clip) {
    const NpcPeople& p = g_npc_people;
    return clip && (clip == p.john.clip || clip == p.leslie.clip || clip == p.catpile.clip || JohnListOwnsClip(clip));
}

bool NpcPersonInMap(const NpcPerson& n, const unsigned char* map) {
    if (!n.clip) {
        return false;
    }
    unsigned char* const* slots = ClipChildren(map);
    return n.slot >= 0 && n.slot < ClipChildCount(map) && slots &&
           IsReadableAddress(slots + n.slot, sizeof(void*)) && slots[n.slot] == n.clip;
}

void NpcPersonEnsure(NpcPerson& n, LONG who, const char* symbol, const char* label, const char* stem,
                     void* panel, unsigned char* map) {
    NpcPeople& p = g_npc_people;
    if (!n.on || NpcPersonInMap(n, map)) {
        return;
    }
    n.clip = nullptr;
    const ULONGLONG now = GetTickCount64();
    if (now - n.tried_tick < 2000) {
        return;
    }
    n.tried_tick = now;
    void* menu_panel = nullptr;
    unsigned char* const* slots = ClipChildren(map);
    unsigned char* home = ClipChildCount(map) > kNpcHomeSlot && slots &&
                                  IsReadableAddress(slots, (kNpcHomeSlot + 1) * sizeof(void*))
                              ? slots[kNpcHomeSlot]
                              : nullptr;
    GameString symbol_name;
    if (!home || !IsReadableAddress(home, kDoMinSize) || !ReadAt(panel, kDrawerMenuPanelOffset, &menu_panel) ||
        !menu_panel || !InitGameString(&symbol_name, symbol)) {
        return;
    }
    auto create = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva);
    unsigned char* clip = create(nullptr, &symbol_name);
    if (!clip || !IsWritableAddress(clip, kClipFrame + 4)) {
        LogOnce(&g_logged_npc_people_clip, kOwner,
                "npc people: an NPC clip was not found (is reatHouseNpcs.swf in swflist?)");
        return;
    }
    reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(clip, home);
    wsprintfA(n.name, "reat%s%d", stem, p.attaches);
    p.attaches = (p.attaches + 1) % 10000;
    *reinterpret_cast<const char**>(clip + kDoName) = n.name;
    n.slot = ClipChildCount(map);
    reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(map, clip, false);
    n.clip = clip;
    GameString name, text_key;
    if (!InitGameString(&name, n.name) || !InitGameString(&text_key, label)) {
        return;
    }
    GameFunction function = {};
    NpcClick click;
    click.who = who;
    MemoryCopyBytes(&function, &click, sizeof(click));
    function.callable = &function;
    g_register_button(menu_panel, &name, &text_key, &function);
    char text[120];
    wsprintfA(text, "npc people: %s is in the NPC map (clip %s, slot %d)", symbol, n.name, n.slot);
    Log(kOwner, text);
}

void NpcPersonPlace(const NpcPerson& n, const unsigned char* map, float units, bool takes, bool shown) {
    const NpcPeople& p = g_npc_people;
    if (!n.clip || !IsWritableAddress(n.clip + kDoMatrix, 0x28)) {
        return;
    }
    const float* map_matrix = reinterpret_cast<const float*>(map + kDoMatrix);
    float* m = reinterpret_cast<float*>(n.clip + kDoMatrix);
    m[0] = 1.0f;
    m[1] = 1.0f;
    m[2] = 0.0f;
    m[3] = 0.0f;
    m[4] = n.x * units - map_matrix[4] + (shown ? 0.0f : kNpcMapAway * units);
    m[5] = n.y * units - map_matrix[5];
    n.clip[kDoFlags] |= kDoVisible;
    reinterpret_cast<float*>(n.clip + kDoColourMult)[3] = p.pipe && !takes ? 0.4f : 1.0f;
}

void NpcPeopleFrame(void* panel, void* renderer) {
    NpcPeople& p = g_npc_people;
    if (!NpcPeopleOn() || !g_setting_enable_wip || !g_setting_house_extra_npcs) {
        return;
    }
    unsigned char* root = nullptr;
    if (!ReadAt(renderer, static_cast<int>(kRendererClip), &root) || !root ||
        !IsReadableAddress(root + kClipSlotCap, 0x10) || ClipChildCount(root) <= kNpcMapSlot) {
        return;
    }
    unsigned char* const* root_slots = ClipChildren(root);
    unsigned char* map = root_slots && IsReadableAddress(root_slots, (kNpcMapSlot + 1) * sizeof(void*))
                             ? root_slots[kNpcMapSlot]
                             : nullptr;
    if (!map || !IsReadableAddress(map, kClipSlots + 0x20)) {
        return;
    }
    const float map_x = reinterpret_cast<const float*>(map + kDoMatrix)[4];
    float units = 0.0f;
    if (map_x > kNpcMapX - 2.0f && map_x < kNpcMapX + 2.0f) {
        units = 1.0f;
    } else if (map_x > (kNpcMapX - 2.0f) * 20.0f && map_x < (kNpcMapX + 2.0f) * 20.0f) {
        units = 20.0f;
    } else {
        return;
    }
    if (p.panel != panel || p.map != map) {
        if (p.panel && InterlockedIncrement(&g_npc_people_logs) <= 40) {
            Log(kOwner, p.panel != panel ? "npc people: another NPC panel; the clips go in again"
                                         : "npc people: the panel has a new map clip; the clips go in again");
        }
        p.panel = panel;
        p.map = map;
        p.john.clip = p.leslie.clip = p.catpile.clip = nullptr;
    } else if (((p.john.on && p.john.clip && !NpcPersonInMap(p.john, map)) ||
                (p.leslie.on && p.leslie.clip && !NpcPersonInMap(p.leslie, map)) ||
                (p.catpile.on && p.catpile.clip && !NpcPersonInMap(p.catpile, map))) &&
               InterlockedIncrement(&g_npc_people_logs) <= 40) {
        Log(kOwner, "npc people: a clip is no longer in the map's list; it goes in again");
    }
    NpcPersonEnsure(p.john, kNpcJohn, "REATNpcJohn", "NPC_REAT_JOHN", "john", panel, map);
    NpcPersonEnsure(p.leslie, kNpcLeslie, "REATNpcLeslie", "NPC_REAT_LESLIE", "leslie", panel, map);
    NpcPersonEnsure(p.catpile, kNpcCatPile, "REATNpcCatPile", "NPC_REAT_MOUND", "pile", panel, map);
    LogOnce(&g_logged_npc_people_seen, kOwner, "npc people: the NPC clips are placed every update");
    void* drawer = p.drawer;
    void* drawer_panel = nullptr;
    const bool drawer_ok = drawer && ReadAt(drawer, kNpcMapPanelOffset, &drawer_panel) && drawer_panel == panel;
    if (drawer_ok) {
        NpcPeopleLookAtCat(drawer);
    } else {
        p.pipe = false;
        p.cat = nullptr;
        LogOnce(&g_logged_npc_people_drawer, kOwner, "npc people: no NPC map drawer for this panel yet");
    }
    JohnListFrame(panel, map, units, g_npc_tabs.page == 1 && NpcMapOpen() && !p.pipe);
    const bool spots = g_npc_tabs.page == 1 && !JohnListShown();
    NpcPersonPlace(p.john, map, units, p.john_takes, spots);
    NpcPersonPlace(p.leslie, map, units, p.leslie_takes, spots);
    NpcPersonPlace(p.catpile, map, units, p.catpile_takes, spots);
    const LONG clicked = InterlockedExchange(&p.clicked, kNpcNobody);
    if (clicked == kNpcNobody) {
        return;
    }
    if (InterlockedIncrement(&g_npc_people_logs) <= 40) {
        const int* coins = HouseCoins();
        char text[200];
        wsprintfA(text, "npc people: click %d on %s (page %d, map open %d, drawer %d, cat in pipe %d, takes it %d, coins %d)",
                  static_cast<int>(clicked),
                  clicked == kNpcJohn ? "John" : clicked == kNpcLeslie ? "Leslie" : clicked == kNpcCatPile ? "Mound" : "John's list",
                  g_npc_tabs.page + 1, NpcMapOpen() ? 1 : 0, drawer_ok ? 1 : 0, p.pipe ? 1 : 0,
                  (clicked == kNpcJohn ? p.john_takes : clicked == kNpcLeslie ? p.leslie_takes : p.catpile_takes) ? 1 : 0,
                  coins ? *coins : -1);
        Log(kOwner, text);
    }
    if (!drawer_ok || !NpcMapOpen() || g_npc_tabs.page != 1) {
        return;
    }
    if (clicked >= 100) {
        JohnListClicked(clicked);
    } else if (clicked == kNpcJohn && p.john.on) {
        if (p.pipe) {
            JohnTakesCat(drawer);
        } else {
            JohnListOpen();
        }
    } else if (clicked == kNpcLeslie && p.leslie.on) {
        if (p.pipe) {
            LeslieTakesCat(drawer);
        } else {
            LeslieOpenShop(drawer);
        }
    } else if (clicked == kNpcCatPile && p.catpile.on) {
        if (p.pipe) {
            CatPileTakesCat(drawer);
        } else {
            CatPileOpenOffice(drawer);
        }
    }
}

void __fastcall Hook_NpcMapUpdate(void* drawer) {
    NpcMapUpdateFn original = g_original_npc_map_update;
    if (!original) {
        return;
    }
    original(drawer);
    if (g_setting_enable_wip && drawer) {
        g_npc_people.drawer = drawer;
    }
}

void InstallNpcPeopleHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    NpcPeople& p = g_npc_people;
    if (!p.john.on && !p.leslie.on && !p.catpile.on) {
        return;
    }
    if (!g_setting_enable_wip) {
        Log(kOwner, "enable_wip=0: npc_john / npc_leslie off");
        return;
    }
    if (!g_original_drawer_update) {
        Log(kOwner, "npc_john / npc_leslie need npc_tabs on; off");
        return;
    }
    const struct {
        std::uint32_t rva;
        const unsigned char* bytes;
        SIZE_T count;
    } needs[] = {
        {kNpcMapHomeRva, kExpectedNpcMapHomePrologue, 16},     {kCatMutationsRva, kExpectedCatMutationsPrologue, 16},
        {kWideSetTextRva, kExpectedWideSetTextPrologue, 16},   {kEntityRemoveRva, kExpectedEntityRemovePrologue, 16},
        {kHolderDropRva, kExpectedHolderDropPrologue, 16},     {kCatByIdRva, kExpectedCatByIdPrologue, 16},
        {kRegisterButtonRva, kExpectedRegisterButtonPrologue, 16},
        {kCreateClipRva, kExpectedCreateClipPrologue, sizeof(kExpectedCreateClipPrologue)},
        {kAddChildRva, kExpectedAddChildPrologue, sizeof(kExpectedAddChildPrologue)},
        {kCopyPlacementRva, kExpectedCopyPlacementPrologue, sizeof(kExpectedCopyPlacementPrologue)},
        {kNpcMapUpdateRva, kExpectedNpcMapUpdatePrologue, 16},
    };
    for (const auto& need : needs) {
        if (!PrologueMatches(game_base, need.rva, need.bytes, need.count) &&
            !IsMewjectorHookEntry(game_base, need.rva)) {
            char text[96];
            wsprintfA(text, "NPC map bytes did not match at 0x%X; npc_john / npc_leslie off", need.rva);
            Log(kOwner, text);
            return;
        }
    }
    g_npc_map_home = reinterpret_cast<NpcMapHomeFn>(game_base + kNpcMapHomeRva);
    g_cat_mutations = reinterpret_cast<CatMutationsFn>(game_base + kCatMutationsRva);
    g_wide_set_text = reinterpret_cast<WideSetTextFn>(game_base + kWideSetTextRva);
    g_entity_remove = reinterpret_cast<EntityRemoveFn>(game_base + kEntityRemoveRva);
    g_holder_drop = reinterpret_cast<HolderDropFn>(game_base + kHolderDropRva);
    g_npc_cat_by_id = reinterpret_cast<CatByIdFn>(game_base + kCatByIdRva);
    g_register_button = reinterpret_cast<RegisterButtonFn>(game_base + kRegisterButtonRva);
    void* original = nullptr;
    if (api.install_hook(kNpcMapUpdateRva, 0, reinterpret_cast<void*>(&Hook_NpcMapUpdate), &original, 30,
                         kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_npc_map_update = reinterpret_cast<NpcMapUpdateFn>(original);
        char text[140];
        wsprintfA(text, "enable_wip=1: installed npc people (John %s, Leslie %s, Mound %s)", p.john.on ? "on" : "off",
                  p.leslie.on ? "on" : "off", p.catpile.on ? "on" : "off");
        Log(kOwner, text);
    } else {
        Log(kOwner, "failed to install the NPC map hook; npc_john / npc_leslie off");
    }
}
