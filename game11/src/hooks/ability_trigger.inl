constexpr const char* kWickedBlowOwner = "ClassGimmicks.WickedBlow";
volatile LONG g_wicked_blow_logs = 0;
AbilityTriggerFn g_original_ability_trigger = nullptr;
AoeAnimationDispatchFn g_original_aoe_animation_dispatch = nullptr;
void* g_ai_visual_defect_caster = nullptr;
const void* g_ai_visual_defect_config = nullptr;
volatile LONG g_logged_wrap_hook = 0;
volatile LONG g_logged_wrap_move_seen = 0;
volatile LONG g_logged_wrap_spawn_armed = 0;
volatile LONG g_logged_wrap_trigger_seen = 0;
volatile LONG g_logged_peanut_trigger_state = 0;
volatile LONG g_logged_spawn_skip_occupied = 0;

void __fastcall Hook_AbilityTrigger(void* ability, void* turn_action) {
    ProfileScope profile_scope(kProfTrigger);
    InterlockedIncrement(&g_passive_cache_generation);
    LogOnce(&g_logged_wrap_trigger_seen, kOwner,
            "Wrap ability-trigger hook observed Ability::trigger");
    MaybeInstallBulletPathAoeProvider(ability);
    void* ability_caster = AbilityCaster(ability);
    if (!GearRifleOnTrigger(ability, ability_caster)) {
        return;
    }
    if (!EnemyCardsOnTrigger(ability, ability_caster, turn_action)) {
        return;
    }
    TapeOnTrigger(ability, ability_caster, turn_action);
    MoundNewTrigger(ability,ability_caster,turn_action);
    GearLaserOnTrigger(ability, ability_caster, turn_action);
    SpellMarkBeforeTrigger(ability, ability_caster);
    TurnEveryOnTrigger(ability, ability_caster);
    CastCountOnTrigger(ability, ability_caster);
    SinnerDemonOnTrigger(ability, ability_caster);
    SinOnTrigger(ability, ability_caster);
    ClairOnTrigger();
    ForecastOnTrigger(ability, ability_caster, turn_action);
    ThirdSideOnTrigger(ability, ability_caster, turn_action);
    ScreensaverOnTrigger(ability, ability_caster);
    UnitReactionOnTrigger(ability, ability_caster);
    AllyCastOnTrigger(ability, ability_caster);
    CoilRingsOwnerAnimationOnTrigger(ability, ability_caster);
    BombFlingOnTrigger(ability, ability_caster, turn_action);
    DreamAbilityOnTrigger(ability, ability_caster);
    SceneShiftNowOnTrigger(ability, ability_caster);
    DropWarnOnTrigger(ability, ability_caster);
    CrackOnTrigger(ability, ability_caster);
    BlitzOnTrigger(ability, ability_caster, turn_action);
    AnimVariantsOnTrigger(ability_caster);
    DrillOnTrigger(ability, ability_caster);
    CarriedBombOnTrigger(ability, ability_caster);
    LaunchBlastOnTrigger(ability, ability_caster);
    BasicGrabOnTrigger(ability, ability_caster);
    WhistleOnTrigger(ability, ability_caster);
    ExplosiveAttackOnTrigger(ability, ability_caster);
    ScourgeBodyOnTrigger(ability, ability_caster);
    PostCreatorOnTrigger(ability, ability_caster, turn_action);
    if (ability_caster) {
        ReapplyStandFacing(ability_caster);
        ArmScreenFlash(ability);
        CardDeckOnTrigger(ability, ability_caster, turn_action);
        if (g_force_basic_attack_rule &&
            CharacterHasRulePassive(ability_caster, "force_basic_attack")) {
            QueueGameCallback(ability_caster, &RunForcedBasicAttack,
                              reinterpret_cast<std::uintptr_t>(ability_caster));
        }
    }
    if (ability_caster) {
        const void* visual_config = FindAiVisualDefectConfig(ability);
        if (visual_config) {
            g_ai_visual_defect_caster = ability_caster;
            g_ai_visual_defect_config = visual_config;
        }
    }
    if (ability_caster && (AbilityHasStandCommand(ability) ||
                           AbilityKeywords(ability)->stand_shove)) {
        ArmStandCommand(ability_caster, ability);
    }
    if (ability_caster && AbilityKeywords(ability)->stand_mark) {
        ArmStandMark(ability_caster, ability, turn_action);
    }
    if (ability_caster && ability &&
        GonHasField(*reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28),
                    "stand_order") &&
        !AbilityKeywords(ability)->stand_order_on_hit && !AbilityKeywords(ability)->stand_order_now) {
        ArmStandOrder(ability_caster, ability, turn_action);
    }
    if (ability_caster && AbilityKeywords(ability)->stand_arrow) {
        ArmStandArrow(ability_caster, ability);
    }
    if (ability_caster && AbilityKeywords(ability)->stand_form) {
        CaptureStandFormMoves(ability_caster, ability);
    }
    if (AbilityKeywords(ability)->stand_spawn) {
        ArmStandSpawn(ability_caster, ability);
    }
    if (AbilityKeywords(ability)->stand_return) {
        g_stand_command_active = false;
        if (StandBinding* returning = FindStandBindingForStand(ability_caster)) {
            returning->want_facing_x = 0;
            returning->want_facing_y = 0;
        }
        ReturnStandForStand(ability_caster);
    }
    if (AbilityHasDirection360(ability) && turn_action &&
        IsReadableAddress(static_cast<const char*>(turn_action) + 0x10,
                          sizeof(std::uint64_t))) {
        g_pending_billiard_ability = ability;
        g_pending_billiard_target = *reinterpret_cast<const std::uint64_t*>(
            static_cast<const char*>(turn_action) + 0x10);
    }
    if (ArmRelativeSpawn(ability)) {
        LogOnce(&g_logged_wrap_spawn_armed, kOwner,
                "relative spawn armed by a spawn_at_x/spawn_at_y ability trigger");
    }

    if (CustomRestrictionDistance(ability) != 0 && g_log &&
        InterlockedCompareExchange(&g_logged_peanut_trigger_state, 1, 0) ==
            0) {
        std::uint64_t action_8 = 0;
        std::uint64_t action_10 = 0;
        std::uint64_t action_18 = 0;
        std::uint64_t action_30 = 0;
        if (turn_action &&
            IsReadableAddress(static_cast<const char*>(turn_action) + 0x38,
                              sizeof(std::uint64_t))) {
            action_8 = *reinterpret_cast<const std::uint64_t*>(
                static_cast<const char*>(turn_action) + 8);
            action_10 = *reinterpret_cast<const std::uint64_t*>(
                static_cast<const char*>(turn_action) + 0x10);
            action_18 = *reinterpret_cast<const std::uint64_t*>(
                static_cast<const char*>(turn_action) + 0x18);
            action_30 = *reinterpret_cast<const std::uint64_t*>(
                static_cast<const char*>(turn_action) + 0x30);
        }
        char message[256];
        message[0] = 0;
        SIZE_T position = AppendText(
            message, 0, sizeof(message), "custom restriction action +08=");
        position = AppendHex(message, position, sizeof(message), action_8);
        position = AppendText(message, position, sizeof(message), " +10=");
        position = AppendHex(message, position, sizeof(message), action_10);
        position = AppendText(message, position, sizeof(message), " +18=");
        position = AppendHex(message, position, sizeof(message), action_18);
        position = AppendText(message, position, sizeof(message), " +30=");
        AppendHex(message, position, sizeof(message), action_30);
        Log(kSculptureOwner, message);
    }

    if (!ConeSourceRestrictionAllowed(ability) ||
        !PeanutStyleTriggerAllowed(ability, turn_action)) {
        return;
    }
    if (SpawnCapReached(ability, ability_caster)) {
        LogOnce(&g_logged_spawn_cap, kOwner, "spawn_cap: a spawn was skipped, its swarm is full");
        return;
    }

    AbilityTriggerFn original = g_original_ability_trigger;
    if (original) {
        g_ricochet_damage_ability = nullptr;
        g_ricochet_damage_selected = 0;
        if (FindFollowUpAbility(ability)) {
            ArmPendingFollowUp(ability, turn_action);
        }
        if (ability_caster && AbilityKeywords(ability)->multi_pick_store) {
            StoreMultiPick(ability_caster, turn_action);
        }
        if (ability_caster && AbilityKeywords(ability)->multi_pick_once) {
            MarkMultiPickStarted(ability_caster);
        }
        if (ability_caster && AbilityKeywords(ability)->multi_pick_fire) {
            FireMultiPicks(original, ability, turn_action, ability_caster);
        }
        if (ability_caster && AbilityKeywords(ability)->module_id[0]) {
            FireModuleDump(original, ability, turn_action, ability_caster);
        }
        if (IsCatWalksExecution(ability)) {
            ArmCatWalksMove(ability, turn_action);
        }
        if (ability_caster && FindStandBindingForOwner(ability_caster) &&
            !AbilityKeywords(ability)->stand_spawn &&
            !AbilityKeywords(ability)->stand_shove &&
            !AbilityKeywords(ability)->stand_mark &&
            !AbilityHasStandCommand(ability)) {
            MoveStandInFront(ability_caster);
        }
        if (ability_caster && AbilityKeywords(ability)->spend_record) {
            SnapshotSpendRecord(ability, ability_caster);
        }
        if (ability_caster && g_mana_overflow_count > 0) {
            PrepareManaOverflow(ability, ability_caster);
        }
        StreamerOnTrigger(ability, ability_caster, turn_action);
        DriveByOnTrigger(ability, ability_caster, turn_action);
        DukeBeforeTrigger(ability, turn_action);
        KitchenBurgerBeforeTrigger(ability);
        HealthManaCostBeforeTrigger(ability, ability_caster);
        void* const duke_previous_trigger = g_duke_trigger_ability;
        g_duke_trigger_ability = ability;
        if (ability_caster) {
            FireShells(original, ability, turn_action, ability_caster);
        }
        const int scourge_menu = AbilityKeywords(ability)->open_scourge_monitor;
        const bool scourge_legacy_menu = scourge_menu == kScourgeMenuAbsent &&
            AbilityHasId(ability, "REATScourgeInjuryMenu");
        original(ability, turn_action);
        if (scourge_menu == kScourgeMenuOptIn || scourge_legacy_menu) {
            OpenScourgeMonitor(ability_caster);
        }
        g_duke_trigger_ability = duke_previous_trigger;
        DukeAfterTrigger(ability, turn_action);
        BreakBlockAheadAfterTrigger(ability, ability_caster);
        HungerAfterTrigger(ability);
        FuelAfterTrigger(ability);
        ScratchpostOnAbilityCast(ability, ability_caster);
        SpellDeckOnTrigger(ability, ability_caster);
        if (ability_caster) {
            RecordFreeRepeatCast(ability, ability_caster);
        }
        PocketAfterTrigger(ability, turn_action);
        PocketGiveAfterTrigger(ability);
        StandOrderNowAfterTrigger(ability, ability_caster, turn_action);
        DreamToggleAfterTrigger(ability, ability_caster);
        PocketSelfShotAfterTrigger(ability);
        PocketVolleyAfterTrigger(ability);
        PocketCompactAfterTrigger(ability);
        PocketSwitchAfterTrigger(ability);
        PocketCookAfterTrigger(ability);
        MoveUsesAfterTrigger(ability);
        KitchenBurgerAfterTrigger(ability);
        if (ability_caster && FindStandOverlay(ability_caster) && AbilityIsTeleport(ability)) {
            StandOnTeleport(ability_caster);
        }
        if (ability_caster) {
            ArmEvolveInto(ability, ability_caster);
        }
        SpellCancelAfterTrigger(ability, ability_caster);
        if (ability_caster && g_evolve_after_cast_count > 0) {
            ArmEvolveAfterCast(ability, ability_caster);
        }
        if (ability_caster && AbilityKeywords(ability)->multi_pick_fire) {
            MultiPickTransformBack(ability, ability_caster);
        }
        if (ability_caster && AbilityKeywords(ability)->shield_start) {
            ShieldHealthStart(ability_caster);
        }
        if (ability_caster && AbilityKeywords(ability)->shield_end) {
            ShieldHealthEnd(ability_caster);
        }
        if (ability_caster && AbilityKeywords(ability)->shield_probe) {
            LogShieldProbe(ability_caster);
        }
        if (ability_caster && AbilityKeywords(ability)->shield_restore) {
            if (g_log && HealthFieldsReadable(ability_caster)) {
                char text[160];
                wsprintfA(text, "shield_health early start helper ran: health %d",
                          *reinterpret_cast<const int*>(
                              static_cast<const char*>(ability_caster) +
                              kCharacterCurrentHealthOffset));
                Log(kOwner, text);
            }
            RestoreShieldUnitHealth(ability_caster, "early battle start");
        }
        if (ability_caster) {
            ModuleAfterCast(ability, ability_caster);
            CountCastForUnlock(ability, ability_caster);
            InjurySpellAfterTrigger(ability, ability_caster);
            ScourgeKitAfterTrigger(ability, ability_caster);
            CablesAfterTrigger(ability, ability_caster);
        }
        CompletePendingFollowUp(ability);
        if (AbilityKeywords(ability)->stand_spawn) {
            ApplyPendingStandForms();
            RestoreStandAfterFailedArrow();
        }
    }
    if (ability_caster) {
        StartGroupFuse(ability, ability_caster);
        if (AbilityKeywords(ability)->edge_bonus) {
            ApplyEdgeBonus(ability, ability_caster);
        }
        if (AbilityKeywords(ability)->zero_health) {
            ApplyZeroHealth(ability_caster);
        }
        if (AbilityKeywords(ability)->restore_health) {
            ApplyRestoreHealth(ability_caster);
        }
        if (AbilityKeywords(ability)->halve_status) {
            ApplyHalveStatus(ability, ability_caster);
        }
    }
    const void* bonus_gon =
        ability && IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                                     sizeof(void*))
            ? *reinterpret_cast<const void* const*>(
                  static_cast<const char*>(ability) + 0x28)
            : nullptr;
    if (bonus_gon && AbilityKeywords(ability)->bonus_debuff) {
        int wicked_blow_per_stack = 1;
        ReadNumberField(ability, REAT::FieldHome(bonus_gon, "damage_instance", "bonus_damage_per_debuff"), "bonus_damage_per_debuff", 1, 50,
                         &wicked_blow_per_stack);
        void* wicked_blow_caster = AbilityCaster(ability);
        void* wicked_blow_caster_object =
            wicked_blow_caster ? FindCharacterTacticsObject(wicked_blow_caster)
                               : nullptr;
        BoardPosition wicked_blow_caster_position;
        int wicked_blow_facing_x = 0;
        int wicked_blow_facing_y = 0;
        if (wicked_blow_caster_object &&
            ReadTacticsPosition(wicked_blow_caster_object,
                                &wicked_blow_caster_position)) {
            ReadTacticsObjectFacingVector(wicked_blow_caster_object,
                                          &wicked_blow_facing_x,
                                          &wicked_blow_facing_y);
            const int abs_x = wicked_blow_facing_x < 0 ? -wicked_blow_facing_x
                                                        : wicked_blow_facing_x;
            const int abs_y = wicked_blow_facing_y < 0 ? -wicked_blow_facing_y
                                                        : wicked_blow_facing_y;
            if (abs_x >= abs_y) {
                wicked_blow_facing_x = wicked_blow_facing_x < 0 ? -1 : 1;
                wicked_blow_facing_y = 0;
            } else {
                wicked_blow_facing_x = 0;
                wicked_blow_facing_y = wicked_blow_facing_y < 0 ? -1 : 1;
            }
            const BoardPosition wicked_blow_target_position = {
                wicked_blow_caster_position.x + wicked_blow_facing_x,
                wicked_blow_caster_position.y + wicked_blow_facing_y};
            void* wicked_blow_target = FindCharacterAtPosition(
                wicked_blow_caster, wicked_blow_target_position);
            const bool wicked_blow_counts_buffs =
                ReadGonBool(bonus_gon, "bonus_damage_counts_buffs", false);
            const bool wicked_blow_ignores_brace =
                ReadGonBool(bonus_gon, "bonus_damage_ignores_brace", true);
            const int wicked_blow_bonus = ComputeWickedBlowBonus(
                wicked_blow_target, wicked_blow_counts_buffs,
                wicked_blow_per_stack, wicked_blow_ignores_brace);
            if (g_log && InterlockedIncrement(&g_wicked_blow_logs) <= 64) {
                char message[256];
                message[0] = 0;
                SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                           "trigger caster=");
                cursor = AppendHex(
                    message, cursor, sizeof(message),
                    reinterpret_cast<std::uintptr_t>(wicked_blow_caster));
                cursor = AppendText(message, cursor, sizeof(message),
                                    " target=");
                cursor = AppendHex(
                    message, cursor, sizeof(message),
                    reinterpret_cast<std::uintptr_t>(wicked_blow_target));
                cursor = AppendText(message, cursor, sizeof(message),
                                    " target_pos=");
                cursor = AppendHex(message, cursor, sizeof(message),
                                   static_cast<std::uintptr_t>(
                                       wicked_blow_target_position.x));
                cursor = AppendText(message, cursor, sizeof(message), ",");
                cursor = AppendHex(message, cursor, sizeof(message),
                                   static_cast<std::uintptr_t>(
                                       wicked_blow_target_position.y));
                cursor = AppendText(message, cursor, sizeof(message),
                                    " bonus=");
                cursor = AppendHex(
                    message, cursor, sizeof(message),
                    static_cast<std::uintptr_t>(wicked_blow_bonus));
                cursor = AppendText(message, cursor, sizeof(message),
                                    " tracked=");
                int tracked_count = 0;
                for (const StatusStackState& state : g_status_stack_states) {
                    if (state.character &&
                        BruiseCharactersMatch(state.character,
                                              wicked_blow_target)) {
                        ++tracked_count;
                        if (tracked_count <= 3) {
                            cursor = AppendText(message, cursor,
                                                sizeof(message), "[");
                            cursor = AppendText(message, cursor,
                                                sizeof(message),
                                                state.status);
                            cursor = AppendText(message, cursor,
                                                sizeof(message), "=");
                            cursor = AppendHex(
                                message, cursor, sizeof(message),
                                static_cast<std::uintptr_t>(state.stacks));
                            cursor = AppendText(message, cursor,
                                                sizeof(message), "]");
                        }
                    }
                }
                AppendHex(message, cursor, sizeof(message),
                         static_cast<std::uintptr_t>(tracked_count));
                Log(kWickedBlowOwner, message);
            }
            if (wicked_blow_bonus > 0) {
                DispatchVanillaEffect(wicked_blow_target, "HealthGain",
                                      -wicked_blow_bonus, wicked_blow_caster);
            }
        }
    }
    ClearConeCaches();
    ClearPeanutUnitCache();
}

