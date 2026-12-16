#include "mound_purge_parts.h"
#include "mound_last_items_rva.h"
constexpr int kCatHealthStateOffset = 0x7A8;
constexpr int kCatDeathDayOffset = 0xC40;
constexpr int kCatFertilityOffset = 0xBF0;
constexpr int kCatPaletteOffset = kCatLookOffset + kCatLookPaletteOffset;
constexpr std::uint64_t kCatFlagKeepRecord = 1, kCatFlagRetired = 2, kCatFlagHungry = 4, kCatFlagGone = 0x10, kCatFlagDead = 0x20;
using KitCloneFn = char*(__fastcall*)(void* cats, long long id, char copy_items);
KitCloneFn g_kit_clone = nullptr;

void InstallMoundLastItems(std::uintptr_t base) {
    if (PrologueMatches(base, kKitCloneRva, kExpectedKitClone, sizeof(kExpectedKitClone)))
        g_kit_clone = reinterpret_cast<KitCloneFn>(base + kKitCloneRva);
    else Log(kOwner, "copy stamp: the game's clone bytes did not match; stamp off");
}

std::uint64_t KitCatFlags(const char* data) {
    std::uint64_t flags = 0;
    ReadAt(data, kMoundCatFlagsOffset, &flags);
    return flags;
}
void* KitHouseScene(void* house) {
    void* holder = nullptr;
    void* scene = nullptr;
    return house && ReadAt(house, 0x18, &holder) && holder && ReadAt(holder, 0x08, &scene) && scene &&
           IsReadableAddress(scene, 0x4B1) && static_cast<const char*>(scene)[0x4B0] == 0 ? scene : nullptr;
}
bool KitHouseReady() {
    return g_house_soap.scene_create_entity && g_house_soap.scene_add_house_cat && g_house_rooms.ready && g_house_rooms.add;
}
char* KitAddHouseCat(void* house, char* data, void* room, const double* at) {
    void* scene = KitHouseScene(house);
    const auto& s = g_house_soap;
    void* entity = scene ? s.scene_create_entity(scene) : nullptr;
    char* cat = entity ? static_cast<char*>(s.scene_add_house_cat(scene, entity, data + kCatDataCatIdOffset)) : nullptr;
    char* to = nullptr;
    double door[3] = {};
    if (!cat) return nullptr;
    if (!room && ReadAt(house, 0x90, &door[0]) && ReadAt(house, 0x98, &door[1])) {
        door[0] += 1.2;
        at = door;
    }
    if (at && ReadAt(cat, 0x40, &to) && to && IsWritableAddress(to + 0x80, 24)) MemoryCopyBytes(to + 0x80, at, 24);
    if (room && IsWritableAddress(cat + kHouseCatHolderOffset, sizeof(void*))) {
        *reinterpret_cast<void**>(cat + kHouseCatHolderOffset) = room;
        g_house_rooms.add(room, cat);
    }
    return cat;
}
bool KitLivingAdult(const char* actor, const char* data, long long id) {
    return actor && data && !data[kCatDataDeadOffset] && g_core_is_kitten && !g_core_is_kitten(data) &&
           !MoundCatAwayForNight(data) && !SoapIsCatEscaped(id);
}

struct PurgePart { int set_id, table, offset; };
constexpr PurgePart kPurgeParts[] = {
    {0, 0, 0x90}, {1, 1, 0xE4}, {2, 2, 0x138}, {0xB, 3, 0x18C}, {0xC, 3, 0x1E0}, {0xD, 4, 0x234}, {0xE, 4, 0x288},
    {0xF, 6, 0x2DC}, {0x10, 6, 0x330}, {0x11, 7, 0x384}, {0x12, 7, 0x3D8}, {0x13, 8, 0x42C}, {0x14, 8, 0x480},
    {9, 9, 0x4D4}, {10, 10, 0x78}};
