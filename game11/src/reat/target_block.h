namespace REAT { namespace Targeting {
inline void ReadTargetBlock(const void* definition, AbilityKeywordInfo& info) {
    const void* target = GonFieldNode(definition, "target");
    if (GonNodeType(target) != 3) return;
    REAT::Blocks::ReadBoard(REAT::Blocks::Fields{target}, info);
    ApplyTargetFields(info,
        [target](const char* field) { return GonNodeType(GonFieldNode(target, field)) != 0; },
        [target](const char* field) { return ReadGonBool(target, field, false); },
        [target](const char* field, int limit) {
            int value = 0;
            ReadGonSignedInt(target, field, 1, limit, &value);
            return value;
        },
        [target](const char* field, char* out, SIZE_T size) {
            return ReadGonFieldString(target, field, out, size);
        });
}
}}
