struct StatusNonLethalRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
};
ScratchpostList<StatusNonLethalRule> g_status_non_lethal_rules = {};
int& g_status_non_lethal_count = g_status_non_lethal_rules.count;

struct MinStatusStacksRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    int min1;
    int min2;
    char min1_expr[32];
    char min2_expr[32];
};
ScratchpostList<MinStatusStacksRule> g_min_status_stacks_rules = {};
int& g_min_status_stacks_count = g_min_status_stacks_rules.count;

struct StatusDmgMultRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    int percent1;
    int percent2;
    bool enemies_only;
};
ScratchpostList<StatusDmgMultRule> g_status_dmg_mult_rules = {};
int& g_status_dmg_mult_count = g_status_dmg_mult_rules.count;

struct MissingStatusCapRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    int cap1;
    int cap2;
    bool enemies_only;
};
ScratchpostList<MissingStatusCapRule> g_missing_status_cap_rules = {};
int& g_missing_status_cap_count = g_missing_status_cap_rules.count;

struct ConsumeStatusOnHitRule {
    char passive[kIdBufSize];
    int tier;
    char status[kIdBufSize];
    int amount;
    bool on_self;
    bool enemies_only;
};
ScratchpostList<ConsumeStatusOnHitRule> g_consume_status_on_hit_rules = {};
int& g_consume_status_on_hit_count = g_consume_status_on_hit_rules.count;

struct KeepTempStatusRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
};
ScratchpostList<KeepTempStatusRule> g_keep_temp_status_rules = {};
int& g_keep_temp_status_count = g_keep_temp_status_rules.count;

struct MaxDamageTakenRule {
    char passive[kIdBufSize];
    int cap1;
    int cap2;
    int percent1;
    int percent2;
    int root1;
    int root2;
    char cap1_expr[32];
    char cap2_expr[32];
    char percent1_expr[32];
    char percent2_expr[32];
    char root1_expr[32];
    char root2_expr[32];
};
ScratchpostList<MaxDamageTakenRule> g_max_damage_taken_rules = {};
int& g_max_damage_taken_count = g_max_damage_taken_rules.count;

struct PassiveIdRule {
    char passive[kIdBufSize];
};
ScratchpostList<PassiveIdRule> g_immune_kill_effect_passives = {};
int& g_immune_kill_effect_count = g_immune_kill_effect_passives.count;

struct ScaleStatusRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    int percent1;
    int percent2;
    int add1;
    int add2;
    char percent1_expr[32];
    char percent2_expr[32];
    char add1_expr[32];
    char add2_expr[32];
};
ScratchpostList<ScaleStatusRule> g_scale_inflicted_rules = {};
int& g_scale_inflicted_count = g_scale_inflicted_rules.count;
ScratchpostList<ScaleStatusRule> g_scale_received_rules = {};
int& g_scale_received_count = g_scale_received_rules.count;

