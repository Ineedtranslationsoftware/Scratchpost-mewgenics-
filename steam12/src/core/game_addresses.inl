constexpr std::uint32_t kCatDataBreedRva = 0xAD440;
constexpr std::uint32_t kSetBonusPassiveRva = 0xC8940;
constexpr std::uint32_t kSetBonusAbilityRva = 0xC7B10;

constexpr unsigned char kExpectedCatDataBreedPrologue[] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57, 0x41,
    0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48,
};
constexpr std::uint32_t kCatAttractionRva = 0xD7640;
constexpr unsigned char kExpectedCatAttractionPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81,
    0xEC, 0xC0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x81,
};
constexpr std::uint32_t kInterstitialSceneInitRva = 0x21A190;
constexpr unsigned char kExpectedInterstitialSceneInitPrologue[] = {
    0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x48, 0x20, 0x4C,
    0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x55,
};
constexpr unsigned char kExpectedSetBonusPassivePrologue[] = {
    0x44, 0x89, 0x4C, 0x24, 0x20, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55,
};
constexpr unsigned char kExpectedSetBonusAbilityPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x48,
};

constexpr std::uint32_t kSetCatClassRva = 0xC2940;
constexpr std::uint32_t kStringAssignRva = 0x52AE0;
constexpr std::uint32_t kCharacterRefreshDerivedNameRva = 0x121960;
constexpr std::uint32_t kAbilityParseRva = 0x2BB60;
constexpr std::uint32_t kGonGetFieldRva = 0x9642E0;
constexpr std::uint32_t kGonValueToStringRva = 0x963C70;
constexpr std::uint32_t kGonBeginRva = 0x9645B0;
constexpr std::uint32_t kGonEndRva = 0x9645D0;
constexpr std::uint32_t kGameStringDestroyRva = 0x53190;
constexpr std::uint32_t kAbilityTriggerRva = 0x328A0;
constexpr std::uint32_t kAoeAnimationDispatchRva = 0x9DBF0;
constexpr std::uint32_t kNativeStatusComponentQueryRva = 0x98B800;
constexpr std::uint32_t kNativeGameFreeRva = 0xD7AFE4;
constexpr std::uint32_t kPoisonStatusVtableRva = 0xF7DC78;

constexpr std::uint32_t kTrampleDashOnTriggerRva = 0x2DCDE0;
constexpr std::uint32_t kBounceDashProviderRva = 0x2E3080;
constexpr std::uint32_t kBounceDashBonkResizeRva = 0x2E3720;
constexpr std::uint32_t kBounceDashCollisionRva = 0x2E2EB0;
constexpr std::uint32_t kAbilityTargetBuildRva = 0x2B1D0;
constexpr std::uint32_t kStraightshotPathBuildRva = 0x843270;

constexpr std::uint32_t kProjectileUpdateRva = 0x79F540;
constexpr std::uint32_t kProjectileBounceRva = 0x7A2290;
constexpr std::uint32_t kBouncyOnHitRva = 0x350600;
constexpr std::uint32_t kBouncyPredicateRva = 0x3515D0;
constexpr std::uint32_t kAbilityApplyAtTileRva = 0x43920;
constexpr std::uint32_t kCustomVectorAssignRva = 0x2BA90;

