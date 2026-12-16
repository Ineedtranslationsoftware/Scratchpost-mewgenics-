int g_self_damage_scale_count = 0;
volatile LONG g_logged_self_damage_scale = 0;

void BuildSelfHitRules() {
    g_self_damage_scale_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "self_damage_scale")) {
            ++g_self_damage_scale_count;
        }
    }
}

constexpr SIZE_T kDamageInstanceSourceTextOffset = 0x78;
constexpr SIZE_T kDamageInstanceNonLethalOffset = 0x5B;
constexpr SIZE_T kDamageInstanceSourcePieceOffset = 0x28;

bool BurnKeepRealUnit(void* unit) {
    const unsigned char* preview = static_cast<const unsigned char*>(unit) + 0x4C2;
    return IsReadableAddress(preview, 1) && *preview == 0;
}

const void* SelfDamageScaleFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (!victim || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const unsigned char* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (amount <= 0 || (type != 1 && type != 2 && type != 4)) {
        return damage_instance;
    }
    void* attacker_object = *reinterpret_cast<void* const*>(damage_instance);
    if (!attacker_object || attacker_object != FindCharacterTacticsObject(victim)) {
        return damage_instance;
    }
    REAT::PassivePercents owned;
    owned.collect(victim, "self_damage_scale");
    int percent = owned.minimum;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        int level = 1;
        if (TextEquals(g_gimmick_rules[i].type, "self_damage_scale") &&
            CharacterHasPassive(victim, g_gimmick_rules[i].passive, &level)) {
            if (owned.has(g_gimmick_rules[i].passive)) continue;
            const int percent1 = RuleArgInt(g_gimmick_rules[i].args, "percent1", 100);
            const int rule_percent =
                level >= 2 ? RuleArgInt(g_gimmick_rules[i].args, "percent2", percent1) : percent1;
            if (rule_percent < percent) {
                percent = rule_percent;
            }
        }
    }
    if (percent >= 100 || percent < 0) {
        return damage_instance;
    }
    int scaled = static_cast<int>((static_cast<long long>(amount) * percent + 99) / 100);
    if (scaled < 1) {
        scaled = 1;
    }
    if (scaled == amount) {
        return damage_instance;
    }
    if (buffer != damage_instance) {
        MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    }
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = scaled;
    LogOnce(&g_logged_self_damage_scale, kOwner, "self_damage_scale: a self hit was cut");
    return buffer;
}
