constexpr const char* kGearWater = "REATGlassOfWater";
constexpr const char* kGearCucumber = "REATCucumberTrinket";
constexpr const char* kGearAlarm = "REATAlarmClock";
constexpr const char* kGearRifle = "REATElephantRifle";
constexpr int kAlarmEveryRounds = 3;
constexpr int kMaxGearPending = 128;
constexpr int kMaxCucumberSeen = 128;

const void* MoundGearNode(const char* id) {
    const char* database = nullptr;
    if (!id || !id[0] || !g_game_base ||
        !ReadAt(reinterpret_cast<void*>(g_game_base), kSpawnDatabaseRva, &database) || !database) return nullptr;
    return GonFieldNode(database + 0x5B8, id);
}

bool MoundGearDefined(const char* id) {
    const void* node = MoundGearNode(id);
    char text[256] = {};
    return node && ReadGonFieldString(node, "name", text, sizeof(text)) && text[0] &&
           ReadGonFieldString(node, "desc", text, sizeof(text)) && text[0];
}

bool GearTurnHooksReady();
bool GearCardReady();
bool GearPairsReady(const char* id);
bool MoundActiveGearHooks();
bool MoundGearReady(const char* id) {
    if (TextEquals(id, "REATCreditCard")) return GearCardReady() && g_house_class.move_item && g_string_assign && g_game_string_destroy;
    if (TextEquals(id, "REATPackingTape") || TextEquals(id, "REATCatCarrier"))
        return GearPairsReady(id) && g_house_class.move_item && g_string_assign && g_game_string_destroy;
    const bool built = TextEquals(id,"REATHeatingPad") || ((TextEquals(id,"REATVacuum") || TextEquals(id,"REATDinnerBell")) && MoundActiveGearHooks()) || TextEquals(id, kGearWater) || TextEquals(id, kGearAlarm) || TextEquals(id, kGearRifle) || TextEquals(id, "REATStampCard") ||
                       (TextEquals(id, "REATLaserPointer") && g_clair_on && g_original_generic_decide);
    return built && g_house_class.move_item && g_string_assign && g_game_string_destroy && g_original_receive_damage &&
           GearTurnHooksReady() && g_original_tactics_move && g_turn_queue_callback &&
           g_vanilla_character_is_enemy;
}

std::uint64_t MoundFindOwnedGear(const char* id, int* matches, bool* readable) {
    std::uint64_t found = 0;
    *matches = 0;
    *readable = false;
    void* inventory = MoundAdventureInventory();
    for (int loc = 0; loc < 3; ++loc) {
        char* map = MoundInventoryMap(inventory, loc);
        char* head = nullptr;
        char* node = nullptr;
        std::uint64_t size = 0;
        if (!map || !ReadAt(map, 8, &head) || !head || !ReadAt(map, 0x10, &size) || size > 32768 ||
            !ReadAt(head, 0, &node)) return 0;
        for (std::uint64_t n = 0; node && node != head && n < size; ++n) {
            std::uint64_t uid = 0;
            if (!IsReadableAddress(node, 0x78) || !ReadAt(node, 0x10, &uid)) return 0;
            if (uid && StdStringEquals(node + 0x18 + 8, id)) {
                found = uid;
                ++*matches;
            }
            if (!ReadAt(node, 0, &node)) return 0;
        }
    }
    *readable = true;
    return found;
}

bool MoundMakeGear(const char* id, unsigned char* equipment) {
    if (!MoundGearDefined(id) || !g_string_assign || !g_game_string_destroy || !g_house_class.move_item) return false;
    GameString name;
    MemoryZeroBytes(&name, sizeof(name));
    name.capacity = 15;
    g_string_assign(&name, id, StringLength(id));
    reinterpret_cast<MakeItemFn>(g_game_base + kMakeItemRva)(nullptr, equipment, &name);
    return true;
}

bool MoundGrantGear(const char* id) {
    void* inventory = MoundAdventureInventory();
    alignas(16) unsigned char equipment[0x80] = {};
    if (!inventory || !IsReadableAddress(inventory, 0x100) || !MoundMakeGear(id, equipment)) return false;
    reinterpret_cast<InventoryInsertFn>(g_game_base + kInventoryInsertRva)(inventory, equipment, 1, -1);
    g_game_string_destroy(equipment + 0x08);
    g_game_string_destroy(equipment + 0x28);
    return true;
}

