constexpr int kMaxBraceRefillRules = 8;
struct BraceRefillRule {
    char tag[kIdBufSize];
    char status[kIdBufSize];
    int max;
    int cost;
};
BraceRefillRule g_brace_refill_rules[kMaxBraceRefillRules] = {};
int g_brace_refill_rule_count = 0;
void* g_brace_refill_battle = nullptr;
int g_brace_refill_round = -1;
volatile LONG g_brace_refill_logs = 0;
volatile LONG g_logged_brace_refill_unread = 0;

void BuildBraceRefillRules() {
    g_brace_refill_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "brace_refill")) {
            continue;
        }
        if (g_brace_refill_rule_count >= kMaxBraceRefillRules) {
            Log(kOwner, "rules: too many brace_refill lines, the rest are ignored");
            break;
        }
        BraceRefillRule& out = g_brace_refill_rules[g_brace_refill_rule_count];
        out = {};
        CopyRuleText(out.tag, sizeof(out.tag), rule.passive);
        if (!GetRuleArg(rule.args, "status", out.status, sizeof(out.status)) || !out.status[0]) {
            CopyRuleText(out.status, sizeof(out.status), "Brace");
        }
        out.max = RuleArgInt(rule.args, "max", 0);
        out.cost = RuleArgInt(rule.args, "cost", 2);
        if (out.max <= 0 || out.max > 10000 || out.cost < 0 || out.cost > 10000) {
            Log(kOwner, "rules: brace_refill needs max=N (1 to 10000) and a cost of 0 to 10000; line ignored");
            continue;
        }
        ++g_brace_refill_rule_count;
    }
}

struct BraceRefillDeath {
    void* unit;
    void* battle;
};
constexpr int kMaxBraceRefillDeaths = 8;
BraceRefillDeath g_brace_refill_deaths[kMaxBraceRefillDeaths] = {};
int g_brace_refill_death_next = 0;

void RunBraceRefillDeath(std::uintptr_t slot) {
    BraceRefillDeath& death = g_brace_refill_deaths[slot % kMaxBraceRefillDeaths];
    void* unit = death.unit;
    void* battle = death.battle;
    death = {};
    if (unit && ReadBattleKey(unit) == battle && !UnitIsDead(unit)) {
        DispatchVanillaEffect(unit, "Die", 1, unit);
    }
}

void BraceRefillUnit(void* unit, const BraceRefillRule& rule, int round) {
    int have = 0;
    if (!ReadLiveStatusStacksByName(unit, rule.status, &have)) {
        LogOnce(&g_logged_brace_refill_unread, kOwner,
                "brace_refill: a unit's statuses could not be read; nothing given back");
        return;
    }
    const int lost = rule.max - have;
    if (lost <= 0) {
        return;
    }
    const int before = ReadCurrentHealth(unit);
    const int after = before - lost * rule.cost;
    if (g_log && InterlockedIncrement(&g_brace_refill_logs) <= 60) {
        char text[220];
        wsprintfA(text, "brace_refill %s: round %d, %d %s back (%d -> %d), health %d -> %d%s", rule.tag,
                  round, lost, rule.status, have, rule.max, before, after > 0 ? after : 0,
                  after > 0 ? "" : ", it dies");
        Log(kOwner, text);
    }
    if (after <= 0) {
        WriteCurrentHealth(unit, 1);
        const int slot = g_brace_refill_death_next;
        g_brace_refill_death_next = (slot + 1) % kMaxBraceRefillDeaths;
        g_brace_refill_deaths[slot] = {unit, ReadBattleKey(unit)};
        if (!QueueGameCallback(unit, &RunBraceRefillDeath, static_cast<std::uintptr_t>(slot))) {
            RunBraceRefillDeath(static_cast<std::uintptr_t>(slot));
        }
        return;
    }
    if (after != before) {
        WriteCurrentHealth(unit, after);
    }
    DispatchStatusThroughChain(unit, rule.status, lost, unit);
}

void BraceRefillTurnBegin(void* character) {
    if (g_brace_refill_rule_count == 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    const int round = BattleRound(character);
    if (!battle || round < 0) {
        return;
    }
    if (battle != g_brace_refill_battle) {
        g_brace_refill_battle = battle;
        g_brace_refill_round = round;
        return;
    }
    if (round <= g_brace_refill_round) {
        return;
    }
    g_brace_refill_round = round;
    void* units[64];
    const int count = CollectBoardUnits(character, units, 64);
    for (int u = 0; u < count; ++u) {
        if (UnitIsDead(units[u]) || ReadCurrentHealth(units[u]) <= 0) {
            continue;
        }
        for (int r = 0; r < g_brace_refill_rule_count; ++r) {
            if (UnitHasRingTag(units[u], g_brace_refill_rules[r].tag)) {
                BraceRefillUnit(units[u], g_brace_refill_rules[r], round);
                break;
            }
        }
    }
}
