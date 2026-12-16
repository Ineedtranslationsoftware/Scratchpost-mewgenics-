constexpr int kMaxHoneyRules = 4;
constexpr int kHoneyTileRenderer = 0x48;
constexpr int kRendererMaterial = 0x48;
constexpr int kRendererGroup = 0x54;
constexpr int kRendererLive = 0x11;
constexpr int kHoneyRendererGroup = 5;
constexpr std::uint32_t kMaterialSetVec4Rva = 0x9E37B0;
constexpr unsigned char kExpectedMaterialSetVec4Prologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x50, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60,
};
constexpr std::uint32_t kMaterialSetVec2Rva = 0x9E3750;
constexpr unsigned char kExpectedMaterialSetVec2Prologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48,
};
constexpr std::uint32_t kMaterialSetTargetRva = 0x9E3680;
constexpr unsigned char kExpectedMaterialSetTargetPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC,
};
constexpr std::uint32_t kMaterialBitmapAtlasRva = 0xA482D0;
constexpr unsigned char kExpectedMaterialBitmapAtlasPrologue[] = {
    0x40, 0x55, 0x53, 0x57, 0x48, 0x8B, 0xEC, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8B,
};
constexpr std::uint32_t kMaterialGradientAtlasRva = 0xA4B490;
constexpr unsigned char kExpectedMaterialGradientAtlasPrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x66, 0xC7, 0x44, 0x24, 0x2E, 0x00, 0x00, 0x48, 0xC7, 0x44,
};
constexpr std::uint32_t kTextureMipmapRva = 0xA2DE70;
constexpr unsigned char kExpectedTextureMipmapPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x12, 0x00, 0x48, 0x8D,
};
constexpr std::uint32_t kBitmapAtlasRva = 0x13331D0;
constexpr std::uint32_t kGradientAtlasRva = 0x1333320;
constexpr std::uint32_t kMaterialBeingSetUpRva = 0x13FE8C8;
constexpr std::uint32_t kMaterialLastMadeRva = 0x1332140;
using MaterialAtlasFn = void(__fastcall*)(void* atlas);
using TextureMipmapFn = void(__fastcall*)(void* texture);
using MaterialSetVec4Fn = void(__fastcall*)(void* material, void* name, float x, float y, float z, float w);
using MaterialSetVec2Fn = void(__fastcall*)(void* material, void* name, float x, float y);
using MaterialSetTargetFn = void(__fastcall*)(void* material, void* name, int unit);
using RendererRefreshFn = void(__fastcall*)(void* renderer);
constexpr std::uint32_t kMaterialSetBytesRva = 0x9E3530;
constexpr unsigned char kExpectedMaterialSetBytesPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48,
};
using MaterialSetBytesFn = void(__fastcall*)(void* material, void* name, const void* data, int size);
MaterialSetBytesFn g_original_material_set_bytes = nullptr;
void* g_oil_material = nullptr;
volatile LONG g_logged_honey_follow = 0;

struct HoneyRule {
    char tag[kIdBufSize];
    char immune[kIdBufSize];
    int rounds;
};
HoneyRule g_honey_rules[kMaxHoneyRules] = {};
int g_honey_rule_count = 0;
int g_honey_material_state = 0;
volatile LONG g_logged_honey_material = 0;
volatile LONG g_logged_honey_trail = 0;
volatile LONG g_logged_honey_dress = 0;

struct HoneyRingRule {
    char tag[kIdBufSize];
    int ring;
    int rounds;
};
HoneyRingRule g_honey_ring_rules[kMaxHoneyRules] = {};
int g_honey_ring_count = 0;
void* g_honey_ring_battle = nullptr;

void BuildHoneyRules() {
    g_honey_rule_count = 0;
    g_honey_ring_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) {
            continue;
        }
        if (TextEquals(rule.type, "honey_ring") && g_honey_ring_count < kMaxHoneyRules) {
            HoneyRingRule& r = g_honey_ring_rules[g_honey_ring_count++];
            r = {};
            CopyRuleText(r.tag, kIdBufSize, rule.passive);
            r.ring = RuleArgInt(rule.args, "ring", 1);
            r.rounds = RuleArgInt(rule.args, "rounds", 0);
            continue;
        }
        const bool tile_only = TextEquals(rule.type, "honey_tile");
        if ((!tile_only && !TextEquals(rule.type, "honey_trail")) || g_honey_rule_count >= kMaxHoneyRules) {
            continue;
        }
        HoneyRule& r = g_honey_rules[g_honey_rule_count++];
        r = {};
        if (!tile_only) {
            CopyRuleText(r.tag, kIdBufSize, rule.passive);
        }
        GetRuleArg(rule.args, "immune", r.immune, kIdBufSize);
        r.rounds = RuleArgInt(rule.args, "rounds", 3);
    }
}