bool UnitWearsGear(void* unit, const char* id) {
    const char* data = unit ? static_cast<const char*>(ShieldUnitCatData(unit)) : nullptr;
    if (!data) return false;
    for (int slot = 0; slot <= kTrinketSlot; ++slot) {
        const char* item = data + kLawFirstEquipmentOffset + slot * kEquipmentBytes;
        long long uid = 0;
        if (ReadAt(item, 0, &uid) && uid > 0 && IsReadableAddress(item, kEquipmentBytes) &&
            StdStringEquals(item + 8, id)) return true;
    }
    return false;
}

struct GearPending {
    void* unit;
    std::uint64_t unit_generation;
    void* wearer;
    std::uint64_t wearer_generation;
    void* battle;
    int dx, dy;
};
GearPending g_gear_pending[kMaxGearPending] = {};
int g_gear_pending_next = 0;
volatile LONG g_logged_gear_water = 0;
volatile LONG g_logged_gear_cucumber = 0;
volatile LONG g_logged_gear_alarm = 0;

bool GearPreviewUnit(void* unit) {
    unsigned char preview = 1;
    return !ReadAt(unit, 0x4C2, &preview) || preview != 0;
}

bool GearQueue(void* unit, void* wearer, int dx, int dy, QueuedCallbackRun run) {
    for (const GearPending& p : g_gear_pending) {
        if (p.unit == unit && p.battle == ReadBattleKey(unit)) return false;
    }
    const int slot = g_gear_pending_next;
    g_gear_pending_next = (slot + 1) % kMaxGearPending;
    GearPending entry = {unit, 0, wearer, 0, ReadBattleKey(unit), dx, dy};
    if (!entry.battle || !ReadCharacterGeneration(unit, &entry.unit_generation) ||
        !ReadCharacterGeneration(wearer, &entry.wearer_generation)) return false;
    g_gear_pending[slot] = entry;
    if (QueueGameCallback(unit, run, static_cast<std::uintptr_t>(slot))) return true;
    g_gear_pending[slot] = {};
    return false;
}

bool GearTake(std::uintptr_t payload, GearPending* out) {
    GearPending& entry = g_gear_pending[payload % kMaxGearPending];
    *out = entry;
    entry = {};
    return out->unit && CharacterGenerationIs(out->unit, out->unit_generation) &&
           CharacterGenerationIs(out->wearer, out->wearer_generation) && ReadBattleKey(out->unit) == out->battle &&
           ReadBattleKey(out->wearer) == out->battle && FollowUpCharacterAlive(out->unit) && !UnitIsDead(out->unit);
}

constexpr const char* kGearRifleShot = "REATElephantRifleShot";
volatile LONG g_logged_lemat_run = 0;
volatile LONG g_logged_lemat_refused = 0;

bool GearIsRifleShot(const void* ability) {
    const void* gon = nullptr;
    return ability && ReadAt(ability, 0x28, &gon) && gon &&
           IsReadableAddress(static_cast<const char*>(gon) + 0x88, sizeof(GameString)) &&
           StdStringEquals(static_cast<const char*>(gon) + 0x88, kGearRifleShot);
}

void GearSoloFlag(char* out, long long day, long long cat) { wsprintfA(out, "REATSoloRun_%I64d_%I64d", day, cat); }

void GearSoloRememberRun() {
    const auto* director = PostCreatorDirector();
    const long long day = SoapCurrentDay();
    if (!director || day < 0) return;
    const CatTalkParty party = ReadCatTalkParty(director + kCatTalkPartyOffset);
    if (party.count != 1) return;
    char flag[80];
    GearSoloFlag(flag, day, static_cast<long long>(party.cats[0]));
    SaveSetFlag(flag);
    LogOnce(&g_logged_lemat_run, kOwner, "lemat: a cat left home alone");
}

bool GearSoloRun(void* unit) {
    const char* data = unit ? static_cast<const char*>(ShieldUnitCatData(unit)) : nullptr;
    const long long day = SoapCurrentDay();
    int w = 0, h = 0;
    if (!data || day < 0 || !ReadTacticsGridSize(unit, &w, &h) || w <= 0 || h <= 0 || w > 64 || h > 64) return false;
    char flag[80];
    GearSoloFlag(flag, day, BondDataId(data));
    if (!SaveHasFlag(flag)) return false;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        void* other = FindCharacterAtPosition(unit, BoardPosition{x, y});
        if (other && other != unit && ShieldUnitCatData(other) && !GearPreviewUnit(other) && !StandUnitIsFoe(unit, other))
            return false;
    }
    return true;
}

