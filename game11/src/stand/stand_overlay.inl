using CreateEntityFn = void*(__fastcall*)(void* world);
using AddRendererFn = void*(__fastcall*)(void* world, void* entity, const char* clip);
using AddCatPartsFn = void*(__fastcall*)(void* world, void* entity, void** cat_data);
using GetAnimatorFn = void*(__fastcall*)(void* entity);
using AddAnimatorFn = void*(__fastcall*)(void* world, void* entity);
using AnimatorStatesFn = bool(__fastcall*)(void* animator, int key, bool flag);
using AnimatorSetStateFn = void(__fastcall*)(void* table, int slot, GameString* name);
using AnimatorPlayFn = void(__fastcall*)(void* animator, int state, GameString* label);
using DestroyEntityFn = void(__fastcall*)(void* component);
using ComponentCallFn = void(__fastcall*)(void* component);

struct StandOverlayCall {
    std::uint32_t rva;
    unsigned char prologue[16];
};
constexpr StandOverlayCall kStandOverlayCalls[] = {
    {0x96B3E0, {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0xB0, 0x04, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xF9}},
    {0x05A3D0, {0x40, 0x53, 0x55, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x80, 0xB9, 0xB0, 0x04, 0x00, 0x00, 0x00}},
    {0x090EA0, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83}},
    {0x06BE60, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x33}},
    {0x091E10, {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57}},
    {0x9AC490, {0x89, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x45, 0x33}},
    {0x9AC1E0, {0x4C, 0x89, 0x44, 0x24, 0x18, 0x89, 0x54, 0x24, 0x10, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x49, 0x8B}},
    {0x9AA360, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x89}},
    {0x94EBA0, {0x40, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x71, 0x18, 0x48, 0x85, 0xF6, 0x0F, 0x84, 0xFC}},
};
struct StandOverlayEngine {
    CreateEntityFn create_entity;
    AddRendererFn add_renderer;
    AddCatPartsFn add_cat_parts;
    GetAnimatorFn get_animator;
    AddAnimatorFn add_animator;
    AnimatorStatesFn animator_states;
    AnimatorSetStateFn animator_set_state;
    AnimatorPlayFn animator_play;
    DestroyEntityFn destroy_entity;
    int state;
};
StandOverlayEngine g_stand_engine = {};

constexpr int kStandAnimatorStatesKey = 0x5EA7;
constexpr int kWorldClosingOffset = 0x4B0;
constexpr int kMaxStandOverlayRules = 4;
constexpr int kMaxStandOverlays = 16;
constexpr double kStandTwinSide = 0.6;
constexpr double kStandTwinBehind = 0.15;
int g_stand_strike_twin = 0;
bool g_stand_strike_ranged = false;
int StandPowerSum(void* owner, const char* key);

constexpr SIZE_T kCatDataSize = 0xC58;
constexpr int kCatLookOffset = 0x60;
constexpr int kSpawnDatabasePassivesOffset = 0x878;
struct StandPieceField {
    const char* key;
    int offset;
};
const StandPieceField kStandPieceFields[] = {
    {"texture", -1}, {"palette", -2}, {"body", 0x2C}, {"head", 0x80}, {"tail", 0xD4},
    {"leg1", 0x128}, {"leg2", 0x17C}, {"arm1", 0x1D0}, {"arm2", 0x224}, {"eye1", 0x278},
    {"eye2", 0x2CC}, {"eyebrow1", 0x320}, {"eyebrow2", 0x374}, {"ear1", 0x3C8}, {"ear2", 0x41C},
    {"mouth", 0x470},
};
constexpr int kCatLookTextureOffset = 0x18, kCatLookPaletteOffset = 0x1C, kCatLookClassPaletteOffset = 0x20;
constexpr int kCatPartFrameOffset = 0x04, kCatPartTextureOffset = 0x08;
alignas(16) unsigned char g_stand_cat_copies[kMaxStandOverlays][kCatDataSize] = {};

