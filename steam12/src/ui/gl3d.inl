using GlUniformMatrix4fvFn = void(WINAPI*)(int, int, unsigned char, const float*);
using GlUniform3fFn = void(WINAPI*)(int, float, float, float);
using GlUniform1fFn = void(WINAPI*)(int, float);
using GlUniform4fFn = void(WINAPI*)(int, float, float, float, float);
using GlDepthFuncFn = void(WINAPI*)(unsigned int);
using GlDepthMaskFn = void(WINAPI*)(unsigned char);
using GlClearDepthFn = void(WINAPI*)(double);
using GlCullFaceFn = void(WINAPI*)(unsigned int);
using GlBindFramebufferFn = void(WINAPI*)(unsigned int, unsigned int);
using GlFramebufferTexture2DFn = void(WINAPI*)(unsigned int, unsigned int, unsigned int, unsigned int, int);
using GlBindRenderbufferFn = void(WINAPI*)(unsigned int, unsigned int);
using GlRenderbufferStorageFn = void(WINAPI*)(unsigned int, unsigned int, int, int);
using GlFramebufferRenderbufferFn = void(WINAPI*)(unsigned int, unsigned int, unsigned int, unsigned int);
using GlCheckFramebufferStatusFn = unsigned int(WINAPI*)(unsigned int);

struct Gl3dFns {
    GlUniformMatrix4fvFn uniform_matrix4fv;
    GlUniform3fFn uniform3f;
    GlUniform1fFn uniform1f;
    GlUniform4fFn uniform4f;
    GlDepthFuncFn depth_func;
    GlDepthMaskFn depth_mask;
    GlClearDepthFn clear_depth;
    GlCullFaceFn cull_face;
    GlGenFn gen_framebuffers, gen_renderbuffers;
    GlBindFramebufferFn bind_framebuffer;
    GlFramebufferTexture2DFn framebuffer_texture_2d;
    GlBindRenderbufferFn bind_renderbuffer;
    GlRenderbufferStorageFn renderbuffer_storage;
    GlFramebufferRenderbufferFn framebuffer_renderbuffer;
    GlCheckFramebufferStatusFn check_framebuffer_status;
    bool tried, ok;
};
Gl3dFns g_gl3d = {};

constexpr unsigned int kGl3dFramebuffer = 0x8D40;
constexpr unsigned int kGl3dRenderbuffer = 0x8D41;
constexpr unsigned int kGl3dColorAttachment0 = 0x8CE0;
constexpr unsigned int kGl3dDepthAttachment = 0x8D00;
constexpr unsigned int kGl3dDepthComponent24 = 0x81A6;
constexpr unsigned int kGl3dFramebufferComplete = 0x8CD5;
constexpr unsigned int kGl3dDrawFramebufferBinding = 0x8CA6;
constexpr unsigned int kGl3dReadFramebufferBinding = 0x8CAA;
constexpr unsigned int kGl3dReadFramebuffer = 0x8CA8;
constexpr unsigned int kGl3dDrawFramebuffer = 0x8CA9;
constexpr unsigned int kGl3dStaticDraw = 0x88E4;

