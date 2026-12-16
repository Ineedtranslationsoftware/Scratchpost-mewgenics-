constexpr float kFuelTubeX0 = -0.62f, kFuelTubeX1 = 1.28f, kFuelTubeR = 0.24f, kFuelTubeZ = 0.27f;
constexpr int kFuelSections = 10;
constexpr float kFuelGaugeX = -1.06f, kFuelGaugeY = 0.0f, kFuelGaugeR = 0.36f;
constexpr int kFuelMeshMaxVertices = 48000;
constexpr int kFuelSupersample = 2;

float g_fuel_mesh_data[kFuelMeshMaxVertices * kMeshFloats];
float g_fuel_glass_data[4096 * kMeshFloats];
float g_fuel_needle_data[512 * kMeshFloats];
float g_fuel_band_data[8192 * kMeshFloats];

struct FuelMeterGl {
    bool tried, ok;
    unsigned int mesh_prog, steam_prog, vao, mesh_vbo, glass_vbo, needle_vbo, band_vbo;
    int mesh_count, glass_count, needle_count, band_count;
    int u_mvp, u_model, u_eye;
    int s_mvp, s_eye, s_time, s_tube, s_fill, s_tint, s_parts;
    Gl3dTarget target;
};
FuelMeterGl g_fuel_gl = {};

constexpr int kFuelPartBack = 1;
constexpr int kFuelPartBands = 2;
constexpr int kFuelPartNeedle = 4;
constexpr int kFuelPartSteam = 8;
constexpr int kFuelPartGlassBase = 16;
constexpr int kFuelPartGlassShine = 32;
struct FuelMeterLook {
    float fuel;
    float ghost_from, ghost_to;
    int ghost_kind;
    float seconds;
    int parts;
    bool neutral_steam;
    bool no_shake;
};

static const char kFuelMeshVertex[] =
    "in vec3 a_pos;\nin vec3 a_n;\nin vec3 a_col;\nin vec2 a_mg;\n"
    "out vec3 v_pos;\nout vec3 v_n;\nout vec3 v_col;\nout vec2 v_mg;\n"
    "uniform mat4 u_mvp;\nuniform mat4 u_model;\n"
    "void main() {\n"
    "  vec4 w = u_model * vec4(a_pos, 1.0);\n"
    "  v_pos = w.xyz;\n  v_n = mat3(u_model) * a_n;\n  v_col = a_col;\n  v_mg = a_mg;\n"
    "  gl_Position = u_mvp * vec4(a_pos, 1.0);\n}\n";

static const char kFuelMeshFragment[] =
    "in vec3 v_pos;\nin vec3 v_n;\nin vec3 v_col;\nin vec2 v_mg;\nout vec4 o_col;\n"
    "uniform vec3 u_eye;\n"
    "vec3 room(vec3 r) {\n"
    "  float t = clamp(r.y * 0.5 + 0.5, 0.0, 1.0);\n"
    "  vec3 c = mix(vec3(0.04, 0.035, 0.03), vec3(0.55, 0.47, 0.38), smoothstep(0.45, 0.95, t));\n"
    "  c += vec3(0.9, 0.8, 0.65) * pow(max(dot(r, normalize(vec3(-0.6, 0.7, 0.5))), 0.0), 24.0);\n"
    "  return c;\n}\n"
    "void main() {\n"
    "  vec3 n = normalize(v_n);\n  vec3 v = normalize(u_eye - v_pos);\n"
    "  if (dot(n, v) < 0.0) n = -n;\n"
    "  vec3 l1 = normalize(vec3(-0.55, 0.75, 0.9));\n  vec3 l2 = normalize(vec3(0.7, -0.25, 0.6));\n"
    "  float d1 = max(dot(n, l1), 0.0);\n  float d2 = max(dot(n, l2), 0.0);\n"
    "  float metal = v_mg.x;\n  float gloss = v_mg.y;\n"
    "  vec3 h = normalize(l1 + v);\n"
    "  float sp = pow(max(dot(n, h), 0.0), mix(10.0, 90.0, gloss));\n"
    "  vec3 diffuse = v_col * (0.16 + 0.85 * d1 + 0.22 * d2);\n"
    "  vec3 shiny = v_col * (room(reflect(-v, n)) * 1.35 + 0.06 + 0.25 * d1);\n"
    "  vec3 c = mix(diffuse, shiny, metal);\n"
    "  c += mix(vec3(0.12), v_col * 1.3, metal) * sp * (0.3 + 0.9 * gloss);\n"
    "  c += pow(1.0 - max(dot(n, v), 0.0), 4.0) * 0.05;\n"
    "  o_col = vec4(c, 1.0);\n}\n";

static const char kFuelSteamVertex[] =
    "in vec3 a_pos;\nout vec3 v_pos;\nuniform mat4 u_mvp;\n"
    "void main() { v_pos = a_pos; gl_Position = u_mvp * vec4(a_pos, 1.0); }\n";

