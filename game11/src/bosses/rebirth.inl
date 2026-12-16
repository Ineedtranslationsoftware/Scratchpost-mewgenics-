constexpr int kMaxRebirthRules = 4;
constexpr int kMaxRebirthPending = 8;
struct RebirthRule {
    char tag[kIdBufSize];
    char from[kIdBufSize];
    char ability[kIdBufSize];
    int health;
    char jaw[kIdBufSize];
    char jaw_pickup[kIdBufSize];
    int jaw_health;
};
RebirthRule g_rebirth_rules[kMaxRebirthRules] = {};
int g_rebirth_rule_count = 0;

struct RebirthPending {
    void* unit;
    void* battle;
    int rule;
};
RebirthPending g_rebirth_pending[kMaxRebirthPending] = {};
int g_rebirth_next = 0;
volatile LONG g_logged_rebirth = 0;
volatile LONG g_logged_rebirth_late = 0;
volatile LONG g_logged_rebirth_swap = 0;

void BuildRebirthRules() {
    g_rebirth_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_rebirth_rule_count < kMaxRebirthRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "rebirth")) {
            continue;
        }
        RebirthRule& r = g_rebirth_rules[g_rebirth_rule_count];
        r = {};
        CopyRuleText(r.tag, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "from", r.from, kIdBufSize);
        GetRuleArg(rule.args, "ability", r.ability, kIdBufSize);
        r.health = RuleArgInt(rule.args, "health", 50);
        GetRuleArg(rule.args, "jaw", r.jaw, kIdBufSize);
        GetRuleArg(rule.args, "jaw_pickup", r.jaw_pickup, kIdBufSize);
        r.jaw_health = RuleArgInt(rule.args, "jaw_health", 50);
        if (r.jaw_health < 1 || r.jaw_health > 100) {
            r.jaw_health = 50;
        }
        if (!r.tag[0] || !r.from[0]) {
            Log(kOwner, "rules: rebirth needs a tag and from=; line ignored");
            continue;
        }
        if (r.health < 1 || r.health > 100) {
            r.health = 50;
        }
        ++g_rebirth_rule_count;
    }
}

void SetRebirthHealth(void* unit, int percent) {
    char* base = static_cast<char*>(unit);
    if (IsReadableAddress(base + kCharacterMaxHealthOffset, sizeof(int)) &&
        IsWritableAddress(base + kCharacterCurrentHealthOffset, sizeof(int))) {
        const int max_health = *reinterpret_cast<const int*>(base + kCharacterMaxHealthOffset);
        int health = max_health * percent / 100;
        if (health < 1) {
            health = 1;
        }
        *reinterpret_cast<int*>(base + kCharacterCurrentHealthOffset) = health;
    }
}

int RebirthRuleFor(void* unit) {
    for (int i = 0; i < g_rebirth_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_rebirth_rules[i].tag)) {
            return i;
        }
    }
    return -1;
}

int RebirthFaction(const void* unit) {
    const char* at = static_cast<const char*>(unit) + kCharacterFactionOffset;
    return IsReadableAddress(at, sizeof(int)) ? *reinterpret_cast<const int*>(at) : -1;
}

int CollectRebirthSources(void* unit, int rule, void** out, int max) {
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(unit, units, kMaxUnits);
    const int side = RebirthFaction(unit);
    int count = 0;
    for (int i = 0; i < n && count < max; ++i) {
        void* other = units[i];
        if (other && other != unit && !UnitIsDead(other) && ReadHealthPlusShield(other) > 0 &&
            RebirthFaction(other) == side && UnitHasRingTag(other, g_rebirth_rules[rule].from)) {
            out[count++] = other;
        }
    }
    return count;
}

void RunRebirth(std::uintptr_t payload) {
    RebirthPending& entry = g_rebirth_pending[payload % kMaxRebirthPending];
    const RebirthPending p = entry;
    entry = {};
    if (!p.unit || ReadBattleKey(p.unit) != p.battle || UnitIsDead(p.unit) || p.rule < 0 ||
        p.rule >= g_rebirth_rule_count) {
        return;
    }
    const RebirthRule& r = g_rebirth_rules[p.rule];
    void* sources[32];
    const int n = CollectRebirthSources(p.unit, p.rule, sources, 32);
    if (n == 0) {
        LogOnce(&g_logged_rebirth_late, kOwner, "rebirth: no living source left by then; the unit dies");
        DispatchVanillaEffect(p.unit, "Die", 1);
        return;
    }
    void* source = sources[NextUnitReactionRandom() % static_cast<std::uint64_t>(n)];
    if (!SwapCharacterPositions(p.unit, source)) {
        LogOnce(&g_logged_rebirth_swap, kOwner, "rebirth: the swap did not take; reborn where it stands");
    }
    DispatchVanillaEffect(source, "Vaporize", 1, p.unit);
    SetRebirthHealth(p.unit, r.health);
    LogOnce(&g_logged_rebirth, kOwner, "rebirth: a unit came back out of one of its summons");
    void* tactics = FindCharacterTacticsObject(p.unit);
    BoardPosition here{};
    void* ability = r.ability[0] ? BasicGrabShakeAbility(p.unit, r.ability) : nullptr;
    if (ability && tactics && ReadTacticsPosition(tactics, &here)) {
        CastAbilityObjectAt(p.unit, ability, here);
    }
}

