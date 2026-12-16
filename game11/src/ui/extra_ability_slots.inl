constexpr std::uint32_t kGetAbilitiesRva = 0x118C40;
constexpr unsigned char kExpectedGetAbilitiesPrologue[] = {
    0x40, 0x53, 0x55, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xDA,
};
constexpr std::uint32_t kAddAbilityRva = 0x1198A0;
constexpr unsigned char kExpectedAddAbilityPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x44, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89,
};
constexpr std::uint32_t kRemoveAbilityRva = 0x119AF0;
constexpr unsigned char kExpectedRemoveAbilityPrologue[] = {
    0x48, 0x85, 0xD2, 0x0F, 0x84, 0x2A, 0x02, 0x00, 0x00, 0x48, 0x8B, 0xC4,
};
constexpr std::uint32_t kSwapListenersRva = 0x122310;
constexpr unsigned char kExpectedSwapListenersPrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x49, 0x18, 0x48, 0x8B,
};
constexpr std::uint32_t kListReserveRva = 0x48D90;
constexpr unsigned char kExpectedListReservePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x55, 0x57,
};
constexpr std::uint32_t kCharacterCleanupRva = 0xF6AE0;
constexpr unsigned char kExpectedCharacterCleanupPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89,
};
constexpr std::uint32_t kBonusAskCatRva = 0x129470;
constexpr std::uint32_t kBonusAskOtherRva = 0x129340;
constexpr unsigned char kExpectedBonusAskPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0x1A, 0x48, 0x8B, 0xF9,
};
constexpr std::uint32_t kBonusGrantRvas[] = {0x8F7CC0, 0x8F8430, 0x8F8A10};
constexpr std::uint32_t kBonusConjureRva = 0x148280;
constexpr std::uint32_t kCombatMenuInitRva = 0x2ACBB0;
constexpr unsigned char kExpectedCombatMenuInitPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr std::uint32_t kCombatMenuShowRva = 0x2AEB60;
constexpr unsigned char kExpectedCombatMenuShowPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x48,
    0x89, 0x50, 0x10, 0x48, 0x89, 0x48, 0x08, 0x55,
};
constexpr std::uint32_t kAddButtonRva = 0x2B66D0;
constexpr unsigned char kExpectedAddButtonPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x18,
};
constexpr std::uint32_t kButtonListPushRva = 0x2B6260;
constexpr unsigned char kExpectedButtonListPushPrologue[] = {
    0x4C, 0x8B, 0xC2, 0x48, 0x8B, 0x51, 0x08, 0x48, 0x3B, 0x51, 0x10, 0x74, 0x0C,
};
constexpr std::uint32_t kButtonMapIndexRva = 0x299E50;
constexpr unsigned char kExpectedButtonMapIndexPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57,
};

constexpr int kAbilitySlotNone = -100;
constexpr int kObjectSerial = 0x08;
constexpr int kCharacterDying = 0x0F;
constexpr int kCharacterWorld = 0x20;
constexpr int kWorldShuttingDown = 0x4B0;
constexpr int kCharacterBasicAttack = 0xD8;
constexpr int kCharacterRetiredCount = 0x10C;
constexpr int kCharacterRetired = 0x110;
constexpr int kCharacterDoomedCount = 0xEA4;
constexpr int kCharacterDoomed = 0xEA8;
constexpr int kCharacterRefreshBusy = 0xEC4;
constexpr int kCharacterRefreshPending = 0xEC5;
constexpr int kPassiveOwner = 0x38;
constexpr int kPassiveBonusSlot = 0x2A8;
constexpr int kPassiveSwapSlot = 0x110;
constexpr int kAbilityInitSlot = 0x08;
constexpr int kMenuRenderer = 0x98;
constexpr int kMenuButtonMap = 0x108;
constexpr int kButtonOrder = 0x50;
constexpr int kButtonAbilityState = 0x224;
constexpr int kOptionStride = 0xA0;
constexpr int kOptionButtonName = 0x20;
constexpr int kOptionAbility = 0x48;
constexpr int kDoColorTransform = 0x78;
constexpr float kSpellRowStep = 96.0f;
constexpr float kOffStageY = 800.0f;

constexpr int kExtraSlotCount = 6;
constexpr int kMaxBonusRunnerUps = 3;
constexpr const char* kExtraButtonNames[kExtraSlotCount] = {
    "bClassSpell", "bBonusSpell2", "bBonusSpell3", "bBonusSpell4", "bExtraSpell1", "bExtraSpell2",
};
constexpr const char* kSpellButtonSymbol = "ui_fla.Symbol47_161";
constexpr const char* kSpellRowAnchors[] = {
    "bBonusSpell", "bSpell3", "bSpell2", "bSpell1", "bSpell0", "bAttack",
};

struct GameAbilityList {
    std::uint32_t capacity;
    std::uint32_t count;
    void** data;
};

using GetAbilitiesFn = GameAbilityList*(__fastcall*)(void* character, GameAbilityList* out,
                                                     char with_move);
using AddAbilityFn = void*(__fastcall*)(void* character, GameString* id, int slot);
using RemoveAbilityFn = void(__fastcall*)(void* character, void* ability);
using SwapListenersFn = GameAbilityList*(__fastcall*)(void* character, GameAbilityList* out);
using ListReserveFn = void(__fastcall*)(GameAbilityList* list, std::uint32_t capacity);
using CharacterCleanupFn = void(__fastcall*)(void* character);
using BonusAskFn = void(__fastcall*)(void* call, void** passive);
using CombatMenuInitFn = void(__fastcall*)(void* menu);
using CombatMenuShowFn = void(__fastcall*)(void* menu, void* options, void* character);
using AddButtonFn = void*(__fastcall*)(void* menu, void** clip);
using ButtonListPushFn = void(__fastcall*)(void* list, void** button);
using ButtonMapIndexFn = void**(__fastcall*)(void* map, const GameString* key);
using AbilityInitFn = void(__fastcall*)(void* ability);
using PassiveSwapFn = void(__fastcall*)(void* passive, void* old_ability, void* new_ability);