const void* StandPassiveDefinition(const char* id) {
    const char* const* db = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!id || !id[0] || !IsReadableAddress(db, sizeof(void*)) || !*db ||
        !IsReadableAddress(*db + kSpawnDatabasePassivesOffset, kGonValueStride)) {
        return nullptr;
    }
    int mark = 0;
    while (id[mark] && id[mark] != '#') ++mark;
    if (!id[mark]) {
        const void* definition = GonFieldNode(*db + kSpawnDatabasePassivesOffset, id);
        return GonNodeType(definition) == 3 ? definition : nullptr;
    }
    char base[kIdBufSize] = {};
    lstrcpynA(base, id, mark + 1 < kIdBufSize ? mark + 1 : kIdBufSize);
    const void* definition = GonFieldNode(*db + kSpawnDatabasePassivesOffset, base);
    if (GonNodeType(definition) != 3) {
        return nullptr;
    }
    const void* tier = GonFieldNode(definition, id + mark + 1);
    return GonNodeType(tier) == 3 ? tier : definition;
}

int ApplyStandPieces(void* owner, const char* prefix, unsigned char* look) {
    static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
    const int owned_count = StandOwnerPieces(ShieldUnitCatData(owner), prefix, owned,
                                             kStandStorePieces + kInheritedSlots);
    int count = 0;
    for (int i = 0; i < owned_count; ++i) {
        const char* id = owned[i];
        const void* piece = GonFieldNode(StandPassiveDefinition(id), "stand_piece");
        if (GonNodeType(piece) != 3) {
            continue;
        }
        ++count;
        for (const StandPieceField& f : kStandPieceFields) {
            int value = 0;
            if (!ReadGonSignedInt(piece, f.key, -1, 1000000, &value)) {
                continue;
            }
            if (f.offset == -2) {
                *reinterpret_cast<int*>(look + kCatLookPaletteOffset) = value;
                *reinterpret_cast<int*>(look + kCatLookClassPaletteOffset) = value;
            } else if (f.offset == -1) {
                *reinterpret_cast<int*>(look + kCatLookTextureOffset) = value;
                for (const StandPieceField& g : kStandPieceFields) {
                    if (g.offset > 0) {
                        *reinterpret_cast<int*>(look + g.offset + kCatPartTextureOffset) = value;
                    }
                }
            } else {
                *reinterpret_cast<int*>(look + f.offset + kCatPartFrameOffset) = value;
            }
        }
    }
    return count;
}

struct StandOverlayRule {
    char class_id[kIdBufSize];
    int layer;
    double behind, side, rise, bob, alpha, scale, follow;
    double hover_w, hover_h;
    char pieces[48];
    char powers[48];
};
StandOverlayRule g_stand_overlay_rules[kMaxStandOverlayRules] = {};
int g_stand_overlay_rule_count = -1;

struct StandOverlay {
    void* owner;
    std::uint64_t owner_generation;
    void* world;
    void* entity;
    void* renderer;
    void* transform;
    void* animator;
    int rule;
    double x, height, z;
    double opacity;
    char suffix[16];
    void* strike_target;
    std::uint64_t strike_generation;
    ULONGLONG strike_until;
    int strike_dir[2];
    bool strike_on_tile;
    char strike_animation[kIdBufSize];
    bool attacking;
    void* piece_owner;
    std::uint64_t piece_owner_generation;
    int twin;
    bool strike_ranged;
};
constexpr int kStandAttackState = 3;
StandOverlay g_stand_overlays[kMaxStandOverlays] = {};
volatile LONG g_stand_overlay_logs = 0;

bool StandEngineReady() {
    StandOverlayEngine& e = g_stand_engine;
    if (e.state == 0) {
        e.state = 1;
        for (const StandOverlayCall& call : kStandOverlayCalls) {
            if (!g_game_base ||
                !PrologueMatches(g_game_base, call.rva, call.prologue, sizeof(call.prologue))) {
                char text[120];
                wsprintfA(text, "stand overlay: engine bytes at +0x%X did not match; no stand pictures",
                          call.rva);
                Log(kOwner, text);
                e.state = -1;
                return false;
            }
        }
        const std::uintptr_t b = g_game_base;
        e.create_entity = reinterpret_cast<CreateEntityFn>(b + 0x96B3E0);
        e.add_renderer = reinterpret_cast<AddRendererFn>(b + 0x05A3D0);
        e.add_cat_parts = reinterpret_cast<AddCatPartsFn>(b + 0x090EA0);
        e.get_animator = reinterpret_cast<GetAnimatorFn>(b + 0x06BE60);
        e.add_animator = reinterpret_cast<AddAnimatorFn>(b + 0x091E10);
        e.animator_states = reinterpret_cast<AnimatorStatesFn>(b + 0x9AC490);
        e.animator_set_state = reinterpret_cast<AnimatorSetStateFn>(b + 0x9AC1E0);
        e.animator_play = reinterpret_cast<AnimatorPlayFn>(b + 0x9AA360);
        e.destroy_entity = reinterpret_cast<DestroyEntityFn>(b + 0x94EBA0);
    }
    return e.state > 0 && g_string_assign;
}

