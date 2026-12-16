constexpr unsigned int kGlScissorTest = 0x0C11;
volatile LONG g_logged_shader_ok = 0;
constexpr unsigned int kGlTriangles = 0x0004;
constexpr unsigned int kGlArrayBuffer = 0x8892;
constexpr unsigned int kGlStreamDraw = 0x88E0;
constexpr unsigned int kGlFloat = 0x1406;
constexpr unsigned int kGlCurrentProgram = 0x8B8D;
constexpr unsigned int kGlActiveTexture = 0x84E0;
constexpr unsigned int kGlTexture0 = 0x84C0;
constexpr unsigned int kGlVertexArrayBinding = 0x85B5;
constexpr unsigned int kGlArrayBufferBinding = 0x8894;
constexpr unsigned int kGlViewport = 0x0BA2;
constexpr unsigned int kGlBlend = 0x0BE2;
constexpr unsigned int kGlDepthTest = 0x0B71;
constexpr unsigned int kGlCullFace = 0x0B44;
constexpr unsigned int kGlStencilTest = 0x0B90;
int g_gl_bad_frames = 0;

constexpr int kOverlayFloatsPerVertex = 8;
constexpr int kOverlayMaxVertices = 12288;
float g_overlay_vertices[kOverlayMaxVertices * kOverlayFloatsPerVertex];
int g_overlay_vertex_count = 0;
unsigned int g_overlay_batch_texture = 0;

void FlushOverlayShapes() {
    if (g_overlay_vertex_count <= 0) {
        return;
    }
    constexpr int stride = kOverlayFloatsPerVertex * sizeof(float);
    g_sh.bind_texture(kGlTexture2D, g_overlay_batch_texture);
    g_sh.buffer_data(kGlArrayBuffer,
                     static_cast<std::intptr_t>(g_overlay_vertex_count) * stride,
                     g_overlay_vertices, kGlStreamDraw);
    g_sh.draw_arrays(kGlTriangles, 0, g_overlay_vertex_count);
    GlStep("flush: draw");
    g_overlay_vertex_count = 0;
}

struct OverlayColor {
    float r, g, b, a;
};

struct OverlayPoint {
    float x, y, u, v;
    OverlayColor c;
};

struct OverlaySway {
    bool on;
    float px, py, c, s;
};
OverlaySway g_overlay_sway = {};
float g_card_flip_scale = 1.0f;
float g_card_flip_pivot = 0.0f;
float g_overlay_alpha = 1.0f;
OverlayColor g_overlay_tint = {1.0f, 1.0f, 1.0f, 1.0f};

void BeginOverlaySway(float px, float py, float radians) {
    g_overlay_sway = {true, px, py, std::cos(radians), std::sin(radians)};
}

void EndOverlaySway() {
    g_overlay_sway.on = false;
}

struct OverlayClipRect {
    float x0, y0, x1, y1;
};
constexpr int kMaxOverlayClipRects = 1024;
OverlayClipRect g_overlay_clip[kMaxOverlayClipRects] = {};
int g_overlay_clip_count = 0;

OverlayPoint OverlayLerpPoint(const OverlayPoint& p, const OverlayPoint& q, float t) {
    return {p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.u + (q.u - p.u) * t,
            p.v + (q.v - p.v) * t,
            {p.c.r + (q.c.r - p.c.r) * t, p.c.g + (q.c.g - p.c.g) * t,
             p.c.b + (q.c.b - p.c.b) * t, p.c.a + (q.c.a - p.c.a) * t}};
}

void OverlayEmitTriangle(unsigned int texture, const OverlayPoint& a,
                         const OverlayPoint& b, const OverlayPoint& c);

void OverlayClipTriangle(unsigned int texture, const OverlayPoint& a, const OverlayPoint& b,
                         const OverlayPoint& c, const OverlayClipRect& r) {
    const float min_x = std::fmin(a.x, std::fmin(b.x, c.x)), max_x = std::fmax(a.x, std::fmax(b.x, c.x));
    const float min_y = std::fmin(a.y, std::fmin(b.y, c.y)), max_y = std::fmax(a.y, std::fmax(b.y, c.y));
    if (max_x <= r.x0 || min_x >= r.x1 || max_y <= r.y0 || min_y >= r.y1) {
        return;
    }
    if (min_x >= r.x0 && max_x <= r.x1 && min_y >= r.y0 && max_y <= r.y1) {
        OverlayEmitTriangle(texture, a, b, c);
        return;
    }
    OverlayPoint poly[8] = {a, b, c};
    int n = 3;
    for (int edge = 0; edge < 4 && n > 0; ++edge) {
        OverlayPoint out[8];
        int m = 0;
        for (int i = 0; i < n; ++i) {
            const OverlayPoint& p = poly[i];
            const OverlayPoint& q = poly[(i + 1) % n];
            const float dp = edge == 0 ? p.x - r.x0 : edge == 1 ? r.x1 - p.x : edge == 2 ? p.y - r.y0 : r.y1 - p.y;
            const float dq = edge == 0 ? q.x - r.x0 : edge == 1 ? r.x1 - q.x : edge == 2 ? q.y - r.y0 : r.y1 - q.y;
            if (dp >= 0 && m < 8) out[m++] = p;
            if ((dp >= 0) != (dq >= 0) && m < 8) out[m++] = OverlayLerpPoint(p, q, dp / (dp - dq));
        }
        for (int i = 0; i < m; ++i) poly[i] = out[i];
        n = m;
    }
    for (int i = 1; i + 1 < n; ++i) {
        OverlayEmitTriangle(texture, poly[0], poly[i], poly[i + 1]);
    }
}

