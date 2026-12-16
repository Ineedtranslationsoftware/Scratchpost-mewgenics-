void* volatile g_sunshine_character = nullptr;
unsigned long long* g_sunshine_key_hashes = nullptr;
volatile int g_sunshine_key_count = 0;
volatile LONG g_logged_sunshine_text = 0;

struct ClassHintRule {
    char base_key[64];
    char target[kIdBufSize];
    char key[64];
};
constexpr int kMaxClassHints = 64;
ClassHintRule g_class_hints[kMaxClassHints] = {};
int g_class_hint_count = 0;

constexpr const char* kSunshineSuffix = "_SUNSHINE";
constexpr SIZE_T kSunshineMaxKeyLength = 200;

unsigned long long HashSunshineKey(const char* text, SIZE_T len) {
    unsigned long long h = 1469598103934665603ull;
    for (SIZE_T i = 0; i < len; ++i) {
        h ^= static_cast<unsigned char>(text[i]);
        h *= 1099511628211ull;
    }
    return h;
}

int CompareSunshineHashes(const void* a, const void* b) {
    const unsigned long long x = *static_cast<const unsigned long long*>(a);
    const unsigned long long y = *static_cast<const unsigned long long*>(b);
    return x < y ? -1 : (x > y ? 1 : 0);
}

void LoadSunshineKeys() {
    char path[MAX_PATH + 64];
    if (!BuildConfigPath(path, sizeof(path), "sunshine_keys.txt")) {
        Log(kOwner, "Ray of Sunshine: could not resolve key list path");
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        Log(kOwner, "Ray of Sunshine: sunshine_keys.txt missing; text swap off");
        return;
    }
    const DWORD size = GetFileSize(file, nullptr);
    if (size == 0 || size == INVALID_FILE_SIZE || size > 8u * 1024u * 1024u) {
        CloseHandle(file);
        return;
    }
    char* buf = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size));
    if (!buf) {
        CloseHandle(file);
        return;
    }
    DWORD read = 0;
    const BOOL ok = ReadFile(file, buf, size, &read, nullptr);
    CloseHandle(file);
    if (!ok || read == 0) {
        HeapFree(GetProcessHeap(), 0, buf);
        return;
    }
    DWORD max_lines = 1;
    for (DWORD i = 0; i < read; ++i) {
        if (buf[i] == '\n') {
            ++max_lines;
        }
    }
    auto* hashes = static_cast<unsigned long long*>(HeapAlloc(
        GetProcessHeap(), 0, sizeof(unsigned long long) * max_lines));
    if (!hashes) {
        HeapFree(GetProcessHeap(), 0, buf);
        return;
    }
    int count = 0;
    DWORD i = 0;
    while (i < read) {
        const DWORD start = i;
        while (i < read && buf[i] != '\n' && buf[i] != '\r') {
            ++i;
        }
        const DWORD end = i;
        while (i < read && (buf[i] == '\n' || buf[i] == '\r')) {
            ++i;
        }
        if (end > start && end - start <= kSunshineMaxKeyLength) {
            hashes[count++] = HashSunshineKey(buf + start, end - start);
        }
    }
    HeapFree(GetProcessHeap(), 0, buf);
    if (count == 0) {
        HeapFree(GetProcessHeap(), 0, hashes);
        return;
    }
    qsort(hashes, static_cast<size_t>(count), sizeof(unsigned long long),
          CompareSunshineHashes);
    g_sunshine_key_hashes = hashes;
    g_sunshine_key_count = count;
    Log(kOwner, "Ray of Sunshine: loaded description key list");
}

bool SunshineKeyKnown(unsigned long long hash) {
    const unsigned long long* hashes = g_sunshine_key_hashes;
    const int count = g_sunshine_key_count;
    return hashes && count > 0 &&
           bsearch(&hash, hashes, static_cast<size_t>(count),
                   sizeof(unsigned long long), CompareSunshineHashes) != nullptr;
}

void* RunStatsGlitchLookup(StringsLookupFn original, void* database, void* out_text,
                           void* key);
void* DeliriumGarbleLookup(StringsLookupFn original, void* database, void* out_text,
                           void* key);
void* HouseNightClassLookup(StringsLookupFn original, void* database, void* out_text, void* key,
                            std::uintptr_t caller);

