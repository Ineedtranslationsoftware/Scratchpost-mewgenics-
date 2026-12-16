constexpr ULONGLONG kStandReactWindowMs = 2000;

bool StandAllyUp(void* owner, void* unit) {
    int health = 0;
    if (!owner || !unit || !g_vanilla_character_is_enemy || g_vanilla_character_is_enemy(owner, unit, 0) ||
        !ReadAt(unit, kCharacterCurrentHealthOffset, &health) || health <= 0 ||
        !IsReadableAddress(static_cast<const char*>(unit) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(unit) + 0x4C2) != 0) {
        return false;
    }
    const unsigned char* inanimate = static_cast<const unsigned char*>(unit) + kCharacterBounceExcludedOffset;
    return !(IsReadableAddress(inanimate, 1) && *inanimate != 0);
}

int StandUnitsAround(void* reference, const BoardPosition& centre, void* skip, void** out, int cap) {
    int width = 0, height = 0, n = 0;
    if (!ReadTacticsGridSize(reference, &width, &height)) {
        return 0;
    }
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const BoardPosition p = {centre.x + dx, centre.y + dy};
            if ((!dx && !dy) || p.x < 0 || p.y < 0 || p.x >= width || p.y >= height || n >= cap) {
                continue;
            }
            void* unit = FindCharacterAtPosition(reference, p);
            bool seen = !unit || unit == skip;
            for (int k = 0; k < n && !seen; ++k) seen = out[k] == unit;
            if (!seen) out[n++] = unit;
        }
    }
    return n;
}

bool StandRealHit(void* victim, const void* damage_instance) {
    if (!victim || !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return false;
    }
    const char* inst = static_cast<const char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(inst + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(inst + kDamageInstanceAmountOffset);
    return amount > 0 && (type == 1 || type == 2 || type == 4);
}

struct StandReactUse {
    void* unit;
    void* battle;
    int round;
    int used;
    void* attacker;
    ULONGLONG until;
};
constexpr int kMaxStandReactUses = 16;
StandReactUse g_stand_react_uses[kMaxStandReactUses] = {};
int g_stand_react_next = 0;

void StandHitAttackerStatus(void* victim, const void* damage_instance) {
    if (g_stand_overlay_rule_count <= 0 || !StandRealHit(victim, damage_instance) || !FindStandOverlay(victim)) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim || !FindCharacterTacticsObject(attacker) || !g_vanilla_character_is_enemy ||
        !g_vanilla_character_is_enemy(victim, attacker, 0)) {
        return;
    }
    char status[kIdBufSize] = {};
    if (!StandPowerText(victim, "hit_attacker_status", status, sizeof(status)) || !status[0]) {
        return;
    }
    StandReactUse* use = nullptr;
    void* battle = ReadBattleKey(victim);
    for (StandReactUse& u : g_stand_react_uses) {
        if (u.unit == victim && u.battle == battle) use = &u;
    }
    if (!use) {
        use = &g_stand_react_uses[g_stand_react_next];
        g_stand_react_next = (g_stand_react_next + 1) % kMaxStandReactUses;
        *use = {victim, battle, -1, 0, nullptr, 0};
    }
    const ULONGLONG now = GetTickCount64();
    if (use->attacker == attacker && now < use->until) {
        return;
    }
    const int round = BattleRound(victim);
    if (round != use->round) {
        use->round = round;
        use->used = 0;
    }
    const int per_round = StandPowerSum(victim, "hit_attacker_per_round");
    if (per_round > 0 && use->used >= per_round) {
        return;
    }
    int stacks = StandPowerSum(victim, "hit_attacker_stacks");
    if (stacks < 1) stacks = 1;
    ++use->used;
    use->attacker = attacker;
    use->until = now + kStandReactWindowMs;
    DispatchStatusThroughChain(attacker, status, stacks, victim);
}

