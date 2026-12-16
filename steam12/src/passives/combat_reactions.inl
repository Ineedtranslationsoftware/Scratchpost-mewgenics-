struct QueuedReactionCast {
    void* caster;
    void* target_unit;
    void* battle;
    std::uint64_t caster_gen;
    std::uint64_t target_gen;
    char ability[kIdBufSize];
};
constexpr int kMaxQueuedReactionCasts = 32;
QueuedReactionCast g_queued_reaction_casts[kMaxQueuedReactionCasts] = {};
int g_queued_reaction_cast_next = 0;

void RunQueuedReactionCast(std::uintptr_t payload) {
    QueuedReactionCast& slot = g_queued_reaction_casts[payload % kMaxQueuedReactionCasts];
    const QueuedReactionCast item = slot;
    slot = {};
    if (!item.caster || !item.ability[0] || !CharacterGenerationIs(item.caster, item.caster_gen) ||
        ReadBattleKey(item.caster) != item.battle || UnitIsDead(item.caster)) {
        return;
    }
    void* target = (item.target_unit && CharacterGenerationIs(item.target_unit, item.target_gen) &&
                    ReadBattleKey(item.target_unit) == item.battle && !UnitIsDead(item.target_unit))
                       ? item.target_unit
                       : item.caster;
    const void* gon = AbilityDefinitionGon(item.ability);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) != 0) {
        DispatchVanillaEffect(item.caster, "ForceUseAbility", 1, target, node);
        return;
    }
    BoardPosition pos = {};
    void* tactics = FindCharacterTacticsObject(target);
    if (tactics && ReadTacticsPosition(tactics, &pos)) {
        CastUnitAbilityAt(item.caster, item.ability, pos);
    }
}

void QueueReactionCast(void* caster, void* target_unit, const char* ability_id) {
    if (!caster || !ability_id || !ability_id[0]) return;
    std::uint64_t caster_gen = 0;
    if (!ReadCharacterGeneration(caster, &caster_gen)) return;
    std::uint64_t target_gen = 0;
    if (target_unit && !ReadCharacterGeneration(target_unit, &target_gen)) target_unit = nullptr;
    const int idx = g_queued_reaction_cast_next;
    g_queued_reaction_cast_next = (idx + 1) % kMaxQueuedReactionCasts;
    QueuedReactionCast& s = g_queued_reaction_casts[idx];
    s = {};
    s.caster = caster;
    s.target_unit = target_unit;
    s.battle = ReadBattleKey(caster);
    s.caster_gen = caster_gen;
    s.target_gen = target_gen;
    CopyRuleText(s.ability, sizeof(s.ability), ability_id);
    if (!QueueGameCallback(caster, &RunQueuedReactionCast, static_cast<std::uintptr_t>(idx))) {
        RunQueuedReactionCast(static_cast<std::uintptr_t>(idx));
    }
}

bool ReactionCommaListContains(const char* csv, const void* ability) {
    if (!csv || !csv[0] || !ability) return false;
    const char* p = csv;
    while (*p) {
        while (*p == ',' || *p == ' ') ++p;
        if (!*p) break;
        const char* start = p;
        while (*p && *p != ',' && *p != ' ') ++p;
        const SIZE_T len = static_cast<SIZE_T>(p - start);
        if (len > 0 && len < kIdBufSize) {
            char token[kIdBufSize];
            MemoryCopyBytes(token, start, len);
            token[len] = 0;
            if (AbilityHasId(ability, token)) return true;
        }
    }
    return false;
}

bool ReactionHitIsRanged(void* attacker, void* victim, const void* damage_instance) {
    (void)attacker;
    (void)victim;
    if (damage_instance && IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        const auto* bytes = static_cast<const unsigned char*>(damage_instance);
        const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
        if (type == 1 && (bytes[0x5C] & 0x20) != 0) return true;
    }
    const void* ability = nullptr;
    if (damage_instance && ReadAt(damage_instance, kDamageInstanceAbilityOffset, &ability) && ability) {
        if (AbilityIsRangedAttack(ability)) return true;
    }
    return false;
}

