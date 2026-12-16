constexpr std::uint32_t kPartyCopyRva = 0x48D80;
constexpr unsigned char kExpectedPartyCopy[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48,
                                                0x83, 0xEC, 0x20, 0x33, 0xC0, 0x48, 0x8B, 0xF2, 0x89, 0x01};

bool GearAbilityIs(const void* ability, const char* id) {
    const void* gon = nullptr;
    return ability && ReadAt(ability, 0x28, &gon) && gon &&
           IsReadableAddress(static_cast<const char*>(gon) + 0x88, sizeof(GameString)) &&
           StdStringEquals(static_cast<const char*>(gon) + 0x88, id);
}

constexpr const char* kTapeAbility = "REATPackingTapeUse";
struct TapeUnit { void* unit; std::uint64_t generation; };
struct TapeState {
    void* battle;
    TapeUnit a, b;
    BoardPosition at_a, at_b;
    bool on;
    bool queued;
};
TapeState g_tape = {};
struct TapePick { TapeUnit by, first; void* battle; unsigned turn; bool done; };
TapePick g_tape_pick = {};
volatile LONG g_logged_tape = 0;
volatile LONG g_logged_tape_drag = 0;

bool TapeUnitHere(const TapeUnit& u, void* battle) {
    return u.unit && CharacterGenerationIs(u.unit, u.generation) && ReadBattleKey(u.unit) == battle && !UnitIsDead(u.unit);
}

bool TapePickNow(void* unit) {
    return unit && g_tape_pick.by.unit == unit && g_tape_pick.turn == static_cast<unsigned>(g_turn_number) &&
           CharacterGenerationIs(unit, g_tape_pick.by.generation) && ReadBattleKey(unit) == g_tape_pick.battle;
}

void* TapeFirst(void* unit) {
    return TapePickNow(unit) && !g_tape_pick.done && TapeUnitHere(g_tape_pick.first, g_tape_pick.battle) ? g_tape_pick.first.unit : nullptr;
}

bool TapeBlocked(const void* ability, void* unit) {
    return GearAbilityIs(ability, kTapeAbility) && TapePickNow(unit) && g_tape_pick.done;
}

bool TapeCanStick(void* unit) {
    unsigned char inanimate = 1;
    return unit && !UnitIsDead(unit) && ReadAt(unit, 0xCD9, &inanimate) && !inanimate;
}

bool TapeTargetAllowed(void* ability, std::uint64_t target) {
    if (!GearAbilityIs(ability, kTapeAbility)) return true;
    void* unit = AbilityCaster(ability);
    BoardPosition tile{};
    if (!unit || !ReadBoardPosition(target, &tile)) return false;
    void* there = FindCharacterAtPosition(unit, tile);
    return TapeCanStick(there) && there != TapeFirst(unit);
}

bool TapeWhere(void* unit, BoardPosition* at) {
    void* object = FindCharacterTacticsObject(unit);
    return object && ReadTacticsPosition(object, at);
}

void TapeText(void* unit, const void* ability) {
    const void* gon = nullptr;
    if (!ReadAt(ability, 0x28, &gon) || !gon) return;
    void* text = GetGonFieldValue(gon, "tape_text");
    if (GonNodeType(text) != 0) DispatchVanillaEffect(unit, "ShowText", 1, nullptr, text);
}

void TapeOnTrigger(void* ability, void* unit, const void* turn_action) {
    std::uint64_t target = 0;
    BoardPosition tile{};
    if (!unit || !GearAbilityIs(ability, kTapeAbility) || GearPreviewUnit(unit) || !ReadAt(turn_action, 0x10, &target) ||
        !ReadBoardPosition(target, &tile)) return;
    void* there = FindCharacterAtPosition(unit, tile);
    void* first = TapeFirst(unit);
    TapeUnit picked = {there, 0};
    if (!TapeCanStick(there) || there == first || !ReadCharacterGeneration(there, &picked.generation)) return;
    if (!first) {
        TapePick p = {{unit, 0}, picked, ReadBattleKey(unit), static_cast<unsigned>(g_turn_number), false};
        if (!ReadCharacterGeneration(unit, &p.by.generation)) return;
        g_tape_pick = p;
        TapeText(there, ability);
        return;
    }
    TapeState t = {g_tape_pick.battle, g_tape_pick.first, picked, {}, {}, true, false};
    g_tape_pick.done = true;
    if (!TapeWhere(t.a.unit, &t.at_a) || !TapeWhere(t.b.unit, &t.at_b)) return;
    g_tape = t;
    TapeText(there, ability);
    LogOnce(&g_logged_tape, kOwner, "packing tape: two units are stuck together");
}