void OverlayTexturedTriangle(unsigned int texture, const OverlayPoint& a,
                             const OverlayPoint& b, const OverlayPoint& c) {
    if (g_overlay_clip_count > 0) {
        for (int i = 0; i < g_overlay_clip_count; ++i) {
            OverlayClipTriangle(texture, a, b, c, g_overlay_clip[i]);
        }
        return;
    }
    OverlayEmitTriangle(texture, a, b, c);
}

void OverlayEmitTriangle(unsigned int texture, const OverlayPoint& a,
                         const OverlayPoint& b, const OverlayPoint& c) {
    if (texture != g_overlay_batch_texture ||
        g_overlay_vertex_count > kOverlayMaxVertices - 3) {
        FlushOverlayShapes();
        g_overlay_batch_texture = texture;
    }
    const OverlayPoint* points[3] = {&a, &b, &c};
    float* out = g_overlay_vertices + g_overlay_vertex_count * kOverlayFloatsPerVertex;
    const OverlaySway& w = g_overlay_sway;
    for (const OverlayPoint* p : points) {
        float x = p->x;
        float y = p->y;
        if (g_card_flip_scale != 1.0f) x = g_card_flip_pivot + (x - g_card_flip_pivot) * g_card_flip_scale;
        if (w.on) {
            const float dx = x - w.px;
            const float dy = y - w.py;
            x = w.px + dx * w.c - dy * w.s;
            y = w.py + dx * w.s + dy * w.c;
        }
        if (g_mod_ui_measuring) {
            ModUiExtend(x, y);
        }
        const float vertex[kOverlayFloatsPerVertex] = {x, y, p->u, p->v,
                                                       p->c.r * g_overlay_tint.r,
                                                       p->c.g * g_overlay_tint.g,
                                                       p->c.b * g_overlay_tint.b,
                                                       p->c.a * g_overlay_alpha};
        MemoryCopyBytes(out, vertex, sizeof(vertex));
        out += kOverlayFloatsPerVertex;
    }
    g_overlay_vertex_count += 3;
}

struct OverlayImage;
bool SwfUiImageQuad(const OverlayImage* image, OverlayPoint tl, OverlayPoint tr, OverlayPoint br,
                    OverlayPoint bl);
bool SwfUiColorQuad(float x0, float y0, OverlayColor c0, float x1, float y1, OverlayColor c1, float x2, float y2,
                    OverlayColor c2, float x3, float y3, OverlayColor c3);
bool SwfUiTriangle(float ax, float ay, float bx, float by, float cx, float cy, OverlayColor c);
bool SwfSameColor(const OverlayColor& a, const OverlayColor& b);
bool SwfUiDisc(float cx, float cy, float r, float inner, OverlayColor c);

void OverlayTriangle(float ax, float ay, OverlayColor ac, float bx, float by, OverlayColor bc,
                     float cx, float cy, OverlayColor cc) {
    if (SwfSameColor(ac, bc) && SwfSameColor(ac, cc) && SwfUiTriangle(ax, ay, bx, by, cx, cy, ac)) {
        return;
    }
    OverlayTexturedTriangle(g_sh.white_texture, {ax, ay, 0.0f, 0.0f, ac},
                            {bx, by, 0.0f, 0.0f, bc}, {cx, cy, 0.0f, 0.0f, cc});
}

void OverlayImageRect(const OverlayImage* image, float x, float y, float w, float h,
                      OverlayColor tint) {
    if (!image) {
        return;
    }
    const OverlayPoint tl = {x, y, 0.0f, 0.0f, tint};
    const OverlayPoint tr = {x + w, y, 1.0f, 0.0f, tint};
    const OverlayPoint br = {x + w, y + h, 1.0f, 1.0f, tint};
    const OverlayPoint bl = {x, y + h, 0.0f, 1.0f, tint};
    if (SwfUiImageQuad(image, tl, tr, br, bl)) {
        return;
    }
    OverlayTexturedTriangle(image->texture, tl, tr, br);
    OverlayTexturedTriangle(image->texture, tl, br, bl);
}

