CharacterEndTurnFn g_original_end_turn = nullptr;
CharacterBeginTurnFn g_original_begin_turn = nullptr;
volatile LONG g_logged_sunshine_turn = 0;
CombatMenuUpdateFn g_original_combat_menu_update = nullptr;
CharacterEndMoveFn g_original_end_move = nullptr;
bool GearTurnHooksReady() { return g_original_begin_turn && g_original_end_move; }
volatile LONG g_logged_follow_up_block = 0;
volatile LONG g_native_aura_end_move_depth = 0;

constexpr int kMaxUncleansableStatuses = 64;
struct UncleansableRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
};
UncleansableRule g_uncleansable_rules[kMaxUncleansableStatuses] = {};
int g_uncleansable_count = 0;
thread_local void* g_cleanse_target = nullptr;
volatile LONG g_logged_uncleansable = 0;
using RealTimePressureActionFn = void*(__fastcall*)(void* passive, void* out);
RealTimePressureActionFn g_original_rtp_action = nullptr;
volatile LONG g_logged_timer_status = 0;

void* __fastcall Hook_RealTimePressureAction(void* passive, void* out) {
    RealTimePressureActionFn original = g_original_rtp_action;
    if (SceneTimerAction(passive, out)) {
        return out;
    }
    void* unit = g_current_turn_character;
    if (PassiveTimeoutAction(passive, unit, out)) {
        return out;
    }
    if (g_timer_status_count > 0 && passive && out && unit &&
        IsWritableAddress(static_cast<char*>(passive) + 0xC8, 0x18) &&
        *reinterpret_cast<double*>(static_cast<char*>(passive) + 0xC8) <= 0.0) {
        for (int i = 0; i < g_timer_status_count; ++i) {
            if (!CharacterHasPassive(unit, g_timer_status_passive[i], nullptr)) {
                continue;
            }
            DispatchStatusThroughChain(unit, g_timer_status_status[i],
                                       g_timer_status_amount[i], unit);
            LogOnce(&g_logged_timer_status, kOwner,
                    "timer_status: real-time timer ran out, status given instead of a random action");
            *(static_cast<char*>(passive) + 0xD0) = 0;
            std::uint32_t* result = static_cast<std::uint32_t*>(out);
            MemoryZeroBytes(result, 0x21 * sizeof(std::uint32_t));
            return out;
        }
    }
    return original ? original(passive, out) : out;
}