static const char kFuelSteamFragment[] =
    "in vec3 v_pos;\nout vec4 o_col;\n"
    "uniform vec3 u_eye;\nuniform float u_time;\n"
    "uniform vec4 u_tube;\n"
    "uniform vec4 u_fill;\n"
    "uniform vec3 u_tint;\n"
    "uniform vec3 u_parts;\n"
    "float hash(vec3 p) {\n"
    "  p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));\n  p *= 17.0;\n"
    "  return fract(p.x * p.y * p.z * (p.x + p.y + p.z));\n}\n"
    "float vnoise(vec3 x) {\n"
    "  vec3 i = floor(x);\n  vec3 f = fract(x);\n  f = f * f * (3.0 - 2.0 * f);\n"
    "  return mix(mix(mix(hash(i), hash(i + vec3(1, 0, 0)), f.x),\n"
    "                 mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),\n"
    "             mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x),\n"
    "                 mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y), f.z);\n}\n"
    "float fbm(vec3 p) {\n"
    "  float a = 0.5;\n  float s = 0.0;\n"
    "  for (int i = 0; i < 4; i++) { s += a * vnoise(p); p = p * 2.03 + vec3(1.7, 9.2, 3.1); a *= 0.5; }\n"
    "  return s;\n}\n"
    "void main() {\n"
    "  float zc = u_tube.w;\n  float R = u_tube.z;\n"
    "  vec3 rd = normalize(v_pos - u_eye);\n"
    "  vec3 nsurf = normalize(vec3(0.0, v_pos.y, v_pos.z - zc));\n"
    "  if (dot(nsurf, rd) > 0.0) discard;\n"
    "  vec2 o = vec2(u_eye.y, u_eye.z - zc);\n  vec2 d = vec2(rd.y, rd.z);\n"
    "  float a = dot(d, d);\n  float b = dot(o, d);\n  float c = dot(o, o) - R * R;\n"
    "  float disc = max(b * b - a * c, 0.0);\n  float sq = sqrt(disc);\n"
    "  float t0 = (-b - sq) / a;\n  float t1 = (-b + sq) / a;\n"
    "  const int N = 28;\n  float dt = (t1 - t0) / float(N);\n"
    "  vec4 acc = vec4(0.0);\n"
    "  float pulse = 0.35 + 0.65 * (0.5 + 0.5 * sin(u_time * 6.0));\n"
    "  for (int i = 0; i < N; i++) {\n"
    "    vec3 p = u_eye + rd * (t0 + (float(i) + 0.5) * dt);\n"
    "    if (p.x < u_tube.x || p.x > u_tube.y) continue;\n"
    "    vec2 yz = vec2(p.y, p.z - zc);\n"
    "    float rho = length(yz) / R;\n"
    "    float ang = u_time * 0.7 + p.x * 1.6;\n"
    "    vec3 q = vec3(p.x - u_time * 0.22, cos(ang) * yz.x - sin(ang) * yz.y, sin(ang) * yz.x + cos(ang) * yz.y);\n"
    "    float n = fbm(q * vec3(4.2, 7.5, 7.5) + vec3(0.0, u_time * 0.2, 0.0));\n"
    "    float filled = smoothstep(u_fill.x + 0.03, u_fill.x - 0.05, p.x);\n"
    "    float preview = 0.0;\n"
    "    if (u_fill.z > 0.5) preview = smoothstep(u_fill.y + 0.03, u_fill.y - 0.05, p.x) * (1.0 - filled);\n"
    "    float wisp = smoothstep(0.38, 0.85, n);\n"
    "    float dens = (0.08 + 1.6 * wisp) * (1.0 - rho * rho * 0.6);\n"
    "    float am = dens * filled * (0.11 + 0.07 * u_fill.w);\n"
    "    float ap = (0.05 + dens) * preview * 0.2 * pulse;\n"
    "    vec3 col = u_tint * (0.55 + 0.8 * wisp) * (0.75 + 0.4 * (yz.x / R * 0.5 + 0.5));\n"
    "    vec3 pcol = u_fill.z > 1.5 ? vec3(1.0, 0.25, 0.16) : vec3(0.55, 0.68, 0.8);\n"
    "    float aa = am + ap;\n"
    "    acc.rgb += (1.0 - acc.a) * (col * am + pcol * ap);\n"
    "    acc.a += (1.0 - acc.a) * aa;\n"
    "  }\n"
    "  vec3 hit = u_eye + rd * t0;\n"
    "  vec3 gn = normalize(vec3(0.0, hit.y, hit.z - zc));\n"
    "  float fres = pow(1.0 - abs(dot(gn, -rd)), 3.0);\n"
    "  float streak = smoothstep(0.5, 0.72, gn.y) * smoothstep(0.97, 0.78, gn.y);\n"
    "  vec4 base = vec4(vec3(0.015, 0.018, 0.02), 0.34) * u_parts.y;\n"
    "  float sa = fres * 0.4 + streak * 0.35;\n"
    "  vec4 shine = vec4(vec3(0.7, 0.78, 0.8) * (fres * 0.45 + streak * 0.5), sa) * u_parts.z;\n"
    "  acc *= u_parts.x;\n"
    "  vec4 inner = acc + (1.0 - acc.a) * base;\n"
    "  o_col = shine + (1.0 - shine.a) * inner;\n}\n";

