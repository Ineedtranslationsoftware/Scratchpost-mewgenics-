#include "attack_fields.h"
namespace REAT { namespace Attacks {
inline void ReadRicochet(const void* gon, RicochetConfig& config) {
    int value = 0;
    if (ReadFieldInt(gon, "target", "max_ricochets", "ricochet", 0, kRicochetMaxBounces, &value)) {
        config.bounces = value;
    }
    if (ReadFieldInt(gon, "target", "ricochet_angle_step", nullptr, 0, 90, &value) &&
        REAT::Attacks::ValidStep(value)) {
        config.angle_step = value;
    }
    config.edges = ReadFieldBool(gon, "target", "ricochet_edges", nullptr, true);
    config.objects = ReadFieldBool(gon, "target", "ricochet_objects", nullptr, true);
    if (ReadFieldInt(gon, "damage_instance", "ricochet_damage_change", nullptr, -50, 50, &value)) {
        config.damage_change = value;
    }
    config.stop_on_hit = ReadFieldBool(gon, "target", "ricochet_stop_on_hit", nullptr, false);
    if (ReadFieldInt(gon, "target", "ricochet_max_length", "ricochet_length", 0, 200, &value)) {
        config.length_base = value;
    }
    if (ReadFieldInt(gon, "target", "ricochet_length_per", nullptr, 0, 100, &value)) {
        config.length_per = value;
    }
    char length_status[kIdBufSize] = {};
    if (ReadFieldText(gon, "target", "ricochet_length_status", nullptr, length_status,
                      sizeof(length_status)) &&
        length_status[0] && length_status[63] == 0 &&
        StringLength(length_status) < sizeof(config.length_status)) {
        CopyRuleText(config.length_status, sizeof(config.length_status),
                     length_status);
    }
}
}}