double StandRuleArg(const char* args, const char* key, int fallback) {
    return static_cast<double>(RuleArgInt(args, key, fallback));
}

void LoadStandOverlayRules() {
    if (g_stand_overlay_rule_count >= 0) {
        return;
    }
    g_stand_overlay_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "stand_overlay") || !rule.passive[0] ||
            g_stand_overlay_rule_count >= kMaxStandOverlayRules) {
            continue;
        }
        StandOverlayRule& r = g_stand_overlay_rules[g_stand_overlay_rule_count++];
        lstrcpynA(r.class_id, rule.passive, sizeof(r.class_id));
        r.layer = RuleArgInt(rule.args, "layer", 36);
        r.behind = StandRuleArg(rule.args, "behind", 45) / 100.0;
        r.side = StandRuleArg(rule.args, "side", 0) / 100.0;
        r.rise = StandRuleArg(rule.args, "rise", 60) / 100.0;
        r.bob = StandRuleArg(rule.args, "bob", 0) / 100.0;
        r.alpha = StandRuleArg(rule.args, "alpha", 80) / 100.0;
        r.scale = StandRuleArg(rule.args, "scale", 100) / 100.0;
        r.follow = StandRuleArg(rule.args, "follow", 25) / 100.0;
        if (r.follow <= 0.0 || r.follow > 1.0) {
            r.follow = 1.0;
        }
        r.hover_w = StandRuleArg(rule.args, "hover_w", 60) / 100.0;
        r.hover_h = StandRuleArg(rule.args, "hover_h", 65) / 100.0;
        if (!GetRuleArg(rule.args, "pieces", r.pieces, sizeof(r.pieces))) {
            lstrcpynA(r.pieces, "REATMonkStand", sizeof(r.pieces));
        }
        if (!GetRuleArg(rule.args, "powers", r.powers, sizeof(r.powers))) {
            r.powers[0] = 0;
        }
    }
}

int StandOverlayRuleFor(void* unit) {
    void* cat = ShieldUnitCatData(unit);
    if (!cat || !IsReadableAddress(static_cast<const char*>(cat) + kCatDataClassStringOffset,
                                   0x20)) {
        return -1;
    }
    const char* class_string = static_cast<const char*>(cat) + kCatDataClassStringOffset;
    for (int i = 0; i < g_stand_overlay_rule_count; ++i) {
        if (StdStringEquals(class_string, g_stand_overlay_rules[i].class_id)) {
            return i;
        }
    }
    return -1;
}

bool StandUnitWorld(void* unit, void** world) {
    void* entity = nullptr;
    return ReadAt(unit, 0x18, &entity) && ReadAt(entity, 0x08, world) && *world;
}

bool StandWorldOpen(void* world) {
    unsigned char closing = 1;
    return world && ReadAt(world, kWorldClosingOffset, &closing) && !closing;
}

bool StandOverlayOwnerLive(const StandOverlay& s) {
    if (!s.owner || !CharacterGenerationIs(s.owner, s.owner_generation)) {
        return false;
    }
    void* object = FindCharacterTacticsObject(s.owner);
    void* back = nullptr;
    return object && ReadTacticsObjectCharacter(object, &back) && back == s.owner;
}

bool StandOverlayAlive(const StandOverlay& s) {
    void* const* items = nullptr;
    int count = 0;
    if (!s.renderer || !ComponentList(s.world, kRendererComponentType, &items, &count)) {
        return false;
    }
    for (int i = 0; i < count; ++i) {
        if (items[i] == s.renderer) {
            return true;
        }
    }
    return false;
}

