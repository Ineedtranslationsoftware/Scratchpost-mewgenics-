AbilityTargetBuildFn g_original_ability_target_build = nullptr;

constexpr const char* kWeepingAngelStatusField =
    "status_when_not_in_enemy_los";

volatile LONG g_logged_weeping_angel_state = 0;
volatile LONG g_logged_weeping_angel_stale = 0;

bool ReadCharacterGeneration(const void* character, std::uint64_t* out);
bool CharacterGenerationIs(const void* character, std::uint64_t generation);

struct WeepingAngelState {
    void* character;
    std::uint64_t generation;
    void* probe_ability;
    bool bonus_active;
    void* grid;
};
constexpr int kMaxWeepingAngelStates = 32;
WeepingAngelState g_weeping_angel_states[kMaxWeepingAngelStates] = {};

bool IsStealthStatus(const char* status) {
    return TextEquals(status, "Stealth") || TextEquals(status, "StealthUntilBasicAttack");
}

bool UnitIsStealthed(void* unit) {
    int stacks = 0;
    if (!unit) {
        return false;
    }
    if (ReadLiveStatusStacksByName(unit, "Stealth", &stacks) && stacks > 0) {
        return true;
    }
    return ReadLiveStatusStacksByName(unit, "StealthUntilBasicAttack", &stacks) && stacks > 0;
}

bool AddWeepingAngelEffect(const REAT::Gon::Child& child,
                           WeepingAngelConfigEntry* config) {
    if (!config || config->effect_count >= kMaxWeepingAngelEffects ||
        !IsReadableAddress(child.node + 0xB0, sizeof(GameString))) {
        return false;
    }
    char effect_name[kIdBufSize];
    int amount = 0;
    if (!child.Key(effect_name, sizeof(effect_name)) || !effect_name[0] ||
        !REAT::Gon::FixedStacks(child, &amount)) return false;
    WeepingAngelConfigEntry::Effect& effect =
        config->effects[config->effect_count++];
    MemoryCopyBytes(effect.name, effect_name, StringLength(effect_name) + 1);
    effect.amount = amount;
    return true;
}

bool ReadWeepingAngelEffects(const void* gon, WeepingAngelConfigEntry* config) {
    if (!gon || !config || !g_gon_get_field || !g_gon_value_to_string ||
        !g_gon_begin || !g_gon_end) {
        return false;
    }
    config->effect_count = 0;
    GameString key;
    if (!InitGameString(&key, kWeepingAngelStatusField)) {
        return false;
    }
    void* value = g_gon_get_field(const_cast<void*>(gon), &key);
    if (g_game_string_destroy) {
        g_game_string_destroy(&key);
    }
    if (!value) {
        return false;
    }

    for (const auto child : REAT::Gon::ReadChildren(value, kMaxWeepingAngelEffects)) {
        AddWeepingAngelEffect(child, config);
    }
    return config->effect_count > 0;
}

struct WeepingAngelConfigCache {
    const void* definition;
    bool found;
    WeepingAngelConfigEntry config;
};
WeepingAngelConfigCache g_weeping_angel_configs[8] = {};

const WeepingAngelConfigEntry* WeepingAngelConfigFor(const void* ability) {
    const void* definition = AbilityDefinitionKey(ability);
    if (!definition || !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return nullptr;
    }
    WeepingAngelConfigCache* free_slot = nullptr;
    for (WeepingAngelConfigCache& entry : g_weeping_angel_configs) {
        if (entry.definition == definition) {
            return entry.found ? &entry.config : nullptr;
        }
        if (!free_slot && !entry.definition) {
            free_slot = &entry;
        }
    }
    if (!free_slot) {
        free_slot = &g_weeping_angel_configs[0];
    }
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28);
    free_slot->definition = definition;
    free_slot->config.ability = ability;
    free_slot->found = ReadWeepingAngelEffects(gon, &free_slot->config) && free_slot->config.effect_count > 0;
    return free_slot->found ? &free_slot->config : nullptr;
}

