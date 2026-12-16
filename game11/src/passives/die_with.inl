constexpr int kMaxDieWithRules = 8;
constexpr int kMaxDieWithUnits = 32;
constexpr int kMaxDieWithPending = 4;

struct DieWithRule {
    char tag[kIdBufSize];
    char owner[kIdBufSize];
};

struct DieWithPending {
    bool used;
    void* battle;
    int count;
    void* units[kMaxDieWithUnits];
};

DieWithRule g_die_with_rules[kMaxDieWithRules] = {};
int g_die_with_count = 0;
DieWithPending g_die_with_pending[kMaxDieWithPending] = {};
int g_die_with_next = 0;
volatile LONG g_logged_die_with = 0;

void BuildDieWithRules() {
    g_die_with_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_die_with_count < kMaxDieWithRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "die_with") || !rule.passive[0]) {
            continue;
        }
        DieWithRule& r = g_die_with_rules[g_die_with_count];
        if (!GetRuleArg(rule.args, "owner", r.owner, sizeof(r.owner)) || !r.owner[0]) {
            Log(kOwner, "die_with: a rule has no owner=; skipped");
            continue;
        }
        CopyRuleText(r.tag, kIdBufSize, rule.passive);
        ++g_die_with_count;
    }
}

void RunDieWith(std::uintptr_t slot) {
    DieWithPending& p = g_die_with_pending[slot % kMaxDieWithPending];
    if (!p.used) {
        return;
    }
    p.used = false;
    for (int i = 0; i < p.count; ++i) {
        void* unit = p.units[i];
        if (unit && ReadBattleKey(unit) == p.battle && FollowUpCharacterAlive(unit) && !UnitIsDead(unit)) {
            DispatchVanillaEffect(unit, "Die", 1, unit);
        }
    }
    LogOnce(&g_logged_die_with, kOwner, "die_with: the last owner died and its units went with it");
}

void DieWithOnUnitDie(void* character) {
    if (g_die_with_count == 0 || !character) {
        return;
    }
    for (int r = 0; r < g_die_with_count; ++r) {
        const DieWithRule& rule = g_die_with_rules[r];
        if (!UnitHasRingTag(character, rule.owner)) {
            continue;
        }
        void* units[192];
        const int count = CollectBoardUnits(character, units, 192);
        bool owner_left = false;
        for (int i = 0; i < count && !owner_left; ++i) {
            owner_left = units[i] != character && !UnitIsDead(units[i]) && UnitHasRingTag(units[i], rule.owner);
        }
        if (owner_left) {
            continue;
        }
        const int slot = g_die_with_next;
        g_die_with_next = (slot + 1) % kMaxDieWithPending;
        DieWithPending& p = g_die_with_pending[slot];
        p = {};
        p.battle = ReadBattleKey(character);
        for (int i = 0; i < count && p.count < kMaxDieWithUnits; ++i) {
            if (units[i] != character && !UnitIsDead(units[i]) && UnitHasRingTag(units[i], rule.tag)) {
                p.units[p.count++] = units[i];
            }
        }
        if (p.count == 0) {
            continue;
        }
        p.used = true;
        if (!QueueGameCallback(character, &RunDieWith, static_cast<std::uintptr_t>(slot))) {
            RunDieWith(static_cast<std::uintptr_t>(slot));
        }
    }
}