void __fastcall Hook_AoeAnimationDispatch(void* closure, void** visual_actor) {
    AoeAnimationDispatchFn original = g_original_aoe_animation_dispatch;
    if (!original || !closure || !visual_actor ||
        !IsReadableAddress(static_cast<const char*>(closure) + 0x08,
                           sizeof(void*)) ||
        !IsReadableAddress(visual_actor, sizeof(void*))) {
        if (original) {
            original(closure, visual_actor);
        }
        return;
    }

    void* ability = *reinterpret_cast<void**>(
        static_cast<char*>(closure) + 0x08);
    void* owner = *visual_actor;
    ScreenFlashOnAnimation(ability);
    StandBinding* binding =
        FindStandBindingForOwner(owner);
    if (!ability || !binding || !binding->stand ||
        AbilityKeywords(ability)->stand_spawn) {
        original(closure, visual_actor);
        return;
    }

    void* stand = binding->stand;
    original(closure, &stand);
}

void __fastcall Hook_TacticsObjectMove(void* object, std::uint64_t position,
                                        bool flag_a, bool flag_b) {
    ProfileScope profile_scope(kProfMove);
    TacticsObjectMoveFn original = g_original_tactics_move;
    if (!original) {
        return;
    }
    if (g_clair_previewing) {
        original(object, position, flag_a, flag_b);
        return;
    }
    if (EdgeWrapMoveStep(object, position, flag_a, flag_b, original)) {
        return;
    }
    if (SplitCatWalksMove(object, position, flag_a, flag_b, original)) {
        return;
    }
    BoardPosition before_position;
    BoardPosition after_position;
    int before_facing = 0;
    int after_facing = 0;
    const bool tracked_move =
        object && ReadTacticsPosition(object, &before_position) &&
        ReadTacticsObjectFacing(object, &before_facing);
    void* moved_character = nullptr;
    DragAroundTarget drag_targets[kMaxDragAroundTargets] = {};
    int drag_target_count = 0;
    int drag_passive_level = 0;
    if (tracked_move &&
        ReadTacticsObjectCharacter(object, &moved_character) &&
        moved_character == g_drag_around_executing_mover &&
        FindDragAroundLevel(moved_character, &drag_passive_level)) {
        drag_target_count = CollectDragAroundTargets(
            moved_character, before_position, drag_passive_level, drag_targets);
    }

    LogOnce(&g_logged_wrap_move_seen, kOwner,
            "Wrap movement hook observed TacticsObject::Move");

    std::uint64_t adjusted_position = position;
    bool wrap_shadow_overlap = false;
    PendingRelativeSpawn spawn = {};
    void* placed = nullptr;
    const bool spawn_armed =
        g_pending_spawn_count > 0 && object &&
        ReadTacticsObjectCharacter(object, &placed) && placed &&
        TakePendingRelativeSpawn(placed, &spawn);
    if (spawn_armed) {
        wrap_shadow_overlap = spawn.overlap;
    }
    if (spawn_armed &&
        IsReadableAddress(static_cast<const char*>(object) +
                              kTacticsObjectPositionOffset,
                          sizeof(std::uint64_t))) {
        void* owner = FindCharacterTacticsObject(spawn.owner);
        if (owner && IsReadableAddress(static_cast<const char*>(owner) +
                                           kTacticsObjectPositionOffset,
                                       sizeof(std::uint64_t))) {
            const std::uint64_t packed_owner_position =
                *reinterpret_cast<const std::uint64_t*>(
                    static_cast<const char*>(owner) +
                    kTacticsObjectPositionOffset);
            BoardPosition owner_position;
            BoardPosition destination;
            if (ReadBoardPosition(packed_owner_position, &owner_position) &&
                ComputeRelativeSpawnPosition(spawn, owner_position, position,
                                             &destination)) {
                adjusted_position = PackBoardPosition(destination);
                if (spawn.skip_occupied) {
                    void* occupant = FindBlockerAtPosition(spawn.owner, destination);
                    if (occupant && occupant != placed) {
                        wrap_shadow_overlap = true;
                        if (!QueueGameCallback(
                                spawn.owner, &RunSkippedSpawnVaporize,
                                reinterpret_cast<std::uintptr_t>(placed))) {
                            DispatchVanillaEffect(placed, "Vaporize", 1);
                        }
                        LogOnce(&g_logged_spawn_skip_occupied, kOwner,
                                "spawn_skip_occupied: spawn tile taken, spawn vaporized");
                    }
                }
                std::uint64_t raw_owner_position = 0;
                std::uint64_t related_owner_position = 0;
                std::uint64_t related_owner_position_2 = 0;
                std::uint64_t related_owner_position_3 = 0;
                if (IsReadableAddress(static_cast<const char*>(
                                          spawn.owner) +
                                          kTacticsObjectPositionOffset,
                                      sizeof(std::uint64_t))) {
                    raw_owner_position = *reinterpret_cast<const std::uint64_t*>(
                        static_cast<const char*>(spawn.owner) +
                        kTacticsObjectPositionOffset);
                    const void* related_owner =
                        *reinterpret_cast<const void* const*>(
                            static_cast<const char*>(spawn.owner) +
                            kTacticsObjectPositionOffset);
                    if (related_owner && IsReadableAddress(
                                              static_cast<const char*>(
                                                  related_owner) +
                                                  kTacticsObjectPositionOffset,
                                              sizeof(std::uint64_t))) {
                        related_owner_position =
                            *reinterpret_cast<const std::uint64_t*>(
                                static_cast<const char*>(related_owner) +
                                kTacticsObjectPositionOffset);
                        const void* related_owner_2 =
                            reinterpret_cast<const void*>(
                                related_owner_position);
                        if (related_owner_position > 0x10000 &&
                            related_owner_position < 0x00007FFFFFFFF000ULL &&
                            IsReadableAddress(
                                static_cast<const char*>(related_owner_2) +
                                    kTacticsObjectPositionOffset,
                                sizeof(std::uint64_t))) {
                            related_owner_position_2 =
                                *reinterpret_cast<const std::uint64_t*>(
                                    static_cast<const char*>(related_owner_2) +
                                    kTacticsObjectPositionOffset);
                            const void* related_owner_3 =
                                reinterpret_cast<const void*>(
                                    related_owner_position_2);
                            if (related_owner_position_2 > 0x10000 &&
                                related_owner_position_2 <
                                    0x00007FFFFFFFF000ULL &&
                                IsReadableAddress(
                                    static_cast<const char*>(related_owner_3) +
                                        kTacticsObjectPositionOffset,
                                    sizeof(std::uint64_t))) {
                                related_owner_position_3 =
                                    *reinterpret_cast<const std::uint64_t*>(
                                        static_cast<const char*>(related_owner_3) +
                                        kTacticsObjectPositionOffset);
                            }
                        }
                    }
                }
                LogWrapPlacement(object, spawn.owner, owner,
                                 raw_owner_position,
                                 related_owner_position,
                                 related_owner_position_2,
                                 related_owner_position_3,
                                 position, adjusted_position);
                LogOnce(&g_logged_wrap_hook, kOwner,
                        "relative spawn redirected by spawn_at_x/spawn_at_y");
            }
        }
    }

    bool bound_stand_before_move = false;
    void* pre_move_character = nullptr;
    if (g_stand_spawn_armed &&
        ReadTacticsObjectCharacter(object, &pre_move_character) &&
        pre_move_character != g_stand_spawn_owner &&
        !FindStandBindingForOwner(pre_move_character)) {
        bound_stand_before_move = BindStandToOwner(
            g_stand_spawn_owner, pre_move_character);
        g_stand_spawn_owner = nullptr;
        g_stand_spawn_armed = false;
    }
    if (g_group_fuse_spawn_armed_caster) {
        void* pre_move_box_character = nullptr;
        if (ReadTacticsObjectCharacter(object, &pre_move_box_character)) {
            CaptureGroupFuseObject(pre_move_box_character);
        }
    }

    const bool drag_tag_step = drag_passive_level > 0 && HasDragTagRule(moved_character);
    DragTagGhosts drag_tag_ghosts = {};
    if (drag_tag_step) {
        GhostDragTagFollowers(moved_character, before_position, &drag_tag_ghosts);
    }

    {
        ProfileScope original_scope(kProfMoveOriginal);
        original(object, adjusted_position, wrap_shadow_overlap ? true : flag_a,
                 flag_b);
    }

    if (g_ai_visual_defect_caster && g_ai_visual_defect_config) {
        void* spawned_character = nullptr;
        if (ReadTacticsObjectCharacter(object, &spawned_character) &&
            spawned_character && spawned_character != g_ai_visual_defect_caster) {
            ApplyAiVisualDefects(spawned_character, g_ai_visual_defect_config);
            g_ai_visual_defect_caster = nullptr;
            g_ai_visual_defect_config = nullptr;
        }
    }

    bool cone_state_changed = false;
    bool position_changed = false;
    if (tracked_move && ReadTacticsPosition(object, &after_position) &&
        ReadTacticsObjectFacing(object, &after_facing)) {
        position_changed = before_position.x != after_position.x ||
                           before_position.y != after_position.y;
        cone_state_changed =
            position_changed ||
            before_facing != after_facing;
    }
    if (position_changed && drag_target_count > 0) {
        MoveDragAroundTargets(moved_character, drag_targets, drag_target_count,
                               after_position.x - before_position.x,
                               after_position.y - before_position.y, flag_a,
                               flag_b, original);
    }
    if (drag_tag_step) {
        if (position_changed) {
            UnstackDragTagFollowers(moved_character, drag_tag_ghosts, after_position.x - before_position.x,
                                    after_position.y - before_position.y, original);
        }
        RestoreDragTagFollowers(drag_tag_ghosts);
    }
    if (cone_state_changed) {
        ClearConeCaches();
    }

    if (cone_state_changed) {
        RefreshWeepingAngelProbes();
    }

    void* post_move_character = nullptr;
    if (ReadTacticsObjectCharacter(object, &post_move_character)) {
        if (g_group_fuse_spawn_armed_caster) {
            CaptureGroupFuseObject(post_move_character);
        }
        bool bound_stand = bound_stand_before_move;
        if (!bound_stand && g_stand_spawn_armed &&
            IsStand(post_move_character)) {
            bound_stand = BindStandToOwner(
                g_stand_spawn_owner, post_move_character);
            g_stand_spawn_owner = nullptr;
            g_stand_spawn_armed = false;
        }
        if (!bound_stand && !g_stand_spawn_armed &&
            CharacterHasRulePassive(post_move_character, "stand_owner")) {
            RelinkStandAfterLoad(post_move_character);
        }
        if (bound_stand) {
            AssignRandomStandName(post_move_character);
            ReturnStandForStand(post_move_character);
            ApplyPendingStandForms();
        } else if (position_changed &&
                   post_move_character == g_stand_executing_mover) {
            ReturnStandForOwner(
                post_move_character, after_position.x - before_position.x,
                after_position.y - before_position.y);
        }
        EnforceStandLeash(post_move_character);
        if (cone_state_changed) {
            const int steps = position_changed
                                  ? (std::abs(after_position.x - before_position.x) +
                                     std::abs(after_position.y - before_position.y))
                                  : 0;
            BoardTriggersOnMove(post_move_character, steps, before_facing != after_facing);
        }
    }

    if (moved_character) {
        if (!FindNativeAuraState(moved_character, false)) {
            RegisterNativeAuraHolder(moved_character, nullptr);
        }
    }

    LandingFacingAfterMove(post_move_character);
    RetreatAfterHitsAfterMove(post_move_character);
    BulletAfterPlace(post_move_character);
    ActTwoPlaced(post_move_character);
}

bool MoundActiveGearHooks(){return g_original_ability_trigger && g_original_ability_target_valid && g_original_ability_availability;}
