constexpr int kMaxAllyLevelUpRules = 4;
constexpr int kMaxRandomOtherSpellRules = 4;
constexpr int kMaxAntiSocialRules = 4;
constexpr int kMaxAntiSocialUnits = 16;

struct AllyLevelUpRule {
    char passive[kIdBufSize];
    int chance;
};
struct RandomOtherSpellRule {
    char passive[kIdBufSize];
    int chance;
};
struct AntiSocialRule {
    char passive[kIdBufSize];
    int ally_dist;
    char alone_passive[kIdBufSize];
    char crowded_passive[kIdBufSize];
};
struct AntiSocialUnit {
    void* unit;
    std::uint64_t generation;
    void* battle;
    int state;
    TurnDisorderSlot slot;
};

AllyLevelUpRule g_ally_levelup_rules[kMaxAllyLevelUpRules] = {};
int g_ally_levelup_rule_count = 0;

RandomOtherSpellRule g_random_other_spell_rules[kMaxRandomOtherSpellRules] = {};
int g_random_other_spell_rule_count = 0;

AntiSocialRule g_anti_social_rules[kMaxAntiSocialRules] = {};
int g_anti_social_rule_count = 0;
AntiSocialUnit g_anti_social_units[kMaxAntiSocialUnits] = {};
int g_anti_social_next = 0;

volatile LONG g_logged_ally_levelup = 0;
volatile LONG g_logged_indecisive = 0;
volatile LONG g_logged_anti_social = 0;

void BuildDisorderExtraRules() {
    g_ally_levelup_rule_count = 0;
    g_random_other_spell_rule_count = 0;
    g_anti_social_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "ally_levelup_copy") && rule.passive[0] &&
            g_ally_levelup_rule_count < kMaxAllyLevelUpRules) {
            AllyLevelUpRule& out = g_ally_levelup_rules[g_ally_levelup_rule_count++];
            out = {};
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.chance = RuleArgInt(rule.args, "chance", 25);
        } else if (TextEquals(rule.type, "random_other_spell") && rule.passive[0] &&
                   g_random_other_spell_rule_count < kMaxRandomOtherSpellRules) {
            RandomOtherSpellRule& out = g_random_other_spell_rules[g_random_other_spell_rule_count++];
            out = {};
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.chance = RuleArgInt(rule.args, "chance", 30);
        } else if (TextEquals(rule.type, "anti_social") && rule.passive[0] &&
                   g_anti_social_rule_count < kMaxAntiSocialRules) {
            AntiSocialRule& out = g_anti_social_rules[g_anti_social_rule_count++];
            out = {};
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.ally_dist = RuleArgInt(rule.args, "ally_dist", 3);
            GetRuleArg(rule.args, "alone", out.alone_passive, sizeof(out.alone_passive));
            GetRuleArg(rule.args, "crowded", out.crowded_passive, sizeof(out.crowded_passive));
        }
    }
}

bool CatDataHasPassiveOrDisorder(const void* cat_data, const char* id) {
    if (!cat_data || !id || !id[0]) {
        return false;
    }
    const char* base = static_cast<const char*>(cat_data);
    if (!IsReadableAddress(base + kCatDataPassiveSlots, kCatDataPassiveStride * kCatDataPassiveSlotCount)) {
        return false;
    }
    for (int i = 0; i < kCatDataPassiveSlotCount; ++i) {
        if (StdStringEquals(base + kCatDataPassiveSlots + i * kCatDataPassiveStride, id)) {
            return true;
        }
    }
    return false;
}

int AllyLevelUpChanceForCat(const void* cat_data) {
    if (!cat_data || g_ally_levelup_rule_count == 0) {
        return 0;
    }
    int best = 0;
    for (int i = 0; i < g_ally_levelup_rule_count; ++i) {
        if (CatDataHasPassiveOrDisorder(cat_data, g_ally_levelup_rules[i].passive)) {
            const int c = g_setting_main_character_chance >= 0 ? g_setting_main_character_chance
                                                               : g_ally_levelup_rules[i].chance;
            if (c > best) best = c;
        }
    }
    return best;
}