void __fastcall Hook_CharacterBeginTurn(void* character, int turn_kind) {
    ProfileScope profile_scope(kProfBeginTurn);
    InterlockedIncrement(&g_passive_cache_generation);
    CharacterBeginTurnFn original = g_original_begin_turn;
    if (!original) {
        return;
    }
    KeepShieldUnitHealth(character, "turn begin");
    if (g_setting_house_enabled) {
        HouseAwayTurn(character);
        MoundTicketNote(character);
        HouseShiftTurn(character);
    }
    ChapterStatusTurnBegin(character);
    g_panel_turn_unit = character;
    RefreshSigilHiddenUnits();
    CardDeckBeginTurn(character);
    EvolveFledglings(character);
    CheckAloneUnlocks(character);
    CheckTurnUnlocks(character);
    CheckRunStartUnlocks(character);
    ClassLookBattleTurn(character);
    RunStatsBattleTurn(character);
    InjuryCastTurnBegin(character);
    InjurySpellTurnBegin(character);
    InjuryTurnBegin(character);
    CheckRoundReached(character);
    EnforceForcedBasicAttack(character);
    BasicGrabRefresh(character);
    WhistleRefresh(character);
    WhistleRefereeTurnBegin(character);
    ForecastBeginTurn(character);
    ResetFullHitCounter(character);
    if (g_stock_rule) {
        RegisterStockOwner(character);
        bool holder = false;
        for (const StockOwner& owner : g_stock_owners) {
            if (owner.character == character) {
                holder = true;
            }
        }
        g_stock_owner_turn = holder;
    }
    if (CharacterHasRulePassive(character, "sunshine_text")) {
        g_sunshine_character = character;
        LogOnce(&g_logged_sunshine_turn, kOwner,
                "Ray of Sunshine: turn started, text swap on");
    } else {
        g_sunshine_character = nullptr;
    }
    g_stand_command_active = false;
    ClearAllPendingFollowUps();
    ClearAllMultiPicks();
    g_ricochet_damage_ability = nullptr;
    g_ricochet_damage_selected = 0;
    g_current_turn_character = character;
    g_turn_number = g_turn_number + 1;
    TrueProbabilityTurnBegin(character);
    StandOverlayTurnBegin(character);
    g_shove_count = 0;
    RestoreStandAfterFailedArrow();
    RemoveStandsOfDeadOwners();
    EnforceStandLeash(character);
    ApplyExtraTurnStatus(character, turn_kind);
    HungerTurnBegin(character, turn_kind);
    ScourgeBodyTurnBegin(character);
    FuelTurnBegin(character);
    ScribbleMoonTurnBegin(character);
    PhaseCycleTurnBegin(character);
    ThirdSideTurnBegin(character);
    StatusPowerTurnBegin(character);
    RefreshAllAntiSocial(character);
    MinStatusStacksTurnBegin(character);
    ShieldOnlyHealthTurnBegin(character);
    StatusTickOnTurn(character, false);
    StatusThresholdCheck(character, kThreshStart);
    TileTurnsOnTurnBegin(character);
    RunStartGrantTurnBegin(character);
    CombatReactionsTurnBegin(character);
    OscillatingManaTurnBegin(character);
    SpellDeckTurnBegin(character);
    TurnDisorderTurnBegin(character);
    PickupChargeTurnBegin(character);
    PocketTurnBegin(character);
    MoveUsesTurnBegin(character);
    SinTurnBegin(character);
    ClairTurnBegin(character);
    ScourgeKitTurnBegin(character);
    CablesTurnBegin(character);
    FarWallTurnBegin(character);
    BoardRingNoteRound(character);
    JuggleTurnBegin(character);
    TurnEveryNoteTurn(character);
    TurnModeChargesTurnBegin(character);
    DrownTurnBegin(character);
    QueueBoardRingTidy(character);
    SharedHealthTurnBegin(character);
    BraceRefillTurnBegin(character);
    CandleSteerTurnBegin(character);
    CandleSteerPrimedUpdate(character);
    ControlMarkTurnBegin(character);
    PrimeFacingApply(character);
    PrimeFixedUpdate(character);
    DreamTakeLiveSleep(character);
    SleepLockTurnBegin(character);
    RestedTurnBegin(character);
    const bool brain_skip = BrainShellsBeforeBeginTurn(character);
    NativeAuraGrowBeforeTurn(character);
    BeehiveExtrasBeforeTurnBegin(character);
    original(character, turn_kind);
    ActTwoBegin(character);
    PostCreatorTurnBegin(character);
    HealthGateTurnBegin(character);
    PassiveHealthGateTurnBegin(character);
    CarriedBombTurnBegin(character);
    NativeAuraGrowAfterTurn(character);
    StreamerTurnBegin(character);
    BrainShellsAfterBeginTurn(character, brain_skip);
    DreamTurnBegin(character);
    WaterWashCheck(character);
    SleepLockTurnTick(character);
    BulletsTurnBegin(character);
    LifeTurnBegin(character);
    EnemyCardsTurnBegin(character);
    SceneTurnBegin(character);
    StomachTurnBegin(character);
    SnakeTurnBegin(character);
    HoleTurnBegin(character);
    HoneyRingTurnBegin(character);
    BeehiveExtrasTurnBegin(character);
    AnimVariantsTurnBegin(character);
    DrillTurnBegin(character);
    KnightMovesTurnBegin(character);
    GuardPickTurnBegin(character);
    RebirthJawTurnBegin(character);
    WallSwapTurnBegin(character);
    VisionTurnBegin(character);
    InstallForecastTactical();
    RelinkStandAfterLoad(character);
    PlaceStandTurnAfterOwner(character);
    ApplyPendingStandForms();
    RunStandMarkAtTurnStart(character);
    RunStandOrdersAtTurnStart(character);
    StandTurnStartShot(character);
    StandAuraTurnStart(character);
    StandTurnStartSelf(character);
    GearTurnBegin(character);
    TapeLook(character);
}

using StatusRemovableDebuffFn = std::uint32_t(__fastcall*)(void* status_name);
StatusRemovableDebuffFn g_original_status_removable_debuff = nullptr;

std::uint32_t __fastcall Hook_StatusRemovableDebuff(void* status_name) {
    StatusRemovableDebuffFn original = g_original_status_removable_debuff;
    if (g_uncleansable_count > 0 && status_name) {
        char name[kIdBufSize];
        if (StdStringReadValue(status_name, name, sizeof(name))) {
            for (int i = 0; i < g_uncleansable_count; ++i) {
                const UncleansableRule& r = g_uncleansable_rules[i];
                if (!TextEquals(r.status, "*") && !TextEquals(name, r.status)) {
                    continue;
                }
                const bool global = !r.passive[0] || TextEquals(r.passive, "*");
                if (global || (g_cleanse_target && CharacterHasPassive(g_cleanse_target, r.passive, nullptr))) {
                    LogOnce(&g_logged_uncleansable, kOwner,
                            "uncleansable: kept a protected status");
                    return 0;
                }
            }
        }
    }
    return original ? original(status_name) : 0;
}