bool PrepareGl3d() {
    if (g_gl3d.tried) {
        return g_gl3d.ok;
    }
    if (!PrepareShaderLayer()) {
        return false;
    }
    g_gl3d.tried = true;
    HMODULE gl = GetModuleHandleA("opengl32.dll");
    auto wgl = gl ? reinterpret_cast<WglGetProcAddressFn>(GetProcAddress(gl, "wglGetProcAddress")) : nullptr;
    if (!wgl) {
        return false;
    }
    auto get = [gl, wgl](const char* name) -> void* {
        void* fn = reinterpret_cast<void*>(GetProcAddress(gl, name));
        return fn ? fn : reinterpret_cast<void*>(wgl(name));
    };
    Gl3dFns& f = g_gl3d;
    f.uniform_matrix4fv = reinterpret_cast<GlUniformMatrix4fvFn>(get("glUniformMatrix4fv"));
    f.uniform3f = reinterpret_cast<GlUniform3fFn>(get("glUniform3f"));
    f.uniform1f = reinterpret_cast<GlUniform1fFn>(get("glUniform1f"));
    f.uniform4f = reinterpret_cast<GlUniform4fFn>(get("glUniform4f"));
    f.depth_func = reinterpret_cast<GlDepthFuncFn>(get("glDepthFunc"));
    f.depth_mask = reinterpret_cast<GlDepthMaskFn>(get("glDepthMask"));
    f.clear_depth = reinterpret_cast<GlClearDepthFn>(get("glClearDepth"));
    f.cull_face = reinterpret_cast<GlCullFaceFn>(get("glCullFace"));
    f.gen_framebuffers = reinterpret_cast<GlGenFn>(get("glGenFramebuffers"));
    f.gen_renderbuffers = reinterpret_cast<GlGenFn>(get("glGenRenderbuffers"));
    f.bind_framebuffer = reinterpret_cast<GlBindFramebufferFn>(get("glBindFramebuffer"));
    f.framebuffer_texture_2d = reinterpret_cast<GlFramebufferTexture2DFn>(get("glFramebufferTexture2D"));
    f.bind_renderbuffer = reinterpret_cast<GlBindRenderbufferFn>(get("glBindRenderbuffer"));
    f.renderbuffer_storage = reinterpret_cast<GlRenderbufferStorageFn>(get("glRenderbufferStorage"));
    f.framebuffer_renderbuffer =
        reinterpret_cast<GlFramebufferRenderbufferFn>(get("glFramebufferRenderbuffer"));
    f.check_framebuffer_status =
        reinterpret_cast<GlCheckFramebufferStatusFn>(get("glCheckFramebufferStatus"));
    f.ok = f.uniform_matrix4fv && f.uniform3f && f.uniform1f && f.uniform4f && f.depth_func &&
           f.depth_mask && f.clear_depth && f.cull_face && f.gen_framebuffers && f.gen_renderbuffers &&
           f.bind_framebuffer && f.framebuffer_texture_2d && f.bind_renderbuffer &&
           f.renderbuffer_storage && f.framebuffer_renderbuffer && f.check_framebuffer_status &&
           g_sh.gen_vertex_arrays && g_sh.bind_vertex_array;
    if (!f.ok) {
        Log(kOwner, "3d layer: missing GL entry points; off");
    }
    return f.ok;
}

struct Mat4 {
    float m[16];
};

Mat4 Mat4Identity() {
    Mat4 r = {};
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}

Mat4 Mat4Mul(const Mat4& a, const Mat4& b) {
    Mat4 r = {};
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) s += a.m[k * 4 + row] * b.m[c * 4 + k];
            r.m[c * 4 + row] = s;
        }
    }
    return r;
}

Mat4 Mat4Perspective(float fov_y_radians, float aspect, float near_z, float far_z) {
    Mat4 r = {};
    const float f = 1.0f / std::tan(fov_y_radians * 0.5f);
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (far_z + near_z) / (near_z - far_z);
    r.m[11] = -1.0f;
    r.m[14] = 2.0f * far_z * near_z / (near_z - far_z);
    return r;
}

Mat4 Mat4LookAt(const float eye[3], const float at[3], const float up[3]) {
    float f[3] = {at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]};
    float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (float& v : f) v /= fl;
    float s[3] = {f[1] * up[2] - f[2] * up[1], f[2] * up[0] - f[0] * up[2], f[0] * up[1] - f[1] * up[0]};
    float sl = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    for (float& v : s) v /= sl;
    const float u[3] = {s[1] * f[2] - s[2] * f[1], s[2] * f[0] - s[0] * f[2], s[0] * f[1] - s[1] * f[0]};
    Mat4 r = Mat4Identity();
    r.m[0] = s[0]; r.m[4] = s[1]; r.m[8] = s[2];
    r.m[1] = u[0]; r.m[5] = u[1]; r.m[9] = u[2];
    r.m[2] = -f[0]; r.m[6] = -f[1]; r.m[10] = -f[2];
    r.m[12] = -(s[0] * eye[0] + s[1] * eye[1] + s[2] * eye[2]);
    r.m[13] = -(u[0] * eye[0] + u[1] * eye[1] + u[2] * eye[2]);
    r.m[14] = f[0] * eye[0] + f[1] * eye[1] + f[2] * eye[2];
    return r;
}

Mat4 Mat4Translate(float x, float y, float z) {
    Mat4 r = Mat4Identity();
    r.m[12] = x; r.m[13] = y; r.m[14] = z;
    return r;
}

