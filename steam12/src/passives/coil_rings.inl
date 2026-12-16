volatile LONG g_coil_rings_logs = 0;
volatile LONG g_logged_coil_rings_owner_hit = 0;
bool g_coil_rings_any = false;

void SetupCoilRings() {
    g_coil_rings_any = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        g_coil_rings_any = g_coil_rings_any || TextEquals(g_gimmick_rules[i].type, "coil_rings");
    }
}

int CoilRingsRule(void* character) {
    if (!g_coil_rings_any || !character) {
        return -1;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "coil_rings") && rule.passive[0] &&
            UnitHasRingTag(character, rule.passive)) {
            return i;
        }
    }
    return -1;
}

struct CoilSegment {
    void* unit;
    int ring;
};
constexpr int kMaxCoilSegments = 128;

struct CoilRingsRetreating {
    void* battle;
    int ring;
    char tag[48];
};
CoilRingsRetreating g_coil_rings_retreating = {nullptr, -1, {}};

int CollectCoilSegments(void* reference, const char* tag, CoilSegment* out, int capacity,
                        int* innermost) {
    const CoilRingsRetreating& gone = g_coil_rings_retreating;
    const bool skip_ring = gone.ring >= 0 && gone.battle == ReadBattleKey(reference) &&
                           TextEquals(gone.tag, tag);
    int w = 0;
    int h = 0;
    *innermost = -1;
    if (!ReadTacticsGridSize(reference, &w, &h) || w <= 0 || h <= 0 || w > 64 || h > 64) {
        return 0;
    }
    int count = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            void* unit = nullptr;
            void* object = nullptr;
            if (!BoardRingTileUnit(reference, BoardPosition{x, y}, &unit, &object) ||
                ReadHealthPlusShield(unit) <= 0 || !UnitHasRingTag(unit, tag)) {
                continue;
            }
            const int ring = BoardRingOf(x, y, w, h);
            if (skip_ring && ring == gone.ring) {
                continue;
            }
            if (count < capacity) {
                out[count++] = {unit, ring};
            }
            if (ring > *innermost) {
                *innermost = ring;
            }
        }
    }
    return count;
}

bool CoilSegmentRetreating(void* unit, const char* tag) {
    const CoilRingsRetreating& gone = g_coil_rings_retreating;
    if (gone.ring < 0 || gone.battle != ReadBattleKey(unit) || !TextEquals(gone.tag, tag)) {
        return false;
    }
    int w = 0;
    int h = 0;
    if (!ReadTacticsGridSize(unit, &w, &h) || w <= 0 || h <= 0 || w > 64 || h > 64) {
        return false;
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            void* at = nullptr;
            void* object = nullptr;
            if (BoardRingTileUnit(unit, BoardPosition{x, y}, &at, &object) && at == unit) {
                return BoardRingOf(x, y, w, h) == gone.ring;
            }
        }
    }
    return false;
}

int ReadCurrentHealth(void* unit) {
    const char* at = static_cast<const char*>(unit) + kCharacterCurrentHealthOffset;
    return IsReadableAddress(at, sizeof(int)) ? *reinterpret_cast<const int*>(at) : 0;
}

void WriteCurrentHealth(void* unit, int value) {
    char* at = static_cast<char*>(unit) + kCharacterCurrentHealthOffset;
    const char* max_at = static_cast<const char*>(unit) + kCharacterMaxHealthOffset;
    if (!IsWritableAddress(at, sizeof(int)) || !IsReadableAddress(max_at, sizeof(int))) {
        return;
    }
    const int max_health = *reinterpret_cast<const int*>(max_at);
    if (value > max_health && max_health > 0) {
        value = max_health;
    }
    *reinterpret_cast<int*>(at) = value;
}

volatile LONG g_logged_coil_rings_bogus = 0;

