void QueueReactionCast(void* caster, void* target_unit, const char* ability_id);
int ReadUnitStatusStacksAny(void* unit, const char* status);
void PayHealthDirect(void* unit, int amount);
void RefillStatusDirect(void* unit, const char* status, int max_stacks);
void BlockUnitDamageUntil(void* unit, int mode);
void FleeUnitWithAbility(void* unit, void* attacker, const char* move_id);
void DropCarriedDirect(void* unit);
void SpellDeckEffectDraw(void* unit, int count);
void SpellDeckEffectDiscard(void* unit, const char* ability_id, int count);
void SpellDeckEffectAdd(void* unit, const char* ability_id, int count);
void RestoreVanillaUses(void* unit, const char* target_id, int amount);
void KeepTempInjuryEffect(void* unit, const char* text, int amount);
void OurStatusLossPercent(void* unit, const char* status, int percent);
bool DestroyCatItemSlot(void* cat, const char* slot_kind, const void* ability_gon);
void ArmPassiveTimeoutPass(void* unit);
void SwapUnitsDirect(void* a, void* b);
void TransformKeepHealthDirect(void* unit, const char* target_id);
void ForceFaceDirect(void* unit, void* source, const char* mode);

enum OpenEffectTarget : unsigned char {
    kEffSelf = 0,
    kEffOther = 1,
};

struct OpenEffectItem {
    char name[kIdBufSize];
    char value[64];
    OpenEffectTarget target;
};

constexpr int kMaxOpenEffects = 12;
struct OpenEffectList {
    OpenEffectItem items[kMaxOpenEffects];
    int count;
};

bool TriggerTierMatches(int rule_tier, int live_level) {
    if (rule_tier == 0) return true;
    return rule_tier == 1 ? (live_level == 1) : (live_level >= 2);
}

bool OpenKeyInList(const char* key, const char* const* list, int count) {
    if (TextEquals(key, "tier") || TextEquals(key, "min_level")) return true;
    for (int i = 0; i < count; ++i) {
        if (TextEquals(key, list[i])) return true;
    }
    return false;
}

void PushOpenEffectItem(OpenEffectList* out, const char* name, const char* val, OpenEffectTarget target) {
    if (!out || out->count >= kMaxOpenEffects || !name || !name[0]) return;
    OpenEffectItem& it = out->items[out->count++];
    it = {};
    CopyRuleText(it.name, sizeof(it.name), name);
    CopyRuleText(it.value, sizeof(it.value), val ? val : "1");
    it.target = target;
}

void ParseOpenEffectSubBlock(const char* block, OpenEffectTarget target, OpenEffectList* out) {
    if (!block || !block[0] || !out) return;
    const char* p = block;
    while (*p && out->count < kMaxOpenEffects) {
        const char* start = p;
        while (*p && *p != '+') ++p;
        const char* end = p;
        if (*p == '+') ++p;
        const char* colon = start;
        while (colon < end && *colon != ':') ++colon;
        if (colon == start || colon >= end) continue;
        char k[kIdBufSize] = {};
        char v[64] = {};
        CopyRuleToken(k, sizeof(k), start, static_cast<SIZE_T>(colon - start));
        CopyRuleToken(v, sizeof(v), colon + 1, static_cast<SIZE_T>(end - (colon + 1)));
        PushOpenEffectItem(out, k, v, target);
    }
}

void ParseOpenEffects(const char* args, const char* const* reserved, int reserved_count, OpenEffectList* out) {
    if (!out) return;
    out->count = 0;
    if (!args || !args[0]) return;
    const char* p = args;
    while (*p && out->count < kMaxOpenEffects) {
        while (*p == ' ') ++p;
        if (!*p) break;
        const char* start = p;
        while (*p && *p != ' ') ++p;
        const char* end = p;
        const char* eq = start;
        while (eq < end && *eq != '=') ++eq;
        if (eq == start || eq >= end) continue;
        char key[kIdBufSize] = {};
        char val[160] = {};
        CopyRuleToken(key, sizeof(key), start, static_cast<SIZE_T>(eq - start));
        CopyRuleToken(val, sizeof(val), eq + 1, static_cast<SIZE_T>(end - (eq + 1)));
        if (OpenKeyInList(key, reserved, reserved_count)) continue;
        if (TextEquals(key, "OnTarget") || TextEquals(key, "OnVictim") ||
            TextEquals(key, "OnAttacker") || TextEquals(key, "OnCaster") ||
            TextEquals(key, "OnSource")) {
            ParseOpenEffectSubBlock(val, kEffOther, out);
        } else if (TextEquals(key, "OnSelf")) {
            ParseOpenEffectSubBlock(val, kEffSelf, out);
        } else {
            PushOpenEffectItem(out, key, val, kEffSelf);
        }
    }
}

