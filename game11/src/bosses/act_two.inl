enum class ActTwoRole { none, caretaker, button, lackey, day, night, core, piece, horn, orb, bomb, decoy, gift, eyes, lamp };

ActTwoRole ActTwoKind(void* unit) {
    char role[16] = {};
    const void* data = unit ? BulletUnitData(unit) : nullptr;
    if (!data)
        return ActTwoRole::none;
    struct Entry {
        const void* data;
        ActTwoRole role;
    };
    static Entry cache[256] = {};
    Entry& entry = cache[(reinterpret_cast<std::uintptr_t>(data) >> 4) % 256];
    if (entry.data == data)
        return entry.role;
    entry = {data, ActTwoRole::none};
    static const char* const names[] = {"",     "caretaker", "button", "lackey", "day", "night",
                                        "core", "piece",     "horn",   "orb",    "bomb", "double", "gift", "eyes", "lamp"};
    if (ReadGonFieldString(data, "act_two_role", role, sizeof(role))) {
        for (int i = 1; i < static_cast<int>(sizeof(names) / sizeof(names[0])); ++i)
            if (TextEquals(role, names[i])) {
                entry.role = static_cast<ActTwoRole>(i);
                break;
            }
    }
    return entry.role;
}

struct ActTwoActor {
    void* unit;
    std::uint64_t generation;
    void* target;
    std::uint64_t target_generation;
    BoardPosition home;
    int turns;
    bool climbing;
    bool borrowed;
    bool treated;
    bool armed;
    bool button_pending;
    char original[4][kIdBufSize];
    int care_phase;
    int care_plan;
    int care_last_up;
    int care_last_floor;
    BoardPosition care_anchor;
    bool care_go_up;
    int zone_count;
    signed char zone[24][2];
    int lackey_stage;
    BoardPosition horn_hole;
    int placed_round;
};

ActTwoActor* ActTwoTrack(void* unit) {
    static void* board = nullptr;
    static ActTwoActor actors[64] = {};
    void* battle = ReadBattleKey(unit);
    std::uint64_t gen = 0;
    if (!ReadCharacterGeneration(unit, &gen))
        return nullptr;
    if (battle && board != battle) {
        board = battle;
        MemoryZeroBytes(actors, sizeof(actors));
    }
    ActTwoActor* available = nullptr;
    for (auto& a : actors) {
        if (a.unit == unit && a.generation == gen)
            return &a;
        if (!available && (!a.unit || !CharacterGenerationIs(a.unit, a.generation) || UnitIsDead(a.unit)))
            available = &a;
    }
    if (available) {
        *available = {};
        available->unit = unit;
        available->generation = gen;
        ForecastUnitTile(unit, &available->home);
    }
    return available;
}

int ActTwoDistance(BoardPosition a, BoardPosition b) {
    return std::abs(a.x - b.x) + std::abs(a.y - b.y);
}

void* ActTwoNearest(void* source, ActTwoRole kind, bool cat = false) {
    void* units[128];
    const int n = cat ? CollectPlayerCats(source, units, 128) : CollectBoardUnits(source, units, 128);
    BoardPosition from{};
    ForecastUnitTile(source, &from);
    int best = 1 << 30;
    void* found = nullptr;
    for (int i = 0; i < n; ++i) {
        BoardPosition at{};
        if (units[i] == source || !FollowUpCharacterAlive(units[i]) ||
            (!cat && ActTwoKind(units[i]) != kind) || !ForecastUnitTile(units[i], &at))
            continue;
        if (kind == ActTwoRole::lackey) {
            ActTwoActor* patient = ActTwoTrack(units[i]);
            if (patient && patient->treated)
                continue;
        }
        int d = ActTwoDistance(from, at);
        if (d < best) {
            best = d;
            found = units[i];
        }
    }
    return found;
}

bool ActTwoSpace(void* unit, BoardPosition anchor, int range_min, int range_max, int size,
                 BoardPosition* out) {
    int w = 0, h = 0, count = 0;
    if (!ReadTacticsGridSize(unit, &w, &h) || w > 64 || h > 64)
        return false;
    for (int y = 0; y + size <= h; ++y)
        for (int x = 0; x + size <= w; ++x) {
            int d = ActTwoDistance({x, y}, anchor);
            if (d < range_min || d > range_max)
                continue;
            bool free = true;
            for (int i = 0; i < size && free; ++i)
                for (int j = 0; j < size && free; ++j)
                    free = !TileHoldsAnyUnit(unit, {x + i, y + j}) && DukeTileFree(unit, {x + i, y + j});
            if (free && NextUnitReactionRandom() % ++count == 0)
                *out = {x, y};
        }
    return count > 0;
}

void ActTwoSplat(std::uintptr_t value) {
    auto* patient = reinterpret_cast<ActTwoActor*>(value);
    if (!CharacterGenerationIs(patient->unit, patient->generation) ||
        ActTwoKind(patient->unit) != ActTwoRole::lackey)
        return;
    void* status = StomachLaunchStatus(patient->unit);
    if (status && g_game_base &&
        PrologueMatches(g_game_base, kLaunchLandRva, kExpectedLaunchLandPrologue,
                        sizeof(kExpectedLaunchLandPrologue))) {
        reinterpret_cast<LaunchLandFn>(g_game_base + kLaunchLandRva)(status);
    }
    DispatchVanillaEffect(patient->unit, "Die", 1, patient->unit);
}

