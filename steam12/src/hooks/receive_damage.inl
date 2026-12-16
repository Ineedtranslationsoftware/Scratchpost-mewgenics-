constexpr const char* kHexOwner = "ClassGimmicks.Hex";
MissPopupFn g_original_miss_popup = nullptr;
DamageNumberReportFn g_original_damage_report = nullptr;
volatile LONG g_receive_damage_depth = 0;
volatile LONG g_logged_seven_report = 0;
volatile LONG g_logged_seven_report_entry = 0;
volatile LONG g_logged_seven_report_filter = 0;
volatile LONG g_logged_superstate_entry = 0;
volatile LONG g_logged_superstate_passive = 0;
volatile LONG g_logged_superstate_no_passive = 0;
volatile LONG g_logged_superstate = 0;
volatile LONG g_hex_damage_logs = 0;

constexpr int kMaxDamageGambleRules = 32;
struct DamageGambleRule {
    char passive[kIdBufSize];
    int chance_tier_1;
    int chance_tier_2;
    int double_tier_1;
    int double_tier_2;
};
DamageGambleRule g_damage_gamble_rules[kMaxDamageGambleRules] = {};
int g_damage_gamble_rule_count = 0;

constexpr int kMaxDamageBonusRules = 8;
struct DamageTakenBonusRule {
    char gate[kIdBufSize];
    char status[kIdBufSize];
    bool all_damage;
    bool reduce;
};
DamageTakenBonusRule g_damage_bonus_rules[kMaxDamageBonusRules] = {};
int g_damage_bonus_rule_count = 0;
int g_clone_damage1[kMaxShadowCloneRules] = {};
int g_clone_percent2[kMaxShadowCloneRules] = {};
volatile LONG g_logged_guardian = 0;
volatile LONG g_logged_guardian_fail = 0;
int g_bounce_percent[kMaxBounceRules] = {};
int g_bounce_count_tier[kMaxBounceRules][2] = {};
bool g_bounce_immune2[kMaxBounceRules] = {};
char g_heal_regen_status[kMaxHealRegenRules][kIdBufSize] = {};
int g_heal_regen_reduce[kMaxHealRegenRules][2] = {};

void __fastcall TimedOriginalReceiveDamage(void* character, const void* damage_instance) {
    ProfileScope profile_scope(kProfReceiveDamageGame);
    g_original_receive_damage(character, damage_instance);
}

void __fastcall Hook_CharacterReceiveDamageCore(void* character,
                                                 const void* damage_instance) {
    CharacterReceiveDamageFn original = g_original_receive_damage ? &TimedOriginalReceiveDamage : nullptr;
    if (!original) {
        return;
    }
    LogOnce(&g_logged_superstate_entry, kSuperstateOwner,
            "ReceiveDamage hook entered");
    if (!character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        original(character, damage_instance);
        return;
    }

    ApplyElementStatusRules(character, damage_instance);

    const auto* incoming_amount = reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) +
        kDamageInstanceAmountOffset);
    const int amount = *incoming_amount;
    if (amount <= 0) {
        original(character, damage_instance);
        return;
    }

    if (StandCommandShouldSpareOwner(character, damage_instance)) {
        alignas(8) unsigned char spared_damage[kDamageInstanceBytes];
        MemoryCopyBytes(spared_damage, damage_instance, kDamageInstanceBytes);
        *reinterpret_cast<int*>(spared_damage + kDamageInstanceAmountOffset) = 0;
        original(character, spared_damage);
        return;
    }

    int adjusted_amount = amount;
    bool adjusted = false;

    const int damage_type = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) +
        kDamageInstanceTypeOffset);
    for (int i = 0; i < g_damage_bonus_rule_count; ++i) {
        const DamageTakenBonusRule& bonus_rule = g_damage_bonus_rules[i];
        if (!WatchedStatusEnabled(character, bonus_rule.gate)) continue;
        if (!bonus_rule.all_damage && !IsMagicalDamageType(damage_type)) {
            continue;
        }
        const int bonus_stacks =
            ReadTrackedStatusStacks(character, bonus_rule.status);
        if (bonus_stacks > 0) {
            if (bonus_rule.reduce) {
                adjusted_amount = adjusted_amount > bonus_stacks
                                      ? adjusted_amount - bonus_stacks
                                      : 0;
            } else {
                adjusted_amount = AddDamageStacks(adjusted_amount, bonus_stacks);
            }
            adjusted = true;
            if (g_log && InterlockedIncrement(&g_hex_damage_logs) <= 32) {
                Log(kHexOwner, bonus_rule.reduce
                                   ? "damage_taken_bonus subtracted status stacks from incoming damage"
                                   : "damage_taken_bonus added status stacks to incoming damage");
            }
        }
    }

    if (g_ricochet_damage_bonus != 0 && g_ricochet_damage_caster &&
        character != g_ricochet_damage_caster) {
        adjusted_amount += g_ricochet_damage_bonus;
        if (adjusted_amount < 0) {
            adjusted_amount = 0;
        }
        adjusted = true;
    }

    TwinNoteHit(character);
    int edge_amount = 0;
    if (EdgeHitDamage(character, adjusted_amount, &edge_amount)) {
        adjusted_amount = edge_amount;
        adjusted = true;
    }
    int split_amount = 0;
    if (SplitHitDamage(character, adjusted_amount, &split_amount)) {
        adjusted_amount = split_amount;
        adjusted = true;
    }
    int burst_amount = 0;
    if (BurstDamageOverride(&burst_amount)) {
        adjusted_amount = burst_amount;
        adjusted = true;
    }
    int spiral_amount = 0;
    if (SpiralHitDamage(character, &spiral_amount)) {
        adjusted_amount = spiral_amount;
        adjusted = true;
    }
    int scene_amount = 0;
    if (SceneStrikeDamage(character, damage_instance, &scene_amount)) {
        adjusted_amount = scene_amount;
        adjusted = true;
    }
    int lemat_amount = 0;
    if (GearRifleDamage(character, damage_instance, &lemat_amount)) {
        adjusted_amount = lemat_amount;
        adjusted = true;
    }
    int pct_max_hp_amount = 0;
    if (ScratchpostPercentMaxHealthDamage(character, damage_instance, &pct_max_hp_amount)) {
        adjusted_amount = pct_max_hp_amount;
        adjusted = true;
    }
    int hidden_brace_amount = 0;
    if (HiddenBraceDamage(character, adjusted_amount, &hidden_brace_amount)) {
        adjusted_amount = hidden_brace_amount;
        adjusted = true;
    }
    int element_mult_amount = 0;
    if (ElementMultDamage(character, damage_instance, adjusted_amount, &element_mult_amount)) {
        adjusted_amount = element_mult_amount;
        adjusted = true;
    }

    int level = 1;
    bool has_superstate = false;
    int chance = 0;
    int double_damage_chance = 0;
    for (int i = 0; i < g_damage_gamble_rule_count && !has_superstate; ++i) {
        const DamageGambleRule& gamble = g_damage_gamble_rules[i];
        if (CharacterHasPassive(character, gamble.passive, &level)) {
            has_superstate = true;
            chance = level >= 2 ? gamble.chance_tier_2 : gamble.chance_tier_1;
            double_damage_chance =
                level >= 2 ? gamble.double_tier_2 : gamble.double_tier_1;
        }
    }
    if (!has_superstate) {
        LogOnce(&g_logged_superstate_no_passive, kSuperstateOwner,
                "ReceiveDamage hook found no damage_gamble passive");
    } else {
        LogOnce(&g_logged_superstate_passive, kSuperstateOwner,
                "ReceiveDamage hook found a damage_gamble passive");

        if (NextSuperstateRoll(100) < chance) {
            if (NextSuperstateRoll(100) < double_damage_chance) {
                adjusted_amount = adjusted_amount > 0x3fffffff
                                      ? 0x7fffffff
                                      : adjusted_amount * 2;
                LogSuperstateOutcome("Superstate proc outcome was 2x damage");
            } else {
                adjusted_amount = 0;
                LogSuperstateOutcome("Superstate proc outcome was 0x damage");
            }
            adjusted = true;
        }
    }

    if (adjusted_amount <= 0 && adjusted) {
        alignas(8) unsigned char zero_damage[kDamageInstanceBytes];
        MemoryCopyBytes(zero_damage, damage_instance, kDamageInstanceBytes);
        *reinterpret_cast<int*>(zero_damage + kDamageInstanceAmountOffset) = 0;
        original(character, zero_damage);
        return;
    }

    const void* effective_damage = damage_instance;
    alignas(8) unsigned char adjusted_damage[kDamageInstanceBytes];
    if (adjusted) {
        MemoryCopyBytes(adjusted_damage, damage_instance, kDamageInstanceBytes);
        *reinterpret_cast<int*>(adjusted_damage + kDamageInstanceAmountOffset) =
            adjusted_amount;
        effective_damage = adjusted_damage;
    }
    if (has_superstate && adjusted) {
        LogOnce(&g_logged_superstate, kSuperstateOwner,
                "Superstate intercepted incoming damage before vanilla mitigation");
    }
    original(character, effective_damage);
    ApplyStandHealthLink(character, damage_instance,
                         adjusted ? adjusted_amount : amount);
    RemoveStandsOfDeadOwners();
}