void OverlayQuad(float x0, float y0, OverlayColor c0, float x1, float y1, OverlayColor c1,
                 float x2, float y2, OverlayColor c2, float x3, float y3, OverlayColor c3) {
    if (SwfUiColorQuad(x0, y0, c0, x1, y1, c1, x2, y2, c2, x3, y3, c3)) {
        return;
    }
    OverlayTriangle(x0, y0, c0, x1, y1, c1, x2, y2, c2);
    OverlayTriangle(x0, y0, c0, x2, y2, c2, x3, y3, c3);
}

void GradientRect(float x, float y, float w, float h, OverlayColor tl, OverlayColor tr,
                  OverlayColor br, OverlayColor bl) {
    OverlayQuad(x, y, tl, x + w, y, tr, x + w, y + h, br, x, y + h, bl);
}

void OverlayLine(float x0, float y0, float x1, float y1, float thickness, OverlayColor c) {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.0f) {
        return;
    }
    const float nx = -dy / length * thickness * 0.5f;
    const float ny = dx / length * thickness * 0.5f;
    OverlayQuad(x0 + nx, y0 + ny, c, x1 + nx, y1 + ny, c, x1 - nx, y1 - ny, c,
                x0 - nx, y0 - ny, c);
}

OverlayColor WithAlpha(OverlayColor c, float a) {
    return {c.r, c.g, c.b, a};
}

OverlayColor Shade(OverlayColor c, float k) {
    return {c.r * k, c.g * k, c.b * k, c.a};
}

void SmoothDisc(float cx, float cy, float r, OverlayColor center, OverlayColor edge,
                float feather) {
    if (r <= 0.5f) {
        return;
    }
    if (SwfSameColor(center, edge)) {
        if (SwfUiDisc(cx, cy, r, (r - feather > 0.0f ? r - feather : 0.0f) / r, center)) {
            return;
        }
    } else if (edge.a <= 0.0f && r - feather > 0.5f && SwfUiDisc(cx, cy, r - feather, 0.0f, center)) {
        return;
    }
    int segments = static_cast<int>(r * 0.8f);
    segments = segments < 24 ? 24 : (segments > 96 ? 96 : segments);
    const float inner = r - feather > 0.0f ? r - feather : 0.0f;
    const OverlayColor clear = WithAlpha(edge, 0.0f);
    for (int i = 0; i < segments; ++i) {
        const float a0 = 6.2831853f * i / segments;
        const float a1 = 6.2831853f * (i + 1) / segments;
        const float c0 = std::cos(a0), s0 = std::sin(a0);
        const float c1 = std::cos(a1), s1 = std::sin(a1);
        OverlayTriangle(cx, cy, center, cx + c0 * inner, cy + s0 * inner, edge,
                        cx + c1 * inner, cy + s1 * inner, edge);
        OverlayQuad(cx + c0 * inner, cy + s0 * inner, edge, cx + c1 * inner, cy + s1 * inner,
                    edge, cx + c1 * r, cy + s1 * r, clear, cx + c0 * r, cy + s0 * r, clear);
    }
}

struct ShaderLayerSaved {
    int program, vao, array_buffer, texture_unit, texture;
    int viewport[4];
    int src_rgb, dst_rgb, src_alpha, dst_alpha, equation;
    unsigned char blend, depth, cull, stencil, scissor;
    int attrib_enabled[3];
};
ShaderLayerSaved g_sh_saved = {};

