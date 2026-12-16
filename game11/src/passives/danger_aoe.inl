constexpr std::uint32_t kDisplayDangerAoeUpdateRva = 0x8FBB80;
constexpr unsigned char kExpectedDisplayDangerAoeUpdatePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xF9,
};
constexpr std::uint32_t kHasEffectFlagRva = 0x11B300;
constexpr unsigned char kExpectedHasEffectFlagPrologue[] = {
    0x40, 0x55, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xC2, 0x48, 0x8B, 0xF9,
};
constexpr unsigned char kExpectedDrawAbilityAoePrologue[] = {
    0x48, 0x85, 0xD2, 0x0F, 0x84, 0x5D, 0x11, 0x00, 0x00, 0x48, 0x8B, 0xC4,
};
constexpr int kDangerComponentUnit = 0x38;
constexpr int kDangerComponentAbilityNode = 0x68;
constexpr int kDangerUnitBrain = 0x68;
constexpr int kDangerUnitTactics = 0x60;
constexpr int kDangerTacticsTile = 0x48;
constexpr int kDangerUnitFacing = 0x388;
constexpr int kDangerUnitDead = 0x4C2;
constexpr int kDangerHideFlag = 0x15;
constexpr int kDangerDrawMode = 0x14;

using DisplayDangerAoeUpdateFn = void(__fastcall*)(void* component);
using HasEffectFlagFn = bool(__fastcall*)(void* character, int flag);
using DrawAbilityAoeCallFn = void(__fastcall*)(void* brain, void* ability, std::uint64_t target,
                                               std::uint64_t facing, int mode);
DisplayDangerAoeUpdateFn g_original_display_danger_aoe_update = nullptr;
HasEffectFlagFn g_has_effect_flag = nullptr;
DrawAbilityAoeCallFn g_draw_ability_aoe_call = nullptr;

struct DangerAoeCopy {
    void* character;
    std::uint32_t serial;
    const void* gon;
    void* ability;
    char id[kIdBufSize];
};
constexpr int kMaxDangerAoeCopies = 32;
DangerAoeCopy g_danger_aoe_copies[kMaxDangerAoeCopies] = {};
int g_danger_aoe_copy_next = 0;
volatile LONG g_logged_danger_aoe_copy = 0;
volatile LONG g_logged_danger_aoe_draw = 0;

void* LiveDangerAoeCopy(DangerAoeCopy& copy) {
    void* ability = copy.ability;
    if (!ability) {
        return nullptr;
    }
    if (copy.serial != ReadObjectSerial(copy.character) || !IsReadableAddress(ability, 0x30) ||
        AbilityCaster(ability) != copy.character || AbilityDefinitionKey(ability) != copy.gon ||
        AbilityInCharacterList(copy.character, kCharacterRetiredCount, kCharacterRetired, ability) ||
        AbilityInCharacterList(copy.character, kCharacterDoomedCount, kCharacterDoomed, ability)) {
        copy = {};
        return nullptr;
    }
    return ability;
}

void* DangerAoeAbilityFor(void* character, const char* id) {
    const std::uint32_t serial = ReadObjectSerial(character);
    DangerAoeCopy* free_slot = nullptr;
    for (DangerAoeCopy& copy : g_danger_aoe_copies) {
        if (copy.character == character && copy.serial == serial && TextEquals(copy.id, id)) {
            void* live = LiveDangerAoeCopy(copy);
            if (live) {
                return live;
            }
        }
        if (!copy.ability && !free_slot) {
            free_slot = &copy;
        }
    }
    if (!g_extra_slot_calls.add_ability || !g_extra_slot_calls.remove_ability ||
        !AbilityDefinitionGon(id)) {
        return nullptr;
    }
    if (!free_slot) {
        free_slot = &g_danger_aoe_copies[g_danger_aoe_copy_next];
        g_danger_aoe_copy_next = (g_danger_aoe_copy_next + 1) % kMaxDangerAoeCopies;
        if (LiveDangerAoeCopy(*free_slot)) {
            g_extra_slot_calls.remove_ability(free_slot->character, free_slot->ability);
        }
        *free_slot = {};
    }
    GameString name;
    if (!InitGameOwnedString(&name, id)) {
        return nullptr;
    }
    void* made = g_extra_slot_calls.add_ability(character, &name, kAbilitySlotNone);
    if (!made || !IsReadableAddress(made, 0x30) ||
        !IsReadableAddress(*reinterpret_cast<const char* const*>(made) + kAbilityInitSlot,
                           sizeof(void*))) {
        return nullptr;
    }
    auto init = *reinterpret_cast<const AbilityInitFn*>(
        *reinterpret_cast<const char* const*>(made) + kAbilityInitSlot);
    init(made);
    free_slot->character = character;
    free_slot->serial = serial;
    free_slot->gon = AbilityDefinitionKey(made);
    free_slot->ability = made;
    lstrcpynA(free_slot->id, id, kIdBufSize);
    LogOnce(&g_logged_danger_aoe_copy, kOwner,
            "danger aoe: made a copy of an ability in no slot to draw its danger area");
    return made;
}

