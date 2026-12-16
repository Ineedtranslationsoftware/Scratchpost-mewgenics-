TacticsGridBuildPathValuesFn g_original_tactics_grid_build_path_values =
    nullptr;

constexpr int kMaxDragAroundTargets = 24;
struct DragAroundTarget {
    void* tactics_object;
    BoardPosition position;
    bool from_drag_tag;
    bool carry_safe;
    bool keep_following;
};
struct DragAroundPathScope {
    void* mover;
    void* targets[kMaxDragAroundTargets];
    unsigned char collision_flags[kMaxDragAroundTargets];
    int count;
};
thread_local DragAroundPathScope g_drag_around_path_scope = {};
thread_local void* g_drag_around_executing_mover = nullptr;
thread_local void* g_stand_path_scope_mover = nullptr;
thread_local void* g_stand_executing_mover = nullptr;
thread_local void* g_drag_around_disengaged_targets[kMaxDragAroundTargets] = {};
thread_local int g_drag_around_disengaged_count = 0;
thread_local void* g_drag_around_moved[kMaxDragAroundTargets] = {};
thread_local int g_drag_around_moved_count = 0;

bool UnitIsDead(const void* unit);
bool CharacterCellChanged(void* character);
void TriggerProximityMines(void* character, bool moved);
bool CarryStepIsUnsafe(void* mover, void* carried_object, const BoardPosition& from,
                       const BoardPosition& to);
void UnitLogName(void* unit, char* out, SIZE_T capacity);
const void* BulletUnitData(void* character);
bool BulletUnitHasTag(void* character, const char* tag);
bool PlayerSideUnit(const void* character);
volatile LONG g_drag_tag_logs = 0;

constexpr int kDragMoverMoveAbilityOffset = 0xD0;

bool IsDragMoverMoveAbility(void* character, const void* ability) {
    if (!character || !ability) {
        return false;
    }
    const char* base = static_cast<const char*>(character);
    return IsReadableAddress(base + kDragMoverMoveAbilityOffset, sizeof(void*)) &&
           *reinterpret_cast<void* const*>(base + kDragMoverMoveAbilityOffset) == ability;
}

constexpr int kDragTagLevel = 100;

bool DragUnitHasTag(void* character, const char* tag) {
    if (!character || !tag || !tag[0]) {
        return false;
    }
    const void* gon = BulletUnitData(character);
    if (GonNodeType(gon) != 3) {
        return false;
    }
    return BulletUnitHasTag(character, tag);
}

bool DragRuleSideMatches(const GimmickRule& rule, void* character) {
    char side[32] = {};
    if (!GetRuleArg(rule.args, "side", side, sizeof(side)) || !side[0]) {
        return true;
    }
    if (TextEquals(side, "player")) {
        return PlayerSideUnit(character);
    }
    if (TextEquals(side, "enemy")) {
        return !PlayerSideUnit(character);
    }
    return true;
}

bool DragRuleMatchesMover(const GimmickRule& rule, void* character) {
    if ((!TextEquals(rule.type, "drag_tag") && !TextEquals(rule.type, "carry_tag")) ||
        !rule.passive[0] || !DragRuleSideMatches(rule, character)) {
        return false;
    }
    if (DragUnitHasTag(character, rule.passive)) {
        return true;
    }
    return TextEquals(rule.passive, "cat") && PlayerSideUnit(character) &&
           CharacterHasCatData(character) && GonNodeType(BulletUnitData(character)) != 3;
}

bool DragRuleKeepFollowing(const GimmickRule& rule) {
    char follow[32] = {};
    return GetRuleArg(rule.args, "follow", follow, sizeof(follow)) && TextEquals(follow, "keep");
}

const GimmickRule* FindDragTagRule(void* character) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (DragRuleMatchesMover(rule, character)) {
            return &rule;
        }
    }
    return nullptr;
}

bool HasDragTagRule(void* character) {
    return FindDragTagRule(character) != nullptr;
}

