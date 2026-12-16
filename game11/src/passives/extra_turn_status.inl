volatile LONG g_extra_turn_diag_logs = 0;
volatile LONG g_logged_extra_turn = 0;

void ApplyExtraTurnStatus(void* character, int turn_kind) {
    if (!character || !g_turn_manager_getter) {
        return;
    }
    const GimmickRule* rule = nullptr;
    for (int i = 0; i < g_gimmick_rule_count && !rule; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "extra_turn_status") &&
            OwnerHasId(character, g_gimmick_rules[i].passive)) {
            rule = &g_gimmick_rules[i];
        }
    }
    if (!rule) {
        return;
    }
    char status[kIdBufSize];
    if (!GetRuleArg(rule->args, "status", status, sizeof(status)) || !status[0]) {
        return;
    }
    void* manager = g_turn_manager_getter(character);
    if (!manager ||
        !IsReadableAddress(static_cast<char*>(manager) + 0x118, 0x18)) {
        return;
    }
    TurnNode* sentinel =
        *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    TurnNode* current =
        *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x128);
    if (!sentinel || !current) {
        return;
    }
    int before = 0;
    bool earlier_same = false;
    int guard = 0;
    for (TurnNode* node = sentinel->next; node && node != sentinel && node != current;
         node = node->next) {
        if (++guard > 256 || !IsReadableAddress(node, sizeof(TurnNode))) {
            return;
        }
        ++before;
        if (node->kind != 7 && node->character == character) {
            earlier_same = true;
        }
    }
    if (g_log && InterlockedIncrement(&g_extra_turn_diag_logs) <= 24) {
        char text[200];
        wsprintfA(text,
                  "extra_turn_status diag: turn_kind=%d current_is_owner=%d turns_before=%d earlier_same_unit=%d",
                  turn_kind,
                  (current != sentinel && current->character == character) ? 1 : 0,
                  before, earlier_same ? 1 : 0);
        Log(kOwner, text);
    }
    if (!earlier_same) {
        return;
    }
    DispatchStatusThroughChain(character, status, 1, character);
    LogOnce(&g_logged_extra_turn, kOwner,
            "extra_turn_status: gave the bonus-turn status");
}
