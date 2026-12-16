namespace REAT { namespace Readers {
inline void ActionFlags(const void* gon, AbilityKeywordInfo& info) {
    info.third_side_reclaim = ReadGonBool(gon, "third_side_reclaim", false);
    info.open_scourge_monitor = !GonHasField(gon, "open_scourge_monitor") ? kScourgeMenuAbsent
        : ReadGonBool(gon, "open_scourge_monitor", false) ? kScourgeMenuOptIn : kScourgeMenuOptOut;
    info.grab_status = GonHasField(gon, "grab_status");
    info.eat_consumable = ReadGonBool(gon, "eat_consumable", false);
    {
        char is_move[16] = {};
        void* meta = GetGonFieldValue(gon, "meta");
        info.whistle_move = GonNodeType(meta) == 3 && ReadGonFieldString(meta, "is_move", is_move, sizeof(is_move)) &&
                            (TextEquals(is_move, "true") || TextEquals(is_move, "auto"));
        info.whistle_spawn = GonNodeType(GetGonFieldValue(gon, "spawn")) == 3;
    }
    info.bullet_paths = GonHasField(gon, "bullet_paths");
    info.life_pattern = GonHasField(gon, "life_pattern");
    info.spit = GonHasField(FieldHome(gon, "target", "bounce_multiplier"), "bounce_multiplier");
    info.spit_hits_allies = ReadGonBool(FieldHome(gon, "target", "bounce_hits_allies"), "bounce_hits_allies", true);
}

inline void PickupAndElements(const void* gon, AbilityKeywordInfo& info) {
    {
        const void* home = FieldHome(gon, "target", "must_stop_before_units", "roll_to_units");
        info.roll_to_units = ReadGonBool(home, FieldName(home, "must_stop_before_units", "roll_to_units"), false);
    }
    info.store_pickup = ReadGonBool(gon, "store_pickup", false);
    info.snack = ReadGonBool(gon, "snack", false);
    info.copy_elements = ReadGonBool(gon, "copy_elements", false);
    if (!ReadGonSignedInt(gon, "copy_elements_power", 1, 10, &info.copy_elements_power)) {
        info.copy_elements_power = 1;
    }
}

inline void EffectsAndProbes(const void* gon, AbilityKeywordInfo& info) {
    WeepingAngelConfigEntry weeping_config;
    info.weeping_check = ReadWeepingAngelEffects(gon, &weeping_config);
    info.weeping_angel_los_probe =
        ReadGonBool(gon, "weeping_angel_los_probe", false);
    info.debug_probe = ReadGonBool(gon, "debug_probe", false);
    info.spawn_expr = GonHasField(FieldHome(gon, "spawn", "spawn_at_x"), "spawn_at_x") ||
                      GonHasField(FieldHome(gon, "spawn", "spawn_at_y"), "spawn_at_y");
    info.bonus_debuff = GonHasField(FieldHome(gon, "damage_instance", "bonus_damage_per_debuff"), "bonus_damage_per_debuff");
    info.halve_status = GonHasField(gon, "halve_status");
    info.spend_record = GonHasField(gon, "spend_record");
    info.zero_health = ReadGonBool(gon, "zero_health", false);
    info.restore_health = ReadGonBool(gon, "restore_health", false);
    info.shield_start = ReadGonBool(gon, "shield_health_start", false);
    info.shield_end = ReadGonBool(gon, "shield_health_end", false);
    info.shield_probe = ReadGonBool(gon, "shield_health_probe", false);
    info.shield_restore = ReadGonBool(gon, "shield_health_restore", false);
    {
        int tagged = 0;
        info.lunaticui = ReadGonSignedInt(gon, "lunaticui", 0, 1, &tagged) && tagged == 1;
    }
}

inline void MultiPick(const void* gon, AbilityKeywordInfo& info) {
    info.multi_pick_store = ReadGonBool(gon, "multi_pick_store", false);
    info.multi_pick_fire = ReadGonBool(gon, "multi_pick_fire", false);
    info.multi_pick_once = ReadGonBool(gon, "multi_pick_once_per_turn", false);
}

}}