StandOverlay* FindStandOverlay(void* owner) {
    for (StandOverlay& s : g_stand_overlays) {
        if (s.owner == owner && s.renderer && !s.twin) {
            return &s;
        }
    }
    return nullptr;
}

StandOverlay* FindStandTwin(void* owner, int twin) {
    for (StandOverlay& s : g_stand_overlays) {
        if (s.owner == owner && s.renderer && s.twin == twin) {
            return &s;
        }
    }
    return nullptr;
}

bool StandOverlayStriking(const StandOverlay& s) {
    return s.strike_target && GetTickCount64() < s.strike_until &&
           CharacterGenerationIs(s.strike_target, s.strike_generation) &&
           FindCharacterTacticsObject(s.strike_target);
}

void StandOverlayStrike(void* owner, void* target, int dir_x, int dir_y, bool on_tile = false,
                        const char* animation = nullptr, bool replay = true) {
    StandOverlay* s = g_stand_strike_twin ? FindStandTwin(owner, g_stand_strike_twin) : nullptr;
    if (!s) s = FindStandOverlay(owner);
    if (!s || !target) {
        return;
    }
    s->strike_ranged = g_stand_strike_ranged;
    s->strike_target = target;
    s->strike_dir[0] = dir_x;
    s->strike_dir[1] = dir_y;
    s->strike_on_tile = on_tile;
    if (animation) {
        lstrcpynA(s->strike_animation, animation, sizeof(s->strike_animation));
    }
    s->strike_generation = 0;
    ReadCharacterGeneration(target, &s->strike_generation);
    s->strike_until = GetTickCount64() + 1100;
    if (replay) {
        s->attacking = false;
    }
}

void StandPlayState(StandOverlay& s, int state) {
    GameString label;
    if (StandWorldOpen(s.world) && InitGameString(&label, "_DEFAULT")) {
        g_stand_engine.animator_play(s.animator, state, &label);
        *reinterpret_cast<int*>(static_cast<char*>(s.animator) + 0x100) = -1;
    }
}

void StandPlayAttack(StandOverlay& s) {
    void* table = nullptr;
    GameString name;
    if (StandWorldOpen(s.world) && ReadAt(s.animator, 0x60, &table) && table &&
        InitGameString(&name, s.strike_animation[0] ? s.strike_animation : "attack")) {
        g_stand_engine.animator_set_state(table, kStandAttackState, &name);
    }
    StandPlayState(s, kStandAttackState);
}

void StandOverlayTarget(const StandOverlay& s, double* x, double* y, double* depth) {
    const StandOverlayRule& r = g_stand_overlay_rules[s.rule];
    void* owner_transform = nullptr;
    double bx = 0, bz = 0;
    int facing[2] = {0, 0};
    ReadAt(s.owner, 0x38, &owner_transform);
    ReadAt(owner_transform, 0x80, &bx);
    ReadAt(owner_transform, 0x90, &bz);
    ReadAt(s.owner, kCharacterFacingOffset, &facing[0]);
    ReadAt(s.owner, kCharacterFacingOffset + 4, &facing[1]);
    int grid_w = 0, grid_h = 0;
    const bool grid = ReadTacticsGridSize(s.owner, &grid_w, &grid_h) && grid_w > 0 && grid_h > 0;
    double b = r.behind, d = r.side;
    if (FindStandTwin(s.owner, 1)) {
        b = kStandTwinBehind;
        d = s.twin ? -kStandTwinSide : kStandTwinSide;
    }
    const double tries[5][2] = {{b, d}, {b * 0.7, d + b * 0.7}, {b * 0.7, d - b * 0.7}, {0, d + b}, {0, d - b}};
    double ox = 0, oz = 0;
    const bool striking = StandOverlayStriking(s) && !s.strike_ranged;
    if (striking) {
        void* t = nullptr;
        double tx = bx, tz = bz;
        ReadAt(s.strike_target, 0x38, &t);
        ReadAt(t, 0x80, &tx);
        ReadAt(t, 0x90, &tz);
        double dx = bx - tx, dz = bz - tz;
        const double len = std::sqrt(dx * dx + dz * dz);
        if (s.strike_dir[0] || s.strike_dir[1]) {
            dx = -s.strike_dir[0];
            dz = -s.strike_dir[1];
        } else if (len > 0.01) {
            dx /= len;
            dz /= len;
        } else {
            dx = 1;
            dz = 0;
        }
        const double out = s.strike_on_tile ? 0.0 : 0.55;
        bx = tx + dx * out;
        bz = tz + dz * out;
    }
    for (int i = 0; i < 5; ++i) {
        if (striking) {
            ox = bx;
            oz = bz;
            break;
        }
        const double tx = bx - facing[0] * tries[i][0] - facing[1] * tries[i][1];
        const double tz = bz - facing[1] * tries[i][0] + facing[0] * tries[i][1];
        const bool on_board = !grid || (tx >= 0.5 && tx <= grid_w - 0.5 && tz >= 0.5 && tz <= grid_h - 0.5);
        if (i == 0 || on_board) {
            ox = tx;
            oz = tz;
        }
        if (on_board) break;
    }
    if (grid) {
        ox = ox < 0.5 ? 0.5 : ox > grid_w - 0.5 ? grid_w - 0.5 : ox;
        oz = oz < 0.5 ? 0.5 : oz > grid_h - 0.5 ? grid_h - 0.5 : oz;
    }
    *x = (ox - oz) * kBoardIsoScale;
    *y = (ox + oz) * kBoardIsoScale * 0.5;
    *depth = bz;
    void* owner_animator = nullptr;
    void* owner_view = nullptr;
    if (ReadAt(s.owner, 0x58, &owner_animator) && ReadAt(owner_animator, 0x70, &owner_view)) {
        ReadAt(owner_view, 0x90, depth);
    }
    const double t = static_cast<double>(GetTickCount64() % 1600) / 1600.0;
    const double up = r.rise + r.bob * std::sin(t * 6.283185307179586);
    *y += up * kBoardIsoScale;
}

