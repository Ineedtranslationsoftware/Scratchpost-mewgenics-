#include "pocket_rules.h"
namespace REAT { namespace Pocket {
inline void ReadGon(const void* gon, AbilityKeywordInfo& info) {
    info.pocket_load = ReadGonBool(gon, FieldName(gon, "must_have_pocket_space", "pocket_load"), false);
    if (!ReadGonFieldString(gon, "pocket_give", info.pocket_give, sizeof(info.pocket_give))) {
        info.pocket_give[0] = 0;
    }
    if (!ReadGonSignedInt(gon, "pocket_give_count", 1, 16, &info.pocket_give_count)) {
        info.pocket_give_count = 1;
    }
    if (!ReadGonSignedInt(gon, "pocket_next_aoe", 1, 9, &info.pocket_next_aoe)) {
        info.pocket_next_aoe = 0;
    }
    info.pocket_self_shot = ReadGonBool(gon, "pocket_self_shot", false);
    info.pocket_volley = ReadGonBool(gon, "pocket_volley", false);
    info.pocket_give_front = ReadGonBool(gon, "pocket_give_front", false);
    info.pocket_give_clear = ReadGonBool(gon, "pocket_give_clear", false);
    if (!ReadGonFieldString(gon, "pocket_compact", info.pocket_compact, sizeof(info.pocket_compact))) {
        info.pocket_compact[0] = 0;
    }
    info.pocket_switch = ReadGonBool(gon, "pocket_switch", false);
    if (!ReadGonFieldString(gon, "pocket_cook", info.pocket_cook, sizeof(info.pocket_cook))) {
        info.pocket_cook[0] = 0;
    }
    if (!ReadGonSignedInt(gon, "pocket_cook_count", 0, 64, &info.pocket_cook_count)) {
        info.pocket_cook_count = 0;
    }
    info.drive_by = ReadGonBool(gon, "drive_by", false);
    if (!ReadGonSignedInt(gon, FieldName(gon, "max_uses_per_turn", "move_uses"), 1, 16, &info.move_uses)) {
        info.move_uses = 0;
    }
    if (!ReadGonSignedInt(gon, "crit_pellets", 1, 64, &info.crit_pellets)) {
        info.crit_pellets = 0;
    }
    if (!ReadGonSignedInt(gon, FieldName(gon, "crit_pellets_damage_multiplier", "crit_pellets_multiply"), 1, 10, &info.crit_pellets_multiply)) {
        info.crit_pellets_multiply = 1;
    }
}

inline void ReadCrit(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonFieldString(gon, FieldName(gon, "crit_requires_status", "crit_on_status"), info.crit_on_status, sizeof(info.crit_on_status))) {
        info.crit_on_status[0] = 0;
    }
}

template<class Rule>
inline void ReadPickup(const void* gon, Rule& rule, int a) {
    if (!gon || !ReadGonFieldString(gon, "pocket_match", rule.match[a], sizeof(rule.match[a]))) {
        rule.match[a][0] = 0;
    }
    if (!gon || !ReadGonFieldString(gon, "pocket_power", rule.power_words[a],
                                    sizeof(rule.power_words[a]))) {
        rule.power_words[a][0] = 0;
    }
    rule.stack[a] = gon && ReadGonBool(gon, "pocket_stack", false);
}
inline void* Id(const void* gon) {
    return gon ? GonFieldNode(gon, "pocket_id") : nullptr;
}
inline void* VolleyReset(const void* gon) {
    return gon ? GonFieldNode(gon, "pocket_volley_reset") : nullptr;
}
inline void* Self(const void* gon) {
    return gon ? GetGonFieldValue(gon, "pocket_self") : nullptr;
}
}}