bool ReactionUnitsAdjacent(void* a, void* b) {
    if (!a || !b || a == b) return false;
    BoardPosition pa = {}, pb = {};
    void* ta = FindCharacterTacticsObject(a);
    void* tb = FindCharacterTacticsObject(b);
    if (!ta || !tb || !ReadTacticsPosition(ta, &pa) || !ReadTacticsPosition(tb, &pb)) return false;
    return std::abs(pa.x - pb.x) <= 1 && std::abs(pa.y - pb.y) <= 1;
}

int ReadUnitStatusStacksAny(void* unit, const char* status) {
    if (!unit || !status || !status[0]) return 0;
    int live = 0;
    if (ReadLiveStatusStacksByName(unit, status, &live) && live > 0) return live;
    const int tracked = ReadTrackedStatusStacks(unit, status);
    return tracked > 0 ? tracked : 0;
}

void DropCarriedDirect(void* unit) {
    if (!unit) return;
    const int have = ReadUnitStatusStacksAny(unit, "Consuming");
    if (have > 0) {
        DispatchVanillaEffect(unit, "Consuming", -have, unit);
        TrackStatusEffect(unit, "Consuming", -have);
    }
}

void RefillStatusDirect(void* unit, const char* status, int max_stacks) {
    if (!unit || !status || !status[0] || max_stacks <= 0 || UnitIsDead(unit)) return;
    const int have = ReadUnitStatusStacksAny(unit, status);
    const int add = max_stacks - have;
    if (add > 0) {
        DispatchStatusThroughChain(unit, status, add, unit);
    }
}

struct OnHitDealtRule {
    char passive[kIdBufSize];
    int tier;
    int min_damage;
    int above;
    bool ranged_only;
    bool melee_only;
    bool basic_only;
    bool enemies_only;
    OpenEffectList effects;
};
ScratchpostList<OnHitDealtRule> g_on_hit_dealt_rules = {};
int& g_on_hit_dealt_count = g_on_hit_dealt_rules.count;

struct OnHitTakenRule {
    char passive[kIdBufSize];
    int tier;
    int min_damage;
    int above;
    bool adjacent_only;
    bool ranged_only;
    bool exclude_self;
    bool require_damaged;
    int every_hits;
    bool reset_on_turn;
    char abilities[160];
    OpenEffectList effects;
};
ScratchpostList<OnHitTakenRule> g_on_hit_taken_rules = {};
int& g_on_hit_taken_count = g_on_hit_taken_rules.count;

struct OnHitTakenCounter {
    void* unit;
    void* battle;
    int rule;
    int count;
};
constexpr int kMaxOnHitTakenCounters = 64;
OnHitTakenCounter g_on_hit_taken_counters[kMaxOnHitTakenCounters] = {};
int g_on_hit_taken_counter_next = 0;

struct OnMissRule {
    char passive[kIdBufSize];
    int tier;
    OpenEffectList effects;
};
ScratchpostList<OnMissRule> g_on_miss_rules = {};
int& g_on_miss_count = g_on_miss_rules.count;

struct OnKillRule {
    char passive[kIdBufSize];
    int tier;
    int max_victim_hp;
    bool basic_only;
    bool enemies_only;
    bool allies_only;
    bool summon_only;
    OpenEffectList effects;
};
ScratchpostList<OnKillRule> g_on_kill_rules = {};
int& g_on_kill_count = g_on_kill_rules.count;

struct BeforeDeathRule {
    char passive[kIdBufSize];
    int tier;
    bool once_per_battle;
    char require_ally_tag[kIdBufSize];
    char require_status[kIdBufSize];
    OpenEffectList effects;
};
ScratchpostList<BeforeDeathRule> g_before_death_rules = {};
int& g_before_death_count = g_before_death_rules.count;

struct BeforeDeathUsed {
    void* unit;
    void* battle;
    int rule;
};
constexpr int kMaxBeforeDeathUsed = 64;
BeforeDeathUsed g_before_death_used[kMaxBeforeDeathUsed] = {};
int g_before_death_used_next = 0;

struct BeforeDeathPending {
    void* unit;
    void* battle;
    std::uint64_t gen;
    int rule;
    int tier;
};
constexpr int kMaxBeforeDeathPending = 16;
BeforeDeathPending g_before_death_pending[kMaxBeforeDeathPending] = {};
int g_before_death_pending_next = 0;

