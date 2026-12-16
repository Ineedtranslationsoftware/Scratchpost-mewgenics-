constexpr int kMaxAnimVariantRules = 4;
constexpr int kMaxAnimVariantKeys = 12;
constexpr int kMaxAnimVariantUnits = 16;
constexpr int kAnimVariantNameSize = 24;

struct AnimVariantRule {
    char tag[kIdBufSize];
    char from[kMaxAnimVariantKeys][kAnimVariantNameSize];
    char base[kMaxAnimVariantKeys][kAnimVariantNameSize];
    int key_count;
    int count;
};
AnimVariantRule g_anim_variant_rules[kMaxAnimVariantRules] = {};
int g_anim_variant_rule_count = 0;

struct AnimVariantUnit {
    void* unit;
    std::uint64_t generation;
    void* battle;
    int rule;
};
AnimVariantUnit g_anim_variant_units[kMaxAnimVariantUnits] = {};
int g_anim_variant_next = 0;
void* g_anim_variant_battle = nullptr;
std::uint64_t g_anim_variant_random = 0;
volatile LONG g_anim_variant_logs = 0;

void BuildAnimVariantRules() {
    g_anim_variant_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_anim_variant_rule_count < kMaxAnimVariantRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "anim_variants") || !rule.passive[0]) {
            continue;
        }
        AnimVariantRule& r = g_anim_variant_rules[g_anim_variant_rule_count];
        r = {};
        char keys[512] = {};
        r.count = RuleArgInt(rule.args, "count", 0);
        if (!GetRuleArg(rule.args, "keys", keys, sizeof(keys)) || !keys[0] || r.count < 2 || r.count > 9) {
            Log(kOwner, "anim_variants: a rule needs keys= and count=2..9; skipped");
            continue;
        }
        CopyRuleText(r.tag, kIdBufSize, rule.passive);
        for (const char* c = keys; *c && r.key_count < kMaxAnimVariantKeys;) {
            const char* name = c;
            const char* colon = nullptr;
            while (*c && *c != ',') {
                if (*c == ':' && !colon) {
                    colon = c;
                }
                ++c;
            }
            const char* end = c;
            if (*c) {
                ++c;
            }
            const char* from_end = colon ? colon : end;
            const char* base = colon ? colon + 1 : name;
            if (from_end > name && end > base) {
                CopyRuleToken(r.from[r.key_count], kAnimVariantNameSize, name, static_cast<SIZE_T>(from_end - name));
                CopyRuleToken(r.base[r.key_count], kAnimVariantNameSize - 2, base, static_cast<SIZE_T>(end - base));
                ++r.key_count;
            }
        }
        if (r.key_count > 0) {
            ++g_anim_variant_rule_count;
        }
    }
    if (g_anim_variant_rule_count > 0) {
        char text[96];
        wsprintfA(text, "rules: %d anim_variants line(s)", g_anim_variant_rule_count);
        Log(kOwner, text);
    }
}

int AnimVariantRoll(int count) {
    if (!g_anim_variant_random) {
        LARGE_INTEGER counter = {};
        QueryPerformanceCounter(&counter);
        g_anim_variant_random = static_cast<std::uint64_t>(counter.QuadPart) ^
                                (static_cast<std::uint64_t>(GetTickCount64()) << 21) ^ 0x9E3779B97F4A7C15ull;
    }
    g_anim_variant_random ^= g_anim_variant_random << 13;
    g_anim_variant_random ^= g_anim_variant_random >> 7;
    g_anim_variant_random ^= g_anim_variant_random << 17;
    return static_cast<int>((g_anim_variant_random >> 11) % static_cast<std::uint64_t>(count));
}

void AnimVariantsPick(void* unit, const AnimVariantRule& rule) {
    for (int k = 0; k < rule.key_count; ++k) {
        const int v = AnimVariantRoll(rule.count);
        char to[kAnimVariantNameSize];
        if (v == 0) {
            lstrcpynA(to, rule.base[k], sizeof(to));
        } else {
            wsprintfA(to, "%s%d", rule.base[k], v + 1);
        }
        AliasAnimation(unit, rule.from[k], to);
    }
}

void AnimVariantRemember(void* unit) {
    std::uint64_t generation = 0;
    if (!unit || !ReadCharacterGeneration(unit, &generation)) {
        return;
    }
    for (const AnimVariantUnit& u : g_anim_variant_units) {
        if (u.unit == unit && u.generation == generation) {
            return;
        }
    }
    int rule = -1;
    for (int i = 0; i < g_anim_variant_rule_count && rule < 0; ++i) {
        if (UnitHasRingTag(unit, g_anim_variant_rules[i].tag)) {
            rule = i;
        }
    }
    if (rule < 0) {
        return;
    }
    AnimVariantUnit& u = g_anim_variant_units[g_anim_variant_next];
    g_anim_variant_next = (g_anim_variant_next + 1) % kMaxAnimVariantUnits;
    u.unit = unit;
    u.generation = generation;
    u.battle = ReadBattleKey(unit);
    u.rule = rule;
    if (g_log && InterlockedIncrement(&g_anim_variant_logs) <= 12) {
        char text[160];
        wsprintfA(text, "anim_variants: a %s unit picks from %d versions of %d animations",
                  g_anim_variant_rules[rule].tag, g_anim_variant_rules[rule].count,
                  g_anim_variant_rules[rule].key_count);
        Log(kOwner, text);
    }
}

void AnimVariantsOnTrigger(void* caster) {
    if (g_anim_variant_rule_count == 0 || !g_anim_alias || !caster) {
        return;
    }
    AnimVariantRemember(caster);
    void* battle = ReadBattleKey(caster);
    for (AnimVariantUnit& u : g_anim_variant_units) {
        if (!u.unit) {
            continue;
        }
        if (u.battle != battle || !CharacterGenerationIs(u.unit, u.generation) || UnitIsDead(u.unit)) {
            u = {};
            continue;
        }
        AnimVariantsPick(u.unit, g_anim_variant_rules[u.rule]);
    }
}

void AnimVariantsTurnBegin(void* character) {
    if (g_anim_variant_rule_count == 0 || !g_anim_alias || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (battle && battle != g_anim_variant_battle) {
        g_anim_variant_battle = battle;
        for (AnimVariantUnit& u : g_anim_variant_units) {
            u = {};
        }
        void* units[192];
        const int n = CollectBoardUnits(character, units, 192);
        for (int i = 0; i < n; ++i) {
            if (units[i] && !UnitIsDead(units[i])) {
                AnimVariantRemember(units[i]);
            }
        }
    }
    AnimVariantsOnTrigger(character);
}
