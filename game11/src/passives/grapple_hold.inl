constexpr int kMaxGrappleHolds = 32;
struct GrappleHold {
    void* target;
    void* holder;
    void* battle;
    int rule;
    int level;
};
GrappleHold g_grapple_holds[kMaxGrappleHolds] = {};
int g_grapple_hold_rule_count = 0;
volatile LONG g_logged_grapple_hold = 0;
volatile LONG g_logged_grapple_release = 0;

void BuildGrappleHoldRules() {
    g_grapple_hold_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "grapple_hold")) {
            ++g_grapple_hold_rule_count;
        }
    }
}

int GrappleHoldRuleOf(void* holder, int* level_out) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        int level = 1;
        if (TextEquals(g_gimmick_rules[i].type, "grapple_hold") &&
            CharacterHasPassive(holder, g_gimmick_rules[i].passive, &level)) {
            *level_out = level >= 2 ? 2 : 1;
            return i;
        }
    }
    return -1;
}

void GrappleHoldForgetOtherBattles(void* reference) {
    void* battle = ReadBattleKey(reference);
    if (!battle) {
        return;
    }
    for (GrappleHold& hold : g_grapple_holds) {
        if (hold.target && hold.battle != battle) {
            MemoryZeroBytes(&hold, sizeof(hold));
        }
    }
}

void GrappleHoldRelease(GrappleHold* hold, bool let_go, void* damage_instance) {
    const GimmickRule& rule = g_gimmick_rules[hold->rule];
    char status[kIdBufSize] = {};
    int stacks = 0;
    if (GetRuleArg(rule.args, "status", status, sizeof(status)) && status[0] &&
        ReadLiveStatusStacksByName(hold->target, status, &stacks) && stacks > 0) {
        DispatchDirectStatus(hold->target, status, -1, hold->holder, damage_instance);
    }
    status[0] = 0;
    if (let_go && hold->level >= 2 &&
        GetRuleArg(rule.args, "release2", status, sizeof(status)) && status[0]) {
        DispatchDirectStatus(hold->target, status, 1, hold->holder, damage_instance);
    }
    LogOnce(&g_logged_grapple_release, kOwner, "grapple_hold: a unit was let go");
    MemoryZeroBytes(hold, sizeof(*hold));
}

void GrappleHoldOnGrapple(void* holder, void* target, void* damage_instance) {
    if (g_grapple_hold_rule_count == 0 || !holder || !target || holder == target ||
        !g_vanilla_character_is_enemy || !g_vanilla_character_is_enemy(holder, target, 0)) {
        return;
    }
    int level = 1;
    const int rule = GrappleHoldRuleOf(holder, &level);
    if (rule < 0) {
        return;
    }
    GrappleHoldForgetOtherBattles(target);
    GrappleHold* free_slot = nullptr;
    for (GrappleHold& hold : g_grapple_holds) {
        if (hold.target == target && hold.holder == holder) {
            return;
        }
        if (!hold.target && !free_slot) {
            free_slot = &hold;
        }
    }
    char status[kIdBufSize] = {};
    if (!free_slot || !GetRuleArg(g_gimmick_rules[rule].args, "status", status, sizeof(status)) ||
        !status[0]) {
        return;
    }
    int before = 0;
    int after = 0;
    if (!ReadLiveStatusStacksByName(target, status, &before)) {
        return;
    }
    if (!DispatchDirectStatus(target, status, 1, holder, damage_instance) ||
        !ReadLiveStatusStacksByName(target, status, &after) || after <= before) {
        return;
    }
    free_slot->target = target;
    free_slot->holder = holder;
    free_slot->battle = ReadBattleKey(target);
    free_slot->rule = rule;
    free_slot->level = level;
    LogOnce(&g_logged_grapple_hold, kOwner, "grapple_hold: a Grappled unit got the status");
}

void GrappleHoldRefresh(void* reference, void* damage_instance) {
    if (g_grapple_hold_rule_count == 0 || !reference) {
        return;
    }
    GrappleHoldForgetOtherBattles(reference);
    for (GrappleHold& hold : g_grapple_holds) {
        if (!hold.target) {
            continue;
        }
        if (!CharacterHasPassive(hold.holder, g_gimmick_rules[hold.rule].passive, nullptr)) {
            GrappleHoldRelease(&hold, false, damage_instance);
        } else if (!NativeCharacterHasStatus(hold.target, kGrappledStatusComponentId)) {
            GrappleHoldRelease(&hold, true, damage_instance);
        }
    }
}

void GrappleHoldOnUnitDie(void* unit) {
    if (g_grapple_hold_rule_count == 0 || !unit) {
        return;
    }
    GrappleHoldForgetOtherBattles(unit);
    for (GrappleHold& hold : g_grapple_holds) {
        if (!hold.target) {
            continue;
        }
        if (hold.target == unit) {
            MemoryZeroBytes(&hold, sizeof(hold));
        } else if (hold.holder == unit) {
            GrappleHoldRelease(&hold, false, nullptr);
        }
    }
}