void MeshHalfBandX(Mesh3d& mesh, float x0, float x1, float r, float y, float z, int segments,
                   const MeshMaterial& m) {
    constexpr float kPi = 3.14159265359f;
    for (int i = 0; i < segments; ++i) {
        const float a0 = -kPi * 0.5f + kPi * i / segments, a1 = -kPi * 0.5f + kPi * (i + 1) / segments;
        const float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
        MeshQuad(mesh, {x0, y + r * s0, z + r * c0}, {x1, y + r * s0, z + r * c0}, {x1, y + r * s1, z + r * c1},
                 {x0, y + r * s1, z + r * c1}, {0, s0, c0}, {0, s0, c0}, {0, s1, c1}, {0, s1, c1}, m);
        const float ri = r - 0.012f;
        MeshFlatQuad(mesh, {x0, y + ri * s0, z + ri * c0}, {x0, y + r * s0, z + r * c0}, {x0, y + r * s1, z + r * c1},
                     {x0, y + ri * s1, z + ri * c1}, {-1, 0, 0}, m);
        MeshFlatQuad(mesh, {x1, y + r * s0, z + r * c0}, {x1, y + ri * s0, z + ri * c0}, {x1, y + ri * s1, z + ri * c1},
                     {x1, y + r * s1, z + r * c1}, {1, 0, 0}, m);
    }
}

void FuelTickQuad(Mesh3d& mesh, float angle, float r0, float r1, float half_width, float z,
                  const MeshMaterial& m) {
    const float dx = -std::sin(angle), dy = std::cos(angle);
    const float px = dy, py = -dx;
    const float cx = kFuelGaugeX, cy = kFuelGaugeY;
    MeshFlatQuad(mesh, {cx + dx * r0 - px * half_width, cy + dy * r0 - py * half_width, z},
                 {cx + dx * r0 + px * half_width, cy + dy * r0 + py * half_width, z},
                 {cx + dx * r1 + px * half_width, cy + dy * r1 + py * half_width, z},
                 {cx + dx * r1 - px * half_width, cy + dy * r1 - py * half_width, z}, {0, 0, 1}, m);
}

float FuelNeedleAngle(float fuel) {
    const float t = fuel < 0.0f ? 0.0f : (fuel > 10.0f ? 10.0f : fuel);
    return 2.35619449f - 4.71238898f * t / 10.0f;
}

