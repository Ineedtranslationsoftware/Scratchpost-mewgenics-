struct TaintedTwoOwner {
    void* character;
    int level;
};

constexpr int kMaxTaintedTwoOwners = 128;
TaintedTwoOwner g_tainted_two_owners[kMaxTaintedTwoOwners]{};

constexpr int kMaxKillRegainRules = 4;

char g_kill_regain_ally_name[kMaxKillRegainRules][kIdBufSize] = {};
int g_kill_regain_count = 0;

bool CharacterHasGonPart(void* character, const char* id, int* level_out);
bool CatDataHasGonPart(const void* cat_data, const char* id, int* level_out);

bool FindPassiveInCatData(const void* cat_data, const char* passive_id,
                          int* level_out) {
    if (!cat_data || !passive_id || !IsReadableAddress(cat_data, 0xC30)) {
        return false;
    }
    if (passive_id[0] == '@') {
        return CatDataHasGonPart(cat_data, passive_id, level_out);
    }

    for (int offset = 0; offset <= 0xC10; offset += 8) {
        const auto* entry = static_cast<const char*>(cat_data) + offset;
        if (!StdStringEquals(entry, passive_id)) {
            continue;
        }
        int level = 1;
        const int passive_offset = offset - kPassiveArrayOffset;
        const bool is_passive_slot =
            passive_offset >= 0 && passive_offset < kInheritedSlots * kPassiveArrayStride &&
            passive_offset % kPassiveArrayStride == 0;
        if (is_passive_slot && IsReadableAddress(entry + 0x20, sizeof(int))) {
            const int candidate = *reinterpret_cast<const int*>(entry + 0x20);
            if (candidate >= 2) {
                level = 2;
            }
        }
        if (level_out) {
            *level_out = level;
        }
        return true;
    }
    return false;
}

bool FindPassiveBinding(const void* owner, const char* passive_id,
                        int* level_out) {
    if (!owner || !IsReadableAddress(static_cast<const char*>(owner) + 0x420,
                                     sizeof(void*) * 2) || !passive_id) {
        return false;
    }

    const auto* vector = static_cast<const char*>(owner) + 0x420;
    const auto* begin = *reinterpret_cast<const char* const*>(vector);
    const auto* end = *reinterpret_cast<const char* const*>(vector + 8);
    if (!begin || !end) {
        return false;
    }
    const std::uintptr_t begin_value = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t end_value = reinterpret_cast<std::uintptr_t>(end);
    if (end_value < begin_value || end_value - begin_value > 0x1000 ||
        (end_value - begin_value) % 0x30 != 0 ||
        !IsReadableAddress(begin, static_cast<SIZE_T>(end_value - begin_value))) {
        return false;
    }

    const SIZE_T count = static_cast<SIZE_T>(end_value - begin_value) / 0x30;
    for (SIZE_T index = 0; index < count; ++index) {
        const auto* record = begin + index * 0x30;
        const void* binding = *reinterpret_cast<const void* const*>(record);
        if (!binding || !StdStringEquals(binding, passive_id)) {
            continue;
        }
        int level = 1;
        if (IsReadableAddress(static_cast<const char*>(binding) + 0x20,
                              sizeof(int))) {
            const int candidate = *reinterpret_cast<const int*>(
                static_cast<const char*>(binding) + 0x20);
            if (candidate >= 2) {
                level = 2;
            }
        }
        if (level_out) {
            *level_out = level;
        }
        return true;
    }
    return false;
}

volatile LONG g_passive_cache_generation = 1;
struct PassiveCacheEntry {
    void* character;
    unsigned hash;
    LONG generation;
    int level;
    bool result;
};
constexpr int kPassiveCacheSize = 512;
PassiveCacheEntry g_passive_cache[kPassiveCacheSize] = {};