bool TapeDrag(void* unit, void* puller, BoardPosition* at) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0, w = 0, h = 0, px0 = 0, py0 = 0, px1 = 0, py1 = 0;
    if (ClairUnitIsBoss(unit) || !ReadUnitFootprint(unit, &x0, &y0, &x1, &y1, &w, &h) || x0 != x1 || y0 != y1 ||
        !ReadUnitFootprint(puller, &px0, &py0, &px1, &py1, &w, &h)) return false;
    auto gap = [&](int x, int y) {
        const int dx = x < px0 ? px0 - x : x > px1 ? x - px1 : 0;
        const int dy = y < py0 ? py0 - y : y > py1 ? y - py1 : 0;
        return dx + dy;
    };
    if (gap(x0, y0) <= 1) return false;
    int best = 1 << 20;
    BoardPosition to{};
    for (int y = py0 - 1; y <= py1 + 1; ++y) for (int x = px0 - 1; x <= px1 + 1; ++x) {
        if (gap(x, y) != 1 || !DukeTileFree(unit, BoardPosition{x, y})) continue;
        const int d = std::abs(x - x0) + std::abs(y - y0);
        if (d < best) {
            best = d;
            to = {x, y};
        }
    }
    void* object = FindCharacterTacticsObject(unit);
    if (best == 1 << 20 || !object) return false;
    MoveWithMirrorSlide(object, to, nullptr, true);
    LogOnce(&g_logged_tape_drag, kOwner, "packing tape: one unit dragged the other along");
    return TapeWhere(unit, at);
}

void RunTape(std::uintptr_t) {
    TapeState& t = g_tape;
    t.queued = false;
    BoardPosition a{}, b{};
    if (!t.on) return;
    if (!TapeUnitHere(t.a, t.battle) || !TapeUnitHere(t.b, t.battle) || !TapeWhere(t.a.unit, &a) || !TapeWhere(t.b.unit, &b)) {
        t = {};
        return;
    }
    const bool moved_a = a.x != t.at_a.x || a.y != t.at_a.y;
    const bool moved_b = b.x != t.at_b.x || b.y != t.at_b.y;
    if (moved_a && !moved_b) TapeDrag(t.b.unit, t.a.unit, &b);
    else if (moved_b && !moved_a) TapeDrag(t.a.unit, t.b.unit, &a);
    t.at_a = a;
    t.at_b = b;
}

void TapeLook(void* unit) {
    if (!g_tape.on || g_tape.queued || !unit || ReadBattleKey(unit) != g_tape.battle) return;
    g_tape.queued = true;
    if (!QueueGameCallback(unit, &RunTape, 0)) g_tape.queued = false;
}

constexpr const char* kGearCarrier = "REATCatCarrier";
constexpr const char* kCarrierAbility = "REATCatCarrierOut";
constexpr std::uint32_t kCarrierMaxParty = 6;
constexpr int kCarrierTries = 12;
struct CarrierJump {
    void* unit;
    std::uint64_t generation;
    void* battle;
    BoardPosition tile;
    long long cat;
    int tries;
    bool pending;
};
constexpr int kMaxCarrierJumps = 8;
CarrierJump g_carrier_jumps[kMaxCarrierJumps] = {};
int g_carrier_jump_next = 0;
bool g_carrier_casting = false;
long long g_carrier_joins[kMaxCarrierJumps] = {};
int g_carrier_join_count = 0;
bool g_carrier_owned = false;
long long g_carrier_cat = -1;
volatile LONG g_logged_carrier = 0;

bool CarrierInParty(const CatTalkParty& party, long long cat) {
    for (std::uint32_t i = 0; i < party.count; ++i) if (party.cats[i] == static_cast<std::uint64_t>(cat)) return true;
    return false;
}

bool CarrierCatReady(long long cat) {
    const auto* director = PostCreatorDirector();
    char* data = cat > 0 && director ? SoapCatData(cat) : nullptr;
    unsigned char dead = 1;
    return data && ReadAt(data, kCatDataDeadOffset, &dead) && !dead &&
           !CarrierInParty(ReadCatTalkParty(director + kCatTalkPartyOffset), cat);
}

bool CarrierBlocked(const void* ability) { return !g_carrier_casting && GearAbilityIs(ability, kCarrierAbility); }