struct ClassSlotRule {
    char class_id[kIdBufSize];
    char ability[2][kIdBufSize];
};
ScratchpostList<ClassSlotRule> g_class_slot_rules = {};
int& g_class_slot_rule_count = g_class_slot_rules.count;

struct GrantExtraSpellRule {
    char passive[kIdBufSize];
    char ability[2][kIdBufSize];
    bool enemies;
};
ScratchpostList<GrantExtraSpellRule> g_grant_extra_spell_rules = {};
int& g_grant_extra_spell_count = g_grant_extra_spell_rules.count;

struct ExtraSlotUnit {
    void* character;
    std::uint32_t serial;
    void* ability[kExtraSlotCount];
    const void* gon[kExtraSlotCount];
    char id[kExtraSlotCount][kIdBufSize];
    bool allow_enemies[kExtraSlotCount];
};
constexpr int kMaxExtraSlotUnits = 96;
ExtraSlotUnit g_extra_slot_units[kMaxExtraSlotUnits] = {};
int g_extra_slot_unit_next = 0;

enum BonusWriter { kBonusNone = 0, kBonusGrant = 1, kBonusConjure = 2, kBonusRewrite = 3 };
struct BonusRace {
    void* character;
    bool asked;
    int origin;
    char current[kIdBufSize];
    char runner_ups[kMaxBonusRunnerUps][kIdBufSize];
    int runner_up_count;
};
BonusRace g_bonus_race = {};

struct ExtraSlotMenu {
    void* menu;
    std::uint32_t serial;
    unsigned char* root;
    unsigned char* clip[kExtraSlotCount];
    void* button[kExtraSlotCount];
    bool filled[kExtraSlotCount];
};
constexpr int kMaxExtraSlotMenus = 4;
ExtraSlotMenu g_extra_slot_menus[kMaxExtraSlotMenus] = {};
int g_extra_slot_menu_next = 0;

struct ExtraSlotCalls {
    AddAbilityFn add_ability;
    RemoveAbilityFn remove_ability;
    SwapListenersFn swap_listeners;
    ListReserveFn list_reserve;
    CreateClipFn create_clip;
    AddChildFn add_child;
    AddButtonFn add_button;
    ButtonListPushFn button_list_push;
    ButtonMapIndexFn button_map_index;
};
ExtraSlotCalls g_extra_slot_calls = {};
bool g_extra_slot_abilities_on = false;
bool g_extra_slot_hud_on = false;
bool g_extra_slots_busy = false;

GetAbilitiesFn g_original_get_abilities = nullptr;
CharacterRefreshAbilitiesFn g_original_refresh_abilities_extra = nullptr;
CharacterCleanupFn g_original_character_cleanup = nullptr;
BonusAskFn g_original_bonus_ask_cat = nullptr;
BonusAskFn g_original_bonus_ask_other = nullptr;
CombatMenuInitFn g_original_combat_menu_init = nullptr;
CombatMenuShowFn g_original_combat_menu_show = nullptr;

volatile LONG g_extra_slot_logs = 0;
volatile LONG g_logged_extra_missing_ability = 0;
volatile LONG g_logged_extra_button_lost = 0;
volatile LONG g_logged_extra_buttons_made = 0;

void LogExtraSlot(const char* message) {
    if (g_log && InterlockedIncrement(&g_extra_slot_logs) <= 40) {
        Log(kOwner, message);
    }
}

void BuildClassSlotRules() {
    g_class_slot_rules.Clear();
    g_grant_extra_spell_rules.Clear();
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "class_slot")) {
            ClassSlotRule out = {};
            CopyRuleText(out.class_id, kIdBufSize, rule.passive);
            GetRuleArg(rule.args, "ability", out.ability[0], kIdBufSize);
            if (!GetRuleArg(rule.args, "ability2", out.ability[1], kIdBufSize) || !out.ability[1][0]) {
                CopyRuleText(out.ability[1], kIdBufSize, out.ability[0]);
            }
            if (out.class_id[0] && out.ability[0][0]) {
                g_class_slot_rules.Push(out);
            }
        } else if (TextEquals(rule.type, "grant_extra_spell")) {
            GrantExtraSpellRule out = {};
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            if (!GetRuleArg(rule.args, "ability1", out.ability[0], kIdBufSize)) {
                GetRuleArg(rule.args, "ability", out.ability[0], kIdBufSize);
            }
            if (!GetRuleArg(rule.args, "ability2", out.ability[1], kIdBufSize) || !out.ability[1][0]) {
                if (!GetRuleArg(rule.args, "upgraded", out.ability[1], kIdBufSize) || !out.ability[1][0]) {
                    CopyRuleText(out.ability[1], kIdBufSize, out.ability[0]);
                }
            }
            out.enemies = RuleArgBool(rule.args, "enemies", false);
            if (out.passive[0] && out.ability[0][0]) {
                g_grant_extra_spell_rules.Push(out);
            }
        }
    }
}

std::uint32_t ReadObjectSerial(const void* object) {
    if (!object || !IsReadableAddress(static_cast<const char*>(object) + kObjectSerial, 4)) {
        return 0;
    }
    return *reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(object) + kObjectSerial);
}

bool PlayerSideUnit(const void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<const char*>(character) + kCharacterFactionOffset, 4)) {
        return false;
    }
    const int faction =
        *reinterpret_cast<const int*>(static_cast<const char*>(character) + kCharacterFactionOffset);
    return faction == 0 || faction == 1;
}

bool AbilityInCharacterList(const void* character, int count_at, int data_at, const void* ability) {
    const char* c = static_cast<const char*>(character);
    if (!IsReadableAddress(c + count_at, 4) || !IsReadableAddress(c + data_at, sizeof(void*))) {
        return false;
    }
    const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(c + count_at);
    void* const* data = *reinterpret_cast<void* const* const*>(c + data_at);
    if (!data || count == 0 || count > 4096 || !IsReadableAddress(data, count * sizeof(void*))) {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        if (data[i] == ability) {
            return true;
        }
    }
    return false;
}

