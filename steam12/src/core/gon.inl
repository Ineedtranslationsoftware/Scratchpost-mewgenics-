GonGetFieldFn g_gon_get_field_raw = nullptr;
GonGetFieldFn g_original_gon_get_field = nullptr;
volatile LONG g_deferred_gon_alias_pending = 0;
volatile LONG g_deferred_gon_alias_attempts = 0;
constexpr const char* kCatWalksFieldName = "as_the_cat_walks";

bool AbilityHasId(const void* ability, const char* wanted_id) {
    if (!ability || !wanted_id || !IsReadableAddress(ability, 0x30)) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon || !IsReadableAddress(static_cast<const char*>(gon) + 0x88,
                                   sizeof(GameString))) {
        return false;
    }
    return StdStringEquals(static_cast<const char*>(gon) + 0x88, wanted_id);
}

bool AbilityIdContains(const void* ability, const char* wanted_text) {
    if (!ability || !wanted_text || !IsReadableAddress(ability, 0x30)) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon || !IsReadableAddress(static_cast<const char*>(gon) + 0x88,
                                   sizeof(GameString))) {
        return false;
    }
    SIZE_T id_size = 0;
    const char* id = StdStringData(static_cast<const char*>(gon) + 0x88,
                                   &id_size);
    const SIZE_T wanted_size = StringLength(wanted_text);
    if (!id || wanted_size == 0 || wanted_size > id_size) {
        return false;
    }
    for (SIZE_T i = 0; i + wanted_size <= id_size; ++i) {
        SIZE_T j = 0;
        while (j < wanted_size && id[i + j] == wanted_text[j]) {
            ++j;
        }
        if (j == wanted_size) {
            return true;
        }
    }
    return false;
}

bool ReadGonValueString(const void* value, GameString* output) {
    if (!value || !output || !g_gon_value_to_string ||
        !IsReadableAddress(static_cast<const char*>(value) + 0xB0,
                           sizeof(void*))) {
        return false;
    }
    GameString scratch;
    InitGameString(output);
    InitGameString(&scratch);
    g_gon_value_to_string(value, output, &scratch);
    if (g_game_string_destroy) {
        g_game_string_destroy(&scratch);
    }
    return true;
}

bool ReadGonFieldString(const void* gon, const char* field, char* output,
                        SIZE_T output_size) {
    if (!gon || !field || !output || output_size == 0 || !g_gon_get_field ||
        !g_gon_value_to_string) {
        return false;
    }
    output[0] = 0;
    GameString key;
    if (!InitGameString(&key, field)) {
        return false;
    }
    void* value = g_gon_get_field(const_cast<void*>(gon), &key);
    if (g_game_string_destroy) {
        g_game_string_destroy(&key);
    }
    if (!value) {
        return false;
    }
    GameString text;
    if (!ReadGonValueString(value, &text)) {
        return false;
    }
    const bool readable = StdStringReadValue(&text, output, output_size);
    if (g_game_string_destroy) {
        g_game_string_destroy(&text);
    }
    return readable;
}

bool ParseSignedInteger(const char** cursor, int* result) {
    if (!cursor || !*cursor || !result) {
        return false;
    }
    const char* p = *cursor;
    int sign = 1;
    if (*p == '-' || *p == '+') {
        sign = *p == '-' ? -1 : 1;
        ++p;
    }
    if (*p < '0' || *p > '9') {
        return false;
    }
    int value = 0;
    while (*p >= '0' && *p <= '9') {
        if (value > 1000000) {
            return false;
        }
        value = value * 10 + (*p - '0');
        ++p;
    }
    *cursor = p;
    *result = value * sign;
    return true;
}

void NoteNumberRead(const void* gon, const char* name, int low, int high, int* output, bool ok);

bool ReadGonSignedInt(const void* gon, const char* name, int minimum,
                      int maximum, int* output) {
    const bool ok = [&]() -> bool {
        char text[16];
        if (!output || !ReadGonFieldString(gon, name, text, sizeof(text))) {
            return false;
        }
        int index = 0;
        int sign = 1;
        if (text[0] == '-') {
            sign = -1;
            index = 1;
        }
        if (text[index] == 0) {
            return false;
        }
        int value = 0;
        for (int digits = 0; text[index] != 0; ++index, ++digits) {
            if (text[index] < '0' || text[index] > '9' || digits >= 6) {
                return false;
            }
            value = value * 10 + (text[index] - '0');
        }
        value *= sign;
        if (value < minimum || value > maximum) {
            return false;
        }
        *output = value;
        return true;
    }();
    NoteNumberRead(gon, name, minimum, maximum, output, ok);
    return ok;
}

