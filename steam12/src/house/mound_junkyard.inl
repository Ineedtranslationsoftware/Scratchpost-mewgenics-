double MoundExtraRoomStatBonus(void* grid, int stat);
bool MoundHasExtraRoomStatBonus(void* grid);
void MoundRoomStatsInvalidate(void* grid);
void MoundEasyTick();
void MoundEasyHouseReset();
bool MoundEasyRewardReady(int group,int choice);
constexpr std::uint32_t kMoundItemBoxUpdateRva = 0x361C20;
constexpr std::uint32_t kMoundItemBoxClickRva = 0x3624C0;
constexpr std::uint32_t kMoundInventoryCloseRva = 0x361210;
constexpr std::uint32_t kMoundRoomEffectsRva = 0x2FA7E0;
constexpr std::uint32_t kMoundAddStatRva = 0x1BBAE0;
constexpr unsigned char kExpectedMoundItemBoxUpdate[] = {0x48,0x89,0x5C,0x24,0x20,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57};
constexpr unsigned char kExpectedMoundItemBoxClick[] = {0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x8D,0x6C};
constexpr unsigned char kExpectedMoundInventoryClose[] = {0x48,0x89,0x5C,0x24,0x08,0x57,0x48,0x81,0xEC,0x80,0x00,0x00,0x00,0x48,0x8B,0xF9};
constexpr unsigned char kExpectedMoundRoomEffects[] = {0x40,0x53,0x48,0x83,0xEC,0x20,0x80,0xB9,0x58,0x01,0x00,0x00,0x00,0x48,0x8B,0xD9};
constexpr unsigned char kExpectedMoundAddStat[] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x6C,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x48};
constexpr const char* kMoundFortStats[] = {"Comfort", "Stimulation", "Health", "Evolution", "Appeal"};
using MoundItemBoxFn = void(__fastcall*)(void*);
using MoundRoomEffectsFn = void*(__fastcall*)(void*);
using MoundAddStatFn = void(__fastcall*)(void*, void*);
MoundItemBoxFn g_mound_box_update = nullptr, g_mound_box_click = nullptr, g_mound_inventory_close = nullptr;
MoundRoomEffectsFn g_mound_room_effects = nullptr;
MoundAddStatFn g_mound_add_stat = nullptr;
InventoryMoveFn g_mound_inventory_move = nullptr;

struct MoundJunkyardRuntime {
    void* director;
    void* fort_grid;
    long long armed_uid, held_uid, drop_uid;
    void* armed_screen;
    void* inventory_screen;
    ULONGLONG inventory_tick;
    POINT press;
    bool close_requested, drop_requested;
    long long compact[128];
    int compact_count;
    struct Cache {
        void* grid;
        const void* records;
        double applied[5], expected[5];
    } cache[kRoomLimit];
};
MoundJunkyardRuntime g_mound_junk = {};

char* MoundInventoryMap(void* inventory, int loc) {
    if (!inventory || loc < 0 || loc > 2) return nullptr;
    char* map = static_cast<char*>(inventory) + 0x38 + loc * 0x40;
    return IsReadableAddress(map, 0x40) ? map : nullptr;
}
char* MoundMapRecord(void* inventory, int loc, long long uid) {
    char* map = MoundInventoryMap(inventory, loc);
    char* head = nullptr;
    std::uint64_t size = 0;
    if (!map || uid <= 0 || !ReadAt(map, 8, &head) || !head ||
        !ReadAt(map, 0x10, &size) || size > 32768 || !IsReadableAddress(head, 0x18)) return nullptr;
    char* node = nullptr;
    ReadAt(head, 0, &node);
    for (std::uint64_t n = 0; node && node != head && n < size; ++n) {
        long long key = 0;
        if (!IsReadableAddress(node, 0x78) || !ReadAt(node, 0x10, &key)) return nullptr;
        if (key == uid) return node + 0x18;
        if (!ReadAt(node, 0, &node)) return nullptr;
    }
    return nullptr;
}
void* MoundAdventureInventory() {
    void* inventory = nullptr;
    return g_game_base && ReadAt(reinterpret_cast<void*>(g_game_base), kInventoryGlobalRva, &inventory) ? inventory : nullptr;
}
bool MoundGearRecord(const char* record) {
    char id[128] = {};
    if (!record || !StdStringReadValue(record + 8, id, sizeof(id))) return false;
    const char* database = nullptr;
    if (!ReadAt(reinterpret_cast<void*>(g_game_base), kSpawnDatabaseRva, &database) || !database) return false;
    const void* node = GonFieldNode(database + 0x5B8, id);
    char kind[32] = {};
    if (!ReadGonFieldString(node, "kind", kind, sizeof(kind))) return false;
    char mods[256] = {};
    if (StdStringReadValue(record + 0x28, mods, sizeof(mods)) && std::strstr(mods, "quest")) return false;
    return TextEquals(kind, "head") || TextEquals(kind, "face") || TextEquals(kind, "neck") ||
           TextEquals(kind, "weapon") || TextEquals(kind, "trinket");
}

