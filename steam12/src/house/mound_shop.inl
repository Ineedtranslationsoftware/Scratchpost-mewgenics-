constexpr std::uint32_t kShopItemRefreshRva = 0x7B6460;
constexpr unsigned char kExpectedShopItemRefresh[] = {
    0x48, 0x8B, 0xC4, 0x44, 0x88, 0x40, 0x18, 0x48, 0x89, 0x48, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41,
};
constexpr std::uint32_t kShopRefreshAllRva = 0x7B6190;
constexpr unsigned char kExpectedShopRefreshAll[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x55, 0x57, 0x41, 0x56, 0x48, 0x8D,
};
constexpr std::uint32_t kShopBoughtRva = 0x7B8230;
constexpr unsigned char kExpectedShopBought[] = {
    0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41,
};
constexpr std::uint32_t kPanelFindButtonRva = 0x99DD30;
constexpr unsigned char kExpectedPanelFindButton[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48,
};
constexpr int kShopStockBegin = 0x60;
constexpr int kShopStockEnd = 0x68;
constexpr int kShopPanel = 0x40;
constexpr int kShopItemSize = 0xC0;
constexpr int kShopItemType = 0x00;
constexpr int kShopItemSlot = 0x04;
constexpr int kShopItemCost = 0x08;
constexpr int kShopItemCount = 0x0C;
constexpr int kShopItemId = 0x10;
constexpr int kShopItemRare = 0x30;
constexpr int kShopItemFurniture = 0x0F;
constexpr SIZE_T kButtonStateOffset = 0x380;

using ShopItemRefreshFn = void(__fastcall*)(void* shop, void* item, char rebuild);
using ShopRefreshAllFn = void(__fastcall*)(void* shop);
using ShopBoughtFn = void(__fastcall*)(void** closure);
using PanelFindButtonFn = unsigned char*(__fastcall*)(void* panel, GameString* name, char flag);

struct MoundShop {
    bool ready;
    void* shop;
    int area;
    unsigned char* icon[3];
    unsigned char* icon_parent[3];
    int icon_index[3];
    float holder_matrix[3][6];
    unsigned char holder_flags[3];
    bool have_icon[3];
    unsigned char* bar;
    unsigned char* bar_parent;
    unsigned char* area_text;
    bool bar_wired;
    char names[2][16];
    volatile LONG arrow;
    ULONGLONG bar_tried;
    bool logged_place;
};
MoundShop g_mound_shop = {};
ShopItemRefreshFn g_original_shop_item_refresh = nullptr;
ShopRefreshAllFn g_shop_refresh_all = nullptr;
ShopBoughtFn g_original_shop_bought = nullptr;
PanelFindButtonFn g_panel_find_button = nullptr;
int g_mound_bar_attaches = 0;

struct MoundArrowClick {
    virtual MoundArrowClick* Copy(void* where) const {
        MemoryCopyBytes(where, this, sizeof(MoundArrowClick));
        return static_cast<MoundArrowClick*>(where);
    }
    virtual MoundArrowClick* Move(void* where) {
        MemoryCopyBytes(where, this, sizeof(MoundArrowClick));
        return static_cast<MoundArrowClick*>(where);
    }
    virtual void Call() { InterlockedExchange(&g_mound_shop.arrow, dir); }
    virtual const void* TargetType() const { return nullptr; }
    virtual void DeleteThis(bool) {}
    virtual const void* Get() const { return nullptr; }
    LONG dir = 0;
};

unsigned char* MoundShopFind(unsigned char* clip, const char* name, char deep) {
    GameString text;
    if (!clip || !g_clip_find || !InitGameString(&text, name)) return nullptr;
    return g_clip_find(clip, &text, deep);
}

