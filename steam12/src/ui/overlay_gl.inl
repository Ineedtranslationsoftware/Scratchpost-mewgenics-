using GlEnableFn = void(WINAPI*)(unsigned int);
using GlIsEnabledFn = unsigned char(WINAPI*)(unsigned int);
using GlScissorFn = void(WINAPI*)(int, int, int, int);
using GlClearColorFn = void(WINAPI*)(float, float, float, float);
using GlClearFn = void(WINAPI*)(unsigned int);
using GlGetIntegervFn = void(WINAPI*)(unsigned int, int*);
using GlGetFloatvFn = void(WINAPI*)(unsigned int, float*);
using GlGetBooleanvFn = void(WINAPI*)(unsigned int, unsigned char*);
using GlColorMaskFn = void(WINAPI*)(unsigned char, unsigned char, unsigned char, unsigned char);
struct GlFns {
    GlEnableFn enable, disable;
    GlIsEnabledFn is_enabled;
    GlScissorFn scissor;
    GlClearColorFn clear_color;
    GlClearFn clear;
    GlGetIntegervFn get_integerv;
    GlGetFloatvFn get_floatv;
    GlGetBooleanvFn get_booleanv;
    GlColorMaskFn color_mask;
    bool ok;
};
GlFns g_gl = {};
constexpr unsigned int kGlColorBufferBit = 0x00004000;

bool LoadGlFns() {
    if (g_gl.ok) {
        return true;
    }
    HMODULE gl = GetModuleHandleA("opengl32.dll");
    if (!gl) {
        return false;
    }
    g_gl.enable = reinterpret_cast<GlEnableFn>(GetProcAddress(gl, "glEnable"));
    g_gl.disable = reinterpret_cast<GlEnableFn>(GetProcAddress(gl, "glDisable"));
    g_gl.is_enabled = reinterpret_cast<GlIsEnabledFn>(GetProcAddress(gl, "glIsEnabled"));
    g_gl.scissor = reinterpret_cast<GlScissorFn>(GetProcAddress(gl, "glScissor"));
    g_gl.clear_color = reinterpret_cast<GlClearColorFn>(GetProcAddress(gl, "glClearColor"));
    g_gl.clear = reinterpret_cast<GlClearFn>(GetProcAddress(gl, "glClear"));
    g_gl.get_integerv = reinterpret_cast<GlGetIntegervFn>(GetProcAddress(gl, "glGetIntegerv"));
    g_gl.get_floatv = reinterpret_cast<GlGetFloatvFn>(GetProcAddress(gl, "glGetFloatv"));
    g_gl.get_booleanv = reinterpret_cast<GlGetBooleanvFn>(GetProcAddress(gl, "glGetBooleanv"));
    g_gl.color_mask = reinterpret_cast<GlColorMaskFn>(GetProcAddress(gl, "glColorMask"));
    g_gl.ok = g_gl.enable && g_gl.disable && g_gl.is_enabled && g_gl.scissor &&
              g_gl.clear_color && g_gl.clear && g_gl.get_integerv &&
              g_gl.get_floatv && g_gl.get_booleanv && g_gl.color_mask;
    return g_gl.ok;
}

struct ModUiBox {
    float x0, y0, x1, y1;
    const char* tip;
};
constexpr int kMaxModUiBoxes = 16;
ModUiBox g_mod_ui_boxes[kMaxModUiBoxes] = {};
int g_mod_ui_box_count = 0;
bool g_mod_ui_measuring = false;
ModUiBox g_mod_ui_measure = {};

void ModUiExtend(float x, float y) {
    if (x < g_mod_ui_measure.x0) g_mod_ui_measure.x0 = x;
    if (y < g_mod_ui_measure.y0) g_mod_ui_measure.y0 = y;
    if (x > g_mod_ui_measure.x1) g_mod_ui_measure.x1 = x;
    if (y > g_mod_ui_measure.y1) g_mod_ui_measure.y1 = y;
}

void ModUiBegin(const char* tip = nullptr) {
    g_mod_ui_measuring = true;
    g_mod_ui_measure = {1e9f, 1e9f, -1e9f, -1e9f, tip};
}

void ModUiEnd() {
    g_mod_ui_measuring = false;
    if (g_mod_ui_measure.x1 > g_mod_ui_measure.x0 && g_mod_ui_measure.y1 > g_mod_ui_measure.y0 &&
        g_mod_ui_box_count < kMaxModUiBoxes) {
        g_mod_ui_boxes[g_mod_ui_box_count++] = g_mod_ui_measure;
    }
}

bool SwfUiRect(int x, int y, int w, int h, float r, float g, float b);

void OverlayRect(int window_height, int x, int y, int w, int h, float r,
                 float g, float b) {
    if (SwfUiRect(x, y, w, h, r, g, b)) {
        return;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (y + h > window_height) {
        h = window_height - y;
    }
    if (w <= 0 || h <= 0) {
        return;
    }
    if (g_mod_ui_measuring) {
        ModUiExtend(static_cast<float>(x), static_cast<float>(y));
        ModUiExtend(static_cast<float>(x + w), static_cast<float>(y + h));
    }
    g_gl.scissor(x, window_height - y - h, w, h);
    g_gl.clear_color(r, g, b, 1.0f);
    g_gl.clear(kGlColorBufferBit);
}