void BuildStatusDamagePartRules() {
    g_status_non_lethal_rules.Clear();
    g_min_status_stacks_rules.Clear();
    g_status_dmg_mult_rules.Clear();
    g_missing_status_cap_rules.Clear();
    g_consume_status_on_hit_rules.Clear();
    g_keep_temp_status_rules.Clear();
    g_max_damage_taken_rules.Clear();
    g_immune_kill_effect_passives.Clear();
    g_scale_inflicted_rules.Clear();
    g_scale_received_rules.Clear();

    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) continue;

        if (TextEquals(rule.type, "status_non_lethal")) {
            StatusNonLethalRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            if (!out.status[0]) CopyRuleText(out.status, sizeof(out.status), "*");
            g_status_non_lethal_rules.Push(out);
        } else if (TextEquals(rule.type, "min_status_stacks")) {
            MinStatusStacksRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            const PassiveValue v1 = ParsePassiveValueTiered(rule.args, "min1", "min", 0);
            const PassiveValue v2 = ParsePassiveValueTiered(rule.args, "min2", "min", v1.plain);
            out.min1 = v1.plain;
            out.min2 = v2.plain;
            CopyRuleText(out.min1_expr, sizeof(out.min1_expr), v1.expr);
            CopyRuleText(out.min2_expr, sizeof(out.min2_expr),
                         v2.expr[0] ? v2.expr : (GetRuleArg(rule.args, "min2", nullptr, 0) ? "" : v1.expr));
            if (out.status[0] && (out.min1 > 0 || out.min2 > 0 || out.min1_expr[0] || out.min2_expr[0])) {
                g_min_status_stacks_rules.Push(out);
            }
        } else if (TextEquals(rule.type, "status_damage_mult")) {
            StatusDmgMultRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            out.percent1 = RuleArgInt(rule.args, "percent1", RuleArgInt(rule.args, "percent", 100));
            out.percent2 = RuleArgInt(rule.args, "percent2", out.percent1);
            out.enemies_only = RuleArgBool(rule.args, "enemies_only", false);
            if (out.status[0] && (out.percent1 != 100 || out.percent2 != 100)) {
                g_status_dmg_mult_rules.Push(out);
            }
        } else if (TextEquals(rule.type, "missing_status_damage_cap")) {
            MissingStatusCapRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            out.cap1 = RuleArgInt(rule.args, "cap1", RuleArgInt(rule.args, "cap", 0));
            out.cap2 = RuleArgInt(rule.args, "cap2", out.cap1);
            out.enemies_only = RuleArgBool(rule.args, "enemies_only", true);
            if (out.status[0] && (out.cap1 > 0 || out.cap2 > 0)) {
                g_missing_status_cap_rules.Push(out);
            }
        } else if (TextEquals(rule.type, "consume_status_on_hit")) {
            ConsumeStatusOnHitRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = RuleArgInt(rule.args, "tier", 0);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            out.amount = RuleArgInt(rule.args, "amount", 0);
            char target_str[16] = {};
            GetRuleArg(rule.args, "target", target_str, sizeof(target_str));
            out.on_self = TextEquals(target_str, "self") || TextEquals(target_str, "attacker");
            out.enemies_only = RuleArgBool(rule.args, "enemies_only", false);
            if (out.status[0]) g_consume_status_on_hit_rules.Push(out);
        } else if (TextEquals(rule.type, "keep_temporary_status")) {
            KeepTempStatusRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            if (!out.status[0]) CopyRuleText(out.status, sizeof(out.status), "*");
            g_keep_temp_status_rules.Push(out);
        } else if (TextEquals(rule.type, "max_damage_taken")) {
            MaxDamageTakenRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            const PassiveValue c1 = ParsePassiveValueTiered(rule.args, "cap1", "cap", 0);
            const PassiveValue c2 = ParsePassiveValueTiered(rule.args, "cap2", "cap", c1.plain);
            const PassiveValue p1 = ParsePassiveValueTiered(rule.args, "percent1", "percent", 0);
            const PassiveValue p2 = ParsePassiveValueTiered(rule.args, "percent2", "percent", p1.plain);
            const PassiveValue r1 = ParsePassiveValueTiered(rule.args, "root1", "root", 0);
            const PassiveValue r2 = ParsePassiveValueTiered(rule.args, "root2", "root", r1.plain);
            out.cap1 = c1.plain; out.cap2 = c2.plain;
            out.percent1 = p1.plain; out.percent2 = p2.plain;
            out.root1 = r1.plain; out.root2 = r2.plain;
            CopyRuleText(out.cap1_expr, sizeof(out.cap1_expr), c1.expr);
            CopyRuleText(out.cap2_expr, sizeof(out.cap2_expr), c2.expr[0] ? c2.expr : (GetRuleArg(rule.args, "cap2", nullptr, 0) ? "" : c1.expr));
            CopyRuleText(out.percent1_expr, sizeof(out.percent1_expr), p1.expr);
            CopyRuleText(out.percent2_expr, sizeof(out.percent2_expr), p2.expr[0] ? p2.expr : (GetRuleArg(rule.args, "percent2", nullptr, 0) ? "" : p1.expr));
            CopyRuleText(out.root1_expr, sizeof(out.root1_expr), r1.expr);
            CopyRuleText(out.root2_expr, sizeof(out.root2_expr), r2.expr[0] ? r2.expr : (GetRuleArg(rule.args, "root2", nullptr, 0) ? "" : r1.expr));
            if (out.cap1 > 0 || out.cap2 > 0 || out.percent1 > 0 || out.percent2 > 0 ||
                out.root1 > 0 || out.root2 > 0 || out.cap1_expr[0] || out.cap2_expr[0] ||
                out.percent1_expr[0] || out.percent2_expr[0] || out.root1_expr[0] || out.root2_expr[0]) {
                g_max_damage_taken_rules.Push(out);
            }
        } else if (TextEquals(rule.type, "immune_to_kill_effects")) {
            PassiveIdRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            g_immune_kill_effect_passives.Push(out);
        } else if (TextEquals(rule.type, "scale_inflicted_status") ||
                   TextEquals(rule.type, "scale_received_status")) {
            ScaleStatusRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            if (!out.status[0]) CopyRuleText(out.status, sizeof(out.status), "*");
            const PassiveValue p1 = ParsePassiveValueTiered(rule.args, "percent1", "percent", 100);
            const PassiveValue p2 = ParsePassiveValueTiered(rule.args, "percent2", "percent", p1.plain);
            const PassiveValue a1 = ParsePassiveValueTiered(rule.args, "add1", "add", 0);
            const PassiveValue a2 = ParsePassiveValueTiered(rule.args, "add2", "add", a1.plain);
            out.percent1 = p1.plain; out.percent2 = p2.plain;
            out.add1 = a1.plain; out.add2 = a2.plain;
            CopyRuleText(out.percent1_expr, sizeof(out.percent1_expr), p1.expr);
            CopyRuleText(out.percent2_expr, sizeof(out.percent2_expr), p2.expr[0] ? p2.expr : (GetRuleArg(rule.args, "percent2", nullptr, 0) ? "" : p1.expr));
            CopyRuleText(out.add1_expr, sizeof(out.add1_expr), a1.expr);
            CopyRuleText(out.add2_expr, sizeof(out.add2_expr), a2.expr[0] ? a2.expr : (GetRuleArg(rule.args, "add2", nullptr, 0) ? "" : a1.expr));
            if (TextEquals(rule.type, "scale_inflicted_status")) g_scale_inflicted_rules.Push(out);
            else g_scale_received_rules.Push(out);
        }
    }
}

