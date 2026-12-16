constexpr const char* kGearCard = "REATCreditCard";
constexpr int kCardPieceWorth = 10;
constexpr int kCardHouseShop = 0x7B;
constexpr int kCardItemType = 0x00;
constexpr int kCardItemSlot = 0x04;
constexpr int kCardItemCost = 0x08;
constexpr int kCardItemUid = 0x38;
struct CardPrice { void* shop; void* item; int type, slot; long long uid; int price; };
constexpr int kMaxCardPrices = 32;
CardPrice g_card_prices[kMaxCardPrices] = {};
int g_card_price_next = 0;
volatile LONG g_logged_card_free = 0;

char* CardOnCat(char* cat_data) {
    char* item = cat_data ? cat_data + kLawFirstEquipmentOffset + kTrinketSlot * kEquipmentBytes : nullptr;
    long long uid = 0;
    return item && ReadAt(item, 0, &uid) && uid > 0 && IsWritableAddress(item, kEquipmentBytes) &&
           StdStringEquals(item + 8, kGearCard) ? item : nullptr;
}

char* CardInParty() {
    const auto* director = PostCreatorDirector();
    if (!director) return nullptr;
    const CatTalkParty party = ReadCatTalkParty(director + kCatTalkPartyOffset);
    for (std::uint32_t i = 0; i < party.count; ++i) {
        if (char* card = CardOnCat(SoapCatData(static_cast<long long>(party.cats[i])))) return card;
    }
    return nullptr;
}

char* CardInBags() {
    void* inventory = MoundAdventureInventory();
    for (int loc = 0; loc < 3; ++loc) {
        char* map = MoundInventoryMap(inventory, loc);
        char* head = nullptr;
        char* node = nullptr;
        std::uint64_t size = 0;
        if (!map || !ReadAt(map, 8, &head) || !head || !ReadAt(map, 0x10, &size) || size > 32768 || !ReadAt(head, 0, &node)) continue;
        for (std::uint64_t n = 0; node && node != head && n < size; ++n) {
            if (!IsWritableAddress(node, 0x18 + kEquipmentBytes)) break;
            if (StdStringEquals(node + 0x18 + 8, kGearCard)) return node + 0x18;
            if (!ReadAt(node, 0, &node)) break;
        }
    }
    return nullptr;
}

CardPrice* CardPriceOf(void* shop, void* item) {
    const char* it = static_cast<const char*>(item);
    for (CardPrice& p : g_card_prices) {
        if (p.item == item && p.shop == shop && p.type == *reinterpret_cast<const int*>(it + kCardItemType) &&
            p.slot == *reinterpret_cast<const int*>(it + kCardItemSlot) &&
            p.uid == *reinterpret_cast<const long long*>(it + kCardItemUid)) return &p;
    }
    return nullptr;
}

bool CardRunShop(void* shop, void* item) {
    unsigned char house = 1;
    return shop && item && ReadAt(shop, kCardHouseShop, &house) && !house && IsWritableAddress(item, 0x40);
}

void CardShopRefresh(void* shop, void* item) {
    if (!g_setting_enable_wip || !CardRunShop(shop, item)) return;
    int* cost = reinterpret_cast<int*>(static_cast<char*>(item) + kCardItemCost);
    if (*cost <= 0 || !CardInParty()) return;
    CardPrice* p = CardPriceOf(shop, item);
    if (!p) {
        p = &g_card_prices[g_card_price_next];
        g_card_price_next = (g_card_price_next + 1) % kMaxCardPrices;
    }
    const char* it = static_cast<const char*>(item);
    *p = {shop, item, *reinterpret_cast<const int*>(it + kCardItemType), *reinterpret_cast<const int*>(it + kCardItemSlot),
          *reinterpret_cast<const long long*>(it + kCardItemUid), *cost};
    *cost = 0;
    LogOnce(&g_logged_card_free, kOwner, "credit card: a run shop charges nothing");
}

int CardShopPrice(void* shop, void* item) {
    if (!CardRunShop(shop, item) || *reinterpret_cast<int*>(static_cast<char*>(item) + kCardItemCost) != 0) return 0;
    const CardPrice* p = CardPriceOf(shop, item);
    return p ? p->price : 0;
}

void CardShopBought(int price) {
    if (price <= 0) return;
    char* card = CardInParty();
    if (!card) card = CardInBags();
    if (!card) return;
    int* bill = reinterpret_cast<int*>(card + kEquipmentAuxOffset);
    *bill = (*bill > 0 ? *bill : 0) + price;
    char line[96];
    wsprintfA(line, "credit card: %d coins on the bill, %d in all", price, *bill);
    Log(kOwner, line);
}

bool CardFurnitureTakeable(const char* record) {
    char id[128] = {};
    if (!record || !StdStringReadValue(record + 8, id, sizeof(id)) || IsSystemFloorMessId(id) ||
        std::strncmp(id, "reat_mound_", 11) == 0 || std::strncmp(id, "reat_yard_", 10) == 0) return false;
    const void* node = HouseFurnitureGonNode(id);
    return !node || !ReadGonBool(node, "special", false);
}

