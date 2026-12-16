constexpr SIZE_T kButtonTextOffset = 0x1B8;
constexpr std::uint32_t kClipFindRva = 0x9BC360;
constexpr unsigned char kExpectedClipFindPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41,
};
constexpr std::uint32_t kTextFieldSetRva = 0x9B0660;
constexpr unsigned char kExpectedTextFieldSetPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x57,
};
constexpr int kHouseCatComponentType = 0x44A;
constexpr int kJohnListRows = 10;
constexpr int kMaxJohnListCats = 256;
constexpr ULONGLONG kJohnListNoteMs = 2500;
enum JohnListClick { kJohnRowFirst = 100, kJohnPrev = 120, kJohnNext, kJohnBack };

using ClipFindFn = unsigned char*(__fastcall*)(void* clip, GameString* name, char deep);
using TextFieldSetFn = void(__fastcall*)(void* field, void* wide_text, char force, char markup);
ClipFindFn g_clip_find = nullptr;
TextFieldSetFn g_text_field_set = nullptr;

struct GameWide {
    wchar_t inline_or_ptr[8];
    SIZE_T size;
    SIZE_T capacity;
};

struct JohnList {
    bool open;
    unsigned char* clip;
    int slot;
    ULONGLONG tried_tick;
    bool wired;
    unsigned char* rows[kJohnListRows];
    float row_x[kJohnListRows];
    unsigned char* labels[kJohnListRows];
    unsigned char* buttons[kJohnListRows];
    unsigned char* head;
    unsigned char* page_text;
    char names[kJohnListRows + 3][16];
    void* cats[kMaxJohnListCats];
    int cat_count;
    int page;
    bool refill;
    ULONGLONG fill_tick;
    const wchar_t* note;
    ULONGLONG note_tick;
};
JohnList g_john_list = {};
volatile LONG g_logged_john_list = 0;

bool JohnListOwnsClip(const unsigned char* clip) {
    return clip && clip == g_john_list.clip;
}

bool JohnListShown() {
    return g_john_list.open && g_john_list.wired;
}

void JohnListOpen() {
    JohnList& l = g_john_list;
    if (!l.wired) {
        Log(kOwner, "npc_john: his list page is not ready; the click does nothing");
        return;
    }
    l.open = true;
    l.page = 0;
    l.refill = true;
    l.note = nullptr;
}

void JohnListClose() {
    g_john_list.open = false;
}

unsigned char* JohnListFind(unsigned char* clip, const char* name) {
    GameString text;
    if (!clip || !InitGameString(&text, name)) {
        return nullptr;
    }
    return g_clip_find(clip, &text, 0);
}

void JohnListSetText(unsigned char* field, const wchar_t* text) {
    if (!field || !IsWritableAddress(field, 0x270)) {
        return;
    }
    SIZE_T length = 0;
    while (text[length]) ++length;
    GameWide wide = {};
    wide.capacity = 7;
    g_wide_set_text(&wide, text, length);
    g_text_field_set(field, &wide, 0, 1);
}