bool FindDragAroundLevel(void* character, int* level_out) {
    if (!character || !level_out) {
        return false;
    }
    void* tactics_object = FindCharacterTacticsObject(character);
    if (tactics_object &&
        IsReadableAddress(static_cast<const char*>(tactics_object) +
                              kTacticsObjectCatDataOffset,
                          sizeof(void*))) {
        const void* cat_data = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(tactics_object) +
            kTacticsObjectCatDataOffset);
        if (FindRulePassiveInCatData(cat_data, "drag_around", level_out)) {
            return true;
        }
    }
    if (CharacterHasRulePassive(character, "drag_around", level_out)) {
        return true;
    }
    if (FindDragTagRule(character)) {
        *level_out = kDragTagLevel;
        return true;
    }
    return false;
}

void NoteDragAroundMoved(void* tactics_object) {
    void* character = nullptr;
    if (!ReadTacticsObjectCharacter(tactics_object, &character) || !character) {
        return;
    }
    for (int i = 0; i < g_drag_around_moved_count; ++i) {
        if (g_drag_around_moved[i] == character) {
            return;
        }
    }
    if (g_drag_around_moved_count < kMaxDragAroundTargets) {
        g_drag_around_moved[g_drag_around_moved_count++] = character;
    }
}

bool IsDragAroundTargetDisengaged(void* tactics_object) {
    for (int i = 0; i < g_drag_around_disengaged_count; ++i) {
        if (g_drag_around_disengaged_targets[i] == tactics_object) {
            return true;
        }
    }
    return false;
}

void DisengageDragAroundTarget(void* tactics_object) {
    if (!tactics_object || IsDragAroundTargetDisengaged(tactics_object) ||
        g_drag_around_disengaged_count >= kMaxDragAroundTargets) {
        return;
    }
    g_drag_around_disengaged_targets[g_drag_around_disengaged_count++] =
        tactics_object;
}

int FindDragAroundTargetIndex(const DragAroundTarget* targets, int count,
                              const void* tactics_object) {
    if (!targets || !tactics_object) {
        return -1;
    }
    for (int i = 0; i < count; ++i) {
        if (targets[i].tactics_object == tactics_object) {
            return i;
        }
    }
    return -1;
}

void ResolveDragAroundTargets(void* mover, const DragAroundTarget* targets,
                              int count, int dx, int dy, bool* movable) {
    if (!mover || !targets || !movable || count <= 0) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        movable[i] = false;
    }
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(mover, &width, &height)) {
        for (int i = 0; i < count; ++i) {
            DisengageDragAroundTarget(targets[i].tactics_object);
        }
        return;
    }

    void* mover_object = FindCharacterTacticsObject(mover);
    for (int i = 0; i < count; ++i) {
        const BoardPosition destination = {
            targets[i].position.x + dx, targets[i].position.y + dy};
        movable[i] = destination.x >= 0 && destination.x < width &&
                     destination.y >= 0 && destination.y < height;
    }

    bool changed = true;
    while (changed) {
        changed = false;
        for (int i = 0; i < count; ++i) {
            if (!movable[i]) {
                continue;
            }
            const BoardPosition destination = {
                targets[i].position.x + dx, targets[i].position.y + dy};
            void* occupant = FindBlockerAtPosition(mover, destination);
            if (!occupant) {
                continue;
            }
            void* occupant_object = FindCharacterTacticsObject(occupant);
            if (!occupant_object || occupant_object == mover_object) {
                continue;
            }
            const int target_index = FindDragAroundTargetIndex(
                targets, count, occupant_object);
            if (target_index >= 0 && movable[target_index]) {
                continue;
            }
            movable[i] = false;
            changed = true;
        }
    }

    for (int i = 0; i < count; ++i) {
        if (!targets[i].carry_safe || !movable[i]) {
            continue;
        }
        const BoardPosition destination = {targets[i].position.x + dx, targets[i].position.y + dy};
        if (CarryStepIsUnsafe(mover, targets[i].tactics_object, targets[i].position, destination)) {
            movable[i] = false;
        }
    }

    for (int i = 0; i < count; ++i) {
        if (!movable[i] && !targets[i].keep_following) {
            DisengageDragAroundTarget(targets[i].tactics_object);
        }
    }
}

