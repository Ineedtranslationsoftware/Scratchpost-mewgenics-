struct UnitDamageBlockState {
    void* unit;
    void* battle;
    unsigned until_turn;
    int until_round;
    int mode;
};
constexpr int kMaxUnitDamageBlocks = 32;
UnitDamageBlockState g_unit_damage_blocks[kMaxUnitDamageBlocks] = {};
int g_unit_damage_block_next = 0;

void BlockUnitDamageUntil(void* unit, int mode) {
    if (!unit || mode <= 0) return;
    void* battle = ReadBattleKey(unit);
    UnitDamageBlockState* slot = nullptr;
    for (UnitDamageBlockState& b : g_unit_damage_blocks) {
        if (b.unit == unit && b.battle == battle) { slot = &b; break; }
    }
    if (!slot) {
        slot = &g_unit_damage_blocks[g_unit_damage_block_next];
        g_unit_damage_block_next = (g_unit_damage_block_next + 1) % kMaxUnitDamageBlocks;
    }
    slot->unit = unit;
    slot->battle = battle;
    slot->mode = mode;
    slot->until_turn = g_turn_number;
    slot->until_round = BattleRound(unit);
}

bool UnitDamageBlockedNow(void* unit) {
    if (!unit) return false;
    void* battle = ReadBattleKey(unit);
    for (UnitDamageBlockState& b : g_unit_damage_blocks) {
        if (b.unit != unit || b.battle != battle || b.mode <= 0) continue;
        if (b.mode == 1 && b.until_turn == g_turn_number) return true;
        if (b.mode == 2 && b.until_round == BattleRound(unit)) return true;
        b.mode = 0;
    }
    return false;
}

void FleeUnitWithAbility(void* unit, void* attacker, const char* move_id) {
    if (!unit || !move_id || !move_id[0] || UnitIsDead(unit)) return;
    void* tactics = FindCharacterTacticsObject(unit);
    BoardPosition my_pos = {};
    int w = 0, h = 0;
    if (!tactics || !ReadTacticsPosition(tactics, &my_pos) || !ReadTacticsGridSize(unit, &w, &h)) return;
    BoardPosition foe_pos = my_pos;
    if (attacker) {
        void* at = FindCharacterTacticsObject(attacker);
        if (at) ReadTacticsPosition(at, &foe_pos);
    }
    BoardPosition best = my_pos;
    int best_dist = -1;
    static const int dx[4] = {1, -1, 0, 0};
    static const int dy[4] = {0, 0, 1, -1};
    for (int d = 0; d < 4; ++d) {
        for (int step = 1; step <= 6; ++step) {
            BoardPosition cand = {my_pos.x + dx[d] * step, my_pos.y + dy[d] * step};
            if (cand.x < 0 || cand.y < 0 || cand.x >= w || cand.y >= h) break;
            if (FindCharacterAtPosition(unit, cand) != nullptr) continue;
            const int dist = std::abs(cand.x - foe_pos.x) + std::abs(cand.y - foe_pos.y);
            if (dist > best_dist) { best_dist = dist; best = cand; }
        }
    }
    if (best.x != my_pos.x || best.y != my_pos.y) {
        CastUnitAbilityAt(unit, move_id, best);
    }
}

constexpr int kMaxPassiveGateLines = 8;
struct PassiveHealthGateRule {
    char passive[kIdBufSize];
    int lines[kMaxPassiveGateLines];
    int line_count;
    bool percent_mode;
    bool shield;
};
ScratchpostList<PassiveHealthGateRule> g_passive_health_gates = {};
int& g_passive_health_gate_count = g_passive_health_gates.count;

struct OnHealthGateCrossedRule {
    char passive[kIdBufSize];
    int tier;
    OpenEffectList effects;
};
ScratchpostList<OnHealthGateCrossedRule> g_on_health_gate_rules = {};
int& g_on_health_gate_count = g_on_health_gate_rules.count;

