volatile LONG g_logged_stand_mark_ai = 0;

volatile LONG g_logged_stand_mark_armed = 0;
volatile LONG g_logged_stand_mark_turn = 0;
volatile LONG g_logged_stand_mark_fallback = 0;
volatile LONG g_logged_stand_mark_failed = 0;
volatile LONG g_logged_stand_mark_struck = 0;

void ArmStandMark(void* owner, const void* ability, const void* turn_action) {
    StandBinding* binding = FindStandBindingForOwner(owner);
    BoardPosition tile;
    if (!binding || !binding->stand || !turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10,
                           sizeof(std::uint64_t)) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(
                               static_cast<const char*>(turn_action) + 0x10),
                           &tile)) {
        LogOnce(&g_logged_stand_mark_failed, kOwner,
                "stand_mark: no bound stand or no target tile; mark ignored");
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    void* strike = GonFieldNode(gon, "stand_mark_strike");
    if (!strike) {
        return;
    }
    void* target = FindCharacterAtPosition(owner, tile);
    if (target == binding->stand || target == owner) {
        target = nullptr;
    }
    RemoveStandMarkStatus(binding);
    binding->mark_pending = true;
    binding->mark_target = target;
    binding->mark_target_generation = 0;
    if (target) {
        ReadCharacterGeneration(target, &binding->mark_target_generation);
    }
    binding->mark_tile = tile;
    binding->mark_strike_node = strike;
    binding->mark_empty_node = GonHasField(gon, "stand_mark_empty")
                                   ? GonFieldNode(gon, "stand_mark_empty")
                                   : nullptr;
    binding->mark_turn = g_turn_number;
    binding->mark_ai = GonHasField(gon, "stand_mark_ai") &&
                       ReadGonBool(gon, "stand_mark_ai", false);
    binding->mark_status[0] = 0;
    binding->mark_status_node = nullptr;
    if (target && GonHasField(gon, "stand_mark_status") &&
        ReadGonFieldString(gon, "stand_mark_status", binding->mark_status,
                           sizeof(binding->mark_status)) &&
        binding->mark_status[0] &&
        DispatchStatusThroughChain(target, binding->mark_status, 1, owner)) {
        binding->mark_status_unit = target;
        binding->mark_status_generation = binding->mark_target_generation;
        binding->mark_status_node = GonFieldNode(gon, "stand_mark_status");
    }
    LogOnce(&g_logged_stand_mark_armed, kOwner,
            target ? "stand_mark: a character was marked"
                   : "stand_mark: a tile was marked");
}

void ExecuteStandMark(StandBinding* binding) {
    binding->mark_pending = false;
    RemoveStandMarkStatus(binding);
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    int width = 0;
    int height = 0;
    if (!stand_object || !g_original_tactics_move ||
        !g_original_effect_dispatch ||
        !ReadTacticsGridSize(binding->owner, &width, &height)) {
        LogOnce(&g_logged_stand_mark_failed, kOwner,
                "stand_mark: could not read the stand or the board; strike dropped");
        return;
    }
    BoardPosition stand_position = {0, 0};
    ReadTacticsPosition(stand_object, &stand_position);

    void* target_object = nullptr;
    BoardPosition target_position = {0, 0};
    if (binding->mark_target &&
        CharacterGenerationIs(binding->mark_target,
                              binding->mark_target_generation)) {
        target_object = FindCharacterTacticsObject(binding->mark_target);
        void* back = nullptr;
        if (!target_object || !ReadTacticsObjectCharacter(target_object, &back) ||
            back != binding->mark_target ||
            !ReadTacticsPosition(target_object, &target_position)) {
            target_object = nullptr;
        }
    }

    BoardPosition tile = binding->mark_tile;
    void* strike_node = binding->form_strike_node ? binding->form_strike_node
                                                  : binding->mark_strike_node;
    void* node = binding->form_empty_node ? binding->form_empty_node
                                          : binding->mark_empty_node;
    int facing_x = binding->last_direction_x;
    int facing_y = binding->last_direction_y;
    if (target_object) {
        static const int kSideX[4] = {1, -1, 0, 0};
        static const int kSideY[4] = {0, 0, 1, -1};
        int best = -1;
        int best_score = 0x7FFFFFFF;
        for (int side = 0; side < 4; ++side) {
            const BoardPosition candidate = {target_position.x + kSideX[side],
                                             target_position.y + kSideY[side]};
            if (candidate.x < 0 || candidate.y < 0 || candidate.x >= width ||
                candidate.y >= height) {
                continue;
            }
            const int dx = candidate.x - stand_position.x;
            const int dy = candidate.y - stand_position.y;
            int score = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            void* occupant = FindBlockerAtPosition(binding->owner, candidate);
            if (occupant && occupant != binding->stand) {
                score += 1000;
            }
            if (score < best_score) {
                best_score = score;
                best = side;
            }
        }
        if (best >= 0) {
            tile = {target_position.x + kSideX[best],
                    target_position.y + kSideY[best]};
            facing_x = -kSideX[best];
            facing_y = -kSideY[best];
            node = strike_node;
        }
    }
    if (!node) {
        LogOnce(&g_logged_stand_mark_failed, kOwner,
                "stand_mark: nothing to strike and no stand_mark_empty ability; dropped");
        return;
    }
    g_original_tactics_move(stand_object, PackBoardPosition(tile), true, true);
    if (facing_x == 0 && facing_y == 0) {
        facing_x = 1;
    }
    binding->last_direction_x = facing_x;
    binding->last_direction_y = facing_y;
    binding->want_facing_x = facing_x;
    binding->want_facing_y = facing_y;
    WriteStandFacing(binding->stand, facing_x, facing_y);
    GameString effect;
    if (!InitGameString(&effect, "ForceUseAbility")) {
        return;
    }
    LogOnce(&g_logged_stand_mark_struck, kOwner,
            node == strike_node
                ? "stand_mark: the stand strikes the marked character"
                : "stand_mark: the stand acts on the marked tile");
    g_original_effect_dispatch(&effect, binding->stand, 1, node, binding->stand,
                               nullptr, false, false);
    FreeGameString(&effect);
}

bool PlaceStandBesideCrowdedMark(StandBinding* binding);

void RunStandMarkAtTurnStart(void* character) {
    if (!character || g_run_pending_depth > 0) {
        return;
    }
    StandBinding* binding = FindStandBindingForStand(character);
    if (binding) {
        LogOnce(&g_logged_stand_mark_turn, kOwner,
                "stand_mark: the stand began its own turn");
    } else {
        binding = FindStandBindingForOwner(character);
        if (!binding || !binding->mark_pending ||
            binding->mark_turn == g_turn_number) {
            return;
        }
        LogOnce(&g_logged_stand_mark_fallback, kOwner,
                "stand_mark: the stand had no turn before its owner's next turn; striking now");
    }
    if (!binding->mark_pending || !binding->stand) {
        return;
    }
    if (binding->mark_ai) {
        LogOnce(&g_logged_stand_mark_ai, kOwner,
                "stand_mark: mark left for the stand's own AI turn");
        if (FindStandBindingForStand(character) == binding) {
            PlaceStandBesideCrowdedMark(binding);
        }
        return;
    }
    RunPendingDepthGuard depth_guard;
    ExecuteStandMark(binding);
}