Mat4 Mat4RotateZ(float radians) {
    Mat4 r = Mat4Identity();
    const float c = std::cos(radians), s = std::sin(radians);
    r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c;
    return r;
}

constexpr int kMeshFloats = 11;
struct Mesh3d {
    float* v;
    int count;
    int capacity;
};

struct MeshMaterial {
    float r, g, b, metal, gloss;
};

void MeshVertex(Mesh3d& mesh, float x, float y, float z, float nx, float ny, float nz,
                const MeshMaterial& mat) {
    if (mesh.count >= mesh.capacity) {
        return;
    }
    float* p = mesh.v + mesh.count * kMeshFloats;
    const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
    const float k = len > 0.0f ? 1.0f / len : 0.0f;
    const float values[kMeshFloats] = {x, y, z, nx * k, ny * k, nz * k, mat.r, mat.g, mat.b, mat.metal, mat.gloss};
    MemoryCopyBytes(p, values, sizeof(values));
    ++mesh.count;
}

struct V3 {
    float x, y, z;
};
void MeshQuad(Mesh3d& mesh, V3 a, V3 b, V3 c, V3 d, V3 na, V3 nb, V3 nc, V3 nd, const MeshMaterial& m) {
    MeshVertex(mesh, a.x, a.y, a.z, na.x, na.y, na.z, m);
    MeshVertex(mesh, b.x, b.y, b.z, nb.x, nb.y, nb.z, m);
    MeshVertex(mesh, c.x, c.y, c.z, nc.x, nc.y, nc.z, m);
    MeshVertex(mesh, a.x, a.y, a.z, na.x, na.y, na.z, m);
    MeshVertex(mesh, c.x, c.y, c.z, nc.x, nc.y, nc.z, m);
    MeshVertex(mesh, d.x, d.y, d.z, nd.x, nd.y, nd.z, m);
}

void MeshFlatQuad(Mesh3d& mesh, V3 a, V3 b, V3 c, V3 d, V3 n, const MeshMaterial& m) {
    MeshQuad(mesh, a, b, c, d, n, n, n, n, m);
}

void MeshRoundedBox(Mesh3d& mesh, float x0, float x1, float y0, float y1, float z0, float z1,
                    float bevel, const MeshMaterial& m) {
    const float b = bevel;
    MeshFlatQuad(mesh, {x0 + b, y0 + b, z1}, {x1 - b, y0 + b, z1}, {x1 - b, y1 - b, z1}, {x0 + b, y1 - b, z1},
                 {0, 0, 1}, m);
    const V3 nf = {0, 0, 1};
    MeshQuad(mesh, {x0, y0, z1 - b}, {x1, y0, z1 - b}, {x1 - b, y0 + b, z1}, {x0 + b, y0 + b, z1},
             {0, -1, 0}, {0, -1, 0}, nf, nf, m);
    MeshQuad(mesh, {x1 - b, y1 - b, z1}, {x1, y1, z1 - b}, {x0, y1, z1 - b}, {x0 + b, y1 - b, z1},
             nf, {0, 1, 0}, {0, 1, 0}, nf, m);
    MeshQuad(mesh, {x0, y1, z1 - b}, {x0, y0, z1 - b}, {x0 + b, y0 + b, z1}, {x0 + b, y1 - b, z1},
             {-1, 0, 0}, {-1, 0, 0}, nf, nf, m);
    MeshQuad(mesh, {x1, y0, z1 - b}, {x1, y1, z1 - b}, {x1 - b, y1 - b, z1}, {x1 - b, y0 + b, z1},
             {1, 0, 0}, {1, 0, 0}, nf, nf, m);
    MeshFlatQuad(mesh, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1 - b}, {x0, y0, z1 - b}, {0, -1, 0}, m);
    MeshFlatQuad(mesh, {x1, y1, z0}, {x0, y1, z0}, {x0, y1, z1 - b}, {x1, y1, z1 - b}, {0, 1, 0}, m);
    MeshFlatQuad(mesh, {x0, y1, z0}, {x0, y0, z0}, {x0, y0, z1 - b}, {x0, y1, z1 - b}, {-1, 0, 0}, m);
    MeshFlatQuad(mesh, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1 - b}, {x1, y0, z1 - b}, {1, 0, 0}, m);
}