enum CareMove { kCareNone, kCareScoop, kCareVent, kCareRain, kCareLand, kCarePamper, kCareKitty, kCareSerum };

bool CareUp(void* u) {
    BoardPosition at{};
    return !ForecastUnitTile(u, &at) || at.x < 0 || at.y < 0;
}

bool CareActorLive(const ActTwoActor* a) {
    return a && a->unit && CharacterGenerationIs(a->unit, a->generation) && !UnitIsDead(a->unit) &&
           ActTwoKind(a->unit) == ActTwoRole::caretaker;
}

void CareZoneAdd(ActTwoActor& a, int x, int y, int w, int h) {
    if (x < 0 || y < 0 || x >= w || y >= h || a.zone_count >= 24)
        return;
    a.zone[a.zone_count][0] = static_cast<signed char>(x);
    a.zone[a.zone_count][1] = static_cast<signed char>(y);
    ++a.zone_count;
}

bool CareInZone(const ActTwoActor& a, BoardPosition p) {
    for (int i = 0; i < a.zone_count; ++i)
        if (a.zone[i][0] == p.x && a.zone[i][1] == p.y)
            return true;
    return false;
}

int CareZoneTiles(void* caster, std::uint64_t* out, int capacity) {
    ActTwoActor* a = caster && ActTwoKind(caster) == ActTwoRole::caretaker ? ActTwoTrack(caster) : nullptr;
    int count = 0;
    for (int i = 0; a && i < a->zone_count; ++i)
        SceneAddTile(out, capacity, &count, a->zone[i][0], a->zone[i][1]);
    return count;
}

volatile LONG g_logged_care_bad_cat = 0;

int CareMutations(void* cat) {
    if (!g_cat_mutations || !CharacterHasCatData(cat))
        return 0;
    void* tactics = FindCharacterTacticsObject(cat);
    void* data = *reinterpret_cast<void* const*>(static_cast<const char*>(tactics) + kTacticsObjectCatDataOffset);
    if (!data || !IsReadableAddress(data, 0xC30)) {
        LogOnce(&g_logged_care_bad_cat, kOwner, "Act 2: a cat's data wasn't readable; C4/R3-Taker picks by health");
        return 0;
    }
    return CatMutationCount(data);
}

void* CarePickCat(void* u, int which) {
    void* cats[16];
    const int n = CollectPlayerCats(u, cats, 16);
    BoardPosition from{};
    ForecastUnitTile(u, &from);
    void* best = nullptr;
    int best_score = -1, seen = 0;
    for (int i = 0; i < n; ++i) {
        BoardPosition at{};
        if (!WhistlePlayerCat(cats[i]) || !ForecastUnitTile(cats[i], &at) || at.x < 0 || at.y < 0)
            continue;
        if (which == 3) {
            if (NextUnitReactionRandom() % static_cast<std::uint64_t>(++seen) == 0)
                best = cats[i];
            continue;
        }
        const int score = which == 0   ? CareMutations(cats[i]) * 1000 + ReadCurrentHealth(cats[i])
                          : which == 1 ? ActTwoDistance(from, at)
                                       : ReadCurrentHealth(cats[i]);
        if (score > best_score) {
            best_score = score;
            best = cats[i];
        }
    }
    return best;
}

void* CareLackey(void* u) {
    return ActTwoNearest(u, ActTwoRole::lackey);
}

bool CareSerum(void* u, void* lackey) {
    BoardPosition at{};
    ActTwoActor* child = lackey ? ActTwoTrack(lackey) : nullptr;
    if (!child || !ForecastUnitTile(lackey, &at))
        return false;
    static const char* const ids[] = {"REATCareSerum1", "REATCareSerum2", "REATCareSerum3"};
    const int stage = child->lackey_stage < 2 ? child->lackey_stage : 2;
    if (!CastUnitAbilityAt(u, ids[stage], at))
        return false;
    if (child->lackey_stage < 2)
        ++child->lackey_stage;
    return true;
}

bool CareSelfCast(void* u, const char* id) {
    BoardPosition at{};
    return ForecastUnitTile(u, &at) && CastUnitAbilityAt(u, id, at);
}

void CareRelease(void* u) {
    BoardPosition here{}, tile{};
    if (!RefugeHolding(u) || CareUp(u) || !ForecastUnitTile(u, &here))
        return;
    if (ActTwoSpace(u, here, 2, 3, 1, &tile) || ActTwoSpace(u, here, 1, 6, 1, &tile))
        CastUnitAbilityAt(u, "REATCareRelease", tile);
}

void CareReleaseNow(std::uintptr_t value) {
    auto* a = reinterpret_cast<ActTwoActor*>(value);
    if (CareActorLive(a))
        CareRelease(a->unit);
}

