void ScratchpostStandaloneDefaults() {
    g_setting_overlay_ui = false;
    g_setting_stock_ticker = false;
    g_setting_module_panel = false;
    g_setting_erzat_device = false;
    g_setting_erzat_analog = false;
    g_setting_class_ui = false;
    g_setting_shader_ui = false;
    g_setting_card_menu = false;
    g_setting_card_fx = false;
    g_setting_tainted_collar_ui = false;
    g_setting_house_enabled = false;
    g_setting_house_overhaul = false;
    g_setting_house_bonds = false;
    g_setting_house_lively = false;
    g_setting_house_soap_opera = false;
    g_setting_house_class_gimmicks = false;
    g_setting_house_class_idles = false;
    g_setting_house_cat_poses = false;
    g_setting_house_cat_talk = false;
    g_setting_house_radio = false;
    g_setting_house_extra_npcs = false;
    g_setting_house_zoom_camera = false;
    g_setting_house_overview_heads = false;
    g_setting_butch_hints = false;
    g_setting_levelup_spinner = false;
    g_setting_extra_passive_levelups = false;
    g_setting_custom_bosses = false;
    g_setting_boss_intro_quotes = false;
    g_setting_map_edges = false;
    g_setting_sounds = false;
    g_setting_missing_ability_guard = false;
    g_setting_missing_ability_warn = false;
    g_raw_stock_ticker = false;
    g_raw_module_panel = false;
    g_raw_class_ui = false;
    g_raw_card_menu = false;
    g_raw_card_fx = false;
    g_raw_tainted_collar_ui = false;
    g_raw_house_overhaul = false;
    g_raw_house_bonds = false;
    g_raw_house_lively = false;
    g_raw_house_soap_opera = false;
    g_raw_house_class_gimmicks = false;
    g_raw_house_class_idles = false;
    g_raw_house_cat_poses = false;
    g_raw_house_cat_talk = false;
    g_raw_house_radio = false;
    g_raw_house_extra_npcs = false;
    g_raw_house_zoom_camera = false;
    g_raw_house_overview_heads = false;
    g_setting_swf_ui_pref = false;
    g_setting_swf_ui = false;
    g_setting_asymmetric_kittens = 0;
}

