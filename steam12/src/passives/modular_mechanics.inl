constexpr int kAbilityUsesPerFightOffset = 0x64;
constexpr int kAbilityUsesThisFightOffset = 0x6BC;

bool ReadAbilityIdText(const void* ability, char* out, SIZE_T cap) {
    if (!out || cap == 0) return false;
    out[0] = 0;
    if (!ability || !IsReadableAddress(ability, 0x30)) return false;
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28);
    if (!gon || !IsReadableAddress(static_cast<const char*>(gon) + 0x88, sizeof(GameString))) return false;
    return StdStringReadValue(static_cast<const char*>(gon) + 0x88, out, cap) && out[0] != 0;
}

bool AbilityGonHasTag(const void* ability, const char* tag) {
    if (!ability || !tag || !tag[0]) return false;
    const void* gon = AbilityDefinitionKey(ability);
    if (!gon) return false;
    const void* tags = GonFieldNode(gon, "tags");
    if (!tags || GonNodeType(tags) != 4) return false;
    for (const auto child : REAT::Gon::ReadChildren(tags, 32)) {
        GameString gs;
        char buf[kIdBufSize] = {};
        if (ReadGonValueString(child.node, &gs)) {
            StdStringReadValue(&gs, buf, sizeof(buf));
            if (g_game_string_destroy) g_game_string_destroy(&gs);
        }
        if (buf[0] && TextEquals(buf, tag)) return true;
    }
    return false;
}

bool UnitIsPreviewCopy(const void* unit) {
    return unit && IsReadableAddress(static_cast<const char*>(unit) + 0x4C2, 1) &&
           *(static_cast<const unsigned char*>(unit) + 0x4C2) != 0;
}

struct HealthManaCostRule {
    char passive[kIdBufSize];
    PassiveValue scale[2];
    int min_cost;
    bool allow_lethal;
    bool use_shield;
    char exclude_tag[kIdBufSize];
};
ScratchpostList<HealthManaCostRule> g_health_mana_cost_rules = {};
int& g_health_mana_cost_rule_count = g_health_mana_cost_rules.count;

struct HealthManaCostEntry {
    const void* ability;
    void* caster;
    int hp_cost;
    int rule_index;
};
ScratchpostList<HealthManaCostEntry> g_health_mana_cost_entries = {};

struct PendingHealthManaDeficit {
    void* caster;
    void* battle;
    std::uint64_t generation;
    int deficit;
    bool active;
};
constexpr int kMaxPendingHealthManaDeficits = 16;
PendingHealthManaDeficit g_pending_health_mana_deficits[kMaxPendingHealthManaDeficits] = {};
int g_pending_health_mana_deficit_next = 0;
thread_local bool g_health_mana_cost_dying = false;

bool HealthManaCostDyingNow() { return g_health_mana_cost_dying; }

void ApplyPendingHealthManaDeficit(PendingHealthManaDeficit& p) {
    if (!p.active) return;
    p.active = false;
    if (!p.caster || p.deficit <= 0) return;
    if (!CharacterGenerationIs(p.caster, p.generation) || ReadBattleKey(p.caster) != p.battle ||
        UnitIsDead(p.caster)) {
        return;
    }
    const int hp = ReadCurrentHealth(p.caster);
    if (hp > p.deficit) {
        WriteCurrentHealth(p.caster, hp - p.deficit);
        if (g_seven_action.actor == p.caster && g_seven_action.self_health_cost < 0x3fffffff) {
            g_seven_action.self_health_cost += p.deficit;
        }
        InterlockedIncrement(&g_passive_cache_generation);
        return;
    }
    if (g_seven_action.actor == p.caster && hp > 0 && g_seven_action.self_health_cost < 0x3fffffff) {
        g_seven_action.self_health_cost += hp;
    }
    WriteCurrentHealth(p.caster, 1);
    g_health_mana_cost_dying = true;
    DispatchVanillaEffect(p.caster, "Die", 1, p.caster);
    g_health_mana_cost_dying = false;
    InterlockedIncrement(&g_passive_cache_generation);
}

void RunPendingHealthManaDeficit(std::uintptr_t slot) {
    ApplyPendingHealthManaDeficit(g_pending_health_mana_deficits[slot % kMaxPendingHealthManaDeficits]);
}

void FinishHealthManaCost(void* character) {
    if (!character) return;
    for (PendingHealthManaDeficit& p : g_pending_health_mana_deficits) {
        if (p.active && p.caster == character) ApplyPendingHealthManaDeficit(p);
    }
}

void PayHealthDirectEx(void* unit, int amount, bool use_shield) {
    if (!unit || amount <= 0 || UnitIsDead(unit) || UnitIsPreviewCopy(unit)) return;
    int rem = amount;
    if (use_shield) {
        if (int* sh = ShieldField(unit)) {
            if (*sh > 0) {
                const int take = *sh < rem ? *sh : rem;
                *sh -= take;
                rem -= take;
            }
        }
    }
    if (rem <= 0) {
        InterlockedIncrement(&g_passive_cache_generation);
        return;
    }
    const int hp = ReadCurrentHealth(unit);
    int paid_now = 0;
    int deficit = 0;
    if (hp > rem) {
        WriteCurrentHealth(unit, hp - rem);
        paid_now = rem;
    } else {
        paid_now = hp > 1 ? hp - 1 : 0;
        if (hp > 1) WriteCurrentHealth(unit, 1);
        deficit = rem - paid_now;
    }
    if (paid_now > 0) {
        if (g_seven_action.actor == unit && g_seven_action.self_health_cost < 0x3fffffff) {
            g_seven_action.self_health_cost += paid_now;
        }
        InterlockedIncrement(&g_passive_cache_generation);
    }
    if (deficit > 0) {
        std::uint64_t gen = 0;
        ReadCharacterGeneration(unit, &gen);
        const int idx = g_pending_health_mana_deficit_next;
        g_pending_health_mana_deficit_next = (idx + 1) % kMaxPendingHealthManaDeficits;
        g_pending_health_mana_deficits[idx] = {unit, ReadBattleKey(unit), gen, deficit, true};
        QueueGameCallback(unit, &RunPendingHealthManaDeficit, static_cast<std::uintptr_t>(idx));
    }
}

void PayHealthDirect(void* unit, int amount) {
    PayHealthDirectEx(unit, amount, false);
}

