#pragma once
namespace REAT { namespace Restrictions {
template<class Query>
inline bool BlockedByTag(const char* tag, Query present) {
    return tag[0] && present(tag);
}

template<class Query>
inline bool RoundOrAbsent(bool open, const char* tag, Query present) {
    return open || (tag[0] && !present(tag));
}

constexpr bool WithinDistance(int dx, int dy, int limit) {
    return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= limit;
}

constexpr bool PreviousSlot(int last, int turn, int cycle) {
    return last == turn - (cycle > 1 ? cycle : 1);
}

struct Pool { const int* indices; int count; };
template<class IsFresh>
inline Pool PreferFresh(const int* open, int count, int* fresh, IsFresh accept) {
    int n = 0;
    for (int i = 0; i < count; ++i) {
        if (accept(open[i])) fresh[n++] = open[i];
    }
    return n ? Pool{fresh, n} : Pool{open, count};
}
}}