bool InitGameOwnedString(GameString* out, const char* text) {
    MemoryZeroBytes(out, sizeof(*out));
    out->capacity = 0x0F;
    if (!g_string_assign || !text) {
        return false;
    }
    g_string_assign(out, text, StringLength(text));
    return true;
}

ExtraSlotUnit* FindExtraSlotUnit(void* character, bool create) {
    if (!character) {
        return nullptr;
    }
    const std::uint32_t serial = ReadObjectSerial(character);
    ExtraSlotUnit* free_slot = nullptr;
    for (ExtraSlotUnit& unit : g_extra_slot_units) {
        if (unit.character == character) {
            if (unit.serial == serial) {
                return &unit;
            }
            unit = {};
        }
        if (!unit.character && !free_slot) {
            free_slot = &unit;
        }
    }
    if (!create) {
        return nullptr;
    }
    if (!free_slot) {
        free_slot = &g_extra_slot_units[g_extra_slot_unit_next];
        g_extra_slot_unit_next = (g_extra_slot_unit_next + 1) % kMaxExtraSlotUnits;
        *free_slot = {};
    }
    free_slot->character = character;
    free_slot->serial = serial;
    return free_slot;
}

void* LiveExtraSlotAbility(ExtraSlotUnit* unit, int k) {
    void* ability = unit ? unit->ability[k] : nullptr;
    if (!ability) {
        return nullptr;
    }
    if (!IsReadableAddress(ability, 0x30) || AbilityCaster(ability) != unit->character ||
        AbilityDefinitionKey(ability) != unit->gon[k] ||
        AbilityInCharacterList(unit->character, kCharacterRetiredCount, kCharacterRetired, ability) ||
        AbilityInCharacterList(unit->character, kCharacterDoomedCount, kCharacterDoomed, ability)) {
        unit->ability[k] = nullptr;
        unit->gon[k] = nullptr;
        unit->id[k][0] = 0;
        return nullptr;
    }
    return ability;
}

bool BasicAttackUpgraded(void* character) {
    const char* c = static_cast<const char*>(character);
    if (!IsReadableAddress(c + kCharacterBasicAttack, sizeof(void*))) {
        return false;
    }
    const void* attack = *reinterpret_cast<void* const*>(c + kCharacterBasicAttack);
    char id[kIdBufSize] = {};
    return attack && AbilityIdText(attack, id, sizeof(id)) && IsUpgradedSpellId(id);
}

void ClassSlotAbilityFor(void* character, char* out) {
    out[0] = 0;
    if (g_class_slot_rule_count == 0) {
        return;
    }
    const char* cat = static_cast<const char*>(ShieldUnitCatData(character));
    char class_id[kIdBufSize] = {};
    if (!cat || !StdStringReadValue(cat + kCatDataClassStringOffset, class_id, sizeof(class_id)) ||
        !class_id[0]) {
        return;
    }
    for (int i = 0; i < g_class_slot_rule_count; ++i) {
        const ClassSlotRule& rule = g_class_slot_rules[i];
        if (TextEquals(rule.class_id, class_id)) {
            lstrcpynA(out, rule.ability[BasicAttackUpgraded(character) ? 1 : 0], kIdBufSize);
            return;
        }
    }
}

int BonusWriterKind(const void* passive) {
    if (!passive || !IsReadableAddress(passive, sizeof(void*))) {
        return kBonusRewrite;
    }
    const char* vtable = *reinterpret_cast<const char* const*>(passive);
    if (!vtable || !IsReadableAddress(vtable + kPassiveBonusSlot, sizeof(void*))) {
        return kBonusRewrite;
    }
    const std::uintptr_t fn =
        *reinterpret_cast<const std::uintptr_t*>(vtable + kPassiveBonusSlot);
    for (std::uint32_t rva : kBonusGrantRvas) {
        if (fn == g_game_base + rva) {
            return kBonusGrant;
        }
    }
    return fn == g_game_base + kBonusConjureRva ? kBonusConjure : kBonusRewrite;
}

void TellPassivesOfSwap(void* character, void* old_ability, void* new_ability) {
    if (!g_extra_slot_calls.swap_listeners || !g_native_game_free) {
        return;
    }
    GameAbilityList list = {};
    g_extra_slot_calls.swap_listeners(character, &list);
    if (list.data && list.count <= 4096 && IsReadableAddress(list.data, list.count * sizeof(void*))) {
        for (std::uint32_t i = 0; i < list.count; ++i) {
            void* passive = list.data[i];
            const char* vtable = passive && IsReadableAddress(passive, sizeof(void*))
                                     ? *reinterpret_cast<const char* const*>(passive)
                                     : nullptr;
            if (vtable && IsReadableAddress(vtable + kPassiveSwapSlot, sizeof(void*))) {
                auto swap = *reinterpret_cast<const PassiveSwapFn*>(vtable + kPassiveSwapSlot);
                if (swap) {
                    swap(passive, old_ability, new_ability);
                }
            }
        }
    }
    if (list.data) {
        g_native_game_free(list.data);
    }
}

