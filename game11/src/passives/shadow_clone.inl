constexpr int kMaxShadowCloneRules = 2;
char g_clone_passive[kMaxShadowCloneRules][kIdBufSize] = {};
int g_clone_count = 0;
char g_clone_skip_prefix[kMaxShadowCloneRules][32] = {};
void* g_clone_owner = nullptr;
int g_clone_rule = -1;
int g_clone_level = 1;

constexpr int kMaxCloneAoeStates = 48;
constexpr int kMaxCloneMirrorTiles = 96;
struct CloneAoeState {
    void* ability;
    AbilityAoeProviderFn original;
    void** replacement;
    std::uint64_t mirror_only[kMaxCloneMirrorTiles];
    int mirror_count;
    bool native_confirmed;
};
CloneAoeState g_clone_aoe_states[kMaxCloneAoeStates] = {};
volatile LONG g_logged_clone_provider = 0;

bool CloneSkipsAbility(const void* ability, int rule) {
    if (rule < 0 || !g_clone_skip_prefix[rule][0] || !ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return false;
    }
    const void* ability_gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    char id[kIdBufSize] = {};
    if (!ability_gon ||
        !IsReadableAddress(static_cast<const char*>(ability_gon) + 0x88,
                           sizeof(GameString)) ||
        !StdStringReadValue(static_cast<const char*>(ability_gon) + 0x88, id,
                            sizeof(id))) {
        return false;
    }
    return MemoryEquals(id, g_clone_skip_prefix[rule],
                        StringLength(g_clone_skip_prefix[rule]));
}

CloneAoeState* FindCloneAoeState(const void* ability) {
    for (CloneAoeState& state : g_clone_aoe_states) {
        if (state.ability == ability) {
            if (IsReadableAddress(ability, sizeof(void*)) &&
                *reinterpret_cast<void* const* const*>(ability) ==
                    state.replacement) {
                return &state;
            }
            state.ability = nullptr;
            state.replacement = nullptr;
            state.mirror_count = 0;
            state.native_confirmed = false;
            return nullptr;
        }
    }
    return nullptr;
}

int ModuleMirrorAxis(const void* caster);

std::uint32_t* __fastcall Hook_CloneAoeProvider(void* ability,
                                                 std::uint32_t* path,
                                                 std::uint64_t selected,
                                                 std::uint64_t reference) {
    CloneAoeState* state = FindCloneAoeState(ability);
    AbilityAoeProviderFn original = state ? state->original : nullptr;
    std::uint32_t* result = original ? original(ability, path, selected, reference)
                                     : path;
    if (!state || !result || !ability ||
        !g_custom_vector_assign ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                           sizeof(void*)) ||
        !IsReadableAddress(result, sizeof(std::uint32_t) * 4)) {
        return result;
    }
    void* caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    int level = 1;
    int axis = AbilityKeywords(ability)->module_id[0] &&
                       !AbilityKeywords(ability)->module_no_upgrades
                   ? ModuleMirrorAxis(caster)
                   : 0;
    for (int i = 0; !axis && i < g_clone_count && caster; ++i) {
        if (CharacterHasPassive(caster, g_clone_passive[i], &level)) {
            axis = CloneSkipsAbility(ability, i) ? 0 : 3;
            break;
        }
    }
    const bool owner = axis != 0;
    int width = 0;
    int height = 0;
    const std::uint32_t count = result[1];
    const std::uint64_t* tiles = *reinterpret_cast<std::uint64_t* const*>(result + 2);
    if (!owner || count == 0 || count > 200 || !tiles ||
        !IsReadableAddress(tiles, count * sizeof(std::uint64_t)) ||
        !ReadTacticsGridSize(caster, &width, &height) || width <= 0 ||
        height <= 0) {
        return result;
    }
    static thread_local std::uint64_t combined[kMaxCloneMirrorTiles * 3];
    std::uint32_t total = 0;
    for (std::uint32_t i = 0; i < count && total < kMaxCloneMirrorTiles; ++i) {
        combined[total++] = tiles[i];
    }
    state->mirror_count = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition here;
        if (!ReadBoardPosition(tiles[i], &here)) {
            continue;
        }
        const std::uint64_t mirrored = PackBoardPosition(
            axis == 1   ? BoardPosition{here.x, height - 1 - here.y}
            : axis == 2 ? BoardPosition{width - 1 - here.x, here.y}
                        : BoardPosition{width - 1 - here.x, height - 1 - here.y});
        bool present = false;
        for (std::uint32_t k = 0; k < total; ++k) {
            if (combined[k] == mirrored) {
                present = true;
                break;
            }
        }
        if (present || total >= kMaxCloneMirrorTiles * 3 ||
            state->mirror_count >= kMaxCloneMirrorTiles) {
            continue;
        }
        combined[total++] = mirrored;
        state->mirror_only[state->mirror_count++] = mirrored;
    }
    if (state->mirror_count == 0) {
        return result;
    }
    std::uint32_t vector[4] = {total, total, 0, 0};
    *reinterpret_cast<std::uint64_t**>(vector + 2) = combined;
    g_custom_vector_assign(result, vector);
    LogOnce(&g_logged_clone_provider, kOwner,
            "shadow_clone: added mirrored tiles to an ability's aoe preview");
    return result;
}

