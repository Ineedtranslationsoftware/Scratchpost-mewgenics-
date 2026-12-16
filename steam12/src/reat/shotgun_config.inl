#include "attack_fields.h"
namespace REAT { namespace Attacks {
inline void ReadShotgun(const void* gon, ShotgunConfig& config) {
    int value = 0;
    if (ReadFieldInt(gon, "target", "shotgun_pellets", "buckshot", 1, kShotgunMaxPellets, &value, "shotgun")) {
        config.pellets = value;
    }
    if (ReadFieldInt(gon, "target", "shotgun_spread", "buckshot_spread", 0, 180, &value)) {
        config.spread = value;
    }
    if (ReadFieldInt(gon, "target", "shotgun_scatter", "buckshot_scatter", 0, 100, &value, "shotgun_random")) {
        config.randomness = value;
    }
}
}}
