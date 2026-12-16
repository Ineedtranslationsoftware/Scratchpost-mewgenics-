constexpr int kMaxMineRules = 8;
struct MineRule {
    char ability[kIdBufSize];
    char name_key[kIdBufSize];
    char desc_key[kIdBufSize];
    bool proximity;
};
MineRule g_mine_rules[kMaxMineRules] = {};
int g_mine_rule_count = 0;

void BuildMineRules() {
    for (int i = 0; i < g_gimmick_rule_count && g_mine_rule_count < kMaxMineRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "mine")) {
            continue;
        }
        MineRule& out = g_mine_rules[g_mine_rule_count++];
        CopyRuleText(out.ability, kIdBufSize, rule.passive);
        out.name_key[0] = 0;
        out.desc_key[0] = 0;
        GetRuleArg(rule.args, "name_key", out.name_key, kIdBufSize);
        GetRuleArg(rule.args, "desc_key", out.desc_key, kIdBufSize);
        out.proximity = RuleArgBool(rule.args, "proximity", false);
    }
}

constexpr std::uint32_t kTrapVtableRva = 0xF353E8;
constexpr std::uint32_t kLandMineVtableRva = 0xF35218;
constexpr std::uint32_t kTrapCharacterOnTileEndMoveRva = 0x8FC070;
constexpr int kTrapCharacterOnTileEndMoveSlot = 38;
constexpr int kTacticsObjectTileOwnerOffset = 0xA0;
constexpr int kTrapSpentOffset = 0x138;
constexpr int kTrapSourceCharacterOffset = 0x150;
constexpr int kTrapSourceCharacterGenerationOffset = 0x158;
constexpr int kCharacterLastEndMoveCellOffset = 0xDE8;
constexpr int kMaxProximityMineCandidates = 8;
using TrapCharacterOnTileEndMoveFn = void(__fastcall*)(void* trap,
                                                       void* character);
volatile LONG g_logged_proximity_scan = 0;
volatile LONG g_logged_proximity_unmarked = 0;
volatile LONG g_logged_proximity_trigger = 0;
volatile LONG g_logged_proximity_vtable_mismatch = 0;

bool CharacterCellChanged(void* character) {
    void* tactics = FindCharacterTacticsObject(character);
    BoardPosition current;
    if (!tactics || !ReadTacticsPosition(tactics, &current) ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kCharacterLastEndMoveCellOffset,
                           sizeof(int) * 2)) {
        return false;
    }
    const int last_x = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterLastEndMoveCellOffset);
    const int last_y = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterLastEndMoveCellOffset +
        sizeof(int));
    return last_x != current.x || last_y != current.y;
}

bool TrapVtableIsKnown(const void* trap) {
    if (!trap || !IsReadableAddress(trap, sizeof(void*))) {
        return false;
    }
    const std::uintptr_t vtable =
        *reinterpret_cast<const std::uintptr_t*>(trap);
    return vtable == g_game_base + kTrapVtableRva ||
           vtable == g_game_base + kLandMineVtableRva;
}

bool TrapSourceHasAbility(const char* trap, const char* ability_id) {
    if (!g_character_find_ability ||
        !IsReadableAddress(trap + kTrapSourceCharacterOffset,
                           sizeof(void*)) ||
        !IsReadableAddress(trap + kTrapSourceCharacterGenerationOffset,
                           sizeof(std::uint64_t))) {
        return false;
    }
    void* source = *reinterpret_cast<void* const*>(
        trap + kTrapSourceCharacterOffset);
    const std::uint64_t generation = *reinterpret_cast<const std::uint64_t*>(
        trap + kTrapSourceCharacterGenerationOffset);
    if (!source ||
        !IsReadableAddress(static_cast<const char*>(source) - 8,
                           sizeof(std::uint64_t)) ||
        *reinterpret_cast<const std::uint64_t*>(
            static_cast<const char*>(source) - 8) != generation) {
        return false;
    }
    void* tactics = FindCharacterTacticsObject(source);
    void* back = nullptr;
    if (!tactics || !ReadTacticsObjectCharacter(tactics, &back) ||
        back != source) {
        return false;
    }
    GameString id;
    if (!InitGameString(&id, ability_id)) {
        return false;
    }
    void* ability = g_character_find_ability(source, &id, true);
    FreeGameString(&id);
    return ability != nullptr;
}

bool TrapSourceOwnsProximityAbility(const char* trap) {
    for (int i = 0; i < g_mine_rule_count; ++i) {
        if (g_mine_rules[i].proximity &&
            TrapSourceHasAbility(trap, g_mine_rules[i].ability)) {
            return true;
        }
    }
    return false;
}

