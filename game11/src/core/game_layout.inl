constexpr int kCatDataInjuryCountsOffset = 0x744;
constexpr int kCatDataClassStringOffset = 0xC10;
constexpr int kGrappledStatusComponentId = 0x418;
constexpr int kStatusComponentDisabledOffset = 0xE9;
constexpr int kStatusContainerCountOffset = 0x24;
constexpr int kStatusContainerArrayOffset = 0x28;
constexpr int kStatusStacksOffset = 0x5C;

constexpr SIZE_T kAbilityAoeProviderVtableOffset = 0x88;

constexpr int kProjectileSearchOriginOffset = 0x180;
constexpr int kProjectileAbilityOffset = 0xB8;
constexpr int kProjectileBounceIdentityOffset = 0x38;
constexpr int kCharacterBounceExcludedOffset = 0xCD9;
constexpr int kTacticsBounceVectorCountOffset = 0x7C;
constexpr int kTacticsBounceVectorDataOffset = 0x80;
constexpr int kCharacterStaticOffset = 0xCDA;

constexpr SIZE_T kAbilityTargetValidVtableOffset = 0xD0;

constexpr int kCatDataSavedHealthOffset = 0x7A8;
constexpr int kCombatMenuButtonsOffset = 0xF0;
constexpr int kCombatMenuButtonsEndOffset = 0xF8;
constexpr int kCombatMenuAbilityStatesOffset = 0x128;
constexpr int kCombatAbilityStateStride = 0x58;
constexpr int kCombatButtonAbilitySlotOffset = 0x218;
constexpr int kCombatButtonModeOffset = 0x230;
constexpr int kCombatButtonTypeOffset = 0x1F8;
constexpr int kCombatButtonStateOffset = 0x2F0;
constexpr SIZE_T kDamageInstanceBytes = 0x150;
constexpr SIZE_T kDamageInstanceTypeOffset = 0x8c;
constexpr SIZE_T kDamageInstanceAmountOffset = 0x90;
constexpr SIZE_T kDamageInstanceElementsOffset = 0x148;
constexpr SIZE_T kDamageInstanceAbilityOffset = 0x20;
constexpr SIZE_T kDamageInstanceCritChanceOffset = 0x48;
constexpr SIZE_T kDamageInstanceScratchListOffset = 0xB0;
constexpr SIZE_T kDamageInstanceStatusListOffset = 0xC0;

constexpr int kCharacterTacticsContainerOffset = 0x18;
constexpr int kCharacterTacticsObjectOffset = 0x08;
constexpr int kCharacterLiveTacticsObjectOffset = 0x60;
constexpr int kTacticsObjectCatDataOffset = 0x88;
constexpr int kTacticsObjectTypeOffset = 0x70;
constexpr unsigned char kTacticsLayerCharacters = 3;
constexpr unsigned char kTacticsLayerAll = 5;
constexpr int kCharacterFacingOffset = 0x388;
constexpr int kTacticsObjectCharacterOffset = 0x98;
constexpr int kTacticsObjectGridOffset = 0x38;
constexpr int kGridCellsOffset = 0xB0;
constexpr int kGridWidthOffset = 0xB8;
constexpr int kGridHeightOffset = 0xBC;
constexpr int kGridCellStride = 0x10;
constexpr int kGridCellObjectsOffset = 0x08;
constexpr int kGridCellObjectCountOffset = 0x04;
constexpr int kCharacterCurrentHealthOffset = 0x4B0;
constexpr int kCharacterSpawnerOffset = 0x468;
constexpr int kCharacterSpawnerGenerationOffset = 0x470;
constexpr int kCharacterFactionOffset = 0x350;
constexpr int kCharacterPrimedAbilityOffset = 0x118;
constexpr int kAbilityTargetListOffset = 0x8D8;
constexpr int kAbilityRangeExcludesBlockingOffset = 0x16D;
constexpr int kAbilityRangeModeStorageOffset = 0xD4;
constexpr int kAbilityTargetModeOffset = 0xD0;

constexpr int kAbilityArrayOffset = 0x810;
constexpr int kAbilityArrayStride = 0x20;
constexpr int kPassiveArrayOffset = 0x910;
constexpr int kPassiveArrayStride = 0x28;
constexpr int kInheritedSlots = 4;

constexpr int kAbilityRestrictionFlagsOffset = 0x1B8;

constexpr SIZE_T kGonValueStride = 0xB0;
constexpr int kCharacterMaxHealthOffset = 0x4BC;
constexpr int kTacticsObjectPositionOffset = 0x48;

struct TurnNode {
    TurnNode* next;
    TurnNode* prev;
    int kind;
    int pad;
    void* character;
};