int FindHealthManaCostRule(void* caster, const void* ability, int* tier_out) {
    if (!caster || g_health_mana_cost_rule_count <= 0) return -1;
    for (int i = 0; i < g_health_mana_cost_rule_count; ++i) {
        int level = 1;
        if (!CharacterHasPassive(caster, g_health_mana_cost_rules[i].passive, &level)) continue;
        if (ability && g_health_mana_cost_rules[i].exclude_tag[0] &&
            AbilityGonHasTag(ability, g_health_mana_cost_rules[i].exclude_tag)) {
            continue;
        }
        if (tier_out) *tier_out = level >= 2 ? 2 : 1;
        return i;
    }
    return -1;
}

HealthManaCostEntry* FindHealthManaCostEntry(const void* ability, bool create) {
    if (!ability) return nullptr;
    for (int i = 0; i < g_health_mana_cost_entries.count; ++i) {
        if (g_health_mana_cost_entries[i].ability == ability) return &g_health_mana_cost_entries[i];
    }
    if (!create) return nullptr;
    for (int i = 0; i < g_health_mana_cost_entries.count; ++i) {
        if (g_health_mana_cost_entries[i].hp_cost <= 0) {
            g_health_mana_cost_entries[i] = {ability, nullptr, 0, -1};
            return &g_health_mana_cost_entries[i];
        }
    }
    if (g_health_mana_cost_entries.count >= 512) g_health_mana_cost_entries.Clear();
    HealthManaCostEntry* e = g_health_mana_cost_entries.Emplace();
    if (e) e->ability = ability;
    return e;
}

int RecordedHealthManaCost(const void* ability, int* rule_index_out = nullptr) {
    if (!ability || g_health_mana_cost_rule_count <= 0) return 0;
    const HealthManaCostEntry* e = FindHealthManaCostEntry(ability, false);
    if (!e || e->hp_cost <= 0) return 0;
    if (rule_index_out) *rule_index_out = e->rule_index;
    return e->hp_cost;
}

void ApplyHealthManaCost(void* ability) {
    if (!ability || g_health_mana_cost_rule_count <= 0) return;
    void* caster = AbilityCaster(ability);
    int tier = 1;
    const int rule_idx = FindHealthManaCostRule(caster, ability, &tier);
    int* mana = IsWritableAddress(static_cast<char*>(ability) + 0x4C, sizeof(int))
                    ? reinterpret_cast<int*>(static_cast<char*>(ability) + 0x4C)
                    : nullptr;
    if (rule_idx < 0 || !mana || *mana <= 0) {
        if (HealthManaCostEntry* stale = FindHealthManaCostEntry(ability, false)) {
            stale->hp_cost = 0;
            stale->caster = nullptr;
            stale->rule_index = -1;
        }
        return;
    }
    const HealthManaCostRule& r = g_health_mana_cost_rules[rule_idx];
    const int base_mana = *mana;
    const int prev_formula_mana = g_formula_base_mana;
    g_formula_base_mana = base_mana;
    const int scale = EvalPassiveValue(r.scale[tier >= 2 ? 1 : 0], caster, tier);
    g_formula_base_mana = prev_formula_mana;
    int hp_cost = scale <= 0 ? 0 : (base_mana * scale + 50) / 100;
    if (scale > 0 && hp_cost < r.min_cost) hp_cost = r.min_cost;
    if (hp_cost < 0) hp_cost = 0;
    if (HealthManaCostEntry* slot = FindHealthManaCostEntry(ability, true)) {
        slot->ability = ability;
        slot->caster = caster;
        slot->hp_cost = hp_cost;
        slot->rule_index = rule_idx;
    }
    *mana = 0;
}

bool HealthManaCostBlocked(const void* ability, void* caster) {
    if (!ability || !caster || g_health_mana_cost_rule_count <= 0) return false;
    int rule_idx = -1;
    const int hp_cost = RecordedHealthManaCost(ability, &rule_idx);
    if (hp_cost <= 0 || rule_idx < 0 || rule_idx >= g_health_mana_cost_rule_count) return false;
    const HealthManaCostRule& r = g_health_mana_cost_rules[rule_idx];
    if (!CharacterHasPassive(caster, r.passive, nullptr)) return false;
    if (r.allow_lethal) return false;
    int avail = ReadCurrentHealth(caster);
    if (r.use_shield) {
        if (const int* sh = ShieldField(caster)) {
            if (*sh > 0) avail += *sh;
        }
    }
    return avail <= hp_cost;
}

void HealthManaCostBeforeTrigger(const void* ability, void* caster) {
    if (!ability || !caster || g_health_mana_cost_rule_count <= 0 || UnitIsDead(caster) ||
        UnitIsPreviewCopy(caster)) {
        return;
    }
    const HealthManaCostEntry* entry = FindHealthManaCostEntry(ability, false);
    if (!entry || entry->hp_cost <= 0 || entry->caster != caster) return;
    const int rule_idx = entry->rule_index;
    if (rule_idx < 0 || rule_idx >= g_health_mana_cost_rule_count) return;
    const HealthManaCostRule& r = g_health_mana_cost_rules[rule_idx];
    if (!CharacterHasPassive(caster, r.passive, nullptr)) return;
    PayHealthDirectEx(caster, entry->hp_cost, r.use_shield);
}

struct CostColorRule {
    char passive[kIdBufSize];
    float rgb[3];
    bool disable;
    char tag[kIdBufSize];
};
ScratchpostList<CostColorRule> g_cost_color_rules = {};
int& g_cost_color_count = g_cost_color_rules.count;

struct FormulaManaCostRule {
    char passive[kIdBufSize];
    char formula[2][64];
    char tag[kIdBufSize];
};
ScratchpostList<FormulaManaCostRule> g_formula_mana_rules = {};
int& g_formula_mana_count = g_formula_mana_rules.count;

struct OscillatingManaCostRule {
    char passive[kIdBufSize];
    int min_percent;
    int max_percent;
    int step;
    PassiveValue discount[2];
    char tag[kIdBufSize];
};
ScratchpostList<OscillatingManaCostRule> g_osc_mana_rules = {};
int& g_osc_mana_count = g_osc_mana_rules.count;

struct ClampManaCostRule {
    char passive[kIdBufSize];
    int min_cost;
    int max_cost;
    char tag[kIdBufSize];
};
ScratchpostList<ClampManaCostRule> g_clamp_mana_rules = {};
int& g_clamp_mana_count = g_clamp_mana_rules.count;

