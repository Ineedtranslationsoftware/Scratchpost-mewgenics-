constexpr std::uint32_t kHouseInitRva = 0x1E02F0;
constexpr std::uint32_t kDepartButtonRva = 0x1F8EA0;
constexpr std::uint32_t kHouseButchBoxRva = 0xECD50;
constexpr unsigned char kExpectedHouseInitPrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
                                                        0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55};
constexpr unsigned char kExpectedDepartButtonPrologue[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
                                                           0x59, 0x08, 0x48, 0x8B, 0xCB};
constexpr unsigned char kExpectedHouseButchBoxPrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
                                                            0xEC, 0x20, 0x48, 0x8B, 0x79, 0x18};
constexpr int kButchBoxSlotsOffset = 0x100;
constexpr int kFloodFoodPerCat = 2;
using HouseInitFn = void*(__fastcall*)(void* house, std::uintptr_t night, std::uintptr_t a3, std::uintptr_t a4);
using DepartButtonFn = void(__fastcall*)(void* button);
using HouseButchBoxFn = char*(__fastcall*)(void* house);
HouseInitFn g_original_house_init = nullptr;
DepartButtonFn g_original_depart_button = nullptr;
HouseButchBoxFn g_house_butch_box = nullptr;

bool MoundPlacedNow(int group, int choice);
int* SoapHouseFoodPtr();
bool MoundTrenchReady();

bool MoundFloodReady() {
    return g_original_house_init && g_original_depart_button && g_house_butch_box && g_original_start_adventure_body &&
           g_law_return_success && MoundTrenchReady() && HouseLawDesertReady();
}
void MoundFloodFlag(char* out, const char* kind, long long day, long long cat = 0) {
    wsprintfA(out, "REATFlood%s_%I64d_%I64d", kind, day, cat);
}
bool MoundFloodHas(const char* kind, long long day, long long cat = 0) {
    char flag[80]; MoundFloodFlag(flag, kind, day, cat); return SaveHasFlag(flag);
}
void MoundFloodSet(const char* kind, long long day, long long cat = 0) {
    char flag[80]; MoundFloodFlag(flag, kind, day, cat); SaveSetFlag(flag);
}
long long MoundFloodOpenDay() {
    const long long day = SoapCurrentDay();
    if (!g_setting_enable_wip || day < 0) return -1;
    for (long long d = day; d >= day - 1 && d >= 0; --d) {
        if (MoundFloodHas("1", d) && MoundFloodHas("Back", d) && !MoundFloodHas("2", d)) return d;
    }
    return -1;
}

void MoundFloodDeparted() {
    if (!MoundFloodReady()) return;
    const long long open = MoundFloodOpenDay();
    if (open >= 0) {
        MoundFloodSet("2", open);
        Log(kOwner, "floodlights: second trip left");
        return;
    }
    const long long day = SoapCurrentDay();
    if (day < 0 || !MoundPlacedNow(11, 1) || MoundFloodHas("1", day)) return;
    MoundFloodSet("1", day);
    const auto* director = PostCreatorDirector();
    const CatTalkParty party = director ? ReadCatTalkParty(director + kCatTalkPartyOffset) : CatTalkParty{};
    for (std::uint32_t i = 0; i < party.count; ++i) MoundFloodSet("Cat", day, static_cast<long long>(party.cats[i]));
    Log(kOwner, "floodlights: first trip left under the lights");
}
void MoundFloodReturned() {
    if (!MoundFloodReady()) return;
    const long long day = SoapCurrentDay();
    for (long long d = day; d >= day - 1 && d >= 0; --d) {
        if (MoundFloodHas("1", d) && !MoundFloodHas("2", d) && !MoundFloodHas("Back", d)) { MoundFloodSet("Back", d); return; }
    }
}
void MoundFloodNight() {
    const long long day = SoapCurrentDay();
    for (long long d = day; d >= day - 1 && d >= 0; --d) {
        if (MoundFloodHas("1", d) && !MoundFloodHas("2", d)) MoundFloodSet("2", d);
    }
}
void MoundFloodChargeFood(std::uint32_t cats) {
    if (MoundFloodOpenDay() < 0) return;
    int* food = SoapHouseFoodPtr();
    if (!food) return;
    const int cost = static_cast<int>(cats) * kFloodFoodPerCat;
    *food = *food > cost ? *food - cost : 0;
    char line[80];
    wsprintfA(line, "floodlights: second trip paid %d food", cost);
    Log(kOwner, line);
}

