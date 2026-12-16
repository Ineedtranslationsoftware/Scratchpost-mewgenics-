#include "restriction_rules.h"
namespace REAT { namespace Restrictions {
inline void ReadDistance(const void* gon, AbilityKeywordInfo& info) {
    int close = 0;
    if (GonHasField(gon, "must_be_close_to") &&
        ReadGonSignedInt(gon, "must_be_close_to", 1, 64, &close)) {
        info.must_be_close_to = close;
    }
}

inline void ReadTags(const void* gon, AbilityKeywordInfo& info) {
    ReadGonFieldString(gon, "ready_when_absent", info.ready_when_absent, sizeof(info.ready_when_absent));
    ReadGonFieldString(gon, "requires_absent", info.requires_absent, sizeof(info.requires_absent));
}

inline void ReadGroups(const void* gon, AbilityKeywordInfo& info) {
    ReadGonFieldString(gon, "turn_group", info.turn_group, sizeof(info.turn_group));
    info.no_repeat = ReadGonBool(gon, FieldName(gon, "dont_repeat", "no_repeat"), false);
    ReadGonFieldString(gon, "turn_random", info.turn_random, sizeof(info.turn_random));
}
}}
