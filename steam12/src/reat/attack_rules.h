#pragma once
namespace REAT { namespace Attacks {
constexpr int kCurveSpiral = 9;
constexpr double kCurveGoldenB = 0.30634896253003313;
constexpr double kCurveQuarterB = 2.8467336707411617;

constexpr double CurveB(int curl) {
    return curl >= kCurveSpiral ? kCurveGoldenB : (curl <= 0 ? 0.0 : kCurveQuarterB / curl);
}

constexpr int ScaleHit(int amount, int percent) {
    const int scaled = (amount * percent + 50) / 100;
    return scaled < 1 ? 1 : scaled;
}

constexpr bool ValidStep(int value) {
    return value == 0 || 90 % value == 0;
}

constexpr double Bow(double length, int percent) {
    const double bow = length * percent / 100.0;
    return bow < 0.4 ? 0.4 : (bow > 2.0 ? 2.0 : bow);
}

constexpr int CloserJump(int dx, int dy, int range, int best) {
    if ((dx < 0 ? -dx : dx) > range || (dy < 0 ? -dy : dy) > range) return 0;
    const int d2 = dx * dx + dy * dy;
    return d2 > 0 && d2 < best ? d2 : 0;
}
}}
