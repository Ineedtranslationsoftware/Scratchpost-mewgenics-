namespace REAT { namespace Readers {
inline void PrimingAndAllies(const void* gon, AbilityKeywordInfo& info) {
    info.fling_enemies = ReadGonBool(gon, FieldName(gon, "fling_enemies_only", "fling_enemies"), false);
    if (!ReadGonFieldString(gon, "control_mark", info.control_mark, sizeof(info.control_mark))) {
        info.control_mark[0] = 0;
    }
    if (!ReadGonFieldString(gon, "screensaver_step", info.screensaver_step, sizeof(info.screensaver_step))) {
        info.screensaver_step[0] = 0;
    }
    {
        char facing[8] = {};
        info.prime_facing = 0;
        if (ReadGonFieldString(gon, "prime_facing", facing, sizeof(facing))) {
            info.prime_facing = TextEquals(facing, "x")    ? 1
                                : TextEquals(facing, "-x") ? 2
                                : TextEquals(facing, "y")  ? 3
                                : TextEquals(facing, "-y") ? 4
                                                           : 0;
        }
    }
    info.prime_fixed = ReadGonBool(gon, "prime_fixed", false);
    if (!ReadGonSignedInt(gon, "shells", 1, 16, &info.shells)) {
        info.shells = 0;
    }
    if (!ReadGonSignedInt(gon, "shell_radius", 0, 5, &info.shell_radius)) {
        info.shell_radius = 1;
    }
    ReadGonFieldString(gon, "shell_ability", info.shell_ability, sizeof(info.shell_ability));
    if (!ReadGonFieldString(gon, "ally_cast", info.ally_cast, sizeof(info.ally_cast))) {
        info.ally_cast[0] = 0;
    }
    if (!ReadGonFieldString(gon, "ally_cast_tag", info.ally_cast_tag, sizeof(info.ally_cast_tag))) {
        info.ally_cast_tag[0] = 0;
    }
    info.wrap_dash = ReadGonBool(gon, "wrap_dash", false);
}

inline void FlashAndEdges(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, "screen_flash", 1, 100, &info.screen_flash)) {
        info.screen_flash = 0;
    }
    if (!ReadGonSignedInt(gon, "screen_flash_time", 50, 5000, &info.screen_flash_ms)) {
        info.screen_flash_ms = 500;
    }
    info.edge_bonus =GonHasField(gon, "edge_bonus") ||
                      GonHasField(gon, "edge_status_0") ||
                      GonHasField(gon, "edge_status_1") ||
                      GonHasField(gon, "edge_status_2");
}

inline void ScenesAndWalls(const void* gon, AbilityKeywordInfo& info) {
    info.scene_warn = ReadGonBool(gon, "scene_warn", false);
    info.scene_place = ReadGonBool(gon, "scene_place", false);
    if (info.scene_place) {
        const void* spawn = GonFieldNode(gon, "spawn");
        if (GonNodeType(spawn) != 3 ||
            !ReadGonFieldString(spawn, "object", info.scene_place_object, sizeof(info.scene_place_object))) {
            info.scene_place_object[0] = 0;
        }
    }
    {
        char strike[16] = {};
        if (ReadGonFieldString(gon, "scene_strike", strike, sizeof(strike))) {
            info.scene_strike = TextEquals(strike, "tiles") ? 1 : TextEquals(strike, "hit") ? 2 : 0;
        }
    }
    if (!ReadGonFieldString(gon, "scene_shift_now", info.scene_shift_now, sizeof(info.scene_shift_now))) {
        info.scene_shift_now[0] = 0;
    }
    {
        char swap[16] = {};
        if (ReadGonFieldString(gon, "wall_swap", swap, sizeof(swap))) {
            info.wall_swap = TextEquals(swap, "warn") ? 1 : TextEquals(swap, "strike") ? 2
                           : TextEquals(swap, "place") ? 3 : 0;
        }
        if (info.wall_swap == 3) {
            const void* spawn = GonFieldNode(gon, "spawn");
            if (GonNodeType(spawn) != 3 ||
                !ReadGonFieldString(spawn, "object", info.wall_swap_object, sizeof(info.wall_swap_object))) {
                info.wall_swap_object[0] = 0;
            }
        }
    }
}

inline void PathsAndDrops(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, "drop_warn", 1, 24, &info.drop_warn)) {
        info.drop_warn = 0;
    }
    if (!ReadGonSignedInt(gon, "drop_land", 1, 24, &info.drop_land)) {
        info.drop_land = 0;
    }
    if (!ReadGonSignedInt(gon, "drop_land_from", 0, 23, &info.drop_land_from)) {
        info.drop_land_from = 0;
    }
    if (!ReadGonSignedInt(gon, "crack_path", 1, 30, &info.crack_path)) {
        info.crack_path = 0;
    }
    info.crack_mirror = ReadGonBool(gon, "crack_mirror", false);
    info.crack_from_target = ReadGonBool(gon, "crack_from_target", false);
    if (!ReadGonSignedInt(gon, "blitz_path", 1, 12, &info.blitz_path)) {
        info.blitz_path = 0;
    }
    if (!ReadGonFieldString(gon, "blitz_image", info.blitz_image, sizeof(info.blitz_image))) {
        info.blitz_image[0] = 0;
    }
    if (!ReadGonFieldString(gon, "blitz_land", info.blitz_land, sizeof(info.blitz_land))) {
        info.blitz_land[0] = 0;
    }
    if (!ReadGonFieldString(gon, "blitz_cut", info.blitz_cut, sizeof(info.blitz_cut))) {
        info.blitz_cut[0] = 0;
    }
    if (!ReadGonFieldString(gon, "blitz_end", info.blitz_end, sizeof(info.blitz_end))) {
        info.blitz_end[0] = 0;
    }
    info.blitz_echo = ReadGonBool(gon, "blitz_echo", false);
    if (!ReadGonFieldString(gon, "drill_image", info.drill_image, sizeof(info.drill_image))) {
        info.drill_image[0] = 0;
    }
}

}}