void* g_miss_track_victim = nullptr;
bool g_miss_track_missed = false;
volatile LONG g_miss_gain_event_logs = 0;
volatile LONG g_logged_retaliation = 0;
volatile LONG g_kill_regain_diag_logs = 0;
volatile LONG g_kill_hit_diag_logs = 0;
volatile LONG g_logged_heal_regen = 0;
volatile LONG g_reflect_diag_logs = 0;

void* __fastcall Hook_MissPopup(void* character, void* arg2, void* arg3,
                                 void* arg4, void* arg5) {
    if (character && character == g_miss_track_victim) {
        g_miss_track_missed = true;
    }
    MissPopupFn original = g_original_miss_popup;
    return original ? original(character, arg2, arg3, arg4, arg5) : nullptr;
}

void __fastcall Hook_CharacterReceiveDamage(void* character,
                                             const void* damage_instance) {
    ProfileScope profile_scope(kProfReceiveDamage);
    ScourgeHurtScope scourge_hurt(character);
    const ActTwoRole act_two = ActTwoKind(character);
    if (act_two == ActTwoRole::night && IsReadableAddress(damage_instance, kDamageInstanceBytes) &&
        IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) &&
        !*(static_cast<const unsigned char*>(character) + 0x4C2)) {
        MirageNoteHurt(character, DamageInstanceAttacker(damage_instance),
                       *reinterpret_cast<const int*>(static_cast<const char*>(damage_instance) +
                                                     kDamageInstanceAmountOffset));
    }
    const bool act_two_hit = act_two == ActTwoRole::caretaker &&
                             IsReadableAddress(damage_instance, kDamageInstanceBytes) &&
                             *reinterpret_cast<const int*>(static_cast<const char*>(damage_instance) +
                                                           kDamageInstanceAmountOffset) > 0;
    const bool horn_orb = act_two == ActTwoRole::orb &&
                          IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) &&
                          !*(static_cast<const unsigned char*>(character) + 0x4C2);
    damage_instance = BrainShellsFilterDamage(character, damage_instance);
    alignas(8) unsigned char health_gate_copy[kDamageInstanceBytes];
    damage_instance = HealthGateFilter(character, damage_instance, health_gate_copy);
    alignas(8) unsigned char passive_gate_copy[kDamageInstanceBytes];
    damage_instance = PassiveHealthGateFilter(character, damage_instance, passive_gate_copy);
    alignas(8) unsigned char carried_bomb_copy[kDamageInstanceBytes];
    damage_instance = CarriedBombFilter(character, damage_instance, carried_bomb_copy);
    alignas(8) unsigned char honey_ambush_copy[kDamageInstanceBytes];
    damage_instance = HoneyAmbushDamageFilter(character, damage_instance, honey_ambush_copy);
    alignas(8) unsigned char pc_dmg_copy[kDamageInstanceBytes];
    damage_instance = PostCreatorFilterDamage(character, damage_instance, pc_dmg_copy);
    TrueProbabilityHitScope tp_hit(character, damage_instance);
    const bool pc_real = character &&
                         IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) &&
                         !*(static_cast<const unsigned char*>(character) + 0x4C2);
    if (pc_real) {
        PostCreatorBeforeDamage(character);
    }
    const LONG depth = InterlockedIncrement(&g_receive_damage_depth);
    if (depth > 1) {
        if (g_original_receive_damage) {
            const HealthGateWatch nested_gate = HealthGateBefore(character);
            const PassiveGateWatch nested_passive_gate = PassiveHealthGateBefore(character);
            g_original_receive_damage(character, damage_instance);
            HealthGateAfter(character, nested_gate, DamageInstanceAttacker(damage_instance));
            PassiveHealthGateAfter(character, nested_passive_gate, DamageInstanceAttacker(damage_instance));
        }
        if (pc_real) {
            PostCreatorAfterDamage(character, DamageInstanceAttacker(damage_instance), false);
        }
        if (horn_orb)
            ActTwoOrbHealth(character);
        InterlockedDecrement(&g_receive_damage_depth);
        return;
    }
    if (StandDodgeHit(character, damage_instance)) {
        InterlockedDecrement(&g_receive_damage_depth);
        return;
    }
    alignas(8) unsigned char capped_copy[kDamageInstanceBytes];
    if (void* guard = StandGuardHit(character, damage_instance)) {
        g_true_probability_hit_victim = guard;
        Hook_CharacterReceiveDamageCore(guard, StandDamageCapFilter(guard, damage_instance, capped_copy));
        CardDeckOnUnitHit(guard);
        InterlockedDecrement(&g_receive_damage_depth);
        return;
    }
    StandMarkHealAttacker(character, damage_instance);
    StandHitAttackerStatus(character, damage_instance);
    RevengeStatusOnHit(character, damage_instance);
    ContactStingOnHit(character, damage_instance);
    HitSelfOnHit(character, damage_instance);
    StandMarkAttacker(character, damage_instance);
    StandHitAttackerStrike(character, damage_instance);
    StandMarkFollowUp(character, damage_instance);
    alignas(8) unsigned char pocket_multiply_copy[kDamageInstanceBytes];
    damage_instance = PocketDamageFilter(character, damage_instance, pocket_multiply_copy);
    PocketVolleyNoteHit(character, damage_instance);
    alignas(8) unsigned char status_crit_copy[kDamageInstanceBytes];
    damage_instance = StatusCritDamageFilter(character, damage_instance, status_crit_copy);
    alignas(8) unsigned char injury_crit_copy[kDamageInstanceBytes];
    damage_instance = InjuryCritDamageFilter(character, damage_instance, injury_crit_copy);
    alignas(8) unsigned char ability_crit_copy[kDamageInstanceBytes];
    damage_instance = AbilityStatusCritFilter(character, damage_instance, ability_crit_copy);
    alignas(8) unsigned char temp_crit_copy[kDamageInstanceBytes];
    damage_instance = TempInjuryCritFilter(character, damage_instance, temp_crit_copy);
    alignas(8) unsigned char status_power_copy[kDamageInstanceBytes];
    damage_instance = StatusPowerDamageFilter(character, damage_instance, status_power_copy);
    alignas(8) unsigned char copy_elements_copy[kDamageInstanceBytes];
    damage_instance = CopyElementsDamageFilter(character, damage_instance, copy_elements_copy);
    alignas(8) unsigned char dream_copy[kDamageInstanceBytes];
    damage_instance = DreamDamageFilter(character, damage_instance, dream_copy);
    alignas(8) unsigned char status_dmg_mult_copy[kDamageInstanceBytes];
    damage_instance = StatusDamageMultiplierFilter(character, damage_instance, status_dmg_mult_copy);
    alignas(8) unsigned char self_scale_copy[kDamageInstanceBytes];
    damage_instance = SelfDamageScaleFilter(character, damage_instance, self_scale_copy);
    alignas(8) unsigned char status_nonlethal_copy[kDamageInstanceBytes];
    damage_instance = StatusNonLethalAndMinFilter(character, damage_instance, status_nonlethal_copy);
    if (g_duke_applying_ability && !*(static_cast<const unsigned char*>(character) + 0x4C2)) {
        DreamWakeOnHit(character, damage_instance);
    }
    alignas(8) unsigned char ally_brace_copy[kDamageInstanceBytes];
    damage_instance = StandAllyBraceFilter(character, damage_instance, ally_brace_copy);
    damage_instance = StandDamageCapFilter(character, damage_instance, capped_copy);
    alignas(8) unsigned char max_dmg_cap_copy[kDamageInstanceBytes];
    damage_instance = MaxDamageTakenFilter(character, damage_instance, max_dmg_cap_copy);
    const int stand_stored_before = StandStoredDamageBefore(character);
    NoteLastHit(character, DamageInstanceAttacker(damage_instance));
    WaxalarmNoteDamage(character, damage_instance);

    void* miss_source = nullptr;
    bool track_miss = false;
    int incoming_amount = 0;
    int incoming_type = -1;
    bool ret_victim_owns = false;
    bool ret_boosted = false;
    bool kill_watch = false;
    bool kill_victim_is_cat = false;
    bool kill_arm = false;
    int regen_rule = -1;
    int regen_stacks = 0;
    int mana_grant = 0;
    void* guardian = nullptr;
    int guardian_rule = -1;
    int guardian_level = 1;
    int bounce_rule = -1;
    int bounce_targets = 0;
    int bounce_amount = 0;
    int bounce_type = 0;
    bool refl_watch = false;
    int refl_before = 0;
    bool kd_owner = false;
    int kd_type = -1;
    int kd_ally = -1;
    int kd_before = -9999;
    alignas(8) unsigned char ret_copy[kDamageInstanceBytes];
    if ((g_touch_of_death_enabled || g_on_miss_count > 0 || g_consume_status_on_hit_count > 0 ||
         g_hit_consume_count > 0 ||
         g_retaliation_count > 0 || g_kill_regain_count > 0 ||
         g_reflect_count > 0 || g_heal_bonus_count > 0 ||
         g_heal_regen_count > 0 || g_mana_overflow_count > 0 ||
         g_bounce_count > 0 || g_guardian_count > 0 || g_clone_count > 0) &&
        character && damage_instance &&
        IsReadableAddress(damage_instance, kDamageInstanceBytes) &&
        IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1)) {
        void* miss_object = *reinterpret_cast<void* const*>(damage_instance);
        miss_source = nullptr;
        if (miss_object) {
            void* converted = nullptr;
            if (ReadTacticsObjectCharacter(miss_object, &converted) &&
                converted && FindCharacterTacticsObject(converted) == miss_object) {
                miss_source = converted;
            } else if (FindCharacterTacticsObject(miss_object)) {
                miss_source = miss_object;
            }
        }
        const int type = *reinterpret_cast<const int*>(
            static_cast<const unsigned char*>(damage_instance) +
            kDamageInstanceTypeOffset);
        incoming_amount = *reinterpret_cast<const int*>(
            static_cast<const unsigned char*>(damage_instance) +
            kDamageInstanceAmountOffset);
        incoming_type = type;
        const bool preview =
            *(static_cast<const unsigned char*>(character) + 0x4C2) != 0;
        if (g_heal_bonus_count > 0 && miss_source && !preview && type == 2 &&
            incoming_amount < 0 && !ret_boosted) {
            const int bonus = HealMissingBonus(miss_source, character);
            if (bonus > 0) {
                MemoryCopyBytes(ret_copy, damage_instance, kDamageInstanceBytes);
                *reinterpret_cast<int*>(ret_copy + kDamageInstanceAmountOffset) =
                    incoming_amount - bonus;
                ret_boosted = true;
            }
        }
        if (g_hollow_owner && miss_source == g_hollow_owner && incoming_amount > 0 &&
            (type == 1 || type == 2 || type == 4) && !ret_boosted) {
            int scaled = incoming_amount;
            if (character == g_hollow_owner) {
                scaled = 0;
            } else {
                scaled = (incoming_amount * g_hollow_percent_now + 99) / 100;
                if (scaled < 1) scaled = 1;
            }
            if (scaled != incoming_amount) {
                MemoryCopyBytes(ret_copy, damage_instance, kDamageInstanceBytes);
                *reinterpret_cast<int*>(ret_copy + kDamageInstanceAmountOffset) =
                    scaled;
                ret_boosted = true;
            }
        }
        if (g_clone_owner && miss_source == g_clone_owner && incoming_amount > 0 &&
            (type == 1 || type == 2 || type == 4) && !ret_boosted) {
            int scaled = incoming_amount;
            if (character == g_clone_owner) {
                scaled = 0;
            } else if (g_clone_level >= 2) {
                scaled = (incoming_amount * g_clone_percent2[g_clone_rule] + 99) / 100;
                if (scaled < 1) scaled = 1;
            } else {
                scaled = g_clone_damage1[g_clone_rule];
            }
            if (scaled != incoming_amount) {
                MemoryCopyBytes(ret_copy, damage_instance, kDamageInstanceBytes);
                *reinterpret_cast<int*>(ret_copy + kDamageInstanceAmountOffset) =
                    scaled;
                ret_boosted = true;
            }
        }
        if (g_guardian_count > 0 && !preview && incoming_amount > 0 &&
            (type == 1 || type == 2 || type == 4) && g_vanilla_character_is_enemy &&
            (!miss_source || miss_source == character ||
             g_vanilla_character_is_enemy(miss_source, character, 0)) &&
            IsReadableAddress(static_cast<const char*>(character) +
                                  kCharacterCurrentHealthOffset + sizeof(int),
                              sizeof(int) * 2)) {
            const int health = *reinterpret_cast<const int*>(
                static_cast<const char*>(character) + kCharacterCurrentHealthOffset);
            const int shield = *reinterpret_cast<const int*>(
                static_cast<const char*>(character) + kCharacterCurrentHealthOffset +
                sizeof(int));
            const bool is_lethal = health > 0 && incoming_amount >= health + (shield > 0 ? shield : 0);
            if (health > 0) {
                guardian = FindGuardianFor(character, is_lethal, &guardian_level,
                                           &guardian_rule);
            }
        }
        if (g_bounce_count > 0 && miss_source && miss_source != character &&
            !preview && incoming_amount > 0 &&
            (type == 1 || type == 2 || type == 4) && g_vanilla_character_is_enemy &&
            !g_vanilla_character_is_enemy(miss_source, character, 0)) {
            int bounce_level = 1;
            const int rule = BounceRuleFor(character, &bounce_level);
            if (rule >= 0) {
                const int tier = bounce_level >= 2 ? 1 : 0;
                if (tier == 1 && g_bounce_immune2[rule]) {
                    MemoryCopyBytes(ret_copy, damage_instance,
                                    kDamageInstanceBytes);
                    *reinterpret_cast<int*>(ret_copy +
                                            kDamageInstanceAmountOffset) = 0;
                    ret_boosted = true;
                }
                if (type == 1 || type == 4) {
                    void* a = FindCharacterTacticsObject(miss_source);
                    void* v = FindCharacterTacticsObject(character);
                    BoardPosition pa;
                    BoardPosition pv;
                    if (a && v && ReadTacticsPosition(a, &pa) &&
                        ReadTacticsPosition(v, &pv)) {
                        const int dx = pa.x > pv.x ? pa.x - pv.x : pv.x - pa.x;
                        const int dy = pa.y > pv.y ? pa.y - pv.y : pv.y - pa.y;
                        if (dx > 1 || dy > 1) {
                            int share =
                                (incoming_amount * g_bounce_percent[rule] + 99) / 100;
                            if (share < 1) share = 1;
                            bounce_rule = rule;
                            bounce_targets = g_bounce_count_tier[rule][tier];
                            bounce_amount = share;
                            bounce_type = type;
                        }
                    }
                }
            }
        }
        if (g_mana_pending.caster && g_mana_pending.half > 0 && miss_source &&
            miss_source == g_mana_pending.caster && miss_source != character &&
            !preview && (type == 2 || type == 3) && g_vanilla_character_is_enemy &&
            !g_vanilla_character_is_enemy(miss_source, character, 0)) {
            bool already = false;
            for (int v = 0; v < g_mana_pending.victim_count; ++v) {
                if (g_mana_pending.victims[v] == character) {
                    already = true;
                    break;
                }
            }
            if (!already && g_mana_pending.victim_count < kManaPendingVictims) {
                g_mana_pending.victims[g_mana_pending.victim_count++] = character;
                mana_grant = g_mana_pending.half;
            }
        }
        if (g_heal_regen_count > 0 && miss_source && !preview && type == 2 &&
            incoming_amount < 0) {
            int regen_level = 1;
            const int rule = HealRegenRuleFor(miss_source, &regen_level);
            if (rule >= 0) {
                int total = -(ret_boosted
                                  ? *reinterpret_cast<const int*>(
                                        ret_copy + kDamageInstanceAmountOffset)
                                  : incoming_amount);
                total -= g_heal_regen_reduce[rule][regen_level >= 2 ? 1 : 0];
                if (!ret_boosted) {
                    MemoryCopyBytes(ret_copy, damage_instance,
                                    kDamageInstanceBytes);
                }
                *reinterpret_cast<int*>(ret_copy + kDamageInstanceAmountOffset) = 0;
                ret_boosted = true;
                regen_rule = rule;
                regen_stacks = total > 0 ? total : 0;
            }
        }
        if (g_reflect_count > 0 && miss_source && miss_source != character &&
            !preview && (type == 1 || type == 4) &&
            IsReadableAddress(static_cast<const char*>(character) +
                                  kCharacterCurrentHealthOffset,
                              sizeof(int))) {
            int refl_level = 1;
            if (ReflectRuleFor(character, &refl_level) >= 0) {
                refl_watch = true;
                refl_before = *reinterpret_cast<const int*>(
                    static_cast<const char*>(character) +
                    kCharacterCurrentHealthOffset);
            }
        }
        if (g_kill_regain_count > 0 && miss_source && miss_source != character &&
            !preview && CharacterOwnsKillRegainPassive(miss_source)) {
            kd_owner = true;
            kd_type = type;
            kd_ally = g_vanilla_character_is_enemy
                          ? (g_vanilla_character_is_enemy(miss_source, character, 0) ? 0 : 1)
                          : -1;
            if (IsReadableAddress(static_cast<const char*>(character) +
                                      kCharacterCurrentHealthOffset,
                                  sizeof(int))) {
                kd_before = *reinterpret_cast<const int*>(
                    static_cast<const char*>(character) +
                    kCharacterCurrentHealthOffset);
            }
        }
        if (g_kill_regain_count > 0 && miss_source && miss_source != character &&
            !preview && g_vanilla_character_is_enemy &&
            CharacterOwnsKillRegainPassive(miss_source) &&
            (!g_vanilla_character_is_enemy(miss_source, character, 0) ||
             CharacterMatchesAllyName(character)) &&
            IsReadableAddress(static_cast<const char*>(character) +
                                  kCharacterCurrentHealthOffset,
                              sizeof(int)) &&
            *reinterpret_cast<const int*>(static_cast<const char*>(character) +
                                          kCharacterCurrentHealthOffset) > 0) {
            kill_watch = true;
            kill_victim_is_cat = CharacterHasCatData(character) ||
                                 CharacterMatchesAllyName(character);
        }
        track_miss = miss_source && miss_source != character && !preview &&
                     g_hit_consume_count > 0 &&
                     type != 3 && type != 5 &&
                     CharacterOwnsMissGainPassive(miss_source);
        if (g_retaliation_count > 0 && miss_source &&
            miss_source != character && !preview && type != 3 && type != 5 &&
            incoming_amount > 0) {
            ret_victim_owns = CharacterOwnsRetaliationPassive(character);
            const int pct = RetaliationPercent(miss_source, character);
            if (pct > 0) {
                const int extra = (incoming_amount * pct) / 100;
                if (extra > 0) {
                    MemoryCopyBytes(ret_copy, damage_instance,
                                    kDamageInstanceBytes);
                    *reinterpret_cast<int*>(ret_copy +
                                            kDamageInstanceAmountOffset) =
                        incoming_amount + extra;
                    ret_boosted = true;
                    LogOnce(&g_logged_retaliation, kOwner,
                            "retaliation_bonus raised damage to a unit that hurt the owner");
                }
            }
        }
    }
    const AllyHitActions* ally_hit = nullptr;
    if (guardian && guardian_rule >= 0) {
        const auto& action = g_ally_hit_actions[guardian_rule][guardian_level >= 2 ? 1 : 0];
        if (action.swap && !SwapCharacterPositions(character, guardian)) {
            LogOnce(&g_logged_guardian_fail, kOwner,
                    "guardian: swap failed, original hit continues");
        } else {
            if (action.brace) DispatchStatusThroughChain(guardian, "Brace", action.brace, guardian);
            if (action.give[0]) DispatchGiveList(action.give, guardian, guardian);
            if (action.cast[0]) QueueReactionCast(guardian, character, action.cast);
            if (action.redirect) {
                alignas(8) unsigned char copy[kDamageInstanceBytes];
                const void* passed = damage_instance;
                if (action.scale != 1000000) {
                    MemoryCopyBytes(copy, damage_instance, kDamageInstanceBytes);
                    int amount = AllyHitAmount(incoming_amount, action.scale);
                    *reinterpret_cast<int*>(copy + kDamageInstanceAmountOffset) = amount;
                    passed = copy;
                }
                LogOnce(&g_logged_guardian, kOwner, "guardian: redirected lethal hit");
                g_true_probability_hit_victim = guardian;
                Hook_CharacterReceiveDamageCore(guardian, passed);
                CardDeckOnUnitHit(guardian);
                InterlockedDecrement(&g_receive_damage_depth);
                return;
            }
            ally_hit = &action;
        }
    }
    if (track_miss || ret_victim_owns) {
        g_miss_track_victim = character;
        g_miss_track_missed = false;
    }
    bool self_hit = false;
    if (g_class_unlock_count > 0 && character && damage_instance &&
        IsReadableAddress(damage_instance, kDamageInstanceBytes) &&
        IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) &&
        !*(static_cast<const unsigned char*>(character) + 0x4C2)) {
        void* attacker_object = *reinterpret_cast<void* const*>(damage_instance);
        const int type = *reinterpret_cast<const int*>(
            static_cast<const unsigned char*>(damage_instance) + kDamageInstanceTypeOffset);
        const int amount = *reinterpret_cast<const int*>(
            static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
        self_hit = attacker_object && amount > 0 && type != 5 && type != 3 &&
                   attacker_object == FindCharacterTacticsObject(character);
    }
    int variable_damage = 0;
    if (VariableAttackHit(character, damage_instance, &variable_damage)) {
        if (!ret_boosted) {
            MemoryCopyBytes(ret_copy, damage_instance, kDamageInstanceBytes);
            ret_boosted = true;
        }
        *reinterpret_cast<int*>(ret_copy + kDamageInstanceAmountOffset) = variable_damage;
    }
    const GimmickRule* hit_counter = nullptr;
    int hit_counter_before = 0;
    if (g_hit_counter_rule && g_health_cost_depth == 0 && character &&
        damage_instance && IsReadableAddress(damage_instance, sizeof(void*)) &&
        IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) &&
        !*(static_cast<const unsigned char*>(character) + 0x4C2)) {
        void* attacker_object = *reinterpret_cast<void* const*>(damage_instance);
        if (!attacker_object ||
            attacker_object != FindCharacterTacticsObject(character)) {
            hit_counter = FindHitCounterRule(character);
            hit_counter_before = ReadHealthPlusShield(character);
        }
    }
    int stand_on_hit_before = 0;
    const bool stand_on_hit_watched = StandOrderOnHitWatch(character, damage_instance, &stand_on_hit_before);
    {
        const void* duke_current = ret_boosted ? static_cast<const void*>(ret_copy)
                                               : damage_instance;
        if (character && duke_current &&
            IsReadableAddress(duke_current, kDamageInstanceBytes)) {
            const int duke_before = *reinterpret_cast<const int*>(
                static_cast<const unsigned char*>(duke_current) +
                kDamageInstanceAmountOffset);
            HungerNoteDamage(character, duke_current);
            AiSpreadNoteDamage(character, duke_current);
            const int duke_after = PickupChargeDamageAdjust(
                character, damage_instance,
                DukeDamageAdjust(character, damage_instance, duke_before));
            if (duke_after != duke_before) {
                if (!ret_boosted) {
                    MemoryCopyBytes(ret_copy, damage_instance, kDamageInstanceBytes);
                    ret_boosted = true;
                }
                *reinterpret_cast<int*>(ret_copy + kDamageInstanceAmountOffset) =
                    duke_after;
            }
        }
    }
    if (ally_hit && ally_hit->scale != 1000000) {
        if (!ret_boosted) MemoryCopyBytes(ret_copy, damage_instance, kDamageInstanceBytes);
        auto& amount = *reinterpret_cast<int*>(ret_copy + kDamageInstanceAmountOffset);
        amount = AllyHitAmount(amount, ally_hit->scale);
        ret_boosted = true;
    }
    const bool retreat_watch = RetreatAfterHitsWatch(character, damage_instance);
    const int retreat_before = retreat_watch ? ReadHealthPlusShield(character) : 0;
    const void* coil_instance =
        ret_boosted ? static_cast<const void*>(ret_copy) : damage_instance;
    CoilRingsWatchState coil_watch = {-1, 0, 0, 0};
    const bool coil_watched = CoilRingsWatch(character, coil_instance, &coil_watch);
    SharedHealthWatchState shared_watch = {-1, 0, 0};
    const bool shared_watched = SharedHealthWatch(character, coil_instance, &shared_watch);
    CandleSteerWatchState candle_watch = {-1, false, nullptr};
    const bool candle_watched = CandleSteerWatch(character, coil_instance, &candle_watch);
    void* ability_kill_attacker = nullptr;
    const int ability_kill_rule = AbilityKillWatch(character, coil_instance, &ability_kill_attacker);
    const bool ability_kill_watched = ability_kill_rule >= 0;
    const bool grab_watched = BasicGrabWatch(character, coil_instance);
    const bool grab_carry_watched = BasicGrabCarryHitWatch(character, coil_instance);
    const bool carry_drop_watched = CarryDropWatch(character, coil_instance);
    void* const snake_attacker = SnakeHitWatch(character, coil_instance);
    const bool snake_watched = snake_attacker != nullptr;
    const bool eat_watched = EatConsumableWatch(character, coil_instance);
    const bool whistle_watched = WhistleViolenceWatch(character, coil_instance);
    const bool refuge_watched = RefugeHitWatch(character, coil_instance);
    const bool kill_at_int_watch =
        character && IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) &&
        !*(static_cast<const unsigned char*>(character) + 0x4C2);
    const bool gear_watched = kill_at_int_watch && GearHitWatch(character, coil_instance);
    const char* control_owner = kill_at_int_watch ? ControlMarkOwnerOf(coil_instance) : nullptr;
    const int control_before = control_owner ? ReadHealthPlusShield(character) : 0;
    const int kill_heal_before = kill_at_int_watch ? KillHealBefore(character, coil_instance) : 0;
    const int sinner_catch = kill_at_int_watch ? SinnerDemonCatchWatch(character, coil_instance) : -1;
    const SinHitWatch sin_hit = kill_at_int_watch ? SinHitBefore(character, coil_instance) : SinHitWatch{};
    const ScourgeKitWatch scourge_kit = kill_at_int_watch ? ScourgeKitHitBefore(character, coil_instance) : ScourgeKitWatch{-1, false, 0, false};
    const CombatReactionHitWatch reaction_watch =
        kill_at_int_watch ? CombatReactionsBeforeHit(character, coil_instance) : CombatReactionHitWatch{};
    const bool consume_status_watch = kill_at_int_watch && g_consume_status_on_hit_count > 0;
    const bool coil_miss_watch =
        (coil_watched || shared_watched || candle_watched || ability_kill_watched || grab_watched ||
         grab_carry_watched || carry_drop_watched || eat_watched || whistle_watched || refuge_watched ||
          snake_watched || act_two_hit || gear_watched || reaction_watch.active || consume_status_watch) &&
        g_miss_track_victim != character;
    if (coil_miss_watch) {
        g_miss_track_victim = character;
        g_miss_track_missed = false;
    }
    ExplosiveAttackPending boom = {};
    ExplosiveAttackHitEdit boom_edit = {};
    const bool boom_watch = ExplosiveAttackWatch(
        character, ret_boosted ? static_cast<const void*>(ret_copy) : damage_instance, &boom, &boom_edit);
    if (boom_edit.amount > 0 || boom_edit.explosion) {
        if (!ret_boosted) {
            MemoryCopyBytes(ret_copy, damage_instance, kDamageInstanceBytes);
            ret_boosted = true;
        }
        ExplosiveAttackApplyEdit(ret_copy, boom_edit);
    }
    int stream_before = 0;
    const bool stream_watch = g_streamer_on && StreamerHitCounts(character, damage_instance) &&
                              ReadAt(character, kCharacterCurrentHealthOffset, &stream_before);
    const StatusLeechWatch leech = StatusLeechBefore(character, damage_instance);
    const StandTickWatch stand_tick = StandTickHealBefore(character, damage_instance);
    const HealthGateWatch health_gate = HealthGateBefore(character);
    const PassiveGateWatch passive_gate = PassiveHealthGateBefore(character);
    const InjuryCritWatch injury_crit = InjuryCritBefore(character, damage_instance);
    Hook_CharacterReceiveDamageCore(
        character, ret_boosted ? static_cast<const void*>(ret_copy)
                               : damage_instance);
    InjuryCritAfter(character, injury_crit);
    HealthGateAfter(character, health_gate, DamageInstanceAttacker(damage_instance));
    PassiveHealthGateAfter(character, passive_gate, DamageInstanceAttacker(damage_instance));
    if (pc_real && !(g_miss_track_victim == character && g_miss_track_missed)) {
        BurstAfterHit(character, DamageInstanceAttacker(damage_instance));
    }
    StatusLeechAfter(character, leech);
    StandTickHealAfter(character, stand_tick);
    StandKnockbackFollow(character, ret_boosted ? static_cast<const void*>(ret_copy)
                                                : damage_instance);
    int stream_after = 0;
    if (stream_watch && ReadAt(character, kCharacterCurrentHealthOffset, &stream_after)) {
        StreamerAfterHit(character, damage_instance, stream_before, stream_after);
    }
    if (boom_watch) {
        ExplosiveAttackQueue(boom);
    }
    DukeAfterDamage(character);
    if (pc_real) {
        const bool pc_missed = g_miss_track_victim == character && g_miss_track_missed;
        PostCreatorAfterDamage(character, DamageInstanceAttacker(coil_instance), pc_missed);
    }
    if (horn_orb)
        ActTwoOrbHealth(character);
    if (coil_watched || shared_watched || candle_watched || ability_kill_watched || grab_watched ||
        grab_carry_watched || carry_drop_watched || eat_watched || whistle_watched || refuge_watched ||
         snake_watched || act_two_hit || gear_watched || reaction_watch.active || consume_status_watch) {
        const bool coil_missed = g_miss_track_victim == character && g_miss_track_missed;
        if (coil_miss_watch) {
            g_miss_track_victim = nullptr;
            g_miss_track_missed = false;
        }
        if (reaction_watch.active) {
            CombatReactionsAfterHit(character, coil_instance, reaction_watch, coil_missed);
        }
        if (consume_status_watch) {
            ConsumeStatusAfterHit(character, coil_instance, coil_missed);
        }
        if (coil_watched) {
            CoilRingsAfterHit(character, coil_instance, coil_watch, coil_missed);
        }
        if (shared_watched) {
            SharedHealthAfterHit(character, shared_watch, coil_missed);
        }
        if (candle_watched) {
            CandleSteerAfterHit(character, candle_watch, coil_missed);
        }
        if (ability_kill_watched) {
            AbilityKillAfterHit(character, ability_kill_rule, ability_kill_attacker, coil_missed);
        }
        if (grab_watched) {
            BasicGrabAfterHit(character, coil_instance, coil_missed);
        }
        if (grab_carry_watched) {
            BasicGrabCarryAfterHit(character, coil_missed);
        }
        if (carry_drop_watched) {
            CarryDropAfterHit(character, coil_missed);
        }
        if (snake_attacker) {
            SnakeAfterHit(snake_attacker, coil_missed);
        }
        if (eat_watched) {
            EatConsumableAfterHit(character, coil_instance, coil_missed);
        }
        if (whistle_watched) {
            WhistleViolenceAfterHit(coil_instance, coil_missed);
        }
        if (refuge_watched) {
            RefugeAfterHit(character, coil_instance, coil_missed);
        }
        if (gear_watched) {
            GearAfterHit(character, coil_instance, coil_missed);
        }
        if (act_two_hit && !coil_missed && kill_at_int_watch)
            ActTwoReaction(character, DamageInstanceAttacker(coil_instance));
    }
    if (kill_at_int_watch) {
        TapeLook(character);
    }
    if (kill_heal_before > 0) {
        KillHealAfter(character, coil_instance, kill_heal_before);
    }
    if (sinner_catch >= 0) {
        SinnerDemonCatchAfter(sinner_catch);
    }
    if (sin_hit.attacker || sin_hit.victim_sinner) {
        SinHitAfter(character, sin_hit);
    }
    ScourgeKitHitAfter(character, scourge_kit);
    if (control_owner) {
        ControlMarkAfterHit(character, control_owner, control_before);
    }
    if (retreat_watch) {
        RetreatAfterHitsCount(character, retreat_before);
    }
    if (hit_counter && ReadHealthPlusShield(character) < hit_counter_before) {
        CountHitForHitCounter(character, hit_counter);
    }
    if (stand_on_hit_watched) {
        StandOrderOnHitAfter(character, damage_instance, stand_on_hit_before);
    }
    bool bees_within_hit = false;
    if (character && damage_instance &&
        IsReadableAddress(damage_instance, kDamageInstanceBytes) &&
        IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1)) {
        const int type = *reinterpret_cast<const int*>(
            static_cast<const unsigned char*>(damage_instance) +
            kDamageInstanceTypeOffset);
        const int amount = *reinterpret_cast<const int*>(
            static_cast<const unsigned char*>(damage_instance) +
            kDamageInstanceAmountOffset);
        bees_within_hit = !*(static_cast<const unsigned char*>(character) + 0x4C2) &&
                          amount > 0 && type != 3 && type != 5;
    }
    if (bees_within_hit) {
        CardDeckOnUnitHit(character);
        BellistOnUnitHit(character, damage_instance);
        LooterOnHit(character, damage_instance);
    }
    if (miss_source && incoming_amount > 0 && incoming_type != 3 &&
        incoming_type != 5 &&
        IsReadableAddress(static_cast<const char*>(character) +
                              kCharacterCurrentHealthOffset,
                          sizeof(int)) &&
        *reinterpret_cast<const int*>(static_cast<const char*>(character) +
                                      kCharacterCurrentHealthOffset) <= 0) {
        CardDeckOnTouchOfDeathDeath(character, miss_source);
    }
    if (ret_victim_owns && !g_miss_track_missed && miss_source) {
        RecordDamager(character, miss_source);
    }
    if (self_hit) {
        CountSelfHitForUnlock(character);
    }
    if (bounce_rule >= 0 && bounce_targets > 0 && miss_source) {
        ApplyProjectileBounce(character, miss_source, bounce_rule,
                              bounce_targets, bounce_amount, bounce_type);
    }
    if (mana_grant > 0) {
        LogOnce(&g_logged_mana_overflow, kOwner,
                "mana_overflow: gave an ally half of the spent mana");
        DispatchVanillaEffect(character, "ManaGain", mana_grant);
    }
    if (regen_rule >= 0 && regen_stacks > 0) {
        LogOnce(&g_logged_heal_regen, kOwner,
                "heal_to_regen: replaced a heal with a regen status");
        DispatchVanillaEffect(character, g_heal_regen_status[regen_rule],
                              regen_stacks);
    }
    if (refl_watch && miss_source &&
        IsReadableAddress(static_cast<const char*>(character) +
                              kCharacterCurrentHealthOffset,
                          sizeof(int))) {
        const int after = *reinterpret_cast<const int*>(
            static_cast<const char*>(character) + kCharacterCurrentHealthOffset);
        if (g_log && InterlockedIncrement(&g_reflect_diag_logs) <= 20) {
            char text[160];
            wsprintfA(text, "reflect_damage diag: owner hp %d -> %d", refl_before,
                      after);
            Log(kOwner, text);
        }
        if (refl_before > after) {
            ApplyReflect(miss_source, character, refl_before - after);
        }
    }
    if (kKillRegainDiag && kd_owner && kd_ally == 0 && kd_before > 0 &&
        kd_before <= 1) {
        DumpUnitStrings(character);
    }
    if (kKillRegainDiag && kd_owner && g_log &&
        InterlockedIncrement(&g_kill_hit_diag_logs) <= 60) {
        int after = -9999;
        if (IsReadableAddress(static_cast<const char*>(character) +
                                  kCharacterCurrentHealthOffset,
                              sizeof(int))) {
            after = *reinterpret_cast<const int*>(
                static_cast<const char*>(character) + kCharacterCurrentHealthOffset);
        }
        char text[160];
        wsprintfA(text, "kill_regain diag: hit type=%d ally=%d hp %d -> %d cat=%d",
                  kd_type, kd_ally, kd_before, after,
                  CharacterHasCatData(character) ? 1 : 0);
        Log(kOwner, text);
    }
    if (kill_watch &&
        IsReadableAddress(static_cast<const char*>(character) +
                              kCharacterCurrentHealthOffset,
                          sizeof(int)) &&
        *reinterpret_cast<const int*>(static_cast<const char*>(character) +
                                      kCharacterCurrentHealthOffset) <= 0) {
        if (g_log && InterlockedIncrement(&g_kill_regain_diag_logs) <= 12) {
            Log(kOwner, kill_victim_is_cat
                            ? "kill_regain event: owner killed an ally cat"
                            : "kill_regain event: owner killed an ally (no cat data)");
        }
        ApplyKillRegain(miss_source, kill_victim_is_cat, kill_arm);
    }
    if (!track_miss && ret_victim_owns) {
        g_miss_track_victim = nullptr;
        g_miss_track_missed = false;
    }
    if (track_miss) {
        const bool missed = g_miss_track_missed;
        g_miss_track_victim = nullptr;
        g_miss_track_missed = false;
        if (missed || incoming_amount > 0) {
            if (g_log && InterlockedIncrement(&g_miss_gain_event_logs) <= 24) {
                Log(kOwner, missed ? "miss_gain event: miss"
                                   : "miss_gain event: hit");
            }
            if (!missed && incoming_amount > 0) {
                ConsumeStatusesOnHit(miss_source);
            }
        }
    }
    KeepShieldUnitHealth(character, "after a hit");
    StandStoredDamageAfter(character, stand_stored_before, damage_instance);
    StandHitHopAway(character, damage_instance);
    InterlockedDecrement(&g_receive_damage_depth);
}

