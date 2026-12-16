AbilityEffectDispatchFn g_effect_dispatch = nullptr;

AbilityEffectDispatchFn g_effect_dispatch_entry = nullptr;

struct NativeComponentVector {
    std::uint32_t capacity;
    std::uint32_t count;
    void* data;
};

volatile LONG g_weeping_angel_effect_logs = 0;
volatile LONG g_logged_leaky_structure = 0;

bool DispatchVanillaEffect(void* character, const char* effect_name,
                           int amount, void* source_override = nullptr,
                           void* context_override = nullptr,
                           void* damage_instance_override = nullptr) {
    if (!g_effect_dispatch || !character || !effect_name || amount == 0) {
        return false;
    }
    GameString effect;
    if (!InitGameString(&effect, effect_name)) {
        return false;
    }
    if (g_log && InterlockedIncrement(&g_weeping_angel_effect_logs) <= 32) {
        char message[160];
        message[0] = 0;
        SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                   "dispatch effect=");
        cursor = AppendText(message, cursor, sizeof(message), effect_name);
        cursor = AppendText(message, cursor, sizeof(message), " amount=");
        AppendHex(message, cursor, sizeof(message),
                  static_cast<std::uintptr_t>(amount));
        Log(kWeepingAngelOwner, message);
    }
    void* source = source_override ? source_override : character;
    g_effect_dispatch(&effect, character, amount, context_override, source,
                      damage_instance_override, false, false);
    FreeGameString(&effect);
    return true;
}

bool DispatchDirectStatus(void* target, const char* status, int amount,
                          void* source, void* damage_instance) {
    if (!g_original_effect_dispatch || !target || !status || amount == 0) {
        return false;
    }
    GameString effect;
    if (!InitGameString(&effect, status)) {
        return false;
    }
    g_original_effect_dispatch(&effect, target, amount, nullptr, source,
                               damage_instance, false, false);
    FreeGameString(&effect);
    return true;
}

bool DispatchStatusThroughChain(void* target, const char* status, int amount,
                                void* source) {
    AbilityEffectDispatchFn dispatch = g_effect_dispatch_entry
                                           ? g_effect_dispatch_entry
                                           : g_original_effect_dispatch;
    if (!dispatch || !target || !status || amount == 0) {
        return false;
    }
    GameString effect;
    if (!InitGameString(&effect, status)) {
        return false;
    }
    dispatch(&effect, target, amount, nullptr, source, nullptr, false, false);
    FreeGameString(&effect);
    return true;
}

bool RemoveStatusThroughChain(void* target, void* name_node,
                              const char* status, void* source) {
    AbilityEffectDispatchFn dispatch = g_effect_dispatch_entry
                                           ? g_effect_dispatch_entry
                                           : g_original_effect_dispatch;
    if (!dispatch || !target) {
        return false;
    }
    if (!name_node) {
        return DispatchStatusThroughChain(target, status, -1, source);
    }
    GameString effect;
    if (!InitGameString(&effect, "RemoveStatus")) {
        return false;
    }
    dispatch(&effect, target, 1, name_node, source, nullptr, false, false);
    FreeGameString(&effect);
    return true;
}

void* __fastcall Hook_AbilityEffectDispatch(void* effect_name, void* target,
    int amount, void* effect_context, void* source, void* damage_instance,
    bool flag_a, bool flag_b);

bool DispatchConfiguredEffects(const void* config, void* target, void* source,
                               void* damage_instance, bool flag_a,
                               bool flag_b, bool allow_zero = false) {
    if (!config || !target || !g_original_effect_dispatch || !g_gon_begin ||
        !g_gon_end) {
        return false;
    }
    if (!source) {
        source = target;
    }
    if (!source) {
        return false;
    }
    void* effects = GetGonFieldValue(config, "effects");
    if (!effects) {
        return false;
    }
    const auto entries = REAT::Gon::ReadChildren(effects, 32);
    bool dispatched = false;
    for (const auto child : entries) {
        const char* entry = child.node;
        char effect_name[kIdBufSize];
        if (!child.Key(effect_name, sizeof(effect_name))) {
            continue;
        }
        GameString value;
        if (!ReadGonValueString(entry, &value)) {
            continue;
        }
        char amount_text[32];
        const bool readable_amount =
            StdStringReadValue(&value, amount_text, sizeof(amount_text));
        if (g_game_string_destroy) {
            g_game_string_destroy(&value);
        }
        const char* cursor = amount_text;
        int amount = 0;
        if (!readable_amount || !ParseSignedInteger(&cursor, &amount) ||
            (amount == 0 && !allow_zero)) {
            continue;
        }
        GameString effect;
        if (!InitGameString(&effect, effect_name)) {
            continue;
        }
        Hook_AbilityEffectDispatch(&effect, target, amount, nullptr, source,
                                   damage_instance, flag_a, flag_b);
        FreeGameString(&effect);
        dispatched = true;
    }
    return dispatched;
}