void SetExtraSlotAbility(ExtraSlotUnit* unit, int k, const char* wanted) {
    void* character = unit->character;
    void* current = LiveExtraSlotAbility(unit, k);
    char id[kIdBufSize] = {};
    lstrcpynA(id, wanted ? wanted : "", kIdBufSize);
    if (id[0] && !AbilityDefinitionGon(id)) {
        if (InterlockedCompareExchange(&g_logged_extra_missing_ability, 1, 0) == 0) {
            char text[192];
            wsprintfA(text, "extra ability slots: no ability named %s; that button stays empty", id);
            Log(kOwner, text);
        }
        id[0] = 0;
    }
    if (current ? TextEquals(unit->id[k], id) : !id[0]) {
        return;
    }
    if (current) {
        g_extra_slot_calls.remove_ability(character, current);
    }
    unit->ability[k] = nullptr;
    unit->gon[k] = nullptr;
    unit->id[k][0] = 0;
    void* made = nullptr;
    if (id[0]) {
        GameString name;
        if (InitGameOwnedString(&name, id)) {
            made = g_extra_slot_calls.add_ability(character, &name, kAbilitySlotNone);
        }
        if (made && IsReadableAddress(made, 0x30) &&
            IsReadableAddress(*reinterpret_cast<const char* const*>(made) + kAbilityInitSlot,
                              sizeof(void*))) {
            auto init = *reinterpret_cast<const AbilityInitFn*>(
                *reinterpret_cast<const char* const*>(made) + kAbilityInitSlot);
            init(made);
            unit->ability[k] = made;
            unit->gon[k] = AbilityDefinitionKey(made);
            lstrcpynA(unit->id[k], id, kIdBufSize);
        } else {
            made = nullptr;
        }
    }
    TellPassivesOfSwap(character, current, made);
    char text[256];
    wsprintfA(text, "extra ability slots: %s %s on unit %p (was %s)", kExtraButtonNames[k],
              made ? id : "emptied", character, current ? "set" : "empty");
    LogExtraSlot(text);
}

void BasicGrabSpellFor(void* character, char* out);
void SpellDeckExtraSpellsFor(void* character, char (*wanted)[kIdBufSize], int slot_count);

bool ExtraSlotContains(const char (*wanted)[kIdBufSize], int count, const char* id) {
    if (!id || !id[0]) return true;
    for (int i = 0; i < count; ++i) {
        if (TextEquals(wanted[i], id)) return true;
    }
    return false;
}

void UpdateExtraSlots(void* character, const BonusRace& race) {
    if (g_extra_slots_busy || !g_extra_slot_abilities_on || !character) {
        return;
    }
    char wanted[kExtraSlotCount][kIdBufSize] = {};
    bool allow_enemies[kExtraSlotCount] = {};
    ClassSlotAbilityFor(character, wanted[0]);
    allow_enemies[0] = true;

    if (race.asked && race.current[0]) {
        int dst = 1;
        for (int r = 0; r < race.runner_up_count && dst <= kMaxBonusRunnerUps; ++r) {
            const char* cand = race.runner_ups[r];
            if (!cand[0] || TextEquals(cand, race.current) || ExtraSlotContains(wanted, kExtraSlotCount, cand)) {
                continue;
            }
            lstrcpynA(wanted[dst++], cand, kIdBufSize);
        }
    }

    char grab_spell[kIdBufSize] = {};
    BasicGrabSpellFor(character, grab_spell);
    if (grab_spell[0] && !ExtraSlotContains(wanted, kExtraSlotCount, grab_spell)) {
        for (int k = 0; k < kExtraSlotCount; ++k) {
            if (!wanted[k][0]) {
                lstrcpynA(wanted[k], grab_spell, kIdBufSize);
                break;
            }
        }
    }

    if (g_grant_extra_spell_count > 0) {
        for (int i = 0; i < g_grant_extra_spell_count; ++i) {
            const GrantExtraSpellRule& rule = g_grant_extra_spell_rules[i];
            int level = 1;
            if (!CharacterHasPassive(character, rule.passive, &level)) {
                continue;
            }
            const char* spell = rule.ability[level >= 2 ? 1 : 0];
            if (!spell[0] || ExtraSlotContains(wanted, kExtraSlotCount, spell)) {
                continue;
            }
            int slot = -1;
            for (int k = 4; k < kExtraSlotCount && slot < 0; ++k) {
                if (!wanted[k][0]) slot = k;
            }
            for (int k = 1; k < 4 && slot < 0; ++k) {
                if (!wanted[k][0]) slot = k;
            }
            if (slot >= 0) {
                lstrcpynA(wanted[slot], spell, kIdBufSize);
                allow_enemies[slot] = rule.enemies;
            }
        }
    }

    SpellDeckExtraSpellsFor(character, wanted, kExtraSlotCount);

    bool any_wanted = false;
    for (int k = 0; k < kExtraSlotCount; ++k) {
        if (wanted[k][0]) any_wanted = true;
    }
    ExtraSlotUnit* unit = FindExtraSlotUnit(character, any_wanted);
    if (!unit) {
        return;
    }
    g_extra_slots_busy = true;
    for (int k = 0; k < kExtraSlotCount; ++k) {
        unit->allow_enemies[k] = allow_enemies[k];
        SetExtraSlotAbility(unit, k, wanted[k]);
    }
    g_extra_slots_busy = false;
    bool any_live = false;
    for (int k = 0; k < kExtraSlotCount; ++k) {
        if (unit->ability[k]) any_live = true;
    }
    if (!any_live) {
        *unit = {};
    }
}

bool RefreshWouldRun(void* character) {
    const char* c = static_cast<const char*>(character);
    if (!IsReadableAddress(c + kCharacterRefreshPending, 1) || c[kCharacterDying] ||
        c[kCharacterRefreshBusy] || !IsReadableAddress(c + kCharacterWorld, sizeof(void*))) {
        return false;
    }
    const char* world = *reinterpret_cast<const char* const*>(c + kCharacterWorld);
    return world && IsReadableAddress(world + kWorldShuttingDown, 1) && !world[kWorldShuttingDown];
}

void __fastcall Hook_RefreshAbilitiesExtra(void* character) {
    MissingAbilityFixCat(character);
    const bool would_run = g_extra_slot_abilities_on && character && RefreshWouldRun(character);
    const bool pending_before =
        would_run && static_cast<const char*>(character)[kCharacterRefreshPending] != 0;
    const BonusRace outer = g_bonus_race;
    if (would_run) {
        g_bonus_race = {};
        g_bonus_race.character = character;
    }
    g_original_refresh_abilities_extra(character);
    const BonusRace race = g_bonus_race;
    g_bonus_race = outer;
    if (!would_run) {
        return;
    }
    const bool deferred = !pending_before && !race.asked &&
                          static_cast<const char*>(character)[kCharacterRefreshPending] != 0;
    if (!deferred) {
        UpdateExtraSlots(character, race);
    }
}