void BuildFuelMeterMeshes(Mesh3d& mesh, Mesh3d& glass, Mesh3d& needle, Mesh3d& bands) {
    const MeshMaterial iron = {0.11f, 0.095f, 0.08f, 0.45f, 0.35f};
    const MeshMaterial brass = {0.78f, 0.55f, 0.24f, 1.0f, 0.78f};
    const MeshMaterial brass_dark = {0.42f, 0.27f, 0.11f, 1.0f, 0.55f};
    const MeshMaterial face = {0.07f, 0.065f, 0.06f, 0.0f, 0.25f};
    const MeshMaterial ink = {0.82f, 0.74f, 0.58f, 0.0f, 0.3f};
    const MeshMaterial red = {0.62f, 0.09f, 0.05f, 0.3f, 0.6f};
    const MeshMaterial soot = {0.2f, 0.2f, 0.21f, 0.0f, 0.2f};
    MeshRoundedBox(mesh, -1.45f, 1.45f, -0.5f, 0.5f, -0.14f, 0.0f, 0.045f, iron);
    const float rivets[6][2] = {{-1.36f, 0.41f}, {-1.36f, -0.41f}, {1.36f, 0.41f}, {1.36f, -0.41f},
                                {-0.7f, 0.41f}, {-0.7f, -0.41f}};
    for (const auto& r : rivets) {
        MeshDiscZ(mesh, r[0], r[1], -0.02f, 0.035f, 0.035f, 0.02f, 20, brass_dark);
    }
    const float x0 = kFuelTubeX0, x1 = kFuelTubeX1, R = kFuelTubeR, z = kFuelTubeZ;
    MeshRodX(mesh, x0 - 0.09f, x0, R + 0.05f, 0.0f, z, 48, brass, true);
    MeshRodX(mesh, x0 - 0.13f, x0 - 0.09f, R + 0.09f, 0.0f, z - 0.02f, 48, brass_dark, true);
    MeshRodX(mesh, x1, x1 + 0.09f, R + 0.05f, 0.0f, z, 48, brass, true);
    MeshRodX(mesh, x1 + 0.09f, x1 + 0.13f, R + 0.09f, 0.0f, z - 0.02f, 48, brass_dark, true);
    MeshRingX(mesh, x0 - 0.005f, R + 0.05f, 0.022f, 0.0f, z, 48, 8, brass);
    MeshRingX(mesh, x1 + 0.005f, R + 0.05f, 0.022f, 0.0f, z, 48, 8, brass);
    const float cell = (x1 - x0) / kFuelSections;
    for (int i = 1; i < kFuelSections; ++i) {
        const float bx = x0 + cell * i;
        const MeshMaterial& band = i == kFuelSections - 1 ? red : brass;
        MeshHalfBandX(bands, bx - 0.017f, bx + 0.017f, R + 0.012f, 0.0f, z, 32, band);
    }
    const float clamps[2] = {x0 + cell * 2.5f, x0 + cell * 7.5f};
    for (float cx : clamps) {
        MeshRoundedBox(mesh, cx - 0.05f, cx + 0.05f, R - 0.02f, R + 0.07f, -0.02f, z + 0.03f, 0.015f, brass_dark);
        MeshRoundedBox(mesh, cx - 0.05f, cx + 0.05f, -R - 0.07f, -R + 0.02f, -0.02f, z + 0.03f, 0.015f, brass_dark);
    }
    const float gx = kFuelGaugeX, gy = kFuelGaugeY, gr = kFuelGaugeR;
    MeshDiscZ(mesh, gx, gy, -0.02f, 0.12f, gr, 0.035f, 64, brass);
    MeshDiscZ(mesh, gx, gy, 0.1f, 0.125f, gr * 0.8f, 0.0f, 64, face);
    for (int i = 0; i <= 10; ++i) {
        const float a = FuelNeedleAngle(static_cast<float>(i));
        const bool longer = i == 0 || i == 5 || i == 10;
        FuelTickQuad(mesh, a, gr * (longer ? 0.5f : 0.58f), gr * 0.74f, longer ? 0.012f : 0.007f, 0.127f,
                     i == 10 ? red : (i == 0 ? soot : ink));
    }
    for (int k = 0; k < 6; ++k) {
        const float a0 = FuelNeedleAngle(9.0f + k / 6.0f), a1 = FuelNeedleAngle(9.0f + (k + 1) / 6.0f);
        const float rin = gr * 0.66f, rout = gr * 0.76f;
        MeshFlatQuad(mesh, {gx - std::sin(a0) * rin, gy + std::cos(a0) * rin, 0.126f},
                     {gx - std::sin(a1) * rin, gy + std::cos(a1) * rin, 0.126f},
                     {gx - std::sin(a1) * rout, gy + std::cos(a1) * rout, 0.126f},
                     {gx - std::sin(a0) * rout, gy + std::cos(a0) * rout, 0.126f}, {0, 0, 1}, red);
    }
    MeshRodX(glass, x0, x1, R, 0.0f, z, 64, brass, false);
    const MeshMaterial needle_brass = {0.85f, 0.6f, 0.28f, 1.0f, 0.8f};
    MeshFlatQuad(needle, {-0.012f, -0.05f, 0.14f}, {0.012f, -0.05f, 0.14f}, {0.004f, gr * 0.7f, 0.14f},
                 {-0.004f, gr * 0.7f, 0.14f}, {0, 0, 1}, needle_brass);
    MeshFlatQuad(needle, {-0.007f, gr * 0.55f, 0.141f}, {0.007f, gr * 0.55f, 0.141f}, {0.004f, gr * 0.7f, 0.141f},
                 {-0.004f, gr * 0.7f, 0.141f}, {0, 0, 1}, red);
    MeshDiscZ(needle, 0.0f, 0.0f, 0.13f, 0.16f, 0.03f, 0.012f, 24, brass);
}

void FuelUploadMesh(unsigned int vbo, const Mesh3d& mesh) {
    g_sh.bind_buffer(kGlArrayBuffer, vbo);
    g_sh.buffer_data(kGlArrayBuffer, static_cast<std::intptr_t>(mesh.count) * kMeshFloats * sizeof(float),
                     mesh.v, kGl3dStaticDraw);
}

