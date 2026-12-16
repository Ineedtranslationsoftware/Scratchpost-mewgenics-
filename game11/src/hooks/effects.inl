TemporaryApplyFn g_original_temporary_apply = nullptr;
volatile LONG g_logged_remove_temporary_keyword = 0;

constexpr int kMaxStatusApplyGates = 32;
struct StatusApplyGate {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    char counter[kIdBufSize];
    int min_tier_1;
    int min_tier_2;
};
StatusApplyGate g_status_apply_gates[kMaxStatusApplyGates] = {};
int g_status_apply_gate_count = 0;
volatile LONG g_logged_stand_kill_blocked = 0;
volatile LONG g_remove_status_diag_logs = 0;

void* __fastcall Hook_TemporaryApply(void* target, int amount,
                                      const void* effect_config, void* source,
                                      void* damage_instance, bool flag_a,
                                      bool flag_b) {
    ProfileScope profile_scope(kProfTemporaryApply);
    TemporaryApplyFn original = g_original_temporary_apply;
    char status_id[kIdBufSize];
    const bool readable_status =
        ReadGonFieldString(effect_config, "status", status_id,
                           sizeof(status_id));
    const StatusGainKeywordRule* rule =
        readable_status ? FindStatusGainKeywordRule(target, status_id)
                        : nullptr;
    const bool keep_temp = (rule && rule->remove_temporary) ||
                           (readable_status && UnitKeepsTempStatus(target, status_id));
    if (keep_temp && amount > 0 && g_original_effect_dispatch) {
        void* resolved_source = source;
        if (!resolved_source && damage_instance &&
            IsReadableAddress(static_cast<const char*>(damage_instance) + 0x10,
                              sizeof(void*))) {
            resolved_source = *reinterpret_cast<void**>(
                static_cast<char*>(damage_instance) + 0x10);
        }
        GameString status;
        const char* kept_name = (rule && rule->remove_temporary) ? rule->gained_status : status_id;
        if (InitGameString(&status, kept_name)) {
            LogOnce(&g_logged_remove_temporary_keyword, kIronCurtainOwner,
                    "RemoveTemporary converted a temporary status to normal");
            void* result = g_original_effect_dispatch(
                &status, target, amount, nullptr, resolved_source,
                damage_instance, flag_a, flag_b);
            FreeGameString(&status);
            ApplyStatusGainKeyword(target, status_id, amount);
            return result;
        }
    }
    void* result = original ? original(target, amount, effect_config, source,
                                       damage_instance, flag_a, flag_b)
                            : nullptr;
    if (readable_status) {
        ApplyStatusGainKeyword(target, status_id, amount);
    }
    return result;
}

