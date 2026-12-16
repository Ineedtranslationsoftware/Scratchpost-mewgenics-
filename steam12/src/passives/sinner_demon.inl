constexpr int kCatDataLevelOffset = 0xC30;
constexpr int kMaxSinnerOwners = 8;
constexpr int kMaxSinnerDemons = 64;

struct SinnerDemonOwner {
    void* sinner;
    std::uint64_t generation;
    void* battle;
    void* cast_node;
    void* injury_node;
    char tag[32];
    int health;
    int casts_left;
    int demon_count;
    void* demons[kMaxSinnerDemons];
    std::uint64_t demon_generation[kMaxSinnerDemons];
    bool catch_pending;
};
SinnerDemonOwner g_sinner_owners[kMaxSinnerOwners] = {};
int g_sinner_owner_next = 0;
volatile LONG g_sinner_demon_logs = 0;

void SinnerDemonLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_sinner_demon_logs) <= 32) {
        Log(kOwner, text);
    }
}

bool SinnerOwnerLive(const SinnerDemonOwner& o) {
    return o.sinner && CharacterGenerationIs(o.sinner, o.generation) && ReadBattleKey(o.sinner) == o.battle;
}

int SinnerOwnerIndex(void* sinner, bool make) {
    void* battle = ReadBattleKey(sinner);
    for (int i = 0; i < kMaxSinnerOwners; ++i) {
        SinnerDemonOwner& o = g_sinner_owners[i];
        if (o.sinner == sinner && o.battle == battle && SinnerOwnerLive(o)) {
            return i;
        }
    }
    if (!make) {
        return -1;
    }
    int slot = -1;
    for (int i = 0; i < kMaxSinnerOwners && slot < 0; ++i) {
        if (!SinnerOwnerLive(g_sinner_owners[i])) {
            slot = i;
        }
    }
    if (slot < 0) {
        slot = g_sinner_owner_next;
        g_sinner_owner_next = (slot + 1) % kMaxSinnerOwners;
    }
    SinnerDemonOwner& o = g_sinner_owners[slot];
    o = {};
    o.sinner = sinner;
    o.battle = battle;
    if (!ReadCharacterGeneration(sinner, &o.generation)) {
        o = {};
        return -1;
    }
    o.casts_left = -1;
    return slot;
}

bool SinnerUnitIsDemon(void* unit) {
    if (!unit) {
        return false;
    }
    for (const SinnerDemonOwner& o : g_sinner_owners) {
        if (!SinnerOwnerLive(o)) {
            continue;
        }
        for (int d = 0; d < o.demon_count; ++d) {
            if (o.demons[d] == unit && CharacterGenerationIs(unit, o.demon_generation[d])) {
                return true;
            }
        }
        if (o.tag[0] && o.sinner != unit && ReadBattleKey(unit) == o.battle && CharacterHasStrictTag(unit, o.tag)) {
            return true;
        }
    }
    return false;
}

bool SinnerUnitIsLinkedDemon(void* unit) {
    for (const SinnerDemonOwner& o : g_sinner_owners) {
        if (!SinnerOwnerLive(o)) {
            continue;
        }
        for (int d = 0; d < o.demon_count; ++d) {
            if (o.demons[d] == unit && CharacterGenerationIs(unit, o.demon_generation[d])) {
                return true;
            }
        }
    }
    return false;
}

void SinApplyBattle(void* unit);

constexpr std::uint32_t kFactionIsEnemyRva = 0x2F6990;

int SinnerSideIsEnemy(int a, int b) {
    static const unsigned char kPrologue[] = {0x66, 0x85, 0xD2, 0x78, 0x2B, 0x66, 0x45, 0x85, 0xC0};
    const unsigned char* fn = reinterpret_cast<const unsigned char*>(g_game_base + kFactionIsEnemyRva);
    if (!g_game_base || !IsReadableAddress(fn, sizeof(kPrologue))) {
        return -1;
    }
    for (std::size_t i = 0; i < sizeof(kPrologue); ++i) {
        if (fn[i] != kPrologue[i]) {
            return -1;
        }
    }
    using Fn = bool(__fastcall*)(void*, short, short);
    return reinterpret_cast<Fn>(g_game_base + kFactionIsEnemyRva)(nullptr, static_cast<short>(a),
                                                                   static_cast<short>(b)) ? 1 : 0;
}