void RunCarrierLand(std::uintptr_t payload) {
    CarrierJump& j = g_carrier_jumps[payload % kMaxCarrierJumps];
    if (!j.pending) return;
    if (!j.unit || !CharacterGenerationIs(j.unit, j.generation) || ReadBattleKey(j.unit) != j.battle) {
        j = {};
        return;
    }
    void* cat = FindCharacterAtPosition(j.unit, j.tile);
    const bool landed = cat && cat != j.unit && ShieldUnitCatData(cat);
    if (!landed && ++j.tries < kCarrierTries && QueueGameCallback(j.unit, &RunCarrierLand, payload)) return;
    if (landed) {
        int max_health = 0;
        int* health = reinterpret_cast<int*>(static_cast<char*>(cat) + kCharacterCurrentHealthOffset);
        if (ReadAt(cat, kCharacterMaxHealthOffset, &max_health) && max_health > 0 && IsWritableAddress(health, sizeof(int)))
            *health = max_health;
        if (g_carrier_join_count < kMaxCarrierJumps) g_carrier_joins[g_carrier_join_count++] = j.cat;
        if (char* carrier = GearWornTrinket(j.unit, kGearCarrier))
            *reinterpret_cast<int*>(carrier + kEquipmentAuxOffset) = -1;
        LogOnce(&g_logged_carrier, kOwner, "cat carrier: the cat jumped out");
    } else {
        Log(kOwner, "cat carrier: the cat did not come out; it stays inside");
    }
    void* wearer = j.unit;
    j.pending = false;
    DispatchVanillaEffect(wearer, "Die", 1, wearer);
}

void RunCarrierJump(std::uintptr_t payload) {
    CarrierJump& j = g_carrier_jumps[payload % kMaxCarrierJumps];
    if (!j.pending || !CharacterGenerationIs(j.unit, j.generation) || ReadBattleKey(j.unit) != j.battle) {
        j = {};
        return;
    }
    void* ability = BasicGrabShakeAbility(j.unit, kCarrierAbility);
    if (ability) {
        g_carrier_casting = true;
        CastAbilityObjectAt(j.unit, ability, j.tile);
        g_carrier_casting = false;
    } else {
        j.tries = kCarrierTries;
    }
    if (!QueueGameCallback(j.unit, &RunCarrierLand, payload)) {
        j.tries = kCarrierTries;
        RunCarrierLand(payload);
    }
}

bool CarrierRefusesDeath(void* unit) {
    if (!unit || GearPreviewUnit(unit) || UnitIsDead(unit)) return false;
    void* battle = ReadBattleKey(unit);
    int* health = reinterpret_cast<int*>(static_cast<char*>(unit) + kCharacterCurrentHealthOffset);
    for (const CarrierJump& j : g_carrier_jumps) {
        if (j.unit != unit || j.battle != battle || !CharacterGenerationIs(unit, j.generation)) continue;
        if (!j.pending) return false;
        if (IsWritableAddress(health, sizeof(int))) *health = 1;
        return true;
    }
    const char* carrier = GearWornTrinket(unit, kGearCarrier);
    const long long cat = carrier ? *reinterpret_cast<const int*>(carrier + kEquipmentAuxOffset) : -1;
    BoardPosition here{};
    int w = 0, h = 0;
    if (cat <= 0 || !CarrierCatReady(cat) || !TapeWhere(unit, &here) || !ReadTacticsGridSize(unit, &w, &h) ||
        !IsWritableAddress(health, sizeof(int))) return false;
    CarrierJump j = {unit, 0, battle, {}, cat, 0, true};
    int best = 1 << 20;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        const int d = std::abs(x - here.x) + std::abs(y - here.y);
        if (d && d < best && DukeTileFree(unit, BoardPosition{x, y})) {
            best = d;
            j.tile = {x, y};
        }
    }
    if (best == 1 << 20 || !ReadCharacterGeneration(unit, &j.generation)) return false;
    const int slot = g_carrier_jump_next;
    g_carrier_jump_next = (slot + 1) % kMaxCarrierJumps;
    g_carrier_jumps[slot] = j;
    if (!QueueGameCallback(unit, &RunCarrierJump, static_cast<std::uintptr_t>(slot))) {
        g_carrier_jumps[slot] = {};
        return false;
    }
    *health = 1;
    return true;
}

using PartyCopyFn = void*(__fastcall*)(void* to, const void* from);
PartyCopyFn g_party_copy = nullptr;
struct PartyList { std::uint32_t capacity, count; std::uint64_t* ids; };

