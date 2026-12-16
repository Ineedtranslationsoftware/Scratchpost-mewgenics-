constexpr const char* kTicketBosses[] = {
    "ThrobbingKing", "ThrobbingKing2", "Chaos", "TheCreator", "TheDestroyer", "TheDestroyer2",
    "REATAntrax", "REATAntraxFrenzy", "REATDelirium", "REATSkinProphet",
};
constexpr int kMaxTicketPlaced = 2048;
bool ReadUnitDefinitionId(void* unit, char* out, SIZE_T cap);

struct TicketFight { void* battle; void* director; };
TicketFight g_ticket_fight = {};

bool TicketBossId(const char* id) {
    for (const char* boss : kTicketBosses) if (TextEquals(id, boss)) return true;
    return false;
}
void MoundTicketNote(void* unit) {
    if (!g_setting_enable_wip || !unit) return;
    void* battle = ReadBattleKey(unit);
    if (!battle || battle == g_ticket_fight.battle) return;
    char id[kIdBufSize] = {};
    if (ReadUnitDefinitionId(unit, id, sizeof(id)) && TicketBossId(id)) g_ticket_fight = {battle, PostCreatorDirector()};
}
void MoundTicketForgetFight() { g_ticket_fight = {}; }
void MoundTicketVictory() {
    const TicketFight fight = g_ticket_fight;
    g_ticket_fight = {};
    if (!g_setting_enable_wip || !fight.battle || fight.director != PostCreatorDirector() || SaveHasFlag(kTicketFlag)) return;
    SaveSetFlag(kTicketFlag);
    SaveSetFlag(kTicketNewFlag);
    Log(kOwner, "mound ticket: earned one");
}

struct TicketHome {
    void* director;
    bool ready;
    int placed_count, cat_count;
    std::uint64_t placed[kMaxTicketPlaced];
    long long cats[kRoomResidentLimit];
};
TicketHome g_ticket_home = {};

void MoundTicketHouseTick(void* house, bool visible) {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (!g_setting_enable_wip || !visible || !house || now < next) return;
    next = now + 250;
    auto& h = g_ticket_home;
    h.director = PostCreatorDirector();
    h.ready = false;
    h.placed_count = h.cat_count = 0;
    void* const* list = nullptr;
    int count = 0;
    if (!HouseRoomComponents(house, kFurniturePieceType, &list, &count) || count > kMaxTicketPlaced) return;
    for (int i = 0; i < count; ++i) {
        const char* piece = static_cast<const char*>(list[i]);
        const char* record = nullptr;
        std::uint64_t uid = 0;
        if (piece && IsReadableAddress(piece, kPieceDataOffset + 8) && !piece[kComponentDying] &&
            ReadAt(piece, kPieceDataOffset, &record) && record && ReadAt(record, 0, &uid) && uid) h.placed[h.placed_count++] = uid;
    }
    if (!HouseRoomComponents(house, kHouseCatComponentType, &list, &count) || count > kRoomResidentLimit) return;
    for (int i = 0; i < count; ++i) {
        long long id = 0;
        if (list[i] && ReadAt(list[i], kHouseCatIdOffset, &id) && id > 0) h.cats[h.cat_count++] = id;
    }
    h.ready = true;
    if (SaveHasFlag(kTicketNewFlag)) {
        SaveClearFlag(kTicketNewFlag);
        HouseYardNotice("You got a ticket for The Mound", "REATTabClick");
    }
}
bool TicketPlaced(std::uint64_t uid) {
    for (int i = 0; i < g_ticket_home.placed_count; ++i) if (g_ticket_home.placed[i] == uid) return true;
    return false;
}

