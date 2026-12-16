constexpr const char* kNativeAuraComponentId = "LuckyCharmAura";
PassiveAuraBeginTurnFn g_original_passive_aura_begin_turn = nullptr;

enum class NativeAuraShape {
    Square,
    SquareWithoutCorners,
    Circle,
};

struct NativeAuraRule {
    const char* holder_passive;
    const char* status;
    int stacks_tier_1;
    int stacks_tier_2;
    int range_tier_1;
    int range_tier_2;
    bool affects_allies;
    bool affects_enemies;
    NativeAuraShape shape;
    const char* secondary_status;
    int secondary_stacks_tier_1;
    int secondary_stacks_tier_2;
    char storage[3][kIdBufSize];
    bool reverse;
    char exclude_tag[48];
    char skip_name[96];
    char cls[64];
    bool grow;
    bool hold;
    bool linger;
};

constexpr int kMaxNativeAuraRules = 64;
NativeAuraRule g_native_aura_rules[kMaxNativeAuraRules] = {};
int g_native_aura_rule_count = 0;
constexpr int kMaxNativeAuraStates = 64;
constexpr int kMaxNativeAuraTargets = 64;
struct NativeAuraState {
    void* holder;
    void* holder_identity;
    void* grid_identity;
    const NativeAuraRule* rule;
    int level;
    int target_count;
    void* targets[kMaxNativeAuraTargets];
    int target_amounts[kMaxNativeAuraTargets];
    int secondary_target_amounts[kMaxNativeAuraTargets];
    int reverse_amount;
    int reverse_secondary_amount;
    int linger_turn_ends;
};

bool ReadLiveStatusStacksByName(void* character, const char* status, int* out);
NativeAuraState g_native_aura_states[kMaxNativeAuraStates] = {};
volatile LONG g_logged_native_aura = 0;
volatile LONG g_logged_lucky_charm_binding = 0;
volatile LONG g_logged_lucky_charm_refresh = 0;
volatile LONG g_native_aura_refresh_depth = 0;
volatile LONG g_native_aura_lifecycle_depth = 0;

struct LuckyCharmAuraBinding {
    void* component;
    void* holder;
};
LuckyCharmAuraBinding g_lucky_charm_aura_bindings[kMaxNativeAuraStates] = {};

void BuildAuraRules() {
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_native_aura_rule_count < kMaxNativeAuraRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "aura")) {
            continue;
        }
        NativeAuraRule& out = g_native_aura_rules[g_native_aura_rule_count];
        if (!GetRuleArg(rule.args, "status", out.storage[1], kIdBufSize) ||
            out.storage[1][0] == 0) {
            Log(kOwner, "rules: aura needs status=");
            continue;
        }
        CopyRuleText(out.storage[0], kIdBufSize, rule.passive);
        out.holder_passive = out.storage[0];
        out.status = out.storage[1];
        out.stacks_tier_1 = RuleArgInt(rule.args, "stacks1", 1);
        out.stacks_tier_2 = RuleArgInt(rule.args, "stacks2", out.stacks_tier_1);
        out.range_tier_1 = RuleArgInt(rule.args, "range1", 1);
        out.range_tier_2 = RuleArgInt(rule.args, "range2", out.range_tier_1);
        out.affects_allies = RuleArgBool(rule.args, "allies", true);
        out.affects_enemies = RuleArgBool(rule.args, "enemies", true);
        char shape[32];
        out.shape = (GetRuleArg(rule.args, "shape", shape, sizeof(shape)) &&
                     TextEquals(shape, "square"))
                        ? NativeAuraShape::Square
                        : NativeAuraShape::SquareWithoutCorners;
        out.secondary_status = nullptr;
        if (GetRuleArg(rule.args, "secondary_status", out.storage[2],
                       kIdBufSize) &&
            out.storage[2][0] != 0) {
            out.secondary_status = out.storage[2];
        }
        out.secondary_stacks_tier_1 = RuleArgInt(rule.args, "secondary1", 0);
        out.secondary_stacks_tier_2 =
            RuleArgInt(rule.args, "secondary2", out.secondary_stacks_tier_1);
        out.reverse = RuleArgBool(rule.args, "reverse", false);
        out.exclude_tag[0] = 0;
        GetRuleArg(rule.args, "exclude_tag", out.exclude_tag,
                   sizeof(out.exclude_tag));
        out.skip_name[0] = 0;
        GetRuleArg(rule.args, "skip_name", out.skip_name, sizeof(out.skip_name));
        out.cls[0] = 0;
        GetRuleArg(rule.args, "class", out.cls, sizeof(out.cls));
        out.grow = RuleArgBool(rule.args, "grow", false);
        out.hold = RuleArgBool(rule.args, "hold", false);
        out.linger = RuleArgBool(rule.args, "linger", false);
        char circle_shape[32];
        if (GetRuleArg(rule.args, "shape", circle_shape, sizeof(circle_shape)) &&
            TextEquals(circle_shape, "circle")) {
            out.shape = NativeAuraShape::Circle;
        }
        ++g_native_aura_rule_count;
    }
}