void SinnerDemonLogSide(void* demon) {
    static bool logged = false;
    const char* at = static_cast<const char*>(demon) + kCharacterFactionOffset;
    if (logged || !IsReadableAddress(at, sizeof(int))) {
        return;
    }
    logged = true;
    const int side = *reinterpret_cast<const int*>(at);
    char text[192];
    wsprintfA(text, "sinner_demon: demon side %d, game says enemy: demon to cats %d, cats to demon %d, "
                    "demon to enemies %d, enemies to demon %d",
              side, SinnerSideIsEnemy(side, 1), SinnerSideIsEnemy(1, side), SinnerSideIsEnemy(side, 2),
              SinnerSideIsEnemy(2, side));
    SinnerDemonLog(text);
}

int SinnerDemonsOf(void* sinner, void** out, int max) {
    int n = 0;
    for (const SinnerDemonOwner& o : g_sinner_owners) {
        if (o.sinner != sinner || !SinnerOwnerLive(o)) {
            continue;
        }
        for (int d = 0; d < o.demon_count && n < max; ++d) {
            if (CharacterGenerationIs(o.demons[d], o.demon_generation[d]) && !UnitIsDead(o.demons[d])) {
                out[n++] = o.demons[d];
            }
        }
    }
    return n;
}

void RunSinnerDemonAfterCast(std::uintptr_t payload) {
    SinnerDemonOwner& o = g_sinner_owners[payload % kMaxSinnerOwners];
    if (!SinnerOwnerLive(o)) {
        return;
    }
    constexpr int kMaxUnits = 192;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(o.sinner, units, kMaxUnits);
    for (int i = 0; i < n && o.demon_count < kMaxSinnerDemons; ++i) {
        void* u = units[i];
        if (!u || u == o.sinner || UnitIsDead(u) || SinnerUnitIsLinkedDemon(u) || !CharacterHasStrictTag(u, o.tag)) {
            continue;
        }
        std::uint64_t generation = 0;
        if (!ReadCharacterGeneration(u, &generation)) {
            continue;
        }
        o.demons[o.demon_count] = u;
        o.demon_generation[o.demon_count] = generation;
        ++o.demon_count;
        if (o.health > 0) {
            WriteMaxHealth(u, o.health);
            char* at = static_cast<char*>(u) + kCharacterCurrentHealthOffset;
            if (IsWritableAddress(at, sizeof(int))) {
                *reinterpret_cast<int*>(at) = o.health;
            }
        }
        char joined[96];
        wsprintfA(joined, "sinner_demon: a demon joined its Sinner, health %d/%d", ReadCurrentHealth(u),
                  ReadMaxHealth(u));
        SinnerDemonLog(joined);
        SinnerDemonLogSide(u);
    }
    if (o.casts_left > 0 && o.cast_node) {
        --o.casts_left;
        DispatchEffectNode(o.sinner, "ForceUseAbility", o.cast_node);
        return;
    }
    SinApplyBattle(o.sinner);
}

void SinnerDemonTurnBegin(void* unit) {
    if (!unit || !SinnerUnitIsLinkedDemon(unit)) {
        return;
    }
    const int max_health = ReadMaxHealth(unit);
    const int health = ReadCurrentHealth(unit);
    static bool logged = false;
    if (!logged) {
        logged = true;
        char text[96];
        wsprintfA(text, "sinner_demon: demon turn, health %d/%d", health, max_health);
        SinnerDemonLog(text);
    }
    if (max_health > 0 && health > 0 && health < max_health) {
        WriteCurrentHealth(unit, max_health);
    }
    const int bonus_moves = ReadStatusStacks(unit, "MoveQuivered");
    if (bonus_moves > 0) {
        DispatchStatusThroughChain(unit, "MoveQuivered", -bonus_moves, unit);
    }
}

