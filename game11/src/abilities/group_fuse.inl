constexpr const char* kGroupFuseOwner = "ClassGimmicks.GroupFuse";
volatile LONG g_group_fuse_logs = 0;

constexpr const char* kGroupFuseTurnsFieldName = "group_fuse_turns";
constexpr const char* kGroupFuseEffectFieldName = "group_fuse_effect";
constexpr const char* kGroupFuseAmountFieldName = "group_fuse_amount";
constexpr const char* kGroupFuseAbilityFieldName = "group_fuse_ability";
constexpr const char* kGroupFuseForceUseAbilityEffect = "ForceUseAbility";
constexpr const char kGroupFuseForceUseAbilitySeparator = '|';

struct GroupFuseAbilityConfig {
    const void* ability;
    int turns;
    int amount;
    char effect_name[kIdBufSize];
};
constexpr int kMaxGroupFuseAbilityConfigs = 8;
GroupFuseAbilityConfig
    g_group_fuse_ability_configs[kMaxGroupFuseAbilityConfigs] = {};
volatile LONG g_group_fuse_ability_config_count = 0;

struct GroupFuseForceNode {
    char effect_name[kIdBufSize];
    void* node;
};
constexpr int kMaxGroupFuseForceNodes = 8;
GroupFuseForceNode g_group_fuse_force_nodes[kMaxGroupFuseForceNodes] = {};
volatile LONG g_group_fuse_force_node_count = 0;

const GroupFuseAbilityConfig* FindGroupFuseAbilityConfig(
    const void* ability) {
    const LONG count = InterlockedCompareExchange(
        &g_group_fuse_ability_config_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_group_fuse_ability_configs[i].ability == AbilityDefinitionKey(ability)) {
            return &g_group_fuse_ability_configs[i];
        }
    }
    return nullptr;
}

bool ReadNamedRestrictionDistance(const void* gon, const char* name,
                                  int* distance);

void RegisterGroupFuseAbility(const void* ability) {
    if (!ability || !g_gon_get_field || !g_string_assign ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    int turns = 0;
    int amount = 0;
    char effect_name[kIdBufSize] = {};
    if (!gon ||
        !ReadNamedRestrictionDistance(gon, kGroupFuseTurnsFieldName,
                                      &turns) ||
        turns <= 0 ||
        !ReadNamedRestrictionDistance(gon, kGroupFuseAmountFieldName,
                                      &amount) ||
        !ReadGonFieldString(gon, kGroupFuseEffectFieldName, effect_name,
                            sizeof(effect_name)) ||
        !effect_name[0]) {
        return;
    }
    if (TextEquals(effect_name, kGroupFuseForceUseAbilityEffect)) {
        char ability_id[kIdBufSize] = {};
        if (!ReadGonFieldString(gon, kGroupFuseAbilityFieldName, ability_id,
                                sizeof(ability_id)) ||
            !ability_id[0]) {
            return;
        }
        SIZE_T length = StringLength(effect_name);
        if (length + 2 + StringLength(ability_id) >= sizeof(effect_name)) {
            return;
        }
        effect_name[length++] = kGroupFuseForceUseAbilitySeparator;
        for (SIZE_T i = 0; ability_id[i]; ++i) {
            effect_name[length++] = ability_id[i];
        }
        effect_name[length] = 0;

        GameString node_key;
        void* node = nullptr;
        if (InitGameString(&node_key, kGroupFuseAbilityFieldName)) {
            node = g_gon_get_field(const_cast<void*>(gon), &node_key);
            if (g_game_string_destroy) {
                g_game_string_destroy(&node_key);
            }
        }
        if (!node) {
            return;
        }
        const LONG node_count = InterlockedCompareExchange(
            &g_group_fuse_force_node_count, 0, 0);
        bool stored = false;
        for (LONG i = 0; i < node_count; ++i) {
            if (TextEquals(g_group_fuse_force_nodes[i].effect_name,
                           effect_name)) {
                g_group_fuse_force_nodes[i].node = node;
                stored = true;
                break;
            }
        }
        if (!stored && node_count < kMaxGroupFuseForceNodes) {
            CopyIdStringInto(g_group_fuse_force_nodes[node_count].effect_name,
                             sizeof(g_group_fuse_force_nodes[node_count]
                                       .effect_name),
                             effect_name);
            g_group_fuse_force_nodes[node_count].node = node;
            InterlockedExchange(&g_group_fuse_force_node_count,
                                node_count + 1);
        }
    }
    const LONG count = InterlockedCompareExchange(
        &g_group_fuse_ability_config_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_group_fuse_ability_configs[i].ability == AbilityDefinitionKey(ability)) {
            g_group_fuse_ability_configs[i].turns = turns;
            g_group_fuse_ability_configs[i].amount = amount;
            CopyIdStringInto(g_group_fuse_ability_configs[i].effect_name,
                             sizeof(g_group_fuse_ability_configs[i]
                                       .effect_name),
                             effect_name);
            return;
        }
    }
    if (count < kMaxGroupFuseAbilityConfigs) {
        GroupFuseAbilityConfig& entry = g_group_fuse_ability_configs[count];
        entry.ability = AbilityDefinitionKey(ability);
        entry.turns = turns;
        entry.amount = amount;
        CopyIdStringInto(entry.effect_name, sizeof(entry.effect_name),
                         effect_name);
        InterlockedExchange(&g_group_fuse_ability_config_count, count + 1);
        Log(kGroupFuseOwner, "registered group_fuse ability");
    }
}