constexpr std::uint32_t kAbilityAvailabilityRva = 0x427E0;
constexpr std::uint32_t kStatusRemovableDebuffRva = 0x82F790;
constexpr std::uint32_t kTacticsObjectDirectionRva = 0x851330;
constexpr std::uint32_t kCharacterIsEnemyRva = 0x11F460;
constexpr std::uint32_t kTurnManagerGetterRva = 0x4A130;
constexpr std::uint32_t kAiScoreCharacterRva = 0x8C1F80;
constexpr std::uint32_t kTacticsObjectMoveRva = 0x851760;
constexpr std::uint32_t kTacticsGridBuildPathValuesRva = 0x8CD970;
constexpr std::uint32_t kCharacterDoActionRva = 0x113900;
constexpr std::uint32_t kThrowAbilityTargetsRva = 0x8DCD80;
constexpr std::uint32_t kCharacterEndTurnRva = 0x111010;
constexpr std::uint32_t kCharacterOnCorpsePopRva = 0x11B1E0;
constexpr unsigned char kExpectedCharacterOnCorpsePopPrologue[] = {
    0x48, 0x8B, 0xC4, 0x88, 0x50, 0x10, 0x55, 0x53,
    0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
using CharacterOnCorpsePopFn = void(__fastcall*)(void* character, char flag);

constexpr std::uint32_t kLevelUpScreenSetupRva = 0x399130;
constexpr unsigned char kExpectedLevelUpScreenSetupPrologue[] = {
    0x88, 0x54, 0x24, 0x10, 0x55, 0x53, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D,
};
using LevelUpScreenSetupFn = void(__fastcall*)(void* screen, char flag);
constexpr std::uint32_t kKeywordCollectRva = 0x7DD970;
constexpr unsigned char kExpectedKeywordCollectPrologue[] = {
    0x48, 0x8B, 0xC4, 0x44, 0x88, 0x48, 0x20, 0x4C,
    0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x48,
};
using KeywordCollectFn = void(__fastcall*)(void* db, void* gon, void* list,
                                           char top, void* context);
constexpr std::uint32_t kKeywordListInsertRva = 0x7E1190;
constexpr unsigned char kExpectedKeywordListInsertPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57,
};
using KeywordListInsertFn = void*(__fastcall*)(void* list, void* where,
                                               const void* entry);

constexpr std::uint32_t kRealTimePressureActionRva = 0x16DC40;
constexpr unsigned char kExpectedRealTimePressureActionPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
};
constexpr std::uint32_t kCharacterDieRva = 0x11A440;
constexpr std::uint32_t kCharacterSaveHealthARva = 0x11C7E0;
constexpr std::uint32_t kCharacterSaveHealthBRva = 0x11CC10;

constexpr std::uint32_t kCharacterFindAbilityRva = 0x11E1F0;
constexpr std::uint32_t kCharacterRefreshAbilitiesRva = 0x103C00;
constexpr std::uint32_t kCharacterAttachPassiveSlotRva = 0x102B00;
constexpr std::uint32_t kCharacterDetachPassiveSlotRva = 0x103130;
constexpr std::uint32_t kCombatMenuUpdateRva = 0x2C1450;

constexpr std::uint32_t kCharacterEndMoveRva = 0x111ED0;
constexpr std::uint32_t kCharacterReceiveDamageRva = 0x115570;

constexpr std::uint32_t kDamageNumberReportRva = 0x134B10;
constexpr std::uint32_t kAbilityEffectDispatchRva = 0x49DB50;
constexpr std::uint32_t kTemporaryApplyRva = 0x6461D0;
constexpr std::uint32_t kConditionalPassiveUpdateRva = 0x1588A0;
constexpr std::uint32_t kAttachPassiveObjectRva = 0x4AEB80;
constexpr std::uint32_t kAttachPassiveSimpleRva = 0x4E7900;
constexpr std::uint32_t kPassiveAuraBeginTurnRva = 0x785380;

constexpr std::uint32_t kBindPassiveHandlerRva = 0x8AA170;
constexpr std::uint32_t kBindPassiveOwnerLookupRva = 0x1FC780;

constexpr unsigned char kExpectedSetCatClassPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41,
};
constexpr unsigned char kExpectedAbilityTriggerPrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x53, 0x56,
    0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41,
};
constexpr unsigned char kExpectedAoeAnimationDispatchPrologue[] = {
    0x4C, 0x8B, 0xC1, 0x48, 0x8B, 0x0A, 0x48,
    0x8B, 0x01, 0x49, 0x8B, 0x50, 0x08,
};
constexpr unsigned char kExpectedTrampleDashOnTriggerPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x55,
    0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
constexpr unsigned char kExpectedBounceDashProviderPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x4C,
    0x89, 0x48, 0x20, 0x48, 0x89, 0x50, 0x10, 0x48,
};
constexpr unsigned char kExpectedGonGetFieldPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24,
    0x10, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48,
};
constexpr unsigned char kExpectedAbilityParsePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x55,
    0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