bool CardTakeFurniture(void* house) {
    void* const* pieces = nullptr;
    int count = 0;
    void* pick = nullptr;
    int seen = 0;
    if (g_house_class.original_corpse && HouseRoomComponents(house, kFurniturePieceType, &pieces, &count)) {
        for (int i = 0; i < count; ++i) {
            const char* piece = static_cast<const char*>(pieces[i]);
            const char* record = nullptr;
            void* grid = nullptr;
            if (!piece || !IsReadableAddress(piece, kPieceDataOffset + sizeof(void*)) || piece[kComponentDying] ||
                !ReadAt(piece, kPieceRoomOffset, &grid) || !grid || !ReadAt(piece, kPieceDataOffset, &record) ||
                !CardFurnitureTakeable(record)) continue;
            if (BondRoll(static_cast<unsigned>(++seen)) == 0) pick = pieces[i];
        }
    }
    if (pick) {
        g_house_class.original_corpse(pick);
        return true;
    }
    char* inventory = static_cast<char*>(HouseFurnitureInventoryPtr());
    std::uint32_t owned = 0;
    char** records = nullptr;
    if (!inventory || !ReadAt(inventory, kLawFurnitureCountOffset, &owned) || !owned || owned > 32768 ||
        !ReadAt(inventory, kLawFurnitureItemsOffset, &records) || !records ||
        !IsWritableAddress(records, owned * sizeof(char*)) ||
        !IsWritableAddress(inventory + kLawFurnitureCountOffset, sizeof(owned))) return false;
    int at = -1;
    for (std::uint32_t i = 0; i < owned; ++i)
        if (CardFurnitureTakeable(records[i]) && BondRoll(static_cast<unsigned>(++seen)) == 0) at = static_cast<int>(i);
    if (at < 0) return false;
    for (std::uint32_t i = static_cast<std::uint32_t>(at); i + 1 < owned; ++i) records[i] = records[i + 1];
    *reinterpret_cast<std::uint32_t*>(inventory + kLawFurnitureCountOffset) = owned - 1;
    return true;
}

void CardCollect(void* house, char* card) {
    int* bill = reinterpret_cast<int*>(card + kEquipmentAuxOffset);
    int* coins = HouseCoins();
    if (*bill <= 0 || !coins) return;
    const int owed = *bill;
    const int paid = *coins > 0 ? (*coins < owed ? *coins : owed) : 0;
    *coins -= paid;
    int left = owed - paid, taken = 0;
    while (left > 0 && CardTakeFurniture(house)) {
        left = left > kCardPieceWorth ? left - kCardPieceWorth : 0;
        ++taken;
    }
    if (left == owed) return;
    *bill = left;
    char text[160];
    if (taken) wsprintfA(text, "Credit card bill: %d coins. You couldn't pay, so they took %d of your furniture.", owed, taken);
    else wsprintfA(text, "Credit card bill: %d coins. Paid.", owed);
    HouseYardNotice(text, "REATTabClick");
    char line[120];
    wsprintfA(line, "credit card: owed %d, paid %d, %d furniture taken, %d left", owed, paid, taken, left);
    Log(kOwner, line);
}

void CardHouseTick(void* house, bool visible) {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (!g_setting_enable_wip || !visible || !house || now < next) return;
    next = now + 1000;
    if (!MoundGearDefined(kGearCard)) return;
    void* const* actors = nullptr;
    int count = 0;
    if (HouseRoomComponents(house, kHouseCatComponentType, &actors, &count)) {
        for (int i = 0; i < count; ++i) {
            long long id = 0;
            if (!actors[i] || !ReadAt(actors[i], kHouseCatIdOffset, &id) || id <= 0) continue;
            if (char* card = CardOnCat(SoapCatData(id))) CardCollect(house, card);
        }
    }
    if (char* card = CardInBags()) CardCollect(house, card);
}

constexpr std::uint32_t kShopItemRefreshRva = 0x7988E0;
constexpr unsigned char kExpectedShopItemRefresh[] = {
    0x48, 0x8B, 0xC4, 0x44, 0x88, 0x40, 0x18, 0x48, 0x89, 0x48, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41,
};
constexpr std::uint32_t kShopBoughtRva = 0x79A6B0;
constexpr unsigned char kExpectedShopBought[] = {
    0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41,
};
using ShopItemRefreshFn = void(__fastcall*)(void* shop, void* item, char rebuild);
using ShopBoughtFn = void(__fastcall*)(void** closure);
ShopItemRefreshFn g_original_shop_item_refresh = nullptr;
ShopBoughtFn g_original_shop_bought = nullptr;

void __fastcall Hook_ShopItemRefresh(void* shop, void* item, char rebuild) {
    CardShopRefresh(shop, item);
    if (g_original_shop_item_refresh) g_original_shop_item_refresh(shop, item, rebuild);
}

void __fastcall Hook_ShopBought(void** closure) {
    const int price = closure ? CardShopPrice(closure[0], closure[1]) : 0;
    if (g_original_shop_bought) g_original_shop_bought(closure);
    CardShopBought(price);
}

bool GearCardReady() {
    return g_original_shop_item_refresh && g_original_shop_bought && g_house_class.original_corpse != nullptr;
}

void InstallMoundCard(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip || !PrologueMatches(base, kShopItemRefreshRva, kExpectedShopItemRefresh, 16) ||
        !PrologueMatches(base, kShopBoughtRva, kExpectedShopBought, 16)) return;
    void* refresh = nullptr;
    void* bought = nullptr;
    if (api.install_hook(kShopBoughtRva, 0, reinterpret_cast<void*>(&Hook_ShopBought), &bought, 30, kOwner) && bought &&
        IsExecutableAddress(bought, 16)) g_original_shop_bought = reinterpret_cast<ShopBoughtFn>(bought);
    if (g_original_shop_bought &&
        api.install_hook(kShopItemRefreshRva, 0, reinterpret_cast<void*>(&Hook_ShopItemRefresh), &refresh, 30, kOwner) &&
        refresh && IsExecutableAddress(refresh, 16)) g_original_shop_item_refresh = reinterpret_cast<ShopItemRefreshFn>(refresh);
    Log(kOwner, GearCardReady() ? "credit card: shop hooks are on" : "credit card: a shop hook failed; not sold");
}