int CollectDragTagFollowers(void* mover, const BoardPosition& mover_position, bool engaged_only,
                            DragAroundTarget* output, int initial_count = 0) {
    struct MatchedDragRule {
        char follower[kIdBufSize];
        bool carry;
        bool carry_safe;
        bool keep_following;
    };
    MatchedDragRule rules[4] = {};
    int rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && rule_count < 4; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!DragRuleMatchesMover(rule, mover)) {
            continue;
        }
        MatchedDragRule& entry = rules[rule_count];
        entry = {};
        if (!GetRuleArg(rule.args, "follower", entry.follower, sizeof(entry.follower)) ||
            !entry.follower[0]) {
            continue;
        }
        entry.carry = TextEquals(rule.type, "carry_tag");
        entry.carry_safe = entry.carry && RuleArgBool(rule.args, "safe", false);
        entry.keep_following = DragRuleKeepFollowing(rule);
        ++rule_count;
    }
    int width = 0;
    int height = 0;
    if (rule_count == 0 || !ReadTacticsGridSize(mover, &width, &height)) {
        return initial_count;
    }
    int count = initial_count;
    for (int y = 0; y < height && count < kMaxDragAroundTargets; ++y) {
        for (int x = 0; x < width && count < kMaxDragAroundTargets; ++x) {
            if (x == mover_position.x && y == mover_position.y) {
                continue;
            }
            const bool adjacent = x - mover_position.x <= 1 && mover_position.x - x <= 1 &&
                                  y - mover_position.y <= 1 && mover_position.y - y <= 1;
            void* target = FindCharacterAtPosition(mover, BoardPosition{x, y});
            if (!target || target == mover || UnitIsDead(target)) {
                continue;
            }
            const MatchedDragRule* matched = nullptr;
            for (int r = 0; r < rule_count; ++r) {
                if ((!rules[r].carry || adjacent) && DragUnitHasTag(target, rules[r].follower)) {
                    matched = &rules[r];
                    break;
                }
            }
            if (!matched) {
                continue;
            }
            void* target_object = FindCharacterTacticsObject(target);
            BoardPosition actual_position;
            if (!target_object || !ReadTacticsPosition(target_object, &actual_position) ||
                (engaged_only && !matched->keep_following && IsDragAroundTargetDisengaged(target_object)) ||
                FindDragAroundTargetIndex(output, count, target_object) >= 0) {
                continue;
            }
            output[count++] = {target_object, actual_position, true, matched->carry_safe,
                               matched->keep_following};
        }
    }
    return count;
}

int CollectDragAroundTargets(void* mover, const BoardPosition& mover_position,
                             int passive_level, DragAroundTarget* output,
                             bool engaged_only = true) {
    if (!mover || !output || !g_vanilla_character_is_enemy ||
        passive_level <= 0) {
        return 0;
    }

    int count = 0;
    if (passive_level != kDragTagLevel) {
        static constexpr int kAdjacentOffsets[][2] = {
            {-1, -1}, {0, -1}, {1, -1}, {-1, 0},
            {1, 0},   {-1, 1}, {0, 1},  {1, 1},
        };
        const int target_limit = passive_level >= 2 ? kMaxDragAroundTargets : 1;

        auto consider = [&](const BoardPosition& position) {
            if (count >= target_limit ||
                (position.x == mover_position.x && position.y == mover_position.y)) {
                return;
            }
            void* target = FindCharacterAtPosition(mover, position);
            if (!target || target == mover ||
                !g_vanilla_character_is_enemy(mover, target, 0)) {
                return;
            }
            if (passive_level < 2 &&
                !NativeCharacterHasStatus(target, kGrappledStatusComponentId)) {
                return;
            }
            void* target_object = FindCharacterTacticsObject(target);
            BoardPosition actual_position;
            if (!target_object || !ReadTacticsPosition(target_object, &actual_position)) {
                return;
            }
            if (engaged_only && IsDragAroundTargetDisengaged(target_object)) {
                return;
            }
            output[count++] = {target_object, actual_position, false, false, false};
        };

        if (passive_level >= 2) {
            for (const auto& offset : kAdjacentOffsets) {
                consider({mover_position.x + offset[0],
                          mover_position.y + offset[1]});
            }
        } else {
            int width = 0;
            int height = 0;
            if (ReadTacticsGridSize(mover, &width, &height)) {
                for (int y = 0; y < height && count < target_limit; ++y) {
                    for (int x = 0; x < width && count < target_limit; ++x) {
                        consider({x, y});
                    }
                }
            }
        }
    }

    return CollectDragTagFollowers(mover, mover_position, engaged_only, output, count);
}