void* __fastcall Hook_AbilityEffectDispatch(void* effect_name, void* target,
                                               int amount, void* effect_context,
                                               void* source, void* damage_instance,
                                               bool flag_a, bool flag_b) {
    ProfileScope profile_scope(kProfEffectDispatch);
    if (TakeOurEffect(effect_name, target, amount, effect_context, source, damage_instance)) {
        return nullptr;
    }
    InterlockedIncrement(&g_passive_cache_generation);
    AbilityEffectDispatchFn original = g_original_effect_dispatch;
    char status_id[kIdBufSize];
    const bool readable_status =
        StdStringReadValue(effect_name, status_id, sizeof(status_id));
    if (readable_status && target && source && amount > 0 && TextEquals(status_id, "ForceMoveTowards") &&
        ActTwoKind(source) == ActTwoRole::day) {
        if (MirageOnBoard(target)) {
            MirageNudgeToBait(target);
        }
        if (g_game_string_destroy) g_game_string_destroy(effect_name);
        return nullptr;
    }
    if (readable_status && target && TextEquals(status_id, "TransformNow") && ActTwoKind(target) == ActTwoRole::day) {
        MirageSundown(target);
    }
    NoteLastHit(target, source);
    if (readable_status && target && DukeSwapEffect(status_id, target)) {
        return nullptr;
    }
    if (readable_status && target && ForecastBlocksEffect(status_id, target, source)) {
        return nullptr;
    }
    if (readable_status && target && TransformKeepHealth(effect_name, status_id, target, effect_context)) {
        return nullptr;
    }
    if (readable_status && StatusToCastIntercept(status_id, target, amount, source)) {
        return nullptr;
    }
    if (readable_status &&
        NoSpawnerHealBlocksEffect(status_id, target, amount, source, damage_instance)) {
        if (g_game_string_destroy) {
            g_game_string_destroy(effect_name);
        }
        return nullptr;
    }
    if (readable_status && source && target && target != source &&
        damage_instance) {
        for (int i = 0; i < g_status_apply_gate_count; ++i) {
            const StatusApplyGate& gate = g_status_apply_gates[i];
            int gate_level = 1;
            if (!TextEquals(status_id, gate.status) ||
                !CharacterHasPassive(source, gate.passive, &gate_level)) {
                continue;
            }
            const int minimum = gate_level >= 2 ? gate.min_tier_2 : gate.min_tier_1;
            if (ReadTrackedStatusStacks(source, gate.counter) < minimum) {
                return nullptr;
            }
        }
    }
    if (readable_status && DreamBlocksEffect(source, target)) {
        return nullptr;
    }
    if (readable_status && DreamTakesSleep(status_id, target, amount)) {
        return nullptr;
    }
    if (readable_status && source && g_pocket_mod_count > 0) {
        amount = PocketScaleEffect(status_id, amount, source);
    }
    if (readable_status && target && amount > 0 &&
        (g_scale_inflicted_count > 0 || g_scale_received_count > 0)) {
        amount = ScaleDispatchedStatusAmount(status_id, target, source, amount);
        if (amount <= 0) {
            if (g_game_string_destroy) g_game_string_destroy(effect_name);
            return nullptr;
        }
    }
    if (readable_status && target && amount < 0 && g_min_status_stacks_count > 0) {
        amount = ClampMinStatusDelta(target, status_id, amount);
        if (amount == 0) {
            if (g_game_string_destroy) g_game_string_destroy(effect_name);
            return nullptr;
        }
    }
    if (readable_status && target && g_status_power_count > 0) {
        StatusPowerOnDispatch(status_id, target, amount);
    }
    if (readable_status && target && source && amount > 0 && g_whistle.on) {
        WhistleOnEffect(effect_name, target, source, amount);
    }
    if (readable_status && target && source && amount > 0 && g_streamer_on) {
        StreamerOnEffect(effect_name, target, amount, source);
    }
    if (readable_status && target && g_debuff_redirect_rule_count > 0) {
        if (void* other = DebuffRedirectTarget(effect_name, target, amount, source)) {
            target = other;
        }
    }
    if (readable_status && target && IsStandKillEffect(status_id) &&
        (FindStandBindingForStand(target) || UnitImmuneToKillEffects(target))) {
        LogOnce(&g_logged_stand_kill_blocked, kOwner,
                "stand/immune_to_kill_effects: blocked a kill effect");
        if (g_game_string_destroy) g_game_string_destroy(effect_name);
        return nullptr;
    }
    if (readable_status && target && IsStandKillEffect(status_id) &&
        ConsumeSacrificeSpare(target)) {
        CardLog("card_sigil: Many Lives blocked the sacrifice kill");
        return nullptr;
    }
    if (readable_status && target && g_sin_rule_count > 0) {
        SinOnEffect(effect_name, status_id, target, amount, source);
    }
    const StatusGainKeywordRule* rule =
        readable_status ? FindStatusGainKeywordRule(target, status_id)
                        : nullptr;
    const int inflict_before =
        readable_status && amount > 0 ? InflictGainBefore(source, target, status_id) : -1;
    const bool health_cost = (g_hit_counter_rule || g_on_hit_taken_count > 0) && readable_status &&
                             amount < 0 && TextEquals(status_id, "HealthGain");
    if (health_cost) {
        InterlockedIncrement(&g_health_cost_depth);
    }
    const bool strip_temp_ctx = (rule && rule->remove_temporary) ||
                                (readable_status && UnitKeepsTempStatus(target, status_id));
    const bool is_cleanse = readable_status && target &&
                            (TextEquals(status_id, "Cleanse") || TextEquals(status_id, "PartialCleanse") ||
                             TextEquals(status_id, "Purge") || TextEquals(status_id, "PartialPurge"));
    void* prev_cleanse_target = g_cleanse_target;
    if (is_cleanse) {
        g_cleanse_target = target;
    }
    void* result = original
                       ? original(effect_name, target, amount,
                                  strip_temp_ctx ? nullptr : effect_context,
                                   source, damage_instance, flag_a, flag_b)
                       : nullptr;
    g_cleanse_target = prev_cleanse_target;
    if (health_cost) {
        InterlockedDecrement(&g_health_cost_depth);
    }
    if (readable_status) {
        ApplyStatusGainKeyword(target, status_id, amount);
    }
    if (target && readable_status && TextEquals(status_id, "Bruise")) {
        TrackBruiseEffect(target, amount);
    } else if (target && readable_status && TextEquals(status_id, "RemoveStatus")) {
        GameString removed;
        char removed_id[kIdBufSize];
        if (effect_context && ReadGonValueString(effect_context, &removed)) {
            if (StdStringReadValue(&removed, removed_id, sizeof(removed_id)) &&
                removed_id[0]) {
                if (StatusStackState* state =
                        FindStatusStackState(target, removed_id, false)) {
                    state->stacks = 0;
                }
                if (kKillRegainDiag && g_log && g_kill_regain_count > 0 &&
                    InterlockedIncrement(&g_remove_status_diag_logs) <= 30) {
                    char text[160];
                    wsprintfA(text, "kill_regain diag: RemoveStatus effect %s",
                              removed_id);
                    Log(kOwner, text);
                }
            }
            if (g_game_string_destroy) {
                g_game_string_destroy(&removed);
            }
        }
    } else if (target && readable_status) {
        TrackStatusEffect(target, status_id, amount);
    }
    if (target && readable_status && IsStealthStatus(status_id)) {
        ClearConeCaches();
    }
    if (target && readable_status && TextEquals(status_id, "Grappled")) {
        if (amount > 0) {
            if (!NativeCharacterHasStatus(target, kGrappledStatusComponentId)) {
                IntimidateDiag("Grappled dispatched but the target doesn't read as Grappled");
            }
            ApplyIntimidateFromGrappler(source, target, damage_instance);
            GrappleHoldOnGrapple(source, target, damage_instance);
        }
        RefreshIntimidateState(target, damage_instance);
        GrappleHoldRefresh(target, damage_instance);
    }
    if (inflict_before >= 0) {
        InflictGainAfter(source, target, status_id, inflict_before);
    }
    if (target && readable_status) {
        StatusRiderAfter(target, status_id, amount, source);
        StatusThresholdCheck(target, kThreshChange, status_id);
    }
    return result;
}