int ReadSegmentHealth(void* unit) {
    const int hp = ReadCurrentHealth(unit);
    const char* max_at = static_cast<const char*>(unit) + kCharacterMaxHealthOffset;
    if (!IsReadableAddress(max_at, sizeof(int))) {
        return hp;
    }
    const int max_health = *reinterpret_cast<const int*>(max_at);
    if (max_health <= 0 || hp <= max_health) {
        return hp;
    }
    if (g_log && !g_logged_coil_rings_bogus) {
        char text[140];
        wsprintfA(text, "coil_rings: a segment read %d health (max %d); counted as full", hp,
                  max_health);
        LogOnce(&g_logged_coil_rings_bogus, kOwner, text);
    }
    return max_health;
}

void* CoilRingsLiveUnit(void* p) {
    void* object = FindCharacterTacticsObject(p);
    void* back = nullptr;
    return object && ReadTacticsObjectCharacter(object, &back) && back == p ? p : nullptr;
}

void* CoilRingsHitter(const void* damage_instance) {
    if (void* attacker = DamageInstanceAttacker(damage_instance)) {
        return attacker;
    }
    const unsigned char* instance = static_cast<const unsigned char*>(damage_instance);
    if (void* unit = CoilRingsLiveUnit(*reinterpret_cast<void* const*>(instance + 0x10))) {
        return unit;
    }
    void* ability = *reinterpret_cast<void* const*>(instance + 0x20);
    return ability ? CoilRingsLiveUnit(AbilityCaster(ability)) : nullptr;
}

struct CoilRingsWatchState {
    int rule;
    int pool_before;
    int unit_before;
    int raw;
    bool owner_hit;
};

bool CoilRingsWatch(void* character, const void* damage_instance, CoilRingsWatchState* watch) {
    watch->rule = -1;
    if (!g_coil_rings_any || !character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(character) + 0x4C2)) {
        return false;
    }
    const unsigned char* instance = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(instance + kDamageInstanceTypeOffset);
    void* attacker_object = *reinterpret_cast<void* const*>(instance);
    if (type == 3 || type == 5 ||
        (attacker_object && attacker_object == FindCharacterTacticsObject(character))) {
        return false;
    }
    const int rule = CoilRingsRule(character);
    if (rule < 0) {
        return false;
    }
    CoilSegment segments[kMaxCoilSegments];
    int innermost = -1;
    const int count = CollectCoilSegments(character, g_gimmick_rules[rule].passive, segments,
                                          kMaxCoilSegments, &innermost);
    int pool = -1;
    for (int i = 0; i < count; ++i) {
        if (segments[i].ring == innermost) {
            const int hp = ReadSegmentHealth(segments[i].unit);
            if (pool < 0 || hp < pool) pool = hp;
        }
    }
    if (pool < 0) {
        pool = CoilSegmentRetreating(character, g_gimmick_rules[rule].passive)
                   ? 0
                   : ReadSegmentHealth(character);
    }
    watch->rule = rule;
    watch->pool_before = pool;
    watch->unit_before = ReadSegmentHealth(character);
    watch->raw = *reinterpret_cast<const int*>(instance + kDamageInstanceAmountOffset);
    watch->owner_hit = false;
    char owner_tag[kIdBufSize] = {};
    if (GetRuleArg(g_gimmick_rules[rule].args, "owner", owner_tag, sizeof(owner_tag)) &&
        owner_tag[0]) {
        void* attacker = CoilRingsHitter(damage_instance);
        watch->owner_hit =
            attacker && attacker != character && UnitHasRingTag(attacker, owner_tag);
    }
    return true;
}

struct CoilRingsPending {
    bool used;
    void* battle;
    void* reference;
    int rule;
    int retreat_ring;
    void* owner;
    int amount;
    alignas(8) unsigned char instance[kDamageInstanceBytes];
};
constexpr int kMaxCoilRingsPending = kMaxCoilSegments;
CoilRingsPending g_coil_rings_pending[kMaxCoilRingsPending] = {};
int g_coil_rings_pending_next = 0;
volatile LONG g_logged_coil_rings_pending_full = 0;