struct PassiveGateUnitState {
    void* unit;
    void* battle;
    std::uint64_t gen;
    int rule;
    int reached;
};
constexpr int kMaxPassiveGateStates = 32;
PassiveGateUnitState g_passive_gate_states[kMaxPassiveGateStates] = {};
int g_passive_gate_state_next = 0;

ScratchpostList<PassiveIdRule> g_ai_controlled_passives = {};
int& g_ai_controlled_count = g_ai_controlled_passives.count;
ScratchpostList<PassiveIdRule> g_hostile_to_all_passives = {};
int& g_hostile_to_all_count = g_hostile_to_all_passives.count;

struct SinkVisualRule {
    char passive[kIdBufSize];
    char shroud[16];
    int depth;
};
ScratchpostStableList<SinkVisualRule, 32> g_sink_visual_rules = {};
int& g_sink_visual_count = g_sink_visual_rules.count;

ScratchpostList<PassiveIdRule> g_untargetable_rules = {};
int& g_untargetable_count = g_untargetable_rules.count;

struct DoubleDeathPartRule {
    char passive[kIdBufSize];
    int side;
};
ScratchpostList<DoubleDeathPartRule> g_double_death_parts = {};
int& g_double_death_part_count = g_double_death_parts.count;

struct CounterspellMarkRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    int consume;
};
ScratchpostList<CounterspellMarkRule> g_counterspell_marks = {};
int& g_counterspell_mark_count = g_counterspell_marks.count;

struct OnCounterspellRule {
    char passive[kIdBufSize];
    int tier;
    OpenEffectList effects;
};
ScratchpostList<OnCounterspellRule> g_on_counterspell_rules = {};
int& g_on_counterspell_count = g_on_counterspell_rules.count;

void BuildEncounterPartRules() {
    g_passive_health_gates.Clear();
    g_on_health_gate_rules.Clear();
    g_ai_controlled_passives.Clear();
    g_hostile_to_all_passives.Clear();
    g_sink_visual_rules.Clear();
    g_untargetable_rules.Clear();
    g_double_death_parts.Clear();
    g_counterspell_marks.Clear();
    g_on_counterspell_rules.Clear();
    MemoryZeroBytes(g_passive_gate_states, sizeof(g_passive_gate_states));
    MemoryZeroBytes(g_unit_damage_blocks, sizeof(g_unit_damage_blocks));

    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) continue;
        const int rtier = RuleArgInt(rule.args, "tier", 0);

        if (TextEquals(rule.type, "health_damage_gate")) {
            PassiveHealthGateRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            char text[256] = {};
            char parts[kMaxPassiveGateLines][kIdBufSize] = {};
            if (GetRuleArg(rule.args, "lines", text, sizeof(text))) {
                const int n = SplitRuleList(text, parts, kMaxPassiveGateLines);
                for (int p = 0; p < n; ++p) {
                    int val = 0;
                    for (const char* c = parts[p]; *c >= '0' && *c <= '9' && val < 1000000; ++c) {
                        val = val * 10 + (*c - '0');
                    }
                    if (val > 0) out.lines[out.line_count++] = val;
                }
            }
            char mode[16] = {};
            GetRuleArg(rule.args, "mode", mode, sizeof(mode));
            out.percent_mode = !TextEquals(mode, "flat");
            out.shield = RuleArgBool(rule.args, "shield", false);
            if (out.line_count > 0 || out.shield) g_passive_health_gates.Push(out);
        } else if (TextEquals(rule.type, "on_health_gate_crossed")) {
            OnHealthGateCrossedRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            ParseOpenEffects(rule.args, nullptr, 0, &out.effects);
            if (out.effects.count > 0) g_on_health_gate_rules.Push(out);
        } else if (TextEquals(rule.type, "ai_controlled")) {
            PassiveIdRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            g_ai_controlled_passives.Push(out);
        } else if (TextEquals(rule.type, "hostile_to_all")) {
            PassiveIdRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            g_hostile_to_all_passives.Push(out);
        } else if (TextEquals(rule.type, "sink_visual")) {
            SinkVisualRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "shroud", out.shroud, sizeof(out.shroud));
            out.depth = RuleArgInt(rule.args, "depth", 100);
            if (out.depth < 0) out.depth = 0;
            g_sink_visual_rules.Push(out);
        } else if (TextEquals(rule.type, "untargetable_to_enemies")) {
            PassiveIdRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            g_untargetable_rules.Push(out);
        } else if (TextEquals(rule.type, "double_death")) {
            DoubleDeathPartRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            char side[16] = {};
            GetRuleArg(rule.args, "side", side, sizeof(side));
            if (TextEquals(side, "allies")) out.side = 1;
            else if (TextEquals(side, "enemies")) out.side = 2;
            else if (TextEquals(side, "any")) out.side = 3;
            else out.side = 0;
            g_double_death_parts.Push(out);
        } else if (TextEquals(rule.type, "counterspell_mark")) {
            CounterspellMarkRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            out.consume = RuleArgInt(rule.args, "consume", 1);
            g_counterspell_marks.Push(out);
        } else if (TextEquals(rule.type, "on_counterspell")) {
            OnCounterspellRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            ParseOpenEffects(rule.args, nullptr, 0, &out.effects);
            if (out.effects.count > 0) g_on_counterspell_rules.Push(out);
        }
    }
}