struct GroupFuseState {
    void* caster;
    char effect_name[kIdBufSize];
    int amount;
    int turns_remaining;
    void* grid;
};
constexpr int kMaxGroupFuses = 8;
GroupFuseState g_group_fuses[kMaxGroupFuses] = {};

struct GroupFuseObjectSlot {
    void* caster;
    char effect_name[kIdBufSize];
    void* object;
};
constexpr int kMaxGroupFuseObjects = 16;
GroupFuseObjectSlot g_group_fuse_objects[kMaxGroupFuseObjects] = {};

thread_local void* g_group_fuse_spawn_armed_caster = nullptr;
thread_local char g_group_fuse_spawn_armed_effect[kIdBufSize] = {};

void DropGroupFuseObjects(void* caster, const char* effect_name) {
    for (GroupFuseObjectSlot& slot : g_group_fuse_objects) {
        if (slot.object && slot.caster == caster &&
            TextEquals(slot.effect_name, effect_name)) {
            MemoryZeroBytes(&slot, sizeof(slot));
        }
    }
}

bool DropStaleGroupFuse(GroupFuseState* fuse) {
    void* grid = ReadBattleKey(fuse->caster);
    if (!grid || !fuse->grid || grid == fuse->grid) {
        return false;
    }
    DropGroupFuseObjects(fuse->caster, fuse->effect_name);
    MemoryZeroBytes(fuse, sizeof(*fuse));
    return true;
}

GroupFuseState* FindGroupFuse(void* caster, const char* effect_name) {
    for (GroupFuseState& fuse : g_group_fuses) {
        if (fuse.caster == caster && TextEquals(fuse.effect_name, effect_name)) {
            if (DropStaleGroupFuse(&fuse)) {
                return nullptr;
            }
            return &fuse;
        }
    }
    return nullptr;
}

void StartGroupFuse(const void* ability, void* caster) {
    const GroupFuseAbilityConfig* config = FindGroupFuseAbilityConfig(ability);
    if (!config || !caster) {
        return;
    }
    g_group_fuse_spawn_armed_caster = caster;
    CopyIdStringInto(g_group_fuse_spawn_armed_effect,
                     sizeof(g_group_fuse_spawn_armed_effect),
                     config->effect_name);
    if (FindGroupFuse(caster, config->effect_name)) {
        return;
    }
    for (GroupFuseState& fuse : g_group_fuses) {
        if (!fuse.caster) {
            fuse.caster = caster;
            fuse.amount = config->amount;
            fuse.turns_remaining = config->turns;
            fuse.grid = ReadBattleKey(caster);
            CopyIdStringInto(fuse.effect_name, sizeof(fuse.effect_name),
                             config->effect_name);
            if (g_log && InterlockedIncrement(&g_group_fuse_logs) <= 64) {
                Log(kGroupFuseOwner, "group fuse started");
            }
            return;
        }
    }
}

