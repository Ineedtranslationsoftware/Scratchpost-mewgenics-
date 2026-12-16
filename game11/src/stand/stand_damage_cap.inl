const void* StandDamageCapFilter(void* unit, const void* damage_instance, unsigned char* buffer) {
    if (g_stand_overlay_rule_count <= 0 || !unit || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    if (amount <= 1 || !FindStandOverlay(unit)) {
        return damage_instance;
    }
    const int n = StandPowerSum(unit, "damage_root_cap");
    if (n <= 0) {
        return damage_instance;
    }
    int capped = static_cast<int>(std::floor(n * std::sqrt(static_cast<double>(amount))));
    if (capped >= amount) {
        return damage_instance;
    }
    if (capped < 1) capped = 1;
    MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = capped;
    return buffer;
}
