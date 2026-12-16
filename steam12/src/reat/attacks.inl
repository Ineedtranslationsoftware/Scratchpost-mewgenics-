#include "attack_rules.h"
#include "attack_fields.h"
namespace REAT { namespace Attacks {
inline void ReadGon(const void* gon, AbilityKeywordInfo& info) {
    info.ricochet = HasField(gon, "target", "max_ricochets", "ricochet");
    info.shotgun = HasField(gon, "target", "shotgun_pellets", "buckshot", "shotgun");
    info.spiral_throw = false;
    info.curve_curl = kCurveSpiral;
    if (HasField(gon, "target", "curve_shot", nullptr)) {
        info.spiral_throw = true;
        if (!ReadFieldInt(gon, "target", "curve_shot", nullptr, 0, kCurveSpiral, &info.curve_curl)) {
            info.curve_curl = kCurveSpiral;
        }
    } else {
        info.spiral_throw = ReadFieldBool(gon, "target", "spiral_throw", nullptr, false);
    }
    if (HasField(gon, "target", "curve_steps", nullptr)) {
        info.spiral_throw = true;
    }
    if (!ReadFieldInt(gon, "target", "curve_twin", "twin_shot", 1, 200, &info.twin_shot)) {
        info.twin_shot = 0;
    }
    if (!ReadGonSignedInt(gon, "split_shot", 1, 100, &info.split_shot)) {
        info.split_shot = 0;
    }
    if (!ReadGonSignedInt(gon, FieldName(gon, "split_shot_max_range", "split_shot_range"), 1, 20, &info.split_shot_range)) {
        info.split_shot_range = 3;
    }
    if (!ReadGonSignedInt(gon, "edge_damage", 1, 100, &info.edge_damage)) {
        info.edge_damage = 0;
    }
}
}}