bool CharacterHasPassiveUncached(void* character, const char* passive_id,
                                 int* level_out) {
    if (!character) {
        return false;
    }
    if (passive_id && passive_id[0] == '@') {
        return CharacterHasGonPart(character, passive_id, level_out);
    }
    if (TextEquals(passive_id, "TaintedTwo")) {
        for (int i = 0; i < kMaxTaintedTwoOwners; ++i) {
            if (g_tainted_two_owners[i].character == character) {
                if (level_out) {
                    *level_out = g_tainted_two_owners[i].level;
                }
                return true;
            }
        }
    }

    if (FindPassiveBinding(character, passive_id, level_out)) {
        return true;
    }

    if (IsReadableAddress(static_cast<const char*>(character) +
                              kTacticsObjectCatDataOffset,
                          sizeof(void*))) {
        const void* direct_cat_data = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
        if (FindPassiveBinding(direct_cat_data, passive_id, level_out)) {
            return true;
        }
        if (FindPassiveInCatData(direct_cat_data, passive_id, level_out)) {
            return true;
        }
    }

    if (!IsReadableAddress(static_cast<const char*>(character) +
                                kCharacterTacticsContainerOffset,
                            sizeof(void*))) {
        return false;
    }
    const void* tactics_container = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(character) + kCharacterTacticsContainerOffset);
    if (!tactics_container ||
        !IsReadableAddress(static_cast<const char*>(tactics_container) +
                               kCharacterTacticsObjectOffset,
                           sizeof(void*))) {
        return false;
    }
    const void* tactics_object = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(tactics_container) +
        kCharacterTacticsObjectOffset);
    if (FindPassiveBinding(tactics_container, passive_id, level_out) ||
        FindPassiveBinding(tactics_object, passive_id, level_out)) {
        return true;
    }
    if (!tactics_object ||
        !IsReadableAddress(static_cast<const char*>(tactics_object) +
                               kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return false;
    }
    const void* cat_data = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(tactics_object) + kTacticsObjectCatDataOffset);
    if (FindPassiveInCatData(cat_data, passive_id, level_out)) {
        return true;
    }
    return false;
}

bool CharacterHasPassive(void* character, const char* passive_id,
                         int* level_out) {
    if (!character || !passive_id) {
        return false;
    }
    if (passive_id[0] == '@') {
        return CharacterHasGonPart(character, passive_id, level_out);
    }
    unsigned hash = 2166136261u;
    for (const char* c = passive_id; *c; ++c) {
        hash = (hash ^ static_cast<unsigned char>(*c)) * 16777619u;
    }
    const unsigned slot =
        (static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(character) >> 4) *
             2654435761u ^
         hash) %
        kPassiveCacheSize;
    PassiveCacheEntry& entry = g_passive_cache[slot];
    const LONG generation = g_passive_cache_generation;
    if (entry.character == character && entry.hash == hash &&
        entry.generation == generation) {
        if (entry.result && level_out) {
            *level_out = entry.level;
        }
        return entry.result;
    }
    ProfileScope profile_scope(kProfPassiveLookup);
    int level = 1;
    const bool result =
        CharacterHasPassiveUncached(character, passive_id, &level);
    entry.character = character;
    entry.hash = hash;
    entry.generation = generation;
    entry.level = level;
    entry.result = result;
    if (result && level_out) {
        *level_out = level;
    }
    return result;
}

namespace REAT { bool HasPassiveRule(void* character, const char* field, int* level_out); }
bool CharacterHasRulePassive(void* character, const char* rule_type,
                             int* level_out = nullptr) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, rule_type) &&
            CharacterHasPassive(character, g_gimmick_rules[i].passive,
                                level_out)) {
            return true;
        }
    }
    return REAT::HasPassiveRule(character, rule_type, level_out);
}

bool FindRulePassiveInCatData(const void* cat_data, const char* rule_type,
                              int* level_out) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, rule_type) &&
            FindPassiveInCatData(cat_data, g_gimmick_rules[i].passive,
                                 level_out)) {
            return true;
        }
    }
    return false;
}