unsigned char* MoundShopRoot(void* shop) {
    unsigned char* renderer = nullptr;
    unsigned char* root = nullptr;
    if (!shop || !ReadAt(shop, kShopRendererOffset, &renderer) || !renderer ||
        !IsReadableAddress(renderer, kRendererClip + 8) || !ReadAt(renderer, kRendererClip, &root) || !root ||
        !IsReadableAddress(root + kClipSlotCap, 0x10)) return nullptr;
    return root;
}

int MoundShopItems(void* shop, unsigned char** items) {
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    if (!shop || !ReadAt(shop, kShopStockBegin, &begin) || !ReadAt(shop, kShopStockEnd, &end) || !begin ||
        end < begin || (end - begin) % kShopItemSize != 0) return 0;
    int count = static_cast<int>((end - begin) / kShopItemSize);
    if (count > 3) count = 3;
    for (int i = 0; i < count; ++i) items[i] = begin + i * kShopItemSize;
    return IsWritableAddress(begin, count * kShopItemSize) ? count : 0;
}

int MoundShopItemIndex(void* shop, void* item) {
    unsigned char* items[3] = {};
    const int count = MoundShopItems(shop, items);
    for (int i = 0; i < count; ++i) if (items[i] == item) return i;
    return -1;
}

bool MoundAreaClaimed(int area) {
    if (area < 0 || area >= kMoundLiveAreas) return true;
    for (int i = 0; i < 3; ++i) if (SaveHasFlag(kMoundClaimFlags[area][i])) return true;
    return false;
}

bool MoundShopFurnitureSafe(const char* id) {
    const void* definition=HouseFurnitureGonNode(id);
    if (!definition) return false;
    char name[256] = {};
    char desc[256] = {};
    return ReadGonFieldString(definition, "name", name, sizeof(name)) && name[0] &&
           ReadGonFieldString(definition, "desc", desc, sizeof(desc)) && desc[0];
}

bool MoundShopIdSafe(const MoundRewardDescriptor& reward) {
    return reward.kind == MoundRewardKind::Gear ? MoundGearDefined(reward.item_id) : MoundShopFurnitureSafe(reward.item_id);
}

const char* MoundShopItemId(int area, int index, bool* ready) {
    if (!ready) return "";
    *ready = false;
    if (area < 0 || area >= kMoundLiveAreas || index < 0 || index >= 3) return "";
    const auto requested = MoundRewardAt(area, index + 1);
    *ready = !KitReward(area,index+1) && MoundSlotBuildable(area, index) && MoundShopIdSafe(requested);
    if (*ready) return requested.item_id;
    for (int i = 0; i < 3; ++i) {
        const auto fallback = MoundRewardAt(area, i + 1);
        if (fallback.kind==MoundRewardKind::Furniture && MoundShopFurnitureSafe(fallback.item_id)) return fallback.item_id;
    }
    const char* safe_ids[]={"reat_mound_sifting_litterbox","object_box","poop"};
    for(const char* id:safe_ids)if(MoundShopFurnitureSafe(id))return id;
    return "";
}

constexpr int kShopItemGear = 1;
constexpr int kShopItemEquipment = 0x38;
bool MoundMakeGear(const char* id, unsigned char* equipment);
bool MoundShopSetGear(unsigned char* item, const char* id) {
    unsigned char* kept = item + kShopItemEquipment;
    for (int at : {0x08, 0x28}) {
        std::uint64_t size = 0, capacity = 0;
        if (!ReadAt(kept, at + 0x10, &size) || !ReadAt(kept, at + 0x18, &capacity) || capacity < 15 || size > capacity) return false;
    }
    if (StdStringEquals(kept + 0x08, id) && *reinterpret_cast<long long*>(kept) > 0) return true;
    alignas(16) unsigned char made[0x80] = {};
    if (!MoundMakeGear(id, made)) return false;
    char mods[256] = {};
    StdStringReadValue(made + 0x28, mods, sizeof(mods));
    g_string_assign(kept + 0x08, id, StringLength(id));
    g_string_assign(kept + 0x28, mods, StringLength(mods));
    MemoryCopyBytes(kept, made, 0x08);
    MemoryCopyBytes(kept + 0x48, made + 0x48, 0x18);
    g_game_string_destroy(made + 0x08);
    g_game_string_destroy(made + 0x28);
    return true;
}