constexpr int kPurgePartCount = sizeof(kPurgeParts) / sizeof(kPurgeParts[0]);
const PurgeTable* PurgeTableFor(int table) {
    for (const auto& t : kPurgeTables) if (t.table == table) return &t;
    return nullptr;
}
bool PurgeBadFrame(int table, int frame) {
    const auto* t = PurgeTableFor(table);
    for (int i = 0; t && i < t->bad_count; ++i) if (t->bad[i] == frame) return true;
    return false;
}
bool PurgeBirthDisorder(const char* slot) {
    for (const char* id : kPurgeBirthDisorders) if (StdStringEquals(slot, id)) return true;
    return false;
}
char* PurgeDisorderSlot(char* data, int i) { return data + kCatDataDisorderSlotsOffset + i * kCatDataPassiveSlotSize; }
int PurgeCount(char* data) {
    int count = 0, frame = 0;
    for (const auto& p : kPurgeParts) if (ReadAt(data, p.offset, &frame) && PurgeBadFrame(p.table, frame)) ++count;
    for (int i = 0; i < kCatDataDisorderSlotCount; ++i) if (PurgeBirthDisorder(PurgeDisorderSlot(data, i))) ++count;
    return count;
}
const char* PurgeNewDisorder(const char* data) {
    for (int tries = 0; tries < 60; ++tries) {
        const char* id = MoundPickNewDisorder(data);
        bool birth = false;
        for (const char* defect : kPurgeBirthDisorders) birth = birth || TextEquals(defect, id ? id : "");
        if (!id || !birth) return id;
    }
    return nullptr;
}
bool PurgeRoomForDisorder(char* data) {
    if (SoapFirstOpenPassiveSlot(data, 2, 4) >= 0) return true;
    for (int i = 0; i < kCatDataDisorderSlotCount; ++i) if (PurgeBirthDisorder(PurgeDisorderSlot(data, i))) return true;
    return false;
}
bool PurgeReady() {
    return g_order_set_piece && g_string_assign && g_house_soap.set_passive && g_game_string_destroy;
}
int PurgeGoodFrame(int table) {
    const auto* t = PurgeTableFor(table);
    return t && t->good_count ? t->good[BondRoll(t->good_count)] : 0;
}
void PurgeSetPart(char* data, int set_id, int frame) {
    g_order_set_piece(data, static_cast<std::uint32_t>(set_id) | (static_cast<std::uint64_t>(frame) << 32));
}
bool PurgeUse(long long id) {
    char* data = HouseClassData(id);
    if (!PurgeReady() || !data || data[kCatDataDeadOffset] || !IsWritableAddress(data, kCatDataSize) || !PurgeCount(data) ||
        !PurgeRoomForDisorder(data)) return false;
    const char* disorder = PurgeNewDisorder(data);
    if (!disorder) return false;
    int fixed = 0, cured = 0, last_table = -1, last_bad = 0, last_good = 0;
    for (const auto& p : kPurgeParts) {
        int frame = 0;
        if (!ReadAt(data, p.offset, &frame) || !PurgeBadFrame(p.table, frame)) continue;
        const int good = p.table == last_table && frame == last_bad ? last_good : PurgeGoodFrame(p.table);
        if (!good) continue;
        last_table = p.table;
        last_bad = frame;
        last_good = good;
        PurgeSetPart(data, p.set_id, good);
        ++fixed;
    }
    for (int i = 0; i < kCatDataDisorderSlotCount; ++i) {
        char* slot = PurgeDisorderSlot(data, i);
        if (!PurgeBirthDisorder(slot)) continue;
        g_string_assign(slot, "None", 4);
        *reinterpret_cast<int*>(slot + 0x20) = 1;
        ++cured;
        const int start = BondRoll(kPurgePartCount);
        for (int k = 0; k < kPurgePartCount; ++k) {
            const auto& p = kPurgeParts[(start + k) % kPurgePartCount];
            int frame = 0;
            const int good = ReadAt(data, p.offset, &frame) && frame > 0 && frame < 300 ? PurgeGoodFrame(p.table) : 0;
            if (!good) continue;
            PurgeSetPart(data, p.set_id, good);
            break;
        }
    }
    const bool learned = HouseLawAddDisorder(data, disorder, false);
    char line[128];
    wsprintfA(line, "purge kit: cat %I64d parts=%d disorders=%d new disorder=%d", id, fixed, cured, learned);
    Log(kOwner, line);
    return fixed + cured > 0;
}

