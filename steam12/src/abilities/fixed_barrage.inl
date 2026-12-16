constexpr int kCharacterPrimedOffsetOffset = 0x130;
constexpr int kAbilityMaxAoeOffset = 0xFC;
constexpr int kMaxPrimeFixed = 16;
constexpr int kShellActionHead = 0x38;
constexpr int kShellActionSize = 0x90;

struct PrimeFixedState {
    void* character;
    void* ability;
    BoardPosition tile;
};
PrimeFixedState g_prime_fixed[kMaxPrimeFixed] = {};
volatile LONG g_logged_prime_fixed = 0;
volatile LONG g_logged_shells = 0;
volatile LONG g_logged_shells_skip = 0;
std::uint64_t g_shell_random = 0;

bool ReadPointerAt(void* base, int offset, void** out) {
    char* at = static_cast<char*>(base) + offset;
    if (!base || !IsReadableAddress(at, sizeof(void*))) {
        return false;
    }
    *out = *reinterpret_cast<void**>(at);
    return true;
}

bool ReadCharacterTile(void* character, BoardPosition* out) {
    void* tactics = FindCharacterTacticsObject(character);
    if (!tactics) {
        return false;
    }
    return ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(
                                 static_cast<char*>(tactics) + kTacticsObjectPositionOffset),
                             out);
}

PrimeFixedState* FindPrimeFixed(void* character, bool create) {
    PrimeFixedState* empty = nullptr;
    for (PrimeFixedState& state : g_prime_fixed) {
        if (state.character == character) {
            return &state;
        }
        if (!state.character && !empty) {
            empty = &state;
        }
    }
    if (create && empty) {
        MemoryZeroBytes(empty, sizeof(*empty));
        empty->character = character;
    }
    return create ? empty : nullptr;
}

void PrimeFixedUpdate(void* character) {
    if (!character) {
        return;
    }
    void* primed = nullptr;
    if (!ReadPointerAt(character, kCharacterPrimedAbilityOffset, &primed) || !primed ||
        !IsReadableAddress(primed, 0x30) || !AbilityKeywords(primed)->prime_fixed) {
        PrimeFixedState* old = FindPrimeFixed(character, false);
        if (old) {
            MemoryZeroBytes(old, sizeof(*old));
        }
        return;
    }
    char* offset_at = static_cast<char*>(character) + kCharacterPrimedOffsetOffset;
    BoardPosition here{};
    BoardPosition offset{};
    if (!IsWritableAddress(offset_at, sizeof(std::uint64_t)) || !ReadCharacterTile(character, &here) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(offset_at), &offset)) {
        return;
    }
    PrimeFixedState* state = FindPrimeFixed(character, false);
    if (!state || state->ability != primed) {
        state = FindPrimeFixed(character, true);
        if (!state) {
            return;
        }
        state->ability = primed;
        state->tile = BoardPosition{here.x + offset.x, here.y + offset.y};
        if (g_log && InterlockedIncrement(&g_logged_prime_fixed) <= 20) {
            char text[120];
            wsprintfA(text, "prime_fixed: warning pinned to tile %d,%d", state->tile.x, state->tile.y);
            Log(kOwner, text);
        }
        return;
    }
    const BoardPosition want{state->tile.x - here.x, state->tile.y - here.y};
    if (want.x != offset.x || want.y != offset.y) {
        *reinterpret_cast<std::uint64_t*>(offset_at) = PackBoardPosition(want);
    }
}

std::uint64_t ShellRandom() {
    if (!g_shell_random) {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        g_shell_random = (static_cast<std::uint64_t>(t.QuadPart) ^ GetTickCount64()) | 1;
    }
    std::uint64_t x = g_shell_random;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_shell_random = x;
    return x;
}

bool FireShells(AbilityTriggerFn original, void* ability, void* turn_action, void* caster) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (k->shells <= 0) {
        return false;
    }
    std::uint64_t own = 0;
    char* max_at = static_cast<char*>(ability) + kAbilityMaxAoeOffset;
    BoardPosition centre{};
    int width = 0;
    int height = 0;
    if (!k->shell_ability[0] || !original || !caster || !g_character_find_ability ||
        !ReadTurnActionTarget(turn_action, &own) || !ReadBoardPosition(own, &centre) ||
        !IsReadableAddress(max_at, sizeof(int)) ||
        !IsWritableAddress(turn_action, kShellActionHead) ||
        !ReadTacticsGridSize(caster, &width, &height)) {
        LogOnce(&g_logged_shells_skip, kOwner, "shells: couldn't read the cast, it goes off once");
        return false;
    }
    void* shells[16] = {};
    for (int i = 0; i < k->shells; ++i) {
        char id[64];
        wsprintfA(id, "%s%d", k->shell_ability, i + 1);
        GameString name;
        if (InitGameString(&name, id)) {
            shells[i] = g_character_find_ability(caster, &name, true);
            FreeGameString(&name);
        }
        if (!shells[i]) {
            char text[128];
            wsprintfA(text, "shells: %s is not in the caster's spells, it goes off once", id);
            LogOnce(&g_logged_shells_skip, kOwner, text);
            return false;
        }
    }
    const int area = *reinterpret_cast<int*>(max_at);
    const int reach = area - k->shell_radius > 0 ? area - k->shell_radius : 0;
    BoardPosition tiles[128];
    int count = 0;
    for (int dy = -reach; dy <= reach && count < 128; ++dy) {
        for (int dx = -reach; dx <= reach && count < 128; ++dx) {
            const int x = centre.x + dx;
            const int y = centre.y + dy;
            if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= reach && x >= 0 && y >= 0 && x < width &&
                y < height) {
                tiles[count++] = BoardPosition{x, y};
            }
        }
    }
    if (count == 0) {
        tiles[count++] = centre;
    }
    alignas(16) unsigned char head[kShellActionHead];
    MemoryCopyBytes(head, turn_action, kShellActionHead);
    for (int i = 0; i < k->shells; ++i) {
        const int left = count - (i % count);
        const int pick = static_cast<int>(ShellRandom() % static_cast<std::uint64_t>(left));
        const BoardPosition tile = tiles[pick];
        tiles[pick] = tiles[left - 1];
        tiles[left - 1] = tile;
        alignas(16) unsigned char action[kShellActionSize] = {};
        MemoryCopyBytes(action, head, kShellActionHead);
        *reinterpret_cast<void**>(action + 0x08) = shells[i];
        *reinterpret_cast<std::uint64_t*>(action + 0x10) = PackBoardPosition(tile);
        original(shells[i], action);
    }
    LogOnce(&g_logged_shells, kOwner, "shells: the barrage went off as several small blasts");
    return true;
}