bool GearRifleBlocked(const void* ability, void* unit) {
    static void* last_unit = nullptr;
    static void* last_battle = nullptr;
    static ULONGLONG last_tick = 0;
    static bool last_blocked = false;
    if (!unit || !GearIsRifleShot(ability)) return false;
    const ULONGLONG now = GetTickCount64();
    void* battle = ReadBattleKey(unit);
    if (unit != last_unit || battle != last_battle || now - last_tick > 250) {
        last_unit = unit;
        last_battle = battle;
        last_tick = now;
        last_blocked = !GearSoloRun(unit);
    }
    return last_blocked;
}

bool GearRifleOnTrigger(const void* ability, void* unit) {
    if (!unit || !GearIsRifleShot(ability) || GearPreviewUnit(unit) || GearSoloRun(unit)) return true;
    LogOnce(&g_logged_lemat_refused, kOwner, "lemat: not a solo run, it doesn't fire");
    return false;
}

bool GearRifleDamage(void* victim, const void* hit, int* amount) {
    const void* ability = nullptr;
    int max_health = 0;
    if (!victim || !hit || !ReadAt(hit, kDamageInstanceAbilityOffset, &ability) || !GearIsRifleShot(ability) ||
        !ClairUnitIsBoss(victim) || !ReadAt(victim, kCharacterMaxHealthOffset, &max_health) || max_health <= 0) return false;
    *amount = (max_health + 9) / 10;
    return true;
}

constexpr const char* kGearStamp = "REATStampCard";
constexpr int kStampLives = 9;
constexpr ULONGLONG kStampWindowMs = 400;
struct StampEnd { void* unit; std::uint64_t generation; void* battle; };
constexpr int kMaxStampEnds = 8;
StampEnd g_stamp_ends[kMaxStampEnds] = {};
int g_stamp_end_next = 0;
struct StampLast { void* unit; std::uint64_t generation; ULONGLONG until; };
StampLast g_stamp_last = {};
volatile LONG g_logged_stamp = 0;
volatile LONG g_logged_stamp_end = 0;

char* GearWornTrinket(void* unit, const char* id) {
    char* data = unit ? static_cast<char*>(ShieldUnitCatData(unit)) : nullptr;
    char* item = data ? data + kLawFirstEquipmentOffset + kTrinketSlot * kEquipmentBytes : nullptr;
    long long uid = 0;
    return item && ReadAt(item, 0, &uid) && uid > 0 && IsWritableAddress(item, kEquipmentBytes) &&
           StdStringEquals(item + 8, id) ? item : nullptr;
}

void RunStampBody(std::uintptr_t payload) {
    const StampEnd e = g_stamp_ends[payload % kMaxStampEnds];
    if (e.unit && CharacterGenerationIs(e.unit, e.generation) && ReadBattleKey(e.unit) == e.battle)
        DispatchVanillaEffect(e.unit, "VaporizeCorpse", 1, e.unit);
}

void RunStampEnd(std::uintptr_t payload) {
    const StampEnd e = g_stamp_ends[payload % kMaxStampEnds];
    if (!e.unit || !CharacterGenerationIs(e.unit, e.generation) || ReadBattleKey(e.unit) != e.battle || !UnitIsDead(e.unit)) return;
    static UnequipItemFn unequip = EatGameCall<UnequipItemFn>(kUnequipItemRva, kExpectedUnequipItemPrologue,
                                                              sizeof(kExpectedUnequipItemPrologue));
    if (unequip && GearWornTrinket(e.unit, kGearStamp))
        unequip(ShieldUnitCatData(e.unit), kTrinketSlot, kInventoryLocDiscard, 0, 1);
    LogOnce(&g_logged_stamp_end, kOwner, "stamp card: the ninth life is gone");
    if (!QueueGameCallback(e.unit, &RunStampBody, payload)) RunStampBody(payload);
}