void StripKeptHit(unsigned char* instance) {
    *reinterpret_cast<void**>(instance + kDamageInstanceAbilityOffset) = nullptr;
    MemoryZeroBytes(instance + kDamageInstanceScratchListOffset, 0x10);
    MemoryZeroBytes(instance + kDamageInstanceStatusListOffset,
                    kDamageInstanceElementsOffset - kDamageInstanceStatusListOffset);
    *reinterpret_cast<std::uint32_t*>(instance + kDamageInstanceStatusListOffset) = 4;
}

void RunCoilRingsPending(std::uintptr_t slot_value) {
    const int slot = static_cast<int>(slot_value);
    if (slot < 0 || slot >= kMaxCoilRingsPending || !g_coil_rings_pending[slot].used) {
        return;
    }
    CoilRingsPending p = g_coil_rings_pending[slot];
    g_coil_rings_pending[slot].used = false;
    if (p.owner && ReadBattleKey(p.owner) == p.battle && ReadHealthPlusShield(p.owner) > 0 &&
        g_original_receive_damage && p.amount > 0) {
        g_original_receive_damage(p.owner, p.instance);
    }
    if (p.retreat_ring >= 0 && p.rule >= 0 && p.rule < g_gimmick_rule_count &&
        p.reference && ReadBattleKey(p.reference) == p.battle) {
        g_coil_rings_retreating.ring = -1;
        CoilSegment segments[kMaxCoilSegments];
        int innermost = -1;
        const int count = CollectCoilSegments(p.reference, g_gimmick_rules[p.rule].passive,
                                              segments, kMaxCoilSegments, &innermost);
        int killed = 0;
        for (int i = 0; i < count; ++i) {
            if (segments[i].ring == p.retreat_ring) {
                DispatchVanillaEffect(segments[i].unit, "Die", 1, segments[i].unit);
                ++killed;
            }
        }
        if (g_log && InterlockedIncrement(&g_coil_rings_logs) <= 40) {
            char text[120];
            wsprintfA(text, "coil_rings: ring %d pulled back (%d segments)", p.retreat_ring, killed);
            Log(kOwner, text);
        }
        QueueBoardRingTidy(p.reference);
    }
}

void* FindCoilOwner(void* reference, const char* tag) {
    int w = 0;
    int h = 0;
    if (!ReadTacticsGridSize(reference, &w, &h) || w <= 0 || h <= 0 || w > 64 || h > 64) {
        return nullptr;
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            void* unit = nullptr;
            void* object = nullptr;
            if (BoardRingTileUnit(reference, BoardPosition{x, y}, &unit, &object) &&
                ReadHealthPlusShield(unit) > 0 && UnitHasRingTag(unit, tag)) {
                return unit;
            }
        }
    }
    return nullptr;
}