void MoundFortFlag(char* out, std::uint64_t uid, int stat, int count) {
    _snprintf_s(out, 96, _TRUNCATE, "REATFort%lluS%dN%d", static_cast<unsigned long long>(uid), stat, count);
}
void MoundFortDayFlag(char* out, std::uint64_t uid, std::uint64_t day) {
    _snprintf_s(out, 96, _TRUNCATE, "REATFort%lluDay%llu", static_cast<unsigned long long>(uid),
                static_cast<unsigned long long>(day));
}
bool MoundSyncFortNative() {
    auto candidate = MoundRuntimeSave();
    const auto& owner = candidate.campaign.areas[1];
    candidate.fort_uid = owner.choice == 1 && !owner.consumed ? owner.item_uid : 0;
    candidate.fort_day = ~std::uint64_t(0);
    for (auto& bonus : candidate.fort_bonus) bonus = 0;
    if (candidate.fort_uid) {
        for (int stat = 0; stat < 5; ++stat) for (int count = 1; count <= 8; ++count) {
            char flag[96]; MoundFortFlag(flag, candidate.fort_uid, stat, count);
            if (SaveHasFlag(flag)) candidate.fort_bonus[stat] = static_cast<std::uint8_t>(count);
        }
        const long long day = SoapCurrentDay();
        char flag[96]; MoundFortDayFlag(flag, candidate.fort_uid, static_cast<std::uint64_t>(day));
        if (day >= 0 && SaveHasFlag(flag)) candidate.fort_day = static_cast<std::uint64_t>(day);
    }
    if (!mound::Valid(candidate)) return false;
    const auto before = mound::Encode(g_mound.save), after = mound::Encode(candidate);
    return before == after || MoundPublishRuntimeSave(candidate);
}

