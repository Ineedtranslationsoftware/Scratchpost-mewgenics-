constexpr std::uint32_t kCameraMatrixRva = 0x9785E0;
constexpr unsigned char kExpectedCameraMatrixPrologue[] = {
    0x48, 0x8B, 0xC4, 0x53, 0x48, 0x81, 0xEC, 0x20, 0x01, 0x00, 0x00,
};
constexpr std::uint32_t kVirtualScreenRangeRva = 0x13C5C04;
constexpr std::uint32_t kAppGlobalRva = 0x13C4A30;
constexpr int kAppBorderXOffset = 0xE98;
constexpr int kAppBorderYOffset = 0xE9C;
constexpr int kCameraComponentType = 7;
constexpr int kRendererComponentType = 6;
constexpr float kBoardIsoScale = 0.894427191f;
using CameraMatrixFn = float*(__fastcall*)(void* camera, float* out);
CameraMatrixFn g_camera_matrix = nullptr;
int g_camera_matrix_state = 0;
volatile LONG g_camera_anchor_logs = 0;

bool CameraAnchorReady() {
    if (g_camera_matrix_state == 0) {
        g_camera_matrix_state =
            g_game_base && PrologueMatches(g_game_base, kCameraMatrixRva,
                                           kExpectedCameraMatrixPrologue,
                                           sizeof(kExpectedCameraMatrixPrologue))
                ? 1
                : -1;
        if (g_camera_matrix_state > 0) {
            g_camera_matrix = reinterpret_cast<CameraMatrixFn>(g_game_base + kCameraMatrixRva);
        } else {
            Log(kOwner, "camera anchor: camera matrix bytes did not match; board calibration used");
        }
    }
    return g_camera_matrix_state > 0;
}

bool ComponentList(void* world, int type, void* const** items, int* count) {
    char* lists = nullptr;
    if (!ReadAt(world, 0x18, &lists)) {
        return false;
    }
    char* entry = lists + type * 0x10;
    if (!ReadAt(entry, 0x04, count) || !ReadAt(entry, 0x08, items) || *count <= 0 ||
        *count > 100000 || !IsReadableAddress(*items, *count * sizeof(void*))) {
        return false;
    }
    return true;
}

bool ComponentActive(void* component) {
    unsigned char enabled = 0, dead = 1, live = 0;
    return component && ReadAt(component, 0x10, &enabled) && ReadAt(component, 0x0F, &dead) &&
           ReadAt(component, 0x0E, &live) && enabled && !dead && live;
}

void* UnitRenderer(void* unit, int* matches) {
    *matches = 0;
    void* entity = nullptr;
    void* world = nullptr;
    void* const* items = nullptr;
    int count = 0;
    if (!ReadAt(unit, 0x18, &entity) || !ReadAt(entity, 0x08, &world) ||
        !ComponentList(world, kRendererComponentType, &items, &count)) {
        return nullptr;
    }
    void* found = nullptr;
    for (int i = 0; i < count; ++i) {
        void* owner = nullptr;
        if (!items[i] || !ReadAt(items[i], 0x18, &owner) || owner != entity ||
            !ComponentActive(items[i])) {
            continue;
        }
        ++*matches;
        if (!found) {
            found = items[i];
        }
    }
    return found;
}

void* CameraForRenderer(void* renderer, int* camera_count) {
    *camera_count = 0;
    void* entity = nullptr;
    void* world = nullptr;
    int layer = 0;
    if (!ReadAt(renderer, 0x18, &entity) || !ReadAt(entity, 0x08, &world) ||
        !ReadAt(renderer, 0x54, &layer) || layer < 0 || layer > 4096) {
        return nullptr;
    }
    int count = 0;
    void* const* cameras = nullptr;
    if (!ComponentList(world, kCameraComponentType, &cameras, &count) || count > 64) {
        return nullptr;
    }
    *camera_count = count;
    for (int i = 0; i < count; ++i) {
        void* camera = cameras[i];
        const unsigned int* bits = nullptr;
        if (!ComponentActive(camera) || !ReadAt(camera, 0xC8, &bits) ||
            !IsReadableAddress(bits + (layer >> 5), sizeof(unsigned int))) {
            continue;
        }
        if ((bits[layer >> 5] >> (layer & 31)) & 1u) {
            return camera;
        }
    }
    return nullptr;
}

bool VirtualToWindow(float vx, float vy, int width, int height, float* px, float* py,
                     float* px_per_virtual) {
    float range[4] = {};
    void* app = nullptr;
    int border_x = 0, border_y = 0;
    if (!IsReadableAddress(reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva),
                           sizeof(range)) ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), kAppGlobalRva, &app) ||
        !ReadAt(app, kAppBorderXOffset, &border_x) || !ReadAt(app, kAppBorderYOffset, &border_y)) {
        return false;
    }
    MemoryCopyBytes(range, reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva),
                    sizeof(range));
    const float spanx = range[1] - range[0];
    const float spany = range[3] - range[2];
    const float inner_w = static_cast<float>(width - 2 * border_x);
    const float inner_h = static_cast<float>(height - 2 * border_y);
    if (spanx == 0.0f || spany == 0.0f || inner_w <= 0.0f || inner_h <= 0.0f) {
        return false;
    }
    *px = border_x + (vx - range[0]) / spanx * inner_w;
    *py = border_y + (vy - range[2]) / spany * inner_h;
    const float sx = inner_w / (spanx < 0 ? -spanx : spanx);
    const float sy = inner_h / (spany < 0 ? -spany : spany);
    *px_per_virtual = sx < sy ? sx : sy;
    return true;
}

