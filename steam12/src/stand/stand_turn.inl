volatile LONG g_logged_stand_pass_through = 0;

volatile LONG g_logged_stand_turn_moved = 0;
volatile LONG g_logged_stand_turn_failed = 0;

void PlaceStandTurnAfterOwner(void* owner) {
    StandBinding* binding = FindStandBindingForOwner(owner);
    if (!binding || binding->turn_gap <= 0 || !binding->stand ||
        !g_turn_manager_getter) {
        return;
    }
    void* manager = g_turn_manager_getter(owner);
    if (!manager ||
        !IsReadableAddress(static_cast<char*>(manager) + 0x118, 0x18)) {
        return;
    }
    TurnNode* sentinel =
        *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    TurnNode* current =
        *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x128);
    if (!sentinel || !current || current == sentinel ||
        !IsWritableAddress(current, sizeof(TurnNode)) ||
        current->character != owner) {
        LogOnce(&g_logged_stand_turn_failed, kOwner,
                "stand_turn_after_owner: the current turn is not the owner's; order left alone");
        return;
    }
    TurnNode* stand_node = nullptr;
    TurnNode* anchor = current;
    int others = 0;
    int guard = 0;
    for (TurnNode* node = current->next; node && node != sentinel;
         node = node->next) {
        if (++guard > 256 || !IsWritableAddress(node, sizeof(TurnNode))) {
            return;
        }
        if (node->kind == 7) {
            continue;
        }
        if (node->character == binding->stand) {
            if (!stand_node) {
                stand_node = node;
            }
            continue;
        }
        if (others < binding->turn_gap) {
            ++others;
            anchor = node;
        }
    }
    if (!stand_node || stand_node == anchor->next || stand_node == anchor) {
        return;
    }
    stand_node->prev->next = stand_node->next;
    stand_node->next->prev = stand_node->prev;
    stand_node->next = anchor->next;
    stand_node->prev = anchor;
    anchor->next->prev = stand_node;
    anchor->next = stand_node;
    LogOnce(&g_logged_stand_turn_moved, kOwner,
            "stand_turn_after_owner: moved the stand's turn after its owner's");
}

void RemoveStandMarkStatus(StandBinding* binding) {
    if (!binding || !binding->mark_status_unit || !binding->mark_status[0]) {
        if (binding) {
            binding->mark_status_unit = nullptr;
        }
        return;
    }
    void* unit = binding->mark_status_unit;
    binding->mark_status_unit = nullptr;
    if (CharacterGenerationIs(unit, binding->mark_status_generation) &&
        FindCharacterTacticsObject(unit)) {
        RemoveStatusThroughChain(unit, binding->mark_status_node,
                                 binding->mark_status, binding->owner);
    }
}

volatile LONG g_logged_stand_relinked = 0;
void RelinkStandAfterLoad(void* character) {
    if (!character || FindStandBindingForOwner(character) ||
        FindStandBindingForStand(character)) {
        return;
    }
    const GimmickRule* match = nullptr;
    for (int i = 0; i < g_gimmick_rule_count && !match; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "stand_owner") &&
            OwnerHasId(character, g_gimmick_rules[i].passive)) {
            match = &g_gimmick_rules[i];
        }
    }
    if (!match || IsStand(character)) {
        return;
    }
    g_stand_config_leash = RuleArgInt(match->args, "leash", 0);
    g_stand_config_link = RuleArgInt(match->args, "link", 0);
    g_stand_config_ai_penalty = RuleArgInt(match->args, "ai_penalty", 0);
    g_stand_config_turn_gap = RuleArgInt(match->args, "turn_gap", 0);
    g_stand_config_ignored = RuleArgBool(match->args, "ignored", false);
    g_stand_config_home_x[0] = 0;
    g_stand_config_home_y[0] = 0;
    g_stand_config_front_x[0] = 0;
    g_stand_config_front_y[0] = 0;
    g_stand_config_forms_node = nullptr;
    if (g_arrow_carry_owner == character) {
        g_arrow_carry_owner = nullptr;
        g_arrow_carry_node = nullptr;
        g_arrow_carry_index = -1;
    }
    if (BindFirstUnboundStandToOwner(character)) {
        if (g_arrow_old_valid) {
            ArrowDiag("arrow diag: relink bound a stand while a swap was pending");
        }
        LogOnce(&g_logged_stand_relinked, kOwner,
                "stand_owner: re-linked an unbound stand to its owner (loaded battle)");
    }
}