struct OpenEffectContext {
    void* self;
    void* other;
    int tier;
    int self_health_cost;
    int victim_max_hp;
    bool* prevent_death;
    int* keep_health;
    int* restore_hp_percent;
    char* sacrifice_ally_tag;
    SIZE_T sacrifice_tag_cap;
    bool* swap_with_sacrifice;
};

void ParseColonPair(const char* text, char* left, SIZE_T left_cap, char* right, SIZE_T right_cap) {
    if (left && left_cap) left[0] = 0;
    if (right && right_cap) right[0] = 0;
    if (!text || !text[0]) return;
    const char* colon = text;
    while (*colon && *colon != ':') ++colon;
    if (*colon == ':') {
        CopyRuleToken(left, left_cap, text, static_cast<SIZE_T>(colon - text));
        CopyRuleText(right, right_cap, colon + 1);
    } else {
        CopyRuleText(left, left_cap, text);
    }
}

void RunOpenEffects(const OpenEffectList& list, const OpenEffectContext& ctx) {
    if (!ctx.self || list.count <= 0) return;
    const int tier = ctx.tier >= 2 ? 2 : 1;
    for (int i = 0; i < list.count; ++i) {
        const OpenEffectItem& it = list.items[i];
        void* dest = (it.target == kEffOther) ? ctx.other : ctx.self;
        if (!dest) continue;

        if (TextEquals(it.name, "PreventDeath")) {
            if (ctx.prevent_death) *ctx.prevent_death = !TextEquals(it.value, "false") && !TextEquals(it.value, "0");
            continue;
        }
        if (TextEquals(it.name, "KeepHealth")) {
            if (ctx.keep_health) *ctx.keep_health = EvalPassiveFormula(it.value, ctx.self, 1, tier);
            continue;
        }
        if (TextEquals(it.name, "RestoreHealthPercent")) {
            if (ctx.restore_hp_percent) *ctx.restore_hp_percent = EvalPassiveFormula(it.value, ctx.self, 0, tier);
            continue;
        }
        if (TextEquals(it.name, "SacrificeAllyTag")) {
            if (ctx.sacrifice_ally_tag && ctx.sacrifice_tag_cap) {
                CopyRuleText(ctx.sacrifice_ally_tag, ctx.sacrifice_tag_cap, it.value);
            }
            continue;
        }
        if (TextEquals(it.name, "SwapWithSacrifice")) {
            if (ctx.swap_with_sacrifice) *ctx.swap_with_sacrifice = !TextEquals(it.value, "false") && !TextEquals(it.value, "0");
            continue;
        }

        if (TextEquals(it.name, "ForceUseAbility")) {
            QueueReactionCast(dest, (it.target == kEffOther) ? dest : (ctx.other ? ctx.other : dest), it.value);
            continue;
        }
        if (TextEquals(it.name, "ShowText")) {
            DispatchStringEffect(dest, "ShowText", it.value);
            continue;
        }
        if (TextEquals(it.name, "PlaySound")) {
            if (!ScratchpostContent() || g_setting_sounds) {
                const bool prev = g_setting_sounds;
                g_setting_sounds = true;
                PlayModSound(it.value);
                g_setting_sounds = prev;
            }
            continue;
        }
        if (TextEquals(it.name, "EndTurn")) {
            if (!TextEquals(it.value, "false") && !TextEquals(it.value, "0")) {
                ArmPassiveTimeoutPass(dest);
            }
            continue;
        }
        if (TextEquals(it.name, "PayHealth")) {
            const int amt = EvalPassiveFormula(it.value, ctx.self, 1, tier);
            if (amt > 0) PayHealthDirect(dest, amt);
            continue;
        }
        if (TextEquals(it.name, "RefillStatus")) {
            char st_name[kIdBufSize] = {};
            char max_expr[64] = {};
            ParseColonPair(it.value, st_name, sizeof(st_name), max_expr, sizeof(max_expr));
            const int cap = max_expr[0] ? EvalPassiveFormula(max_expr, ctx.self, 1, tier) : 1;
            if (st_name[0] && cap > 0) RefillStatusDirect(dest, st_name, cap);
            continue;
        }
        if (TextEquals(it.name, "BlockDamage")) {
            const int mode = TextEquals(it.value, "round") ? 2 : (TextEquals(it.value, "none") || TextEquals(it.value, "0") ? 0 : 1);
            if (mode > 0) BlockUnitDamageUntil(dest, mode);
            continue;
        }
        if (TextEquals(it.name, "FleeMove")) {
            FleeUnitWithAbility(dest, ctx.other, it.value);
            continue;
        }
        if (TextEquals(it.name, "DropCarried")) {
            if (!TextEquals(it.value, "false") && !TextEquals(it.value, "0")) DropCarriedDirect(dest);
            continue;
        }
        if (TextEquals(it.name, "HealSelfCostPercent")) {
            const int pct = EvalPassiveFormula(it.value, ctx.self, 50, tier);
            if (pct > 0 && ctx.self_health_cost > 0) {
                const int heal = (ctx.self_health_cost * pct) / 100;
                if (heal > 0) DispatchVanillaEffect(dest, "HealthGain", heal, ctx.self);
            }
            continue;
        }
        if (TextEquals(it.name, "HealVictimMaxHpPercent")) {
            const int pct = EvalPassiveFormula(it.value, ctx.self, 0, tier);
            if (pct > 0 && ctx.victim_max_hp > 0) {
                int heal = (ctx.victim_max_hp * pct + 99) / 100;
                if (heal < 1) heal = 1;
                DispatchVanillaEffect(dest, "HealthGain", heal, ctx.self);
            }
            continue;
        }
        if (TextEquals(it.name, "DrawSpell")) {
            SpellDeckEffectDraw(dest, EvalPassiveFormula(it.value, ctx.self, 1, tier));
            continue;
        }
        if (TextEquals(it.name, "DiscardSpell")) {
            int n = 0;
            if (PassiveIsPlainInt(it.value, &n)) SpellDeckEffectDiscard(dest, "", n);
            else SpellDeckEffectDiscard(dest, it.value, 1);
            continue;
        }
        if (TextEquals(it.name, "AddSpellToDeck")) {
            SpellDeckEffectAdd(dest, it.value, 1);
            continue;
        }
        if (TextEquals(it.name, "RestoreUses")) {
            int n = 0;
            if (PassiveIsPlainInt(it.value, &n)) RestoreVanillaUses(dest, "*", n);
            else RestoreVanillaUses(dest, it.value, 1);
            continue;
        }
        if (TextEquals(it.name, "KeepTempInjury")) {
            int n = 0;
            if (PassiveIsPlainInt(it.value, &n)) KeepTempInjuryEffect(dest, "", n);
            else KeepTempInjuryEffect(dest, it.value, 1);
            continue;
        }
        if (TextEquals(it.name, "DestroyItem")) {
            DestroyCatItemSlot(dest, it.value[0] ? it.value : "any", nullptr);
            continue;
        }
        if (TextEquals(it.name, "RemoveStatusPercent")) {
            char st_name[kIdBufSize] = {};
            char pct_expr[64] = {};
            ParseColonPair(it.value, st_name, sizeof(st_name), pct_expr, sizeof(pct_expr));
            const int pct = pct_expr[0] ? EvalPassiveFormula(pct_expr, ctx.self, 50, tier) : 50;
            if (st_name[0] && pct > 0) OurStatusLossPercent(dest, st_name, pct);
            continue;
        }
        if (TextEquals(it.name, "SwapPositions")) {
            if (ctx.self && ctx.other && ctx.self != ctx.other) SwapUnitsDirect(ctx.self, ctx.other);
            continue;
        }
        if (TextEquals(it.name, "TransformKeepHealth")) {
            TransformKeepHealthDirect(dest, it.value);
            continue;
        }
        if (TextEquals(it.name, "ForceFace")) {
            ForceFaceDirect(dest, ctx.self, it.value);
            continue;
        }

        const int amt = EvalPassiveFormula(it.value, ctx.self, 1, tier);
        if (amt > 0) {
            DispatchStatusThroughChain(dest, it.name, amt, ctx.self);
        } else if (amt < 0) {
            const int have = ReadUnitStatusStacksAny(dest, it.name);
            const int take = (-amt < have) ? -amt : have;
            if (take > 0 && DispatchVanillaEffect(dest, it.name, -take, ctx.self)) {
                TrackStatusEffect(dest, it.name, -take);
            }
        }
    }
}