void LogCameraAnchor(void* unit, void* renderer, void* transform, void* camera, int cameras,
                     const float* m, float vx, float vy, float px, float py, int width,
                     int height, int renderers) {
    if (!g_log || InterlockedIncrement(&g_camera_anchor_logs) > 6) {
        return;
    }
    float range[4] = {};
    void* app = nullptr;
    int bx = 0, by = 0;
    if (IsReadableAddress(reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva),
                          sizeof(range))) {
        MemoryCopyBytes(range, reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva),
                        sizeof(range));
    }
    ReadAt(reinterpret_cast<const void*>(g_game_base), kAppGlobalRva, &app);
    ReadAt(app, kAppBorderXOffset, &bx);
    ReadAt(app, kAppBorderYOffset, &by);
    double tx = 0, ty = 0, tz = 0, nx = 0, ny = 0, nz = 0, zoom = 0;
    void* node = nullptr;
    ReadAt(transform, 0x80, &tx);
    ReadAt(transform, 0x88, &ty);
    ReadAt(transform, 0x90, &tz);
    ReadAt(unit, 0x38, &node);
    ReadAt(node, 0x80, &nx);
    ReadAt(node, 0x88, &ny);
    ReadAt(node, 0x90, &nz);
    ReadAt(camera, 0x168, &zoom);
    UnitAnchor grid = {};
    UnitScreenAnchor(unit, width, height, &grid);
    char text[600];
    wsprintfA(text,
              "camera anchor: window %dx%d bars %d,%d virtual x %d..%d y %d..%d | renderers %d cameras %d, "
              "zoom x1000 %d | renderer %p transform %p (x1000 %d,%d,%d) node %p (x1000 %d,%d,%d) "
              "same %d | m x1000 [%d %d %d %d | %d %d %d %d | %d %d] | virtual %d,%d -> window "
              "%d,%d | grid gave %d,%d",
              width, height, bx, by, static_cast<int>(range[0]), static_cast<int>(range[1]),
              static_cast<int>(range[2]), static_cast<int>(range[3]), renderers, cameras,
              static_cast<int>(zoom * 1000), renderer, transform, static_cast<int>(tx * 1000),
              static_cast<int>(ty * 1000), static_cast<int>(tz * 1000), node,
              static_cast<int>(nx * 1000), static_cast<int>(ny * 1000),
              static_cast<int>(nz * 1000), node == transform ? 1 : 0,
              m ? static_cast<int>(m[0] * 1000) : 0, m ? static_cast<int>(m[1] * 1000) : 0,
              m ? static_cast<int>(m[4] * 1000) : 0, m ? static_cast<int>(m[5] * 1000) : 0,
              m ? static_cast<int>(m[8] * 1000) : 0, m ? static_cast<int>(m[9] * 1000) : 0,
              m ? static_cast<int>(m[12] * 1000) : 0, m ? static_cast<int>(m[13] * 1000) : 0,
              m ? static_cast<int>(m[3] * 1000) : 0, m ? static_cast<int>(m[15] * 1000) : 0,
              static_cast<int>(vx), static_cast<int>(vy), static_cast<int>(px),
              static_cast<int>(py), static_cast<int>(grid.x), static_cast<int>(grid.y));
    Log(kOwner, text);
}

bool UnitCameraAnchor(void* unit, int width, int height, UnitAnchor* out) {
    if (!unit || !CameraAnchorReady()) {
        return false;
    }
    int renderers = 0;
    void* renderer = UnitRenderer(unit, &renderers);
    void* transform = nullptr;
    if (!renderer || !ReadAt(renderer, 0x40, &transform) ||
        !IsReadableAddress(static_cast<char*>(transform) + 0x80, sizeof(double) * 3)) {
        LogCameraAnchor(unit, renderer, transform, nullptr, 0, nullptr, 0, 0, 0, 0, width,
                        height, renderers);
        return false;
    }
    int cameras = 0;
    void* camera = CameraForRenderer(renderer, &cameras);
    if (!camera) {
        LogCameraAnchor(unit, renderer, transform, nullptr, cameras, nullptr, 0, 0, 0, 0,
                        width, height, renderers);
        return false;
    }
    alignas(16) float m[16] = {};
    g_camera_matrix(camera, m);
    int grid_w = 0, grid_h = 0;
    if (!ReadTacticsGridSize(unit, &grid_w, &grid_h) || grid_w <= 0 || grid_h <= 0) {
        return false;
    }
    const double* t = reinterpret_cast<const double*>(static_cast<char*>(transform) + 0x80);
    const float bx = static_cast<float>(t[0]);
    const float bz = static_cast<float>(t[2]);
    const float x = (bx - bz) * kBoardIsoScale;
    const float y = (static_cast<float>(grid_w + grid_h) - bx - bz) * kBoardIsoScale * 0.5f;
    float w = m[3] * x + m[7] * y + m[15];
    if (w == 0.0f) {
        w = 1.0f;
    }
    const float vx = (m[0] * x + m[4] * y + m[12]) / w;
    const float vy = (m[1] * x + m[5] * y + m[13]) / w;
    float px = 0, py = 0, scale = 0;
    const bool ok = VirtualToWindow(vx, vy, width, height, &px, &py, &scale);
    LogCameraAnchor(unit, renderer, transform, camera, cameras, m, vx, vy, px, py, width,
                    height, renderers);
    if (!ok || px < -width || px > 2 * width || py < -height || py > 2 * height) {
        return false;
    }
    out->x = px;
    out->y = py;
    const float per_unit = m[0] < 0 ? -m[0] : m[0];
    out->tile_w = 2.0f * kBoardIsoScale * per_unit * scale;
    out->tile_h = out->tile_w * g_board_calib.ratio / 1000.0f;
    return true;
}