void MeshRodX(Mesh3d& mesh, float x0, float x1, float r, float y, float z, int segments,
              const MeshMaterial& m, bool caps) {
    constexpr float kTau = 6.28318530718f;
    for (int i = 0; i < segments; ++i) {
        const float a0 = kTau * i / segments, a1 = kTau * (i + 1) / segments;
        const float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
        MeshQuad(mesh, {x0, y + r * c0, z + r * s0}, {x1, y + r * c0, z + r * s0}, {x1, y + r * c1, z + r * s1},
                 {x0, y + r * c1, z + r * s1}, {0, c0, s0}, {0, c0, s0}, {0, c1, s1}, {0, c1, s1}, m);
        if (caps) {
            MeshVertex(mesh, x0, y, z, -1, 0, 0, m);
            MeshVertex(mesh, x0, y + r * c1, z + r * s1, -1, 0, 0, m);
            MeshVertex(mesh, x0, y + r * c0, z + r * s0, -1, 0, 0, m);
            MeshVertex(mesh, x1, y, z, 1, 0, 0, m);
            MeshVertex(mesh, x1, y + r * c0, z + r * s0, 1, 0, 0, m);
            MeshVertex(mesh, x1, y + r * c1, z + r * s1, 1, 0, 0, m);
        }
    }
}

void MeshRingX(Mesh3d& mesh, float x, float R, float r, float y, float z, int segments, int sides,
               const MeshMaterial& m) {
    constexpr float kTau = 6.28318530718f;
    for (int i = 0; i < segments; ++i) {
        for (int j = 0; j < sides; ++j) {
            V3 p[4], n[4];
            for (int k = 0; k < 4; ++k) {
                const int ii = i + (k == 1 || k == 2 ? 1 : 0);
                const int jj = j + (k >= 2 ? 1 : 0);
                const float a = kTau * ii / segments, b = kTau * jj / sides;
                const float ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b);
                n[k] = {sb, ca * cb, sa * cb};
                p[k] = {x + r * sb, y + (R + r * cb) * ca, z + (R + r * cb) * sa};
            }
            MeshQuad(mesh, p[0], p[1], p[2], p[3], n[0], n[1], n[2], n[3], m);
        }
    }
}

void MeshDiscZ(Mesh3d& mesh, float cx, float cy, float z0, float z1, float r, float bevel, int segments,
               const MeshMaterial& m) {
    constexpr float kTau = 6.28318530718f;
    const float b = bevel;
    for (int i = 0; i < segments; ++i) {
        const float a0 = kTau * i / segments, a1 = kTau * (i + 1) / segments;
        const float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
        MeshVertex(mesh, cx, cy, z1, 0, 0, 1, m);
        MeshVertex(mesh, cx + (r - b) * c0, cy + (r - b) * s0, z1, 0, 0, 1, m);
        MeshVertex(mesh, cx + (r - b) * c1, cy + (r - b) * s1, z1, 0, 0, 1, m);
        MeshQuad(mesh, {cx + r * c0, cy + r * s0, z1 - b}, {cx + r * c1, cy + r * s1, z1 - b},
                 {cx + (r - b) * c1, cy + (r - b) * s1, z1}, {cx + (r - b) * c0, cy + (r - b) * s0, z1},
                 {c0, s0, 0}, {c1, s1, 0}, {0, 0, 1}, {0, 0, 1}, m);
        MeshQuad(mesh, {cx + r * c0, cy + r * s0, z0}, {cx + r * c1, cy + r * s1, z0},
                 {cx + r * c1, cy + r * s1, z1 - b}, {cx + r * c0, cy + r * s0, z1 - b}, {c0, s0, 0},
                 {c1, s1, 0}, {c1, s1, 0}, {c0, s0, 0}, m);
    }
}