bool GearStampRefusesDeath(void* unit) {
    if (!unit || GearPreviewUnit(unit) || UnitIsDead(unit)) return false;
    char* card = GearWornTrinket(unit, kGearStamp);
    int max_health = 0;
    std::uint64_t generation = 0;
    int* health = reinterpret_cast<int*>(static_cast<char*>(unit) + kCharacterCurrentHealthOffset);
    if (!card || !ReadAt(unit, kCharacterMaxHealthOffset, &max_health) || max_health <= 0 ||
        !IsWritableAddress(health, sizeof(int)) || !ReadCharacterGeneration(unit, &generation)) return false;
    int* stamps = reinterpret_cast<int*>(card + kEquipmentAuxOffset);
    const ULONGLONG now = GetTickCount64();
    const bool same_blow = g_stamp_last.unit == unit && g_stamp_last.generation == generation && now < g_stamp_last.until;
    if (!same_blow) {
        ++*stamps;
        if (*stamps >= kStampLives) {
            const int slot = g_stamp_end_next;
            g_stamp_end_next = (slot + 1) % kMaxStampEnds;
            g_stamp_ends[slot] = {unit, generation, ReadBattleKey(unit)};
            QueueGameCallback(unit, &RunStampEnd, static_cast<std::uintptr_t>(slot));
            return false;
        }
        g_stamp_last = {unit, generation, now + kStampWindowMs};
        LogOnce(&g_logged_stamp, kOwner, "stamp card: a life was stamped");
    }
    *health = max_health;
    return true;
}

constexpr const char* kGearLaserAbility = "REATLaserPointerUse";
struct LaserPick {
    void* unit;
    std::uint64_t generation;
    void* battle;
    unsigned turn;
    void* enemy;
    std::uint64_t enemy_generation;
    bool done;
};
LaserPick g_laser_pick = {};
volatile LONG g_logged_laser = 0;

bool GearIsLaser(const void* ability) {
    const void* gon = nullptr;
    return ability && ReadAt(ability, 0x28, &gon) && gon &&
           IsReadableAddress(static_cast<const char*>(gon) + 0x88, sizeof(GameString)) &&
           StdStringEquals(static_cast<const char*>(gon) + 0x88, kGearLaserAbility);
}

LaserPick* GearLaserState(void* unit) {
    LaserPick& p = g_laser_pick;
    std::uint64_t generation = 0;
    if (!unit || p.unit != unit || p.turn != static_cast<unsigned>(g_turn_number) || p.battle != ReadBattleKey(unit) ||
        !ReadCharacterGeneration(unit, &generation) || p.generation != generation) return nullptr;
    return &p;
}

void* GearLaserEnemy(void* unit) {
    LaserPick* p = GearLaserState(unit);
    return p && !p->done && p->enemy && CharacterGenerationIs(p->enemy, p->enemy_generation) &&
           ReadBattleKey(p->enemy) == p->battle && !UnitIsDead(p->enemy) ? p->enemy : nullptr;
}

bool GearLaserBlocked(const void* ability, void* unit) {
    if (!GearIsLaser(ability)) return false;
    LaserPick* p = GearLaserState(unit);
    return p && p->done;
}

bool GearLaserTargetAllowed(void* ability, std::uint64_t target) {
    BoardPosition tile{};
    if (!GearIsLaser(ability)) return true;
    void* unit = AbilityCaster(ability);
    if (!unit || !ReadBoardPosition(target, &tile)) return false;
    void* there = FindCharacterAtPosition(unit, tile);
    if (void* enemy = GearLaserEnemy(unit)) return there != enemy;
    return there && ClairEnemy(unit, there) && !ClairUnitIsBoss(there) && !ClairLockOf(there);
}

void GearLaserOnTrigger(void* ability, void* unit, const void* turn_action) {
    std::uint64_t target = 0;
    BoardPosition tile{};
    if (!unit || !GearIsLaser(ability) || GearPreviewUnit(unit) || !ReadAt(turn_action, 0x10, &target) ||
        !ReadBoardPosition(target, &tile)) return;
    if (void* enemy = GearLaserEnemy(unit)) {
        ClairPlan plan = {};
        plan.unit = enemy;
        plan.battle = ReadBattleKey(enemy);
        plan.generation = g_laser_pick.enemy_generation;
        plan.origin = plan.pivot = ClairTileOf(enemy);
        plan.order = kClairLaserOrder;
        plan.count = 1;
        plan.steps[0].move = true;
        plan.steps[0].target = target;
        BoardPosition from{}, facing{};
        ReadBoardPosition(plan.origin, &from);
        if (std::abs(tile.x - from.x) >= std::abs(tile.y - from.y)) facing.x = tile.x < from.x ? -1 : 1;
        else facing.y = tile.y < from.y ? -1 : 1;
        plan.steps[0].facing = PackBoardPosition(facing);
        void* move = nullptr;
        if (ReadAt(enemy, kClairMoveAbility, &move)) ClairAbilityId(move, plan.steps[0].id);
        ClairRemoveStatus(enemy, kClairLaserOrder);
        const int used = g_clair_used_serial;
        ClairLockUnit(unit, plan);
        g_clair_used_serial = used;
        g_laser_pick.done = true;
        LogOnce(&g_logged_laser, kOwner, "laser pointer: an enemy will chase the dot");
        return;
    }
    void* enemy = FindCharacterAtPosition(unit, tile);
    if (!enemy || !ClairEnemy(unit, enemy) || ClairUnitIsBoss(enemy)) return;
    LaserPick p = {unit, 0, ReadBattleKey(unit), static_cast<unsigned>(g_turn_number), enemy, 0, false};
    if (!ReadCharacterGeneration(unit, &p.generation) || !ReadCharacterGeneration(enemy, &p.enemy_generation)) return;
    g_laser_pick = p;
    if (ClairStatusFor(kClairLaserOrder)[0])
        DispatchStatusThroughChain(enemy, ClairStatusFor(kClairLaserOrder), 1, unit);
}

