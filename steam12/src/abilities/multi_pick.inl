struct MultiPickState {
    void* caster;
    int count;
    std::uint64_t targets[8];
};
MultiPickState g_multi_picks[8] = {};
volatile LONG g_logged_multi_pick_store = 0;
volatile LONG g_logged_multi_pick_fire = 0;
volatile LONG g_logged_multi_pick_full = 0;

MultiPickState* FindMultiPick(void* caster, bool create) {
    MultiPickState* empty = nullptr;
    for (MultiPickState& state : g_multi_picks) {
        if (state.caster == caster) {
            return &state;
        }
        if (!state.caster && !empty) {
            empty = &state;
        }
    }
    if (create && empty) {
        MemoryZeroBytes(empty, sizeof(*empty));
        empty->caster = caster;
    }
    return create ? empty : nullptr;
}

void* g_multi_pick_started[8] = {};
void* g_module_dump_armed[8] = {};
struct ModuleMirrorState {
    void* caster;
    int axis;
};
ModuleMirrorState g_module_mirrors[8] = {};
volatile LONG g_module_mirror_active = 0;

struct ModuleTurnAttacks {
    void* caster;
    int count;
};
ModuleTurnAttacks g_module_turn_attacks[16] = {};

int ModuleAttacksThisTurn(const void* caster) {
    for (const ModuleTurnAttacks& entry : g_module_turn_attacks) {
        if (caster && entry.caster == caster) {
            return entry.count;
        }
    }
    return 0;
}

void CountModuleAttack(void* caster) {
    ModuleTurnAttacks* slot = nullptr;
    for (ModuleTurnAttacks& entry : g_module_turn_attacks) {
        if (entry.caster == caster) {
            slot = &entry;
            break;
        }
        if (!slot && !entry.caster) {
            slot = &entry;
        }
    }
    if (slot) {
        slot->caster = caster;
        ++slot->count;
    }
}

struct ModuleTurnSpent {
    void* caster;
    char id[32];
};
ModuleTurnSpent g_module_turn_spent[32] = {};

bool ModuleSpentThisTurn(const void* caster, const char* id) {
    if (!caster || !id || !id[0]) {
        return false;
    }
    for (const ModuleTurnSpent& entry : g_module_turn_spent) {
        if (entry.caster == caster && TextEquals(entry.id, id)) {
            return true;
        }
    }
    return false;
}

void MarkModuleSpentThisTurn(void* caster, const char* id) {
    if (!caster || !id || !id[0] || ModuleSpentThisTurn(caster, id)) {
        return;
    }
    for (ModuleTurnSpent& entry : g_module_turn_spent) {
        if (!entry.caster) {
            entry.caster = caster;
            CopyIdStringInto(entry.id, sizeof(entry.id), id);
            return;
        }
    }
}

void ClearAllMultiPicks() {
    MemoryZeroBytes(g_timer_status_done, sizeof(g_timer_status_done));
    MemoryZeroBytes(g_module_turn_attacks, sizeof(g_module_turn_attacks));
    MemoryZeroBytes(g_module_turn_spent, sizeof(g_module_turn_spent));
    MemoryZeroBytes(g_multi_picks, sizeof(g_multi_picks));
    MemoryZeroBytes(g_multi_pick_started, sizeof(g_multi_pick_started));
    MemoryZeroBytes(g_module_dump_armed, sizeof(g_module_dump_armed));
    MemoryZeroBytes(g_module_mirrors, sizeof(g_module_mirrors));
    g_module_mirror_active = 0;
}

int ModuleMirrorAxis(const void* caster) {
    if (!g_module_mirror_active || !caster) {
        return 0;
    }
    for (const ModuleMirrorState& state : g_module_mirrors) {
        if (state.caster == caster) {
            return state.axis;
        }
    }
    return 0;
}

void ArmModuleMirror(void* caster, int axis) {
    if (!caster || axis == 0) {
        return;
    }
    ModuleMirrorState* slot = nullptr;
    for (ModuleMirrorState& state : g_module_mirrors) {
        if (state.caster == caster) {
            slot = &state;
            break;
        }
        if (!slot && !state.caster) {
            slot = &state;
        }
    }
    if (!slot) {
        return;
    }
    slot->caster = caster;
    slot->axis = axis;
    g_module_mirror_active = 1;
}

bool ModuleDumpArmed(const void* caster, bool clear) {
    for (void*& slot : g_module_dump_armed) {
        if (caster && slot == caster) {
            if (clear) {
                slot = nullptr;
            }
            return true;
        }
    }
    return false;
}

void ArmModuleDump(void* caster) {
    if (!caster || ModuleDumpArmed(caster, false)) {
        return;
    }
    for (void*& slot : g_module_dump_armed) {
        if (!slot) {
            slot = caster;
            return;
        }
    }
}

bool MultiPickStartedThisTurn(const void* caster) {
    for (void* started : g_multi_pick_started) {
        if (started && started == caster) {
            return true;
        }
    }
    return false;
}

void MarkMultiPickStarted(void* caster) {
    if (!caster || MultiPickStartedThisTurn(caster)) {
        return;
    }
    for (void*& slot : g_multi_pick_started) {
        if (!slot) {
            slot = caster;
            return;
        }
    }
}

bool MultiPickOnceBlocked(const void* ability, void* caster) {
    return caster && AbilityKeywords(ability)->multi_pick_once &&
           MultiPickStartedThisTurn(caster);
}

