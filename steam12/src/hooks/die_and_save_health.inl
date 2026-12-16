using CharacterDieFn = void(__fastcall*)(void* character, char flag,
                                          void* killers, char flag2);
CharacterDieFn g_original_character_die = nullptr;

void __fastcall Hook_CharacterDie(void* character, char flag, void* killers,
                                  char flag2) {
    CharacterDieFn original = g_original_character_die;
    if (DeliriumBeforeDie(character) || ShieldUnitRefusesDeath(character) || BrainShellsRefuseDeath(character) ||
        StandDeathSaveRefuses(character) || StandAllyReviveRefuses(character) ||
        RebirthRefusesDeath(character) || BeforeDeathRefuses(character) || SharedHealthPopRefusesDeath(character) ||
        !original || GearStampRefusesDeath(character) ||
        CarrierRefusesDeath(character)) {
        return;
    }
    if (ShieldCarryEntry* entry = FindTrackedShieldUnit(character)) {
        entry->died_grid = ReadBattleKey(character);
        if (!entry->died_grid) {
            entry->died_grid = entry->grid;
        }
        entry->died_character = character;
    }
    if (g_setting_house_enabled) {
        MoundTicketNote(character);
    }
    AutoPlayNoteDeath(character);
    UnitReactionOnDeath(character);
    PostCreatorOnDie(character);
    EnemyCardsOnUnitDie(character);
    StandMarkJump(character);
    DukeOnUnitDie(character);
    BrainShellsOnDie(character);
    IntimidateOnUnitDie(character);
    GrappleHoldOnUnitDie(character);
    BasicGrabOnUnitDie(character);
    WhistleUnitGone(character);
    WhistleRefereeDie(character);
    RefugeUnitGone(character);
    ControlMarkBeforeDie(character);
    ThirdSideOnDie(character);
    SharedHealthOnOwnerDie(character);
    DieWithOnUnitDie(character);
    original(character, flag, killers, flag2);
    ThirdSideAfterDie(character);
    RefreshAllAntiSocial(character);
    CardDeckOnUnitDied(character);
    DoubleDeathOnUnitDied(character);
    DoubleDeathPartOnUnitDied(character, killers);
    ForgetGiftOnDeathUnit(character);
}

using CharacterSaveHealthFn = void(__fastcall*)(void* character, char flag);
CharacterSaveHealthFn g_original_save_health_a = nullptr;
CharacterSaveHealthFn g_original_save_health_b = nullptr;

void EndBattleScreenUi() {
    g_panel_turn_unit = nullptr;
    g_stock_owner_turn = false;
    TrueProbabilityBattleEnd();
}

void __fastcall Hook_CharacterSaveHealthA(void* character, char flag) {
    BasicGrabBattleEnd(character);
    WhistleUnitGone(character);
    RefugeUnitGone(character);
    CardDeckBattleEnd(character);
    DreamBattleEnd(character);
    PantryBattleEnd(character);
    TurnDisorderBattleEnd(character);
    AntiSocialBattleEnd(character);
    HitDisorderBattleEnd(character);
    TempInjuriesBattleEnd(character);
    HoleBattleEnd();
    ForecastBattleEnd();
    ModularMechanicsBattleEnd(character);
    EndBattleScreenUi();
    if (g_original_save_health_a) {
        g_original_save_health_a(character, flag);
    }
    FixShieldUnitSavedHealth(character, "A");
}

void __fastcall Hook_CharacterSaveHealthB(void* character, char flag) {
    BasicGrabBattleEnd(character);
    WhistleUnitGone(character);
    RefugeUnitGone(character);
    CardDeckBattleEnd(character);
    DreamBattleEnd(character);
    PantryBattleEnd(character);
    TurnDisorderBattleEnd(character);
    AntiSocialBattleEnd(character);
    HitDisorderBattleEnd(character);
    TempInjuriesBattleEnd(character);
    HoleBattleEnd();
    ForecastBattleEnd();
    ModularMechanicsBattleEnd(character);
    EndBattleScreenUi();
    if (g_original_save_health_b) {
        g_original_save_health_b(character, flag);
    }
    FixShieldUnitSavedHealth(character, "B");
}
