constexpr int kMaxRefugeRules = 4;
constexpr int kMaxRefugePending = 16;
constexpr ULONGLONG kRefugeClimbWaitMs = 8000;

struct RefugeRule {
    char tag[kIdBufSize];
    char refuge[kIdBufSize];
    char climb[kIdBufSize];
    char out[kIdBufSize];
};
RefugeRule g_refuge_rules[kMaxRefugeRules] = {};
int g_refuge_rule_count = 0;

enum RefugeStep { kRefugeFlee, kRefugeClimb, kRefugeOut };
struct RefugePending {
    void* unit;
    void* other;
    void* battle;
    int rule;
    int step;
};
RefugePending g_refuge_pending[kMaxRefugePending] = {};
int g_refuge_pending_next = 0;

struct RefugeClimbWait {
    void* unit;
    void* refuge;
    void* battle;
    int rule;
    ULONGLONG until;
};
RefugeClimbWait g_refuge_waits[kMaxRefugePending] = {};

volatile LONG g_logged_refuge_run = 0;
volatile LONG g_logged_refuge_away = 0;
volatile LONG g_logged_refuge_in = 0;
volatile LONG g_logged_refuge_in_fail = 0;
volatile LONG g_logged_refuge_out = 0;

void BuildRefugeRules() {
    g_refuge_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_refuge_rule_count < kMaxRefugeRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "refuge") || !rule.passive[0]) {
            continue;
        }
        RefugeRule& r = g_refuge_rules[g_refuge_rule_count];
        r = {};
        CopyRuleText(r.tag, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "refuge", r.refuge, kIdBufSize);
        GetRuleArg(rule.args, "climb", r.climb, kIdBufSize);
        GetRuleArg(rule.args, "out", r.out, kIdBufSize);
        if (!r.refuge[0]) {
            Log(kOwner, "rules: refuge needs refuge=");
            continue;
        }
        ++g_refuge_rule_count;
    }
}

int RefugeRunnerRule(void* unit) {
    for (int i = 0; i < g_refuge_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_refuge_rules[i].tag)) {
            return i;
        }
    }
    return -1;
}

int RefugeShelterRule(void* unit) {
    for (int i = 0; i < g_refuge_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_refuge_rules[i].refuge)) {
            return i;
        }
    }
    return -1;
}

bool RefugeHolding(void* refuge) {
    return NativeCharacterHasStatus(refuge, kConsumingStatusComponentId);
}

bool RefugeNear(void* a, void* b, int* distance) {
    void* at = FindCharacterTacticsObject(a);
    void* bt = FindCharacterTacticsObject(b);
    BoardPosition pa = {}, pb = {};
    if (!at || !bt || !ReadTacticsPosition(at, &pa) || !ReadTacticsPosition(bt, &pb)) {
        return false;
    }
    const int dx = std::abs(pa.x - pb.x);
    const int dy = std::abs(pa.y - pb.y);
    if (distance) {
        *distance = dx + dy;
    }
    return dx <= 1 && dy <= 1;
}

void* RefugeNearestFree(void* runner, const RefugeRule& r) {
    constexpr int kMaxUnits = 128;
    void* units[kMaxUnits];
    const int n = CollectBoardUnits(runner, units, kMaxUnits);
    void* best = nullptr;
    int best_d = 1 << 30;
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        if (unit == runner || !FollowUpCharacterAlive(unit) || !UnitHasRingTag(unit, r.refuge) ||
            RefugeHolding(unit)) {
            continue;
        }
        bool taken = false;
        for (const RefugeClimbWait& wait : g_refuge_waits) {
            taken = taken || (wait.refuge == unit && wait.unit != runner);
        }
        int d = 0;
        RefugeNear(runner, unit, &d);
        if (!taken && d < best_d) {
            best_d = d;
            best = unit;
        }
    }
    return best;
}

void RunRefuge(std::uintptr_t payload);

bool QueueRefuge(void* unit, void* other, int rule, int step) {
    for (const RefugePending& p : g_refuge_pending) {
        if (p.unit == unit && p.step == step) {
            return false;
        }
    }
    const int slot = g_refuge_pending_next;
    g_refuge_pending_next = (g_refuge_pending_next + 1) % kMaxRefugePending;
    g_refuge_pending[slot] = {unit, other, ReadBattleKey(unit), rule, step};
    if (!QueueGameCallback(unit, &RunRefuge, static_cast<std::uintptr_t>(slot))) {
        g_refuge_pending[slot] = {};
        return false;
    }
    return true;
}

void RefugeClimbIn(void* unit, void* refuge, const RefugeRule& r) {
    const void* gon = r.climb[0] ? AbilityDefinitionGon(r.climb) : nullptr;
    void* carry = gon ? GetGonFieldValue(gon, "refuge_carry") : nullptr;
    if (GonNodeType(carry) != 3 || NativeCharacterHasStatus(unit, kConsumedStatusComponentId) ||
        NativeCharacterHasStatus(unit, kConsumingStatusComponentId) || RefugeHolding(refuge) ||
        !RefugeNear(unit, refuge, nullptr)) {
        return;
    }
    DispatchVanillaEffect(unit, "Consumed", 1, refuge, carry);
    if (NativeCharacterHasStatus(unit, kConsumedStatusComponentId)) {
        LogOnce(&g_logged_refuge_in, kOwner, "refuge: a unit hid inside its refuge");
    } else {
        LogOnce(&g_logged_refuge_in_fail, kOwner, "refuge: Consumed did not take; the unit stays out");
    }
}

