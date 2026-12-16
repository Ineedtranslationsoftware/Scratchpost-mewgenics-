constexpr int kCharacterStrStatOffset = 0x5BC;
constexpr int kMaxSpellMarks = 16;

struct SpellMarkEntry {
    void* unit;
    void* battle;
    std::uint32_t order;
};
SpellMarkEntry g_spell_marks[kMaxSpellMarks] = {};
std::uint32_t g_spell_mark_order = 0;

struct HitSelfPending {
    void* unit;
    std::uint64_t generation;
};
constexpr int kMaxHitSelfPending = 8;
HitSelfPending g_hit_self_pending[kMaxHitSelfPending] = {};
int g_hit_self_next = 0;
bool g_hit_self_running = false;

bool g_spell_cancel_any = false;
bool g_hit_self_any = false;
bool g_chapter_status_any = false;
void* g_chapter_status_battle = nullptr;
volatile LONG g_spell_mark_logs = 0;

int MarkStacks(void* unit, const char* status) {
    int live = 0;
    return ReadLiveStatusStacksByName(unit, status, &live) ? live : ReadStatusStacks(unit, status);
}

void BuildSpellMarkRules() {
    g_spell_cancel_any = g_hit_self_any = g_chapter_status_any = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const char* type = g_gimmick_rules[i].type;
        g_spell_cancel_any = g_spell_cancel_any || TextEquals(type, "spell_cancel");
        g_hit_self_any = g_hit_self_any || TextEquals(type, "hit_self");
        g_chapter_status_any = g_chapter_status_any || TextEquals(type, "chapter_status");
    }
}

void SpellMarkLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_spell_mark_logs) <= 24) {
        Log(kOwner, text);
    }
}

template <typename Fn>
bool ForEachRuleListId(const char* args, const char* key, Fn each) {
    char list[512] = {};
    if (!GetRuleArg(args, key, list, sizeof(list)) || !list[0]) {
        return false;
    }
    char id[kIdBufSize];
    int length = 0;
    for (const char* c = list;; ++c) {
        if (*c == ',' || *c == 0) {
            id[length] = 0;
            if (length > 0 && each(id)) {
                return true;
            }
            length = 0;
            if (*c == 0) {
                return false;
            }
        } else if (length < kIdBufSize - 1) {
            id[length++] = *c;
        }
    }
}

bool UnitOwnsRuleListId(void* unit, const char* args, const char* key) {
    return ForEachRuleListId(args, key, [unit](const char* id) { return OwnerHasId(unit, id); });
}

bool UnitAliveOnBoard(void* unit) {
    int health = 0;
    return unit && FindCharacterTacticsObject(unit) &&
           ReadAt(unit, kCharacterCurrentHealthOffset, &health) && health > 0;
}

void RemoveSpellMark(void* unit, const GimmickRule& rule) {
    void* node = nullptr;
    ForEachRuleListId(rule.args, "owners", [&node, &rule](const char* id) {
        const void* gon = AbilityDefinitionGon(id);
        if (gon && GonHasField(gon, "cancel_mark")) {
            char name[kIdBufSize] = {};
            ReadGonFieldString(gon, "cancel_mark", name, sizeof(name));
            if (TextEquals(name, rule.passive)) {
                node = GonFieldNode(gon, "cancel_mark");
            }
        }
        return node != nullptr;
    });
    RemoveStatusThroughChain(unit, node, rule.passive, unit);
}

void ResolveSpellMark(void* marked, int first_rule) {
    const char* status = g_gimmick_rules[first_rule].passive;
    RemoveSpellMark(marked, g_gimmick_rules[first_rule]);
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int count = CollectBoardUnits(marked, units, kMaxUnits);
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        char reward[kIdBufSize] = {};
        if (!TextEquals(rule.type, "spell_cancel") || !TextEquals(rule.passive, status) ||
            !GetRuleArg(rule.args, "reward", reward, sizeof(reward)) || !reward[0]) {
            continue;
        }
        const int amount = RuleArgInt(rule.args, "amount", 1);
        for (int u = 0; u < count; ++u) {
            if (units[u] && units[u] != marked && UnitAliveOnBoard(units[u]) &&
                UnitOwnsRuleListId(units[u], rule.args, "owners")) {
                DispatchVanillaEffect(units[u], reward, amount, units[u]);
            }
        }
    }
}

