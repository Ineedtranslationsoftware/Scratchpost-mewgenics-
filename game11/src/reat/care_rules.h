#pragma once
namespace REAT { namespace Care {
struct Count { bool available; int total; };

template<int Slots>
inline Count PositiveCounts(const int* counts) {
    Count result{counts != nullptr, 0};
    if (counts) {
        for (int i = 0; i < Slots; ++i) {
            if (counts[i] > 0) result.total += counts[i];
        }
    }
    return result;
}

inline Count HouseInjuries(const int* checked) {
    return PositiveCounts<12>(checked);
}

template<int Slots>
inline Count ScourgeInjuries(const int* checked) {
    static_assert(Slots == 16, "Recheck the excluded Statue gene slot");
    return PositiveCounts<Slots - 1>(checked);
}

template<class ReadSlot>
inline bool HasPhysicalInjury(ReadSlot read) {
    for (int i = 0; i < 7; ++i) {
        int count = 0;
        if (read(i, &count) && count > 0) return true;
    }
    return false;
}

constexpr int HealAmount(int base, int divisor, int maximum) {
    return base + (divisor > 0 && maximum > 0 ? maximum / divisor : 0);
}

constexpr int ExtraCasts(int levels, int interval) {
    return interval > 0 && levels > 0 ? levels / interval : 0;
}

inline void FaceAway(int dx, int dy, int& x, int& y) {
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (ax >= ay && ax > 0) {
        x = dx > 0 ? 1 : -1;
    } else if (ay > 0) {
        y = dy > 0 ? 1 : -1;
    }
}

constexpr bool Beside(int x, int y, int x0, int y0, int x1, int y1) {
    return x >= x0 - 1 && x <= x1 + 1 && y >= y0 - 1 && y <= y1 + 1;
}
}}