WeepingAngelState* FindWeepingAngelState(void* character) {
    if (!character) {
        return nullptr;
    }
    for (int i = 0; i < kMaxWeepingAngelStates; ++i) {
        WeepingAngelState& state = g_weeping_angel_states[i];
        if (state.character == character) {
            std::uint64_t generation = state.generation;
            const bool same_unit =
                !ReadCharacterGeneration(character, &generation) || generation == state.generation;
            const bool same_battle = SameBattleOrReset(&state.grid, character);
            if (!same_unit || !same_battle) {
                state.generation = generation;
                state.probe_ability = nullptr;
                state.bonus_active = false;
            }
            return &state;
        }
    }
    void* grid = ReadBattleKey(character);
    for (int i = 0; i < kMaxWeepingAngelStates; ++i) {
        WeepingAngelState& state = g_weeping_angel_states[i];
        if (!state.character || (grid && state.grid && state.grid != grid)) {
            state = {};
            state.character = character;
            state.grid = grid;
            ReadCharacterGeneration(character, &state.generation);
            return &state;
        }
    }
    return nullptr;
}

void ProcessWeepingAngelProbe(void* ability) {
    if (!ability || !AbilityKeywords(ability)->weeping_check) {
        return;
    }
    void* character = AbilityCaster(ability);
    if (!character || !CharacterHasRulePassive(character, "weeping_angel")) {
        return;
    }

    const auto* list = static_cast<const char*>(ability) +
                       kAbilityTargetListOffset;
    if (!IsReadableAddress(list + 8, sizeof(void*)) ||
        !IsReadableAddress(list + 4, sizeof(std::uint32_t))) {
        return;
    }
    const std::uint32_t count =
        *reinterpret_cast<const std::uint32_t*>(list + 4);
    if (count > 256) {
        return;
    }

    WeepingAngelState* state = FindWeepingAngelState(character);
    if (!state) {
        return;
    }
    state->probe_ability = ability;

    const WeepingAngelConfigEntry* config = WeepingAngelConfigFor(ability);
    if (!config) {
        return;
    }

    const bool hidden_from_enemies = count == 0 || UnitIsStealthed(character);
    if (state->bonus_active == hidden_from_enemies) {
        return;
    }

    const int direction = hidden_from_enemies ? 1 : -1;
    for (int i = 0; i < config->effect_count; ++i) {
        DispatchVanillaEffect(character, config->effects[i].name,
                              config->effects[i].amount * direction);
    }
    state->bonus_active = hidden_from_enemies;
    LogOnce(&g_logged_weeping_angel_state, kWeepingAngelOwner,
            hidden_from_enemies
                ? "Weeping Angel activated no-line-of-sight bonuses"
                : "Weeping Angel removed visible-to-enemy bonuses");
}

void RefreshWeepingAngelProbes() {
    ProfileScope profile_scope(kProfRefreshWeeping);
    if (!g_original_ability_target_build) {
        return;
    }
    for (int i = 0; i < kMaxWeepingAngelStates; ++i) {
        WeepingAngelState& state = g_weeping_angel_states[i];
        if (!state.character || !state.probe_ability) {
            continue;
        }
        if (!CharacterGenerationIs(state.character, state.generation) ||
            ReadBattleKey(state.character) != state.grid ||
            AbilityCaster(state.probe_ability) != state.character ||
            !AbilityKeywords(state.probe_ability)->weeping_check) {
            state.probe_ability = nullptr;
            LogOnce(&g_logged_weeping_angel_stale, kWeepingAngelOwner,
                    "Weeping Angel dropped a probe from another battle or unit");
            continue;
        }
        g_original_ability_target_build(state.probe_ability, false, false);
        ProcessWeepingAngelProbe(state.probe_ability);
    }
}