void BonusAskCommon(BonusAskFn original, void* call, void** passive_holder, int bonus_capture) {
    void* passive = nullptr;
    const void* bonus = nullptr;
    const bool watch =
        g_bonus_race.character && call && passive_holder &&
        IsReadableAddress(passive_holder, sizeof(void*)) && (passive = *passive_holder) &&
        IsReadableAddress(static_cast<char*>(passive) + kPassiveOwner, sizeof(void*)) &&
        *reinterpret_cast<void**>(static_cast<char*>(passive) + kPassiveOwner) ==
            g_bonus_race.character &&
        IsReadableAddress(static_cast<char*>(call) + bonus_capture, sizeof(void*)) &&
        (bonus = *reinterpret_cast<const void* const*>(static_cast<char*>(call) + bonus_capture));
    char before[kIdBufSize] = {};
    if (watch) {
        StdStringReadValue(bonus, before, sizeof(before));
    }
    original(call, passive_holder);
    if (!watch) {
        return;
    }
    char after[kIdBufSize] = {};
    StdStringReadValue(bonus, after, sizeof(after));
    BonusRace& race = g_bonus_race;
    race.asked = true;
    if (!TextEquals(before, after)) {
        const int kind = BonusWriterKind(passive);
        if (kind != kBonusRewrite) {
            if (before[0] && race.origin == kBonusGrant) {
                bool dup = false;
                for (int r = 0; r < race.runner_up_count; ++r) {
                    if (TextEquals(race.runner_ups[r], before)) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    if (race.runner_up_count < kMaxBonusRunnerUps) {
                        lstrcpynA(race.runner_ups[race.runner_up_count++], before, kIdBufSize);
                    } else {
                        for (int r = 1; r < kMaxBonusRunnerUps; ++r) {
                            lstrcpynA(race.runner_ups[r - 1], race.runner_ups[r], kIdBufSize);
                        }
                        lstrcpynA(race.runner_ups[kMaxBonusRunnerUps - 1], before, kIdBufSize);
                    }
                }
            }
            race.origin = kind;
        }
    }
    lstrcpynA(race.current, after, kIdBufSize);
}

void __fastcall Hook_BonusAskCat(void* call, void** passive) {
    BonusAskCommon(g_original_bonus_ask_cat, call, passive, 0x18);
}

void __fastcall Hook_BonusAskOther(void* call, void** passive) {
    BonusAskCommon(g_original_bonus_ask_other, call, passive, 0x20);
}

void AppendAbilityToList(GameAbilityList* list, void* ability) {
    if (!list->data && list->count) {
        return;
    }
    for (std::uint32_t i = 0; i < list->count; ++i) {
        if (list->data[i] == ability) {
            return;
        }
    }
    if (list->count >= list->capacity) {
        std::uint32_t grow = static_cast<std::uint32_t>(list->capacity * 1.5);
        if (grow < 2) {
            grow = 2;
        }
        if (grow <= list->count) {
            grow = list->count + 1;
        }
        g_extra_slot_calls.list_reserve(list, grow);
        if (list->count >= list->capacity || !list->data) {
            return;
        }
    }
    list->data[list->count++] = ability;
}

GameAbilityList* __fastcall Hook_GetAbilities(void* character, GameAbilityList* out, char with_move) {
    GameAbilityList* result = g_original_get_abilities(character, out, with_move);
    if (!g_extra_slot_abilities_on || !out || !IsWritableAddress(out, sizeof(*out))) {
        return result;
    }
    ExtraSlotUnit* unit = FindExtraSlotUnit(character, false);
    if (!unit) {
        return result;
    }
    for (int k = 0; k < kExtraSlotCount; ++k) {
        void* ability = LiveExtraSlotAbility(unit, k);
        if (ability && (k == 0 || unit->allow_enemies[k] || PlayerSideUnit(character))) {
            AppendAbilityToList(out, ability);
        }
    }
    return result;
}

void DropDangerAoeCopies(void* character);

void __fastcall Hook_CharacterCleanupExtra(void* character) {
    ExtraSlotUnit* unit = g_extra_slot_abilities_on ? FindExtraSlotUnit(character, false) : nullptr;
    if (unit) {
        for (int k = 0; k < kExtraSlotCount; ++k) {
            void* ability = LiveExtraSlotAbility(unit, k);
            if (ability) {
                g_extra_slot_calls.remove_ability(character, ability);
            }
        }
        *unit = {};
    }
    DropDangerAoeCopies(character);
    RicochetDropCaster(character);
    g_original_character_cleanup(character);
}

unsigned char* CombatMenuClip(void* menu) {
    const char* m = static_cast<const char*>(menu);
    if (!menu || !IsReadableAddress(m + kMenuRenderer, sizeof(void*))) {
        return nullptr;
    }
    const char* renderer = *reinterpret_cast<const char* const*>(m + kMenuRenderer);
    if (!renderer || !IsReadableAddress(renderer + kRendererClip, sizeof(void*))) {
        return nullptr;
    }
    unsigned char* clip = *reinterpret_cast<unsigned char* const*>(renderer + kRendererClip);
    return clip && IsReadableAddress(clip + kClipSlots, sizeof(void*)) ? clip : nullptr;
}

unsigned char* FindDirectChildClip(const unsigned char* clip, const char* name) {
    if (!clip || !IsReadableAddress(clip + kClipSlotCap, 0x10)) {
        return nullptr;
    }
    const unsigned int capacity = *reinterpret_cast<const unsigned int*>(clip + kClipSlotCap);
    const unsigned int count = *reinterpret_cast<const unsigned int*>(clip + kClipSlotCount);
    if (count > 4096) {
        return nullptr;
    }
    unsigned char* const* slots =
        capacity <= 4 ? reinterpret_cast<unsigned char* const*>(clip + kClipSlots)
                      : *reinterpret_cast<unsigned char* const* const*>(clip + kClipSlots);
    if (!slots || !IsReadableAddress(slots, count * sizeof(void*))) {
        return nullptr;
    }
    for (unsigned int i = 0; i < count; ++i) {
        unsigned char* child = slots[i];
        if (!child || !IsReadableAddress(child + kDoName, sizeof(void*))) {
            continue;
        }
        const char* child_name = *reinterpret_cast<const char* const*>(child + kDoName);
        if (child_name && IsReadableAddress(child_name, 1) && TextEquals(child_name, name)) {
            return child;
        }
    }
    return nullptr;
}