void TriggerProximityMines(void* character, bool moved) {
    ProfileScope profile_scope(kProfProximityMines);
    if (!moved || !character || !g_game_base ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kCharacterCurrentHealthOffset + sizeof(int),
                           sizeof(int)) ||
        *reinterpret_cast<const int*>(static_cast<const char*>(character) +
                                      kCharacterCurrentHealthOffset) <= 0) {
        return;
    }
    void* tactics = FindCharacterTacticsObject(character);
    BoardPosition here;
    if (!tactics || !ReadTacticsPosition(tactics, &here) ||
        !IsReadableAddress(static_cast<const char*>(tactics) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        return;
    }
    const char* grid = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(tactics) + kTacticsObjectGridOffset);
    if (!grid ||
        !IsReadableAddress(grid + kGridWidthOffset, sizeof(int)) ||
        !IsReadableAddress(grid + kGridHeightOffset, sizeof(int)) ||
        !IsReadableAddress(grid + kGridCellsOffset, sizeof(void*))) {
        return;
    }
    const int width = *reinterpret_cast<const int*>(grid + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(grid + kGridHeightOffset);
    const char* cells =
        *reinterpret_cast<const char* const*>(grid + kGridCellsOffset);
    if (!cells || width <= 0 || width > 64 || height <= 0 || height > 64) {
        return;
    }

    const std::uintptr_t vtable = g_game_base + kTrapVtableRva;
    const void* slot_address = reinterpret_cast<const void*>(
        vtable + sizeof(void*) * kTrapCharacterOnTileEndMoveSlot);
    if (!IsReadableAddress(slot_address, sizeof(void*)) ||
        *reinterpret_cast<const std::uintptr_t*>(slot_address) !=
            g_game_base + kTrapCharacterOnTileEndMoveRva) {
        LogOnce(&g_logged_proximity_vtable_mismatch, kOwner,
                "proximity mines: Trap vtable slot 38 did not match; disabled");
        return;
    }

    void* candidates[kMaxProximityMineCandidates];
    int candidate_count = 0;
    static const int kDx[4] = {1, -1, 0, 0};
    static const int kDy[4] = {0, 0, 1, -1};
    for (int d = 0; d < 4; ++d) {
        const int x = here.x + kDx[d];
        const int y = here.y + kDy[d];
        if (x < 0 || y < 0 || x >= width || y >= height) {
            continue;
        }
        const char* cell = cells + (y * width + x) * kGridCellStride;
        if (!IsReadableAddress(cell + kGridCellObjectCountOffset,
                               sizeof(std::uint32_t)) ||
            !IsReadableAddress(cell + kGridCellObjectsOffset,
                               sizeof(void*))) {
            continue;
        }
        const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(
            cell + kGridCellObjectCountOffset);
        void* const* objects = *reinterpret_cast<void* const* const*>(
            cell + kGridCellObjectsOffset);
        if (!objects || count > 16 ||
            !IsReadableAddress(objects, count * sizeof(void*))) {
            continue;
        }
        for (std::uint32_t i = 0; i < count; ++i) {
            const char* entry = static_cast<const char*>(objects[i]);
            if (!entry ||
                !IsReadableAddress(entry + kTacticsObjectTileOwnerOffset,
                                   sizeof(void*))) {
                continue;
            }
            const char* trap = *reinterpret_cast<const char* const*>(
                entry + kTacticsObjectTileOwnerOffset);
            if (!trap || !TrapVtableIsKnown(trap) ||
                !IsReadableAddress(trap + kTrapSpentOffset, 1) ||
                *reinterpret_cast<const unsigned char*>(trap +
                                                        kTrapSpentOffset) !=
                    0) {
                continue;
            }
            if (!TrapSourceOwnsProximityAbility(trap)) {
                LogOnce(&g_logged_proximity_unmarked, kOwner,
                        "proximity mines: adjacent trap is not a Tier 2 Minefield mine");
                continue;
            }
            if (candidate_count < kMaxProximityMineCandidates) {
                candidates[candidate_count++] = const_cast<char*>(trap);
            }
        }
    }
    if (candidate_count == 0) {
        return;
    }
    LogOnce(&g_logged_proximity_scan, kOwner,
            "proximity mines: found a marked mine next to a unit that moved");
    for (int i = 0; i < candidate_count; ++i) {
        void* trap = candidates[i];
        const auto* trap_vtable = *reinterpret_cast<void* const* const*>(trap);
        auto trigger = reinterpret_cast<TrapCharacterOnTileEndMoveFn>(
            trap_vtable[kTrapCharacterOnTileEndMoveSlot]);
        trigger(trap, character);
        LogOnce(&g_logged_proximity_trigger, kOwner,
                "proximity mines: triggered a marked mine");
    }
}