void* g_honey_material = nullptr;

void __fastcall Hook_MaterialSetBytes(void* material, void* name, const void* data, int size) {
    if (material && material == g_oil_material && g_honey_material && data && size > 0 && size <= 0x40) {
        char text[48];
        if (StdStringReadValue(name, text, sizeof(text))) {
            alignas(8) unsigned char copy[0x20];
            MakeGameString(copy, text);
            g_original_material_set_bytes(g_honey_material, copy, data, size);
            LogOnce(&g_logged_honey_follow, kOwner, "honey_trail: honey follows the oil's clock and camera");
        }
    }
    g_original_material_set_bytes(material, name, data, size);
}

void FollowOilMaterial(ShaderMaterialFn make, void* app) {
    if (g_original_material_set_bytes || !g_install_hook) {
        return;
    }
    if (!PrologueMatches(g_game_base, kMaterialSetBytesRva, kExpectedMaterialSetBytesPrologue,
                         sizeof(kExpectedMaterialSetBytesPrologue)) &&
        !IsMewjectorHookEntry(g_game_base, kMaterialSetBytesRva)) {
        Log(kOwner, "honey_trail: material setter bytes did not match; honey keeps still");
        return;
    }
    alignas(8) unsigned char a[0x20];
    alignas(8) unsigned char b[0x20];
    MakeGameString(a, "oil");
    MakeGameString(b, "water.shader");
    g_oil_material = make(app, a, b);
    void* out = nullptr;
    if (!g_oil_material ||
        !g_install_hook(kMaterialSetBytesRva, 0, reinterpret_cast<void*>(&Hook_MaterialSetBytes), &out, 30, kOwner) ||
        !out || !IsExecutableAddress(out, 16)) {
        Log(kOwner, "honey_trail: the oil-follow hook could not go in; honey keeps still");
        g_oil_material = nullptr;
        return;
    }
    g_original_material_set_bytes = reinterpret_cast<MaterialSetBytesFn>(out);
    Log(kOwner, "honey_trail: oil-follow hook in");
}