bool AllyLevelUpTryChain(void* director, void* cats_vec) {
    if (!director || !cats_vec || g_ally_levelup_rule_count == 0 || !g_can_level_up || !g_hide_map || !g_show_map) {
        return false;
    }
    if (!IsReadableAddress(cats_vec, 16)) {
        return false;
    }
    const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(cats_vec) + 4);
    void* const* data = *reinterpret_cast<void* const* const*>(static_cast<const char*>(cats_vec) + 8);
    if (!data || count < 2 || count > 16 || !IsReadableAddress(data, count * sizeof(void*))) {
        return false;
    }
    void* eligible[16] = {};
    int levels[16] = {};
    int n = 0;
    bool any_mc = false;
    for (std::uint32_t i = 0; i < count && n < 16; ++i) {
        void* c = data[i];
        if (!c || !g_can_level_up(c)) continue;
        int lv = 1;
        ReadAt(c, 0xC30, &lv);
        eligible[n] = c;
        levels[n] = lv;
        if (AllyLevelUpChanceForCat(c) > 0) any_mc = true;
        ++n;
    }
    if (!any_mc || n < 2) {
        return false;
    }
    int min_lv = levels[0];
    for (int i = 1; i < n; ++i) {
        if (levels[i] < min_lv) min_lv = levels[i];
    }
    int min_idx[16] = {};
    int min_count = 0;
    for (int i = 0; i < n; ++i) {
        if (levels[i] == min_lv) min_idx[min_count++] = i;
    }
    void* primary = eligible[min_idx[NextEvolveRandom() % static_cast<std::uint64_t>(min_count)]];
    void* bonuses[16] = {};
    int bonus_count = 0;
    for (int i = 0; i < n; ++i) {
        if (eligible[i] == primary) continue;
        const int chance = AllyLevelUpChanceForCat(eligible[i]);
        if (chance > 0 && static_cast<int>(NextEvolveRandom() % 100) < chance) {
            bonuses[bonus_count++] = eligible[i];
        }
    }
    if (bonus_count == 0) {
        return false;
    }
    g_boss_rush.director = director;
    g_boss_rush.cat_count = 0;
    g_boss_rush.cats[g_boss_rush.cat_count++] = primary;
    for (int i = 0; i < bonus_count && g_boss_rush.cat_count < kMaxBossRushCats; ++i) {
        g_boss_rush.cats[g_boss_rush.cat_count++] = bonuses[i];
    }
    g_hide_map(director);
    if (BossRushOpenLevelUp(0)) {
        if (g_log && InterlockedIncrement(&g_logged_ally_levelup) <= 20) {
            char msg[128];
            wsprintfA(msg, "ally_levelup_copy: chained %d bonus level-up screen(s)", bonus_count);
            Log(kOwner, msg);
        }
        return true;
    }
    g_show_map(director);
    g_boss_rush.director = nullptr;
    g_boss_rush.cat_count = 0;
    return false;
}

bool g_indecisive_probing = false;