bool StatusRuleMatchesName(const char* pattern, const char* name) {
    if (!pattern || !pattern[0] || !name || !name[0]) return false;
    return TextEquals(pattern, "*") || TextEquals(pattern, name);
}

bool UnitHasStatusForDamageMult(void* unit, const char* status) {
    if (!unit || !status || !status[0]) return false;
    if (TextEquals(status, "Sleep") && UnitAsleepForDream(unit)) return true;
    return ReadUnitStatusStacksAny(unit, status) > 0;
}

int MinStatusFloorFor(void* unit, const char* status);

const void* StatusNonLethalAndMinFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if ((g_status_non_lethal_count <= 0 && g_min_status_stacks_count <= 0) ||
        !victim || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (amount <= 0 || (type != 3 && type != 5)) return damage_instance;

    char* status_piece = *reinterpret_cast<char* const*>(bytes + kDamageInstanceSourcePieceOffset);
    char status_name[kIdBufSize] = {};
    if (status_piece && IsReadableAddress(status_piece + 0x10, sizeof(GameString))) {
        StdStringReadValue(status_piece + 0x10, status_name, sizeof(status_name));
    }
    if (!status_name[0]) {
        const char* src_txt = *reinterpret_cast<const char* const*>(bytes + kDamageInstanceSourceTextOffset);
        static const char kBurnSrc[] = "damagesource_burn";
        if (src_txt && IsReadableAddress(src_txt, sizeof(kBurnSrc)) &&
            std::memcmp(src_txt, kBurnSrc, sizeof(kBurnSrc)) == 0) {
            CopyRuleText(status_name, sizeof(status_name), "Burn");
        }
    }

    if (type == 5 && g_min_status_stacks_count > 0 && status_name[0] && BurnKeepRealUnit(victim) &&
        status_piece && IsReadableAddress(status_piece + 0x38, sizeof(void*)) &&
        *reinterpret_cast<void* const*>(status_piece + 0x38) == victim &&
        IsWritableAddress(status_piece + kStatusStacksOffset, sizeof(int))) {
        const int keep = MinStatusFloorFor(victim, status_name);
        if (keep > 0) {
            int* stacks = reinterpret_cast<int*>(status_piece + kStatusStacksOffset);
            if (*stacks < keep + 1) *stacks = keep + 1;
        }
    }

    for (int i = 0; i < g_status_non_lethal_count; ++i) {
        const StatusNonLethalRule& r = g_status_non_lethal_rules[i];
        if (!CharacterHasPassive(victim, r.passive, nullptr)) continue;
        if (TextEquals(r.status, "*") || (status_name[0] && TextEquals(r.status, status_name))) {
            if (buffer != damage_instance) MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
            buffer[kDamageInstanceNonLethalOffset] |= 2;
            return buffer;
        }
    }
    return damage_instance;
}

