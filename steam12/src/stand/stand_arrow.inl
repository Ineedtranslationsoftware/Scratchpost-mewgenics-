constexpr int kMaxStandForms = 32;
void* g_pending_arrow_owner = nullptr;
const void* g_pending_arrow_gon = nullptr;
volatile LONG g_logged_stand_arrow_armed = 0;
volatile LONG g_logged_stand_arrow_swap = 0;
volatile LONG g_logged_stand_arrow_none = 0;
volatile LONG g_logged_stand_arrow_failed = 0;
volatile LONG g_logged_stand_form_applied = 0;
volatile LONG g_logged_stand_form_moves = 0;

void ArmStandArrow(void* owner, const void* ability) {
    if (!owner || !ability || !FindStandBindingForOwner(owner)) {
        LogOnce(&g_logged_stand_arrow_failed, kOwner,
                "stand_arrow: the caster has no bound stand; ignored");
        return;
    }
    g_pending_arrow_owner = owner;
    g_pending_arrow_gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    LogOnce(&g_logged_stand_arrow_armed, kOwner,
            "stand_arrow: armed by an owner ability trigger");
}

bool StandFormUnlocked(void* owner, const char* form_id) {
    bool has_rule = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "stand_form_unlock") ||
            !TextEquals(rule.passive, form_id)) {
            continue;
        }
        has_rule = true;
        char needs[kIdBufSize];
        if (GetRuleArg(rule.args, "needs", needs, sizeof(needs)) &&
            OwnerHasId(owner, needs)) {
            return true;
        }
    }
    return !has_rule;
}

void ApplyPendingStandForms() {
    if (g_run_pending_depth > 0 || !g_original_effect_dispatch) {
        return;
    }
    for (StandBinding& binding : g_stand_bindings) {
        if (!binding.pending_form_node || !binding.stand) {
            continue;
        }
        void* node = binding.pending_form_node;
        binding.pending_form_node = nullptr;
        if (!StandBindingIsLive(binding)) {
            continue;
        }
        RunPendingDepthGuard depth_guard;
        GameString effect;
        if (!InitGameString(&effect, "ForceUseAbility")) {
            return;
        }
        LogOnce(&g_logged_stand_form_applied, kOwner,
                "stand_arrow: the new stand casts its form ability");
        g_original_effect_dispatch(&effect, binding.stand, 1, node,
                                   binding.stand, nullptr, false, false);
        FreeGameString(&effect);
    }
}

int PickStandForm(void* owner, void* forms, int current, void** node_out) {
    if (!forms || !g_gon_begin || !g_gon_end) {
        return -1;
    }
    const void* begin = g_gon_begin(forms);
    const void* end = g_gon_end(forms);
    const auto begin_address = reinterpret_cast<std::uintptr_t>(begin);
    const auto end_address = reinterpret_cast<std::uintptr_t>(end);
    if (!begin || !end || begin_address >= end_address ||
        end_address - begin_address > kGonValueStride * kMaxStandForms) {
        return -1;
    }
    const int count =
        static_cast<int>((end_address - begin_address) / kGonValueStride);
    for (int step = 1; step <= count; ++step) {
        const int index = current < 0 ? step - 1 : (current + step) % count;
        const char* entry =
            static_cast<const char*>(begin) + index * kGonValueStride;
        GameString value;
        if (!ReadGonValueString(entry, &value)) {
            continue;
        }
        char id[kIdBufSize];
        const bool readable = StdStringReadValue(&value, id, sizeof(id));
        if (g_game_string_destroy) {
            g_game_string_destroy(&value);
        }
        if (!readable || !id[0] || !StandFormUnlocked(owner, id)) {
            continue;
        }
        if (node_out) {
            *node_out = const_cast<char*>(entry);
        }
        return index;
    }
    return -1;
}

void ParkStandForArrow(StandBinding* binding);

