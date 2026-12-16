bool g_force_basic_attack_rule = false;

volatile LONG g_logged_force_basic_attack = 0;
volatile LONG g_logged_force_basic_attack_missing = 0;
void EnforceForcedBasicAttack(void* character) {
    if (!g_force_basic_attack_rule || !character) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        int level = 0;
        if (!TextEquals(rule.type, "force_basic_attack") ||
            !CharacterHasPassive(character, rule.passive, &level)) {
            continue;
        }
        char want[kIdBufSize] = {};
        if (!(level >= 2 && GetRuleArg(rule.args, "ability2", want, sizeof(want))) &&
            !GetRuleArg(rule.args, "ability1", want, sizeof(want))) {
            return;
        }
        char current[kIdBufSize] = {};
        if (IsReadableAddress(static_cast<char*>(character) + 0xD8, sizeof(void*))) {
            const void* ability =
                *reinterpret_cast<void* const*>(static_cast<char*>(character) + 0xD8);
            const char* gon =
                ability && IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                                             sizeof(void*))
                    ? *reinterpret_cast<const char* const*>(
                          static_cast<const char*>(ability) + 0x28)
                    : nullptr;
            if (gon && IsReadableAddress(gon + 0x88, sizeof(GameString))) {
                StdStringReadValue(gon + 0x88, current, sizeof(current));
            }
        }
        if (TextEquals(current, want)) {
            return;
        }
        const void* gon = AbilityDefinitionGon(want);
        void* node = gon ? GonFieldNode(gon, "force_basic_attack_id") : nullptr;
        if (GonNodeType(node) == 0) {
            LogOnce(&g_logged_force_basic_attack_missing, kOwner,
                    "force_basic_attack: ability has no force_basic_attack_id field");
            return;
        }
        DispatchEffectNode(character, "TransformBasicAttack", node);
        LogOnce(&g_logged_force_basic_attack, kOwner,
                "force_basic_attack: basic attack forced back");
        return;
    }
}

void RunForcedBasicAttack(std::uintptr_t payload) {
    void* character = reinterpret_cast<void*>(payload);
    if (!character ||
        !IsReadableAddress(static_cast<char*>(character) +
                               kCharacterCurrentHealthOffset, sizeof(int)) ||
        *reinterpret_cast<const int*>(static_cast<char*>(character) +
                                      kCharacterCurrentHealthOffset) <= 0) {
        return;
    }
    EnforceForcedBasicAttack(character);
}

void RunSkippedSpawnVaporize(std::uintptr_t payload) {
    void* spawned = reinterpret_cast<void*>(payload);
    if (!spawned ||
        !IsReadableAddress(static_cast<char*>(spawned) +
                               kCharacterCurrentHealthOffset, sizeof(int)) ||
        *reinterpret_cast<const int*>(static_cast<char*>(spawned) +
                                      kCharacterCurrentHealthOffset) <= 0) {
        return;
    }
    DispatchVanillaEffect(spawned, "Vaporize", 1);
}