void JohnListEnsure(void* panel, unsigned char* map) {
    JohnList& l = g_john_list;
    NpcPeople& p = g_npc_people;
    unsigned char* const* slots = ClipChildren(map);
    const bool here = l.clip && l.slot >= 0 && l.slot < ClipChildCount(map) && slots &&
                      IsReadableAddress(slots + l.slot, sizeof(void*)) && slots[l.slot] == l.clip;
    if (!here) {
        l.clip = nullptr;
        l.wired = false;
        const ULONGLONG now = GetTickCount64();
        if (now - l.tried_tick < 2000) {
            return;
        }
        l.tried_tick = now;
        unsigned char* home = ClipChildCount(map) > kNpcHomeSlot && slots &&
                                      IsReadableAddress(slots, (kNpcHomeSlot + 1) * sizeof(void*))
                                  ? slots[kNpcHomeSlot]
                                  : nullptr;
        GameString symbol;
        if (!home || !IsReadableAddress(home, kDoMinSize) || !InitGameString(&symbol, "REATJohnList")) {
            return;
        }
        unsigned char* clip = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol);
        if (!clip || !IsWritableAddress(clip, kClipFrame + 4)) {
            LogOnce(&g_logged_npc_people_clip, kOwner,
                    "npc people: an NPC clip was not found (is reatHouseNpcs.swf in swflist?)");
            return;
        }
        reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(clip, home);
        *reinterpret_cast<const char**>(clip + kDoName) = "reatjohnlist";
        l.slot = ClipChildCount(map);
        reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(map, clip, false);
        l.clip = clip;
    }
    if (l.wired) {
        return;
    }
    void* menu_panel = nullptr;
    if (!ReadAt(panel, kDrawerMenuPanelOffset, &menu_panel) || !menu_panel) {
        return;
    }
    unsigned char* found[kJohnListRows + 3];
    for (int i = 0; i < kJohnListRows; ++i) {
        char name[16];
        wsprintfA(name, "reatjohnrow%d", i);
        found[i] = JohnListFind(l.clip, name);
        l.labels[i] = JohnListFind(found[i], "label");
        if (!found[i] || !l.labels[i] || !IsWritableAddress(found[i] + kDoMatrix, 6 * sizeof(float))) {
            return;
        }
    }
    found[kJohnListRows] = JohnListFind(l.clip, "reatjohnprev");
    found[kJohnListRows + 1] = JohnListFind(l.clip, "reatjohnnext");
    found[kJohnListRows + 2] = JohnListFind(l.clip, "reatjohnback");
    l.head = JohnListFind(l.clip, "reatjohnhead");
    l.page_text = JohnListFind(l.clip, "reatjohnpage");
    if (!found[kJohnListRows] || !found[kJohnListRows + 1] || !found[kJohnListRows + 2] || !l.head ||
        !l.page_text) {
        return;
    }
    const int number = p.attaches;
    p.attaches = (p.attaches + 1) % 10000;
    for (int i = 0; i < kJohnListRows + 3; ++i) {
        wsprintfA(l.names[i], "rj%d_%d", number, i);
        *reinterpret_cast<const char**>(found[i] + kDoName) = l.names[i];
        if (i < kJohnListRows) {
            l.rows[i] = found[i];
            l.row_x[i] = reinterpret_cast<const float*>(found[i] + kDoMatrix)[4];
        }
        GameString name, text_key;
        if (!InitGameString(&name, l.names[i]) || !InitGameString(&text_key, "NPC_REAT_JOHN")) {
            return;
        }
        GameFunction function = {};
        NpcClick click;
        click.who = i < kJohnListRows ? kJohnRowFirst + i : kJohnPrev + (i - kJohnListRows);
        MemoryCopyBytes(&function, &click, sizeof(click));
        function.callable = &function;
        void* button = g_register_button(menu_panel, &name, &text_key, &function);
        if (i < kJohnListRows) {
            l.buttons[i] = static_cast<unsigned char*>(button);
        }
    }
    l.wired = true;
    l.refill = true;
    LogOnce(&g_logged_john_list, kOwner, "npc_john: his list page is in the NPC map");
}

const wchar_t* JohnCatName(void* house_cat, SIZE_T* length) {
    const char* data = static_cast<const char*>(NpcCatData(house_cat));
    SIZE_T size = 0, cap = 0;
    if (!data || !ReadAt(data + kCatDataNameOffset, 0x10, &size) || !ReadAt(data + kCatDataNameOffset, 0x18, &cap) ||
        size > 60) {
        return nullptr;
    }
    const wchar_t* text = cap > 7 ? *reinterpret_cast<const wchar_t* const*>(data + kCatDataNameOffset)
                                  : reinterpret_cast<const wchar_t*>(data + kCatDataNameOffset);
    if (!text || !IsReadableAddress(text, (size + 1) * sizeof(wchar_t))) {
        return nullptr;
    }
    *length = size;
    return text;
}

void JohnListGather(void* panel) {
    JohnList& l = g_john_list;
    static const wchar_t* names[kMaxJohnListCats];
    l.cat_count = 0;
    void* entity = nullptr;
    void* scene = nullptr;
    void* const* items = nullptr;
    int count = 0;
    if (!ReadAt(panel, 0x18, &entity) || !entity || !ReadAt(entity, 0x08, &scene) || !scene ||
        !ComponentList(scene, kHouseCatComponentType, &items, &count)) {
        return;
    }
    for (int i = 0; i < count && l.cat_count < kMaxJohnListCats; ++i) {
        char* cat = static_cast<char*>(items[i]);
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] != 0 ||
            !cat[kHouseCatHomeOffset]) {
            continue;
        }
        const char* data = static_cast<const char*>(NpcCatData(cat));
        SIZE_T length = 0;
        const wchar_t* name = data && !data[kCatDataDeadOffset] ? JohnCatName(cat, &length) : nullptr;
        if (!name) {
            continue;
        }
        int at = l.cat_count++;
        for (; at > 0 && lstrcmpiW(names[at - 1], name) > 0; --at) {
            names[at] = names[at - 1];
            l.cats[at] = l.cats[at - 1];
        }
        names[at] = name;
        l.cats[at] = cat;
    }
}