void SpellCancelBeforeAction(void* character, void* turn_action) {
    if (!g_spell_cancel_any || !character || !turn_action) {
        return;
    }
    char* action = static_cast<char*>(turn_action);
    if (!IsWritableAddress(action, kTurnActionFreeFlagOffset + 1) ||
        *reinterpret_cast<int*>(action) != kTurnActionCastAbility || action[kTurnActionFreeFlagOffset] != 0) {
        return;
    }
    int rule = -1;
    for (int i = 0; i < g_gimmick_rule_count && rule < 0; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "spell_cancel") && MarkStacks(character, g_gimmick_rules[i].passive) > 0) {
            rule = i;
        }
    }
    if (rule < 0) {
        return;
    }
    void* ability = *reinterpret_cast<void**>(action + kTurnActionAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x710) || !StandCounterTestsReady() ||
        g_ability_counter_exempt(ability) || !g_ability_is_spell(ability)) {
        return;
    }
    void* const* vtable = *reinterpret_cast<void* const* const*>(ability);
    if (!vtable || !IsReadableAddress(vtable + kAbilityPayCostSlot, sizeof(void*)) ||
        !IsExecutableAddress(vtable[kAbilityPayCostSlot], 16)) {
        return;
    }
    char id[kIdBufSize] = {};
    AbilityIdText(ability, id, sizeof(id));
    reinterpret_cast<AbilityPayCostFn>(vtable[kAbilityPayCostSlot])(ability);
    *reinterpret_cast<int*>(action) = kTurnActionNothing;
    ResolveSpellMark(character, rule);
    char text[320];
    wsprintfA(text, "spell_cancel: %s countered (%s)", id, g_gimmick_rules[rule].passive);
    SpellMarkLog(text);
}

struct SpellMarkSnapshot {
    void* unit;
    int stacks;
};
constexpr int kMaxSpellMarkSnapshot = 64;
SpellMarkSnapshot g_spell_mark_snapshot[kMaxSpellMarkSnapshot] = {};
int g_spell_mark_snapshot_count = 0;

struct SpellMarkLimitPending {
    int rule;
    void* caster;
    std::uint64_t generation;
};
constexpr int kMaxSpellMarkLimitPending = 4;
SpellMarkLimitPending g_spell_mark_limit_pending[kMaxSpellMarkLimitPending] = {};
int g_spell_mark_limit_next = 0;

int SpellMarkLimitRule(const void* ability) {
    char id[kIdBufSize] = {};
    if (!ability || !AbilityIdText(ability, id, sizeof(id))) {
        return -1;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "spell_cancel") && RuleArgInt(rule.args, "limit", 0) > 0 &&
            ForEachRuleListId(rule.args, "owners", [&id](const char* owner) { return TextEquals(owner, id); })) {
            return i;
        }
    }
    return -1;
}

