constexpr int kMaxHealBonusRules = 4;
char g_heal_bonus_passive[kMaxHealBonusRules][kIdBufSize] = {};
int g_heal_bonus_percent[kMaxHealBonusRules][2] = {};
int g_heal_bonus_count = 0;

constexpr int kMaxHealRegenRules = 4;
char g_heal_regen_passive[kMaxHealRegenRules][kIdBufSize] = {};
int g_heal_regen_count = 0;

volatile LONG g_logged_heal_bonus = 0;

int HealMissingBonus(void* healer, void* target) {
    for (int i = 0; i < g_heal_bonus_count; ++i) {
        int level = 1;
        if (!CharacterHasPassive(healer, g_heal_bonus_passive[i], &level)) {
            continue;
        }
        const int percent = g_heal_bonus_percent[i][level >= 2 ? 1 : 0];
        if (percent <= 0 ||
            !IsReadableAddress(static_cast<const char*>(target) +
                                   kCharacterCurrentHealthOffset,
                               sizeof(int)) ||
            !IsReadableAddress(static_cast<const char*>(target) +
                                   kCharacterMaxHealthOffset,
                               sizeof(int))) {
            return 0;
        }
        const int current = *reinterpret_cast<const int*>(
            static_cast<const char*>(target) + kCharacterCurrentHealthOffset);
        const int maximum = *reinterpret_cast<const int*>(
            static_cast<const char*>(target) + kCharacterMaxHealthOffset);
        const int missing = maximum - current;
        if (missing <= 0) {
            return 0;
        }
        int bonus = (missing * percent + 99) / 100;
        if (bonus < 1) {
            bonus = 1;
        }
        LogOnce(&g_logged_heal_bonus, kOwner,
                "heal_missing_bonus: added healing from missing health");
        return bonus;
    }
    return 0;
}

int HealRegenRuleFor(void* healer, int* level_out) {
    for (int i = 0; i < g_heal_regen_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(healer, g_heal_regen_passive[i], &level)) {
            *level_out = level;
            return i;
        }
    }
    return -1;
}