int ReadTrackedStatusStacks(void* character, const char* status);

bool TryStatusGatedRevenge(void* target, int amount, const void* config,
                           void* source, void* damage_instance, bool flag_a,
                           bool flag_b) {
    (void)amount;
    char watched_status[kIdBufSize];
    char threshold_text[32];
    int threshold = 0;
    const char* cursor = threshold_text;
    if (!ReadGonFieldString(config, "status", watched_status,
                            sizeof(watched_status)) ||
        !ReadGonFieldString(config, "threshold", threshold_text,
                            sizeof(threshold_text)) ||
        !ParseSignedInteger(&cursor, &threshold) || threshold <= 0 ||
        !GetGonFieldValue(config, "effects")) {
        return false;
    }
    void* resolved_source = source;
    if (!resolved_source && damage_instance &&
        IsReadableAddress(static_cast<const char*>(damage_instance) + 0x10,
                          sizeof(void*))) {
        resolved_source = *reinterpret_cast<void**>(
            static_cast<char*>(damage_instance) + 0x10);
    }
    if (!target || !resolved_source ||
        ReadTrackedStatusStacks(resolved_source, watched_status) < threshold) {
        return true;
    }
    DispatchConfiguredEffects(config, target, resolved_source, damage_instance,
                              flag_a, flag_b);
    LogOnce(&g_logged_leaky_structure, kOwner,
            "status-gated RevengeDamage applied configured effects");
    return true;
}

constexpr std::uint32_t kStatusRemoveRva = 0x785000;
constexpr unsigned char kExpectedStatusRemovePrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x75, 0x00,
};
using StatusCallFn = void(__fastcall*)(void* status);
StatusCallFn g_status_remove = nullptr;

bool NativeCharacterHasStatus(void* character, int component_id) {
    if (!character || !g_native_status_component_query || !g_native_game_free ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x18,
                           sizeof(void*))) {
        return false;
    }
    void* status_container =
        *reinterpret_cast<void**>(static_cast<char*>(character) + 0x18);
    if (!status_container) {
        return false;
    }

    NativeComponentVector components = {};
    g_native_status_component_query(
        status_container, reinterpret_cast<std::uint32_t*>(&components),
        component_id, nullptr);
    const bool valid_vector =
        components.count <= 128 &&
        (components.count == 0 ||
         (components.data && IsReadableAddress(
                                 components.data,
                                 components.count * sizeof(void*))));
    bool found = false;
    if (valid_vector) {
        void** entries = static_cast<void**>(components.data);
        for (std::uint32_t i = 0; i < components.count; ++i) {
            void* component = entries[i];
            if (!component ||
                !IsReadableAddress(static_cast<const char*>(component) +
                                       kStatusComponentDisabledOffset,
                                   sizeof(unsigned char))) {
                continue;
            }
            if (*reinterpret_cast<const unsigned char*>(
                    static_cast<const char*>(component) +
                    kStatusComponentDisabledOffset) == 0) {
                found = true;
                break;
            }
        }
    }
    if (components.data) {
        g_native_game_free(components.data);
    }
    return found;
}

bool DispatchEffectNode(void* character, const char* effect_name, void* node) {
    if (!node || !g_original_effect_dispatch) {
        return false;
    }
    GameString effect;
    if (!InitGameString(&effect, effect_name)) {
        return false;
    }
    g_original_effect_dispatch(&effect, character, 1, node, character,
                               nullptr, false, false);
    FreeGameString(&effect);
    return true;
}

void GatedReceiveDamage(void* character, const void* damage_instance);

void PlayModSound(const char* relative_path) {
    if (!g_setting_sounds) {
        return;
    }
    using PlaySoundAFn = BOOL(WINAPI*)(LPCSTR, HMODULE, DWORD);
    static PlaySoundAFn play = nullptr;
    char path[MAX_PATH];
    if (!relative_path || !relative_path[0] ||
        !BuildSettingsPath(path, sizeof(path), relative_path)) {
        return;
    }
    if (!play) {
        HMODULE winmm = LoadLibraryA("winmm.dll");
        play = winmm ? reinterpret_cast<PlaySoundAFn>(GetProcAddress(winmm, "PlaySoundA"))
                     : nullptr;
    }
    if (play) {
        play(path, nullptr, 0x00020000 | 0x0001);
    }
}
