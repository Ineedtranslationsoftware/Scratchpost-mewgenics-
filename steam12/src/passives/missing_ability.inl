constexpr SIZE_T kCatDataSpellSlots = 0x810;
constexpr int kCatDataSpellCount = 4;
constexpr SIZE_T kCatDataSpellStride = 0x20;
constexpr SIZE_T kCatDataPassiveSlots = 0x910;
constexpr SIZE_T kCatDataPassiveStride = 0x28;
constexpr int kCatDataClassPassiveCount = 2;
constexpr int kCatDataPassiveSlotCount = 4;
constexpr SIZE_T kMissingMoveAbilityOffset = 0xD0;
constexpr SIZE_T kMissingAttackAbilityOffset = 0xD8;

constexpr std::uint32_t kUnitSetupRva = 0x101DD0;
constexpr unsigned char kExpectedUnitSetupPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x4C, 0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x48,
};
constexpr std::uint32_t kCreateAbilityRva = 0x7CA200;
constexpr unsigned char kExpectedCreateAbilityPrologue[] = {
    0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x48, 0x20, 0x4C, 0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x48,
};
constexpr std::uint32_t kCatInfoPanelRva = 0xE6930;
constexpr unsigned char kExpectedCatInfoPanelPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x4C, 0x89, 0x48, 0x20, 0x4C, 0x89, 0x40, 0x18, 0x48,
};
using CatInfoPanelFn = void(__fastcall*)(void* cat, std::uint64_t a2, std::uint64_t a3, void* a4);
using UnitSetupFn = void(__fastcall*)(void* character, void* name, void* cat, char keep_cat, unsigned int copy_cat);
using CreateAbilityFn = void*(__fastcall*)(void* database, void* character, void* name, void* ability);

bool g_missing_ability_on = false;
bool g_missing_ability_warn = true;
volatile LONG g_missing_ability_warned = 0;
CharacterFindAbilityFn g_original_find_ability = nullptr;
UnitSetupFn g_original_unit_setup = nullptr;
CatInfoPanelFn g_original_cat_info_panel = nullptr;
CreateAbilityFn g_original_create_ability = nullptr;

constexpr int kMissingAbilityLogged = 16;
char g_missing_ability_logged[kMissingAbilityLogged][kIdBufSize] = {};
int g_missing_ability_logged_next = 0;

void BuildMissingAbilityRules() {
    g_missing_ability_on = false;
    g_missing_ability_warn = true;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "missing_ability")) {
            g_missing_ability_on = true;
            g_missing_ability_warn = RuleArgBool(g_gimmick_rules[i].args, "warn", true);
        }
    }
}

bool MissingAbilityFirstLog(const char* id) {
    for (const auto& seen : g_missing_ability_logged) {
        if (seen[0] && TextEquals(seen, id)) {
            return false;
        }
    }
    lstrcpynA(g_missing_ability_logged[g_missing_ability_logged_next], id, kIdBufSize);
    g_missing_ability_logged_next = (g_missing_ability_logged_next + 1) % kMissingAbilityLogged;
    return true;
}

DWORD WINAPI MissingAbilityWarnThread(LPVOID text) {
    MessageBoxA(nullptr, static_cast<const char*>(text), "Missing spell",
                MB_OK | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
    return 0;
}

void MissingAbilityWarn(const char* text) {
    if (!g_missing_ability_warn || InterlockedExchange(&g_missing_ability_warned, 1) != 0) {
        return;
    }
    static char message[512];
    lstrcpynA(message, text, sizeof(message));
    HANDLE thread = CreateThread(nullptr, 0, &MissingAbilityWarnThread, message, 0, nullptr);
    if (thread) {
        CloseHandle(thread);
    }
}

int MissingAbilityState(const void* database, const char* id) {
    if (!id || !id[0]) {
        return -1;
    }
    if (!database) {
        const char* const* slot = g_game_base
                                      ? reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva)
                                      : nullptr;
        if (!slot || !IsReadableAddress(slot, sizeof(void*)) || !*slot) {
            return -1;
        }
        database = *slot;
    }
    const char* abilities = static_cast<const char*>(database) + kSpawnDatabaseAbilitiesOffset;
    if (!IsReadableAddress(abilities, kGonValueStride)) {
        return -1;
    }
    const void* node = GonFieldNode(abilities, id);
    if (!node || !IsReadableAddress(static_cast<const char*>(node) + 0xA8, sizeof(int))) {
        return -1;
    }
    return GonNodeType(node) != 0 ? 1 : 0;
}

