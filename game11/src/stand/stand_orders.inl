struct StandOrder {
    bool used;
    void* owner;
    std::uint64_t owner_generation;
    void* target;
    std::uint64_t target_generation;
    const void* ability;
    const void* hits_node;
    int hits_when_ordered;
    int damage;
    const void* damage_node;
    char status[kIdBufSize];
    const void* status_node;
    int sequence;
    int twin;
    bool struck_once;
    int struck_turn;
};
constexpr int kMaxStandOrders = 24;
StandOrder g_stand_orders[kMaxStandOrders] = {};
int g_stand_order_sequence = 0;

using AbilityValueFn = std::uint64_t(__fastcall*)(const void* ability, const void* node,
                                                   unsigned int fallback, bool flag);
AbilityValueFn g_ability_value = nullptr;
int g_ability_value_state = 0;
constexpr std::uint32_t kAbilityValueRva = 0x031640;
constexpr unsigned char kExpectedAbilityValuePrologue[] = {0x48, 0x83, 0xEC, 0x48, 0x4C, 0x8B,
                                                           0x51, 0x10, 0x4D, 0x85, 0xD2, 0x74};

bool AbilityValueReady() {
    if (g_ability_value_state == 0) {
        g_ability_value_state = g_game_base && PrologueMatches(g_game_base, kAbilityValueRva,
                                                               kExpectedAbilityValuePrologue,
                                                               sizeof(kExpectedAbilityValuePrologue))
                                    ? 1 : -1;
        if (g_ability_value_state > 0) {
            g_ability_value = reinterpret_cast<AbilityValueFn>(g_game_base + kAbilityValueRva);
        } else {
            Log(kOwner, "stand orders: the game's value reader did not match; hits fixed at 1 x level");
        }
    }
    return g_ability_value_state > 0;
}

int g_formula_depth = 0;
int EvaluateAbilityFormula(const void* ability, const void* node, int fallback, bool* ok) {
    *ok = false;
    if (!ability || !node || g_formula_depth > 0 || !AbilityValueReady() ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10, sizeof(void*))) {
        return fallback;
    }
    const void* caster = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x10);
    if (caster && !IsReadableAddress(caster, 0x100)) {
        return fallback;
    }
    ++g_formula_depth;
    const int value = static_cast<int>(
        g_ability_value(ability, node, static_cast<unsigned int>(fallback), false));
    --g_formula_depth;
    *ok = true;
    return value;
}

bool StandOrderUnitLive(void* unit, std::uint64_t generation) {
    if (!unit || !CharacterGenerationIs(unit, generation)) {
        return false;
    }
    void* object = FindCharacterTacticsObject(unit);
    void* back = nullptr;
    return object && ReadTacticsObjectCharacter(object, &back) && back == unit;
}

int StandOrderDamage(const StandOrder& o) {
    int v = o.damage;
    if (o.ability && o.damage_node && AbilityValueReady() && StandOrderUnitLive(o.owner, o.owner_generation)) {
        v = static_cast<int>(g_ability_value(o.ability, o.damage_node, static_cast<unsigned int>(o.damage), false));
    }
    return v < 1 ? 1 : v > 999 ? 999 : v;
}

int StandOrderHits(const StandOrder& o) {
    if (o.ability && o.hits_node && AbilityValueReady() &&
        StandOrderUnitLive(o.owner, o.owner_generation)) {
        const int v = static_cast<int>(g_ability_value(o.ability, o.hits_node,
                                                       static_cast<unsigned int>(o.hits_when_ordered), false));
        return v < 0 ? 0 : v > 60 ? 60 : v;
    }
    return o.hits_when_ordered;
}

void ApplyStandMarkStatuses(void* owner, void* target, bool foe);
void AddStandCounters(void* owner, void* target);
bool StandUnitIsFoe(void* owner, void* unit);
void StandBattleStartTagStatus(void* owner, const void* power);
void StandBattleStartTopFoeStatus(void* owner, const void* power);
void StandBattleStartFoesStatus(void* owner, const void* power);
void StandBattleStartOwnerStatus(void* owner, const void* power);
int CollectBoardUnits(void* reference, void** out, int max);
void StandOnTeleport(void* owner);
int StandTakeStoredDamage(void* owner);
bool StandAllyUp(void* owner, void* unit);
int StandUnitsAround(void* reference, const BoardPosition& centre, void* skip, void** out, int cap);

int StandPowerSum(void* owner, const char* key);
bool StandPowerText(void* owner, const char* key, char* out, int cap);
void StandKillCast(void* owner);
void StandSpawnAround(void* owner, const BoardPosition& at);
void StandSpawnBehind(void* owner, void* target, int dir_x, int dir_y);
void StandEchoToStatus(void* owner, void* target, int dealt);
void StandRingHit(void* owner, void* target, const BoardPosition& at, int damage);
void StandKnockbackFollow(void* victim, const void* damage_instance);
void StandCommandArea(void* owner, const void* ability, const BoardPosition& tile, void* commanded);
bool StandCommandRevive(void* owner, void* target);
bool StandReviveTarget(void* owner, void* unit);

void ArmStandOrderOn(void* owner, const void* ability, void* target, bool marks = true) {
    if (!owner || !ability || !target || target == owner ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28);
    StandOrder* slot = nullptr;
    for (StandOrder& o : g_stand_orders) {
        if (!o.used) {
            slot = &o;
            break;
        }
    }
    if (!slot) {
        Log(kOwner, "stand orders: too many orders waiting; this one is dropped");
        return;
    }
    StandOrder& o = *slot;
    o = {};
    o.used = true;
    o.owner = owner;
    ReadCharacterGeneration(owner, &o.owner_generation);
    o.target = target;
    ReadCharacterGeneration(target, &o.target_generation);
    o.ability = ability;
    o.hits_node = GonHasField(gon, "stand_order_hits") ? GonFieldNode(gon, "stand_order_hits") : nullptr;
    o.hits_when_ordered = 1;
    if (o.hits_node && AbilityValueReady()) {
        o.hits_when_ordered = static_cast<int>(g_ability_value(ability, o.hits_node, 1u, false));
    }
    if (!ReadGonSignedInt(gon, "stand_order_damage", 0, 999, &o.damage)) o.damage = 1;
    o.damage_node = GonHasField(gon, "stand_order_damage") ? GonFieldNode(gon, "stand_order_damage") : nullptr;
    if (o.damage_node && AbilityValueReady()) {
        o.damage = static_cast<int>(g_ability_value(ability, o.damage_node, static_cast<unsigned int>(o.damage), false));
    }
    o.sequence = ++g_stand_order_sequence;
    if (StandPowerSum(owner, "twin_spirits") > 0) {
        int newest[2] = {0, 0};
        for (const StandOrder& w : g_stand_orders) {
            if (&w != &o && w.used && w.owner == owner && w.twin >= 0 && w.twin < 2 && w.sequence > newest[w.twin]) {
                newest[w.twin] = w.sequence;
            }
        }
        o.twin = newest[1] < newest[0] ? 1 : 0;
    }
    if (GonHasField(gon, "stand_order_status") &&
        ReadGonFieldString(gon, "stand_order_status", o.status, sizeof(o.status)) && o.status[0] &&
        DispatchStatusThroughChain(target, o.status, 1, owner)) {
        o.status_node = GonFieldNode(gon, "stand_order_status");
    } else {
        o.status[0] = 0;
    }
    if (!marks) {
        return;
    }
    const bool foe = StandUnitIsFoe(owner, target);
    ApplyStandMarkStatuses(owner, target, foe);
    if (foe) {
        AddStandCounters(owner, target);
    }
}

