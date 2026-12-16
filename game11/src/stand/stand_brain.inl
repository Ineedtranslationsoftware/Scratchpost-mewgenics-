volatile LONG g_logged_stand_brain_filter = 0;

int StandMarkKind(StandBinding* binding, BoardPosition* where) {
    if (!binding || !binding->mark_pending) {
        return 0;
    }
    if (binding->mark_target &&
        CharacterGenerationIs(binding->mark_target,
                              binding->mark_target_generation)) {
        void* object = FindCharacterTacticsObject(binding->mark_target);
        void* back = nullptr;
        BoardPosition position;
        if (object && ReadTacticsObjectCharacter(object, &back) &&
            back == binding->mark_target &&
            ReadTacticsPosition(object, &position)) {
            if (where) {
                *where = position;
            }
            return 1;
        }
    }
    if (where) {
        *where = binding->mark_tile;
    }
    return 2;
}

bool DreamFilterActive(const void* ability);
bool DreamTileAllowed(void* caster, const BoardPosition& destination);
bool UnitAsleepForDream(void* unit);

bool StandBrainFilterActive(const void* ability) {
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    return DreamFilterActive(ability) ||
           keywords->stand_needs_mark != 0 || keywords->stand_mark_move ||
           keywords->must_be_close_to > 0 || keywords->stand_target_mark > 0 ||
           keywords->only_sacrificable_beyond > 0 || keywords->only_units_beyond_range_minus > 0 ||
           keywords->target_must_have_status[0] != 0 || keywords->target_far_half;
}

bool BestStandPushSide(StandBinding* binding, const BoardPosition& target,
                       BoardPosition* side_out, bool allow_occupied = false);
bool IsSacrificableUnit(void* unit);
bool IsEscrybaSacrificeTarget(void* caster, void* unit);
bool IsEscrybaSacrificeTargetThisTick(void* caster, void* unit);
bool EscrybaSameTeam(void* caster, void* unit);

bool FarHalfTileOk(const BoardPosition& here, int width, int height, const BoardPosition& destination) {
    return REAT::Targeting::FarHalfTileOk(here, width, height, destination);
}

bool FarHalfTileAllowed(void* caster, const BoardPosition& destination) {
    void* tactics = caster ? FindCharacterTacticsObject(caster) : nullptr;
    BoardPosition here{};
    int width = 0, height = 0;
    if (!tactics || !ReadTacticsPosition(tactics, &here) || !ReadTacticsGridSize(caster, &width, &height) ||
        width <= 0 || height <= 0) {
        return true;
    }
    return FarHalfTileOk(here, width, height, destination);
}

bool StandBrainTileAllowed(const void* ability,
                           const BoardPosition& destination) {
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    void* caster = AbilityCaster(ability);
    if (DreamFilterActive(ability) && !DreamTileAllowed(caster, destination)) {
        return false;
    }
    if (keywords->stand_target_mark > 0) {
        BoardPosition where = {0, 0};
        if (StandMarkKind(FindStandBindingForStand(caster), &where) == 0) {
            return false;
        }
        const int dx = destination.x - where.x;
        const int dy = destination.y - where.y;
        if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) >
            keywords->stand_target_mark - 1) {
            return false;
        }
    }
    if (keywords->stand_needs_mark != 0 || keywords->stand_mark_move) {
        BoardPosition where = {0, 0};
        const int kind =
            StandMarkKind(FindStandBindingForStand(caster), &where);
        const int needs = keywords->stand_needs_mark;
        if ((needs == 1 && kind != 1) || (needs == 2 && kind != 2) ||
            (needs == 3 && kind == 0)) {
            return false;
        }
        if (keywords->stand_mark_move) {
            if (kind == 0) {
                return false;
            }
            const int dx = destination.x - where.x;
            const int dy = destination.y - where.y;
            const int distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            if ((kind == 1 && distance != 1) || (kind == 2 && distance != 0)) {
                return false;
            }
            StandBinding* push_binding = FindStandBindingForStand(caster);
            BoardPosition side;
            if (kind == 1 && push_binding && push_binding->form_push_side &&
                BestStandPushSide(push_binding, where, &side) &&
                (side.x != destination.x || side.y != destination.y)) {
                return false;
            }
        }
    }
    if (keywords->target_far_half && !FarHalfTileAllowed(caster, destination)) {
        return false;
    }
    if (keywords->must_be_close_to > 0) {
        BoardPosition units[64];
        const int count = CollectCachedPeanutStyleUnits(ability, caster, units, 64);
        bool is_near = false;
        for (int i = 0; i < count && !is_near; ++i) {
            const int dx = destination.x - units[i].x;
            const int dy = destination.y - units[i].y;
            is_near = REAT::Restrictions::WithinDistance(dx, dy, keywords->must_be_close_to);
        }
        if (!is_near) {
            return false;
        }
    }
    if (keywords->only_sacrificable_beyond > 0) {
        void* tactics = FindCharacterTacticsObject(caster);
        BoardPosition here;
        if (!tactics || !ReadTacticsPosition(tactics, &here)) {
            return false;
        }
        const int dx = destination.x - here.x;
        const int dy = destination.y - here.y;
        void* unit = FindCharacterAtPosition(caster, destination);
        const bool same_team = EscrybaSameTeam(caster, unit);
        const bool sacrifice = same_team && IsEscrybaSacrificeTargetThisTick(caster, unit);
        if (!REAT::Targeting::SacrificeTileAllowed(dx, dy, keywords->only_sacrificable_beyond,
                                                     same_team, sacrifice)) {
            return false;
        }
    }
    if (keywords->only_units_beyond_range_minus > 0) {
        void* tactics = FindCharacterTacticsObject(caster);
        BoardPosition here;
        if (!tactics || !ReadTacticsPosition(tactics, &here) ||
            !IsReadableAddress(static_cast<const char*>(ability) + 0xDC, sizeof(int))) {
            return false;
        }
        const int max_range = *reinterpret_cast<const int*>(static_cast<const char*>(ability) + 0xDC);
        const int limit = REAT::Targeting::PlainRange(max_range, keywords->only_units_beyond_range_minus);
        int dx = destination.x - here.x;
        int dy = destination.y - here.y;
        dx = dx < 0 ? -dx : dx;
        dy = dy < 0 ? -dy : dy;
        if ((dx > dy ? dx : dy) > limit) {
            void* unit = FindCharacterAtPosition(caster, destination);
            const char* health = static_cast<const char*>(unit) + kCharacterCurrentHealthOffset;
            if (!unit || unit == caster || !IsReadableAddress(health, sizeof(int)) ||
                *reinterpret_cast<const int*>(health) <= 0) {
                static volatile LONG logs = 0;
                if (g_log && InterlockedIncrement(&logs) <= 6) {
                    char text[128];
                    wsprintfA(text, "only_units_beyond_range_minus: range %d, plain tiles up to %d, refused one at %d",
                              max_range, limit, dx > dy ? dx : dy);
                    Log(kOwner, text);
                }
                return false;
            }
        }
    }
    if (keywords->target_must_have_status[0]) {
        void* unit = FindCharacterAtPosition(caster, destination);
        const char* status = keywords->target_must_have_status;
        int stacks = 0;
        if (!unit) {
            return false;
        }
        if (TextEquals(status, "Sleep")) {
            stacks = UnitAsleepForDream(unit) ? 1 : 0;
        } else if (!ReadLiveStatusStacksByName(unit, status, &stacks)) {
            stacks = ReadStatusStacks(unit, status);
        }
        if (stacks <= 0) {
            return false;
        }
    }
    return true;
}

