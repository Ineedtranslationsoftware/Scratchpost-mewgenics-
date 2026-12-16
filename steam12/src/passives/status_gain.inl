constexpr const char* kIronCurtainOwner = "ClassGimmicks.IronCurtain";

struct StatusGainKeywordRule {
    const char* holder_passive;
    const char* gained_status;
    const char* granted_effect;
    int granted_amount;
    bool remove_temporary;
    bool mirror_gained_amount;
    char storage[3][kIdBufSize];
};

constexpr int kMaxStatusGainRules = 16;
StatusGainKeywordRule g_status_gain_rules[kMaxStatusGainRules] = {};
int g_status_gain_rule_count = 0;
volatile LONG g_logged_status_gain_keyword = 0;
thread_local bool g_applying_status_gain_keyword = false;

void BuildStatusGainRules() {
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_status_gain_rule_count < kMaxStatusGainRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "status_gain")) {
            continue;
        }
        StatusGainKeywordRule& out = g_status_gain_rules[g_status_gain_rule_count];
        if (!GetRuleArg(rule.args, "gained", out.storage[1], kIdBufSize) ||
            !GetRuleArg(rule.args, "grant", out.storage[2], kIdBufSize) ||
            out.storage[1][0] == 0 || out.storage[2][0] == 0) {
            Log(kOwner, "rules: status_gain needs gained= and grant=");
            continue;
        }
        CopyRuleText(out.storage[0], kIdBufSize, rule.passive);
        out.holder_passive = out.storage[0];
        out.gained_status = out.storage[1];
        out.granted_effect = out.storage[2];
        out.granted_amount = RuleArgInt(rule.args, "amount", 1);
        out.remove_temporary = RuleArgBool(rule.args, "remove_temporary", false);
        out.mirror_gained_amount = RuleArgBool(rule.args, "mirror", false);
        ++g_status_gain_rule_count;
    }
}

const StatusGainKeywordRule* FindStatusGainKeywordRule(void* target,
                                                       const char* status_id) {
    if (!target || !status_id || status_id[0] == 0) {
        return nullptr;
    }
    for (int i = 0; i < g_status_gain_rule_count; ++i) {
        const StatusGainKeywordRule& rule = g_status_gain_rules[i];
        if (TextEquals(status_id, rule.gained_status) &&
            CharacterHasPassive(target, rule.holder_passive, nullptr)) {
            return &rule;
        }
    }
    return nullptr;
}

void TrackStatusEffect(void* target, const char* status, int amount);
void ApplyStatusGainKeyword(void* target, const char* status_id, int amount) {
    if (amount <= 0 || g_applying_status_gain_keyword) {
        return;
    }
    const StatusGainKeywordRule* rule =
        FindStatusGainKeywordRule(target, status_id);
    if (!rule) {
        return;
    }
    LogOnce(&g_logged_status_gain_keyword, kIronCurtainOwner,
            "StatusOnGainStatus applied its configured effect");
    const int granted_amount = rule->mirror_gained_amount
                                   ? amount
                                   : rule->granted_amount;
    g_applying_status_gain_keyword = true;
    if (DispatchVanillaEffect(target, rule->granted_effect, granted_amount)) {
        TrackStatusEffect(target, rule->granted_effect, granted_amount);
    }
    g_applying_status_gain_keyword = false;
}

void* g_arrow_carry_owner = nullptr;
void* g_arrow_carry_node = nullptr;
int g_arrow_carry_index = -1;