constexpr unsigned char kExpectedAbilityTargetBuildPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x55, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr unsigned char kExpectedNativeStatusComponentQueryPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x68, 0x18, 0x48, 0x89, 0x70, 0x20, 0x48,
};
constexpr unsigned char kExpectedNativeGameFreePrologue[] = {
    0xC7, 0x44, 0x24, 0x10, 0x00, 0x00, 0x00, 0x00,
    0x8B, 0x44, 0x24, 0x10, 0xE9, 0x0B, 0x06, 0x02,
};
constexpr unsigned char kExpectedStraightshotPathBuildPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x4C,
    0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x48,
};
constexpr unsigned char kExpectedProjectileUpdatePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x55,
    0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
constexpr unsigned char kExpectedProjectileBouncePrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x53, 0x56,
    0x57, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48,
};
constexpr unsigned char kExpectedBouncyPredicatePrologue[] = {
    0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24,
    0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41,
};
constexpr unsigned char kExpectedBouncyOnHitPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24,
    0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr unsigned char kExpectedTacticsObjectMovePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x44,
    0x88, 0x40, 0x18, 0x48, 0x89, 0x48, 0x08,
};constexpr unsigned char kExpectedCharacterDoActionPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24,
    0x20, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55,
};
constexpr unsigned char kExpectedThrowAbilityTargetsPrologue[] = {
    0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x48,
    0x89, 0x48, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41,
};
constexpr unsigned char kExpectedAiScoreCharacterPrologue[] = {
    0x40, 0x53, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83,
    0xEC, 0x78, 0x41, 0x80, 0xB9, 0xEB, 0x00, 0x00,
};
constexpr unsigned char kExpectedTurnManagerGetterPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0x79, 0x18, 0xBA, 0x5D,
};
constexpr unsigned char kExpectedCharacterIsEnemyPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57,
};
constexpr unsigned char kExpectedCharacterSaveHealthAPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x55, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr unsigned char kExpectedCharacterSaveHealthBPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48,
    0x89, 0x70, 0x18, 0x55, 0x57, 0x41, 0x56, 0x48,
};
constexpr unsigned char kExpectedCharacterDiePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x44, 0x88, 0x4C,
    0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x55,
};
constexpr unsigned char kExpectedCharacterEndTurnPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr std::uint32_t kCharacterBeginTurnRva = 0x10FD60;
constexpr unsigned char kExpectedCharacterBeginTurnPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x89, 0x54, 0x24,
    0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
};
constexpr std::uint32_t kStringsLookupRva = 0x983CA0;
constexpr unsigned char kExpectedStringsLookupPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x50, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9,
};
constexpr unsigned char kExpectedCharacterAttachPassiveSlotPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x48, 0x89, 0x4C,
    0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr unsigned char kExpectedCharacterDetachPassiveSlotPrologue[] = {
    0x40, 0x53, 0x41, 0x55, 0x48, 0x83, 0xEC, 0x38,
    0x48, 0x8B, 0x99, 0x20, 0x04, 0x00, 0x00, 0x45,
};
constexpr unsigned char kExpectedCharacterRefreshAbilitiesPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr unsigned char kExpectedCharacterFindAbilityPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr unsigned char kExpectedCombatMenuUpdatePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x55,
    0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41,
    0x56, 0x41, 0x57,
};
constexpr unsigned char kExpectedStatusRemovableDebuffPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x40, 0x48, 0x8B, 0xF9, 0x48, 0x8B, 0xD1,
};
constexpr unsigned char kExpectedAbilityAvailabilityPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x8B,
};
constexpr unsigned char kExpectedCharacterEndMovePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x55, 0x57, 0x41, 0x56, 0x48,
};
constexpr unsigned char kExpectedDamageNumberReportPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24,
    0x18, 0x56, 0x57, 0x41, 0x54, 0x41, 0x56,
};
constexpr std::uint32_t kMissPopupRva = 0x127FA0;
constexpr unsigned char kExpectedMissPopupPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x30, 0x48, 0x8B, 0x41, 0x18, 0x49, 0x8B,
};
constexpr unsigned char kExpectedCharacterReceiveDamagePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x55,
    0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
