#include "care_rules.h"
namespace REAT { namespace Care {
inline void ReadKill(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, "heal_on_kill_per_max_health", 1, 1000, &info.kill_heal_per_max_health)) {
        info.kill_heal_per_max_health = 0;
    }
}

inline void ReadHit(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, FieldName(gon, "crit_requires_temp_injuries", "crit_at_temp_injuries"), 1, 100, &info.crit_at_temp_injuries)) {
        info.crit_at_temp_injuries = 0;
    }
    if (!ReadGonSignedInt(gon, "hit_disorder", 1, 8, &info.hit_disorder)) {
        info.hit_disorder = 0;
    }
    info.conduct = ReadGonBool(gon, "conduct", false);
    info.burst = ReadGonBool(gon, "burst", false);
    if (!ReadGonSignedInt(gon, "side_wound", 1, 4, &info.side_wound)) {
        info.side_wound = 0;
    }
    if (!ReadGonSignedInt(gon, "damage_per_injury", 1, 50, &info.damage_per_injury)) {
        info.damage_per_injury = 0;
    }
    if (!ReadGonSignedInt(gon, "cauterize", 1, 50, &info.cauterize)) {
        info.cauterize = 0;
    }
}

inline void ReadDemon(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonFieldString(gon, "demon_tag", info.demon_tag, sizeof(info.demon_tag))) {
        info.demon_tag[0] = 0;
    }
    if (!ReadGonSignedInt(gon, "demon_health", 1, 100000, &info.demon_health)) {
        info.demon_health = 0;
    }
    if (!ReadGonSignedInt(gon, "demon_per_levels", 1, 1000, &info.demon_per_levels)) {
        info.demon_per_levels = 0;
    }
}

inline void* CauterizeNode(const void* gon) {
    return gon ? GetGonFieldValue(gon, "cauterize_injury") : nullptr;
}

inline void* DemonNode(const void* gon) {
    return gon ? GetGonFieldValue(gon, "demon_catch_injury") : nullptr;
}

}}