const void* StandAllyBraceFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (g_stand_overlay_rule_count <= 0 || !buffer || !StandRealHit(victim, damage_instance)) {
        return damage_instance;
    }
    BoardPosition at;
    if (!ReadTacticsPosition(FindCharacterTacticsObject(victim), &at)) {
        return damage_instance;
    }
    int brace = 0;
    for (StandOverlay& s : g_stand_overlays) {
        void* owner = s.owner;
        BoardPosition p;
        if (!s.renderer || s.twin || s.piece_owner != owner || owner == victim || !StandOverlayOwnerLive(s) ||
            !StandAllyUp(owner, victim) || !ReadTacticsPosition(FindCharacterTacticsObject(owner), &p)) {
            continue;
        }
        const int dx = p.x - at.x, dy = p.y - at.y;
        int health = 0;
        if (dx < -1 || dx > 1 || dy < -1 || dy > 1 || !ReadAt(owner, kCharacterCurrentHealthOffset, &health) ||
            health <= 0) {
            continue;
        }
        const int n = StandPowerSum(owner, "adjacent_ally_brace");
        if (n > brace) brace = n;
    }
    if (brace <= 0) {
        return damage_instance;
    }
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = amount > brace ? amount - brace : 0;
    return buffer;
}

void StandTurnEndHeal(void* character) {
    StandOverlay* overlay = character && g_stand_overlay_rule_count > 0 ? FindStandOverlay(character) : nullptr;
    if (!overlay || overlay->piece_owner != character || !StandAllyUp(character, character)) {
        return;
    }
    const int heal = StandPowerSum(character, "turn_end_heal_adjacent");
    BoardPosition at;
    if (heal <= 0 || !ReadTacticsPosition(FindCharacterTacticsObject(character), &at)) {
        return;
    }
    DispatchVanillaEffect(character, "HealthGain", heal, character);
    void* around[8] = {};
    const int n = StandUnitsAround(character, at, character, around, 8);
    for (int i = 0; i < n; ++i) {
        if (StandAllyUp(character, around[i])) {
            DispatchVanillaEffect(around[i], "HealthGain", heal, character);
        }
    }
}

struct StandStoredDamage {
    void* unit;
    std::uint64_t generation;
    int amount;
};
constexpr int kMaxStandStoredDamage = 16;
StandStoredDamage g_stand_stored_damage[kMaxStandStoredDamage] = {};
int g_stand_stored_damage_next = 0;

int StandStoredDamageBefore(void* unit) {
    int health = 0;
    if (g_stand_overlay_rule_count <= 0 || !unit || !FindStandOverlay(unit) ||
        (StandPowerSum(unit, "stored_damage_bonus") <= 0 && StandPowerSum(unit, "hit_gain_max") <= 0 &&
         StandPowerSum(unit, "hit_attacker_delayed_pain") <= 0) ||
        !ReadAt(unit, kCharacterCurrentHealthOffset, &health)) {
        return -1;
    }
    return health;
}

void StandHitLostHealth(void* unit, int lost, std::uint64_t generation, const void* damage_instance);

void StandStoredDamageAfter(void* unit, int before, const void* damage_instance) {
    int after = 0;
    std::uint64_t generation = 0;
    if (before < 0 || !ReadAt(unit, kCharacterCurrentHealthOffset, &after) || after >= before ||
        !ReadCharacterGeneration(unit, &generation)) {
        return;
    }
    StandHitLostHealth(unit, before - (after < 0 ? 0 : after), generation, damage_instance);
    if (StandPowerSum(unit, "stored_damage_bonus") <= 0) {
        return;
    }
    StandStoredDamage* entry = nullptr;
    for (StandStoredDamage& e : g_stand_stored_damage) {
        if (e.unit == unit && e.generation == generation) entry = &e;
    }
    if (!entry) {
        entry = &g_stand_stored_damage[g_stand_stored_damage_next];
        g_stand_stored_damage_next = (g_stand_stored_damage_next + 1) % kMaxStandStoredDamage;
        *entry = {unit, generation, 0};
    }
    entry->amount += before - (after < 0 ? 0 : after);
    if (entry->amount > 999) entry->amount = 999;
}

int StandTakeStoredDamage(void* owner) {
    std::uint64_t generation = 0;
    const int times = StandPowerSum(owner, "stored_damage_bonus");
    if (times <= 0 || !ReadCharacterGeneration(owner, &generation)) {
        return 0;
    }
    for (StandStoredDamage& e : g_stand_stored_damage) {
        if (e.unit == owner && e.generation == generation) {
            const int amount = e.amount * times;
            e.amount = 0;
            return amount > 999 ? 999 : amount;
        }
    }
    return 0;
}

