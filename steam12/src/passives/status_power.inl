constexpr int kMaxStatusPowerRules = 32;
constexpr int kMaxStatusPowerMarks = 32;
constexpr int kAbilityDamageKindOffset = 0x210 + 0x8C;
constexpr int kAbilityDamageRangedFlagOffset = 0x210 + 0x5C;

struct StatusPowerRule {
    char gate[kIdBufSize];
    char status[kIdBufSize];
    int spell_damage;
    bool block_ranged;
    bool block_spells;
};
StatusPowerRule g_status_power_rules[kMaxStatusPowerRules] = {};
int g_status_power_count = 0;

struct StatusPowerMark {
    void* unit;
    void* battle;
    int rule;
};
StatusPowerMark g_status_power_marks[kMaxStatusPowerMarks] = {};
volatile LONG g_logged_status_power = 0;
volatile LONG g_logged_status_power_block = 0;
volatile LONG g_logged_status_power_damage = 0;

bool StatusPowerArgTrue(const char* args, const char* key) {
    char text[16] = {};
    return GetRuleArg(args, key, text, sizeof(text)) && TextEquals(text, "true");
}

void BuildStatusPowerRules() {
    g_status_power_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_status_power_count < kMaxStatusPowerRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "status_power")) {
            continue;
        }
        StatusPowerRule& out = g_status_power_rules[g_status_power_count];
        out = {};
        ReadWatchedStatus(rule, out.status, out.gate);
        out.spell_damage = RuleArgInt(rule.args, "spell_damage", 100);
        out.block_ranged = StatusPowerArgTrue(rule.args, "block_ranged");
        out.block_spells = StatusPowerArgTrue(rule.args, "block_spells");
        ++g_status_power_count;
    }
    for (StatusPowerMark& mark : g_status_power_marks) {
        mark = {};
    }
}

StatusPowerMark* FindStatusPowerMark(void* unit) {
    if (!unit) {
        return nullptr;
    }
    void* battle = ReadBattleKey(unit);
    for (StatusPowerMark& mark : g_status_power_marks) {
        if (mark.unit == unit && mark.battle == battle) {
            return &mark;
        }
    }
    return nullptr;
}

void StatusPowerOnDispatch(const char* status, void* target, int amount) {
    if (g_status_power_count <= 0 || !status || !target || amount <= 0) {
        return;
    }
    for (int r = 0; r < g_status_power_count; ++r) {
        if (!TextEquals(status, g_status_power_rules[r].status) || !WatchedStatusEnabled(target, g_status_power_rules[r].gate)) {
            continue;
        }
        StatusPowerMark* mark = FindStatusPowerMark(target);
        if (!mark) {
            for (StatusPowerMark& free_mark : g_status_power_marks) {
                if (!free_mark.unit || free_mark.battle != ReadBattleKey(free_mark.unit)) {
                    mark = &free_mark;
                    break;
                }
            }
        }
        if (!mark) {
            return;
        }
        *mark = {target, ReadBattleKey(target), r};
        LogOnce(&g_logged_status_power, kOwner, "status_power: a unit got a status_power status");
        return;
    }
}

void StatusPowerTurnBegin(void* character) {
    StatusPowerMark* mark = g_status_power_count > 0 ? FindStatusPowerMark(character) : nullptr;
    if (!mark) {
        return;
    }
    const int rule = mark->rule;
    *mark = {};
    DispatchStatusThroughChain(character, g_status_power_rules[rule].status, -1, character);
}

bool StatusPowerBlocked(void* ability, void* caster) {
    StatusPowerMark* mark = g_status_power_count > 0 ? FindStatusPowerMark(caster) : nullptr;
    if (!mark || !WatchedStatusEnabled(caster, g_status_power_rules[mark->rule].gate) || !ability || CharacterSpellIndex(caster, ability) < 0 ||
        !IsReadableAddress(static_cast<const char*>(ability) + kAbilityDamageKindOffset, sizeof(int))) {
        return false;
    }
    const StatusPowerRule& rule = g_status_power_rules[mark->rule];
    const int kind = *reinterpret_cast<const int*>(static_cast<const char*>(ability) + kAbilityDamageKindOffset);
    const unsigned char flags =
        *(static_cast<const unsigned char*>(ability) + kAbilityDamageRangedFlagOffset);
    const bool blocked = (rule.block_ranged && kind == 1 && (flags & 0x20) != 0) ||
                         (rule.block_spells && (kind == 2 || kind == 4));
    if (blocked) {
        LogOnce(&g_logged_status_power_block, kOwner, "status_power: a ranged/magic spell is greyed out");
    }
    return blocked;
}

const void* StatusPowerDamageFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (g_status_power_count <= 0 || !victim || !damage_instance || !buffer ||
        !g_duke_applying_ability || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    StatusPowerMark* mark = FindStatusPowerMark(attacker);
    if (!mark || !WatchedStatusEnabled(attacker, g_status_power_rules[mark->rule].gate) || AbilityCaster(g_duke_applying_ability) != attacker ||
        CharacterSpellIndex(attacker, g_duke_applying_ability) < 0) {
        return damage_instance;
    }
    const int percent = g_status_power_rules[mark->rule].spell_damage;
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    if (percent == 100 || amount <= 0) {
        return damage_instance;
    }
    MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = (amount * percent + 99) / 100;
    LogOnce(&g_logged_status_power_damage, kOwner, "status_power: a spell hit was made stronger");
    return buffer;
}