void TakeSpellMarkSnapshot(const void* ability, void* caster) {
    const int rule = SpellMarkLimitRule(ability);
    if (rule < 0 || !caster) {
        return;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int count = CollectBoardUnits(caster, units, kMaxUnits);
    g_spell_mark_snapshot_count = 0;
    for (int u = 0; u < count && g_spell_mark_snapshot_count < kMaxSpellMarkSnapshot; ++u) {
        const int stacks = units[u] ? MarkStacks(units[u], g_gimmick_rules[rule].passive) : 0;
        if (stacks > 0) {
            g_spell_mark_snapshot[g_spell_mark_snapshot_count++] = {units[u], stacks};
        }
    }
}

void SpellMarkBeforeTrigger(const void* ability, void* caster) {
    if (g_spell_cancel_any) {
        TakeSpellMarkSnapshot(ability, caster);
    }
}

void RunSpellMarkLimit(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxSpellMarkLimitPending)) {
        return;
    }
    const SpellMarkLimitPending pending = g_spell_mark_limit_pending[payload];
    g_spell_mark_limit_pending[payload] = {};
    if (pending.rule < 0 || pending.rule >= g_gimmick_rule_count || !pending.caster ||
        !StandOrderUnitLive(pending.caster, pending.generation)) {
        return;
    }
    const GimmickRule& rule = g_gimmick_rules[pending.rule];
    const int limit = RuleArgInt(rule.args, "limit", 0);
    void* reference = pending.caster;
    if (limit <= 0) {
        return;
    }
    void* battle = ReadBattleKey(reference);
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int count = CollectBoardUnits(reference, units, kMaxUnits);
    for (int e = 0; e < kMaxSpellMarks; ++e) {
        SpellMarkEntry& m = g_spell_marks[e];
        if (!m.unit) {
            continue;
        }
        if (m.battle != battle) {
            m = {};
            continue;
        }
        bool on_board = false;
        for (int u = 0; u < count && !on_board; ++u) on_board = units[u] == m.unit;
        if (!on_board || MarkStacks(m.unit, rule.passive) <= 0) {
            m = {};
        }
    }
    int marked = 0;
    for (int u = 0; u < count; ++u) {
        const int stacks = units[u] ? MarkStacks(units[u], rule.passive) : 0;
        if (stacks <= 0) {
            continue;
        }
        ++marked;
        int before = 0;
        for (int s = 0; s < g_spell_mark_snapshot_count; ++s) {
            if (g_spell_mark_snapshot[s].unit == units[u]) before = g_spell_mark_snapshot[s].stacks;
        }
        bool known = false;
        for (int e = 0; e < kMaxSpellMarks && !known; ++e) {
            if (g_spell_marks[e].unit == units[u]) {
                known = true;
                if (stacks > before) g_spell_marks[e].order = ++g_spell_mark_order;
            }
        }
        for (int e = 0; e < kMaxSpellMarks && !known; ++e) {
            if (!g_spell_marks[e].unit) {
                g_spell_marks[e] = {units[u], battle, ++g_spell_mark_order};
                known = true;
            }
        }
    }
    while (marked > limit) {
        int oldest = -1;
        for (int e = 0; e < kMaxSpellMarks; ++e) {
            if (g_spell_marks[e].unit &&
                (oldest < 0 || g_spell_marks[e].order < g_spell_marks[oldest].order)) {
                oldest = e;
            }
        }
        if (oldest < 0) {
            break;
        }
        RemoveSpellMark(g_spell_marks[oldest].unit, rule);
        g_spell_marks[oldest] = {};
        --marked;
        SpellMarkLog("spell_cancel: oldest mark removed (limit)");
    }
}

void SpellCancelAfterTrigger(const void* ability, void* caster) {
    if (!g_spell_cancel_any || !caster || !ability) {
        return;
    }
    const int rule = SpellMarkLimitRule(ability);
    if (rule < 0) {
        return;
    }
    const int slot = g_spell_mark_limit_next;
    g_spell_mark_limit_next = (slot + 1) % kMaxSpellMarkLimitPending;
    SpellMarkLimitPending& p = g_spell_mark_limit_pending[slot];
    p = {rule, caster, 0};
    if (!ReadCharacterGeneration(caster, &p.generation) ||
        !QueueGameCallback(caster, &RunSpellMarkLimit, static_cast<std::uintptr_t>(slot))) {
        p = {};
    }
}

