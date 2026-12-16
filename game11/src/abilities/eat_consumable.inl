constexpr int kItemDatabaseOffset = 0x5B8;
constexpr int kCatDataTrinketSlotOffset = 0xB30;
constexpr int kEquipmentBytes = 0x60;
constexpr int kTrinketSlot = 4;
constexpr int kInventoryLocDiscard = 4;
constexpr int kInventoryBackpackOffset = 0x38;
constexpr std::uint32_t kEatInventoryRva = 0x13C7560;
constexpr std::uint32_t kUnequipItemRva = 0x0CA3B0;
constexpr unsigned char kExpectedUnequipItemPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x18,
};
constexpr std::uint32_t kInventoryEraseRva = 0x2E24D0;
constexpr unsigned char kExpectedInventoryErasePrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x44, 0x0F, 0xB6, 0x02,
};
using UnequipItemFn = char(__fastcall*)(void* cat_data, int slot, int loc, std::uint64_t keep, unsigned char flag);
using InventoryEraseFn = std::uint64_t(__fastcall*)(void* map, const long long* uid);

constexpr int kMaxEatPending = 16;
struct EatPending {
    void* cat;
    void* battle;
    const void* gon;
};
EatPending g_eat_pending[kMaxEatPending] = {};
int g_eat_pending_next = 0;
volatile LONG g_logged_eat_worn = 0;
volatile LONG g_logged_eat_backpack = 0;
volatile LONG g_logged_eat_calls = 0;

const void* ItemDefinitionGon(const char* id) {
    if (!id || !id[0] || !g_game_base) {
        return nullptr;
    }
    const char* const* slot = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot ||
        !IsReadableAddress(*slot + kItemDatabaseOffset, kGonValueStride)) {
        return nullptr;
    }
    const void* gon = GonFieldNode(*slot + kItemDatabaseOffset, id);
    return GonNodeType(gon) == 3 ? gon : nullptr;
}

const void* ConsumableDefinition(const char* equipment) {
    if (!equipment || !IsReadableAddress(equipment, 0x28) ||
        *reinterpret_cast<const long long*>(equipment) == -1) {
        return nullptr;
    }
    char id[kIdBufSize] = {};
    if (!StdStringReadValue(equipment + 0x08, id, sizeof(id)) || !id[0]) {
        return nullptr;
    }
    const void* definition = ItemDefinitionGon(id);
    return definition && ReadGonBool(definition, "consumable", false) ? definition : nullptr;
}

template <typename Fn>
Fn EatGameCall(std::uint32_t rva, const unsigned char* expected, SIZE_T size) {
    if (!g_game_base) {
        return nullptr;
    }
    if (!PrologueMatches(g_game_base, rva, expected, size) && !IsMewjectorHookEntry(g_game_base, rva)) {
        LogOnce(&g_logged_eat_calls, kOwner, "eat_consumable: game call bytes did not match; nothing is eaten");
        return nullptr;
    }
    return reinterpret_cast<Fn>(g_game_base + rva);
}

void ShowEatText(void* cat, const void* item, const void* ability) {
    void* name = item ? GetGonFieldValue(item, "name") : nullptr;
    if (GonNodeType(name) != 0) {
        DispatchVanillaEffect(cat, "ShowText", 1, nullptr, name);
    }
    if (ability && GonHasField(ability, "eat_text")) {
        void* text = GetGonFieldValue(ability, "eat_text");
        if (GonNodeType(text) != 0) {
            DispatchVanillaEffect(cat, "ShowText", 1, nullptr, text);
        }
    }
}

