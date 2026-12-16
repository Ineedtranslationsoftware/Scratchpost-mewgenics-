constexpr int kHouseWorldCameraOffset = 0x58;
constexpr double kHouseCameraYardLeft = 4.0;
constexpr double kHouseCameraYardRight = 9.0;
constexpr double kHouseCameraYardY = 2.0;
constexpr int kHouseCameraBoundsOffset = 0x68;
constexpr int kHouseNativeFocusOffset = 0x88;
constexpr int kHouseCameraSnapOffset = 0xB2;
constexpr double kHouseCameraMinScale = 0.25;

struct HouseCameraView {
    double x, y, sx, sy;
};

struct HouseCameraBounds {
    double left, right, bottom, top;
};

struct HouseCameraInputState {
    void* house;
    void* camera;
    void* focus;
    bool ready, reset;
    HWND capture;
    POINT last;
    HouseCameraView overview;
    double x, y;
    double scale = 1.0;
    double max_scale = 1.0;
    bool free;
    double measured_scale = 1.0;
    double virtual_x, virtual_y;
    double inverse[4];
    double seen_left, seen_right, seen_bottom, seen_top;
    bool seen_ok;
};
HouseCameraInputState g_house_camera = {};
volatile LONG g_logged_house_camera = 0;

bool HouseCameraCustom() {
    return g_house_camera.scale != 1.0 || g_house_camera.free;
}

void HouseCameraBeforeUpdate(void* house) {
    if (!g_house_rooms.ready || !house || !IsWritableAddress(static_cast<char*>(house) + kHouseNativeFocusOffset, 8) ||
        !IsWritableAddress(static_cast<char*>(house) + kHouseCameraSnapOffset, 1)) {
        return;
    }
    *reinterpret_cast<void**>(static_cast<char*>(house) + kHouseNativeFocusOffset) = nullptr;
    static_cast<char*>(house)[kHouseCameraSnapOffset] = 1;
}

void EndHouseCameraDrag() {
    HWND capture = g_house_camera.capture;
    g_house_camera.capture = nullptr;
    if (capture && GetCapture() == capture) {
        ReleaseCapture();
    }
}

bool ReadHouseCameraView(const void* node, HouseCameraView* view) {
    return ReadAt(node, 0x80, &view->x) && ReadAt(node, 0x88, &view->y) &&
           ReadAt(node, 0x98, &view->sx) && ReadAt(node, 0xA0, &view->sy) &&
           std::isfinite(view->x) && std::isfinite(view->y) &&
           std::isfinite(view->sx) && std::isfinite(view->sy) && view->sx > 0.0 && view->sy > 0.0;
}

void WriteHouseCameraView(char* node, const HouseCameraView& view) {
    *reinterpret_cast<double*>(node + 0x38) = *reinterpret_cast<double*>(node + 0x80) = view.x;
    *reinterpret_cast<double*>(node + 0x40) = *reinterpret_cast<double*>(node + 0x88) = view.y;
    *reinterpret_cast<double*>(node + 0x50) = *reinterpret_cast<double*>(node + 0x98) = view.sx;
    *reinterpret_cast<double*>(node + 0x58) = *reinterpret_cast<double*>(node + 0xA0) = view.sy;
}

double HouseCameraClamp(double value, double lo, double hi) {
    return value < lo ? lo : (value > hi ? hi : value);
}

void ClampHouseCameraPosition(void* house) {
    auto& s = g_house_camera;
    HouseCameraBounds bounds = {};
    if (!ReadAt(house, kHouseCameraBoundsOffset, &bounds) ||
        !std::isfinite(bounds.left) || !std::isfinite(bounds.right) || bounds.left >= bounds.right ||
        !std::isfinite(bounds.bottom) || !std::isfinite(bounds.top) || bounds.bottom >= bounds.top) {
        return;
    }
    if (g_house_rooms.house == house && g_house_rooms.room_count > 0) {
        double rooms_right = -1e30;
        for (int i = 0; i < g_house_rooms.room_count; ++i) {
            const auto& room = g_house_rooms.rooms[i];
            if (room.x < bounds.left) bounds.left = room.x;
            if (room.x + room.width > rooms_right) rooms_right = room.x + room.width;
            if (room.y < bounds.bottom) bounds.bottom = room.y;
            if (room.y + room.height > bounds.top) bounds.top = room.y + room.height;
        }
        bounds.right = rooms_right + kHouseCameraYardRight;
    }
    bounds.left -= kHouseCameraYardLeft;
    bounds.bottom -= kHouseCameraYardY;
    bounds.top += kHouseCameraYardY;
    if (!s.seen_ok || !(s.measured_scale > 0.0)) {
        s.x = HouseCameraClamp(s.x, bounds.left, bounds.right);
        s.y = HouseCameraClamp(s.y, bounds.bottom, bounds.top);
        return;
    }
    const double k = s.scale / s.measured_scale;
    const double l = s.seen_left * k, r = s.seen_right * k, b = s.seen_bottom * k, t = s.seen_top * k;
    s.x = r - l >= bounds.right - bounds.left ? (bounds.left + bounds.right - l - r) * 0.5
                                               : HouseCameraClamp(s.x, bounds.left - l, bounds.right - r);
    s.y = t - b >= bounds.top - bounds.bottom ? (bounds.bottom + bounds.top - b - t) * 0.5
                                               : HouseCameraClamp(s.y, bounds.bottom - b, bounds.top - t);
}

