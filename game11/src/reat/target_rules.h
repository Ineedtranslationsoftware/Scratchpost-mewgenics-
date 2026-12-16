#pragma once
namespace REAT { namespace Targeting {
template<class Position>
inline bool FarHalfTileOk(const Position& here, int width, int height, const Position& destination) {
    const int ox = 2 * here.x - (width - 1);
    const int oy = 2 * here.y - (height - 1);
    const bool use_x = (ox < 0 ? -ox : ox) * height >= (oy < 0 ? -oy : oy) * width;
    const int from = use_x ? ox : oy;
    const int to = use_x ? 2 * destination.x - (width - 1) : 2 * destination.y - (height - 1);
    if (from == 0) {
        return to != 0;
    }
    return from < 0 ? to > 0 : to < 0;
}

template<class Position>
inline bool ConeContainsTile(const Position& origin,
                      const Position& candidate, int facing,
                      int distance) {
    int forward = 0;
    int lateral = 0;
    switch (facing & 3) {
    case 0:
        forward = origin.y - candidate.y;
        lateral = candidate.x - origin.x;
        break;
    case 1:
        forward = candidate.x - origin.x;
        lateral = candidate.y - origin.y;
        break;
    case 2:
        forward = candidate.y - origin.y;
        lateral = candidate.x - origin.x;
        break;
    default:
        forward = origin.x - candidate.x;
        lateral = candidate.y - origin.y;
        break;
    }
    if (forward < 1 || forward > distance) {
        return false;
    }
    if (lateral < 0) {
        lateral = -lateral;
    }
    return lateral <= forward - 1;
}

template<class Position>
inline bool PeanutStyleDestinationAllowed(const Position& destination,
                                   const Position* units, int unit_count,
                                   int minimum_distance) {
    for (int i = 0; i < unit_count; ++i) {
        int dx = destination.x - units[i].x;
        int dy = destination.y - units[i].y;
        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        const int distance = dx + dy;
        if (distance < minimum_distance) {
            return false;
        }
    }
    return true;
}

constexpr bool SacrificeTileAllowed(int dx, int dy, int limit, bool sameTeam, bool sacrifice) {
    return sacrifice || (!sameTeam && (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= limit);
}

constexpr int PlainRange(int range, int extra) {
    return range > extra ? range - extra : range;
}
}}

namespace REAT { namespace Limits {
template<class Health>
inline bool AboveThreshold(int threshold, Health read) {
    return threshold > 0 && read() > threshold;
}

template<class Count>
inline bool AtCapacity(int cap, const char* tag, Count count) {
    return cap > 0 && tag[0] && count(tag) >= cap;
}
}}