void CarePlan(void* u, ActTwoActor& a) {
    int w = 0, h = 0;
    BoardPosition here{}, at{};
    if (!ReadTacticsGridSize(u, &w, &h) || w <= 1 || h <= 1 || w > 64 || h > 64 || !ForecastUnitTile(u, &here))
        return;
    a.zone_count = 0;
    a.target = nullptr;
    a.care_plan = kCareNone;
    int move = kCareNone;
    int moves[3], n = 0;
    for (int m = kCareScoop; m <= kCareRain; ++m)
        if (m != a.care_last_up)
            moves[n++] = m;
    move = moves[NextUnitReactionRandom() % static_cast<std::uint64_t>(n)];
    void* cat = CarePickCat(u, move == kCareScoop ? 0 : move == kCareRain ? 2 : 3);
    if (!cat || !ForecastUnitTile(cat, &at))
        return;
    a.target = cat;
    a.care_anchor = at;
    if (move == kCareScoop) {
        int x = at.x - static_cast<int>(NextUnitReactionRandom() % 2);
        int y = at.y - static_cast<int>(NextUnitReactionRandom() % 2);
        x = x < 0 ? 0 : (x > w - 2 ? w - 2 : x);
        y = y < 0 ? 0 : (y > h - 2 ? h - 2 : y);
        for (int dy = 0; dy < 2; ++dy)
            for (int dx = 0; dx < 2; ++dx)
                CareZoneAdd(a, x + dx, y + dy, w, h);
    } else if (move == kCareVent) {
        for (int x = 0; x < w; ++x)
            CareZoneAdd(a, x, at.y, w, h);
    } else {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                CareZoneAdd(a, at.x + dx, at.y + dy, w, h);
    }
    a.care_last_up = move;
    ReadCharacterGeneration(a.target, &a.target_generation);
    a.care_plan = move;
    static const char* const ids[] = {"", "REATCareScoop", "REATCareVent", "REATCareRain", "REATCareScoop"};
    if (!CastUnitAbilityAt(u, ids[move], here, nullptr, true))
        Log(kOwner, "Act 2: C4/R3-Taker could not warn her ceiling move");
}

void CarePlanUp(std::uintptr_t value) {
    auto* a = reinterpret_cast<ActTwoActor*>(value);
    if (CareActorLive(a) && a->care_phase != 2 && CareUp(a->unit))
        CarePlan(a->unit, *a);
}

void CareGoUp(std::uintptr_t value) {
    auto* a = reinterpret_cast<ActTwoActor*>(value);
    if (!CareActorLive(a) || a->care_phase == 2 || CareUp(a->unit) || RefugeHolding(a->unit))
        return;
    ForecastUnitTile(a->unit, &a->home);
    if (CareSelfCast(a->unit, "REATCareLeave") && !QueueGameCallback(a->unit, &CarePlanUp, value))
        CarePlanUp(value);
}

void CareAfterLand(std::uintptr_t value) {
    auto* a = reinterpret_cast<ActTwoActor*>(value);
    if (!CareActorLive(a) || CareUp(a->unit))
        return;
    const int plan = a->care_plan;
    a->care_plan = kCareNone;
    void* target = a->target && CharacterGenerationIs(a->target, a->target_generation) &&
                           FollowUpCharacterAlive(a->target)
                       ? a->target
                       : nullptr;
    BoardPosition at{};
    if (plan == kCareScoop && target && WhistlePlayerCat(target) && ForecastUnitTile(target, &at) &&
               CareInZone(*a, at)) {
        CastUnitAbilityAt(a->unit, "REATCareInject", at);
    }
    a->zone_count = 0;
}

void CareLandNow(std::uintptr_t value) {
    auto* a = reinterpret_cast<ActTwoActor*>(value);
    if (!CareActorLive(a) || !CareUp(a->unit))
        return;
    void* u = a->unit;
    BoardPosition land{}, corner{127, 127};
    bool found = false;
    if ((a->care_plan == kCareScoop || a->care_plan == kCareLand) && a->zone_count == 4) {
        for (int i = 0; i < 4; ++i) {
            if (a->zone[i][0] < corner.x) corner.x = a->zone[i][0];
            if (a->zone[i][1] < corner.y) corner.y = a->zone[i][1];
        }
        found = ActTwoSpace(u, corner, 0, 0, 2, &land);
    }
    const BoardPosition anchor = a->zone_count > 0 ? a->care_anchor : a->home;
    if (!found)
        found = ActTwoSpace(u, anchor, 2, 4, 2, &land) || ActTwoSpace(u, anchor, 1, 100, 2, &land);
    if (!found)
        return;
    const char* lands = a->care_plan == kCareScoop  ? "REATCareLandScoop"
                        : a->care_plan == kCareVent ? "REATCareLandVent"
                        : a->care_plan == kCareRain ? "REATCareLandRain"
                                                    : "REATCareReturn";
    if (CastUnitAbilityAt(u, lands, land) && !QueueGameCallback(u, &CareAfterLand, value))
        CareAfterLand(value);
}

void CareOpening(void* u, ActTwoActor& a) {
    void* bait = ActTwoNearest(u, ActTwoRole::lackey);
    if (bait) {
        ActTwoActor* intro = ActTwoTrack(bait);
        if (intro) {
            intro->treated = true;
            CastUnitAbilityAt(u, "REATCareOpening", intro->home);
            DispatchVanillaEffect(bait, "LaunchOffScreen", 1, u);
            if (!QueueGameCallback(u, &ActTwoSplat, reinterpret_cast<std::uintptr_t>(intro)))
                ActTwoSplat(reinterpret_cast<std::uintptr_t>(intro));
        } else {
            DispatchVanillaEffect(bait, "Die", 1, u);
        }
    }
    a.care_go_up = true;
}