void ArmStandOrder(void* owner, const void* ability, const void* turn_action) {
    BoardPosition tile;
    if (!owner || !ability || !turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10, sizeof(std::uint64_t)) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(static_cast<const char*>(turn_action) + 0x10),
                           &tile)) {
        return;
    }
    void* target = FindCharacterAtPosition(owner, tile);
    if (!target || target == owner) {
        Log(kOwner, "stand orders: no unit on the commanded tile");
        return;
    }
    if (StandCommandRevive(owner, target)) {
        return;
    }
    ArmStandOrderOn(owner, ability, target);
    StandCommandArea(owner, ability, tile, target);
}

void FinishStandOrder(StandOrder& o, bool target_live) {
    if (target_live && o.status[0] && o.status_node) {
        RemoveStatusThroughChain(o.target, const_cast<void*>(o.status_node), o.status, o.owner);
    }
    o = {};
}

int StandPieceBoost(const char (*owned)[kIdBufSize], int n, int index) {
    const char* group = StandPieceGroup(owned[index]);
    if (!group) {
        return 1;
    }
    int times = 1;
    for (int j = 0; j < n; ++j) {
        bool repeat = j == index;
        for (int k = 0; k < j && !repeat; ++k) repeat = lstrcmpA(owned[k], owned[j]) == 0;
        const void* power = repeat ? nullptr : GonFieldNode(StandPassiveDefinition(owned[j]), "stand_power");
        char part[kIdBufSize] = {};
        if (GonNodeType(power) != 3 || !GonHasField(power, "boost_part") ||
            !ReadGonFieldString(power, "boost_part", part, sizeof(part)) || !TextEquals(part, group)) {
            continue;
        }
        int k = 2;
        if (!ReadGonSignedInt(power, "boost_times", 1, 10, &k)) k = 2;
        times *= k;
        if (times > 100) times = 100;
    }
    return times;
}

int StandPowerSum(void* owner, const char* key) {
    StandOverlay* overlay = FindStandOverlay(owner);
    const char* prefix = overlay ? g_stand_overlay_rules[overlay->rule].pieces : "REATMonkPiece";
    void* source = overlay ? StandPieceOwner(*overlay) : owner;
    static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
    const char* powers = overlay ? g_stand_overlay_rules[overlay->rule].powers : "";
    const int n = StandOwnerPowerPassives(ShieldUnitCatData(source), prefix, powers, owned,
                                          kStandStorePieces + kInheritedSlots);
    int total = 0;
    for (int i = 0; i < n; ++i) {
        const void* power = GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
        int value = 0;
        if (GonNodeType(power) == 3 && ReadGonSignedInt(power, key, -99, 99, &value)) {
            total += value * StandPieceBoost(owned, n, i);
        }
    }
    return total;
}

void StandStrikeDirection(void* owner, void* target, int* dir_x, int* dir_y) {
    *dir_x = *dir_y = 0;
    BoardPosition from, to;
    if (ReadTacticsPosition(FindCharacterTacticsObject(owner), &from) &&
        ReadTacticsPosition(FindCharacterTacticsObject(target), &to)) {
        const int dx = to.x - from.x, dy = to.y - from.y;
        const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        if (ax >= ay && dx) {
            *dir_x = dx > 0 ? 1 : -1;
        } else if (dy) {
            *dir_y = dy > 0 ? 1 : -1;
        }
    }
    if (!*dir_x && !*dir_y) {
        int facing[2] = {0, 0};
        ReadAt(owner, kCharacterFacingOffset, &facing[0]);
        ReadAt(owner, kCharacterFacingOffset + 4, &facing[1]);
        *dir_x = facing[0] > 0 ? 1 : facing[0] < 0 ? -1 : 0;
        *dir_y = *dir_x ? 0 : facing[1] > 0 ? 1 : facing[1] < 0 ? -1 : 0;
    }
}

constexpr SIZE_T kCharacterBasicAttackOffset = 0xD8;
constexpr SIZE_T kAbilityDamageInstanceOffset = 0x210;
constexpr SIZE_T kDamageInstanceKnockbackOffset = 0xAC;
constexpr SIZE_T kDamageInstanceDirectionOffset = 0x94;

bool StandUnitIsFoe(void* owner, void* unit) {
    return !g_vanilla_character_is_enemy || g_vanilla_character_is_enemy(owner, unit, 0);
}

bool StandOrderTargetAllowed(void* ability, std::uint64_t target) {
    if (!AbilityKeywords(ability)->stand_order || AbilityKeywords(ability)->stand_order_on_hit) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition tile;
    if (!caster || !ReadBoardPosition(target, &tile)) {
        return true;
    }
    void* occupant = FindCharacterAtPosition(caster, tile);
    int occupant_health = 1;
    if (occupant && occupant != caster && ReadAt(occupant, kCharacterCurrentHealthOffset, &occupant_health) &&
        occupant_health <= 0) {
        return StandReviveTarget(caster, occupant);
    }
    if (!occupant || occupant == caster || StandUnitIsFoe(caster, occupant)) {
        return true;
    }
    return StandPowerSum(caster, "ally_heal") > 0;
}

struct StandEatPending {
    void* owner;
    std::uint64_t owner_generation;
    void* body;
    std::uint64_t body_generation;
};
constexpr int kMaxStandEats = 8;
StandEatPending g_stand_eats[kMaxStandEats] = {};
int g_stand_eat_next = 0;
void DealStandHit(void* target, void* owner, int damage, int knockback, int dir_x, int dir_y);

void RunStandEat(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandEats)) {
        return;
    }
    StandEatPending& e = g_stand_eats[payload];
    if (e.owner && CharacterGenerationIs(e.owner, e.owner_generation) &&
        CharacterGenerationIs(e.body, e.body_generation) && FindCharacterTacticsObject(e.body)) {
        DealStandHit(e.body, e.owner, 999, 0, 0, 0);
    }
    e = {};
}

void StandEatBody(void* owner, void* body, int heal) {
    int health = 0;
    if (ReadAt(owner, kCharacterCurrentHealthOffset, &health) && health > 0) {
        DispatchVanillaEffect(owner, "HealthGain", heal, owner);
    }
    const int slot = g_stand_eat_next;
    g_stand_eat_next = (slot + 1) % kMaxStandEats;
    StandEatPending& e = g_stand_eats[slot];
    e = {};
    e.owner = owner;
    e.body = body;
    if (!ReadCharacterGeneration(owner, &e.owner_generation) || !ReadCharacterGeneration(body, &e.body_generation) ||
        !QueueGameCallback(owner, &RunStandEat, static_cast<std::uintptr_t>(slot))) {
        e = {};
    }
}

int g_stand_echo_depth = 0;
void QueueStandEcho(void* owner, void* dead, int depth);

