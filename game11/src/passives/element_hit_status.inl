constexpr int kMaxElementStatusRules = 16;
struct ElementStatusRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    int element_bit;
    int amount;
    int min_level;
    bool board_wide;
};
ElementStatusRule g_element_status_rules[kMaxElementStatusRules] = {};
int g_element_status_rule_count = 0;

void BuildElementStatusRules() {
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_element_status_rule_count < kMaxElementStatusRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "element_hit_status")) {
            continue;
        }
        char element[32];
        char status[kIdBufSize];
        char scope[16];
        if (!GetRuleArg(rule.args, "element", element, sizeof(element)) ||
            !GetRuleArg(rule.args, "status", status, sizeof(status)) ||
            status[0] == 0) {
            Log(kOwner, "rules: element_hit_status needs element= and status=");
            continue;
        }
        const int bit = ElementBitFromText(element);
        if (bit < 0) {
            Log(kOwner, "rules: element_hit_status has an unknown element");
            continue;
        }
        ElementStatusRule& out =
            g_element_status_rules[g_element_status_rule_count++];
        CopyRuleToken(out.passive, sizeof(out.passive), rule.passive,
                      StringLength(rule.passive));
        CopyRuleToken(out.status, sizeof(out.status), status,
                      StringLength(status));
        out.element_bit = bit;
        out.amount = RuleArgInt(rule.args, "amount", 1);
        out.min_level = RuleArgInt(rule.args, "min_level", 1);
        out.board_wide = !(GetRuleArg(rule.args, "scope", scope, sizeof(scope)) &&
                           TextEquals(scope, "victim"));
    }
}

volatile LONG g_logged_ice_agent_explosion = 0;
volatile LONG g_logged_ice_agent_wet = 0;

void ApplyElementStatusRules(void* character, const void* damage_instance) {
    if (g_element_status_rule_count == 0) {
        return;
    }
    const std::uint32_t elements = *reinterpret_cast<const std::uint32_t*>(
        static_cast<const unsigned char*>(damage_instance) +
        kDamageInstanceElementsOffset);
    for (int i = 0; i < g_element_status_rule_count; ++i) {
        const ElementStatusRule& rule = g_element_status_rules[i];
        if ((elements & (1u << rule.element_bit)) == 0) {
            continue;
        }
        LogOnce(&g_logged_ice_agent_explosion, kOwner,
                "element rule: saw a hit carrying a ruled element");
        int level = 0;
        const bool holder_present =
            rule.board_wide
                ? PassiveOnBoard(character, rule.passive, rule.min_level)
                : (CharacterHasPassive(character, rule.passive, &level)
                       ? level >= rule.min_level
                       : rule.min_level <= 1 &&
                             OwnerHasId(character, rule.passive));
        if (!holder_present) {
            continue;
        }
        if (DispatchDirectStatus(character, rule.status, rule.amount,
                                 character, nullptr)) {
            LogOnce(&g_logged_ice_agent_wet, kOwner,
                    "element rule: applied a status from an element hit");
        }
    }
}
