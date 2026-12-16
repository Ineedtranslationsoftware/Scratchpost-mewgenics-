constexpr const char* kGroundTrajectoryFieldName = "ground_trajectory";

struct GroundTrajectoryAbilityEntry {
    const void* ability;
};
GroundTrajectoryAbilityEntry g_ground_trajectory_abilities[8] = {};
volatile LONG g_ground_trajectory_ability_count = 0;

bool IsGroundTrajectoryAbility(const void* ability) {
    if (!ability) {
        return false;
    }
    const LONG count = InterlockedCompareExchange(
        &g_ground_trajectory_ability_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_ground_trajectory_abilities[i].ability == AbilityDefinitionKey(ability)) {
            return true;
        }
    }
    return false;
}

void RegisterGroundTrajectoryAbility(const void* ability) {
    if (!ability || !g_gon_get_field || !g_string_assign ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    int enabled = 0;
    if (!gon || !ReadNamedRestrictionDistance(gon, kGroundTrajectoryFieldName,
                                               &enabled) || enabled == 0) {
        return;
    }
    const LONG count = InterlockedCompareExchange(
        &g_ground_trajectory_ability_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_ground_trajectory_abilities[i].ability == AbilityDefinitionKey(ability)) {
            return;
        }
    }
    if (count < static_cast<LONG>(sizeof(g_ground_trajectory_abilities) /
                                  sizeof(g_ground_trajectory_abilities[0]))) {
        g_ground_trajectory_abilities[count].ability = AbilityDefinitionKey(ability);
        InterlockedExchange(&g_ground_trajectory_ability_count, count + 1);
    }
}