void DropDangerAoeCopies(void* character) {
    for (DangerAoeCopy& copy : g_danger_aoe_copies) {
        if (copy.character != character) {
            continue;
        }
        void* live = LiveDangerAoeCopy(copy);
        if (live && g_extra_slot_calls.remove_ability) {
            g_extra_slot_calls.remove_ability(character, live);
        }
        copy = {};
    }
}

void CarriedBombDraw(void* unit);

void __fastcall Hook_DisplayDangerAoeUpdate(void* component) {
    g_original_display_danger_aoe_update(component);
    if (!component || !g_character_find_ability || !g_draw_ability_aoe_call || !g_has_effect_flag ||
        !IsReadableAddress(static_cast<char*>(component) + kDangerComponentAbilityNode,
                           sizeof(void*))) {
        return;
    }
    char* unit = *reinterpret_cast<char**>(static_cast<char*>(component) + kDangerComponentUnit);
    const void* node =
        *reinterpret_cast<void* const*>(static_cast<char*>(component) + kDangerComponentAbilityNode);
    if (!unit || !node || !IsReadableAddress(unit + kDangerUnitFacing, sizeof(std::uint64_t)) ||
        unit[kDangerUnitDead] || unit[kCharacterDying]) {
        return;
    }
    CarriedBombDraw(unit);
    GameString text;
    if (!ReadGonValueString(node, &text)) {
        return;
    }
    char id[kIdBufSize] = {};
    StdStringReadValue(&text, id, sizeof(id));
    void* found = id[0] ? g_character_find_ability(unit, &text, true) : nullptr;
    if (g_game_string_destroy) {
        g_game_string_destroy(&text);
    }
    if (found) {
        MaybeInstallBulletPathAoeProvider(found);
    }
    if (!id[0] || found || g_has_effect_flag(unit, kDangerHideFlag)) {
        return;
    }
    void* ability = DangerAoeAbilityFor(unit, id);
    const char* tactics = *reinterpret_cast<const char* const*>(unit + kDangerUnitTactics);
    void* brain = *reinterpret_cast<void**>(unit + kDangerUnitBrain);
    if (!ability || !brain || !tactics ||
        !IsReadableAddress(tactics + kDangerTacticsTile, sizeof(std::uint64_t))) {
        return;
    }
    MaybeInstallBulletPathAoeProvider(ability);
    g_draw_ability_aoe_call(brain, ability,
                            *reinterpret_cast<const std::uint64_t*>(tactics + kDangerTacticsTile),
                            *reinterpret_cast<const std::uint64_t*>(unit + kDangerUnitFacing),
                            kDangerDrawMode);
    LogOnce(&g_logged_danger_aoe_draw, kOwner, "danger aoe: drew an ability in no slot");
}

void SetupDangerAoe(std::uintptr_t game_base) {
    if (!game_base || !g_install_hook || !g_extra_slot_abilities_on) {
        Log(kOwner, "danger aoe: needs the extra ability slot calls; off");
        return;
    }
    g_has_effect_flag = ResolveExtraSlotCall<HasEffectFlagFn>(
        kHasEffectFlagRva, kExpectedHasEffectFlagPrologue, sizeof(kExpectedHasEffectFlagPrologue));
    g_draw_ability_aoe_call =
        (PrologueMatches(game_base, kBrainDrawAbilityAoeRva, kExpectedDrawAbilityAoePrologue,
                         sizeof(kExpectedDrawAbilityAoePrologue)) ||
         IsMewjectorHookEntry(game_base, kBrainDrawAbilityAoeRva))
            ? reinterpret_cast<DrawAbilityAoeCallFn>(game_base + kBrainDrawAbilityAoeRva)
            : nullptr;
    void* original = nullptr;
    if (!g_has_effect_flag || !g_draw_ability_aoe_call || !g_character_find_ability ||
        !InstallExtraSlotHook(kDisplayDangerAoeUpdateRva, kExpectedDisplayDangerAoeUpdatePrologue,
                              sizeof(kExpectedDisplayDangerAoeUpdatePrologue),
                              reinterpret_cast<void*>(&Hook_DisplayDangerAoeUpdate), &original)) {
        Log(kOwner, "danger aoe: game bytes did not match; off");
        return;
    }
    g_original_display_danger_aoe_update = reinterpret_cast<DisplayDangerAoeUpdateFn>(original);
    Log(kOwner, "danger aoe: on (DisplayDangerAOE also draws abilities in no slot)");
}
