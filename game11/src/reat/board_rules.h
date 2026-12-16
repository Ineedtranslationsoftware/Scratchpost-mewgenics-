#pragma once
namespace REAT { namespace Board {
constexpr int BoardRingOf(int x, int y, int w, int h) {
    int r = x;
    if (y < r) r = y;
    if (w - 1 - x < r) r = w - 1 - x;
    if (h - 1 - y < r) r = h - 1 - y;
    return r;
}

constexpr int BoardRingDeepest(int w, int h) {
    const int smaller = w < h ? w : h;
    return (smaller - 6) / 2;
}

template<class FarWalls, class BoardPosition>
inline int FarWallSide(const FarWalls& walls, const BoardPosition& tile) {
    const bool on_x = tile.x == walls.far_x;
    const bool on_y = tile.y == walls.far_y;
    if (on_x == on_y) {
        return 0;
    }
    if (on_x) {
        return tile.y >= 1 && tile.y <= walls.height - 2 ? 1 : 0;
    }
    return tile.x >= 1 && tile.x <= walls.width - 2 ? 2 : 0;
}

template<class FarWallPick, class BoardPosition>
inline bool FarWallLineCrossesPick(const FarWallPick& pick, const BoardPosition& tile, int side) {
    if (side == 1) {
        return pick.max_y >= tile.y - 1 && pick.min_y <= tile.y + 1;
    }
    return pick.max_x >= tile.x - 1 && pick.min_x <= tile.x + 1;
}

template<class Enemies, class Position>
inline int Nearest(const Enemies& enemies, const Position& p, int empty) {
    int best = empty;
    for (int i = 0; i < enemies.count; ++i) {
        const int dx = enemies.at[i].x > p.x ? enemies.at[i].x - p.x : p.x - enemies.at[i].x;
        const int dy = enemies.at[i].y > p.y ? enemies.at[i].y - p.y : p.y - enemies.at[i].y;
        if (dx + dy < best) {
            best = dx + dy;
        }
    }
    return best;
}

template<class Emit>
inline int VisitTiles(int w, int h, int target, int capacity, Emit emit) {
    const int deepest = BoardRingDeepest(w, h);
    int count = 0;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const int r = BoardRingOf(x, y, w, h);
            if ((target >= 0 ? r == target : r > deepest) && count < capacity) {
                emit(count++, x, y);
            }
        }
    }
    return count;
}

inline bool CountReached(int& count, int threshold) {
    if (++count < threshold) return false;
    count = 0;
    return true;
}

constexpr int FuelChange(int change, const int& remaining) {
    return change <= -999 ? -remaining : change;
}
}}