void MoundShopApply(unsigned char* item, int index) {
    const int area = g_mound_shop.area;
    if (!item || area < 0 || area >= kMoundLiveAreas || index < 0 || index >= 3) return;
    bool ready = false;
    const char* id = MoundShopItemId(area, index, &ready);
    if (!id || !id[0]) {
        *reinterpret_cast<int*>(item + kShopItemCount) = 0;
        return;
    }
    const auto shown = MoundRewardAt(area, index + 1);
    const bool gear = ready && shown.kind == MoundRewardKind::Gear && MoundShopSetGear(item, id);
    if (ready && shown.kind == MoundRewardKind::Gear && !gear) {
        *reinterpret_cast<int*>(item + kShopItemCount) = 0;
        return;
    }
    const bool open = ready && MoundRewardDefined(shown) && SaveHasMapgenFlag(kMoundAreaUnlocks[area]) &&
                      MoundOfferOpen(area, index + 1);
    if (g_string_assign) g_string_assign(item + kShopItemId, id, static_cast<SIZE_T>(lstrlenA(id)));
    *reinterpret_cast<int*>(item + kShopItemType) = gear ? kShopItemGear : kShopItemFurniture;
    *reinterpret_cast<int*>(item + kShopItemCost) = 0;
    *reinterpret_cast<int*>(item + kShopItemCount) = open ? 1 : 0;
    *reinterpret_cast<int*>(item + kShopItemRare) = 0;
}