struct OscManaState {
    void* unit;
    void* battle;
    int rule;
    int current_percent;
    int dir;
    ULONG rng;
};
constexpr int kMaxOscManaStates = 64;
OscManaState g_osc_mana_states[kMaxOscManaStates] = {};
int g_osc_mana_state_next = 0;

OscManaState* FindOscManaState(void* unit, int rule_idx, bool create) {
    if (!unit || rule_idx < 0 || rule_idx >= g_osc_mana_count) return nullptr;
    void* battle = ReadBattleKey(unit);
    for (OscManaState& s : g_osc_mana_states) {
        if (s.unit == unit && s.battle == battle && s.rule == rule_idx) return &s;
    }
    if (!create) return nullptr;
    const OscillatingManaCostRule& r = g_osc_mana_rules[rule_idx];
    OscManaState& s = g_osc_mana_states[g_osc_mana_state_next];
    g_osc_mana_state_next = (g_osc_mana_state_next + 1) % kMaxOscManaStates;
    const int mid = (r.min_percent + r.max_percent) / 2;
    ULONG seed = static_cast<ULONG>(GetTickCount64() ^ reinterpret_cast<std::uintptr_t>(unit)) | 1u;
    s = {unit, battle, rule_idx, mid > 0 ? mid : 100, 1, seed};
    return &s;
}

void OscillatingManaTurnBegin(void* character) {
    if (!character || g_osc_mana_count <= 0) return;
    for (int i = 0; i < g_osc_mana_count; ++i) {
        const OscillatingManaCostRule& r = g_osc_mana_rules[i];
        if (!CharacterHasPassive(character, r.passive, nullptr)) continue;
        OscManaState* st = FindOscManaState(character, i, true);
        if (!st) continue;
        if (r.max_percent <= r.min_percent) {
            st->current_percent = r.min_percent;
            continue;
        }
        if (r.step > 0) {
            st->current_percent += st->dir * r.step;
            if (st->current_percent >= r.max_percent) {
                st->current_percent = r.max_percent;
                st->dir = -1;
            } else if (st->current_percent <= r.min_percent) {
                st->current_percent = r.min_percent;
                st->dir = 1;
            }
        } else {
            st->rng = st->rng * 1103515245u + 12345u;
            const int span = r.max_percent - r.min_percent + 1;
            st->current_percent = r.min_percent + static_cast<int>((st->rng >> 16) % static_cast<ULONG>(span));
        }
    }
}

void ApplyModularManaCosts(void* ability) {
    if (!ability || (g_formula_mana_count <= 0 && g_osc_mana_count <= 0 && g_clamp_mana_count <= 0)) return;
    void* caster = AbilityCaster(ability);
    if (!caster) return;
    char* base = static_cast<char*>(ability);
    if (IsReadableAddress(base + 0x4B4, 1) && *(base + 0x4B4)) return;
    if (!IsWritableAddress(base + 0x4C, sizeof(int))) return;
    int* mana = reinterpret_cast<int*>(base + 0x4C);
    if (*mana <= 0) return;

    for (int i = 0; i < g_osc_mana_count; ++i) {
        const OscillatingManaCostRule& r = g_osc_mana_rules[i];
        int level = 1;
        if (!CharacterHasPassive(caster, r.passive, &level)) continue;
        if (r.tag[0] && !AbilityGonHasTag(ability, r.tag)) continue;
        OscManaState* st = FindOscManaState(caster, i, true);
        const int pct = st ? st->current_percent : 100;
        const int prev = g_formula_base_mana;
        g_formula_base_mana = *mana;
        const int disc = EvalPassiveValue(r.discount[level >= 2 ? 1 : 0], caster, level);
        g_formula_base_mana = prev;
        int cost = (*mana * pct + 50) / 100 - disc;
        *mana = cost < 0 ? 0 : cost;
    }
    for (int i = 0; i < g_formula_mana_count; ++i) {
        const FormulaManaCostRule& r = g_formula_mana_rules[i];
        int level = 1;
        if (!CharacterHasPassive(caster, r.passive, &level)) continue;
        if (r.tag[0] && !AbilityGonHasTag(ability, r.tag)) continue;
        const char* expr = r.formula[level >= 2 ? 1 : 0];
        if (!expr[0]) continue;
        const int prev = g_formula_base_mana;
        g_formula_base_mana = *mana;
        int cost = EvalPassiveFormula(expr, caster, *mana, level);
        g_formula_base_mana = prev;
        *mana = cost < 0 ? 0 : cost;
    }
    for (int i = 0; i < g_clamp_mana_count; ++i) {
        const ClampManaCostRule& r = g_clamp_mana_rules[i];
        if (!CharacterHasPassive(caster, r.passive, nullptr)) continue;
        if (r.tag[0] && !AbilityGonHasTag(ability, r.tag)) continue;
        if (*mana < r.min_cost) *mana = r.min_cost;
        if (r.max_cost > 0 && *mana > r.max_cost) *mana = r.max_cost;
    }
}

void RestoreOneVanillaAbilityUses(void* ability, int amount) {
    if (!ability) return;
    char* base = static_cast<char*>(ability);
    if (!IsReadableAddress(base + kAbilityUsesPerFightOffset, sizeof(int)) ||
        !IsWritableAddress(base + kAbilityUsesThisFightOffset, sizeof(int))) {
        return;
    }
    const int cap = *reinterpret_cast<const int*>(base + kAbilityUsesPerFightOffset);
    if (cap <= 0) return;
    int* used = reinterpret_cast<int*>(base + kAbilityUsesThisFightOffset);
    const int take = amount > 0 ? amount : cap;
    *used = *used > take ? (*used - take) : 0;
}

void RestoreVanillaUses(void* unit, const char* target_id, int amount) {
    if (!unit) return;
    const bool all = !target_id || !target_id[0] || TextEquals(target_id, "*");
    if (!all && g_character_find_ability) {
        void* ab = nullptr;
        GameString gs;
        if (InitGameString(&gs, target_id)) {
            ab = g_character_find_ability(unit, &gs, true);
            FreeGameString(&gs);
            RestoreOneVanillaAbilityUses(ab, amount);
        }
        char up[kIdBufSize + 2];
        lstrcpynA(up, target_id, kIdBufSize);
        lstrcatA(up, "2");
        if (InitGameString(&gs, up)) {
            void* ab2 = g_character_find_ability(unit, &gs, true);
            FreeGameString(&gs);
            if (ab2 && ab2 != ab) RestoreOneVanillaAbilityUses(ab2, amount);
        }
        return;
    }
    if (all && g_original_get_abilities && g_native_game_free) {
        GameAbilityList list = {};
        g_original_get_abilities(unit, &list, 0);
        if (list.data && list.count <= 64 && IsReadableAddress(list.data, list.count * sizeof(void*))) {
            for (std::uint32_t i = 0; i < list.count; ++i) {
                RestoreOneVanillaAbilityUses(list.data[i], amount);
            }
        }
        if (list.data) g_native_game_free(list.data);
    }
}

