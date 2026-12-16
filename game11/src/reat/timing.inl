namespace REAT { namespace Timing {
inline void ReadGon(const void* gon, AbilityKeywordInfo& info) {
    if (!ReadGonSignedInt(gon, "round_every", 1, 1000, &info.round_every)) {
        info.round_every = 0;
    }
    REAT::Restrictions::ReadTags(gon, info);
    info.stomach_quiet = ReadGonBool(gon, "stomach_quiet", false);
    ReadGonFieldString(gon, "stomach_zone", info.stomach_zone, sizeof(info.stomach_zone));
    info.round_invert = ReadGonBool(gon, "round_invert", false);
    if (!ReadGonSignedInt(gon, "round_first", 1, 100000, &info.round_first)) {
        info.round_first = 1;
    }
    if (!ReadGonSignedInt(gon, FieldName(gon, "turn_cooldown", "turn_every"), 1, 1000, &info.turn_every)) {
        info.turn_every = 0;
    }
    if (!ReadGonSignedInt(gon, "turn_cycle", 1, 100, &info.turn_cycle)) {
        info.turn_cycle = 0;
    }
    if (!ReadGonSignedInt(gon, "turn_slot", 0, 99, &info.turn_slot)) {
        info.turn_slot = 0;
    }
}

constexpr int First(int first) { return first > 0 ? first : 1; }

constexpr bool RoundOpen(int round, int every, int first, bool invert) {
    if (every <= 0) return true;
    first = First(first);
    const bool due = round >= first && (round - first) % every == 0;
    return due != invert;
}

constexpr bool SlotOpen(int turn, int cycle, int slot) {
    return cycle <= 1 || (turn > 0 && (turn - 1) % cycle == slot);
}

constexpr bool WaitOver(int elapsed, int every) {
    return elapsed >= every;
}
}}