void LardFlag(char* out, long long id) { wsprintfA(out, "REATMega_%I64d", id); }
bool LardIsMega(long long id) {
    char flag[64];
    if (!g_setting_enable_wip || id <= 0) return false;
    LardFlag(flag, id);
    return SaveHasFlag(flag);
}
void ShovelFlag(char* out, long long id) { wsprintfA(out, "REATTwiceBorn_%I64d", id); }
bool ShovelTwiceBorn(long long id) {
    char flag[64];
    ShovelFlag(flag, id);
    return SaveHasFlag(flag);
}

constexpr int kMaxTwins = 32, kTwinIdBits = 40;
struct TwinPair {
    long long id[2];
    int injuries[12];
    char disorders[kCatDataDisorderSlotCount][kIdBufSize];
    bool known, cut;
};
struct TwinState { void* director; TwinPair pairs[kMaxTwins]; int count; };
TwinState g_twins = {};
TwinState g_twins_before = {};
void TwinLoad() {
    auto& t = g_twins;
    g_twins_before = t;
    MemoryZeroBytes(&t, sizeof(t));
    t.director = PostCreatorDirector();
    char flag[64];
    while (t.director && t.count < kMaxTwins) {
        wsprintfA(flag, "REATTwin_%d", t.count);
        if (!SaveHasFlag(flag)) break;
        auto& p = t.pairs[t.count];
        for (int side = 0; side < 2; ++side) for (int bit = 0; bit < kTwinIdBits; ++bit) {
            wsprintfA(flag, "REATTwin_%d_%d_%d", t.count, side, bit);
            if (SaveHasFlag(flag)) p.id[side] |= 1LL << bit;
        }
        const auto& old = g_twins_before.pairs[t.count];
        if (g_twins_before.director == t.director && old.known && old.id[0] == p.id[0] && old.id[1] == p.id[1]) p = old;
        wsprintfA(flag, "REATTwinCut_%d", t.count);
        p.cut = SaveHasFlag(flag);
        ++t.count;
    }
}
void TwinStore(long long a, long long b) {
    const int n = g_twins.count;
    char flag[64];
    const long long ids[2] = {a, b};
    for (int side = 0; side < 2; ++side) for (int bit = 0; bit < kTwinIdBits; ++bit) if ((ids[side] >> bit) & 1) {
        wsprintfA(flag, "REATTwin_%d_%d_%d", n, side, bit);
        SaveSetFlag(flag);
    }
    wsprintfA(flag, "REATTwin_%d", n);
    SaveSetFlag(flag);
    TwinLoad();
}
int TwinIndex(long long id) {
    for (int i = 0; i < g_twins.count; ++i) if (g_twins.pairs[i].id[0] == id || g_twins.pairs[i].id[1] == id) return i;
    return -1;
}
int TwinMerge(bool known, int last, int a, int b) {
    if (a == b) return a;
    const int merged = known ? a + b - last : a > b ? a : b;
    return merged > 0 ? merged : 0;
}
void TwinSetInjury(char* data, int kind, int want) {
    CatInjuryFn heal = g_bond_remove_injury ? g_bond_remove_injury : g_house_class.remove_injury;
    const volatile int* counts = reinterpret_cast<const volatile int*>(data + kCatDataInjuryCountsOffset);
    for (int guard = 0; guard < 24 && counts[kind] != want; ++guard) {
        const int before = counts[kind];
        GameString name = {};
        if (!InitGameString(&name, kHouseInjuryNames[kind])) return;
        (before < want ? g_house_class.add_injury : heal)(data, &name);
        if (counts[kind] == before) return;
    }
}
void TwinReadDisorder(char* data, int i, char (&out)[kIdBufSize]) {
    out[0] = 0;
    if (!StdStringReadValue(PurgeDisorderSlot(data, i), out, sizeof(out)) || !out[0]) lstrcpynA(out, "None", sizeof(out));
}
void TwinSetDisorder(char* data, int i, const char* id) {
    if (TextEquals(id, "None")) {
        char* slot = PurgeDisorderSlot(data, i);
        g_string_assign(slot, "None", 4);
        *reinterpret_cast<int*>(slot + 0x20) = 1;
        return;
    }
    GameString name = {};
    if (!InitGameString(&name, id)) return;
    g_house_soap.set_passive(data, &name, 2 + i, 1);
    g_game_string_destroy(&name);
}
bool StampReady() {
    return g_kit_clone && KitHouseReady() && g_order_cat_death && g_house_class.add_injury && g_string_assign &&
           (g_bond_remove_injury || g_house_class.remove_injury) && g_house_soap.set_passive && g_game_string_destroy;
}
void TwinSync(bool reload) {
    auto& t = g_twins;
    if (!g_setting_enable_wip || !PostCreatorDirector()) return;
    if (reload || t.director != PostCreatorDirector()) TwinLoad();
    if (!t.count || !StampReady()) return;
    for (int n = 0; n < t.count; ++n) {
        auto& p = t.pairs[n];
        if (p.cut) continue;
        char* a = HouseClassData(p.id[0]);
        char* b = HouseClassData(p.id[1]);
        if (!a || !b || a == b || !IsWritableAddress(a, kCatDataSize) || !IsWritableAddress(b, kCatDataSize)) continue;
        const bool dead_a = a[kCatDataDeadOffset] != 0, dead_b = b[kCatDataDeadOffset] != 0;
        if (dead_a && dead_b) continue;
        if (dead_a || dead_b) {
            g_order_cat_death(dead_a ? b : a);
            char name[192] = {}, text[256];
            BondCatName(p.id[dead_a ? 1 : 0], name, sizeof(name));
            _snprintf_s(text, sizeof(text), _TRUNCATE, "%s died with their twin.", name);
            if (HouseScreenUp()) HouseYardNotice(text, "REATTabClose");
            Log(kOwner, "copy stamp: one twin died, so did the other");
            continue;
        }
        const volatile int* in_a = reinterpret_cast<const volatile int*>(a + kCatDataInjuryCountsOffset);
        const volatile int* in_b = reinterpret_cast<const volatile int*>(b + kCatDataInjuryCountsOffset);
        for (int k = 0; k < 12; ++k) {
            if (in_a[k] != in_b[k]) {
                const int want = TwinMerge(p.known, p.injuries[k], in_a[k], in_b[k]);
                TwinSetInjury(a, k, want);
                TwinSetInjury(b, k, want);
            }
            p.injuries[k] = in_a[k] < in_b[k] ? in_a[k] : in_b[k];
        }
        for (int i = 0; i < kCatDataDisorderSlotCount; ++i) {
            char da[kIdBufSize], db[kIdBufSize];
            TwinReadDisorder(a, i, da);
            TwinReadDisorder(b, i, db);
            if (!TextEquals(da, db)) {
                const bool from_a = p.known ? !TextEquals(da, p.disorders[i]) : !TextEquals(da, "None");
                TwinSetDisorder(from_a ? b : a, i, from_a ? da : db);
                TwinReadDisorder(a, i, da);
            }
            lstrcpynA(p.disorders[i], da, kIdBufSize);
        }
        p.known = true;
    }
}
bool StampUse(void* house, char* actor, long long id) {
    char* data = HouseClassData(id);
    const auto* director = PostCreatorDirector();
    void* cats = nullptr;
    void* room = nullptr;
    char* from = nullptr;
    double at[3] = {};
    TwinLoad();
    if (!StampReady() || !data || !KitLivingAdult(actor, data, id) || TwinIndex(id) >= 0 || LardIsMega(id) ||
        g_twins.count >= kMaxTwins || !KitHouseScene(house) || !ReadAt(director, kProgressCatsOffset, &cats) || !cats ||
        !ReadAt(actor, kHouseCatHolderOffset, &room) || !room || !ReadAt(actor, 0x40, &from) || !from ||
        !IsReadableAddress(from + 0x80, 24)) return false;
    MemoryCopyBytes(at, from + 0x80, 24);
    char* twin = g_kit_clone(cats, id, 0);
    long long twin_id = 0;
    if (!twin || !ReadAt(twin, kCatDataCatIdOffset, &twin_id) || twin_id <= 0 || twin_id == id) {
        Log(kOwner, "copy stamp: the game made no copy");
        return false;
    }
    if (!KitAddHouseCat(house, twin, room, at)) {
        Log(kOwner, "copy stamp: the copy could not enter the house");
        return false;
    }
    if (ShovelTwiceBorn(id)) {
        char flag[64];
        ShovelFlag(flag, twin_id);
        SaveSetFlag(flag);
    }
    TwinStore(id, twin_id);
    char line[96];
    wsprintfA(line, "copy stamp: cat %I64d copied as %I64d", id, twin_id);
    Log(kOwner, line);
    return true;
}