void CareFloorTurn(void* u, ActTwoActor& a) {
    if (a.care_phase == 2) {
        CareSelfCast(u, "REATCareLullaby");
        if (void* lackey = CareLackey(u))
            CareSerum(u, lackey);
        return;
    }
    if (RefugeHolding(u)) {
        CareRelease(u);
    } else {
        void* lackey = CareLackey(u);
        int moves[3], n = 0;
        if (lackey && a.care_last_floor != kCareSerum) {
            moves[n++] = kCareSerum;
        } else {
            if (a.care_last_floor != kCarePamper) moves[n++] = kCarePamper;
            if (a.care_last_floor != kCareKitty) moves[n++] = kCareKitty;
        }
        const int move = moves[NextUnitReactionRandom() % static_cast<std::uint64_t>(n)];
        a.care_last_floor = move;
        BoardPosition at{};
        if (move == kCareSerum) {
            CareSerum(u, lackey);
        } else if (void* cat = CarePickCat(u, move == kCarePamper ? 0 : 1)) {
            if (ForecastUnitTile(cat, &at))
                CastUnitAbilityAt(u, move == kCarePamper ? "REATCarePamper" : "REATCareGoodKitty", at);
        }
    }
    a.care_go_up = true;
}

void CareTurn(void* u, ActTwoActor& a) {
    const std::uintptr_t value = reinterpret_cast<std::uintptr_t>(&a);
    if (CareUp(u)) {
        if (!QueueGameCallback(u, &CareLandNow, value))
            CareLandNow(value);
        return;
    }
    if (a.turns == 1) {
        CareOpening(u, a);
        return;
    }
    CareFloorTurn(u, a);
}

void CareLightsOut(std::uintptr_t value) {
    auto* a = reinterpret_cast<ActTwoActor*>(value);
    if (!CareActorLive(a) || CareUp(a->unit))
        return;
    CareRelease(a->unit);
    CareSelfCast(a->unit, "REATCareLightsOut");
}

void CareAfterHit(void* caretaker) {
    ActTwoActor* a = ActTwoTrack(caretaker);
    int shield = 0;
    if (!a || a->care_phase == 2 || UnitIsDead(caretaker) || !ReadAt(caretaker, kCharacterShieldOffset, &shield) ||
        shield > 0)
        return;
    a->care_phase = 2;
    Log(kOwner, "Act 2: C4/R3-Taker's Shield broke, COMFORT.mp3");
    const std::uintptr_t value = reinterpret_cast<std::uintptr_t>(a);
    if (!QueueGameCallback(caretaker, &CareLightsOut, value))
        CareLightsOut(value);
}

bool MirageOnBoard(void* unit) {
    BoardPosition at{};
    return unit && !UnitIsDead(unit) && ForecastUnitTile(unit, &at) && at.x >= 0 && at.y >= 0 &&
           FindCharacterAtPosition(unit, at) == unit;
}

constexpr int kMirageMaxGifts = 48;
constexpr int kMirageSight = 2;
constexpr int kMirageEyes = 4;
constexpr int kMirageFedDamage = 1;
constexpr int kMirageFedCap = 6;

struct MirageGift {
    void* unit;
    std::uint64_t generation;
    BoardPosition at;
    bool mantle;
};

struct MirageFeast {
    void* battle;
    MirageGift gifts[kMirageMaxGifts];
    int gift_count;
    int fed;
    bool locked;
    void* day;
    std::uint64_t day_generation;
    void* night;
    std::uint64_t night_generation;
    bool night_ready;
    void* eyes;
    std::uint64_t eyes_generation;
    void* lamp;
    std::uint64_t lamp_generation;
    void* hurt_by[8];
    int hurt[8];
};
MirageFeast g_mirage = {};

MirageFeast& MirageFor(void* unit) {
    void* battle = unit ? ReadBattleKey(unit) : nullptr;
    if (battle && g_mirage.battle != battle) {
        MemoryZeroBytes(&g_mirage, sizeof(g_mirage));
        g_mirage.battle = battle;
    }
    return g_mirage;
}

bool MirageLive(void* unit, std::uint64_t generation) {
    return unit && CharacterGenerationIs(unit, generation) && !UnitIsDead(unit);
}

void MirageAddGift(void* gift) {
    MirageFeast& m = MirageFor(gift);
    BoardPosition at{};
    if (m.locked || m.gift_count >= kMirageMaxGifts || !ForecastUnitTile(gift, &at))
        return;
    for (int i = 0; i < m.gift_count; ++i)
        if (m.gifts[i].unit == gift)
            return;
    MirageGift& g = m.gifts[m.gift_count++];
    g.unit = gift;
    ReadCharacterGeneration(gift, &g.generation);
    g.at = at;
    g.mantle = UnitHasRingTag(gift, "reat_mirage_mantle");
}