void RemoveStandFormOwnerStatus(StandBinding* binding) {
    if (!binding || !binding->form_owner_status[0]) {
        return;
    }
    if (binding->owner &&
        CharacterGenerationIs(binding->owner, binding->owner_generation) &&
        FindCharacterTacticsObject(binding->owner)) {
        RemoveStatusThroughChain(binding->owner,
                                 binding->form_owner_status_node,
                                 binding->form_owner_status, binding->owner);
    }
    binding->form_owner_status[0] = 0;
}

bool BestStandPushSide(StandBinding* binding, const BoardPosition& target,
                       BoardPosition* side_out, bool allow_occupied) {
    const bool use_push = binding->form_push_side;
    BoardPosition fallback_saved_tile = binding->push_side_tile;
    const bool fallback_saved_valid = binding->push_side_valid;
    if (!allow_occupied && binding->push_side_turn == g_turn_number &&
        binding->push_side_target.x == target.x &&
        binding->push_side_target.y == target.y) {
        *side_out = binding->push_side_tile;
        return binding->push_side_valid;
    }
    if (!allow_occupied) {
        binding->push_side_turn = g_turn_number;
        binding->push_side_target = target;
    }
    binding->push_side_valid = false;
    int width = 0;
    int height = 0;
    void* owner_object = FindCharacterTacticsObject(binding->owner);
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    BoardPosition owner_tile = target;
    BoardPosition stand_tile = target;
    if (!ReadTacticsGridSize(binding->owner, &width, &height) ||
        !owner_object || !stand_object ||
        !ReadTacticsPosition(owner_object, &owner_tile) ||
        !ReadTacticsPosition(stand_object, &stand_tile)) {
        return false;
    }
    auto on_board = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < width && y < height;
    };
    static const int kSideX[4] = {1, -1, 0, 0};
    static const int kSideY[4] = {0, 0, 1, -1};
    int best_score = -0x7FFFFFFF;
    for (int i = 0; i < 4; ++i) {
        const BoardPosition side = {target.x + kSideX[i], target.y + kSideY[i]};
        if (!on_board(side.x, side.y)) {
            continue;
        }
        void* occupant = FindBlockerAtPosition(binding->owner, side);
        if (!allow_occupied && occupant && occupant != binding->stand) {
            continue;
        }
        const int push_x = -kSideX[i];
        const int push_y = -kSideY[i];
        int score = 0;
        for (int step = 1; use_push && step <= 8; ++step) {
            const BoardPosition next = {target.x + push_x * step,
                                        target.y + push_y * step};
            void* blocker = on_board(next.x, next.y)
                                ? FindBlockerAtPosition(binding->owner, next)
                                : nullptr;
            if (blocker == binding->owner) {
                score -= 500;
                break;
            }
            if (!on_board(next.x, next.y) ||
                (blocker && blocker != binding->stand)) {
                score += 1000 - step * 10;
                break;
            }
        }
        const int away = push_x * (target.x - owner_tile.x) +
                         push_y * (target.y - owner_tile.y);
        if (use_push && away > 0) {
            score += 100;
        } else if (use_push && away < 0) {
            score -= 100;
        }
        const int sx = side.x - stand_tile.x;
        const int sy = side.y - stand_tile.y;
        score -= (sx < 0 ? -sx : sx) + (sy < 0 ? -sy : sy);
        if (score > best_score) {
            best_score = score;
            binding->push_side_tile = side;
            binding->push_side_valid = true;
        }
    }
    *side_out = binding->push_side_tile;
    const bool found = binding->push_side_valid;
    if (allow_occupied) {
        binding->push_side_tile = fallback_saved_tile;
        binding->push_side_valid = fallback_saved_valid;
    }
    return found;
}