int MinStatusFloorFor(void* unit, const char* status) {
    if (!unit || !status || !status[0] || g_min_status_stacks_count <= 0) return 0;
    int best = 0;
    for (int i = 0; i < g_min_status_stacks_count; ++i) {
        const MinStatusStacksRule& r = g_min_status_stacks_rules[i];
        int level = 1;
        if (TextEquals(r.status, status) && CharacterHasPassive(unit, r.passive, &level)) {
            const char* expr = level >= 2 ? r.min2_expr : r.min1_expr;
            const int base = level >= 2 ? r.min2 : r.min1;
            const int v = expr[0] ? EvalPassiveFormula(expr, unit, base, level) : base;
            if (v > best) best = v;
        }
    }
    return best;
}

void MinStatusStacksTurnBegin(void* unit) {
    if (!unit || g_min_status_stacks_count <= 0 || UnitIsDead(unit)) return;
    for (int i = 0; i < g_min_status_stacks_count; ++i) {
        const MinStatusStacksRule& r = g_min_status_stacks_rules[i];
        int level = 1;
        if (!CharacterHasPassive(unit, r.passive, &level)) continue;
        const char* expr = level >= 2 ? r.min2_expr : r.min1_expr;
        const int base = level >= 2 ? r.min2 : r.min1;
        const int wanted = expr[0] ? EvalPassiveFormula(expr, unit, base, level) : base;
        if (wanted <= 0) continue;
        const int have = ReadUnitStatusStacksAny(unit, r.status);
        if (have < wanted) {
            DispatchVanillaEffect(unit, r.status, wanted - have, unit);
            TrackStatusEffect(unit, r.status, wanted - have);
        }
    }
}

int ClampMinStatusDelta(void* unit, const char* status, int delta) {
    if (!unit || !status || delta >= 0 || g_min_status_stacks_count <= 0) return delta;
    const int floor_val = MinStatusFloorFor(unit, status);
    if (floor_val <= 0) return delta;
    const int have = ReadUnitStatusStacksAny(unit, status);
    if (have <= floor_val) return 0;
    return (have + delta < floor_val) ? (floor_val - have) : delta;
}

void ClampMinStatusOnTick(void* status_component) {
    if (!status_component || g_min_status_stacks_count <= 0 ||
        !IsReadableAddress(static_cast<const char*>(status_component) + 0x60, 4)) return;
    void* owner = *reinterpret_cast<void* const*>(static_cast<const char*>(status_component) + 0x38);
    if (!owner) return;
    char name[kIdBufSize] = {};
    if (!StdStringReadValue(static_cast<const char*>(status_component) + 0x10, name, sizeof(name)) || !name[0]) return;
    const int floor_val = MinStatusFloorFor(owner, name);
    if (floor_val <= 0) return;
    int* stacks = reinterpret_cast<int*>(static_cast<char*>(status_component) + 0x5C);
    if (IsWritableAddress(stacks, sizeof(int)) && *stacks < floor_val) {
        *stacks = floor_val;
    }
}

const void* StatusDamageMultiplierFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if ((g_status_dmg_mult_count <= 0 && g_missing_status_cap_count <= 0) ||
        !victim || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim) return damage_instance;
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (amount <= 0 || type == 3 || type == 5) return damage_instance;

    const bool is_enemy = g_vanilla_character_is_enemy && g_vanilla_character_is_enemy(attacker, victim, 0);
    int scaled = amount;

    for (int i = 0; i < g_status_dmg_mult_count; ++i) {
        const StatusDmgMultRule& r = g_status_dmg_mult_rules[i];
        int level = 1;
        if (!CharacterHasPassive(attacker, r.passive, &level)) continue;
        if (r.enemies_only && !is_enemy) continue;
        if (UnitHasStatusForDamageMult(victim, r.status)) {
            const int pct = level >= 2 ? r.percent2 : r.percent1;
            scaled = pct <= 0 ? 0 : static_cast<int>((static_cast<long long>(scaled) * pct + 99) / 100);
        }
    }
    for (int i = 0; i < g_missing_status_cap_count; ++i) {
        const MissingStatusCapRule& r = g_missing_status_cap_rules[i];
        int level = 1;
        if (!CharacterHasPassive(attacker, r.passive, &level)) continue;
        if (r.enemies_only && !is_enemy) continue;
        if (!UnitHasStatusForDamageMult(victim, r.status)) {
            const int cap = level >= 2 ? r.cap2 : r.cap1;
            if (cap > 0 && scaled > cap) scaled = cap;
        }
    }
    if (scaled == amount) return damage_instance;
    if (buffer != damage_instance) MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = scaled;
    return buffer;
}