void CaptureGroupFuseObject(void* character) {
    if (!character || !g_group_fuse_spawn_armed_caster) {
        return;
    }
    void* caster = g_group_fuse_spawn_armed_caster;
    char effect_name[kIdBufSize];
    CopyIdStringInto(effect_name, sizeof(effect_name),
                     g_group_fuse_spawn_armed_effect);
    g_group_fuse_spawn_armed_caster = nullptr;
    g_group_fuse_spawn_armed_effect[0] = 0;
    for (GroupFuseObjectSlot& slot : g_group_fuse_objects) {
        if (slot.object == character && slot.caster == caster &&
            TextEquals(slot.effect_name, effect_name)) {
            return;
        }
    }
    for (GroupFuseObjectSlot& slot : g_group_fuse_objects) {
        if (!slot.object) {
            slot.caster = caster;
            CopyIdStringInto(slot.effect_name, sizeof(slot.effect_name),
                             effect_name);
            slot.object = character;
            if (g_log && InterlockedIncrement(&g_group_fuse_logs) <= 64) {
                Log(kGroupFuseOwner, "group fuse object captured");
            }
            return;
        }
    }
}

void DetonateGroupFuseObjects(void* caster, const char* effect_name,
                              int amount) {
    void* objects[kMaxGroupFuseObjects] = {};
    int object_count = 0;
    for (GroupFuseObjectSlot& slot : g_group_fuse_objects) {
        if (slot.object && slot.caster == caster &&
            TextEquals(slot.effect_name, effect_name)) {
            if (TargetIsOnHolderGrid(caster, slot.object, true)) {
                objects[object_count++] = slot.object;
            }
            slot.object = nullptr;
            slot.caster = nullptr;
            slot.effect_name[0] = 0;
        }
    }
    if (g_log && InterlockedIncrement(&g_group_fuse_logs) <= 64) {
        char message[64];
        message[0] = 0;
        SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                   "detonating group fuse objects count=");
        AppendHex(message, cursor, sizeof(message),
                 static_cast<std::uintptr_t>(object_count));
        Log(kGroupFuseOwner, message);
    }
    const SIZE_T force_prefix_length =
        StringLength(kGroupFuseForceUseAbilityEffect);
    const bool force_use_ability =
        StringLength(effect_name) > force_prefix_length + 1 &&
        effect_name[force_prefix_length] ==
            kGroupFuseForceUseAbilitySeparator &&
        MemoryEquals(effect_name, kGroupFuseForceUseAbilityEffect,
                     force_prefix_length);
    for (int i = 0; i < object_count; ++i) {
        if (force_use_ability) {
            void* node = nullptr;
            const LONG node_count = InterlockedCompareExchange(
                &g_group_fuse_force_node_count, 0, 0);
            for (LONG n = 0; n < node_count; ++n) {
                if (TextEquals(g_group_fuse_force_nodes[n].effect_name,
                               effect_name)) {
                    node = g_group_fuse_force_nodes[n].node;
                    break;
                }
            }
            GameString effect;
            if (node && g_original_effect_dispatch &&
                InitGameString(&effect, kGroupFuseForceUseAbilityEffect)) {
                g_original_effect_dispatch(&effect, objects[i], 1, node,
                                           objects[i], nullptr, false, false);
                FreeGameString(&effect);
            } else if (g_log &&
                       InterlockedIncrement(&g_group_fuse_logs) <= 64) {
                Log(kGroupFuseOwner,
                    "group fuse ForceUseAbility node missing; skipped");
            }
        } else {
            DispatchDirectStatus(objects[i], effect_name, amount, objects[i],
                                 nullptr);
        }
    }
}

void TickGroupFuses(void* character) {
    for (GroupFuseState& fuse : g_group_fuses) {
        if (fuse.caster != character || DropStaleGroupFuse(&fuse)) {
            continue;
        }
        --fuse.turns_remaining;
        if (g_log && InterlockedIncrement(&g_group_fuse_logs) <= 64) {
            char message[96];
            message[0] = 0;
            SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                       "group fuse ticked remaining=");
            AppendHex(message, cursor, sizeof(message),
                     static_cast<std::uintptr_t>(fuse.turns_remaining));
            Log(kGroupFuseOwner, message);
        }
        if (fuse.turns_remaining <= 0) {
            void* fuse_caster = fuse.caster;
            char effect_name[kIdBufSize];
            CopyIdStringInto(effect_name, sizeof(effect_name),
                             fuse.effect_name);
            const int amount = fuse.amount;
            MemoryZeroBytes(&fuse, sizeof(fuse));
            DetonateGroupFuseObjects(fuse_caster, effect_name, amount);
        }
    }
}