int PassiveGateRuleForUnit(void* unit) {
    if (!unit || g_passive_health_gate_count <= 0) return -1;
    for (int i = 0; i < g_passive_health_gate_count; ++i) {
        if (CharacterHasPassive(unit, g_passive_health_gates[i].passive, nullptr)) return i;
    }
    return -1;
}

PassiveGateUnitState* FindPassiveGateState(void* unit, int rule_idx, bool create) {
    void* battle = ReadBattleKey(unit);
    std::uint64_t gen = 0;
    ReadCharacterGeneration(unit, &gen);
    for (PassiveGateUnitState& st : g_passive_gate_states) {
        if (st.unit == unit && st.battle == battle && st.gen == gen && st.rule == rule_idx) return &st;
    }
    if (!create) return nullptr;
    PassiveGateUnitState& slot = g_passive_gate_states[g_passive_gate_state_next];
    g_passive_gate_state_next = (g_passive_gate_state_next + 1) % kMaxPassiveGateStates;
    slot = {unit, battle, gen, rule_idx, 0};
    return &slot;
}

int PassiveGateThresholdHp(void* unit, const PassiveHealthGateRule& r, int index) {
    if (index < 0 || index >= r.line_count) return 0;
    if (!r.percent_mode) return r.lines[index];
    int max_hp = 0;
    if (!ReadAt(unit, kCharacterMaxHealthOffset, &max_hp) || max_hp <= 0) return 0;
    int hp = (max_hp * r.lines[index] + 99) / 100;
    return hp < 1 ? 1 : hp;
}

void FireOnHealthGateCrossed(void* unit, void* attacker) {
    if (!unit || g_on_health_gate_count <= 0) return;
    for (int i = 0; i < g_on_health_gate_count; ++i) {
        const OnHealthGateCrossedRule& r = g_on_health_gate_rules[i];
        int level = 1;
        if (!CharacterHasPassive(unit, r.passive, &level) || !TriggerTierMatches(r.tier, level)) continue;
        OpenEffectContext ctx = {};
        ctx.self = unit;
        ctx.other = attacker ? attacker : unit;
        ctx.tier = level;
        RunOpenEffects(r.effects, ctx);
    }
}

