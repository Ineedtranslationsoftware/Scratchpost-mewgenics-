constexpr int kRangeModeGroundMove = 1;
TrampleDashOnTriggerFn g_original_trample_dash_on_trigger = nullptr;
AbilityApplyAtTileFn g_original_ability_apply_at_tile = nullptr;
ThrowAbilityTargetsFn g_original_throw_ability_targets = nullptr;
volatile LONG g_logged_peanut_target_build_state = 0;
volatile LONG g_logged_peanut_target_valid_state = 0;
volatile LONG g_logged_follow_up_release = 0;
bool g_clone_reentry = false;
volatile LONG g_logged_clone = 0;
volatile LONG g_logged_clone_seen = 0;
volatile LONG g_logged_hollow_seen = 0;

struct GrappledTargetCacheScope {
    GrappledTargetCacheScope() {
        ClearGrappledTargetCache();
        g_grappled_target_cache_active = true;
    }
    ~GrappledTargetCacheScope() {
        g_grappled_target_cache_active = false;
        ClearGrappledTargetCache();
    }
};

volatile LONG g_logged_module_mirror_hit = 0;

std::uint32_t* __fastcall Hook_ThrowAbilityTargets(
    void* ability, std::uint32_t* output, std::uint64_t selected) {
    ProfileScope profile_scope(kProfThrowTargets);
    ThrowAbilityTargetsFn original = g_original_throw_ability_targets;
    if (!original) {
        return output;
    }
    std::uint32_t* result = original(ability, output, selected);
    if (!result || !ability) {
        return result;
    }

    if (AbilityKeywords(ability)->throw_grappled_only && g_native_status_component_query &&
        g_native_game_free && result[1] <= 128 &&
        IsReadableAddress(result + 2, sizeof(void*)) &&
        (result[1] == 0 ||
         (*reinterpret_cast<void**>(result + 2) &&
          IsReadableAddress(*reinterpret_cast<void**>(result + 2),
                            result[1] * sizeof(void*))))) {
        void** candidates = *reinterpret_cast<void***>(result + 2);
        std::uint32_t kept = 0;
        for (std::uint32_t i = 0; i < result[1]; ++i) {
            if (NativeCharacterHasStatus(candidates[i], kGrappledStatusComponentId)) {
                candidates[kept++] = candidates[i];
            }
        }
        result[1] = kept;
        return result;
    }

    const char* only_tag = AbilityKeywords(ability)->throw_only_tag;
    if (only_tag[0] && result[1] <= 128 &&
        IsReadableAddress(result + 2, sizeof(void*)) &&
        (result[1] == 0 ||
         (*reinterpret_cast<void**>(result + 2) &&
          IsReadableAddress(*reinterpret_cast<void**>(result + 2),
                            result[1] * sizeof(void*))))) {
        void** candidates = *reinterpret_cast<void***>(result + 2);
        std::uint32_t kept = 0;
        for (std::uint32_t i = 0; i < result[1]; ++i) {
            if (UnitHasRingTag(candidates[i], only_tag)) {
                candidates[kept++] = candidates[i];
            }
        }
        result[1] = kept;
        ScratchpostFilterThrowTargets(ability, result);
        return result;
    }

    ScratchpostFilterThrowTargets(ability, result);

    void* caster = AbilityCaster(ability);
    PendingFollowUpState* state = FindPendingFollowUp(caster);
    if (!state || !AbilityHasId(ability, state->follow_up_id)) {
        return result;
    }
    if (!PendingFollowUpTargetAlive(*state)) {
        ClearPendingFollowUp(caster);
        return result;
    }
    if (result[1] > 128 ||
        !IsReadableAddress(result + 2, sizeof(void*)) ||
        (result[1] != 0 &&
         (!*reinterpret_cast<void**>(result + 2) ||
          !IsReadableAddress(*reinterpret_cast<void**>(result + 2),
                             result[1] * sizeof(void*))))) {
        return result;
    }

    void** candidates = *reinterpret_cast<void***>(result + 2);
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < result[1]; ++i) {
        if (candidates[i] == state->target) {
            candidates[kept++] = candidates[i];
        }
    }
    result[1] = kept;
    if (kept == 0) {
        ClearPendingFollowUp(caster);
        LogOnce(&g_logged_follow_up_release, kOwner,
                "released a follow-up whose target can no longer be thrown");
    }
    return result;
}

