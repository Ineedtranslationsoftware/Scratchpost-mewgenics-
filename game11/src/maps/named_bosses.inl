constexpr std::uint32_t kSelectBossLevelRva = 0x395930;
constexpr unsigned char kExpectedSelectBossLevelPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x4C,
    0x89, 0x48, 0x20, 0x48, 0x89, 0x50, 0x10, 0x48,
};
constexpr int kMapScreenGonOffset = 0xB8;
constexpr int kBossTableChildrenBegin = 0x38;
constexpr int kBossTableChildrenEnd = 0x40;
constexpr int kBossTableChildStride = 0xB0;
constexpr int kBossTableKeyOffset = 0x88;
constexpr int kMaxBossEntries = 32;
using SelectBossLevelFn = void*(__fastcall*)(void* map_screen, void* out, int node_type, void* name);
SelectBossLevelFn g_original_select_boss_level = nullptr;
std::uint64_t g_named_boss_random = 0;
volatile LONG g_named_boss_logs = 0;

std::uint64_t NextNamedBossRandom() {
    if (!g_named_boss_random) {
        g_named_boss_random = (GetTickCount64() * 0x9E3779B97F4A7C15ULL) | 1;
    }
    g_named_boss_random ^= g_named_boss_random << 13;
    g_named_boss_random ^= g_named_boss_random >> 7;
    g_named_boss_random ^= g_named_boss_random << 17;
    return g_named_boss_random;
}

void* SelectFromNamedPool(void* map_screen, void* out, int node_type, const char* pool) {
    char names[kMaxBossEntries][kIdBufSize];
    char all_names[kMaxBossEntries][kIdBufSize];
    int count = 0;
    int all_count = 0;
    int length = 0;
    char buf[kIdBufSize] = {};
    for (const char* c = pool;; ++c) {
        if (*c == '|' || *c == 0) {
            if (length > 0 && all_count < kMaxBossEntries) {
                buf[length] = 0;
                lstrcpynA(all_names[all_count++], buf, kIdBufSize);
                if ((g_setting_own_bosses_only || IsBossUnlockedInSave(buf)) && count < kMaxBossEntries) {
                    lstrcpynA(names[count++], buf, kIdBufSize);
                }
            }
            length = 0;
            if (*c == 0) {
                break;
            }
        } else if (*c != ' ' && length < kIdBufSize - 1) {
            buf[length++] = *c;
        }
    }
    if (count == 0 && all_count == 0) {
        return nullptr;
    }
    const char* pick = count > 0
                           ? names[NextNamedBossRandom() % static_cast<std::uint64_t>(count)]
                           : all_names[NextNamedBossRandom() % static_cast<std::uint64_t>(all_count)];
    GameString pick_name;
    if (!InitGameString(&pick_name, pick)) {
        return nullptr;
    }
    void* result = g_original_select_boss_level(map_screen, out, node_type, &pick_name);
    FreeGameString(&pick_name);
    if (g_log && InterlockedIncrement(&g_named_boss_logs) <= 10) {
        char text[160];
        wsprintfA(text, "boss_named_only: %s pool pick %s", node_type == 7 ? "miniboss" : "boss", pick);
        Log(kOwner, text);
    }
    return result;
}

bool BossEntryNamedOnly(const char* key) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "boss_named_only") &&
            TextEquals(g_gimmick_rules[i].passive, key)) {
            return true;
        }
    }
    return false;
}

bool TextStartsWith(const char* text, const char* start) {
    if (!text || !start || !start[0]) {
        return false;
    }
    for (; *start; ++text, ++start) {
        if (*text != *start) {
            return false;
        }
    }
    return true;
}

bool OwnBossRule(const char* type, const char* text, bool prefix) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, type) &&
            (prefix ? TextStartsWith(text, rule.passive) : TextEquals(text, rule.passive))) {
            return true;
        }
    }
    return false;
}

int ReadBossTableKeys(void* map_screen, int node_type, char (*keys)[kIdBufSize]) {
    const void* map_gon = static_cast<char*>(map_screen) + kMapScreenGonOffset;
    void* table = GonFieldNode(map_gon, node_type == 7 ? "minibosses" : "bosses");
    const char* base = static_cast<const char*>(table);
    if (GonNodeType(table) != 3 || !IsReadableAddress(base + kBossTableChildrenBegin, 2 * sizeof(void*))) {
        return -1;
    }
    const char* begin = *reinterpret_cast<const char* const*>(base + kBossTableChildrenBegin);
    const char* end = *reinterpret_cast<const char* const*>(base + kBossTableChildrenEnd);
    if (!begin || end < begin) {
        return -1;
    }
    int n = 0;
    const int count = static_cast<int>((end - begin) / kBossTableChildStride);
    for (int i = 0; i < count && n < kMaxBossEntries; ++i) {
        const char* child = begin + i * kBossTableChildStride;
        if (IsReadableAddress(child + kBossTableKeyOffset, 32) &&
            StdStringReadValue(child + kBossTableKeyOffset, keys[n], kIdBufSize) && keys[n][0]) {
            ++n;
        }
    }
    return n;
}

