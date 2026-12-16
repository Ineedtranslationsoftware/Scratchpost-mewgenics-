struct StatusTickRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    PassiveValue per_turn[2];
    PassiveValue min_val;
    PassiveValue max_val;
    bool has_min;
    bool has_max;
    bool on_end;
};
ScratchpostList<StatusTickRule> g_status_tick_rules = {};
int& g_status_tick_count = g_status_tick_rules.count;

enum ThresholdMode : unsigned char { kThreshAtLeast = 0, kThreshAtMost = 1, kThreshEqual = 2 };
enum ThresholdWhen : unsigned char { kThreshAny = 0, kThreshStart = 1, kThreshEnd = 2, kThreshChange = 3 };

struct StatusChangeRule {
    char passive[kIdBufSize];
    int tier;
    char status[kIdBufSize];
    PassiveValue at[2];
    ThresholdMode mode;
    ThresholdWhen when;
    bool once_per_battle;
    bool once_per_turn;
    OpenEffectList effects;
};
ScratchpostList<StatusChangeRule> g_status_threshold_rules = {};
int& g_status_threshold_count = g_status_threshold_rules.count;

struct StatusThresholdSeen {
    void* unit;
    void* battle;
    int rule;
    unsigned turn;
    bool fired_battle;
};
constexpr int kMaxStatusThresholdSeen = 64;
StatusThresholdSeen g_status_threshold_seen[kMaxStatusThresholdSeen] = {};
int g_status_threshold_seen_next = 0;
int g_status_threshold_depth = 0;

struct ShieldOnlyPassiveRule {
    char passive[kIdBufSize];
    bool carry_over;
};
ScratchpostList<ShieldOnlyPassiveRule> g_shield_only_passives = {};
int& g_shield_only_passive_count = g_shield_only_passives.count;

void BuildStatusResourceRules() {
    g_status_tick_rules.Clear();
    g_status_threshold_rules.Clear();
    g_shield_only_passives.Clear();
    MemoryZeroBytes(g_status_threshold_seen, sizeof(g_status_threshold_seen));

    static const char* const kStatusChangeRes[] = {
        "status", "at", "at1", "at2", "mode", "when", "once_per_battle", "once_per_turn"
    };

    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) continue;

        if (TextEquals(rule.type, "status_tick")) {
            StatusTickRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            out.per_turn[0] = ParsePassiveValueTiered(rule.args, "per_turn1", "per_turn", 0);
            out.per_turn[1] = ParsePassiveValueTiered(rule.args, "per_turn2", "per_turn", out.per_turn[0].plain);
            if (!out.per_turn[1].expr[0] && out.per_turn[0].expr[0] &&
                !GetRuleArg(rule.args, "per_turn2", nullptr, 0)) {
                out.per_turn[1] = out.per_turn[0];
            }
            char buf[64] = {};
            if (GetRuleArg(rule.args, "min", buf, sizeof(buf)) && buf[0]) {
                out.has_min = true;
                out.min_val = ParsePassiveValue(rule.args, "min", 0);
            }
            if (GetRuleArg(rule.args, "max", buf, sizeof(buf)) && buf[0]) {
                out.has_max = true;
                out.max_val = ParsePassiveValue(rule.args, "max", 0);
            }
            char when[24] = {};
            if (!GetRuleArg(rule.args, "at", when, sizeof(when))) {
                GetRuleArg(rule.args, "when", when, sizeof(when));
            }
            out.on_end = TextEquals(when, "end") || TextEquals(when, "turn_end");
            if (out.status[0] && (PassiveValueActive(out.per_turn[0]) || PassiveValueActive(out.per_turn[1]))) {
                g_status_tick_rules.Push(out);
            }
        } else if (TextEquals(rule.type, "on_status_change")) {
            StatusChangeRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = RuleArgInt(rule.args, "tier", 0);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            out.at[0] = ParsePassiveValueTiered(rule.args, "at1", "at", 1);
            out.at[1] = ParsePassiveValueTiered(rule.args, "at2", "at", out.at[0].plain);
            if (!out.at[1].expr[0] && out.at[0].expr[0] &&
                !GetRuleArg(rule.args, "at2", nullptr, 0)) {
                out.at[1] = out.at[0];
            }
            char mode[24] = {};
            GetRuleArg(rule.args, "mode", mode, sizeof(mode));
            if (TextEquals(mode, "at_most") || TextEquals(mode, "less_or_equal")) out.mode = kThreshAtMost;
            else if (TextEquals(mode, "equal")) out.mode = kThreshEqual;
            else out.mode = kThreshAtLeast;

            char when[24] = {};
            GetRuleArg(rule.args, "when", when, sizeof(when));
            if (TextEquals(when, "start") || TextEquals(when, "turn_start")) out.when = kThreshStart;
            else if (TextEquals(when, "end") || TextEquals(when, "turn_end")) out.when = kThreshEnd;
            else if (TextEquals(when, "change") || TextEquals(when, "on_change")) out.when = kThreshChange;
            else out.when = kThreshAny;

            out.once_per_battle = RuleArgBool(rule.args, "once_per_battle", false);
            out.once_per_turn = RuleArgBool(rule.args, "once_per_turn", false);
            ParseOpenEffects(rule.args, kStatusChangeRes, 8, &out.effects);
            if (out.status[0] && out.effects.count > 0) {
                g_status_threshold_rules.Push(out);
            }
        } else if (TextEquals(rule.type, "shield_only_health")) {
            ShieldOnlyPassiveRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.carry_over = RuleArgBool(rule.args, "carry_over", true);
            g_shield_only_passives.Push(out);
        }
    }
}