bool ArmDragAroundPathScope(void* mover) {
    if (!mover || g_drag_around_path_scope.mover) {
        return false;
    }
    int passive_level = 0;
    void* mover_object = FindCharacterTacticsObject(mover);
    BoardPosition mover_position;
    if (!mover_object || !FindDragAroundLevel(mover, &passive_level) ||
        !ReadTacticsPosition(mover_object, &mover_position)) {
        return false;
    }

    g_drag_around_disengaged_count = 0;
    DragAroundTarget targets[kMaxDragAroundTargets] = {};
    const int count = CollectDragAroundTargets(mover, mover_position,
                                               passive_level, targets);
    if (count <= 0) {
        return false;
    }

    g_drag_around_path_scope.mover = mover;
    g_drag_around_path_scope.count = count;
    for (int i = 0; i < count; ++i) {
        g_drag_around_path_scope.targets[i] = targets[i].tactics_object;
    }
    g_drag_around_executing_mover = mover;
    g_drag_around_moved_count = 0;
    if (passive_level == kDragTagLevel && g_log && InterlockedIncrement(&g_drag_tag_logs) <= 40) {
        char name[64] = {};
        UnitLogName(mover, name, sizeof(name));
        char text[160];
        wsprintfA(text, "drag_tag: %s moves with %d follower(s)", name[0] ? name : "?", count);
        Log(kOwner, text);
    }
    return true;
}

void ClearDragAroundPathScope() {
    MemoryZeroBytes(&g_drag_around_path_scope,
                    sizeof(g_drag_around_path_scope));
}

int ClearSubmergedCollision(void** objects, unsigned char* flags, int cap);
void EdgeWrapCachePathValues(void* grid, const void* path_values, void* mover);
void VisionBlockWindowPaths(const void* path_values);
void SnakeBlockBodyPaths(const void* path_values, void* mover);
void HoleBlockPaths(const void* path_values, void* mover);
void RestoreSubmergedCollision(void** objects, const unsigned char* flags, int count);

void* __fastcall Hook_TacticsGridBuildPathValues(void* grid, void* path_values,
                                                  void* mover, bool mode) {
    ProfileScope profile_scope(kProfPathValues);
    TacticsGridBuildPathValuesFn original =
        g_original_tactics_grid_build_path_values;
    const bool stand_path_scope = mover == g_stand_path_scope_mover;
    if (!original) {
        return path_values;
    }
    if (mover != g_drag_around_path_scope.mover ||
        g_drag_around_path_scope.count <= 0) {
        void* submerged[16];
        unsigned char submerged_flags[16];
        const int submerged_count = ClearSubmergedCollision(submerged, submerged_flags, 16);
        void* result = original(grid, path_values, mover, mode);
        RestoreSubmergedCollision(submerged, submerged_flags, submerged_count);
        VisionBlockWindowPaths(result);
        SnakeBlockBodyPaths(result, mover);
        HoleBlockPaths(result, mover);
        EdgeWrapCachePathValues(grid, result, mover);
        if (stand_path_scope) {
            g_stand_executing_mover = mover;
        }
        return result;
    }

    for (int i = 0; i < g_drag_around_path_scope.count; ++i) {
        auto* target = static_cast<unsigned char*>(
            g_drag_around_path_scope.targets[i]);
        if (!target || !IsReadableAddress(target + 0x61, 1) ||
            !IsWritableAddress(target + 0x61, 1)) {
            continue;
        }
        g_drag_around_path_scope.collision_flags[i] = target[0x61];
        target[0x61] = 0;
    }

    void* result = original(grid, path_values, mover, mode);
    VisionBlockWindowPaths(result);
    SnakeBlockBodyPaths(result, mover);
    HoleBlockPaths(result, mover);
    EdgeWrapCachePathValues(grid, result, mover);

    g_drag_around_executing_mover = mover;
    g_drag_around_disengaged_count = 0;
    g_drag_around_moved_count = 0;
    if (stand_path_scope) {
        g_stand_executing_mover = mover;
    }

    for (int i = 0; i < g_drag_around_path_scope.count; ++i) {
        auto* target = static_cast<unsigned char*>(
            g_drag_around_path_scope.targets[i]);
        if (target && IsWritableAddress(target + 0x61, 1)) {
            target[0x61] = g_drag_around_path_scope.collision_flags[i];
        }
    }
    return result;
}

