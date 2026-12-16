int g_dream_switch_gain_count = 0;
volatile LONG g_logged_dream_toggle = 0;
volatile LONG g_logged_dream_switch_gain = 0;

void BuildDreamExtraRules() {
    g_dream_switch_gain_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "dream_switch_gain")) {
            ++g_dream_switch_gain_count;
        }
    }
}

void RunDreamSwitchGain(std::uintptr_t payload) {
    void* unit = reinterpret_cast<void*>(payload);
    if (g_dream_switch_gain_count == 0 || !unit || !FollowUpCharacterAlive(unit)) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "dream_switch_gain")) {
            continue;
        }
        const int level = DukePassiveLevel(unit, rule.passive);
        if (level <= 0) {
            continue;
        }
        ForecastList list;
        ForecastTierList(rule.args, "give", level, &list);
        for (int g = 0; g < list.count; ++g) {
            for (int k = 0; k < list.groups[g].count; ++k) {
                const ForecastItem& item = list.groups[g].items[k];
                DispatchVanillaEffect(unit, item.name, item.amount, unit);
            }
        }
        LogOnce(&g_logged_dream_switch_gain, kOwner, "dream_switch_gain: a switch gave its effects");
    }
}

void QueueDreamSwitchGain(void* unit) {
    if (g_dream_switch_gain_count == 0 || !unit) {
        return;
    }
    if (!QueueGameCallback(unit, &RunDreamSwitchGain, reinterpret_cast<std::uintptr_t>(unit))) {
        RunDreamSwitchGain(reinterpret_cast<std::uintptr_t>(unit));
    }
}

void RunDreamToggle(std::uintptr_t payload) {
    void* unit = reinterpret_cast<void*>(payload);
    DreamUnit* dreamer = unit && FollowUpCharacterAlive(unit) ? FindDreamUnit(unit, false) : nullptr;
    if (!dreamer) {
        return;
    }
    if (dreamer->dreaming) {
        int uncontrollable = 0;
        ReadLiveStatusStacksByName(unit, "Uncontrollable", &uncontrollable);
        if (uncontrollable > 0) {
            return;
        }
        WakeDreamer(unit, dreamer);
    } else {
        StartDream(unit, dreamer);
    }
    LogOnce(&g_logged_dream_toggle, kOwner, "dream_turns: dream_toggle switched the caster's state");
    RunDreamSwitchGain(payload);
}

void DreamToggleAfterTrigger(void* ability, void* caster) {
    const void* gon = g_dream_rule_count > 0 && ability && caster ? DukeAbilityGon(ability) : nullptr;
    if (!gon || !GonHasField(gon, "dream_toggle") || !FindDreamUnit(caster, true)) {
        return;
    }
    if (!QueueGameCallback(caster, &RunDreamToggle, reinterpret_cast<std::uintptr_t>(caster))) {
        RunDreamToggle(reinterpret_cast<std::uintptr_t>(caster));
    }
}