constexpr int kMaxSpellDeckCards = 64;
constexpr int kMaxSpellDeckHand = 16;

struct SpellDeckRule {
    char passive[kIdBufSize];
    char cards[32][kIdBufSize];
    int card_count;
    int hand_size[2];
    bool reshuffle;
    char label[24];
};
ScratchpostList<SpellDeckRule> g_spell_deck_rules = {};
int& g_spell_deck_rule_count = g_spell_deck_rules.count;

struct SpellDeckState {
    void* unit;
    void* battle;
    int rule_idx;
    bool initialized;
    char draw[kMaxSpellDeckCards][kIdBufSize];
    int draw_count;
    char hand[kMaxSpellDeckHand][kIdBufSize];
    int hand_count;
    char discard[kMaxSpellDeckCards][kIdBufSize];
    int discard_count;
    int hand_offset;
    int visible_slots;
    ULONG rng;
};
constexpr int kMaxSpellDeckStates = 32;
SpellDeckState g_spell_deck_states[kMaxSpellDeckStates] = {};
int g_spell_deck_state_next = 0;

struct SpellDeckRefreshPending {
    void* unit;
    void* battle;
    std::uint64_t generation;
};
constexpr int kMaxSpellDeckRefresh = 16;
SpellDeckRefreshPending g_spell_deck_refresh[kMaxSpellDeckRefresh] = {};
int g_spell_deck_refresh_next = 0;

void RunSpellDeckRefresh(std::uintptr_t slot) {
    const SpellDeckRefreshPending p = g_spell_deck_refresh[slot % kMaxSpellDeckRefresh];
    g_spell_deck_refresh[slot % kMaxSpellDeckRefresh] = {};
    if (!p.unit || !CharacterGenerationIs(p.unit, p.generation) || ReadBattleKey(p.unit) != p.battle ||
        UnitIsDead(p.unit)) return;
    if (g_character_refresh_abilities) g_character_refresh_abilities(p.unit);
}

void QueueSpellDeckRefresh(void* unit) {
    if (!unit) return;
    std::uint64_t gen = 0;
    if (!ReadCharacterGeneration(unit, &gen)) return;
    const int idx = g_spell_deck_refresh_next;
    g_spell_deck_refresh_next = (idx + 1) % kMaxSpellDeckRefresh;
    g_spell_deck_refresh[idx] = {unit, ReadBattleKey(unit), gen};
    if (!QueueGameCallback(unit, &RunSpellDeckRefresh, static_cast<std::uintptr_t>(idx))) {
        RunSpellDeckRefresh(static_cast<std::uintptr_t>(idx));
    }
}

ULONG SpellDeckNextRand(SpellDeckState& st) {
    if (!st.rng) st.rng = static_cast<ULONG>(GetTickCount64() ^ reinterpret_cast<std::uintptr_t>(st.unit)) | 1u;
    st.rng = st.rng * 1103515245u + 12345u;
    return (st.rng >> 16) & 0x7FFFu;
}

void SpellDeckShuffleDraw(SpellDeckState& st) {
    for (int i = st.draw_count - 1; i > 0; --i) {
        const int j = static_cast<int>(SpellDeckNextRand(st) % static_cast<ULONG>(i + 1));
        if (j != i) {
            char tmp[kIdBufSize];
            MemoryCopyBytes(tmp, st.draw[i], kIdBufSize);
            MemoryCopyBytes(st.draw[i], st.draw[j], kIdBufSize);
            MemoryCopyBytes(st.draw[j], tmp, kIdBufSize);
        }
    }
}

int SpellDeckRuleForUnit(void* unit, int* tier_out) {
    if (!unit || g_spell_deck_rule_count <= 0) return -1;
    for (int i = 0; i < g_spell_deck_rule_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(unit, g_spell_deck_rules[i].passive, &level)) {
            if (tier_out) *tier_out = level >= 2 ? 2 : 1;
            return i;
        }
    }
    return -1;
}

SpellDeckState* FindSpellDeckState(void* unit, bool create, int rule_idx = -1) {
    if (!unit) return nullptr;
    void* battle = ReadBattleKey(unit);
    for (SpellDeckState& st : g_spell_deck_states) {
        if (st.unit == unit && st.battle == battle) return &st;
    }
    if (!create) return nullptr;
    SpellDeckState& st = g_spell_deck_states[g_spell_deck_state_next];
    g_spell_deck_state_next = (g_spell_deck_state_next + 1) % kMaxSpellDeckStates;
    MemoryZeroBytes(&st, sizeof(st));
    st.unit = unit;
    st.battle = battle;
    st.rule_idx = rule_idx;
    st.rng = static_cast<ULONG>(GetTickCount64() ^ reinterpret_cast<std::uintptr_t>(unit)) | 1u;
    return &st;
}

void EnsureSpellDeckPopulated(SpellDeckState& st, int rule_idx) {
    if (st.initialized) return;
    st.initialized = true;
    st.rule_idx = rule_idx;
    if (rule_idx >= 0 && rule_idx < g_spell_deck_rule_count) {
        const SpellDeckRule& r = g_spell_deck_rules[rule_idx];
        for (int i = 0; i < r.card_count && st.draw_count < kMaxSpellDeckCards; ++i) {
            CopyRuleText(st.draw[st.draw_count++], kIdBufSize, r.cards[i]);
        }
        SpellDeckShuffleDraw(st);
    }
}

int SpellDeckDrawCards(SpellDeckState& st, int count, int max_hand, bool reshuffle) {
    if (max_hand <= 0 || max_hand > kMaxSpellDeckHand) max_hand = kMaxSpellDeckHand;
    int drawn = 0;
    for (int i = 0; i < count && st.hand_count < max_hand; ++i) {
        if (st.draw_count <= 0 && reshuffle && st.discard_count > 0) {
            for (int d = 0; d < st.discard_count && st.draw_count < kMaxSpellDeckCards; ++d) {
                CopyRuleText(st.draw[st.draw_count++], kIdBufSize, st.discard[d]);
            }
            st.discard_count = 0;
            SpellDeckShuffleDraw(st);
        }
        if (st.draw_count <= 0) break;
        CopyRuleText(st.hand[st.hand_count++], kIdBufSize, st.draw[--st.draw_count]);
        ++drawn;
    }
    return drawn;
}