bool PrepareFuelMeter3d() {
    FuelMeterGl& g = g_fuel_gl;
    if (g.tried) {
        return g.ok;
    }
    if (!PrepareGl3d()) {
        return false;
    }
    g.tried = true;
    static const char* const kMeshAttribs[4] = {"a_pos", "a_n", "a_col", "a_mg"};
    g.mesh_prog = LinkGl3dProgram(kFuelMeshVertex, kFuelMeshFragment, kMeshAttribs, 4);
    g.steam_prog = LinkGl3dProgram(kFuelSteamVertex, kFuelSteamFragment, kMeshAttribs, 1);
    if (!g.mesh_prog || !g.steam_prog) {
        return false;
    }
    g.u_mvp = g_sh.get_uniform_location(g.mesh_prog, "u_mvp");
    g.u_model = g_sh.get_uniform_location(g.mesh_prog, "u_model");
    g.u_eye = g_sh.get_uniform_location(g.mesh_prog, "u_eye");
    g.s_mvp = g_sh.get_uniform_location(g.steam_prog, "u_mvp");
    g.s_eye = g_sh.get_uniform_location(g.steam_prog, "u_eye");
    g.s_time = g_sh.get_uniform_location(g.steam_prog, "u_time");
    g.s_tube = g_sh.get_uniform_location(g.steam_prog, "u_tube");
    g.s_fill = g_sh.get_uniform_location(g.steam_prog, "u_fill");
    g.s_tint = g_sh.get_uniform_location(g.steam_prog, "u_tint");
    g.s_parts = g_sh.get_uniform_location(g.steam_prog, "u_parts");
    Mesh3d mesh = {g_fuel_mesh_data, 0, kFuelMeshMaxVertices};
    Mesh3d glass = {g_fuel_glass_data, 0, 4096};
    Mesh3d needle = {g_fuel_needle_data, 0, 512};
    Mesh3d bands = {g_fuel_band_data, 0, 8192};
    BuildFuelMeterMeshes(mesh, glass, needle, bands);
    int saved_vao = 0, saved_buffer = 0;
    g_gl.get_integerv(kGlVertexArrayBinding, &saved_vao);
    g_gl.get_integerv(kGlArrayBufferBinding, &saved_buffer);
    g_sh.gen_vertex_arrays(1, &g.vao);
    g_sh.gen_buffers(1, &g.mesh_vbo);
    g_sh.gen_buffers(1, &g.glass_vbo);
    g_sh.gen_buffers(1, &g.needle_vbo);
    g_sh.gen_buffers(1, &g.band_vbo);
    g_sh.bind_vertex_array(g.vao);
    for (unsigned int i = 0; i < 4; ++i) {
        g_sh.enable_attrib(i);
    }
    FuelUploadMesh(g.mesh_vbo, mesh);
    FuelUploadMesh(g.glass_vbo, glass);
    FuelUploadMesh(g.needle_vbo, needle);
    FuelUploadMesh(g.band_vbo, bands);
    g.mesh_count = mesh.count;
    g.glass_count = glass.count;
    g.needle_count = needle.count;
    g.band_count = bands.count;
    g_sh.bind_vertex_array(static_cast<unsigned int>(saved_vao));
    g_sh.bind_buffer(kGlArrayBuffer, static_cast<unsigned int>(saved_buffer));
    const unsigned int error = g_sh.get_error();
    g.ok = error == 0 && mesh.count < kFuelMeshMaxVertices;
    char text[160];
    wsprintfA(text, "fuel meter: 3d set up (%d + %d + %d vertices, GL error 0x%X)", mesh.count, glass.count,
              needle.count, error);
    Log(kOwner, text);
    return g.ok;
}

void FuelBindMesh(unsigned int vbo) {
    constexpr int stride = kMeshFloats * sizeof(float);
    g_sh.bind_buffer(kGlArrayBuffer, vbo);
    g_sh.attrib_pointer(0, 3, kGlFloat, 0, stride, nullptr);
    g_sh.attrib_pointer(1, 3, kGlFloat, 0, stride, reinterpret_cast<const void*>(3 * sizeof(float)));
    g_sh.attrib_pointer(2, 3, kGlFloat, 0, stride, reinterpret_cast<const void*>(6 * sizeof(float)));
    g_sh.attrib_pointer(3, 2, kGlFloat, 0, stride, reinterpret_cast<const void*>(9 * sizeof(float)));
}

void FuelSteamTint(float fuel, float* rgb) {
    static const float kStops[4][4] = {{0.0f, 0.74f, 0.78f, 0.82f}, {5.0f, 0.93f, 0.88f, 0.78f},
                                       {8.0f, 1.0f, 0.68f, 0.42f}, {10.0f, 1.0f, 0.42f, 0.25f}};
    int i = 0;
    while (i < 2 && fuel > kStops[i + 1][0]) ++i;
    float t = (fuel - kStops[i][0]) / (kStops[i + 1][0] - kStops[i][0]);
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    for (int k = 0; k < 3; ++k) rgb[k] = kStops[i][k + 1] + (kStops[i + 1][k + 1] - kStops[i][k + 1]) * t;
}

void FuelMeterProject(int w, int h, float x, float y, float z, float* px, float* py) {
    const float eye[3] = {0.0f, 0.45f, 4.15f};
    const float at[3] = {0.0f, 0.0f, 0.06f};
    const float up[3] = {0.0f, 1.0f, 0.0f};
    const Mat4 vp = Mat4Mul(Mat4Perspective(0.30f, static_cast<float>(w) / static_cast<float>(h), 0.5f, 20.0f),
                            Mat4LookAt(eye, at, up));
    const float* m = vp.m;
    const float cx = m[0] * x + m[4] * y + m[8] * z + m[12];
    const float cy = m[1] * x + m[5] * y + m[9] * z + m[13];
    const float cw = m[3] * x + m[7] * y + m[11] * z + m[15];
    *px = (cx / cw * 0.5f + 0.5f) * w;
    *py = (0.5f - cy / cw * 0.5f) * h;
}