double MoundRawStat(const void* stats, const char* name) {
    const char* begin = nullptr; const char* end = nullptr;
    if (!ReadAt(stats, 0, &begin) || !ReadAt(stats, 8, &end) || !begin || !end ||
        end < begin || end - begin > 0x28 * 512 || !IsReadableAddress(begin, end-begin)) return 0;
    for (const char* row = begin; row + 0x28 <= end; row += 0x28) {
        double value = 0;
        if (StdStringEquals(row, name) && ReadAt(row, 0x20, &value) && std::isfinite(value)) return value;
    }
    return 0;
}
void* __fastcall Hook_MoundRoomEffects(void* grid) {
    unsigned char dirty = 0;
    ReadAt(grid, 0x158, &dirty);
    if (dirty) MoundRoomStatsInvalidate(grid);
    void* result = g_mound_room_effects(grid);
    if (!result || !g_mound_add_stat) return result;
    auto& runtime = g_mound_junk;
    MoundJunkyardRuntime::Cache* cache = nullptr;
    for (auto& entry : runtime.cache) if (entry.grid == grid) { cache = &entry; break; }
    if (!cache && (grid == runtime.fort_grid || MoundHasExtraRoomStatBonus(grid))) for (auto& entry : runtime.cache)
        if (!entry.grid) { entry.grid = grid; cache = &entry; break; }
    if (!cache) return result;
    const void* records = nullptr; ReadAt(result, 0, &records);
    const bool kept = !dirty && records && records == cache->records;
    for (int i = 0; i < 5; ++i) {
        const double current = MoundRawStat(result, kMoundFortStats[i]);
        const double old = kept && current == cache->expected[i] ? cache->applied[i] : 0;
        const double wanted = (grid == runtime.fort_grid && g_setting_enable_wip && g_mound.valid ?
                               MoundRuntimeFortBonus(i) : 0) + MoundExtraRoomStatBonus(grid,i);
        const double delta = wanted - old;
        if (delta != 0) {
            struct StatEntry { GameString name; double amount; } add{};
            if (!InitGameString(&add.name, kMoundFortStats[i])) continue;
            add.amount = delta;
            g_mound_add_stat(result, &add);
        }
        cache->applied[i] = wanted;
        cache->expected[i] = MoundRawStat(result, kMoundFortStats[i]);
    }
    ReadAt(result, 0, &cache->records);
    return result;
}
void MoundRefreshFort(void* grid) {
    if (!grid || !ComponentActive(grid)) return;
    if (IsWritableAddress(static_cast<char*>(grid)+0x158,1)) static_cast<char*>(grid)[0x158] = 1;
    if (IsWritableAddress(static_cast<char*>(grid)+kRoomComfortDayOffset,8))
        *reinterpret_cast<long long*>(static_cast<char*>(grid)+kRoomComfortDayOffset) = -1;
    if (g_house_rooms.refresh_comfort) g_house_rooms.refresh_comfort(grid);
}
bool MoundCanFeedFort() {
    if (!MoundLoad() || !g_mound_junk.fort_grid || !g_inventory_erase || !g_mound_add_stat || !g_mound_room_effects) return false;
    const auto uid = MoundEffectArea(1).item_uid;
    const long long day = SoapCurrentDay();
    if (day < 0) return false;
    char flag[96]; MoundFortDayFlag(flag, uid, static_cast<std::uint64_t>(day));
    if (SaveHasFlag(flag)) return false;
    auto probe = MoundRuntimeSave();
    return mound::UpgradeFort(probe, uid, static_cast<std::uint64_t>(day), 0);
}
bool MoundShredGear(long long uid) {
    if (!MoundCanFeedFort() || !MoundAreaGrid(g_radio.house, 1, 1)) return false;
    void* inventory = MoundAdventureInventory();
    char* record = MoundMapRecord(inventory, 1, uid);
    if (!MoundGearRecord(record)) return false;
    const unsigned stat = static_cast<unsigned>(BondRoll(5));
    const auto fort_uid = MoundEffectArea(1).item_uid;
    const auto day = static_cast<std::uint64_t>(SoapCurrentDay());
    auto candidate = MoundRuntimeSave();
    if (!mound::UpgradeFort(candidate, fort_uid, day, stat)) return false;
    g_inventory_erase(MoundInventoryMap(inventory, 1), &uid);
    if (MoundMapRecord(inventory, 1, uid)) return false;
    char flag[96]; MoundFortFlag(flag, fort_uid, stat, candidate.fort_bonus[stat]); SaveSetFlag(flag);
    MoundFortDayFlag(flag, fort_uid, day); SaveSetFlag(flag);
    if (!MoundPublishRuntimeSave(candidate)) { g_mound.save = candidate; Log(kOwner,"mound: Fort sidecar write pending; native upgrade retained"); }
    MoundRefreshFort(g_mound_junk.fort_grid);
    lstrcpyA(g_mound.notice, "Cardboard Box Fort upgraded");
    Log(kOwner, "mound: shredded one stored gear item; Fort gained one room stat");
    return true;
}

void* __fastcall Hook_MoundInventoryMove(void* inventory, long long uid, int location) {
    const bool from_storage = location == 2 && MoundMapRecord(inventory, 1, uid) != nullptr;
    void* result = g_mound_inventory_move(inventory, uid, location);
    if (!from_storage || !g_setting_enable_wip || !ComponentActive(g_mound_junk.inventory_screen) ||
        GetTickCount64()-g_mound_junk.inventory_tick>250 || !MoundAreaGrid(g_radio.house, 1, 2)) return result;
    auto& runtime = g_mound_junk;
    for (int i = 0; i < runtime.compact_count; ++i) if (runtime.compact[i] == uid) return result;
    if (runtime.compact_count < 128) runtime.compact[runtime.compact_count++] = uid;
    return result;
}
void __fastcall Hook_MoundItemBoxUpdate(void* box) {
    g_mound_box_update(box);
    auto& drag = g_mound_junk;
    void* live_screen=nullptr; int live_loc=-1;
    if (ReadAt(box,0x38,&live_screen) && ReadAt(live_screen,0x58,&live_loc) && live_loc==1 && ComponentActive(live_screen)) {
        drag.inventory_screen=live_screen;
        drag.inventory_tick=GetTickCount64();
    }
    if (drag.held_uid || drag.close_requested || !(GetAsyncKeyState(VK_LBUTTON)&0x8000)) return;
    void* button = nullptr; void* screen = nullptr; long long uid = 0; int state = -1, loc = -1;
    if (!ReadAt(box, 0x48, &button) || !ReadAt(button, 0x2F0, &state) ||
        !ReadAt(box, 0x38, &screen) || !ReadAt(screen, 0x58, &loc) || loc != 1 ||
        !ReadAt(box, 0x58, &uid) || uid <= 0) return;
    POINT mouse{}; if (!GetCursorPos(&mouse)) return;
    if (!drag.armed_uid && state == 2 && MoundCanFeedFort() &&
        MoundGearRecord(MoundMapRecord(MoundAdventureInventory(), 1, uid))) {
        drag.armed_uid = uid; drag.armed_screen = screen; drag.press = mouse;
    }
    if (drag.armed_uid == uid && (std::abs(mouse.x-drag.press.x) + std::abs(mouse.y-drag.press.y) >= 10))
        drag.close_requested = true;
}
void __fastcall Hook_MoundItemBoxClick(void* box) {
    long long uid = 0;
    if (ReadAt(box, 0x58, &uid) && uid > 0 &&
        (g_mound_junk.held_uid == uid || (g_mound_junk.close_requested && g_mound_junk.armed_uid == uid))) return;
    g_mound_box_click(box);
}