void RandomOtherSpellBeforeAction(void* character, void* turn_action) {
    if (g_indecisive_probing || g_random_other_spell_rule_count == 0 || !character || !turn_action ||
        !StandCounterTestsReady()) {
        return;
    }
    char* action = static_cast<char*>(turn_action);
    if (!IsWritableAddress(action, kTurnActionFreeFlagOffset + 1) ||
        *reinterpret_cast<int*>(action) != kTurnActionCastAbility || action[kTurnActionFreeFlagOffset] != 0) {
        return;
    }
    int chance = 0;
    for (int i = 0; i < g_random_other_spell_rule_count; ++i) {
        if (CharacterHasPassive(character, g_random_other_spell_rules[i].passive, nullptr)) {
            const int c = g_setting_indecisive_chance >= 0 ? g_setting_indecisive_chance
                                                           : g_random_other_spell_rules[i].chance;
            if (c > chance) chance = c;
        }
    }
    if (chance <= 0) {
        return;
    }
    void* current = *reinterpret_cast<void**>(action + kTurnActionAbilityOffset);
    if (!current || !IsReadableAddress(current, 0x710) || g_ability_counter_exempt(current) ||
        !g_ability_is_spell(current)) {
        return;
    }
    if (static_cast<int>(NextEvolveRandom() % 100) >= chance) {
        return;
    }
    const char* cbase = static_cast<const char*>(character);
    if (!IsReadableAddress(cbase + kCharacterSpellCountOffset, sizeof(std::uint32_t) + sizeof(void*))) {
        return;
    }
    const std::uint32_t spell_count = *reinterpret_cast<const std::uint32_t*>(cbase + kCharacterSpellCountOffset);
    void* const* spells = *reinterpret_cast<void* const* const*>(cbase + kCharacterSpellListOffset);
    if (!spells || spell_count < 2 || spell_count > 64 || !IsReadableAddress(spells, spell_count * sizeof(void*))) {
        return;
    }
    const std::uint64_t orig_target = *reinterpret_cast<const std::uint64_t*>(action + 0x10);
    void* candidates[32] = {};
    std::uint64_t cand_target[32] = {};
    int cand_count = 0;
    g_indecisive_probing = true;
    for (std::uint32_t i = 0; i < spell_count && cand_count < 32; ++i) {
        void* other = spells[i];
        if (!other || other == current || !IsReadableAddress(other, 0x710) ||
            g_ability_counter_exempt(other) || !g_ability_is_spell(other)) {
            continue;
        }
        if (g_original_ability_availability && !g_original_ability_availability(other)) {
            continue;
        }
        if (!g_original_ability_target_build || !g_original_ability_target_build(other, false, false)) {
            continue;
        }
        const char* list = static_cast<const char*>(other) + kAbilityTargetListOffset;
        if (!IsReadableAddress(list, 16)) continue;
        const std::uint32_t tcount = *reinterpret_cast<const std::uint32_t*>(list + 4);
        const std::uint64_t* tdata = *reinterpret_cast<const std::uint64_t* const*>(list + 8);
        if (!tdata || tcount == 0 || tcount > 256 || !IsReadableAddress(tdata, tcount * sizeof(std::uint64_t))) {
            continue;
        }
        std::uint64_t pick_tile = tdata[NextEvolveRandom() % tcount];
        for (std::uint32_t t = 0; t < tcount; ++t) {
            if (tdata[t] == orig_target) {
                pick_tile = orig_target;
                break;
            }
        }
        candidates[cand_count] = other;
        cand_target[cand_count] = pick_tile;
        ++cand_count;
    }
    g_indecisive_probing = false;
    if (cand_count == 0) {
        return;
    }
    const int pick = static_cast<int>(NextEvolveRandom() % static_cast<std::uint64_t>(cand_count));
    *reinterpret_cast<void**>(action + kTurnActionAbilityOffset) = candidates[pick];
    *reinterpret_cast<std::uint64_t*>(action + 0x10) = cand_target[pick];
    if (g_log && InterlockedIncrement(&g_logged_indecisive) <= 32) {
        char from_id[kIdBufSize] = {};
        char to_id[kIdBufSize] = {};
        AbilityIdText(current, from_id, sizeof(from_id));
        AbilityIdText(candidates[pick], to_id, sizeof(to_id));
        char msg[256];
        wsprintfA(msg, "random_other_spell: swapped %s -> %s", from_id, to_id);
        Log(kOwner, msg);
    }
}

const AntiSocialRule* AntiSocialRuleOf(void* unit) {
    if (!unit || g_anti_social_rule_count == 0) return nullptr;
    for (int i = 0; i < g_anti_social_rule_count; ++i) {
        if (CharacterHasPassive(unit, g_anti_social_rules[i].passive, nullptr)) {
            return &g_anti_social_rules[i];
        }
    }
    return nullptr;
}

void DetachAntiSocialSlot(AntiSocialUnit* entry, bool refresh) {
    if (!entry || entry->state == 0) return;
    entry->state = 0;
    if (g_character_detach_passive && entry->unit) {
        g_character_detach_passive(entry->unit, &entry->slot);
    }
    if (refresh && g_character_refresh_abilities && entry->unit) {
        g_character_refresh_abilities(entry->unit);
    }
}

AntiSocialUnit* FindAntiSocialUnit(void* unit, bool create) {
    void* battle = ReadBattleKey(unit);
    std::uint64_t gen = 0;
    ReadCharacterGeneration(unit, &gen);
    AntiSocialUnit* spare = nullptr;
    for (AntiSocialUnit& e : g_anti_social_units) {
        if (e.unit == unit && e.generation == gen && e.battle == battle) {
            return &e;
        }
        if (!spare && (!e.unit || e.battle != battle)) {
            spare = &e;
        }
    }
    if (!create) return nullptr;
    if (!spare) spare = &g_anti_social_units[g_anti_social_next++ % kMaxAntiSocialUnits];
    if (spare->state != 0 && spare->battle == battle) {
        DetachAntiSocialSlot(spare, false);
    } else {
        spare->state = 0;
    }
    spare->unit = unit;
    spare->generation = gen;
    spare->battle = battle;
    return spare;
}

bool UnitHasAdjacentNeighbor(void* unit) {
    void* tactics = FindCharacterTacticsObject(unit);
    BoardPosition pos = {};
    if (!tactics || !ReadTacticsPosition(tactics, &pos)) return false;
    static const int kDx[4] = {1, -1, 0, 0};
    static const int kDy[4] = {0, 0, 1, -1};
    for (int d = 0; d < 4; ++d) {
        BoardPosition npos = {pos.x + kDx[d], pos.y + kDy[d]};
        void* other = FindCharacterAtPosition(unit, npos);
        if (other && other != unit && UnitAliveOnBoard(other) && !ScourgeUnitInanimate(other)) {
            return true;
        }
    }
    return false;
}