bool ConsumeStatusHitWakes(void* victim, const void* damage_instance) {
    if (g_consume_status_on_hit_count <= 0 || !victim || !damage_instance) return false;
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim) return false;
    const bool is_enemy = g_vanilla_character_is_enemy && g_vanilla_character_is_enemy(attacker, victim, 0);
    for (int i = 0; i < g_consume_status_on_hit_count; ++i) {
        const ConsumeStatusOnHitRule& r = g_consume_status_on_hit_rules[i];
        if (r.on_self || !TextEquals(r.status, "Sleep")) continue;
        int level = 1;
        if (!CharacterHasPassive(attacker, r.passive, &level) || !TriggerTierMatches(r.tier, level)) continue;
        if (r.enemies_only && !is_enemy) continue;
        return true;
    }
    return false;
}

void ConsumeStatusAfterHit(void* victim, const void* damage_instance, bool missed) {
    if (missed || !victim || !damage_instance || g_consume_status_on_hit_count <= 0 ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) return;
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (type == 3 || type == 5 || amount <= 0) return;
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim) return;
    const bool is_enemy = attacker != victim && g_vanilla_character_is_enemy &&
                          g_vanilla_character_is_enemy(attacker, victim, 0);
    for (int i = 0; i < g_consume_status_on_hit_count; ++i) {
        const ConsumeStatusOnHitRule& r = g_consume_status_on_hit_rules[i];
        int level = 1;
        if (!CharacterHasPassive(attacker, r.passive, &level) ||
            !TriggerTierMatches(r.tier, level)) continue;
        if (r.enemies_only && !is_enemy) continue;
        void* target = r.on_self ? attacker : victim;
        if (!target || UnitIsDead(target)) continue;
        const int have = ReadUnitStatusStacksAny(target, r.status);
        const int take = (r.amount <= 0 || r.amount > have) ? have : r.amount;
        if (take > 0 && DispatchVanillaEffect(target, r.status, -take, attacker)) {
            TrackStatusEffect(target, r.status, -take);
        }
    }
}

bool UnitKeepsTempStatus(void* target, const char* status_name) {
    if (g_keep_temp_status_count <= 0 || !target) return false;
    for (int i = 0; i < g_keep_temp_status_count; ++i) {
        const KeepTempStatusRule& r = g_keep_temp_status_rules[i];
        if (CharacterHasPassive(target, r.passive, nullptr) &&
            (TextEquals(r.status, "*") || (status_name && StatusRuleMatchesName(r.status, status_name)))) {
            return true;
        }
    }
    return false;
}

int ComputeMaxDamageCap(int amount, int max_hp, const MaxDamageTakenRule& r, int level, void* unit) {
    int best = amount;
    const char* cexpr = level >= 2 ? r.cap2_expr : r.cap1_expr;
    const int cap = cexpr[0] ? EvalPassiveFormula(cexpr, unit, level >= 2 ? r.cap2 : r.cap1, level)
                             : (level >= 2 ? r.cap2 : r.cap1);
    if (cap > 0 && cap < best) best = cap;
    const char* pexpr = level >= 2 ? r.percent2_expr : r.percent1_expr;
    const int pct = pexpr[0] ? EvalPassiveFormula(pexpr, unit, level >= 2 ? r.percent2 : r.percent1, level)
                             : (level >= 2 ? r.percent2 : r.percent1);
    if (pct > 0 && max_hp > 0) {
        int pc = (max_hp * pct + 99) / 100;
        if (pc < 1) pc = 1;
        if (pc < best) best = pc;
    }
    const char* rexpr = level >= 2 ? r.root2_expr : r.root1_expr;
    const int root = rexpr[0] ? EvalPassiveFormula(rexpr, unit, level >= 2 ? r.root2 : r.root1, level)
                              : (level >= 2 ? r.root2 : r.root1);
    if (root > 0 && amount > 0) {
        int rc = static_cast<int>(std::floor(static_cast<double>(root) * std::sqrt(static_cast<double>(amount))));
        if (rc < 1) rc = 1;
        if (rc < best) best = rc;
    }
    return best;
}