int TicketPieceIds(int group, int choice, const char** ids) {
    ids[0] = MoundRewardAt(group, choice).item_id;
    if (group != 21 || choice != 2) return 1;
    ids[1] = "reat_mound_spare_plate";
    return 2;
}
bool TicketFurnitureRecords(char** inventory, char*** records, std::uint32_t* count) {
    HouseYardRestoreInventory();
    *inventory = static_cast<char*>(HouseFurnitureInventoryPtr());
    *records = nullptr;
    return *inventory && ReadAt(*inventory, kLawFurnitureCountOffset, count) && *count <= 32768 &&
           ReadAt(*inventory, kLawFurnitureItemsOffset, records) &&
           (!*count || (*records && IsWritableAddress(*records, *count * sizeof(char*)))) &&
           IsWritableAddress(*inventory + kLawFurnitureCountOffset, sizeof(*count));
}
bool TicketCountFurniture(int group, int choice, int* owned, int* placed) {
    char* inventory = nullptr;
    char** records = nullptr;
    std::uint32_t count = 0;
    const char* ids[2] = {};
    const int kinds = TicketPieceIds(group, choice, ids);
    *owned = *placed = 0;
    if (!TicketFurnitureRecords(&inventory, &records, &count)) return false;
    for (std::uint32_t i = 0; i < count; ++i) for (int k = 0; k < kinds; ++k) {
        std::uint64_t uid = 0;
        if (!records[i] || !ReadAt(records[i], 0, &uid) || !uid || !StdStringEquals(records[i] + 8, ids[k])) continue;
        ++*owned;
        if (TicketPlaced(uid)) ++*placed;
    }
    return true;
}
bool TicketTakeFurniture(int group, int choice) {
    char* inventory = nullptr;
    char** records = nullptr;
    std::uint32_t count = 0, kept = 0;
    const char* ids[2] = {};
    const int kinds = TicketPieceIds(group, choice, ids);
    if (!TicketFurnitureRecords(&inventory, &records, &count)) return false;
    for (std::uint32_t i = 0; i < count; ++i) {
        bool ours = false;
        for (int k = 0; k < kinds; ++k) if (records[i] && StdStringEquals(records[i] + 8, ids[k])) ours = true;
        if (!ours) records[kept++] = records[i];
    }
    *reinterpret_cast<std::uint32_t*>(inventory + kLawFurnitureCountOffset) = kept;
    return true;
}
int TicketGearInBag(const char* id, int bag, bool take) {
    void* inventory = MoundAdventureInventory();
    int total = 0;
    for (int guard = 0; guard < 64; ++guard) {
        char* map = MoundInventoryMap(inventory, bag);
        char* head = nullptr;
        char* node = nullptr;
        std::uint64_t size = 0;
        if (!map || !ReadAt(map, 8, &head) || !head || !ReadAt(map, 0x10, &size) || size > 32768 ||
            !ReadAt(head, 0, &node)) return -1;
        long long found = 0;
        int here = 0;
        for (std::uint64_t n = 0; node && node != head && n < size; ++n) {
            long long uid = 0;
            if (!IsReadableAddress(node, 0x78) || !ReadAt(node, 0x10, &uid)) return -1;
            if (uid > 0 && StdStringEquals(node + 0x18 + 8, id)) {
                found = uid;
                ++here;
            }
            if (!ReadAt(node, 0, &node)) return -1;
        }
        if (!take) return here;
        if (!here) return total;
        if (!g_inventory_erase) return -1;
        g_inventory_erase(map, &found);
        if (MoundMapRecord(inventory, bag, found)) return -1;
        ++total;
    }
    return -1;
}
bool TicketCatWears(const char* data, const char* id) {
    for (int slot = 0; slot <= kTrinketSlot; ++slot) {
        const char* item = data + kLawFirstEquipmentOffset + slot * kEquipmentBytes;
        long long uid = 0;
        if (ReadAt(item, 0, &uid) && uid > 0 && StdStringEquals(item + 8, id)) return true;
    }
    return false;
}
bool TicketGearWorn(const char* id, bool* readable) {
    long long next = 0;
    *readable = ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kKitNextCatIdRva), &next) &&
                next >= 0 && next < 1000000;
    if (!*readable) return false;
    for (int i = 0; i < g_ticket_home.cat_count; ++i) {
        const char* data = HouseClassData(g_ticket_home.cats[i]);
        if (data && TicketCatWears(data, id)) return true;
    }
    for (long long cat = next; cat > 0; --cat) {
        const char* data = HouseClassData(cat);
        if (data && !data[kCatDataDeadOffset] && !(KitCatFlags(data) & (kCatFlagGone | kCatFlagDead)) &&
            TicketCatWears(data, id)) return true;
    }
    return false;
}
bool TicketKitUnused(int group, int choice) {
    const KitDef* kit = KitByKind(KitKind(group, choice));
    if (!kit || SaveHasFlag(kit->used)) return false;
    if (kit->kind != 1) return true;
    const auto old = g_mound.save.campaign.areas[kMoundAreaSlots[group]];
    if (old.item_uid) {
        char key[96];
        wsprintfA(key, "REATTapEmpty_%I64u", old.item_uid);
        return !SaveHasFlag(key);
    }
    return SaveHasFlag("REATTapMenu") || !old.consumed;
}

