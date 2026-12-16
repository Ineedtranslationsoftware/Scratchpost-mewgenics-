#pragma once
#include <cmath>

namespace house_box {
constexpr double kHalf = 0.5;
constexpr double kGravity = 24.0;
constexpr double kBounce = 0.32;
constexpr double kGrip = 0.45;
constexpr double kInertia = 2.0 * kHalf * kHalf / 3.0 * 1.0;
constexpr double kStep = 1.0 / 240.0;
constexpr int kMaxPlayers = 4;
constexpr int kScraps = 18;
constexpr double kReach = 1.55;
constexpr double kReachUp = 1.9;
constexpr double kScrapSeconds = 7.0;

struct Scrap {
    double x, y, vx, vy, angle, spin;
    int piece;
};
struct Box {
    double x, y, vx, vy, angle, spin;
    double left, right, floor, top;
    double health, full;
    double left_over;
    double knock;
    bool burst;
    double since;
    Scrap scraps[kScraps];
};
enum Stage { Notice, Come, Ready, Swat, Watch, Done };
struct Player {
    Stage stage;
    double time, wait;
    double x, y;
    bool struck;
    int swats;
    double fun;
};

template <class Roll> double Between(Roll& roll, double a, double b) { return a + (b - a) * roll(1001) / 1000.0; }

inline double Limit(double v, double most) { return v > most ? most : v < -most ? -most : v; }

template <class Roll> Box Drop(double x, double y, double left, double right, double floor, double top, Roll& roll) {
    Box b = {};
    b.x = x;
    b.y = y;
    b.left = left;
    b.right = right;
    b.floor = floor;
    b.top = top;
    b.angle = Between(roll, -0.6, 0.6);
    b.spin = Between(roll, -2.0, 2.0);
    b.full = b.health = Between(roll, 9.0, 15.0);
    return b;
}

inline void Push(Box& b, double px, double py, double jx, double jy) {
    b.vx += jx;
    b.vy += jy;
    b.spin += (px * jy - py * jx) / kInertia;
}

inline void Corner(Box& b, double px, double py, double nx, double ny, double deep) {
    const double vx = b.vx - b.spin * py, vy = b.vy + b.spin * px;
    const double into = vx * nx + vy * ny;
    b.x += nx * deep * 0.4;
    b.y += ny * deep * 0.4;
    if (into >= 0.0) return;
    const double pn = px * ny - py * nx;
    const double j = -(1.0 + (into < -1.2 ? kBounce : 0.0)) * into / (1.0 + pn * pn / kInertia);
    const double tx = -ny, ty = nx, along = vx * tx + vy * ty, pt = px * ty - py * tx;
    double f = -along / (1.0 + pt * pt / kInertia);
    const double most = kGrip * j;
    f = f > most ? most : f < -most ? -most : f;
    Push(b, px, py, nx * j + tx * f, ny * j + ty * f);
    if (-into > b.knock) b.knock = -into;
}

template <class Roll> void Burst(Box& b, Roll& roll) {
    b.burst = true;
    b.since = 0.0;
    for (int i = 0; i < kScraps; ++i) {
        Scrap& s = b.scraps[i];
        const double turn = 6.2832 * i / kScraps + Between(roll, -0.2, 0.2), out = Between(roll, 2.0, 7.0);
        s.x = b.x + std::cos(turn) * 0.25;
        s.y = b.y + std::sin(turn) * 0.25;
        s.vx = std::cos(turn) * out + b.vx * 0.4;
        s.vy = std::sin(turn) * out + 3.5 + b.vy * 0.3;
        s.angle = Between(roll, 0.0, 360.0);
        s.spin = Between(roll, -720.0, 720.0);
        s.piece = i % 12;
    }
}

template <class Roll> void StepBox(Box& b, double dt, Roll& roll) {
    b.knock = 0.0;
    b.left_over += dt;
    if (b.burst) b.since += dt;
    for (; b.left_over >= kStep; b.left_over -= kStep) {
        if (b.burst) {
            for (Scrap& s : b.scraps) {
                s.vy -= kGravity * kStep;
                s.vx -= s.vx * 1.5 * kStep;
                if (s.vy < -6.0) s.vy = -6.0;
                s.x += s.vx * kStep;
                s.y += s.vy * kStep;
                s.angle += s.spin * kStep;
                if (s.x < b.left || s.x > b.right) {
                    s.x = s.x < b.left ? b.left : b.right;
                    s.vx *= -0.4;
                }
                if (s.y < b.floor) {
                    s.y = b.floor;
                    s.vy = s.vy < -1.5 ? -s.vy * 0.25 : 0.0;
                    s.vx *= 0.6;
                    s.spin *= 0.5;
                }
            }
            continue;
        }
        b.vy -= kGravity * kStep;
        b.x += b.vx * kStep;
        b.y += b.vy * kStep;
        b.angle += b.spin * kStep;
        b.spin -= b.spin * 0.6 * kStep;
        const double c = std::cos(b.angle), s = std::sin(b.angle);
        for (int k = 0; k < 4; ++k) {
            const double lx = k & 1 ? kHalf : -kHalf, ly = k & 2 ? kHalf : -kHalf;
            const double px = lx * c - ly * s, py = lx * s + ly * c;
            if (b.y + py < b.floor) Corner(b, px, py, 0.0, 1.0, b.floor - b.y - py);
            if (b.y + py > b.top) Corner(b, px, py, 0.0, -1.0, b.y + py - b.top);
            if (b.x + px < b.left) Corner(b, px, py, 1.0, 0.0, b.left - b.x - px);
            if (b.x + px > b.right) Corner(b, px, py, -1.0, 0.0, b.x + px - b.right);
        }
    }
    if (!b.burst && b.knock > 9.0) b.health -= (b.knock - 9.0) * 0.12;
    if (!b.burst && b.health <= 0.0) Burst(b, roll);
}

inline bool InReach(const Box& b, double x, double y) {
    return std::abs(b.x - x) <= kReach && b.y >= y - 0.3 && b.y <= y + kReachUp;
}

template <class Roll> Player Joins(double x, double y, Roll& roll) {
    Player p = {};
    p.stage = Notice;
    p.wait = Between(roll, 0.1, 1.0);
    p.x = x;
    p.y = y;
    p.fun = Between(roll, 12.0, 30.0);
    return p;
}

inline void Enter(Player& p, Stage stage, double wait) {
    p.stage = stage;
    p.time = 0.0;
    p.wait = wait;
}

template <class Roll> bool StepPlayer(Player& p, Box& b, double dt, double hit_at, Roll& roll) {
    const Stage was = p.stage;
    p.time += dt;
    p.fun -= dt;
    const bool reach = InReach(b, p.x, p.y);
    if (b.burst && p.stage != Watch && p.stage != Swat && p.stage != Done) {
        Enter(p, Watch, Between(roll, 1.0, 2.5));
        return true;
    }
    switch (p.stage) {
    case Notice:
        if (p.time >= p.wait) Enter(p, Come, 4.0);
        break;
    case Come:
        if (reach) Enter(p, Ready, Between(roll, 0.15, 0.9));
        else if (p.time >= p.wait) Enter(p, p.fun > 0.0 ? Watch : Done, Between(roll, 0.8, 2.0));
        break;
    case Ready:
        if (!reach) Enter(p, Come, 4.0);
        else if (p.time >= p.wait || std::abs(b.vx) > 2.5) {
            p.struck = false;
            Enter(p, Swat, hit_at + 0.45);
        }
        break;
    case Swat:
        if (!p.struck && p.time >= hit_at) {
            p.struck = true;
            if (reach && !b.burst) {
                const double side = b.x >= p.x ? 1.0 : -1.0;
                Push(b, -side * kHalf, Between(roll, -0.35, 0.35), side * Between(roll, 3.5, 8.5) - b.vx * 0.5,
                     Between(roll, 2.5, 7.0));
                b.vx = Limit(b.vx, 11.0);
                b.vy = Limit(b.vy, 10.0);
                b.spin = Limit(b.spin, 14.0);
                b.health -= Between(roll, 0.7, 1.5);
                ++p.swats;
            }
        }
        if (p.time >= p.wait) {
            if (b.burst) Enter(p, Watch, Between(roll, 1.0, 2.5));
            else if (p.fun <= 0.0) Enter(p, Done, 0.0);
            else if (roll(100) < 70) Enter(p, Come, 4.0);
            else Enter(p, Watch, Between(roll, 0.6, 2.0));
        }
        break;
    case Watch:
        if (p.time >= p.wait) Enter(p, b.burst || p.fun <= 0.0 ? Done : Come, 4.0);
        break;
    case Done:
        break;
    }
    return p.stage != was;
}
}