struct StandReviveUse {
    void* owner;
    std::uint64_t generation;
};
constexpr int kMaxStandReviveUses = 16;
StandReviveUse g_stand_revive_uses[kMaxStandReviveUses] = {};
int g_stand_revive_next = 0;

bool StandAllyReviveRefuses(void* character) {
    if (g_stand_overlay_rule_count <= 0 || !character || UnitIsDead(character) || !g_vanilla_character_is_enemy ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(character) + 0x4C2) != 0) {
        return false;
    }
    const unsigned char* inanimate = static_cast<const unsigned char*>(character) + kCharacterBounceExcludedOffset;
    int* current = reinterpret_cast<int*>(static_cast<char*>(character) + kCharacterCurrentHealthOffset);
    if ((IsReadableAddress(inanimate, 1) && *inanimate != 0) || !IsWritableAddress(current, sizeof(int))) {
        return false;
    }
    for (StandOverlay& s : g_stand_overlays) {
        void* owner = s.owner;
        int health = 0;
        std::uint64_t generation = 0;
        if (!s.renderer || s.twin || s.piece_owner != owner || owner == character || !StandOverlayOwnerLive(s) ||
            !ReadAt(owner, kCharacterCurrentHealthOffset, &health) || health <= 0 ||
            g_vanilla_character_is_enemy(owner, character, 0) || !ReadCharacterGeneration(owner, &generation) ||
            StandPowerSum(owner, "ally_revive_once") <= 0) {
            continue;
        }
        bool used = false;
        for (const StandReviveUse& u : g_stand_revive_uses) {
            used = used || (u.owner == owner && u.generation == generation);
        }
        if (used) {
            continue;
        }
        g_stand_revive_uses[g_stand_revive_next] = {owner, generation};
        g_stand_revive_next = (g_stand_revive_next + 1) % kMaxStandReviveUses;
        *current = 1;
        return true;
    }
    return false;
}

struct StandMarkAttackerPending {
    void* owner;
    std::uint64_t owner_generation;
    void* attacker;
    std::uint64_t attacker_generation;
};
constexpr int kMaxStandMarkAttacker = 8;
StandMarkAttackerPending g_stand_mark_attacker[kMaxStandMarkAttacker] = {};
int g_stand_mark_attacker_next = 0;
void* g_stand_mark_attacker_last = nullptr;
ULONGLONG g_stand_mark_attacker_until = 0;

void RunStandMarkAttacker(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandMarkAttacker)) {
        return;
    }
    StandMarkAttackerPending& m = g_stand_mark_attacker[payload];
    const char* ability = nullptr;
    if (m.owner && StandOrderUnitLive(m.owner, m.owner_generation) &&
        StandOrderUnitLive(m.attacker, m.attacker_generation) &&
        ReadAt(m.owner, kCharacterBasicAttackOffset, &ability) && ability &&
        AbilityKeywords(ability)->stand_order) {
        bool has = false;
        for (const StandOrder& o : g_stand_orders) {
            has = has || (o.used && o.owner == m.owner && o.target == m.attacker);
        }
        int health = 0;
        if (!has && ReadAt(m.attacker, kCharacterCurrentHealthOffset, &health) && health > 0) {
            ArmStandOrderOn(m.owner, ability, m.attacker);
        }
    }
    m = {};
}

void StandMarkAttacker(void* victim, const void* damage_instance) {
    if (g_stand_overlay_rule_count <= 0 || !StandRealHit(victim, damage_instance) || !FindStandOverlay(victim) ||
        StandPowerSum(victim, "mark_attacker") <= 0) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim || !FindCharacterTacticsObject(attacker) || !StandUnitIsFoe(victim, attacker)) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (attacker == g_stand_mark_attacker_last && now < g_stand_mark_attacker_until) {
        return;
    }
    g_stand_mark_attacker_last = attacker;
    g_stand_mark_attacker_until = now + kStandReactWindowMs;
    const int slot = g_stand_mark_attacker_next;
    g_stand_mark_attacker_next = (slot + 1) % kMaxStandMarkAttacker;
    StandMarkAttackerPending& m = g_stand_mark_attacker[slot];
    m = {};
    m.owner = victim;
    m.attacker = attacker;
    if (!ReadCharacterGeneration(victim, &m.owner_generation) ||
        !ReadCharacterGeneration(attacker, &m.attacker_generation) ||
        !QueueGameCallback(victim, &RunStandMarkAttacker, static_cast<std::uintptr_t>(slot))) {
        m = {};
    }
}