void RunHitSelf(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxHitSelfPending)) {
        return;
    }
    HitSelfPending p = g_hit_self_pending[payload];
    g_hit_self_pending[payload] = {};
    if (!p.unit || !StandOrderUnitLive(p.unit, p.generation) || !UnitAliveOnBoard(p.unit) ||
        !g_original_receive_damage) {
        return;
    }
    int strength = 0;
    if (!ReadAt(p.unit, kCharacterStrStatOffset, &strength) || strength <= 0) {
        return;
    }
    void* source_object = FindCharacterTacticsObject(p.unit);
    if (!source_object) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, kDamageInstanceBytes);
    *reinterpret_cast<void**>(instance) = source_object;
    *reinterpret_cast<void**>(instance + 0x10) = p.unit;
    *reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset) = 1;
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = strength;
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    instance[0x5C] = static_cast<unsigned char>(instance[0x5C] & ~0x20);
    g_hit_self_running = true;
    GatedReceiveDamage(p.unit, instance);
    g_hit_self_running = false;
    char text[96];
    wsprintfA(text, "hit_self: a marked unit hit itself for %d", strength);
    SpellMarkLog(text);
}

void* g_hit_self_last_attacker = nullptr;
ULONGLONG g_hit_self_last_time = 0;

void HitSelfOnHit(void* victim, const void* damage_instance) {
    if (!g_hit_self_any || g_hit_self_running || !StandRealHit(victim, damage_instance)) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim || attacker != g_current_turn_character) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (attacker == g_hit_self_last_attacker && now < g_hit_self_last_time + kStandReactWindowMs) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "hit_self") || MarkStacks(attacker, rule.passive) <= 0 ||
            !UnitOwnsRuleListId(victim, rule.args, "victims")) {
            continue;
        }
        const int slot = g_hit_self_next;
        g_hit_self_next = (slot + 1) % kMaxHitSelfPending;
        HitSelfPending& p = g_hit_self_pending[slot];
        p = {attacker, 0};
        if (!ReadCharacterGeneration(attacker, &p.generation) ||
            !QueueGameCallback(attacker, &RunHitSelf, static_cast<std::uintptr_t>(slot))) {
            p = {};
            return;
        }
        g_hit_self_last_attacker = attacker;
        g_hit_self_last_time = now;
        return;
    }
}

int CountPlayerCatsOnBoard(void* reference) {
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int count = CollectBoardUnits(reference, units, kMaxUnits);
    int cats = 0;
    for (int u = 0; u < count; ++u) {
        int faction = -1;
        if (units[u] && ShieldUnitCatData(units[u]) &&
            ReadAt(units[u], kCharacterFactionOffset, &faction) && (faction == 0 || faction == 1)) {
            ++cats;
        }
    }
    return cats;
}

void ChapterStatusTurnBegin(void* character) {
    if (!g_chapter_status_any || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (!battle || battle == g_chapter_status_battle) {
        return;
    }
    g_chapter_status_battle = battle;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    int count = -1;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        char chapter[48] = {};
        char status[kIdBufSize] = {};
        if (!TextEquals(rule.type, "chapter_status") ||
            !GetRuleArg(rule.args, "chapter", chapter, sizeof(chapter)) ||
            !GetRuleArg(rule.args, "status", status, sizeof(status)) || !status[0] ||
            !TextEquals(chapter, g_map_chapter)) {
            continue;
        }
        if (CountPlayerCatsOnBoard(character) < RuleArgInt(rule.args, "min_cats", 2)) {
            SpellMarkLog("chapter_status: too few cats this battle");
            continue;
        }
        if (count < 0) {
            count = CollectBoardUnits(character, units, kMaxUnits);
        }
        for (int u = 0; u < count; ++u) {
            if (units[u] && OwnerHasId(units[u], rule.passive)) {
                DispatchStatusThroughChain(units[u], status, 1, units[u]);
                char text[320];
                wsprintfA(text, "chapter_status: %s gets %s", rule.passive, status);
                SpellMarkLog(text);
            }
        }
    }
}