constexpr unsigned char kExpectedAbilityApplyAtTilePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x81,
};
constexpr unsigned char kExpectedAbilityEffectDispatchPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24,
    0x18, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55,
};
constexpr unsigned char kExpectedTemporaryApplyPrologue[] = {
    0x4C, 0x89, 0x4C, 0x24, 0x20, 0x89, 0x54, 0x24,
    0x10, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54,
};
constexpr unsigned char kExpectedAttachPassivePrologue[] = {
    0x44, 0x88, 0x4C, 0x24, 0x20, 0x4C, 0x89, 0x44,
    0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x48,
    0x89, 0x4C, 0x24, 0x08, 0x56,
};
constexpr unsigned char kExpectedAttachPassiveSimplePrologue[] = {
    0x44, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x56,
};
constexpr unsigned char kExpectedPassiveAuraBeginTurnPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x57, 0x48, 0x81, 0xEC, 0xA0, 0x00,
};
constexpr unsigned char kExpectedBindPassiveHandlerPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr unsigned char kExpectedBindPassiveOwnerLookupPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0x79, 0x18, 0xBA, 0x56,
};

using CatDataBreedFn = void(__fastcall*)(void* child, void* parent_a,
                                         void* parent_b, double inbreeding,
                                         const void* furniture_effects);
using SetBonusPassiveFn = void(__fastcall*)(void* cat, void* id_string,
                                            int index, int level);
using SetBonusAbilityFn = char(__fastcall*)(void* cat, void* id_string,
                                            int flag);
using SetCatClassFn = void(__fastcall*)(void* cat, void* class_id);
using StringAssignFn = void*(__fastcall*)(void* dest, const char* src,
                                             SIZE_T len);
using AbilityTriggerFn = void(__fastcall*)(void* ability, void* turn_action);
using AoeAnimationDispatchFn = void(__fastcall*)(void* closure,
                                                  void** visual_actor);
using TrampleDashOnTriggerFn = void(__fastcall*)(void* ability);
using BounceDashProviderFn = std::uint32_t*(__fastcall*)(
    void* ability, std::uint32_t* path, std::uint64_t source,
    std::uint64_t reference, std::uint64_t route_reference,
    std::uint32_t range, std::uint32_t bounces);
using BounceDashBonkResizeFn = void(__fastcall*)(std::uint32_t* path,
                                                 std::uint32_t count);
using BounceDashCollisionFn = bool(__fastcall*)(void* ability,
                                                std::uint64_t tile);
using AbilityParseFn = void(__fastcall*)(void* ability);
using AbilityTargetBuildFn = bool(__fastcall*)(void* ability, bool flag_a,
                                                   bool flag_b);
using AbilityAoeProviderFn = std::uint32_t*(__fastcall*)(
    void* ability, std::uint32_t* path, std::uint64_t selected,
    std::uint64_t reference);
using StraightshotPathBuildFn = std::uint32_t*(__fastcall*)(
    void* ability, std::uint32_t* path, std::uint64_t target,
    std::uint64_t reference);
using ProjectileUpdateFn = void(__fastcall*)(void* projectile);
using ProjectileBounceFn = void*(__fastcall*)(void* projectile,
                                               std::uint64_t target);
using BouncyPredicateFn = bool(__fastcall*)(const void* closure,
                                             const std::uint64_t* candidate);
using BouncyOnHitFn = void(__fastcall*)(void* bouncy_projectiles,
                                         void* hit_character,
                                         void* projectile);
using AbilityApplyAtTileFn = void(__fastcall*)(void* ability,
                                                 std::uint64_t tile,
                                                 std::uint64_t source,
                                                 bool flag);
using CustomVectorAssignFn = void*(__fastcall*)(void* destination,
                                                 const void* source);
using AbilityTargetValidFn = bool(__fastcall*)(void* ability,
                                                  std::uint64_t target,
                                                  std::uint64_t reference);
