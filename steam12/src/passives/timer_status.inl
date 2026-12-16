constexpr int kMaxTimerStatusRules = 4;
char g_timer_status_passive[kMaxTimerStatusRules][kIdBufSize] = {};
char g_timer_status_status[kMaxTimerStatusRules][kIdBufSize] = {};
int g_timer_status_amount[kMaxTimerStatusRules] = {};
int g_timer_status_count = 0;
void* g_timer_status_done[8] = {};

void BuildTimerStatusRules() {
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_timer_status_count < kMaxTimerStatusRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "timer_status")) {
            continue;
        }
        const int n = g_timer_status_count;
        CopyRuleText(g_timer_status_passive[n], kIdBufSize, rule.passive);
        if (!GetRuleArg(rule.args, "status", g_timer_status_status[n],
                        sizeof(g_timer_status_status[n]))) {
            continue;
        }
        g_timer_status_amount[n] = RuleArgInt(rule.args, "amount", 1);
        ++g_timer_status_count;
    }
}
