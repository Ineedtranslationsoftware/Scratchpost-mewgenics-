#include "mound_order_codes.h"
constexpr int kOrderLines = 32;
constexpr int kOrderBits = 12;
constexpr int kOrderBasePrice = 27;
constexpr std::uint32_t kOrderSetPieceRva = 0xCD080;
constexpr std::uint32_t kOrderPartLookupRva = 0x7BDAC0;
constexpr unsigned char kOrderSetPiecePrologue[] = {0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x83, 0xEC, 0x28, 0x85, 0xD2,
                                                    0x75, 0x0F, 0x48, 0xC1, 0xEA, 0x20};
constexpr unsigned char kOrderPartLookupPrologue[] = {0x48, 0x89, 0x54, 0x24, 0x10, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x4C,
                                                      0x8B, 0xC9, 0x48, 0x8D, 0x4C};
using OrderSetPieceFn = void(__fastcall*)(void* cat, std::uint64_t part);
using OrderPartLookupFn = const char*(__fastcall*)(void* data, std::uint64_t part, std::uint64_t unused);
OrderSetPieceFn g_order_set_piece = nullptr;
OrderPartLookupFn g_order_part_lookup = nullptr;
struct OrderPart { int line, set_id, table_id; };
constexpr OrderPart kOrderParts[] = {{12, 10, 10}, {13, 0, 0}, {14, 1, 1}, {15, 2, 2}, {16, 0xB, 3}, {17, 0xC, 3},
                                     {18, 0xD, 4}, {19, 0xE, 4}, {20, 0xF, 6}, {21, 0x10, 6}, {22, 0x11, 7},
                                     {23, 0x12, 7}, {24, 0x13, 8}, {25, 0x14, 8}, {26, 9, 9}};

MoundCatDeathFn g_order_cat_death = nullptr;

bool MoundFosterEarReady() { return g_order_set_piece != nullptr; }
void MoundFosterEar(char* data) {
    g_order_set_piece(data, (std::uint64_t(10322) << 32) | 0x13u);
}
bool MoundOrderReady() {
    const auto& s = g_house_soap;
    return g_order_set_piece && g_order_part_lookup && s.cat_create && s.cat_init_random && s.scene_create_entity &&
           s.scene_add_house_cat && s.original_generate_strays && s.set_ability && s.set_passive && g_string_assign &&
           g_order_cat_death;
}
void InstallMoundOrder(std::uintptr_t base) {
    const unsigned char expectedDeath[]={0x48,0x83,0x89,0xf8,0xb,0x0,0x0,0x20,0x48,0x83,0xb9,0x40,0xc,0x0,0x0,0xff};
    if (PrologueMatches(base, 0xd3420, expectedDeath, sizeof(expectedDeath)))
        g_order_cat_death = reinterpret_cast<MoundCatDeathFn>(base + 0xd3420);
    if (PrologueMatches(base, kOrderSetPieceRva, kOrderSetPiecePrologue, sizeof(kOrderSetPiecePrologue)))
        g_order_set_piece = reinterpret_cast<OrderSetPieceFn>(base + kOrderSetPieceRva);
    if (PrologueMatches(base, kOrderPartLookupRva, kOrderPartLookupPrologue, sizeof(kOrderPartLookupPrologue)))
        g_order_part_lookup = reinterpret_cast<OrderPartLookupFn>(base + kOrderPartLookupRva);
    if (!g_order_set_piece || !g_order_part_lookup) Log(kOwner, "order form: part setter or lookup bytes did not match");
}
char* MoundOrderCrate(void* house, void** yard) {
    void* const* pieces = nullptr;
    int count = 0;
    if (!g_setting_enable_wip || !house || !HouseRoomComponents(house, kFurniturePieceType, &pieces, &count))
        return nullptr;
    const auto reward = MoundRewardAt(6, 1);
    for (int i = 0; i < count; ++i) {
        char* piece = static_cast<char*>(pieces[i]);
        if (HouseLawFurnitureMatches(piece, reward.item_id, yard) && IsYardRoomGrid(*yard)) return piece;
    }
    return nullptr;
}

bool MoundOrderAvailable() {
    void* yard = nullptr;
    return MoundOrderCrate(g_radio.house, &yard) != nullptr;
}

void MoundOrderTick(void* house, bool visible) {
    auto& o = g_overview;
    static void* previous = nullptr;
    static ULONGLONG next = 0;
    const auto now = GetTickCount64();
    if (!visible || house != previous) {
        o.order_available = o.show_order = false;
        o.order_edit = 0;
        o.paper_w = 0;
        next = 0;
        if (house != previous) for (int& value : o.order_vals) value = 0;
        previous = house;
    }
    if (!visible || now < next) return;
    next = now + 250;
    void* grid = nullptr;
    char* piece = MoundOrderCrate(house, &grid);
    void* transform = nullptr;
    double x = 0, y = 0;
    int cells[12] = {};
    const int n = piece ? HouseYardPieceCells(piece, cells, 12) : 0;
    const bool placed = n >= 2 && ReadAt(grid, 0x38, &transform) && transform &&
        ReadAt(transform, 0x80, &x) && ReadAt(transform, 0x88, &y);
    if (placed != o.order_available)
        Log(kOwner, placed ? "pickup: yard paper attached" : "pickup: yard paper removed");
    o.order_available = placed;
    if (!placed) {
        o.show_order = false;
        o.order_edit = 0;
        o.paper_w = 0;
        return;
    }
    int right = cells[0], bottom = cells[1];
    for (int i = 2; i + 1 < n; i += 2) {
        right = (std::max)(right, cells[i]);
        bottom = (std::min)(bottom, cells[i+1]);
    }
    o.crate_x = x + right + 0.5;
    o.crate_y = y + bottom;
}