void CoilRingsAfterHit(void* character, const void* damage_instance,
                       const CoilRingsWatchState& watch, bool missed) {
    if (watch.rule < 0 || !character) {
        return;
    }
    if (watch.owner_hit) {
        if (ReadCurrentHealth(character) != watch.unit_before) {
            WriteCurrentHealth(character, watch.unit_before);
        }
        LogOnce(&g_logged_coil_rings_owner_hit, kOwner,
                "coil_rings: the owner's own hit on a segment was not counted");
        return;
    }
    if (missed) {
        return;
    }
    const int after = ReadSegmentHealth(character);
    int dealt = watch.unit_before - after;
    if (after <= 1 && watch.raw > dealt) {
        dealt = watch.raw;
    }
    if (dealt <= 0) {
        return;
    }
    const GimmickRule& rule = g_gimmick_rules[watch.rule];
    CoilSegment segments[kMaxCoilSegments];
    int innermost = -1;
    const int count = CollectCoilSegments(character, rule.passive, segments, kMaxCoilSegments,
                                          &innermost);
    const int pool_after = watch.pool_before - dealt;
    const bool broken = pool_after <= 0 && innermost >= 0;
    if (broken) {
        g_coil_rings_retreating.battle = ReadBattleKey(character);
        g_coil_rings_retreating.ring = innermost;
        CopyRuleText(g_coil_rings_retreating.tag, sizeof(g_coil_rings_retreating.tag),
                     rule.passive);
    }
    for (int i = 0; i < count; ++i) {
        if (broken) {
            if (segments[i].ring != innermost) {
                const char* max_at =
                    static_cast<const char*>(segments[i].unit) + kCharacterMaxHealthOffset;
                if (IsReadableAddress(max_at, sizeof(int))) {
                    WriteCurrentHealth(segments[i].unit, *reinterpret_cast<const int*>(max_at));
                }
            }
        } else {
            WriteCurrentHealth(segments[i].unit, pool_after);
        }
    }
    char owner_tag[kIdBufSize] = {};
    void* owner = nullptr;
    if (GetRuleArg(rule.args, "owner", owner_tag, sizeof(owner_tag)) && owner_tag[0]) {
        owner = FindCoilOwner(character, owner_tag);
    }
    const int passed = dealt < watch.pool_before ? dealt : watch.pool_before;
    if ((broken || (owner && passed > 0)) && damage_instance &&
        IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        int slot = g_coil_rings_pending_next;
        for (int i = 0; i < kMaxCoilRingsPending; ++i) {
            const int at = (g_coil_rings_pending_next + i) % kMaxCoilRingsPending;
            if (!g_coil_rings_pending[at].used) {
                slot = at;
                break;
            }
        }
        if (g_coil_rings_pending[slot].used) {
            LogOnce(&g_logged_coil_rings_pending_full, kOwner,
                    "coil_rings: pending list full, an older pull-back or pass-on was dropped");
        }
        g_coil_rings_pending_next = (slot + 1) % kMaxCoilRingsPending;
        CoilRingsPending& p = g_coil_rings_pending[slot];
        p.used = true;
        p.battle = ReadBattleKey(character);
        p.reference = character;
        p.rule = watch.rule;
        p.retreat_ring = broken ? innermost : -1;
        p.owner = owner;
        p.amount = passed;
        MemoryCopyBytes(p.instance, damage_instance, kDamageInstanceBytes);
        StripKeptHit(p.instance);
        *reinterpret_cast<int*>(p.instance + kDamageInstanceAmountOffset) = passed;
        *reinterpret_cast<int*>(p.instance + kDamageInstanceKnockbackOffset) = 0;
        p.instance[0x5A] = static_cast<unsigned char>(p.instance[0x5A] | 0x10);
        p.instance[0x5C] = static_cast<unsigned char>(p.instance[0x5C] & ~0x20);
        if (!QueueGameCallback(character, &RunCoilRingsPending, static_cast<std::uintptr_t>(slot))) {
            RunCoilRingsPending(static_cast<std::uintptr_t>(slot));
        }
    }
    if (g_log && InterlockedIncrement(&g_coil_rings_logs) <= 40) {
        char text[160];
        wsprintfA(text, "coil_rings: hit for %d, pool %d -> %d (innermost ring %d)%s", dealt,
                  watch.pool_before, broken ? 0 : pool_after, innermost,
                  broken ? ", it pulls back" : "");
        Log(kOwner, text);
    }
}

volatile LONG g_logged_coil_rings_owner_anim = 0;

void CoilRingsOwnerAnimationOnTrigger(void* ability, void* caster) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (!g_coil_rings_any || !caster || !k->board_ring_owner_animation[0] ||
        !k->board_ring_fill[0]) {
        return;
    }
    int w = 0;
    int h = 0;
    if (BoardRingTarget(caster, k, &w, &h) < 0) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        char owner_tag[kIdBufSize] = {};
        if (!TextEquals(rule.type, "coil_rings") || !TextEquals(rule.passive, k->board_ring_fill) ||
            !GetRuleArg(rule.args, "owner", owner_tag, sizeof(owner_tag)) || !owner_tag[0]) {
            continue;
        }
        if (void* owner = FindCoilOwner(caster, owner_tag)) {
            PlayAnimation(owner, k->board_ring_owner_animation);
            LogOnce(&g_logged_coil_rings_owner_anim, kOwner,
                    "coil_rings: a ring fill made its owner play board_ring_owner_animation");
        }
        return;
    }
}