struct OnDamageDealtRule {
    char passive[kIdBufSize];
    int tier;
    int every;
    int dispatched;
    OpenEffectList effects;
};
ScratchpostList<OnDamageDealtRule> g_on_damage_dealt_rules = {};
int& g_on_damage_dealt_count = g_on_damage_dealt_rules.count;

void BuildCombatReactionRules() {
    g_on_hit_dealt_rules.Clear();
    g_on_hit_taken_rules.Clear();
    g_on_miss_rules.Clear();
    g_on_kill_rules.Clear();
    g_before_death_rules.Clear();
    g_on_damage_dealt_rules.Clear();
    MemoryZeroBytes(g_on_hit_taken_counters, sizeof(g_on_hit_taken_counters));
    MemoryZeroBytes(g_before_death_used, sizeof(g_before_death_used));

    static const char* const kHitDealtRes[] = {"min_damage", "above", "ranged_only", "melee_only", "basic_only", "enemies_only"};
    static const char* const kHitTakenRes[] = {"min_damage", "above", "adjacent_only", "ranged_only", "exclude_self", "require_damaged", "every_hits", "reset_on_turn", "abilities"};
    static const char* const kKillRes[] = {"max_victim_hp", "max_hp", "basic_only", "enemies_only", "allies_only", "summon_only"};
    static const char* const kBeforeDeathRes[] = {"once_per_battle", "require_ally_tag", "require_status"};
    static const char* const kDmgDealtRes[] = {"every"};

    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) continue;
        const int rtier = RuleArgInt(rule.args, "tier", 0);

        if (TextEquals(rule.type, "on_hit_dealt")) {
            OnHitDealtRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            out.min_damage = RuleArgInt(rule.args, "min_damage", 0);
            out.above = RuleArgInt(rule.args, "above", -1);
            out.ranged_only = RuleArgBool(rule.args, "ranged_only", false);
            out.melee_only = RuleArgBool(rule.args, "melee_only", false);
            out.basic_only = RuleArgBool(rule.args, "basic_only", false);
            out.enemies_only = RuleArgBool(rule.args, "enemies_only", false);
            ParseOpenEffects(rule.args, kHitDealtRes, 6, &out.effects);
            if (out.effects.count > 0) g_on_hit_dealt_rules.Push(out);
        } else if (TextEquals(rule.type, "on_hit_taken")) {
            OnHitTakenRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            out.min_damage = RuleArgInt(rule.args, "min_damage", 0);
            out.above = RuleArgInt(rule.args, "above", -1);
            out.adjacent_only = RuleArgBool(rule.args, "adjacent_only", false);
            out.ranged_only = RuleArgBool(rule.args, "ranged_only", false);
            out.exclude_self = RuleArgBool(rule.args, "exclude_self", false);
            out.require_damaged = RuleArgBool(rule.args, "require_damaged", true);
            out.every_hits = RuleArgInt(rule.args, "every_hits", 1);
            if (out.every_hits < 1) out.every_hits = 1;
            out.reset_on_turn = RuleArgBool(rule.args, "reset_on_turn", false);
            GetRuleArg(rule.args, "abilities", out.abilities, sizeof(out.abilities));
            ParseOpenEffects(rule.args, kHitTakenRes, 9, &out.effects);
            if (out.effects.count > 0) g_on_hit_taken_rules.Push(out);
        } else if (TextEquals(rule.type, "on_miss")) {
            OnMissRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            ParseOpenEffects(rule.args, nullptr, 0, &out.effects);
            if (out.effects.count > 0) g_on_miss_rules.Push(out);
        } else if (TextEquals(rule.type, "on_unit_kill")) {
            OnKillRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            out.max_victim_hp = RuleArgInt(rule.args, "max_victim_hp", RuleArgInt(rule.args, "max_hp", 0));
            out.basic_only = RuleArgBool(rule.args, "basic_only", false);
            out.enemies_only = RuleArgBool(rule.args, "enemies_only", false);
            out.allies_only = RuleArgBool(rule.args, "allies_only", false);
            out.summon_only = RuleArgBool(rule.args, "summon_only", false);
            ParseOpenEffects(rule.args, kKillRes, 6, &out.effects);
            if (out.effects.count > 0) g_on_kill_rules.Push(out);
        } else if (TextEquals(rule.type, "on_before_death")) {
            BeforeDeathRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            out.once_per_battle = RuleArgBool(rule.args, "once_per_battle", false);
            GetRuleArg(rule.args, "require_ally_tag", out.require_ally_tag, sizeof(out.require_ally_tag));
            GetRuleArg(rule.args, "require_status", out.require_status, sizeof(out.require_status));
            ParseOpenEffects(rule.args, kBeforeDeathRes, 3, &out.effects);
            if (out.effects.count > 0) g_before_death_rules.Push(out);
        } else if (TextEquals(rule.type, "on_damage_dealt_every")) {
            OnDamageDealtRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            out.every = RuleArgInt(rule.args, "every", 7);
            if (out.every < 1) out.every = 1;
            ParseOpenEffects(rule.args, kDmgDealtRes, 1, &out.effects);
            if (out.effects.count > 0) g_on_damage_dealt_rules.Push(out);
        }
    }
}