void DealStandHit(void* target, void* owner, int damage, int knockback, int dir_x, int dir_y) {
    void* source_object = FindCharacterTacticsObject(owner);
    if (!source_object || !g_original_receive_damage || damage <= 0) {
        return;
    }
    if (!StandUnitIsFoe(owner, target)) {
        const int heal = StandPowerSum(owner, "ally_heal");
        if (heal > 0) {
            DispatchVanillaEffect(target, "HealthGain", damage * heal, owner);
            return;
        }
    }
    const int crowd = StandPowerSum(owner, "strike_crowd_times");
    BoardPosition crowd_at;
    void* crowd_near[1] = {};
    if (crowd > 1 && StandUnitIsFoe(owner, target) &&
        ReadTacticsPosition(FindCharacterTacticsObject(target), &crowd_at) &&
        StandUnitsAround(owner, crowd_at, target, crowd_near, 1) > 0) {
        damage = damage > 0x3fffffff / crowd ? 0x3fffffff : damage * crowd;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, kDamageInstanceBytes);
    const char* attack = nullptr;
    ReadAt(owner, kCharacterBasicAttackOffset, &attack);
    const bool from_attack =
        attack && IsReadableAddress(attack + kAbilityDamageInstanceOffset, kDamageInstanceBytes);
    if (from_attack) {
        MemoryCopyBytes(instance, attack + kAbilityDamageInstanceOffset, kDamageInstanceBytes);
        *reinterpret_cast<void**>(instance + 0x08) = nullptr;
        *reinterpret_cast<void**>(instance + 0x18) = nullptr;
        *reinterpret_cast<const void**>(instance + 0x20) = attack;
    }
    *reinterpret_cast<void**>(instance) = source_object;
    *reinterpret_cast<void**>(instance + 0x10) = owner;
    *reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset) = 1;
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = damage;
    char element[32] = {};
    if (StandPowerText(owner, "strike_element", element, sizeof(element)) && element[0]) {
        const int bit = ElementBitFromText(element);
        if (bit >= 0) {
            *reinterpret_cast<std::uint32_t*>(instance + kDamageInstanceElementsOffset) |= 1u << bit;
        }
    }
    int* push = reinterpret_cast<int*>(instance + kDamageInstanceKnockbackOffset);
    *push = (*push < 0 ? 0 : *push) + (knockback < 0 ? 0 : knockback);
    if (*push > 0) {
        reinterpret_cast<int*>(instance + kDamageInstanceDirectionOffset)[0] = dir_x;
        reinterpret_cast<int*>(instance + kDamageInstanceDirectionOffset)[1] = dir_y;
    }
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    if (StandPowerSum(owner, "strike_pierce") > 0 && StandUnitIsFoe(owner, target)) {
        instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x08);
        const int brace = ReadTrackedStatusStacks(target, "Brace");
        if (brace > 0) {
            *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = damage + brace;
        }
    }
    instance[0x5C] = static_cast<unsigned char>(instance[0x5C] & ~0x20);
    const int steal = StandPowerSum(owner, "strike_lifesteal");
    const int kill_heal = StandPowerSum(owner, "kill_heal_allies");
    const int echo = StandPowerSum(owner, "kill_strike");
    int before = 0;
    const bool track = ReadAt(target, kCharacterCurrentHealthOffset, &before);
    const bool foe = StandUnitIsFoe(owner, target);
    GatedReceiveDamage(target, instance);
    StandKnockbackFollow(target, instance);
    int after_hit = 0;
    if (track && foe && before > 0 && ReadAt(target, kCharacterCurrentHealthOffset, &after_hit)) {
        StandEchoToStatus(owner, target, before - (after_hit < 0 ? 0 : after_hit));
        if (after_hit <= 0) {
            StandKillCast(owner);
        }
    }
    int after = 0, owner_health = 0;
    if (track && steal > 0 && ReadAt(target, kCharacterCurrentHealthOffset, &after) &&
        ReadAt(owner, kCharacterCurrentHealthOffset, &owner_health) && owner_health > 0) {
        const int dealt = before - (after < 0 ? 0 : after);
        if (dealt > 0) {
            DispatchVanillaEffect(owner, "HealthGain", dealt * steal, owner);
        }
    }
    after = 1;
    const int eat = StandPowerSum(owner, "kill_eat_heal");
    if (eat > 0 && foe && before > 0 && ReadAt(target, kCharacterCurrentHealthOffset, &after) && after <= 0) {
        StandEatBody(owner, target, eat);
    }
    after = 1;
    if (track && kill_heal > 0 && foe && before > 0 && ReadAt(target, kCharacterCurrentHealthOffset, &after) &&
        after <= 0) {
        constexpr int kMaxUnits = 256;
        static void* units[kMaxUnits];
        const int n = CollectBoardUnits(owner, units, kMaxUnits);
        for (int i = 0; i < n; ++i) {
            if (StandAllyUp(owner, units[i])) {
                DispatchVanillaEffect(units[i], "HealthGain", kill_heal, owner);
            }
        }
    }
    after = 1;
    if (track && echo > g_stand_echo_depth && foe && before > 0 &&
        ReadAt(target, kCharacterCurrentHealthOffset, &after) && after <= 0) {
        QueueStandEcho(owner, target, g_stand_echo_depth + 1);
    }
}

const void* StandPowerBlockWith(void* owner, const char* key) {
    StandOverlay* overlay = FindStandOverlay(owner);
    const char* prefix = overlay ? g_stand_overlay_rules[overlay->rule].pieces : "REATMonkPiece";
    void* source = overlay ? StandPieceOwner(*overlay) : owner;
    static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
    const char* powers = overlay ? g_stand_overlay_rules[overlay->rule].powers : "";
    const int n = StandOwnerPowerPassives(ShieldUnitCatData(source), prefix, powers, owned,
                                          kStandStorePieces + kInheritedSlots);
    const void* found = nullptr;
    for (int i = 0; i < n; ++i) {
        const void* power = GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
        if (GonNodeType(power) == 3 && GonHasField(power, key)) found = power;
    }
    return found;
}

void StandAfterMainHit(void* owner, void* target, const BoardPosition* at, int damage) {
    if (!StandUnitIsFoe(owner, target)) {
        return;
    }
    if (at) {
        StandRingHit(owner, target, *at, damage);
        StandSpawnAround(owner, *at);
    }
    const int splash = StandPowerSum(owner, "strike_splash");
    if (splash > 0 && at) {
        void* around[8] = {};
        const int n = StandUnitsAround(owner, *at, target, around, 8);
        for (int i = 0; i < n; ++i) {
            int health = 0;
            if (around[i] != owner && StandUnitIsFoe(owner, around[i]) &&
                ReadAt(around[i], kCharacterCurrentHealthOffset, &health) && health > 0) {
                DealStandHit(around[i], owner, splash, 0, 0, 0);
            }
        }
    }
    int health = 0;
    if (ReadAt(target, kCharacterCurrentHealthOffset, &health) && health > 0) {
        char status[kIdBufSize] = {};
        if (StandPowerText(owner, "strike_hit_status", status, sizeof(status)) && status[0]) {
            int stacks = StandPowerSum(owner, "strike_hit_stacks");
            DispatchStatusThroughChain(target, status, stacks < 1 ? 1 : stacks, owner);
        }
        const void* block = StandPowerBlockWith(owner, "strike_random_status");
        static char choices[8][kIdBufSize];
        const int count = block ? ReadGonStringList(block, "strike_random_status", choices[0], kIdBufSize, 8) : 0;
        if (count > 0) {
            int stacks = StandPowerSum(owner, "strike_random_stacks");
            DispatchStatusThroughChain(target, choices[CardRandom(count)], stacks < 1 ? 1 : stacks, owner);
        }
        int owner_now = 0, owner_max = 0;
        if (StandPowerText(owner, "strike_full_health_status", status, sizeof(status)) && status[0] &&
            ReadAt(owner, kCharacterCurrentHealthOffset, &owner_now) &&
            ReadAt(owner, kCharacterMaxHealthOffset, &owner_max) && owner_max > 0 && owner_now >= owner_max) {
            int stacks = StandPowerSum(owner, "strike_full_health_stacks");
            DispatchStatusThroughChain(target, status, stacks < 1 ? 1 : stacks, owner);
        }
        char per_status[kIdBufSize] = {};
        char per_give[kIdBufSize] = {};
        const int per_count = StandPowerSum(owner, "strike_per_count");
        int per_stacks = 0;
        if (per_count > 0 && StandPowerText(owner, "strike_per_status", per_status, sizeof(per_status)) &&
            per_status[0] && StandPowerText(owner, "strike_per_give", per_give, sizeof(per_give)) && per_give[0] &&
            ReadLiveStatusStacksByName(target, per_status, &per_stacks) && per_stacks >= per_count) {
            DispatchStatusThroughChain(target, per_give, per_stacks / per_count, owner);
        }
    }
    const int heal_around = StandPowerSum(owner, "strike_heal_around");
    if (heal_around > 0 && at) {
        void* around[8] = {};
        const int n = StandUnitsAround(owner, *at, target, around, 8);
        for (int i = 0; i < n; ++i) {
            if (StandAllyUp(owner, around[i])) DispatchVanillaEffect(around[i], "HealthGain", heal_around, owner);
        }
    }
    const int sparkles = StandPowerSum(owner, "strike_sparkles");
    int owner_health = 0;
    if (sparkles > 0 && ReadAt(owner, kCharacterCurrentHealthOffset, &owner_health) && owner_health > 0) {
        DispatchVanillaEffect(owner, "RandomMagicMissile", sparkles, owner);
    }
}