void MoundShopShowSlot(void* shop, int slot, bool show) {
    unsigned char* root = MoundShopRoot(shop);
    if (!root || slot < 0 || slot > 9) return;
    const char* forms[] = {"i%d", "i%dicon", "i%dprice", "i%dlabel"};
    for (const char* form : forms) {
        char name[16];
        wsprintfA(name, form, slot);
        unsigned char* clip = MoundShopFind(root, name, 1);
        if (clip && IsWritableAddress(clip + kDoFlags, 1)) {
            if (show) clip[kDoFlags] |= kDoVisible;
            else clip[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
        }
    }
}

int MoundChildIndex(unsigned char* parent, unsigned char* child) {
    if (!parent || !child || !IsReadableAddress(parent + kClipSlotCap, 0x10)) return -1;
    const int count = ClipChildCount(parent);
    unsigned char* const* kids = ClipChildren(parent);
    if (!kids || count <= 0 || count > 4096 || !IsReadableAddress(kids, count * sizeof(void*))) return -1;
    for (int i = 0; i < count; ++i) if (kids[i] == child) return i;
    return -1;
}

void CardShopRefresh(void* shop, void* item);
int CardShopPrice(void* shop, void* item);
void CardShopBought(int price);

void __fastcall Hook_ShopItemRefresh(void* shop, void* item, char rebuild) {
    ShopItemRefreshFn original = g_original_shop_item_refresh;
    if (!original) return;
    if (shop != g_mound_shop.shop && g_original_shop_bought) CardShopRefresh(shop, item);
    MoundShop& m = g_mound_shop;
    const int index = (shop && shop == m.shop) ? MoundShopItemIndex(shop, item) : -1;
    if (index < 0 || !rebuild) {
        original(shop, item, rebuild);
        return;
    }
    auto* it = static_cast<unsigned char*>(item);
    MoundShopApply(it, index);
    const int slot = *reinterpret_cast<int*>(it + kShopItemSlot);
    char icon_name[16];
    wsprintfA(icon_name, "i%dicon", slot);
    unsigned char* icon = MoundShopFind(MoundShopRoot(shop), icon_name, 1);
    unsigned char* holder = MoundShopFind(icon, "item", 0);
    unsigned char* parent = nullptr;
    int at = -1;
    if (holder && IsReadableAddress(holder, kDoMinSize) && ReadAt(holder, kDoParent, &parent) && parent) {
        at = MoundChildIndex(parent, holder);
        if (at >= 0) {
            MemoryCopyBytes(m.holder_matrix[index], holder + kDoMatrix, sizeof(m.holder_matrix[index]));
            m.holder_flags[index] = holder[kDoFlags];
        }
    }
    bool native_ready=false;
    const char* native_id=MoundShopItemId(m.area,index,&native_ready);
    if(!native_id[0]||!(native_ready?MoundShopIdSafe(MoundRewardAt(m.area,index+1)):MoundShopFurnitureSafe(native_id))){
        *reinterpret_cast<int*>(it+kShopItemCount)=0;
        m.have_icon[index]=false;MoundShopShowSlot(shop,slot,false);return;
    }
    original(shop, item, rebuild);
    m.have_icon[index] = false;
    if (at >= 0) {
        unsigned char* const* kids = ClipChildren(parent);
        if (kids && at < ClipChildCount(parent) && kids[at] && kids[at] != holder) {
            m.icon[index] = kids[at];
            m.icon_parent[index] = parent;
            m.icon_index[index] = at;
            m.have_icon[index] = true;
        }
    }
    bool ready = false;
    MoundShopItemId(m.area, index, &ready);
    MoundShopShowSlot(shop, slot, ready);
}

void MoundShopClearButton(void* shop, int slot) {
    void* panel = nullptr;
    if (!g_panel_find_button || !ReadAt(shop, kShopPanel, &panel) || !panel) return;
    char name[16];
    wsprintfA(name, "i%d_button", slot);
    GameString text;
    if (!InitGameString(&text, name)) return;
    unsigned char* button = g_panel_find_button(panel, &text, 1);
    if (!button || !IsWritableAddress(button, kButtonStateOffset + 0x20)) return;
    if (g_string_assign) g_string_assign(button + kButtonStateOffset, "", 0);
    if (g_wide_set_text) g_wide_set_text(button + kButtonTextOffset, L"", 0);
}

void MoundShopSetBarText() {
    MoundShop& m = g_mound_shop;
    if (!m.area_text || !g_text_field_set || !g_wide_set_text) return;
    wchar_t text[64];
    wchar_t name[24];
    MultiByteToWideChar(CP_UTF8, 0, kMoundAreaNames[m.area], -1, name, 24);
    if (!SaveHasMapgenFlag(kMoundAreaUnlocks[m.area])) wsprintfW(text, L"%s (Locked)", name);
    else lstrcpynW(text, name, 64);
    JohnListSetText(m.area_text, text);
}

volatile LONG g_kit_shop_request=0;
int KitShopChoice(int group){
    int c=group>=0 && group<kMoundLiveAreas?KitRewardChoice(group):0;
    return c && MoundOfficeVisible() && SaveHasMapgenFlag(kMoundAreaUnlocks[group]) &&
        MoundOfferOpen(group,c) && MoundSlotBuildable(group,c-1)?c:0;
}
void MoundShopDrawOverlay(int width, int height) {
    const MoundShop& m = g_mound_shop;
    if (!m.shop || !CatPileOfficeActive()) return;
    const GameView v = GameViewBox(width, height);
    const float s = v.w / 1280.0f;
    const float x = v.x + v.w * 0.5f - 185.0f * s;
    const float y = v.y + v.h - 150.0f * s;
    const float h = 42.0f * s;
    MoundDrawStyledCard(x, y, 370.0f * s, h, kOverviewWhite, 0);
    MoundDrawStyledCard(x, y, 48.0f * s, h, kOverviewWhite, 1);
    MoundDrawStyledCard(x + 322.0f * s, y, 48.0f * s, h, kOverviewWhite, 1);
    if(int c=KitShopChoice(m.area)){
        MoundDrawStyledCard(x,y+48*s,370*s,45*s,kOverviewWhite,0);
        char take[80];
        wsprintfA(take,"Take %s",kMoundRewardNames[m.area][c-1]);
        GameFontText(x+185*s,y+70*s,16*s,take,kOverviewInk,true);
    }
    char ticket[128] = {};
    if (SaveHasMapgenFlag(kMoundAreaUnlocks[m.area])) MoundTicketLine(m.area, ticket, sizeof(ticket));
    if (ticket[0]) {
        MoundDrawStyledCard(x - 40.0f * s, y + 98.0f * s, 450.0f * s, 32.0f * s, kOverviewWhite, 0);
        GameFontText(x + 185.0f * s, y + 114.0f * s, 15.0f * s, ticket, kOverviewInk, true);
    }
    char label[64];
    wsprintfA(label, SaveHasMapgenFlag(kMoundAreaUnlocks[m.area]) ? "%s" : "%s (Locked)",
              kMoundAreaNames[m.area]);
    GameFontText(x + 24.0f * s, y + h * 0.5f, 24.0f * s, "<", kOverviewInk, true);
    GameFontText(x + 185.0f * s, y + h * 0.5f, 18.0f * s, label, kOverviewInk, true);
    GameFontText(x + 346.0f * s, y + h * 0.5f, 24.0f * s, ">", kOverviewInk, true);
}

bool MoundShopOverlayInput(HWND window, UINT message, WPARAM, LPARAM l) {
    if (!g_mound_shop.shop || !CatPileOfficeActive() ||
        (message != WM_LBUTTONDOWN && message != WM_LBUTTONUP)) return false;
    RECT client{};
    if (!GetClientRect(window, &client)) return false;
    const GameView v = GameViewBox(client.right - client.left, client.bottom - client.top);
    const float s = v.w / 1280.0f;
    const float x = v.x + v.w * 0.5f - 185.0f * s;
    const float y = v.y + v.h - 150.0f * s;
    const float mx = static_cast<short>(LOWORD(l));
    const float my = static_cast<short>(HIWORD(l));
    if(OverviewIn(mx,my,x,y+48*s,x+370*s,y+93*s) && KitShopChoice(g_mound_shop.area)){
        if(message==WM_LBUTTONDOWN)InterlockedExchange(&g_kit_shop_request,g_mound_shop.area+1);
        return true;
    }
    const int direction = OverviewIn(mx, my, x, y, x + 48.0f * s, y + 42.0f * s) ? -1 :
                          OverviewIn(mx, my, x + 322.0f * s, y,
                                     x + 370.0f * s, y + 42.0f * s) ? 1 : 0;
    if (!direction) return false;
    if (message == WM_LBUTTONDOWN) InterlockedExchange(&g_mound_shop.arrow, direction);
    return true;
}

void MoundShopShowArea(int area) {
    MoundShop& m = g_mound_shop;
    if (!m.shop || !g_shop_refresh_all) return;
    m.area = (area % kMoundLiveAreas + kMoundLiveAreas) % kMoundLiveAreas;
    unsigned char* items[3] = {};
    const int count = MoundShopItems(m.shop, items);
    auto* refresh = reinterpret_cast<ShopItemRefreshFn>(g_game_base + kShopItemRefreshRva);
    for (int i = 0; i < count; ++i) {
        unsigned char* icon = m.icon[i];
        if (m.have_icon[i] && MoundChildIndex(m.icon_parent[i], icon) == m.icon_index[i] &&
            IsWritableAddress(icon, kDoMinSize)) {
            *reinterpret_cast<const char**>(icon + kDoName) = "item";
            MemoryCopyBytes(icon + kDoMatrix, m.holder_matrix[i], sizeof(m.holder_matrix[i]));
            icon[kDoFlags] = m.holder_flags[i];
            refresh(m.shop, items[i], 1);
        } else {
            refresh(m.shop, items[i], 1);
        }
        if (*reinterpret_cast<int*>(items[i] + kShopItemCount) > 0) {
            MoundShopClearButton(m.shop, *reinterpret_cast<int*>(items[i] + kShopItemSlot));
        }
    }
    g_shop_refresh_all(m.shop);
    MoundShopSetBarText();
}

void __fastcall Hook_ShopBought(void** closure) {
    ShopBoughtFn original = g_original_shop_bought;
    if (!original) return;
    void* shop = closure ? closure[0] : nullptr;
    void* item = closure ? closure[1] : nullptr;
    const int index = (shop && shop == g_mound_shop.shop) ? MoundShopItemIndex(shop, item) : -1;
    const int area = g_mound_shop.area;
    const int card_price = CardShopPrice(shop, item);
    const int old_choice = index >= 0 ? MoundClaimedChoice(area) : 0;
    original(closure);
    CardShopBought(card_price);
    if (index < 0 || area < 0 || area >= kMoundLiveAreas) return;
    const auto reward = MoundRewardAt(area, index + 1);
    if (old_choice > 0) MoundRestockClearTrash(area, index + 1);
    int matches = 0;
    bool inventory_readable = false;
    const auto uid = MoundFindOwnedFurniture(reward, &matches, &inventory_readable);
    if (!inventory_readable || matches != 1 || !uid) {
        Log(kOwner, "mound shop: completed native callback without one identifiable reward; claim not recorded");
        return;
    }
    if(area==21 && index==1 && !PlatesComplete())Log(kOwner,"plates: incomplete delivery");
    if (old_choice > 0) {
        MoundRestockReset(area);
        MoundRestockPay(area, old_choice, index + 1);
    }
    SaveSetFlag(kMoundClaimFlags[area][index]);
    MoundRestockForget();
    g_mound.loaded = false;
    const bool reconciled = MoundLoad();
    MoundForgetGridCache();
    unsigned char* items[3] = {};
    const int count = MoundShopItems(shop, items);
    for (int i = 0; i < count; ++i) *reinterpret_cast<int*>(items[i] + kShopItemCount) = 0;
    if (g_shop_refresh_all) g_shop_refresh_all(shop);
    if (!reconciled) {
        Log(kOwner, "mound shop: native reward recorded; sidecar reconciliation failed, claims paused");
        return;
    }
    HouseShiftClaim(kMoundAreaSlots[area],index+1,uid);
    CatPileTriggerGiveReaction();
    HouseYardQueueRewardNotice(reward.display_name, reward.yard);
    char line[160];
    wsprintfA(line, "mound shop: recorded %s (%s choice %d) as UID %I64u", reward.item_id,
              kMoundAreaNames[area], index + 1, uid);
    Log(kOwner, line);
}

void MoundShopBegin(void* shop) {
    MoundShop& m = g_mound_shop;
    const int area = m.area;
    const bool ready = m.ready;
    m = {};
    m.ready = ready;
    m.area = area;
    m.shop = ready ? shop : nullptr;
    MoundRestockForget();
    for (int k = 0; ready && k < kMoundLiveAreas; ++k) {
        const int a = (area + k) % kMoundLiveAreas;
        if (SaveHasMapgenFlag(kMoundAreaUnlocks[a]) && !MoundAreaClaimed(a)) {
            m.area = a;
            break;
        }
    }
}

void MoundShopEnd() {
    MoundShop& m = g_mound_shop;
    m.shop = nullptr;
    m.bar = m.bar_parent = m.area_text = nullptr;
    m.bar_wired = false;
    for (bool& b : m.have_icon) b = false;
}

void MoundShopEnsureBar() {
    MoundShop& m = g_mound_shop;
    unsigned char* root = MoundShopRoot(m.shop);
    if (!root || !g_register_button) return;
    if (m.bar && MoundChildIndex(m.bar_parent, m.bar) >= 0) {
        if (!m.bar_wired) {
            unsigned char* prev = MoundShopFind(m.bar, "reatmoundprev", 0);
            unsigned char* next = MoundShopFind(m.bar, "reatmoundnext", 0);
            m.area_text = MoundShopFind(m.bar, "reatmoundarea", 0);
            void* panel = nullptr;
            if (!prev || !next || !ReadAt(m.shop, kShopPanel, &panel) || !panel) return;
            const int number = g_mound_bar_attaches;
            g_mound_bar_attaches = (g_mound_bar_attaches + 1) % 10000;
            unsigned char* buttons[2] = {prev, next};
            for (int i = 0; i < 2; ++i) {
                wsprintfA(m.names[i], "rmb%d_%d", number, i);
                *reinterpret_cast<const char**>(buttons[i] + kDoName) = m.names[i];
                GameString name, text_key;
                if (!InitGameString(&name, m.names[i]) || !InitGameString(&text_key, "NPC_REAT_MOUND")) return;
                GameFunction function = {};
                MoundArrowClick click;
                click.dir = i == 0 ? -1 : 1;
                MemoryCopyBytes(&function, &click, sizeof(click));
                function.callable = &function;
                g_register_button(panel, &name, &text_key, &function);
            }
            m.bar_wired = true;
            MoundShopSetBarText();
            Log(kOwner, "mound shop: area arrows are on the shop screen");
        }
        return;
    }
    m.bar = nullptr;
    m.bar_wired = false;
    const ULONGLONG now = GetTickCount64();
    if (now - m.bar_tried < 1000) return;
    m.bar_tried = now;
    unsigned char* mid = MoundShopFind(root, "i4", 1);
    unsigned char* left = MoundShopFind(root, "i3", 1);
    unsigned char* parent = nullptr;
    if (!mid || !IsReadableAddress(mid, kDoMinSize) || !ReadAt(mid, kDoParent, &parent) || !parent) return;
    GameString symbol;
    if (!InitGameString(&symbol, "REATMoundBar")) return;
    unsigned char* bar = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol);
    if (!bar || !IsWritableAddress(bar, kClipFrame + 4)) {
        Log(kOwner, "mound shop: clip REATMoundBar not found (is reatMoundShop.swf in swflist?)");
        m.bar_tried = now + 600000;
        return;
    }
    reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(bar, mid);
    *reinterpret_cast<const char**>(bar + kDoName) = "reatmoundbar";
    const float* mm = reinterpret_cast<const float*>(mid + kDoMatrix);
    float step = 0.0f;
    if (left && IsReadableAddress(left, kDoMinSize)) step = std::fabs(mm[4] - reinterpret_cast<const float*>(left + kDoMatrix)[4]);
    if (step < 1.0f) step = std::fabs(mm[0]) > 0.0f && std::fabs(mm[4]) > 4000.0f ? 3600.0f : 180.0f;
    float* bm = reinterpret_cast<float*>(bar + kDoMatrix);
    bm[4] = mm[4];
    bm[5] = mm[5] - step * 0.95f;
    bar[kDoFlags] |= kDoVisible;
    reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(parent, bar, false);
    m.bar = bar;
    m.bar_parent = parent;
    if (!m.logged_place) {
        m.logged_place = true;
        char line[200];
        _snprintf_s(line, sizeof(line), _TRUNCATE, "mound shop: arrows placed over i4 (i4 at %.1f, %.1f, scale %.3f, step %.1f)",
                    mm[4], mm[5], mm[0], step);
        Log(kOwner, line);
    }
}

