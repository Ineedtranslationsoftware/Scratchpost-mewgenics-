constexpr std::uint32_t kTextureLoadRva = 0x9E0650;
constexpr unsigned char kExpectedTextureLoadPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC,
};
constexpr std::uint32_t kMaterialSetTextureRva = 0x9E3610;
constexpr unsigned char kExpectedMaterialSetTexturePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x10, 0x57,
};
using TextureLoadFn = void*(__fastcall*)(void* unused, void* file);
using MaterialSetTextureFn = void(__fastcall*)(void* material, void* name, void* texture, int unit);
constexpr int kPhaseMoonTextureUnit = 6;
constexpr float kPhaseMoonRadius = 0.1f;
constexpr float kPhaseMoonX = 0.29f;
constexpr float kPhaseMoonWantY = 0.14f;
constexpr float kPhaseMoonClearTiles = 0.9f;
constexpr float kPhaseMoonLowestPart = 0.45f;

void* g_phase_material = nullptr;
int g_phase_material_state = 0;
int g_phase_screen_rule = -1;
bool g_phase_tex_ok = false;
bool g_boss_moon_hd_ok = false;
void* g_phase_pass_battle = nullptr;
float g_phase_moon = 0.0f;
float g_phase_goal = 0.0f;
float g_phase_shown = 0.0f;
int g_phase_seen = 0;
float g_phase_moon_y = 0.0f;
bool g_phase_moon_placed = false;
ULONGLONG g_phase_frame_tick = 0;
void* g_phase_camera_unit = nullptr;
void* g_phase_camera = nullptr;
void* g_phase_camera_renderer = nullptr;
ULONGLONG g_phase_camera_tick = 0;
volatile LONG g_logged_phase_material = 0;
volatile LONG g_logged_phase_texture = 0;
volatile LONG g_logged_phase_pass = 0;
volatile LONG g_logged_phase_place = 0;

int PhaseScreenRule() {
    for (int i = 0; i < g_phase_rule_count; ++i) {
        if (g_phase_rules[i].screen[0] && g_phase_rules[i].shader[0]) {
            return i;
        }
    }
    return -1;
}

PhaseState* PhaseScreenOwner() {
    for (PhaseState& state : g_phase_states) {
        if (!state.character || state.phase <= 0 || state.rule != g_phase_screen_rule ||
            !BulletUnitLive(state.character, state.generation) ||
            ReadBattleKey(state.character) != state.battle ||
            !MeterOwnerEnabled(state.character, g_phase_rules[state.rule].owner)) {
            continue;
        }
        return &state;
    }
    return nullptr;
}