void* GetGonFieldValue(const void* gon, const char* field) {
    if (!gon || !field || !g_gon_get_field) {
        return nullptr;
    }
    GameString key;
    if (!InitGameString(&key, field)) {
        return nullptr;
    }
    void* value = g_gon_get_field(const_cast<void*>(gon), &key);
    if (g_game_string_destroy) {
        g_game_string_destroy(&key);
    }
    return value;
}

bool GonValueIsTrue(const void* value) {
    return value && IsReadableAddress(static_cast<const char*>(value) + 0xA8,
                                      sizeof(int)) &&
           *reinterpret_cast<const int*>(static_cast<const char*>(value) +
                                         0xA8) == 5 &&
           IsReadableAddress(static_cast<const char*>(value) + 0x60,
                             sizeof(unsigned char)) &&
            *reinterpret_cast<const unsigned char*>(static_cast<const char*>(value) +
                                                    0x60) != 0;
}

bool GonHasField(const void* gon, const char* name) {
    char text[kIdBufSize];
    return ReadGonFieldString(gon, name, text, sizeof(text)) && text[0] != 0;
}

bool ReadGonBool(const void* gon, const char* name, bool fallback) {
    char text[16];
    if (!ReadGonFieldString(gon, name, text, sizeof(text)) || text[0] == 0) {
        return fallback;
    }
    return GonValueIsTrue(GetGonFieldValue(gon, name)) ||
           TextEquals(text, "true") || TextEquals(text, "1");
}

bool AbilityGonBool(const void* ability, const char* name) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    return gon && ReadGonBool(gon, name, false);
}

volatile LONG g_bad_gon_read_logs = 0;

void LogBadGonRead(const void* gon, const void* key) {
    if (InterlockedIncrement(&g_bad_gon_read_logs) > 5) {
        return;
    }
    char field[40] = {};
    StdStringReadValue(key, field, sizeof(field));
    void* frames[14] = {};
    const USHORT count = RtlCaptureStackBackTrace(2, 14, frames, nullptr);
    char text[600];
    int length = wsprintfA(text, "gon read skipped: '%s' on %p, not a GON node; stack", field, gon);
    const HMODULE exe = GetModuleHandleA(nullptr);
    for (USHORT i = 0; i < count && length < 540; ++i) {
        HMODULE owner = nullptr;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                   GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               static_cast<LPCSTR>(frames[i]), &owner) && owner) {
            const char* tag = owner == g_module ? "cg" : owner == exe ? "exe" : "dll";
            length += wsprintfA(text + length, " %s+%X", tag,
                                static_cast<unsigned>(static_cast<char*>(frames[i]) -
                                                      reinterpret_cast<char*>(owner)));
        } else {
            length += wsprintfA(text + length, " %p", frames[i]);
        }
    }
    Log(kOwner, text);
}

#include "../reat/field_homes.inl"