void MoveDragAroundTargets(void* mover, const DragAroundTarget* targets, int count,
                            int dx, int dy, bool flag_a, bool flag_b,
                            TacticsObjectMoveFn original) {
    if (!mover || !targets || count <= 0 || !original ||
        (dx == 0 && dy == 0)) {
        return;
    }
    bool movable[kMaxDragAroundTargets] = {};
    ResolveDragAroundTargets(mover, targets, count, dx, dy, movable);
    int order[kMaxDragAroundTargets] = {};
    for (int i = 0; i < count; ++i) {
        order[i] = i;
    }
    for (int i = 1; i < count; ++i) {
        const int key = order[i];
        const int key_proj = targets[key].position.x * dx + targets[key].position.y * dy;
        int j = i - 1;
        while (j >= 0 &&
               (targets[order[j]].position.x * dx + targets[order[j]].position.y * dy) < key_proj) {
            order[j + 1] = order[j];
            --j;
        }
        order[j + 1] = key;
    }
    for (int k = 0; k < count; ++k) {
        const int i = order[k];
        if (!movable[i]) {
            continue;
        }
        const BoardPosition destination = {
            targets[i].position.x + dx, targets[i].position.y + dy};
        original(targets[i].tactics_object, PackBoardPosition(destination),
                 targets[i].from_drag_tag ? true : flag_a, true);
        NoteDragAroundMoved(targets[i].tactics_object);
    }
}

struct DragTagGhosts {
    unsigned char* objects[kMaxDragAroundTargets];
    unsigned char flags[kMaxDragAroundTargets];
    int count;
};

void GhostDragTagFollowers(void* mover, const BoardPosition& mover_position, DragTagGhosts* ghosts) {
    DragAroundTarget followers[kMaxDragAroundTargets] = {};
    const int count = CollectDragTagFollowers(mover, mover_position, false, followers);
    ghosts->count = 0;
    for (int i = 0; i < count; ++i) {
        auto* object = static_cast<unsigned char*>(followers[i].tactics_object);
        if (!IsWritableAddress(object + 0x61, 1)) {
            continue;
        }
        ghosts->objects[ghosts->count] = object;
        ghosts->flags[ghosts->count] = object[0x61];
        object[0x61] = 0;
        ++ghosts->count;
    }
}

void RestoreDragTagFollowers(const DragTagGhosts& ghosts) {
    for (int i = 0; i < ghosts.count; ++i) {
        if (IsWritableAddress(ghosts.objects[i] + 0x61, 1)) {
            ghosts.objects[i][0x61] = ghosts.flags[i];
        }
    }
}

bool ReadUnitFootprint(void* character, int* min_x, int* min_y, int* max_x, int* max_y, int* width_out,
                       int* height_out);