bool StandPowerText(void* owner, const char* key, char* out, int cap) {
    StandOverlay* overlay = FindStandOverlay(owner);
    const char* prefix = overlay ? g_stand_overlay_rules[overlay->rule].pieces : "REATMonkPiece";
    void* source = overlay ? StandPieceOwner(*overlay) : owner;
    static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
    const char* powers = overlay ? g_stand_overlay_rules[overlay->rule].powers : "";
    const int n = StandOwnerPowerPassives(ShieldUnitCatData(source), prefix, powers, owned,
                                          kStandStorePieces + kInheritedSlots);
    bool found = false;
    for (int i = 0; i < n; ++i) {
        const void* power = GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
        char value[kIdBufSize] = {};
        if (GonNodeType(power) == 3 && GonHasField(power, key) &&
            ReadGonFieldString(power, key, value, sizeof(value)) && value[0]) {
            lstrcpynA(out, value, cap);
            found = true;
        }
    }
    return found;
}

void ApplyStandMarkStatuses(void* owner, void* target, bool foe) {
    StandOverlay* overlay = FindStandOverlay(owner);
    const char* prefix = overlay ? g_stand_overlay_rules[overlay->rule].pieces : "REATMonkPiece";
    void* source = overlay ? StandPieceOwner(*overlay) : owner;
    static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
    const char* powers = overlay ? g_stand_overlay_rules[overlay->rule].powers : "";
    const int n = StandOwnerPowerPassives(ShieldUnitCatData(source), prefix, powers, owned,
                                          kStandStorePieces + kInheritedSlots);
    for (int i = 0; i < n; ++i) {
        const void* power = GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
        if (GonNodeType(power) != 3) {
            continue;
        }
        const char* keys[2][2] = {{"mark_status", "mark_status_stacks"}, {"mark_any_status", "mark_any_status_stacks"}};
        for (int which = foe ? 0 : 1; which < 2; ++which) {
            char status[kIdBufSize] = {};
            if (!GonHasField(power, keys[which][0]) ||
                !ReadGonFieldString(power, keys[which][0], status, sizeof(status)) || !status[0]) {
                continue;
            }
            int stacks = 1;
            if (!ReadGonSignedInt(power, keys[which][1], 1, 99, &stacks)) stacks = 1;
            DispatchStatusThroughChain(target, status, stacks * StandPieceBoost(owned, n, i), owner);
        }
        void* temporary = GonFieldNode(power, "mark_any_temporary");
        if (GonNodeType(temporary) == 3) {
            DispatchEffectNode(target, "Temporary", temporary);
        }
    }
    for (int i = 0; foe && i < n; ++i) {
        bool repeat = false;
        for (int k = 0; k < i && !repeat; ++k) repeat = lstrcmpA(owned[k], owned[i]) == 0;
        const void* power = repeat ? nullptr : GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
        void* passives = GonNodeType(power) == 3 ? GonFieldNode(power, "mark_passives") : nullptr;
        if (GonNodeType(passives) == 3) {
            DispatchEffectNode(target, "ApplyPassives", passives);
        }
    }
    const int link = foe ? StandPowerSum(owner, "mark_soul_link") : 0;
    BoardPosition at;
    if (link > 0 && ReadTacticsPosition(FindCharacterTacticsObject(target), &at)) {
        constexpr int kMaxUnits = 256;
        static void* units[kMaxUnits];
        const int count = CollectBoardUnits(owner, units, kMaxUnits);
        void* nearest = nullptr;
        int best = 0x7FFFFFFF;
        for (int i = 0; i < count; ++i) {
            void* u = units[i];
            BoardPosition p;
            if (u == target || u == owner || !StandUnitIsFoe(owner, u) || !StandAllyUp(target, u) ||
                !ReadTacticsPosition(FindCharacterTacticsObject(u), &p)) {
                continue;
            }
            const int d = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y);
            if (d < best) {
                best = d;
                nearest = u;
            }
        }
        if (nearest) {
            DispatchStatusThroughChain(target, "SoulLink", link, owner);
            DispatchStatusThroughChain(nearest, "SoulLink", link, owner);
        }
    }
}

struct StandStrikeStep {
    bool used;
    void* owner;
    std::uint64_t owner_generation;
    void* target;
    std::uint64_t target_generation;
    int damage, knockback;
    int dir_x, dir_y;
    int aoe;
    bool last;
    bool swap;
    bool trapdoor;
    bool behind;
    int twin;
    bool ranged;
    char status[kIdBufSize];
    const void* status_node;
};
constexpr int kMaxStandStrikeSteps = 96;
StandStrikeStep g_stand_strike_steps[kMaxStandStrikeSteps] = {};

void StandRandomPush(void* owner, void* target, int* knockback, int* dir_x, int* dir_y) {
    const int push = StandPowerSum(owner, "strike_random_push");
    if (push <= 0 || !StandUnitIsFoe(owner, target)) {
        return;
    }
    const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    const int k = CardRandom(4);
    *dir_x = dirs[k][0];
    *dir_y = dirs[k][1];
    *knockback += push;
}

void RunStandStrikeHit(void* owner, void* target, int damage, int knockback, int dir_x, int dir_y) {
    StandOverlayStrike(owner, target, dir_x, dir_y);
    StandRandomPush(owner, target, &knockback, &dir_x, &dir_y);
    BoardPosition at;
    const bool have_at = ReadTacticsPosition(FindCharacterTacticsObject(target), &at);
    DealStandHit(target, owner, damage, knockback, dir_x, dir_y);
    StandAfterMainHit(owner, target, have_at ? &at : nullptr, damage);
}

void RunStandCircleHit(void* owner, void* target, int damage, int knockback, int dir_x, int dir_y, int aoe) {
    StandOverlayStrike(owner, target, dir_x, dir_y, true, nullptr, false);
    const int out = StandPowerSum(owner, "strike_reverse") > 0 ? -1 : 1;
    BoardPosition centre;
    int width = 0, height = 0;
    constexpr int kMaxCircleUnits = 64;
    void* units[kMaxCircleUnits] = {};
    int unit_dir[kMaxCircleUnits][2] = {};
    int n = 0;
    if (ReadTacticsPosition(FindCharacterTacticsObject(target), &centre) &&
        ReadTacticsGridSize(owner, &width, &height)) {
        const double reach = aoe + 0.5;
        for (int dy = -aoe; dy <= aoe; ++dy) {
            for (int dx = -aoe; dx <= aoe; ++dx) {
                const BoardPosition p = {centre.x + dx, centre.y + dy};
                if ((!dx && !dy) || dx * dx + dy * dy > reach * reach || p.x < 0 || p.y < 0 ||
                    p.x >= width || p.y >= height || n >= kMaxCircleUnits) {
                    continue;
                }
                void* unit = FindCharacterAtPosition(owner, p);
                bool seen = !unit || unit == owner || unit == target;
                for (int k = 0; k < n && !seen; ++k) seen = units[k] == unit;
                if (seen) {
                    continue;
                }
                units[n] = unit;
                unit_dir[n][0] = out * (dx > 0 ? 1 : dx < 0 ? -1 : 0);
                unit_dir[n][1] = out * (dy > 0 ? 1 : dy < 0 ? -1 : 0);
                ++n;
            }
        }
    }
    for (int k = 0; k < n; ++k) {
        int health = 0;
        ReadAt(units[k], kCharacterCurrentHealthOffset, &health);
        if (health > 0) DealStandHit(units[k], owner, damage, knockback, unit_dir[k][0], unit_dir[k][1]);
    }
    int health = 0;
    ReadAt(target, kCharacterCurrentHealthOffset, &health);
    if (health > 0) {
        BoardPosition at;
        const bool have_at = ReadTacticsPosition(FindCharacterTacticsObject(target), &at);
        StandRandomPush(owner, target, &knockback, &dir_x, &dir_y);
        DealStandHit(target, owner, damage, knockback, dir_x, dir_y);
        StandAfterMainHit(owner, target, have_at ? &at : nullptr, damage);
    }
}