bool __fastcall Hook_AbilityTargetValid(void* ability,
                                         std::uint64_t target,
                                         std::uint64_t reference) {
    ProfileScope profile_scope(kProfTargetValid);
    AbilityTargetValidFn original = g_original_ability_target_valid;
    if (!original) {
        return true;
    }

    const bool result = original(ability, target, reference);
    if (result && StandBrainFilterActive(ability)) {
        ProfileScope brain_scope(kProfStandBrainFilter);
        BoardPosition brain_destination;
        if (ReadBoardPosition(target, &brain_destination) &&
            !StandBrainTileAllowed(ability, brain_destination)) {
            return false;
        }
    }
    if (result && !ObstacleLineOfSightAllowed(ability, target, reference)) {
        return false;
    }
    if (result && !CatWalksTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !GrappledTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !InanimateTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !ScratchpostTargetAllowed(ability, target, reference)) {
        return false;
    }
    if (result && !StatuePushTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !StatueLandTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !ThrowTowardTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !ThrowIntoTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !EnemyWithinAllowed(ability)) {
        return false;
    }
    if (result && !FarTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !EnemyCardsTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !FarWallTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !CandleSteerTargetAllowed(ability, target, reference)) {
        return false;
    }
    if (result && !SpiralTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !BoardRingTargetAllowed(ability)) {
        return false;
    }
    if (result && !BoardRingAvoidAllowed(ability, target)) {
        return false;
    }
    if (result && !PocketLoadTargetAllowed(ability)) {
        return false;
    }
    if (result && !PocketVolleyTargetAllowed(ability)) {
        return false;
    }
    if (result && !PocketBlindTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !TapeTargetAllowed(ability, target)) {
        return false;
    }
    if (result && (!VacuumAllowed(ability,target) || !GearLaserTargetAllowed(ability, target))) {
        return false;
    }
    if (result && !StandOrderTargetAllowed(ability, target)) {
        return false;
    }
    if (result && !ForecastTileAllowed(ability, target)) {
        return false;
    }
    const int front_cone_distance =
        LookupFrontConeRestrictionDistance(ability, false);
    const int minimum_distance = CustomRestrictionDistance(ability);
    void* caster = nullptr;
    if (result && (front_cone_distance > 0 || minimum_distance > 0) &&
        IsReadableAddress(static_cast<const char*>(ability) + 0x10 +
                              sizeof(void*),
                          sizeof(void*))) {
        caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    }
    if (result && front_cone_distance > 0) {
        BoardPosition destination;
        if (caster && ReadBoardPosition(target, &destination) &&
            !ConeRestrictionAllows(ability, caster, destination, reference,
                                   front_cone_distance)) {
            return false;
        }
    }
    if (!result || minimum_distance == 0) {
        return result;
    }

    BoardPosition destination;
    if (!ReadBoardPosition(target, &destination)) {
        return result;
    }

    BoardPosition units[64];
    const int unit_count =
        CollectCachedPeanutStyleUnits(ability, caster, units, 64);
    const bool allowed = PeanutStyleDestinationAllowed(
        destination, units, unit_count, minimum_distance);
    if (!allowed) {
        LogOnce(&g_logged_peanut_target_valid_state, kSculptureOwner,
                "Ability::TargetIsValid rejected a custom-restricted tile");
    }
    return allowed;
}