bool DestroyCatItemSlot(void* cat, const char* slot_kind, const void* ability_gon) {
    if (!cat || !FollowUpCharacterAlive(cat)) {
        return false;
    }
    const bool want_consumable = !slot_kind || !slot_kind[0] || TextEquals(slot_kind, "consumable");
    const bool want_any = slot_kind && TextEquals(slot_kind, "any");
    char* cat_data = static_cast<char*>(ShieldUnitCatData(cat));
    constexpr int kFirstSlotOffset = kCatDataTrinketSlotOffset - kTrinketSlot * kEquipmentBytes;
    if (cat_data && IsReadableAddress(cat_data + kFirstSlotOffset, (kTrinketSlot + 1) * kEquipmentBytes)) {
        static UnequipItemFn unequip = EatGameCall<UnequipItemFn>(
            kUnequipItemRva, kExpectedUnequipItemPrologue, sizeof(kExpectedUnequipItemPrologue));
        for (int slot = 0; slot <= kTrinketSlot; ++slot) {
            const char* eq = cat_data + kFirstSlotOffset + slot * kEquipmentBytes;
            if (*reinterpret_cast<const long long*>(eq) == -1) continue;
            char id[kIdBufSize] = {};
            if (!StdStringReadValue(eq + 0x08, id, sizeof(id)) || !id[0]) continue;
            char mods[256] = {};
            if (StdStringReadValue(eq + 0x28, mods, sizeof(mods)) && std::strstr(mods, "quest")) continue;
            const void* def = ItemDefinitionGon(id);
            if (!def) continue;
            bool match = false;
            if (want_consumable) {
                match = ReadGonBool(def, "consumable", false);
            } else if (want_any) {
                match = true;
            } else {
                char kind[32] = {};
                match = ReadGonFieldString(def, "kind", kind, sizeof(kind)) && TextEquals(kind, slot_kind);
            }
            if (match && unequip && unequip(cat_data, slot, kInventoryLocDiscard, 0, 1)) {
                if (g_character_refresh_abilities) {
                    g_character_refresh_abilities(cat);
                }
                ShowEatText(cat, def, ability_gon);
                LogOnce(&g_logged_eat_worn, kOwner, "eat_consumable/eat_slot: a cat's item was destroyed");
                return true;
            }
        }
    }
    if (!want_consumable) {
        return false;
    }
    char* const* inventory_slot = reinterpret_cast<char* const*>(g_game_base + kEatInventoryRva);
    char* inventory = IsReadableAddress(inventory_slot, sizeof(void*)) ? *inventory_slot : nullptr;
    char* map = inventory ? inventory + kInventoryBackpackOffset : nullptr;
    if (!map || !IsReadableAddress(map, 0x18)) {
        return false;
    }
    char* head = *reinterpret_cast<char**>(map + 0x08);
    const SIZE_T size = *reinterpret_cast<const SIZE_T*>(map + 0x10);
    if (!head || size > 4096 || !IsReadableAddress(head, 0x10)) {
        return false;
    }
    constexpr int kMaxCandidates = 64;
    long long uids[kMaxCandidates] = {};
    const void* items[kMaxCandidates] = {};
    int count = 0;
    char* node = *reinterpret_cast<char**>(head);
    for (SIZE_T i = 0; node && node != head && i < size && count < kMaxCandidates; ++i) {
        if (!IsReadableAddress(node, 0x18 + kEquipmentBytes)) {
            break;
        }
        if (const void* item = ConsumableDefinition(node + 0x18)) {
            uids[count] = *reinterpret_cast<const long long*>(node + 0x10);
            items[count] = item;
            ++count;
        }
        node = *reinterpret_cast<char**>(node);
    }
    if (count == 0) {
        return false;
    }
    static InventoryEraseFn erase = EatGameCall<InventoryEraseFn>(
        kInventoryEraseRva, kExpectedInventoryErasePrologue, sizeof(kExpectedInventoryErasePrologue));
    if (!erase) {
        return false;
    }
    const int pick = static_cast<int>(NextUnitReactionRandom() % static_cast<std::uint64_t>(count));
    erase(map, &uids[pick]);
    ShowEatText(cat, items[pick], ability_gon);
    LogOnce(&g_logged_eat_backpack, kOwner, "eat_consumable: a consumable was eaten from the backpack");
    return true;
}

void RunEatConsumable(std::uintptr_t payload) {
    const EatPending pending = g_eat_pending[payload % kMaxEatPending];
    g_eat_pending[payload % kMaxEatPending] = {};
    void* cat = pending.cat;
    if (!cat || !FollowUpCharacterAlive(cat) || ReadBattleKey(cat) != pending.battle) {
        return;
    }
    DestroyCatItemSlot(cat, "consumable", pending.gon);
}

bool EatConsumableWatch(void* victim, const void* damage_instance) {
    if (!StandRealHit(victim, damage_instance) || !CharacterHasCatData(victim)) {
        return false;
    }
    const void* ability = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(damage_instance) + kDamageInstanceAbilityOffset);
    if (!ability) return false;
    return AbilityKeywords(ability)->eat_consumable;
}

void EatConsumableAfterHit(void* victim, const void* damage_instance, bool missed) {
    if (missed || !FollowUpCharacterAlive(victim)) {
        return;
    }
    for (const EatPending& pending : g_eat_pending) {
        if (pending.cat == victim) {
            return;
        }
    }
    const void* ability = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(damage_instance) + kDamageInstanceAbilityOffset);
    const int slot = g_eat_pending_next;
    g_eat_pending_next = (g_eat_pending_next + 1) % kMaxEatPending;
    g_eat_pending[slot] = {victim, ReadBattleKey(victim), AbilityDefinitionKey(ability)};
    if (!QueueGameCallback(victim, &RunEatConsumable, static_cast<std::uintptr_t>(slot))) {
        g_eat_pending[slot] = {};
    }
}