bool MeasureHouseCamera(void* camera, const HouseCameraView& view) {
    auto& s = g_house_camera;
    alignas(16) float m[16] = {};
    g_camera_matrix(camera, m);
    const double w = m[15];
    if (!std::isfinite(w) || std::abs(w) < 1e-6 || std::abs(m[3]) > 1e-6 || std::abs(m[7]) > 1e-6) {
        return false;
    }
    const double a = m[0] / w, b = m[4] / w, c = m[1] / w, d = m[5] / w;
    const double determinant = a * d - b * c;
    if (!std::isfinite(determinant) || std::abs(determinant) < 1e-8) {
        return false;
    }
    s.virtual_x = a * view.x + b * view.y + m[12] / w;
    s.virtual_y = c * view.x + d * view.y + m[13] / w;
    if (!std::isfinite(s.virtual_x) || !std::isfinite(s.virtual_y)) {
        return false;
    }
    s.inverse[0] = d / determinant;
    s.inverse[1] = -b / determinant;
    s.inverse[2] = -c / determinant;
    s.inverse[3] = a / determinant;
    s.measured_scale = s.scale;
    struct { float left, right, bottom, top; } range = {};
    s.seen_ok = false;
    if (ReadAt(reinterpret_cast<const void*>(g_game_base), kVirtualScreenRangeRva, &range) &&
        range.right != range.left && range.bottom != range.top) {
        double xs[2], ys[2];
        const double vx[2] = {range.left, range.right}, vy[2] = {range.top, range.bottom};
        for (int i = 0; i < 2; ++i) {
            xs[i] = s.inverse[0] * (vx[i] - s.virtual_x) + s.inverse[1] * (vy[i] - s.virtual_y);
            ys[i] = s.inverse[2] * (vx[i] - s.virtual_x) + s.inverse[3] * (vy[i] - s.virtual_y);
        }
        s.seen_left = xs[0] < xs[1] ? xs[0] : xs[1];
        s.seen_right = xs[0] < xs[1] ? xs[1] : xs[0];
        s.seen_bottom = ys[0] < ys[1] ? ys[0] : ys[1];
        s.seen_top = ys[0] < ys[1] ? ys[1] : ys[0];
        s.seen_ok = std::isfinite(s.seen_left) && std::isfinite(s.seen_right) && std::isfinite(s.seen_bottom) &&
                    std::isfinite(s.seen_top) && s.seen_right > s.seen_left && s.seen_top > s.seen_bottom;
    }
    double bx0 = 1e30, bx1 = -1e30, by0 = 1e30, by1 = -1e30;
    for (int i = 0; i < g_house_rooms.room_count; ++i) {
        const auto& r = g_house_rooms.rooms[i];
        if (r.x < bx0) bx0 = r.x;
        if (r.x + r.width > bx1) bx1 = r.x + r.width;
        if (r.y < by0) by0 = r.y;
        if (r.y + r.height > by1) by1 = r.y + r.height;
    }
    if (bx1 > bx0 && by1 > by0 && s.overview.sx > 0.0 && s.overview.sy > 0.0 &&
        ReadAt(reinterpret_cast<const void*>(g_game_base), kVirtualScreenRangeRva, &range) &&
        range.right != range.left && range.bottom != range.top) {
        const double fit_x = std::abs(a * view.sx) * (bx1 - bx0 + 2.0) / std::abs(range.right - range.left);
        const double fit_y = std::abs(d * view.sy) * (by1 - by0 + 2.0) / std::abs(range.bottom - range.top);
        const double fit = (fit_x / s.overview.sx > fit_y / s.overview.sy ? fit_x / s.overview.sx : fit_y / s.overview.sy);
        s.max_scale = std::isfinite(fit) && fit > 1.0 ? (fit < 4.0 ? fit : 4.0) : 1.0;
    }
    return true;
}

void HouseCameraUpdate(void* house) {
    auto& s = g_house_camera;
    if (!g_house_rooms.ready || !HouseScreenUp()) {
        s.ready = false;
        EndHouseCameraDrag();
        return;
    }
    void* camera = nullptr;
    void* focus = nullptr;
    char* node = nullptr;
    HouseCameraView view = {};
    if (!CameraAnchorReady() || !ReadAt(house, kHouseWorldCameraOffset, &camera) || !ComponentActive(camera) ||
        !ReadAt(camera, 0x38, &node) || !ReadAt(house, kHouseNativeFocusOffset, &focus) ||
        !IsWritableAddress(node, 0xA8) || !ReadHouseCameraView(node, &view)) {
        s.ready = false;
        EndHouseCameraDrag();
        return;
    }
    if (s.house != house || s.camera != camera || s.focus != focus) {
        EndHouseCameraDrag();
        s = {};
        s.house = house;
        s.camera = camera;
        s.focus = focus;
    }
    if (s.reset) {
        view = s.overview;
        WriteHouseCameraView(node, view);
        s.reset = false;
    }
    if (HouseCameraCustom()) {
        ClampHouseCameraPosition(house);
        view = {s.x, s.y, s.overview.sx * s.scale, s.overview.sy * s.scale};
        WriteHouseCameraView(node, view);
        LogOnce(&g_logged_house_camera, kOwner, "house_camera: wheel zoom active");
    } else {
        s.overview = view;
        s.x = view.x;
        s.y = view.y;
    }
    s.ready = MeasureHouseCamera(camera, view);
    if (!s.ready) {
        s.scale = 1.0;
        s.free = false;
        EndHouseCameraDrag();
    }
}