void SpellDeckTurnBegin(void* character) {
    if (!character || g_spell_deck_rule_count <= 0 || UnitIsDead(character)) return;
    int tier = 1;
    const int rule_idx = SpellDeckRuleForUnit(character, &tier);
    if (rule_idx < 0) return;
    if (SpellDeckState* st = FindSpellDeckState(character, true, rule_idx)) {
        EnsureSpellDeckPopulated(*st, rule_idx);
    }
}

void SpellDeckExtraSpellsFor(void* character, char (*wanted)[kIdBufSize], int slot_count) {
    if (!character || !wanted || slot_count <= 0) return;
    SpellDeckState* st = FindSpellDeckState(character, false);
    if (!st || st->hand_count <= 0) return;
    int free_slots[8];
    int free_n = 0;
    for (int k = 4; k < slot_count && free_n < 8; ++k) if (!wanted[k][0]) free_slots[free_n++] = k;
    for (int k = 1; k < 4 && k < slot_count && free_n < 8; ++k) if (!wanted[k][0]) free_slots[free_n++] = k;
    if (slot_count > 0 && !wanted[0][0] && free_n < 8) free_slots[free_n++] = 0;
    st->visible_slots = free_n;
    if (free_n <= 0) return;
    if (st->hand_offset < 0) st->hand_offset = 0;
    if (st->hand_offset >= st->hand_count) st->hand_offset = st->hand_count - 1;
    if (st->hand_count <= free_n) st->hand_offset = 0;
    else if (st->hand_offset > st->hand_count - free_n) st->hand_offset = st->hand_count - free_n;

    int placed = 0;
    for (int i = st->hand_offset; i < st->hand_count && placed < free_n; ++i) {
        const char* spell = st->hand[i];
        if (!spell[0]) continue;
        bool dup = false;
        for (int k = 0; k < slot_count; ++k) {
            if (TextEquals(wanted[k], spell)) { dup = true; break; }
        }
        if (dup) continue;
        lstrcpynA(wanted[free_slots[placed++]], spell, kIdBufSize);
    }
}

void SpellDeckOnTrigger(const void* ability, void* caster) {
    if (!ability || !caster || UnitIsPreviewCopy(caster)) return;
    const ScratchpostAbilityExtra* ex = ScratchpostExtras(ability);
    if (!ex || !ex->discard_from_hand) return;
    SpellDeckState* st = FindSpellDeckState(caster, false);
    if (!st || st->hand_count <= 0) return;
    char id[kIdBufSize] = {};
    if (!ReadAbilityIdText(ability, id, sizeof(id))) return;
    for (int i = 0; i < st->hand_count; ++i) {
        if (!TextEquals(st->hand[i], id)) continue;
        if (st->discard_count < kMaxSpellDeckCards) {
            CopyRuleText(st->discard[st->discard_count++], kIdBufSize, st->hand[i]);
        }
        for (int j = i + 1; j < st->hand_count; ++j) CopyRuleText(st->hand[j - 1], kIdBufSize, st->hand[j]);
        --st->hand_count;
        if (st->hand_offset > 0 && st->hand_offset >= st->hand_count) {
            st->hand_offset = st->hand_count > 0 ? st->hand_count - 1 : 0;
        }
        QueueSpellDeckRefresh(caster);
        return;
    }
}

void SpellDeckEffectDraw(void* unit, int count) {
    if (!unit || UnitIsDead(unit)) return;
    int tier = 1;
    const int rule_idx = SpellDeckRuleForUnit(unit, &tier);
    SpellDeckState* st = FindSpellDeckState(unit, rule_idx >= 0, rule_idx);
    if (!st) return;
    EnsureSpellDeckPopulated(*st, rule_idx >= 0 ? rule_idx : st->rule_idx);
    int hand_cap = kMaxSpellDeckHand;
    bool reshuffle = true;
    if (st->rule_idx >= 0 && st->rule_idx < g_spell_deck_rule_count) {
        hand_cap = g_spell_deck_rules[st->rule_idx].hand_size[tier >= 2 ? 1 : 0];
        reshuffle = g_spell_deck_rules[st->rule_idx].reshuffle;
    }
    const int n = count > 0 ? count : 1;
    if (SpellDeckDrawCards(*st, n, hand_cap, reshuffle) > 0) QueueSpellDeckRefresh(unit);
}

void SpellDeckEffectDiscard(void* unit, const char* ability_id, int count) {
    if (!unit || UnitIsDead(unit)) return;
    SpellDeckState* st = FindSpellDeckState(unit, false);
    if (!st || st->hand_count <= 0) return;
    int removed = 0;
    if (ability_id && ability_id[0]) {
        for (int i = 0; i < st->hand_count; ++i) {
            if (!TextEquals(st->hand[i], ability_id)) continue;
            if (st->discard_count < kMaxSpellDeckCards) {
                CopyRuleText(st->discard[st->discard_count++], kIdBufSize, st->hand[i]);
            }
            for (int j = i + 1; j < st->hand_count; ++j) CopyRuleText(st->hand[j - 1], kIdBufSize, st->hand[j]);
            --st->hand_count;
            ++removed;
            break;
        }
    } else {
        const int n = count > 0 ? count : 1;
        while (removed < n && st->hand_count > 0) {
            if (st->discard_count < kMaxSpellDeckCards) {
                CopyRuleText(st->discard[st->discard_count++], kIdBufSize, st->hand[st->hand_count - 1]);
            }
            --st->hand_count;
            ++removed;
        }
    }
    if (removed > 0) {
        if (st->hand_offset >= st->hand_count) st->hand_offset = st->hand_count > 0 ? st->hand_count - 1 : 0;
        QueueSpellDeckRefresh(unit);
    }
}