void RefreshAntiSocialUnit(void* unit) {
    if (!unit || !g_character_attach_passive || !g_character_detach_passive) return;
    const AntiSocialRule* rule = AntiSocialRuleOf(unit);
    if (!rule || !UnitAliveOnBoard(unit)) {
        DetachAntiSocialSlot(FindAntiSocialUnit(unit, false), false);
        return;
    }
    const bool crowded = UnitHasAdjacentNeighbor(unit);
    const int want = crowded ? 2 : 1;
    const char* want_id = crowded ? rule->crowded_passive : rule->alone_passive;
    AntiSocialUnit* entry = FindAntiSocialUnit(unit, true);
    if (!entry || entry->state == want) return;
    if (entry->state != 0) {
        g_character_detach_passive(unit, &entry->slot);
        entry->state = 0;
    }
    if (want_id && want_id[0]) {
        FreeGameString(&entry->slot.id);
        if (InitGameString(&entry->slot.id, want_id)) {
            entry->slot.level = 1;
            entry->slot.pad = 0;
            entry->state = want;
            g_character_attach_passive(unit, &entry->slot);
            if (g_character_refresh_abilities) {
                g_character_refresh_abilities(unit);
            }
            InterlockedIncrement(&g_passive_cache_generation);
            LogOnce(&g_logged_anti_social, kOwner, "anti_social: toggled alone/crowded passive state");
        }
    }
}

void RefreshAllAntiSocial(void* reference) {
    if (g_anti_social_rule_count == 0 || !reference) return;
    void* units[64] = {};
    const int count = CollectBoardUnits(reference, units, 64);
    for (int i = 0; i < count; ++i) {
        if (units[i] && AntiSocialRuleOf(units[i])) {
            RefreshAntiSocialUnit(units[i]);
        }
    }
}

void AntiSocialBattleEnd(void* character) {
    if (g_anti_social_rule_count == 0 || !character) return;
    DetachAntiSocialSlot(FindAntiSocialUnit(character, false), false);
}

bool FilterAntiSocialMoveTargets(void* ability) {
    if (g_anti_social_rule_count == 0 || !ability) return true;
    void* caster = AbilityCaster(ability);
    const AntiSocialRule* rule = AntiSocialRuleOf(caster);
    if (!rule || rule->ally_dist <= 0) return true;
    const char* cbase = static_cast<const char*>(caster);
    if (!IsReadableAddress(cbase + kMissingMoveAbilityOffset, sizeof(void*)) ||
        *reinterpret_cast<void* const*>(cbase + kMissingMoveAbilityOffset) != ability) {
        return true;
    }
    char* list = static_cast<char*>(ability) + kAbilityTargetListOffset;
    if (!IsReadableAddress(list, 16)) return true;
    const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(list + 4);
    std::uint64_t* targets = *reinterpret_cast<std::uint64_t**>(list + 8);
    if (!targets || count == 0 || count > 256 || !IsReadableAddress(targets, count * sizeof(std::uint64_t))) {
        return true;
    }
    void* units[64] = {};
    const int ucount = CollectBoardUnits(caster, units, 64);
    BoardPosition ally_pos[32] = {};
    int ally_count = 0;
    for (int i = 0; i < ucount && ally_count < 32; ++i) {
        void* u = units[i];
        if (!u || u == caster || !UnitAliveOnBoard(u) || ScourgeUnitInanimate(u) || !EscrybaSameTeam(caster, u)) {
            continue;
        }
        void* tobj = FindCharacterTacticsObject(u);
        if (tobj && ReadTacticsPosition(tobj, &ally_pos[ally_count])) {
            ++ally_count;
        }
    }
    if (ally_count == 0) return true;
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition dst = {};
        if (!ReadBoardPosition(targets[i], &dst)) {
            targets[kept++] = targets[i];
            continue;
        }
        bool too_close = false;
        for (int a = 0; a < ally_count; ++a) {
            const int dx = dst.x > ally_pos[a].x ? dst.x - ally_pos[a].x : ally_pos[a].x - dst.x;
            const int dy = dst.y > ally_pos[a].y ? dst.y - ally_pos[a].y : ally_pos[a].y - dst.y;
            if (dx + dy <= rule->ally_dist) {
                too_close = true;
                break;
            }
        }
        if (!too_close) {
            targets[kept++] = targets[i];
        }
    }
    *reinterpret_cast<std::uint32_t*>(list + 4) = kept;
    return kept != 0;
}