bool HouseMouseVirtual(HWND window, POINT pt, bool outside, double* x, double* y) {
    RECT rect = {};
    struct { float left, right, bottom, top; } range = {};
    const void* app = nullptr;
    int bx = 0, by = 0;
    if (!GetClientRect(window, &rect) ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), kVirtualScreenRangeRva, &range) ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), kAppGlobalRva, &app) ||
        !ReadAt(app, kAppBorderXOffset, &bx) || !ReadAt(app, kAppBorderYOffset, &by)) {
        return false;
    }
    const int width = rect.right - rect.left - 2 * bx;
    const int height = rect.bottom - rect.top - 2 * by;
    if (width <= 0 || height <= 0 ||
        (!outside && (pt.x < bx || pt.y < by || pt.x >= bx + width || pt.y >= by + height))) {
        return false;
    }
    *x = range.left + (range.right - range.left) * (pt.x - bx) / width;
    *y = range.top + (range.bottom - range.top) * (pt.y - by) / height;
    return std::isfinite(*x) && std::isfinite(*y);
}

void HouseCameraPanVirtual(double dx, double dy, double weight) {
    auto& s = g_house_camera;
    const double ratio = s.scale / s.measured_scale * weight;
    s.x += (s.inverse[0] * dx + s.inverse[1] * dy) * ratio;
    s.y += (s.inverse[2] * dx + s.inverse[3] * dy) * ratio;
}

bool HouseCameraInput(HWND window, UINT message, WPARAM w, LPARAM l) {
    auto& s = g_house_camera;
    if (s.capture) {
        if (message == WM_MBUTTONUP) {
            EndHouseCameraDrag();
            return true;
        }
        if (message == WM_CAPTURECHANGED || message == WM_CANCELMODE || message == WM_KILLFOCUS ||
            message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN) {
            EndHouseCameraDrag();
            return false;
        }
    }
    if (message != WM_MOUSEWHEEL && message != WM_MBUTTONDOWN && message != WM_MOUSEMOVE) {
        return false;
    }
    if (!g_setting_house_zoom_camera || !s.ready || !HouseScreenUp() || NpcMapOpen()) {
        EndHouseCameraDrag();
        return false;
    }
    POINT pt = {static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l))};
    if (message == WM_MOUSEWHEEL && !(LOWORD(w) & (MK_LBUTTON | MK_RBUTTON))) {
        double x = 0.0, y = 0.0;
        if (!ScreenToClient(window, &pt) || !HouseMouseVirtual(window, pt, false, &x, &y)) {
            return false;
        }
        const double steps = GET_WHEEL_DELTA_WPARAM(w) / static_cast<double>(WHEEL_DELTA);
        const double next = HouseCameraClamp(s.scale * std::pow(1.20, -steps), kHouseCameraMinScale,
                                             s.max_scale > 1.0 ? s.max_scale : 1.0);
        if (std::abs(next - 1.0) < 1e-6) {
            if (HouseCameraCustom()) {
                s.reset = true;
                s.scale = 1.0;
                s.free = false;
                s.x = s.overview.x;
                s.y = s.overview.y;
                EndHouseCameraDrag();
            }
        } else if (std::abs(next - s.scale) > 1e-9) {
            s.reset = false;
            HouseCameraPanVirtual(x - s.virtual_x, y - s.virtual_y, 1.0 - next / s.scale);
            s.scale = next;
        }
        return true;
    }
    if (message == WM_MBUTTONDOWN && !(w & (MK_LBUTTON | MK_RBUTTON))) {
        double x = 0.0, y = 0.0;
        if (!HouseMouseVirtual(window, pt, false, &x, &y)) {
            return false;
        }
        s.capture = window;
        s.last = pt;
        SetCapture(window);
        if (GetCapture() != window) {
            s.capture = nullptr;
        }
        return s.capture != nullptr;
    }
    if (message == WM_MOUSEMOVE && s.capture == window) {
        double x = 0.0, y = 0.0, last_x = 0.0, last_y = 0.0;
        if (HouseMouseVirtual(window, pt, true, &x, &y) &&
            HouseMouseVirtual(window, s.last, true, &last_x, &last_y)) {
            if (!HouseCameraCustom()) {
                s.x = s.overview.x;
                s.y = s.overview.y;
            }
            s.free = true;
            HouseCameraPanVirtual(x - last_x, y - last_y, -1.0);
        }
        s.last = pt;
    }
    return false;
}