void LoadPhaseMaterial() {
    g_phase_material_state = -1;
    g_phase_screen_rule = PhaseScreenRule();
    void* app = nullptr;
    if (g_phase_screen_rule < 0) {
        return;
    }
    const PhaseRule& rule = g_phase_rules[g_phase_screen_rule];
    if (!g_string_assign || !g_game_base ||
        !PrologueMatches(g_game_base, kShaderMaterialRva, kExpectedShaderMaterialPrologue,
                         sizeof(kExpectedShaderMaterialPrologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetFloatRva, kExpectedMaterialSetFloatPrologue,
                         sizeof(kExpectedMaterialSetFloatPrologue)) ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), kAppGlobalRva, &app) || !app) {
        Log(kOwner, "phase_cycle: shader call bytes did not match; no phase screen");
        return;
    }
    g_shader_material = reinterpret_cast<ShaderMaterialFn>(g_game_base + kShaderMaterialRva);
    g_material_set_float = reinterpret_cast<MaterialSetFloatFn>(g_game_base + kMaterialSetFloatRva);
    char file[32];
    wsprintfA(file, "%s.shader", rule.shader);
    alignas(8) unsigned char key_text[0x20];
    alignas(8) unsigned char file_text[0x20];
    MakeGameString(key_text, rule.shader);
    MakeGameString(file_text, file);
    g_phase_material = g_shader_material(app, key_text, file_text);
    g_phase_material_state = g_phase_material ? 1 : -1;
    LogOnce(&g_logged_phase_material, kOwner,
            g_phase_material ? "phase_cycle: phase screen shader loaded"
                             : "phase_cycle: phase screen shader did not load");
    if (!g_phase_material || !rule.texture[0]) {
        return;
    }
    if (!PrologueMatches(g_game_base, kTextureLoadRva, kExpectedTextureLoadPrologue,
                         sizeof(kExpectedTextureLoadPrologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetTextureRva, kExpectedMaterialSetTexturePrologue,
                         sizeof(kExpectedMaterialSetTexturePrologue))) {
        Log(kOwner, "phase_cycle: texture call bytes did not match; the moon is drawn without its picture");
        return;
    }
    const auto load = reinterpret_cast<TextureLoadFn>(g_game_base + kTextureLoadRva);
    const auto bind = reinterpret_cast<MaterialSetTextureFn>(g_game_base + kMaterialSetTextureRva);
    alignas(8) unsigned char tex_text[0x20];
    MakeGameString(tex_text, rule.texture);
    void* texture = load(nullptr, tex_text);
    if (texture) {
        alignas(8) unsigned char name_text[0x20];
        MakeGameString(name_text, "moontex");
        bind(g_phase_material, name_text, texture, kPhaseMoonTextureUnit);
        g_phase_tex_ok = true;
    }
    LogOnce(&g_logged_phase_texture, kOwner,
            texture ? "phase_cycle: moon texture loaded and bound"
                    : "phase_cycle: moon texture did not load");
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        char hd[48] = {};
        if (!TextEquals(g_gimmick_rules[i].type, "scribble_moon") ||
            !GetRuleArg(g_gimmick_rules[i].args, "moon_texture", hd, sizeof(hd)) || !hd[0]) {
            continue;
        }
        alignas(8) unsigned char hd_text[0x20];
        MakeGameString(hd_text, hd);
        void* hd_texture = load(nullptr, hd_text);
        if (hd_texture) {
            alignas(8) unsigned char hd_name[0x20];
            MakeGameString(hd_name, "moontex_hd");
            bind(g_phase_material, hd_name, hd_texture, kPhaseMoonTextureUnit + 1);
            g_boss_moon_hd_ok = true;
        }
        Log(kOwner, hd_texture ? "boss moon: full-detail moon picture loaded and bound"
                               : "boss moon: full-detail moon picture did not load");
        break;
    }
}

void PhaseScreenTryAdd() {
    if (g_phase_material_state <= 0 || g_phase_screen_rule < 0) {
        return;
    }
    PhaseState* owner = PhaseScreenOwner();
    if (!owner || owner->battle == g_phase_pass_battle) {
        return;
    }
    const void* gon = AbilityDefinitionGon(g_phase_rules[g_phase_screen_rule].screen);
    void* node = gon ? GonFieldNode(gon, "phase_screen") : nullptr;
    if (GonNodeType(node) != 3) {
        LogOnce(&g_logged_phase_pass, kOwner, "phase_cycle: the screen ability has no phase_screen block");
        return;
    }
    if (DispatchEffectNode(owner->character, "ApplyPassives", node)) {
        g_phase_pass_battle = owner->battle;
        LogOnce(&g_logged_phase_pass, kOwner, "phase_cycle: the phase screen pass was added to the battle");
    }
}

void SetPhaseUniform(const char* name, float value) {
    alignas(8) unsigned char text[0x20];
    WriteShortGonString(text, name);
    g_material_set_float(g_phase_material, text, value);
}