bool RebirthRefusesDeath(void* character) {
    if (!g_rebirth_rule_count || !character || UnitIsDead(character)) {
        return false;
    }
    const int rule = RebirthRuleFor(character);
    if (rule < 0) {
        return false;
    }
    int* current = reinterpret_cast<int*>(static_cast<char*>(character) + kCharacterCurrentHealthOffset);
    if (!IsWritableAddress(current, sizeof(int))) {
        return false;
    }
    void* battle = ReadBattleKey(character);
    for (const RebirthPending& p : g_rebirth_pending) {
        if (p.unit == character && p.battle == battle) {
            *current = 1;
            return true;
        }
    }
    void* sources[4];
    if (CollectRebirthSources(character, rule, sources, 4) == 0) {
        return false;
    }
    *current = 1;
    const int slot = g_rebirth_next;
    g_rebirth_next = (slot + 1) % kMaxRebirthPending;
    g_rebirth_pending[slot] = {character, battle, rule};
    if (!QueueGameCallback(character, &RunRebirth, static_cast<std::uintptr_t>(slot))) {
        RunRebirth(static_cast<std::uintptr_t>(slot));
    }
    return true;
}

void* g_rebirth_jaw_battle = nullptr;
int g_rebirth_jaw_round = -1;
volatile LONG g_rebirth_jaw_logs = 0;

void RebirthJawLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_rebirth_jaw_logs) <= 40) {
        Log(kOwner, text);
    }
}

bool RebirthUnitTile(void* unit, BoardPosition* at) {
    void* tactics = unit ? FindCharacterTacticsObject(unit) : nullptr;
    return tactics && ReadTacticsPosition(tactics, at);
}

void RebirthJawTurnBegin(void* character) {
    bool any = false;
    for (int i = 0; i < g_rebirth_rule_count; ++i) {
        any = any || g_rebirth_rules[i].jaw[0];
    }
    if (!any || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    const int round = BattleRound(character);
    if (battle != g_rebirth_jaw_battle) {
        g_rebirth_jaw_battle = battle;
        g_rebirth_jaw_round = round;
        return;
    }
    if (round < 0 || round == g_rebirth_jaw_round) {
        return;
    }
    g_rebirth_jaw_round = round;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(character, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        const int rule = unit && UnitIsDead(unit) ? RebirthRuleFor(unit) : -1;
        BoardPosition body{};
        if (rule < 0 || !g_rebirth_rules[rule].jaw[0] || !RebirthUnitTile(unit, &body)) {
            continue;
        }
        const RebirthRule& r = g_rebirth_rules[rule];
        void* jaw = nullptr;
        BoardPosition jaw_at{};
        for (int j = 0; j < n && !jaw; ++j) {
            void* other = units[j];
            BoardPosition at{};
            if (!other || other == unit || UnitIsDead(other) || !UnitHasRingTag(other, r.jaw) ||
                !RebirthUnitTile(other, &at)) {
                continue;
            }
            const int dx = at.x - body.x;
            const int dy = at.y - body.y;
            if ((dx == 0 && (dy == 1 || dy == -1)) || (dy == 0 && (dx == 1 || dx == -1))) {
                jaw = other;
                jaw_at = at;
            }
        }
        if (!jaw) {
            RebirthJawLog("rebirth: round over, the jaw is not next to the body");
            continue;
        }
        DispatchVanillaEffect(unit, "Revive", 1, unit);
        if (UnitIsDead(unit)) {
            RebirthJawLog("rebirth: Revive did not bring the unit back");
            continue;
        }
        SetRebirthHealth(unit, r.jaw_health);
        RebirthJawLog("rebirth: got up through its jaw");
        void* pickup = r.jaw_pickup[0] ? BasicGrabShakeAbility(unit, r.jaw_pickup) : nullptr;
        if (pickup) {
            CastAbilityObjectAt(unit, pickup, jaw_at);
        }
    }
}