void StandStrikeSwap(void* owner, void* target) {
    int a = 0, b = 0;
    if (!ReadAt(owner, kCharacterCurrentHealthOffset, &a) || a <= 0 ||
        !ReadAt(target, kCharacterCurrentHealthOffset, &b) || b <= 0) {
        return;
    }
    if (SwapCharacterPositions(owner, target)) {
        StandOnTeleport(owner);
    }
}

void StandTrapDoor(void* target) {
    int health = 0, width = 0, height = 0;
    void* object = FindCharacterTacticsObject(target);
    BoardPosition at;
    if (!object || !g_original_tactics_move || !ReadAt(target, kCharacterCurrentHealthOffset, &health) ||
        health <= 0 || !ReadTacticsPosition(object, &at) || !ReadTacticsGridSize(target, &width, &height)) {
        return;
    }
    if (IsReadableAddress(static_cast<const char*>(target) + kCharacterStaticOffset, 1) &&
        *(static_cast<const unsigned char*>(target) + kCharacterStaticOffset) != 0) {
        return;
    }
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const BoardPosition p = {at.x + dx, at.y + dy};
            if ((dx || dy) && p.x >= 0 && p.y >= 0 && p.x < width && p.y < height &&
                FindCharacterAtPosition(target, p) == target) {
                return;
            }
        }
    }
    static BoardPosition free_tiles[64 * 64];
    int n = 0;
    for (int y = 0; y < height && y < 64; ++y) {
        for (int x = 0; x < width && x < 64; ++x) {
            const BoardPosition p = {x, y};
            if ((x != at.x || y != at.y) && !FindBlockerAtPosition(target, p)) free_tiles[n++] = p;
        }
    }
    if (n > 0) {
        g_original_tactics_move(object, PackBoardPosition(free_tiles[CardRandom(n)]), true, true);
    }
}

void RunStandStrikeStep(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandStrikeSteps)) {
        return;
    }
    StandStrikeStep& st = g_stand_strike_steps[payload];
    if (!st.used) {
        return;
    }
    const bool owner_live = StandOrderUnitLive(st.owner, st.owner_generation);
    const bool target_live = StandOrderUnitLive(st.target, st.target_generation);
    g_stand_strike_twin = st.twin;
    g_stand_strike_ranged = st.ranged;
    int health = 0;
    if (target_live) ReadAt(st.target, kCharacterCurrentHealthOffset, &health);
    if (owner_live && target_live && health > 0) {
        if (st.aoe > 0) {
            RunStandCircleHit(st.owner, st.target, st.damage, st.knockback, st.dir_x, st.dir_y, st.aoe);
        } else {
            RunStandStrikeHit(st.owner, st.target, st.damage, st.knockback, st.dir_x, st.dir_y);
        }
        if (st.swap) StandStrikeSwap(st.owner, st.target);
        if (st.trapdoor) StandTrapDoor(st.target);
        if (st.behind) StandSpawnBehind(st.owner, st.target, st.dir_x, st.dir_y);
    }
    g_stand_strike_twin = 0;
    g_stand_strike_ranged = false;
    if (st.last && target_live && st.status[0] && st.status_node) {
        RemoveStatusThroughChain(st.target, const_cast<void*>(st.status_node), st.status, st.owner);
    }
    st = {};
}

bool StandPullStep(void* unit, void* object, int step_x, int step_y, int width, int height) {
    BoardPosition anchor;
    if (!ReadTacticsPosition(object, &anchor)) {
        return false;
    }
    BoardPosition tiles[49];
    int n = 0;
    for (int dy = -3; dy <= 3; ++dy) {
        for (int dx = -3; dx <= 3; ++dx) {
            const BoardPosition p = {anchor.x + dx, anchor.y + dy};
            if (p.x >= 0 && p.y >= 0 && p.x < width && p.y < height && FindCharacterAtPosition(unit, p) == unit) {
                tiles[n++] = p;
            }
        }
    }
    if (n == 0) tiles[n++] = anchor;
    for (int i = 0; i < n; ++i) {
        const BoardPosition p = {tiles[i].x + step_x, tiles[i].y + step_y};
        if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) {
            return false;
        }
        void* other = FindBlockerAtPosition(unit, p);
        if (other && other != unit) {
            return false;
        }
    }
    MoveWithMirrorSlide(object, BoardPosition{anchor.x + step_x, anchor.y + step_y});
    return true;
}

void RunStandPullAtTurnStart(void* character) {
    void* object = FindCharacterTacticsObject(character);
    BoardPosition here;
    int width = 0, height = 0, health = 0;
    if (!object || !g_vanilla_character_is_enemy || !ReadTacticsPosition(object, &here) ||
        !ReadTacticsGridSize(character, &width, &height) || !ReadAt(character, kCharacterCurrentHealthOffset, &health) ||
        health <= 0) {
        return;
    }
    if (IsReadableAddress(static_cast<const char*>(character) + kCharacterStaticOffset, 1) &&
        *(static_cast<const unsigned char*>(character) + kCharacterStaticOffset) != 0) {
        return;
    }
    for (const StandOrder& o : g_stand_orders) {
        if (o.used && o.target == character) return;
    }
    void* best = nullptr;
    BoardPosition there = {0, 0};
    int best_distance = 0x7FFFFFFF, pull = 0;
    for (const StandOrder& o : g_stand_orders) {
        if (!o.used || g_vanilla_character_is_enemy(o.target, character, 0) || !StandUnitIsFoe(o.owner, o.target)) {
            continue;
        }
        const int n = StandPowerSum(o.owner, "mark_pull");
        BoardPosition p;
        if (n <= 0 || !ReadTacticsPosition(FindCharacterTacticsObject(o.target), &p)) {
            continue;
        }
        const int dx = p.x - here.x, dy = p.y - here.y;
        const int distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (distance < best_distance) {
            best = o.target;
            best_distance = distance;
            there = p;
            pull = n;
        }
    }
    if (!best) {
        return;
    }
    for (int k = 0; k < pull && k < 8; ++k) {
        if (!ReadTacticsPosition(object, &here)) break;
        const int dx = there.x - here.x, dy = there.y - here.y;
        const int sx = dx > 0 ? 1 : dx < 0 ? -1 : 0, sy = dy > 0 ? 1 : dy < 0 ? -1 : 0;
        const bool x_first = (dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy);
        bool stepped = false;
        if (x_first) {
            stepped = (sx && StandPullStep(character, object, sx, 0, width, height)) ||
                      (sy && StandPullStep(character, object, 0, sy, width, height));
        } else {
            stepped = (sy && StandPullStep(character, object, 0, sy, width, height)) ||
                      (sx && StandPullStep(character, object, sx, 0, width, height));
        }
        if (!stepped) break;
    }
}

struct StandPassivesGiven {
    void* owner;
    std::uint64_t generation;
};
constexpr int kMaxStandPassivesGiven = 32;
StandPassivesGiven g_stand_passives_given[kMaxStandPassivesGiven] = {};
int g_stand_passives_given_next = 0;