void StandWriteTransform(void* transform, int offset, double value) {
    char* t = static_cast<char*>(transform);
    if (IsWritableAddress(t + offset - 0x48, 0x50)) {
        *reinterpret_cast<double*>(t + offset) = value;
        *reinterpret_cast<double*>(t + offset - 0x48) = value;
    }
}

void StandCopySuffix(StandOverlay& s, void* owner_animator, bool force) {
    char suffix[16] = {};
    if (!owner_animator ||
        !StdStringReadValue(static_cast<char*>(owner_animator) + 0xB8, suffix, sizeof(suffix))) {
        return;
    }
    if (!force && lstrcmpA(suffix, s.suffix) == 0) {
        return;
    }
    lstrcpynA(s.suffix, suffix, sizeof(s.suffix));
    g_string_assign(static_cast<char*>(s.animator) + 0xB8, suffix, StringLength(suffix));
    int state = 0;
    ReadAt(s.animator, 0x148, &state);
    GameString label;
    if (StandWorldOpen(s.world) && InitGameString(&label, "_DEFAULT")) {
        g_stand_engine.animator_play(s.animator, state, &label);
        *reinterpret_cast<int*>(static_cast<char*>(s.animator) + 0x100) = -1;
    }
}

void LogStandOverlay(const char* text) {
    if (InterlockedIncrement(&g_stand_overlay_logs) <= 40) {
        Log(kOwner, text);
    }
}

double StandUnitScale(void* unit) {
    void* animator = nullptr;
    void* transform = nullptr;
    double scale = 1.0;
    ReadAt(unit, 0x58, &animator);
    ReadAt(animator, 0x70, &transform);
    ReadAt(transform, 0x98, &scale);
    return scale < 0 ? -scale : scale;
}

void* StandCopyOriginal(void* cat, int rule, void* const* cats, int n) {
    if (StandUnitScale(cat) >= 0.9) {
        return nullptr;
    }
    void* t = nullptr;
    double x = 0, z = 0;
    ReadAt(cat, 0x38, &t);
    ReadAt(t, 0x80, &x);
    ReadAt(t, 0x90, &z);
    void* best = nullptr;
    double best_d = 1e9;
    for (int i = 0; i < n; ++i) {
        void* other = cats[i];
        if (!other || other == cat || StandOverlayRuleFor(other) != rule || StandUnitScale(other) < 0.9) {
            continue;
        }
        void* ot = nullptr;
        double ox = 0, oz = 0;
        ReadAt(other, 0x38, &ot);
        ReadAt(ot, 0x80, &ox);
        ReadAt(ot, 0x90, &oz);
        const double d = (ox - x) * (ox - x) + (oz - z) * (oz - z);
        if (d < best_d) {
            best_d = d;
            best = other;
        }
    }
    return best;
}