bool CharacterOwnsOnMissPassive(void* attacker) {
    if (!attacker || g_on_miss_count <= 0) return false;
    for (int i = 0; i < g_on_miss_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(attacker, g_on_miss_rules[i].passive, &level) &&
            TriggerTierMatches(g_on_miss_rules[i].tier, level)) {
            return true;
        }
    }
    return false;
}

struct CombatReactionHitWatch {
    bool active;
    void* attacker;
    const void* ability;
    int victim_hp_before;
    int victim_total_before;
    int victim_max_hp;
    int incoming_amount;
    bool is_ranged;
    bool is_basic;
};

CombatReactionHitWatch CombatReactionsBeforeHit(void* victim, const void* damage_instance) {
    CombatReactionHitWatch w = {};
    if ((g_on_hit_dealt_count <= 0 && g_on_hit_taken_count <= 0 &&
         g_on_miss_count <= 0 && g_on_kill_count <= 0) ||
        !victim || !damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return w;
    }
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (type == 3 || type == 5 || (amount <= 0 && g_on_miss_count <= 0)) return w;
    void* attacker = DamageInstanceAttacker(damage_instance);
    const void* ability = nullptr;
    ReadAt(damage_instance, kDamageInstanceAbilityOffset, &ability);
    if (!ability && attacker) {
        void* active_ab = g_duke_applying_ability ? g_duke_applying_ability : g_duke_trigger_ability;
        if (active_ab && AbilityCaster(active_ab) == attacker) ability = active_ab;
    }
    w.active = true;
    w.attacker = attacker;
    w.ability = ability;
    w.victim_hp_before = ReadCurrentHealth(victim);
    w.victim_total_before = ReadHealthPlusShield(victim);
    ReadAt(victim, kCharacterMaxHealthOffset, &w.victim_max_hp);
    w.incoming_amount = amount;
    w.is_ranged = ReactionHitIsRanged(attacker, victim, damage_instance);
    w.is_basic = attacker && ability && DukeAbilityIsBasicAttack(attacker, ability);
    return w;
}

int BumpOnHitTakenCounter(void* unit, int rule_idx) {
    void* battle = ReadBattleKey(unit);
    for (OnHitTakenCounter& c : g_on_hit_taken_counters) {
        if (c.unit == unit && c.battle == battle && c.rule == rule_idx) return ++c.count;
    }
    OnHitTakenCounter& slot = g_on_hit_taken_counters[g_on_hit_taken_counter_next];
    g_on_hit_taken_counter_next = (g_on_hit_taken_counter_next + 1) % kMaxOnHitTakenCounters;
    slot = {unit, battle, rule_idx, 1};
    return 1;
}

void CombatReactionsTurnBegin(void* character) {
    if (!character || g_on_hit_taken_count <= 0) return;
    void* battle = ReadBattleKey(character);
    for (OnHitTakenCounter& c : g_on_hit_taken_counters) {
        if (c.unit == character && c.battle == battle &&
            c.rule >= 0 && c.rule < g_on_hit_taken_count &&
            g_on_hit_taken_rules[c.rule].reset_on_turn) {
            c.count = 0;
        }
    }
}