struct StandAnswerPending {
    void* owner;
    std::uint64_t owner_generation;
    void* target;
    std::uint64_t target_generation;
    int damage;
};
constexpr int kMaxStandAnswers = 8;
StandAnswerPending g_stand_answers[kMaxStandAnswers] = {};
int g_stand_answer_next = 0;
bool g_stand_answer_hitting = false;
void* g_stand_answer_last_owner = nullptr;
void* g_stand_answer_last = nullptr;
ULONGLONG g_stand_answer_until = 0;

void RunStandAnswer(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandAnswers)) {
        return;
    }
    StandAnswerPending c = g_stand_answers[payload];
    g_stand_answers[payload] = {};
    int health = 0, owner_health = 0;
    if (!c.owner || !StandOrderUnitLive(c.owner, c.owner_generation) ||
        !StandOrderUnitLive(c.target, c.target_generation) ||
        !ReadAt(c.owner, kCharacterCurrentHealthOffset, &owner_health) || owner_health <= 0 ||
        !ReadAt(c.target, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    int dir_x = 0, dir_y = 0;
    StandStrikeDirection(c.owner, c.target, &dir_x, &dir_y);
    char animation[kIdBufSize] = "attack";
    StandPowerText(c.owner, "strike_animation", animation, sizeof(animation));
    StandOverlayStrike(c.owner, c.target, dir_x, dir_y, false, animation);
    g_stand_answer_hitting = true;
    DealStandHit(c.target, c.owner, c.damage, 0, dir_x, dir_y);
    g_stand_answer_hitting = false;
}

void StandHitAttackerStrike(void* victim, const void* damage_instance) {
    if (g_stand_answer_hitting || g_stand_overlay_rule_count <= 0 || !StandRealHit(victim, damage_instance) ||
        !FindStandOverlay(victim)) {
        return;
    }
    const int damage = StandPowerSum(victim, "hit_attacker_strike");
    void* attacker = damage > 0 ? DamageInstanceAttacker(damage_instance) : nullptr;
    if (!attacker || attacker == victim || !FindCharacterTacticsObject(attacker) || !StandUnitIsFoe(victim, attacker)) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (victim == g_stand_answer_last_owner && attacker == g_stand_answer_last && now < g_stand_answer_until) {
        return;
    }
    g_stand_answer_last_owner = victim;
    g_stand_answer_last = attacker;
    g_stand_answer_until = now + kStandReactWindowMs;
    const int slot = g_stand_answer_next;
    g_stand_answer_next = (slot + 1) % kMaxStandAnswers;
    StandAnswerPending& c = g_stand_answers[slot];
    c = {};
    c.owner = victim;
    c.target = attacker;
    c.damage = damage;
    if (!ReadCharacterGeneration(victim, &c.owner_generation) ||
        !ReadCharacterGeneration(attacker, &c.target_generation) ||
        !QueueGameCallback(victim, &RunStandAnswer, static_cast<std::uintptr_t>(slot))) {
        c = {};
    }
}

struct StandTurnShot {
    void* owner;
    std::uint64_t owner_generation;
    void* target;
    std::uint64_t target_generation;
    int damage, dir_x, dir_y;
};
constexpr int kMaxStandTurnShots = 4;
StandTurnShot g_stand_turn_shots[kMaxStandTurnShots] = {};
int g_stand_turn_shot_next = 0;

void RunStandTurnShot(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandTurnShots)) {
        return;
    }
    StandTurnShot& t = g_stand_turn_shots[payload];
    int health = 0;
    if (t.owner && StandOrderUnitLive(t.owner, t.owner_generation) &&
        StandOrderUnitLive(t.target, t.target_generation) && ReadAt(t.target, kCharacterCurrentHealthOffset, &health) &&
        health > 0) {
        g_stand_strike_ranged = true;
        StandOverlayStrike(t.owner, t.target, t.dir_x, t.dir_y, false, "shoot");
        g_stand_strike_ranged = false;
        DealStandHit(t.target, t.owner, t.damage, StandPowerSum(t.owner, "strike_knockback"), t.dir_x, t.dir_y);
    }
    t = {};
}