void SpellDeckEffectAdd(void* unit, const char* ability_id, int count) {
    if (!unit || !ability_id || !ability_id[0] || UnitIsDead(unit)) return;
    int tier = 1;
    const int rule_idx = SpellDeckRuleForUnit(unit, &tier);
    SpellDeckState* st = FindSpellDeckState(unit, true, rule_idx);
    if (!st) return;
    EnsureSpellDeckPopulated(*st, rule_idx);
    const int n = count > 0 ? count : 1;
    for (int i = 0; i < n && st->draw_count < kMaxSpellDeckCards; ++i) {
        CopyRuleText(st->draw[st->draw_count++], kIdBufSize, ability_id);
    }
    SpellDeckShuffleDraw(*st);
}

bool SpellDeckOverflowFor(void* unit, int* offset_out, int* visible_out, int* total_out,
                          char* label_out, int label_cap) {
    if (!unit) return false;
    const SpellDeckState* st = FindSpellDeckState(unit, false);
    if (!st || st->visible_slots <= 0 || st->hand_count <= st->visible_slots) return false;
    if (offset_out) *offset_out = st->hand_offset;
    if (visible_out) *visible_out = st->visible_slots;
    if (total_out) *total_out = st->hand_count;
    if (label_out && label_cap > 0) {
        const char* lbl = (st->rule_idx >= 0 && st->rule_idx < g_spell_deck_rule_count &&
                           g_spell_deck_rules[st->rule_idx].label[0])
                              ? g_spell_deck_rules[st->rule_idx].label
                              : "HAND";
        CopyRuleText(label_out, static_cast<SIZE_T>(label_cap), lbl);
    }
    return true;
}

void SpellDeckStepOffset(void* unit, int delta) {
    if (!unit || delta == 0) return;
    SpellDeckState* st = FindSpellDeckState(unit, false);
    if (!st || st->visible_slots <= 0 || st->hand_count <= st->visible_slots) return;
    const int max_off = st->hand_count - st->visible_slots;
    int next = st->hand_offset + delta;
    if (next < 0) next = max_off;
    else if (next > max_off) next = 0;
    if (next != st->hand_offset) {
        st->hand_offset = next;
        if (g_character_refresh_abilities) g_character_refresh_abilities(unit);
    }
}

void KeepTempInjuryEffect(void* unit, const char* text, int amount) {
    if (!unit) return;
    void* cat = ShieldUnitCatData(unit);
    if (!cat) return;
    TempInjuryCat* te = FindTempInjuryCat(TempInjuryCatId(cat));
    int* counts = TempInjuryCounts(cat);
    if (!te || !counts) return;
    const int want = amount > 0 ? amount : 1;
    if (text && text[0]) {
        const int slot = InjurySlotOf(text);
        if (slot >= 0 && slot < kInjurySlots) {
            for (int k = 0; k < want; ++k) if (!KeepBattleInjury(*te, slot, counts[slot])) break;
            return;
        }
    }
    int kept = 0;
    for (int slot = kInjurySlots - 1; slot >= 0 && kept < want; --slot) {
        while (kept < want && KeepBattleInjury(*te, slot, counts[slot])) ++kept;
    }
}

struct TintedManaClip { unsigned char* clip; };
constexpr int kMaxTintedManaClips = 32;
TintedManaClip g_tinted_mana_clips[kMaxTintedManaClips] = {};
bool g_cost_text_calls_tried = false;

void ResolveCostTextCalls() {
    if (g_cost_text_calls_tried || !g_game_base) return;
    g_cost_text_calls_tried = true;
    if (!g_clip_find &&
        (PrologueMatches(g_game_base, kClipFindRva, kExpectedClipFindPrologue, 16) ||
         IsMewjectorHookEntry(g_game_base, kClipFindRva))) {
        g_clip_find = reinterpret_cast<ClipFindFn>(g_game_base + kClipFindRva);
    }
    if (!g_text_field_set &&
        (PrologueMatches(g_game_base, kTextFieldSetRva, kExpectedTextFieldSetPrologue, 16) ||
         IsMewjectorHookEntry(g_game_base, kTextFieldSetRva))) {
        g_text_field_set = reinterpret_cast<TextFieldSetFn>(g_game_base + kTextFieldSetRva);
    }
}

bool WasManaClipTinted(unsigned char* clip) {
    for (const TintedManaClip& t : g_tinted_mana_clips) if (t.clip == clip) return true;
    return false;
}

void MarkManaClipTinted(unsigned char* clip, bool tinted) {
    if (!clip) return;
    for (TintedManaClip& t : g_tinted_mana_clips) {
        if (t.clip == clip) { if (!tinted) t.clip = nullptr; return; }
    }
    if (!tinted) return;
    for (TintedManaClip& t : g_tinted_mana_clips) {
        if (!t.clip) { t.clip = clip; return; }
    }
    g_tinted_mana_clips[0].clip = clip;
}

void SetManaClipShortText(unsigned char* mana_clip, const char* ascii) {
    if (!mana_clip || !ascii || !g_text_field_set || !IsWritableAddress(mana_clip, 0x270)) return;
    GameWide wide = {};
    wide.capacity = 7;
    SIZE_T len = 0;
    while (ascii[len] && len < 7) {
        wide.inline_or_ptr[len] = static_cast<wchar_t>(static_cast<unsigned char>(ascii[len]));
        ++len;
    }
    wide.inline_or_ptr[len] = 0;
    wide.size = len;
    g_text_field_set(mana_clip, &wide, 0, 1);
}

void ApplyManaClipTint(unsigned char* mana_clip, const float rgb[3]) {
    if (!mana_clip || !IsWritableAddress(mana_clip + kDoColorMult, sizeof(float) * 8)) return;
    float* cx = reinterpret_cast<float*>(mana_clip + kDoColorMult);
    cx[0] = 0.0f; cx[1] = 0.0f; cx[2] = 0.0f; cx[3] = 1.0f;
    cx[4] = rgb[0]; cx[5] = rgb[1]; cx[6] = rgb[2]; cx[7] = 0.0f;
    MarkManaClipTinted(mana_clip, true);
}

void RestoreManaClipTint(unsigned char* mana_clip) {
    if (!mana_clip || !WasManaClipTinted(mana_clip)) return;
    if (IsWritableAddress(mana_clip + kDoColorMult, sizeof(float) * 8)) {
        float* cx = reinterpret_cast<float*>(mana_clip + kDoColorMult);
        cx[0] = 1.0f; cx[1] = 1.0f; cx[2] = 1.0f; cx[3] = 1.0f;
        cx[4] = 0.0f; cx[5] = 0.0f; cx[6] = 0.0f; cx[7] = 0.0f;
    }
    MarkManaClipTinted(mana_clip, false);
}