int MoundClaimedChoice(int group) {
    int choice = 0;
    if (group < 0 || group >= kMoundLiveAreas) return -1;
    for (int i = 0; i < 3; ++i) if (SaveHasFlag(kMoundClaimFlags[group][i])) {
        if (choice) return -1;
        choice = i + 1;
    }
    return choice;
}
MoundRestock TicketLook(int group) {
    const int choice = MoundClaimedChoice(group);
    if (choice < 0) return MoundRestock::Unknown;
    if (!choice) return MoundRestock::Free;
    if (!SaveHasFlag(kTicketFlag)) return MoundRestock::NoTicket;
    if (KitReward(group, choice)) return TicketKitUnused(group, choice) ? MoundRestock::Return : MoundRestock::Used;
    if (!g_ticket_home.ready || g_ticket_home.director != PostCreatorDirector()) return MoundRestock::Unknown;
    const auto reward = MoundRewardAt(group, choice);
    if (reward.kind == MoundRewardKind::Gear) {
        bool readable = false;
        if (TicketGearWorn(reward.item_id, &readable)) return MoundRestock::Busy;
        const int packed = TicketGearInBag(reward.item_id, 0, false);
        const int stored = TicketGearInBag(reward.item_id, 1, false);
        if (!readable || packed < 0 || stored < 0 || !g_inventory_erase) return MoundRestock::Unknown;
        return packed + stored ? MoundRestock::Return : MoundRestock::Used;
    }
    int owned = 0, placed = 0;
    if (!TicketCountFurniture(group, choice, &owned, &placed)) return MoundRestock::Unknown;
    return placed ? MoundRestock::Busy : owned ? MoundRestock::Return : MoundRestock::Used;
}
struct TicketSeen { void* director; int group; ULONGLONG until; MoundRestock state; };
TicketSeen g_ticket_seen = {};
void MoundRestockForget() { g_ticket_seen = {}; }
MoundRestock MoundRestockState(int group) {
    auto& s = g_ticket_seen;
    const ULONGLONG now = GetTickCount64();
    void* director = PostCreatorDirector();
    if (!director || group < 0 || group >= kMoundLiveAreas) return MoundRestock::Unknown;
    if (s.director != director || s.group != group || now >= s.until) s = {director, group, now + 1000, TicketLook(group)};
    return s.state;
}
bool MoundOfferOpen(int group, int choice) {
    const MoundRestock state = MoundRestockState(group);
    return state == MoundRestock::Free || state == MoundRestock::Used ||
           (state == MoundRestock::Return && choice != MoundClaimedChoice(group));
}