const void* PassiveHealthGateFilter(void* unit, const void* damage_instance, unsigned char* buffer) {
    if (!unit || !damage_instance || !buffer || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (amount <= 0) return damage_instance;
    if (UnitDamageBlockedNow(unit)) {
        if (buffer != damage_instance) MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
        *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = 0;
        return buffer;
    }
    return damage_instance;
}

struct PassiveGateWatch {
    bool active;
    int rule;
    int shield_before;
    int hp_before;
    int next_hp_line;
    bool watch_shield;
};

PassiveGateWatch PassiveHealthGateBefore(void* unit) {
    PassiveGateWatch w = {};
    if (!unit || g_passive_health_gate_count <= 0 || UnitIsDead(unit) ||
        !IsReadableAddress(static_cast<const char*>(unit) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(unit) + 0x4C2) != 0) {
        return w;
    }
    const int ridx = PassiveGateRuleForUnit(unit);
    if (ridx < 0) return w;
    PassiveGateUnitState* st = FindPassiveGateState(unit, ridx, true);
    if (!st) return w;
    const PassiveHealthGateRule& r = g_passive_health_gates[ridx];
    const int hp = ReadCurrentHealth(unit);
    const int total = ReadHealthPlusShield(unit);
    const int sh = total > hp ? total - hp : 0;

    w.active = true;
    w.rule = ridx;
    w.hp_before = hp;
    w.shield_before = sh;
    if (r.shield && sh > 0) {
        w.watch_shield = true;
    } else if (st->reached < r.line_count) {
        int line_hp = PassiveGateThresholdHp(unit, r, st->reached);
        while (st->reached < r.line_count && hp <= line_hp) {
            ++st->reached;
            line_hp = PassiveGateThresholdHp(unit, r, st->reached);
        }
        if (st->reached < r.line_count && line_hp > 0 && hp > line_hp) {
            w.next_hp_line = line_hp;
        }
    }
    return w;
}

void PassiveHealthGateAfter(void* unit, const PassiveGateWatch& w, void* attacker) {
    if (!w.active || !unit) return;
    PassiveGateUnitState* st = FindPassiveGateState(unit, w.rule, false);
    if (!st) return;
    const int hp_after = ReadCurrentHealth(unit);
    const int total_after = ReadHealthPlusShield(unit);
    const int sh_after = total_after > hp_after ? total_after - hp_after : 0;

    bool crossed = false;
    if (w.watch_shield && w.shield_before > 0 && sh_after <= 0) {
        if (hp_after < w.hp_before) WriteCurrentHealth(unit, w.hp_before);
        crossed = true;
    } else if (w.next_hp_line > 0 && hp_after < w.next_hp_line) {
        WriteCurrentHealth(unit, w.next_hp_line);
        ++st->reached;
        crossed = true;
    }
    if (crossed) {
        FireOnHealthGateCrossed(unit, attacker);
    }
}

void PassiveHealthGateTurnBegin(void* unit) {
    if (!unit) return;
    UnitDamageBlockedNow(unit);
}

bool UnitAiControlledByPassive(void* unit) {
    if (g_ai_controlled_count <= 0 || !unit) return false;
    for (int i = 0; i < g_ai_controlled_count; ++i) {
        if (CharacterHasPassive(unit, g_ai_controlled_passives[i].passive, nullptr)) return true;
    }
    return false;
}

bool UnitHostileToAllByPassive(void* a, void* b) {
    if (g_hostile_to_all_count <= 0 || !a || !b || a == b) return false;
    for (int i = 0; i < g_hostile_to_all_count; ++i) {
        if (CharacterHasPassive(a, g_hostile_to_all_passives[i].passive, nullptr) ||
            CharacterHasPassive(b, g_hostile_to_all_passives[i].passive, nullptr)) {
            return true;
        }
    }
    return false;
}

bool AiControlledActive(void* character) {
    return UnitAiControlledByPassive(character);
}

bool HostileToAllOverride(void* a, void* b, bool* out) {
    if (!UnitHostileToAllByPassive(a, b)) return false;
    if (out) *out = true;
    return true;
}

bool PassiveSubmergeVisual(void* character, const char** shroud_out, int* depth_out) {
    if (g_sink_visual_count <= 0 || !character || UnitIsDead(character)) return false;
    for (int i = 0; i < g_sink_visual_count; ++i) {
        if (CharacterHasPassive(character, g_sink_visual_rules[i].passive, nullptr)) {
            if (shroud_out) *shroud_out = g_sink_visual_rules[i].shroud;
            if (depth_out) *depth_out = g_sink_visual_rules[i].depth;
            return true;
        }
    }
    return false;
}

bool PassiveSubmergeHidden(void* target) {
    if (g_untargetable_count <= 0 || !target || UnitIsDead(target)) return false;
    bool owned = false;
    for (int i = 0; i < g_untargetable_count; ++i) {
        if (CharacterHasPassive(target, g_untargetable_rules[i].passive, nullptr)) {
            owned = true;
            break;
        }
    }
    if (!owned) return false;
    void* turn = g_panel_turn_unit;
    CharacterIsEnemyFn orig = g_original_character_is_enemy;
    return turn && turn != target && orig && orig(turn, target, 0);
}

void DoubleDeathPartOnUnitDied(void* unit, void* killer) {
    if (g_double_death_part_count <= 0 || !unit || g_double_death_depth > 8 ||
        !g_death_event_build || !g_for_each_passive || !g_function_destroy) {
        return;
    }
    bool trigger = false;
    for (int i = 0; i < g_double_death_part_count && !trigger; ++i) {
        const DoubleDeathPartRule& r = g_double_death_parts[i];
        if ((r.side == 0 || r.side == 1 || r.side == 3) && CharacterHasPassive(unit, r.passive, nullptr)) {
            trigger = true;
        }
    }
    if (!trigger) {
        void* units[128];
        const int n = CollectBoardUnits(unit, units, 128);
        CharacterIsEnemyFn is_enemy = g_original_character_is_enemy;
        for (int u = 0; u < n && !trigger; ++u) {
            void* holder = units[u];
            if (!holder || holder == unit || UnitIsDead(holder) || ReadCurrentHealth(holder) <= 0) continue;
            const bool enemy = is_enemy && is_enemy(holder, unit, 0);
            for (int i = 0; i < g_double_death_part_count && !trigger; ++i) {
                const DoubleDeathPartRule& r = g_double_death_parts[i];
                if (r.side == 0) continue;
                if (r.side == 1 && enemy) continue;
                if (r.side == 2 && !enemy) continue;
                if (CharacterHasPassive(holder, r.passive, nullptr)) trigger = true;
            }
        }
    }
    if (!trigger) return;
    ++g_double_death_depth;
    void* k = killer;
    void* killers = nullptr;
    void* captures[2] = {&k, &killers};
    alignas(16) unsigned char event[0x40] = {};
    g_death_event_build(event, captures);
    g_for_each_passive(unit, event);
    g_function_destroy(event);
    --g_double_death_depth;
}

void CounterspellMarkDecision(void* controller, void* turn_action) {
    if (g_counterspell_mark_count <= 0 || !controller || !turn_action) return;
    char* action = static_cast<char*>(turn_action);
    if (!IsWritableAddress(action, kTurnActionFreeFlagOffset + 1) ||
        *reinterpret_cast<int*>(action) != kTurnActionCastAbility ||
        action[kTurnActionFreeFlagOffset] != 0) {
        return;
    }
    void* ability = *reinterpret_cast<void**>(action + kTurnActionAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x710) || !StandCounterTestsReady() ||
        g_ability_counter_exempt(ability) || !g_ability_is_spell(ability)) {
        return;
    }
    void* caster = AbilityCaster(ability);
    if (!caster) caster = g_current_turn_character;
    if (!caster || UnitIsDead(caster)) return;

    void* units[128] = {};
    const int unit_count = CollectBoardUnits(caster, units, 128);
    CharacterIsEnemyFn is_enemy = g_original_character_is_enemy;

    for (int i = 0; i < g_counterspell_mark_count; ++i) {
        const CounterspellMarkRule& r = g_counterspell_marks[i];
        if (r.status[0] && ReadUnitStatusStacksAny(caster, r.status) <= 0) continue;
        void* owner = nullptr;
        if (CharacterHasPassive(caster, r.passive, nullptr)) {
            owner = caster;
        } else if (r.status[0]) {
            for (int u = 0; u < unit_count; ++u) {
                void* cand = units[u];
                if (!cand || cand == caster || UnitIsDead(cand)) continue;
                if (is_enemy && !is_enemy(cand, caster, 0)) continue;
                if (CharacterHasPassive(cand, r.passive, nullptr)) { owner = cand; break; }
            }
        }
        if (!owner) continue;

        void* const* vtable = *reinterpret_cast<void* const* const*>(ability);
        if (!vtable || !IsReadableAddress(vtable + kAbilityPayCostSlot, sizeof(void*)) ||
            !IsExecutableAddress(vtable[kAbilityPayCostSlot], 16)) {
            return;
        }
        reinterpret_cast<AbilityPayCostFn>(vtable[kAbilityPayCostSlot])(ability);
        *reinterpret_cast<int*>(action) = kTurnActionNothing;
        if (r.status[0] && r.consume > 0) {
            const int have = ReadUnitStatusStacksAny(caster, r.status);
            const int take = r.consume < have ? r.consume : have;
            if (take > 0 && DispatchVanillaEffect(caster, r.status, -take)) {
                TrackStatusEffect(caster, r.status, -take);
            }
        }
        for (int k = 0; k < g_on_counterspell_count; ++k) {
            const OnCounterspellRule& cr = g_on_counterspell_rules[k];
            int level = 1;
            if (!CharacterHasPassive(owner, cr.passive, &level) || !TriggerTierMatches(cr.tier, level)) continue;
            OpenEffectContext ctx = {};
            ctx.self = owner;
            ctx.other = caster;
            ctx.tier = level;
            RunOpenEffects(cr.effects, ctx);
        }
        return;
    }
}

