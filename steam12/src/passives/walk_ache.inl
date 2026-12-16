constexpr int kMaxWalkAcheRules = 4;
constexpr int kMaxWalkAcheUnits = 32;

struct WalkAcheRule {
    char passive[kIdBufSize];
    int base;
    int per;
};
struct WalkAcheCount {
    void* unit;
    std::uint64_t generation;
    void* battle;
    int steps;
};
WalkAcheRule g_walk_ache_rules[kMaxWalkAcheRules] = {};
int g_walk_ache_rule_count = 0;
WalkAcheCount g_walk_ache_counts[kMaxWalkAcheUnits] = {};
int g_walk_ache_next = 0;
volatile LONG g_logged_walk_ache_step = 0;
volatile LONG g_logged_walk_ache_hit = 0;

void BuildWalkAcheRules() {
    g_walk_ache_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_walk_ache_rule_count < kMaxWalkAcheRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "walk_ache") || !rule.passive[0]) {
            continue;
        }
        WalkAcheRule& r = g_walk_ache_rules[g_walk_ache_rule_count++];
        r = {};
        CopyRuleText(r.passive, kIdBufSize, rule.passive);
        r.base = RuleArgInt(rule.args, "base", 1);
        r.per = RuleArgInt(rule.args, "per", 5);
    }
}

const WalkAcheRule* WalkAcheRuleOf(void* unit) {
    for (int i = 0; unit && i < g_walk_ache_rule_count; ++i) {
        if (CharacterHasPassive(unit, g_walk_ache_rules[i].passive, nullptr)) {
            return &g_walk_ache_rules[i];
        }
    }
    return nullptr;
}

WalkAcheCount* WalkAcheFind(void* unit, bool create) {
    void* battle = ReadBattleKey(unit);
    std::uint64_t generation = 0;
    ReadCharacterGeneration(unit, &generation);
    WalkAcheCount* spare = nullptr;
    for (WalkAcheCount& c : g_walk_ache_counts) {
        if (c.unit == unit && c.generation == generation && c.battle == battle) {
            return &c;
        }
        if (!spare && (!c.unit || c.battle != battle)) {
            spare = &c;
        }
    }
    if (!create) {
        return nullptr;
    }
    if (!spare) {
        spare = &g_walk_ache_counts[g_walk_ache_next++ % kMaxWalkAcheUnits];
    }
    *spare = {unit, generation, battle, 0};
    return spare;
}

bool WalkAcheWatch(void* step) {
    if (g_walk_ache_rule_count == 0 || !step) {
        return false;
    }
    const char* bytes = static_cast<const char*>(step);
    return IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) &&
           *reinterpret_cast<const int*>(bytes) == kAnimTypeMove && bytes[kAnimNoMoveOffset] == 0 &&
           bytes[kAnimDoneOffset] == 0;
}

void WalkAcheAfterStep(void* step) {
    const char* bytes = static_cast<const char*>(step);
    if (!IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) || bytes[kAnimDoneOffset] == 0) {
        return;
    }
    void* unit = *reinterpret_cast<void* const*>(bytes + kAnimCharacterOffset);
    if (!unit || !FollowUpCharacterAlive(unit) || !WalkAcheRuleOf(unit)) {
        return;
    }
    WalkAcheCount* count = WalkAcheFind(unit, true);
    if (count) {
        ++count->steps;
        LogOnce(&g_logged_walk_ache_step, kOwner, "walk_ache: an owner's walked tile was counted");
    }
}

void WalkAcheTurnEnd(void* character) {
    if (g_walk_ache_rule_count == 0 || !character || !BurnKeepRealUnit(character) ||
        !FollowUpCharacterAlive(character) || !g_original_receive_damage) {
        return;
    }
    const WalkAcheRule* rule = WalkAcheRuleOf(character);
    if (!rule) {
        return;
    }
    const WalkAcheCount* count = WalkAcheFind(character, false);
    const int steps = count ? count->steps : 0;
    const int amount = rule->base + (rule->per > 0 ? steps / rule->per : 0);
    void* object = amount > 0 ? FindCharacterTacticsObject(character) : nullptr;
    if (!object) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryZeroBytes(instance, kDamageInstanceBytes);
    *reinterpret_cast<void**>(instance) = object;
    *reinterpret_cast<void**>(instance + 0x10) = character;
    *reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset) = 5;
    *reinterpret_cast<int*>(instance + kDamageInstanceAmountOffset) = amount;
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    instance[kDamageInstanceNonLethalOffset] =
        static_cast<unsigned char>(instance[kDamageInstanceNonLethalOffset] | 2);
    instance[0x5C] = static_cast<unsigned char>(instance[0x5C] & ~0x20);
    GatedReceiveDamage(character, instance);
    LogOnce(&g_logged_walk_ache_hit, kOwner, "walk_ache: an owner took its turn end hit");
}
