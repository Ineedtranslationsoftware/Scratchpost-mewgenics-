#pragma once
namespace REAT { namespace Targeting {
template<class Record, class Present, class Flag, class Number, class Text>
inline void ApplyTargetFields(Record& info, Present present, Flag flag, Number number, Text text) {
    auto name = [&present](const char* fresh, const char* old) { return present(fresh) ? fresh : old; };
    const char* half = name("must_target_far_half", "target_far_half");
    const char* inert = "cant_target_inanimate";
    const char* sacrifice = name("sacrificable_only_beyond", "only_sacrificable_beyond");
    const char* units = name("must_have_character_in_outer_range", "only_units_beyond_range_minus");
    const char* status = name("target_requires_status", "target_must_have_status");
    if (present(half)) info.target_far_half = flag(half);
    if (present(inert)) info.cant_target_inanimate = flag(inert);
    if (present(sacrifice)) info.only_sacrificable_beyond = number(sacrifice, 64);
    if (present(units)) info.only_units_beyond_range_minus = number(units, 128);
    if (present(status)) {
        if (!text(status, info.target_must_have_status, sizeof(info.target_must_have_status))) {
            info.target_must_have_status[0] = 0;
        }
    }
}
}}