bool BeginShaderLayer(int width, int height) {
    if (!PrepareShaderLayer()) {
        return false;
    }
    for (int i = 0; i < 16 && g_sh.get_error() != 0; ++i) {
    }
    g_gl_frame_bad = false;
    ShaderLayerSaved& s = g_sh_saved;
    g_gl.get_integerv(kGlCurrentProgram, &s.program);
    g_gl.get_integerv(kGlVertexArrayBinding, &s.vao);
    g_gl.get_integerv(kGlArrayBufferBinding, &s.array_buffer);
    g_gl.get_integerv(kGlActiveTexture, &s.texture_unit);
    g_gl.get_integerv(kGlViewport, s.viewport);
    g_gl.get_integerv(0x80C9, &s.src_rgb);
    g_gl.get_integerv(0x80C8, &s.dst_rgb);
    g_gl.get_integerv(0x80CB, &s.src_alpha);
    g_gl.get_integerv(0x80CA, &s.dst_alpha);
    g_gl.get_integerv(0x8009, &s.equation);
    GlStep("begin: read game state");
    s.blend = g_gl.is_enabled(kGlBlend);
    s.depth = g_gl.is_enabled(kGlDepthTest);
    s.cull = g_gl.is_enabled(kGlCullFace);
    s.stencil = g_gl.is_enabled(kGlStencilTest);
    s.scissor = g_gl.is_enabled(kGlScissorTest);
    if (g_sh.vao) {
        g_sh.bind_vertex_array(g_sh.vao);
    } else {
        for (unsigned int i = 0; i < 3; ++i) {
            g_sh.get_attrib_iv(i, 0x8622, &s.attrib_enabled[i]);
        }
    }
    g_sh.use_program(g_sh.program);
    if (g_sh.active_texture) {
        g_sh.active_texture(kGlTexture0);
    }
    g_gl.get_integerv(kGlTextureBinding2D, &s.texture);
    g_sh.uniform1i(g_sh.u_tex, 0);
    GlStep("begin: program + texture unit + uniform");
    g_sh.enable_attrib(0);
    g_sh.enable_attrib(1);
    g_sh.enable_attrib(2);
    g_sh.bind_buffer(kGlArrayBuffer,g_sh.vbo);
    constexpr int stride = kOverlayFloatsPerVertex*sizeof(float);
    g_sh.attrib_pointer(0,2,kGlFloat,0,stride,nullptr);
    g_sh.attrib_pointer(2,2,kGlFloat,0,stride,reinterpret_cast<const void*>(2*sizeof(float)));
    g_sh.attrib_pointer(1,4,kGlFloat,0,stride,reinterpret_cast<const void*>(4*sizeof(float)));
    GlStep("begin: enable attributes");
    g_gl.disable(kGlDepthTest);
    g_gl.disable(kGlCullFace);
    g_gl.disable(kGlStencilTest);
    g_gl.disable(kGlScissorTest);
    g_gl.enable(kGlBlend);
    if (g_sh.blend_equation) {
        g_sh.blend_equation(0x8006);
    }
    if (g_sh.blend_func_separate) {
        g_sh.blend_func_separate(0x0302, 0x0303, 1, 0x0303);
    } else {
        g_sh.blend_func(0x0302, 0x0303);
    }
    g_sh.viewport(0, 0, width, height);
    g_sh.uniform2f(g_sh.u_screen, static_cast<float>(width), static_cast<float>(height));
    g_overlay_vertex_count = 0;
    g_overlay_batch_texture = g_sh.white_texture;
    GlStep("begin: blend + viewport + screen size");
    return true;
}

void EndShaderLayer() {
    FlushOverlayShapes();
    GlStep("end: final flush");
    ShaderLayerSaved& s = g_sh_saved;
    g_sh.bind_texture(kGlTexture2D, static_cast<unsigned int>(s.texture));
    if (g_sh.vao) {
        g_sh.bind_vertex_array(static_cast<unsigned int>(s.vao));
    } else {
        for (unsigned int i = 0; i < 3; ++i) {
            if (!s.attrib_enabled[i]) g_sh.disable_attrib(i);
        }
    }
    g_sh.bind_buffer(kGlArrayBuffer, static_cast<unsigned int>(s.array_buffer));
    g_sh.use_program(static_cast<unsigned int>(s.program));
    if (g_sh.active_texture) {
        g_sh.active_texture(static_cast<unsigned int>(s.texture_unit));
    }
    g_sh.viewport(s.viewport[0], s.viewport[1], s.viewport[2], s.viewport[3]);
    if (g_sh.blend_func_separate) {
        g_sh.blend_func_separate(static_cast<unsigned int>(s.src_rgb),
                                 static_cast<unsigned int>(s.dst_rgb),
                                 static_cast<unsigned int>(s.src_alpha),
                                 static_cast<unsigned int>(s.dst_alpha));
    } else {
        g_sh.blend_func(static_cast<unsigned int>(s.src_rgb), static_cast<unsigned int>(s.dst_rgb));
    }
    if (g_sh.blend_equation) {
        g_sh.blend_equation(static_cast<unsigned int>(s.equation));
    }
    s.blend ? g_gl.enable(kGlBlend) : g_gl.disable(kGlBlend);
    s.depth ? g_gl.enable(kGlDepthTest) : g_gl.disable(kGlDepthTest);
    s.cull ? g_gl.enable(kGlCullFace) : g_gl.disable(kGlCullFace);
    s.stencil ? g_gl.enable(kGlStencilTest) : g_gl.disable(kGlStencilTest);
    s.scissor ? g_gl.enable(kGlScissorTest) : g_gl.disable(kGlScissorTest);
    GlStep("end: restore game state");
    if (g_gl_frame_bad) {
        if (++g_gl_bad_frames >= 3) {
            ShaderLayerFail("three frames with errors", 0);
        }
    } else {
        g_gl_bad_frames = 0;
        LogOnce(&g_logged_shader_ok, kOwner, "overlay: shader layer drew a frame");
    }
}