ExtraSlotMenu* FindExtraSlotMenu(void* menu, bool fresh) {
    const std::uint32_t serial = ReadObjectSerial(menu);
    for (ExtraSlotMenu& entry : g_extra_slot_menus) {
        if (entry.menu == menu) {
            if (fresh) {
                entry = {};
                entry.menu = menu;
                entry.serial = serial;
                return &entry;
            }
            return entry.serial == serial ? &entry : nullptr;
        }
    }
    if (!fresh) {
        return nullptr;
    }
    ExtraSlotMenu* entry = &g_extra_slot_menus[g_extra_slot_menu_next];
    g_extra_slot_menu_next = (g_extra_slot_menu_next + 1) % kMaxExtraSlotMenus;
    *entry = {};
    entry->menu = menu;
    entry->serial = serial;
    return entry;
}

void AddExtraSlotButtons(void* menu) {
    ExtraSlotMenu* entry = FindExtraSlotMenu(menu, true);
    unsigned char* root = CombatMenuClip(menu);
    const unsigned char* bonus = FindDirectChildClip(root, "bBonusSpell");
    if (!root || !bonus || !IsReadableAddress(bonus + kDoMatrix, 0x38)) {
        Log(kOwner, "extra ability slots: CombatMenu clip or its bBonusSpell not found; no extra buttons");
        return;
    }
    entry->root = root;
    char* m = static_cast<char*>(menu);
    for (int k = 0; k < kExtraSlotCount; ++k) {
        GameString symbol;
        unsigned char* clip = InitGameOwnedString(&symbol, kSpellButtonSymbol)
                                  ? g_extra_slot_calls.create_clip(nullptr, &symbol)
                                  : nullptr;
        if (!clip || !IsWritableAddress(clip, kDoColorTransform + 0x20)) {
            Log(kOwner, "extra ability slots: could not make the spell button clip; no extra buttons");
            return;
        }
        MemoryCopyBytes(clip + kDoMatrix, bonus + kDoMatrix, 0x18 + 0x20);
        *reinterpret_cast<const char**>(clip + kDoName) = kExtraButtonNames[k];
        SetClipVisible(clip, false);
        g_extra_slot_calls.add_child(root, clip, false);
        void* clip_holder = clip;
        void* button = g_extra_slot_calls.add_button(menu, &clip_holder);
        if (!button || !IsWritableAddress(static_cast<char*>(button) + kCombatButtonModeOffset, 4)) {
            SetClipVisible(clip, false);
            Log(kOwner, "extra ability slots: the game made no button component; no extra buttons");
            return;
        }
        char* b = static_cast<char*>(button);
        if (*reinterpret_cast<unsigned char**>(b + kCombatButtonClipOffset) != clip) {
            *reinterpret_cast<unsigned char**>(b + kCombatButtonClipOffset) = clip;
        }
        *reinterpret_cast<int*>(b + kButtonOrder) = 99;
        void* button_holder = button;
        g_extra_slot_calls.button_list_push(m + kCombatMenuButtonsOffset, &button_holder);
        GameString key;
        if (InitGameString(&key, kExtraButtonNames[k])) {
            void** slot = g_extra_slot_calls.button_map_index(m + kMenuButtonMap, &key);
            if (slot) {
                *slot = button;
            }
            FreeGameString(&key);
        }
        *reinterpret_cast<std::uint64_t*>(b + kCombatButtonAbilitySlotOffset) = 0;
        *reinterpret_cast<int*>(b + kCombatButtonModeOffset) = 0;
        *reinterpret_cast<int*>(b + kButtonAbilityState) = 0;
        g_string_assign(b + kCombatButtonTypeOffset, "Combat_SpellButton", 18);
        entry->clip[k] = clip;
        entry->button[k] = button;
    }
    LogOnce(&g_logged_extra_buttons_made, kOwner,
            "extra ability slots: 6 extra spell buttons added to the combat menu");
}

void __fastcall Hook_CombatMenuInitExtra(void* menu) {
    g_original_combat_menu_init(menu);
    if (g_extra_slot_hud_on && menu) {
        AddExtraSlotButtons(menu);
    }
}

void RenameExtraSlotOptions(ExtraSlotMenu* entry, void* options, void* character,
                            bool* filled) {
    ExtraSlotUnit* unit = FindExtraSlotUnit(character, false);
    if (!unit || !options || !IsReadableAddress(options, 2 * sizeof(void*))) {
        return;
    }
    char* begin = *reinterpret_cast<char**>(options);
    char* end = *(reinterpret_cast<char**>(options) + 1);
    if (!begin || end < begin || (end - begin) % kOptionStride != 0 ||
        (end - begin) / kOptionStride > 64 || !IsWritableAddress(begin, end - begin)) {
        return;
    }
    for (char* option = begin; option < end; option += kOptionStride) {
        const void* ability = *reinterpret_cast<void* const*>(option + kOptionAbility);
        for (int k = 0; k < kExtraSlotCount; ++k) {
            if (ability && ability == unit->ability[k] && entry->button[k]) {
                g_string_assign(option + kOptionButtonName, kExtraButtonNames[k],
                                StringLength(kExtraButtonNames[k]));
                filled[k] = true;
            }
        }
    }
}

const float* ClipMatrix(const unsigned char* clip) {
    return clip && IsReadableAddress(clip + kDoMatrix, 0x18)
               ? reinterpret_cast<const float*>(clip + kDoMatrix)
               : nullptr;
}

bool ClipShownOnStage(const unsigned char* clip) {
    const float* m = ClipMatrix(clip);
    return m && (clip[kDoFlags] & kDoVisible) && m[5] < kOffStageY;
}

