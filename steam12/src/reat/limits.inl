namespace REAT { namespace Limits {
inline void ReadCharge(const void* gon, AbilityKeywordInfo& info) {
    info.forced_only = ReadGonBool(gon, "forced_only", false);
}

inline void ReadCap(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, FieldName(gon, "max_living", "spawn_cap"), 1, 50, &info.spawn_cap)) {
        info.spawn_cap = 0;
    }
    ReadGonFieldString(gon, FieldName(gon, "max_living_tag", "spawn_cap_tag"), info.spawn_cap_tag, sizeof(info.spawn_cap_tag));
}

}}