const KeywordHome* FindKeywordHome(const void* key) {
    const char* text = static_cast<const char*>(key);
    const SIZE_T length = *reinterpret_cast<const SIZE_T*>(text + 0x10);
    if (*reinterpret_cast<const SIZE_T*>(text + 0x18) > 15) {
        text = *reinterpret_cast<const char* const*>(text);
    }
    int low = 0, high = static_cast<int>(sizeof(kKeywordHomes) / sizeof(kKeywordHomes[0])) - 1;
    while (low <= high) {
        const int middle = (low + high) / 2;
        const char* name = kKeywordHomes[middle].key;
        int order = 0;
        SIZE_T i = 0;
        while (i < length && name[i] && name[i] == text[i]) {
            ++i;
        }
        if (i < length || name[i]) {
            order = i == length ? -1 : !name[i] ? 1
                                      : static_cast<unsigned char>(text[i]) < static_cast<unsigned char>(name[i]) ? -1 : 1;
        }
        if (order == 0) {
            return &kKeywordHomes[middle];
        }
        if (order < 0) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return nullptr;
}

void* KeywordInItsBlock(void* gon, const KeywordHome& home) {
    GameString name;
    if (!InitGameString(&name, home.block)) {
        return nullptr;
    }
    void* block = g_gon_get_field_raw(gon, &name);
    FreeGameString(&name);
    if (!block || *reinterpret_cast<const int*>(static_cast<const char*>(block) + 0xA8) != 3 ||
        !InitGameString(&name, home.name)) {
        return nullptr;
    }
    void* value = g_gon_get_field_raw(block, &name);
    FreeGameString(&name);
    return value && *reinterpret_cast<const int*>(static_cast<const char*>(value) + 0xA8) != 0 ? value : nullptr;
}

void* __fastcall SafeGonGetField(void* gon, const void* key) {
    if (!g_gon_get_field_raw) {
        return nullptr;
    }
    if (!IsReadableAddress(gon, 0xB0)) {
        LogBadGonRead(gon, key);
        return nullptr;
    }
    if (const KeywordHome* home = key ? FindKeywordHome(key) : nullptr) {
        if (void* value = KeywordInItsBlock(gon, *home)) {
            return value;
        }
    }
    return g_gon_get_field_raw(gon, key);
}

void* __fastcall Hook_GonGetField(void* gon, const void* key) {
    ProfileScope profile_scope(kProfGonGetField);
    GonGetFieldFn original = g_original_gon_get_field;
    if (!original) {
        return nullptr;
    }
    void* value = original(gon, key);
    if (!StdStringEqualsLiteral(key, "as_the_crow_flies",
                                sizeof("as_the_crow_flies") - 1)) {
        return value;
    }

    if (GonValueIsTrue(value)) {
        return value;
    }

    GameString cat_walks;
    if (!InitGameString(&cat_walks, kCatWalksFieldName)) {
        return nullptr;
    }
    value = original(gon, &cat_walks);
    FreeGameString(&cat_walks);
    if (GonValueIsTrue(value)) {
        return value;
    }
    return original(gon, key);
}

void* GonFieldNode(const void* gon, const char* field) {
    if (!gon || !g_gon_get_field) {
        return nullptr;
    }
    GameString key;
    void* node = nullptr;
    if (InitGameString(&key, field)) {
        node = g_gon_get_field(const_cast<void*>(gon), &key);
        if (g_game_string_destroy) {
            g_game_string_destroy(&key);
        }
    }
    return node;
}

void TryInstallDeferredGonFieldHook() {
    if (InterlockedCompareExchange(&g_deferred_gon_alias_pending, 0, 0) != 1 ||
        !g_install_hook || g_game_base == 0) {
        return;
    }

    const LONG attempt = InterlockedIncrement(&g_deferred_gon_alias_attempts);
    const bool framework_loaded =
        GetModuleHandleA("MewCatPartFramework.dll") != nullptr;
    if (!framework_loaded && attempt < 32) {
        return;
    }
    if (InterlockedCompareExchange(&g_deferred_gon_alias_pending, 0, 1) != 1) {
        return;
    }

    if (!PrologueMatches(g_game_base, kGonGetFieldRva,
                         kExpectedGonGetFieldPrologue,
                         sizeof(kExpectedGonGetFieldPrologue)) &&
        !IsMewjectorHookEntry(g_game_base, kGonGetFieldRva)) {
        Log(kSculptureOwner,
            "deferred GON field alias skipped: accessor prologue mismatch");
        return;
    }

    void* original = nullptr;
    if (g_install_hook(kGonGetFieldRva, 0,
                       reinterpret_cast<void*>(&Hook_GonGetField), &original,
                       30, kSculptureOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_gon_get_field = reinterpret_cast<GonGetFieldFn>(original);
        g_gon_get_field_raw = g_original_gon_get_field;
        g_gon_get_field = &SafeGonGetField;
        Log(kSculptureOwner,
            framework_loaded
                ? "installed GON field alias after MewCatPartFramework loaded"
                : "installed deferred GON field alias without framework");
    } else {
        Log(kSculptureOwner, "deferred GON field alias installation failed");
    }
}

int GonNodeType(const void* node) {
    if (!node || !IsReadableAddress(static_cast<const char*>(node) + 0xA8,
                                    sizeof(int))) {
        return 0;
    }
    return *reinterpret_cast<const int*>(static_cast<const char*>(node) + 0xA8);
}

int GonNodeHasPool(void* node) {
    if (GonNodeType(node) == 0) {
        return 0;
    }
    return GonNodeType(GonFieldNode(node, "pool")) != 0 ? 1 : 0;
}

#include "formula_fields.h"
#include "../reat/ordered_gon.h"
