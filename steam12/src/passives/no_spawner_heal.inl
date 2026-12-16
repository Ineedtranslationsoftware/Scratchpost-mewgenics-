constexpr int kMaxNoSpawnerHealRules = 16;
char g_no_spawner_heal_tags[kMaxNoSpawnerHealRules][kIdBufSize] = {};
int g_no_spawner_heal_count = 0;
volatile LONG g_logged_no_spawner_heal = 0;

void BuildNoSpawnerHealRules() {
    g_no_spawner_heal_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_no_spawner_heal_count < kMaxNoSpawnerHealRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "no_spawner_heal") || !rule.passive[0]) {
            continue;
        }
        CopyRuleText(g_no_spawner_heal_tags[g_no_spawner_heal_count], kIdBufSize, rule.passive);
        ++g_no_spawner_heal_count;
    }
}

bool NoSpawnerHealBlocksEffect(const char* status_id, void* target, int amount,
                               void* source, void* damage_instance) {
    if (g_no_spawner_heal_count == 0 || !status_id || !target) {
        return false;
    }
    const bool is_heal = (TextEquals(status_id, "HealthGain") && amount > 0) ||
                         TextEquals(status_id, "FullHeal") ||
                         (TextEquals(status_id, "HealTo") && amount > 0);
    if (!is_heal) {
        return false;
    }
    void* resolved_source = source;
    if (!resolved_source && damage_instance &&
        IsReadableAddress(static_cast<const char*>(damage_instance) + 0x10, sizeof(void*))) {
        resolved_source = *reinterpret_cast<void**>(
            static_cast<char*>(damage_instance) + 0x10);
    }
    if (!resolved_source || resolved_source == target) {
        return false;
    }
    void* spawner = nullptr;
    std::uint64_t spawner_generation = 0;
    if (!ReadAt(resolved_source, kCharacterSpawnerOffset, &spawner) || spawner != target ||
        !ReadAt(resolved_source, kCharacterSpawnerGenerationOffset, &spawner_generation) ||
        !CharacterGenerationIs(spawner, spawner_generation)) {
        return false;
    }
    for (int i = 0; i < g_no_spawner_heal_count; ++i) {
        if (BulletUnitHasTag(resolved_source, g_no_spawner_heal_tags[i])) {
            LogOnce(&g_logged_no_spawner_heal, kOwner,
                    "no_spawner_heal: blocked a spawned unit's heal on its spawner");
            return true;
        }
    }
    return false;
}
