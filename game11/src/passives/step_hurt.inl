constexpr int kMaxStepHurtRules = 4;
constexpr int kAnimNoMoveOffset = 0x126;
constexpr int kAnimDoneOffset = 0x178;

struct StepHurtRule {
    char gate[kIdBufSize];
    char status[kIdBufSize];
    char marker[kIdBufSize];
    int damage;
    int chance;
};
StepHurtRule g_step_hurt_rules[kMaxStepHurtRules] = {};
int g_step_hurt_rule_count = 0;
volatile LONG g_logged_step_hurt = 0;
volatile LONG g_logged_step_hurt_off = 0;

void BuildStepHurtRules() {
    g_step_hurt_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_step_hurt_rule_count < kMaxStepHurtRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "step_hurt") || !rule.passive[0]) {
            continue;
        }
        StepHurtRule& r = g_step_hurt_rules[g_step_hurt_rule_count++];
        r = {};
        ReadWatchedStatus(rule, r.status, r.gate);
        GetRuleArg(rule.args, "marker", r.marker, kIdBufSize);
        r.damage = RuleArgInt(rule.args, "damage", 1);
        r.chance = RuleArgInt(rule.args, "chance", 10);
    }
}

bool StepHurtWatch(void* step) {
    if (g_step_hurt_rule_count == 0 || !step) {
        return false;
    }
    const char* bytes = static_cast<const char*>(step);
    return IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) &&
           *reinterpret_cast<const int*>(bytes) == kAnimTypeMove && bytes[kAnimNoMoveOffset] == 0 &&
           bytes[kAnimDoneOffset] == 0;
}

void StepHurtDamage(void* unit, int amount) {
    void* object = amount > 0 && g_original_receive_damage ? FindCharacterTacticsObject(unit) : nullptr;
    if (!object) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, kDamageInstanceBytes);
    *reinterpret_cast<void**>(instance) = object;
    *reinterpret_cast<void**>(instance + 0x10) = unit;
    *reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset) = 5;
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = amount;
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    instance[0x5C] = static_cast<unsigned char>(instance[0x5C] & ~0x20);
    GatedReceiveDamage(unit, instance);
}

void StepHurtTakeOff(void* unit, const StepHurtRule& r) {
    const void* gon = r.marker[0] ? AbilityDefinitionGon(r.marker) : nullptr;
    void* node = gon && GonHasField(gon, "step_hurt_status") ? GonFieldNode(gon, "step_hurt_status") : nullptr;
    RemoveStatusThroughChain(unit, node, r.status, unit);
}

void StepHurtAfterUpdate(void* step) {
    const char* bytes = static_cast<const char*>(step);
    if (!IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) || bytes[kAnimDoneOffset] == 0) {
        return;
    }
    void* unit = *reinterpret_cast<void* const*>(bytes + kAnimCharacterOffset);
    if (!unit || !FollowUpCharacterAlive(unit)) {
        return;
    }
    for (int i = 0; i < g_step_hurt_rule_count; ++i) {
        const StepHurtRule& r = g_step_hurt_rules[i];
        if (!WatchedStatusEnabled(unit, r.gate) || MarkStacks(unit, r.status) <= 0) {
            continue;
        }
        StepHurtDamage(unit, r.damage);
        LogOnce(&g_logged_step_hurt, kOwner, "step_hurt: a walking unit took its status's damage");
        if (r.chance > 0 && FollowUpCharacterAlive(unit) &&
            NextUnitReactionRandom() % 100 < static_cast<std::uint64_t>(r.chance)) {
            StepHurtTakeOff(unit, r);
            LogOnce(&g_logged_step_hurt_off, kOwner, "step_hurt: the status came off on a step");
        }
    }
}
