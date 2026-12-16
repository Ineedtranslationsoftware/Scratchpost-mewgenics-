constexpr int kCombatButtonDisabledState = 4;
constexpr int kMaxCombatAbilitySlots = 128;
constexpr const char* kCombatEndTurnButtonType = "Combat_EndTurnButton";
constexpr const char* kCombatActionButtonTypes[] = {
    "Combat_MoveButton",
    "Combat_AttackButton",
    "Combat_SpellButton",
    "Combat_ItemButton",
    "Combat_PassiveButton",
    kCombatEndTurnButtonType,
};

AbilityAvailabilityFn g_original_ability_availability = nullptr;
constexpr const char* kFollowUpAbilityFieldName = "follow_up_ability";
constexpr int kMaxFollowUpAbilities = 128;
constexpr int kMaxPendingFollowUps = 64;

struct FollowUpAbilityEntry {
    const void* ability;
    char follow_up_id[kIdBufSize];
};
FollowUpAbilityEntry g_follow_up_abilities[kMaxFollowUpAbilities] = {};
volatile LONG g_follow_up_ability_count = 0;

struct PendingFollowUpState {
    void* caster;
    void* target;
    const void* source_ability;
    char follow_up_id[kIdBufSize];
    bool needs_grapple;
    ULONGLONG checked_at;
    bool live;
};
constexpr ULONGLONG kFollowUpRecheckMs = 200;
PendingFollowUpState g_pending_follow_ups[kMaxPendingFollowUps] = {};
volatile LONG g_logged_follow_up_button = 0;
volatile LONG g_follow_up_button_scan_logs = 0;

const FollowUpAbilityEntry* FindFollowUpAbility(const void* ability) {
    if (!ability) {
        return nullptr;
    }
    const LONG count = InterlockedCompareExchange(
        &g_follow_up_ability_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_follow_up_abilities[i].ability == AbilityDefinitionKey(ability)) {
            return &g_follow_up_abilities[i];
        }
    }
    return nullptr;
}

void RegisterFollowUpAbility(const void* ability) {
    if (!ability || !g_gon_get_field || !g_string_assign ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    char follow_up_id[kIdBufSize];
    if (!gon || !ReadGonFieldString(gon, kFollowUpAbilityFieldName,
                                    follow_up_id, sizeof(follow_up_id)) ||
        follow_up_id[0] == 0) {
        return;
    }

    const LONG count = InterlockedCompareExchange(
        &g_follow_up_ability_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_follow_up_abilities[i].ability == AbilityDefinitionKey(ability)) {
            MemoryZeroBytes(g_follow_up_abilities[i].follow_up_id,
                            sizeof(g_follow_up_abilities[i].follow_up_id));
            MemoryCopyBytes(g_follow_up_abilities[i].follow_up_id,
                            follow_up_id, StringLength(follow_up_id) + 1);
            return;
        }
    }
    if (count >= kMaxFollowUpAbilities) {
        return;
    }
    g_follow_up_abilities[count].ability = AbilityDefinitionKey(ability);
    MemoryCopyBytes(g_follow_up_abilities[count].follow_up_id, follow_up_id,
                    StringLength(follow_up_id) + 1);
    InterlockedExchange(&g_follow_up_ability_count, count + 1);
}

PendingFollowUpState* FindPendingFollowUp(void* caster) {
    if (!caster) {
        return nullptr;
    }
    for (PendingFollowUpState& state : g_pending_follow_ups) {
        if (state.caster == caster) {
            return &state;
        }
    }
    return nullptr;
}

void ClearPendingFollowUp(void* caster) {
    PendingFollowUpState* state = FindPendingFollowUp(caster);
    if (!state) {
        return;
    }
    MemoryZeroBytes(state, sizeof(*state));
}

bool FollowUpCharacterAlive(const void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kCharacterCurrentHealthOffset,
                           sizeof(int))) {
        return false;
    }
    return *reinterpret_cast<const int*>(static_cast<const char*>(character) +
                                         kCharacterCurrentHealthOffset) > 0;
}

