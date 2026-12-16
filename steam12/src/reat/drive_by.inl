namespace REAT { namespace Pocket {
inline int ReadMoveDamage(void* ability, const void* gon) {
    int damage = 1;
    if (gon && GonHasField(gon, "drive_by_damage")) {
        if (!ReadGonSignedInt(gon, "drive_by_damage", 0, 999, &damage)) damage = 1;
        if (AbilityValueReady()) {
            damage = static_cast<int>(g_ability_value(ability, GonFieldNode(gon, "drive_by_damage"),
                                                      static_cast<unsigned int>(damage), false));
        }
    }
    return damage;
}
}}