void* SelectOwnBoss(void* map_screen, void* out, int node_type, void* name) {
    static char keys[kMaxBossEntries][kIdBufSize];
    const int count = ReadBossTableKeys(map_screen, node_type, keys);
    char named[192] = {};
    const char* name_bytes = static_cast<const char*>(name);
    if (*reinterpret_cast<const std::uint64_t*>(name_bytes + 0x10) != 0) {
        StdStringReadValue(name_bytes, named, sizeof(named));
    }
    const char* own[kMaxBossEntries];
    const char* flag_only = nullptr;
    int n = 0;
    for (int i = 0; i < count; ++i) {
        if (!OwnBossRule("own_boss_prefix", keys[i], true)) {
            continue;
        }
        if (named[0] && TextEquals(named, keys[i])) {
            return nullptr;
        }
        if (OwnBossRule("own_boss_flag_only", keys[i], false)) {
            flag_only = keys[i];
        } else {
            own[n++] = keys[i];
        }
    }
    if (n == 0) {
        if (flag_only) {
            char text[192];
            wsprintfA(text, "only_reabandoned_bosses: %s node %s kept, %s only comes with its map flag",
                      node_type == 7 ? "miniboss" : "boss", named[0] ? named : "(random)", flag_only);
            Log(kOwner, text);
        }
        return nullptr;
    }
    const char* pick = own[NextNamedBossRandom() % static_cast<std::uint64_t>(n)];
    GameString pick_name;
    if (!InitGameString(&pick_name, pick)) {
        return nullptr;
    }
    void* result = g_original_select_boss_level(map_screen, out, node_type, &pick_name);
    FreeGameString(&pick_name);
    char text[192];
    wsprintfA(text, "only_reabandoned_bosses: %s node %s -> %s", node_type == 7 ? "miniboss" : "boss",
              named[0] ? named : "(random)", pick);
    Log(kOwner, text);
    return result;
}

void* __fastcall Hook_SelectBossLevel(void* map_screen, void* out, int node_type, void* name) {
    SelectBossLevelFn original = g_original_select_boss_level;
    if (!original) {
        return out;
    }
    char* name_bytes = static_cast<char*>(name);
    if (!map_screen || !name || !IsReadableAddress(name_bytes + 0x10, sizeof(std::uint64_t))) {
        return original(map_screen, out, node_type, name);
    }
    CheckPostCreatorRetroactiveUnlock();
    if (g_setting_own_bosses_only) {
        if (void* own = SelectOwnBoss(map_screen, out, node_type, name)) {
            return own;
        }
    }
    if (*reinterpret_cast<const std::uint64_t*>(name_bytes + 0x10) != 0) {
        char pool[192] = {};
        bool listed = false;
        if (StdStringReadValue(name_bytes, pool, sizeof(pool))) {
            for (const char* c = pool; *c && !listed; ++c) {
                listed = *c == '|';
            }
        }
        void* picked = listed ? SelectFromNamedPool(map_screen, out, node_type, pool) : nullptr;
        return picked ? picked : original(map_screen, out, node_type, name);
    }
    const void* map_gon = static_cast<char*>(map_screen) + kMapScreenGonOffset;
    void* table = GonFieldNode(map_gon, node_type == 7 ? "minibosses" : "bosses");
    const char* base = static_cast<const char*>(table);
    if (GonNodeType(table) != 3 ||
        !IsReadableAddress(base + kBossTableChildrenBegin, 2 * sizeof(void*))) {
        return original(map_screen, out, node_type, name);
    }
    const char* begin = *reinterpret_cast<const char* const*>(base + kBossTableChildrenBegin);
    const char* end = *reinterpret_cast<const char* const*>(base + kBossTableChildrenEnd);
    if (!begin || end < begin) {
        return original(map_screen, out, node_type, name);
    }
    static char keys[kMaxBossEntries][kIdBufSize];
    int eligible = 0;
    bool skipped = false;
    const int count = static_cast<int>((end - begin) / kBossTableChildStride);
    for (int i = 0; i < count && i < kMaxBossEntries; ++i) {
        const char* child = begin + i * kBossTableChildStride;
        char key[kIdBufSize] = {};
        if (!IsReadableAddress(child + kBossTableKeyOffset, 32) ||
            !StdStringReadValue(child + kBossTableKeyOffset, key, sizeof(key)) || !key[0]) {
            continue;
        }
        if (BossEntryNamedOnly(key) || !IsBossUnlockedInSave(key) || (!g_setting_custom_bosses && OwnBossRule("own_boss_prefix", key, true))) {
            skipped = true;
        } else {
            lstrcpynA(keys[eligible++], key, kIdBufSize);
        }
    }
    if (!skipped || eligible == 0) {
        return original(map_screen, out, node_type, name);
    }
    const char* pick = keys[NextNamedBossRandom() % static_cast<std::uint64_t>(eligible)];
    GameString pick_name;
    if (!InitGameString(&pick_name, pick)) {
        return original(map_screen, out, node_type, name);
    }
    void* result = original(map_screen, out, node_type, &pick_name);
    FreeGameString(&pick_name);
    if (g_log && InterlockedIncrement(&g_named_boss_logs) <= 10) {
        char text[160];
        wsprintfA(text, "boss_named_only: random %s pick kept to %s", node_type == 7 ? "miniboss" : "boss", pick);
        Log(kOwner, text);
    }
    return result;
}

