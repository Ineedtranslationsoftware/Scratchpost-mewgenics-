constexpr int kMaxGuardPickRules = 4;

struct GuardPickRule {
    char tag[kIdBufSize];
    char owner[kIdBufSize];
    char status[kIdBufSize];
    char ability[48];
};
GuardPickRule g_guard_pick_rules[kMaxGuardPickRules] = {};
int g_guard_pick_count = 0;

struct GuardPickPending {
    void* unit;
    std::uint64_t generation;
    char ability[48];
};
GuardPickPending g_guard_pick_pending = {};
volatile LONG g_guard_pick_logs = 0;

void BuildGuardPickRules() {
    g_guard_pick_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_guard_pick_count < kMaxGuardPickRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "guard_pick") || !rule.passive[0]) {
            continue;
        }
        GuardPickRule& r = g_guard_pick_rules[g_guard_pick_count];
        r = {};
        if (!GetRuleArg(rule.args, "owner", r.owner, sizeof(r.owner)) || !r.owner[0] ||
            !GetRuleArg(rule.args, "status", r.status, sizeof(r.status)) || !r.status[0] ||
            !GetRuleArg(rule.args, "ability", r.ability, sizeof(r.ability)) || !r.ability[0]) {
            Log(kOwner, "guard_pick: a rule needs owner=, status= and ability=; skipped");
            continue;
        }
        CopyRuleText(r.tag, kIdBufSize, rule.passive);
        ++g_guard_pick_count;
    }
}

void RunGuardPick(std::uintptr_t) {
    GuardPickPending p = g_guard_pick_pending;
    g_guard_pick_pending = {};
    if (!p.unit || UnitIsDead(p.unit) || !CharacterGenerationIs(p.unit, p.generation)) {
        return;
    }
    BoardPosition at = {};
    void* tactics = FindCharacterTacticsObject(p.unit);
    const bool cast = tactics && ReadTacticsPosition(tactics, &at) && ForceCastOwned(p.unit, p.ability, at, nullptr);
    if (g_log && InterlockedIncrement(&g_guard_pick_logs) <= 60) {
        char text[120];
        wsprintfA(text, "guard_pick: the unit on (%d, %d) is the one now: %s", at.x, at.y, cast ? "cast" : "not cast");
        Log(kOwner, text);
    }
}

void GuardPickTurnBegin(void* character) {
    if (g_guard_pick_count == 0 || !character || UnitIsDead(character)) {
        return;
    }
    for (int r = 0; r < g_guard_pick_count; ++r) {
        const GuardPickRule& rule = g_guard_pick_rules[r];
        if (!UnitHasRingTag(character, rule.owner)) {
            continue;
        }
        void* units[192];
        const int n = CollectBoardUnits(character, units, 192);
        void* group[64];
        int count = 0;
        bool held = false;
        for (int i = 0; i < n && count < 64; ++i) {
            if (!units[i] || units[i] == character || UnitIsDead(units[i]) || !UnitHasRingTag(units[i], rule.tag)) {
                continue;
            }
            held = held || ReadStatusStacks(units[i], rule.status) > 0;
            group[count++] = units[i];
        }
        if (held || count == 0) {
            continue;
        }
        void* pick = group[NextUnitReactionRandom() % static_cast<std::uint64_t>(count)];
        g_guard_pick_pending = {};
        g_guard_pick_pending.unit = pick;
        ReadCharacterGeneration(pick, &g_guard_pick_pending.generation);
        lstrcpynA(g_guard_pick_pending.ability, rule.ability, sizeof(g_guard_pick_pending.ability));
        if (!QueueGameCallback(character, &RunGuardPick, 0)) {
            RunGuardPick(0);
        }
        return;
    }
}