volatile LONG g_logged_stand_crowded = 0;
bool PlaceStandBesideCrowdedMark(StandBinding* binding) {
    BoardPosition target;
    if (!binding || !binding->stand || StandMarkKind(binding, &target) != 1) {
        return false;
    }
    int width = 0;
    int height = 0;
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    BoardPosition stand_tile;
    if (!stand_object || !g_original_tactics_move ||
        !ReadTacticsGridSize(binding->owner, &width, &height) ||
        !ReadTacticsPosition(stand_object, &stand_tile)) {
        return false;
    }
    static const int kSideX[4] = {1, -1, 0, 0};
    static const int kSideY[4] = {0, 0, 1, -1};
    for (int i = 0; i < 4; ++i) {
        const BoardPosition side = {target.x + kSideX[i], target.y + kSideY[i]};
        if (side.x < 0 || side.y < 0 || side.x >= width || side.y >= height) {
            continue;
        }
        if (side.x == stand_tile.x && side.y == stand_tile.y) {
            return false;
        }
        void* occupant = FindBlockerAtPosition(binding->owner, side);
        if (!occupant || occupant == binding->stand) {
            return false;
        }
    }
    BoardPosition side;
    if (!BestStandPushSide(binding, target, &side, true)) {
        return false;
    }
    g_original_tactics_move(stand_object, PackBoardPosition(side), true, true);
    const int face_x = target.x - side.x;
    const int face_y = target.y - side.y;
    binding->want_facing_x = face_x;
    binding->want_facing_y = face_y;
    WriteStandFacing(binding->stand, face_x, face_y);
    LogOnce(&g_logged_stand_crowded, kOwner,
            "stand_mark: every side of the marked unit is taken; stand placed beside it anyway");
    return true;
}

bool IsStandKillEffect(const char* effect) {
    return TextEquals(effect, "Instakill") || TextEquals(effect, "Die") ||
           TextEquals(effect, "DieViolently") ||
           TextEquals(effect, "DieViaAbilityInternally") ||
           TextEquals(effect, "ExplodeCharacter") ||
           TextEquals(effect, "DeleteObject");
}

volatile LONG g_logged_stand_owner_dead = 0;
void RemoveStandsOfDeadOwners() {
    if (!g_original_effect_dispatch) {
        return;
    }
    for (StandBinding& binding : g_stand_bindings) {
        if (!binding.owner || !binding.stand ||
            !CharacterGenerationIs(binding.stand, binding.stand_generation) ||
            !FindCharacterTacticsObject(binding.stand)) {
            continue;
        }
        bool owner_dead =
            !CharacterGenerationIs(binding.owner, binding.owner_generation) ||
            !FindCharacterTacticsObject(binding.owner);
        if (!owner_dead &&
            IsReadableAddress(static_cast<const char*>(binding.owner) +
                                  kCharacterCurrentHealthOffset,
                              sizeof(int))) {
            owner_dead = *reinterpret_cast<const int*>(
                             static_cast<const char*>(binding.owner) +
                             kCharacterCurrentHealthOffset) <= 0;
        }
        if (!owner_dead) {
            continue;
        }
        void* stand = binding.stand;
        LogOnce(&g_logged_stand_owner_dead, kOwner,
                "stand: owner died; its stand is removed");
        ClearStandBinding(&binding);
        DispatchDirectStatus(stand, "DeleteObject", 1, stand, nullptr);
    }
}

void ResetStandPendingState() {
    g_pending_command_owner = nullptr;
    g_pending_command_node = nullptr;
    g_pending_command_shove = false;
    g_pending_shove_attacker = nullptr;
    g_stand_command_active = false;
    g_pending_arrow_owner = nullptr;
    g_pending_arrow_gon = nullptr;
    g_arrow_carry_owner = nullptr;
    g_arrow_carry_node = nullptr;
    g_arrow_carry_index = -1;
}

bool StandCommandShouldSpareOwner(void* character, const void* damage_instance) {
    if (!g_stand_command_active || !damage_instance) {
        return false;
    }
    StandBinding* binding = FindStandBindingForOwner(character);
    if (!binding || !binding->stand) {
        return false;
    }
    void* source = nullptr;
    if (IsReadableAddress(static_cast<const char*>(damage_instance) + 0x10,
                          sizeof(void*))) {
        source = *reinterpret_cast<void* const*>(
            static_cast<const char*>(damage_instance) + 0x10);
    }
    if (!source || source == binding->stand ||
        BruiseCharactersMatch(source, binding->stand)) {
        LogOnce(&g_logged_stand_pass_through, kOwner,
                "stand_command: ignored damage on the owner while its stand acts");
        return true;
    }
    return false;
}
