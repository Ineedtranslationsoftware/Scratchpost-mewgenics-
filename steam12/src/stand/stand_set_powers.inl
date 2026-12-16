volatile LONG g_logged_stand_set_cast = 0;
volatile LONG g_logged_stand_set_missing = 0;

bool StandCastHelper(void* owner, const char* key, char* object_out, int object_cap) {
    char id[kIdBufSize] = {};
    if (!StandPowerText(owner, key, id, sizeof(id)) || !id[0]) {
        return false;
    }
    const void* gon = AbilityDefinitionGon(id);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) == 0) {
        LogOnce(&g_logged_stand_set_missing, kOwner,
                "stand powers: a cast ability is missing or has no self_force field");
        return false;
    }
    if (object_out && object_cap > 0) {
        object_out[0] = 0;
        const void* spawn = GonFieldNode(gon, "spawn");
        if (GonNodeType(spawn) == 3) {
            ReadGonFieldString(spawn, "object", object_out, object_cap);
        }
        return true;
    }
    DispatchEffectNode(owner, "ForceUseAbility", node);
    LogOnce(&g_logged_stand_set_cast, kOwner, "stand powers: the owner cast a piece's ability");
    return true;
}

void StandCastNode(void* owner, const char* key) {
    char id[kIdBufSize] = {};
    if (!StandPowerText(owner, key, id, sizeof(id)) || !id[0]) {
        return;
    }
    const void* gon = AbilityDefinitionGon(id);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) != 0) {
        DispatchEffectNode(owner, "ForceUseAbility", node);
    }
}

struct StandKillCastPending {
    void* owner;
    std::uint64_t generation;
};
constexpr int kMaxStandKillCasts = 4;
StandKillCastPending g_stand_kill_casts[kMaxStandKillCasts] = {};
int g_stand_kill_cast_next = 0;

void RunStandKillCast(std::uintptr_t payload) {
    StandKillCastPending p = g_stand_kill_casts[payload % kMaxStandKillCasts];
    g_stand_kill_casts[payload % kMaxStandKillCasts] = {};
    int health = 0;
    if (p.owner && StandOrderUnitLive(p.owner, p.generation) &&
        ReadAt(p.owner, kCharacterCurrentHealthOffset, &health) && health > 0) {
        StandCastHelper(p.owner, "kill_cast", nullptr, 0);
    }
}

void StandKillCast(void* owner) {
    char id[kIdBufSize] = {};
    if (!StandPowerText(owner, "kill_cast", id, sizeof(id)) || !id[0]) {
        return;
    }
    const int slot = g_stand_kill_cast_next;
    g_stand_kill_cast_next = (slot + 1) % kMaxStandKillCasts;
    StandKillCastPending& p = g_stand_kill_casts[slot];
    p = {};
    p.owner = owner;
    if (!ReadCharacterGeneration(owner, &p.generation) ||
        !QueueGameCallback(owner, &RunStandKillCast, static_cast<std::uintptr_t>(slot))) {
        p = {};
    }
}

void StandSpawnAround(void* owner, const BoardPosition& at) {
    char object[kIdBufSize] = {};
    int width = 0, height = 0, health = 0;
    if (!StandCastHelper(owner, "strike_spawn_around", object, sizeof(object)) || !object[0] ||
        !ReadTacticsGridSize(owner, &width, &height) ||
        !ReadAt(owner, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    const int steps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const int* step : steps) {
        const BoardPosition p = {at.x + step[0], at.y + step[1]};
        if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) {
            continue;
        }
        void* there = FindCharacterAtPosition(owner, p);
        if (there && UnitIsNamed(there, object)) {
            continue;
        }
        ArmFixedSpawn(owner, object, p, true);
        StandCastNode(owner, "strike_spawn_around");
    }
}