bool HasOnUnitKillRules() {
    return g_on_kill_count > 0;
}

void FireOnUnitKillDirect(void* killer, void* victim, int victim_hp_before, bool by_basic, int victim_max_hp) {
    if (!killer || !victim || killer == victim || g_on_kill_count <= 0 || UnitIsDead(killer)) return;
    const bool is_enemy = g_vanilla_character_is_enemy && g_vanilla_character_is_enemy(killer, victim, 0);
    if (victim_max_hp <= 0) ReadAt(victim, kCharacterMaxHealthOffset, &victim_max_hp);
    for (int i = 0; i < g_on_kill_count; ++i) {
        const OnKillRule& r = g_on_kill_rules[i];
        int level = 1;
        if (!CharacterHasPassive(killer, r.passive, &level) ||
            !TriggerTierMatches(r.tier, level)) continue;
        if (r.basic_only && !by_basic) continue;
        if (r.enemies_only && !is_enemy) continue;
        if (r.allies_only && is_enemy) continue;
        if (r.summon_only && !DukeIsSummon(victim)) continue;
        if (r.max_victim_hp > 0 && victim_hp_before > r.max_victim_hp) continue;
        OpenEffectContext ctx = {};
        ctx.self = killer;
        ctx.other = victim;
        ctx.tier = level;
        ctx.victim_max_hp = victim_max_hp;
        RunOpenEffects(r.effects, ctx);
    }
}

void CombatReactionsAfterHit(void* victim, const void*, const CombatReactionHitWatch& w, bool missed) {
    if (!w.active || !victim) return;
    void* attacker = w.attacker;

    if (missed) {
        if (attacker && g_on_miss_count > 0 && !UnitIsDead(attacker)) {
            for (int i = 0; i < g_on_miss_count; ++i) {
                const OnMissRule& r = g_on_miss_rules[i];
                int level = 1;
                if (!CharacterHasPassive(attacker, r.passive, &level) ||
                    !TriggerTierMatches(r.tier, level)) continue;
                OpenEffectContext ctx = {};
                ctx.self = attacker;
                ctx.other = victim;
                ctx.tier = level;
                RunOpenEffects(r.effects, ctx);
            }
        }
        return;
    }

    const int total_after = ReadHealthPlusShield(victim);
    const int dealt = w.victim_total_before > total_after ? (w.victim_total_before - total_after) : 0;
    const int hp_after = ReadCurrentHealth(victim);
    const bool killed = w.victim_hp_before > 0 && hp_after <= 0;
    const bool is_enemy = attacker && attacker != victim && g_vanilla_character_is_enemy &&
                          g_vanilla_character_is_enemy(attacker, victim, 0);

    if (attacker && g_on_hit_dealt_count > 0 && !UnitIsDead(attacker)) {
        for (int i = 0; i < g_on_hit_dealt_count; ++i) {
            const OnHitDealtRule& r = g_on_hit_dealt_rules[i];
            int level = 1;
            if (!CharacterHasPassive(attacker, r.passive, &level) ||
                !TriggerTierMatches(r.tier, level)) continue;
            if (r.ranged_only && !w.is_ranged) continue;
            if (r.melee_only && w.is_ranged) continue;
            if (r.basic_only && !w.is_basic) continue;
            if (r.enemies_only && !is_enemy) continue;
            if (w.incoming_amount <= 0 && dealt <= 0) continue;
            const int check_dmg = w.incoming_amount > dealt ? w.incoming_amount : dealt;
            if (r.min_damage > 0 && check_dmg < r.min_damage) continue;
            if (r.above >= 0 && check_dmg <= r.above) continue;
            OpenEffectContext ctx = {};
            ctx.self = attacker;
            ctx.other = victim;
            ctx.tier = level;
            RunOpenEffects(r.effects, ctx);
        }
    }

    if (g_on_hit_taken_count > 0 && g_health_cost_depth == 0) {
        for (int i = 0; i < g_on_hit_taken_count; ++i) {
            const OnHitTakenRule& r = g_on_hit_taken_rules[i];
            int level = 1;
            if (!CharacterHasPassive(victim, r.passive, &level) ||
                !TriggerTierMatches(r.tier, level)) continue;
            if (r.exclude_self && attacker == victim) continue;
            if (r.require_damaged && (dealt <= 0 || total_after <= 0)) continue;
            if (r.adjacent_only && !ReactionUnitsAdjacent(victim, attacker)) continue;
            if (r.ranged_only && !w.is_ranged) continue;
            if (r.abilities[0] && !ReactionCommaListContains(r.abilities, w.ability)) continue;
            const int check_dmg = dealt > 0 ? dealt : w.incoming_amount;
            if (r.min_damage > 0 && check_dmg < r.min_damage) continue;
            if (r.above >= 0 && check_dmg <= r.above) continue;
            if (r.every_hits > 1) {
                const int cnt = BumpOnHitTakenCounter(victim, i);
                if (cnt % r.every_hits != 0) continue;
            }
            OpenEffectContext ctx = {};
            ctx.self = victim;
            ctx.other = attacker;
            ctx.tier = level;
            RunOpenEffects(r.effects, ctx);
        }
    }

    if (killed && attacker && attacker != victim && g_on_kill_count > 0 && !UnitIsDead(attacker)) {
        FireOnUnitKillDirect(attacker, victim, w.victim_hp_before, w.is_basic, w.victim_max_hp);
    }
}

