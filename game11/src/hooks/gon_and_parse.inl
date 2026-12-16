void ApplyModularManaCosts(void* ability);
void ApplyHealthManaCost(void* ability);

AbilityParseFn g_original_ability_parse = nullptr;

void __fastcall Hook_AbilityParse(void* ability) {
    ProfileScope profile_scope(kProfAbilityParse);
    TryInstallDeferredGonFieldHook();
    AbilityParseFn original = g_original_ability_parse;
    if (original) {
        original(ability);
    }
    GlotonApplyMoveCost(ability);
    ApplyModuleUpgradeDamage(ability);
    ApplyStockMana(ability);
    ApplyModularManaCosts(ability);
    ApplyFreeRepeatMana(ability);
    AbilityKeywordInfo* keywords =
        const_cast<AbilityKeywordInfo*>(AbilityKeywords(ability));
    if (keywords->card_deck) {
        NoteCardDeckHolder(ability);
    }
    if (keywords->card_cost) {
        ApplyCardCost(ability);
    }
    ApplyHealthManaCost(ability);
    if (keywords->parse_clean) {
        InstallAbilityTargetValidHook(ability);
        return;
    }
    const LONG registered_before =
        g_custom_restriction_count + g_follow_up_ability_count +
        g_group_fuse_ability_config_count +
        g_ground_trajectory_ability_count;
    RegisterAbilityRestrictions(ability);
    RegisterFollowUpAbility(ability);
    RegisterGroupFuseAbility(ability);
    RegisterGroundTrajectoryAbility(ability);
    RegisterAiVisualDefectAbility(ability);
    EnableRicochetPreview(ability);
    const LONG registered_after =
        g_custom_restriction_count + g_follow_up_ability_count +
        g_group_fuse_ability_config_count +
        g_ground_trajectory_ability_count;
    if (registered_after == registered_before && !keywords->ricochet && !keywords->shotgun &&
        !keywords->weeping_angel_los_probe && keywords->gon) {
        keywords->parse_clean = true;
    }
    InstallAbilityTargetValidHook(ability);
}