void SinnerDemonOnTrigger(void* ability, void* caster) {
    if (!ability || !caster || !AbilityKeywords(ability)->demon_tag[0] || !ReadBattleKey(caster)) {
        return;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (SinnerUnitIsLinkedDemon(caster) || CharacterHasStrictTag(caster, k->demon_tag)) {
        return;
    }
    const int index = SinnerOwnerIndex(caster, true);
    if (index < 0) {
        return;
    }
    SinnerDemonOwner& o = g_sinner_owners[index];
    if (o.casts_left < 0) {
        lstrcpynA(o.tag, k->demon_tag, sizeof(o.tag));
        o.health = k->demon_health;
        const void* gon = IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))
                              ? *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28)
                              : nullptr;
        o.cast_node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
        o.injury_node = REAT::Care::DemonNode(gon);
        if (GonNodeType(o.cast_node) == 0) {
            o.cast_node = nullptr;
        }
        if (GonNodeType(o.injury_node) == 0) {
            o.injury_node = nullptr;
        }
        int level = 0;
        const char* cat = static_cast<const char*>(ShieldUnitCatData(caster));
        if (cat && IsReadableAddress(cat + kCatDataLevelOffset, sizeof(int))) {
            level = *reinterpret_cast<const int*>(cat + kCatDataLevelOffset);
        }
        o.casts_left = REAT::Care::ExtraCasts(level, k->demon_per_levels);
        char text[96];
        wsprintfA(text, "sinner_demon: level %d, %d more demon(s) to come", level, o.casts_left);
        SinnerDemonLog(text);
    }
    if (!QueueGameCallback(caster, &RunSinnerDemonAfterCast, static_cast<std::uintptr_t>(index))) {
        RunSinnerDemonAfterCast(static_cast<std::uintptr_t>(index));
    }
}

void RunSinnerDemonCatch(std::uintptr_t payload) {
    SinnerDemonOwner& o = g_sinner_owners[payload % kMaxSinnerOwners];
    o.catch_pending = false;
    if (!SinnerOwnerLive(o) || UnitIsDead(o.sinner) || !FollowUpCharacterAlive(o.sinner)) {
        return;
    }
    if (o.injury_node) {
        DispatchEffectNode(o.sinner, "SpecificInjury", o.injury_node);
    }
    DispatchVanillaEffect(o.sinner, "Die", 1, o.sinner);
    SinnerDemonLog("sinner_demon: a demon reached its Sinner (injury + downed)");
}

int SinnerDemonCatchWatch(void* character, const void* damage_instance) {
    if (!character || !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return -1;
    }
    void* attacker = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(damage_instance) + 0x10);
    if (!attacker) {
        attacker = DamageInstanceAttacker(damage_instance);
    }
    if (!attacker || attacker == character) {
        return -1;
    }
    for (int i = 0; i < kMaxSinnerOwners; ++i) {
        SinnerDemonOwner& o = g_sinner_owners[i];
        if (o.sinner != character || o.catch_pending || !SinnerOwnerLive(o)) {
            continue;
        }
        for (int d = 0; d < o.demon_count; ++d) {
            if (o.demons[d] == attacker && CharacterGenerationIs(attacker, o.demon_generation[d])) {
                return i;
            }
        }
        if (o.tag[0] && !SinnerUnitIsLinkedDemon(attacker) && ReadBattleKey(attacker) == o.battle &&
            CharacterHasStrictTag(attacker, o.tag)) {
            return i;
        }
    }
    return -1;
}

void SinnerDemonCatchAfter(int index) {
    if (index < 0 || index >= kMaxSinnerOwners) {
        return;
    }
    SinnerDemonOwner& o = g_sinner_owners[index];
    o.catch_pending = true;
    if (!QueueGameCallback(o.sinner, &RunSinnerDemonCatch, static_cast<std::uintptr_t>(index))) {
        RunSinnerDemonCatch(static_cast<std::uintptr_t>(index));
    }
}