void StandTurnStartShot(void* character) {
    StandOverlay* overlay = character && g_stand_overlay_rule_count > 0 ? FindStandOverlay(character) : nullptr;
    if (!overlay || overlay->piece_owner != character || !StandAllyUp(character, character)) {
        return;
    }
    const int damage = StandPowerSum(character, "turn_start_shot");
    BoardPosition at;
    int width = 0, height = 0;
    if (damage <= 0 || !ReadTacticsPosition(FindCharacterTacticsObject(character), &at) ||
        !ReadTacticsGridSize(character, &width, &height)) {
        return;
    }
    void* best = nullptr;
    int best_steps = 0x7FFFFFFF, best_x = 0, best_y = 0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (!dx && !dy) continue;
            for (int k = 1; k < 64; ++k) {
                const BoardPosition p = {at.x + dx * k, at.y + dy * k};
                if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) break;
                void* unit = FindCharacterAtPosition(character, p);
                if (!unit) {
                    if (FindBlockerAtPosition(character, p)) break;
                    continue;
                }
                if (unit == character) continue;
                int health = 0;
                if (StandUnitIsFoe(character, unit) && ReadAt(unit, kCharacterCurrentHealthOffset, &health) &&
                    health > 0 && k < best_steps) {
                    best = unit;
                    best_steps = k;
                    best_x = dx;
                    best_y = dy;
                }
                break;
            }
        }
    }
    if (!best) {
        return;
    }
    const int slot = g_stand_turn_shot_next;
    g_stand_turn_shot_next = (slot + 1) % kMaxStandTurnShots;
    StandTurnShot& t = g_stand_turn_shots[slot];
    t = {};
    t.owner = character;
    t.target = best;
    t.damage = damage;
    t.dir_x = best_x;
    t.dir_y = best_y;
    if (!ReadCharacterGeneration(character, &t.owner_generation) ||
        !ReadCharacterGeneration(best, &t.target_generation) ||
        !QueueGameCallback(character, &RunStandTurnShot, static_cast<std::uintptr_t>(slot))) {
        t = {};
    }
}

struct StandHitGain {
    void* unit;
    std::uint64_t generation;
    int count;
};
constexpr int kMaxStandHitGains = 16;
StandHitGain g_stand_hit_gains[kMaxStandHitGains] = {};
int g_stand_hit_gain_next = 0;

void StandHitLostHealth(void* unit, int lost, std::uint64_t generation, const void* damage_instance) {
    if (lost <= 0) {
        return;
    }
    const int most = StandPowerSum(unit, "hit_gain_max");
    char status[kIdBufSize] = {};
    if (most > 0 && StandPowerText(unit, "hit_gain_status", status, sizeof(status)) && status[0]) {
        StandHitGain* entry = nullptr;
        for (StandHitGain& g : g_stand_hit_gains) {
            if (g.unit == unit && g.generation == generation) entry = &g;
        }
        if (!entry) {
            entry = &g_stand_hit_gains[g_stand_hit_gain_next];
            g_stand_hit_gain_next = (g_stand_hit_gain_next + 1) % kMaxStandHitGains;
            *entry = {unit, generation, 0};
        }
        int health = 0;
        if (entry->count < most && ReadAt(unit, kCharacterCurrentHealthOffset, &health) && health > 0) {
            ++entry->count;
            DispatchStatusThroughChain(unit, status, 1, unit);
        }
    }
    const int percent = StandPowerSum(unit, "hit_attacker_delayed_pain");
    void* attacker = percent > 0 && damage_instance && IsReadableAddress(damage_instance, kDamageInstanceBytes)
                         ? DamageInstanceAttacker(damage_instance) : nullptr;
    int attacker_health = 0;
    if (attacker && attacker != unit && FindCharacterTacticsObject(attacker) && StandUnitIsFoe(unit, attacker) &&
        ReadAt(attacker, kCharacterCurrentHealthOffset, &attacker_health) && attacker_health > 0) {
        int pain = lost * percent / 100;
        if (pain < 1) pain = 1;
        DispatchStatusThroughChain(attacker, "DelayedPain", pain, unit);
    }
}