void StandSpawnBehind(void* owner, void* target, int dir_x, int dir_y) {
    char object[kIdBufSize] = {};
    int width = 0, height = 0, health = 0;
    BoardPosition at;
    if ((!dir_x && !dir_y) || !StandUnitIsFoe(owner, target) ||
        !StandCastHelper(owner, "strike_spawn_behind", object, sizeof(object)) || !object[0] ||
        !ReadTacticsGridSize(owner, &width, &height) ||
        !ReadTacticsPosition(FindCharacterTacticsObject(target), &at) ||
        !ReadAt(owner, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    const BoardPosition p = {at.x + dir_x, at.y + dir_y};
    if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height || FindBlockerAtPosition(owner, p)) {
        return;
    }
    ArmFixedSpawn(owner, object, p, false);
    StandCastNode(owner, "strike_spawn_behind");
}

bool g_stand_echo_status_running = false;

void StandEchoToStatus(void* owner, void* target, int dealt) {
    char status[kIdBufSize] = {};
    if (dealt <= 0 || g_stand_echo_status_running ||
        !StandPowerText(owner, "strike_echo_status", status, sizeof(status)) || !status[0]) {
        return;
    }
    constexpr int kMaxUnits = 128;
    void* units[kMaxUnits] = {};
    const int n = CollectBoardUnits(owner, units, kMaxUnits);
    g_stand_echo_status_running = true;
    for (int i = 0; i < n; ++i) {
        void* u = units[i];
        int health = 0, stacks = 0;
        if (!u || u == target || u == owner || !StandUnitIsFoe(owner, u) ||
            !ReadAt(u, kCharacterCurrentHealthOffset, &health) || health <= 0 ||
            !ReadLiveStatusStacksByName(u, status, &stacks) || stacks <= 0) {
            continue;
        }
        DealReflectedDamage(u, owner, dealt);
    }
    g_stand_echo_status_running = false;
}

struct StandTickWatch {
    bool on;
    int health;
};

StandTickWatch StandTickHealBefore(void* victim, const void* damage_instance) {
    StandTickWatch watch = {};
    if (!victim || !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return watch;
    }
    const char* inst = static_cast<const char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(inst + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(inst + kDamageInstanceAmountOffset);
    if (type != 5 || amount <= 0) {
        return watch;
    }
    const std::uint32_t elements = *reinterpret_cast<const std::uint32_t*>(inst + kDamageInstanceElementsOffset);
    for (const StandOverlay& s : g_stand_overlays) {
        char status[kIdBufSize] = {};
        int stacks = 0;
        if (!s.owner || !s.renderer || s.twin || s.owner == victim || !StandUnitIsFoe(s.owner, victim) ||
            StandPowerSum(s.owner, "tick_heal_percent") <= 0 ||
            !StandPowerText(s.owner, "tick_heal_status", status, sizeof(status)) || !status[0] ||
            !ReadLiveStatusStacksByName(victim, status, &stacks) || stacks <= 0) {
            continue;
        }
        const int bit = ElementBitFromText(status);
        if (amount == stacks || (bit >= 0 && (elements & (1u << bit)))) {
            watch.on = ReadAt(victim, kCharacterCurrentHealthOffset, &watch.health) && watch.health > 0;
            return watch;
        }
    }
    return watch;
}

void StandTickHealAfter(void* victim, const StandTickWatch& watch) {
    int after = 0;
    if (!watch.on || !ReadAt(victim, kCharacterCurrentHealthOffset, &after) || after >= watch.health) {
        return;
    }
    const int lost = watch.health - (after < 0 ? 0 : after);
    for (const StandOverlay& s : g_stand_overlays) {
        int owner_health = 0;
        const int percent = s.owner && s.renderer && !s.twin && s.owner != victim && StandUnitIsFoe(s.owner, victim)
                                ? StandPowerSum(s.owner, "tick_heal_percent") : 0;
        if (percent <= 0 || !ReadAt(s.owner, kCharacterCurrentHealthOffset, &owner_health) || owner_health <= 0) {
            continue;
        }
        int heal = lost * percent / 100;
        if (heal < 1) heal = 1;
        DispatchVanillaEffect(s.owner, "HealthGain", heal, s.owner);
    }
}

bool g_stand_ring_running = false;

void StandRingHit(void* owner, void* target, const BoardPosition& at, int damage) {
    const int percent = StandPowerSum(owner, "strike_ring_percent");
    if (percent <= 0 || damage <= 0 || g_stand_ring_running) {
        return;
    }
    int ring_damage = (damage * percent + 99) / 100;
    if (ring_damage < 1) ring_damage = 1;
    const int push = StandPowerSum(owner, "strike_ring_knockback");
    void* around[8] = {};
    const int n = StandUnitsAround(owner, at, target, around, 8);
    g_stand_ring_running = true;
    for (int i = 0; i < n; ++i) {
        void* u = around[i];
        BoardPosition p;
        int health = 0;
        if (!u || u == owner || !ReadAt(u, kCharacterCurrentHealthOffset, &health) || health <= 0 ||
            !ReadTacticsPosition(FindCharacterTacticsObject(u), &p)) {
            continue;
        }
        const int dx = p.x > at.x ? 1 : p.x < at.x ? -1 : 0;
        const int dy = p.y > at.y ? 1 : p.y < at.y ? -1 : 0;
        DealStandHit(u, owner, ring_damage, push, dx, dy);
    }
    g_stand_ring_running = false;
}

struct StandKnockFollow {
    void* owner;
    std::uint64_t owner_generation;
    void* target;
    std::uint64_t target_generation;
};
struct StandKnockCount {
    void* owner;
    unsigned turn;
    int count;
};
constexpr int kMaxStandKnockFollows = 8;
StandKnockFollow g_stand_knock_follows[kMaxStandKnockFollows] = {};
int g_stand_knock_follow_next = 0;
StandKnockCount g_stand_knock_counts[kMaxStandOverlays] = {};
volatile LONG g_logged_stand_knock_follow = 0;

void RunStandKnockFollow(std::uintptr_t payload) {
    const StandKnockFollow f = g_stand_knock_follows[payload % kMaxStandKnockFollows];
    g_stand_knock_follows[payload % kMaxStandKnockFollows] = {};
    int health = 0, owner_health = 0;
    if (!f.owner || !StandOrderUnitLive(f.owner, f.owner_generation) ||
        !StandOrderUnitLive(f.target, f.target_generation) ||
        !ReadAt(f.owner, kCharacterCurrentHealthOffset, &owner_health) || owner_health <= 0 ||
        !ReadAt(f.target, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    int damage = StandCommandDamage(f.owner) * StandPowerSum(f.owner, "knockback_strike_percent") / 100;
    if (damage < 1) damage = 1;
    int dir_x = 0, dir_y = 0;
    StandStrikeDirection(f.owner, f.target, &dir_x, &dir_y);
    if (StandPowerSum(f.owner, "strike_reverse") > 0) {
        dir_x = -dir_x;
        dir_y = -dir_y;
    }
    char animation[kIdBufSize] = "attack";
    StandPowerText(f.owner, "strike_animation", animation, sizeof(animation));
    StandOverlayStrike(f.owner, f.target, dir_x, dir_y, false, animation);
    RunStandStrikeHit(f.owner, f.target, damage, StandPowerSum(f.owner, "strike_knockback"), dir_x, dir_y);
    LogOnce(&g_logged_stand_knock_follow, kOwner, "stand powers: a knocked back foe got a follow-up hit");
}

void StandKnockbackFollow(void* victim, const void* damage_instance) {
    if (!victim || !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return;
    }
    const unsigned char* inst = static_cast<const unsigned char*>(damage_instance);
    const int push = *reinterpret_cast<const int*>(inst + kDamageInstanceKnockbackOffset);
    const int* dir = reinterpret_cast<const int*>(inst + kDamageInstanceDirectionOffset);
    int health = 0;
    if (push <= 0 || (!dir[0] && !dir[1]) || (inst[0x5A] & 0x40) ||
        !ReadAt(victim, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return;
    }
    for (const StandOverlay& s : g_stand_overlays) {
        if (!s.owner || !s.renderer || s.twin || s.owner == victim || !StandUnitIsFoe(s.owner, victim) ||
            StandPowerSum(s.owner, "knockback_strike_percent") <= 0) {
            continue;
        }
        int cap = StandPowerSum(s.owner, "knockback_strike_cap");
        if (cap <= 0) cap = 1;
        StandKnockCount* count = nullptr;
        for (StandKnockCount& c : g_stand_knock_counts) {
            if (c.owner == s.owner) count = &c;
        }
        for (StandKnockCount& c : g_stand_knock_counts) {
            if (!count && (!c.owner || c.turn != static_cast<unsigned>(g_turn_number))) count = &c;
        }
        if (!count) {
            continue;
        }
        const unsigned turn = g_turn_number;
        if (count->owner != s.owner || count->turn != turn) {
            count->owner = s.owner;
            count->turn = turn;
            count->count = 0;
        }
        if (count->count >= cap) {
            continue;
        }
        const int slot = g_stand_knock_follow_next;
        g_stand_knock_follow_next = (slot + 1) % kMaxStandKnockFollows;
        StandKnockFollow& f = g_stand_knock_follows[slot];
        f = {};
        f.owner = s.owner;
        f.target = victim;
        if (!ReadCharacterGeneration(s.owner, &f.owner_generation) ||
            !ReadCharacterGeneration(victim, &f.target_generation) ||
            !QueueGameCallback(s.owner, &RunStandKnockFollow, static_cast<std::uintptr_t>(slot))) {
            f = {};
            continue;
        }
        ++count->count;
    }
}

void StandCommandArea(void* owner, const void* ability, const BoardPosition& tile, void* commanded) {
    const int reach = StandPowerSum(owner, "command_area");
    int width = 0, height = 0;
    if (reach <= 0 || !ReadTacticsGridSize(owner, &width, &height)) {
        return;
    }
    for (int dy = -reach; dy <= reach; ++dy) {
        for (int dx = -reach; dx <= reach; ++dx) {
            const BoardPosition p = {tile.x + dx, tile.y + dy};
            if ((!dx && !dy) || p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) {
                continue;
            }
            void* unit = FindCharacterAtPosition(owner, p);
            int health = 0;
            const unsigned char* inanimate = static_cast<const unsigned char*>(unit) + kCharacterBounceExcludedOffset;
            if (!unit || unit == owner || unit == commanded || !StandUnitIsFoe(owner, unit) ||
                !ReadAt(unit, kCharacterCurrentHealthOffset, &health) || health <= 0 ||
                (IsReadableAddress(inanimate, 1) && *inanimate != 0)) {
                continue;
            }
            bool has_order = false;
            for (const StandOrder& o : g_stand_orders) {
                has_order = has_order || (o.used && o.owner == owner && o.target == unit && o.ability == ability);
            }
            if (!has_order) {
                ArmStandOrderOn(owner, ability, unit);
            }
        }
    }
}

struct StandCommandRevivePending {
    void* owner;
    std::uint64_t owner_generation;
    void* body;
    std::uint64_t body_generation;
};
constexpr int kMaxStandCommandRevives = 4;
StandCommandRevivePending g_stand_command_revives[kMaxStandCommandRevives] = {};
int g_stand_command_revive_next = 0;
volatile LONG g_logged_stand_command_revive = 0;

bool StandReviveTarget(void* owner, void* unit) {
    int health = 1;
    return owner && unit && unit != owner && StandPowerSum(owner, "revive_ally") > 0 &&
           !StandUnitIsFoe(owner, unit) && ReadAt(unit, kCharacterCurrentHealthOffset, &health) && health <= 0;
}

void RunStandRevive(std::uintptr_t payload) {
    const StandCommandRevivePending r = g_stand_command_revives[payload % kMaxStandCommandRevives];
    g_stand_command_revives[payload % kMaxStandCommandRevives] = {};
    int owner_health = 0, body_health = 1;
    if (!r.owner || !StandOrderUnitLive(r.owner, r.owner_generation) ||
        !StandOrderUnitLive(r.body, r.body_generation) ||
        !ReadAt(r.owner, kCharacterCurrentHealthOffset, &owner_health) || owner_health < 2 ||
        !ReadAt(r.body, kCharacterCurrentHealthOffset, &body_health) || body_health > 0) {
        return;
    }
    const int give = owner_health / 2;
    StandOverlayStrike(r.owner, r.body, 0, 0, false, "attack");
    DispatchVanillaEffect(r.body, "Revive", give, r.owner);
    int now = 0;
    if (ReadAt(r.body, kCharacterCurrentHealthOffset, &now) && now > 0) {
        DispatchVanillaEffect(r.owner, "HealthGain", -give, r.owner);
        LogOnce(&g_logged_stand_command_revive, kOwner, "stand powers: a downed ally was revived with the owner's health");
    }
}

bool StandCommandRevive(void* owner, void* target) {
    if (!StandReviveTarget(owner, target)) {
        return false;
    }
    const int slot = g_stand_command_revive_next;
    g_stand_command_revive_next = (slot + 1) % kMaxStandCommandRevives;
    StandCommandRevivePending& r = g_stand_command_revives[slot];
    r = {};
    r.owner = owner;
    r.body = target;
    if (!ReadCharacterGeneration(owner, &r.owner_generation) || !ReadCharacterGeneration(target, &r.body_generation) ||
        !QueueGameCallback(owner, &RunStandRevive, static_cast<std::uintptr_t>(slot))) {
        r = {};
    }
    return true;
}