void* StandPieceOwner(const StandOverlay& s) {
    if (s.piece_owner && s.piece_owner != s.owner &&
        CharacterGenerationIs(s.piece_owner, s.piece_owner_generation) &&
        FindCharacterTacticsObject(s.piece_owner)) {
        return s.piece_owner;
    }
    return s.owner;
}

void SpawnStandOverlay(void* owner, int rule, void* piece_owner, int twin = 0) {
    if (!piece_owner) piece_owner = owner;
    StandOverlay* slot = nullptr;
    for (StandOverlay& s : g_stand_overlays) {
        if (!s.renderer) {
            slot = &s;
            break;
        }
    }
    void* world = nullptr;
    void* cat_data = ShieldUnitCatData(owner);
    std::uint64_t generation = 0;
    if (!slot || !cat_data || !StandUnitWorld(owner, &world) || !StandWorldOpen(world) ||
        !ReadCharacterGeneration(owner, &generation)) {
        return;
    }
    StandOverlayEngine& e = g_stand_engine;
    const StandOverlayRule& r = g_stand_overlay_rules[rule];
    void* entity = e.create_entity(world);
    void* renderer = entity ? e.add_renderer(world, entity, "CatTest") : nullptr;
    void* clip = nullptr;
    void* transform = nullptr;
    if (!renderer || !ReadAt(renderer, 0x80, &clip) || !clip ||
        !ReadAt(renderer, 0x40, &transform) || !transform) {
        LogStandOverlay("stand overlay: the cat rig could not be made; no stand picture");
        if (renderer) {
            e.destroy_entity(renderer);
        }
        return;
    }
    char* rb = static_cast<char*>(renderer);
    const int old_layer = *reinterpret_cast<int*>(rb + 0x54);
    *reinterpret_cast<int*>(rb + 0x54) = r.layer;
    if (old_layer != r.layer && rb[0x11]) {
        (*reinterpret_cast<ComponentCallFn*>(*reinterpret_cast<char**>(renderer) + 0x30))(renderer);
    }
    int pieces = 0;
    unsigned char* copy = g_stand_cat_copies[slot - g_stand_overlays];
    if (IsReadableAddress(cat_data, kCatDataSize)) {
        MemoryCopyBytes(copy, cat_data, kCatDataSize);
        pieces = ApplyStandPieces(piece_owner, r.pieces, copy + kCatLookOffset);
        cat_data = copy;
    }
    void* parts = e.add_cat_parts(world, entity, &cat_data);
    void* animator = e.get_animator(entity);
    if (!animator) {
        animator = e.add_animator(world, entity);
    }
    if (!parts || !animator) {
        LogStandOverlay("stand overlay: the cat's look or animations could not be set; no stand picture");
        e.destroy_entity(renderer);
        return;
    }
    if (!e.animator_states(animator, kStandAnimatorStatesKey, false)) {
        void* table = nullptr;
        ReadAt(animator, 0x60, &table);
        const char* names[] = {"idle", "weak", "dead", "attack"};
        for (int i = 0; table && i < 4; ++i) {
            GameString name;
            if (InitGameString(&name, names[i])) {
                e.animator_set_state(table, i, &name);
            }
        }
    }
    StandOverlay& s = *slot;
    s = {};
    s.owner = owner;
    s.piece_owner = piece_owner;
    ReadCharacterGeneration(piece_owner, &s.piece_owner_generation);
    s.owner_generation = generation;
    s.world = world;
    s.entity = entity;
    s.renderer = renderer;
    s.transform = transform;
    s.animator = animator;
    s.rule = rule;
    s.twin = twin;
    StandOverlayTarget(s, &s.x, &s.height, &s.z);
    StandWriteTransform(transform, 0x80, s.x);
    StandWriteTransform(transform, 0x88, s.height);
    StandWriteTransform(transform, 0x90, s.z);
    *reinterpret_cast<double*>(rb + 0x60) = 0.0;
    void* owner_animator = nullptr;
    ReadAt(owner, 0x58, &owner_animator);
    s.suffix[0] = 0;
    {
        char suffix[16] = {};
        if (owner_animator &&
            StdStringReadValue(static_cast<char*>(owner_animator) + 0xB8, suffix, sizeof(suffix))) {
            lstrcpynA(s.suffix, suffix, sizeof(s.suffix));
        }
        g_string_assign(static_cast<char*>(animator) + 0xB8, s.suffix, StringLength(s.suffix));
    }
    (*reinterpret_cast<ComponentCallFn*>(*reinterpret_cast<char**>(animator) + 0x30))(animator);
    GameString label;
    if (InitGameString(&label, "_DEFAULT")) {
        e.animator_play(animator, 0, &label);
    }
    void* owner_renderer = nullptr;
    int matches = 0;
    owner_renderer = UnitRenderer(owner, &matches);
    int owner_layer = -1;
    ReadAt(owner_renderer, 0x54, &owner_layer);
    int cameras = 0;
    const bool seen = CameraForRenderer(renderer, &cameras) != nullptr;
    void* owner_tactics = nullptr;
    ReadAt(owner, kCharacterLiveTacticsObjectOffset, &owner_tactics);
    int grid[2] = {-1, -1};
    ReadAt(owner_tactics, 0x48, &grid[0]);
    ReadAt(owner_tactics, 0x4C, &grid[1]);
    char text[300];
    wsprintfA(text,
              "stand overlay: made the stand picture for %p (layer %d, owner's layer %d, "
              "a camera sees it: %d, owner suffix '%s', owner tile %d,%d, pieces %d)",
              owner, r.layer, owner_layer, seen ? 1 : 0, s.suffix, grid[0], grid[1], pieces);
    LogStandOverlay(text);
    if (piece_owner != owner) {
        LogStandOverlay("stand overlay: that one is a Mini-Me copy; it wears its Shaman's stand");
    }
}