void StandAuraTurnStart(void* character) {
    if (g_stand_overlay_rule_count <= 0 || !character) {
        return;
    }
    BoardPosition at;
    int health = 0;
    if (!ReadTacticsPosition(FindCharacterTacticsObject(character), &at) ||
        !ReadAt(character, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    for (StandOverlay& s : g_stand_overlays) {
        void* owner = s.owner;
        BoardPosition p;
        if (!s.renderer || s.twin || s.piece_owner != owner || owner == character || !StandOverlayOwnerLive(s) ||
            !StandAllyUp(owner, owner) || !StandUnitIsFoe(owner, character) ||
            !ReadTacticsPosition(FindCharacterTacticsObject(owner), &p)) {
            continue;
        }
        const int dx = p.x - at.x, dy = p.y - at.y;
        char status[kIdBufSize] = {};
        if (dx < -1 || dx > 1 || dy < -1 || dy > 1 ||
            !StandPowerText(owner, "aura_turn_start_status", status, sizeof(status)) || !status[0]) {
            continue;
        }
        int stacks = StandPowerSum(owner, "aura_turn_start_stacks");
        DispatchStatusThroughChain(character, status, stacks < 1 ? 1 : stacks, owner);
    }
}

void StandDispatchEffectAnyAmount(void* character, const char* effect_name, int amount, void* source) {
    if (!g_effect_dispatch || !character || !effect_name) {
        return;
    }
    GameString effect;
    if (InitGameString(&effect, effect_name)) {
        g_effect_dispatch(&effect, character, amount, nullptr, source ? source : character, nullptr, false, false);
        FreeGameString(&effect);
    }
}

void StandTurnStartSelf(void* character) {
    StandOverlay* overlay = character && g_stand_overlay_rule_count > 0 ? FindStandOverlay(character) : nullptr;
    if (!overlay || overlay->piece_owner != character || !StandAllyUp(character, character)) {
        return;
    }
    if (StandPowerSum(character, "turn_start_cleanse") > 0) {
        StandDispatchEffectAnyAmount(character, "Cleanse", 0, character);
    }
    char status[kIdBufSize] = {};
    BoardPosition at;
    if (StandPowerText(character, "turn_start_allies_status", status, sizeof(status)) && status[0] &&
        ReadTacticsPosition(FindCharacterTacticsObject(character), &at)) {
        int stacks = StandPowerSum(character, "turn_start_allies_stacks");
        void* around[8] = {};
        const int n = StandUnitsAround(character, at, character, around, 8);
        for (int i = 0; i < n; ++i) {
            if (StandAllyUp(character, around[i])) {
                DispatchStatusThroughChain(around[i], status, stacks < 1 ? 1 : stacks, character);
            }
        }
    }
}

struct StandFollowUp {
    void* owner;
    std::uint64_t owner_generation;
    void* target;
    std::uint64_t target_generation;
    int damage;
};
constexpr int kMaxStandFollowUps = 8;
StandFollowUp g_stand_follow_ups[kMaxStandFollowUps] = {};
int g_stand_follow_up_next = 0;
void* g_stand_follow_up_last = nullptr;
ULONGLONG g_stand_follow_up_until = 0;

void RunStandFollowUp(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandFollowUps)) {
        return;
    }
    StandFollowUp& f = g_stand_follow_ups[payload];
    int health = 0;
    if (f.owner && StandOrderUnitLive(f.owner, f.owner_generation) &&
        StandOrderUnitLive(f.target, f.target_generation) && ReadAt(f.target, kCharacterCurrentHealthOffset, &health) &&
        health > 0) {
        int dir_x = 0, dir_y = 0;
        StandStrikeDirection(f.owner, f.target, &dir_x, &dir_y);
        StandOverlayStrike(f.owner, f.target, dir_x, dir_y);
        DealStandHit(f.target, f.owner, f.damage, 0, dir_x, dir_y);
    }
    f = {};
}