void GiveStandOwnerPassives() {
    for (StandOverlay& s : g_stand_overlays) {
        if (!s.renderer || s.twin || !StandOverlayOwnerLive(s)) {
            continue;
        }
        bool given = false;
        for (const StandPassivesGiven& g : g_stand_passives_given) {
            given = given || (g.owner == s.owner && g.generation == s.owner_generation);
        }
        if (given) {
            continue;
        }
        StandPassivesGiven& g = g_stand_passives_given[g_stand_passives_given_next];
        g_stand_passives_given_next = (g_stand_passives_given_next + 1) % kMaxStandPassivesGiven;
        g.owner = s.owner;
        g.generation = s.owner_generation;
        static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
        const int n = StandOwnerPowerPassives(ShieldUnitCatData(StandPieceOwner(s)), g_stand_overlay_rules[s.rule].pieces,
                                              g_stand_overlay_rules[s.rule].powers, owned,
                                              kStandStorePieces + kInheritedSlots);
        for (int i = 0; i < n; ++i) {
            bool repeat = false;
            for (int k = 0; k < i && !repeat; ++k) repeat = lstrcmpA(owned[k], owned[i]) == 0;
            const void* power = repeat ? nullptr : GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
            void* passives = GonNodeType(power) == 3 ? GonFieldNode(power, "owner_passives") : nullptr;
            if (GonNodeType(passives) == 3) {
                DispatchEffectNode(s.owner, "ApplyPassives", passives);
            }
            if (power) StandBattleStartOwnerStatus(s.owner, power);
            if (power && s.piece_owner == s.owner) {
                StandBattleStartTagStatus(s.owner, power);
                StandBattleStartTopFoeStatus(s.owner, power);
                StandBattleStartFoesStatus(s.owner, power);
            }
        }
    }
}

void StandOnTeleport(void* owner) {
    StandOverlay* overlay = owner ? FindStandOverlay(owner) : nullptr;
    if (!overlay) {
        return;
    }
    static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
    const int n = StandOwnerPowerPassives(ShieldUnitCatData(StandPieceOwner(*overlay)),
                                          g_stand_overlay_rules[overlay->rule].pieces,
                                          g_stand_overlay_rules[overlay->rule].powers, owned,
                                          kStandStorePieces + kInheritedSlots);
    for (int i = 0; i < n; ++i) {
        bool repeat = false;
        for (int k = 0; k < i && !repeat; ++k) repeat = lstrcmpA(owned[k], owned[i]) == 0;
        const void* power = repeat ? nullptr : GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
        void* temporary = GonNodeType(power) == 3 ? GonFieldNode(power, "teleport_temporary") : nullptr;
        if (GonNodeType(temporary) == 3) {
            DispatchEffectNode(owner, "Temporary", temporary);
        }
    }
}

constexpr int kMaxStandDashUnits = 24;

int StandPowerValue(void* owner, const void* ability, const char* key, int fallback) {
    StandOverlay* overlay = FindStandOverlay(owner);
    const char* prefix = overlay ? g_stand_overlay_rules[overlay->rule].pieces : "REATMonkPiece";
    void* source = overlay ? StandPieceOwner(*overlay) : owner;
    static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
    const char* powers = overlay ? g_stand_overlay_rules[overlay->rule].powers : "";
    const int n = StandOwnerPowerPassives(ShieldUnitCatData(source), prefix, powers, owned,
                                          kStandStorePieces + kInheritedSlots);
    const void* node = nullptr;
    for (int i = 0; i < n; ++i) {
        const void* power = GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
        if (GonNodeType(power) == 3 && GonHasField(power, key)) node = GonFieldNode(power, key);
    }
    if (!node || !ability || !AbilityValueReady()) {
        return fallback;
    }
    return static_cast<int>(g_ability_value(ability, node, static_cast<unsigned int>(fallback), false));
}

int StandDashUnits(void* owner, void* target, void** out, int cap) {
    int n = 0;
    BoardPosition from, to;
    int width = 0, height = 0;
    if (ReadTacticsPosition(FindCharacterTacticsObject(owner), &from) &&
        ReadTacticsPosition(FindCharacterTacticsObject(target), &to) &&
        ReadTacticsGridSize(owner, &width, &height) && (to.x != from.x || to.y != from.y)) {
        const double dx = to.x - from.x, dy = to.y - from.y;
        const double len = std::sqrt(dx * dx + dy * dy);
        BoardPosition last = from;
        for (double s = 0.25; n < cap; s += 0.25) {
            const BoardPosition p = {static_cast<int>(std::floor(from.x + dx / len * s + 0.5)),
                                     static_cast<int>(std::floor(from.y + dy / len * s + 0.5))};
            if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) {
                break;
            }
            if (p.x == last.x && p.y == last.y) {
                continue;
            }
            last = p;
            void* unit = FindCharacterAtPosition(owner, p);
            bool seen = !unit || unit == owner;
            for (int k = 0; k < n && !seen; ++k) seen = out[k] == unit;
            if (!seen) {
                out[n++] = unit;
            }
        }
    }
    bool has_target = false;
    for (int k = 0; k < n; ++k) has_target = has_target || out[k] == target;
    if (!has_target) {
        if (n < cap) {
            out[n++] = target;
        } else {
            out[cap - 1] = target;
        }
    }
    return n;
}