unsigned int RenderFuelMeter3d(int w, int h, const FuelMeterLook& look) {
    FuelMeterGl& g = g_fuel_gl;
    if (!PrepareFuelMeter3d() || w < 8 || h < 8 || !EnsureGl3dTarget(g.target, w, h)) {
        return 0;
    }
    if (!BeginGl3dPass(g.target)) {
        EndGl3dPass();
        return 0;
    }
    const float aspect = static_cast<float>(w) / static_cast<float>(h);
    const float eye[3] = {0.0f, 0.45f, 4.15f};
    const float at[3] = {0.0f, 0.0f, 0.06f};
    const float up[3] = {0.0f, 1.0f, 0.0f};
    const Mat4 proj = Mat4Perspective(0.30f, aspect, 0.5f, 20.0f);
    const Mat4 view = Mat4LookAt(eye, at, up);
    const int parts = look.parts ? look.parts : 0x3F;
    float shake = 0.0f;
    if (look.fuel > 7.5f && !look.no_shake) {
        shake = (look.fuel - 7.5f) * 0.0035f;
    }
    const float jx = shake * std::sin(look.seconds * 47.0f) * std::cos(look.seconds * 13.0f);
    const float jy = shake * std::sin(look.seconds * 59.0f + 1.3f);
    const Mat4 model = Mat4Translate(jx, jy, 0.0f);
    const Mat4 vp = Mat4Mul(proj, view);
    const Mat4 mvp = Mat4Mul(vp, model);
    g_sh.bind_vertex_array(g.vao);
    g_sh.use_program(g.mesh_prog);
    g_gl3d.uniform3f(g.u_eye, eye[0], eye[1], eye[2]);
    g_gl3d.uniform_matrix4fv(g.u_mvp, 1, 0, mvp.m);
    g_gl3d.uniform_matrix4fv(g.u_model, 1, 0, model.m);
    if (parts & kFuelPartBack) {
        FuelBindMesh(g.mesh_vbo);
        g_sh.draw_arrays(kGlTriangles, 0, g.mesh_count);
    }
    if (parts & kFuelPartBands) {
        FuelBindMesh(g.band_vbo);
        g_sh.draw_arrays(kGlTriangles, 0, g.band_count);
    }
    const Mat4 needle_model =
        Mat4Mul(model, Mat4Mul(Mat4Translate(kFuelGaugeX, kFuelGaugeY, 0.0f), Mat4RotateZ(FuelNeedleAngle(look.fuel))));
    const Mat4 needle_mvp = Mat4Mul(vp, needle_model);
    g_gl3d.uniform_matrix4fv(g.u_mvp, 1, 0, needle_mvp.m);
    g_gl3d.uniform_matrix4fv(g.u_model, 1, 0, needle_model.m);
    if (parts & kFuelPartNeedle) {
        FuelBindMesh(g.needle_vbo);
        g_sh.draw_arrays(kGlTriangles, 0, g.needle_count);
    }
    GlStep("fuel meter: solid parts");
    g_gl.enable(kGlBlend);
    if (g_sh.blend_func_separate) {
        g_sh.blend_func_separate(1, 0x0303, 1, 0x0303);
    } else {
        g_sh.blend_func(1, 0x0303);
    }
    g_gl3d.depth_mask(0);
    g_sh.use_program(g.steam_prog);
    g_gl3d.uniform_matrix4fv(g.s_mvp, 1, 0, mvp.m);
    g_gl3d.uniform3f(g.s_eye, eye[0] - jx, eye[1] - jy, eye[2]);
    g_gl3d.uniform1f(g.s_time, look.seconds);
    g_gl3d.uniform4f(g.s_tube, kFuelTubeX0, kFuelTubeX1, kFuelTubeR * 0.97f, kFuelTubeZ);
    const float cell = (kFuelTubeX1 - kFuelTubeX0) / kFuelSections;
    float fill = look.fuel, preview = look.fuel;
    if (look.ghost_kind == 1) {
        fill = look.ghost_to;
        preview = look.ghost_from;
    } else if (look.ghost_kind == 2) {
        preview = look.ghost_to;
    }
    const float fill_x = fill <= 0.0f ? kFuelTubeX0 - 0.2f : kFuelTubeX0 + cell * fill;
    g_gl3d.uniform4f(g.s_fill, fill_x, kFuelTubeX0 + cell * preview, static_cast<float>(look.ghost_kind),
                     look.neutral_steam ? 0.5f : look.fuel / 10.0f);
    float tint[3] = {0.92f, 0.92f, 0.92f};
    if (!look.neutral_steam) {
        FuelSteamTint(look.fuel, tint);
    }
    g_gl3d.uniform3f(g.s_parts, (parts & kFuelPartSteam) ? 1.0f : 0.0f, (parts & kFuelPartGlassBase) ? 1.0f : 0.0f,
                     (parts & kFuelPartGlassShine) ? 1.0f : 0.0f);
    g_gl3d.uniform3f(g.s_tint, tint[0], tint[1], tint[2]);
    if (parts & (kFuelPartSteam | kFuelPartGlassBase | kFuelPartGlassShine)) {
        FuelBindMesh(g.glass_vbo);
        g_sh.draw_arrays(kGlTriangles, 0, g.glass_count);
    }
    GlStep("fuel meter: steam");
    const bool bad = g_gl_frame_bad;
    EndGl3dPass();
    return bad ? 0 : g.target.color;
}