void __fastcall Hook_CharacterEndTurn(void* character) {
    ProfileScope profile_scope(kProfEndTurn);
    InterlockedIncrement(&g_passive_cache_generation);
    CharacterEndTurnFn original = g_original_end_turn;
    if (!original) {
        return;
    }
    if (IsPendingFollowUp(character)) {
        LogOnce(&g_logged_follow_up_block, kOwner,
                "blocked EndTurn while a follow-up ability is pending");
        return;
    }
    BrainShellsBeforeEndTurn(character);
    ActTwoEnd(character);
    const bool sin_no_walk = SinNoWalkBefore(character);
    original(character);
    SinNoWalkAfter(character, sin_no_walk);
    ClairTurnEnd(character);
    NativeAuraLingerTurnEnd(character);
    ActTwoAfterEnd(character);
    PostCreatorTurnEnd(character);
    CarriedBombTurnEnd(character);
    StatusTurnEndCast(character);
    ForecastEndTurn(character);
    ControlMarkTurnEnd(character);
    PrimeFacingApply(character);
    StandTurnEndHeal(character);
    DukeOnTurnEnd(character);
    UnitReactionOnTurnEnd(character);
    StatusTickOnTurn(character, true);
    StatusThresholdCheck(character, kThreshEnd);
    HungerTurnEnd(character);
    FuelTurnEnd(character);
    ScribbleMoonTurnEnd(character);
    ThirdSideTurnEnd(character);
    DreamTurnEnd(character);
    SleepLockTurnEnd(character);
    SleepLockDropIfAwake(character);
    WalkAcheTurnEnd(character);
    RestedTurnEnd(character);
    StreamerTurnEnd(character);
    TurnDisorderTurnEnd(character);
    PickupChargeTurnEnd(character);
    SigilUnitEndTurn(character);
    g_stock_owner_turn = false;
    if (g_panel_turn_unit == character) {
        g_panel_turn_unit = nullptr;
    }
    CheckAloneUnlocks(character);
    CheckTurnUnlocks(character);
    KeepShieldUnitHealth(character, "turn end");
    BreakSpentModules(character);
    RunPendingModuleRestore(character);
    ClearPendingFollowUp(character);
    if (character == g_sunshine_character) {
        g_sunshine_character = nullptr;
    }
    ClearStandAiMarkAtTurnEnd(character);
    ReturnStandForStand(character);
    g_stand_command_active = false;
    EnforceStandLeash(character);
    RefreshIntimidateState(character, nullptr);
    GrappleHoldRefresh(character, nullptr);
    BasicGrabRefresh(character);
    BasicGrabTurnEnd(character);
    WhistleRefereeTurnEnd(character);
    WhistleRefresh(character);
    TickGroupFuses(character);
}

void __fastcall Hook_CombatMenuUpdate(void* combat_menu) {
    ProfileScope profile_scope(kProfCombatMenu);
    CombatMenuUpdateFn original = g_original_combat_menu_update;
    if (!original) {
        return;
    }
    GlotonSyncCombatMove();
    PreviewCombatMenu(combat_menu, false);
    original(combat_menu);
    PreviewCombatMenu(combat_menu, true);
    ExtraSlotMenuTick(combat_menu);
    UpdateCustomCostButtons(combat_menu);
    g_combat_menu_tick = GetTickCount64();
    {
        void* menu_renderer = nullptr;
        if (ReadAt(combat_menu, 0x98, &menu_renderer) && menu_renderer) {
            SwfUiSawScreen(kSwfScreenBattle, menu_renderer);
            SwfUiMakeHosts(kSwfScreenBattle);
        }
    }
    SceneTimerMenuUpdate();
    {
        void* timeout_unit = nullptr;
        if (PassiveTimeoutTakePass(&timeout_unit)) {
            void* manager = g_turn_manager_getter(timeout_unit);
            if (manager &&
                IsWritableAddress(static_cast<char*>(manager) + kTurnManagerActingUnitOffset, sizeof(void*))) {
                void** acting =
                    reinterpret_cast<void**>(static_cast<char*>(manager) + kTurnManagerActingUnitOffset);
                if (*acting == timeout_unit) {
                    Hook_CharacterEndTurn(timeout_unit);
                    *acting = nullptr;
                }
            }
        }
    }
    SceneTimerCheckMissing();
    RicochetFlightsTick();
    PendingFollowUpState* pending = FindAnyPendingFollowUp();
    if (pending) {
        ConstrainPendingFollowUpCombatButtons(combat_menu, pending);
    }
}