void* __fastcall Hook_StringsLookup(void* database, void* out_text, void* key) {
    ProfileScope profile_scope(kProfStringsLookup);
    StringsLookupFn original = g_original_strings_lookup;
    if (!original) {
        return out_text;
    }
    if (void* glitched = RunStatsGlitchLookup(original, database, out_text, key)) {
        return glitched;
    }
    if (void* garbled = DeliriumGarbleLookup(original, database, out_text, key)) {
        return garbled;
    }
    if (void* night = HouseNightClassLookup(
            original, database, out_text, key,
            reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base)) {
        return night;
    }
    if (g_class_hint_count > 0 && key && g_string_assign && g_game_string_destroy &&
        IsReadableAddress(key, sizeof(GameString))) {
        const GameString* k = static_cast<const GameString*>(key);
        const char* text = k->capacity >= 16
                               ? *reinterpret_cast<const char* const*>(k->inline_or_ptr)
                               : k->inline_or_ptr;
        if (k->size < 64 && k->capacity >= k->size && text &&
            IsReadableAddress(text, k->size)) {
            const char* picked = nullptr;
            const char* fallback = nullptr;
            const char* choices[kMaxClassHints];
            int count = 0;
            for (int i = 0; i < g_class_hint_count; ++i) {
                const ClassHintRule& hint = g_class_hints[i];
                if (StringLength(hint.base_key) != k->size ||
                    !MemoryEquals(text, hint.base_key, k->size)) {
                    continue;
                }
                bool known = false;
                if (!hint.target[0]) {
                    fallback = hint.key;
                } else if (g_setting_butch_hints && !ClassIsUnlocked(hint.target, &known)) {
                    choices[count++] = hint.key;
                }
            }
            if (count > 0) {
                const ULONG_PTR seed =
                    static_cast<ULONG_PTR>(GetTickCount64()) * 2654435761u +
                    static_cast<ULONG_PTR>(InterlockedIncrement(&g_random_text_counter)) *
                        40503u;
                picked = choices[(seed >> 4) % count];
            } else {
                picked = fallback;
            }
            if (picked) {
                GameString swapped;
                MemoryZeroBytes(&swapped, sizeof(swapped));
                swapped.capacity = 15;
                g_string_assign(&swapped, picked, StringLength(picked));
                void* result = original(database, out_text, &swapped);
                g_game_string_destroy(&swapped);
                return result;
            }
        }
    }
    if (g_random_text_count > 0 && key && g_string_assign &&
        g_game_string_destroy && IsReadableAddress(key, sizeof(GameString))) {
        const GameString* k = static_cast<const GameString*>(key);
        const SIZE_T len = k->size;
        if (len >= g_random_text_min_len && len <= g_random_text_max_len &&
            k->capacity >= len) {
            const char* text =
                k->capacity >= 16
                    ? *reinterpret_cast<const char* const*>(k->inline_or_ptr)
                    : k->inline_or_ptr;
            if (text && IsReadableAddress(text, len)) {
                for (int i = 0; i < g_random_text_count; ++i) {
                    RandomTextRule& rule = g_random_text_rules[i];
                    if (StringLength(rule.base_key) != len ||
                        !MemoryEquals(text, rule.base_key, len)) {
                        continue;
                    }
                    if (!rule.loaded) {
                        LoadRandomTextPool(&rule);
                    }
                    if (rule.count <= 0) {
                        break;
                    }
                    const ULONG_PTR seed =
                        static_cast<ULONG_PTR>(GetTickCount64()) * 2654435761u +
                        static_cast<ULONG_PTR>(
                            InterlockedIncrement(&g_random_text_counter)) *
                            40503u;
                    const char* picked = rule.keys[(seed >> 4) % rule.count];
                    GameString swapped;
                    for (SIZE_T b = 0; b < sizeof(GameString); ++b) {
                        reinterpret_cast<char*>(&swapped)[b] = 0;
                    }
                    swapped.capacity = 15;
                    g_string_assign(&swapped, picked, StringLength(picked));
                    void* result = original(database, out_text, &swapped);
                    g_game_string_destroy(&swapped);
                    LogOnce(&g_logged_random_text, kOwner,
                            "random_text: served a random message");
                    return result;
                }
            }
        }
    }
    if (g_sunshine_character && g_sunshine_key_count > 0 && key &&
        g_string_assign && g_game_string_destroy &&
        IsReadableAddress(key, sizeof(GameString))) {
        const GameString* k = static_cast<const GameString*>(key);
        const SIZE_T len = k->size;
        if (len >= 6 && len <= kSunshineMaxKeyLength && k->capacity >= len) {
            const char* text =
                k->capacity >= 16
                    ? *reinterpret_cast<const char* const*>(k->inline_or_ptr)
                    : k->inline_or_ptr;
            if (text && IsReadableAddress(text, len) &&
                MemoryEquals(text + len - 5, "_DESC", 5) &&
                SunshineKeyKnown(HashSunshineKey(text, len))) {
                char alt[kSunshineMaxKeyLength + 16];
                const SIZE_T suffix_len = StringLength(kSunshineSuffix);
                MemoryCopyBytes(alt, text, len);
                MemoryCopyBytes(alt + len, kSunshineSuffix, suffix_len + 1);
                GameString swapped;
                for (SIZE_T b = 0; b < sizeof(GameString); ++b) {
                    reinterpret_cast<char*>(&swapped)[b] = 0;
                }
                swapped.capacity = 15;
                g_string_assign(&swapped, alt, len + suffix_len);
                void* result = original(database, out_text, &swapped);
                g_game_string_destroy(&swapped);
                LogOnce(&g_logged_sunshine_text, kOwner,
                        "Ray of Sunshine: served a sunshine description");
                return result;
            }
        }
    }
    return original(database, out_text, key);
}