bool ReadGonText(const void* value, char* out, SIZE_T capacity);
constexpr std::uint32_t kGenerateMapRva = 0x21CA60;
constexpr unsigned char kExpectedGenerateMapPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
};
using GenerateMapFn = void(__fastcall*)(void* map_screen);
GenerateMapFn g_original_generate_map = nullptr;

void SwapGonNodes(char* a, char* b) {
    unsigned char tmp[kBossTableChildStride];
    MemoryCopyBytes(tmp, a, kBossTableChildStride);
    MemoryCopyBytes(a, b, kBossTableChildStride);
    MemoryCopyBytes(b, tmp, kBossTableChildStride);
}

void __fastcall Hook_GenerateMap(void* map_screen) {
    GenerateMapFn original = g_original_generate_map;
    if (!original) {
        return;
    }
    CheckPostCreatorRetroactiveUnlock();
    char** end_slot = nullptr;
    char* begin = nullptr;
    char* end0 = nullptr;
    int swap_a = -1;
    int swap_b = -1;
    if (map_screen) {
        const void* map_gon = static_cast<char*>(map_screen) + kMapScreenGonOffset;
        void* flags = GonFieldNode(map_gon, "random_generation_flags");
        void* list = GonNodeType(flags) ? GonFieldNode(flags, "choose_one") : nullptr;
        const int type = GonNodeType(list);
        char* base = static_cast<char*>(list);
        if ((type == 3 || type == 4) && IsReadableAddress(base + kBossTableChildrenBegin, 2 * sizeof(void*))) {
            begin = *reinterpret_cast<char**>(base + kBossTableChildrenBegin);
            end0 = *reinterpret_cast<char**>(base + kBossTableChildrenEnd);
            const int count = begin && end0 > begin ? static_cast<int>((end0 - begin) / kBossTableChildStride) : 0;
            char text[kIdBufSize];
            int pick = -1;
            for (int i = 0; i < count && pick < 0; ++i) {
                if (ReadGonText(begin + i * kBossTableChildStride, text, sizeof(text)) &&
                    OwnBossRule("own_boss_flag", text, false)) {
                    pick = i;
                }
            }
            if (pick >= 0 && count > 1) {
                if (g_setting_own_bosses_only) {
                    if (pick > 0) {
                        SwapGonNodes(begin, begin + pick * kBossTableChildStride);
                        swap_a = 0;
                        swap_b = pick;
                    }
                    end_slot = reinterpret_cast<char**>(base + kBossTableChildrenEnd);
                    *end_slot = begin + kBossTableChildStride;
                    char line[160];
                    wsprintfA(line, "only_reabandoned_bosses: map generation takes %s", text);
                    Log(kOwner, line);
                } else if (!IsBossUnlockedInSave("reatgilbert")) {
                    const int last = count - 1;
                    if (pick < last) {
                        SwapGonNodes(begin + pick * kBossTableChildStride, begin + last * kBossTableChildStride);
                        swap_a = pick;
                        swap_b = last;
                    }
                    end_slot = reinterpret_cast<char**>(base + kBossTableChildrenEnd);
                    *end_slot = end0 - kBossTableChildStride;
                }
            }
        }
    }
    original(map_screen);
    if (end_slot) {
        *end_slot = end0;
        if (swap_a >= 0 && swap_b >= 0) {
            SwapGonNodes(begin + swap_a * kBossTableChildStride, begin + swap_b * kBossTableChildStride);
        }
    }
}