int MoundOrderPartKind(int table_id, int frame) {
    if (frame >= 1 && frame <= 250) return 1;
    void* data = nullptr;
    if (frame < 251 || frame > 4000 || !g_order_part_lookup ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kCustomCatsGlobalRva), &data) || !data) return 0;
    const char* node = g_order_part_lookup(data, static_cast<std::uint32_t>(table_id) |
                                                     (static_cast<std::uint64_t>(frame) << 32), 0);
    int type = 0;
    return node && ReadAt(node, 0xA8, &type) && type != 0 ? 2 : 0;
}
int MoundOrderValue(const int* v, int line) {
    const int x = v[line - 1];
    if (x < 0) return -1;
    if (line <= 2) return x <= 2 ? x : -1;
    if (line == 3) return x >= 1 && x <= 100 ? x : -1;
    if (line <= 10) return x >= 1 && x <= 8 ? x : -1;
    if (line == 11) return x >= 1 && x <= 49 ? x : -1;
    if (line <= 26) {
        for (const auto& p : kOrderParts) if (p.line == line) return MoundOrderPartKind(p.table_id, x) ? x : -1;
        return -1;
    }
    if (line <= 30) return x >= 1 && x <= kOrderAbilityCount ? x : -1;
    return x >= 1 && x <= kOrderPassiveCount ? x : -1;
}
int MoundOrderPrice(const int* v) {
    double price = kOrderBasePrice;
    const int sex = MoundOrderValue(v, 1), likes = MoundOrderValue(v, 2), age = MoundOrderValue(v, 3);
    if (sex == 2) price += 20;
    price += likes == 0 ? 15 : likes == 1 ? 10 : likes == 2 ? 0 : 5;
    price += age > 0 ? (100 - age) / 5 : 5;
    double stats = 0;
    for (int line = 4; line <= 10; ++line) {
        const int x = MoundOrderValue(v, line);
        stats += x > 0 ? (x - 1) * (x - 1) * 0.5 : 2.0;
    }
    price += std::floor(stats);
    if (MoundOrderValue(v, 11) > 0) price += 1;
    for (const auto& p : kOrderParts) {
        const int x = MoundOrderValue(v, p.line);
        if (x > 0) price += MoundOrderPartKind(p.table_id, x) == 2 ? (p.line == 12 ? 1 : 12) : 1;
    }
    for (int line = 27; line <= 30; ++line) if (MoundOrderValue(v, line) > 0) price += 12;
    for (int line = 31; line <= 32; ++line) if (MoundOrderValue(v, line) > 0) price += 15;
    return price < 1 ? 1 : static_cast<int>(price);
}

void MoundOrderFlag(char* out, const char* kind, long long day, int line = 0, int bit = 0) {
    wsprintfA(out, "REATOrd%s_%I64d_%d_%d", kind, day, line, bit);
}
bool MoundOrderHas(const char* kind, long long day, int line = 0, int bit = 0) {
    char f[80]; MoundOrderFlag(f, kind, day, line, bit); return SaveHasFlag(f);
}
int MoundOrderSentToday() {
    const long long day = SoapCurrentDay();
    return day >= 0 && MoundOrderHas("Paid", day) && !MoundOrderHas("Done", day) ? 1 : 0;
}
void MoundOrderSend(const int* v) {
    const long long day = SoapCurrentDay();
    int* coins = HouseCoins();
    if (!MoundOrderReady() || !MoundOrderAvailable() || day < 0 || !coins) return;
    if (MoundOrderHas("Paid", day)) { HouseYardNotice("One order a day.", "REATTabClose"); return; }
    const int price = MoundOrderPrice(v);
    if (*coins < price) { HouseYardNotice("Not enough coins for this order.", "REATTabClose"); return; }
    *coins -= price;
    char f[80];
    for (int line = 1; line <= kOrderLines; ++line) {
        const int stored = MoundOrderValue(v, line) + 1;
        for (int bit = 0; bit < kOrderBits; ++bit) {
            if (stored & (1 << bit)) { MoundOrderFlag(f, "B", day, line, bit); SaveSetFlag(f); }
        }
    }
    MoundOrderFlag(f, "Paid", day); SaveSetFlag(f);
    char line[64]; wsprintfA(line, "order form: paid %d coins", price); Log(kOwner, line);
    HouseYardNotice("Order sent. It arrives tomorrow morning.", "REATTabClose");
}