int g_mound_test_cycle_left=0;
ULONGLONG g_mound_test_cycle_next=0;
bool MoundShopTestCycle(){
    if(!g_mound_shop.shop||!CatPileOfficeActive())return false;
    g_mound_test_cycle_left=kMoundLiveAreas*2;g_mound_test_cycle_next=GetTickCount64();return true;
}

void MoundShopTick() {
    MoundShop& m = g_mound_shop;
    const int requested=InterlockedExchange(&g_kit_shop_request,0)-1;
    if(m.shop && requested==m.area && requested>=0){
        int choice=KitShopChoice(requested);
        if(choice && MoundClaimReward(requested,choice)){MoundShopShowArea(requested);CatPileTriggerGiveReaction();}
    }
    if (!m.shop){g_mound_test_cycle_left=0;return;}
    if (!CatPileOfficeActive()) {
        g_mound_test_cycle_left=0;
        MoundShopEnd();
        return;
    }
    if(g_mound_test_cycle_left>0&&GetTickCount64()>=g_mound_test_cycle_next){
        InterlockedExchange(&m.arrow,g_mound_test_cycle_left>kMoundLiveAreas?1:-1);
        --g_mound_test_cycle_left;g_mound_test_cycle_next=GetTickCount64()+350;
    }
    const LONG dir = InterlockedExchange(&m.arrow, 0);
    if (dir) {
        MoundShopShowArea(m.area + (dir < 0 ? -1 : 1));
        OverviewQueueSfx("REATTabClick");
    }
}