void RunGearWater(std::uintptr_t payload) {
    GearPending p;
    if (!GearTake(payload, &p)) return;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0, w = 0, h = 0;
    if (!ReadUnitFootprint(p.unit, &x0, &y0, &x1, &y1, &w, &h)) return;
    const bool over = (p.dx > 0 && x1 >= w - 1) || (p.dx < 0 && x0 <= 0) ||
                      (p.dy > 0 && y1 >= h - 1) || (p.dy < 0 && y0 <= 0);
    if (!over) return;
    LogOnce(&g_logged_gear_water, kOwner, "glass of water: an enemy was knocked off the board");
    DispatchVanillaEffect(p.unit, "LaunchOffScreenInstakill", 1, p.wearer);
}

bool GearHitWatch(void* victim, const void* hit) {
    if (!victim || !hit || !IsReadableAddress(hit, kDamageInstanceBytes) || GearPreviewUnit(victim)) return false;
    if (*reinterpret_cast<const int*>(static_cast<const char*>(hit) + kDamageInstanceKnockbackOffset) <= 0) return false;
    void* attacker = DamageInstanceAttacker(hit);
    return attacker && attacker != victim && UnitWearsGear(attacker, kGearWater) &&
           StandUnitIsFoe(attacker, victim) && !ClairUnitIsBoss(victim);
}

void GearAfterHit(void* victim, const void* hit, bool missed) {
    const char* h = static_cast<const char*>(hit);
    void* attacker = DamageInstanceAttacker(hit);
    if (missed) return;
    int dx = *reinterpret_cast<const int*>(h + kDamageInstanceDirectionOffset);
    int dy = *reinterpret_cast<const int*>(h + kDamageInstanceDirectionOffset + 4);
    if (!dx && !dy) {
        BoardPosition a{}, v{};
        void* at = FindCharacterTacticsObject(attacker);
        void* vt = FindCharacterTacticsObject(victim);
        if (!at || !vt || !ReadTacticsPosition(at, &a) || !ReadTacticsPosition(vt, &v)) return;
        dx = v.x - a.x;
        dy = v.y - a.y;
        if (std::abs(dx) > std::abs(dy)) dy = 0;
        else if (std::abs(dy) > std::abs(dx)) dx = 0;
    }
    GearQueue(victim, attacker, dx, dy, &RunGearWater);
}

struct CucumberSeen { void* unit; std::uint64_t generation; void* battle; };
CucumberSeen g_cucumber_seen[kMaxCucumberSeen] = {};
int g_cucumber_seen_next = 0;

bool CucumberFirstTime(void* unit) {
    CucumberSeen entry = {unit, 0, ReadBattleKey(unit)};
    if (!entry.battle || !ReadCharacterGeneration(unit, &entry.generation)) return false;
    for (const CucumberSeen& s : g_cucumber_seen) {
        if (s.unit == unit && s.generation == entry.generation && s.battle == entry.battle) return false;
    }
    g_cucumber_seen[g_cucumber_seen_next] = entry;
    g_cucumber_seen_next = (g_cucumber_seen_next + 1) % kMaxCucumberSeen;
    return true;
}