struct FuelMeterLayout {
    char path[96];
    ULONGLONG checked;
    FILETIME stamp;
    float size[2];
    float sections[kFuelSections + 1];
    float steam[5];
    float needle[5];
    float place[3];
    float shake;
    bool ok;
};
FuelMeterLayout g_fuel_layout = {};
void* g_fuel_needle_unit = nullptr;
float g_fuel_needle_shown = 0.0f;
ULONGLONG g_fuel_needle_tick = 0;
volatile LONG g_logged_fuel_meter = 0;
volatile LONG g_logged_fuel_meter_layout = 0;

void ReadFuelMeterLayout(const char* meter) {
    FuelMeterLayout& l = g_fuel_layout;
    const ULONGLONG now = GetTickCount64();
    const bool same_path = TextEquals(l.path, meter);
    if (same_path && now - l.checked < 700) {
        return;
    }
    l.checked = now;
    char relative[128];
    char path[MAX_PATH];
    wsprintfA(relative, "%s_meter_layout.txt", meter);
    WIN32_FILE_ATTRIBUTE_DATA info = {};
    if (!BuildConfigPath(path, sizeof(path), relative) ||
        !GetFileAttributesExA(path, GetFileExInfoStandard, &info)) {
        l.ok = false;
        return;
    }
    if (same_path && CompareFileTime(&info.ftLastWriteTime, &l.stamp) == 0) {
        return;
    }
    char* text = ReadCardFile(path);
    if (!text) {
        return;
    }
    lstrcpynA(l.path, meter, sizeof(l.path));
    l.stamp = info.ftLastWriteTime;
    l.shake = 0.6f;
    struct {
        const char* key;
        float* v;
        int n;
    } keys[] = {{"size", l.size, 2},     {"sections", l.sections, kFuelSections + 1},
                {"steam", l.steam, 5},   {"needle", l.needle, 5},
                {"place", l.place, 3},   {"shake", &l.shake, 1}};
    for (const char* line = text; *line;) {
        for (auto& k : keys) {
            const int n = lstrlenA(k.key);
            if (MemoryEquals(line, k.key, n) && line[n] == ' ') {
                const char* p = line + n;
                for (int i = 0; i < k.n; ++i) {
                    char* end = nullptr;
                    const double value = std::strtod(p, &end);
                    if (!end || end == p) break;
                    k.v[i] = static_cast<float>(value);
                    p = end;
                }
            }
        }
        while (*line && *line != '\n') ++line;
        if (*line) ++line;
    }
    HeapFree(GetProcessHeap(), 0, text);
    l.ok = l.size[0] > 0.0f && l.size[1] > 0.0f && l.steam[4] >= 1.0f && l.needle[4] >= 1.0f && l.place[2] > 0.0f;
    LogOnce(&g_logged_fuel_meter_layout, kOwner, l.ok ? "fuel meter: layout read" : "fuel meter: layout incomplete");
}

FuelState* FuelMeterState() {
    void* unit = g_panel_turn_unit;
    if (g_fuel_rule_count == 0 || !unit) {
        return nullptr;
    }
    FuelState* state = FindFuelState(unit, false);
    return state && g_fuel_rules[state->rule].meter[0] ? state : nullptr;
}

bool FuelMeterVisible() {
    return g_fuel_rule_count > 0 && g_setting_class_ui && CombatScreenUp() && FuelMeterState() != nullptr;
}

void* FuelPickedAbility(void* unit) {
    const char* u = static_cast<const char*>(unit);
    if (!IsReadableAddress(u + 0x68, sizeof(void*))) return nullptr;
    const char* brain = *reinterpret_cast<const char* const*>(u + 0x68);
    if (!brain || !IsReadableAddress(brain + 0x3D8, sizeof(void*)) || !IsReadableAddress(brain + 0x38, sizeof(void*)) ||
        *reinterpret_cast<void* const*>(brain + 0x38) != unit || !brain[0x3D0]) {
        return nullptr;
    }
    return *reinterpret_cast<void* const*>(brain + 0x3D8);
}

void FuelMeterSteam(const OverlayImage* steam, const FuelMeterLayout& l, int frame, int from, int to,
                    float x, float y, float scale, OverlayColor tint) {
    if (!steam || to <= from) return;
    const float sx = l.steam[0], sy = l.steam[1], sw = l.steam[2], sh = l.steam[3];
    const int frames = static_cast<int>(l.steam[4]);
    float x0 = from <= 0 ? sx : l.sections[from];
    float x1 = to >= kFuelSections ? sx + sw : l.sections[to];
    x0 = x0 < sx ? sx : x0;
    x1 = x1 > sx + sw ? sx + sw : x1;
    if (x1 <= x0) return;
    const float v0 = static_cast<float>(frame) / frames, v1 = static_cast<float>(frame + 1) / frames;
    for (int i = from < 0 ? 0 : from; i < to && i < kFuelSections; ++i) {
        const float a = std::floor((i <= 0 ? sx : l.sections[i]) - sx + 0.5f);
        const float b = std::floor((i >= kFuelSections - 1 ? sx + sw : l.sections[i + 1]) - sx + 0.5f);
        if (b <= a) continue;
        OverlayImagePart(steam, a / sw, v0, b / sw, v1, x + (sx + a) * scale, y + sy * scale, (b - a) * scale,
                         sh * scale, tint);
    }
}

