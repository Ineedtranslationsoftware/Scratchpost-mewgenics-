namespace REAT { namespace Readers {
inline void Modules(const void* gon, AbilityKeywordInfo& info) {
    ReadGonFieldString(gon, "module_id", info.module_id,
                       sizeof(info.module_id));
    ReadGonFieldString(gon, "module_install", info.module_install,
                       sizeof(info.module_install));
    if (!ReadGonSignedInt(gon, FieldName(gon, "module_max_uses", "module_uses"), 1, 999, &info.module_uses)) {
        info.module_uses = 0;
    }
    info.module_restore = ReadGonBool(gon, "module_restore", false);
    info.module_half = ReadGonBool(gon, "module_half", false);
    info.module_upgrade = ReadGonBool(gon, "module_upgrade", false);
    info.module_restore_current = ReadGonBool(gon, "module_restore_current", false);
    info.module_dump = ReadGonBool(gon, "module_dump", false);
    info.module_lock = ReadGonBool(gon, "module_lock", false);
    info.module_lock_upgrade = ReadGonBool(gon, "module_lock_upgrade", false);
    info.module_no_upgrades = ReadGonBool(gon, "module_no_upgrades", false);
    info.module_compress = ReadGonBool(gon, "module_compress", false);
    info.module_spends_install = ReadGonBool(gon, "module_spends_install", false);
    info.straight_shot =
        GonValueIsTrue(GetGonFieldValue(GetGonFieldValue(gon, "target"), "straight_shot"));
    if (info.module_upgrade) {
        int value = 0;
        const char* always[] = {"module_upgrade_damage", "module_upgrade_hits",
                                FieldName(gon, "module_upgrade_max_aoe", "module_upgrade_aoe"),
                                FieldName(gon, "module_upgrade_max_range", "module_upgrade_range")};
        for (const char* name : always) {
            if ((ReadGonSignedInt(gon, name, -99, 99, &value) && value != 0) ||
                NumberFieldIsFormula(gon, name)) {
                info.up_always = true;
            }
        }
        info.up_knockback =
            (ReadGonSignedInt(gon, "module_upgrade_knockback", -99, 99, &value) && value != 0) ||
            NumberFieldIsFormula(gon, "module_upgrade_knockback");
        if (!ReadGonSignedInt(gon, FieldName(gon, "module_upgrade_max_targets", "module_upgrade_targets"), -99, 99, &info.up_targets)) {
            info.up_targets = 0;
        }
        if (!ReadGonSignedInt(gon, "module_upgrade_crit", -999, 999, &info.up_crit)) {
            info.up_crit = 0;
        }
        char element_text[96] = {};
        if (ReadGonFieldString(gon, "module_upgrade_elements", element_text,
                               sizeof(element_text))) {
            char* cursor = element_text;
            while (*cursor) {
                while (*cursor == ' ') {
                    ++cursor;
                }
                char* word = cursor;
                while (*cursor && *cursor != ' ') {
                    ++cursor;
                }
                const bool more = *cursor != 0;
                *cursor = 0;
                const int element = word[0] ? ElementIdFromName(word) : -1;
                if (element >= 0 && element < 64) {
                    info.up_elements[element / 32] |= 1u << (element % 32);
                }
                if (more) {
                    ++cursor;
                }
            }
        }
        const char* flags[] = {"module_upgrade_ignore_shield", "module_upgrade_cant_miss",
                               "module_upgrade_ignore_immunity", "module_upgrade_full_force",
                               "module_upgrade_shot_pierce", "module_upgrade_shot_targeted",
                               "module_upgrade_shot_boomerang"};
        for (int i = 0; i < 7; ++i) {
            if (ReadGonBool(gon, flags[i], false)) {
                info.up_flags |= static_cast<unsigned char>(1u << i);
            }
        }
    }
    {
        char axis[8] = {};
        info.module_mirror = 0;
        if (ReadGonFieldString(gon, "module_mirror", axis, sizeof(axis))) {
            info.module_mirror = TextEquals(axis, "y") ? 1
                                 : TextEquals(axis, "x") ? 2
                                                         : 0;
        }
    }
    if (!ReadGonSignedInt(gon, "module_upgrade_all_damage", -99, 99,
                          &info.module_all_damage)) {
        info.module_all_damage = 0;
    }
}

}}