void PlaceExtraSlotButtons(ExtraSlotMenu* entry) {
    unsigned char* root = CombatMenuClip(entry->menu);
    if (!root || root != entry->root) {
        return;
    }
    for (int k = 0; k < kExtraSlotCount; ++k) {
        if (entry->clip[k] && !ClipHasChild(root, entry->clip[k])) {
            entry->clip[k] = nullptr;
            entry->button[k] = nullptr;
            LogOnce(&g_logged_extra_button_lost, kOwner,
                    "extra ability slots: a button clip left the combat menu; it stays off");
        }
    }
    const unsigned char* anchor = nullptr;
    for (const char* name : kSpellRowAnchors) {
        const unsigned char* clip = FindDirectChildClip(root, name);
        if (ClipShownOnStage(clip) && (!anchor || ClipMatrix(clip)[4] > ClipMatrix(anchor)[4])) {
            anchor = clip;
        }
    }
    float taken[96][2] = {};
    int taken_count = 0;
    const char* menu = static_cast<const char*>(entry->menu);
    void** begin = *reinterpret_cast<void** const*>(menu + kCombatMenuButtonsOffset);
    void** end = *reinterpret_cast<void** const*>(menu + kCombatMenuButtonsEndOffset);
    if (begin && end > begin && end - begin <= 80 &&
        IsReadableAddress(begin, (end - begin) * sizeof(void*))) {
        for (void** it = begin; it != end && taken_count < 80; ++it) {
            const char* b = static_cast<const char*>(*it);
            bool is_ours = false;
            for (int k = 0; k < kExtraSlotCount; ++k) {
                if (b == entry->button[k]) {
                    is_ours = true;
                    break;
                }
            }
            if (!b || is_ours ||
                !IsReadableAddress(b + kCombatButtonClipOffset, sizeof(void*))) {
                continue;
            }
            const unsigned char* clip = *reinterpret_cast<unsigned char* const*>(b + kCombatButtonClipOffset);
            if (ClipShownOnStage(clip)) {
                taken[taken_count][0] = ClipMatrix(clip)[4];
                taken[taken_count][1] = ClipMatrix(clip)[5];
                ++taken_count;
            }
        }
    }
    const float* am = ClipMatrix(anchor);
    float x = am ? am[4] : 0.0f;
    const float step = am ? kSpellRowStep * (am[0] > 0.1f ? am[0] : 1.0f) : kSpellRowStep;
    for (int k = 0; k < kExtraSlotCount; ++k) {
        unsigned char* clip = entry->clip[k];
        if (!clip) {
            continue;
        }
        if (!entry->filled[k] || !am) {
            SetClipVisible(clip, false);
            continue;
        }
        for (int tries = 0; tries < 12; ++tries) {
            x += step;
            bool free_spot = true;
            for (int t = 0; t < taken_count && free_spot; ++t) {
                const float dx = taken[t][0] - x;
                const float dy = taken[t][1] - am[5];
                free_spot = !(dx < step * 0.75f && dx > -step * 0.75f && dy < step * 0.75f &&
                              dy > -step * 0.75f);
            }
            if (free_spot) {
                break;
            }
        }
        float* m = reinterpret_cast<float*>(clip + kDoMatrix);
        m[0] = am[0];
        m[1] = am[1];
        m[2] = am[2];
        m[3] = am[3];
        m[4] = x;
        m[5] = am[5];
        SetClipVisible(clip, true);
        if (taken_count < 96) {
            taken[taken_count][0] = x;
            taken[taken_count][1] = am[5];
            ++taken_count;
        }
    }
}

void __fastcall Hook_CombatMenuShowExtra(void* menu, void* options, void* character) {
    ExtraSlotMenu* entry = g_extra_slot_hud_on ? FindExtraSlotMenu(menu, false) : nullptr;
    bool filled[kExtraSlotCount] = {};
    if (entry) {
        RenameExtraSlotOptions(entry, options, character, filled);
    }
    g_original_combat_menu_show(menu, options, character);
    if (entry) {
        for (int k = 0; k < kExtraSlotCount; ++k) {
            entry->filled[k] = filled[k];
        }
        PlaceExtraSlotButtons(entry);
    }
}

void ExtraSlotMenuTick(void* menu) {
    ExtraSlotMenu* entry = g_extra_slot_hud_on ? FindExtraSlotMenu(menu, false) : nullptr;
    if (!entry || CombatMenuClip(menu) != entry->root) {
        return;
    }
    for (int k = 0; k < kExtraSlotCount; ++k) {
        if (entry->clip[k] && !entry->filled[k] && ClipHasChild(entry->root, entry->clip[k])) {
            SetClipVisible(entry->clip[k], false);
        }
    }
}

bool InstallExtraSlotHook(std::uint32_t rva, const unsigned char* expected, SIZE_T size,
                          void* hook, void** original) {
    void* out = nullptr;
    if (!(PrologueMatches(g_game_base, rva, expected, size) ||
          IsMewjectorHookEntry(g_game_base, rva)) ||
        !g_install_hook(rva, 0, hook, &out, 30, kOwner) || !out || !IsExecutableAddress(out, 16)) {
        return false;
    }
    *original = out;
    return true;
}

template <typename Fn>
Fn ResolveExtraSlotCall(std::uint32_t rva, const unsigned char* expected, SIZE_T size) {
    return PrologueMatches(g_game_base, rva, expected, size) ||
                   IsMewjectorHookEntry(g_game_base, rva)
               ? reinterpret_cast<Fn>(g_game_base + rva)
               : nullptr;
}

