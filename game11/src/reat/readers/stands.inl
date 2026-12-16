namespace REAT { namespace Readers {
inline void Commands(const void* gon, AbilityKeywordInfo& info) {
    info.stand_command = GonHasField(gon, "stand_command");
    info.stand_shove = GonHasField(gon, "stand_shove");
}

inline void MarksAndForms(const void* gon, AbilityKeywordInfo& info) {
    info.stand_mark = GonHasField(gon, "stand_mark_strike");
    info.stand_arrow = GonHasField(gon, "stand_arrow");
    info.stand_mark_move = GonHasField(gon, FieldName(gon, "stand_allow_mark_move", "stand_mark_move")) &&
                           ReadGonBool(gon, FieldName(gon, "stand_allow_mark_move", "stand_mark_move"), false);
    {
        char needs[16];
        needs[0] = 0;
        if (GonHasField(gon, FieldName(gon, "stand_requires_mark", "stand_needs_mark")) &&
            ReadGonFieldString(gon, FieldName(gon, "stand_requires_mark", "stand_needs_mark"), needs, sizeof(needs))) {
            info.stand_needs_mark = TextEquals(needs, "unit")   ? 1
                                    : TextEquals(needs, "tile") ? 2
                                    : TextEquals(needs, "any")  ? 3
                                                                : 0;
        }
        int mark_range = 0;
        if (GonHasField(gon, FieldName(gon, "stand_target_mark_max_range", "stand_target_mark_range")) &&
            ReadGonSignedInt(gon, FieldName(gon, "stand_target_mark_max_range", "stand_target_mark_range"), 1, 64,
                             &mark_range)) {
            info.stand_target_mark = mark_range + 1;
        } else if (GonHasField(gon, FieldName(gon, "stand_must_target_mark", "stand_target_mark")) &&
                   ReadGonBool(gon, FieldName(gon, "stand_must_target_mark", "stand_target_mark"), false)) {
            info.stand_target_mark = 1;
        }
        REAT::Restrictions::ReadDistance(gon, info);
    }
    info.stand_form = GonHasField(gon, "stand_form_mark_side") ||
                      GonHasField(gon, "stand_form_strike") ||
                      GonHasField(gon, "stand_form_empty") ||
                      GonHasField(gon, "stand_form_health_link") ||
                      GonHasField(gon, "stand_form_owner_status") ||
                      GonHasField(gon, FieldName(gon, "stand_form_reaction_mode", "stand_form_reaction"));
    info.stand_spawn = ReadGonBool(gon, "stand_spawn", false);
    info.stand_return = ReadGonBool(gon, "stand_return", false);
}

inline void Orders(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonFieldString(gon, FieldName(gon, "stand_move_animation", "stand_move"), info.stand_move, sizeof(info.stand_move))) {
        info.stand_move[0] = 0;
    }
    info.stand_order = GonHasField(gon, "stand_order");
    info.stand_order_now = ReadGonBool(gon, "stand_order_now", false);
    info.stand_order_on_hit = ReadGonBool(gon, "stand_order_on_hit", false);
}

}}