void StandMarkFollowUp(void* victim, const void* damage_instance) {
    if (g_stand_overlay_rule_count <= 0 || !StandRealHit(victim, damage_instance)) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim || FindStandOverlay(attacker)) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (attacker == g_stand_follow_up_last && now < g_stand_follow_up_until) {
        return;
    }
    for (const StandOrder& o : g_stand_orders) {
        if (!o.used || o.target != victim || !StandOrderUnitLive(o.owner, o.owner_generation) ||
            !StandUnitIsFoe(o.owner, victim) || !StandAllyUp(o.owner, attacker)) {
            continue;
        }
        const int damage = StandPowerSum(o.owner, "mark_follow_up");
        if (damage <= 0) {
            continue;
        }
        g_stand_follow_up_last = attacker;
        g_stand_follow_up_until = now + kStandReactWindowMs;
        const int slot = g_stand_follow_up_next;
        g_stand_follow_up_next = (slot + 1) % kMaxStandFollowUps;
        StandFollowUp& f = g_stand_follow_ups[slot];
        f = {};
        f.owner = o.owner;
        f.owner_generation = o.owner_generation;
        f.target = victim;
        f.damage = damage;
        if (!ReadCharacterGeneration(victim, &f.target_generation) ||
            !QueueGameCallback(victim, &RunStandFollowUp, static_cast<std::uintptr_t>(slot))) {
            f = {};
        }
        return;
    }
}

struct StandHop {
    void* unit;
    std::uint64_t generation;
    int dir_x, dir_y;
};
constexpr int kMaxStandHops = 4;
StandHop g_stand_hops[kMaxStandHops] = {};
int g_stand_hop_next = 0;
StandReactUse g_stand_hop_uses[kMaxStandReactUses] = {};
int g_stand_hop_use_next = 0;

void RunStandHop(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandHops)) {
        return;
    }
    StandHop& h = g_stand_hops[payload];
    void* object = h.unit && CharacterGenerationIs(h.unit, h.generation) ? FindCharacterTacticsObject(h.unit) : nullptr;
    BoardPosition at;
    int width = 0, height = 0, health = 0;
    if (object && ReadTacticsPosition(object, &at) && ReadTacticsGridSize(h.unit, &width, &height) &&
        ReadAt(h.unit, kCharacterCurrentHealthOffset, &health) && health > 0) {
        const BoardPosition to = {at.x + h.dir_x, at.y + h.dir_y};
        if (to.x >= 0 && to.y >= 0 && to.x < width && to.y < height && !FindBlockerAtPosition(h.unit, to)) {
            MoveWithMirrorSlide(object, to);
        }
    }
    h = {};
}

