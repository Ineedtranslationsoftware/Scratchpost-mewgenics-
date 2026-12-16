constexpr int kMaxElementSwapRules = 4;
constexpr int kMaxStatusToCastRules = 4;
constexpr int kMaxStatusToCastPending = 16;
constexpr int kAbilityDamageInstanceOffsets[] = {0x210, 0x360, 0x4B8};

struct ElementSwapRule {
    char passive[kIdBufSize];
    int tier;
    int from_bit;
    int to_bit;
};
ElementSwapRule g_element_swap_rules[kMaxElementSwapRules] = {};
int g_element_swap_rule_count = 0;

struct StatusToCastRule {
    char passive[kIdBufSize];
    int tier;
    char status[kIdBufSize];
    char cast[kIdBufSize];
};
StatusToCastRule g_status_to_cast_rules[kMaxStatusToCastRules] = {};
int g_status_to_cast_rule_count = 0;

struct StatusToCastPending {
    void* unit;
    void* battle;
    void* node;
};
StatusToCastPending g_status_to_cast_pending[kMaxStatusToCastPending] = {};
int g_status_to_cast_pending_next = 0;

volatile LONG g_logged_element_swap = 0;
volatile LONG g_logged_status_to_cast = 0;
volatile LONG g_logged_status_to_cast_missing = 0;

void BuildElementSwapRules() {
    g_element_swap_rule_count = 0;
    g_status_to_cast_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "element_swap") &&
            g_element_swap_rule_count < kMaxElementSwapRules) {
            ElementSwapRule& out = g_element_swap_rules[g_element_swap_rule_count];
            out = {};
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.tier = RuleArgInt(rule.args, "tier", 0);
            char text[32] = {};
            GetRuleArg(rule.args, "from", text, sizeof(text));
            out.from_bit = ElementBitFromText(text);
            text[0] = 0;
            GetRuleArg(rule.args, "to", text, sizeof(text));
            out.to_bit = ElementBitFromText(text);
            if (out.from_bit >= 0 && out.to_bit >= 0) {
                ++g_element_swap_rule_count;
            }
        } else if (TextEquals(rule.type, "status_to_cast") &&
                   g_status_to_cast_rule_count < kMaxStatusToCastRules) {
            StatusToCastRule& out = g_status_to_cast_rules[g_status_to_cast_rule_count];
            out = {};
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.tier = RuleArgInt(rule.args, "tier", 0);
            GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
            GetRuleArg(rule.args, "cast", out.cast, sizeof(out.cast));
            if (out.status[0] && out.cast[0]) {
                ++g_status_to_cast_rule_count;
            }
        }
    }
}

bool ElementSwapOwnerTierFits(void* unit, const char* passive, int tier) {
    int level = 0;
    return unit && CharacterHasPassive(unit, passive, &level) && (tier == 0 || level == tier);
}

void ElementSwapBeforeApply(void* ability) {
    if (g_element_swap_rule_count == 0 || !ability) {
        return;
    }
    void* caster = AbilityCaster(ability);
    if (!caster) {
        return;
    }
    for (int r = 0; r < g_element_swap_rule_count; ++r) {
        const ElementSwapRule& rule = g_element_swap_rules[r];
        if (!ElementSwapOwnerTierFits(caster, rule.passive, rule.tier)) {
            continue;
        }
        for (int offset : kAbilityDamageInstanceOffsets) {
            auto* bits = reinterpret_cast<std::uint32_t*>(static_cast<char*>(ability) + offset +
                                                          kDamageInstanceElementsOffset);
            if (!IsWritableAddress(bits, sizeof(std::uint32_t)) ||
                (*bits & (1u << rule.from_bit)) == 0) {
                continue;
            }
            *bits = (*bits & ~(1u << rule.from_bit)) | (1u << rule.to_bit);
            LogOnce(&g_logged_element_swap, kOwner, "element_swap: an owner's hit changed element");
        }
    }
}

void RunStatusToCast(std::uintptr_t payload) {
    StatusToCastPending& entry = g_status_to_cast_pending[payload % kMaxStatusToCastPending];
    void* unit = entry.unit;
    void* node = entry.node;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
        return;
    }
    DispatchEffectNode(unit, "ForceUseAbility", node);
}

bool StatusToCastIntercept(const char* status, void* target, int amount, void* source) {
    if (g_status_to_cast_rule_count == 0 || !status || !target || !source || target == source ||
        amount <= 0) {
        return false;
    }
    for (int r = 0; r < g_status_to_cast_rule_count; ++r) {
        const StatusToCastRule& rule = g_status_to_cast_rules[r];
        if (!TextEquals(status, rule.status) ||
            !ElementSwapOwnerTierFits(source, rule.passive, rule.tier)) {
            continue;
        }
        const void* gon = AbilityDefinitionGon(rule.cast);
        void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
        if (GonNodeType(node) == 0) {
            LogOnce(&g_logged_status_to_cast_missing, kOwner,
                    "status_to_cast: the cast ability is missing or has no self_force field");
            return false;
        }
        const int slot = g_status_to_cast_pending_next;
        g_status_to_cast_pending_next = (slot + 1) % kMaxStatusToCastPending;
        g_status_to_cast_pending[slot].unit = target;
        g_status_to_cast_pending[slot].battle = ReadBattleKey(target);
        g_status_to_cast_pending[slot].node = node;
        if (!QueueGameCallback(target, &RunStatusToCast, static_cast<std::uintptr_t>(slot))) {
            RunStatusToCast(static_cast<std::uintptr_t>(slot));
        }
        LogOnce(&g_logged_status_to_cast, kOwner, "status_to_cast: a status became a cast");
        return true;
    }
    return false;
}