void InstallMoundShop(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip || !g_npc_people.catpile.on || !g_leslie_shop.ready) return;
    if (!g_clip_find && (PrologueMatches(base, kClipFindRva, kExpectedClipFindPrologue, 16) ||
                         IsMewjectorHookEntry(base, kClipFindRva))) {
        g_clip_find = reinterpret_cast<ClipFindFn>(base + kClipFindRva);
    }
    if (!g_text_field_set && (PrologueMatches(base, kTextFieldSetRva, kExpectedTextFieldSetPrologue, 16) ||
                              IsMewjectorHookEntry(base, kTextFieldSetRva))) {
        g_text_field_set = reinterpret_cast<TextFieldSetFn>(base + kTextFieldSetRva);
    }
    const bool bytes_ok =
        (PrologueMatches(base, kShopItemRefreshRva, kExpectedShopItemRefresh, 16) ||
         IsMewjectorHookEntry(base, kShopItemRefreshRva)) &&
        PrologueMatches(base, kShopRefreshAllRva, kExpectedShopRefreshAll, 16) &&
        (PrologueMatches(base, kShopBoughtRva, kExpectedShopBought, 16) || IsMewjectorHookEntry(base, kShopBoughtRva)) &&
        PrologueMatches(base, kPanelFindButtonRva, kExpectedPanelFindButton, 16);
    if (!bytes_ok || !g_clip_find || !g_string_assign) {
        Log(kOwner, "mound shop: shop bytes did not match; The Mound sells nothing");
        return;
    }
    g_shop_refresh_all = reinterpret_cast<ShopRefreshAllFn>(base + kShopRefreshAllRva);
    g_panel_find_button = reinterpret_cast<PanelFindButtonFn>(base + kPanelFindButtonRva);
    void* refresh = nullptr;
    void* bought = nullptr;
    const bool ok =
        api.install_hook(kShopItemRefreshRva, 0, reinterpret_cast<void*>(&Hook_ShopItemRefresh), &refresh, 30, kOwner) &&
        refresh && IsExecutableAddress(refresh, 16) &&
        api.install_hook(kShopBoughtRva, 0, reinterpret_cast<void*>(&Hook_ShopBought), &bought, 30, kOwner) &&
        bought && IsExecutableAddress(bought, 16);
    if (refresh && IsExecutableAddress(refresh, 16)) g_original_shop_item_refresh = reinterpret_cast<ShopItemRefreshFn>(refresh);
    if (bought && IsExecutableAddress(bought, 16)) g_original_shop_bought = reinterpret_cast<ShopBoughtFn>(bought);
    g_mound_shop.ready = ok;
    Log(kOwner, ok ? "mound shop: The Mound's shop is on (free furniture, area arrows)"
                   : "mound shop: a shop hook failed; The Mound sells nothing");
}