constexpr int kShovelMaxRows = 60, kShovelScanStep = 200, kShovelPalette = 70;
struct ShovelScan { void* director; long long next; long long found[kShovelMaxRows]; int count; bool running; };
ShovelScan g_shovel = {};
bool ShovelReady() {
    return g_law_remove_house_corpse && KitHouseReady() && g_core_is_kitten && g_house_soap.set_passive &&
           g_string_assign && g_game_string_destroy;
}
bool ShovelCanRaise(const char* data, long long id) {
    return data && id > 0 && data[kCatDataDeadOffset] && !ShovelTwiceBorn(id);
}
void ShovelOpen() {
    g_shovel = {};
    g_shovel.director = PostCreatorDirector();
    g_shovel.running = ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kKitNextCatIdRva), &g_shovel.next) &&
                       g_shovel.next > 0;
}
void ShovelStep() {
    auto& s = g_shovel;
    if (!s.running || s.director != PostCreatorDirector()) {
        s.running = false;
        return;
    }
    for (int i = 0; i < kShovelScanStep && s.next > 0 && s.count < kShovelMaxRows; ++i, --s.next) {
        const char* data = HouseClassData(s.next);
        if (ShovelCanRaise(data, s.next)) s.found[s.count++] = s.next;
    }
    if (s.next <= 0 || s.count >= kShovelMaxRows) s.running = false;
}
void KitGravesOpen() { ShovelOpen(); }
int KitGraves(long long* out, int cap, bool* searching) {
    ShovelStep();
    int n = 0;
    for (; n < g_shovel.count && n < cap; ++n) out[n] = g_shovel.found[n];
    *searching = g_shovel.running;
    return n;
}
int ShovelAdultAge(long long age) { return age < 2 ? 2 : age > 5 ? 5 : static_cast<int>(age); }
void ShovelForget(void* house, long long id) {
    void* const* cats = nullptr;
    int count = 0;
    if (HouseRoomComponents(house, kHouseCatComponentType, &cats, &count)) for (int i = 0; i < count; ++i) {
        long long other = 0, love = 0, hate = 0;
        if (!cats[i] || !ReadAt(cats[i], kHouseCatIdOffset, &other) || other <= 0) continue;
        char* data = SoapCatData(other);
        if (!data) continue;
        if (ReadAt(data, kBondLovesOffset, &love) && love == id) SoapSetLoves(data, -1, 0.0);
        if (ReadAt(data, kBondHatesOffset, &hate) && hate == id) SoapSetHates(data, -1, 0.0);
    }
    const int known = BondIndex(id);
    if (known >= 0) BondClearSlot(known);
}
bool ShovelUse(void* house, char* actor, long long id) {
    char* data = HouseClassData(id);
    const long long day = SoapCurrentDay();
    if (!ShovelReady() || day < 0 || !KitHouseScene(house) || !ShovelCanRaise(data, id) ||
        !IsWritableAddress(data, kCatDataSize)) return false;
    const std::uint64_t before = KitCatFlags(data);
    void* room = nullptr;
    char* from = nullptr;
    double at[3] = {};
    if (actor) {
        if (!ReadAt(actor, kHouseCatHolderOffset, &room) || !room || !ReadAt(actor, 0x40, &from) || !from ||
            !IsReadableAddress(from + 0x80, 24)) return false;
        MemoryCopyBytes(at, from + 0x80, 24);
        *reinterpret_cast<std::uint64_t*>(data + kMoundCatFlagsOffset) |= kCatFlagKeepRecord;
        g_law_remove_house_corpse(actor);
        data = HouseClassData(id);
        if (!data) {
            Log(kOwner, "shovel: the record went with the corpse");
            return false;
        }
    }
    long long born = 0, died = 0;
    ReadAt(data, kBondBirthDayOffset, &born);
    ReadAt(data, kCatDeathDayOffset, &died);
    *reinterpret_cast<std::uint64_t*>(data + kMoundCatFlagsOffset) = before & ~(kCatFlagDead | kCatFlagGone | kCatFlagHungry);
    *reinterpret_cast<int*>(data + kCatHealthStateOffset) = 0x3FFFFFFF;
    for (int i = 4; i < 7; ++i) data[kCatHealthStateOffset + i] = 0;
    *reinterpret_cast<int*>(data + kCatHealthStateOffset + 8) = 0;
    *reinterpret_cast<long long*>(data + kBondBirthDayOffset) = day - ShovelAdultAge((died < 0 ? day : died) - born);
    *reinterpret_cast<long long*>(data + kCatDeathDayOffset) = -1;
    *reinterpret_cast<int*>(data + kMoundCatStageOffset) = 1;
    double& fertility = *reinterpret_cast<double*>(data + kCatFertilityOffset);
    if (!(fertility >= 1.0)) fertility = 1.0;
    reinterpret_cast<int*>(data + kCatDataBaseStatsOffset)[2] += 2;
    *reinterpret_cast<int*>(data + kCatPaletteOffset) = kShovelPalette;
    SoapSetLoves(data, -1, 0.0);
    SoapSetHates(data, -1, 0.0);
    ShovelForget(house, id);
    const char* disorder = MoundPickNewDisorder(data);
    if (disorder) HouseLawAddDisorder(data, disorder, true);
    char flag[64];
    ShovelFlag(flag, id);
    SaveSetFlag(flag);
    TwinLoad();
    const int twin = TwinIndex(id);
    if (twin >= 0) {
        wsprintfA(flag, "REATTwinCut_%d", twin);
        SaveSetFlag(flag);
        g_twins.pairs[twin].cut = true;
    }
    const bool home = KitAddHouseCat(house, data, room, room ? at : nullptr) != nullptr;
    char line[112];
    wsprintfA(line, "shovel: cat %I64d is back%s", id, home ? "" : ", but it has no house cat yet");
    Log(kOwner, line);
    g_shovel = {};
    return true;
}
void ShovelAshes(void* house) {
    void* const* cats = nullptr;
    int count = 0, n = 0;
    char* ashes[8];
    if (!g_setting_enable_wip || !house || !g_law_remove_house_corpse ||
        !HouseRoomComponents(house, kHouseCatComponentType, &cats, &count)) return;
    for (int i = 0; i < count && n < 8; ++i) {
        char* cat = static_cast<char*>(cats[i]);
        long long id = 0;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] || !cat[kHouseCatHomeOffset] ||
            cat[kHouseCatHeldOffset] || !ReadAt(cat, kHouseCatIdOffset, &id) || id <= 0) continue;
        const char* data = SoapCatData(id);
        if (data && data[kCatDataDeadOffset] && ShovelTwiceBorn(id)) ashes[n++] = cat;
    }
    for (int i = 0; i < n; ++i) {
        long long id = 0;
        char name[192] = {}, text[256];
        ReadAt(ashes[i], kHouseCatIdOffset, &id);
        BondCatName(id, name, sizeof(name));
        g_law_remove_house_corpse(ashes[i]);
        _snprintf_s(text, sizeof(text), _TRUNCATE, "%s turned to ash.", name);
        HouseYardNotice(text, "REATTabClose");
        Log(kOwner, "shovel: a Twice-Born cat turned to ash");
    }
}

