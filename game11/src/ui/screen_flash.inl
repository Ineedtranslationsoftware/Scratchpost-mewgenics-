constexpr const char* kScreenFlashOwner = "ClassGimmicks.ScreenFlash";
constexpr ULONGLONG kScreenFlashFallbackMs = 600;

struct ScreenFlashState {
    ULONGLONG start;
    int peak;
    int ms;
    const void* armed;
    ULONGLONG armed_tick;
    int armed_peak;
    int armed_ms;
    const void* fired;
    ULONGLONG fired_tick;
    bool fired_alone;
    bool hold;
};
ScreenFlashState g_screen_flash = {};
volatile LONG g_screen_flash_logs = 0;

void ScreenFlashLog(const char* text) {
    if (InterlockedIncrement(&g_screen_flash_logs) <= 60) {
        Log(kScreenFlashOwner, text);
    }
}

void StartScreenFlash(const void* gon, int peak, int ms, bool alone) {
    ScreenFlashState& f = g_screen_flash;
    const ULONGLONG now = GetTickCount64();
    f.start = now;
    f.peak = peak;
    f.ms = ms;
    f.armed = nullptr;
    f.fired = gon;
    f.fired_tick = now;
    f.fired_alone = alone;
    f.hold = false;
    char text[128];
    wsprintfA(text, "screen flash %d%% for %d ms (%s)", peak, ms,
              alone ? "no clip callback: fired after the trigger" : "its clip started");
    ScreenFlashLog(text);
}

void ArmScreenFlash(const void* ability) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (k->screen_flash <= 0 || !CombatScreenUp()) {
        return;
    }
    ScreenFlashState& f = g_screen_flash;
    f.armed = k->gon;
    f.armed_tick = GetTickCount64();
    f.armed_peak = k->screen_flash;
    f.armed_ms = k->screen_flash_ms;
}

void ScreenFlashOnAnimation(const void* ability) {
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (k->screen_flash <= 0 || !CombatScreenUp()) {
        return;
    }
    ScreenFlashState& f = g_screen_flash;
    const ULONGLONG now = GetTickCount64();
    if (f.armed == k->gon) {
        char text[96];
        wsprintfA(text, "clip started %d ms after the trigger",
                  static_cast<int>(now - f.armed_tick));
        ScreenFlashLog(text);
    } else if (f.fired == k->gon && now - f.fired_tick < 3000) {
        if (f.fired_alone) {
            char text[128];
            wsprintfA(text, "clip started %d ms after the fallback flash (no second flash)",
                      static_cast<int>(now - f.fired_tick));
            ScreenFlashLog(text);
        }
        return;
    }
    StartScreenFlash(k->gon, k->screen_flash, k->screen_flash_ms, false);
}

void StartScreenFlashHold(const void* gon, int peak, int ms) {
    StartScreenFlash(gon, peak, ms, true);
    g_screen_flash.hold = true;
}

bool ScreenFlashVisible() {
    ScreenFlashState& f = g_screen_flash;
    const ULONGLONG now = GetTickCount64();
    if (f.armed && now - f.armed_tick >= kScreenFlashFallbackMs) {
        StartScreenFlash(f.armed, f.armed_peak, f.armed_ms, true);
    }
    if (!f.start) {
        return false;
    }
    if (now - f.start >= static_cast<ULONGLONG>(f.ms) || !CombatScreenUp()) {
        f.start = 0;
        return false;
    }
    return true;
}

void DrawScreenFlash(int width, int height) {
    const ScreenFlashState& f = g_screen_flash;
    const float t = static_cast<float>(GetTickCount64() - f.start);
    const float rise = 40.0f;
    float a = 1.0f;
    if (t < rise) {
        a = t / rise;
    } else if (f.hold) {
        a = 1.0f;
    } else {
        const float u = (t - rise) / (f.ms - rise > 1.0f ? f.ms - rise : 1.0f);
        a = u >= 1.0f ? 0.0f : 0.5f * (1.0f + std::cos(3.14159265f * u));
    }
    const OverlayColor white = {0.980f, 0.976f, 0.953f, a * f.peak / 100.0f};
    GradientRect(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), white, white,
                 white, white);
}