void MirageCheckGifts(void* reference) {
    MirageFeast& m = MirageFor(reference);
    for (int i = 0; i < m.gift_count;) {
        MirageGift& g = m.gifts[i];
        BoardPosition at{};
        const bool gone = !MirageLive(g.unit, g.generation) || !ForecastUnitTile(g.unit, &at) || at.x < 0;
        if (!gone) {
            g.at = at;
            ++i;
            continue;
        }
        if (!m.locked) {
            ++m.fed;
            if (g.mantle && MirageLive(m.day, m.day_generation)) {
                void* cats[16];
                const int n = CollectPlayerCats(reference, cats, 16);
                for (int c = 0; c < n; ++c) {
                    BoardPosition p{};
                    if (WhistlePlayerCat(cats[c]) && ForecastUnitTile(cats[c], &p) && ActTwoDistance(p, g.at) <= 1) {
                        DispatchStatusThroughChain(cats[c], "Charmed", 1, m.day);
                        break;
                    }
                }
            }
        }
        m.gifts[i] = m.gifts[--m.gift_count];
    }
}

void MirageSundown(void* day) {
    MirageCheckGifts(day);
    MirageFeast& m = MirageFor(day);
    if (!m.locked) {
        m.locked = true;
        char text[80];
        wsprintfA(text, "Act 2: Mirage's sundown, %d gift(s) taken", m.fed);
        Log(kOwner, text);
    }
}

bool MirageLit(void* reference, BoardPosition p) {
    void* grid = HoleGrid(reference);
    if (!grid || !g_game_base)
        return false;
    auto tile_at = reinterpret_cast<HoleGridTileAtFn>(g_game_base + kHoleGridTileAtRva);
    int w = 0, h = 0;
    if (!ReadTacticsGridSize(reference, &w, &h))
        return false;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
            const BoardPosition q{p.x + dx, p.y + dy};
            if (q.x < 0 || q.y < 0 || q.x >= w || q.y >= h)
                continue;
            void* tile = tile_at(grid, PackBoardPosition(q), 0);
            if (tile && IsReadableAddress(static_cast<char*>(tile) + kHoleTileNameKey, sizeof(GameString)) &&
                (StdStringEquals(static_cast<char*>(tile) + kHoleTileNameKey, "TILE_FIRETILE_NAME") ||
                 StdStringEquals(static_cast<char*>(tile) + kHoleTileNameKey, "TILE_LAVATILE_NAME")))
                return true;
        }
    return false;
}

bool MirageSeen(void* night) {
    BoardPosition at{}, c{};
    if (!ForecastUnitTile(night, &at) || MirageLit(night, at))
        return true;
    void* acting = g_current_turn_character;
    return acting && WhistlePlayerCat(acting) && ForecastUnitTile(acting, &c) && ActTwoDistance(c, at) <= kMirageSight;
}

ULONGLONG g_mirage_dark_tick = 0;
bool g_mirage_lamp_pending = false;

void MirageLampFollow(std::uintptr_t) {
    g_mirage_lamp_pending = false;
    void* acting = g_current_turn_character;
    BoardPosition at{}, lamp{};
    if (!MirageLive(g_mirage.lamp, g_mirage.lamp_generation) || !acting || !WhistlePlayerCat(acting) ||
        !ForecastUnitTile(acting, &at) || !ForecastUnitTile(g_mirage.lamp, &lamp) || (lamp.x == at.x && lamp.y == at.y))
        return;
    StomachMove(g_mirage.lamp, PackBoardPosition(at), true);
}