bool DispatchNativeAuraEffect(void* target, const char* effect_name, int amount,
                              void* source) {
    if (!g_original_effect_dispatch || !target || !effect_name || amount == 0) {
        return false;
    }
    GameString effect;
    if (!InitGameString(&effect, effect_name)) {
        return false;
    }
    g_original_effect_dispatch(&effect, target, amount, nullptr, source,
                               nullptr, false, false);
    FreeGameString(&effect);
    return true;
}

bool NativeAuraHolderHas(void* character, const NativeAuraRule* rule, int* level) {
    if (!character || !rule) {
        return false;
    }
    if (rule->cls[0]) {
        if (!IsReadableAddress(static_cast<const char*>(character) + kTacticsObjectCatDataOffset,
                               sizeof(void*))) {
            return false;
        }
        const char* cat = *reinterpret_cast<const char* const*>(
            static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
        if (!cat || !IsReadableAddress(cat + kCatDataClassStringOffset, 0x20) ||
            !StdStringEquals(cat + kCatDataClassStringOffset, rule->cls)) {
            return false;
        }
    }
    if (TextEquals(rule->holder_passive, "*")) {
        if (level) *level = 1;
        return true;
    }
    return CharacterHasPassive(character, rule->holder_passive, level);
}

const NativeAuraRule* FindNativeAuraRule(const char* passive_id) {
    if (!passive_id) {
        return nullptr;
    }
    for (int i = 0; i < g_native_aura_rule_count; ++i) {
        const NativeAuraRule& rule = g_native_aura_rules[i];
        if (TextEquals(passive_id, rule.holder_passive)) {
            return &rule;
        }
    }
    return nullptr;
}

NativeAuraState* FindNativeAuraState(void* holder, bool create, const NativeAuraRule* rule = nullptr) {
    if (!holder) {
        return nullptr;
    }
    void* holder_identity = FindCharacterTacticsObject(holder);
    for (NativeAuraState& state : g_native_aura_states) {
        if (rule && state.rule && state.rule != rule) {
            continue;
        }
        if (state.holder == holder) {
            if (holder_identity && state.holder_identity &&
                holder_identity != state.holder_identity) {
                state.holder_identity = holder_identity;
                state.grid_identity = nullptr;
                state.linger_turn_ends = 0;
                state.target_count = 0;
                for (int i = 0; i < kMaxNativeAuraTargets; ++i) {
                    state.targets[i] = nullptr;
                    state.target_amounts[i] = 0;
                    state.secondary_target_amounts[i] = 0;
                }
            }
            return &state;
        }
        if (holder_identity && state.holder_identity == holder_identity) {
            state.holder = holder;
            return &state;
        }
    }
    if (!create) {
        return nullptr;
    }
    for (NativeAuraState& state : g_native_aura_states) {
        if (!state.holder) {
            state.holder = holder;
            state.holder_identity = holder_identity;
            state.grid_identity = nullptr;
            state.rule = nullptr;
            state.level = 1;
            state.target_count = 0;
            for (int i = 0; i < kMaxNativeAuraTargets; ++i) {
            state.targets[i] = nullptr;
            state.target_amounts[i] = 0;
            state.secondary_target_amounts[i] = 0;
            }
            return &state;
        }
    }
    return nullptr;
}

void ResetNativeAuraState(NativeAuraState* state) {
    if (!state) {
        return;
    }
    state->holder = nullptr;
    state->holder_identity = nullptr;
    state->grid_identity = nullptr;
    state->rule = nullptr;
    state->level = 1;
    state->target_count = 0;
    state->reverse_amount = 0;
    state->reverse_secondary_amount = 0;
    state->linger_turn_ends = 0;
    for (int i = 0; i < kMaxNativeAuraTargets; ++i) {
        state->targets[i] = nullptr;
        state->target_amounts[i] = 0;
        state->secondary_target_amounts[i] = 0;
    }
}

void ClampReverseSecondary(NativeAuraState* state) {
    if (!state || !state->rule || !state->rule->secondary_status ||
        state->reverse_secondary_amount <= 0) {
        return;
    }
    int left = 0;
    if (ReadLiveStatusStacksByName(state->holder, state->rule->secondary_status, &left) &&
        left < state->reverse_secondary_amount) {
        state->reverse_secondary_amount = left > 0 ? left : 0;
    }
}

void* ReadNativeAuraGrid(void* holder) {
    void* holder_object = FindCharacterTacticsObject(holder);
    if (!holder_object ||
        !IsReadableAddress(static_cast<const char*>(holder_object) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void**>(static_cast<char*>(holder_object) +
                                    kTacticsObjectGridOffset);
}

void ClearNativeAuraTargetLedger(NativeAuraState* state) {
    if (!state) {
        return;
    }
    state->target_count = 0;
    for (int i = 0; i < kMaxNativeAuraTargets; ++i) {
        state->targets[i] = nullptr;
        state->target_amounts[i] = 0;
        state->secondary_target_amounts[i] = 0;
    }
}

bool TargetIsOnHolderGrid(void* holder, void* target, bool any_type) {
    if (!holder || !target) {
        return false;
    }
    void* grid = ReadNativeAuraGrid(holder);
    if (!grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridWidthOffset +
                               sizeof(int),
                           sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridHeightOffset +
                               sizeof(int),
                           sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset +
                               sizeof(void*),
                           sizeof(void*))) {
        return false;
    }
    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    if (width <= 0 || width > 64 || height <= 0 || height > 64) {
        return false;
    }
    const void* cells = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells) {
        return false;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto* cell = static_cast<const char*>(cells) +
                               (y * width + x) * kGridCellStride;
            if (!IsReadableAddress(cell + kGridCellObjectsOffset +
                                       sizeof(void*),
                                   sizeof(void*)) ||
                !IsReadableAddress(cell + kGridCellObjectCountOffset +
                                       sizeof(std::uint32_t),
                                   sizeof(std::uint32_t))) {
                continue;
            }
            const void** objects = *reinterpret_cast<const void***>(
                const_cast<char*>(cell) + kGridCellObjectsOffset);
            const std::uint32_t object_count = *reinterpret_cast<
                const std::uint32_t*>(cell + kGridCellObjectCountOffset);
            if (!objects || object_count > 16 ||
                (object_count != 0 && !IsReadableAddress(
                    objects, object_count * sizeof(void*)))) {
                continue;
            }
            for (std::uint32_t i = 0; i < object_count; ++i) {
                const void* object = objects[i];
                if (!object ||
                    !IsReadableAddress(static_cast<const char*>(object) +
                                           kTacticsObjectTypeOffset + 1,
                                       1) ||
                    (!any_type &&
                     *reinterpret_cast<const unsigned char*>(
                         static_cast<const char*>(object) +
                         kTacticsObjectTypeOffset) != 3)) {
                    continue;
                }
                void* candidate = nullptr;
                if (ReadTacticsObjectCharacter(object, &candidate) &&
                    candidate == target) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool NativeAuraTargetIsOnGrid(void* holder, void* target) {
    return TargetIsOnHolderGrid(holder, target, false);
}

void RemoveNativeAuraContributions(NativeAuraState* state) {
    if (!state || !state->holder) {
        return;
    }
    if (state->rule && state->rule->reverse) {
        if (state->reverse_amount != 0) {
            DispatchNativeAuraEffect(state->holder, state->rule->status,
                                     -state->reverse_amount, state->holder);
        }
        ClampReverseSecondary(state);
        if (state->rule->secondary_status &&
            state->reverse_secondary_amount != 0) {
            DispatchNativeAuraEffect(state->holder, state->rule->secondary_status,
                                     -state->reverse_secondary_amount,
                                     state->holder);
        }
        state->reverse_amount = 0;
        state->reverse_secondary_amount = 0;
        state->linger_turn_ends = 0;
    }
    for (int i = 0; i < state->target_count; ++i) {
        void* target = state->targets[i];
        if (!target || !NativeAuraTargetIsOnGrid(state->holder, target)) {
            continue;
        }
        DispatchNativeAuraEffect(target, state->rule ? state->rule->status
                                                      : nullptr,
                                 -state->target_amounts[i], state->holder);
        if (state->rule && state->rule->secondary_status) {
            DispatchNativeAuraEffect(
                target, state->rule->secondary_status,
                -state->secondary_target_amounts[i], state->holder);
        }
    }
    ClearNativeAuraTargetLedger(state);
}

bool NativeAuraContains(void* const* targets, int count, void* target) {
    if (!targets || count < 0 || count > kMaxNativeAuraTargets || !target) {
        return false;
    }
    for (int i = 0; i < count; ++i) {
        if (targets[i] == target) {
            return true;
        }
    }
    return false;
}

bool CollectNativeAuraTargets(void* holder, const NativeAuraRule* rule,
                              int level, void** targets, int capacity,
                              int* count_out) {
    if (!holder || !rule || !targets || capacity <= 0) {
        return false;
    }
    void* holder_object = FindCharacterTacticsObject(holder);
    if (!holder_object ||
        !IsReadableAddress(static_cast<const char*>(holder_object) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        return false;
    }
    BoardPosition holder_position;
    if (!ReadTacticsPosition(holder_object, &holder_position)) {
        return false;
    }
    void* grid = *reinterpret_cast<void**>(
        static_cast<char*>(holder_object) + kTacticsObjectGridOffset);
    if (!grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridHeightOffset +
                               sizeof(int),
                           sizeof(int))) {
        return false;
    }
    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    if (width <= 0 || width > 64 || height <= 0 || height > 64 ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset +
                               sizeof(void*),
                           sizeof(void*))) {
        return false;
    }
    const void* cells = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells) {
        return false;
    }
    const int range = level >= 2 ? rule->range_tier_2 : rule->range_tier_1;
    if (range <= 0) {
        return false;
    }

    int min_x = holder_position.x - range;
    int max_x = holder_position.x + range;
    int min_y = holder_position.y - range;
    int max_y = holder_position.y + range;
    if (min_x < 0) min_x = 0;
    if (min_y < 0) min_y = 0;
    if (max_x >= width) max_x = width - 1;
    if (max_y >= height) max_y = height - 1;
    if (min_x > max_x || min_y > max_y) {
        if (count_out) {
            *count_out = 0;
        }
        return true;
    }

    int count = 0;
    for (int y = min_y; y <= max_y && count < capacity; ++y) {
        for (int x = min_x; x <= max_x && count < capacity; ++x) {
            const auto* cell = static_cast<const char*>(cells) +
                               (y * width + x) * kGridCellStride;
            if (!IsReadableAddress(cell + kGridCellObjectsOffset +
                                       sizeof(void*),
                                   sizeof(void*)) ||
                !IsReadableAddress(cell + kGridCellObjectCountOffset +
                                       sizeof(std::uint32_t),
                                   sizeof(std::uint32_t))) {
                continue;
            }
            const void** objects = *reinterpret_cast<const void***>(
                const_cast<char*>(cell) + kGridCellObjectsOffset);
            const std::uint32_t object_count = *reinterpret_cast<
                const std::uint32_t*>(cell + kGridCellObjectCountOffset);
            if (!objects || object_count > 16 ||
                (object_count != 0 && !IsReadableAddress(
                    objects, object_count * sizeof(void*)))) {
                continue;
            }
            for (std::uint32_t i = 0; i < object_count && count < capacity;
                 ++i) {
                const void* object = objects[i];
                if (!object ||
                    !IsReadableAddress(static_cast<const char*>(object) +
                                           kTacticsObjectTypeOffset + 1,
                                       1) ||
                    *reinterpret_cast<const unsigned char*>(
                        static_cast<const char*>(object) +
                        kTacticsObjectTypeOffset) != 3) {
                    continue;
                }
                void* target = nullptr;
                BoardPosition target_position;
                if (!ReadTacticsObjectCharacter(object, &target) ||
                    target == holder ||
                    !ReadTacticsPosition(object, &target_position) ||
                    NativeAuraContains(targets, count, target)) {
                    continue;
                }
                int dx = target_position.x - holder_position.x;
                int dy = target_position.y - holder_position.y;
                if (dx < 0) {
                    dx = -dx;
                }
                if (dy < 0) {
                    dy = -dy;
                }
                if (dx > range || dy > range ||
                    (rule->shape == NativeAuraShape::SquareWithoutCorners &&
                     dx == range && dy == range) ||
                    (rule->shape == NativeAuraShape::Circle &&
                     dx * dx + dy * dy > range * range + range)) {
                    continue;
                }
                const bool is_enemy =
                    g_vanilla_character_is_enemy &&
                    g_vanilla_character_is_enemy(holder, target, 0);
                if ((is_enemy && !rule->affects_enemies) ||
                    (!is_enemy && !rule->affects_allies)) {
                    continue;
                }
                if (rule->skip_name[0] &&
                    StdStringEquals(static_cast<const char*>(target) + 0x248,
                                    rule->skip_name)) {
                    continue;
                }
                if (rule->exclude_tag[0] &&
                    CharacterHasStrictTag(target, rule->exclude_tag)) {
                    continue;
                }
                targets[count++] = target;
            }
        }
    }
    if (count_out) {
        *count_out = count;
    }
    return true;
}

void RefreshNativeAuraState(NativeAuraState* state) {
    const bool entered =
        InterlockedIncrement(&g_native_aura_refresh_depth) == 1;
    if (!entered) {
        InterlockedDecrement(&g_native_aura_refresh_depth);
        return;
    }
    if (!state || !state->holder || !state->rule) {
        InterlockedDecrement(&g_native_aura_refresh_depth);
        return;
    }
    void* current_grid = ReadBattleKey(state->holder);
    if (current_grid && state->grid_identity &&
        current_grid != state->grid_identity) {
        RemoveNativeAuraContributions(state);
    }
    if (current_grid) {
        state->grid_identity = current_grid;
    }
    int detected_level = 1;
    if (!NativeAuraHolderHas(state->holder, state->rule, &detected_level)) {
        RemoveNativeAuraContributions(state);
        ResetNativeAuraState(state);
        InterlockedDecrement(&g_native_aura_refresh_depth);
        return;
    }
    state->level = detected_level >= 2 ? 2 : 1;
    const int amount = state->level >= 2 ? state->rule->stacks_tier_2
                                         : state->rule->stacks_tier_1;
    if (amount <= 0 || state->rule->grow) {
        InterlockedDecrement(&g_native_aura_refresh_depth);
        return;
    }
    void* new_targets[kMaxNativeAuraTargets];
    for (int i = 0; i < kMaxNativeAuraTargets; ++i) {
        new_targets[i] = nullptr;
    }
    int new_count = 0;
    if (!CollectNativeAuraTargets(state->holder, state->rule, state->level,
                                  new_targets, kMaxNativeAuraTargets,
                                  &new_count)) {
        InterlockedDecrement(&g_native_aura_refresh_depth);
        return;
    }
    if (state->rule->reverse) {
        if (new_count > 0 && state->rule->linger) {
            state->linger_turn_ends = 1;
        }
        const int want = (new_count > 0 || state->linger_turn_ends > 0) ? amount : 0;
        ClampReverseSecondary(state);
        const int want_secondary =
            (new_count > 0 && state->rule->secondary_status)
                ? (state->level >= 2 ? state->rule->secondary_stacks_tier_2
                                     : state->rule->secondary_stacks_tier_1)
                : 0;
        if (want != state->reverse_amount) {
            DispatchNativeAuraEffect(state->holder, state->rule->status,
                                     want - state->reverse_amount,
                                     state->holder);
            state->reverse_amount = want;
        }
        if (state->rule->secondary_status &&
            want_secondary != state->reverse_secondary_amount) {
            DispatchNativeAuraEffect(
                state->holder, state->rule->secondary_status,
                want_secondary - state->reverse_secondary_amount, state->holder);
            state->reverse_secondary_amount = want_secondary;
        }
        InterlockedDecrement(&g_native_aura_refresh_depth);
        return;
    }
    const NativeAuraState old = *state;
    for (int i = 0; i < state->target_count; ++i) {
        if (!NativeAuraContains(new_targets, new_count, state->targets[i]) &&
            NativeAuraTargetIsOnGrid(state->holder, state->targets[i])) {
            DispatchNativeAuraEffect(state->targets[i], state->rule->status,
                                     -state->target_amounts[i], state->holder);
            if (state->rule->secondary_status) {
                DispatchNativeAuraEffect(
                    state->targets[i], state->rule->secondary_status,
                    -state->secondary_target_amounts[i], state->holder);
            }
        }
    }
    int new_amounts[kMaxNativeAuraTargets];
    int new_secondary_amounts[kMaxNativeAuraTargets];
    for (int i = 0; i < kMaxNativeAuraTargets; ++i) {
        new_amounts[i] = 0;
        new_secondary_amounts[i] = 0;
    }
    for (int i = 0; i < new_count; ++i) {
        int old_index = -1;
        for (int j = 0; j < old.target_count; ++j) {
            if (old.targets[j] == new_targets[i]) {
                old_index = j;
                break;
            }
        }
        if (old_index < 0) {
            DispatchNativeAuraEffect(new_targets[i], state->rule->status,
                                     amount, state->holder);
            if (state->rule->secondary_status) {
                const int secondary_amount =
                    state->level >= 2
                        ? state->rule->secondary_stacks_tier_2
                        : state->rule->secondary_stacks_tier_1;
                DispatchNativeAuraEffect(new_targets[i],
                                         state->rule->secondary_status,
                                         secondary_amount, state->holder);
                new_secondary_amounts[i] = secondary_amount;
            }
            new_amounts[i] = amount;
        } else if (old.target_amounts[old_index] != amount) {
            DispatchNativeAuraEffect(
                new_targets[i], state->rule->status,
                amount - old.target_amounts[old_index], state->holder);
            if (state->rule->secondary_status) {
                const int new_secondary_amount =
                    state->level >= 2
                        ? state->rule->secondary_stacks_tier_2
                        : state->rule->secondary_stacks_tier_1;
                DispatchNativeAuraEffect(
                    new_targets[i], state->rule->secondary_status,
                    new_secondary_amount -
                        old.secondary_target_amounts[old_index],
                    state->holder);
                new_secondary_amounts[i] = new_secondary_amount;
            }
            new_amounts[i] = amount;
        } else {
            new_amounts[i] = old.target_amounts[old_index];
            new_secondary_amounts[i] =
                old.secondary_target_amounts[old_index];
        }
        state->targets[i] = new_targets[i];
        state->target_amounts[i] = new_amounts[i];
        state->secondary_target_amounts[i] = new_secondary_amounts[i];
    }
    for (int i = new_count; i < kMaxNativeAuraTargets; ++i) {
        state->targets[i] = nullptr;
        state->target_amounts[i] = 0;
        state->secondary_target_amounts[i] = 0;
    }
    state->target_count = new_count;
    InterlockedDecrement(&g_native_aura_refresh_depth);
}

void RefreshNativeAuras() {
    ProfileScope profile_scope(kProfRefreshAuras);
    for (NativeAuraState& state : g_native_aura_states) {
        if (state.holder && state.rule) {
            RefreshNativeAuraState(&state);
        }
    }
}

void NativeAuraLingerTurnEnd(void* character) {
    FindNativeAuraState(character, false);
    for (NativeAuraState& state : g_native_aura_states) {
        if (!character || state.holder != character || !state.rule || !state.rule->reverse || !state.rule->linger) {
            continue;
        }
        if (state.linger_turn_ends > 0) {
            --state.linger_turn_ends;
        }
        RefreshNativeAuraState(&state);
    }
}

void RefreshNativeAurasOf(void* character) {
    for (NativeAuraState& state : g_native_aura_states) {
        if (character && state.holder == character && state.rule) {
            RefreshNativeAuraState(&state);
        }
    }
}

void RememberLuckyCharmAuraBinding(void* component, void* holder) {
    if (!component) {
        return;
    }
    for (LuckyCharmAuraBinding& binding : g_lucky_charm_aura_bindings) {
        if (binding.component == component) {
            binding.holder = holder;
            return;
        }
    }
    for (LuckyCharmAuraBinding& binding : g_lucky_charm_aura_bindings) {
        if (!binding.component) {
            binding.component = component;
            binding.holder = holder;
            return;
        }
    }
}

bool HasLuckyCharmAuraBinding(void* component) {
    if (!component) {
        return false;
    }
    for (const LuckyCharmAuraBinding& binding : g_lucky_charm_aura_bindings) {
        if (binding.component == component) {
            return true;
        }
    }
    return false;
}

void* FindLuckyCharmAuraBinding(void* component) {
    if (!component) {
        return nullptr;
    }
    for (const LuckyCharmAuraBinding& binding : g_lucky_charm_aura_bindings) {
        if (binding.component == component) {
            return binding.holder;
        }
    }
    return nullptr;
}

void RegisterNativeAuraHolder(void* character, const char* passive_id);

void __fastcall Hook_PassiveAuraBeginTurn(void* passive, void* character) {
    ProfileScope profile_scope(kProfPassiveAuraBeginTurn);
    PassiveAuraBeginTurnFn original = g_original_passive_aura_begin_turn;
    if (!original) {
        return;
    }
    const LONG depth = InterlockedIncrement(&g_native_aura_lifecycle_depth);
    if (depth != 1) {
        InterlockedDecrement(&g_native_aura_lifecycle_depth);
        return;
    }
    original(passive, character);
    void* holder = FindLuckyCharmAuraBinding(passive);
    NativeAuraState* state = nullptr;
    if (!holder && HasLuckyCharmAuraBinding(passive) && character) {
        if (!FindNativeAuraState(character, false)) {
            RegisterNativeAuraHolder(character, nullptr);
        }
        RememberLuckyCharmAuraBinding(passive, character);
        holder = character;
        LogOnce(&g_logged_lucky_charm_binding, kSculptureOwner,
                "bound LuckyCharmAura to lifecycle Character");
    }
    if (holder) {
        state = FindNativeAuraState(holder, true);
        if (state) {
            LogOnce(&g_logged_lucky_charm_refresh, kSculptureOwner,
                    "bound LuckyCharmAura state from AuraBeginTurn");
        }
    }
    if (state) {
        RefreshNativeAurasOf(holder);
    }
    InterlockedDecrement(&g_native_aura_lifecycle_depth);
}

void RegisterNativeAuraHolder(void* character, const char* passive_id) {
    ProfileScope profile_scope(kProfAuraRegister);
    if (!character) {
        return;
    }
    const NativeAuraRule* rule = FindNativeAuraRule(passive_id);
    int detected_level = 1;
    if (!rule && passive_id &&
        !TextEquals(passive_id, kNativeAuraComponentId)) {
        return;
    }
    if (!rule) {
        for (int i = 0; i < g_native_aura_rule_count; ++i) {
            const NativeAuraRule& candidate = g_native_aura_rules[i];
            detected_level = 1;
            if (!NativeAuraHolderHas(character, &candidate, &detected_level)) {
                continue;
            }
            NativeAuraState* state = FindNativeAuraState(character, true, &candidate);
            if (state) {
                state->rule = &candidate;
                state->level = detected_level >= 2 ? 2 : 1;
                LogOnce(&g_logged_native_aura, kSculptureOwner,
                        "installed native configurable aura state");
            }
        }
        return;
    }
    NativeAuraState* state = FindNativeAuraState(character, true, rule);
    if (!state) {
        return;
    }
    state->rule = rule;
    if (FindNativeAuraRule(passive_id)) {
        detected_level = 1;
        if (CharacterHasPassive(character, passive_id, &detected_level)) {
            state->level = detected_level >= 2 ? 2 : 1;
        }
    } else if (detected_level >= 2) {
        state->level = 2;
    }
    LogOnce(&g_logged_native_aura, kSculptureOwner,
            "installed native configurable aura state");
}

int ReadStatusStacks(void* character, const char* status);
bool FollowUpCharacterAlive(const void* character);

struct AuraGrowTouch {
    void* unit;
    void* battle;
    const NativeAuraRule* rule;
};
constexpr int kMaxAuraGrowTouches = 64;
AuraGrowTouch g_aura_grow_touches[kMaxAuraGrowTouches] = {};
int g_aura_grow_touch_next = 0;
void* g_aura_grow_turn_unit = nullptr;
int g_aura_grow_before[kMaxNativeAuraRules] = {};
volatile LONG g_logged_aura_grow = 0;
volatile LONG g_logged_aura_hold = 0;

bool AuraGrowTouched(void* unit, void* battle, const NativeAuraRule* rule) {
    for (const AuraGrowTouch& touch : g_aura_grow_touches) {
        if (touch.unit == unit && touch.battle == battle && touch.rule == rule) {
            return true;
        }
    }
    return false;
}

void AuraGrowNoteTouch(void* unit, void* battle, const NativeAuraRule* rule) {
    if (AuraGrowTouched(unit, battle, rule)) {
        return;
    }
    int slot = -1;
    for (int i = 0; i < kMaxAuraGrowTouches; ++i) {
        if (!g_aura_grow_touches[i].unit || g_aura_grow_touches[i].battle != battle) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        slot = g_aura_grow_touch_next;
        g_aura_grow_touch_next = (slot + 1) % kMaxAuraGrowTouches;
    }
    g_aura_grow_touches[slot] = {unit, battle, rule};
}

void NativeAuraGrowBeforeTurn(void* character) {
    g_aura_grow_turn_unit = nullptr;
    bool any = false;
    for (int r = 0; r < g_native_aura_rule_count; ++r) {
        const NativeAuraRule& rule = g_native_aura_rules[r];
        g_aura_grow_before[r] = rule.grow ? ReadStatusStacks(character, rule.status) : 0;
        any = any || rule.grow;
    }
    if (any) {
        g_aura_grow_turn_unit = character;
    }
}

void NativeAuraGrowAfterTurn(void* character) {
    if (!character || character != g_aura_grow_turn_unit) {
        return;
    }
    g_aura_grow_turn_unit = nullptr;
    if (!FollowUpCharacterAlive(character)) {
        return;
    }
    void* battle = ReadBattleKey(character);
    for (int r = 0; r < g_native_aura_rule_count; ++r) {
        const NativeAuraRule* rule = &g_native_aura_rules[r];
        if (!rule->grow) {
            continue;
        }
        if (rule->hold && g_aura_grow_before[r] > 0 && AuraGrowTouched(character, battle, rule)) {
            DispatchNativeAuraEffect(character, rule->status, 1, character);
            LogOnce(&g_logged_aura_hold, kSculptureOwner, "aura hold: gave back the stack a turn start took");
        }
        for (NativeAuraState& state : g_native_aura_states) {
            if (state.rule != rule || !state.holder || state.holder == character ||
                ReadBattleKey(state.holder) != battle || !FollowUpCharacterAlive(state.holder)) {
                continue;
            }
            int level = 1;
            if (!NativeAuraHolderHas(state.holder, rule, &level)) {
                continue;
            }
            level = level >= 2 ? 2 : 1;
            void* targets[kMaxNativeAuraTargets] = {};
            int count = 0;
            if (!CollectNativeAuraTargets(state.holder, rule, level, targets, kMaxNativeAuraTargets,
                                          &count) ||
                !NativeAuraContains(targets, count, character)) {
                continue;
            }
            const int amount = level >= 2 ? rule->stacks_tier_2 : rule->stacks_tier_1;
            if (amount > 0) {
                DispatchNativeAuraEffect(character, rule->status, amount, state.holder);
                AuraGrowNoteTouch(character, battle, rule);
                LogOnce(&g_logged_aura_grow, kSculptureOwner, "aura grow: a unit inside gained stacks");
            }
            break;
        }
    }
}