constexpr std::uint32_t kSpawnCustomTrapRva = 0x8FD040;
constexpr std::uint32_t kGameStringAssignRva = 0x52AE0;
constexpr int kGridTrapListCountOffset = 0xDC;
constexpr int kGridTrapListDataOffset = 0xE0;
constexpr int kTrapNameKeyOffset = 0xF0;
constexpr int kTrapDescKeyOffset = 0x110;
constexpr unsigned char kExpectedSpawnCustomTrapPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20,
};
constexpr unsigned char kExpectedGameStringAssignPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x56, 0x57, 0x41, 0x57, 0x48, 0x83,
    0xEC, 0x20,
};
using SpawnCustomTrapFn = void(__fastcall*)(long long* effect,
                                            std::uint64_t position,
                                            std::uint64_t unused,
                                            long long* damage_context);
using GameStringAssignFn = void*(__fastcall*)(void* string, const char* text,
                                              SIZE_T length);
SpawnCustomTrapFn g_original_spawn_custom_trap = nullptr;
volatile LONG g_logged_mine_rename = 0;
volatile LONG g_logged_mine_rename_skipped = 0;

void SetTrapText(char* trap, int offset, const char* text) {
    if (!g_game_base || !trap ||
        !PrologueMatches(g_game_base, kGameStringAssignRva,
                         kExpectedGameStringAssignPrologue,
                         sizeof(kExpectedGameStringAssignPrologue)) ||
        !IsReadableAddress(trap + offset, sizeof(GameString))) {
        return;
    }
    auto assign = reinterpret_cast<GameStringAssignFn>(
        g_game_base + kGameStringAssignRva);
    assign(trap + offset, text, StringLength(text));
}

void RenameNewestHermitMine(long long* effect) {
    if (!effect || !g_game_base ||
        !IsReadableAddress(effect, sizeof(void*))) {
        return;
    }
    const char* c0 = reinterpret_cast<const char*>(*effect);
    if (!c0 || !IsReadableAddress(c0 + 0x18, sizeof(void*))) {
        return;
    }
    const char* c1 = *reinterpret_cast<const char* const*>(c0 + 0x18);
    if (!c1 || !IsReadableAddress(c1 + 8, sizeof(void*))) {
        return;
    }
    const char* grid = *reinterpret_cast<const char* const*>(c1 + 8);
    if (!grid ||
        !IsReadableAddress(grid + kGridTrapListCountOffset,
                           sizeof(std::uint32_t)) ||
        !IsReadableAddress(grid + kGridTrapListDataOffset, sizeof(void*))) {
        return;
    }
    const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(
        grid + kGridTrapListCountOffset);
    void* const* list = *reinterpret_cast<void* const* const*>(
        grid + kGridTrapListDataOffset);
    if (count == 0 || count > 4096 || !list ||
        !IsReadableAddress(&list[count - 1], sizeof(void*))) {
        return;
    }
    char* trap = static_cast<char*>(list[count - 1]);
    if (!trap || !TrapVtableIsKnown(trap)) {
        return;
    }
    const char* name_key = nullptr;
    const char* desc_key = nullptr;
    bool is_rule_mine = false;
    for (int i = 0; i < g_mine_rule_count; ++i) {
        if (TrapSourceHasAbility(trap, g_mine_rules[i].ability)) {
            is_rule_mine = true;
            if (g_mine_rules[i].name_key[0]) name_key = g_mine_rules[i].name_key;
            if (g_mine_rules[i].desc_key[0]) desc_key = g_mine_rules[i].desc_key;
            break;
        }
    }
    if (!is_rule_mine) {
        LogOnce(&g_logged_mine_rename_skipped, kOwner,
                "custom trap spawned by something other than a rule mine; left as-is");
        return;
    }
    if (name_key) SetTrapText(trap, kTrapNameKeyOffset, name_key);
    if (desc_key) SetTrapText(trap, kTrapDescKeyOffset, desc_key);
    LogOnce(&g_logged_mine_rename, kOwner,
            "renamed a Minefield mine's trap name and description");
}

void __fastcall Hook_SpawnCustomTrap(long long* effect,
                                     std::uint64_t position,
                                     std::uint64_t unused,
                                     long long* damage_context) {
    SpawnCustomTrapFn original = g_original_spawn_custom_trap;
    if (!original) {
        return;
    }
    original(effect, position, unused, damage_context);
    RenameNewestHermitMine(effect);
}

constexpr std::uint32_t kTrapOnTriggerRva = 0x8FC380;
constexpr unsigned char kExpectedTrapOnTriggerPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18,
    0x56, 0x57, 0x41, 0x56, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00,
};
using TrapOnTriggerFn = void(__fastcall*)(void* trap);
TrapOnTriggerFn g_original_trap_on_trigger = nullptr;

