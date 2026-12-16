constexpr int kMaxPhaseRules = 4;
constexpr int kMaxPhaseStates = 16;
constexpr int kMaxPhases = 8;

struct PhaseRule {
    char owner[kIdBufSize];
    char cls[64];
    int phases;
    int turns;
    int start;
    char status[kIdBufSize];
    char cast[kMaxPhases][kIdBufSize];
    char screen[kIdBufSize];
    char shader[16];
    char texture[32];
    int fade;
};
PhaseRule g_phase_rules[kMaxPhaseRules] = {};
int g_phase_rule_count = 0;

struct PhaseState {
    void* character;
    void* battle;
    int rule;
    int phase;
    int turns;
    int status_given;
    std::uint64_t generation;
};
PhaseState g_phase_states[kMaxPhaseStates] = {};
void* g_phase_scanned_battle = nullptr;

struct PhasePendingCast {
    void* unit;
    void* battle;
    void* node;
};
PhasePendingCast g_phase_pending_casts[kMaxPhaseStates] = {};
int g_phase_pending_next = 0;
std::uint32_t g_phase_seed = 0;

volatile LONG g_logged_phase_start = 0;
volatile LONG g_logged_phase_turn = 0;
volatile LONG g_logged_phase_advance = 0;
volatile LONG g_logged_phase_cast = 0;
volatile LONG g_logged_phase_cast_missing = 0;
volatile LONG g_logged_phase_status = 0;
volatile LONG g_phase_logs = 0;

void PhaseScreenTryAdd();

void BuildPhaseRules() {
    g_phase_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_phase_rule_count < kMaxPhaseRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "phase_cycle")) {
            continue;
        }
        PhaseRule& out = g_phase_rules[g_phase_rule_count];
        out = {};
        CopyRuleText(out.owner, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "class", out.cls, sizeof(out.cls));
        out.phases = RuleArgInt(rule.args, "phases", 4);
        out.phases = out.phases < 1 ? 1 : (out.phases > kMaxPhases ? kMaxPhases : out.phases);
        out.turns = RuleArgInt(rule.args, "turns", 2);
        out.turns = out.turns < 0 ? 0 : out.turns;
        out.start = RuleArgInt(rule.args, "start", 0);
        out.start = out.start < 0 || out.start > out.phases ? 0 : out.start;
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        for (int p = 0; p < out.phases; ++p) {
            char key[16];
            wsprintfA(key, "phase%d", p + 1);
            GetRuleArg(rule.args, key, out.cast[p], sizeof(out.cast[p]));
        }
        GetRuleArg(rule.args, "screen", out.screen, sizeof(out.screen));
        GetRuleArg(rule.args, "shader", out.shader, sizeof(out.shader));
        GetRuleArg(rule.args, "texture", out.texture, sizeof(out.texture));
        out.fade = RuleArgInt(rule.args, "fade", 1500);
        out.fade = out.fade < 1 ? 1 : out.fade;
        ++g_phase_rule_count;
    }
    for (PhaseState& state : g_phase_states) {
        state = {};
    }
    g_phase_scanned_battle = nullptr;
}

int PhaseRandom(int below) {
    if (below <= 1) {
        return 0;
    }
    if (!g_phase_seed) {
        g_phase_seed = GetTickCount() | 1;
    }
    g_phase_seed = g_phase_seed * 1103515245u + 12345u;
    return static_cast<int>((g_phase_seed >> 16) % static_cast<std::uint32_t>(below));
}

int FindPhaseRule(void* character) {
    if (g_phase_rule_count == 0 || !character ||
        !IsReadableAddress(static_cast<const char*>(character) + kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return -1;
    }
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
    const bool class_readable = cat && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20);
    for (int i = 0; i < g_phase_rule_count; ++i) {
        const PhaseRule& rule = g_phase_rules[i];
        if (rule.cls[0] &&
            (!class_readable || !StdStringEquals(cat + kCatDataClassStringOffset, rule.cls))) {
            continue;
        }
        if (!TextEquals(rule.owner, "*") && !OwnerHasId(character, rule.owner)) {
            continue;
        }
        return i;
    }
    return -1;
}

PhaseState* FindPhaseState(void* character, bool create) {
    if (!character || g_phase_rule_count == 0) {
        return nullptr;
    }
    void* battle = ReadBattleKey(character);
    for (PhaseState& state : g_phase_states) {
        if (state.character != character) {
            continue;
        }
        if (!MeterOwnerEnabled(character, g_phase_rules[state.rule].owner)) return nullptr;
        if (state.battle != battle) {
            if (!create) {
                return nullptr;
            }
            const int rule = FindPhaseRule(character);
            state = {};
            if (rule < 0) {
                return nullptr;
            }
            state.character = character;
            state.battle = battle;
            state.rule = rule;
            ReadCharacterGeneration(character, &state.generation);
        }
        return &state;
    }
    if (!create) {
        return nullptr;
    }
    const int rule = FindPhaseRule(character);
    if (rule < 0) {
        return nullptr;
    }
    PhaseState* slot = nullptr;
    for (PhaseState& state : g_phase_states) {
        if (!state.character) {
            slot = &state;
            break;
        }
    }
    if (!slot) {
        for (PhaseState& state : g_phase_states) {
            if (state.battle != battle) {
                slot = &state;
                break;
            }
        }
    }
    if (!slot) {
        return nullptr;
    }
    *slot = {};
    slot->character = character;
    slot->battle = battle;
    slot->rule = rule;
    ReadCharacterGeneration(character, &slot->generation);
    return slot;
}