bool BeforeDeathAlreadyUsed(void* unit, int rule_idx) {
    void* battle = ReadBattleKey(unit);
    for (const BeforeDeathUsed& u : g_before_death_used) {
        if (u.unit == unit && u.battle == battle && u.rule == rule_idx) return true;
    }
    return false;
}

void MarkBeforeDeathUsed(void* unit, int rule_idx) {
    BeforeDeathUsed& slot = g_before_death_used[g_before_death_used_next];
    g_before_death_used_next = (g_before_death_used_next + 1) % kMaxBeforeDeathUsed;
    slot = {unit, ReadBattleKey(unit), rule_idx};
}

void* FindTaggedLivingAlly(void* unit, const char* tag) {
    if (!unit || !tag || !tag[0]) return nullptr;
    void* units[128];
    const int n = CollectBoardUnits(unit, units, 128);
    for (int i = 0; i < n; ++i) {
        void* u = units[i];
        if (!u || u == unit || UnitIsDead(u) || ReadCurrentHealth(u) <= 0) continue;
        if (g_vanilla_character_is_enemy && g_vanilla_character_is_enemy(unit, u, 0)) continue;
        if (UnitHasRingTag(u, tag)) return u;
    }
    return nullptr;
}

void RunBeforeDeathPending(std::uintptr_t payload) {
    BeforeDeathPending& slot = g_before_death_pending[payload % kMaxBeforeDeathPending];
    const BeforeDeathPending item = slot;
    slot = {};
    if (!item.unit || item.rule < 0 || item.rule >= g_before_death_count ||
        !CharacterGenerationIs(item.unit, item.gen) || ReadBattleKey(item.unit) != item.battle ||
        UnitIsDead(item.unit)) {
        return;
    }
    OpenEffectContext ctx = {};
    ctx.self = item.unit;
    ctx.other = item.unit;
    ctx.tier = item.tier;
    RunOpenEffects(g_before_death_rules[item.rule].effects, ctx);
}

