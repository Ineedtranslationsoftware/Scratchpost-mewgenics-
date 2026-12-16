#pragma once
#include <cmath>

namespace house_bugs {
constexpr int kMaxHunters = 4;
constexpr double kSneakGap = 1.9;
constexpr double kJumpReach = 3.6;
constexpr double kPawReach = 0.75;

enum Kind { Roach, Fly };
enum Mood { Sitting, Moving, Squashed, Gone };
enum Stage { Notice, Stare, Sneak, Wiggle, Jump, After, Done };

struct Bug {
    Kind kind;
    Mood mood;
    double x, y, tx, ty, speed, wait, age, life;
    double left, right, floor, top;
    int dir;
    bool leaving;
};
struct Hunter {
    Stage stage;
    double time, wait;
    double x, y;
    double x0, y0, x1, y1, peak, flight;
    int side;
    int tries;
    bool hit;
};

template <class Roll> double Between(Roll& roll, double a, double b) { return a + (b - a) * roll(1001) / 1000.0; }

template <class Roll, class Spot> void NextSpot(Bug& b, Roll& roll, Spot spot, bool scared) {
    double x = b.x;
    for (int tries = 0; tries < 8; ++tries) {
        double want = Between(roll, b.left, b.right);
        if (scared && std::abs(want - b.x) < (b.right - b.left) * 0.35) continue;
        if (b.kind == Roach && !spot(want, &want)) continue;
        x = want < b.left ? b.left : want > b.right ? b.right : want;
        break;
    }
    b.tx = x;
    b.ty = b.kind == Roach ? b.floor : Between(roll, b.floor + 0.7, b.top);
    b.speed = scared ? Between(roll, 4.5, 6.0) : b.kind == Roach ? Between(roll, 1.4, 3.2) : Between(roll, 1.0, 2.2);
    b.mood = Moving;
}

template <class Roll> Bug Hatch(Kind kind, double left, double right, double floor, double top, Roll& roll) {
    Bug b = {};
    b.kind = kind;
    b.left = left;
    b.right = right;
    b.floor = floor;
    b.top = top > floor + 0.9 ? top : floor + 0.9;
    b.dir = roll(2) ? 1 : -1;
    b.x = b.dir > 0 ? left : right;
    b.y = kind == Roach ? floor : Between(roll, floor + 0.7, b.top);
    b.tx = b.x;
    b.ty = b.y;
    b.mood = Sitting;
    b.life = Between(roll, 16.0, 28.0);
    return b;
}

template <class Roll, class Spot> void StepBug(Bug& b, double dt, Roll& roll, Spot spot) {
    if (b.mood == Gone) return;
    b.age += dt;
    b.wait -= dt;
    if (b.mood == Squashed) {
        if (b.wait <= 0.0) b.mood = Gone;
        return;
    }
    if (b.age >= b.life && !b.leaving) {
        b.leaving = true;
        b.tx = b.x - b.left < b.right - b.x ? b.left : b.right;
        b.ty = b.y;
        b.speed = 3.0;
        b.mood = Moving;
    }
    if (b.mood == Sitting) {
        if (b.wait <= 0.0) NextSpot(b, roll, spot, false);
        return;
    }
    const double dx = b.tx - b.x, dy = b.ty - b.y, gap = std::hypot(dx, dy), step = b.speed * dt;
    if (std::abs(dx) > 0.02) b.dir = dx > 0.0 ? 1 : -1;
    if (gap <= step) {
        b.x = b.tx;
        b.y = b.ty;
        b.mood = b.leaving ? Gone : Sitting;
        b.wait = Between(roll, 0.5, b.kind == Roach ? 2.6 : 1.2);
        return;
    }
    b.x += dx / gap * step;
    b.y += dy / gap * step;
}

inline double BuzzX(const Bug& b) { return b.kind == Fly && b.mood < Squashed ? b.x + 0.16 * std::sin(b.age * 9.0) : b.x; }
inline double BuzzY(const Bug& b) { return b.kind == Fly && b.mood < Squashed ? b.y + 0.12 * std::sin(b.age * 14.0) : b.y; }

template <class Roll> Hunter Noticed(double x, double y, double bug_x, Roll& roll) {
    Hunter h = {};
    h.stage = Notice;
    h.wait = Between(roll, 0.1, 1.2);
    h.x = x;
    h.y = y;
    h.side = x >= bug_x ? 1 : -1;
    return h;
}

inline void Enter(Hunter& h, Stage stage, double wait) {
    h.stage = stage;
    h.time = 0.0;
    h.wait = wait;
}

template <class Roll, class Land>
bool StepHunter(Hunter& h, Bug& b, double dt, bool free, Roll& roll, Land land) {
    const Stage was = h.stage;
    h.time += dt;
    const bool over = b.mood >= Squashed || b.leaving;
    const double dx = BuzzX(b) - h.x;
    switch (h.stage) {
    case Notice:
        if (over) Enter(h, Done, 0.0);
        else if (h.time >= h.wait) Enter(h, Stare, Between(roll, 1.2, 4.5));
        break;
    case Stare:
        if (over) {
            if (h.time >= h.wait * 0.5) Enter(h, Done, 0.0);
        } else if (h.time >= h.wait) {
            const int mood = roll(100);
            if (mood < 45) Enter(h, Sneak, 3.5);
            else if (mood < 85) Enter(h, Stare, Between(roll, 1.2, 4.5)), h.time = 0.0;
            else Enter(h, Done, 0.0);
        }
        break;
    case Sneak:
        if (over) Enter(h, Stare, 1.5);
        else if (std::abs(dx) <= kSneakGap + 0.35) Enter(h, Wiggle, Between(roll, 0.6, 1.3));
        else if (h.time >= h.wait) Enter(h, std::abs(dx) <= kJumpReach ? Wiggle : Stare, Between(roll, 0.6, 1.3));
        break;
    case Wiggle:
        if (over) Enter(h, Stare, 1.5);
        else if (h.time >= h.wait && free) {
            h.flight = 0.30 + 0.05 * std::abs(dx);
            const double ahead = b.mood == Moving ? b.dir * b.speed * h.flight * Between(roll, 0.0, 1.0) : 0.0;
            double want = h.x + dx + ahead + Between(roll, -0.4, 0.4);
            if (b.kind == Fly) want = h.x + (want - h.x) * 1.7;
            if (want > h.x + kJumpReach) want = h.x + kJumpReach;
            if (want < h.x - kJumpReach) want = h.x - kJumpReach;
            if (std::abs(dx) > kJumpReach || !land(want, &h.x1, &h.y1)) {
                Enter(h, Stare, Between(roll, 1.0, 2.5));
                break;
            }
            h.x0 = h.x;
            h.y0 = h.y;
            const double high = h.y0 > h.y1 ? h.y0 : h.y1;
            h.peak = high + 0.55 + 0.15 * std::abs(h.x1 - h.x0);
            if (b.kind == Fly && BuzzY(b) > h.peak) h.peak = BuzzY(b) < high + 2.6 ? BuzzY(b) : high + 2.6;
            h.flight += 0.07 * (h.peak - high);
            h.hit = false;
            ++h.tries;
            Enter(h, Jump, h.flight);
        }
        break;
    case Jump: {
        const double u = h.time / h.flight;
        const bool strike = b.kind == Fly ? u >= 0.5 && u - dt / h.flight < 0.5 : u >= 1.0;
        if (strike && b.mood < Squashed) {
            const double t = u > 1.0 ? 1.0 : u;
            const double px = h.x0 + (h.x1 - h.x0) * t;
            const double py = b.kind == Fly ? h.peak : h.y1;
            if (std::abs(BuzzX(b) - px) <= kPawReach && std::abs(BuzzY(b) - py) <= 1.0 && roll(100) < 60) {
                h.hit = true;
                b.mood = Squashed;
                b.y = b.floor;
                b.wait = 5.0;
            }
        }
        if (u >= 1.0) Enter(h, After, Between(roll, 1.4, 2.4));
        break;
    }
    case After:
        if (h.time >= h.wait) {
            if (!over && h.tries < 3 && roll(100) < 60) Enter(h, Stare, Between(roll, 0.8, 2.5));
            else Enter(h, Done, 0.0);
        }
        break;
    case Done:
        break;
    }
    return h.stage != was;
}

inline void Flight(const Hunter& h, double* x, double* y) {
    double u = h.flight > 0.0 ? h.time / h.flight : 1.0;
    u = u < 0.0 ? 0.0 : u > 1.0 ? 1.0 : u;
    *x = h.x0 + (h.x1 - h.x0) * u;
    const double from = u < 0.5 ? h.y0 : h.y1, k = 1.0 - 4.0 * (u - 0.5) * (u - 0.5);
    *y = from + (h.peak - from) * k;
}
}
