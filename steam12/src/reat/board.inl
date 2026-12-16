#include "board_rules.h"
namespace REAT { namespace Board {
inline void ReadThrows(const void* gon, AbilityKeywordInfo& info) {
    info.throw_grappled_only = ReadGonBool(gon, "throw_grappled_only", false);
    if (!ReadGonFieldString(gon, "throw_only_tag", info.throw_only_tag,
                            sizeof(info.throw_only_tag))) {
        info.throw_only_tag[0] = 0;
    }
    if (!ReadGonFieldString(gon, "fling_tag", info.fling_tag, sizeof(info.fling_tag))) {
        info.fling_tag[0] = 0;
    }
}

inline void ReadSafety(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, FieldName(gon, "must_push_farther_from_enemies", "statue_push_safer"), 1, 9, &info.statue_push_safer)) {
        info.statue_push_safer = 0;
    }
    info.statue_land_safest = ReadGonBool(gon, FieldName(gon, "must_land_farther_from_enemies", "statue_land_safest"), false);
    if (!ReadGonFieldString(gon, "throw_toward_tag", info.throw_toward_tag, sizeof(info.throw_toward_tag))) {
        info.throw_toward_tag[0] = 0;
    }
    if (!ReadGonFieldString(gon, "throw_into_tag", info.throw_into_tag, sizeof(info.throw_into_tag))) {
        info.throw_into_tag[0] = 0;
    }
    if (!ReadGonSignedInt(gon, "requires_enemy_within", 1, 20, &info.requires_enemy_within)) {
        info.requires_enemy_within = 0;
    }
    info.target_far_from_enemies = ReadGonBool(gon, FieldName(gon, "must_be_farthest_from_enemies", "target_far_from_enemies"), false);
}

inline void ReadWallsAndRings(const void* gon, AbilityKeywordInfo& info) {
    {
        char wall[16] = {};
        info.target_far_wall = 0;
        if (ReadGonFieldString(gon, FieldName(gon, "must_target_far_wall", "target_far_wall"), wall, sizeof(wall))) {
            info.target_far_wall = TextEquals(wall, "x")      ? 1
                                   : TextEquals(wall, "y")    ? 2
                                   : TextEquals(wall, "true") ? 3
                                                              : 0;
        }
    }
    info.target_far_wall_random = ReadGonBool(gon, FieldName(gon, "prioritize_random_enemy", "target_far_wall_random"), false);
    if (!ReadGonFieldString(gon, "board_ring_fill", info.board_ring_fill,
                            sizeof(info.board_ring_fill))) {
        info.board_ring_fill[0] = 0;
    }
    if (!ReadGonSignedInt(gon, "board_ring_crush", 0, 1000, &info.board_ring_crush)) {
        info.board_ring_crush = 0;
    }
    if (!ReadGonFieldString(gon, "board_ring_middle", info.board_ring_middle,
                            sizeof(info.board_ring_middle))) {
        info.board_ring_middle[0] = 0;
    }
}

inline void ReadRingOptions(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonFieldString(gon, "board_ring_owner_animation", info.board_ring_owner_animation,
                            sizeof(info.board_ring_owner_animation))) {
        info.board_ring_owner_animation[0] = 0;
    }
    if (!ReadGonFieldString(gon, "board_ring_avoid", info.board_ring_avoid,
                            sizeof(info.board_ring_avoid))) {
        info.board_ring_avoid[0] = 0;
    }
}

inline void ReadResources(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(FieldHome(gon, "cost", "fuel_cost"), "fuel_cost", 1, 1000, &info.fuel_cost)) {
        info.fuel_cost = 0;
    }
    if (!ReadGonSignedInt(gon, "fuel_change", -1000, 1000, &info.fuel_change)) {
        info.fuel_change = 0;
    }
}

inline void ReadCount(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, "cast_count", 1, 1000, &info.cast_count)) {
        info.cast_count = 0;
    }
    if (!ReadGonFieldString(gon, "cast_count_ability", info.cast_count_ability,
                            sizeof(info.cast_count_ability))) {
        info.cast_count_ability[0] = 0;
    }
}

inline void ReadLaunch(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, "launch_blast", 1, 99, &info.launch_blast)) {
        info.launch_blast = 0;
    }
}

template<class Pieces>
inline void ReadPieces(const void* gon, Pieces& p) {
    if (!ReadGonFieldString(gon, "board_ring_corner", p.corner, sizeof(p.corner))) p.corner[0] = 0;
    if (!ReadGonFieldString(gon, "board_ring_corner_top", p.top, sizeof(p.top))) p.top[0] = 0;
    if (!ReadGonFieldString(gon, "board_ring_tip", p.tip, sizeof(p.tip))) p.tip[0] = 0;
}
}}