constexpr int kLardFood = 20, kMaxLard = 16;
constexpr double kLardMeals = 5.0, kLardRetiredMeals = 2.0, kLardComfort = 4.0, kLardHouseScale = 1.6;
constexpr const char* kLardUnit = "REATMegacat";
struct LardCat { long long id; char* actor; void* grid; double set; bool retired; };
struct LardState { void* house; LardCat cats[kMaxLard]; int count; };
LardState g_lard = {};
bool LardReady() {
    return g_original_unit_setup && g_original_depart_button && g_house_butch_box && g_core_is_kitten && g_string_assign &&
           g_mound_room_effects && g_mound_add_stat && HouseLawDesertReady() && MoundBreedingRewardReady();
}
bool LardCanEat(const char* actor, const char* data, long long id) {
    return KitLivingAdult(actor, data, id) && !LardIsMega(id) && !(KitCatFlags(data) & kCatFlagRetired);
}
bool LardActive() {
    for (int i = 0; i < g_lard.count; ++i) if (!g_lard.cats[i].retired) return true;
    return false;
}
int LardSleepersIn(const LardState& s, const void* grid) {
    int n = 0;
    for (int i = 0; grid && i < s.count; ++i) if (s.cats[i].grid == grid) ++n;
    return n;
}
void LardTick(void* house) {
    LardState next = {};
    next.house = house;
    void* const* cats = nullptr;
    int count = 0;
    if (!HouseRoomComponents(house, kHouseCatComponentType, &cats, &count)) return;
    const LardState old = g_lard.house == house ? g_lard : LardState{};
    for (int i = 0; i < count && next.count < kMaxLard; ++i) {
        char* cat = static_cast<char*>(cats[i]);
        long long id = 0;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] || !cat[kHouseCatHomeOffset] ||
            !ReadAt(cat, kHouseCatIdOffset, &id) || !LardIsMega(id)) continue;
        const char* data = SoapCatData(id);
        if (!data || data[kCatDataDeadOffset]) continue;
        LardCat& c = next.cats[next.count++];
        c = {id, cat, nullptr, 0.0, (KitCatFlags(data) & kCatFlagRetired) != 0};
        for (int k = 0; k < old.count; ++k) if (old.cats[k].actor == cat && old.cats[k].id == id) c.set = old.cats[k].set;
        if (!c.retired || cat[kHouseCatHeldOffset]) continue;
        ReadAt(cat, kHouseCatHolderOffset, &c.grid);
        int state = 0;
        if (ReadAt(cat, kHouseCatStateOffset, &state) && (state == 2 || state == 7) &&
            IsWritableAddress(cat + kHouseCatTimerOffset, sizeof(double))) {
            *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 6;
            *reinterpret_cast<double*>(cat + kHouseCatTimerOffset) = 120.0;
        }
    }
    g_lard = next;
    void* const* rooms = nullptr;
    int room_count = 0;
    if ((old.count || next.count) && HouseRoomComponents(house, kRoomGridComponent, &rooms, &room_count))
        for (int i = 0; i < room_count; ++i)
            if (rooms[i] && LardSleepersIn(next, rooms[i]) != LardSleepersIn(old, rooms[i])) MoundRefreshFort(rooms[i]);
}
double LardRoomComfort(const void* grid) { return g_lard.house == g_radio.house ? kLardComfort * LardSleepersIn(g_lard, grid) : 0.0; }
double LardMeals(const void* data) {
    const long long id = data ? BondDataId(data) : 0;
    if (!LardIsMega(id)) return 1.0;
    return KitCatFlags(static_cast<const char*>(data)) & kCatFlagRetired ? kLardRetiredMeals : kLardMeals;
}
double LardScaleStep(double now, double* set) {
    if (!(now > 0.0005 && now < 10.0) || (*set != 0.0 && std::abs(now - *set) <= 1e-9)) return 1.0;
    *set = now * kLardHouseScale;
    return kLardHouseScale;
}
void LardAfterUpdate(void* house_cat) {
    for (int i = 0; i < g_lard.count; ++i) {
        LardCat& c = g_lard.cats[i];
        long long id = 0;
        char* tr = nullptr;
        if (c.actor != house_cat) continue;
        if (!ReadAt(house_cat, kHouseCatIdOffset, &id) || id != c.id || !ReadAt(house_cat, 0x40, &tr) || !tr ||
            !IsWritableAddress(tr + 0x98, 2 * sizeof(double))) return;
        double* scale = reinterpret_cast<double*>(tr + 0x98);
        const double by = LardScaleStep(std::abs(scale[1]), &c.set);
        if (by != 1.0) {
            scale[0] *= by;
            scale[1] *= by;
        }
        return;
    }
}
void LardUnitSetup(void* name, const void* data) {
    long long id = 0;
    if (!g_setting_enable_wip || !name || !data || !g_string_assign || !IsReadableAddress(name, 0x20) ||
        !StdStringEquals(static_cast<const char*>(name), "PlayerCat") || !ReadAt(data, kCatDataCatIdOffset, &id) ||
        !LardIsMega(id)) return;
    g_string_assign(name, kLardUnit, StringLength(kLardUnit));
    Log(kOwner, "dino lard: a Megacat enters the battle");
}
bool LardSeatsBlocked(void* house) {
    char* box = g_setting_enable_wip && house && g_house_butch_box ? g_house_butch_box(house) : nullptr;
    void* const* slots = nullptr;
    int seats = 0;
    if (!box || !ReadAt(box, kButchBoxSlotsOffset, &slots) || !slots || !IsReadableAddress(slots, 4 * sizeof(void*))) return false;
    for (int i = 0; i < 4; ++i) {
        long long id = 0;
        if (slots[i] && ReadAt(slots[i], 0x80, &id) && id > 0) seats += LardIsMega(id) ? 2 : 1;
    }
    return seats > 4;
}
bool LardUse(void* house, char* actor, long long id) {
    char* data = HouseClassData(id);
    int* food = SoapHouseFoodPtr();
    if (!LardReady() || !data || !LardCanEat(actor, data, id) || LardActive() || !food || *food < kLardFood ||
        !IsWritableAddress(data + kCatDataBaseStatsOffset, kCatBaseStatCount * sizeof(int))) return false;
    char flag[64];
    LardFlag(flag, id);
    SaveSetFlag(flag);
    if (!SaveHasFlag(flag)) return false;
    *food -= kLardFood;
    int& con = reinterpret_cast<int*>(data + kCatDataBaseStatsOffset)[2];
    if (con > 0) con *= 2;
    LardTick(house);
    char line[96];
    wsprintfA(line, "dino lard: cat %I64d is a Megacat, base CON %d", id, con);
    Log(kOwner, line);
    return true;
}