void PollMirageDark() {
    if (!g_mirage.night) {
        g_mirage_dark_entity = nullptr;
        return;
    }
    if (!CombatScreenUp() || !MirageLive(g_mirage.night, g_mirage.night_generation)) {
        g_mirage_dark_entity = nullptr;
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (now - g_mirage_dark_tick < kVisionRefreshMs)
        return;
    g_mirage_dark_tick = now;
    void* acting = g_current_turn_character;
    BoardPosition cat{}, lamp{};
    if (!g_mirage_lamp_pending && MirageLive(g_mirage.lamp, g_mirage.lamp_generation) && acting &&
        WhistlePlayerCat(acting) && ForecastUnitTile(acting, &cat) && ForecastUnitTile(g_mirage.lamp, &lamp) &&
        (lamp.x != cat.x || lamp.y != cat.y))
        g_mirage_lamp_pending = QueueGameCallback(g_mirage.lamp, &MirageLampFollow, 0);
    void* entity = nullptr;
    g_mirage_dark_entity =
        !MirageSeen(g_mirage.night) && ReadAt(g_mirage.night, 0x18, &entity) ? entity : nullptr;
}

void MirageCatTurnBegin(void* cat) {
    MirageFeast& m = MirageFor(cat);
    BoardPosition at{}, c{};
    if (!MirageLive(m.night, m.night_generation) || MirageLive(m.eyes, m.eyes_generation) ||
        !ForecastUnitTile(m.night, &at) || !ForecastUnitTile(cat, &c) || at.x < 0 || MirageLit(cat, at))
        return;
    const int d = ActTwoDistance(c, at);
    if (d > kMirageSight && d <= kMirageEyes)
        CastUnitAbilityAt(m.night, "REATMirageEyesSpawn", at);
}

void MirageCatTurnEnd(void* cat) {
    MirageFeast& m = MirageFor(cat);
    if (MirageLive(m.eyes, m.eyes_generation))
        DispatchVanillaEffect(m.eyes, "Die", 1, m.eyes);
    m.eyes = nullptr;
}

void MirageNoteHurt(void* night, void* attacker, int amount) {
    if (!WhistlePlayerCat(attacker) || amount <= 0)
        return;
    MirageFeast& m = MirageFor(night);
    int slot = -1;
    for (int i = 0; i < 8 && slot < 0; ++i)
        if (m.hurt_by[i] == attacker)
            slot = i;
    for (int i = 0; i < 8 && slot < 0; ++i)
        if (!m.hurt_by[i])
            slot = i;
    if (slot < 0)
        return;
    m.hurt_by[slot] = attacker;
    m.hurt[slot] += amount;
}

void* MirageTopAttacker(void* night) {
    MirageFeast& m = MirageFor(night);
    void* best = nullptr;
    int most = 0;
    for (int i = 0; i < 8; ++i)
        if (m.hurt_by[i] && m.hurt[i] > most && WhistlePlayerCat(m.hurt_by[i])) {
            most = m.hurt[i];
            best = m.hurt_by[i];
        }
    MemoryZeroBytes(m.hurt_by, sizeof(m.hurt_by));
    MemoryZeroBytes(m.hurt, sizeof(m.hurt));
    return best;
}

void MirageNightStep(std::uintptr_t value) {
    const int step = static_cast<int>(value & 3);
    MirageFeast& m = g_mirage;
    void* u = m.night;
    BoardPosition at{};
    if (!MirageLive(u, m.night_generation) || !ForecastUnitTile(u, &at))
        return;
    static const char* const ids[] = {"REATMirageDarken", "REATMirageTar", "REATMirageUnmask"};
    if (step < 3) {
        CastUnitAbilityAt(u, ids[step], at);
        if (!QueueGameCallback(u, &MirageNightStep, static_cast<std::uintptr_t>(step + 1)))
            MirageNightStep(static_cast<std::uintptr_t>(step + 1));
        return;
    }
    void* cat = ActTwoNearest(u, ActTwoRole::none, true);
    BoardPosition lamp_at{};
    if (cat && ForecastUnitTile(cat, &lamp_at))
        CastUnitAbilityAt(u, "REATMirageLampSpawn", lamp_at);
    const int fed = m.fed * kMirageFedDamage < kMirageFedCap ? m.fed * kMirageFedDamage : kMirageFedCap;
    if (fed > 0)
        DispatchStatusThroughChain(u, "DamageUp", fed, u);
    Log(kOwner, "Act 2: Mirage's night is set");
}

void MirageNightArrives(void* night) {
    MirageFeast& m = MirageFor(night);
    if (m.night == night && CharacterGenerationIs(night, m.night_generation) && m.night_ready)
        return;
    m.night = night;
    ReadCharacterGeneration(night, &m.night_generation);
    m.night_ready = true;
    m.locked = true;
    InstallVisionTactical();
    if (!QueueGameCallback(night, &MirageNightStep, 0))
        MirageNightStep(0);
}

void MirageNudgeToBait(void* cat) {
    BoardPosition from{};
    if (!WhistlePlayerCat(cat) || !ForecastUnitTile(cat, &from)) {
        return;
    }
    void* units[256];
    const int count = CollectBoardUnits(cat, units, 256);
    const BoardPosition offsets[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int best = 1 << 30;
    BoardPosition dest{};
    for (int i = 0; i < count; ++i) {
        BoardPosition lure{};
        if (UnitIsDead(units[i]) || !UnitHasRingTag(units[i], "reat_mirage_lure") ||
            !ForecastUnitTile(units[i], &lure)) {
            continue;
        }
        const int distance = ActTwoDistance(from, lure);
        if (distance >= best) {
            continue;
        }
        for (auto d : offsets) {
            BoardPosition p{from.x + d.x, from.y + d.y};
            if (ActTwoDistance(p, lure) < distance && DukeTileFree(cat, p)) {
                best = distance;
                dest = p;
                break;
            }
        }
    }
    if (best < (1 << 30) && StomachMove(cat, PackBoardPosition(dest), true)) {
        Hook_CharacterEndMove(cat, true);
    }
}

void ActTwoBorrow(void* u, ActTwoActor& a, bool restore) {
    void* cat = nullptr;
    if (!restore) {
        cat = MirageTopAttacker(u);
        if (!cat)
            cat = ActTwoNearest(u, ActTwoRole::none, true);
    }
    if ((!restore && !cat) || !g_character_refresh_abilities)
        return;
    bool changed = false;
    for (int i = 0; i < 4; ++i) {
        char id[kIdBufSize] = {};
        if (!restore) {
            if (!DukeAbilityId(CharacterSpellAt(u, i), a.original[i], kIdBufSize))
                CopyRuleText(a.original[i], kIdBufSize, "None");
            if (!DukeAbilityId(CharacterSpellAt(cat, i), id, sizeof(id)))
                CopyRuleText(id, sizeof(id), "None");
        }
        changed = SetCatSpellSlotId(u, i, restore ? a.original[i] : id) || changed;
    }
    if (changed)
        g_character_refresh_abilities(u);
    a.borrowed = !restore && changed;
}

constexpr int kHornOrbMaxHealth = 50;

void ActTwoOrbHealth(void* orb) {
    char* base = static_cast<char*>(orb);
    if (!orb || UnitIsDead(orb) || !IsWritableAddress(base + kCharacterCurrentHealthOffset, sizeof(int)) ||
        !IsWritableAddress(base + kCharacterMaxHealthOffset, sizeof(int)))
        return;
    int* current = reinterpret_cast<int*>(base + kCharacterCurrentHealthOffset);
    int* maximum = reinterpret_cast<int*>(base + kCharacterMaxHealthOffset);
    int cap = *current < kHornOrbMaxHealth ? *current : kHornOrbMaxHealth;
    if (*maximum > 0 && *maximum < cap)
        cap = *maximum;
    if (cap < 1)
        return;
    *maximum = cap;
    *current = cap;
}

void ActTwoOrbContact(void* u, ActTwoActor& a) {
    BoardPosition from{}, to{};
    if (!a.target || !CharacterGenerationIs(a.target, a.target_generation) ||
        !FollowUpCharacterAlive(a.target) || !ForecastUnitTile(u, &from) ||
        !ForecastUnitTile(a.target, &to) || ActTwoDistance(from, to) > 1 || UnitIsDead(u))
        return;
    void* cat = a.target;
    a.target = nullptr;
    DealReflectedDamage(cat, u, ReadCurrentHealth(u));
    DispatchVanillaEffect(u, "Vaporize", 1, u);
}

void HornShot(void* u, const ActTwoActor& a, const BoardPosition& target) {
    BoardPosition dest{};
    if (a.turns % 3 == 0) {
        if (ActTwoSpace(u, target, 1, 2, 1, &dest))
            CastUnitAbilityAt(u, "REATHornBombCast", dest);
    } else if (ActTwoSpace(u, target, 4, 7, 1, &dest))
        CastUnitAbilityAt(u, "REATHornOrbCast", dest);
}

void HornAfterDig(std::uintptr_t value) {
    auto* a = reinterpret_cast<ActTwoActor*>(value);
    if (!a || !a->unit || !CharacterGenerationIs(a->unit, a->generation) || UnitIsDead(a->unit) ||
        ActTwoKind(a->unit) != ActTwoRole::horn)
        return;
    PlaceHole(a->unit, a->horn_hole.x, a->horn_hole.y, "ShadowTile");
    void* cat = a->target && CharacterGenerationIs(a->target, a->target_generation) && FollowUpCharacterAlive(a->target)
                    ? a->target
                    : ActTwoNearest(a->unit, ActTwoRole::none, true);
    BoardPosition target{};
    if (cat && ForecastUnitTile(cat, &target))
        HornShot(a->unit, *a, target);
}

void ActTwoHorn(void* u, ActTwoActor& a) {
    void* cat = ActTwoNearest(u, ActTwoRole::none, true);
    BoardPosition at{}, target{}, dest{};
    if (!cat || !ForecastUnitTile(u, &at) || !ForecastUnitTile(cat, &target))
        return;
    int blocked = 0;
    const BoardPosition offsets[] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (auto off : offsets)
        if (!DukeTileFree(u, {at.x + off.x, at.y + off.y}))
            ++blocked;
    if (blocked >= 2) {
        void* cats[16];
        int live = 0;
        const int count = CollectPlayerCats(u, cats, 16);
        for (int i = 0; i < count; ++i)
            if (FollowUpCharacterAlive(cats[i]) && NextUnitReactionRandom() % ++live == 0)
                cat = cats[i];
        if (SwapCharacterPositions(u, cat))
            PlaceHole(u, at.x, at.y, "ShadowTile");
        ForecastUnitTile(cat, &target);
    } else if (ActTwoSpace(u, at, 1, 100, 1, &dest) && CastUnitAbilityAt(u, "REATHornDig", dest)) {
        a.horn_hole = at;
        a.target = cat;
        ReadCharacterGeneration(cat, &a.target_generation);
        if (!QueueGameCallback(u, &HornAfterDig, reinterpret_cast<std::uintptr_t>(&a)))
            HornAfterDig(reinterpret_cast<std::uintptr_t>(&a));
        return;
    }
    HornShot(u, a, target);
}

void ActTwoBegin(void* u) {
    const auto role = ActTwoKind(u);
    if (role == ActTwoRole::none && g_mirage.night && WhistlePlayerCat(u))
        MirageCatTurnBegin(u);
    if (role == ActTwoRole::none || role == ActTwoRole::piece || role == ActTwoRole::button ||
        role == ActTwoRole::lackey)
        return;
    ActTwoActor* a = ActTwoTrack(u);
    if (!a)
        return;
    ++a->turns;
    switch (role) {
        case ActTwoRole::caretaker:
            if (a->turns == 1) Log(kOwner, "Act 2: C4/R3-Taker opening turn");
            CareTurn(u, *a);
            break;
        case ActTwoRole::day: {
            MirageFeast& m = MirageFor(u);
            m.day = u;
            ReadCharacterGeneration(u, &m.day_generation);
            MirageCheckGifts(u);
            BoardPosition at{};
            if (a->turns >= 6 && !m.locked && ForecastUnitTile(u, &at))
                CastUnitAbilityAt(u, "REATMirageDusk", at);
            break;
        }
        case ActTwoRole::night:
            MirageNightArrives(u);
            if (a->turns % 3 == 1)
                ActTwoBorrow(u, *a, false);
            break;
        case ActTwoRole::horn:
            if (a->turns == 1) Log(kOwner, "Act 2: Little Horn first turn");
            ActTwoHorn(u, *a);
            break;
        case ActTwoRole::orb: {
            ActTwoOrbHealth(u);
            if (a->placed_round > 0 && BattleRound(u) == a->placed_round)
                break;
            if (!a->target || !CharacterGenerationIs(a->target, a->target_generation) ||
                !FollowUpCharacterAlive(a->target)) {
                a->target = ActTwoNearest(u, ActTwoRole::none, true);
                if (a->target)
                    ReadCharacterGeneration(a->target, &a->target_generation);
            }
            if (a->target) {
                ActTwoOrbContact(u, *a);
                if (a->target)
                    DispatchVanillaEffect(u, "ForceMoveTowards", 1, a->target);
            }
            break;
        }
        case ActTwoRole::core: {
            BoardPosition center{};
            if (!ForecastUnitTile(u, &center))
                break;
            void* pieces[128];
            const int n = CollectBoardUnits(u, pieces, 128);
            for (int i = 0; i < n; ++i)
                if (ActTwoKind(pieces[i]) == ActTwoRole::piece && !UnitIsDead(pieces[i])) {
                    BoardPosition spot{};
                    if (ActTwoSpace(u, center, 1, 1, 1, &spot))
                        StomachMove(pieces[i], PackBoardPosition(spot), true);
                    DispatchVanillaEffect(pieces[i], "Vaporize", 1, u);
                }
            PlaceHole(u, center.x, center.y, "ShadowTile");
            if (CastUnitAbilityAt(u, "REATHornRise", center)) {
                Log(kOwner, "Act 2: Tormentor core cast Little Horn's rise");
            } else {
                Log(kOwner, "Act 2: Tormentor core could not cast REATHornRise");
            }
            break;
        }
        case ActTwoRole::bomb: {
            BoardPosition at{};
            if (!UnitIsDead(u) && ForecastUnitTile(u, &at))
                CastUnitAbilityAt(u, "REATHornBlast", at);
            break;
        }
        default:
            break;
    }
}

void ActTwoEnd(void* u) {
    const auto role = ActTwoKind(u);
    if (role == ActTwoRole::none && g_mirage.eyes && WhistlePlayerCat(u))
        MirageCatTurnEnd(u);
    if (role != ActTwoRole::night && role != ActTwoRole::orb)
        return;
    ActTwoActor* a = ActTwoTrack(u);
    if (!a)
        return;
    if (a->borrowed)
        ActTwoBorrow(u, *a, true);
    if (role == ActTwoRole::orb) {
        ActTwoOrbHealth(u);
        ActTwoOrbContact(u, *a);
    }
}

void ActTwoAfterEnd(void* u) {
    if (ActTwoKind(u) != ActTwoRole::caretaker)
        return;
    ActTwoActor* a = ActTwoTrack(u);
    if (!a || !a->care_go_up)
        return;
    a->care_go_up = false;
    const std::uintptr_t value = reinterpret_cast<std::uintptr_t>(a);
    if (!QueueGameCallback(u, &CareGoUp, value))
        CareGoUp(value);
}

void ActTwoPlaced(void* unit) {
    const auto role = ActTwoKind(unit);
    if (role == ActTwoRole::gift) {
        MirageAddGift(unit);
        return;
    }
    if (role == ActTwoRole::eyes) {
        MirageFeast& m = MirageFor(unit);
        m.eyes = unit;
        ReadCharacterGeneration(unit, &m.eyes_generation);
        return;
    }
    if (role == ActTwoRole::lamp) {
        MirageFeast& m = MirageFor(unit);
        m.lamp = unit;
        ReadCharacterGeneration(unit, &m.lamp_generation);
        return;
    }
    if (role == ActTwoRole::day) {
        MirageFeast& m = MirageFor(unit);
        m.day = unit;
        ReadCharacterGeneration(unit, &m.day_generation);
        return;
    }
    if (role == ActTwoRole::night && MirageOnBoard(unit)) {
        MirageNightArrives(unit);
        return;
    }
    if (role != ActTwoRole::orb)
        return;
    auto* a = ActTwoTrack(unit);
    BoardPosition at{};
    if (!a || a->armed || !ForecastUnitTile(unit, &at) || at.x < 0 || at.y < 0)
        return;
    a->armed = true;
    a->placed_round = BattleRound(unit);
    ActTwoOrbHealth(unit);
    a->target = ActTwoNearest(unit, ActTwoRole::none, true);
    if (a->target)
        ReadCharacterGeneration(a->target, &a->target_generation);
}

void ActTwoReaction(void* caretaker, void* source) {
    CareAfterHit(caretaker);
    if (!PlayerSideUnit(source) || UnitIsDead(caretaker) || !RefugeHolding(caretaker))
        return;
    ActTwoActor* a = ActTwoTrack(caretaker);
    if (a && !QueueGameCallback(caretaker, &CareReleaseNow, reinterpret_cast<std::uintptr_t>(a)))
        CareReleaseNow(reinterpret_cast<std::uintptr_t>(a));
}