int MissingPassiveState(const char* id) {
    const char* const* slot =
        g_game_base ? reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva) : nullptr;
    if (!id || !id[0] || !slot || !IsReadableAddress(slot, sizeof(void*)) || !*slot ||
        !IsReadableAddress(*slot + kSpawnDatabasePassivesOffset, kGonValueStride)) {
        return -1;
    }
    const void* node = GonFieldNode(*slot + kSpawnDatabasePassivesOffset, id);
    if (!node || !IsReadableAddress(static_cast<const char*>(node) + 0xA8, sizeof(int))) {
        return -1;
    }
    return GonNodeType(node) != 0 ? 1 : 0;
}

bool MissingPassivePick(const char* cls, const char* const* held, int held_count, char* out, SIZE_T capacity) {
    const char* const* slot =
        g_game_base ? reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva) : nullptr;
    if (!cls || !cls[0] || !slot || !IsReadableAddress(slot, sizeof(void*)) || !*slot || !g_gon_begin ||
        !g_gon_end) {
        return false;
    }
    const void* class_node = GonFieldNode(*slot + kSpawnDatabaseClassesOffset, cls);
    const void* list = GonNodeType(class_node) == 3 ? GonFieldNode(class_node, "passive_pool") : nullptr;
    if (GonNodeType(list) == 0) {
        return false;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || end <= begin || end - begin > kGonValueStride * 4096) {
        return false;
    }
    out[0] = 0;
    std::uint64_t eligible = 0;
    for (std::uintptr_t entry = begin; entry < end; entry += kGonValueStride) {
        GameString read;
        if (!ReadGonValueString(reinterpret_cast<const void*>(entry), &read)) {
            continue;
        }
        char id[kIdBufSize] = {};
        StdStringReadValue(&read, id, sizeof(id));
        if (g_game_string_destroy) {
            g_game_string_destroy(&read);
        }
        bool owned = !id[0] || MissingPassiveState(id) != 1;
        for (int i = 0; i < held_count && !owned; ++i) {
            owned = held[i] && TextEquals(held[i], id);
        }
        if (owned) {
            continue;
        }
        ++eligible;
        if (NextEvolveRandom() % eligible == 0) {
            lstrcpynA(out, id, static_cast<int>(capacity));
        }
    }
    return out[0] != 0;
}

void MissingAbilityFixCatPassives(char* cat) {
    if (!IsReadableAddress(cat + kCatDataPassiveSlots, kCatDataPassiveStride * kCatDataPassiveSlotCount)) {
        return;
    }
    char ids[kCatDataPassiveSlotCount][kIdBufSize] = {};
    for (int i = 0; i < kCatDataPassiveSlotCount; ++i) {
        StdStringReadValue(cat + kCatDataPassiveSlots + i * kCatDataPassiveStride, ids[i], kIdBufSize);
    }
    char cls[kIdBufSize] = {};
    StdStringReadValue(cat + kCatDataClassStringOffset, cls, sizeof(cls));
    for (int i = 0; i < kCatDataPassiveSlotCount; ++i) {
        if (EmptySpellSlot(ids[i]) || MissingPassiveState(ids[i]) != 0) {
            continue;
        }
        char* slot = cat + kCatDataPassiveSlots + i * kCatDataPassiveStride;
        const bool disorder = i >= kCatDataClassPassiveCount;
        char pick[kIdBufSize] = {};
        if (!disorder) {
            const char* held[kCatDataPassiveSlotCount] = {};
            int held_count = 0;
            for (int k = 0; k < kCatDataPassiveSlotCount; ++k) {
                if (k != i && !EmptySpellSlot(ids[k])) {
                    held[held_count++] = ids[k];
                }
            }
            if (!MissingPassivePick(cls, held, held_count, pick, sizeof(pick)) &&
                !MissingPassivePick("Colorless", held, held_count, pick, sizeof(pick))) {
                pick[0] = 0;
            }
        }
        char text[384];
        char box[384];
        if (pick[0]) {
            g_string_assign(slot, pick, StringLength(pick));
            wsprintfA(text, "missing_ability: passive %s (class %s) is gone, the cat got %s instead", ids[i],
                      cls[0] ? cls : "?", pick);
            wsprintfA(box,
                      "A passive in this save doesn't exist any more: %s\n\nThe cat now has %s instead.\n\n"
                      "Further fixes this session only go to the log.",
                      ids[i], pick);
            lstrcpynA(ids[i], pick, kIdBufSize);
        } else {
            g_string_assign(slot, "None", 4);
            *reinterpret_cast<int*>(slot + 0x20) = 1;
            wsprintfA(text, "missing_ability: %s %s is gone, the slot is empty now", disorder ? "disorder" : "passive",
                      ids[i]);
            wsprintfA(box,
                      "A %s in this save doesn't exist any more: %s\n\nThe cat doesn't have it any more.\n\n"
                      "Further fixes this session only go to the log.",
                      disorder ? "disorder" : "passive", ids[i]);
            ids[i][0] = 0;
        }
        Log(kOwner, text);
        MissingAbilityWarn(box);
    }
}

