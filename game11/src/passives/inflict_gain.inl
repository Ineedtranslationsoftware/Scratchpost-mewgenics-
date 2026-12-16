constexpr int kMaxInflictGiven = 64;
struct InflictGiven {
    void* unit;
    void* battle;
    int rule;
};
InflictGiven g_inflict_given[kMaxInflictGiven] = {};
int g_inflict_given_next = 0;
int g_inflict_gain_count = 0;
volatile LONG g_logged_inflict_gain = 0;

void BuildInflictGainRules() {
    g_inflict_gain_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "inflict_gain")) {
            ++g_inflict_gain_count;
        }
    }
    for (InflictGiven& given : g_inflict_given) {
        given = {};
    }
}

bool InflictGainRuleMatches(const GimmickRule& rule, void* source, const char* status_id, int* level) {
    char status[kIdBufSize] = {};
    return TextEquals(rule.type, "inflict_gain") && GetRuleArg(rule.args, "status", status, sizeof(status)) &&
           TextEquals(status, status_id) && CharacterHasPassive(source, rule.passive, level);
}

int InflictGainBefore(void* source, void* target, const char* status_id) {
    if (g_inflict_gain_count == 0 || !source || !target || source == target || !status_id) {
        return -1;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        int level = 1;
        if (InflictGainRuleMatches(g_gimmick_rules[i], source, status_id, &level)) {
            int stacks = 0;
            return ReadLiveStatusStacksByName(target, status_id, &stacks) ? stacks : -1;
        }
    }
    return -1;
}

void InflictGainAfter(void* source, void* target, const char* status_id, int before) {
    int stacks = 0;
    if (before != 0 || !ReadLiveStatusStacksByName(target, status_id, &stacks) || stacks <= 0 ||
        !g_vanilla_character_is_enemy || !g_vanilla_character_is_enemy(source, target, 0)) {
        return;
    }
    void* battle = ReadBattleKey(target);
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        int level = 1;
        if (!InflictGainRuleMatches(rule, source, status_id, &level)) {
            continue;
        }
        ForecastList list;
        ForecastTierList(rule.args, "give", level, &list);
        for (int g = 0; g < list.count; ++g) {
            for (int k = 0; k < list.groups[g].count; ++k) {
                const ForecastItem& item = list.groups[g].items[k];
                DispatchDirectStatus(target, item.name, item.amount, source, nullptr);
            }
        }
        char helper[kIdBufSize] = {};
        if (ForecastTierArg(rule.args, "passives", level, helper, sizeof(helper)) && helper[0] &&
            !TextEquals(helper, "none")) {
            bool given = false;
            for (const InflictGiven& entry : g_inflict_given) {
                given = given || (entry.unit == target && entry.battle == battle && entry.rule == i);
            }
            const void* gon = given ? nullptr : AbilityDefinitionGon(helper);
            void* node = gon ? GonFieldNode(gon, "inflict_passives") : nullptr;
            if (node && GonNodeType(node) == 3 && DispatchEffectNode(target, "ApplyPassives", node)) {
                InflictGiven& slot = g_inflict_given[g_inflict_given_next];
                g_inflict_given_next = (g_inflict_given_next + 1) % kMaxInflictGiven;
                slot.unit = target;
                slot.battle = battle;
                slot.rule = i;
            }
        }
        LogOnce(&g_logged_inflict_gain, kOwner, "inflict_gain: a status the owner inflicted brought its extras");
    }
}