void StandOverlayTurnBegin(void* character) {
    LoadStandOverlayRules();
    if (g_stand_overlay_rule_count <= 0 || !character || !StandEngineReady()) {
        return;
    }
    void* cats[16];
    const int n = CollectPlayerCats(character, cats, 16);
    for (int i = 0; i < n; ++i) {
        void* cat = cats[i];
        const int rule = StandOverlayRuleFor(cat);
        if (rule < 0 || IsStand(cat) || FindStandBindingForStand(cat)) {
            continue;
        }
        StandOverlay* s = FindStandOverlay(cat);
        StandOverlay* t = FindStandTwin(cat, 1);
        if (t && !(StandOverlayOwnerLive(*t) && StandOverlayAlive(*t))) {
            *t = {};
            t = nullptr;
        }
        if (s && StandOverlayOwnerLive(*s) && StandOverlayAlive(*s)) {
            if (!t && StandPowerSum(cat, "twin_spirits") > 0) {
                SpawnStandOverlay(cat, rule, s->piece_owner, 1);
            }
            continue;
        }
        if (s) {
            *s = {};
        }
        int health = 0;
        ReadAt(cat, kCharacterCurrentHealthOffset, &health);
        if (health > 0) {
            void* original = StandCopyOriginal(cat, rule, cats, n);
            SpawnStandOverlay(cat, rule, original);
            if (FindStandOverlay(cat) && StandPowerSum(cat, "twin_spirits") > 0) {
                SpawnStandOverlay(cat, rule, original, 1);
            }
        }
    }
}

bool StandDownedCanCommand(void* owner);