using AbilityValidDirectionsFn = std::uint32_t*(__fastcall*)(void* ability, std::uint32_t* out,
                                                             std::uint64_t from, std::uint64_t extra);
AbilityValidDirectionsFn g_original_ability_valid_directions = nullptr;

std::uint32_t* __fastcall Hook_AbilityValidDirections(void* ability, std::uint32_t* out,
                                                       std::uint64_t from, std::uint64_t extra) {
    if (!g_original_ability_valid_directions) {
        if (out) {
            MemoryZeroBytes(out, 0x10);
        }
        return out;
    }
    std::uint32_t* result = g_original_ability_valid_directions(ability, out, from, extra);
    CandleSteerFilterDirections(ability, result);
    return result;
}

volatile LONG g_logged_clone_native = 0;

void __fastcall Hook_AbilityApplyAtTileBody(void* ability, std::uint64_t tile,
                                              std::uint64_t source, bool flag);

void __fastcall Hook_AbilityApplyAtTile(void* ability, std::uint64_t tile,
                                          std::uint64_t source, bool flag) {
    ProfileScope profile_scope(kProfApplyAtTile);
    if (RicochetHoldsNativeHit(ability)) {
        return;
    }
    void* const previous = g_duke_applying_ability;
    g_duke_applying_ability = ability;
    ElementSwapBeforeApply(ability);
    if (BoardRingSkipTile(ability, tile) || VisionLosSkipTile(ability, tile)) {
        g_duke_applying_ability = previous;
        return;
    }
    BoardRingBeforeSpawn(ability, tile);
    StoreSnackBeforeApply(ability, tile);
    ExplosiveAttackBeforeApply(ability, tile);
    if (!SceneWarnApplyAtTile(ability) && !WallSwapWarnApplyAtTile(ability) && !DropWarnApplyAtTile(ability) &&
        !BulletPathApplyAtTile(ability, tile, source, flag, g_original_ability_apply_at_tile)) {
        const CopyElementsState copied = CopyElementsBefore(ability, tile);
        TempTileRoundsScope temp_tile_scope(ability);
        Hook_AbilityApplyAtTileBody(ability, tile, source, flag);
        CopyElementsAfter(ability, copied);
    }
    BoardRingAfterApply(ability, tile);
    HoleAfterApply(ability, tile);
    DrillAfterApply(ability, tile);
    BreakBlocksAfterApply(ability, tile);
    SceneShiftNowAfterApply(ability);
    StoreSnackAfterApply(ability);
    g_duke_applying_ability = previous;
    ExplosiveAttackAfterApply(ability);
}

