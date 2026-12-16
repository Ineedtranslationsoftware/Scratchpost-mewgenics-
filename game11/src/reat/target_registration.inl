namespace REAT { namespace Targeting {
inline void Register(const void* ability, const void* gon) {
    int distance = 0;
    int enemy_distance = 0;
    int front_cone_distance = 0;
    int front_cone_source_distance = 0;
    ReadNamedRestrictionDistance(gon, kCustomRestrictionName, &distance);
    ReadNamedRestrictionDistance(gon, kEnemyDistanceRestrictionName, &enemy_distance);
    ReadNamedRestrictionDistance(gon, kFrontConeRestrictionName,
                                 &front_cone_distance);
    ReadNamedRestrictionDistance(gon, kFrontConeSourceRestrictionName,
                                 &front_cone_source_distance);
    const void* target = GetGonFieldValue(gon, "target");
    if (GonNodeType(target) == 3) {
        auto apply = [target](const char* key, int& result) {
            if (GonNodeType(GonFieldNode(target, key)) == 0) return;
            result = 0;
            ReadNamedRestrictionDistance(target, key, &result);
        };
        apply(kCustomRestrictionName, distance);
        apply(kEnemyDistanceRestrictionName, enemy_distance);
        apply(kFrontConeRestrictionName, front_cone_distance);
        apply(kFrontConeSourceRestrictionName, front_cone_source_distance);
    }
    if (enemy_distance > 0) distance = enemy_distance;
    const bool requires_grappled = GonValueIsTrue(
        GetGonFieldValue(target, kGrappledTargetFieldName));
    RegisterCustomRestriction(ability, distance, enemy_distance > 0, front_cone_distance,
                              front_cone_source_distance, requires_grappled);
}
}}