bool MoundOrderClearSlot(char* slot, bool passive) {
    if (!IsWritableAddress(slot, passive ? kPassiveArrayStride : kAbilityArrayStride)) return false;
    g_string_assign(slot, "None", 4);
    if (passive) *reinterpret_cast<int*>(slot + 0x20) = 1;
    return true;
}
bool MoundOrderMakeCat(void* house, const int* v, long long day) {
    const auto& s = g_house_soap;
    void* director = nullptr; void* cats = nullptr; void* holder = nullptr; void* scene = nullptr;
    if (!ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &director) || !director ||
        !ReadAt(director, kProgressCatsOffset, &cats) || !cats || !ReadAt(house, 0x18, &holder) || !holder ||
        !ReadAt(holder, 0x08, &scene) || !scene || !IsReadableAddress(scene, 0x4B1) || static_cast<const char*>(scene)[0x4B0] != 0)
        return false;
    char* cat = static_cast<char*>(s.cat_create(cats, 0, 3));
    if (!cat || !IsWritableAddress(cat, 0xC58)) return false;
    const int sex = MoundOrderValue(v, 1);
    s.cat_init_random(cat, 0, sex >= 0 ? sex : 3, 0);
    const int likes = MoundOrderValue(v, 2);
    if (likes >= 0) *reinterpret_cast<double*>(cat + 0xBC0) = likes == 0 ? 0.0 : likes == 1 ? 0.5 : 1.0;
    const int age = MoundOrderValue(v, 3);
    if (age > 0) *reinterpret_cast<long long*>(cat + 0xC38) = day - age;
    int* stats = reinterpret_cast<int*>(cat + kCatDataBaseStatsOffset);
    for (int i = 0; i < kCatBaseStatCount; ++i) {
        const int x = MoundOrderValue(v, 4 + i);
        if (x > 0) stats[i] = x;
    }
    const int palette = MoundOrderValue(v, 11);
    if (palette > 0) *reinterpret_cast<int*>(cat + 0x7C) = palette;
    for (const auto& p : kOrderParts) {
        const int x = MoundOrderValue(v, p.line);
        if (x > 0) g_order_set_piece(cat, static_cast<std::uint32_t>(p.set_id) | (static_cast<std::uint64_t>(x) << 32));
    }
    bool abilities = false, passives = false;
    for (int line = 27; line <= 30; ++line) abilities = abilities || MoundOrderValue(v, line) > 0;
    for (int line = 31; line <= 32; ++line) passives = passives || MoundOrderValue(v, line) > 0;
    if (abilities) for (int k = 0; k < kInheritedSlots; ++k) MoundOrderClearSlot(cat + kAbilityArrayOffset + k * kAbilityArrayStride, false);
    if (passives) for (int k = 0; k < 2; ++k) MoundOrderClearSlot(cat + kPassiveArrayOffset + k * kPassiveArrayStride, true);
    for (int line = 27; line <= 30; ++line) { const int x = MoundOrderValue(v, line); if (x > 0) SoapTeachAbility(cat, kOrderAbilities[x - 1]); }
    for (int line = 31; line <= 32; ++line) { const int x = MoundOrderValue(v, line); if (x > 0) SoapTeachPassive(cat, kOrderPassives[x - 1], 0, 2); }
    void* ent = s.scene_create_entity(scene);
    char* hc = ent ? static_cast<char*>(s.scene_add_house_cat(scene, ent, cat + 0xC48)) : nullptr;
    if (!hc) return false;
    double sx = 0.0, sy = 0.0; char* tr = nullptr;
    if (ReadAt(house, 0x90, &sx) && ReadAt(house, 0x98, &sy) && ReadAt(hc, 0x40, &tr) && tr && IsWritableAddress(tr + 0x80, 24)) {
        *reinterpret_cast<double*>(tr + 0x80) = sx + 1.2;
        *reinterpret_cast<double*>(tr + 0x88) = sy;
        *reinterpret_cast<double*>(tr + 0x90) = 0.0;
    }
    const bool dead = age > 0 && static_cast<int>(BondRoll(100)) < age;
    if (dead) g_order_cat_death(cat);
    char line[96]; wsprintfA(line, "order form: the ordered cat arrived%s", dead ? " dead" : "");
    Log(kOwner, line);
    return true;
}
void MoundOrderDeliver(void* house) {
    if (!g_setting_enable_wip || !MoundOrderReady() || !house) return;
    const long long today = SoapCurrentDay();
    for (long long day = today; day >= today - 1 && day >= 0; --day) {
        if (!MoundOrderHas("Paid", day) || MoundOrderHas("Done", day)) continue;
        int v[kOrderLines];
        for (int line = 1; line <= kOrderLines; ++line) {
            int stored = 0;
            for (int bit = 0; bit < kOrderBits; ++bit) if (MoundOrderHas("B", day, line, bit)) stored |= 1 << bit;
            v[line - 1] = stored - 1;
        }
        char f[80]; MoundOrderFlag(f, "Done", day); SaveSetFlag(f);
        MoundOrderMakeCat(house, v, today);
    }
}