struct BurstFlight {
    void* projectile;
    void* ability;
    bool is_child;
    bool burst_done;
    int damage;
    char burst_ability[kIdBufSize];
    ULONGLONG seen;
};
constexpr int kMaxBurstFlights = 32;
BurstFlight g_burst_flights[kMaxBurstFlights] = {};
const BurstFlight* g_burst_active_child = nullptr;

BurstFlight* FindBurstFlight(void* projectile) {
    for (BurstFlight& f : g_burst_flights) {
        if (f.projectile == projectile) return &f;
    }
    return nullptr;
}

BurstFlight* NewBurstFlight(void* projectile) {
    const ULONGLONG now = GetTickCount64();
    BurstFlight* oldest = &g_burst_flights[0];
    for (BurstFlight& f : g_burst_flights) {
        if (!f.projectile) { f = {}; f.projectile = projectile; f.seen = now; return &f; }
        if (f.seen < oldest->seen) oldest = &f;
    }
    *oldest = {};
    oldest->projectile = projectile;
    oldest->seen = now;
    return oldest;
}

bool BurstBeforeProjectileUpdate(void* projectile) {
    g_burst_active_child = nullptr;
    if (!projectile || !IsReadableAddress(static_cast<char*>(projectile) + kProjectileAbilityOffset, sizeof(void*))) {
        return false;
    }
    BurstFlight* f = FindBurstFlight(projectile);
    if (!f) {
        void* ability = *reinterpret_cast<void**>(static_cast<char*>(projectile) + kProjectileAbilityOffset);
        const ScratchpostAbilityExtra* ex = ability ? ScratchpostExtras(ability) : nullptr;
        if (!ex || ex->burst_count <= 0) return false;
        f = NewBurstFlight(projectile);
        if (!f) return false;
        f->ability = ability;
        f->is_child = false;
        f->burst_done = false;
    }
    f->seen = GetTickCount64();
    if (f->is_child) g_burst_active_child = f;
    return true;
}