void __fastcall Hook_AbilityApplyAtTileBody(void* ability, std::uint64_t tile,
                                              std::uint64_t source, bool flag) {
    AbilityApplyAtTileFn original = g_original_ability_apply_at_tile;
    if (!original) {
        return;
    }
    if ((g_clone_count <= 0 && g_hollow_count <= 0 && !g_module_mirror_active) ||
        g_clone_reentry || g_hollow_reentry || !ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                           sizeof(void*))) {
        original(ability, tile, source, flag);
        return;
    }
    void* caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    const int mirror_axis = ModuleMirrorAxis(caster);
    if (mirror_axis && AbilityKeywords(ability)->module_id[0] &&
        !AbilityKeywords(ability)->module_no_upgrades) {
        CloneAoeState* mirror_state = FindCloneAoeState(ability);
        if (mirror_state) {
            for (int i = 0; i < mirror_state->mirror_count; ++i) {
                if (mirror_state->mirror_only[i] == tile) {
                    mirror_state->native_confirmed = true;
                    original(ability, tile, source, flag);
                    return;
                }
            }
        }
        original(ability, tile, source, flag);
        if (mirror_state && mirror_state->native_confirmed) {
            return;
        }
        int width = 0;
        int height = 0;
        BoardPosition here;
        if (!ReadTacticsGridSize(caster, &width, &height) || width <= 0 ||
            height <= 0 || !ReadBoardPosition(tile, &here)) {
            return;
        }
        const BoardPosition mirror =
            mirror_axis == 1 ? BoardPosition{here.x, height - 1 - here.y}
                             : BoardPosition{width - 1 - here.x, here.y};
        if (mirror.x == here.x && mirror.y == here.y) {
            return;
        }
        g_clone_reentry = true;
        LogOnce(&g_logged_module_mirror_hit, kOwner,
                "module_mirror: applied a mirrored module hit by hand");
        original(ability, PackBoardPosition(mirror), source, flag);
        g_clone_reentry = false;
        return;
    }
    if (g_hollow_count > 0 && caster) {
        int hollow_level = 1;
        const int hollow_rule = FindHollowRule(caster, ability, &hollow_level);
        if (hollow_rule >= 0) {
            LogOnce(&g_logged_hollow_seen, kOwner,
                    "hollow_copy: saw a bug's ability applied to a tile");
            original(ability, tile, source, flag);
            ApplyHollowCopies(original, ability, caster, tile, source, flag,
                              hollow_rule, hollow_level);
            return;
        }
    }
    int level = 1;
    int rule = -1;
    for (int i = 0; caster && i < g_clone_count; ++i) {
        if (CharacterHasPassive(caster, g_clone_passive[i], &level)) {
            rule = i;
            break;
        }
    }
    if (rule < 0) {
        original(ability, tile, source, flag);
        return;
    }
    if (g_clone_skip_prefix[rule][0]) {
        const void* ability_gon = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(ability) + 0x28);
        char id[kIdBufSize] = {};
        if (ability_gon &&
            IsReadableAddress(static_cast<const char*>(ability_gon) + 0x88,
                              sizeof(GameString)) &&
            StdStringReadValue(static_cast<const char*>(ability_gon) + 0x88, id,
                               sizeof(id))) {
            const SIZE_T prefix_length = StringLength(g_clone_skip_prefix[rule]);
            if (MemoryEquals(id, g_clone_skip_prefix[rule], prefix_length)) {
                original(ability, tile, source, flag);
                return;
            }
        }
    }
    LogOnce(&g_logged_clone_seen, kOwner,
            "shadow_clone: saw an ability of an owner applied to a tile");
    CloneAoeState* state = FindCloneAoeState(ability);
    if (state) {
        for (int i = 0; i < state->mirror_count; ++i) {
            if (state->mirror_only[i] == tile) {
                state->native_confirmed = true;
                LogOnce(&g_logged_clone_native, kOwner,
                        "shadow_clone: the game applied a mirrored tile itself");
                g_clone_reentry = true;
                g_clone_owner = caster;
                g_clone_rule = rule;
                g_clone_level = level >= 2 ? 2 : 1;
                original(ability, tile, source, flag);
                g_clone_owner = nullptr;
                g_clone_reentry = false;
                return;
            }
        }
    }
    original(ability, tile, source, flag);
    if (state && state->native_confirmed) {
        return;
    }
    int width = 0;
    int height = 0;
    BoardPosition here;
    if (!ReadTacticsGridSize(caster, &width, &height) || width <= 0 ||
        height <= 0 || !ReadBoardPosition(tile, &here)) {
        return;
    }
    const BoardPosition mirror = {width - 1 - here.x, height - 1 - here.y};
    if (mirror.x == here.x && mirror.y == here.y) {
        return;
    }
    g_clone_reentry = true;
    g_clone_owner = caster;
    g_clone_rule = rule;
    g_clone_level = level >= 2 ? 2 : 1;
    LogOnce(&g_logged_clone, kOwner,
            "shadow_clone: applied a mirrored copy of an ability");
    original(ability, PackBoardPosition(mirror), source, flag);
    g_clone_owner = nullptr;
    g_clone_reentry = false;
}

