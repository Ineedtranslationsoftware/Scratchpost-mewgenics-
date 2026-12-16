using GlCopyTexSubImage2DFn = void(WINAPI*)(unsigned int, int, int, int, int, int, int, int);
using GlBindFramebufferFn = void(WINAPI*)(unsigned int, unsigned int);
constexpr unsigned int kGlReadFramebuffer = 0x8CA8;
constexpr unsigned int kGlDrawFramebufferBinding = 0x8CA6;
constexpr unsigned int kGlReadFramebufferBinding = 0x8CAA;

struct UnitGlitch {
    void* unit;
    ULONGLONG start;
    int ms;
    void (*done)(std::uintptr_t);
    std::uintptr_t payload;
    unsigned int texture;
    int tex_w, tex_h;
    GlCopyTexSubImage2DFn copy;
    GlBindFramebufferFn bind_framebuffer;
    bool fns_tried;
    bool copy_broken;
};
UnitGlitch g_unit_glitch = {};
volatile LONG g_unit_glitch_logs = 0;

bool StartUnitGlitch(void* unit, int ms, void (*done)(std::uintptr_t),
                     std::uintptr_t payload) {
    if (!unit || ms <= 0 || g_unit_glitch.unit) {
        return false;
    }
    g_unit_glitch.unit = unit;
    g_unit_glitch.start = GetTickCount64();
    g_unit_glitch.ms = ms;
    g_unit_glitch.done = done;
    g_unit_glitch.payload = payload;
    Log(kOwner, "unit glitch: started");
    return true;
}

bool UnitGlitchVisible() {
    return g_unit_glitch.unit != nullptr && CombatScreenUp();
}

void PollUnitGlitch() {
    UnitGlitch& g = g_unit_glitch;
    if (!g.unit || GetTickCount64() - g.start < static_cast<ULONGLONG>(g.ms)) {
        return;
    }
    void (*done)(std::uintptr_t) = g.done;
    const std::uintptr_t payload = g.payload;
    g.unit = nullptr;
    g.done = nullptr;
    if (done) {
        done(payload);
    }
}

float GlitchHash(unsigned int x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return (x & 0xFFFFFF) / 16777216.0f;
}

void LoadGlitchFns() {
    UnitGlitch& g = g_unit_glitch;
    if (g.fns_tried) {
        return;
    }
    g.fns_tried = true;
    HMODULE gl = GetModuleHandleA("opengl32.dll");
    if (!gl) {
        return;
    }
    g.copy = reinterpret_cast<GlCopyTexSubImage2DFn>(GetProcAddress(gl, "glCopyTexSubImage2D"));
    auto wgl = reinterpret_cast<WglGetProcAddressFn>(GetProcAddress(gl, "wglGetProcAddress"));
    if (wgl) {
        g.bind_framebuffer = reinterpret_cast<GlBindFramebufferFn>(wgl("glBindFramebuffer"));
    }
}

bool CaptureGlitchBox(int width, int height, int x, int y, int w, int h) {
    UnitGlitch& g = g_unit_glitch;
    LoadGlitchFns();
    if (g.copy_broken || !g.copy || w <= 0 || h <= 0) {
        return false;
    }
    FlushOverlayShapes();
    for (int i = 0; i < 16 && g_sh.get_error() != 0; ++i) {
    }
    if (!g.texture || g.tex_w != w || g.tex_h != h) {
        if (!g.texture) {
            g_sh.gen_textures(1, &g.texture);
        }
        g_sh.bind_texture(kGlTexture2D, g.texture);
        g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2600);
        g_sh.tex_parameteri(kGlTexture2D, 0x2800, 0x2600);
        g_sh.tex_parameteri(kGlTexture2D, 0x2802, 0x812F);
        g_sh.tex_parameteri(kGlTexture2D, 0x2803, 0x812F);
        g_sh.tex_image_2d(kGlTexture2D, 0, 0x8058, w, h, 0, 0x1908, 0x1401, nullptr);
        g.tex_w = w;
        g.tex_h = h;
    } else {
        g_sh.bind_texture(kGlTexture2D, g.texture);
    }
    int read_fb = 0;
    int draw_fb = 0;
    g_gl.get_integerv(kGlReadFramebufferBinding, &read_fb);
    g_gl.get_integerv(kGlDrawFramebufferBinding, &draw_fb);
    const bool rebind = read_fb != draw_fb && g.bind_framebuffer;
    if (rebind) {
        g.bind_framebuffer(kGlReadFramebuffer, static_cast<unsigned int>(draw_fb));
    }
    g.copy(kGlTexture2D, 0, 0, 0, x, height - (y + h), w, h);
    if (rebind) {
        g.bind_framebuffer(kGlReadFramebuffer, static_cast<unsigned int>(read_fb));
    }
    g_sh.bind_texture(kGlTexture2D, g_overlay_batch_texture);
    const unsigned int error = g_sh.get_error();
    if (error) {
        g.copy_broken = true;
        char text[128];
        wsprintfA(text, "unit glitch: frame copy failed (GL error 0x%X), copy off", error);
        Log(kOwner, text);
        return false;
    }
    (void)width;
    return true;
}