bool PendingFollowUpTargetAlive(const PendingFollowUpState& state) {
    if (!FollowUpCharacterAlive(state.caster) ||
        !FollowUpCharacterAlive(state.target)) {
        return false;
    }
    return !state.needs_grapple || !g_native_status_component_query ||
           !g_native_game_free ||
           NativeCharacterHasStatus(state.target, kGrappledStatusComponentId);
}

bool PendingFollowUpLiveCached(PendingFollowUpState* state) {
    if (!state || !state->caster) {
        return false;
    }
    if (!FollowUpCharacterAlive(state->caster) ||
        !FollowUpCharacterAlive(state->target)) {
        MemoryZeroBytes(state, sizeof(*state));
        return false;
    }
    const ULONGLONG now = GetTickCount64();
    if (state->checked_at == 0 || now - state->checked_at >= kFollowUpRecheckMs) {
        state->live = PendingFollowUpTargetAlive(*state);
        state->checked_at = now;
    }
    if (!state->live) {
        MemoryZeroBytes(state, sizeof(*state));
        return false;
    }
    return true;
}

bool IsPendingFollowUp(void* caster) {
    PendingFollowUpState* state = FindPendingFollowUp(caster);
    if (!state) {
        return false;
    }
    if (!PendingFollowUpTargetAlive(*state)) {
        ClearPendingFollowUp(caster);
        return false;
    }
    return true;
}

PendingFollowUpState* FindAnyPendingFollowUp() {
    PendingFollowUpState* state = FindPendingFollowUp(g_current_turn_character);
    return PendingFollowUpLiveCached(state) ? state : nullptr;
}

void ClearAllPendingFollowUps() {
    MemoryZeroBytes(g_pending_follow_ups, sizeof(g_pending_follow_ups));
}

bool IsCombatActionButton(const void* button) {
    if (!button) {
        return false;
    }
    for (const char* type : kCombatActionButtonTypes) {
        if (StdStringEquals(static_cast<const char*>(button) +
                                kCombatButtonTypeOffset,
                            type)) {
            return true;
        }
    }
    return false;
}

struct CombatButtonAbilityInfo {
    int slot;
    int mode;
    int state_kind;
    void* ability;
};

bool ReadCombatButtonAbilityInfo(void* combat_menu, void* button,
                                 CombatButtonAbilityInfo* out) {
    if (!combat_menu || !button || !out) {
        return false;
    }
    out->slot = -1;
    out->mode = -1;
    out->state_kind = -1;
    out->ability = nullptr;
    if (IsReadableAddress(static_cast<const char*>(button) +
                               kCombatButtonModeOffset,
                           sizeof(int))) {
        out->mode = *reinterpret_cast<const int*>(static_cast<const char*>(button) +
                                                  kCombatButtonModeOffset);
    }
    char* state = nullptr;
    if (out->mode == 1) {
        if (!IsReadableAddress(static_cast<const char*>(button) +
                                   kCombatButtonAbilitySlotOffset,
                               sizeof(int))) {
            return false;
        }
        out->slot = *reinterpret_cast<const int*>(
            static_cast<const char*>(button) + kCombatButtonAbilitySlotOffset);
        if (out->slot < 0 || out->slot >= kMaxCombatAbilitySlots) {
            return false;
        }
        if (!IsReadableAddress(static_cast<const char*>(combat_menu) +
                                   kCombatMenuAbilityStatesOffset,
                               sizeof(void*))) {
            return false;
        }
        void* state_base = *reinterpret_cast<void**>(
            static_cast<char*>(combat_menu) + kCombatMenuAbilityStatesOffset);
        if (!state_base) {
            return false;
        }
        state = static_cast<char*>(state_base) +
                static_cast<SIZE_T>(out->slot) * kCombatAbilityStateStride;
    } else {
        state = static_cast<char*>(combat_menu) + 0x38;
    }
    if (!IsReadableAddress(state, 0x10)) {
        return false;
    }
    out->state_kind = *reinterpret_cast<const int*>(state);
    if (out->state_kind == 1 && IsReadableAddress(state + 0x08, sizeof(void*))) {
        out->ability = *reinterpret_cast<void**>(state + 0x08);
    }
    return true;
}