unsigned int LinkGl3dProgram(const char* vertex, const char* fragment, const char* const* attribs,
                             int attrib_count) {
    static const char* const kVersions[2] = {"#version 150\n", "#version 130\n"};
    for (const char* version : kVersions) {
        const unsigned int vs = CompileOverlayShader(0x8B31, version, vertex);
        const unsigned int fs = vs ? CompileOverlayShader(0x8B30, version, fragment) : 0;
        if (!vs || !fs) {
            continue;
        }
        const unsigned int program = g_sh.create_program();
        g_sh.attach_shader(program, vs);
        g_sh.attach_shader(program, fs);
        for (int i = 0; i < attrib_count; ++i) {
            g_sh.bind_attrib_location(program, static_cast<unsigned int>(i), attribs[i]);
        }
        g_sh.link_program(program);
        int linked = 0;
        g_sh.get_program_iv(program, 0x8B82, &linked);
        if (linked) {
            return program;
        }
    }
    Log(kOwner, "3d layer: a program did not compile or link");
    return 0;
}

struct Gl3dTarget {
    unsigned int fbo, color, depth;
    int w, h;
};

bool EnsureGl3dTarget(Gl3dTarget& t, int w, int h) {
    if (t.fbo && t.w == w && t.h == h) {
        return true;
    }
    Gl3dFns& f = g_gl3d;
    if (!t.fbo) {
        f.gen_framebuffers(1, &t.fbo);
        g_sh.gen_textures(1, &t.color);
        f.gen_renderbuffers(1, &t.depth);
    }
    int saved_texture = 0, saved_rb = 0;
    g_gl.get_integerv(kGlTextureBinding2D, &saved_texture);
    g_gl.get_integerv(0x8CA7, &saved_rb);
    g_sh.bind_texture(kGlTexture2D, t.color);
    g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2601);
    g_sh.tex_parameteri(kGlTexture2D, 0x2800, 0x2601);
    g_sh.tex_parameteri(kGlTexture2D, 0x2802, 0x812F);
    g_sh.tex_parameteri(kGlTexture2D, 0x2803, 0x812F);
    g_sh.tex_image_2d(kGlTexture2D, 0, 0x8058, w, h, 0, 0x1908, 0x1401, nullptr);
    f.bind_renderbuffer(kGl3dRenderbuffer, t.depth);
    f.renderbuffer_storage(kGl3dRenderbuffer, kGl3dDepthComponent24, w, h);
    f.bind_framebuffer(kGl3dFramebuffer, t.fbo);
    f.framebuffer_texture_2d(kGl3dFramebuffer, kGl3dColorAttachment0, kGlTexture2D, t.color, 0);
    f.framebuffer_renderbuffer(kGl3dFramebuffer, kGl3dDepthAttachment, kGl3dRenderbuffer, t.depth);
    const bool complete = f.check_framebuffer_status(kGl3dFramebuffer) == kGl3dFramebufferComplete;
    g_sh.bind_texture(kGlTexture2D, static_cast<unsigned int>(saved_texture));
    f.bind_renderbuffer(kGl3dRenderbuffer, static_cast<unsigned int>(saved_rb));
    t.w = w;
    t.h = h;
    if (!complete) {
        Log(kOwner, "3d layer: off-screen picture incomplete");
    }
    return complete;
}

struct Gl3dSaved {
    int draw_fbo, read_fbo, program, vao, array_buffer, texture, texture_unit;
    int viewport[4];
    int depth_func;
    unsigned char depth_mask;
    float clear_color[4];
    float clear_depth;
    unsigned char depth, blend, cull, scissor, stencil;
    int src_rgb, dst_rgb, src_alpha, dst_alpha, equation;
};
Gl3dSaved g_gl3d_saved = {};