bool MoundRestockReset(int group) {
    for (int i = 0; i < 3; ++i) SaveClearFlag(kMoundClaimFlags[group][i]);
    auto candidate = g_mound.save;
    const int slot = kMoundAreaSlots[group];
    candidate.campaign.areas[slot] = {};
    MoundPending(candidate, group) = 0;
    if (slot == 1) {
        candidate.fort_uid = 0;
        candidate.fort_day = ~std::uint64_t(0);
        for (auto& bonus : candidate.fort_bonus) bonus = 0;
    }
    g_mound.native_mask = MoundNativeClaimMask();
    MoundRestockForget();
    return MoundWrite(candidate);
}
void TicketClearKit(int group, int choice) {
    const KitDef* kit = KitByKind(KitKind(group, choice));
    if (!kit) return;
    if (kit->kind == 2 && SaveHasFlag(kit->used)) {
        SaveSetFlag("REATMountedEver");
        SaveClearFlag("REATMountPending");
    }
    SaveClearFlag(kit->used);
}
void MoundRestockPay(int group, int old_choice, int new_choice) {
    const auto old = MoundRewardAt(group, old_choice);
    bool returned = true;
    if (old_choice != new_choice && !KitReward(group, old_choice)) {
        if (old.kind == MoundRewardKind::Gear) {
            for (int bag = 0; bag < 3; ++bag) returned = TicketGearInBag(old.item_id, bag, true) >= 0 && returned;
        } else {
            returned = TicketTakeFurniture(group, old_choice);
        }
    }
    TicketClearKit(group, old_choice);
    TicketClearKit(group, new_choice);
    SaveClearFlag(kTicketFlag);
    MoundRestockForget();
    char line[200];
    wsprintfA(line, "mound ticket: spent on %s choice %d (was %d%s)", kMoundAreaNames[group], new_choice, old_choice,
              returned ? "" : ", the old reward could not be taken back");
    Log(kOwner, line);
}
void MoundRestockClearTrash(int group, int choice) {
    const auto reward = MoundRewardAt(group, choice);
    if (reward.kind == MoundRewardKind::Gear) TicketGearInBag(reward.item_id, 2, true);
}

bool MoundClaimReward(int group, int choice) {
    if (group < 0 || group >= kMoundLiveAreas || choice < 1 || choice > 3 || !MoundLoad()) return false;
    const int old = MoundClaimedChoice(group);
    MoundRestockForget();
    if (!old) {
        const bool ok = MoundClaimFresh(group, choice);
        MoundRestockForget();
        return ok;
    }
    if (old < 0 || !MoundOfferOpen(group, choice) || !MoundSlotBuildable(group, choice - 1) ||
        !CatPileOfficeActive() || CatPileSpeechBusy()) return false;
    const auto before = g_mound.save;
    MoundRestockClearTrash(group, choice);
    if (MoundRestockReset(group) && MoundClaimFresh(group, choice)) {
        MoundRestockPay(group, old, choice);
        return true;
    }
    for (int i = 0; i < 3; ++i) SaveClearFlag(kMoundClaimFlags[group][i]);
    SaveSetFlag(kMoundClaimFlags[group][old - 1]);
    MoundWrite(before);
    g_mound.loaded = false;
    MoundLoad();
    MoundRestockForget();
    Log(kOwner, "mound ticket: the new reward could not be given; nothing spent");
    return false;
}

void MoundTicketLine(int group, char* out, int cap) {
    out[0] = 0;
    const int choice = MoundClaimedChoice(group);
    const char* name = choice > 0 ? kMoundRewardNames[group][choice - 1] : "";
    if (std::strncmp(name, "The ", 4) == 0) name += 4;
    switch (MoundRestockState(group)) {
        case MoundRestock::Free:
            if (SaveHasFlag(kTicketFlag)) lstrcpynA(out, "Free. You keep your ticket", cap);
            break;
        case MoundRestock::NoTicket: lstrcpynA(out, "You need a ticket", cap); break;
        case MoundRestock::Used: lstrcpynA(out, "Costs your ticket", cap); break;
        case MoundRestock::Return: _snprintf_s(out, cap, _TRUNCATE, "Costs your ticket and your %s", name); break;
        case MoundRestock::Busy:
            _snprintf_s(out, cap, _TRUNCATE, MoundRewardAt(group, choice).kind == MoundRewardKind::Gear ?
                        "Take off your %s first" : "Put your %s in storage first", name);
            break;
        default: break;
    }
}