void* ReadCombatButtonAbility(void* combat_menu, void* button) {
    CombatButtonAbilityInfo info = {};
    if (!ReadCombatButtonAbilityInfo(combat_menu, button, &info) ||
        info.state_kind != 1) {
        return nullptr;
    }
    return info.ability;
}

void LogPendingFollowUpButtonCandidate(void* combat_menu,
                                       PendingFollowUpState* pending,
                                       SIZE_T index, void* button) {
    if (!g_log || !pending || !button ||
        InterlockedIncrement(&g_follow_up_button_scan_logs) > 16) {
        return;
    }
    CombatButtonAbilityInfo info = {};
    const bool readable =
        ReadCombatButtonAbilityInfo(combat_menu, button, &info);
    char type[64] = {};
    const bool type_readable =
        StdStringReadValue(static_cast<const char*>(button) +
                               kCombatButtonTypeOffset,
                           type, sizeof(type));
    const void* ability = readable ? info.ability : nullptr;
    char message[384];
    message[0] = 0;
    SIZE_T position = AppendText(message, 0, sizeof(message),
                                  "follow_up_button candidate index=");
    position = AppendHex(message, position, sizeof(message), index);
    position = AppendText(message, position, sizeof(message), " type=");
    position = AppendText(message, position, sizeof(message),
                           type_readable ? type : "?");
    position = AppendText(message, position, sizeof(message), " button=");
    position = AppendHex(message, position, sizeof(message),
                         reinterpret_cast<std::uintptr_t>(button));
    position = AppendText(message, position, sizeof(message), " mode=");
    position = AppendHex(message, position, sizeof(message),
                         static_cast<std::uintptr_t>(info.mode));
    position = AppendText(message, position, sizeof(message), " slot=");
    position = AppendHex(message, position, sizeof(message),
                         static_cast<std::uintptr_t>(info.slot));
    position = AppendText(message, position, sizeof(message), " kind=");
    position = AppendHex(message, position, sizeof(message),
                         static_cast<std::uintptr_t>(info.state_kind));
    position = AppendText(message, position, sizeof(message), " ability=");
    position = AppendHex(message, position, sizeof(message),
                         reinterpret_cast<std::uintptr_t>(ability));
    position = AppendText(message, position, sizeof(message), " source_match=");
    position = AppendHex(message, position, sizeof(message),
                         ability == pending->source_ability ? 1 : 0);
    position = AppendText(message, position, sizeof(message), " id_match=");
    AppendHex(message, position, sizeof(message),
              ability && AbilityHasId(ability, pending->follow_up_id) ? 1 : 0);
    Log(kOwner, message);
}

void SetCombatButtonDisabled(void* button) {
    if (!button || !IsWritableAddress(static_cast<char*>(button) +
                                          kCombatButtonStateOffset,
                                      sizeof(int))) {
        return;
    }
    *reinterpret_cast<int*>(static_cast<char*>(button) +
                            kCombatButtonStateOffset) =
        kCombatButtonDisabledState;
}