bool InstallHooks() {
    MewjectorApi api = LoadMewjectorApi();
    g_log = api.log;
    g_install_hook = api.install_hook;
    if (!api.ok()) {
        return false;
    }

    const int api_version = api.get_version();
    if (api_version <= 0) {
        Log(kOwner, "Mewjector API version check failed; Scratchpost disabled");
        return false;
    }

    const std::uintptr_t game_base = api.get_game_base();
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(game_base);
    if (!IsReadableAddress(dos, sizeof(*dos)) || dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew <= 0 || dos->e_lfanew > 0x100000) {
        Log(kOwner, "invalid game PE header; hooks not installed");
        return false;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(game_base + dos->e_lfanew);
    if (!IsReadableAddress(nt, sizeof(*nt)) || nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt->FileHeader.TimeDateStamp != 0x6B2037BD ||
        nt->OptionalHeader.SizeOfImage != 0x015B4000) {
        Log(kOwner, "unsupported Mewgenics build (expected 6B2037BD, Steam 1.2); hooks not installed");
        return false;
    }
    if (!ScratchpostStart()) {
        Log(kOwner,"No active consumers or conflicting runtime. No hooks installed.");
        return false;
    }
    if (!ScratchpostContent()) ScratchpostStandaloneDefaults();
    Log(kOwner,ScratchpostContent() ? "Scratchpost API 1 with ReAbandoned" : "Scratchpost API 1 standalone");
    g_game_base = game_base;
    void* native_status_query = reinterpret_cast<void*>(
        game_base + kNativeStatusComponentQueryRva);
    const bool status_query_hooked =
        IsMewjectorHookEntry(game_base, kNativeStatusComponentQueryRva);
    if (status_query_hooked ||
        PrologueMatches(game_base, kNativeStatusComponentQueryRva,
                        kExpectedNativeStatusComponentQueryPrologue,
                        sizeof(kExpectedNativeStatusComponentQueryPrologue))) {
        g_native_status_component_query =
            reinterpret_cast<NativeStatusComponentQueryFn>(native_status_query);
        void* native_game_free =
            reinterpret_cast<void*>(game_base + kNativeGameFreeRva);
        if (PrologueMatches(game_base, kNativeGameFreeRva,
                            kExpectedNativeGameFreePrologue,
                            sizeof(kExpectedNativeGameFreePrologue)) &&
            IsExecutableAddress(native_game_free, 16)) {
            g_native_game_free = reinterpret_cast<NativeGameFreeFn>(
                native_game_free);
            Log(kOwner, status_query_hooked
                            ? "resolved native status-component query (through its hook) and vector free"
                            : "resolved native status-component query and vector free");
        } else {
            g_native_status_component_query = nullptr;
            Log(kOwner, "native status-component vector free unavailable");
        }
    } else {
        Log(kOwner, "native status-component query prologue mismatch");
    }
    void* ability_apply_at_tile = reinterpret_cast<void*>(
        game_base + kAbilityApplyAtTileRva);
    if (IsExecutableAddress(ability_apply_at_tile, 16)) {
        g_ability_apply_at_tile =
            reinterpret_cast<AbilityApplyAtTileFn>(ability_apply_at_tile);
        Log(kRicochetOwner, "resolved native tile-based ability application");
    } else {
        Log(kRicochetOwner,
            "native tile-based ability application unavailable");
    }
    void* custom_vector_assign = reinterpret_cast<void*>(
        game_base + kCustomVectorAssignRva);
    if (IsExecutableAddress(custom_vector_assign, 16)) {
        g_custom_vector_assign =
            reinterpret_cast<CustomVectorAssignFn>(custom_vector_assign);
        Log(kRicochetOwner, "resolved native overlay vector assignment");
    } else {
        Log(kRicochetOwner,
            "native overlay vector assignment unavailable");
    }
    void* bounce_bonk_resize = reinterpret_cast<void*>(
        game_base + kBounceDashBonkResizeRva);
    if (IsExecutableAddress(bounce_bonk_resize, 16)) {
        g_bounce_dash_bonk_resize =
            reinterpret_cast<BounceDashBonkResizeFn>(bounce_bonk_resize);
        Log(kOwner, "resolved native BounceDash bonk-vector resize");
    } else {
        Log(kOwner, "native BounceDash bonk-vector resize unavailable");
    }
    void* bounce_collision = reinterpret_cast<void*>(
        game_base + kBounceDashCollisionRva);
    if (IsExecutableAddress(bounce_collision, 16)) {
        g_bounce_dash_collision =
            reinterpret_cast<BounceDashCollisionFn>(bounce_collision);
        Log(kOwner, "resolved native BounceDash collision predicate");
    } else {
        Log(kOwner, "native BounceDash collision predicate unavailable");
    }
    void* vanilla_is_enemy =
        reinterpret_cast<void*>(game_base + kCharacterIsEnemyRva);
    if (IsExecutableAddress(vanilla_is_enemy, 16)) {
        g_vanilla_character_is_enemy =
            reinterpret_cast<CharacterIsEnemyFn>(vanilla_is_enemy);
        Log(kConeProbeOwner, "resolved vanilla Character::IsEnemy predicate");
    } else {
        Log(kConeProbeOwner, "vanilla Character::IsEnemy predicate unavailable");
    }
    void* vanilla_direction = reinterpret_cast<void*>(
        game_base + kTacticsObjectDirectionRva);
    if (IsExecutableAddress(vanilla_direction, 16)) {
        g_vanilla_tactics_direction =
            reinterpret_cast<TacticsObjectDirectionFn>(vanilla_direction);
        Log(kSculptureOwner,
            "resolved vanilla front-cone direction helper");
    } else {
        Log(kSculptureOwner,
            "vanilla front-cone direction helper unavailable");
    }
    void* vanilla_find_ability =
        reinterpret_cast<void*>(game_base + kCharacterFindAbilityRva);
    if (PrologueMatches(game_base, kCharacterFindAbilityRva,
                        kExpectedCharacterFindAbilityPrologue,
                        sizeof(kExpectedCharacterFindAbilityPrologue)) &&
        IsExecutableAddress(vanilla_find_ability, 24)) {
        g_character_find_ability =
            reinterpret_cast<CharacterFindAbilityFn>(vanilla_find_ability);
        Log(kGroupFuseOwner, "resolved Character::FindAbility");
    } else {
        Log(kGroupFuseOwner,
            "Character::FindAbility bytes did not match; native ability cast disabled");
    }
    if (PrologueMatches(game_base, kCharacterRefreshAbilitiesRva,
                        kExpectedCharacterRefreshAbilitiesPrologue,
                        sizeof(kExpectedCharacterRefreshAbilitiesPrologue))) {
        g_character_refresh_abilities = reinterpret_cast<CharacterRefreshAbilitiesFn>(
            game_base + kCharacterRefreshAbilitiesRva);
    } else {
        Log(kOwner,
            "Character::RefreshAbilities bytes did not match; evolve_after_cast disabled");
    }
    if (PrologueMatches(game_base, kCharacterAttachPassiveSlotRva,
                        kExpectedCharacterAttachPassiveSlotPrologue,
                        sizeof(kExpectedCharacterAttachPassiveSlotPrologue)) &&
        PrologueMatches(game_base, kCharacterDetachPassiveSlotRva,
                        kExpectedCharacterDetachPassiveSlotPrologue,
                        sizeof(kExpectedCharacterDetachPassiveSlotPrologue))) {
        g_character_attach_passive = reinterpret_cast<CharacterPassiveSlotFn>(
            game_base + kCharacterAttachPassiveSlotRva);
        g_character_detach_passive = reinterpret_cast<CharacterPassiveSlotFn>(
            game_base + kCharacterDetachPassiveSlotRva);
    } else {
        Log(kOwner,
            "passive slot attach/detach bytes did not match; turn_disorder disabled");
    }

    if (PrologueMatches(game_base, kAbilityEffectDispatchRva,
                        kExpectedAbilityEffectDispatchPrologue,
                        sizeof(kExpectedAbilityEffectDispatchPrologue)) ||
        IsMewjectorHookEntry(game_base, kAbilityEffectDispatchRva)) {
        void* original_effect_dispatch = nullptr;
        if (api.install_hook(
                kAbilityEffectDispatchRva, 0,
                reinterpret_cast<void*>(&Hook_AbilityEffectDispatch),
                &original_effect_dispatch, 30, kConeProbeOwner) &&
            original_effect_dispatch &&
            IsExecutableAddress(original_effect_dispatch, 16)) {
            g_original_effect_dispatch = reinterpret_cast<
                AbilityEffectDispatchFn>(original_effect_dispatch);
            g_effect_dispatch = g_original_effect_dispatch;
            g_effect_dispatch_entry = reinterpret_cast<AbilityEffectDispatchFn>(
                game_base + kAbilityEffectDispatchRva);
            Log(kConeProbeOwner, "installed Stealth effect observer");
        } else {
            g_effect_dispatch = reinterpret_cast<AbilityEffectDispatchFn>(
                game_base + kAbilityEffectDispatchRva);
            Log(kConeProbeOwner,
                "Stealth effect observer unavailable; using vanilla dispatcher");
        }
    } else {
        Log(kSevenOwner,
            "effect dispatcher bytes did not match; TaintedTwo disabled");
    }

    InstallOurEffectsHook(api, game_base);

    if (PrologueMatches(game_base, kPassiveAuraBeginTurnRva,
                        kExpectedPassiveAuraBeginTurnPrologue,
                        sizeof(kExpectedPassiveAuraBeginTurnPrologue))) {
        void* original_aura_begin_turn = nullptr;
        if (api.install_hook(
                kPassiveAuraBeginTurnRva, 0,
                reinterpret_cast<void*>(&Hook_PassiveAuraBeginTurn),
                &original_aura_begin_turn, 30, kSculptureOwner) &&
            original_aura_begin_turn &&
            IsExecutableAddress(original_aura_begin_turn, 16)) {
            g_original_passive_aura_begin_turn =
                reinterpret_cast<PassiveAuraBeginTurnFn>(
                    original_aura_begin_turn);
            Log(kSculptureOwner,
                "installed Lucky Charm native aura context hook");
        } else {
            Log(kSculptureOwner,
                "failed to install Lucky Charm native aura context hook");
        }
    } else {
        Log(kSculptureOwner,
            "Passive::AuraBeginTurn bytes did not match; Lucky Charm translation disabled");
    }

    if (PrologueMatches(game_base, kTemporaryApplyRva,
                        kExpectedTemporaryApplyPrologue,
                        sizeof(kExpectedTemporaryApplyPrologue)) ||
        IsMewjectorHookEntry(game_base, kTemporaryApplyRva)) {
        void* original_temporary_apply = nullptr;
        if (api.install_hook(
                kTemporaryApplyRva, 0,
                reinterpret_cast<void*>(&Hook_TemporaryApply),
                &original_temporary_apply, 30, kIronCurtainOwner) &&
            original_temporary_apply &&
            IsExecutableAddress(original_temporary_apply, 16)) {
            g_original_temporary_apply = reinterpret_cast<TemporaryApplyFn>(
                original_temporary_apply);
            Log(kIronCurtainOwner,
                "installed Temporary status application hook");
        } else {
            Log(kIronCurtainOwner,
                "Temporary status application hook unavailable");
        }
    } else {
        Log(kIronCurtainOwner,
            "Temporary status application bytes did not match");
    }

    {
        void* sa = reinterpret_cast<void*>(game_base + kStringAssignRva);
        if (IsExecutableAddress(sa, 16)) {
            g_string_assign = reinterpret_cast<StringAssignFn>(sa);
        }
        void* refresh_name = reinterpret_cast<void*>(
            game_base + kCharacterRefreshDerivedNameRva);
        if (IsExecutableAddress(refresh_name, 16)) {
            g_character_refresh_derived_name =
                reinterpret_cast<CharacterRefreshDerivedNameFn>(refresh_name);
        } else {
            Log(kOwner, "native character name refresh unavailable");
        }
    }

    g_gon_get_field_raw = reinterpret_cast<GonGetFieldFn>(
        game_base + kGonGetFieldRva);
    g_gon_get_field = &SafeGonGetField;
    g_gon_value_to_string = reinterpret_cast<GonValueToStringFn>(
        game_base + kGonValueToStringRva);
    g_gon_begin = reinterpret_cast<GonBeginFn>(game_base + kGonBeginRva);
    g_gon_end = reinterpret_cast<GonEndFn>(game_base + kGonEndRva);
    g_game_string_destroy = reinterpret_cast<GameStringDestroyFn>(
        game_base + kGameStringDestroyRva);

    SetupForecastElements(game_base);

    InterlockedExchange(&g_deferred_gon_alias_pending, 1);

    if (g_string_assign &&
        PrologueMatches(game_base, kAbilityParseRva,
                        kExpectedAbilityParsePrologue,
                        sizeof(kExpectedAbilityParsePrologue))) {
        void* orig_parse = nullptr;
        if (api.install_hook(kAbilityParseRva, 0,
                             reinterpret_cast<void*>(&Hook_AbilityParse),
                             &orig_parse, 30, kSculptureOwner) &&
            orig_parse && IsExecutableAddress(orig_parse, 16)) {
            g_original_ability_parse = reinterpret_cast<AbilityParseFn>(
                orig_parse);
            Log(kSculptureOwner,
                "installed GON custom-field parser");
        } else {
            Log(kSculptureOwner,
                "failed to install GON restriction parser");
        }
    } else {
        Log(kSculptureOwner,
            "ability parser bytes did not match; custom restriction disabled");
    }

    if (ScratchpostContent() || g_map_edge_rule_count > 0 || g_map_music_count > 0 || g_chapter_status_any) {
        if (PrologueMatches(game_base, kPathoMusicManagerRva, kPathoMusicManagerBytes, sizeof(kPathoMusicManagerBytes)) &&
            PrologueMatches(game_base, kPathoMusicSelectRva, kPathoMusicSelectBytes, sizeof(kPathoMusicSelectBytes))) {
            g_patho_music_manager = reinterpret_cast<PathoMusicManagerFn>(game_base + kPathoMusicManagerRva);
            g_patho_music_select = reinterpret_cast<PathoMusicSelectFn>(game_base + kPathoMusicSelectRva);
        }
        void* original_return = nullptr;
        if (PrologueMatches(game_base, kPathoMapReturnRva, kPathoMapReturnBytes, sizeof(kPathoMapReturnBytes)) &&
            api.install_hook(kPathoMapReturnRva, 0, reinterpret_cast<void*>(&Hook_PathoMapReturn),
                             &original_return, 30, kOwner) && original_return) {
            g_patho_original_return = reinterpret_cast<PathoMapFn>(original_return);
            Log(kOwner, "installed map-return theme/edges/chapter hook");
        }
        void* original_show = nullptr;
        if (PrologueMatches(game_base, kPathoMapShowRva, kPathoMapShowBytes, sizeof(kPathoMapShowBytes)) &&
            api.install_hook(kPathoMapShowRva, 0, reinterpret_cast<void*>(&Hook_PathoMapShow),
                             &original_show, 30, kOwner) && original_show) {
            g_patho_original_show = reinterpret_cast<PathoMapFn>(original_show);
            Log(kOwner, "installed map-open theme/edges/chapter hook");
        }
    }
    if (ScratchpostContent()) {
        if (PrologueMatches(game_base, kCatDataBreedRva,
                            kExpectedCatDataBreedPrologue,
                            sizeof(kExpectedCatDataBreedPrologue)) ||
            IsMewjectorHookEntry(game_base, kCatDataBreedRva)) {
            void* original = nullptr;
            if (api.install_hook(kCatDataBreedRva, 0,
                                 reinterpret_cast<void*>(&Hook_CatDataBreed),
                                 &original, 30, kSculptureOwner) &&
                original && IsExecutableAddress(original, 16)) {
                g_original_breed = reinterpret_cast<CatDataBreedFn>(original);
                InterlockedExchange(&g_hook_ready, 1);
                Log(kSculptureOwner, "installed Puffer genetic injury hook");
            } else {
                Log(kSculptureOwner,
                    "failed to install Puffer genetic injury hook; breeding features off");
            }
        } else {
            Log(kSculptureOwner,
                "CatData::breed bytes did not match; breeding features off");
        }
    }
    if (ScratchpostContent() || g_no_breeding_count > 0) {
        if (PrologueMatches(game_base, kCatAttractionRva, kExpectedCatAttractionPrologue,
                            sizeof(kExpectedCatAttractionPrologue)) ||
            IsMewjectorHookEntry(game_base, kCatAttractionRva)) {
            void* original = nullptr;
            if (api.install_hook(kCatAttractionRva, 0, reinterpret_cast<void*>(&Hook_CatAttraction),
                                 &original, 30, kOwner) &&
                original && IsExecutableAddress(original, 16)) {
                g_original_cat_attraction = reinterpret_cast<CatAttractionFn>(original);
                Log(kOwner, "installed no_breeding pair score hook");
            } else {
                Log(kOwner, "failed to install no_breeding pair score hook");
            }
        } else {
            Log(kOwner, "pair score bytes did not match; no_breeding disabled");
        }
    }

    if (PrologueMatches(game_base, kAbilityTriggerRva,
                        kExpectedAbilityTriggerPrologue,
                        sizeof(kExpectedAbilityTriggerPrologue))) {
        void* orig_trigger = nullptr;
        if (api.install_hook(kAbilityTriggerRva, 0,
                             reinterpret_cast<void*>(&Hook_AbilityTrigger),
                             &orig_trigger, 30, kOwner) &&
            orig_trigger && IsExecutableAddress(orig_trigger, 16)) {
            g_original_ability_trigger = reinterpret_cast<AbilityTriggerFn>(
                orig_trigger);
            Log(kOwner, "installed Wrap ability-trigger pre-cache hook");
        } else {
            Log(kOwner, "failed to install Wrap ability-trigger pre-cache hook");
        }
    } else {
        Log(kOwner,
            "Ability::trigger bytes did not match; Wrap pre-cache disabled");
    }

    if (PrologueMatches(game_base, kAoeAnimationDispatchRva,
                        kExpectedAoeAnimationDispatchPrologue,
                        sizeof(kExpectedAoeAnimationDispatchPrologue))) {
        void* original_animation_dispatch = nullptr;
        if (api.install_hook(
                kAoeAnimationDispatchRva, 0,
                reinterpret_cast<void*>(&Hook_AoeAnimationDispatch),
                &original_animation_dispatch, 30, kOwner) &&
            original_animation_dispatch &&
            IsExecutableAddress(original_animation_dispatch, 16)) {
            g_original_aoe_animation_dispatch =
                reinterpret_cast<AoeAnimationDispatchFn>(
                    original_animation_dispatch);
            Log(kOwner, "installed Jingwei queued-animation actor hook");
        } else {
            Log(kOwner, "failed to install Jingwei queued-animation actor hook");
        }
    } else {
        Log(kOwner,
            "queued-animation callback bytes did not match; Jingwei animation routing disabled");
    }

    if (PrologueMatches(game_base, kBouncyOnHitRva,
                        kExpectedBouncyOnHitPrologue,
                        sizeof(kExpectedBouncyOnHitPrologue))) {
        void* original_bouncy_on_hit = nullptr;
        if (api.install_hook(
                kBouncyOnHitRva, 0,
                reinterpret_cast<void*>(&Hook_BouncyOnHit),
                &original_bouncy_on_hit, 30, kSpitVolleyOwner) &&
            original_bouncy_on_hit &&
            IsExecutableAddress(original_bouncy_on_hit, 16)) {
            g_original_bouncy_on_hit = reinterpret_cast<BouncyOnHitFn>(
                original_bouncy_on_hit);
            Log(kSpitVolleyOwner,
                "installed Spit Volley OnHit fan-out hook");
        } else {
            Log(kSpitVolleyOwner,
                "failed to install Spit Volley OnHit fan-out hook");
        }
    } else {
        Log(kSpitVolleyOwner,
            "BouncyProjectiles OnHit bytes did not match; fan-out disabled");
    }

    if (PrologueMatches(game_base, kThrowAbilityTargetsRva,
                        kExpectedThrowAbilityTargetsPrologue,
                        sizeof(kExpectedThrowAbilityTargetsPrologue))) {
        void* orig_throw_targets = nullptr;
        if (api.install_hook(
                kThrowAbilityTargetsRva, 0,
                reinterpret_cast<void*>(&Hook_ThrowAbilityTargets),
                &orig_throw_targets, 30, kOwner) &&
            orig_throw_targets && IsExecutableAddress(orig_throw_targets, 16)) {
            g_original_throw_ability_targets =
                reinterpret_cast<ThrowAbilityTargetsFn>(orig_throw_targets);
            Log(kOwner, "installed follow-up throw-target filter");
        } else {
            Log(kOwner, "failed to install follow-up throw-target filter");
        }
    } else {
        Log(kOwner,
            "ThrowAbility::ThrowTargets bytes did not match; target filter disabled");
    }

    if (PrologueMatches(game_base, kTrampleDashOnTriggerRva,
                        kExpectedTrampleDashOnTriggerPrologue,
                        sizeof(kExpectedTrampleDashOnTriggerPrologue))) {
        void* orig_trample_dash = nullptr;
        if (api.install_hook(
                kTrampleDashOnTriggerRva, 0,
                reinterpret_cast<void*>(&Hook_TrampleDashOnTrigger),
                &orig_trample_dash, 30, kOwner) &&
            orig_trample_dash && IsExecutableAddress(orig_trample_dash, 16)) {
            g_original_trample_dash_on_trigger =
                reinterpret_cast<TrampleDashOnTriggerFn>(orig_trample_dash);
            Log(kOwner, "installed ground-aware TrampleDash path hook");
        } else {
            Log(kOwner, "failed to install ground-aware TrampleDash path hook");
        }
    } else {
        Log(kOwner,
            "TrampleDashAbility::OnTrigger bytes did not match; ground path disabled");
    }

    if (PrologueMatches(game_base, kAbilityTargetBuildRva,
                        kExpectedAbilityTargetBuildPrologue,
                        sizeof(kExpectedAbilityTargetBuildPrologue))) {
        void* orig_target_build = nullptr;
        if (api.install_hook(
                kAbilityTargetBuildRva, 0,
                reinterpret_cast<void*>(&Hook_AbilityTargetBuild),
                &orig_target_build, 30, kSculptureOwner) &&
            orig_target_build && IsExecutableAddress(orig_target_build, 16)) {
            g_original_ability_target_build =
                reinterpret_cast<AbilityTargetBuildFn>(orig_target_build);
            Log(kSculptureOwner,
                "installed custom restriction target-list filter");
        } else {
            Log(kSculptureOwner,
                "failed to install custom restriction target-list filter");
        }
    } else {
        Log(kSculptureOwner,
            "Ability target-builder bytes did not match; Peanut Style filter disabled");
    }

    Log(kOwner, "Billiard native BounceDash route provider retained");

    if (PrologueMatches(game_base, kStraightshotPathBuildRva,
                        kExpectedStraightshotPathBuildPrologue,
                        sizeof(kExpectedStraightshotPathBuildPrologue)) ||
        IsMewjectorHookEntry(game_base, kStraightshotPathBuildRva)) {
        void* original_path = nullptr;
        if (api.install_hook(
                kStraightshotPathBuildRva, 0,
                reinterpret_cast<void*>(&Hook_StraightshotPathBuild),
                &original_path, 30, kRicochetOwner) &&
            original_path && IsExecutableAddress(original_path, 16)) {
            g_original_straightshot_path_build =
                reinterpret_cast<StraightshotPathBuildFn>(original_path);
            Log(kRicochetOwner,
                "installed wall-reflection Ricochet path hook");
        } else {
            Log(kRicochetOwner,
                "failed to install wall-reflection Ricochet path hook");
        }
    } else {
        Log(kRicochetOwner,
            "StraightShot path-builder bytes did not match; wall reflection disabled");
    }

    if (PrologueMatches(game_base, kProjectileBounceRva,
                        kExpectedProjectileBouncePrologue,
                        sizeof(kExpectedProjectileBouncePrologue)) ||
        IsMewjectorHookEntry(game_base, kProjectileBounceRva)) {
        g_projectile_bounce = reinterpret_cast<ProjectileBounceFn>(
            game_base + kProjectileBounceRva);
        Log(kRicochetOwner,
            "resolved native Projectile::bounce for cosmetic flight");
        void* original_bounce = nullptr;
        if (api.install_hook(
                kProjectileBounceRva, 0,
                reinterpret_cast<void*>(&Hook_ProjectileBounce),
                &original_bounce, 30, kSpitVolleyOwner) &&
            original_bounce && IsExecutableAddress(original_bounce, 16)) {
            g_original_projectile_bounce = reinterpret_cast<ProjectileBounceFn>(
                original_bounce);
            g_projectile_bounce = g_original_projectile_bounce;
            Log(kSpitVolleyOwner,
                "installed initial Spit Volley bounce multiplier hook");
        } else {
            Log(kSpitVolleyOwner,
                "failed to install initial Spit Volley bounce multiplier hook");
        }
    } else {
        Log(kRicochetOwner,
            "Projectile::bounce bytes did not match; cosmetic reflection disabled");
    }

    if (g_projectile_bounce &&
        PrologueMatches(game_base, kProjectileUpdateRva,
                        kExpectedProjectileUpdatePrologue,
                        sizeof(kExpectedProjectileUpdatePrologue))) {
        void* original_update = nullptr;
        if (api.install_hook(
                kProjectileUpdateRva, 0,
                reinterpret_cast<void*>(&Hook_ProjectileUpdate),
                &original_update, 30, kRicochetOwner) &&
            original_update && IsExecutableAddress(original_update, 16)) {
            g_original_projectile_update =
                reinterpret_cast<ProjectileUpdateFn>(original_update);
            Log(kRicochetOwner,
                "installed cosmetic Ricochet projectile reflection hook");
        } else {
            Log(kRicochetOwner,
                "failed to install cosmetic Ricochet projectile hook");
        }
    } else {
        Log(kRicochetOwner,
            "Projectile update bytes did not match; cosmetic reflection disabled");
    }

    if (PrologueMatches(game_base, kTacticsObjectMoveRva,
                        kExpectedTacticsObjectMovePrologue,
                        sizeof(kExpectedTacticsObjectMovePrologue))) {
        void* orig5 = nullptr;
        if (api.install_hook(kTacticsObjectMoveRva, 0,
                             reinterpret_cast<void*>(&Hook_TacticsObjectMove),
                             &orig5, 30, kOwner) &&
            orig5 && IsExecutableAddress(orig5, 16)) {
            g_original_tactics_move = reinterpret_cast<TacticsObjectMoveFn>(orig5);
            Log(kOwner, "installed Tainted Mage Wrap movement hook");
        } else {
            Log(kOwner, "failed to install Tainted Mage Wrap movement hook");
        }
    } else {
        Log(kOwner,
            "TacticsObject::Move bytes did not match; Wrap synchronization disabled");
    }

    void* path_values_builder = reinterpret_cast<void*>(
        game_base + kTacticsGridBuildPathValuesRva);
    if (IsExecutableAddress(path_values_builder, 16)) {
        void* original_path_values_builder = nullptr;
        if (api.install_hook(
                kTacticsGridBuildPathValuesRva, 0,
                reinterpret_cast<void*>(&Hook_TacticsGridBuildPathValues),
                &original_path_values_builder, 30, kOwner) &&
            original_path_values_builder &&
            IsExecutableAddress(original_path_values_builder, 16)) {
            g_original_tactics_grid_build_path_values =
                reinterpret_cast<TacticsGridBuildPathValuesFn>(
                    original_path_values_builder);
            Log(kOwner, "installed Drag Around movement-obstacle exemption");
        } else {
            Log(kOwner, "failed to install Drag Around movement-obstacle exemption");
        }
    } else {
        Log(kOwner, "Drag Around path-value builder unavailable");
    }

    InstallHoleTileHook(api, game_base);
    InstallLaunchLandHook(api, game_base);

    if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kTacticsGridDistanceMapRva), 16)) {
        void* original_distance_map = nullptr;
        if (api.install_hook(kTacticsGridDistanceMapRva, 0,
                             reinterpret_cast<void*>(&Hook_TacticsGridDistanceMap),
                             &original_distance_map, 30, kOwner) &&
            original_distance_map && IsExecutableAddress(original_distance_map, 16)) {
            g_original_distance_map =
                reinterpret_cast<TacticsGridDistanceMapFn>(original_distance_map);
            Log(kOwner, "installed edge_wrap distance map hook");
        } else {
            Log(kOwner, "failed to install edge_wrap distance map hook");
        }
    }
    if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kTacticsGridAdvancedPathfindRva), 16)) {
        void* original_pathfind = nullptr;
        if (api.install_hook(kTacticsGridAdvancedPathfindRva, 0,
                             reinterpret_cast<void*>(&Hook_TacticsGridAdvancedPathfind),
                             &original_pathfind, 30, kOwner) &&
            original_pathfind && IsExecutableAddress(original_pathfind, 16)) {
            g_original_advanced_pathfind =
                reinterpret_cast<TacticsGridAdvancedPathfindFn>(original_pathfind);
            Log(kOwner, "installed edge_wrap advanced_pathfind hook");
        } else {
            Log(kOwner, "failed to install edge_wrap advanced_pathfind hook");
        }
    }
    if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kBrainDrawAbilityAoeRva), 16)) {
        void* original_draw = nullptr;
        if (api.install_hook(kBrainDrawAbilityAoeRva, 0,
                             reinterpret_cast<void*>(&Hook_BrainDrawAbilityAoe),
                             &original_draw, 30, kOwner) &&
            original_draw && IsExecutableAddress(original_draw, 16)) {
            g_original_draw_ability_aoe = reinterpret_cast<BrainDrawAbilityAoeFn>(original_draw);
            Log(kOwner, "installed edge_wrap preview hook (Brain::DrawAbilityAOE)");
        } else {
            Log(kOwner, "failed to install edge_wrap preview hook");
        }
    }
    if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kMoveAbilityGetPathRva), 16)) {
        void* original_get_path = nullptr;
        if (api.install_hook(kMoveAbilityGetPathRva, 0,
                             reinterpret_cast<void*>(&Hook_MoveAbilityGetPath),
                             &original_get_path, 30, kOwner) &&
            original_get_path && IsExecutableAddress(original_get_path, 16)) {
            g_original_move_get_path = reinterpret_cast<MoveAbilityGetPathFn>(original_get_path);
            Log(kOwner, "installed edge_wrap MoveAbility route hook");
        } else {
            Log(kOwner, "failed to install edge_wrap MoveAbility route hook");
        }
    }
    if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kOnPreSpawnCharacterRva), 16)) {
        void* original_pre_spawn = nullptr;
        if (api.install_hook(kOnPreSpawnCharacterRva, 0,
                             reinterpret_cast<void*>(&Hook_OnPreSpawnCharacter),
                             &original_pre_spawn, 30, kOwner) &&
            original_pre_spawn && IsExecutableAddress(original_pre_spawn, 16)) {
            g_original_on_pre_spawn = reinterpret_cast<OnPreSpawnCharacterFn>(original_pre_spawn);
            Log(kOwner, "installed pickup_swap Character::OnPreSpawnCharacter hook");
        } else {
            Log(kOwner, "failed to install pickup_swap Character::OnPreSpawnCharacter hook");
        }
    }
    if (ScratchpostContent() || g_kitchen_rule_on) {
        if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kItemTooltipRva), 16)) {
            void* original_tooltip = nullptr;
            if (api.install_hook(kItemTooltipRva, 0, reinterpret_cast<void*>(&Hook_ItemTooltip),
                                 &original_tooltip, 30, kOwner) &&
                original_tooltip && IsExecutableAddress(original_tooltip, 16)) {
                g_original_item_tooltip = reinterpret_cast<ItemTooltipFn>(original_tooltip);
                Log(kOwner, "installed kitchen item tooltip hook");
            } else {
                Log(kOwner, "failed to install kitchen item tooltip hook");
            }
        }
        if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kInventoryScreenInitRva), 16) &&
            IsExecutableAddress(reinterpret_cast<void*>(game_base + kInventoryScreenCloseRva), 16)) {
            void* original_init = nullptr;
            void* original_close = nullptr;
            if (api.install_hook(kInventoryScreenInitRva, 0, reinterpret_cast<void*>(&Hook_InventoryScreenInit),
                                 &original_init, 30, kOwner) &&
                original_init && IsExecutableAddress(original_init, 16)) {
                g_original_inventory_init = reinterpret_cast<InventoryScreenInitFn>(original_init);
                Log(kOwner, "installed kitchen InventoryScreen2::init hook");
            } else {
                Log(kOwner, "failed to install kitchen InventoryScreen2::init hook");
            }
            if (api.install_hook(kInventoryScreenCloseRva, 0, reinterpret_cast<void*>(&Hook_InventoryScreenClose),
                                 &original_close, 30, kOwner) &&
                original_close && IsExecutableAddress(original_close, 16)) {
                g_original_inventory_close = reinterpret_cast<InventoryScreenCloseFn>(original_close);
                Log(kOwner, "installed kitchen InventoryScreen2 close hook");
            } else {
                Log(kOwner, "failed to install kitchen InventoryScreen2 close hook");
            }
        }
    }

    if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kTrampleDashRouteRva), 16) &&
        IsExecutableAddress(reinterpret_cast<void*>(game_base + kTrampleDashEndTileRva), 16)) {
        g_trample_dash_end_tile = reinterpret_cast<TrampleDashEndTileFn>(game_base + kTrampleDashEndTileRva);
        void* original_route = nullptr;
        if (api.install_hook(kTrampleDashRouteRva, 0, reinterpret_cast<void*>(&Hook_TrampleDashRoute),
                             &original_route, 30, kOwner) &&
            original_route && IsExecutableAddress(original_route, 16)) {
            g_original_trample_dash_route = reinterpret_cast<TrampleDashRouteFn>(original_route);
            Log(kOwner, "installed wrap_dash TrampleDashAbility route hook");
        } else {
            Log(kOwner, "failed to install wrap_dash TrampleDashAbility route hook");
        }
    }
    if (IsExecutableAddress(reinterpret_cast<void*>(game_base + kCombatAnimationUpdateRva), 16)) {
        void* original_anim = nullptr;
        if (api.install_hook(kCombatAnimationUpdateRva, 0,
                             reinterpret_cast<void*>(&Hook_CombatAnimationUpdate),
                             &original_anim, 30, kOwner) &&
            original_anim && IsExecutableAddress(original_anim, 16)) {
            g_original_combat_animation_update =
                reinterpret_cast<CombatAnimationUpdateFn>(original_anim);
            Log(kOwner, "installed edge_wrap CombatAnimation::update hook");
        } else {
            Log(kOwner, "failed to install edge_wrap CombatAnimation::update hook");
        }
    }

    if (PrologueMatches(
            game_base, kCharacterReceiveDamageRva,
            kExpectedCharacterReceiveDamagePrologue,
            sizeof(kExpectedCharacterReceiveDamagePrologue))) {
        void* orig_receive_damage = nullptr;
        if (api.install_hook(
                kCharacterReceiveDamageRva, 0,
                reinterpret_cast<void*>(&Hook_CharacterReceiveDamage),
                &orig_receive_damage, 30, kSuperstateOwner) &&
            orig_receive_damage && IsExecutableAddress(orig_receive_damage, 16)) {
            g_original_receive_damage = reinterpret_cast<CharacterReceiveDamageFn>(
                orig_receive_damage);
            Log(kSuperstateOwner,
                "installed Superstate ReceiveDamage hook");
        } else {
            Log(kSuperstateOwner,
                "failed to install Superstate ReceiveDamage hook");
        }
    } else {
        Log(kSuperstateOwner,
            "ReceiveDamage bytes did not match; Superstate disabled");
    }

    if (PrologueMatches(game_base, kAttachPassiveObjectRva,
                        kExpectedAttachPassivePrologue,
                        sizeof(kExpectedAttachPassivePrologue)) ||
        IsMewjectorHookEntry(game_base, kAttachPassiveObjectRva)) {
        void* orig_passive = nullptr;
        if (api.install_hook(
                kAttachPassiveObjectRva, 0,
                reinterpret_cast<void*>(&Hook_AttachPassive), &orig_passive, 30,
                kSevenOwner) &&
            orig_passive && IsExecutableAddress(orig_passive, 16)) {
            g_original_attach_passive = reinterpret_cast<AttachPassiveFn>(
                orig_passive);
            Log(kSevenOwner, "installed TaintedTwo passive attachment observer");
        } else {
            Log(kSevenOwner,
                "failed to install TaintedTwo passive attachment observer");
        }
    } else {
        Log(kSevenOwner,
            "attach_passive object,bool bytes did not match");
    }

    InstallGonPartHooks(api, game_base);

    if (PrologueMatches(game_base, kAttachPassiveSimpleRva,
                        kExpectedAttachPassiveSimplePrologue,
                        sizeof(kExpectedAttachPassiveSimplePrologue)) ||
        IsMewjectorHookEntry(game_base, kAttachPassiveSimpleRva)) {
        void* orig_passive_simple = nullptr;
        if (api.install_hook(
                kAttachPassiveSimpleRva, 0,
                reinterpret_cast<void*>(&Hook_AttachPassiveSimple),
                &orig_passive_simple, 30, kSevenOwner) &&
            orig_passive_simple && IsExecutableAddress(orig_passive_simple, 16)) {
            g_original_attach_passive_simple =
                reinterpret_cast<AttachPassiveSimpleFn>(orig_passive_simple);
            Log(kSevenOwner,
                "installed TaintedTwo passive locator int-level overload observer");
        } else {
            Log(kSevenOwner,
                "failed to install TaintedTwo int-level passive observer");
        }
    } else {
        Log(kSevenOwner,
            "attach_passive int-level bytes did not match");
    }

    if (kSevenPassiveLocatorOnly &&
        PrologueMatches(game_base, kBindPassiveOwnerLookupRva,
                        kExpectedBindPassiveOwnerLookupPrologue,
                        sizeof(kExpectedBindPassiveOwnerLookupPrologue))) {
        void* orig_bind_owner = nullptr;
        if (api.install_hook(
                kBindPassiveOwnerLookupRva, 0,
                reinterpret_cast<void*>(&Hook_BindPassiveOwnerLookup),
                &orig_bind_owner, 30, kSevenOwner) &&
            orig_bind_owner && IsExecutableAddress(orig_bind_owner, 16)) {
            g_original_bind_passive_owner_lookup =
                reinterpret_cast<BindPassiveOwnerLookupFn>(orig_bind_owner);
            Log(kSevenOwner,
                "installed bind_passive binding-owner lookup observer");
        } else {
            Log(kSevenOwner,
                "failed to install bind_passive binding-owner observer");
        }
    } else if (kSevenPassiveLocatorOnly) {
        Log(kSevenOwner,
            "bind_passive binding-owner bytes did not match; observer skipped");
    }

    if (kSevenPassiveLocatorOnly &&
        PrologueMatches(game_base, kBindPassiveHandlerRva,
                        kExpectedBindPassiveHandlerPrologue,
                        sizeof(kExpectedBindPassiveHandlerPrologue))) {
        void* orig_bind_passive = nullptr;
        if (api.install_hook(
                kBindPassiveHandlerRva, 0,
                reinterpret_cast<void*>(&Hook_BindPassiveHandler),
                &orig_bind_passive, 30, kSevenOwner) &&
            orig_bind_passive && IsExecutableAddress(orig_bind_passive, 16)) {
            g_original_bind_passive_handler =
                reinterpret_cast<BindPassiveHandlerFn>(orig_bind_passive);
            Log(kSevenOwner,
                "installed bind_passive write-side storage observer");
        } else {
            Log(kSevenOwner,
                "failed to install bind_passive write-side observer");
        }
    } else if (kSevenPassiveLocatorOnly) {
        Log(kSevenOwner,
            "bind_passive handler bytes did not match; write-side observer skipped");
    }

    if (kSevenPassiveLocatorOnly) {
        Log(kSevenOwner,
            "TaintedTwo locator-only mode active; gameplay trigger hooks skipped");
        return true;
    }

    if (g_effect_dispatch &&
        PrologueMatches(game_base, kCharacterDoActionRva,
                        kExpectedCharacterDoActionPrologue,
                        sizeof(kExpectedCharacterDoActionPrologue)) &&
        PrologueMatches(game_base, kDamageNumberReportRva,
                        kExpectedDamageNumberReportPrologue,
                        sizeof(kExpectedDamageNumberReportPrologue))) {
        void* orig_action = nullptr;
        void* orig_report = nullptr;
        const bool action_hook = api.install_hook(
            kCharacterDoActionRva, 0,
            reinterpret_cast<void*>(&Hook_CharacterDoAction), &orig_action, 30,
            kSevenOwner);
        const bool report_hook = api.install_hook(
            kDamageNumberReportRva, 0,
            reinterpret_cast<void*>(&Hook_DamageNumberReport), &orig_report, 30,
            kSevenOwner);
        if (action_hook && report_hook && orig_action && orig_report &&
            IsExecutableAddress(orig_action, 16) &&
            IsExecutableAddress(orig_report, 16)) {
            g_original_do_action = reinterpret_cast<CharacterDoActionFn>(
                orig_action);
            g_original_damage_report = reinterpret_cast<DamageNumberReportFn>(
                orig_report);
            Log(kSevenOwner,
                "installed GON-backed seven-damage action trigger");
        } else {
            Log(kSevenOwner,
                "failed to install seven-damage action trigger hooks");
        }
    } else {
        Log(kSevenOwner,
            "DoAction/report bytes did not match; TaintedTwo trigger disabled");
    }

    if (PrologueMatches(game_base, kCharacterDieRva,
                        kExpectedCharacterDiePrologue,
                        sizeof(kExpectedCharacterDiePrologue)) ||
        IsMewjectorHookEntry(game_base, kCharacterDieRva)) {
        void* orig_die = nullptr;
        if (api.install_hook(kCharacterDieRva, 0,
                             reinterpret_cast<void*>(&Hook_CharacterDie),
                             &orig_die, 30, kOwner) &&
            orig_die && IsExecutableAddress(orig_die, 16)) {
            g_original_character_die = reinterpret_cast<CharacterDieFn>(orig_die);
            Log(kOwner, "installed Character::Die guard (shield-only units)");
        } else {
            Log(kOwner, "failed to install Character::Die guard");
        }
    } else {
        Log(kOwner, "Character::Die bytes did not match; shield-only death guard disabled");
    }
    {
        struct { std::uint32_t rva; const unsigned char* bytes; SIZE_T size;
                 void* hook; CharacterSaveHealthFn* original; const char* name; }
            saves[] = {
            {kCharacterSaveHealthARva, kExpectedCharacterSaveHealthAPrologue,
             sizeof(kExpectedCharacterSaveHealthAPrologue),
             reinterpret_cast<void*>(&Hook_CharacterSaveHealthA),
             &g_original_save_health_a, "A"},
            {kCharacterSaveHealthBRva, kExpectedCharacterSaveHealthBPrologue,
             sizeof(kExpectedCharacterSaveHealthBPrologue),
             reinterpret_cast<void*>(&Hook_CharacterSaveHealthB),
             &g_original_save_health_b, "B"},
        };
        for (auto& save : saves) {
            if (!PrologueMatches(game_base, save.rva, save.bytes, save.size) &&
                !IsMewjectorHookEntry(game_base, save.rva)) {
                Log(kOwner, "battle-end health save bytes did not match; hook skipped");
                continue;
            }
            void* orig = nullptr;
            if (api.install_hook(save.rva, 0, save.hook, &orig, 30, kOwner) &&
                orig && IsExecutableAddress(orig, 16)) {
                *save.original = reinterpret_cast<CharacterSaveHealthFn>(orig);
                Log(kOwner, "installed battle-end health save fix (shield-only units)");
            } else {
                Log(kOwner, "failed to install battle-end health save fix");
            }
        }
    }

    if (InstallSwapBuffersHook()) {
        Log(kOwner, "installed SwapBuffers overlay/poll hook");
    } else {
        Log(kOwner, "SwapBuffers overlay hook FAILED");
    }

    if (PrologueMatches(game_base, kRealTimePressureActionRva,
                        kExpectedRealTimePressureActionPrologue,
                        sizeof(kExpectedRealTimePressureActionPrologue))) {
        void* orig_rtp = nullptr;
        if (api.install_hook(kRealTimePressureActionRva, 0,
                             reinterpret_cast<void*>(&Hook_RealTimePressureAction),
                             &orig_rtp, 30, kOwner) &&
            orig_rtp && IsExecutableAddress(orig_rtp, 16)) {
            g_original_rtp_action =
                reinterpret_cast<RealTimePressureActionFn>(orig_rtp);
            Log(kOwner, "installed RealTimePressure action hook (timer_status)");
        } else {
            Log(kOwner, "RealTimePressure action hook FAILED (timer_status off)");
        }
    } else {
        Log(kOwner, "RealTimePressure action prologue mismatch (timer_status off)");
    }
    if (PrologueMatches(game_base, kCharacterEndTurnRva,
                        kExpectedCharacterEndTurnPrologue,
                        sizeof(kExpectedCharacterEndTurnPrologue))) {
        void* orig_end_turn = nullptr;
        if (api.install_hook(
                kCharacterEndTurnRva, 0,
                reinterpret_cast<void*>(&Hook_CharacterEndTurn),
                &orig_end_turn, 30, kOwner) &&
            orig_end_turn && IsExecutableAddress(orig_end_turn, 16)) {
            g_original_end_turn = reinterpret_cast<CharacterEndTurnFn>(
                orig_end_turn);
            Log(kOwner, "installed configurable follow-up EndTurn guard");
        } else {
            Log(kOwner, "failed to install follow-up EndTurn guard");
        }
    } else {
        Log(kOwner,
            "EndTurn bytes did not match; follow-up turn guard disabled");
    }
    if (PrologueMatches(game_base, kCharacterOnCorpsePopRva,
                        kExpectedCharacterOnCorpsePopPrologue,
                        sizeof(kExpectedCharacterOnCorpsePopPrologue)) ||
        IsMewjectorHookEntry(game_base, kCharacterOnCorpsePopRva)) {
        void* orig_corpse_pop = nullptr;
        if (api.install_hook(
                kCharacterOnCorpsePopRva, 0,
                reinterpret_cast<void*>(&Hook_CharacterOnCorpsePop),
                &orig_corpse_pop, 30, kOwner) &&
            orig_corpse_pop && IsExecutableAddress(orig_corpse_pop, 16)) {
            g_original_corpse_pop =
                reinterpret_cast<CharacterOnCorpsePopFn>(orig_corpse_pop);
            Log(kOwner, "installed card_deck corpse pop hook (bones)");
        } else {
            Log(kOwner, "failed to install card_deck corpse pop hook");
        }
    } else {
        Log(kOwner, "OnCorpsePop bytes did not match; card_deck bones off");
    }
    if (PrologueMatches(game_base, kDisplaySetClipRva, kExpectedDisplaySetClipPrologue,
                        sizeof(kExpectedDisplaySetClipPrologue)) ||
        IsMewjectorHookEntry(game_base, kDisplaySetClipRva)) {
        void* orig_set_clip = nullptr;
        if (api.install_hook(kDisplaySetClipRva, 0,
                             reinterpret_cast<void*>(&Hook_DisplaySetClip),
                             &orig_set_clip, 30, kOwner) &&
            orig_set_clip && IsExecutableAddress(orig_set_clip, 16)) {
            g_original_display_set_clip = reinterpret_cast<DisplaySetClipFn>(orig_set_clip);
            Log(kOwner, "installed display clip probe hook (probe_clips)");
        } else {
            Log(kOwner, "failed to install display clip probe hook");
        }
    } else {
        Log(kOwner, "display set-clip bytes did not match; probe_clips off");
    }
    if (PrologueMatches(game_base, kCharacterVisualUpdateRva,
                        kExpectedCharacterVisualUpdatePrologue,
                        sizeof(kExpectedCharacterVisualUpdatePrologue)) ||
        IsMewjectorHookEntry(game_base, kCharacterVisualUpdateRva)) {
        void* orig_visual = nullptr;
        if (api.install_hook(kCharacterVisualUpdateRva, 0,
                             reinterpret_cast<void*>(&Hook_CharacterVisualUpdate),
                             &orig_visual, 30, kOwner) &&
            orig_visual && IsExecutableAddress(orig_visual, 16)) {
            g_original_character_visual_update =
                reinterpret_cast<CharacterVisualUpdateFn>(orig_visual);
            Log(kOwner, "installed character visual update hook (sigil_submerge look)");
        } else {
            Log(kOwner, "failed to install character visual update hook");
        }
    } else {
        Log(kOwner, "character visual update bytes did not match; submerged look off");
    }
    if ((PrologueMatches(game_base, kStatusMenuUpdateRva, kExpectedStatusMenuUpdatePrologue,
                         sizeof(kExpectedStatusMenuUpdatePrologue)) ||
         IsMewjectorHookEntry(game_base, kStatusMenuUpdateRva)) &&
        PrologueMatches(game_base, kDisplayFindChildRva, kExpectedDisplayFindChildPrologue,
                        sizeof(kExpectedDisplayFindChildPrologue))) {
        g_display_find_child = reinterpret_cast<DisplayFindChildFn>(game_base + kDisplayFindChildRva);
        void* orig_status = nullptr;
        if (api.install_hook(kStatusMenuUpdateRva, 0, reinterpret_cast<void*>(&Hook_StatusMenuUpdate),
                             &orig_status, 30, kOwner) &&
            orig_status && IsExecutableAddress(orig_status, 16)) {
            g_original_status_menu_update = reinterpret_cast<StatusMenuUpdateFn>(orig_status);
            Log(kOwner, "installed status menu update hook (Erzat device hides the portrait panel)");
        } else {
            g_display_find_child = nullptr;
            Log(kOwner, "failed to install status menu update hook");
        }
    } else {
        Log(kOwner, "status menu update bytes did not match; the portrait panel stays under Erzat's device");
    }
    if (PrologueMatches(game_base, kPickupCollectByRva, kExpectedPickupCollectByPrologue,
                        sizeof(kExpectedPickupCollectByPrologue)) ||
        IsMewjectorHookEntry(game_base, kPickupCollectByRva)) {
        void* orig_collect = nullptr;
        if (api.install_hook(kPickupCollectByRva, 0, reinterpret_cast<void*>(&Hook_PickupCollectBy),
                             &orig_collect, 30, kOwner) &&
            orig_collect && IsExecutableAddress(orig_collect, 16)) {
            g_original_pickup_collect_by = reinterpret_cast<PickupCollectByFn>(orig_collect);
            Log(kOwner, "installed pickup collect hook (pocket_ammo)");
        } else {
            Log(kOwner, "failed to install pickup collect hook");
        }
    } else {
        Log(kOwner, "pickup collect bytes did not match; pocket_ammo off");
    }
    if (PrologueMatches(game_base, kAiDecideRva, kExpectedAiDecidePrologue,
                        sizeof(kExpectedAiDecidePrologue)) ||
        IsMewjectorHookEntry(game_base, kAiDecideRva)) {
        void* orig_decide = nullptr;
        if (api.install_hook(kAiDecideRva, 0, reinterpret_cast<void*>(&Hook_AiDecide),
                             &orig_decide, 30, kOwner) &&
            orig_decide && IsExecutableAddress(orig_decide, 16)) {
            g_original_ai_decide = reinterpret_cast<AiDecideFn>(orig_decide);
            Log(kOwner, "installed AI decision hook (guardian spirit mark_counterspell)");
        } else {
            Log(kOwner, "failed to install AI decision hook; mark_counterspell off");
        }
    } else {
        Log(kOwner, "AI decision bytes did not match; mark_counterspell off");
    }
    if (PrologueMatches(game_base, kCursorFrameRva, kExpectedCursorFramePrologue,
                        sizeof(kExpectedCursorFramePrologue)) ||
        IsMewjectorHookEntry(game_base, kCursorFrameRva)) {
        void* orig_cursor = nullptr;
        if (api.install_hook(kCursorFrameRva, 0, reinterpret_cast<void*>(&Hook_CursorFrame),
                             &orig_cursor, 30, kOwner) &&
            orig_cursor && IsExecutableAddress(orig_cursor, 16)) {
            g_original_cursor_frame = reinterpret_cast<CursorFrameFn>(orig_cursor);
            Log(kOwner, "installed cursor frame hook (overlay under the game's cursor)");
        } else {
            Log(kOwner, "failed to install cursor frame hook; overlay stays over the cursor");
        }
    } else {
        Log(kOwner, "cursor frame bytes did not match; overlay stays over the cursor");
    }
    if (PrologueMatches(game_base, kKeywordListInsertRva,
                        kExpectedKeywordListInsertPrologue,
                        sizeof(kExpectedKeywordListInsertPrologue))) {
        g_keyword_list_insert = reinterpret_cast<KeywordListInsertFn>(
            game_base + kKeywordListInsertRva);
    }
    if (g_keyword_list_insert &&
        (PrologueMatches(game_base, kKeywordCollectRva,
                         kExpectedKeywordCollectPrologue,
                         sizeof(kExpectedKeywordCollectPrologue)) ||
         IsMewjectorHookEntry(game_base, kKeywordCollectRva))) {
        void* orig_keywords = nullptr;
        if (api.install_hook(kKeywordCollectRva, 0,
                             reinterpret_cast<void*>(&Hook_KeywordCollect),
                             &orig_keywords, 30, kOwner) &&
            orig_keywords && IsExecutableAddress(orig_keywords, 16)) {
            g_original_keyword_collect =
                reinterpret_cast<KeywordCollectFn>(orig_keywords);
            Log(kOwner, "installed card tooltip keyword hook");
        } else {
            Log(kOwner, "failed to install card tooltip keyword hook");
        }
    } else {
        Log(kOwner, "tooltip keyword bytes did not match; card sigil keywords off");
    }
    if (ScratchpostContent() || g_class_unlock_count > 0 || g_run_start_grant_count > 0) {
        if (PrologueMatches(game_base, kStartAdventureBodyRva,
                            kExpectedStartAdventureBodyPrologue,
                            sizeof(kExpectedStartAdventureBodyPrologue)) ||
            IsMewjectorHookEntry(game_base, kStartAdventureBodyRva)) {
            void* orig_start = nullptr;
            if (api.install_hook(kStartAdventureBodyRva, 0,
                                 reinterpret_cast<void*>(&Hook_StartAdventureBody),
                                 &orig_start, 30, kOwner) &&
                orig_start && IsExecutableAddress(orig_start, 16)) {
                g_original_start_adventure_body =
                    reinterpret_cast<StartAdventureBodyFn>(orig_start);
                Log(kOwner, "installed run start hook (class_unlock / run_start_grant)");
            } else {
                Log(kOwner, "failed to install run start hook; run_start unlocks off");
            }
        } else {
            Log(kOwner, "run start bytes did not match; run_start unlocks off");
        }
    }
    if (PrologueMatches(game_base, kLevelPickRva, kExpectedLevelPickPrologue,
                        sizeof(kExpectedLevelPickPrologue)) ||
        IsMewjectorHookEntry(game_base, kLevelPickRva)) {
        void* orig_pick = nullptr;
        if (api.install_hook(kLevelPickRva, 0, reinterpret_cast<void*>(&Hook_LevelPick),
                             &orig_pick, 30, kOwner) &&
            orig_pick && IsExecutableAddress(orig_pick, 16)) {
            g_original_level_pick = reinterpret_cast<LevelPickFn>(orig_pick);
            Log(kOwner, "installed level picker hook (folder levels)");
        } else {
            Log(kOwner, "failed to install level picker hook; folder levels off");
        }
    } else {
        Log(kOwner, "level picker bytes did not match; folder levels off");
    }
    if (ScratchpostContent() || HasGimmickRuleType("boss_named_only")) {
        if (PrologueMatches(game_base, kSelectBossLevelRva, kExpectedSelectBossLevelPrologue,
                            sizeof(kExpectedSelectBossLevelPrologue)) ||
            IsMewjectorHookEntry(game_base, kSelectBossLevelRva)) {
            void* orig_select = nullptr;
            if (api.install_hook(kSelectBossLevelRva, 0, reinterpret_cast<void*>(&Hook_SelectBossLevel),
                                 &orig_select, 30, kOwner) &&
                orig_select && IsExecutableAddress(orig_select, 16)) {
                g_original_select_boss_level = reinterpret_cast<SelectBossLevelFn>(orig_select);
                Log(kOwner, "installed boss level picker hook (boss_named_only)");
            } else {
                Log(kOwner, "failed to install boss level picker hook; boss_named_only off");
            }
        } else {
            Log(kOwner, "boss level picker bytes did not match; boss_named_only off");
        }
    }
    if (ScratchpostContent()) {
        if (PrologueMatches(game_base, kGenerateMapRva, kExpectedGenerateMapPrologue,
                            sizeof(kExpectedGenerateMapPrologue)) ||
            IsMewjectorHookEntry(game_base, kGenerateMapRva)) {
            void* orig_generate = nullptr;
            if (api.install_hook(kGenerateMapRva, 0, reinterpret_cast<void*>(&Hook_GenerateMap),
                                 &orig_generate, 30, kOwner) &&
                orig_generate && IsExecutableAddress(orig_generate, 16)) {
                g_original_generate_map = reinterpret_cast<GenerateMapFn>(orig_generate);
                Log(kOwner, g_setting_own_bosses_only
                                ? "only_reabandoned_bosses=1: installed map generation hook (own_boss_flag)"
                                : "installed map generation hook (post-Creator lock)");
            } else {
                Log(kOwner, "failed to install map generation hook");
            }
        } else {
            Log(kOwner, "map generation bytes did not match; choose_one boss filter off");
        }
    }
    if (PrologueMatches(game_base, kLevelInitRva, kExpectedLevelInitPrologue,
                        sizeof(kExpectedLevelInitPrologue)) ||
        IsMewjectorHookEntry(game_base, kLevelInitRva)) {
        void* orig_init = nullptr;
        if (api.install_hook(kLevelInitRva, 0, reinterpret_cast<void*>(&Hook_LevelInit),
                             &orig_init, 30, kOwner) &&
            orig_init && IsExecutableAddress(orig_init, 16)) {
            g_original_level_init = reinterpret_cast<LevelInitFn>(orig_init);
            Log(kOwner, "installed level load hook (folder levels / temp_injuries / boss_rush)");
        } else {
            Log(kOwner, "failed to install level load hook; folder levels only for new fights");
        }
    } else {
        Log(kOwner, "level load bytes did not match; folder levels only for new fights");
    }
    if (ScratchpostContent() || HasGimmickRuleType("passive_levelups") || HasGimmickRuleType("card_deck") ||
        HasGimmickRuleType("stand_cd") || g_levelup_look_count > 0) {
        if (PrologueMatches(game_base, kLevelUpScreenSetupRva,
                            kExpectedLevelUpScreenSetupPrologue,
                            sizeof(kExpectedLevelUpScreenSetupPrologue)) ||
            IsMewjectorHookEntry(game_base, kLevelUpScreenSetupRva)) {
            void* orig_levelup = nullptr;
            if (api.install_hook(kLevelUpScreenSetupRva, 0,
                                 reinterpret_cast<void*>(&Hook_LevelUpScreenSetup),
                                 &orig_levelup, 30, kOwner) &&
                orig_levelup && IsExecutableAddress(orig_levelup, 16)) {
                g_original_levelup_setup =
                    reinterpret_cast<LevelUpScreenSetupFn>(orig_levelup);
                Log(kOwner, "installed level-up screen hook (passive_levelups / card_pick / stand_cd / levelup_look)");
            } else {
                Log(kOwner, "failed to install level-up screen hook");
            }
        } else {
            Log(kOwner, "level-up screen bytes did not match; level-up extras off");
        }
    }

    InstallThirdSideHooks(api, game_base);
    InstallClairvoyantHooks(api, game_base);

    if (PrologueMatches(game_base, kCharacterRefreshRva, kExpectedCharacterRefreshPrologue,
                        sizeof(kExpectedCharacterRefreshPrologue)) ||
        IsMewjectorHookEntry(game_base, kCharacterRefreshRva)) {
        void* orig_recompute = nullptr;
        if (api.install_hook(kCharacterRefreshRva, 0, reinterpret_cast<void*>(&Hook_CharacterRecomputeStats),
                             &orig_recompute, 30, kOwner) &&
            orig_recompute && IsExecutableAddress(orig_recompute, 16)) {
            g_original_recompute_stats = reinterpret_cast<CharacterRefreshFn>(orig_recompute);
            Log(kOwner, "installed health_gate stat recount hook");
        } else {
            Log(kOwner, "failed to install health_gate stat recount hook");
        }
    } else {
        Log(kOwner, "recompute_stats bytes did not match; health_gate stat recount hook off");
    }

    if (PrologueMatches(game_base, kTransformUnitRva, kExpectedTransformUnitPrologue,
                        sizeof(kExpectedTransformUnitPrologue)) ||
        IsMewjectorHookEntry(game_base, kTransformUnitRva)) {
        void* orig_transform = nullptr;
        if (api.install_hook(kTransformUnitRva, 0, reinterpret_cast<void*>(&Hook_TransformUnit),
                             &orig_transform, 30, kOwner) &&
            orig_transform && IsExecutableAddress(orig_transform, 16)) {
            g_original_transform_unit = reinterpret_cast<TransformUnitFn>(orig_transform);
            Log(kOwner, "installed Delirium transform hook");
        } else {
            Log(kOwner, "failed to install Delirium transform hook");
        }
    } else {
        Log(kOwner, "transform bytes did not match; Delirium transform hook off");
    }

    if (PrologueMatches(game_base, kCharacterIsEnemyRva,
                        kExpectedCharacterIsEnemyPrologue,
                        sizeof(kExpectedCharacterIsEnemyPrologue))) {
        void* orig_is_enemy = nullptr;
        if (api.install_hook(
                kCharacterIsEnemyRva, 0,
                reinterpret_cast<void*>(&Hook_CharacterIsEnemy),
                &orig_is_enemy, 30, kOwner) &&
            orig_is_enemy && IsExecutableAddress(orig_is_enemy, 16)) {
            g_original_character_is_enemy =
                reinterpret_cast<CharacterIsEnemyFn>(orig_is_enemy);
            Log(kOwner, "installed stand_ignored_by_enemies IsEnemy hook");
        } else {
            Log(kOwner, "failed to install stand_ignored_by_enemies IsEnemy hook");
        }
    } else {
        Log(kOwner,
            "IsEnemy bytes did not match; stand_ignored_by_enemies disabled");
    }

    if (PrologueMatches(game_base, kTurnManagerGetterRva,
                        kExpectedTurnManagerGetterPrologue,
                        sizeof(kExpectedTurnManagerGetterPrologue))) {
        g_turn_manager_getter = reinterpret_cast<TurnManagerGetterFn>(
            game_base + kTurnManagerGetterRva);
        Log(kOwner, "resolved the turn manager getter");
        ResolveBrainShellFunctions(game_base);
    } else {
        Log(kOwner,
            "turn manager getter bytes did not match; stand_turn_after_owner disabled");
    }
    if (PrologueMatches(game_base, kMoveTowardsAppliedRva,
                        kExpectedMoveTowardsAppliedPrologue,
                        sizeof(kExpectedMoveTowardsAppliedPrologue))) {
        g_move_towards_applied = reinterpret_cast<CounterAttackAppliedFn>(
            game_base + kMoveTowardsAppliedRva);
        Log(kOwner, "resolved the move-toward code (sigil_cling)");
    } else {
        Log(kOwner, "move-toward bytes did not match; sigil_cling off");
    }
    if (PrologueMatches(game_base, kCounterAttackAppliedRva,
                        kExpectedCounterAttackAppliedPrologue,
                        sizeof(kExpectedCounterAttackAppliedPrologue))) {
        g_counter_attack_applied = reinterpret_cast<CounterAttackAppliedFn>(
            game_base + kCounterAttackAppliedRva);
        Log(kOwner, "resolved the counterattack code (sigil_counter_neighbors)");
    } else {
        Log(kOwner, "counterattack bytes did not match; sigil_counter_neighbors off");
    }
    if (PrologueMatches(game_base, kCharacterPlaySoundRva,
                        kExpectedCharacterPlaySoundPrologue,
                        sizeof(kExpectedCharacterPlaySoundPrologue))) {
        g_character_play_sound = reinterpret_cast<CharacterPlaySoundFn>(
            game_base + kCharacterPlaySoundRva);
        Log(kOwner, "resolved the game's sound player (card sounds)");
    } else {
        Log(kOwner, "sound player bytes did not match; card sounds off");
    }
    if (PrologueMatches(game_base, kTurnQueueCallbackRva,
                        kExpectedTurnQueueCallbackPrologue,
                        sizeof(kExpectedTurnQueueCallbackPrologue))) {
        g_turn_queue_callback = reinterpret_cast<TurnQueueCallbackFn>(
            game_base + kTurnQueueCallbackRva);
        Log(kOwner, "resolved the action queue callback push (sigil_auto_play_on_death)");
    } else {
        Log(kOwner, "action queue bytes did not match; sigil_auto_play_on_death off");
    }
    if (PrologueMatches(game_base, kDeathEventBuildRva, kExpectedDeathEventBuildPrologue,
                        sizeof(kExpectedDeathEventBuildPrologue)) &&
        PrologueMatches(game_base, kForEachPassiveRva, kExpectedForEachPassivePrologue,
                        sizeof(kExpectedForEachPassivePrologue)) &&
        PrologueMatches(game_base, kFunctionDestroyRva, kExpectedFunctionDestroyPrologue,
                        sizeof(kExpectedFunctionDestroyPrologue))) {
        g_death_event_build = reinterpret_cast<DeathEventBuildFn>(game_base + kDeathEventBuildRva);
        g_for_each_passive = reinterpret_cast<ForEachPassiveFn>(game_base + kForEachPassiveRva);
        g_function_destroy = reinterpret_cast<FunctionDestroyFn>(game_base + kFunctionDestroyRva);
        Log(kOwner, "resolved the death event code (sigil_double_death)");
    } else {
        Log(kOwner, "death event bytes did not match; sigil_double_death off");
    }

    if (PrologueMatches(game_base, kAiScoreCharacterRva,
                        kExpectedAiScoreCharacterPrologue,
                        sizeof(kExpectedAiScoreCharacterPrologue))) {
        void* orig_ai_score = nullptr;
        if (api.install_hook(
                kAiScoreCharacterRva, 0,
                reinterpret_cast<void*>(&Hook_AiScoreCharacter),
                &orig_ai_score, 30, kOwner) &&
            orig_ai_score && IsExecutableAddress(orig_ai_score, 16)) {
            g_original_ai_score_character =
                reinterpret_cast<AiScoreCharacterFn>(orig_ai_score);
            Log(kOwner, "installed stand_ai_penalty AI score hook");
        } else {
            Log(kOwner, "failed to install stand_ai_penalty AI score hook");
        }
    } else {
        Log(kOwner,
            "AI score bytes did not match; stand_ai_penalty disabled");
    }

    LoadGimmickRules();
    if (g_weapon_move_count && g_original_ability_parse && PrologueMatches(game_base, kGlotonGetMoveRva,
                                                     kGlotonGetMoveBytes, sizeof(kGlotonGetMoveBytes))) {
        void* original_move = nullptr;
        if (api.install_hook(kGlotonGetMoveRva, 0, reinterpret_cast<void*>(&Hook_GlotonGetMove),
                             &original_move, 30, kOwner) && original_move &&
            IsExecutableAddress(original_move, 16)) {
            g_gloton_get_move = reinterpret_cast<GlotonGetMoveFn>(original_move);
            Log(kOwner, "installed WeaponAsMove");
        }
    }

    if (!ScratchpostContent() && g_missing_ability_on) {
        g_setting_missing_ability_guard = true;
    }
    InstallRandomRollHooks(api, game_base);
    InstallMissingAbilityHook(api, game_base);
    InstallHiddenStatusHooks(api, game_base);
    InstallClassSwfHooks(api, game_base);

    if (!HasActiveMapArtRules()) {
        if (ScratchpostContent()) {
            Log(kOwner, g_setting_enable_wip ? "enable_wip=1, but no wip_map_art lines"
                                             : "enable_wip=0: maps keep their own pictures");
        }
    } else if (!PrologueMatches(game_base, kSwfSymbolLookupRva, kExpectedSwfSymbolLookupPrologue,
                                sizeof(kExpectedSwfSymbolLookupPrologue)) &&
               !IsMewjectorHookEntry(game_base, kSwfSymbolLookupRva)) {
        Log(kOwner, "SWF clip lookup bytes did not match; map_art off");
    } else if (PrologueMatches(game_base, kMakeScreenClipRva, kExpectedMakeScreenClipPrologue,
                               sizeof(kExpectedMakeScreenClipPrologue)) ||
               IsMewjectorHookEntry(game_base, kMakeScreenClipRva)) {
        g_swf_symbol_lookup = reinterpret_cast<SwfSymbolLookupFn>(game_base + kSwfSymbolLookupRva);
        void* orig_make = nullptr;
        if (api.install_hook(kMakeScreenClipRva, 0, reinterpret_cast<void*>(&Hook_MakeScreenClip),
                             &orig_make, 30, kOwner) &&
            orig_make && IsExecutableAddress(orig_make, 16)) {
            g_original_make_screen_clip = reinterpret_cast<MakeScreenClipFn>(orig_make);
            Log(kOwner, "installed screen clip hook (map_art / wip_map_art)");
        } else {
            Log(kOwner, "failed to install screen clip hook; map_art off");
        }
    } else {
        Log(kOwner, "screen clip maker bytes did not match; map_art off");
    }

    if (ScratchpostContent()) {
        InstallStanceLookHook(api, game_base);
        if (g_setting_house_enabled) {
        InstallHouseUpdateHook(api, game_base);
        InstallRadioTunerHooks(api, game_base);
        InstallNpcTabHooks(api, game_base);
        InstallCatTalkHooks(api, game_base);
        InstallNpcPeopleHooks(api, game_base);
        InstallJohnList(game_base);
        InstallLeslieShopHooks(api, game_base);
        InstallCatBubble(game_base);
        InstallHouseCatPoseHooks(api, game_base);
        InstallCatBondHooks(api, game_base);
        InstallHouseClassHooks(api, game_base);
        InstallHouseLively(game_base);
        InstallHouseRoomHooks(api, game_base);
        InstallHouseSoapOperaHooks(api, game_base);
        InstallHouseLawDesert(api, game_base);
        InstallHouseLawMoon(api, game_base);
        InstallHouseLawCore(api, game_base);
        InstallHouseLawBunker(game_base);
        InstallHouseLawMeatworld(api, game_base);
        InstallHouseLawResources(api, game_base);
        InstallHouseLawFurniture(api, game_base);
        InstallMoundJunkyard(api, game_base);
        InstallMoundAging(api, game_base);
        InstallMoundShop(api, game_base);
        InstallHouseLawNaturalSelection(api, game_base);
        InstallHouseLawCleanSlate(api, game_base);
        InstallMoundStevenCouch(api, game_base);
        InstallMoundTrenchcoat(api, game_base);
        InstallMoundFloodlights(api, game_base);
        InstallMoundOrder(game_base);
        InstallMoundLastItems(game_base);
        InstallMoundPairs(game_base);
        if (g_house_rooms.ready) InstallMenuHeadGuard(api, game_base);
        } else {
            Log(kOwner, "house: [house] enabled=0; all new house hooks disabled");
        }
    } else {
        if (g_miniboss_quote_rule.on) {
            g_setting_boss_intro_quotes = true;
        }
        if (g_class_hint_count > 0) {
            g_setting_butch_hints = true;
        }
        if (g_map_edge_rule_count > 0) {
            g_setting_map_edges = true;
        }
        if (HasGimmickRuleType("passive_levelups")) {
            g_setting_extra_passive_levelups = true;
        }
        if (g_class_unlock_count > 0) {
            g_setting_sounds = true;
        }
        if (g_stance_look.count > 0) {
            InstallStanceLookHook(api, game_base);
        }
        if (g_radio.on) {
            g_setting_house_enabled = true;
            g_raw_house_radio = true;
            g_setting_house_radio = true;
            InstallHouseUpdateHook(api, game_base);
            InstallRadioTunerHooks(api, game_base);
        }
        if (g_cat_talk.line_count > 0) {
            g_setting_house_enabled = true;
            g_raw_house_cat_talk = true;
            g_setting_house_cat_talk = true;
            if (!g_original_house_update) InstallHouseUpdateHook(api, game_base);
            InstallCatTalkHooks(api, game_base);
            InstallCatBubble(game_base);
        }
    }
    if (g_shop_override_count > 0 && !g_original_shop_init) {
        InstallShopOverrideHook(api, game_base);
    }

    if (g_class_look_rule_count > 0) {
        if (PrologueMatches(game_base, kCharacterGraphicsSetupRva,
                            kExpectedCharacterGraphicsSetupPrologue,
                            sizeof(kExpectedCharacterGraphicsSetupPrologue)) ||
            IsMewjectorHookEntry(game_base, kCharacterGraphicsSetupRva)) {
            void* orig_setup = nullptr;
            if (api.install_hook(kCharacterGraphicsSetupRva, 0,
                                 reinterpret_cast<void*>(&Hook_CharacterGraphicsSetup),
                                 &orig_setup, 30, kOwner) &&
                orig_setup && IsExecutableAddress(orig_setup, 16)) {
                g_original_character_graphics_setup =
                    reinterpret_cast<CharacterGraphicsSetupFn>(orig_setup);
                Log(kOwner, "installed unit graphics setup hook (battle_class_animations)");
            } else {
                Log(kOwner, "failed to install unit graphics setup hook; battle_class_animations only at battle start");
            }
        } else {
            Log(kOwner, "unit graphics setup bytes did not match; battle_class_animations only at battle start");
        }
    }
    if (g_setting_enable_wip || g_run_stat_rule_count > 0 || g_temp_injury_rule_count > 0) {
        if (PrologueMatches(game_base, kStatModsRva, kExpectedStatModsPrologue,
                            sizeof(kExpectedStatModsPrologue)) ||
            IsMewjectorHookEntry(game_base, kStatModsRva)) {
            void* orig_stats = nullptr;
            if (api.install_hook(kStatModsRva, 0, reinterpret_cast<void*>(&Hook_StatMods),
                                 &orig_stats, 30, kOwner) &&
                orig_stats && IsExecutableAddress(orig_stats, 16)) {
                g_original_stat_mods = reinterpret_cast<StatModsFn>(orig_stats);
                Log(kOwner, "installed stat total hook (run_random_stats)");
            } else {
                Log(kOwner, "failed to install stat total hook; run_random_stats off");
            }
        } else {
            Log(kOwner, "stat total bytes did not match; run_random_stats off");
        }
    }
    if (g_temp_injury_rule_count > 0 || g_injury_cast_rule_count > 0 || g_downed_injury_rule_count > 0) {
        g_temp_injury_remove_ok =
            PrologueMatches(game_base, kCatRemoveInjuryRva, kExpectedCatInjuryPrologue,
                            sizeof(kExpectedCatInjuryPrologue)) ||
            IsMewjectorHookEntry(game_base, kCatRemoveInjuryRva);
        if (g_temp_injury_remove_ok &&
            (PrologueMatches(game_base, kCatAddInjuryRva, kExpectedCatInjuryPrologue,
                             sizeof(kExpectedCatInjuryPrologue)) ||
             IsMewjectorHookEntry(game_base, kCatAddInjuryRva))) {
            void* orig_add = nullptr;
            if (api.install_hook(kCatAddInjuryRva, 0, reinterpret_cast<void*>(&Hook_CatAddInjury),
                                 &orig_add, 30, kOwner) &&
                orig_add && IsExecutableAddress(orig_add, 16)) {
                g_original_cat_add_injury = reinterpret_cast<CatInjuryFn>(orig_add);
                Log(kOwner, "installed add-injury hook (temp_injuries)");
            } else {
                Log(kOwner, "failed to install add-injury hook; temp_injuries off");
            }
        } else {
            Log(kOwner, "injury function bytes did not match; temp_injuries off");
        }
        if (g_original_cat_add_injury &&
            (PrologueMatches(game_base, kBattleEndLoopRva, kExpectedBattleEndLoopPrologue,
                             sizeof(kExpectedBattleEndLoopPrologue)) ||
             IsMewjectorHookEntry(game_base, kBattleEndLoopRva))) {
            void* orig_loop = nullptr;
            if (api.install_hook(kBattleEndLoopRva, 0, reinterpret_cast<void*>(&Hook_BattleEndLoop),
                                 &orig_loop, 30, kOwner) &&
                orig_loop && IsExecutableAddress(orig_loop, 16)) {
                g_original_battle_end_loop = reinterpret_cast<BattleEndLoopFn>(orig_loop);
                Log(kOwner, "installed end-of-battle loop hook (temp_injuries)");
            } else {
                Log(kOwner, "failed to install end-of-battle loop hook; a downed cat's temp injuries go later");
            }
        } else if (g_original_cat_add_injury) {
            Log(kOwner, "end-of-battle loop bytes did not match; a downed cat's temp injuries go later");
        }
    }
    if (g_run_stat_rule_count > 0) {
        bool tooltip_ok = false;
        if (PrologueMatches(game_base, kClassTooltipRva, kExpectedClassTooltipPrologue,
                            sizeof(kExpectedClassTooltipPrologue)) ||
            IsMewjectorHookEntry(game_base, kClassTooltipRva)) {
            void* orig_tooltip = nullptr;
            if (api.install_hook(kClassTooltipRva, 0, reinterpret_cast<void*>(&Hook_ClassTooltip),
                                 &orig_tooltip, 30, kOwner) &&
                orig_tooltip && IsExecutableAddress(orig_tooltip, 16)) {
                g_original_class_tooltip = reinterpret_cast<ClassTooltipFn>(orig_tooltip);
                tooltip_ok = true;
            }
        }
        if (tooltip_ok &&
            (PrologueMatches(game_base, kClassTagBoxUpdateRva, kExpectedClassTagBoxUpdatePrologue,
                             sizeof(kExpectedClassTagBoxUpdatePrologue)) ||
             IsMewjectorHookEntry(game_base, kClassTagBoxUpdateRva))) {
            void* orig_box = nullptr;
            if (api.install_hook(kClassTagBoxUpdateRva, 0,
                                 reinterpret_cast<void*>(&Hook_ClassTagBoxUpdate), &orig_box, 30,
                                 kOwner) &&
                orig_box && IsExecutableAddress(orig_box, 16)) {
                g_original_class_tag_box_update = reinterpret_cast<ClassTagBoxUpdateFn>(orig_box);
                Log(kOwner, "installed collar tooltip hooks (run_random_stats)");
            } else {
                Log(kOwner, "failed to install collar box hook; Fool collar tooltip shows ? only");
            }
        } else {
            Log(kOwner, tooltip_ok ? "collar box bytes did not match; Fool collar tooltip shows ? only"
                                   : "class tooltip hook not installed; Fool collar tooltip unchanged");
        }
    }

    if (g_on_miss_count > 0 || g_consume_status_on_hit_count > 0 || g_hit_consume_count > 0 ||
        g_retaliation_count > 0 || g_explosive_attack_count > 0) {
        if (PrologueMatches(game_base, kMissPopupRva,
                            kExpectedMissPopupPrologue,
                            sizeof(kExpectedMissPopupPrologue))) {
            void* orig_miss_popup = nullptr;
            if (api.install_hook(
                    kMissPopupRva, 0, reinterpret_cast<void*>(&Hook_MissPopup),
                    &orig_miss_popup, 30, kOwner) &&
                orig_miss_popup && IsExecutableAddress(orig_miss_popup, 16)) {
                g_original_miss_popup =
                    reinterpret_cast<MissPopupFn>(orig_miss_popup);
                Log(kOwner, "installed miss_gain MISS-popup hook");
            } else {
                Log(kOwner, "failed to install miss_gain MISS-popup hook");
            }
        } else {
            Log(kOwner, "MISS popup bytes did not match; miss_gain disabled");
        }
    }

    if (g_true_probability_count > 0 || g_injury_crit_rule_count > 0) {
        void* stub = nullptr;
        if (PrologueMatches(game_base, kRollChanceRva, kExpectedRollChancePrologue,
                            sizeof(kExpectedRollChancePrologue)) &&
            (stub = BuildTrueProbabilityStub()) != nullptr) {
            void* orig_roll = nullptr;
            if (api.install_hook(kRollChanceRva, 0, stub, &orig_roll, 30, kOwner) && orig_roll &&
                IsExecutableAddress(orig_roll, 16)) {
                g_original_roll_chance = reinterpret_cast<RollChanceFn>(orig_roll);
                Log(kOwner, "installed true_probability chance-roll hook");
            } else {
                Log(kOwner, "failed to install true_probability chance-roll hook");
            }
        } else {
            Log(kOwner, "chance-roll bytes did not match; true_probability disabled");
        }
    }

    if (g_miniboss_quote_rule.on) {
        if ((PrologueMatches(game_base, kMinibossIntroRva, kExpectedMinibossIntroPrologue,
                             sizeof(kExpectedMinibossIntroPrologue)) ||
             IsMewjectorHookEntry(game_base, kMinibossIntroRva)) &&
            PrologueMatches(game_base, kGonFileLoadRva, kExpectedGonFileLoadPrologue,
                            sizeof(kExpectedGonFileLoadPrologue)) &&
            PrologueMatches(game_base, kEntityRendererRva, kExpectedEntityRendererPrologue,
                            sizeof(kExpectedEntityRendererPrologue)) &&
            PrologueMatches(game_base, kDisplayFindChildRva, kExpectedDisplayFindChildPrologue,
                            sizeof(kExpectedDisplayFindChildPrologue))) {
            g_gon_file_load = reinterpret_cast<GonFileLoadFn>(game_base + kGonFileLoadRva);
            g_entity_renderer = reinterpret_cast<EntityRendererFn>(game_base + kEntityRendererRva);
            g_quote_find_child = reinterpret_cast<DisplayFindChildFn>(game_base + kDisplayFindChildRva);
            void* orig_intro = nullptr;
            if (api.install_hook(kMinibossIntroRva, 0, reinterpret_cast<void*>(&Hook_MinibossIntro),
                                 &orig_intro, 30, kOwner) &&
                orig_intro && IsExecutableAddress(orig_intro, 16)) {
                g_original_miniboss_intro = reinterpret_cast<MinibossIntroFn>(orig_intro);
                Log(kOwner, "installed miniboss intro hook (miniboss_quotes)");
            } else {
                g_miniboss_quote_rule.on = false;
                Log(kOwner, "failed to install miniboss intro hook; miniboss quotes stay hidden");
            }
        } else {
            g_miniboss_quote_rule.on = false;
            Log(kOwner, "miniboss intro bytes did not match; miniboss quotes stay hidden");
        }
    }

    if ((g_dream_rule_count > 0 || g_miniboss_quote_rule.on || g_candle_steer_any || g_stomach_rule_count > 0) &&
        (PrologueMatches(game_base, kRendererDrawRva, kExpectedRendererDrawPrologue,
                         sizeof(kExpectedRendererDrawPrologue)) ||
         IsMewjectorHookEntry(game_base, kRendererDrawRva))) {
        void* orig_renderer_draw = nullptr;
        if (api.install_hook(kRendererDrawRva, 0, reinterpret_cast<void*>(&Hook_RendererDraw),
                             &orig_renderer_draw, 30, kOwner) &&
            orig_renderer_draw && IsExecutableAddress(orig_renderer_draw, 16)) {
            g_original_renderer_draw = reinterpret_cast<RendererDrawFn>(orig_renderer_draw);
            Log(kOwner, "installed renderer draw hook (dream_turns ghosts, miniboss_quotes, candle_steer flames)");
        } else {
            Log(kOwner, "failed to install renderer draw hook; no dream ghosts, no miniboss quote box, "
                        "no candle flames");
        }
    } else if (g_dream_rule_count > 0 || g_miniboss_quote_rule.on || g_candle_steer_any) {
        Log(kOwner, "renderer draw bytes did not match; no dream ghosts, no miniboss quote box, "
                    "no candle flames");
    }

    if (g_candle_steer_any &&
        (PrologueMatches(game_base, kAbilityValidDirectionsRva, kExpectedAbilityValidDirectionsPrologue,
                         sizeof(kExpectedAbilityValidDirectionsPrologue)) ||
         IsMewjectorHookEntry(game_base, kAbilityValidDirectionsRva))) {
        void* orig_directions = nullptr;
        if (api.install_hook(kAbilityValidDirectionsRva, 0,
                             reinterpret_cast<void*>(&Hook_AbilityValidDirections), &orig_directions,
                             30, kOwner) &&
            orig_directions && IsExecutableAddress(orig_directions, 16)) {
            g_original_ability_valid_directions =
                reinterpret_cast<AbilityValidDirectionsFn>(orig_directions);
            Log(kOwner, "installed candle_steer ValidDirections hook");
        } else {
            Log(kOwner, "failed to install candle_steer ValidDirections hook; direction abilities "
                        "are not steered");
        }
    } else if (g_candle_steer_any) {
        Log(kOwner, "ValidDirections bytes did not match; candle_steer does not steer direction abilities");
    }
    if (g_candle_steer_any || g_stomach_rule_count > 0) {
        if (PrologueMatches(game_base, kCharacterCancelPrimedRva, kExpectedCharacterCancelPrimedPrologue,
                            sizeof(kExpectedCharacterCancelPrimedPrologue))) {
            g_character_cancel_primed =
                reinterpret_cast<CharacterCancelPrimedFn>(game_base + kCharacterCancelPrimedRva);
        } else {
            Log(kOwner, "Character::CancelPrimed bytes did not match; a primed candle ability with no lit "
                        "candle keeps its way");
        }
    }

    if (PrologueMatches(game_base, kStatusRemoveRva, kExpectedStatusRemovePrologue,
                        sizeof(kExpectedStatusRemovePrologue))) {
        g_status_remove = reinterpret_cast<StatusCallFn>(game_base + kStatusRemoveRva);
    } else {
        Log(kOwner, "status remove bytes did not match; sleeper_damage hits roll to wake as normal, "
                    "multi_pick_restore_attack uses multi_pick_transform instead");
    }
    if (g_dream_rule_count > 0 || g_consume_status_on_hit_count > 0 || UnitReactionRulesWantWake()) {
        if (PrologueMatches(game_base, kSleepOnHitRva, kExpectedSleepOnHitPrologue,
                            sizeof(kExpectedSleepOnHitPrologue)) ||
            IsMewjectorHookEntry(game_base, kSleepOnHitRva)) {
            void* orig_sleep_on_hit = nullptr;
            if (api.install_hook(kSleepOnHitRva, 0, reinterpret_cast<void*>(&Hook_SleepOnHit),
                                 &orig_sleep_on_hit, 30, kOwner) &&
                orig_sleep_on_hit && IsExecutableAddress(orig_sleep_on_hit, 16)) {
                g_original_sleep_on_hit = reinterpret_cast<SleepOnHitFn>(orig_sleep_on_hit);
                Log(kOwner, "installed Sleep hit hook (dream_turns)");
            } else {
                Log(kOwner, "failed to install Sleep hit hook; dream hits can wake sleepers");
            }
        } else {
            Log(kOwner, "Sleep hit bytes did not match; dream hits can wake sleepers");
        }
    }

    {
        if (PrologueMatches(game_base, kAbilityApplyAtTileRva,
                            kExpectedAbilityApplyAtTilePrologue,
                            sizeof(kExpectedAbilityApplyAtTilePrologue))) {
            void* orig_apply = nullptr;
            if (api.install_hook(
                    kAbilityApplyAtTileRva, 0,
                    reinterpret_cast<void*>(&Hook_AbilityApplyAtTile),
                    &orig_apply, 30, kOwner) &&
                orig_apply && IsExecutableAddress(orig_apply, 16)) {
                g_original_ability_apply_at_tile =
                    reinterpret_cast<AbilityApplyAtTileFn>(orig_apply);
                Log(kOwner, "installed shadow_clone ApplyAtTile hook");
            } else {
                Log(kOwner, "failed to install shadow_clone ApplyAtTile hook");
            }
        } else {
            Log(kOwner,
                "ApplyAtTile bytes did not match; shadow_clone disabled");
        }
    }

    if (PrologueMatches(game_base, kCharacterBeginTurnRva,
                        kExpectedCharacterBeginTurnPrologue,
                        sizeof(kExpectedCharacterBeginTurnPrologue))) {
        void* orig_begin_turn = nullptr;
        if (api.install_hook(kCharacterBeginTurnRva, 0,
                             reinterpret_cast<void*>(&Hook_CharacterBeginTurn),
                             &orig_begin_turn, 30, kOwner) &&
            orig_begin_turn && IsExecutableAddress(orig_begin_turn, 16)) {
            g_original_begin_turn = reinterpret_cast<CharacterBeginTurnFn>(orig_begin_turn);
            Log(kOwner, "installed gameplay BeginTurn hook");
        } else {
            Log(kOwner, "failed to install gameplay BeginTurn hook");
        }
    } else {
        Log(kOwner, "BeginTurn bytes did not match; turn-start mechanics disabled");
    }

    if (ScratchpostContent()) LoadSunshineKeys();
    if ((g_sunshine_key_count > 0 && g_original_begin_turn) || g_class_hint_count > 0 ||
        g_random_text_count > 0 || g_run_stat_rule_count > 0) {
        void* orig_lookup = nullptr;
        if (PrologueMatches(game_base, kStringsLookupRva, kExpectedStringsLookupPrologue,
                            sizeof(kExpectedStringsLookupPrologue)) &&
            api.install_hook(kStringsLookupRva, 0, reinterpret_cast<void*>(&Hook_StringsLookup),
                             &orig_lookup, 30, kOwner) &&
            orig_lookup && IsExecutableAddress(orig_lookup, 16)) {
            g_original_strings_lookup = reinterpret_cast<StringsLookupFn>(orig_lookup);
            Log(kOwner, "installed Ray of Sunshine text swap");
        } else {
            Log(kOwner, "failed to install Ray of Sunshine text hook");
        }
    }

    if (PrologueMatches(game_base, kStatusRemovableDebuffRva,
                        kExpectedStatusRemovableDebuffPrologue,
                        sizeof(kExpectedStatusRemovableDebuffPrologue))) {
        void* orig_removable = nullptr;
        if (api.install_hook(kStatusRemovableDebuffRva, 0,
                             reinterpret_cast<void*>(&Hook_StatusRemovableDebuff),
                             &orig_removable, 30, kOwner) &&
            orig_removable && IsExecutableAddress(orig_removable, 16)) {
            g_original_status_removable_debuff =
                reinterpret_cast<StatusRemovableDebuffFn>(orig_removable);
            Log(kOwner, "installed uncleansable status guard");
        } else {
            Log(kOwner, "failed to install uncleansable status guard");
        }
    } else {
        Log(kOwner,
            "Removable-debuff check bytes did not match; uncleansable disabled");
    }

    if (PrologueMatches(game_base, kAbilityAvailabilityRva,
                        kExpectedAbilityAvailabilityPrologue,
                        sizeof(kExpectedAbilityAvailabilityPrologue))) {
        void* orig_ability_availability = nullptr;
        if (api.install_hook(
                kAbilityAvailabilityRva, 0,
                reinterpret_cast<void*>(&Hook_AbilityAvailability),
                &orig_ability_availability, 30, kOwner) &&
            orig_ability_availability &&
            IsExecutableAddress(orig_ability_availability, 16)) {
            g_original_ability_availability =
                reinterpret_cast<AbilityAvailabilityFn>(
                    orig_ability_availability);
            Log(kOwner, "installed native follow-up ability availability guard");
        } else {
            Log(kOwner,
                "failed to install native follow-up ability availability guard");
        }
    } else {
        Log(kOwner,
            "Ability availability bytes did not match; native modal guard disabled");
    }

    if (PrologueMatches(game_base, kCombatMenuUpdateRva,
                        kExpectedCombatMenuUpdatePrologue,
                        sizeof(kExpectedCombatMenuUpdatePrologue))) {
        void* orig_combat_menu_update = nullptr;
        if (api.install_hook(
                kCombatMenuUpdateRva, 0,
                reinterpret_cast<void*>(&Hook_CombatMenuUpdate),
                &orig_combat_menu_update, 30, kOwner) &&
            orig_combat_menu_update &&
            IsExecutableAddress(orig_combat_menu_update, 16)) {
            g_original_combat_menu_update =
                reinterpret_cast<CombatMenuUpdateFn>(orig_combat_menu_update);
            Log(kOwner, "installed follow-up EndTurn button UI guard");
        } else {
            Log(kOwner, "failed to install follow-up EndTurn button UI guard");
        }
    } else {
        Log(kOwner,
            "CombatMenu::update bytes did not match; EndTurn button UI guard disabled");
    }

    if (PrologueMatches(game_base, kSpawnCustomTrapRva,
                        kExpectedSpawnCustomTrapPrologue,
                        sizeof(kExpectedSpawnCustomTrapPrologue))) {
        void* orig_spawn_trap = nullptr;
        if (api.install_hook(
                kSpawnCustomTrapRva, 0,
                reinterpret_cast<void*>(&Hook_SpawnCustomTrap),
                &orig_spawn_trap, 30, kOwner) &&
            orig_spawn_trap && IsExecutableAddress(orig_spawn_trap, 16)) {
            g_original_spawn_custom_trap =
                reinterpret_cast<SpawnCustomTrapFn>(orig_spawn_trap);
            Log(kOwner, "installed Hermit mine naming hook");
        } else {
            Log(kOwner, "failed to install Hermit mine naming hook");
        }
    } else {
        Log(kOwner,
            "SpawnCustomTrap bytes did not match; Hermit mine naming disabled");
    }

    if (PrologueMatches(game_base, kTrapOnTriggerRva,
                        kExpectedTrapOnTriggerPrologue,
                        sizeof(kExpectedTrapOnTriggerPrologue))) {
        void* orig_trap_on_trigger = nullptr;
        if (api.install_hook(
                kTrapOnTriggerRva, 0,
                reinterpret_cast<void*>(&Hook_TrapOnTrigger),
                &orig_trap_on_trigger, 30, kOwner) &&
            orig_trap_on_trigger &&
            IsExecutableAddress(orig_trap_on_trigger, 16)) {
            g_original_trap_on_trigger =
                reinterpret_cast<TrapOnTriggerFn>(orig_trap_on_trigger);
            Log(kOwner, "installed Hermit mine blast hook");
        }
    }

    if (PrologueMatches(game_base, kDelayedTriggerFireRva,
                        kExpectedDelayedTriggerFirePrologue,
                        sizeof(kExpectedDelayedTriggerFirePrologue))) {
        void* orig_delayed_fire = nullptr;
        if (api.install_hook(
                kDelayedTriggerFireRva, 0,
                reinterpret_cast<void*>(&Hook_DelayedTriggerFire),
                &orig_delayed_fire, 30, kOwner) &&
            orig_delayed_fire && IsExecutableAddress(orig_delayed_fire, 16)) {
            g_original_delayed_trigger_fire =
                reinterpret_cast<DelayedTriggerFireFn>(orig_delayed_fire);
            Log(kOwner, "installed delayed_trigger_turns hook");
        } else {
            Log(kOwner, "failed to install delayed_trigger_turns hook");
        }
    } else {
        Log(kOwner,
            "DelayedTrigger bytes did not match; delayed_trigger_turns disabled");
    }

    if (PrologueMatches(game_base, kCharacterEndMoveRva,
                        kExpectedCharacterEndMovePrologue,
                        sizeof(kExpectedCharacterEndMovePrologue))) {
        void* orig_end_move = nullptr;
        if (api.install_hook(
                kCharacterEndMoveRva, 0,
                reinterpret_cast<void*>(&Hook_CharacterEndMove),
                &orig_end_move, 30, kSculptureOwner) &&
            orig_end_move && IsExecutableAddress(orig_end_move, 16)) {
            g_original_end_move =
                reinterpret_cast<CharacterEndMoveFn>(orig_end_move);
            Log(kSculptureOwner,
                "installed Lucky Charm EndMove refresh hook");
        } else {
            Log(kSculptureOwner,
                "failed to install Lucky Charm EndMove refresh hook");
        }
    } else {
        Log(kSculptureOwner,
            "EndMove bytes did not match; native aura refresh disabled");
    }

    SetupLandingFacing(game_base);
    SetupUnitReactions();
    SetupAiSpread();
    SetupPrimeFacing(game_base);
    SetupRetreatAfterHits();
    SetupCoilRings();
    SetupSharedHealth();
    SetupBulletPaths(game_base);
    SetupLifePatterns(game_base);

    if (SetupNodeWarnings(game_base)) {
        if (PrologueMatches(game_base, kMapNodeClickRva,
                            kExpectedMapNodeClickPrologue,
                            sizeof(kExpectedMapNodeClickPrologue))) {
            void* orig_click = nullptr;
            if (api.install_hook(kMapNodeClickRva, 0,
                                 reinterpret_cast<void*>(&Hook_MapNodeClick),
                                 &orig_click, 30, kOwner) &&
                orig_click && IsExecutableAddress(orig_click, 16)) {
                g_original_map_node_click =
                    reinterpret_cast<MapNodeClickFn>(orig_click);
                Log(kOwner, "installed node_warning map node click hook");
            } else {
                g_node_warning_any = false;
                Log(kOwner, "failed to install node_warning map node click hook");
            }
        } else {
            g_node_warning_any = false;
            Log(kOwner, "MapNode click bytes did not match; node_warning disabled");
        }
    }

    SetupBossRush(game_base);

    SetupExtraAbilitySlots(game_base);
    SetupDangerAoe(game_base);

    return true;
}