void JohnListFill(void* panel, float units) {
    JohnList& l = g_john_list;
    const NpcPeople& p = g_npc_people;
    JohnListGather(panel);
    const int pages = l.cat_count > 0 ? (l.cat_count + kJohnListRows - 1) / kJohnListRows : 1;
    if (l.page >= pages) {
        l.page = pages - 1;
    }
    for (int i = 0; i < kJohnListRows; ++i) {
        const int index = l.page * kJohnListRows + i;
        const bool used = index < l.cat_count;
        if (IsWritableAddress(l.rows[i] + kDoMatrix, 6 * sizeof(float))) {
            reinterpret_cast<float*>(l.rows[i] + kDoMatrix)[4] = l.row_x[i] + (used ? 0.0f : kNpcMapAway * units);
        }
        if (used) {
            SIZE_T length = 0;
            const wchar_t* name = JohnCatName(l.cats[index], &length);
            wchar_t text[64] = L"";
            if (name) {
                MemoryCopyBytes(text, name, length * sizeof(wchar_t));
                text[length] = 0;
            }
            if (l.buttons[i] && IsWritableAddress(l.buttons[i] + kButtonTextOffset, sizeof(GameWide))) {
                g_wide_set_text(l.buttons[i] + kButtonTextOffset, text, length);
            }
            if (unsigned char* label = JohnListFind(l.rows[i], "label")) {
                l.labels[i] = label;
            }
            JohnListSetText(l.labels[i], text);
        }
    }
    wchar_t text[96];
    const int* coins = HouseCoins();
    if (l.note && GetTickCount64() - l.note_tick < kJohnListNoteMs) {
        lstrcpynW(text, l.note, 96);
    } else {
        l.note = nullptr;
        wsprintfW(text, L"Pick a cat. %d coins each. You have %d.", p.john_cost, coins ? *coins : 0);
    }
    JohnListSetText(l.head, text);
    wsprintfW(text, L"%d / %d", l.page + 1, pages);
    JohnListSetText(l.page_text, text);
    l.refill = false;
    l.fill_tick = GetTickCount64();
}

void JohnListClicked(LONG code) {
    JohnList& l = g_john_list;
    if (!l.open || !l.wired) {
        return;
    }
    l.refill = true;
    if (code == kJohnBack) {
        JohnListClose();
    } else if (code == kJohnPrev) {
        if (l.page > 0) --l.page;
    } else if (code == kJohnNext) {
        ++l.page;
    } else if (code >= kJohnRowFirst && code < kJohnRowFirst + kJohnListRows) {
        const int index = l.page * kJohnListRows + (code - kJohnRowFirst);
        if (index >= l.cat_count) {
            return;
        }
        const int result = JohnnifyHouseCat(l.cats[index]);
        l.note = result == kJohnNoCoins ? L"Not enough coins." : result == kJohnDone ? nullptr : L"John can't.";
        l.note_tick = GetTickCount64();
    }
}

void JohnListFrame(void* panel, unsigned char* map, float units, bool can_show) {
    JohnList& l = g_john_list;
    if (!g_npc_people.john.on || !g_clip_find || !g_text_field_set) {
        return;
    }
    JohnListEnsure(panel, map);
    if (!can_show) {
        l.open = false;
    }
    if (!l.clip || !IsWritableAddress(l.clip + kDoMatrix, 0x28)) {
        return;
    }
    float* m = reinterpret_cast<float*>(l.clip + kDoMatrix);
    m[0] = 1.0f;
    m[1] = 1.0f;
    m[2] = 0.0f;
    m[3] = 0.0f;
    m[4] = l.open && l.wired ? 0.0f : kNpcMapAway * units;
    m[5] = 0.0f;
    l.clip[kDoFlags] |= kDoVisible;
    if (l.open && l.wired && (l.refill || GetTickCount64() - l.fill_tick > 1000)) {
        JohnListFill(panel, units);
    }
}

void InstallJohnList(std::uintptr_t game_base) {
    if (!g_npc_people.john.on || !g_original_npc_map_update) {
        return;
    }
    if ((!PrologueMatches(game_base, kClipFindRva, kExpectedClipFindPrologue, 16) &&
         !IsMewjectorHookEntry(game_base, kClipFindRva)) ||
        (!PrologueMatches(game_base, kTextFieldSetRva, kExpectedTextFieldSetPrologue, 16) &&
         !IsMewjectorHookEntry(game_base, kTextFieldSetRva))) {
        Log(kOwner, "clip text bytes did not match; John's list off");
        return;
    }
    g_clip_find = reinterpret_cast<ClipFindFn>(game_base + kClipFindRva);
    g_text_field_set = reinterpret_cast<TextFieldSetFn>(game_base + kTextFieldSetRva);
    Log(kOwner, "enable_wip=1: John's list page is on");
}