void UnstackDragTagFollowers(void* mover, const DragTagGhosts& ghosts, int dx, int dy,
                             TacticsObjectMoveFn original) {
    void* mover_object = FindCharacterTacticsObject(mover);
    BoardPosition at;
    int width = 0;
    int height = 0;
    if (!mover_object || !original || !ReadTacticsPosition(mover_object, &at) ||
        !ReadTacticsGridSize(mover, &width, &height)) {
        return;
    }
    int x0 = at.x, y0 = at.y, x1 = at.x, y1 = at.y;
    int fx0 = 0, fy0 = 0, fx1 = 0, fy1 = 0, fw = 0, fh = 0;
    if (ReadUnitFootprint(mover, &fx0, &fy0, &fx1, &fy1, &fw, &fh)) {
        x0 = fx0;
        y0 = fy0;
        x1 = fx1;
        y1 = fy1;
    }
    auto inside = [&](const BoardPosition& q) { return q.x >= x0 && q.x <= x1 && q.y >= y0 && q.y <= y1; };
    BoardPosition ring[64];
    int ring_count = 0;
    auto add = [&](int x, int y) {
        if (ring_count < 64) ring[ring_count++] = BoardPosition{x, y};
    };
    for (int x = x0; x <= x1; ++x) add(x, y0 - 1);
    for (int y = y0; y <= y1; ++y) add(x1 + 1, y);
    for (int x = x0; x <= x1; ++x) add(x, y1 + 1);
    for (int y = y0; y <= y1; ++y) add(x0 - 1, y);
    add(x0 - 1, y0 - 1);
    add(x1 + 1, y0 - 1);
    add(x1 + 1, y1 + 1);
    add(x0 - 1, y1 + 1);
    for (int i = 0; i < ghosts.count; ++i) {
        BoardPosition p;
        if (!ReadTacticsPosition(ghosts.objects[i], &p) || !inside(p)) {
            continue;
        }
        const BoardPosition back{p.x - dx, p.y - dy};
        bool placed = false;
        for (int k = -1; k < ring_count && !placed; ++k) {
            const BoardPosition to = k < 0 ? back : ring[k];
            if (inside(to) || to.x < 0 || to.y < 0 || to.x >= width || to.y >= height ||
                FindBlockerAtPosition(mover, to)) {
                continue;
            }
            original(ghosts.objects[i], PackBoardPosition(to), true, true);
            NoteDragAroundMoved(ghosts.objects[i]);
            placed = true;
        }
    }
}

void EndDragAroundMoves(bool flag, CharacterEndMoveFn end_move) {
    const int count = g_drag_around_moved_count;
    void* moved[kMaxDragAroundTargets] = {};
    for (int i = 0; i < count; ++i) {
        moved[i] = g_drag_around_moved[i];
    }
    g_drag_around_moved_count = 0;
    for (int i = 0; i < count; ++i) {
        void* dragged = moved[i];
        if (!dragged || UnitIsDead(dragged) || !FindCharacterTacticsObject(dragged)) {
            continue;
        }
        const bool cell_changed = CharacterCellChanged(dragged);
        end_move(dragged, flag);
        TriggerProximityMines(dragged, cell_changed);
        if (!FindNativeAuraState(dragged, false)) {
            RegisterNativeAuraHolder(dragged, nullptr);
        }
    }
}

using DragPreviewDrawFn = void(__fastcall*)(void* brain, void* ability, std::uint64_t target, std::uint64_t other,
                                            int mode);
using AbilityTilesFn = std::uint64_t(__fastcall*)(void* ability, void* out, std::uint64_t from,
                                                  std::uint64_t to);
using AbilityPathFn = std::uint64_t(__fastcall*)(void* ability, void* out, std::uint64_t path_values,
                                                 std::uint64_t from, std::uint64_t to);
constexpr int kAbilityPathSlot = 0x90 / 8;
constexpr int kAbilityAoeTilesSlot = 0xB0 / 8;

struct DragPreviewVtable {
    void** vtable;
    AbilityPathFn path;
    AbilityTilesFn tiles;
};
constexpr int kMaxDragPreviewVtables = 8;
DragPreviewVtable g_drag_preview_vtables[kMaxDragPreviewVtables] = {};
volatile LONG g_logged_drag_preview = 0;