bool ResolveCostColorFor(const void* ability, float rgb_out[3], bool* disabled_out) {
    if (disabled_out) *disabled_out = false;
    const ScratchpostAbilityExtra* ex = ability ? ScratchpostExtras(ability) : nullptr;
    if (ex && ex->has_cost_color) {
        if (ex->cost_color_none) { if (disabled_out) *disabled_out = true; return false; }
        rgb_out[0] = ex->cost_color[0]; rgb_out[1] = ex->cost_color[1]; rgb_out[2] = ex->cost_color[2];
        return true;
    }
    void* caster = ability ? AbilityCaster(ability) : nullptr;
    if (caster && g_cost_color_count > 0) {
        for (int i = 0; i < g_cost_color_count; ++i) {
            const CostColorRule& r = g_cost_color_rules[i];
            if (!CharacterHasPassive(caster, r.passive, nullptr)) continue;
            if (r.tag[0] && !AbilityGonHasTag(ability, r.tag)) continue;
            if (r.disable) { if (disabled_out) *disabled_out = true; return false; }
            rgb_out[0] = r.rgb[0]; rgb_out[1] = r.rgb[1]; rgb_out[2] = r.rgb[2];
            return true;
        }
    }
    return false;
}

bool CustomCostDisplayForAbility(const void* ability, char* text_out, SIZE_T text_cap,
                                 float rgb_out[3], bool* want_tint_out) {
    if (!ability || !text_out || text_cap < 8) return false;
    text_out[0] = 0;
    *want_tint_out = false;

    float explicit_rgb[3] = {};
    bool color_disabled = false;
    const bool has_explicit_color = ResolveCostColorFor(ability, explicit_rgb, &color_disabled);

    const int hp_cost = RecordedHealthManaCost(ability);
    if (hp_cost > 0) {
        wsprintfA(text_out, "%d", hp_cost);
        if (has_explicit_color) {
            rgb_out[0] = explicit_rgb[0]; rgb_out[1] = explicit_rgb[1]; rgb_out[2] = explicit_rgb[2];
            *want_tint_out = true;
        } else if (!color_disabled) {
            rgb_out[0] = 0.96f; rgb_out[1] = 0.22f; rgb_out[2] = 0.22f;
            *want_tint_out = true;
        }
        return true;
    }
    const ScratchpostAbilityExtra* ex = ScratchpostExtras(ability);
    if (ex && ex->status_cost_id[0] && ex->status_cost_amount > 0) {
        int native_mana = 0;
        ReadAt(ability, 0x4C, &native_mana);
        if (native_mana > 0) wsprintfA(text_out, "%d+%d", native_mana, ex->status_cost_amount);
        else wsprintfA(text_out, "%d", ex->status_cost_amount);
        if (has_explicit_color) {
            rgb_out[0] = explicit_rgb[0]; rgb_out[1] = explicit_rgb[1]; rgb_out[2] = explicit_rgb[2];
            *want_tint_out = true;
        } else if (!color_disabled) {
            rgb_out[0] = 1.00f; rgb_out[1] = 0.84f; rgb_out[2] = 0.22f;
            *want_tint_out = true;
        }
        return true;
    }
    if (has_explicit_color) {
        rgb_out[0] = explicit_rgb[0]; rgb_out[1] = explicit_rgb[1]; rgb_out[2] = explicit_rgb[2];
        *want_tint_out = true;
        return true;
    }
    return false;
}

void UpdateCustomCostButtons(void* combat_menu) {
    if (!combat_menu) return;
    if (g_health_mana_cost_rule_count <= 0 && g_cost_color_count <= 0 && g_scratchpost_extra_count <= 0) return;
    ResolveCostTextCalls();
    if (!g_clip_find || !g_text_field_set) return;

    auto* menu_bytes = static_cast<char*>(combat_menu);
    if (!IsReadableAddress(menu_bytes + kCombatMenuButtonsOffset, sizeof(void*) * 2)) return;
    auto** begin = *reinterpret_cast<void***>(menu_bytes + kCombatMenuButtonsOffset);
    auto** end = *reinterpret_cast<void***>(menu_bytes + kCombatMenuButtonsEndOffset);
    if (!begin || !end) return;
    const auto b_addr = reinterpret_cast<std::uintptr_t>(begin);
    const auto e_addr = reinterpret_cast<std::uintptr_t>(end);
    if (e_addr < b_addr || (e_addr - b_addr) % sizeof(void*) != 0) return;
    const SIZE_T count = (e_addr - b_addr) / sizeof(void*);
    if (count == 0 || count > 64 || !IsReadableAddress(begin, count * sizeof(void*))) return;

    for (SIZE_T i = 0; i < count; ++i) {
        void* button = begin[i];
        if (!button || !IsReadableAddress(static_cast<char*>(button) + kCombatButtonClipOffset, sizeof(void*))) continue;
        unsigned char* clip = *reinterpret_cast<unsigned char**>(static_cast<char*>(button) + kCombatButtonClipOffset);
        if (!clip || !IsReadableAddress(clip, kDoMinSize)) continue;
        GameString mana_name;
        if (!InitGameString(&mana_name, "mana")) continue;
        unsigned char* mana_clip = g_clip_find(clip, &mana_name, 0);
        if (!mana_clip) continue;

        void* ability = ReadCombatButtonAbility(combat_menu, button);
        char num_text[16] = {};
        float rgb[3] = {1.0f, 1.0f, 1.0f};
        bool want_tint = false;
        if (ability && CustomCostDisplayForAbility(ability, num_text, sizeof(num_text), rgb, &want_tint)) {
            if (num_text[0]) SetManaClipShortText(mana_clip, num_text);
            if (want_tint) ApplyManaClipTint(mana_clip, rgb);
            else RestoreManaClipTint(mana_clip);
        } else {
            RestoreManaClipTint(mana_clip);
        }
    }
}

void ModularMechanicsBattleEnd(void* character) {
    if (!character) return;
    for (int i = 0; i < g_health_mana_cost_entries.count; ++i) {
        if (g_health_mana_cost_entries[i].caster == character) {
            g_health_mana_cost_entries[i].hp_cost = 0;
            g_health_mana_cost_entries[i].caster = nullptr;
        }
    }
    for (SpellDeckState& st : g_spell_deck_states) if (st.unit == character) MemoryZeroBytes(&st, sizeof(st));
    for (OscManaState& st : g_osc_mana_states) if (st.unit == character) st = {};
    for (PendingHealthManaDeficit& p : g_pending_health_mana_deficits) if (p.caster == character) p.active = false;
}