void StatusTickOnTurn(void* unit, bool on_end) {
    if (g_status_tick_count <= 0 || !unit || UnitIsDead(unit)) return;
    for (int i = 0; i < g_status_tick_count; ++i) {
        const StatusTickRule& r = g_status_tick_rules[i];
        if (r.on_end != on_end) continue;
        int level = 1;
        if (!CharacterHasPassive(unit, r.passive, &level)) continue;
        const int delta = EvalPassiveValue(r.per_turn[level >= 2 ? 1 : 0], unit, level);
        if (delta == 0) continue;
        const int have = ReadUnitStatusStacksAny(unit, r.status);
        int target = have + delta;
        if (r.has_min) {
            const int lo = EvalPassiveValue(r.min_val, unit, level);
            if (target < lo) target = lo;
        }
        if (r.has_max) {
            const int hi = EvalPassiveValue(r.max_val, unit, level);
            if (target > hi) target = hi;
        }
        if (target < 0) target = 0;
        const int change = target - have;
        if (change > 0) {
            DispatchStatusThroughChain(unit, r.status, change, unit);
        } else if (change < 0) {
            if (DispatchVanillaEffect(unit, r.status, change, unit)) {
                TrackStatusEffect(unit, r.status, change);
            }
        }
    }
}

StatusThresholdSeen* FindStatusThresholdSeen(void* unit, int rule_idx, bool create) {
    void* battle = ReadBattleKey(unit);
    for (StatusThresholdSeen& s : g_status_threshold_seen) {
        if (s.unit == unit && s.battle == battle && s.rule == rule_idx) return &s;
    }
    if (!create) return nullptr;
    StatusThresholdSeen& slot = g_status_threshold_seen[g_status_threshold_seen_next];
    g_status_threshold_seen_next = (g_status_threshold_seen_next + 1) % kMaxStatusThresholdSeen;
    slot = {unit, battle, rule_idx, 0, false};
    return &slot;
}

void StatusThresholdCheck(void* unit, ThresholdWhen event_when, const char* changed_status = nullptr) {
    if (g_status_threshold_count <= 0 || !unit || UnitIsDead(unit) || g_status_threshold_depth > 2) return;
    ++g_status_threshold_depth;
    for (int i = 0; i < g_status_threshold_count; ++i) {
        const StatusChangeRule& r = g_status_threshold_rules[i];
        if (r.when != kThreshAny && r.when != event_when) continue;
        if (changed_status && changed_status[0] && !TextEquals(r.status, changed_status)) continue;
        int level = 1;
        if (!CharacterHasPassive(unit, r.passive, &level) ||
            !TriggerTierMatches(r.tier, level)) continue;
        const int have = ReadUnitStatusStacksAny(unit, r.status);
        const int target = EvalPassiveValue(r.at[level >= 2 ? 1 : 0], unit, level);
        const bool pass = (r.mode == kThreshAtMost) ? (have <= target)
                          : (r.mode == kThreshEqual) ? (have == target)
                                                     : (have >= target);
        if (!pass) continue;

        StatusThresholdSeen* seen = FindStatusThresholdSeen(unit, i, true);
        if (seen) {
            if (r.once_per_battle && seen->fired_battle) continue;
            if (r.once_per_turn && seen->turn == g_turn_number) continue;
            seen->fired_battle = true;
            seen->turn = g_turn_number;
        }

        OpenEffectContext ctx = {};
        ctx.self = unit;
        ctx.other = unit;
        ctx.tier = level;
        RunOpenEffects(r.effects, ctx);
    }
    --g_status_threshold_depth;
}

bool HasShieldOnlyPassiveRule() {
    return g_shield_only_passive_count > 0;
}

bool UnitHasShieldOnlyPassive(void* character, bool* carry_over_out) {
    if (g_shield_only_passive_count <= 0 || !character) return false;
    for (int i = 0; i < g_shield_only_passive_count; ++i) {
        if (CharacterHasPassive(character, g_shield_only_passives[i].passive, nullptr)) {
            if (carry_over_out) *carry_over_out = g_shield_only_passives[i].carry_over;
            return true;
        }
    }
    return false;
}

void ShieldOnlyHealthTurnBegin(void* character) {
    if (g_shield_only_passive_count <= 0 || !character || UnitIsDead(character)) return;
    for (int i = 0; i < g_shield_only_passive_count; ++i) {
        const ShieldOnlyPassiveRule& r = g_shield_only_passives[i];
        if (!CharacterHasPassive(character, r.passive, nullptr)) continue;
        ShieldCarryEntry* entry = FindShieldCarry(character);
        if (!entry) return;
        if (SameShieldBattle(entry->grid, entry->started_character, character)) return;
        if (!r.carry_over) entry->carry = -1;
        ShieldHealthStart(character);
        return;
    }
}
