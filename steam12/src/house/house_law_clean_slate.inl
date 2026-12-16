constexpr std::uint32_t kLawReturnSuccessRva = 0x3CE070;
constexpr std::uint32_t kLawAbandonRunRva = 0x3CB640;
constexpr unsigned char kExpectedLawReturnSuccess[] = {
    0x48,0x89,0x5C,0x24,0x20,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,
};
constexpr unsigned char kExpectedLawAbandonRun[] = {
    0x48,0x89,0x5C,0x24,0x18,0x55,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,
};
constexpr int kLawFirstEquipmentOffset = kCatDataTrinketSlotOffset - kTrinketSlot * kEquipmentBytes;
constexpr int kLawHouseInventoryOffset = 0x78;
using LawReturnRunFn = void(__fastcall*)(void*);
LawReturnRunFn g_law_return_success = nullptr;
LawReturnRunFn g_law_abandon_run = nullptr;
UnequipItemFn g_law_bury_unequip = nullptr;

bool MoundIncineratorPlaced();
struct MoundIncineratorGear { long long cat, item; };
MoundIncineratorGear g_incinerator_gear[48];
int g_incinerator_gear_count = 0;

bool MoundIncineratorReady() {
    return g_original_start_adventure_body && g_law_return_success && g_law_abandon_run && g_law_bury_unequip &&
           g_inventory_erase;
}

long long MoundIncineratorEquipped(const void* cat, int slot) {
    long long item = 0;
    ReadAt(cat, kLawFirstEquipmentOffset + slot * kEquipmentBytes, &item);
    return item;
}

bool MoundIncineratorInParty(const CatTalkParty& party, long long cat) {
    for (std::uint32_t i = 0; i < party.count; ++i) if (party.cats[i] == static_cast<std::uint64_t>(cat)) return true;
    return false;
}

void MoundIncineratorRememberGear() {
    g_incinerator_gear_count = 0;
    if (!MoundIncineratorPlaced()) return;
    const auto* director = PostCreatorDirector();
    if (!director) return;
    const CatTalkParty party = ReadCatTalkParty(director + kCatTalkPartyOffset);
    for (std::uint32_t i = 0; i < party.count; ++i) {
        const auto owner = static_cast<long long>(party.cats[i]);
        const char* cat = SoapCatData(owner);
        for (int slot = 0; cat && slot <= kTrinketSlot && g_incinerator_gear_count < 48; ++slot) {
            const long long item = MoundIncineratorEquipped(cat, slot);
            if (item > 0) g_incinerator_gear[g_incinerator_gear_count++] = {owner, item};
        }
    }
}

void MoundIncineratorBurn(const char* director) {
    if (!director || !g_incinerator_gear_count || !g_law_bury_unequip || !g_inventory_erase) return;
    const CatTalkParty party = ReadCatTalkParty(director + kCatTalkPartyOffset);
    char* inventory = nullptr;
    if (!ReadAt(director, 0x588, &inventory) || !inventory) return;
    int burned = 0;
    for (int i = 0; i < g_incinerator_gear_count; ++i) {
        const auto& gear = g_incinerator_gear[i];
        if (!MoundIncineratorInParty(party, gear.cat)) continue;
        char* cat = SoapCatData(gear.cat);
        unsigned char dead = 0;
        if (!cat || !ReadAt(cat, kCatDataDeadOffset, &dead) || !dead) continue;
        bool discarded = false;
        for (int slot = 0; slot <= kTrinketSlot; ++slot) {
            if (MoundIncineratorEquipped(cat, slot) == gear.item) {
                discarded = g_law_bury_unequip(cat, slot, kInventoryLocDiscard, 0, 1) != 0;
                break;
            }
        }
        const auto backpack = g_inventory_erase(inventory + kInventoryBackpackOffset, &gear.item);
        const auto storage = g_inventory_erase(inventory + kLawHouseInventoryOffset, &gear.item);
        if (discarded || backpack || storage) ++burned;
    }
    if (burned) {
        char line[84];
        wsprintfA(line, "mound incinerator: burned %d pieces of adventure gear", burned);
        Log(kOwner, line);
    }
}

void LabRestore();
void MoundFloodReturned();
void __fastcall Hook_LawReturnSuccess(void* director) {
    HouseYardRestoreInventory();
    LabRestore();
    MoundFloodReturned();
    MoundIncineratorBurn(static_cast<const char*>(director));
    HouseReworkEvent(house_rework::Event::ReturnBefore);
    g_law_return_success(director);
    HouseReworkEvent(house_rework::Event::ReturnAfter);
}

void __fastcall Hook_LawAbandonRun(void* director) {
    HouseYardRestoreInventory();
    MoundIncineratorBurn(static_cast<const char*>(director));
    HouseReworkEvent(house_rework::Event::AbandonBefore);
    g_law_abandon_run(director);
    HouseReworkEvent(house_rework::Event::AbandonAfter);
}

void InstallHouseLawCleanSlate(const MewjectorApi& api, std::uintptr_t base) {
    if (!g_setting_enable_wip || !g_original_start_adventure_body ||
        !g_inventory_erase || !PrologueMatches(base, kUnequipItemRva, kExpectedUnequipItemPrologue,
                                               sizeof(kExpectedUnequipItemPrologue)) ||
        !PrologueMatches(base, kLawReturnSuccessRva, kExpectedLawReturnSuccess, sizeof(kExpectedLawReturnSuccess)) ||
        !PrologueMatches(base, kLawAbandonRunRva, kExpectedLawAbandonRun, sizeof(kExpectedLawAbandonRun))) return;
    g_law_bury_unequip = reinterpret_cast<UnequipItemFn>(base + kUnequipItemRva);
    void* original = nullptr;
    if (api.install_hook(kLawReturnSuccessRva, 0, reinterpret_cast<void*>(&Hook_LawReturnSuccess),
                         &original, 40, kOwner)) {
        g_law_return_success = reinterpret_cast<LawReturnRunFn>(original);
    }
    original = nullptr;
    if (api.install_hook(kLawAbandonRunRva, 0, reinterpret_cast<void*>(&Hook_LawAbandonRun),
                         &original, 40, kOwner)) {
        g_law_abandon_run = reinterpret_cast<LawReturnRunFn>(original);
    }
}