bool MoundFortAtCursor(HWND window, POINT client) {
    const auto& camera = g_house_camera;
    if (!camera.ready || !HouseScreenUp()) return false;
    double vx=0,vy=0;
    if (!HouseMouseVirtual(window, client, false, &vx, &vy)) return false;
    const double x = camera.x + camera.inverse[0]*(vx-camera.virtual_x) + camera.inverse[1]*(vy-camera.virtual_y);
    const double y = camera.y + camera.inverse[2]*(vx-camera.virtual_x) + camera.inverse[3]*(vy-camera.virtual_y);
    void* const* pieces = nullptr; int count = 0;
    if (!HouseRoomComponents(g_radio.house, kFurniturePieceType, &pieces, &count)) return false;
    const auto uid = MoundEffectArea(1).item_uid;
    for (int i=0;i<count;++i) {
        const char* data=nullptr; void* grid=nullptr; void* transform=nullptr; std::uint64_t owned=0;
        double px=0,py=0,sx=1,sy=1;
        const unsigned char* shape=nullptr;
        const auto reward = MoundRewardAt(1, 1);
        if (reward.kind != MoundRewardKind::Furniture ||
            !HouseLawFurnitureMatches(static_cast<const char*>(pieces[i]),reward.item_id,&grid) ||
            !ReadAt(pieces[i],kPieceDataOffset,&data) || !ReadAt(data,0,&owned) || owned!=uid ||
            !ReadAt(pieces[i],0x38,&transform) || !ReadAt(transform,0x80,&px) || !ReadAt(transform,0x88,&py) ||
            !ReadAt(transform,0x98,&sx) || !ReadAt(transform,0xA0,&sy) ||
            !ReadAt(pieces[i],0x50,&shape) || !shape || !IsReadableAddress(shape,24*24) ||
            std::abs(sx)<1e-8 || std::abs(sy)<1e-8) continue;
        const int col=static_cast<int>(std::floor((x-px)/sx+12.0));
        const int row=static_cast<int>(std::floor((y-py)/sy+12.0));
        return col>=0 && col<24 && row>=0 && row<24 && shape[row*24+col]!=0;
    }
    return false;
}
bool MoundGearDragInput(HWND window, UINT message, WPARAM w, LPARAM l) {
    auto& drag=g_mound_junk;
    if (!drag.held_uid) return false;
    if ((message==WM_KEYDOWN && w==VK_ESCAPE) || message==WM_RBUTTONDOWN || message==WM_KILLFOCUS) {
        drag.held_uid=0; drag.drop_requested=false; return message!=WM_KILLFOCUS;
    }
    if (message==WM_LBUTTONUP) {
        POINT point{static_cast<short>(LOWORD(l)),static_cast<short>(HIWORD(l))};
        drag.drop_uid=drag.held_uid;
        drag.drop_requested=MoundFortAtCursor(window,point);
        drag.held_uid=0;
        return true;
    }
    return message==WM_LBUTTONDOWN || message==WM_MOUSEMOVE;
}
bool MoundGearDragVisible() { return g_mound_junk.held_uid != 0 && HouseScreenUp(); }
void DrawMoundGearDrag(int width,int height) {
    if (!MoundGearDragVisible()) return;
    POINT p{}; HWND window=GetForegroundWindow(); RECT r{};
    if (!GetCursorPos(&p) || !ScreenToClient(window,&p) || !GetClientRect(window,&r) || r.right<=0 || r.bottom<=0) return;
    const float scale=GameViewBox(width,height).w/1280.0f;
    GameFontText(static_cast<float>(p.x)*width/r.right+18*scale,static_cast<float>(p.y)*height/r.bottom-18*scale,
                 14*scale,"Drop gear on Cardboard Box Fort",kOverviewInk,false);
}

