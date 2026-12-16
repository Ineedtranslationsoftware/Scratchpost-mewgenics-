constexpr ULONGLONG kBadgeOpenMs = 180;

bool BrainBadgeLive(const BrainState& s) {
    return s.brain && s.rule >= 0 && s.rule < g_brain_rule_count &&
           g_brain_rules[s.rule].badges && CharacterGenerationIs(s.brain, s.generation) &&
           !UnitIsDead(s.brain);
}

bool BrainBadgesVisible() {
    if (g_brain_rule_count == 0 || !CombatScreenUp()) {
        return false;
    }
    for (const BrainState& s : g_brains) {
        if (BrainBadgeLive(s)) {
            return true;
        }
    }
    return false;
}

void BadgeRect(float x, float y, float w, float h, OverlayColor c) {
    GradientRect(x, y, w, h, c, c, c, c);
}

void BadgeImageFrame(const OverlayImage* image, int frame, int frames, float x, float y, float w,
                     float h, OverlayColor tint) {
    const float u0 = static_cast<float>(frame) / frames;
    const float u1 = static_cast<float>(frame + 1) / frames;
    const OverlayPoint tl = {x, y, u0, 0.0f, tint};
    const OverlayPoint tr = {x + w, y, u1, 0.0f, tint};
    const OverlayPoint br = {x + w, y + h, u1, 1.0f, tint};
    const OverlayPoint bl = {x, y + h, u0, 1.0f, tint};
    if (SwfUiImageQuad(image, tl, tr, br, bl)) {
        return;
    }
    OverlayTexturedTriangle(image->texture, tl, tr, br);
    OverlayTexturedTriangle(image->texture, tl, br, bl);
}

void DrawBrainWeapon(BrainState& s, int width, int height) {
    const BrainRule& rule = g_brain_rules[s.rule];
    int index = -1;
    if (!s.active || !s.weapon_icon[0] || FindShellState(s.active, &index) != &s || index < 0 ||
        !ShellLive(s.shells[index]) || s.shells[index].asleep) {
        return;
    }
    UnitAnchor at = {};
    const OverlayImage* image = FindOverlayImage(s.weapon_icon);
    if (!image || !(UnitCameraAnchor(s.active, width, height, &at) ||
                    UnitScreenAnchor(s.active, width, height, &at))) {
        return;
    }
    const int frames = rule.icon_frames;
    const int fw = image->width / frames;
    const int fh = image->height;
    if (fw <= 0 || fh <= 0) {
        return;
    }
    int scale = static_cast<int>(at.tile_w * 0.5f / fw + 0.5f);
    scale = scale < 1 ? 1 : scale;
    const float p = static_cast<float>(scale);
    const float w = (fw + 6) * p;
    const float full_h = (fh + 6) * p;
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG age = now - s.weapon_tick;
    const float open = age >= kBadgeOpenMs ? 1.0f : static_cast<float>(age) / kBadgeOpenMs;
    float h = std::floor(full_h * open);
    h = h < p ? p : h;
    const float bob = std::floor(std::sin((now % 2400) / 2400.0f * 6.2831853f) * p * 1.5f + 0.5f);
    const float cx = std::floor(at.x);
    const float mid = std::floor(at.y - at.tile_w * rule.weapon_y / 100.0f - full_h * 0.5f) + bob;
    const float x = cx - std::floor(w * 0.5f);
    const float y = mid - std::floor(h * 0.5f);
    const float sx = w / 81.0f;
    const float sy = h / 32.0f;
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    auto screen_picture = [&](const char* file) {
        const OverlayImage* picture = FindOverlayImage(file);
        if (!picture) {
            return false;
        }
        OverlayImageRect(picture, x - (kHudMargin + 2.0f) * sx, y - (kHudMargin + 2.0f) * sy,
                         picture->width / kHudPpu * sx, picture->height / kHudPpu * sy, white);
        return true;
    };
    if (!screen_picture("ui/TaintedTinkerer/tv_badge.png")) {
        BadgeRect(x, y, w, h, {0.07f, 0.09f, 0.08f, 0.9f});
    }
    if (open < 1.0f) {
        BadgeRect(x, y + std::floor(h * 0.5f) - p, w, 2 * p, {0.98f, 0.92f, 0.60f, 0.95f});
        return;
    }
    const int frame = static_cast<int>((now / 110) % static_cast<ULONGLONG>(frames));
    BadgeImageFrame(image, frame, frames, x + 3 * p, y + 3 * p, fw * p, fh * p, white);
    screen_picture("ui/TaintedTinkerer/tv_badge_glass.png");
}

void DrawBrainBadges(int width, int height) {
    for (BrainState& s : g_brains) {
        if (BrainBadgeLive(s)) {
            DrawBrainWeapon(s, width, height);
        }
    }
}
