#pragma once
#include <cmath>
namespace REAT { namespace Attacks {
constexpr int kStepMax = 32;
constexpr double kStepPi = 3.14159265358979323846;
constexpr double kStepMaxLength = 60.0;
constexpr double kStepSub = 0.05;
constexpr int kStepMaxBounces = 8;

enum class StepKind { Forward, Turn, Arc };
enum class Walls { Stop, Bounce, Skip };

struct Step {
    StepKind kind;
    double angle;
    double length;
};

struct Steps {
    int count;
    Step step[kStepMax];
};

inline bool StepWordIs(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == 0 && *b == 0;
}

inline bool ParseStepNumber(const char* text, double low, double high, double* out) {
    if (!text || !*text) return false;
    bool negative = false;
    if (*text == '-') { negative = true; ++text; }
    double value = 0.0;
    int digits = 0;
    while (*text >= '0' && *text <= '9' && digits < 6) {
        value = value * 10.0 + (*text++ - '0');
        ++digits;
    }
    if (*text == '.') {
        ++text;
        double scale = 0.1;
        int decimals = 0;
        while (*text >= '0' && *text <= '9' && decimals < 9) {
            value += (*text++ - '0') * scale;
            scale *= 0.1;
            ++decimals;
        }
        if (!decimals) return false;
    }
    if (!digits || *text) return false;
    if (negative) value = -value;
    if (value < low || value > high) return false;
    *out = value;
    return true;
}

inline bool ParseSteps(const char* const* words, int count, Steps* out) {
    if (!out) return false;
    out->count = 0;
    double moved = 0.0;
    for (int i = 0; i < count;) {
        if (out->count >= kStepMax) return false;
        Step& step = out->step[out->count];
        double a = 0.0;
        double b = 0.0;
        const char* word = words[i];
        if (StepWordIs(word, "forward")) {
            if (i + 1 >= count || !ParseStepNumber(words[i + 1], 0.001, 20.0, &a)) return false;
            step = {StepKind::Forward, 0.0, a};
            moved += a;
            i += 2;
        } else if (StepWordIs(word, "left") || StepWordIs(word, "right")) {
            if (i + 1 >= count || !ParseStepNumber(words[i + 1], 0.001, 360.0, &a)) return false;
            const double sign = StepWordIs(word, "left") ? 1.0 : -1.0;
            step = {StepKind::Turn, sign * a * kStepPi / 180.0, 0.0};
            i += 2;
        } else if (StepWordIs(word, "arc")) {
            if (i + 2 >= count || !ParseStepNumber(words[i + 1], -1080.0, 1080.0, &a) || a == 0.0 ||
                !ParseStepNumber(words[i + 2], 0.001, 20.0, &b)) {
                return false;
            }
            step = {StepKind::Arc, a * kStepPi / 180.0, b};
            moved += b;
            i += 3;
        } else {
            return false;
        }
        ++out->count;
    }
    return out->count > 0 && moved > 0.0;
}

inline int StepFloor(double v) { return static_cast<int>(std::floor(v)); }

template <class Blocked, class Emit>
double WalkSteps(const Steps& steps, double x, double y, double heading, double length, Walls walls,
                 Blocked blocked, Emit emit) {
    if (steps.count <= 0 || length <= 0.0) return 0.0;
    if (length > kStepMaxLength) length = kStepMaxLength;
    auto stops = [&](int cx, int cy) {
        const int b = blocked(cx, cy);
        return b == 2 || (b == 1 && walls != Walls::Skip);
    };
    double flown = 0.0;
    double mirror = 1.0;
    int cx = StepFloor(x);
    int cy = StepFloor(y);
    if (!emit(x, y)) return 0.0;
    double since = 0.0;
    int bounces = 0;
    for (int i = 0; flown < length - 1e-9; i = (i + 1) % steps.count) {
        const Step& step = steps.step[i];
        if (step.kind == StepKind::Turn) {
            heading += mirror * step.angle;
            continue;
        }
        const double bend = step.kind == StepKind::Arc ? step.angle / step.length : 0.0;
        double rest = step.length;
        while (rest > 1e-9 && flown < length - 1e-9) {
            double d = kStepSub;
            if (d > rest) d = rest;
            if (d > length - flown) d = length - flown;
            const double h = heading + mirror * bend * d * 0.5;
            const double nx = x + std::cos(h) * d;
            const double ny = y + std::sin(h) * d;
            const int ncx = StepFloor(nx);
            const int ncy = StepFloor(ny);
            if ((ncx != cx || ncy != cy) && stops(ncx, ncy)) {
                if (walls != Walls::Bounce || ++bounces > kStepMaxBounces) {
                    emit(x, y);
                    return flown;
                }
                bool fx = ncx != cx;
                bool fy = ncy != cy;
                if (fx && fy) {
                    const bool bx = stops(ncx, cy);
                    const bool by = stops(cx, ncy);
                    if (bx && !by) fy = false;
                    else if (by && !bx) fx = false;
                }
                double hx = std::cos(heading);
                double hy = std::sin(heading);
                if (fx) hx = -hx;
                if (fy) hy = -hy;
                heading = std::atan2(hy, hx);
                if (fx != fy) mirror = -mirror;
                if (!emit(x, y)) return flown;
                since = 0.0;
                continue;
            }
            bounces = 0;
            cx = ncx;
            cy = ncy;
            heading += mirror * bend * d;
            x = nx;
            y = ny;
            rest -= d;
            flown += d;
            since += d;
            if (since >= (bend != 0.0 ? 0.1 : 1.0)) {
                if (!emit(x, y)) return flown;
                since = 0.0;
            }
        }
        if (!emit(x, y)) return flown;
        since = 0.0;
    }
    return flown;
}
}}