bool BeginGl3dPass(Gl3dTarget& t) {
    Gl3dSaved& s = g_gl3d_saved;
    for (int i = 0; i < 16 && g_sh.get_error() != 0; ++i) {
    }
    g_gl.get_integerv(kGl3dDrawFramebufferBinding, &s.draw_fbo);
    g_gl.get_integerv(kGl3dReadFramebufferBinding, &s.read_fbo);
    g_gl.get_integerv(kGlCurrentProgram, &s.program);
    g_gl.get_integerv(kGlVertexArrayBinding, &s.vao);
    g_gl.get_integerv(kGlArrayBufferBinding, &s.array_buffer);
    g_gl.get_integerv(kGlActiveTexture, &s.texture_unit);
    g_gl.get_integerv(kGlViewport, s.viewport);
    g_gl.get_integerv(0x0B74, &s.depth_func);
    g_gl.get_booleanv(0x0B72, &s.depth_mask);
    g_gl.get_floatv(0x0C22, s.clear_color);
    g_gl.get_floatv(0x0B73, &s.clear_depth);
    g_gl.get_integerv(0x80C9, &s.src_rgb);
    g_gl.get_integerv(0x80C8, &s.dst_rgb);
    g_gl.get_integerv(0x80CB, &s.src_alpha);
    g_gl.get_integerv(0x80CA, &s.dst_alpha);
    g_gl.get_integerv(0x8009, &s.equation);
    s.depth = g_gl.is_enabled(kGlDepthTest);
    s.blend = g_gl.is_enabled(kGlBlend);
    s.cull = g_gl.is_enabled(kGlCullFace);
    s.scissor = g_gl.is_enabled(kGlScissorTest);
    s.stencil = g_gl.is_enabled(kGlStencilTest);
    if (g_sh.active_texture) {
        g_sh.active_texture(kGlTexture0);
    }
    g_gl.get_integerv(kGlTextureBinding2D, &s.texture);
    g_gl3d.bind_framebuffer(kGl3dFramebuffer, t.fbo);
    g_sh.viewport(0, 0, t.w, t.h);
    g_gl.disable(kGlScissorTest);
    g_gl.disable(kGlStencilTest);
    g_gl3d.depth_mask(1);
    g_gl.clear_color(0.0f, 0.0f, 0.0f, 0.0f);
    g_gl3d.clear_depth(1.0);
    g_gl.clear(kGlColorBufferBit | 0x00000100);
    g_gl.enable(kGlDepthTest);
    g_gl3d.depth_func(0x0203);
    g_gl.disable(kGlCullFace);
    g_gl.disable(kGlBlend);
    if (g_sh.blend_equation) {
        g_sh.blend_equation(0x8006);
    }
    GlStep("3d: begin");
    return !g_gl_frame_bad;
}

void EndGl3dPass() {
    Gl3dSaved& s = g_gl3d_saved;
    g_gl3d.bind_framebuffer(kGl3dDrawFramebuffer, static_cast<unsigned int>(s.draw_fbo));
    g_gl3d.bind_framebuffer(kGl3dReadFramebuffer, static_cast<unsigned int>(s.read_fbo));
    g_sh.bind_texture(kGlTexture2D, static_cast<unsigned int>(s.texture));
    g_sh.bind_vertex_array(static_cast<unsigned int>(s.vao));
    g_sh.bind_buffer(kGlArrayBuffer, static_cast<unsigned int>(s.array_buffer));
    g_sh.use_program(static_cast<unsigned int>(s.program));
    if (g_sh.active_texture) {
        g_sh.active_texture(static_cast<unsigned int>(s.texture_unit));
    }
    g_sh.viewport(s.viewport[0], s.viewport[1], s.viewport[2], s.viewport[3]);
    g_gl3d.depth_func(static_cast<unsigned int>(s.depth_func));
    g_gl3d.depth_mask(s.depth_mask);
    g_gl.clear_color(s.clear_color[0], s.clear_color[1], s.clear_color[2], s.clear_color[3]);
    g_gl3d.clear_depth(s.clear_depth);
    if (g_sh.blend_func_separate) {
        g_sh.blend_func_separate(static_cast<unsigned int>(s.src_rgb), static_cast<unsigned int>(s.dst_rgb),
                                 static_cast<unsigned int>(s.src_alpha), static_cast<unsigned int>(s.dst_alpha));
    } else {
        g_sh.blend_func(static_cast<unsigned int>(s.src_rgb), static_cast<unsigned int>(s.dst_rgb));
    }
    if (g_sh.blend_equation) {
        g_sh.blend_equation(static_cast<unsigned int>(s.equation));
    }
    s.depth ? g_gl.enable(kGlDepthTest) : g_gl.disable(kGlDepthTest);
    s.blend ? g_gl.enable(kGlBlend) : g_gl.disable(kGlBlend);
    s.cull ? g_gl.enable(kGlCullFace) : g_gl.disable(kGlCullFace);
    s.scissor ? g_gl.enable(kGlScissorTest) : g_gl.disable(kGlScissorTest);
    s.stencil ? g_gl.enable(kGlStencilTest) : g_gl.disable(kGlStencilTest);
    GlStep("3d: end");
}