bool PassiveOnBoard(void* reference_character, const char* passive_id,
                    int min_level) {
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(reference_character, &width, &height) ||
        width <= 0 || width > 64 || height <= 0 || height > 64) {
        return false;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const BoardPosition position = {x, y};
            void* other = FindCharacterAtPosition(reference_character, position);
            int level = 0;
            if (other && CharacterHasPassive(other, passive_id, &level) &&
                level >= min_level) {
                return true;
            }
        }
    }
    return false;
}

volatile LONG g_logged_ally_name = 0;
bool CharacterMatchesAllyName(void* character) {
    for (int i = 0; i < g_kill_regain_count; ++i) {
        if (g_kill_regain_ally_name[i][0] &&
            StdStringEquals(static_cast<const char*>(character) + 0x248,
                            g_kill_regain_ally_name[i])) {
            LogOnce(&g_logged_ally_name, kOwner,
                    "kill_regain: a unit matched also_ally_name");
            return true;
        }
    }
    return false;
}

volatile LONG g_string_dump_logs = 0;
void DumpUnitStrings(void* character) {
    if (!g_log || InterlockedIncrement(&g_string_dump_logs) > 3) {
        return;
    }
    void* tactics = FindCharacterTacticsObject(character);
    for (int pass = 0; pass < 2; ++pass) {
        const char* base = static_cast<const char*>(pass == 0 ? character : tactics);
        const int limit = pass == 0 ? 0x1000 : 0x400;
        if (!base) {
            continue;
        }
        for (int offset = 0; offset < limit; offset += 8) {
            const char* at = base + offset;
            char value[64];
            if (!IsReadableAddress(at, 0x20) ||
                !StdStringReadValue(at, value, sizeof(value))) {
                continue;
            }
            SIZE_T length = 0;
            bool printable = true;
            while (value[length]) {
                if (value[length] < 32 || value[length] > 126) {
                    printable = false;
                    break;
                }
                ++length;
            }
            if (!printable || length < 3) {
                continue;
            }
            char text[160];
            wsprintfA(text, "unit string dump: %s +0x%x = %s",
                      pass == 0 ? "character" : "tactics", offset, value);
            Log(kOwner, text);
        }
    }
}

bool CharacterHasCatData(void* character) {
    void* tactics = FindCharacterTacticsObject(character);
    if (!tactics ||
        !IsReadableAddress(static_cast<const char*>(tactics) +
                               kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return false;
    }
    return *reinterpret_cast<void* const*>(static_cast<const char*>(tactics) +
                                           kTacticsObjectCatDataOffset) !=
           nullptr;
}

void* FindPassiveHolderOnBoard(void* reference_character,
                               const char* passive_id, int min_level) {
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(reference_character, &width, &height) ||
        width <= 0 || width > 64 || height <= 0 || height > 64) {
        return nullptr;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const BoardPosition position = {x, y};
            void* other = FindCharacterAtPosition(reference_character, position);
            int level = 0;
            if (other && CharacterHasPassive(other, passive_id, &level) &&
                level >= min_level) {
                return other;
            }
        }
    }
    return nullptr;
}

bool OwnerHasId(void* owner, const char* id) {
    if (!owner || !id || !id[0]) {
        return false;
    }
    if (CharacterHasPassive(owner, id, nullptr)) {
        return true;
    }
    if (!g_character_find_ability) {
        return false;
    }
    GameString text;
    if (!InitGameString(&text, id)) {
        return false;
    }
    void* ability = g_character_find_ability(owner, &text, true);
    FreeGameString(&text);
    return ability != nullptr;
}

int PassiveOnBoardLevel(void* reference_character, const char* passive_id) {
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(reference_character, &width, &height) ||
        width <= 0 || width > 64 || height <= 0 || height > 64) {
        return 0;
    }
    int best = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const BoardPosition position = {x, y};
            void* other = FindCharacterAtPosition(reference_character, position);
            int level = 0;
            if (other && CharacterHasPassive(other, passive_id, &level) &&
                level > best) {
                best = level;
            }
        }
    }
    return best;
}