bool PhaseBoardToPicture(const float* m, int grid_w, int grid_h, float bx, float bz,
                         const float* range, float* fx, float* fy) {
    const float x = (bx - bz) * kBoardIsoScale;
    const float y = (static_cast<float>(grid_w + grid_h) - bx - bz) * kBoardIsoScale * 0.5f;
    float w = m[3] * x + m[7] * y + m[15];
    if (w == 0.0f) {
        w = 1.0f;
    }
    const float vx = (m[0] * x + m[4] * y + m[12]) / w;
    const float vy = (m[1] * x + m[5] * y + m[13]) / w;
    const float spanx = range[1] - range[0];
    const float spany = range[3] - range[2];
    if (spanx == 0.0f || spany == 0.0f) {
        return false;
    }
    *fx = (vx - range[0]) / spanx;
    *fy = (vy - range[2]) / spany;
    return true;
}

bool PlacePhaseMoon(void* owner, float dt, float* beam_x, float* beam_y, float* tile) {
    if (!CameraAnchorReady()) {
        return false;
    }
    const ULONGLONG now = GetTickCount64();
    if (owner != g_phase_camera_unit || now - g_phase_camera_tick > 500) {
        int renderers = 0, cameras = 0;
        g_phase_camera_renderer = UnitRenderer(owner, &renderers);
        g_phase_camera = g_phase_camera_renderer ? CameraForRenderer(g_phase_camera_renderer, &cameras) : nullptr;
        g_phase_camera_unit = owner;
        g_phase_camera_tick = now;
    }
    void* transform = nullptr;
    float range[4] = {};
    int grid_w = 0, grid_h = 0;
    if (!g_phase_camera || !ReadAt(g_phase_camera_renderer, 0x40, &transform) ||
        !IsReadableAddress(static_cast<char*>(transform) + 0x80, sizeof(double) * 3) ||
        !ReadTacticsGridSize(owner, &grid_w, &grid_h) || grid_w <= 0 || grid_h <= 0 ||
        !IsReadableAddress(reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva),
                           sizeof(range))) {
        return false;
    }
    MemoryCopyBytes(range, reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva),
                    sizeof(range));
    alignas(16) float m[16] = {};
    g_camera_matrix(g_phase_camera, m);
    const double* t = reinterpret_cast<const double*>(static_cast<char*>(transform) + 0x80);
    if (!PhaseBoardToPicture(m, grid_w, grid_h, static_cast<float>(t[0]), static_cast<float>(t[2]),
                             range, beam_x, beam_y)) {
        return false;
    }
    const float corners[4][2] = {{0.0f, 0.0f},
                                 {static_cast<float>(grid_w), 0.0f},
                                 {0.0f, static_cast<float>(grid_h)},
                                 {static_cast<float>(grid_w), static_cast<float>(grid_h)}};
    float cx[4] = {}, cy[4] = {};
    int top = 0, left = 0, right = 0;
    for (int i = 0; i < 4; ++i) {
        if (!PhaseBoardToPicture(m, grid_w, grid_h, corners[i][0], corners[i][1], range, &cx[i], &cy[i])) {
            return false;
        }
        top = cy[i] < cy[top] ? i : top;
        left = cx[i] < cx[left] ? i : left;
        right = cx[i] > cx[right] ? i : right;
    }
    const float spanx = range[1] - range[0];
    const float spany = range[3] - range[2];
    const float aspect = spany != 0.0f ? (spanx < 0 ? -spanx : spanx) / (spany < 0 ? -spany : spany) : 1.7778f;
    const float half_w = kPhaseMoonRadius / aspect;
    float edge = 2.0f;
    for (int s = -2; s <= 2; ++s) {
        const float x = kPhaseMoonX + half_w * static_cast<float>(s) * 0.5f;
        float y = 2.0f;
        if (x >= cx[left] && x <= cx[top] && cx[top] > cx[left]) {
            y = cy[left] + (cy[top] - cy[left]) * (x - cx[left]) / (cx[top] - cx[left]);
        } else if (x >= cx[top] && x <= cx[right] && cx[right] > cx[top]) {
            y = cy[top] + (cy[right] - cy[top]) * (x - cx[top]) / (cx[right] - cx[top]);
        }
        edge = y < edge ? y : edge;
    }
    const float per = m[0] < 0 ? -m[0] : m[0];
    *tile = 2.0f * kBoardIsoScale * per / (spany < 0 ? -spany : spany);
    float want = kPhaseMoonWantY;
    const float highest = edge - kPhaseMoonClearTiles * *tile - kPhaseMoonRadius;
    if (want > highest) {
        want = highest;
    }
    const float lowest_allowed = kPhaseMoonLowestPart * 2.0f * kPhaseMoonRadius - kPhaseMoonRadius;
    if (want < lowest_allowed) {
        want = lowest_allowed;
    }
    if (!g_phase_moon_placed) {
        g_phase_moon_y = want;
        g_phase_moon_placed = true;
    } else {
        g_phase_moon_y += (want - g_phase_moon_y) * (1.0f - std::exp(-3.0f * dt));
    }
    LogOnce(&g_logged_phase_place, kOwner, "phase_cycle: the moon was placed from the camera");
    return true;
}