struct DragPreviewTileList {
    std::uint32_t capacity;
    std::uint32_t count;
    std::uint64_t* data;
};

struct DragPreviewPass {
    void* ability;
    void* mover;
    BoardPosition start;
    bool keep_following;
    int mode;
    bool have_end;
    BoardPosition end;
    const DragAroundTarget* targets;
    int target_count;
};
thread_local DragPreviewPass g_drag_preview = {};

const DragPreviewVtable* FindDragPreviewVtable(void** vtable) {
    for (const DragPreviewVtable& v : g_drag_preview_vtables) {
        if (v.vtable && v.vtable == vtable) {
            return &v;
        }
    }
    return nullptr;
}

bool DragPreviewTileFree(const BoardPosition& p, int width, int height) {
    if (p.x < 0 || p.y < 0 || p.x >= width || p.y >= height) {
        return false;
    }
    void* occupant = FindBlockerAtPosition(g_drag_preview.mover, p);
    if (!occupant || occupant == g_drag_preview.mover) {
        return true;
    }
    void* object = FindCharacterTacticsObject(occupant);
    return object && FindDragAroundTargetIndex(g_drag_preview.targets, g_drag_preview.target_count, object) >= 0;
}

std::uint64_t __fastcall DragPreviewPath(void* ability, void* out, std::uint64_t path_values, std::uint64_t from,
                                         std::uint64_t to) {
    const DragPreviewVtable* v = FindDragPreviewVtable(*static_cast<void***>(ability));
    if (!v || !v->path) {
        return 0;
    }
    const std::uint64_t result = v->path(ability, out, path_values, from, to);
    if (!g_drag_preview.ability || g_drag_preview.ability != ability || !out ||
        !IsWritableAddress(out, sizeof(DragPreviewTileList))) {
        return result;
    }
    DragPreviewTileList* tiles = static_cast<DragPreviewTileList*>(out);
    int width = 0;
    int height = 0;
    if (g_drag_preview.mode != 1 || !tiles->data || tiles->count < 2 ||
        !IsWritableAddress(tiles->data, sizeof(std::uint64_t) * tiles->count) ||
        !ReadTacticsGridSize(g_drag_preview.mover, &width, &height)) {
        tiles->count = 0;
        return result;
    }
    BoardPosition mover_path[64] = {};
    const std::uint32_t path_len = tiles->count < 64 ? tiles->count : 64;
    for (std::uint32_t i = 0; i < path_len; ++i) {
        ReadBoardPosition(tiles->data[i], &mover_path[i]);
    }
    BoardPosition cur = g_drag_preview.start;
    tiles->data[0] = PackBoardPosition(cur);
    std::uint32_t kept = 1;
    for (std::uint32_t i = 1; i < path_len; ++i) {
        const int step_dx = mover_path[i].x - mover_path[i - 1].x;
        const int step_dy = mover_path[i].y - mover_path[i - 1].y;
        if (step_dx == 0 && step_dy == 0) {
            continue;
        }
        const BoardPosition next = {cur.x + step_dx, cur.y + step_dy};
        if (!DragPreviewTileFree(next, width, height)) {
            if (!g_drag_preview.keep_following) {
                break;
            }
            continue;
        }
        cur = next;
        tiles->data[kept++] = PackBoardPosition(cur);
    }
    if (kept >= 2) {
        tiles->count = kept;
        g_drag_preview.have_end = true;
        g_drag_preview.end = cur;
    } else {
        tiles->count = 0;
        g_drag_preview.have_end = false;
    }
    return result;
}