bool FilterStandBrainTargetList(void* ability) {
    if (!IsReadableAddress(static_cast<const char*>(ability) +
                               kAbilityTargetListOffset + 8,
                           sizeof(void*))) {
        return true;
    }
    auto* list = static_cast<char*>(ability) + kAbilityTargetListOffset;
    const std::uint32_t count =
        *reinterpret_cast<const std::uint32_t*>(list + 4);
    std::uint64_t* targets = *reinterpret_cast<std::uint64_t**>(list + 8);
    if (!targets || count > 64 * 64 ||
        (count != 0 &&
         !IsWritableAddress(targets, count * sizeof(std::uint64_t)))) {
        return true;
    }
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition destination;
        if (!ReadBoardPosition(targets[i], &destination) ||
            StandBrainTileAllowed(ability, destination)) {
            targets[kept++] = targets[i];
        }
    }
    if (kept != count) {
        LogOnce(&g_logged_stand_brain_filter, kOwner,
                "stand brain: target list narrowed by must_be_close_to / stand_needs_mark / stand_mark_move");
    }
    *reinterpret_cast<std::uint32_t*>(list + 4) = kept;
    return kept != 0;
}

double StandMarkScoreBonus(void* decider, void* touched) {
    StandBinding* binding = FindStandBindingForStand(decider);
    if (!binding || !binding->mark_pending || !binding->mark_ai ||
        binding->mark_target != touched || !touched) {
        return 0.0;
    }
    return 1000.0;
}

volatile LONG g_logged_stand_ai_tile = 0;
void RunStandAiTileSpin(void* character) {
    if (g_run_pending_depth > 0 || !g_original_effect_dispatch) {
        return;
    }
    StandBinding* binding = FindStandBindingForStand(character);
    BoardPosition where = {0, 0};
    if (!binding || !binding->mark_ai ||
        StandMarkKind(binding, &where) != 2) {
        return;
    }
    void* object = FindCharacterTacticsObject(binding->stand);
    BoardPosition position;
    if (!object || !ReadTacticsPosition(object, &position) ||
        position.x != where.x || position.y != where.y) {
        return;
    }
    void* node = binding->form_empty_node ? binding->form_empty_node
                                          : binding->mark_empty_node;
    if (!node) {
        return;
    }
    binding->mark_pending = false;
    RunPendingDepthGuard depth_guard;
    GameString effect;
    if (!InitGameString(&effect, "ForceUseAbility")) {
        return;
    }
    LogOnce(&g_logged_stand_ai_tile, kOwner,
            "stand_mark: the stand reached the marked tile; casting its tile move");
    g_original_effect_dispatch(&effect, binding->stand, 1, node, binding->stand,
                               nullptr, false, false);
    FreeGameString(&effect);
}

void ClearStandAiMarkAtTurnEnd(void* character) {
    StandBinding* binding = FindStandBindingForStand(character);
    if (binding && binding->mark_pending && binding->mark_ai) {
        binding->mark_pending = false;
        binding->mark_target = nullptr;
        RemoveStandMarkStatus(binding);
    }
}