bool BeforeDeathRefuses(void* character) {
    if (g_before_death_count <= 0 || !character) return false;
    for (int i = 0; i < g_before_death_count; ++i) {
        const BeforeDeathRule& r = g_before_death_rules[i];
        int level = 1;
        if (!CharacterHasPassive(character, r.passive, &level) ||
            !TriggerTierMatches(r.tier, level)) continue;
        if (r.once_per_battle && BeforeDeathAlreadyUsed(character, i)) continue;
        if (r.require_status[0] && ReadUnitStatusStacksAny(character, r.require_status) <= 0) continue;
        if (r.require_ally_tag[0] && !FindTaggedLivingAlly(character, r.require_ally_tag)) continue;

        bool prevent = false;
        int keep_hp = 0;
        int restore_pct = 0;
        char sacrifice_tag[kIdBufSize] = {};
        bool swap_sac = false;
        for (int k = 0; k < r.effects.count; ++k) {
            const OpenEffectItem& it = r.effects.items[k];
            if (TextEquals(it.name, "PreventDeath")) {
                prevent = !TextEquals(it.value, "false") && !TextEquals(it.value, "0");
            } else if (TextEquals(it.name, "KeepHealth")) {
                keep_hp = EvalPassiveFormula(it.value, character, 1, level);
                if (keep_hp > 0) prevent = true;
            } else if (TextEquals(it.name, "RestoreHealthPercent")) {
                restore_pct = EvalPassiveFormula(it.value, character, 0, level);
                if (restore_pct > 0) prevent = true;
            } else if (TextEquals(it.name, "SacrificeAllyTag")) {
                CopyRuleText(sacrifice_tag, sizeof(sacrifice_tag), it.value);
            } else if (TextEquals(it.name, "SwapWithSacrifice")) {
                swap_sac = !TextEquals(it.value, "false") && !TextEquals(it.value, "0");
            }
        }
        void* sacrifice = sacrifice_tag[0] ? FindTaggedLivingAlly(character, sacrifice_tag) : nullptr;
        if (sacrifice_tag[0] && !sacrifice) continue;

        if (r.once_per_battle) MarkBeforeDeathUsed(character, i);

        if (prevent) {
            int max_hp = 1;
            ReadAt(character, kCharacterMaxHealthOffset, &max_hp);
            if (max_hp < 1) max_hp = 1;
            int target_hp = keep_hp > 0 ? keep_hp : 1;
            if (restore_pct > 0) {
                int pct_hp = (max_hp * restore_pct + 99) / 100;
                if (pct_hp > target_hp) target_hp = pct_hp;
            }
            if (target_hp > max_hp) target_hp = max_hp;
            WriteCurrentHealth(character, target_hp);
            if (sacrifice) {
                if (swap_sac) SwapCharacterPositions(character, sacrifice);
                DispatchVanillaEffect(sacrifice, "Vaporize", 1, character);
            }
            std::uint64_t gen = 0;
            if (ReadCharacterGeneration(character, &gen)) {
                const int idx = g_before_death_pending_next;
                g_before_death_pending_next = (idx + 1) % kMaxBeforeDeathPending;
                g_before_death_pending[idx] = {character, ReadBattleKey(character), gen, i, level};
                if (!QueueGameCallback(character, &RunBeforeDeathPending, static_cast<std::uintptr_t>(idx))) {
                    RunBeforeDeathPending(static_cast<std::uintptr_t>(idx));
                }
            }
            return true;
        }
        OpenEffectContext ctx = {};
        ctx.self = character;
        ctx.other = character;
        ctx.tier = level;
        RunOpenEffects(r.effects, ctx);
    }
    return false;
}

void CombatReactionsResetAction() {
    for (int i = 0; i < g_on_damage_dealt_count; ++i) {
        g_on_damage_dealt_rules[i].dispatched = 0;
    }
}

void OnDamageDealtCheck(void* actor, std::int64_t finalized_damage, std::int64_t self_health_cost) {
    if (!actor || finalized_damage <= 0 || g_on_damage_dealt_count <= 0) return;
    for (int i = 0; i < g_on_damage_dealt_count; ++i) {
        OnDamageDealtRule& r = g_on_damage_dealt_rules[i];
        int level = 1;
        if (!CharacterHasPassive(actor, r.passive, &level) ||
            !TriggerTierMatches(r.tier, level)) continue;
        const int completed = static_cast<int>(finalized_damage / r.every);
        if (completed <= r.dispatched) continue;
        const int delta = completed - r.dispatched;
        r.dispatched = completed;
        for (int t = 0; t < delta; ++t) {
            OpenEffectContext ctx = {};
            ctx.self = actor;
            ctx.other = actor;
            ctx.tier = level;
            ctx.self_health_cost = (t == 0 && self_health_cost < 0x3fffffff) ? static_cast<int>(self_health_cost) : 0;
            RunOpenEffects(r.effects, ctx);
        }
    }
}
