#pragma once
#include "field_names.h"
namespace REAT { namespace Blocks {
struct Fields {
    const void* block;
    bool Present(const char* key) const {
        return GonNodeType(GonFieldNode(block, key)) != 0;
    }
    void Flag(const char* key, bool& value) const {
        if (Present(key)) value = ReadGonBool(block, key, false);
    }
    void Number(const char* key, int& value, int low, int high, int fallback) const {
        if (!Present(key)) return;
        if (!ReadGonSignedInt(block, key, low, high, &value)) value = fallback;
    }
    template<SIZE_T N>
    void Text(const char* key, char (&value)[N]) const {
        if (Present(key) && !ReadGonFieldString(block, key, value, N)) value[0] = 0;
    }
    void Wall(const char* key, int& value) const {
        if (!Present(key)) return;
        char wall[16] = {};
        value = 0;
        if (ReadGonFieldString(block, key, wall, sizeof(wall))) {
            value = TextEquals(wall, "x") ? 1 : TextEquals(wall, "y") ? 2 :
                    TextEquals(wall, "true") ? 3 : 0;
        }
    }
};

inline void ReadDamage(const Fields& fields, AbilityKeywordInfo& info) {
    fields.Number("edge_damage", info.edge_damage, 1, 100, 0);
    fields.Number("split_shot", info.split_shot, 1, 100, 0);
    fields.Number(FieldName(fields.block, "split_shot_max_range", "split_shot_range"), info.split_shot_range, 1, 20, 3);
    fields.Number("heal_on_kill_per_max_health", info.kill_heal_per_max_health, 1, 1000, 0);
    fields.Number(FieldName(fields.block, "crit_requires_temp_injuries", "crit_at_temp_injuries"), info.crit_at_temp_injuries, 1, 100, 0);
    fields.Number("hit_disorder", info.hit_disorder, 1, 8, 0);
    fields.Flag("conduct", info.conduct);
    fields.Flag("burst", info.burst);
    fields.Number("side_wound", info.side_wound, 1, 4, 0);
    fields.Number("damage_per_injury", info.damage_per_injury, 1, 50, 0);
    fields.Number("cauterize", info.cauterize, 1, 50, 0);
}

inline void ReadSpawn(const Fields& fields, AbilityKeywordInfo& info) {
    fields.Number(FieldName(fields.block, "max_living", "spawn_cap"), info.spawn_cap, 1, 50, 0);
    fields.Text(FieldName(fields.block, "max_living_tag", "spawn_cap_tag"), info.spawn_cap_tag);
    fields.Text("demon_tag", info.demon_tag);
    fields.Number("demon_health", info.demon_health, 1, 100000, 0);
    fields.Number("demon_per_levels", info.demon_per_levels, 1, 1000, 0);
}

inline void ReadCost(const Fields& fields, AbilityKeywordInfo& info) {
    fields.Flag("forced_only", info.forced_only);
    fields.Number("round_every", info.round_every, 1, 1000, 0);
    fields.Number("round_first", info.round_first, 1, 100000, 1);
    fields.Flag("round_invert", info.round_invert);
    fields.Number(FieldName(fields.block, "turn_cooldown", "turn_every"), info.turn_every, 1, 1000, 0);
    fields.Number("turn_cycle", info.turn_cycle, 1, 100, 0);
    fields.Number("turn_slot", info.turn_slot, 0, 99, 0);
    fields.Text("turn_group", info.turn_group);
    fields.Flag(FieldName(fields.block, "dont_repeat", "no_repeat"), info.no_repeat);
    fields.Text("turn_random", info.turn_random);
    fields.Text("ready_when_absent", info.ready_when_absent);
    fields.Text("requires_absent", info.requires_absent);
}

inline void ReadBoard(const Fields& fields, AbilityKeywordInfo& info) {
    fields.Number(FieldName(fields.block, "must_push_farther_from_enemies", "statue_push_safer"), info.statue_push_safer, 1, 9, 0);
    fields.Flag(FieldName(fields.block, "must_land_farther_from_enemies", "statue_land_safest"), info.statue_land_safest);
    fields.Number("requires_enemy_within", info.requires_enemy_within, 1, 20, 0);
    fields.Flag(FieldName(fields.block, "must_be_farthest_from_enemies", "target_far_from_enemies"), info.target_far_from_enemies);
    fields.Wall(FieldName(fields.block, "must_target_far_wall", "target_far_wall"), info.target_far_wall);
    fields.Flag(FieldName(fields.block, "prioritize_random_enemy", "target_far_wall_random"), info.target_far_wall_random);
    fields.Number("must_be_close_to", info.must_be_close_to, 1, 64, 0);
}

inline void ReadAbilityBlocks(const void* definition, AbilityKeywordInfo& info) {
    const void* damage = GonFieldNode(definition, "damage_instance");
    if (GonNodeType(damage) == 3) ReadDamage(Fields{damage}, info);
    const void* spawn = GonFieldNode(definition, "spawn");
    if (GonNodeType(spawn) == 3) ReadSpawn(Fields{spawn}, info);
    const void* cost = GonFieldNode(definition, "cost");
    if (GonNodeType(cost) == 3) ReadCost(Fields{cost}, info);
}
}}
