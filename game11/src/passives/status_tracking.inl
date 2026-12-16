struct BruiseState {
    void* character;
    int stacks;
    void* grid;
};
constexpr int kMaxBruiseStates = 64;
BruiseState g_bruise_states[kMaxBruiseStates] = {};
struct StatusStackState {
    void* character;
    char status[kIdBufSize];
    int stacks;
    void* grid;
};
constexpr int kMaxStatusStackStates = 128;
StatusStackState g_status_stack_states[kMaxStatusStackStates] = {};
volatile LONG g_logged_leaky_passive = 0;
volatile LONG g_logged_leaky_threshold = 0;
volatile LONG g_logged_leaky_attacker = 0;
volatile LONG g_leaky_bruise_logs = 0;

bool BruiseCharactersMatch(void* left, void* right) {
    if (!left || !right) {
        return false;
    }
    if (left == right) {
        return true;
    }
    void* left_object = FindCharacterTacticsObject(left);
    void* right_object = FindCharacterTacticsObject(right);
    return left_object && left_object == right_object;
}

BruiseState* FindBruiseState(void* character, bool create) {
    if (!character) {
        return nullptr;
    }
    for (BruiseState& state : g_bruise_states) {
        if (BruiseCharactersMatch(state.character, character)) {
            state.character = character;
            if (!SameBattleOrReset(&state.grid, character)) {
                state.stacks = 0;
            }
            return &state;
        }
    }
    if (!create) {
        return nullptr;
    }
    void* grid = ReadBattleKey(character);
    for (int pass = 0; pass < 2; ++pass) {
        for (BruiseState& state : g_bruise_states) {
            if (pass == 0 ? !state.character
                          : (grid && state.grid && state.grid != grid)) {
                state.character = character;
                state.stacks = 0;
                state.grid = grid;
                return &state;
            }
        }
    }
    return nullptr;
}

StatusStackState* FindStatusStackState(void* character, const char* status,
                                       bool create) {
    if (!character || !status || !status[0]) {
        return nullptr;
    }
    for (StatusStackState& state : g_status_stack_states) {
        if (state.character && TextEquals(state.status, status) &&
            BruiseCharactersMatch(state.character, character)) {
            state.character = character;
            if (!SameBattleOrReset(&state.grid, character)) {
                state.stacks = 0;
            }
            return &state;
        }
    }
    if (!create) {
        return nullptr;
    }
    for (StatusStackState& state : g_status_stack_states) {
        if (!state.character) {
            state.character = character;
            state.status[0] = 0;
            for (SIZE_T i = 0; status[i] && i + 1 < sizeof(state.status);
                 ++i) {
                state.status[i] = status[i];
                state.status[i + 1] = 0;
            }
            state.stacks = 0;
            state.grid = ReadBattleKey(character);
            return &state;
        }
    }
    void* current_grid = ReadBattleKey(character);
    for (StatusStackState& state : g_status_stack_states) {
        if (state.stacks == 0 ||
            (current_grid && state.grid && state.grid != current_grid)) {
            state.stacks = 0;
            state.grid = current_grid;
            state.character = character;
            state.status[0] = 0;
            for (SIZE_T i = 0; status[i] && i + 1 < sizeof(state.status);
                 ++i) {
                state.status[i] = status[i];
                state.status[i + 1] = 0;
            }
            return &state;
        }
    }
    return nullptr;
}

int ReadTrackedStatusStacks(void* character, const char* status) {
    if (TextEquals(status, "Bruise")) {
        BruiseState* bruise = FindBruiseState(character, false);
        return bruise ? bruise->stacks : 0;
    }
    StatusStackState* state = FindStatusStackState(character, status, false);
    return state ? state->stacks : 0;
}

bool ReadLiveStatusStacks(void* character, const char* status, int* out) {
    std::uint32_t vtable_rva = 0;
    if (TextEquals(status, "Poison")) {
        vtable_rva = kPoisonStatusVtableRva;
    }
    if (!vtable_rva || !g_game_base || !character || !out ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kCharacterTacticsContainerOffset,
                           sizeof(void*))) {
        return false;
    }
    const char* container = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kCharacterTacticsContainerOffset);
    if (!container ||
        !IsReadableAddress(container + kStatusContainerCountOffset,
                           sizeof(std::uint32_t)) ||
        !IsReadableAddress(container + kStatusContainerArrayOffset,
                           sizeof(void*))) {
        return false;
    }
    const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(
        container + kStatusContainerCountOffset);
    const char* const* entries = *reinterpret_cast<const char* const* const*>(
        container + kStatusContainerArrayOffset);
    if (count > 512 ||
        (count > 0 &&
         (!entries || !IsReadableAddress(entries, count * sizeof(void*))))) {
        return false;
    }
    const std::uintptr_t vtable = g_game_base + vtable_rva;
    int total = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        const char* entry = entries[i];
        if (!entry ||
            !IsReadableAddress(entry, kStatusComponentDisabledOffset + 1) ||
            *reinterpret_cast<const std::uintptr_t*>(entry) != vtable) {
            continue;
        }
        if (entry[0x10] == 0 || entry[0x0F] != 0 || entry[0x0E] == 0 ||
            entry[kStatusComponentDisabledOffset] != 0) {
            continue;
        }
        total += *reinterpret_cast<const int*>(entry + kStatusStacksOffset);
    }
    *out = total;
    return true;
}