void MissingAbilityFixCatData(char* cat) {
    if (!g_missing_ability_on || !g_setting_missing_ability_guard || !cat || !g_string_assign ||
        !IsReadableAddress(cat + kCatDataSpellSlots, kCatDataSpellStride * kCatDataSpellCount) ||
        !IsReadableAddress(cat + kCatDataClassStringOffset, 0x20)) {
        return;
    }
    MissingAbilityFixCatPassives(cat);
    char ids[kCatDataSpellCount][kIdBufSize] = {};
    for (int i = 0; i < kCatDataSpellCount; ++i) {
        StdStringReadValue(cat + kCatDataSpellSlots + i * kCatDataSpellStride, ids[i], kIdBufSize);
    }
    for (int i = 0; i < kCatDataSpellCount; ++i) {
        if (EmptySpellSlot(ids[i]) || MissingAbilityState(nullptr, ids[i]) != 0) {
            continue;
        }
        char cls[kIdBufSize] = {};
        StdStringReadValue(cat + kCatDataClassStringOffset, cls, sizeof(cls));
        const char* held[kCatDataSpellCount] = {};
        int held_count = 0;
        for (int k = 0; k < kCatDataSpellCount; ++k) {
            if (k != i && !EmptySpellSlot(ids[k])) {
                held[held_count++] = ids[k];
            }
        }
        char pick[kIdBufSize] = {};
        bool picked = false;
        for (int tries = 0; tries < 8 && !picked; ++tries) {
            const char* pool = tries < 4 && cls[0] ? cls : "Colorless";
            picked = PickEvolveSpell(pool, held, held_count, pick, sizeof(pick)) &&
                     MissingAbilityState(nullptr, pick) == 1;
        }
        char text[384];
        if (!picked) {
            wsprintfA(text, "missing_ability: %s (slot %d, class %s) is gone and no spell could replace it",
                      ids[i], i + 1, cls[0] ? cls : "?");
            if (MissingAbilityFirstLog(ids[i])) Log(kOwner, text);
            continue;
        }
        const SIZE_T old_len = StringLength(ids[i]);
        if (old_len > 1 && ids[i][old_len - 1] == '2') {
            char upgraded[kIdBufSize] = {};
            wsprintfA(upgraded, "%s2", pick);
            if (MissingAbilityState(nullptr, upgraded) == 1) {
                lstrcpynA(pick, upgraded, sizeof(pick));
            }
        }
        g_string_assign(cat + kCatDataSpellSlots + i * kCatDataSpellStride, pick, StringLength(pick));
        wsprintfA(text, "missing_ability: %s (slot %d, class %s) is gone, the cat got %s instead",
                  ids[i], i + 1, cls[0] ? cls : "?", pick);
        Log(kOwner, text);
        char box[384];
        wsprintfA(box,
                  "A spell in this save doesn't exist any more: %s\n\nThe cat's slot %d now holds %s instead.\n\n"
                  "Further fixes this session only go to the log.",
                  ids[i], i + 1, pick);
        MissingAbilityWarn(box);
        lstrcpynA(ids[i], pick, kIdBufSize);
    }
}