bool AbilityTargetBuildBody(void* ability, bool flag_a, bool flag_b) {
    ProfileScope profile_scope(kProfTargetBuild);
    GrappledTargetCacheScope grappled_target_cache_scope;
    if (AbilityHasDirection360(ability) &&
        IsWritableAddress(static_cast<char*>(ability) + 0xD0, sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(ability) + 0xD0) = 0;
    }
    EnableRicochetPreview(ability);
    MaybeInstallCloneAoeProvider(ability);
    MaybeInstallBulletPathAoeProvider(ability);
    AbilityTargetBuildFn original = g_original_ability_target_build;
    bool result = original ? original(ability, flag_a, flag_b) : false;
    if (ability &&
        (AbilityIsRicochet(ability)) &&
        IsReadableAddress(static_cast<const char*>(ability) + 0x620,
                          sizeof(std::uint64_t))) {
        g_ricochet_damage_ability = nullptr;
        g_ricochet_damage_selected = 0;
    }
    ProcessWeepingAngelProbe(ability);
    if (result && StandBrainFilterActive(ability)) {
        result = FilterStandBrainTargetList(ability);
    }
    if (result && !FilterStatueLandTargets(ability)) {
        result = false;
    }
    if (result && !FilterThrowTowardTargets(ability)) {
        result = false;
    }
    if (result && !FilterThrowIntoTargets(ability)) {
        result = false;
    }
    if (result && (!EnemyWithinAllowed(ability) || !FilterFarFromEnemiesTargets(ability))) {
        result = false;
    }
    if (result && !FilterAntiSocialMoveTargets(ability)) {
        result = false;
    }
    if (result && FilterGrappledTargetList(ability) &&
        IsReadableAddress(static_cast<const char*>(ability) +
                              kAbilityTargetListOffset + sizeof(std::uint32_t),
                          sizeof(std::uint32_t)) &&
        *reinterpret_cast<const std::uint32_t*>(
            static_cast<const char*>(ability) + kAbilityTargetListOffset +
            sizeof(std::uint32_t)) == 0) {
        result = false;
    }
    const int front_cone_distance =
        LookupFrontConeRestrictionDistance(ability, false);
    if (result && front_cone_distance > 0 &&
        IsReadableAddress(static_cast<const char*>(ability) +
                              kAbilityTargetListOffset + 8,
                          sizeof(void*))) {
        auto* front_list = static_cast<char*>(ability) +
                           kAbilityTargetListOffset;
        const std::uint32_t front_count =
            *reinterpret_cast<const std::uint32_t*>(front_list + 4);
        std::uint64_t* front_targets =
            *reinterpret_cast<std::uint64_t**>(front_list + 8);
        void* front_caster = nullptr;
        if (IsReadableAddress(static_cast<const char*>(ability) + 0x10 +
                                  sizeof(void*),
                              sizeof(void*))) {
            front_caster = *reinterpret_cast<void**>(
                static_cast<char*>(ability) + 0x10);
        }
        if (front_caster && front_targets && front_count <= 256 &&
            IsReadableAddress(front_targets,
                              front_count * sizeof(std::uint64_t))) {
            std::uint32_t kept = 0;
            for (std::uint32_t i = 0; i < front_count; ++i) {
                BoardPosition destination;
                if (!ReadBoardPosition(front_targets[i], &destination) ||
                    ConeRestrictionAllows(ability, front_caster, destination,
                                          0, front_cone_distance)) {
                    front_targets[kept++] = front_targets[i];
                }
            }
            *reinterpret_cast<std::uint32_t*>(front_list + 4) = kept;
        }
    }
    const int minimum_distance = CustomRestrictionDistance(ability);
    if (minimum_distance == 0) {
        return result;
    }
    if (!result) {
        return result;
    }
    if (!IsReadableAddress(static_cast<const char*>(ability) +
                               kAbilityTargetListOffset + 8,
                           sizeof(void*))) {
        return result;
    }
    auto* list = static_cast<char*>(ability) + kAbilityTargetListOffset;
    const std::uint32_t count =
        *reinterpret_cast<const std::uint32_t*>(list + 4);
    std::uint64_t* targets = *reinterpret_cast<std::uint64_t**>(list + 8);
    if (!targets || count > 256 ||
        (count != 0 && !IsReadableAddress(targets,
                                           count * sizeof(std::uint64_t)))) {
        return result;
    }

    const void* caster = nullptr;
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x10 +
                              sizeof(void*),
                          sizeof(void*))) {
        caster = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(ability) + 0x10);
    }

    BoardPosition units[64];
    const int unit_count =
        CollectCachedPeanutStyleUnits(ability, caster, units, 64);
    if (g_log && InterlockedCompareExchange(&g_logged_peanut_target_build_state,
                                            1, 0) == 0) {
        char message[192];
        message[0] = 0;
        SIZE_T position = AppendText(message, 0, sizeof(message),
                                       "custom target build result=");
        position = AppendHex(message, position, sizeof(message),
                             result ? 1 : 0);
        position = AppendText(message, position, sizeof(message), " targets=");
        position = AppendHex(message, position, sizeof(message), count);
        position = AppendText(message, position, sizeof(message), " units=");
        AppendHex(message, position, sizeof(message), unit_count);
        Log(kSculptureOwner, message);
    }
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition destination;
        if (!ReadBoardPosition(targets[i], &destination) ||
            PeanutStyleDestinationAllowed(destination, units, unit_count,
                                           minimum_distance)) {
            targets[kept++] = targets[i];
        }
    }
    *reinterpret_cast<std::uint32_t*>(list + 4) = kept;
    return kept != 0;
}