void DrawFuelMeter(int width, int height) {
    FuelState* state = FuelMeterState();
    if (!state) return;
    void* unit = state->character;
    const FuelRule& rule = g_fuel_rules[state->rule];
    ReadFuelMeterLayout(rule.meter);
    const FuelMeterLayout& l = g_fuel_layout;
    if (!l.ok) return;
    if (!BeginShaderLayer(width, height)) return;
    char file[128];
    wsprintfA(file, "%s_back.png", rule.meter);
    const OverlayImage* back = FindOverlayImage(file);
    wsprintfA(file, "%s_steam.png", rule.meter);
    const OverlayImage* steam = FindOverlayImage(file);
    wsprintfA(file, "%s_front.png", rule.meter);
    const OverlayImage* front = FindOverlayImage(file);
    wsprintfA(file, "%s_needles.png", rule.meter);
    const OverlayImage* needles = FindOverlayImage(file);
    if (!back || !steam || !front || !needles || back->width <= 0) {
        EndShaderLayer();
        return;
    }

    const ULONGLONG now = GetTickCount64();
    const float seconds = (now % 3600000ULL) / 1000.0f;
    const int fuel = state->value;
    if (unit != g_fuel_needle_unit) {
        g_fuel_needle_unit = unit;
        g_fuel_needle_shown = static_cast<float>(fuel);
    }
    const float dt = g_fuel_needle_tick ? (now - g_fuel_needle_tick) / 1000.0f : 0.0f;
    g_fuel_needle_tick = now;
    g_fuel_needle_shown += (fuel - g_fuel_needle_shown) * (dt * 6.0f > 1.0f ? 1.0f : dt * 6.0f);

    const GameView v = GameViewBox(width, height);
    const float k = v.h / 1080.0f;
    const float scale = l.place[2] * k / l.size[0];
    float x = v.x + l.place[0] * k, y = v.y + l.place[1] * k;
    if (fuel >= 8) {
        const float amp = l.shake * scale * (fuel - 7) * 0.5f;
        x += amp * std::sin(seconds * 47.0f) * std::cos(seconds * 13.0f);
        y += amp * std::sin(seconds * 59.0f + 1.3f);
    }
    x = std::floor(x + 0.5f);
    y = std::floor(y + 0.5f);
    int lit = fuel, kind = 0, a = 0, b = 0;
    void* picked = FuelPickedAbility(unit);
    if (picked) {
        const AbilityKeywordInfo* kw = AbilityKeywords(picked);
        if (kw->fuel_cost > 0 || kw->fuel_change != 0) {
            int after = fuel - kw->fuel_cost + (kw->fuel_change <= -999 ? -fuel : kw->fuel_change) - rule.per_turn;
            after = after < 0 ? 0 : after;
            if (rule.explode_at > 0 && fuel - kw->fuel_cost + kw->fuel_change >= rule.explode_at) {
                kind = 2;
                a = fuel;
                b = rule.explode_at;
            } else if (after < fuel) {
                kind = 1;
                lit = after;
                a = after;
                b = fuel;
            }
        }
    }
    ClipToGameView(v, height);
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    OverlayImageRect(back, x, y, l.size[0] * scale, l.size[1] * scale, white);
    const int frames = static_cast<int>(l.steam[4]);
    const int frame = static_cast<int>((now / 80ULL) % static_cast<ULONGLONG>(frames));
    float tint[3];
    FuelSteamTint(static_cast<float>(fuel), tint);
    FuelMeterSteam(steam, l, frame, 0, lit > kFuelSections ? kFuelSections : lit, x, y, scale,
                   {tint[0], tint[1], tint[2], 1.0f});
    if (kind) {
        const float blink = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(seconds * 6.0f));
        const OverlayColor c = kind == 2 ? OverlayColor{1.0f, 0.3f, 0.2f, blink} : OverlayColor{0.55f, 0.68f, 0.8f, blink * 0.9f};
        FuelMeterSteam(steam, l, frame, a, b > kFuelSections ? kFuelSections : b, x, y, scale, c);
    }
    OverlayImageRect(front, x, y, l.size[0] * scale, l.size[1] * scale, white);
    const int nframes = static_cast<int>(l.needle[4]);
    int n = static_cast<int>(g_fuel_needle_shown * (nframes - 1) / 10.0f + 0.5f);
    n = n < 0 ? 0 : (n > nframes - 1 ? nframes - 1 : n);
    OverlayImagePart(needles, static_cast<float>(n) / nframes, 0.0f, static_cast<float>(n + 1) / nframes, 1.0f,
                     x + l.needle[0] * scale, y + l.needle[1] * scale, l.needle[2] * scale, l.needle[3] * scale, white);
    EndShaderLayer();
    LogOnce(&g_logged_fuel_meter, kOwner, "fuel meter: drew the meter");
}