void LogPhase(const char* what, const PhaseState* state) {
    if (!g_log || !state || InterlockedIncrement(&g_phase_logs) > 64) {
        return;
    }
    char text[128];
    wsprintfA(text, "phase_cycle: %s (now phase %d)", what, state->phase);
    Log(kOwner, text);
}

void PhaseSyncStatus(PhaseState* state, void* character) {
    const PhaseRule& rule = g_phase_rules[state->rule];
    if (!rule.status[0]) {
        return;
    }
    const int delta = state->phase - state->status_given;
    if (delta != 0) {
        DispatchStatusThroughChain(character, rule.status, delta, character);
    }
    state->status_given = state->phase;
    LogOnce(&g_logged_phase_status, kOwner, "phase_cycle: the phase changed its status= stacks");
}

void RunPhaseCast(std::uintptr_t payload) {
    PhasePendingCast& entry = g_phase_pending_casts[payload % kMaxPhaseStates];
    void* unit = entry.unit;
    void* node = entry.node;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
        return;
    }
    DispatchEffectNode(unit, "ForceUseAbility", node);
    LogOnce(&g_logged_phase_cast, kOwner, "phase_cycle: a phase's ability was cast");
}

void PhaseQueueCast(PhaseState* state, void* character) {
    const PhaseRule& rule = g_phase_rules[state->rule];
    const char* id = rule.cast[state->phase - 1];
    if (!id[0]) {
        return;
    }
    const void* gon = AbilityDefinitionGon(id);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) == 0) {
        LogOnce(&g_logged_phase_cast_missing, kOwner,
                "phase_cycle: a phase ability is missing or has no self_force field");
        return;
    }
    const int slot = g_phase_pending_next;
    g_phase_pending_next = (slot + 1) % kMaxPhaseStates;
    g_phase_pending_casts[slot].unit = character;
    g_phase_pending_casts[slot].battle = state->battle;
    g_phase_pending_casts[slot].node = node;
    if (!QueueGameCallback(character, &RunPhaseCast, static_cast<std::uintptr_t>(slot))) {
        RunPhaseCast(static_cast<std::uintptr_t>(slot));
    }
}

void PhaseSet(PhaseState* state, void* character, int phase) {
    state->phase = phase;
    state->turns = 0;
    PhaseSyncStatus(state, character);
    PhaseQueueCast(state, character);
}

void PhaseAdvance(PhaseState* state, void* character, int steps) {
    const int phases = g_phase_rules[state->rule].phases;
    if (steps <= 0 || state->phase <= 0) {
        return;
    }
    PhaseSet(state, character, (state->phase - 1 + steps) % phases + 1);
}

void PhaseEnterStart(PhaseState* state, void* character) {
    if (!state || state->phase > 0) {
        return;
    }
    const PhaseRule& rule = g_phase_rules[state->rule];
    PhaseSet(state, character, rule.start > 0 ? rule.start : 1 + PhaseRandom(rule.phases));
    LogOnce(&g_logged_phase_start, kOwner, "phase_cycle: an owner got its start phase");
    LogPhase("battle start", state);
}

void PhaseCycleTurnBegin(void* character) {
    if (g_phase_rule_count == 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (battle && battle != g_phase_scanned_battle) {
        g_phase_scanned_battle = battle;
        constexpr int kMaxUnits = 64;
        void* units[kMaxUnits] = {};
        const int n = CollectBoardUnits(character, units, kMaxUnits);
        for (int i = 0; i < n; ++i) {
            PhaseEnterStart(FindPhaseState(units[i], true), units[i]);
        }
    }
    PhaseState* state = FindPhaseState(character, true);
    PhaseScreenTryAdd();
    if (!state) {
        return;
    }
    if (state->phase == 0) {
        PhaseEnterStart(state, character);
    }
    const PhaseRule& rule = g_phase_rules[state->rule];
    if (rule.turns <= 0) {
        return;
    }
    state->turns += 1;
    if (state->turns < rule.turns) {
        return;
    }
    PhaseAdvance(state, character, 1);
    LogOnce(&g_logged_phase_turn, kOwner, "phase_cycle: turns= reached, the next phase started");
    LogPhase("turn begin", state);
}

void PhaseStepsFor(void* caster, int steps) {
    PhaseState* state = g_phase_rule_count > 0 && steps > 0 ? FindPhaseState(caster, true) : nullptr;
    if (!state) {
        return;
    }
    PhaseEnterStart(state, caster);
    PhaseAdvance(state, caster, steps);
    LogOnce(&g_logged_phase_advance, kOwner, "phase_cycle: NextPhase moved the phase on");
    LogPhase("NextPhase", state);
}