void ReleaseFollowUpWithoutTargets(void* ability, bool result) {
    PendingFollowUpState* pending = FindPendingFollowUp(AbilityCaster(ability));
    if (!pending || !AbilityHasId(ability, pending->follow_up_id)) {
        return;
    }
    bool empty = !result;
    if (!empty &&
        IsReadableAddress(static_cast<const char*>(ability) +
                              kAbilityTargetListOffset + sizeof(std::uint32_t),
                          sizeof(std::uint32_t))) {
        empty = *reinterpret_cast<const std::uint32_t*>(
                    static_cast<const char*>(ability) +
                    kAbilityTargetListOffset + sizeof(std::uint32_t)) == 0;
    }
    if (empty) {
        ClearPendingFollowUp(pending->caster);
        LogOnce(&g_logged_follow_up_release, kOwner,
                "released a follow-up that has no valid targets");
    }
}

bool __fastcall Hook_AbilityTargetBuild(void* ability, bool flag_a,
                                          bool flag_b) {
    const bool result = AbilityTargetBuildBody(ability, flag_a, flag_b);
    ReleaseFollowUpWithoutTargets(ability, result);
    return result;
}

void __fastcall Hook_TrampleDashOnTrigger(void* ability) {
    TrampleDashOnTriggerFn original = g_original_trample_dash_on_trigger;
    if (!original) {
        return;
    }

    int previous_range_mode = 0;
    bool range_mode_changed = false;
    if (IsGroundTrajectoryAbility(ability) &&
        IsReadableAddress(static_cast<const char*>(ability) +
                              kAbilityRangeModeStorageOffset,
                          sizeof(int))) {
        auto* range_mode = reinterpret_cast<int*>(
            static_cast<char*>(ability) + kAbilityRangeModeStorageOffset);
        previous_range_mode = *range_mode;
        *range_mode = kRangeModeGroundMove;
        range_mode_changed = true;
    }

    original(ability);

    if (range_mode_changed &&
        IsReadableAddress(static_cast<const char*>(ability) +
                              kAbilityRangeModeStorageOffset,
                          sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(ability) +
                                kAbilityRangeModeStorageOffset) =
            previous_range_mode;
    }
}