constexpr float kBossMoonX = 0.5f;
constexpr float kBossMoonY = -0.10f;
constexpr float kBossMoonLandY = 0.40f;
constexpr float kBossMoonR = 0.22f;
constexpr ULONGLONG kBossMoonFallMs = 700;
void* g_boss_moon_owner = nullptr;
std::uint64_t g_boss_moon_generation = 0;
void* g_boss_moon_battle = nullptr;
ULONGLONG g_boss_moon_fall_tick = 0;
volatile LONG g_logged_boss_moon = 0;

void BossMoonTry(void* owner) {
    void* battle = owner ? ReadBattleKey(owner) : nullptr;
    if (!battle || g_phase_material_state <= 0 || g_phase_screen_rule < 0) {
        return;
    }
    if (g_boss_moon_battle != battle || g_boss_moon_owner != owner) {
        g_boss_moon_owner = owner;
        g_boss_moon_battle = battle;
        g_boss_moon_fall_tick = 0;
        ReadCharacterGeneration(owner, &g_boss_moon_generation);
    }
    if (g_phase_pass_battle == battle) {
        return;
    }
    const void* gon = AbilityDefinitionGon(g_phase_rules[g_phase_screen_rule].screen);
    void* node = gon ? GonFieldNode(gon, "phase_screen") : nullptr;
    if (GonNodeType(node) == 3 && DispatchEffectNode(owner, "ApplyPassives", node)) {
        g_phase_pass_battle = battle;
        LogOnce(&g_logged_boss_moon, kOwner, "boss moon: the moon pass was added for the boss");
    }
}

void BossMoonFall() {
    if (g_boss_moon_owner && !g_boss_moon_fall_tick) {
        g_boss_moon_fall_tick = GetTickCount64();
    }
}

bool PollBossMoon(ULONGLONG now, float dt) {
    if (!g_boss_moon_owner || g_phase_pass_battle != g_boss_moon_battle) {
        return false;
    }
    const bool live = BulletUnitLive(g_boss_moon_owner, g_boss_moon_generation) &&
                      ReadBattleKey(g_boss_moon_owner) == g_boss_moon_battle;
    const bool falling = g_boss_moon_fall_tick && now - g_boss_moon_fall_tick < kBossMoonFallMs + 4000;
    if (!live && !falling) {
        g_boss_moon_owner = nullptr;
        return false;
    }
    g_phase_moon = g_phase_moon + dt / 2.0f > 1.0f ? 1.0f : g_phase_moon + dt / 2.0f;
    static float beam_x = 0.5f, beam_y = 0.6f, tile = 0.08f;
    if (live) {
        PlacePhaseMoon(g_boss_moon_owner, dt, &beam_x, &beam_y, &tile);
    }
    float y = kBossMoonY;
    float r = kBossMoonR;
    if (g_boss_moon_fall_tick) {
        float t = static_cast<float>(now - g_boss_moon_fall_tick) / static_cast<float>(kBossMoonFallMs);
        t = t > 1.0f ? 1.0f : t;
        y += t * t * (kBossMoonLandY - kBossMoonY);
        r += t * t * 0.55f;
        g_phase_moon = 1.0f;
    }
    SetPhaseUniform("timer", static_cast<float>(now % 3600000ull) / 1000.0f);
    SetPhaseUniform("moon", g_phase_moon);
    SetPhaseUniform("phase", 0.0f);
    SetPhaseUniform("moon_x", kBossMoonX);
    SetPhaseUniform("moon_y", y);
    SetPhaseUniform("moon_r", r);
    SetPhaseUniform("beam_x", beam_x);
    SetPhaseUniform("beam_y", beam_y);
    SetPhaseUniform("tile", tile);
    SetPhaseUniform("tex_ok", g_phase_tex_ok ? 1.0f : 0.0f);
    SetPhaseUniform("beam_off", 1.0f);
    SetPhaseUniform("moon_hd", g_boss_moon_hd_ok ? 1.0f : 0.0f);
    return true;
}