int SplitCommaIdList(const char* text, char (*out)[kIdBufSize], int cap) {
    if (!text || !text[0] || cap <= 0) return 0;
    int count = 0;
    const char* p = text;
    while (*p && count < cap) {
        while (*p == ',' || *p == ' ') ++p;
        if (!*p) break;
        int n = 0;
        while (*p && *p != ',' && *p != ' ' && n < kIdBufSize - 1) out[count][n++] = *p++;
        out[count][n] = 0;
        if (n > 0) ++count;
    }
    return count;
}

void BuildModularMechanicRules() {
    g_health_mana_cost_rules.Clear();
    g_health_mana_cost_entries.Clear();
    g_cost_color_rules.Clear();
    g_formula_mana_rules.Clear();
    g_osc_mana_rules.Clear();
    g_clamp_mana_rules.Clear();
    g_spell_deck_rules.Clear();
    MemoryZeroBytes(g_spell_deck_states, sizeof(g_spell_deck_states));
    MemoryZeroBytes(g_osc_mana_states, sizeof(g_osc_mana_states));
    MemoryZeroBytes(g_pending_health_mana_deficits, sizeof(g_pending_health_mana_deficits));
    MemoryZeroBytes(g_tinted_mana_clips, sizeof(g_tinted_mana_clips));

    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) continue;

        if (TextEquals(rule.type, "health_mana_cost")) {
            HealthManaCostRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.scale[0] = ParsePassiveValueTiered(rule.args, "scale1", "scale", 100);
            out.scale[1] = ParsePassiveValueTiered(rule.args, "scale2", "scale", out.scale[0].plain);
            if (!out.scale[1].expr[0] && out.scale[0].expr[0] && !GetRuleArg(rule.args, "scale2", nullptr, 0)) {
                out.scale[1] = out.scale[0];
            }
            out.min_cost = RuleArgInt(rule.args, "min_cost", 1);
            if (out.min_cost < 0) out.min_cost = 0;
            out.allow_lethal = RuleArgBool(rule.args, "allow_lethal", true);
            out.use_shield = RuleArgBool(rule.args, "use_shield", false);
            GetRuleArg(rule.args, "exclude_tag", out.exclude_tag, sizeof(out.exclude_tag));
            g_health_mana_cost_rules.Push(out);
        } else if (TextEquals(rule.type, "cost_color")) {
            CostColorRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            char col[48] = {};
            if (!GetRuleArg(rule.args, "color", col, sizeof(col))) {
                CopyRuleText(col, sizeof(col), rule.args);
            }
            GetRuleArg(rule.args, "tag", out.tag, sizeof(out.tag));
            if (TextEquals(col, "none") || TextEquals(col, "default")) {
                out.disable = true;
                g_cost_color_rules.Push(out);
            } else if (ParseColorSpec(col, out.rgb)) {
                g_cost_color_rules.Push(out);
            }
        } else if (TextEquals(rule.type, "formula_mana_cost")) {
            FormulaManaCostRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            if (!GetRuleArg(rule.args, "formula1", out.formula[0], sizeof(out.formula[0]))) {
                GetRuleArg(rule.args, "formula", out.formula[0], sizeof(out.formula[0]));
            }
            if (!GetRuleArg(rule.args, "formula2", out.formula[1], sizeof(out.formula[1])) || !out.formula[1][0]) {
                CopyRuleText(out.formula[1], sizeof(out.formula[1]), out.formula[0]);
            }
            GetRuleArg(rule.args, "tag", out.tag, sizeof(out.tag));
            if (out.formula[0][0]) g_formula_mana_rules.Push(out);
        } else if (TextEquals(rule.type, "oscillating_mana_cost")) {
            OscillatingManaCostRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.min_percent = RuleArgInt(rule.args, "min_percent", 50);
            out.max_percent = RuleArgInt(rule.args, "max_percent", 150);
            if (out.max_percent < out.min_percent) out.max_percent = out.min_percent;
            out.step = RuleArgInt(rule.args, "step", 0);
            out.discount[0] = ParsePassiveValueTiered(rule.args, "discount1", "discount", 0);
            out.discount[1] = ParsePassiveValueTiered(rule.args, "discount2", "discount", out.discount[0].plain);
            if (!out.discount[1].expr[0] && out.discount[0].expr[0] && !GetRuleArg(rule.args, "discount2", nullptr, 0)) {
                out.discount[1] = out.discount[0];
            }
            GetRuleArg(rule.args, "tag", out.tag, sizeof(out.tag));
            g_osc_mana_rules.Push(out);
        } else if (TextEquals(rule.type, "clamp_mana_cost")) {
            ClampManaCostRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.min_cost = RuleArgInt(rule.args, "min", 0);
            if (out.min_cost < 0) out.min_cost = 0;
            out.max_cost = RuleArgInt(rule.args, "max", 0);
            GetRuleArg(rule.args, "tag", out.tag, sizeof(out.tag));
            g_clamp_mana_rules.Push(out);
        } else if (TextEquals(rule.type, "spell_deck")) {
            SpellDeckRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            char cards_buf[512] = {};
            if (GetRuleArg(rule.args, "cards", cards_buf, sizeof(cards_buf))) {
                out.card_count = SplitCommaIdList(cards_buf, out.cards, 32);
            }
            out.hand_size[0] = RuleArgInt(rule.args, "hand_size1", RuleArgInt(rule.args, "hand_size", 3));
            out.hand_size[1] = RuleArgInt(rule.args, "hand_size2", out.hand_size[0]);
            if (out.hand_size[0] < 1) out.hand_size[0] = 1;
            if (out.hand_size[0] > kMaxSpellDeckHand) out.hand_size[0] = kMaxSpellDeckHand;
            if (out.hand_size[1] < 1) out.hand_size[1] = 1;
            if (out.hand_size[1] > kMaxSpellDeckHand) out.hand_size[1] = kMaxSpellDeckHand;
            out.reshuffle = RuleArgBool(rule.args, "reshuffle", true);
            if (!GetRuleArg(rule.args, "label", out.label, sizeof(out.label)) || !out.label[0]) {
                CopyRuleText(out.label, sizeof(out.label), "HAND");
            }
            if (out.card_count > 0) g_spell_deck_rules.Push(out);
        }
    }
}