void MissingAbilityFixCat(void* character) {
    if (!g_missing_ability_on || !character ||
        !IsReadableAddress(static_cast<const char*>(character) + kTacticsObjectCatDataOffset, sizeof(void*))) {
        return;
    }
    MissingAbilityFixCatData(*reinterpret_cast<char* const*>(static_cast<const char*>(character) +
                                                              kTacticsObjectCatDataOffset));
}

void __fastcall Hook_MissingCatInfo(void* cat, std::uint64_t a2, std::uint64_t a3, void* a4) {
    MissingAbilityFixCatData(static_cast<char*>(cat));
    g_original_cat_info_panel(cat, a2, a3, a4);
}

void LardUnitSetup(void* name, const void* cat);
void __fastcall Hook_MissingUnitSetup(void* character, void* name, void* cat, char keep_cat, unsigned int copy_cat) {
    MissingAbilityFixCatData(static_cast<char*>(cat));
    LardUnitSetup(name, cat);
    g_original_unit_setup(character, name, cat, keep_cat, copy_cat);
}

void* __fastcall Hook_CreateAbility(void* database, void* character, void* name, void* ability) {
    if (g_missing_ability_on && name && g_string_assign && IsReadableAddress(name, 0x20)) {
        char id[kIdBufSize] = {};
        StdStringReadValue(name, id, sizeof(id));
        if (!EmptySpellSlot(id) && !(id[0] == 'R' && MemoryEquals(id, "RandomFrom", 10)) &&
            MissingAbilityState(database, id) == 0) {
            if (MissingAbilityFirstLog(id)) {
                char text[256];
                wsprintfA(text, "missing_ability: %s doesn't exist; made as an empty slot (None) instead", id);
                Log(kOwner, text);
                char box[384];
                wsprintfA(box,
                          "A spell that doesn't exist any more was asked for: %s\n\nIt's left as an empty slot "
                          "instead of crashing.\n\nFurther fixes this session only go to the log.",
                          id);
                MissingAbilityWarn(box);
            }
            g_string_assign(name, "None", 4);
        }
    }
    return g_original_create_ability(database, character, name, ability);
}

bool MissingAbilityNameIs(const char* name, const char* word) {
    return TextEquals(name, word);
}

bool MissingAbilitySpecialName(void* character, const char* name) {
    if (MissingAbilityNameIs(name, "none") || MissingAbilityNameIs(name, "move") ||
        MissingAbilityNameIs(name, "attack") || MissingAbilityNameIs(name, "bonus")) {
        return true;
    }
    if (name[0] == 's' && name[1] == 'p' && name[2] == 'e' && name[3] == 'l' && name[4] == 'l' && name[5]) {
        int index = 0;
        for (const char* c = name + 5; *c; ++c) {
            if (*c < '0' || *c > '9' || index > 1000) {
                return false;
            }
            index = index * 10 + (*c - '0');
        }
        int count = 0;
        return ReadAt(character, kCharacterSpellCountOffset, &count) && index < count;
    }
    return false;
}