void RunGearCucumber(std::uintptr_t payload) {
    GearPending p;
    if (!GearTake(payload, &p)) return;
    void* object = FindCharacterTacticsObject(p.unit);
    void* wearer_object = FindCharacterTacticsObject(p.wearer);
    BoardPosition from{}, scare{};
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0, w = 0, h = 0;
    if (object && wearer_object && ReadTacticsPosition(object, &from) && ReadTacticsPosition(wearer_object, &scare) &&
        ReadUnitFootprint(p.unit, &x0, &y0, &x1, &y1, &w, &h) && x0 == x1 && y0 == y1 && !ClairUnitIsBoss(p.unit)) {
        int best = std::abs(from.x - scare.x) + std::abs(from.y - scare.y);
        BoardPosition to = from;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            const int away = std::abs(x - scare.x) + std::abs(y - scare.y);
            if (away > best && DukeTileFree(p.unit, BoardPosition{x, y})) {
                best = away;
                to = {x, y};
            }
        }
        if (to.x != from.x || to.y != from.y) MoveWithMirrorSlide(object, to, nullptr, true);
    }
    DispatchVanillaEffect(p.unit, "Stun", 1, p.wearer);
    LogOnce(&g_logged_gear_cucumber, kOwner, "cucumber: an enemy leapt away");
}

void CucumberLook(void* wearer) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0, w = 0, h = 0;
    if (!FollowUpCharacterAlive(wearer) || UnitIsDead(wearer) ||
        !ReadUnitFootprint(wearer, &x0, &y0, &x1, &y1, &w, &h)) return;
    static const int kSteps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const auto& step : kSteps) {
        void* enemy = FindCharacterAtPosition(wearer, BoardPosition{x0 + step[0], y0 + step[1]});
        unsigned char inanimate = 1;
        if (!enemy || enemy == wearer || !ReadAt(enemy, 0xCD9, &inanimate) || inanimate || UnitIsDead(enemy) ||
            !StandUnitIsFoe(wearer, enemy) || !CucumberFirstTime(enemy)) continue;
        GearQueue(enemy, wearer, 0, 0, &RunGearCucumber);
    }
}

void GearCucumberCheck(void* unit) {
    if (!unit || GearPreviewUnit(unit)) return;
    if (UnitWearsGear(unit, kGearCucumber)) CucumberLook(unit);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0, w = 0, h = 0;
    if (!ReadUnitFootprint(unit, &x0, &y0, &x1, &y1, &w, &h)) return;
    for (int y = y0 - 1; y <= y1 + 1; ++y) for (int x = x0 - 1; x <= x1 + 1; ++x) {
        const bool side = (x >= x0 && x <= x1) != (y >= y0 && y <= y1);
        if (!side || x < 0 || y < 0 || x >= w || y >= h) continue;
        void* other = FindCharacterAtPosition(unit, BoardPosition{x, y});
        if (other && other != unit && UnitWearsGear(other, kGearCucumber)) CucumberLook(other);
    }
}

void* g_alarm_battle = nullptr;
int g_alarm_round = -1;

void GearAlarmCheck(void* unit) {
    void* battle = ReadBattleKey(unit);
    const int round = BattleRound(unit);
    if (!battle || round < 1 || (battle == g_alarm_battle && round == g_alarm_round)) return;
    g_alarm_battle = battle;
    g_alarm_round = round;
    int w = 0, h = 0;
    if (round % kAlarmEveryRounds != 0 || !ReadTacticsGridSize(unit, &w, &h) || w <= 0 || h <= 0 || w > 64 || h > 64) return;
    void* cats[32] = {};
    int count = 0;
    void* wearer = nullptr;
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        void* cat = FindCharacterAtPosition(unit, BoardPosition{x, y});
        if (!cat || !ShieldUnitCatData(cat) || GearPreviewUnit(cat) || UnitIsDead(cat) || !FollowUpCharacterAlive(cat)) continue;
        bool known = false;
        for (int i = 0; i < count; ++i) known = known || cats[i] == cat;
        if (known || count >= 32) continue;
        cats[count++] = cat;
        if (!wearer && UnitWearsGear(cat, kGearAlarm)) wearer = cat;
    }
    if (!wearer) return;
    for (int i = 0; i < count; ++i) {
        if (cats[i] == wearer || !StandUnitIsFoe(wearer, cats[i]))
            DispatchVanillaEffect(cats[i], "TakeExtraTurnEndOfRound", 1, wearer);
    }
    LogOnce(&g_logged_gear_alarm, kOwner, "alarm clock: the team takes a second turn this round");
}

void GearTurnBegin(void* unit) {
    if (!unit || GearPreviewUnit(unit)) return;
    GearAlarmCheck(unit);
    GearCucumberCheck(unit);
}

#include "mound_last_gear.inl"