void StandAfterStrike(void* owner) {
    int health = 0;
    if (!ReadAt(owner, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    const int mana = StandPowerSum(owner, "strike_owner_mana");
    if (mana > 0) {
        DispatchVanillaEffect(owner, "ManaGain", mana, owner);
    }
    char status[kIdBufSize] = {};
    if (!StandPowerText(owner, "strike_owner_status", status, sizeof(status)) || !status[0]) {
        return;
    }
    int stacks = StandPowerSum(owner, "strike_owner_stacks");
    if (stacks < 1) stacks = 1;
    DispatchStatusThroughChain(owner, status, stacks, owner);
}

struct StandEchoPending {
    void* owner;
    std::uint64_t owner_generation;
    void* target;
    std::uint64_t target_generation;
    int depth;
};
constexpr int kMaxStandEchoes = 8;
StandEchoPending g_stand_echoes[kMaxStandEchoes] = {};
int g_stand_echo_next = 0;

int StandCommandDamage(void* owner) {
    const char* ability = nullptr;
    if (!ReadAt(owner, kCharacterBasicAttackOffset, &ability) || !ability ||
        !IsReadableAddress(ability + 0x28, sizeof(void*))) {
        return 1;
    }
    const void* gon = *reinterpret_cast<const void* const*>(ability + 0x28);
    int damage = 1;
    if (!ReadGonSignedInt(gon, "stand_order_damage", 0, 999, &damage)) damage = 1;
    if (GonHasField(gon, "stand_order_damage") && AbilityValueReady()) {
        damage = static_cast<int>(g_ability_value(ability, GonFieldNode(gon, "stand_order_damage"),
                                                  static_cast<unsigned int>(damage), false));
    }
    return damage < 1 ? 1 : damage > 999 ? 999 : damage;
}

void RunStandEcho(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandEchoes)) {
        return;
    }
    StandEchoPending e = g_stand_echoes[payload];
    g_stand_echoes[payload] = {};
    int health = 0, owner_health = 0;
    if (!e.owner || !StandOrderUnitLive(e.owner, e.owner_generation) ||
        !StandOrderUnitLive(e.target, e.target_generation) ||
        !ReadAt(e.owner, kCharacterCurrentHealthOffset, &owner_health) || owner_health <= 0 ||
        !ReadAt(e.target, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    int dir_x = 0, dir_y = 0;
    StandStrikeDirection(e.owner, e.target, &dir_x, &dir_y);
    if (StandPowerSum(e.owner, "strike_reverse") > 0) {
        dir_x = -dir_x;
        dir_y = -dir_y;
    }
    char animation[kIdBufSize] = "attack";
    StandPowerText(e.owner, "strike_animation", animation, sizeof(animation));
    StandOverlayStrike(e.owner, e.target, dir_x, dir_y, false, animation);
    const int depth = g_stand_echo_depth;
    g_stand_echo_depth = e.depth;
    RunStandStrikeHit(e.owner, e.target, StandCommandDamage(e.owner), StandPowerSum(e.owner, "strike_knockback"),
                      dir_x, dir_y);
    g_stand_echo_depth = depth;
    StandAfterStrike(e.owner);
}

void QueueStandEcho(void* owner, void* dead, int depth) {
    BoardPosition at;
    if (!owner || !dead || !ReadTacticsPosition(FindCharacterTacticsObject(dead), &at)) {
        return;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int count = CollectBoardUnits(owner, units, kMaxUnits);
    void* nearest = nullptr;
    int best = 0x7FFFFFFF;
    for (int k = 0; k < count; ++k) {
        void* u = units[k];
        BoardPosition p;
        int health = 0;
        const unsigned char* inanimate = static_cast<const unsigned char*>(u) + kCharacterBounceExcludedOffset;
        if (u == dead || u == owner || !StandUnitIsFoe(owner, u) || !ReadAt(u, kCharacterCurrentHealthOffset, &health) ||
            health <= 0 || (IsReadableAddress(inanimate, 1) && *inanimate != 0) ||
            !ReadTacticsPosition(FindCharacterTacticsObject(u), &p)) {
            continue;
        }
        const int d = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y);
        if (d < best) {
            best = d;
            nearest = u;
        }
    }
    if (!nearest) {
        return;
    }
    const int slot = g_stand_echo_next;
    g_stand_echo_next = (slot + 1) % kMaxStandEchoes;
    StandEchoPending& e = g_stand_echoes[slot];
    e = {};
    e.owner = owner;
    e.target = nearest;
    e.depth = depth;
    if (!ReadCharacterGeneration(owner, &e.owner_generation) ||
        !ReadCharacterGeneration(nearest, &e.target_generation) ||
        !QueueGameCallback(owner, &RunStandEcho, static_cast<std::uintptr_t>(slot))) {
        e = {};
    }
}

StandOrder* g_stand_only_order = nullptr;

void RunStandOrdersAtTurnStart(void* character) {
    if (!g_stand_only_order) {
        GiveStandOwnerPassives();
        for (StandOrder& o : g_stand_orders) {
            if (o.used && (!StandOrderUnitLive(o.owner, o.owner_generation) ||
                           !StandOrderUnitLive(o.target, o.target_generation))) {
                FinishStandOrder(o, StandOrderUnitLive(o.target, o.target_generation));
            }
        }
    }
    if (!character) {
        return;
    }
    if (!g_stand_only_order) {
        RunStandPullAtTurnStart(character);
    }
    for (;;) {
        StandOrder* next = nullptr;
        for (StandOrder& o : g_stand_orders) {
            if (o.used && o.target == character && o.struck_turn != g_turn_number &&
                (!g_stand_only_order || &o == g_stand_only_order) &&
                (!next || o.sequence < next->sequence)) {
                next = &o;
            }
        }
        if (!next) {
            break;
        }
        StandOrder& o = *next;
        g_stand_strike_twin = o.twin;
        g_stand_strike_ranged = StandPowerSum(o.owner, "strike_shot") > 0;
        const bool twins = StandPowerSum(o.owner, "twin_spirits") > 0;
        const int charm = StandPowerSum(o.owner, "strike_charm");
        if (charm > 0 && StandUnitIsFoe(o.owner, o.target)) {
            int charm_x = 0, charm_y = 0;
            StandStrikeDirection(o.owner, o.target, &charm_x, &charm_y);
            char charm_animation[kIdBufSize] = "attack";
            StandPowerText(o.owner, "strike_animation", charm_animation, sizeof(charm_animation));
            StandOverlayStrike(o.owner, o.target, charm_x, charm_y, false, charm_animation);
            DispatchStatusThroughChain(o.target, "Charmed", charm, o.owner);
            StandAfterStrike(o.owner);
            FinishStandOrder(o, true);
            g_stand_strike_twin = 0;
            g_stand_strike_ranged = false;
            continue;
        }
        int hits = StandOrderHits(o);
        const int knockback = StandPowerSum(o.owner, "strike_knockback");
        const int aoe = StandPowerSum(o.owner, "strike_aoe");
        int damage = StandOrderDamage(o);
        if (StandPowerSum(o.owner, "strike_barrage") > 0 && StandOrderUnitLive(o.owner, o.owner_generation)) {
            hits = StandPowerValue(o.owner, o.ability, "barrage_hits", hits);
            damage = StandPowerValue(o.owner, o.ability, "barrage_damage", 1);
            if (hits < 0) hits = 0;
            if (hits > 60) hits = 60;
            if (damage < 1) damage = 1;
        }
        if (StandOrderUnitLive(o.owner, o.owner_generation) && StandPowerBlockWith(o.owner, "jackpot_chance")) {
            const int chance = StandPowerValue(o.owner, o.ability, "jackpot_chance", 0);
            int times = StandPowerSum(o.owner, "jackpot_times");
            if (times < 2) times = 2;
            if (chance > 0 && CardRandom(100) < chance) {
                damage *= times;
                if (damage > 999) damage = 999;
            }
        }
        if (aoe > 0) {
            int percent = StandPowerSum(o.owner, "strike_str_percent");
            if (percent <= 0) percent = 100;
            const int total = hits * damage;
            damage = total * percent / 100;
            if (damage < 1 && total > 0) damage = 1;
            hits = damage > 0 ? 1 : 0;
        }
        const bool reverse = StandPowerSum(o.owner, "strike_reverse") > 0;
        void* struck[kMaxStandDashUnits] = {o.target};
        int struck_count = 1;
        const bool dash = aoe <= 0 && StandPowerSum(o.owner, "strike_dash") > 0;
        int dash_base = 1, dash_step = 0;
        if (dash) {
            struck_count = StandDashUnits(o.owner, o.target, struck, kMaxStandDashUnits);
            dash_base = StandOrderUnitLive(o.owner, o.owner_generation)
                            ? StandPowerValue(o.owner, o.ability, "dash_damage", 1) : 1;
            dash_step = StandPowerSum(o.owner, "dash_step");
        } else if (aoe <= 0 && StandPowerSum(o.owner, "strike_line") > 0) {
            struck_count = StandDashUnits(o.owner, o.target, struck, kMaxStandDashUnits);
        }
        const int damage_minus = StandPowerSum(o.owner, "strike_damage_minus");
        const int extra_hits = StandPowerSum(o.owner, "strike_extra_hits");
        int extra_damage = StandPowerSum(o.owner, "strike_extra_damage");
        if (extra_damage < 1) extra_damage = 1;
        char animation[kIdBufSize] = "attack";
        StandPowerText(o.owner, "strike_animation", animation, sizeof(animation));
        int first_x = 0, first_y = 0;
        StandStrikeDirection(o.owner, struck[0], &first_x, &first_y);
        if (reverse) {
            first_x = -first_x;
            first_y = -first_y;
        }
        StandOverlayStrike(o.owner, struck[0], first_x, first_y, aoe > 0, animation);
        bool keep_status = false;
        const bool swap = StandPowerSum(o.owner, "strike_swap") > 0 && StandUnitIsFoe(o.owner, o.target);
        bool swap_queued = false;
        const bool trapdoor = StandPowerSum(o.owner, "strike_trapdoor") > 0 && StandUnitIsFoe(o.owner, o.target);
        bool trapdoor_queued = false;
        const bool again = StandPowerSum(o.owner, "mark_twice") > 0 && !o.struck_once &&
                           StandUnitIsFoe(o.owner, o.target);
        int stored = StandUnitIsFoe(o.owner, o.target) ? StandTakeStoredDamage(o.owner) : 0;
        for (int u = 0; u < struck_count; ++u) {
            void* unit = struck[u];
            std::uint64_t unit_generation = 0;
            if (!ReadCharacterGeneration(unit, &unit_generation)) continue;
            int dir_x = 0, dir_y = 0;
            StandStrikeDirection(o.owner, unit, &dir_x, &dir_y);
            if (reverse) {
                dir_x = -dir_x;
                dir_y = -dir_y;
            }
            const int base_hits = dash ? 1 : hits;
            const int unit_hits = base_hits + (extra_hits > 0 && base_hits > 0 ? extra_hits : 0);
            int unit_damage = (dash ? dash_base + u * dash_step : damage) - damage_minus;
            if (unit_damage < 1) unit_damage = 1;
            int queued = 0;
            for (int k = 0; k < unit_hits; ++k) {
                int slot = -1;
                for (int j = 0; j < kMaxStandStrikeSteps && slot < 0; ++j) {
                    if (!g_stand_strike_steps[j].used) slot = j;
                }
                if (slot < 0) break;
                StandStrikeStep& st = g_stand_strike_steps[slot];
                st = {};
                st.used = true;
                st.owner = o.owner;
                st.owner_generation = o.owner_generation;
                st.target = unit;
                st.target_generation = unit_generation;
                st.damage = k < base_hits ? unit_damage : extra_damage;
                if (stored > 0 && unit == o.target && k == 0) {
                    st.damage += stored;
                    stored = 0;
                }
                st.knockback = knockback;
                st.dir_x = dir_x;
                st.dir_y = dir_y;
                st.aoe = aoe;
                st.last = k == unit_hits - 1;
                if (twins) st.damage = st.damage / 2 < 1 ? 1 : st.damage / 2;
                st.twin = o.twin;
                st.ranged = g_stand_strike_ranged;
                st.swap = swap && st.last && unit == o.target;
                st.trapdoor = trapdoor && st.last && unit == o.target;
                st.behind = st.last && unit == o.target;
                if (st.last && unit == o.target && o.status[0] && !again) {
                    lstrcpynA(st.status, o.status, sizeof(st.status));
                    st.status_node = o.status_node;
                    keep_status = true;
                }
                if (!QueueGameCallback(o.target, &RunStandStrikeStep, static_cast<std::uintptr_t>(slot))) {
                    if (st.status[0]) keep_status = false;
                    st = {};
                    break;
                }
                if (st.swap) swap_queued = true;
                if (st.trapdoor) trapdoor_queued = true;
                ++queued;
            }
            if (queued == 0) {
                for (int k = 0; k < unit_hits; ++k) {
                    int health = 0;
                    ReadAt(unit, kCharacterCurrentHealthOffset, &health);
                    if (health <= 0 || !StandOrderUnitLive(unit, unit_generation)) break;
                    int hit_damage = k < base_hits ? unit_damage : extra_damage;
                    if (stored > 0 && unit == o.target && k == 0) {
                        hit_damage += stored;
                        stored = 0;
                    }
                    if (twins) hit_damage = hit_damage / 2 < 1 ? 1 : hit_damage / 2;
                    if (aoe > 0) {
                        RunStandCircleHit(o.owner, unit, hit_damage, knockback, dir_x, dir_y, aoe);
                    } else {
                        RunStandStrikeHit(o.owner, unit, hit_damage, knockback, dir_x, dir_y);
                    }
                }
            }
        }
        if (keep_status) {
            o.status[0] = 0;
        }
        if (swap && !swap_queued && StandOrderUnitLive(o.owner, o.owner_generation) &&
            StandOrderUnitLive(o.target, o.target_generation)) {
            StandStrikeSwap(o.owner, o.target);
        }
        if (trapdoor && !trapdoor_queued && StandOrderUnitLive(o.target, o.target_generation)) {
            StandTrapDoor(o.target);
        }
        StandAfterStrike(o.owner);
        g_stand_strike_twin = 0;
        g_stand_strike_ranged = false;
        if (again && StandOrderUnitLive(o.target, o.target_generation)) {
            o.struck_once = true;
            o.struck_turn = g_turn_number;
            continue;
        }
        FinishStandOrder(o, StandOrderUnitLive(o.target, o.target_generation));
    }
}

struct StandNowPending {
    void* owner;
    std::uint64_t owner_generation;
    void* target;
    std::uint64_t target_generation;
    const void* ability;
};
constexpr int kMaxStandNow = 4;
StandNowPending g_stand_now[kMaxStandNow] = {};
int g_stand_now_next = 0;

void RunStandOrderNow(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandNow)) {
        return;
    }
    const StandNowPending p = g_stand_now[payload];
    g_stand_now[payload] = {};
    int health = 0;
    if (!p.owner || g_stand_only_order || !StandOrderUnitLive(p.owner, p.owner_generation) ||
        !StandOrderUnitLive(p.target, p.target_generation) ||
        !ReadAt(p.target, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    const int sequence = g_stand_order_sequence;
    ArmStandOrderOn(p.owner, p.ability, p.target, false);
    if (g_stand_order_sequence == sequence) {
        return;
    }
    for (StandOrder& o : g_stand_orders) {
        if (o.used && o.sequence == g_stand_order_sequence) {
            g_stand_only_order = &o;
            RunStandOrdersAtTurnStart(p.target);
            g_stand_only_order = nullptr;
            return;
        }
    }
}

void StandOrderNowAfterTrigger(const void* ability, void* caster, const void* turn_action) {
    BoardPosition tile;
    if (!ability || !caster || !turn_action || !AbilityKeywords(ability)->stand_order_now ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10, sizeof(std::uint64_t)) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(static_cast<const char*>(turn_action) + 0x10),
                           &tile)) {
        return;
    }
    void* target = FindCharacterAtPosition(caster, tile);
    if (!target || target == caster) {
        Log(kOwner, "stand orders: stand_order_now found no unit on the cast tile");
        return;
    }
    const int slot = g_stand_now_next;
    g_stand_now_next = (slot + 1) % kMaxStandNow;
    StandNowPending& p = g_stand_now[slot];
    p = {};
    p.owner = caster;
    p.target = target;
    p.ability = ability;
    if (!ReadCharacterGeneration(caster, &p.owner_generation) ||
        !ReadCharacterGeneration(target, &p.target_generation) ||
        !QueueGameCallback(caster, &RunStandOrderNow, static_cast<std::uintptr_t>(slot))) {
        p = {};
    }
}