const void* MaxDamageTakenFilter(void* unit, const void* damage_instance, unsigned char* buffer) {
    if (g_max_damage_taken_count <= 0 || !unit || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (amount <= 0) return damage_instance;
    int max_hp = 0;
    ReadAt(unit, kCharacterMaxHealthOffset, &max_hp);
    int best = amount;
    for (int i = 0; i < g_max_damage_taken_count; ++i) {
        int level = 1;
        if (!CharacterHasPassive(unit, g_max_damage_taken_rules[i].passive, &level)) continue;
        const int capped = ComputeMaxDamageCap(best, max_hp, g_max_damage_taken_rules[i], level, unit);
        if (capped < best) best = capped;
    }
    if (best >= amount) return damage_instance;
    if (buffer != damage_instance) MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = best;
    return buffer;
}

bool HealthManaCostDyingNow();

bool UnitImmuneToKillEffects(void* target) {
    if (HealthManaCostDyingNow()) return false;
    if (g_immune_kill_effect_count <= 0 || !target) return false;
    for (int i = 0; i < g_immune_kill_effect_count; ++i) {
        if (CharacterHasPassive(target, g_immune_kill_effect_passives[i].passive, nullptr)) return true;
    }
    return false;
}

int ScaleDispatchedStatusAmount(const char* status_id, void* target, void* source, int amount) {
    if (amount <= 0 || !status_id || !status_id[0]) return amount;
    int cur = amount;
    if (source && g_scale_inflicted_count > 0) {
        for (int i = 0; i < g_scale_inflicted_count; ++i) {
            const ScaleStatusRule& r = g_scale_inflicted_rules[i];
            int level = 1;
            if (StatusRuleMatchesName(r.status, status_id) &&
                CharacterHasPassive(source, r.passive, &level)) {
                const char* pexpr = level >= 2 ? r.percent2_expr : r.percent1_expr;
                const char* aexpr = level >= 2 ? r.add2_expr : r.add1_expr;
                const int pct = pexpr[0] ? EvalPassiveFormula(pexpr, source, level >= 2 ? r.percent2 : r.percent1, level)
                                         : (level >= 2 ? r.percent2 : r.percent1);
                const int add = aexpr[0] ? EvalPassiveFormula(aexpr, source, level >= 2 ? r.add2 : r.add1, level)
                                         : (level >= 2 ? r.add2 : r.add1);
                if (pct != 100) cur = pct <= 0 ? 0 : static_cast<int>((static_cast<long long>(cur) * pct + 99) / 100);
                cur += add;
                if (cur < 0) cur = 0;
            }
        }
    }
    if (target && g_scale_received_count > 0) {
        for (int i = 0; i < g_scale_received_count; ++i) {
            const ScaleStatusRule& r = g_scale_received_rules[i];
            int level = 1;
            if (StatusRuleMatchesName(r.status, status_id) &&
                CharacterHasPassive(target, r.passive, &level)) {
                const char* pexpr = level >= 2 ? r.percent2_expr : r.percent1_expr;
                const char* aexpr = level >= 2 ? r.add2_expr : r.add1_expr;
                const int pct = pexpr[0] ? EvalPassiveFormula(pexpr, target, level >= 2 ? r.percent2 : r.percent1, level)
                                         : (level >= 2 ? r.percent2 : r.percent1);
                const int add = aexpr[0] ? EvalPassiveFormula(aexpr, target, level >= 2 ? r.add2 : r.add1, level)
                                         : (level >= 2 ? r.add2 : r.add1);
                if (pct != 100) cur = pct <= 0 ? 0 : static_cast<int>((static_cast<long long>(cur) * pct + 99) / 100);
                cur += add;
                if (cur < 0) cur = 0;
            }
        }
    }
    return cur;
}