void LoadHoneyMaterial() {
    g_honey_material_state = -1;
    void* app = nullptr;
    if (!g_string_assign || !g_game_base ||
        !PrologueMatches(g_game_base, kShaderMaterialRva, kExpectedShaderMaterialPrologue,
                         sizeof(kExpectedShaderMaterialPrologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetFloatRva, kExpectedMaterialSetFloatPrologue,
                         sizeof(kExpectedMaterialSetFloatPrologue)) ||
        !PrologueMatches(g_game_base, kTextureLoadRva, kExpectedTextureLoadPrologue,
                         sizeof(kExpectedTextureLoadPrologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetTextureRva, kExpectedMaterialSetTexturePrologue,
                         sizeof(kExpectedMaterialSetTexturePrologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetVec4Rva, kExpectedMaterialSetVec4Prologue,
                         sizeof(kExpectedMaterialSetVec4Prologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetVec2Rva, kExpectedMaterialSetVec2Prologue,
                         sizeof(kExpectedMaterialSetVec2Prologue)) ||
        !PrologueMatches(g_game_base, kMaterialSetTargetRva, kExpectedMaterialSetTargetPrologue,
                         sizeof(kExpectedMaterialSetTargetPrologue)) ||
        !PrologueMatches(g_game_base, kMaterialBitmapAtlasRva, kExpectedMaterialBitmapAtlasPrologue,
                         sizeof(kExpectedMaterialBitmapAtlasPrologue)) ||
        !PrologueMatches(g_game_base, kMaterialGradientAtlasRva, kExpectedMaterialGradientAtlasPrologue,
                         sizeof(kExpectedMaterialGradientAtlasPrologue)) ||
        !PrologueMatches(g_game_base, kTextureMipmapRva, kExpectedTextureMipmapPrologue,
                         sizeof(kExpectedTextureMipmapPrologue)) ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), kAppGlobalRva, &app) || !app) {
        Log(kOwner, "honey_trail: material call bytes did not match; honey is the flat puddle");
        return;
    }
    const auto make = reinterpret_cast<ShaderMaterialFn>(g_game_base + kShaderMaterialRva);
    const auto set_float = reinterpret_cast<MaterialSetFloatFn>(g_game_base + kMaterialSetFloatRva);
    const auto load = reinterpret_cast<TextureLoadFn>(g_game_base + kTextureLoadRva);
    const auto bind = reinterpret_cast<MaterialSetTextureFn>(g_game_base + kMaterialSetTextureRva);
    const auto set_vec4 = reinterpret_cast<MaterialSetVec4Fn>(g_game_base + kMaterialSetVec4Rva);
    const auto set_vec2 = reinterpret_cast<MaterialSetVec2Fn>(g_game_base + kMaterialSetVec2Rva);
    const auto set_target = reinterpret_cast<MaterialSetTargetFn>(g_game_base + kMaterialSetTargetRva);
    const auto bitmap_atlas = reinterpret_cast<MaterialAtlasFn>(g_game_base + kMaterialBitmapAtlasRva);
    const auto gradient_atlas = reinterpret_cast<MaterialAtlasFn>(g_game_base + kMaterialGradientAtlasRva);
    const auto mipmap = reinterpret_cast<TextureMipmapFn>(g_game_base + kTextureMipmapRva);
    alignas(8) unsigned char a[0x20];
    alignas(8) unsigned char b[0x20];
    MakeGameString(a, "reathoney");
    MakeGameString(b, "water.shader");
    void* material = make(app, a, b);
    if (!material) {
        LogOnce(&g_logged_honey_material, kOwner, "honey_trail: the honey material did not load; flat puddle art");
        return;
    }
    *reinterpret_cast<void**>(g_game_base + kMaterialLastMadeRva) = material;
    *reinterpret_cast<void**>(g_game_base + kMaterialBeingSetUpRva) = material;
    bitmap_atlas(reinterpret_cast<void*>(g_game_base + kBitmapAtlasRva));
    gradient_atlas(reinterpret_cast<void*>(g_game_base + kGradientAtlasRva));
    MakeGameString(a, "reat_honeybottom.png");
    void* bottom = load(nullptr, a);
    MakeGameString(a, "reat_honeytop.png");
    void* top = load(nullptr, a);
    if (!bottom || !top) {
        LogOnce(&g_logged_honey_material, kOwner, "honey_trail: the honey textures did not load; flat puddle art");
        return;
    }
    MakeGameString(a, "water_bot");
    bind(material, a, bottom, 6);
    MakeGameString(a, "water_top");
    bind(material, a, top, 7);
    MakeGameString(a, "reflections");
    set_target(material, a, 5);
    mipmap(bottom);
    mipmap(top);
    MakeGameString(a, "distortfactor");
    set_vec4(material, a, 1.0f, 5.0f, 0.0f, 0.0f);
    MakeGameString(a, "distortscale");
    set_vec2(material, a, 1.0f, 3.0f);
    MakeGameString(a, "reflection_transparency");
    set_float(material, a, 0.1f);
    MakeGameString(a, "scroll");
    set_vec4(material, a, -0.01f, 0.05f, -0.1f, -0.01f);
    g_honey_material = material;
    g_honey_material_state = 1;
    FollowOilMaterial(make, app);
    LogOnce(&g_logged_honey_material, kOwner, "honey_trail: the honey material loaded");
}

void PollHoneyMaterial() {
    if (g_honey_rule_count > 0 && g_honey_material_state == 0 && CombatScreenUp()) {
        LoadHoneyMaterial();
    }
}

const char* HoneyTileArt() {
    return g_honey_material ? "OilTile" : "REATHoneyTile";
}

bool HoneyDressTile(void* tile) {
    char* renderer = nullptr;
    if (!g_honey_material || !tile || !ReadAt(tile, kHoneyTileRenderer, &renderer) || !renderer ||
        !IsWritableAddress(renderer + kRendererMaterial, sizeof(void*)) ||
        !IsWritableAddress(renderer + kRendererGroup, sizeof(int))) {
        return false;
    }
    *reinterpret_cast<void**>(renderer + kRendererMaterial) = g_honey_material;
    const int old = *reinterpret_cast<int*>(renderer + kRendererGroup);
    *reinterpret_cast<int*>(renderer + kRendererGroup) = kHoneyRendererGroup;
    void** vtable = nullptr;
    if (old != kHoneyRendererGroup && renderer[kRendererLive] != 0 && ReadAt(renderer, 0, &vtable) && vtable &&
        IsExecutableAddress(vtable[0x30 / 8], 8)) {
        reinterpret_cast<RendererRefreshFn>(vtable[0x30 / 8])(renderer);
    }
    LogOnce(&g_logged_honey_dress, kOwner, "honey_trail: a honey tile has the honey liquid look");
    return true;
}

int HoneyTileRounds() {
    return g_honey_rule_count > 0 ? g_honey_rules[0].rounds : 3;
}

bool HoneyStopsMover(void* mover) {
    if (g_honey_rule_count == 0 || !mover) {
        return false;
    }
    for (int i = 0; i < g_honey_rule_count; ++i) {
        if (g_honey_rules[i].immune[0] && BulletUnitHasTag(mover, g_honey_rules[i].immune)) {
            return false;
        }
    }
    return true;
}

void HoneyRingTurnBegin(void* character) {
    if (g_honey_ring_count == 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (!battle || battle == g_honey_ring_battle) {
        return;
    }
    g_honey_ring_battle = battle;
    void* units[192];
    const int n = CollectBoardUnits(character, units, 192);
    int width = 0, height = 0;
    if (!ReadTacticsGridSize(character, &width, &height)) {
        return;
    }
    for (int r = 0; r < g_honey_ring_count; ++r) {
        const HoneyRingRule& rule = g_honey_ring_rules[r];
        void* owner = nullptr;
        for (int i = 0; i < n && !owner; ++i) {
            if (units[i] && !UnitIsDead(units[i]) && UnitHasRingTag(units[i], rule.tag)) {
                owner = units[i];
            }
        }
        if (!owner) {
            continue;
        }
        int laid = 0;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                int d = x < y ? x : y;
                d = width - 1 - x < d ? width - 1 - x : d;
                d = height - 1 - y < d ? height - 1 - y : d;
                if (d == rule.ring && !BlitzBlocked(owner, x, y, width, height) &&
                    PlaceHole(owner, x, y, HoneyTileArt(), true, rule.rounds)) {
                    ++laid;
                }
            }
        }
        char text[96];
        wsprintfA(text, "honey_ring: ring %d laid, %d honey cell(s)", rule.ring, laid);
        HoleLog(text);
    }
}

bool HoneyTrailWatch(void* step) {
    if (g_honey_rule_count == 0 || !step) {
        return false;
    }
    const char* bytes = static_cast<const char*>(step);
    return IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) &&
           *reinterpret_cast<const int*>(bytes) == kAnimTypeMove && bytes[kAnimNoMoveOffset] == 0 &&
           bytes[kAnimDoneOffset] == 0;
}