void PollPhaseScreen() {
    if (g_phase_rule_count == 0) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    const float dt = g_phase_frame_tick && now > g_phase_frame_tick
                         ? static_cast<float>(now - g_phase_frame_tick) / 1000.0f : 0.0f;
    g_phase_frame_tick = now;
    if (!CombatScreenUp()) {
        g_phase_moon = 0.0f;
        g_phase_seen = 0;
        g_phase_moon_placed = false;
        return;
    }
    if (g_phase_material_state == 0) {
        LoadPhaseMaterial();
    }
    if (g_phase_material_state <= 0) {
        return;
    }
    if (PollBossMoon(now, dt)) {
        return;
    }
    PhaseState* owner = PhaseScreenOwner();
    const bool on = owner && owner->battle == g_phase_pass_battle;
    g_phase_moon = on ? (g_phase_moon + dt / 2.0f > 1.0f ? 1.0f : g_phase_moon + dt / 2.0f)
                      : (g_phase_moon - dt / 1.5f < 0.0f ? 0.0f : g_phase_moon - dt / 1.5f);
    const PhaseRule& rule = g_phase_rules[g_phase_screen_rule];
    const float phases = static_cast<float>(rule.phases);
    static float beam_x = 0.5f, beam_y = 0.6f, tile = 0.08f;
    if (owner) {
        if (g_phase_seen == 0) {
            g_phase_goal = static_cast<float>(owner->phase - 1);
            g_phase_shown = g_phase_goal;
        } else if (owner->phase != g_phase_seen) {
            const int forward = (owner->phase - g_phase_seen + rule.phases) % rule.phases;
            g_phase_goal += static_cast<float>(forward);
        }
        g_phase_seen = owner->phase;
        PlacePhaseMoon(owner->character, dt, &beam_x, &beam_y, &tile);
    }
    const float rate = 4.0f * 1000.0f / static_cast<float>(rule.fade);
    g_phase_shown += (g_phase_goal - g_phase_shown) * (1.0f - std::exp(-rate * dt));
    if (g_phase_goal - g_phase_shown < 0.0005f) {
        g_phase_shown = g_phase_goal;
    }
    while (g_phase_shown >= phases && g_phase_goal >= phases) {
        g_phase_shown -= phases;
        g_phase_goal -= phases;
    }
    SetPhaseUniform("timer", static_cast<float>(now % 3600000ull) / 1000.0f);
    SetPhaseUniform("moon", g_phase_pass_battle ? g_phase_moon : 0.0f);
    SetPhaseUniform("phase", g_phase_shown);
    SetPhaseUniform("moon_x", kPhaseMoonX);
    SetPhaseUniform("moon_y", g_phase_moon_y);
    SetPhaseUniform("moon_r", kPhaseMoonRadius);
    SetPhaseUniform("beam_x", beam_x);
    SetPhaseUniform("beam_y", beam_y);
    SetPhaseUniform("tile", tile);
    SetPhaseUniform("tex_ok", g_phase_tex_ok ? 1.0f : 0.0f);
    SetPhaseUniform("beam_off", 0.0f);
    SetPhaseUniform("moon_hd", 0.0f);
}