void RefugeThrowOut(void* refuge, const RefugeRule& r) {
    BoardPosition here{};
    void* tactics = FindCharacterTacticsObject(refuge);
    if (!r.out[0] || !RefugeHolding(refuge) || !tactics || !ReadTacticsPosition(tactics, &here)) {
        return;
    }
    static const int kSteps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    const int first = static_cast<int>(NextUnitReactionRandom() % 4);
    for (int i = 0; i < 4; ++i) {
        const BoardPosition tile{here.x + kSteps[(first + i) % 4][0], here.y + kSteps[(first + i) % 4][1]};
        if (DukeTileFree(refuge, tile) && CastUnitAbilityAt(refuge, r.out, tile)) {
            LogOnce(&g_logged_refuge_out, kOwner, "refuge: a hit on the refuge threw its unit out");
            return;
        }
    }
}

void RunRefuge(std::uintptr_t payload) {
    const RefugePending p = g_refuge_pending[payload % kMaxRefugePending];
    g_refuge_pending[payload % kMaxRefugePending] = {};
    if (!p.unit || p.rule < 0 || p.rule >= g_refuge_rule_count || !FollowUpCharacterAlive(p.unit) ||
        ReadBattleKey(p.unit) != p.battle) {
        return;
    }
    const RefugeRule& r = g_refuge_rules[p.rule];
    if (p.step == kRefugeOut) {
        RefugeThrowOut(p.unit, r);
        return;
    }
    if (NativeCharacterHasStatus(p.unit, kConsumedStatusComponentId)) {
        return;
    }
    if (p.step == kRefugeClimb) {
        if (p.other && FollowUpCharacterAlive(p.other)) {
            RefugeClimbIn(p.unit, p.other, r);
        }
        return;
    }
    void* refuge = RefugeNearestFree(p.unit, r);
    if (!refuge) {
        if (p.other && FollowUpCharacterAlive(p.other) && p.other != p.unit) {
            DispatchVanillaEffect(p.unit, "ForceMoveAway", 1, p.other);
            LogOnce(&g_logged_refuge_away, kOwner, "refuge: no free refuge, the unit runs away instead");
        }
        return;
    }
    if (RefugeNear(p.unit, refuge, nullptr)) {
        QueueRefuge(p.unit, refuge, p.rule, kRefugeClimb);
        return;
    }
    for (RefugeClimbWait& wait : g_refuge_waits) {
        if (!wait.unit || wait.unit == p.unit) {
            wait = {p.unit, refuge, p.battle, p.rule, GetTickCount64() + kRefugeClimbWaitMs};
            break;
        }
    }
    DispatchVanillaEffect(p.unit, "ForceMoveTowards", 1, refuge);
    LogOnce(&g_logged_refuge_run, kOwner, "refuge: a hit unit runs to its refuge");
}

bool RefugeHitWatch(void* victim, const void* damage_instance) {
    if (g_refuge_rule_count == 0 || !victim || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return false;
    }
    const char* inst = static_cast<const char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(inst + kDamageInstanceTypeOffset);
    if (*reinterpret_cast<const int*>(inst + kDamageInstanceAmountOffset) <= 0) {
        return false;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim) {
        return false;
    }
    const bool attack = type == 1 || type == 2 || type == 4 || type == 12;
    if (attack && RefugeRunnerRule(victim) >= 0) {
        return !NativeCharacterHasStatus(victim, kConsumedStatusComponentId);
    }
    return (attack || type == 10) && RefugeShelterRule(victim) >= 0 && RefugeHolding(victim);
}

void RefugeAfterHit(void* victim, const void* damage_instance, bool missed) {
    if (missed || !FollowUpCharacterAlive(victim)) {
        return;
    }
    const int runner = RefugeRunnerRule(victim);
    if (runner >= 0) {
        if (!NativeCharacterHasStatus(victim, kConsumedStatusComponentId)) {
            QueueRefuge(victim, DamageInstanceAttacker(damage_instance), runner, kRefugeFlee);
        }
        return;
    }
    const int shelter = RefugeShelterRule(victim);
    if (shelter >= 0 && RefugeHolding(victim)) {
        QueueRefuge(victim, nullptr, shelter, kRefugeOut);
    }
}

void RefugeEndMove(void* character) {
    if (g_refuge_rule_count == 0 || !character) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    for (RefugeClimbWait& wait : g_refuge_waits) {
        if (!wait.unit) {
            continue;
        }
        if (now > wait.until || ReadBattleKey(wait.unit) != wait.battle) {
            wait = {};
            continue;
        }
        if (wait.unit == character) {
            const RefugeClimbWait done = wait;
            wait = {};
            QueueRefuge(done.unit, done.refuge, done.rule, kRefugeClimb);
        }
    }
}

void RefugeUnitGone(void* unit) {
    for (RefugeClimbWait& wait : g_refuge_waits) {
        if (wait.unit == unit || wait.refuge == unit) {
            wait = {};
        }
    }
}