bool ReadTurnActionTarget(const void* turn_action, std::uint64_t* raw) {
    if (!turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10,
                           sizeof(std::uint64_t))) {
        return false;
    }
    *raw = *reinterpret_cast<const std::uint64_t*>(
        static_cast<const char*>(turn_action) + 0x10);
    return true;
}

void StoreMultiPick(void* caster, const void* turn_action) {
    std::uint64_t raw = 0;
    MultiPickState* state = FindMultiPick(caster, true);
    if (!state || !ReadTurnActionTarget(turn_action, &raw)) {
        return;
    }
    if (state->count >= 8) {
        LogOnce(&g_logged_multi_pick_full, kOwner,
                "multi_pick: 8 tiles already remembered; extra pick ignored");
        return;
    }
    state->targets[state->count++] = raw;
    LogOnce(&g_logged_multi_pick_store, kOwner, "multi_pick: remembered a picked tile");
}

void FireMultiPicks(AbilityTriggerFn original, void* ability, void* turn_action,
                    void* caster) {
    MultiPickState* state = FindMultiPick(caster, false);
    std::uint64_t own = 0;
    if (!state || !original || !ReadTurnActionTarget(turn_action, &own)) {
        return;
    }
    MultiPickState picks = *state;
    MemoryZeroBytes(state, sizeof(*state));
    std::uint64_t* slot = reinterpret_cast<std::uint64_t*>(
        static_cast<char*>(turn_action) + 0x10);
    for (int i = 0; i < picks.count; ++i) {
        *slot = picks.targets[i];
        original(ability, turn_action);
    }
    *slot = own;
    LogOnce(&g_logged_multi_pick_fire, kOwner,
            "multi_pick: fired the final stage at the remembered tiles");
}

volatile LONG g_logged_multi_pick_transform = 0;
volatile LONG g_logged_multi_pick_transform_ability = 0;

void MultiPickTransformAbilityBack(const void* ability, void* caster,
                                   const void* gon) {
    void* node = GonFieldNode(gon, "multi_pick_transform_ability");
    if (GonNodeType(node) == 0) {
        return;
    }
    GameString effect;
    if (!InitGameString(&effect, "TransformAbility")) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, sizeof(instance));
    *reinterpret_cast<void**>(instance + 0x10) = caster;
    *reinterpret_cast<const void**>(instance + 0x20) = ability;
    g_original_effect_dispatch(&effect, caster, 1, node, caster, instance, false,
                               false);
    FreeGameString(&effect);
    LogOnce(&g_logged_multi_pick_transform_ability, kOwner,
            "multi_pick: spell turned back after the final stage");
}

constexpr int kTransformBasicAttackComponentId = 0x83A;
constexpr std::size_t kStatusGoneOffset = 0x75;
volatile LONG g_logged_multi_pick_restore = 0;
volatile LONG g_logged_multi_pick_restore_failed = 0;

int RemoveBasicAttackTransforms(void* character) {
    if (!character || !g_status_remove || !g_native_status_component_query ||
        !g_native_game_free ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x18, sizeof(void*))) {
        return 0;
    }
    void* container = *reinterpret_cast<void**>(static_cast<char*>(character) + 0x18);
    if (!container) {
        return 0;
    }
    NativeComponentVector components = {};
    g_native_status_component_query(container, reinterpret_cast<std::uint32_t*>(&components),
                                    kTransformBasicAttackComponentId, nullptr);
    void* found[8] = {};
    int count = 0;
    if (components.count <= 128 && components.data &&
        IsReadableAddress(components.data, components.count * sizeof(void*))) {
        void** entries = static_cast<void**>(components.data);
        for (std::uint32_t i = 0; i < components.count && count < 8; ++i) {
            const char* c = static_cast<const char*>(entries[i]);
            if (c && IsReadableAddress(c + kStatusComponentDisabledOffset, 1) &&
                c[kStatusComponentDisabledOffset] == 0 && c[kStatusGoneOffset] == 0) {
                found[count++] = entries[i];
            }
        }
    }
    if (components.data) {
        g_native_game_free(components.data);
    }
    for (int i = 0; i < count; ++i) {
        g_status_remove(found[i]);
    }
    return count;
}

void MultiPickTransformBack(const void* ability, void* caster) {
    if (!ability || !caster || !g_gon_get_field || !g_original_effect_dispatch ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (gon && ReadGonBool(gon, "multi_pick_restore_attack", false)) {
        if (RemoveBasicAttackTransforms(caster) > 0) {
            LogOnce(&g_logged_multi_pick_restore, kOwner,
                    "multi_pick: chain transform taken off, basic attack is the weapon's again");
            return;
        }
        LogOnce(&g_logged_multi_pick_restore_failed, kOwner,
                "multi_pick: no basic attack transform to take off; multi_pick_transform instead");
    }
    GameString key;
    void* node = nullptr;
    if (gon && InitGameString(&key, "multi_pick_transform")) {
        node = g_gon_get_field(const_cast<void*>(gon), &key);
        FreeGameString(&key);
    }
    if (GonNodeType(node) == 0) {
        MultiPickTransformAbilityBack(ability, caster, gon);
        return;
    }
    GameString effect;
    if (!node || !InitGameString(&effect, "TransformBasicAttack")) {
        return;
    }
    g_original_effect_dispatch(&effect, caster, 1, node, caster, nullptr, false,
                               false);
    FreeGameString(&effect);
    LogOnce(&g_logged_multi_pick_transform, kOwner,
            "multi_pick: basic attack turned back after the final stage");
}