void StandHitHopAway(void* victim, const void* damage_instance) {
    if (g_stand_overlay_rule_count <= 0 || !StandRealHit(victim, damage_instance) || !FindStandOverlay(victim)) {
        return;
    }
    const int per_round = StandPowerSum(victim, "hit_hop_away");
    void* attacker = per_round > 0 ? DamageInstanceAttacker(damage_instance) : nullptr;
    BoardPosition at, from;
    int health = 0;
    if (!attacker || attacker == victim || !StandUnitIsFoe(victim, attacker) ||
        !ReadTacticsPosition(FindCharacterTacticsObject(victim), &at) ||
        !ReadTacticsPosition(FindCharacterTacticsObject(attacker), &from) ||
        !ReadAt(victim, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    const int dx = at.x - from.x, dy = at.y - from.y;
    if (dx < -1 || dx > 1 || dy < -1 || dy > 1 || (!dx && !dy)) {
        return;
    }
    StandReactUse* use = nullptr;
    void* battle = ReadBattleKey(victim);
    for (StandReactUse& u : g_stand_hop_uses) {
        if (u.unit == victim && u.battle == battle) use = &u;
    }
    if (!use) {
        use = &g_stand_hop_uses[g_stand_hop_use_next];
        g_stand_hop_use_next = (g_stand_hop_use_next + 1) % kMaxStandReactUses;
        *use = {victim, battle, -1, 0, nullptr, 0};
    }
    const ULONGLONG now = GetTickCount64();
    if (use->attacker == attacker && now < use->until) {
        return;
    }
    const int round = BattleRound(victim);
    if (round != use->round) {
        use->round = round;
        use->used = 0;
    }
    if (use->used >= per_round) {
        return;
    }
    ++use->used;
    use->attacker = attacker;
    use->until = now + kStandReactWindowMs;
    const int slot = g_stand_hop_next;
    g_stand_hop_next = (slot + 1) % kMaxStandHops;
    StandHop& h = g_stand_hops[slot];
    h = {victim, 0, dx, dy};
    if (!ReadCharacterGeneration(victim, &h.generation) ||
        !QueueGameCallback(victim, &RunStandHop, static_cast<std::uintptr_t>(slot))) {
        h = {};
    }
}

struct StandMarkJumpPending {
    int order;
    void* target;
    std::uint64_t target_generation;
};
constexpr int kMaxStandMarkJumps = 8;
StandMarkJumpPending g_stand_mark_jumps[kMaxStandMarkJumps] = {};
int g_stand_mark_jump_next = 0;

void RunStandMarkJump(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandMarkJumps)) {
        return;
    }
    StandMarkJumpPending& j = g_stand_mark_jumps[payload];
    if (j.order >= 0 && j.order < kMaxStandOrders) {
        StandOrder& o = g_stand_orders[j.order];
        if (o.used && o.target == j.target && o.target_generation == j.target_generation &&
            StandOrderUnitLive(o.owner, o.owner_generation) && StandOrderUnitLive(o.target, o.target_generation)) {
            if (o.status[0] && !DispatchStatusThroughChain(o.target, o.status, 1, o.owner)) {
                o.status[0] = 0;
            }
            ApplyStandMarkStatuses(o.owner, o.target, true);
            AddStandCounters(o.owner, o.target);
        }
    }
    j = {};
}

void StandMarkJump(void* character) {
    if (g_stand_overlay_rule_count <= 0 || !character) {
        return;
    }
    BoardPosition at;
    if (!ReadTacticsPosition(FindCharacterTacticsObject(character), &at)) {
        return;
    }
    for (int i = 0; i < kMaxStandOrders; ++i) {
        StandOrder& o = g_stand_orders[i];
        if (!o.used || o.target != character || !StandOrderUnitLive(o.owner, o.owner_generation) ||
            !StandUnitIsFoe(o.owner, character) || StandPowerSum(o.owner, "mark_jump") <= 0) {
            continue;
        }
        constexpr int kMaxUnits = 256;
        static void* units[kMaxUnits];
        const int count = CollectBoardUnits(o.owner, units, kMaxUnits);
        void* nearest = nullptr;
        int best = 0x7FFFFFFF;
        for (int k = 0; k < count; ++k) {
            void* u = units[k];
            BoardPosition p;
            int health = 0;
            const unsigned char* inanimate = static_cast<const unsigned char*>(u) + kCharacterBounceExcludedOffset;
            if (u == character || !StandUnitIsFoe(o.owner, u) || !ReadAt(u, kCharacterCurrentHealthOffset, &health) ||
                health <= 0 || (IsReadableAddress(inanimate, 1) && *inanimate != 0) ||
                !ReadTacticsPosition(FindCharacterTacticsObject(u), &p)) {
                continue;
            }
            bool has = false;
            for (const StandOrder& w : g_stand_orders) has = has || (w.used && w.owner == o.owner && w.target == u);
            const int d = (p.x - at.x) * (p.x - at.x) + (p.y - at.y) * (p.y - at.y);
            if (!has && d < best) {
                best = d;
                nearest = u;
            }
        }
        std::uint64_t generation = 0;
        if (!nearest || !ReadCharacterGeneration(nearest, &generation)) {
            continue;
        }
        o.target = nearest;
        o.target_generation = generation;
        o.struck_once = false;
        o.struck_turn = 0;
        const int slot = g_stand_mark_jump_next;
        g_stand_mark_jump_next = (slot + 1) % kMaxStandMarkJumps;
        g_stand_mark_jumps[slot] = {i, nearest, generation};
        if (!QueueGameCallback(o.owner, &RunStandMarkJump, static_cast<std::uintptr_t>(slot))) {
            RunStandMarkJump(static_cast<std::uintptr_t>(slot));
        }
    }
}