long long g_mound_flap_cat=0;
bool MoundCatAwayForNight(const void* cat) { return g_mound_flap_cat>0 && BondDataId(cat)==g_mound_flap_cat; }
void MoundJunkyardNightBegin(void* house) {
    g_mound_flap_cat=0;
    void* grid=MoundAreaGrid(house,1,3);
    if (!grid) return;
    static SoapWorld world;
    if (!SoapGatherWorld(house,world)) return;
    int seen=0;
    for (int i=0;i<world.cat_count;++i) {
        const auto& cat=world.cats[i];
        if (cat.room_idx<0 || world.rooms[cat.room_idx].grid!=grid || MoundIsHibernating(cat.data) || cat.injuries || cat.age<3 ||
            HouseLawIsKitten(cat.data) || cat.cat[kHouseCatHeldOffset] || SoapIsCatEscaped(cat.id)) continue;
        if (BondRoll(++seen)==0) g_mound_flap_cat=cat.id;
    }
}
const char* MoundLowTrinket() {
    if (!g_house_class.scavenge_loaded) HouseClassLoadScavengerItems();
    const char* database=nullptr;
    if (!ReadAt(reinterpret_cast<void*>(g_game_base),kSpawnDatabaseRva,&database) || !database) return nullptr;
    const char* pick=nullptr; int seen=0;
    for (int i=0;i<g_house_class.scavenge_count;++i) {
        if (g_house_class.scavenge_kind[i]!='c') continue;
        const char* id=g_house_class.scavenge_items[i]; char kind[32]{};
        const void* node=GonFieldNode(database+0x5B8,id);
        if (ReadGonFieldString(node,"kind",kind,sizeof(kind)) && TextEquals(kind,"trinket") && BondRoll(++seen)==0) pick=id;
    }
    return pick;
}
void MoundJunkyardNightFinish() {
    const long long id=g_mound_flap_cat; g_mound_flap_cat=0;
    char* data=id>0 ? HouseClassData(id) : nullptr;
    if (!data || data[kCatDataDeadOffset]) return;
    const int result=BondRoll(4);
    bool granted=false;
    if (result==0) granted=SoapAddCoins(2+BondRoll(4));
    else if (result==1) granted=SoapAddFood(1+BondRoll(3));
    else if (result==2) { const char* item=MoundLowTrinket(); granted=item && HouseClassGiveItem(item); }
    else if (g_house_class.add_injury) {
        GameString injury{};
        if (InitGameString(&injury,kHouseInjuryNames[BondRoll(7)])) { g_house_class.add_injury(data,&injury); granted=true; }
    }
    char line[128]; _snprintf_s(line,sizeof(line),_TRUNCATE,"mound cat flap: cat=%lld outcome=%d granted=%d",id,result,granted);
    Log(kOwner,line);
}

void MoundJunkyardTick() {
    auto& runtime=g_mound_junk;
    const bool inventory_open=ComponentActive(runtime.inventory_screen) &&
                              GetTickCount64()-runtime.inventory_tick<=250;
    if (!g_setting_enable_wip || (!HouseScreenUp() && !CatPileOfficeActive() && !g_mound_night && !inventory_open)) {
        MoundEasyHouseReset();
        runtime={};
        g_mound.loaded=false;
        return;
    }
    if (!g_setting_enable_wip || !MoundLoad()) {
        runtime.held_uid=runtime.armed_uid=runtime.drop_uid=0;
        runtime.close_requested=runtime.drop_requested=false;
        runtime.compact_count=0;
        return;
    }
    if (runtime.director!=PostCreatorDirector()) { runtime={}; runtime.director=PostCreatorDirector(); }
    void* fort=MoundAreaGridCached(g_radio.house,1,1);
    if (fort!=runtime.fort_grid) {
        void* old=runtime.fort_grid; runtime.fort_grid=fort;
        MoundRefreshFort(old); MoundRefreshFort(fort);
    }
    MoundEasyTick();
    if (runtime.close_requested) {
        const bool still_held=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
        if (still_held && ComponentActive(runtime.armed_screen) && g_mound_inventory_close && MoundCanFeedFort()) {
            runtime.held_uid=runtime.armed_uid;
            g_mound_inventory_close(runtime.armed_screen);
        }
        runtime.armed_uid=0; runtime.armed_screen=nullptr; runtime.close_requested=false;
    }
    if (!(GetAsyncKeyState(VK_LBUTTON)&0x8000) && !runtime.held_uid) { runtime.armed_uid=0; runtime.armed_screen=nullptr; }
    if (runtime.drop_requested) {
        runtime.drop_requested=false;
        if (!MoundShredGear(runtime.drop_uid)) lstrcpyA(g_mound.notice,"Fort did not consume the gear");
        runtime.drop_uid=0;
    }
    void* inventory=MoundAdventureInventory();
    int* food=SoapHouseFoodPtr();
    const bool bowl=MoundAreaGridCached(g_radio.house,1,2)!=nullptr;
    for (int i=0;i<runtime.compact_count;++i) {
        const long long uid=runtime.compact[i];
        if (!bowl || !food || *food>INT_MAX-4 || !g_inventory_erase || !MoundMapRecord(inventory,2,uid)) continue;
        g_inventory_erase(MoundInventoryMap(inventory,2),&uid);
        if (!MoundMapRecord(inventory,2,uid)) { *food+=4; Log(kOwner,"mound: compactor consumed one discarded storage item for 4 food"); }
    }
    runtime.compact_count=0;
}