bool AbilityIsRicochet(const void* ability);
bool AbilityIsShotgun(const void* ability);

void MaybeInstallCloneAoeProvider(void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                           sizeof(void*)) ||
        !IsReadableAddress(ability, sizeof(void*)) ||
        !IsWritableAddress(ability, sizeof(void*))) {
        return;
    }
    if (FindCloneAoeState(ability) || AbilityIsRicochet(ability) || AbilityIsShotgun(ability)) {
        return;
    }
    void* caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    bool owner = AbilityKeywords(ability)->module_id[0] != 0;
    for (int i = 0; !owner && i < g_clone_count && caster; ++i) {
        if (CharacterHasPassive(caster, g_clone_passive[i], nullptr)) {
            owner = !CloneSkipsAbility(ability, i);
            break;
        }
    }
    if (!owner) {
        return;
    }
    void** original_vtable = *reinterpret_cast<void***>(ability);
    const SIZE_T slot = kAbilityAoeProviderVtableOffset / sizeof(void*);
    if (!original_vtable || slot >= kRicochetVtableSlots ||
        !IsReadableAddress(original_vtable,
                           kRicochetVtableSlots * sizeof(void*))) {
        return;
    }
    auto original = reinterpret_cast<AbilityAoeProviderFn>(original_vtable[slot]);
    if (!IsExecutableAddress(reinterpret_cast<void*>(original), 16) ||
        original_vtable[slot] == reinterpret_cast<void*>(&Hook_CloneAoeProvider)) {
        return;
    }
    CloneAoeState* free_state = nullptr;
    for (CloneAoeState& state : g_clone_aoe_states) {
        if (!state.ability) {
            free_state = &state;
            break;
        }
    }
    if (!free_state) {
        for (CloneAoeState& state : g_clone_aoe_states) {
            if (state.ability &&
                (!IsReadableAddress(state.ability, sizeof(void*)) ||
                 *reinterpret_cast<void* const* const*>(state.ability) !=
                     state.replacement)) {
                state.ability = nullptr;
                state.replacement = nullptr;
                state.mirror_count = 0;
                state.native_confirmed = false;
                if (!free_state) {
                    free_state = &state;
                }
            }
        }
    }
    if (!free_state) {
        return;
    }
    void** replacement = static_cast<void**>(HeapAlloc(
        GetProcessHeap(), HEAP_ZERO_MEMORY,
        kRicochetVtableSlots * sizeof(void*)));
    if (!replacement) {
        return;
    }
    for (SIZE_T i = 0; i < kRicochetVtableSlots; ++i) {
        replacement[i] = original_vtable[i];
    }
    replacement[slot] = reinterpret_cast<void*>(&Hook_CloneAoeProvider);
    free_state->ability = ability;
    free_state->original = original;
    free_state->replacement = replacement;
    free_state->mirror_count = 0;
    free_state->native_confirmed = false;
    *reinterpret_cast<void***>(ability) = replacement;
}