bool __fastcall Hook_AbilityAvailability(void* ability) {
    ProfileScope profile_scope(kProfAvailability);
    AbilityAvailabilityFn original = g_original_ability_availability;
    if (!original || !ability) {
        return original ? original(ability) : true;
    }

    void* caster = AbilityCaster(ability);
    if (TapeBlocked(ability, caster) || CarrierBlocked(ability)) {
        return false;
    }
    if (MoundNewBlocked(ability,caster) || GearLaserBlocked(ability, caster)) {
        return false;
    }
    if (GearRifleBlocked(ability, caster)) {
        return false;
    }
    if (ScratchpostPartySizeBlocked(ability, caster) ||
        HealthManaCostBlocked(ability, caster)) {
        return false;
    }
    if (ModuleAbilityBlocked(ability, caster)) {
        return false;
    }
    if (StandDownedBlocked(ability, caster)) {
        return false;
    }
    if (CardCostBlocked(ability, caster)) {
        return false;
    }
    if (FuelCostBlocked(ability, caster)) {
        return false;
    }
    if (MultiPickOnceBlocked(ability, caster)) {
        return false;
    }
    if (StatusPowerBlocked(ability, caster)) {
        return false;
    }
    if (StoreSnackBlocked(ability, caster)) {
        return false;
    }
    if (CardSpellBlocked(ability, caster)) {
        return false;
    }
    if (BombFlingBlocked(ability, caster)) {
        return false;
    }
    if (DreamAbilityBlocked(ability, caster)) {
        return false;
    }
    if (ForecastBasicOnceBlocked(ability, caster)) {
        return false;
    }
    if (BasicGrabBlocked(ability, caster)) {
        return false;
    }
    if (WhistleBlocked(ability, caster)) {
        return false;
    }
    if (TurnModeBlocked(ability, caster, "greyed-out check")) {
        return false;
    }
    if (PostCreatorAbilityBlocked(ability, caster)) {
        return false;
    }
    PendingFollowUpState* pending = FindPendingFollowUp(caster);
    if (!pending || ability == pending->source_ability ||
        AbilityHasId(ability, pending->follow_up_id) ||
        !PendingFollowUpLiveCached(pending)) {
        return original(ability);
    }

    return false;
}

void __fastcall Hook_CharacterEndMove(void* character, bool flag) {
    ProfileScope profile_scope(kProfEndMove);
    CharacterEndMoveFn original = g_original_end_move;
    if (!original) {
        return;
    }
    const LONG depth = InterlockedIncrement(&g_native_aura_end_move_depth);
    if (depth != 1) {
        InterlockedDecrement(&g_native_aura_end_move_depth);
        return;
    }
    const bool moved = CharacterCellChanged(character);
    BoardPosition pad_old{};
    bool pad_move=moved && ReadAt(character,kCharacterLastEndMoveCellOffset,&pad_old);
    original(character, flag);
    if(pad_move)PadMove(character,pad_old);
    if (g_mirage.gift_count > 0)
        MirageCheckGifts(character);
    if (moved && ActTwoKind(character) == ActTwoRole::orb) {
        if (auto* orb = ActTwoTrack(character))
            ActTwoOrbContact(character, *orb);
    }
    BasicGrabRefresh(character);
    GearCucumberCheck(character);
    TapeLook(character);
    WhistleRefresh(character);
    RefugeEndMove(character);
    TriggerProximityMines(character, moved);
    HoneyAmbushEndMove(character);
    ForecastEndMove(character);
    WaterWashCheck(character);
    DriveByEndMove(character);
    ScribbleEraseCheck(character);
    SnakeEndMove(character);
    CarriedBombEndMove(character, moved);
    PostCreatorEndMove(character);
    RefreshAllAntiSocial(character);
    if (character == g_drag_around_executing_mover) {
        g_drag_around_executing_mover = nullptr;
        g_drag_around_disengaged_count = 0;
        EndDragAroundMoves(flag, original);
    }
    if (character == g_stand_executing_mover) {
        g_stand_executing_mover = nullptr;
    }
    if (!FindNativeAuraState(character, false)) {
        RegisterNativeAuraHolder(character, nullptr);
    }
    RefreshNativeAuras();
    InterlockedDecrement(&g_native_aura_end_move_depth);
}
