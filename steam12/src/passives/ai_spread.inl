bool UnitHasRingTag(void* character, const char* tag);

constexpr int kMaxAiSpreadRules = 4;
constexpr int kMaxAiSpreadOwners = 8;
constexpr int kMaxAiSpreadVictims = 16;

struct AiSpreadRule {
    char tag[kIdBufSize];
    int spread;
};
AiSpreadRule g_ai_spread_rules[kMaxAiSpreadRules] = {};
int g_ai_spread_rule_count = 0;

struct AiSpreadOwner {
    void* unit;
    void* battle;
    int rule;
    void* victim[kMaxAiSpreadVictims];
    int hits[kMaxAiSpreadVictims];
};
AiSpreadOwner g_ai_spread_owners[kMaxAiSpreadOwners] = {};
int g_ai_spread_owner_next = 0;
void* g_ai_spread_last_unit = nullptr;
void* g_ai_spread_last_battle = nullptr;
AiSpreadOwner* g_ai_spread_last_owner = nullptr;
volatile LONG g_logged_ai_spread = 0;

void SetupAiSpread() {
    g_ai_spread_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_ai_spread_rule_count < kMaxAiSpreadRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "ai_spread") || !rule.passive[0]) {
            continue;
        }
        AiSpreadRule out = {};
        lstrcpynA(out.tag, rule.passive, sizeof(out.tag));
        out.spread = RuleArgInt(rule.args, "spread", 30);
        out.spread = out.spread < 0 ? 0 : (out.spread > 100 ? 100 : out.spread);
        g_ai_spread_rules[g_ai_spread_rule_count++] = out;
    }
}

AiSpreadOwner* AiSpreadOwnerOf(void* unit) {
    if (g_ai_spread_rule_count == 0 || !unit) {
        return nullptr;
    }
    void* battle = ReadBattleKey(unit);
    if (unit == g_ai_spread_last_unit && battle == g_ai_spread_last_battle) {
        return g_ai_spread_last_owner;
    }
    AiSpreadOwner* found = nullptr;
    for (AiSpreadOwner& owner : g_ai_spread_owners) {
        if (owner.unit == unit && owner.battle == battle) {
            found = &owner;
            break;
        }
    }
    if (!found) {
        int rule = -1;
        for (int r = 0; r < g_ai_spread_rule_count && rule < 0; ++r) {
            if (UnitHasRingTag(unit, g_ai_spread_rules[r].tag)) {
                rule = r;
            }
        }
        if (rule >= 0) {
            found = &g_ai_spread_owners[g_ai_spread_owner_next];
            g_ai_spread_owner_next = (g_ai_spread_owner_next + 1) % kMaxAiSpreadOwners;
            *found = {};
            found->unit = unit;
            found->battle = battle;
            found->rule = rule;
        }
    }
    g_ai_spread_last_unit = unit;
    g_ai_spread_last_battle = battle;
    g_ai_spread_last_owner = found;
    return found;
}

void AiSpreadNoteDamage(void* victim, const void* damage_instance) {
    if (g_ai_spread_rule_count == 0 || !victim || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return;
    }
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (amount <= 0 || (type != 1 && type != 2 && type != 4 && type != 11 && type != 12)) {
        return;
    }
    void* source = DukeDamageSource(damage_instance);
    AiSpreadOwner* owner = source && source != victim ? AiSpreadOwnerOf(source) : nullptr;
    if (!owner) {
        return;
    }
    int free_slot = -1;
    for (int i = 0; i < kMaxAiSpreadVictims; ++i) {
        if (owner->victim[i] == victim) {
            ++owner->hits[i];
            return;
        }
        if (!owner->victim[i] && free_slot < 0) {
            free_slot = i;
        }
    }
    if (free_slot >= 0) {
        owner->victim[free_slot] = victim;
        owner->hits[free_slot] = 1;
    }
}

double AiSpreadScoreAdjust(void* decider, void* touched, int hits, double score) {
    if (g_ai_spread_rule_count == 0 || !decider || !touched || touched == decider || score <= 0.0) {
        return score;
    }
    AiSpreadOwner* owner = AiSpreadOwnerOf(decider);
    if (!owner) {
        return score;
    }
    const double keep = g_ai_spread_rules[owner->rule].spread / 100.0;
    for (int i = 0; i < kMaxAiSpreadVictims; ++i) {
        if (owner->victim[i] != touched) {
            continue;
        }
        for (int n = 0; n < owner->hits[i] && n < 8; ++n) {
            score *= keep;
        }
        LogOnce(&g_logged_ai_spread, kOwner, "ai_spread: a unit it already hit was scored down");
        break;
    }
    return score;
}