void CarrierMapShown() {
    TwinSync(true);
    const int waiting = g_carrier_join_count;
    g_carrier_join_count = 0;
    if (!waiting || !g_party_copy) return;
    char* director = reinterpret_cast<char*>(PostCreatorDirector());
    for (int i = 0; director && i < waiting; ++i) {
        auto* list = reinterpret_cast<PartyList*>(director + kCatTalkPartyOffset);
        const long long cat = g_carrier_joins[i];
        const CatTalkParty party = ReadCatTalkParty(list);
        if (!party.count || party.count >= kCarrierMaxParty || !CarrierCatReady(cat) || !IsWritableAddress(list, sizeof(*list))) continue;
        std::uint64_t ids[kCarrierMaxParty] = {};
        for (std::uint32_t k = 0; k < party.count; ++k) ids[k] = party.cats[k];
        ids[party.count] = static_cast<std::uint64_t>(cat);
        const PartyList longer = {party.count + 1, party.count + 1, ids};
        PartyList made = {};
        g_party_copy(&made, &longer);
        if (!made.ids || made.count != longer.count) continue;
        *list = made;
        char line[96];
        wsprintfA(line, "cat carrier: cat %I64d joined the party as cat %u", cat, made.count);
        Log(kOwner, line);
    }
}

char* CarrierAnywhere(void* house) {
    void* const* actors = nullptr;
    int count = 0;
    if (house && HouseRoomComponents(house, kHouseCatComponentType, &actors, &count)) {
        for (int i = 0; i < count; ++i) {
            long long id = 0, uid = 0;
            if (!actors[i] || !ReadAt(actors[i], kHouseCatIdOffset, &id) || id <= 0) continue;
            char* data = SoapCatData(id);
            char* item = data ? data + kLawFirstEquipmentOffset + kTrinketSlot * kEquipmentBytes : nullptr;
            if (item && ReadAt(item, 0, &uid) && uid > 0 && IsWritableAddress(item, kEquipmentBytes) &&
                StdStringEquals(item + 8, kGearCarrier)) return item;
        }
    }
    void* inventory = MoundAdventureInventory();
    for (int loc = 0; loc < 2; ++loc) {
        char* map = MoundInventoryMap(inventory, loc);
        char* head = nullptr;
        char* node = nullptr;
        std::uint64_t size = 0;
        if (!map || !ReadAt(map, 8, &head) || !head || !ReadAt(map, 0x10, &size) || size > 32768 || !ReadAt(head, 0, &node)) continue;
        for (std::uint64_t n = 0; node && node != head && n < size; ++n) {
            if (!IsWritableAddress(node, 0x18 + kEquipmentBytes)) break;
            if (StdStringEquals(node + 0x18 + 8, kGearCarrier)) return node + 0x18;
            if (!ReadAt(node, 0, &node)) break;
        }
    }
    return nullptr;
}

void CarrierHouseTick(void* house, bool visible) {
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (!visible || !g_setting_enable_wip) return;
    g_carrier_join_count = 0;
    if (now < next) return;
    next = now + 1000;
    const char* carrier = MoundGearDefined(kGearCarrier) ? CarrierAnywhere(house) : nullptr;
    g_carrier_owned = carrier != nullptr;
    g_carrier_cat = carrier ? *reinterpret_cast<const int*>(carrier + kEquipmentAuxOffset) : -1;
}

bool CarrierCanHold(long long cat) {
    const char* data = cat > 0 && cat <= INT_MAX ? SoapCatData(cat) : nullptr;
    return data && !HouseLawIsKitten(data);
}

void CarrierToggle(void* house, long long cat) {
    char* carrier = CarrierAnywhere(house);
    if (!carrier) return;
    int* inside = reinterpret_cast<int*>(carrier + kEquipmentAuxOffset);
    if (*inside == cat) *inside = -1;
    else if (CarrierCanHold(cat)) *inside = static_cast<int>(cat);
    g_carrier_cat = *inside;
}

bool GearPairsReady(const char* id) {
    if (TextEquals(id, "REATPackingTape")) return g_turn_queue_callback && GearTurnHooksReady() && g_original_tactics_move;
    return TextEquals(id, kGearCarrier) && g_party_copy && g_patho_original_return && g_patho_original_show &&
           g_turn_queue_callback && g_character_find_ability;
}

void InstallMoundPairs(std::uintptr_t base) {
    if (g_setting_enable_wip && PrologueMatches(base, kPartyCopyRva, kExpectedPartyCopy, sizeof(kExpectedPartyCopy)))
        g_party_copy = reinterpret_cast<PartyCopyFn>(base + kPartyCopyRva);
    else Log(kOwner, "cat carrier: the party copy bytes did not match; not sold");
}