bool StandRealHit(void* victim, const void* damage_instance);

void* StandOnHitAbility(const void* damage_instance) {
    void* ability = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(damage_instance) +
                                                    kDamageInstanceAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x30)) {
        return nullptr;
    }
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28);
    if (!gon || !IsReadableAddress(static_cast<const char*>(gon) + 0x88, sizeof(GameString)) ||
        !AbilityKeywords(ability)->stand_order_on_hit) {
        return nullptr;
    }
    return ability;
}

bool StandOrderOnHitWatch(void* victim, const void* damage_instance, int* before) {
    if (!StandRealHit(victim, damage_instance) || !StandOnHitAbility(damage_instance)) {
        return false;
    }
    *before = ReadHealthPlusShield(victim);
    return true;
}

void StandOrderOnHitAfter(void* victim, const void* damage_instance, int before) {
    void* ability = StandOnHitAbility(damage_instance);
    void* owner = DamageInstanceAttacker(damage_instance);
    int health = 0;
    if (!ability || ReadHealthPlusShield(victim) >= before || !owner || owner == victim ||
        !FindStandOverlay(owner) || !StandUnitIsFoe(owner, victim) ||
        !ReadAt(victim, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    for (const StandOrder& o : g_stand_orders) {
        if (o.used && o.owner == owner && o.target == victim && o.ability == ability) {
            return;
        }
    }
    ArmStandOrderOn(owner, ability, victim);
}