void* __fastcall Hook_CharacterFindAbility(void* character, const void* id_string, bool allow_missing) {
    CharacterFindAbilityFn original = g_original_find_ability;
    if (!original) {
        return nullptr;
    }
    void* found = original(character, id_string, true);
    if (found || allow_missing || !character || !id_string) {
        return found;
    }
    char name[kIdBufSize] = {};
    StdStringReadValue(id_string, name, sizeof(name));
    if (MissingAbilitySpecialName(character, name)) {
        return found;
    }
    void* fallback = nullptr;
    const char* base = static_cast<const char*>(character);
    if (IsReadableAddress(base + kMissingMoveAbilityOffset, 2 * sizeof(void*))) {
        fallback = *reinterpret_cast<void* const*>(base + kMissingAttackAbilityOffset);
        if (!fallback) {
            fallback = *reinterpret_cast<void* const*>(base + kMissingMoveAbilityOffset);
        }
    }
    if (!fallback) {
        return original(character, id_string, false);
    }
    if (MissingAbilityFirstLog(name)) {
        char text[256];
        wsprintfA(text, "missing_ability: a unit asked for %s, which it doesn't have; it got its basic attack instead",
                  name);
        Log(kOwner, text);
        char box[384];
        wsprintfA(box,
                  "A unit asked for a spell it doesn't have: %s\n\nIt uses its basic attack instead of crashing.\n\n"
                  "Further fixes this session only go to the log.",
                  name);
        MissingAbilityWarn(box);
    }
    return fallback;
}

bool InstallMissingAbilityPiece(const MewjectorApi& api, std::uintptr_t game_base, std::uint32_t rva,
                                const unsigned char* prologue, SIZE_T size, void* hook, void** original,
                                const char* what) {
    if (!PrologueMatches(game_base, rva, prologue, size) && !IsMewjectorHookEntry(game_base, rva)) {
        char text[128];
        wsprintfA(text, "missing_ability: %s bytes did not match; that part is off", what);
        Log(kOwner, text);
        return false;
    }
    void* found = nullptr;
    if (!api.install_hook(rva, 0, hook, &found, 30, kOwner) || !found || !IsExecutableAddress(found, 16)) {
        char text[128];
        wsprintfA(text, "missing_ability: %s hook could not go in; that part is off", what);
        Log(kOwner, text);
        return false;
    }
    *original = found;
    return true;
}

void InstallMissingAbilityHook(const MewjectorApi& api, std::uintptr_t game_base) {
    if (!g_missing_ability_on) {
        return;
    }
    void* original_setup = nullptr;
    if (InstallMissingAbilityPiece(api, game_base, kUnitSetupRva, kExpectedUnitSetupPrologue,
                                   sizeof(kExpectedUnitSetupPrologue), reinterpret_cast<void*>(&Hook_MissingUnitSetup),
                                   &original_setup, "unit setup")) {
        g_original_unit_setup = reinterpret_cast<UnitSetupFn>(original_setup);
    }
    void* original_info = nullptr;
    if (InstallMissingAbilityPiece(api, game_base, kCatInfoPanelRva, kExpectedCatInfoPanelPrologue,
                                   sizeof(kExpectedCatInfoPanelPrologue), reinterpret_cast<void*>(&Hook_MissingCatInfo),
                                   &original_info, "cat info panel")) {
        g_original_cat_info_panel = reinterpret_cast<CatInfoPanelFn>(original_info);
    }
    void* original_create = nullptr;
    if (InstallMissingAbilityPiece(api, game_base, kCreateAbilityRva, kExpectedCreateAbilityPrologue,
                                   sizeof(kExpectedCreateAbilityPrologue), reinterpret_cast<void*>(&Hook_CreateAbility),
                                   &original_create, "CreateAbility")) {
        g_original_create_ability = reinterpret_cast<CreateAbilityFn>(original_create);
    }
    if (!PrologueMatches(game_base, kCharacterFindAbilityRva, kExpectedCharacterFindAbilityPrologue,
                         sizeof(kExpectedCharacterFindAbilityPrologue)) &&
        !IsMewjectorHookEntry(game_base, kCharacterFindAbilityRva)) {
        Log(kOwner, "missing_ability: FindAbility bytes did not match; only cat slots are fixed");
        return;
    }
    void* original = nullptr;
    if (!api.install_hook(kCharacterFindAbilityRva, 0, reinterpret_cast<void*>(&Hook_CharacterFindAbility),
                          &original, 30, kOwner) ||
        !original || !IsExecutableAddress(original, 16)) {
        Log(kOwner, "missing_ability: FindAbility hook could not go in; only cat slots are fixed");
        return;
    }
    g_original_find_ability = reinterpret_cast<CharacterFindAbilityFn>(original);
    Log(kOwner, "installed missing_ability (FindAbility falls back instead of failing)");
}
