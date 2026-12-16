namespace REAT { namespace Targeting {
inline void ReadRange(const void* gon, AbilityKeywordInfo& info) {
    ReadGonSignedInt(gon, FieldName(gon, "sacrificable_only_beyond", "only_sacrificable_beyond"), 1, 64,
                     &info.only_sacrificable_beyond);
    ReadGonSignedInt(gon, FieldName(gon, "must_have_character_in_outer_range", "only_units_beyond_range_minus"), 1, 128,
                     &info.only_units_beyond_range_minus);
}

inline void ReadStatus(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonFieldString(gon, FieldName(gon, "target_requires_status", "target_must_have_status"), info.target_must_have_status,
                            sizeof(info.target_must_have_status))) {
        info.target_must_have_status[0] = 0;
    }
}

inline void ReadInanimate(const void* gon, AbilityKeywordInfo& info) {
    info.cant_target_inanimate = ReadGonBool(gon, "cant_target_inanimate", false);
}

inline void ReadHalf(const void* gon, AbilityKeywordInfo& info) {
    info.target_far_half = ReadGonBool(gon, FieldName(gon, "must_target_far_half", "target_far_half"), false);
}

}}