void BurstAfterProjectileUpdate(void* projectile) {
    g_burst_active_child = nullptr;
    BurstFlight* f = FindBurstFlight(projectile);
    if (!f) return;
    const char* p = static_cast<const char*>(projectile);
    const bool done = IsReadableAddress(p + kProjDoneOffset, sizeof(int)) &&
                      *reinterpret_cast<const int*>(p + kProjDoneOffset) != 0;
    if (!done) return;
    if (!f->is_child && !f->burst_done && g_projectile_bounce) {
        f->burst_done = true;
        const ScratchpostAbilityExtra* ex = ScratchpostExtras(f->ability);
        void* caster = SpiralCaster(f->ability);
        BoardPosition landed = {};
        ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(p + kProjDestTileOffset), &landed);
        void* direct = caster ? FindCharacterAtPosition(caster, landed) : nullptr;
        void* units[128] = {};
        const int n = caster ? CollectBoardUnits(caster, units, 128) : 0;
        BoardPosition picks[8] = {};
        int dists[8] = {};
        int pick_count = 0;
        for (int i = 0; i < n; ++i) {
            void* u = units[i];
            if (!u || u == caster || u == direct || UnitIsDead(u)) continue;
            if (ex->burst_enemies_only && g_vanilla_character_is_enemy &&
                !g_vanilla_character_is_enemy(caster, u, 0)) continue;
            void* tactics = FindCharacterTacticsObject(u);
            BoardPosition pos = {};
            if (!tactics || !ReadTacticsPosition(tactics, &pos)) continue;
            const int d = std::abs(pos.x - landed.x) + std::abs(pos.y - landed.y);
            if (ex->burst_range > 0 && d > ex->burst_range) continue;
            if (pick_count < ex->burst_count && pick_count < 8) {
                picks[pick_count] = pos; dists[pick_count] = d; ++pick_count;
            } else {
                int worst = 0;
                for (int k = 1; k < pick_count; ++k) if (dists[k] > dists[worst]) worst = k;
                if (d < dists[worst]) { picks[worst] = pos; dists[worst] = d; }
            }
        }
        char* name = static_cast<char*>(projectile) + kProjNameOffset;
        unsigned char saved[32];
        const SIZE_T clen = StringLength(ex->burst_clip);
        const bool swap = clen > 0 && clen <= 15 && IsWritableAddress(name, 32);
        if (swap) {
            MemoryCopyBytes(saved, name, sizeof(saved));
            MemoryZeroBytes(name, 16);
            MemoryCopyBytes(name, ex->burst_clip, clen);
            *reinterpret_cast<std::uint64_t*>(name + 0x10) = clen;
            *reinterpret_cast<std::uint64_t*>(name + 0x18) = 15;
        }
        for (int i = 0; i < pick_count; ++i) {
            void* child = g_projectile_bounce(projectile, PackBoardPosition(picks[i]));
            if (!child) continue;
            static_cast<char*>(child)[kProjOutboundOffset] = 0;
            static_cast<char*>(child)[kProjPiercingOffset] = 0;
            TwinNewAttackId(child);
            if (BurstFlight* cf = NewBurstFlight(child)) {
                cf->ability = f->ability;
                cf->is_child = true;
                cf->burst_done = true;
                cf->damage = ex->burst_damage;
                CopyRuleText(cf->burst_ability, sizeof(cf->burst_ability), ex->burst_ability);
            }
        }
        if (swap) MemoryCopyBytes(name, saved, sizeof(saved));
        f = FindBurstFlight(projectile);
    }
    if (f) f->projectile = nullptr;
}

bool BurstDamageOverride(int* amount_out) {
    if (!g_burst_active_child || !amount_out || g_burst_active_child->damage < 0) return false;
    *amount_out = g_burst_active_child->damage;
    return true;
}

void BurstAfterHit(void* victim, void* attacker) {
    if (!g_burst_active_child || !g_burst_active_child->burst_ability[0] || !victim || UnitIsDead(victim)) return;
    QueueReactionCast(attacker ? attacker : victim, victim, g_burst_active_child->burst_ability);
}