bool MoundRewardReady(int area,int choice) {
    if (!HouseLawDesertReady()) return false;
    if (area==0) return true;
    if (area>=2) return MoundEasyRewardReady(area,choice);
    if (choice==1) return g_mound_box_update && g_mound_box_click && g_mound_inventory_close &&
                          g_mound_room_effects && g_mound_add_stat && g_inventory_erase;
    if (choice==2) return g_mound_inventory_move && g_mound_box_update && g_inventory_erase;
    if (choice==3) return g_house_breed_roll && g_house_fight_roll && g_house_class.add_injury;
    return false;
}

void InstallMoundJunkyard(const MewjectorApi& api,std::uintptr_t base) {
    if (!g_setting_enable_wip) return;
    if (PrologueMatches(base,kMoundInventoryCloseRva,kExpectedMoundInventoryClose,sizeof(kExpectedMoundInventoryClose)))
        g_mound_inventory_close=reinterpret_cast<MoundItemBoxFn>(base+kMoundInventoryCloseRva);
    if (PrologueMatches(base,kMoundAddStatRva,kExpectedMoundAddStat,sizeof(kExpectedMoundAddStat)))
        g_mound_add_stat=reinterpret_cast<MoundAddStatFn>(base+kMoundAddStatRva);
    void* original=nullptr;
    if (PrologueMatches(base,kMoundRoomEffectsRva,kExpectedMoundRoomEffects,sizeof(kExpectedMoundRoomEffects)) &&
        api.install_hook(kMoundRoomEffectsRva,0,reinterpret_cast<void*>(&Hook_MoundRoomEffects),&original,45,kOwner) && original)
        g_mound_room_effects=reinterpret_cast<MoundRoomEffectsFn>(original);
    original=nullptr;
    if (PrologueMatches(base,kMoundItemBoxUpdateRva,kExpectedMoundItemBoxUpdate,sizeof(kExpectedMoundItemBoxUpdate)) &&
        api.install_hook(kMoundItemBoxUpdateRva,0,reinterpret_cast<void*>(&Hook_MoundItemBoxUpdate),&original,45,kOwner) && original)
        g_mound_box_update=reinterpret_cast<MoundItemBoxFn>(original);
    original=nullptr;
    if (PrologueMatches(base,kMoundItemBoxClickRva,kExpectedMoundItemBoxClick,sizeof(kExpectedMoundItemBoxClick)) &&
        api.install_hook(kMoundItemBoxClickRva,0,reinterpret_cast<void*>(&Hook_MoundItemBoxClick),&original,45,kOwner) && original)
        g_mound_box_click=reinterpret_cast<MoundItemBoxFn>(original);
    original=nullptr;
    if (PrologueMatches(base,kInventoryMoveRva,kExpectedInventoryMovePrologue,sizeof(kExpectedInventoryMovePrologue)) &&
        api.install_hook(kInventoryMoveRva,0,reinterpret_cast<void*>(&Hook_MoundInventoryMove),&original,45,kOwner) && original) {
        g_mound_inventory_move=reinterpret_cast<InventoryMoveFn>(original);
        g_house_class.move_item=g_mound_inventory_move;
    }
    Log(kOwner,"mound: installed Junkyard native adapters (signature gated)");
}
