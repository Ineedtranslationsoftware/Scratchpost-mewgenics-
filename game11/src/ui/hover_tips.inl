constexpr const char* kHudTipForecastPick = "forecast_pick";
volatile LONG g_logged_hud_tip = 0;
volatile LONG g_logged_warn_tip = 0;

struct WarnTip {
    const char* name_key;
    const char* desc_key;
};
constexpr WarnTip kWallSwapTip = {"EABILITY_REAT_PATHOSHIFT_NAME", "EABILITY_REAT_PATHOSHIFT_TIP"};
constexpr WarnTip kLifeTip = {"EABILITY_REAT_HEARTPATH_NAME", "EABILITY_REAT_HEARTPATH_TIP"};
constexpr WarnTip kDropTip = {"EABILITY_REAT_AIRRAID_DROPWARN_NAME", "EABILITY_REAT_AIRRAID_DROPWARN_TIP"};

bool HoverMouse(float* x, float* y) {
    HWND window = g_overlay_dc ? WindowFromDC(g_overlay_dc) : nullptr;
    POINT mouse = {};
    if (!window || !GetCursorPos(&mouse) || !ScreenToClient(window, &mouse)) {
        return false;
    }
    *x = static_cast<float>(mouse.x);
    *y = static_cast<float>(mouse.y);
    return true;
}

bool ShowHudTip(const char* tip) {
    if (TextEquals(tip, kHudTipForecastPick)) {
        ForecastCaster* c = ForecastListCaster();
        if (!c || c->picked < 0 || c->picked >= c->count) {
            return false;
        }
        const bool crazy = ForecastModsOf(c->unit).crazy;
        return ForecastShowWeatherTooltip(crazy ? "CrazyWeather" : g_forecast.weathers[c->weathers[c->picked]].id,
                                          "reat_hud_forecast_pick");
    }
    char name_key[kIdBufSize], desc_key[kIdBufSize], id_text[kIdBufSize + 16];
    wsprintfA(name_key, "%s_NAME", tip);
    wsprintfA(desc_key, "%s_DESC", tip);
    wsprintfA(id_text, "reat_hud_%s", tip);
    const bool shown = ShowGameTooltipKeys(name_key, desc_key, id_text);
    if (shown) {
        LogOnce(&g_logged_hud_tip, kOwner, "hover tips: a readout showed its tooltip");
    }
    return shown;
}

bool HudTipsHover(float mx, float my) {
    if (g_mod_ui_shown_count == 0 || GetTickCount64() - g_mod_ui_shown_tick > 250) {
        return false;
    }
    for (int i = 0; i < g_mod_ui_shown_count; ++i) {
        const ModUiBox& box = g_mod_ui_shown[i];
        if (box.tip && mx >= box.x0 && mx < box.x1 && my >= box.y0 && my < box.y1) {
            return ShowHudTip(box.tip);
        }
    }
    return false;
}

const WarnTip* WarnTipAt(void* battle, const BoardPosition& t) {
    for (WallSwapBoard& b : g_wall_swap_boards) {
        if (!b.owner || !b.warned || b.level < 0 || b.battle != battle || WallSwapBoardOfCaster(b.owner) != &b) {
            continue;
        }
        static signed char next[kMaxWallSwapWalls][2];
        const int n = WallSwapLanding(b.level, g_wall_swap_levels[b.level].partner, next, nullptr, kMaxWallSwapWalls);
        for (int i = 0; i < n; ++i) {
            if (next[i][0] == t.x && next[i][1] == t.y) {
                return &kWallSwapTip;
            }
        }
    }
    for (LifeBoard& b : g_life_boards) {
        if (b.owner && b.battle == battle && t.x < b.width && t.y < b.height && FindLifeBoard(b.owner) == &b &&
            b.cells[t.y * kLifeMaxSide + t.x]) {
            return &kLifeTip;
        }
    }
    for (const DropPlan& p : g_drop_plans) {
        if (!p.caster || p.fired || p.battle != battle || !BulletUnitLive(p.caster, p.generation)) {
            continue;
        }
        for (int i = 0; i < p.count; ++i) {
            if (p.tiles[i][0] == t.x && p.tiles[i][1] == t.y) {
                return &kDropTip;
            }
        }
    }
    return nullptr;
}

bool WarnTipsHover(float mx, float my) {
    void* reference = g_panel_turn_unit;
    void* battle = reference ? ReadBattleKey(reference) : nullptr;
    if (!battle || !TacticalViewHeld()) {
        return false;
    }
    RECT rc = {};
    if (!g_forecast_window || !GetClientRect(g_forecast_window, &rc)) {
        return false;
    }
    ForecastCam cam = {};
    if (!ForecastReadCam(reference, rc.right - rc.left, rc.bottom - rc.top, &cam)) {
        return false;
    }
    for (int y = 0; y < cam.gh; ++y) {
        for (int x = 0; x < cam.gw; ++x) {
            const BoardPosition t{x, y};
            float xs[4], ys[4];
            if (!ForecastTileCorners(cam, t, xs, ys) || !ForecastPointInQuad(mx, my, xs, ys)) {
                continue;
            }
            if (t.x >= kSceneSide || t.y >= kSceneSide) {
                return false;
            }
            void* on_tile = FindCharacterAtPosition(reference, t);
            if (on_tile && !VisionUnitHidden(on_tile)) {
                return false;
            }
            const WarnTip* tip = WarnTipAt(battle, t);
            if (!tip) {
                return false;
            }
            char id_text[48];
            wsprintfA(id_text, "reat_warn_%d_%d", t.x, t.y);
            const bool shown = ShowGameTooltipKeys(tip->name_key, tip->desc_key, id_text);
            if (shown) {
                LogOnce(&g_logged_warn_tip, kOwner, "hover tips: a warned tile showed its tooltip");
            }
            return shown;
        }
    }
    return false;
}

bool HoverTipsAfterInput() {
    float mx = 0.0f, my = 0.0f;
    if (!CombatScreenUp() || !HoverMouse(&mx, &my)) {
        return false;
    }
    return HudTipsHover(mx, my) || WarnTipsHover(mx, my);
}