void SetupExtraAbilitySlots(std::uintptr_t game_base) {
    BuildClassSlotRules();
    if (!game_base || !g_install_hook || !g_string_assign || !g_native_game_free) {
        Log(kOwner, "extra ability slots: game calls missing; off");
        return;
    }
    ExtraSlotCalls& c = g_extra_slot_calls;
    c.add_ability = ResolveExtraSlotCall<AddAbilityFn>(kAddAbilityRva, kExpectedAddAbilityPrologue,
                                                       sizeof(kExpectedAddAbilityPrologue));
    c.remove_ability = ResolveExtraSlotCall<RemoveAbilityFn>(
        kRemoveAbilityRva, kExpectedRemoveAbilityPrologue, sizeof(kExpectedRemoveAbilityPrologue));
    c.swap_listeners = ResolveExtraSlotCall<SwapListenersFn>(
        kSwapListenersRva, kExpectedSwapListenersPrologue, sizeof(kExpectedSwapListenersPrologue));
    c.list_reserve = ResolveExtraSlotCall<ListReserveFn>(
        kListReserveRva, kExpectedListReservePrologue, sizeof(kExpectedListReservePrologue));
    c.create_clip = ResolveExtraSlotCall<CreateClipFn>(kCreateClipRva, kExpectedCreateClipPrologue,
                                                       sizeof(kExpectedCreateClipPrologue));
    c.add_child = ResolveExtraSlotCall<AddChildFn>(kAddChildRva, kExpectedAddChildPrologue,
                                                   sizeof(kExpectedAddChildPrologue));
    c.add_button = ResolveExtraSlotCall<AddButtonFn>(kAddButtonRva, kExpectedAddButtonPrologue,
                                                     sizeof(kExpectedAddButtonPrologue));
    c.button_list_push = ResolveExtraSlotCall<ButtonListPushFn>(
        kButtonListPushRva, kExpectedButtonListPushPrologue, sizeof(kExpectedButtonListPushPrologue));
    c.button_map_index = ResolveExtraSlotCall<ButtonMapIndexFn>(
        kButtonMapIndexRva, kExpectedButtonMapIndexPrologue, sizeof(kExpectedButtonMapIndexPrologue));
    if (!c.add_ability || !c.remove_ability || !c.swap_listeners || !c.list_reserve) {
        Log(kOwner, "extra ability slots: ability call bytes did not match; off");
        return;
    }
    void* original = nullptr;
    if (!InstallExtraSlotHook(kCharacterCleanupRva, kExpectedCharacterCleanupPrologue,
                              sizeof(kExpectedCharacterCleanupPrologue),
                              reinterpret_cast<void*>(&Hook_CharacterCleanupExtra), &original)) {
        Log(kOwner, "extra ability slots: unit cleanup hook could not go in; off");
        return;
    }
    g_original_character_cleanup = reinterpret_cast<CharacterCleanupFn>(original);
    if (!InstallExtraSlotHook(kGetAbilitiesRva, kExpectedGetAbilitiesPrologue,
                              sizeof(kExpectedGetAbilitiesPrologue),
                              reinterpret_cast<void*>(&Hook_GetAbilities), &original)) {
        Log(kOwner, "extra ability slots: GetAbilities hook could not go in; off");
        return;
    }
    g_original_get_abilities = reinterpret_cast<GetAbilitiesFn>(original);
    const bool cat_ask = InstallExtraSlotHook(kBonusAskCatRva, kExpectedBonusAskPrologue,
                                              sizeof(kExpectedBonusAskPrologue),
                                              reinterpret_cast<void*>(&Hook_BonusAskCat), &original);
    if (cat_ask) {
        g_original_bonus_ask_cat = reinterpret_cast<BonusAskFn>(original);
    }
    const bool other_ask = InstallExtraSlotHook(kBonusAskOtherRva, kExpectedBonusAskPrologue,
                                                sizeof(kExpectedBonusAskPrologue),
                                                reinterpret_cast<void*>(&Hook_BonusAskOther), &original);
    if (other_ask) {
        g_original_bonus_ask_other = reinterpret_cast<BonusAskFn>(original);
    }
    if (!cat_ask || !other_ask) {
        Log(kOwner, "extra ability slots: bonus ask hooks could not go in; no second bonus slot");
    }
    if (!InstallExtraSlotHook(kCharacterRefreshAbilitiesRva, kExpectedCharacterRefreshAbilitiesPrologue,
                              sizeof(kExpectedCharacterRefreshAbilitiesPrologue),
                              reinterpret_cast<void*>(&Hook_RefreshAbilitiesExtra), &original)) {
        Log(kOwner, "extra ability slots: RefreshAbilities hook could not go in; off");
        return;
    }
    g_original_refresh_abilities_extra = reinterpret_cast<CharacterRefreshAbilitiesFn>(original);
    g_extra_slot_abilities_on = true;

    if (!c.create_clip || !c.add_child || !c.add_button || !c.button_list_push ||
        !c.button_map_index) {
        Log(kOwner, "extra ability slots: HUD call bytes did not match; no extra buttons");
    } else if (!InstallExtraSlotHook(kCombatMenuShowRva, kExpectedCombatMenuShowPrologue,
                                     sizeof(kExpectedCombatMenuShowPrologue),
                                     reinterpret_cast<void*>(&Hook_CombatMenuShowExtra), &original)) {
        Log(kOwner, "extra ability slots: CombatMenu::show hook could not go in; no extra buttons");
    } else {
        g_original_combat_menu_show = reinterpret_cast<CombatMenuShowFn>(original);
        if (InstallExtraSlotHook(kCombatMenuInitRva, kExpectedCombatMenuInitPrologue,
                                 sizeof(kExpectedCombatMenuInitPrologue),
                                 reinterpret_cast<void*>(&Hook_CombatMenuInitExtra), &original)) {
            g_original_combat_menu_init = reinterpret_cast<CombatMenuInitFn>(original);
            g_extra_slot_hud_on = true;
        } else {
            Log(kOwner, "extra ability slots: CombatMenu::init hook could not go in; no extra buttons");
        }
    }
    char text[160];
    wsprintfA(text, "extra ability slots: on (%d class_slot, %d grant_extra_spell, buttons %s, extra bonus %s)",
              g_class_slot_rule_count, g_grant_extra_spell_count, g_extra_slot_hud_on ? "on" : "off",
              cat_ask && other_ask ? "on" : "off");
    Log(kOwner, text);
}