using ComponentGetNameFn = void*(__fastcall*)(const void* component,
                                              GameString* out);

template <typename Visit>
bool VisitLiveStatusesByName(void* character, const char* status, Visit visit) {
    if (!character || !status || !status[0] ||
        !g_game_string_destroy ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kCharacterTacticsContainerOffset,
                           sizeof(void*))) {
        return false;
    }
    const char* container = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kCharacterTacticsContainerOffset);
    if (!container ||
        !IsReadableAddress(container + kStatusContainerCountOffset,
                           sizeof(std::uint32_t)) ||
        !IsReadableAddress(container + kStatusContainerArrayOffset,
                           sizeof(void*))) {
        return false;
    }
    const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(
        container + kStatusContainerCountOffset);
    const char* const* entries = *reinterpret_cast<const char* const* const*>(
        container + kStatusContainerArrayOffset);
    if (count > 512 ||
        (count > 0 &&
         (!entries || !IsReadableAddress(entries, count * sizeof(void*))))) {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        const char* entry = entries[i];
        if (!entry || !IsReadableAddress(entry, sizeof(void*))) {
            continue;
        }
        const void* const* vtable =
            *reinterpret_cast<const void* const* const*>(entry);
        if (!vtable || !IsReadableAddress(vtable, sizeof(void*)) || !vtable[0]) {
            continue;
        }
        GameString name = {};
        reinterpret_cast<ComponentGetNameFn>(const_cast<void*>(vtable[0]))(
            entry, &name);
        const bool match = StdStringEquals(&name, status);
        g_game_string_destroy(&name);
        if (!match ||
            !IsReadableAddress(entry, kStatusComponentDisabledOffset + 1)) {
            continue;
        }
        if (entry[0x10] == 0 || entry[0x0F] != 0 || entry[0x0E] == 0 ||
            entry[kStatusComponentDisabledOffset] != 0) {
            continue;
        }
        visit(const_cast<char*>(entry));
    }
    return true;
}

bool ReadLiveStatusStacksByName(void* character, const char* status,
                                int* out) {
    int total = 0;
    if (!out || !VisitLiveStatusesByName(character, status, [&](char* entry) {
            total += *reinterpret_cast<const int*>(entry + kStatusStacksOffset);
        })) {
        return false;
    }
    *out = total;
    return true;
}

char* FindLiveStatusByName(void* character, const char* status) {
    char* found = nullptr;
    VisitLiveStatusesByName(character, status, [&](char* entry) {
        if (!found) {
            found = entry;
        }
    });
    return found;
}

int ReadStatusStacks(void* character, const char* status) {
    int live = 0;
    return ReadLiveStatusStacks(character, status, &live)
               ? live
               : ReadTrackedStatusStacks(character, status);
}

bool IsSignedStatModifierStatus(const char* status) {
    constexpr const char* kFlexible[] = {
        "AllStatsUp",      "CharismaUp",  "ConstitutionUp", "DamageUp",
        "DexterityUp",     "IntelligenceUp", "LuckUp",      "MovementUp",
        "SpeedUp",         "StrengthUp",
    };
    for (const char* name : kFlexible) {
        if (TextEquals(status, name)) {
            return true;
        }
    }
    return false;
}

void TrackStatusEffect(void* target, const char* status, int amount) {
    if (!target || !status || !status[0] || amount == 0 ||
        TextEquals(status, "Bruise")) {
        return;
    }
    StatusStackState* state = FindStatusStackState(target, status, true);
    if (!state) {
        return;
    }
    if (amount > 0) {
        state->stacks = state->stacks > 1000000 - amount
                            ? 1000000
                            : state->stacks + amount;
    } else {
        state->stacks += amount;
        if (state->stacks < 0 && !IsSignedStatModifierStatus(status)) {
            state->stacks = 0;
        }
    }
}

void TrackBruiseEffect(void* target, int amount) {
    if (!target || amount == 0) {
        return;
    }
    BruiseState* state = FindBruiseState(target, true);
    if (!state) {
        return;
    }
    if (amount > 0) {
        state->stacks = state->stacks > 1000000 - amount
                            ? 1000000
                            : state->stacks + amount;
    } else {
        state->stacks += amount;
        if (state->stacks < 0) {
            state->stacks = 0;
        }
    }
    if (g_log && InterlockedIncrement(&g_leaky_bruise_logs) <= 32) {
        char message[192];
        message[0] = 0;
        SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                   "Bruise observer target=");
        cursor = AppendHex(message, cursor, sizeof(message),
                           reinterpret_cast<std::uintptr_t>(target));
        cursor = AppendText(message, cursor, sizeof(message), " amount=");
        cursor = AppendHex(message, cursor, sizeof(message),
                           static_cast<std::uintptr_t>(amount));
        cursor = AppendText(message, cursor, sizeof(message), " total=");
        AppendHex(message, cursor, sizeof(message),
                  static_cast<std::uintptr_t>(state->stacks));
        Log(kSculptureOwner, message);
    }
}