void LastItemsTick(void* house) {
    static ULONGLONG next = 0;
    static void* last_house = nullptr;
    const ULONGLONG now = GetTickCount64();
    if (now < next && last_house == house) return;
    next = now + 500;
    TwinSync(last_house != house);
    last_house = house;
    ShovelAshes(house);
    LardTick(house);
}
void LastItemsAfterNight(void* house) {
    TwinSync(false);
    ShovelAshes(house);
}
bool LastItemReady(int kind) {
    return kind == 4 ? PurgeReady() : kind == 8 ? StampReady() : kind == 16 ? ShovelReady() : kind == 32 && LardReady();
}
bool LastItemCandidate(int kind, char* actor, char* data, long long id, int* note) {
    if (!LastItemReady(kind)) return false;
    if (kind == 4) {
        *note = data[kCatDataDeadOffset] || MoundCatAwayForNight(data) || SoapIsCatEscaped(id) ? 0 : PurgeCount(data);
        return *note > 0 && PurgeRoomForDisorder(data);
    }
    if (kind == 8) return KitLivingAdult(actor, data, id) && TwinIndex(id) < 0 && !LardIsMega(id);
    if (kind == 16) return ShovelCanRaise(data, id);
    return LardCanEat(actor, data, id) && !LardActive();
}
bool LastItemUse(int kind, void* house, char* actor, long long id) {
    return kind == 4 ? PurgeUse(id) : kind == 8 ? StampUse(house, actor, id) : kind == 16 ? ShovelUse(house, actor, id)
                                                                                    : kind == 32 && LardUse(house, actor, id);
}