void ConstrainPendingFollowUpCombatButtons(void* combat_menu,
                                           PendingFollowUpState* pending) {
    if (!combat_menu || !pending) {
        return;
    }
    auto* menu_bytes = static_cast<char*>(combat_menu);
    if (!IsReadableAddress(menu_bytes + kCombatMenuButtonsOffset,
                           sizeof(void*) * 2)) {
        return;
    }

    auto** begin = *reinterpret_cast<void***>(
        menu_bytes + kCombatMenuButtonsOffset);
    auto** end = *reinterpret_cast<void***>(
        menu_bytes + kCombatMenuButtonsEndOffset);
    if (!begin || !end) {
        return;
    }

    const auto begin_address = reinterpret_cast<std::uintptr_t>(begin);
    const auto end_address = reinterpret_cast<std::uintptr_t>(end);
    if (end_address < begin_address ||
        end_address - begin_address >
            sizeof(void*) * static_cast<SIZE_T>(kMaxFollowUpAbilities) ||
        (end_address - begin_address) % sizeof(void*) != 0) {
        return;
    }
    const SIZE_T count = (end_address - begin_address) / sizeof(void*);
    if (!IsReadableAddress(begin, count * sizeof(void*))) {
        return;
    }

    if (g_original_ability_availability) {
        for (SIZE_T i = 0; i < count; ++i) {
            void* button = begin[i];
            if (button &&
                StdStringEquals(static_cast<char*>(button) +
                                    kCombatButtonTypeOffset,
                                kCombatEndTurnButtonType)) {
                SetCombatButtonDisabled(button);
                LogOnce(&g_logged_follow_up_button, kOwner,
                        "disabled EndTurn through the native ability guard");
                return;
            }
        }
        return;
    }

    void* follow_up_button = nullptr;
    for (SIZE_T i = 0; i < count; ++i) {
        void* button = begin[i];
        LogPendingFollowUpButtonCandidate(combat_menu, pending, i, button);
        if (!IsCombatActionButton(button)) {
            continue;
        }
        void* ability = ReadCombatButtonAbility(combat_menu, button);
        if (ability &&
            (ability == pending->source_ability ||
             AbilityHasId(ability, pending->follow_up_id))) {
            follow_up_button = button;
            break;
        }
    }

    if (!follow_up_button) {
        for (SIZE_T i = 0; i < count; ++i) {
            void* button = begin[i];
            if (button &&
                StdStringEquals(static_cast<char*>(button) +
                                    kCombatButtonTypeOffset,
                                kCombatEndTurnButtonType)) {
                SetCombatButtonDisabled(button);
                LogOnce(&g_logged_follow_up_button, kOwner,
                        "disabled EndTurn while the follow-up button was not visible");
                return;
            }
        }
        return;
    }

    for (SIZE_T i = 0; i < count; ++i) {
        void* button = begin[i];
        if (IsCombatActionButton(button) && button != follow_up_button) {
            SetCombatButtonDisabled(button);
        }
    }
    LogOnce(&g_logged_follow_up_button, kOwner,
            "disabled combat buttons except the pending follow-up and navigation menus");
}

bool AbilityRequiresGrappled(const void* ability);

void ArmPendingFollowUp(const void* ability, const void* turn_action) {
    const FollowUpAbilityEntry* entry = FindFollowUpAbility(ability);
    void* caster = AbilityCaster(ability);
    if (!entry || !caster || !turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10,
                           sizeof(std::uint64_t))) {
        return;
    }

    const std::uint64_t raw_target = *reinterpret_cast<const std::uint64_t*>(
        static_cast<const char*>(turn_action) + 0x10);
    BoardPosition target_position;
    if (!ReadBoardPosition(raw_target, &target_position)) {
        return;
    }
    void* target = FindCharacterAtPosition(caster, target_position);
    if (!target && AbilityKeywords(ability)->multi_pick_store) {
        target = caster;
    }
    if (!target) {
        return;
    }

    PendingFollowUpState* state = FindPendingFollowUp(caster);
    if (!state) {
        for (PendingFollowUpState& candidate : g_pending_follow_ups) {
            if (!candidate.caster) {
                state = &candidate;
                break;
            }
        }
    }
    if (!state) {
        return;
    }
    MemoryZeroBytes(state, sizeof(*state));
    state->caster = caster;
    state->target = target;
    state->source_ability = ability;
    state->needs_grapple = AbilityRequiresGrappled(ability);
    MemoryCopyBytes(state->follow_up_id, entry->follow_up_id,
                    StringLength(entry->follow_up_id) + 1);
}

void CompletePendingFollowUp(const void* ability) {
    void* caster = AbilityCaster(ability);
    if (!caster) {
        return;
    }
    PendingFollowUpState* state = FindPendingFollowUp(caster);
    if (state && AbilityHasId(ability, state->follow_up_id)) {
        ClearPendingFollowUp(caster);
    }
}