void GlitchStrip(float bx, float by, float bw, float bh, float y0, float y1, float dx) {
    const UnitGlitch& g = g_unit_glitch;
    const float v0 = 1.0f - (y0 - by) / bh;
    const float v1 = 1.0f - (y1 - by) / bh;
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    const OverlayPoint tl = {bx + dx, y0, 0.0f, v0, white};
    const OverlayPoint tr = {bx + bw + dx, y0, 1.0f, v0, white};
    const OverlayPoint br = {bx + bw + dx, y1, 1.0f, v1, white};
    const OverlayPoint bl = {bx + dx, y1, 0.0f, v1, white};
    OverlayTexturedTriangle(g.texture, tl, tr, br);
    OverlayTexturedTriangle(g.texture, tl, br, bl);
}

void DrawUnitGlitch(int width, int height) {
    UnitGlitch& g = g_unit_glitch;
    UnitAnchor anchor = {};
    if (!g.unit || (!UnitCameraAnchor(g.unit, width, height, &anchor) &&
                    !UnitScreenAnchor(g.unit, width, height, &anchor))) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    const float t = static_cast<float>(now - g.start) / static_cast<float>(g.ms);
    const unsigned int step = static_cast<unsigned int>((now - g.start) / 40);
    int w = static_cast<int>(anchor.tile_w * 0.95f);
    int h = static_cast<int>(anchor.tile_w * 1.5f);
    int x = static_cast<int>(anchor.x - w * 0.5f);
    int y = static_cast<int>(anchor.y + anchor.tile_w * 0.2f) - h;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > width) w = width - x;
    if (y + h > height) h = height - y;
    if (w < 8 || h < 8) {
        return;
    }
    const float bx = static_cast<float>(x), by = static_cast<float>(y);
    const float bw = static_cast<float>(w), bh = static_cast<float>(h);
    const bool burst = GlitchHash(step * 7u + 1u) < 0.25f + 0.6f * t;
    const float strength = (burst ? 1.0f : 0.25f) * (0.3f + 0.7f * t);
    if (CaptureGlitchBox(width, height, x, y, w, h)) {
        float cuts[64];
        float shifts[64];
        int n = 0;
        float cursor = by;
        while (cursor < by + bh && n < 63) {
            const float r = GlitchHash(step * 131u + n * 17u + 3u);
            float sh = 3.0f + r * bh * 0.12f;
            if (cursor + sh > by + bh) sh = by + bh - cursor;
            cuts[n] = cursor;
            const bool moves = GlitchHash(step * 977u + n * 29u + 5u) < 0.35f + 0.5f * strength;
            shifts[n] = moves ? (GlitchHash(step * 389u + n * 53u + 7u) * 2.0f - 1.0f) *
                                    bw * 0.22f * strength
                              : 0.0f;
            cursor += sh;
            ++n;
        }
        cuts[n] = by + bh;
        const float split = bw * (0.01f + 0.035f * strength);
        FlushOverlayShapes();
        g_sh.blend_func(1, 0);
        g_gl.color_mask(1, 0, 0, 0);
        for (int i = 0; i < n; ++i) {
            GlitchStrip(bx, by, bw, bh, cuts[i], cuts[i + 1], shifts[i] - split);
        }
        FlushOverlayShapes();
        g_gl.color_mask(0, 1, 1, 0);
        for (int i = 0; i < n; ++i) {
            GlitchStrip(bx, by, bw, bh, cuts[i], cuts[i + 1], shifts[i] + split);
        }
        FlushOverlayShapes();
        g_gl.color_mask(1, 1, 1, 1);
        if (g_sh.blend_func_separate) {
            g_sh.blend_func_separate(0x0302, 0x0303, 1, 0x0303);
        } else {
            g_sh.blend_func(0x0302, 0x0303);
        }
    }
    FlushOverlayShapes();
    g_gl.color_mask(1, 1, 1, 0);
    g_sh.blend_func(0x0307, 0);
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    if (t > 0.9f && (step & 1u)) {
        GradientRect(bx, by, bw, bh, white, white, white, white);
    } else {
        const int blocks = burst ? 1 + static_cast<int>(GlitchHash(step * 11u + 9u) * 3.0f * t) : 0;
        for (int i = 0; i < blocks; ++i) {
            const float rw = bw * (0.15f + 0.5f * GlitchHash(step * 41u + i * 3u + 1u));
            const float rh = bh * (0.03f + 0.08f * GlitchHash(step * 43u + i * 3u + 2u));
            const float rx = bx + (bw - rw) * GlitchHash(step * 47u + i * 3u + 3u);
            const float ry = by + (bh - rh) * GlitchHash(step * 53u + i * 3u + 4u);
            GradientRect(rx, ry, rw, rh, white, white, white, white);
        }
    }
    FlushOverlayShapes();
    g_gl.color_mask(1, 1, 1, 1);
    if (g_sh.blend_func_separate) {
        g_sh.blend_func_separate(0x0302, 0x0303, 1, 0x0303);
    } else {
        g_sh.blend_func(0x0302, 0x0303);
    }
    const OverlayColor dark = {0.0f, 0.0f, 0.0f, 0.35f * strength};
    for (int i = 0; i < 4; ++i) {
        const float ly = by + bh * GlitchHash(step * 61u + i * 5u + 11u);
        GradientRect(bx, ly, bw, 2.0f, dark, dark, dark, dark);
    }
    if (InterlockedIncrement(&g_unit_glitch_logs) == 1) {
        char text[128];
        wsprintfA(text, "unit glitch: drawing box %d,%d %dx%d", x, y, w, h);
        Log(kOwner, text);
    }
}