void PollStandOverlay() {
    if (g_stand_overlay_rule_count <= 0 || g_stand_engine.state <= 0) {
        return;
    }
    for (StandOverlay& s : g_stand_overlays) {
        if (!s.renderer) {
            continue;
        }
        if (!StandOverlayOwnerLive(s)) {
            bool removed = false;
            for (StandOverlay& other : g_stand_overlays) {
                if (&other != &s && other.renderer && other.world == s.world &&
                    StandOverlayOwnerLive(other) && StandOverlayAlive(s) &&
                    StandWorldOpen(s.world)) {
                    g_stand_engine.destroy_entity(s.renderer);
                    removed = true;
                    break;
                }
            }
            LogStandOverlay(removed ? "stand overlay: owner gone, stand picture removed"
                                    : "stand overlay: owner gone, stand picture forgotten");
            s = {};
            continue;
        }
        if (!StandOverlayAlive(s)) {
            s = {};
            continue;
        }
        if (FindStandBindingForStand(s.owner)) {
            if (StandWorldOpen(s.world)) g_stand_engine.destroy_entity(s.renderer);
            LogStandOverlay("stand overlay: that cat is a stand unit, its picture removed");
            s = {};
            continue;
        }
        const StandOverlayRule& r = g_stand_overlay_rules[s.rule];
        char* rb = static_cast<char*>(s.renderer);
        int health = 0;
        ReadAt(s.owner, kCharacterCurrentHealthOffset, &health);
        const double want = health > 0 || StandDownedCanCommand(s.owner) ? r.alpha : 0.0;
        s.opacity += (want - s.opacity) * 0.12;
        if (std::fabs(want - s.opacity) < 0.01) {
            s.opacity = want;
        }
        *reinterpret_cast<double*>(rb + 0x60) = s.opacity;
        rb[0x51] = s.opacity > 0.0 ? 1 : 0;

        double x = 0, height = 0, z = 0;
        StandOverlayTarget(s, &x, &height, &z);
        const double dx = x - s.x, dy = height - s.height;
        const double follow = StandOverlayStriking(s) ? (r.follow > 0.3 ? r.follow : 0.3) : r.follow;
        if (!StandOverlayStriking(s) && dx * dx + dy * dy > 16.0 && !s.strike_target) {
            s.x = x;
            s.height = height;
        } else {
            s.x += dx * follow;
            s.height += dy * follow;
        }
        if (s.strike_target && !StandOverlayStriking(s) && dx * dx + dy * dy < 0.01) {
            s.strike_target = nullptr;
        }
        s.z = z;
        StandWriteTransform(s.transform, 0x80, s.x);
        StandWriteTransform(s.transform, 0x88, s.height);
        StandWriteTransform(s.transform, 0x90, s.z);

        void* owner_animator = nullptr;
        ReadAt(s.owner, 0x58, &owner_animator);
        void* owner_transform = nullptr;
        ReadAt(owner_animator, 0x70, &owner_transform);
        double mirror = 1.0, sx = 1.0, sy = 1.0;
        const bool have_mirror = ReadAt(owner_transform, 0xB8, &mirror);
        ReadAt(owner_transform, 0x98, &sx);
        ReadAt(owner_transform, 0xA0, &sy);
        const bool striking = StandOverlayStriking(s);
        if (striking) {
            void* t = nullptr;
            double tx = 0, tz = 0;
            ReadAt(s.strike_target, 0x38, &t);
            ReadAt(t, 0x80, &tx);
            ReadAt(t, 0x90, &tz);
            const double target_x = (tx - tz) * kBoardIsoScale;
            int facing[2] = {0, 0};
            ReadAt(s.owner, kCharacterFacingOffset, &facing[0]);
            ReadAt(s.owner, kCharacterFacingOffset + 4, &facing[1]);
            const int across = facing[0] - facing[1];
            if (across != 0 && mirror != 0.0) {
                const double right = (mirror > 0 ? 1.0 : -1.0) * (across > 0 ? 1.0 : -1.0);
                mirror = right * (target_x >= s.x ? 1.0 : -1.0);
            }
            if (!s.attacking && dx * dx + dy * dy < 0.25) {
                s.attacking = true;
                StandPlayAttack(s);
            }
        } else if (s.attacking) {
            s.attacking = false;
            StandPlayState(s, 0);
        }
        if (have_mirror) {
            StandWriteTransform(s.transform, 0xB8, mirror);
        }
        StandWriteTransform(s.transform, 0x98, sx * r.scale);
        StandWriteTransform(s.transform, 0xA0, sy * r.scale);
        int sign = 0;
        if (ReadAt(owner_animator, 0x14C, &sign) &&
            IsWritableAddress(static_cast<char*>(s.animator) + 0x14C, sizeof(int))) {
            *reinterpret_cast<int*>(static_cast<char*>(s.animator) + 0x14C) = sign;
        }
        StandCopySuffix(s, owner_animator, false);
    }
}