void HoneyTrailAfterStep(void* step) {
    const char* bytes = static_cast<const char*>(step);
    if (!IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) || bytes[kAnimDoneOffset] == 0 ||
        g_hole_pending_count >= kMaxHolePending) {
        return;
    }
    void* unit = *reinterpret_cast<void* const*>(bytes + kAnimCharacterOffset);
    if (!unit || !FollowUpCharacterAlive(unit)) {
        return;
    }
    const HoneyRule* rule = nullptr;
    for (int i = 0; i < g_honey_rule_count && !rule; ++i) {
        if (g_honey_rules[i].tag[0] && BulletUnitHasTag(unit, g_honey_rules[i].tag)) {
            rule = &g_honey_rules[i];
        }
    }
    BoardPosition p{};
    void* tactics = rule ? FindCharacterTacticsObject(unit) : nullptr;
    if (!tactics || !ReadTacticsPosition(tactics, &p)) {
        return;
    }
    for (int i = 0; i < g_hole_pending_count; ++i) {
        if (g_hole_pending[i].x == p.x && g_hole_pending[i].y == p.y) {
            return;
        }
    }
    HolePending& e = g_hole_pending[g_hole_pending_count++];
    e = {};
    e.caster = unit;
    e.battle = ReadBattleKey(unit);
    e.x = p.x;
    e.y = p.y;
    lstrcpynA(e.art, HoneyTileArt(), sizeof(e.art));
    e.honey = true;
    e.rounds = rule->rounds;
    LogOnce(&g_logged_honey_trail, kOwner, "honey_trail: a trail unit laid honey on a step");
    if (!g_hole_pending_queued) {
        g_hole_pending_queued = QueueGameCallback(unit, &RunHolePending, 0);
        if (!g_hole_pending_queued) {
            RunHolePending(0);
        }
    }
}