void* __fastcall Hook_HouseInit(void* house, std::uintptr_t night, std::uintptr_t a3, std::uintptr_t a4) {
    if ((night & 0xFF) && MoundFloodReady() && MoundFloodOpenDay() >= 0) {
        night &= ~static_cast<std::uintptr_t>(0xFF);
        Log(kOwner, "floodlights: house stays lit for a second trip");
    }
    LabRestore();
    return g_original_house_init(house, night, a3, a4);
}

long long MoundTrenchRookie();
bool LardSeatsBlocked(void* house);
void __fastcall Hook_DepartButton(void* button) {
    const long long open = MoundFloodReady() ? MoundFloodOpenDay() : -1;
    void* house = nullptr;
    if (ReadAt(button, 8, &house) && LardSeatsBlocked(house)) {
        HouseYardNotice("A Megacat needs two seats.", "REATTabClose");
        return;
    }
    if (open < 0 || !ReadAt(button, 8, &house) || !house) { g_original_depart_button(button); return; }
    char* box = g_house_butch_box(house);
    void* const* slots = nullptr;
    int cats = 0;
    bool tired = false;
    if (box && ReadAt(box, kButchBoxSlotsOffset, &slots) && slots && IsReadableAddress(slots, 4 * sizeof(void*))) {
        for (int i = 0; i < 4; ++i) {
            long long id = 0;
            if (!slots[i] || !ReadAt(slots[i], 0x80, &id) || id <= 0) continue;
            ++cats;
            tired = tired || MoundFloodHas("Cat", open, id);
        }
    }
    if (cats > 0) {
        if (MoundTrenchRookie()) ++cats;
        const int* food = SoapHouseFoodPtr();
        if (tired) { HouseYardNotice("A cat that already went out today needs to rest.", "REATTabClose"); return; }
        if (food && *food < cats * kFloodFoodPerCat) {
            char text[96];
            wsprintfA(text, "Not enough food for a second trip (%d needed).", cats * kFloodFoodPerCat);
            HouseYardNotice(text, "REATTabClose");
            return;
        }
    }
    g_original_depart_button(button);
}

void InstallMoundFloodlights(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip ||
        !PrologueMatches(base, kHouseButchBoxRva, kExpectedHouseButchBoxPrologue, sizeof(kExpectedHouseButchBoxPrologue)) ||
        !(PrologueMatches(base, kHouseInitRva, kExpectedHouseInitPrologue, sizeof(kExpectedHouseInitPrologue)) ||
          IsMewjectorHookEntry(base, kHouseInitRva)) ||
        !(PrologueMatches(base, kDepartButtonRva, kExpectedDepartButtonPrologue, sizeof(kExpectedDepartButtonPrologue)) ||
          IsMewjectorHookEntry(base, kDepartButtonRva))) {
        Log(kOwner, "floodlights: house bytes did not match; lights off");
        return;
    }
    g_house_butch_box = reinterpret_cast<HouseButchBoxFn>(base + kHouseButchBoxRva);
    void* original = nullptr;
    if (api.install_hook(kHouseInitRva, 0, reinterpret_cast<void*>(&Hook_HouseInit), &original, 40, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_house_init = reinterpret_cast<HouseInitFn>(original);
    }
    original = nullptr;
    if (api.install_hook(kDepartButtonRva, 0, reinterpret_cast<void*>(&Hook_DepartButton), &original, 40, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_depart_button = reinterpret_cast<DepartButtonFn>(original);
    }
    Log(kOwner, g_original_house_init && g_original_depart_button ? "floodlights: installed house hooks"
                                                                  : "floodlights: house hooks missing; lights off");
}