using AbilityAvailabilityFn = bool(__fastcall*)(void* ability);
using TacticsObjectDirectionFn = int*(__fastcall*)(void* tactics_object,
                                                     int* direction,
                                                     std::uint64_t target,
                                                    std::uint64_t position,
                                                    std::uint64_t reference);
using CharacterIsEnemyFn = bool(__fastcall*)(void* character, void* target,
                                              char include_special_cases);
using TurnManagerGetterFn = void*(__fastcall*)(void* character);
using AiScoreCharacterFn = double(__fastcall*)(void* evaluator, void* decider,
                                               void* entry, void* preset,
                                               int extra);
using TacticsObjectMoveFn = void(__fastcall*)(void* object,
                                                     std::uint64_t position,
                                                     bool flag_a, bool flag_b);
using TacticsGridBuildPathValuesFn = void*(__fastcall*)(
    void* grid, void* path_values, void* mover, bool mode);
using CharacterDoActionFn = void(__fastcall*)(void* character,
                                                  void* turn_action, bool flag);
using ThrowAbilityTargetsFn = std::uint32_t*(__fastcall*)(
    void* ability, std::uint32_t* output, std::uint64_t selected);
using CharacterEndTurnFn = void(__fastcall*)(void* character);
using CharacterBeginTurnFn = void(__fastcall*)(void* character, int turn_kind);
using StringsLookupFn = void*(__fastcall*)(void* database, void* out_text,
                                           void* key);
using CharacterRefreshAbilitiesFn = void(__fastcall*)(void* character);
using CharacterPassiveSlotFn = void(__fastcall*)(void* character, void* slot);
using CharacterFindAbilityFn = void*(__fastcall*)(void* character,
                                                     const void* id_string,
                                                     bool allow_missing);
using CombatMenuUpdateFn = void(__fastcall*)(void* combat_menu);
using CharacterReceiveDamageFn = void(__fastcall*)(void* character,
                                                        const void* damage_instance);
using MissPopupFn = void*(__fastcall*)(void* character, void* arg2, void* arg3,
                                        void* arg4, void* arg5);
using DamageNumberReportFn = void*(__fastcall*)(void* damage_number,
                                                 std::int64_t value,
                                                 int* amount, int* position,
                                                 const char* category,
                                                 void* target_ref,
                                                 void* damage_source);
using AbilityEffectDispatchFn = void*(__fastcall*)(void* effect_name,
                                                      void* target, int amount,
                                                      void* effect_context,
                                                      void* source,
                                                      void* damage_instance,
                                                       bool flag_a, bool flag_b);
using TemporaryApplyFn = void*(__fastcall*)(void* target, int amount,
                                             const void* effect_config,
                                             void* source,
                                             void* damage_instance,
                                             bool flag_a, bool flag_b);
using AttachPassiveFn = void*(__fastcall*)(void* passive_name,
                                            void* character, void* arg3,
                                            bool arg4);
using AttachPassiveSimpleFn = void*(__fastcall*)(void* passive_name,
                                                   void* character, int level);
using PassiveAuraBeginTurnFn = void(__fastcall*)(void* passive,
                                                   void* character);
using CharacterEndMoveFn = void(__fastcall*)(void* character, bool flag);
using BindPassiveHandlerFn = void(__fastcall*)(void* closure, void* arguments);
using BindPassiveOwnerLookupFn = void*(__fastcall*)(void* owner);
using GonGetFieldFn = void*(__fastcall*)(void* gon, const void* key);
using GonValueToStringFn = void*(__fastcall*)(const void* value, void* dest,
                                              void* scratch);
using GonBeginFn = const void*(__fastcall*)(const void* value);
using GonEndFn = const void*(__fastcall*)(const void* value);
using GameStringDestroyFn = void(__fastcall*)(void* value);
using CharacterRefreshDerivedNameFn = void(__fastcall*)(void* character);
using NativeStatusComponentQueryFn = std::uint32_t*(__fastcall*)(
    void* container, std::uint32_t* output, int component_id,
    void* allocation_context);
using NativeGameFreeFn = void(__fastcall*)(void* pointer);