void RunPendingStandArrow(void* character) {
    if (!g_pending_arrow_owner || !character || g_run_pending_depth > 0) {
        return;
    }
    StandBinding* binding = FindStandBindingForOwner(g_pending_arrow_owner);
    if (character != g_pending_arrow_owner &&
        FindStandBindingForOwner(character) != binding) {
        return;
    }
    void* owner = g_pending_arrow_owner;
    const void* gon = g_pending_arrow_gon;
    g_pending_arrow_owner = nullptr;
    g_pending_arrow_gon = nullptr;
    if (!binding || !binding->stand || !gon || !g_gon_begin || !g_gon_end ||
        !g_original_effect_dispatch) {
        LogOnce(&g_logged_stand_arrow_failed, kOwner,
                "stand_arrow: no bound stand or no dispatcher; swap dropped");
        return;
    }
    void* spawn_node = GonFieldNode(gon, "stand_arrow");
    void* forms = GonFieldNode(gon, "stand_forms");
    void* form_node = nullptr;
    int chosen = PickStandForm(owner, forms, binding->form_index, &form_node);
    if (chosen < 0 && binding->forms_node) {
        chosen = PickStandForm(owner, binding->forms_node, binding->form_index,
                               &form_node);
    }
    if (!spawn_node) {
        LogOnce(&g_logged_stand_arrow_failed, kOwner,
                "stand_arrow: needs stand_arrow <SpawnHelper>");
        return;
    }
    if (chosen < 0 || chosen == binding->form_index) {
        LogOnce(&g_logged_stand_arrow_none, kOwner,
                "stand_arrow: no other unlocked stand form; nothing changes");
        return;
    }
    RunPendingDepthGuard depth_guard;
    ParkStandForArrow(binding);
    g_arrow_carry_owner = owner;
    g_arrow_carry_node = form_node;
    g_arrow_carry_index = chosen;
    GameString effect;
    if (!InitGameString(&effect, "ForceUseAbility")) {
        return;
    }
    LogOnce(&g_logged_stand_arrow_swap, kOwner,
            "stand_arrow: old stand removed, spawning the next form");
    g_original_effect_dispatch(&effect, owner, 1, spawn_node, owner, nullptr,
                               false, false);
    FreeGameString(&effect);
}

void CaptureStandFormMoves(void* stand, const void* ability) {
    StandBinding* binding = FindStandBindingForStand(stand);
    if (!binding) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    binding->form_strike_node = GonHasField(gon, "stand_form_strike")
                                    ? GonFieldNode(gon, "stand_form_strike")
                                    : nullptr;
    binding->form_empty_node = GonHasField(gon, "stand_form_empty")
                                   ? GonFieldNode(gon, "stand_form_empty")
                                   : nullptr;
    char link_text[16];
    if (GonHasField(gon, "stand_form_health_link") &&
        ReadGonFieldString(gon, "stand_form_health_link", link_text,
                           sizeof(link_text))) {
        const char* cursor = link_text;
        int link = 0;
        if (ParseSignedInteger(&cursor, &link) && link >= 0 && link <= 1000) {
            binding->link_percent = link;
        }
    }
    char side_text[16];
    binding->form_push_side =
        GonHasField(gon, "stand_form_mark_side") &&
        ReadGonFieldString(gon, "stand_form_mark_side", side_text,
                           sizeof(side_text)) &&
        TextEquals(side_text, "push");
    binding->push_side_turn = 0xFFFFFFFFu;
    char reaction[16];
    binding->form_reaction_swap =
        GonHasField(gon, REAT::FieldName(gon, "stand_form_reaction_mode", "stand_form_reaction")) &&
        ReadGonFieldString(gon, REAT::FieldName(gon, "stand_form_reaction_mode", "stand_form_reaction"), reaction,
                           sizeof(reaction)) &&
        TextEquals(reaction, "swap");
    RemoveStandFormOwnerStatus(binding);
    if (GonHasField(gon, "stand_form_owner_status") &&
        ReadGonFieldString(gon, "stand_form_owner_status",
                           binding->form_owner_status,
                           sizeof(binding->form_owner_status)) &&
        binding->form_owner_status[0]) {
        DispatchStatusThroughChain(binding->owner, binding->form_owner_status,
                                   1, binding->owner);
        binding->form_owner_status_node =
            GonFieldNode(gon, "stand_form_owner_status");
    }
    LogOnce(&g_logged_stand_form_moves, kOwner,
            "stand_form: the stand's form set its own mark moves");
}

