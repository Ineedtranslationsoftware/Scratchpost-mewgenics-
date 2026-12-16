CharacterDoActionFn g_original_do_action = nullptr;
volatile LONG g_logged_seven_action_entry = 0;

void __fastcall Hook_CharacterDoAction(void* character, void* turn_action,
                                          bool flag) {
    ProfileScope profile_scope(kProfDoAction);
    InterlockedIncrement(&g_passive_cache_generation);
    LogOnce(&g_logged_seven_action_entry, kSevenOwner,
            "entered CharacterDoAction hook");
    CharacterDoActionFn original = g_original_do_action;
    if (!original) {
        return;
    }

    if (!FindNativeAuraState(character, false)) {
        RegisterNativeAuraHolder(character, nullptr);
    }
    ClearPeanutUnitCache();
    SpellCancelBeforeAction(character, turn_action);
    if (g_seven_action_depth == 0) {
        RandomOtherSpellBeforeAction(character, turn_action);
    }

    if (turn_action &&
        IsReadableAddress(static_cast<const char*>(turn_action) + 0x18,
                          sizeof(std::uint64_t))) {
        const void* action_ability = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(turn_action) + 0x08);
        if (CustomRestrictionDistance(action_ability) != 0 &&
            !PeanutStyleTriggerAllowed(action_ability, turn_action)) {
            return;
        }
    }

    SceneTimerNoteAction(character);

    if (g_seven_action_depth != 0) {
        ArmScreensaverDashDrag(character);
        original(character, turn_action, flag);
        return;
    }

    if (g_drag_around_executing_mover) {
        g_drag_around_executing_mover = nullptr;
        g_drag_around_disengaged_count = 0;
        g_drag_around_moved_count = 0;
    }
    ArmScreensaverDashDrag(character);
    const void* execution_ability = nullptr;
    if (turn_action &&
        IsReadableAddress(static_cast<const char*>(turn_action) + 0x08,
                          sizeof(void*))) {
        execution_ability = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(turn_action) + 0x08);
    }
    const bool drag_path_scope_armed =
        turn_action && IsReadableAddress(turn_action, sizeof(int)) &&
        *reinterpret_cast<const int*>(turn_action) == 2 &&
        IsDragMoverMoveAbility(character, execution_ability) &&
        ArmDragAroundPathScope(character);
    const bool stand_attack_action =
        AbilityHasStandCommand(execution_ability) &&
        FindStandBindingForOwner(character) != nullptr;
    const bool stand_path_scope_armed =
        turn_action && IsReadableAddress(turn_action, sizeof(int)) &&
        *reinterpret_cast<const int*>(turn_action) == 2 &&
        !stand_attack_action &&
        FindStandBindingForOwner(character) != nullptr;
    if (stand_path_scope_armed) {
        g_stand_path_scope_mover = character;
    }
    g_seven_action.actor = character;
    g_seven_action.finalized_damage = 0;
    g_seven_action.self_health_cost = 0;
    g_seven_action.dispatched_triggers = 0;
    CombatReactionsResetAction();
    g_seven_action_depth = 1;
    original(character, turn_action, flag);
    g_seven_action_depth = 0;
    FinishHealthManaCost(character);
    if (stand_path_scope_armed) {
        g_stand_path_scope_mover = nullptr;
    }
    if (drag_path_scope_armed) {
        ClearDragAroundPathScope();
    }
    BreakSpentModules(character);
    RunPendingModuleHalf(character);
    RunPendingModuleV2(character);
    RunPendingStandCommand(character);
    RestoreStandAfterFailedArrow();
    RunStandAiTileSpin(character);
    RunPendingStandArrow(character);
    ApplyPendingStandForms();
    RefreshWeepingAngelProbes();
    if (!FindNativeAuraState(character, false)) {
        RegisterNativeAuraHolder(character, nullptr);
    }
}