void* TrapTacticsObject(const void* trap) {
    if (!trap ||
        !IsReadableAddress(static_cast<const char*>(trap) + 0x38,
                           sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void* const*>(static_cast<const char*>(trap) +
                                           0x38);
}

constexpr std::uint32_t kApplyEffectContextAtCellRva = 0x8CB8E0;
constexpr std::uint32_t kCurrentEffectTeamGlobalRva = 0x1331C40;
constexpr int kTrapGridOffset = 0x40;
constexpr int kTrapTeamOffset = 0x68;
constexpr int kTrapEffectContextOffset = 0x160;
constexpr int kTrapCellKeyOffset = 0x1FC;
constexpr unsigned char kExpectedApplyEffectContextAtCellPrologue[] = {
    0x45, 0x85, 0xC0, 0x0F, 0x88, 0x98, 0x00, 0x00,
};
using ApplyEffectContextAtCellFn = void(__fastcall*)(void* grid, void* context,
                                                     std::uint64_t cell);
volatile LONG g_logged_mine_blast = 0;
volatile LONG g_logged_mine_blast_unavailable = 0;

bool IsHermitMineTrap(const char* trap) {
    if (!trap || !TrapVtableIsKnown(trap)) {
        return false;
    }
    for (int i = 0; i < g_mine_rule_count; ++i) {
        if (TrapSourceHasAbility(trap, g_mine_rules[i].ability)) {
            return true;
        }
    }
    return false;
}

void ApplyMineBlastToNeighbors(char* trap) {
    if (!g_game_base || !IsHermitMineTrap(trap) ||
        !PrologueMatches(g_game_base, kApplyEffectContextAtCellRva,
                         kExpectedApplyEffectContextAtCellPrologue,
                         sizeof(kExpectedApplyEffectContextAtCellPrologue))) {
        LogOnce(&g_logged_mine_blast_unavailable, kOwner,
                "mine blast: not a Minefield mine or apply function unavailable");
        return;
    }
    void* tactics_object = TrapTacticsObject(trap);
    BoardPosition center;
    if (!tactics_object || !ReadTacticsPosition(tactics_object, &center) ||
        !IsReadableAddress(trap + kTrapGridOffset, sizeof(void*)) ||
        !IsReadableAddress(trap + kTrapTeamOffset, sizeof(std::uint32_t)) ||
        !IsReadableAddress(trap + kTrapCellKeyOffset, sizeof(std::uint64_t))) {
        return;
    }
    void* grid = *reinterpret_cast<void* const*>(trap + kTrapGridOffset);
    if (!grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridWidthOffset,
                           sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridHeightOffset,
                           sizeof(int))) {
        return;
    }
    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    volatile std::uint32_t* team_global =
        reinterpret_cast<volatile std::uint32_t*>(g_game_base +
                                                  kCurrentEffectTeamGlobalRva);
    if (!IsReadableAddress(const_cast<const std::uint32_t*>(team_global),
                           sizeof(std::uint32_t))) {
        return;
    }
    auto apply = reinterpret_cast<ApplyEffectContextAtCellFn>(
        g_game_base + kApplyEffectContextAtCellRva);
    const std::uint32_t team =
        *reinterpret_cast<const std::uint32_t*>(trap + kTrapTeamOffset);
    const std::uint64_t saved_key =
        *reinterpret_cast<const std::uint64_t*>(trap + kTrapCellKeyOffset);
    static const int kDx[4] = {1, -1, 0, 0};
    static const int kDy[4] = {0, 0, 1, -1};
    for (int d = 0; d < 4; ++d) {
        const BoardPosition neighbor = {center.x + kDx[d], center.y + kDy[d]};
        if (neighbor.x < 0 || neighbor.y < 0 || neighbor.x >= width ||
            neighbor.y >= height) {
            continue;
        }
        const std::uint64_t key = PackBoardPosition(neighbor);
        *reinterpret_cast<std::uint64_t*>(trap + kTrapCellKeyOffset) = key;
        *team_global = team;
        apply(grid, trap + kTrapEffectContextOffset, key);
        *team_global = 0xFFFFFFFFu;
    }
    *reinterpret_cast<std::uint64_t*>(trap + kTrapCellKeyOffset) = saved_key;
    LogOnce(&g_logged_mine_blast, kOwner,
            "mine blast: applied a Minefield mine's damage to its 4 neighbours");
}

void __fastcall Hook_TrapOnTrigger(void* trap) {
    TrapOnTriggerFn original = g_original_trap_on_trigger;
    if (!original) {
        return;
    }
    original(trap);
    ApplyMineBlastToNeighbors(static_cast<char*>(trap));
}