StandBinding g_arrow_old_binding = {};
bool g_arrow_old_valid = false;
bool g_arrow_old_delete = false;
ULONGLONG g_arrow_old_since = 0;
volatile LONG g_logged_arrow_restored = 0;

volatile LONG g_arrow_diag_logs = 0;
void ArrowDiag(const char* text) {
    if (g_log && InterlockedIncrement(&g_arrow_diag_logs) <= 40) {
        Log(kOwner, text);
    }
}

void ParkStandForArrow(StandBinding* binding) {
    ArrowDiag("arrow diag: old stand parked, spawning");
    g_arrow_old_binding = *binding;
    g_arrow_old_binding.mark_pending = false;
    g_arrow_old_binding.mark_status_unit = nullptr;
    g_arrow_old_valid = true;
    g_arrow_old_delete = false;
    g_arrow_old_since = GetTickCount64();
    void* owner_object = FindCharacterTacticsObject(binding->owner);
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    BoardPosition owner_tile;
    if (owner_object && stand_object && g_original_tactics_move &&
        ReadTacticsPosition(owner_object, &owner_tile)) {
        g_original_tactics_move(stand_object, PackBoardPosition(owner_tile),
                                true, true);
    }
    RemoveStandMarkStatus(binding);
    RemoveStandFormOwnerStatus(binding);
    MemoryZeroBytes(binding, sizeof(*binding));
}

void FinishArrowSwap(void* owner) {
    if (g_arrow_old_valid && g_arrow_old_binding.owner == owner) {
        g_arrow_old_delete = true;
        ArrowDiag("arrow diag: new stand bound to the same owner");
    } else if (g_arrow_old_valid) {
        ArrowDiag("arrow diag: a stand was bound to a DIFFERENT owner during a swap");
    }
}

void RestoreStandAfterFailedArrow() {
    if (!g_arrow_old_valid || g_run_pending_depth > 0) {
        return;
    }
    StandBinding& old = g_arrow_old_binding;
    const bool stand_alive =
        old.stand && CharacterGenerationIs(old.stand, old.stand_generation) &&
        FindCharacterTacticsObject(old.stand);
    const bool owner_alive =
        old.owner && CharacterGenerationIs(old.owner, old.owner_generation) &&
        FindCharacterTacticsObject(old.owner);
    if (g_arrow_old_delete || !owner_alive) {
        ArrowDiag(owner_alive ? "arrow diag: parked old stand deleted"
                              : "arrow diag: owner gone, parked stand deleted");
        g_arrow_old_valid = false;
        if (stand_alive) {
            DispatchDirectStatus(old.stand, "DeleteObject", 1, old.stand,
                                 nullptr);
        }
        return;
    }
    if (GetTickCount64() - g_arrow_old_since < 1500 ||
        FindStandBindingForOwner(old.owner)) {
        return;
    }
    g_arrow_old_valid = false;
    if (!stand_alive) {
        return;
    }
    for (StandBinding& slot : g_stand_bindings) {
        if (slot.owner || slot.stand) {
            continue;
        }
        slot = old;
        if (slot.form_owner_status[0]) {
            DispatchStatusThroughChain(slot.owner, slot.form_owner_status, 1,
                                       slot.owner);
        }
        if (g_arrow_carry_owner == slot.owner) {
            g_arrow_carry_owner = nullptr;
            g_arrow_carry_node = nullptr;
            g_arrow_carry_index = -1;
        }
        ReturnStand(&slot);
        LogOnce(&g_logged_arrow_restored, kOwner,
                "stand_arrow: the new stand did not spawn; the old stand was given back");
        return;
    }
}