std::uint64_t __fastcall DragPreviewTiles(void* ability, void* out, std::uint64_t from, std::uint64_t to) {
    const DragPreviewVtable* v = FindDragPreviewVtable(*static_cast<void***>(ability));
    if (!v || !v->tiles) {
        return 0;
    }
    const std::uint64_t result = v->tiles(ability, out, from, to);
    if (!g_drag_preview.ability || g_drag_preview.ability != ability || !out ||
        !IsWritableAddress(out, sizeof(DragPreviewTileList))) {
        return result;
    }
    DragPreviewTileList* tiles = static_cast<DragPreviewTileList*>(out);
    if (g_drag_preview.mode == 2 && g_drag_preview.have_end && tiles->data && tiles->count >= 1 &&
        IsWritableAddress(tiles->data, sizeof(std::uint64_t))) {
        tiles->data[0] = PackBoardPosition(g_drag_preview.end);
        tiles->count = 1;
    } else {
        tiles->count = 0;
    }
    return result;
}

bool PatchDragPreviewVtable(void* ability) {
    if (!ability || !IsReadableAddress(ability, sizeof(void*))) {
        return false;
    }
    void** vtable = *static_cast<void***>(ability);
    if (FindDragPreviewVtable(vtable)) {
        return true;
    }
    if (!IsReadableAddress(vtable, sizeof(void*) * (kAbilityAoeTilesSlot + 1)) ||
        !IsExecutableAddress(vtable[kAbilityPathSlot], 16) || !IsExecutableAddress(vtable[kAbilityAoeTilesSlot], 16)) {
        return false;
    }
    DragPreviewVtable* slot = nullptr;
    for (DragPreviewVtable& v : g_drag_preview_vtables) {
        if (!v.vtable) {
            slot = &v;
            break;
        }
    }
    if (!slot) {
        return false;
    }
    void** first = &vtable[kAbilityPathSlot];
    const SIZE_T bytes = sizeof(void*) * (kAbilityAoeTilesSlot - kAbilityPathSlot + 1);
    DWORD old_protect = 0;
    if (!VirtualProtect(first, bytes, PAGE_READWRITE, &old_protect)) {
        return false;
    }
    slot->path = reinterpret_cast<AbilityPathFn>(vtable[kAbilityPathSlot]);
    slot->tiles = reinterpret_cast<AbilityTilesFn>(vtable[kAbilityAoeTilesSlot]);
    slot->vtable = vtable;
    vtable[kAbilityPathSlot] = reinterpret_cast<void*>(&DragPreviewPath);
    vtable[kAbilityAoeTilesSlot] = reinterpret_cast<void*>(&DragPreviewTiles);
    DWORD unused = 0;
    VirtualProtect(first, bytes, old_protect, &unused);
    LogOnce(&g_logged_drag_preview, kOwner, "drag_around: move previews now show the dragged units' paths");
    return true;
}

void DragAroundPreviewPasses(void* brain, void* ability, std::uint64_t target, std::uint64_t other, int mode,
                             DragPreviewDrawFn original) {
    if (!original || g_drag_preview.ability || !ability) {
        return;
    }
    void* mover = AbilityCaster(ability);
    int level = 0;
    if (!mover || mover == g_drag_around_executing_mover || !FindDragAroundLevel(mover, &level)) {
        return;
    }
    if (!IsDragMoverMoveAbility(mover, ability)) {
        return;
    }
    void* mover_object = FindCharacterTacticsObject(mover);
    BoardPosition at{};
    if (!mover_object || !ReadTacticsPosition(mover_object, &at)) {
        return;
    }
    DragAroundTarget targets[kMaxDragAroundTargets] = {};
    const int count = CollectDragAroundTargets(mover, at, level, targets, false);
    if (count <= 0 || !PatchDragPreviewVtable(ability)) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        g_drag_preview = {};
        g_drag_preview.ability = ability;
        g_drag_preview.mover = mover;
        g_drag_preview.start = targets[i].position;
        g_drag_preview.keep_following = targets[i].keep_following;
        g_drag_preview.mode = 1;
        g_drag_preview.targets = targets;
        g_drag_preview.target_count = count;
        original(brain, ability, target, other, mode);
        if (g_drag_preview.have_end) {
            g_drag_preview.mode = 2;
            original(brain, ability, target, other, mode);
        }
    }
    g_drag_preview = {};
}
