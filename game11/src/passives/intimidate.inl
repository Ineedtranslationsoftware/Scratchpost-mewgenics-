constexpr const char* kIntimidateOwner = "ClassGimmicks.Intimidate";
constexpr int kMaxIntimidateContributions = 64;
struct IntimidateContribution {
    void* target;
    void* holder;
    void* battle;
    int amount;
};
IntimidateContribution
    g_intimidate_contributions[kMaxIntimidateContributions] = {};
volatile LONG g_logged_intimidate_apply = 0;
volatile LONG g_logged_intimidate_remove = 0;
volatile LONG g_logged_intimidate_diag = 0;

IntimidateContribution* FindIntimidateContribution(void* target,
                                                   void* holder) {
    if (!target || !holder) {
        return nullptr;
    }
    for (IntimidateContribution& contribution : g_intimidate_contributions) {
        if (contribution.target == target && contribution.holder == holder) {
            return &contribution;
        }
    }
    return nullptr;
}

void ForgetIntimidateFromOtherBattles(void* reference_character) {
    void* battle = ReadBattleKey(reference_character);
    if (!battle) {
        return;
    }
    for (IntimidateContribution& contribution : g_intimidate_contributions) {
        if (contribution.target && contribution.battle != battle) {
            MemoryZeroBytes(&contribution, sizeof(contribution));
        }
    }
}

void RemoveIntimidateContribution(IntimidateContribution* contribution,
                                  void* damage_instance) {
    if (!contribution || !contribution->target || !contribution->holder ||
        contribution->amount <= 0) {
        return;
    }
    DispatchDirectStatus(contribution->target, "AllStatsUp",
                         contribution->amount, contribution->holder,
                         damage_instance);
    if (g_log && InterlockedIncrement(&g_logged_intimidate_remove) <= 16) {
        Log(kIntimidateOwner,
            "removed Intimidate's All Stats Down contribution");
    }
    MemoryZeroBytes(contribution, sizeof(*contribution));
}

void* FindIntimidateHolder(void* reference_character, void* target,
                           int* level_out) {
    if (!reference_character || !target || !g_vanilla_character_is_enemy ||
        !level_out) {
        return nullptr;
    }
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(reference_character, &width, &height)) {
        return nullptr;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            void* candidate = FindCharacterAtPosition(
                reference_character, {x, y});
            if (!candidate || candidate == target ||
                !g_vanilla_character_is_enemy(candidate, target, 0)) {
                continue;
            }
            int level = 1;
            if (CharacterHasRulePassive(candidate, "intimidate", &level)) {
                *level_out = level >= 2 ? 2 : 1;
                return candidate;
            }
        }
    }
    return nullptr;
}

void IntimidateDiag(const char* message) {
    if (g_log && InterlockedIncrement(&g_logged_intimidate_diag) <= 24) {
        Log(kIntimidateOwner, message);
    }
}

void AddIntimidateContribution(void* target, void* holder, int level,
                               void* damage_instance) {
    ForgetIntimidateFromOtherBattles(target);
    IntimidateContribution* existing =
        FindIntimidateContribution(target, holder);
    if (existing && existing->amount == level) {
        return;
    }
    if (existing) {
        RemoveIntimidateContribution(existing, damage_instance);
    }
    IntimidateContribution* free_slot = nullptr;
    for (IntimidateContribution& contribution : g_intimidate_contributions) {
        if (!contribution.target) {
            free_slot = &contribution;
            break;
        }
    }
    if (!free_slot) {
        IntimidateDiag("no free slot for Intimidate");
        return;
    }
    if (!DispatchDirectStatus(target, "AllStatsUp", -level, holder,
                              damage_instance)) {
        IntimidateDiag("All Stats Down dispatch failed");
        return;
    }
    free_slot->target = target;
    free_slot->holder = holder;
    free_slot->battle = ReadBattleKey(target);
    free_slot->amount = level;
    if (g_log && InterlockedIncrement(&g_logged_intimidate_apply) <= 16) {
        Log(kIntimidateOwner,
            level >= 2 ? "applied tier-2 All Stats Down to Grappled target"
                       : "applied tier-1 All Stats Down to Grappled target");
    }
}

void ApplyIntimidateToGrappledTarget(void* reference_character, void* target,
                                     void* damage_instance) {
    if (!reference_character || !target ||
        !NativeCharacterHasStatus(target, kGrappledStatusComponentId)) {
        return;
    }
    int level = 1;
    void* holder = FindIntimidateHolder(reference_character, target, &level);
    if (!holder) {
        return;
    }
    AddIntimidateContribution(target, holder, level, damage_instance);
}

void ApplyIntimidateFromGrappler(void* holder, void* target,
                                 void* damage_instance) {
    int level = 1;
    if (!holder || !target || holder == target) {
        return;
    }
    if (!CharacterHasRulePassive(holder, "intimidate", &level)) {
        IntimidateDiag("Grappled applied by a unit without Intimidate");
        return;
    }
    AddIntimidateContribution(target, holder, level >= 2 ? 2 : 1,
                              damage_instance);
}

void IntimidateOnUnitDie(void* unit) {
    if (!unit) {
        return;
    }
    ForgetIntimidateFromOtherBattles(unit);
    for (IntimidateContribution& contribution : g_intimidate_contributions) {
        if (contribution.holder == unit && contribution.target != unit) {
            RemoveIntimidateContribution(&contribution, nullptr);
        }
        if (contribution.target == unit || contribution.holder == unit) {
            MemoryZeroBytes(&contribution, sizeof(contribution));
        }
    }
}

void RefreshIntimidateState(void* reference_character,
                            void* damage_instance) {
    ProfileScope profile_scope(kProfRefreshIntimidate);
    if (!reference_character) {
        return;
    }
    ForgetIntimidateFromOtherBattles(reference_character);
    for (IntimidateContribution& contribution : g_intimidate_contributions) {
        if (!contribution.target || !contribution.holder ||
            !NativeCharacterHasStatus(contribution.target,
                                      kGrappledStatusComponentId) ||
            !CharacterHasRulePassive(contribution.holder, "intimidate")) {
            if (contribution.target) {
                RemoveIntimidateContribution(&contribution, damage_instance);
            }
        }
    }

    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(reference_character, &width, &height)) {
        return;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            void* target = FindCharacterAtPosition(
                reference_character, {x, y});
            if (target && NativeCharacterHasStatus(target,
                                                   kGrappledStatusComponentId)) {
                ApplyIntimidateToGrappledTarget(reference_character, target,
                                                damage_instance);
            }
        }
    }
}
