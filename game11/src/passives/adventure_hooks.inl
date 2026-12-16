struct RunStartGrantRule {
    char cls[64];
    char status[kIdBufSize];
    PassiveValue amount;
    char cast[kIdBufSize];
    int chance;
    bool every_battle;
};
ScratchpostList<RunStartGrantRule> g_run_start_grants = {};
int& g_run_start_grant_count = g_run_start_grants.count;
bool g_run_start_grants_armed = false;
void* g_run_start_grants_last_battle = nullptr;

struct ShopOverrideRule {
    char from_shop[64];
    char to_shop[64];
};
ScratchpostList<ShopOverrideRule> g_shop_overrides = {};
int& g_shop_override_count = g_shop_overrides.count;

void BuildAdventureHookRules() {
    g_run_start_grants.Clear();
    g_shop_overrides.Clear();

    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) continue;

        if (TextEquals(rule.type, "run_start_grant")) {
            RunStartGrantRule out = {};
            CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            out.amount = ParsePassiveValue(rule.args, "amount", 1);
            GetRuleArg(rule.args, "cast", out.cast, sizeof(out.cast));
            if (!out.cast[0]) GetRuleArg(rule.args, "ability", out.cast, sizeof(out.cast));
            out.chance = RuleArgInt(rule.args, "chance", 100);
            if (out.chance < 1) out.chance = 1;
            if (out.chance > 100) out.chance = 100;
            out.every_battle = RuleArgBool(rule.args, "every_battle", false);
            if (out.status[0] || out.cast[0]) g_run_start_grants.Push(out);
        } else if (TextEquals(rule.type, "shop_override")) {
            ShopOverrideRule out = {};
            CopyRuleText(out.from_shop, sizeof(out.from_shop), rule.passive);
            GetRuleArg(rule.args, "to", out.to_shop, sizeof(out.to_shop));
            if (!out.to_shop[0]) GetRuleArg(rule.args, "use", out.to_shop, sizeof(out.to_shop));
            if (out.from_shop[0] && out.to_shop[0]) g_shop_overrides.Push(out);
        }
    }
}

void RunStartGrantArm() {
    if (g_run_start_grant_count > 0) g_run_start_grants_armed = true;
}

void RunStartGrantTurnBegin(void* character) {
    if (g_run_start_grant_count <= 0 || !character || UnitIsDead(character)) return;
    bool any_every = false;
    for (int i = 0; i < g_run_start_grant_count; ++i) {
        if (g_run_start_grants[i].every_battle) { any_every = true; break; }
    }
    if (!g_run_start_grants_armed && !any_every) return;
    void* battle = ReadBattleKey(character);
    if (!battle || battle == g_run_start_grants_last_battle) return;
    const bool run_armed = g_run_start_grants_armed;
    g_run_start_grants_last_battle = battle;
    g_run_start_grants_armed = false;

    void* units[64] = {};
    const int n = CollectBoardUnits(character, units, 64);
    for (int u = 0; u < n; ++u) {
        void* unit = units[u];
        if (!unit || UnitIsDead(unit) || GearPreviewUnit(unit)) continue;
        void* cat = ShieldUnitCatData(unit);
        if (!cat) continue;
        char cls[64] = {};
        if (IsReadableAddress(static_cast<const char*>(cat) + kCatDataClassStringOffset, sizeof(GameString))) {
            StdStringReadValue(static_cast<const char*>(cat) + kCatDataClassStringOffset, cls, sizeof(cls));
        }
        for (int i = 0; i < g_run_start_grant_count; ++i) {
            const RunStartGrantRule& r = g_run_start_grants[i];
            if (!run_armed && !r.every_battle) continue;
            if (!TextEquals(r.cls, "*") && (!cls[0] || !TextEquals(cls, r.cls))) continue;
            if (r.chance < 100 && NextSuperstateRoll(100) >= r.chance) continue;
            if (r.status[0]) {
                const int amt = EvalPassiveValue(r.amount, unit, 1);
                if (amt > 0) DispatchStatusThroughChain(unit, r.status, amt, unit);
            }
            if (r.cast[0]) QueueReactionCast(unit, unit, r.cast);
        }
    }
}

const char* ShopOverrideForName(const char* shop_id) {
    if (g_shop_override_count <= 0 || !shop_id || !shop_id[0]) return nullptr;
    for (int i = 0; i < g_shop_override_count; ++i) {
        if (TextEquals(g_shop_overrides[i].from_shop, "*") ||
            TextEquals(g_shop_overrides[i].from_shop, shop_id)) {
            return g_shop_overrides[i].to_shop;
        }
    }
    return nullptr;
}