void __fastcall Hook_DamageNumberReport(void* damage_number,
                                         std::int64_t value, int* amount,
                                         int* position, const char* category,
                                         void* target_ref,
                                         void* damage_source) {
    LogOnce(&g_logged_seven_report_entry, kSevenOwner,
            "entered DamageNumberReport hook");
    DamageNumberReportFn original = g_original_damage_report;
    if (original) {
        original(damage_number, value, amount, position, category, target_ref,
                 damage_source);
    }

    if (!g_seven_action.actor) {
        LogOnce(&g_logged_seven_report_filter, kSevenOwner,
                "DamageNumberReport had no tracked action actor");
        return;
    }
    if (!amount) {
        LogOnce(&g_logged_seven_report_filter, kSevenOwner,
                "DamageNumberReport had no amount pointer");
        return;
    }
    if (*amount >= 0) {
        LogOnce(&g_logged_seven_report_filter, kSevenOwner,
                "DamageNumberReport amount was not negative");
        return;
    }
    if (!TextEquals(category, "health_damage")) {
        LogOnce(&g_logged_seven_report_filter, kSevenOwner,
                "DamageNumberReport category was not health_damage");
        return;
    }
    LogOnce(&g_logged_seven_report, kSevenOwner,
            "captured finalized health_damage report for current action");

    if (!target_ref || !IsReadableAddress(target_ref, sizeof(void*))) {
        return;
    }
    void* target = *reinterpret_cast<void**>(target_ref);
    if (!target) {
        return;
    }

    const std::int64_t dealt = -static_cast<std::int64_t>(*amount);
    if (dealt <= 0) {
        return;
    }
    if (target == g_seven_action.actor) {
        if (g_seven_action.self_health_cost < 0x3fffffff) {
            g_seven_action.self_health_cost += dealt;
        }
        return;
    }
    if (g_seven_action.finalized_damage < 0x3fffffff) {
        g_seven_action.finalized_damage += dealt;
        OnDamageDealtCheck(g_seven_action.actor, g_seven_action.finalized_damage,
                           g_seven_action.self_health_cost);
    }
}
