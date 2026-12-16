namespace REAT { namespace Readers {
inline void Trails(const void* gon, AbilityKeywordInfo& info) {
    const void* change = GonFieldNode(gon, "damage_instance");
    change = GonNodeType(change) == 3 ? GonFieldNode(change, "effects") : nullptr;
    change = GonNodeType(change) == 3 ? GonFieldNode(change, "ChangeTile") : nullptr;
    const void* rounds = GonNodeType(change) == 3 ? GonFieldNode(change, "rounds") : nullptr;
    if (GonNodeType(rounds) == 0 || !ReadGonSignedInt(change, "rounds", 1, 99, &info.change_tile_rounds)) {
        info.change_tile_rounds = 0;
    }
}

inline void BlocksAndForecast(const void* gon, AbilityKeywordInfo& info) {
    info.break_blocks = ReadGonBool(gon, "break_blocks", false);
    info.break_block_ahead = ReadGonBool(gon, "break_block_ahead", false);
    info.los_only = ReadGonBool(gon, FieldName(gon, "aoe_must_have_line_of_sight", "los_only"), false);
    info.care_zone = ReadGonBool(gon, "care_zone", false);
    info.forecast_place = ReadGonBool(gon, "forecast_place", false);
    {
        const void* home = FieldHome(gon, "target", "target_requires_weather", "forecast_tile_only");
        info.forecast_tile_only = ReadGonBool(home, FieldName(home, "target_requires_weather", "forecast_tile_only"), false);
    }
}

}}
