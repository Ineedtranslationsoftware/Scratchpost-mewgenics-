constexpr int kMaxAbilityKillRules = 4;
constexpr int kMaxAbilityKillIds = 6;

struct AbilityKillRule {
    char tag[kIdBufSize];
    char ids[kMaxAbilityKillIds][kIdBufSize];
    int id_count;
};
AbilityKillRule g_ability_kill_rules[kMaxAbilityKillRules] = {};
int g_ability_kill_rule_count = 0;
volatile LONG g_ability_kill_logs = 0;

void BuildAbilityKillRules() {
    g_ability_kill_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "ability_kill")) {
            continue;
        }
        if (g_ability_kill_rule_count >= kMaxAbilityKillRules) {
            Log(kOwner, "rules: too many ability_kill lines, the rest are ignored");
            break;
        }
        AbilityKillRule& out = g_ability_kill_rules[g_ability_kill_rule_count];
        out = {};
        CopyRuleText(out.tag, sizeof(out.tag), rule.passive);
        char list[400] = {};
        if (!out.tag[0] || !GetRuleArg(rule.args, "abilities", list, sizeof(list)) || !list[0]) {
            Log(kOwner, "rules: ability_kill needs a tag and abilities=; line ignored");
            continue;
        }
        const char* cursor = list;
        while (*cursor && out.id_count < kMaxAbilityKillIds) {
            const char* end = cursor;
            while (*end && *end != ',') {
                ++end;
            }
            if (end > cursor) {
                CopyRuleToken(out.ids[out.id_count], sizeof(out.ids[0]), cursor,
                              static_cast<SIZE_T>(end - cursor));
                ++out.id_count;
            }
            cursor = *end ? end + 1 : end;
        }
        if (out.id_count > 0) {
            ++g_ability_kill_rule_count;
        }
    }
}

int AbilityKillWatch(void* character, const void* damage_instance, void** attacker) {
    *attacker = nullptr;
    if (!g_ability_kill_rule_count || !character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(character) + 0x4C2)) {
        return -1;
    }
    const unsigned char* instance = static_cast<const unsigned char*>(damage_instance);
    void* ability = *reinterpret_cast<void* const*>(instance + kDamageInstanceAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x30)) {
        return -1;
    }
    for (int r = 0; r < g_ability_kill_rule_count; ++r) {
        const AbilityKillRule& rule = g_ability_kill_rules[r];
        bool listed = false;
        for (int k = 0; k < rule.id_count && !listed; ++k) {
            listed = AbilityHasId(ability, rule.ids[k]);
        }
        if (listed && CharacterHasStrictTag(character, rule.tag)) {
            *attacker = *reinterpret_cast<void* const*>(instance + 0x10);
            return r;
        }
    }
    return -1;
}

struct AbilityKillPending {
    void* unit;
    void* battle;
    void* attacker;
    std::uint64_t attacker_generation;
};
constexpr int kMaxAbilityKillPending = 4;
AbilityKillPending g_ability_kill_pending[kMaxAbilityKillPending] = {};
int g_ability_kill_pending_next = 0;

void RunAbilityKill(std::uintptr_t payload) {
    AbilityKillPending& entry = g_ability_kill_pending[payload % kMaxAbilityKillPending];
    const AbilityKillPending d = entry;
    entry = {};
    if (!d.unit || ReadBattleKey(d.unit) != d.battle || UnitIsDead(d.unit) ||
        !FollowUpCharacterAlive(d.unit)) {
        return;
    }
    const bool attacker_here = d.attacker && CharacterGenerationIs(d.attacker, d.attacker_generation) &&
                               ReadBattleKey(d.attacker) == d.battle && !UnitIsDead(d.attacker);
    DispatchVanillaEffect(d.unit, "Die", 1, attacker_here ? d.attacker : d.unit);
}

void AbilityKillAfterHit(void* character, int rule, void* attacker, bool missed) {
    if (rule < 0 || rule >= g_ability_kill_rule_count || missed || UnitIsDead(character)) {
        return;
    }
    if (g_log && InterlockedIncrement(&g_ability_kill_logs) <= 24) {
        char text[160];
        wsprintfA(text, "ability_kill %s: hit by a listed ability, it dies", g_ability_kill_rules[rule].tag);
        Log(kOwner, text);
    }
    const int slot = g_ability_kill_pending_next;
    g_ability_kill_pending_next = (slot + 1) % kMaxAbilityKillPending;
    AbilityKillPending entry = {character, ReadBattleKey(character), nullptr, 0};
    if (attacker && attacker != character && ReadCharacterGeneration(attacker, &entry.attacker_generation)) {
        entry.attacker = attacker;
    }
    g_ability_kill_pending[slot] = entry;
    if (!QueueGameCallback(character, &RunAbilityKill, static_cast<std::uintptr_t>(slot))) {
        RunAbilityKill(static_cast<std::uintptr_t>(slot));
    }
}
