enum LivelyAction {
    kLivelyKiss = 0,
    kLivelyWrestle,
    kLivelyChase,
    kLivelyThrow,
    kLivelyZoomies,
    kLivelyCuddle,
    kLivelyGossip,
    kLivelyAmbush,
    kLivelyQuirk,
};

constexpr int kMaxLivelyChases = 3;
constexpr int kMaxLivelyThrows = 3;
constexpr int kMaxLivelyFx = 8;

constexpr int kVanillaSmallFurnMin = 951;
constexpr int kVanillaSmallFurnMax = 1108;

struct LivelyChase {
    bool active;
    bool zoomies;
    bool alias_a_set;
    bool alias_b_set;
    long long chaser_id;
    long long prey_id;
    void* room;
    int tx, ty;
    int dir_flip;
    double saved_speed_a;
    double saved_speed_b;
    char saved_walk_a[32];
    char saved_walk_b[32];
    ULONGLONG started_ms;
    ULONGLONG phase1_ms;
    ULONGLONG expires_ms;
    ULONGLONG repath_ms;
    int phase;
};

struct LivelyThrow {
    bool active;
    bool launched;
    long long thrower_id;
    void* room;
    void* world;
    void* renderer;
    int furn_frame;
    int layer;
    double base_sx, base_sy;
    double spin_dir;
    double start_x, start_y;
    double end_x, end_y;
    double peak_h;
    ULONGLONG started_ms;
    ULONGLONG launch_ms;
    ULONGLONG land_ms;
    bool frame_applied;
};

struct LivelyFx {
    bool active;
    void* world;
    void* renderer;
    double x, y;
    ULONGLONG expires_ms;
};

struct HouseLivelyState {
    bool on;
    bool paused;
    int every_sec;
    unsigned int seed;
    HouseWalkAliasFn walk_entry;
    void* house;
    void* scene;
    ULONGLONG next_auto_ms;
    ULONGLONG last_tick_ms;
    bool furn_probed;
    bool furn_ok;
    bool hearts_probed;
    bool hearts_ok;
    bool dust_probed;
    bool dust_ok;
    LivelyChase chases[kMaxLivelyChases];
    LivelyThrow throws[kMaxLivelyThrows];
    LivelyFx fx[kMaxLivelyFx];
};
HouseLivelyState g_house_lively = {};

unsigned int LivelyRoll(unsigned int range) {
    g_house_lively.seed = g_house_lively.seed * 1664525u + 1013904223u;
    return range > 0 ? ((g_house_lively.seed >> 8) % range) : 0;
}

void BuildHouseLivelyRules() {
    HouseLivelyState& s = g_house_lively;
    s.on = false;
    s.every_sec = 9;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "house_lively")) {
            s.on = TextEquals(rule.passive, "on");
            s.every_sec = RuleArgInt(rule.args, "every", 9);
            if (s.every_sec < 3) s.every_sec = 3;
            if (s.every_sec > 60) s.every_sec = 60;
        }
    }
}

bool HouseLivelyWanted() {
    return g_house_lively.on && g_setting_house_lively;
}

void InstallHouseLively(std::uintptr_t game_base) {
    HouseLivelyState& s = g_house_lively;
    s.seed = static_cast<unsigned int>(GetTickCount64() ^ 0x5A17C47u);
    if (game_base &&
        (PrologueMatches(game_base, kAnimWalkAliasRva, kExpectedAnimWalkAliasPrologue,
                         sizeof(kExpectedAnimWalkAliasPrologue)) ||
         IsMewjectorHookEntry(game_base, kAnimWalkAliasRva))) {
        s.walk_entry = reinterpret_cast<HouseWalkAliasFn>(game_base + kAnimWalkAliasRva);
    }
    if (s.on) {
        char msg[160];
        wsprintfA(msg, "house_lively: active (auto every %ds, walk_alias=%s)", s.every_sec,
                  (s.walk_entry || g_house_class.walk_entry) ? "on" : "off");
        Log(kOwner, msg);
    }
}

bool LivelyProbeClip(const char* sym, bool& probed, bool& ok) {
    if (probed) return ok;
    probed = true;
    ok = false;
    if (!SwfUiEngineReady() || !g_swf.create_clip) return false;
    GameString name = {};
    if (!InitGameString(&name, sym)) return false;
    ok = g_swf.create_clip(nullptr, &name) != nullptr;
    FreeGameString(&name);
    return ok;
}

bool LivelyCatPos(const char* cat, double* out_x, double* out_y) {
    void* tr = nullptr;
    if (!cat || !ReadAt(cat, 0x40, &tr) || !tr) return false;
    return ReadAt(tr, 0x80, out_x) && ReadAt(tr, 0x88, out_y);
}

void LivelySetFacing(char* cat, int dir) {
    void* anim = nullptr;
    if (dir != 0 && ReadAt(cat, kHouseCatAnimatorOffset, &anim) && anim &&
        IsWritableAddress(static_cast<char*>(anim) + kAnimatorFacingOffset, sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(anim) + kAnimatorFacingOffset) = dir > 0 ? 1 : -1;
    }
}

bool LivelyPlay(char* cat, const char* clip, const char* fallback = nullptr) {
    void* anim = nullptr;
    if (!cat || !ReadAt(cat, kHouseCatAnimatorOffset, &anim) || !anim) return false;
    if (clip && clip[0] && HouseCatHasPose(anim, clip)) {
        return HouseClassPlay(cat, clip);
    }
    if (fallback && fallback[0] && HouseCatHasPose(anim, fallback)) {
        return HouseClassPlay(cat, fallback);
    }
    return false;
}

bool LivelyCatBusyInChase(long long id) {
    for (const auto& c : g_house_lively.chases) {
        if (c.active && (c.chaser_id == id || (!c.zoomies && c.prey_id == id))) return true;
    }
    return false;
}

bool LivelyAnimatorBusy(const char* cat) {
    void* anim = nullptr;
    unsigned char b1 = 0, b2 = 0;
    if (!cat || !ReadAt(cat, kHouseCatAnimatorOffset, &anim) || !anim) return false;
    return (ReadAt(anim, 0x210, &b1) && b1 != 0) || (ReadAt(anim, 0x2A0, &b2) && b2 != 0);
}

bool LivelySetWalkAlias(char* cat, const char* clip, char* prev_out, int prev_cap) {
    HouseWalkAliasFn walk_fn = g_house_lively.walk_entry ? g_house_lively.walk_entry : g_house_class.walk_entry;
    void* anim = nullptr;
    if (!cat || !clip || !clip[0] || !walk_fn || !g_string_assign ||
        !ReadAt(cat, kHouseCatAnimatorOffset, &anim) || !anim) {
        return false;
    }
    const char* use_clip = clip;
    if (!HouseCatHasPose(anim, use_clip)) {
        use_clip = HouseCatHasPose(anim, "run") ? "run" : "walk";
    }
    alignas(16) unsigned char out[64] = {};
    walk_fn(static_cast<char*>(anim) + kAnimatorAliasesOffset, out);
    char* node = *reinterpret_cast<char**>(out + 8);
    if (!node || !IsWritableAddress(node + 0x20, 0x20)) return false;
    if (prev_out && prev_cap > 0) {
        prev_out[0] = 0;
        StdStringReadValue(node + 0x20, prev_out, prev_cap);
        if (!prev_out[0]) lstrcpynA(prev_out, "walk", prev_cap);
    }
    g_string_assign(reinterpret_cast<GameString*>(node + 0x20), use_clip, StringLength(use_clip));
    if (IsWritableAddress(static_cast<char*>(anim) + 0x148, sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(anim) + 0x148) = 0;
    }
    return true;
}

void LivelyRestoreWalkAlias(char* cat, const char* saved_walk) {
    HouseWalkAliasFn walk_fn = g_house_lively.walk_entry ? g_house_lively.walk_entry : g_house_class.walk_entry;
    void* anim = nullptr;
    if (!cat || !walk_fn || !g_string_assign || !ReadAt(cat, kHouseCatAnimatorOffset, &anim) || !anim) return;
    const char* restore = (saved_walk && saved_walk[0]) ? saved_walk : "walk";
    alignas(16) unsigned char out[64] = {};
    walk_fn(static_cast<char*>(anim) + kAnimatorAliasesOffset, out);
    char* node = *reinterpret_cast<char**>(out + 8);
    if (node && IsWritableAddress(node + 0x20, 0x20)) {
        g_string_assign(reinterpret_cast<GameString*>(node + 0x20), restore, StringLength(restore));
    }
}

void LivelyCatScale(const char* cat, double* out_sx, double* out_sy) {
    *out_sx = 0.015;
    *out_sy = 0.015;
    void* tr = nullptr;
    double sx = 0.0, sy = 0.0;
    if (cat && ReadAt(cat, 0x40, &tr) && tr && ReadAt(tr, 0x98, &sx) && ReadAt(tr, 0xA0, &sy)) {
        sx = std::abs(sx);
        sy = std::abs(sy);
        if (sx > 0.0005 && sx < 10.0) *out_sx = sx;
        if (sy > 0.0005 && sy < 10.0) *out_sy = sy;
    }
}

int LivelySafeLayer(void* world, int cat_layer) {
    if (!world) return cat_layer;
    const unsigned long long cams = SwfLayerCameras(world, cat_layer);
    if (cams && SwfLayerCameras(world, cat_layer + 1) == cams) {
        return cat_layer + 1;
    }
    return cat_layer;
}

bool LivelyCatEligible(char* cat, long long* out_id, void** out_room, bool idle_only = true, bool allow_sit = false) {
    if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] != 0 ||
        !cat[kHouseCatHomeOffset]) {
        return false;
    }
    long long id = 0;
    void* room = nullptr;
    int state = 0;
    const char* body = nullptr;
    unsigned char grounded = 0;
    if (!ReadAt(cat, kHouseCatIdOffset, &id) || id <= 0 ||
        !ReadAt(cat, kHouseCatHolderOffset, &room) || !room ||
        !ReadAt(cat, kHouseCatStateOffset, &state) ||
        !ReadAt(cat, kHouseCatBodyOffset, &body) || !body ||
        !ReadAt(body, kBodyOnGroundOffset, &grounded) || !grounded) {
        return false;
    }
    if (HouseCatIsHeld(cat) || cat[kHouseCatHeldOffset] || cat[kHouseCatFlungOffset]) return false;
    if (idle_only) {
        if (allow_sit) {
            if (state != 2 && state != 4 && state != 5 && state != 7) return false;
        } else if (state != 2) {
            return false;
        }
    } else if (state != 2 && state != 7) {
        return false;
    }
    if (RoomCatIsScheduled(id) || HouseClassCeilingActive(id) || LivelyCatBusyInChase(id)) return false;
    const int bi = BondsReady() ? BondIndex(id) : -1;
    if (bi >= 0 && (BondYoungKitten(bi) || BondGrieving(bi))) return false;
    if (out_id) *out_id = id;
    if (out_room) *out_room = room;
    return true;
}

char* LivelyFindCatById(void* scene, long long id) {
    void* const* items = nullptr;
    int count = 0;
    if (!scene || id <= 0 || !ComponentList(scene, kHouseCatComponentType, &items, &count)) return nullptr;
    for (int i = 0; i < count; ++i) {
        char* cat = static_cast<char*>(items[i]);
        long long cid = 0;
        if (cat && IsReadableAddress(cat, kHouseCatHolderOffset + 8) && cat[kComponentDying] == 0 &&
            cat[kHouseCatHomeOffset] && ReadAt(cat, kHouseCatIdOffset, &cid) && cid == id) {
            return cat;
        }
    }
    return nullptr;
}

void LivelyDestroySwf(void* world, void* renderer) {
    if (renderer && world && SwfUiEngineReady() && g_swf.destroy_entity && SwfRendererLive(renderer, world)) {
        g_swf.destroy_entity(renderer);
    }
}

void LivelyPlaceSwf(void* renderer, double x, double y, double sx, double sy, double rot_deg = 0.0) {
    if (!renderer) return;
    char* tr = nullptr;
    if (ReadAt(renderer, kSwfRendererTransform, &tr) && tr && IsWritableAddress(tr, 0xC9)) {
        *reinterpret_cast<double*>(tr + 0x80) = x;
        *reinterpret_cast<double*>(tr + 0x88) = y;
        *reinterpret_cast<double*>(tr + 0x98) = sx;
        *reinterpret_cast<double*>(tr + 0xA0) = sy;
        *reinterpret_cast<double*>(tr + 0xA8) = rot_deg;
        *reinterpret_cast<double*>(tr + 0xB8) = 1.0;
        *reinterpret_cast<double*>(tr + 0xC0) = 1.0;
        tr[0xC8] = 1;
    }
}

void LivelySpawnFx(void* cat, const char* sym, bool& probed, bool& ok, double x, double y, ULONGLONG life_ms,
                   double scale_mul = 1.0) {
    if (!SwfUiEngineReady() || !g_setting_swf_ui || !LivelyProbeClip(sym, probed, ok)) return;
    void* cat_ren = nullptr;
    int cat_layer = 16;
    if (!ReadAt(cat, 0x48, &cat_ren) || !cat_ren) return;
    void* world = SwfRendererWorld(cat_ren);
    if (!world) return;
    ReadAt(cat_ren, kSwfRendererLayer, &cat_layer);
    double sx = 0.015, sy = 0.015;
    LivelyCatScale(static_cast<const char*>(cat), &sx, &sy);
    LivelyFx* slot = nullptr;
    for (auto& f : g_house_lively.fx) {
        if (!f.active) { slot = &f; break; }
    }
    if (!slot) {
        LivelyDestroySwf(g_house_lively.fx[0].world, g_house_lively.fx[0].renderer);
        slot = &g_house_lively.fx[0];
    }
    void* ent = g_swf.new_entity(world);
    void* ren = ent ? g_swf.add_renderer(world, ent, sym) : nullptr;
    if (!ren) return;
    g_swf.set_layer(ren, LivelySafeLayer(world, cat_layer));
    LivelyPlaceSwf(ren, x, y, sx * scale_mul, sy * scale_mul);
    *slot = {true, world, ren, x, y, GetTickCount64() + life_ms};
}

bool LivelyAreClose(long long id_a, long long id_b) {
    if (BondsReady()) {
        const int ia = BondIndex(id_a);
        const int ib = BondIndex(id_b);
        if (ia >= 0 && ib >= 0 && g_bonds.bond[ia][ib] != kNoBond && g_bonds.bond[ia][ib] >= 25.0f) {
            return true;
        }
    }
    const char* da = BondCatData(id_a);
    const char* db = BondCatData(id_b);
    long long lv = -1;
    if (da && ReadAt(da, kBondLovesOffset, &lv) && lv == id_b) return true;
    if (db && ReadAt(db, kBondLovesOffset, &lv) && lv == id_a) return true;
    return false;
}

bool LivelyAreRivals(long long id_a, long long id_b) {
    if (BondsReady()) {
        const int ia = BondIndex(id_a);
        const int ib = BondIndex(id_b);
        if (ia >= 0 && ib >= 0 && g_bonds.bond[ia][ib] != kNoBond && g_bonds.bond[ia][ib] <= -25.0f) {
            return true;
        }
    }
    const char* da = BondCatData(id_a);
    const char* db = BondCatData(id_b);
    long long ht = -1;
    if (da && ReadAt(da, kBondHatesOffset, &ht) && ht == id_b) return true;
    if (db && ReadAt(db, kBondHatesOffset, &ht) && ht == id_a) return true;
    return false;
}

bool LivelySameClique(long long id_a, long long id_b) {
    if (!BondsReady()) return false;
    const int ia = BondIndex(id_a);
    const int ib = BondIndex(id_b);
    return ia >= 0 && ib >= 0 && g_bonds.cats[ia].group > 0 && g_bonds.cats[ia].group == g_bonds.cats[ib].group;
}

void LivelyNudgeBond(long long id_a, long long id_b, float delta) {
    if (!BondsReady()) return;
    BondAdd(BondIndex(id_a), BondIndex(id_b), delta);
}

void LivelySetStanding(char* cat) {
    if (!cat) return;
    if (IsWritableAddress(cat + kHouseCatStateOffset, sizeof(int))) {
        *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 2;
    }
    if (IsWritableAddress(cat + kHouseCatTimerOffset, sizeof(double))) {
        *reinterpret_cast<double*>(cat + kHouseCatTimerOffset) = 3.0;
    }
    char* body = nullptr;
    if (ReadAt(cat, kHouseCatBodyOffset, &body) && body &&
        IsWritableAddress(body + kBodySpeedXOffset, sizeof(double))) {
        *reinterpret_cast<double*>(body + kBodySpeedXOffset) = 0.0;
    }
}

bool LivelyCommandWalk(char* cat, const HouseRoom& hr, int preferred_col, double speed, int* out_tx, int* out_ty) {
    if (!cat || !IsWritableAddress(cat + kRoomWalkTargetOffset, 2 * sizeof(int)) ||
        !IsWritableAddress(cat + kHouseCatStateOffset, sizeof(int))) {
        return false;
    }
    int col = preferred_col;
    if (col < 1) col = 1;
    if (col >= hr.width - 1) col = hr.width - 2;
    int nx = col, ny = 1;
    if (!RoomFindTile(hr, col, hr.width, &nx, &ny)) {
        nx = col;
        ny = 1;
    }
    if (IsWritableAddress(cat + kHouseCatWalkSpeedOffset, sizeof(double))) {
        *reinterpret_cast<double*>(cat + kHouseCatWalkSpeedOffset) = speed;
    }
    auto* tgt = reinterpret_cast<int*>(cat + kRoomWalkTargetOffset);
    tgt[0] = nx;
    tgt[1] = ny;
    *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 7;
    if (out_tx) *out_tx = nx;
    if (out_ty) *out_ty = ny;
    return true;
}

bool LivelyRunPair(char* a, char* b, long long id_a, long long id_b,
                   const char* clip_a, const char* clip_b, bool hearts, float bond_delta) {
    double xa = 0, ya = 0, xb = 0, yb = 0;
    if (!LivelyCatPos(a, &xa, &ya) || !LivelyCatPos(b, &xb, &yb)) return false;
    LivelySetStanding(a);
    LivelySetStanding(b);
    char* tr_b = nullptr;
    const double dx = xb - xa;
    if (std::abs(dx) > 2.4 && ReadAt(b, 0x40, &tr_b) && tr_b && IsWritableAddress(tr_b, 0xC9)) {
        const double target_x = xa + (dx >= 0.0 ? 1.85 : -1.85);
        *reinterpret_cast<double*>(tr_b + 0x80) = target_x;
        *reinterpret_cast<double*>(tr_b + 0x88) = ya;
        tr_b[0xC8] = 1;
        xb = target_x;
        yb = ya;
    }
    const int dir_a = xb >= xa ? 1 : -1;
    LivelySetFacing(a, dir_a);
    LivelySetFacing(b, -dir_a);
    const bool ok_a = LivelyPlay(a, clip_a);
    const bool ok_b = LivelyPlay(b, clip_b);
    if (!ok_a && !ok_b) return false;
    if (bond_delta != 0.0f) LivelyNudgeBond(id_a, id_b, bond_delta);
    if (hearts) {
        LivelySpawnFx(a, "CharmedHearts", g_house_lively.hearts_probed, g_house_lively.hearts_ok,
                      (xa + xb) * 0.5, (ya + yb) * 0.5 + 1.15, 1100, 1.0);
    }
    return true;
}

void LivelyReleaseChase(LivelyChase& c, void* scene) {
    if (!c.active) return;
    if (char* ca = LivelyFindCatById(scene, c.chaser_id)) {
        if (c.alias_a_set) LivelyRestoreWalkAlias(ca, c.saved_walk_a);
        if (c.saved_speed_a > 0.05 && IsWritableAddress(ca + kHouseCatWalkSpeedOffset, sizeof(double))) {
            *reinterpret_cast<double*>(ca + kHouseCatWalkSpeedOffset) = c.saved_speed_a;
        }
        int st = 0;
        if (ReadAt(ca, kHouseCatStateOffset, &st) && st == 7) LivelySetStanding(ca);
    }
    if (!c.zoomies && c.prey_id > 0) {
        if (char* cb = LivelyFindCatById(scene, c.prey_id)) {
            if (c.alias_b_set) LivelyRestoreWalkAlias(cb, c.saved_walk_b);
            if (c.saved_speed_b > 0.05 && IsWritableAddress(cb + kHouseCatWalkSpeedOffset, sizeof(double))) {
                *reinterpret_cast<double*>(cb + kHouseCatWalkSpeedOffset) = c.saved_speed_b;
            }
            int st = 0;
            if (ReadAt(cb, kHouseCatStateOffset, &st) && st == 7) LivelySetStanding(cb);
        }
    }
    c = {};
}

bool LivelyRoomOfGrid(void* grid, HouseRoom& out) {
    out = {};
    if (!grid) return false;
    for (int i = 0; i < g_house_rooms.room_count; ++i) {
        if (g_house_rooms.rooms[i].grid == grid) {
            out = g_house_rooms.rooms[i];
            return true;
        }
    }
    void* tr = nullptr;
    if (!ReadAt(grid, 0x38, &tr) || !tr ||
        !ReadAt(tr, 0x80, &out.x) || !ReadAt(tr, 0x88, &out.y) ||
        !ReadAt(grid, kRoomGridWidthOffset, &out.width) || !ReadAt(grid, kRoomGridHeightOffset, &out.height) ||
        out.width < 3 || out.height < 2) {
        return false;
    }
    out.grid = grid;
    return true;
}

bool LivelyStartChase(char* chaser, char* prey, long long id_a, long long id_b, void* room, bool zoomies) {
    LivelyChase* slot = nullptr;
    for (auto& c : g_house_lively.chases) {
        if (!c.active) { slot = &c; break; }
    }
    if (!slot) return false;
    HouseRoom hr = {};
    if (!LivelyRoomOfGrid(room, hr)) return false;
    double sa = 1.0, sb = 1.0;
    ReadAt(chaser, kHouseCatWalkSpeedOffset, &sa);
    if (!zoomies && prey) ReadAt(prey, kHouseCatWalkSpeedOffset, &sb);
    const ULONGLONG now = GetTickCount64();
    *slot = {};
    slot->active = true;
    slot->zoomies = zoomies;
    slot->chaser_id = id_a;
    slot->prey_id = zoomies ? 0 : id_b;
    slot->room = room;
    slot->saved_speed_a = sa > 0.1 ? sa : 1.0;
    slot->saved_speed_b = sb > 0.1 ? sb : 1.0;
    slot->started_ms = now;
    slot->repath_ms = now;

    if (!zoomies && prey) {
        slot->phase = 0;
        slot->expires_ms = now + 6200;
        LivelySetStanding(chaser);
        LivelySetStanding(prey);
        double xa = 0, ya = 0, xb = 0, yb = 0;
        if (LivelyCatPos(chaser, &xa, &ya) && LivelyCatPos(prey, &xb, &yb)) {
            LivelySetFacing(chaser, xb >= xa ? 1 : -1);
            LivelySetFacing(prey, xb >= xa ? 1 : -1);
            slot->dir_flip = (xb >= xa) ? 1 : -1;
        } else {
            slot->dir_flip = 1;
        }
        LivelyPlay(chaser, "REATchaseGo", "buttWiggle");
        LivelyPlay(prey, "REATscareJump", "scaredIdle");
    } else {
        slot->phase = 1;
        slot->phase1_ms = now;
        slot->expires_ms = now + 4600;
        LivelySetStanding(chaser);
        slot->alias_a_set = LivelySetWalkAlias(chaser, "REATrunZoom", slot->saved_walk_a, sizeof(slot->saved_walk_a));
        double xa = 0, ya = 0;
        LivelyCatPos(chaser, &xa, &ya);
        slot->dir_flip = (xa < RoomCenter(hr)) ? 1 : -1;
        const int far_col = slot->dir_flip > 0 ? (hr.width - 3) : 2;
        LivelyCommandWalk(chaser, hr, far_col, 2.85, &slot->tx, &slot->ty);
        slot->repath_ms = now + 650;
    }
    return true;
}

bool LivelyStartThrow(char* thrower, long long id, void* room) {
    LivelyThrow* slot = nullptr;
    for (auto& t : g_house_lively.throws) {
        if (!t.active) { slot = &t; break; }
    }
    if (!slot) return false;
    double sx = 0, sy = 0;
    if (!LivelyCatPos(thrower, &sx, &sy)) return false;
    LivelySetStanding(thrower);
    double ex = sx + (LivelyRoll(2) ? 4.5 : -4.5);
    double ey = sy;
    void* const* items = nullptr;
    int count = 0;
    if (g_house_lively.scene && ComponentList(g_house_lively.scene, kHouseCatComponentType, &items, &count)) {
        double best_d = 999.0;
        for (int i = 0; i < count; ++i) {
            char* other = static_cast<char*>(items[i]);
            long long oid = 0;
            void* oroom = nullptr;
            double ox = 0, oy = 0;
            if (other == thrower || !LivelyCatEligible(other, &oid, &oroom, false) || oroom != room ||
                !LivelyCatPos(other, &ox, &oy)) {
                continue;
            }
            const double d = std::abs(ox - sx);
            if (d >= 2.0 && d <= 9.5 && d < best_d) {
                best_d = d;
                ex = ox;
                ey = oy;
            }
        }
    }
    HouseRoom hr = {};
    if (LivelyRoomOfGrid(room, hr)) {
        if (ex < hr.x + 1.5) ex = hr.x + 1.5;
        if (ex > hr.x + hr.width - 1.5) ex = hr.x + hr.width - 1.5;
    }
    LivelySetFacing(thrower, ex >= sx ? 1 : -1);
    if (!LivelyPlay(thrower, "REATthrowObj", "swat")) return false;
    void* cat_ren = nullptr;
    int cat_layer = 16;
    void* world = nullptr;
    if (ReadAt(thrower, 0x48, &cat_ren) && cat_ren) {
        world = SwfRendererWorld(cat_ren);
        ReadAt(cat_ren, kSwfRendererLayer, &cat_layer);
    }
    double bsx = 0.015, bsy = 0.015;
    LivelyCatScale(thrower, &bsx, &bsy);
    const ULONGLONG now = GetTickCount64();
    *slot = {};
    slot->active = true;
    slot->thrower_id = id;
    slot->room = room;
    slot->world = world;
    slot->layer = LivelySafeLayer(world, cat_layer);
    slot->base_sx = bsx * 0.90;
    slot->base_sy = bsy * 0.90;
    slot->spin_dir = (ex >= sx) ? 1.0 : -1.0;
    slot->furn_frame = kVanillaSmallFurnMin + static_cast<int>(LivelyRoll(kVanillaSmallFurnMax - kVanillaSmallFurnMin + 1));
    slot->start_x = sx + (ex >= sx ? 0.5 : -0.5);
    slot->start_y = sy + 0.65;
    slot->end_x = ex;
    slot->end_y = ey + 0.25;
    slot->peak_h = 2.0 + 0.25 * (std::abs(ex - sx) < 6.0 ? std::abs(ex - sx) : 6.0);
    slot->started_ms = now;
    slot->launch_ms = now + 730;
    slot->land_ms = now + 1320;
    return true;
}

void LivelyScareNearby(void* scene, void* room, long long exclude_id, double lx, double ly) {
    void* const* items = nullptr;
    int count = 0;
    if (!scene || !ComponentList(scene, kHouseCatComponentType, &items, &count)) return;
    for (int i = 0; i < count; ++i) {
        char* cat = static_cast<char*>(items[i]);
        long long cid = 0;
        void* croom = nullptr;
        double cx = 0, cy = 0;
        if (!LivelyCatEligible(cat, &cid, &croom, false) || cid == exclude_id || croom != room ||
            !LivelyCatPos(cat, &cx, &cy)) {
            continue;
        }
        const double dist = std::hypot(cx - lx, cy - ly);
        if (dist <= 4.5) {
            LivelySetStanding(cat);
            LivelySetFacing(cat, lx >= cx ? 1 : -1);
            LivelyPlay(cat, (LivelyRoll(2) == 0) ? "REATscareJump" : "REATscareBolt", "scaredIdle");
            if (dist <= 3.0) {
                LivelyNudgeBond(cid, exclude_id, -1.5f);
            }
        }
    }
}

void LivelyAdvanceActive(ULONGLONG now) {
    HouseLivelyState& s = g_house_lively;
    void* scene = s.scene;

    for (auto& c : s.chases) {
        if (!c.active) continue;
        char* ca = LivelyFindCatById(scene, c.chaser_id);
        char* cb = c.zoomies ? nullptr : LivelyFindCatById(scene, c.prey_id);
        if (!ca || (!c.zoomies && !cb) || HouseCatIsHeld(ca) || ca[kHouseCatFlungOffset] ||
            (!c.zoomies && (HouseCatIsHeld(cb) || cb[kHouseCatFlungOffset]))) {
            LivelyReleaseChase(c, scene);
            continue;
        }
        double xa = 0, ya = 0, xb = 0, yb = 0;
        if (!LivelyCatPos(ca, &xa, &ya)) { LivelyReleaseChase(c, scene); continue; }
        HouseRoom hr_val = {};
        if (!LivelyRoomOfGrid(c.room, hr_val)) { LivelyReleaseChase(c, scene); continue; }
        HouseRoom* hr = &hr_val;

        if (c.phase == 0) {
            const bool kickoff_done = (now - c.started_ms >= 650 && !LivelyAnimatorBusy(ca) && !LivelyAnimatorBusy(cb)) ||
                                      (now - c.started_ms >= 1350);
            if (!kickoff_done) continue;
            c.phase = 1;
            c.phase1_ms = now;
            c.repath_ms = now;
            c.alias_a_set = LivelySetWalkAlias(ca, "REATrunChase", c.saved_walk_a, sizeof(c.saved_walk_a));
            c.alias_b_set = LivelySetWalkAlias(cb, "REATrunFlee", c.saved_walk_b, sizeof(c.saved_walk_b));
        }
        if (now >= c.expires_ms) {
            LivelyReleaseChase(c, scene);
            LivelyPlay(ca, "REATchasePant", "standingIdle");
            if (cb) LivelyPlay(cb, "REATchasePant", "standingIdle");
            continue;
        }

        if (c.zoomies) {
            int st_a = 0;
            ReadAt(ca, kHouseCatStateOffset, &st_a);
            const bool near_goal = std::abs(xa - (hr->x + c.tx + 0.5)) < 1.65;
            if (near_goal) c.dir_flip = -c.dir_flip;
            if (near_goal || st_a != 7 || now >= c.repath_ms) {
                const int target_col = c.dir_flip > 0 ? (hr->width - 3) : 2;
                LivelyCommandWalk(ca, *hr, target_col, 2.85, &c.tx, &c.ty);
                c.repath_ms = now + 700;
            }
            continue;
        }

        if (!LivelyCatPos(cb, &xb, &yb)) { LivelyReleaseChase(c, scene); continue; }
        const double dist = std::hypot(xa - xb, ya - yb);
        if (now - c.phase1_ms > 850 && dist < 1.75) {
            const bool tackle = LivelyRoll(2) == 0;
            const long long id_a = c.chaser_id, id_b = c.prey_id;
            LivelyReleaseChase(c, scene);
            LivelyRunPair(ca, cb, id_a, id_b,
                          tackle ? "REATtackleA" : "REATwrestleA",
                          tackle ? "REATtackleB" : "REATwrestleB",
                          false, 2.0f);
            continue;
        }
        int st_a = 0, st_b = 0;
        ReadAt(ca, kHouseCatStateOffset, &st_a);
        ReadAt(cb, kHouseCatStateOffset, &st_b);
        const bool prey_near_goal = std::abs(xb - (hr->x + c.tx + 0.5)) < 1.65;
        if (prey_near_goal) c.dir_flip = -c.dir_flip;
        if (now >= c.repath_ms || st_a != 7 || st_b != 7 || prey_near_goal) {
            if (!prey_near_goal && (xb < hr->x + 2.2)) c.dir_flip = 1;
            else if (!prey_near_goal && (xb > hr->x + hr->width - 2.2)) c.dir_flip = -1;
            const int flee_col = c.dir_flip > 0 ? (hr->width - 2) : 2;
            LivelyCommandWalk(cb, *hr, flee_col, 2.35, &c.tx, &c.ty);

            const int raw_cx = static_cast<int>(std::floor(xb - hr->x + 0.5));
            LivelyCommandWalk(ca, *hr, raw_cx, 2.75, nullptr, nullptr);
            c.repath_ms = now + 280;
        }
    }

    for (auto& t : s.throws) {
        if (!t.active) continue;
        if (!t.launched) {
            if (now < t.launch_ms) continue;
            t.launched = true;
            if (t.world && SwfUiEngineReady() && g_setting_swf_ui &&
                LivelyProbeClip("Furniture", s.furn_probed, s.furn_ok)) {
                void* ent = g_swf.new_entity(t.world);
                void* ren = ent ? g_swf.add_renderer(t.world, ent, "Furniture") : nullptr;
                if (ren) {
                    g_swf.set_layer(ren, t.layer);
                    LivelyPlaceSwf(ren, t.start_x, t.start_y, t.base_sx, t.base_sy, 0.0);
                    unsigned char* clip = nullptr;
                    if (ReadAt(ren, kSwfRendererClip, &clip) && clip && g_swf.goto_frame) {
                        g_swf.goto_frame(clip, t.furn_frame);
                        if (IsWritableAddress(clip + kSwfDoPlayFlags, 1)) {
                            clip[kSwfDoPlayFlags] &= ~0x02;
                        }
                        t.frame_applied = true;
                    }
                    t.renderer = ren;
                }
            }
        }
        if (t.renderer && !t.frame_applied && SwfRendererLive(t.renderer, t.world)) {
            unsigned char* clip = nullptr;
            if (ReadAt(t.renderer, kSwfRendererClip, &clip) && clip && g_swf.goto_frame) {
                g_swf.goto_frame(clip, t.furn_frame);
                if (IsWritableAddress(clip + kSwfDoPlayFlags, 1)) {
                    clip[kSwfDoPlayFlags] &= ~0x02;
                }
                t.frame_applied = true;
            }
        }
        if (now >= t.land_ms) {
            LivelyDestroySwf(t.world, t.renderer);
            char* thrower = LivelyFindCatById(scene, t.thrower_id);
            if (thrower) {
                LivelySpawnFx(thrower, "DustPoofSmall", s.dust_probed, s.dust_ok, t.end_x, t.end_y, 600, 1.15);
            }
            LivelyScareNearby(scene, t.room, t.thrower_id, t.end_x, t.end_y);
            t = {};
            continue;
        }
        const double u = static_cast<double>(now - t.launch_ms) / static_cast<double>(t.land_ms - t.launch_ms);
        const double px = t.start_x + (t.end_x - t.start_x) * u;
        const double py = t.start_y + (t.end_y - t.start_y) * u + 4.0 * t.peak_h * u * (1.0 - u);
        if (t.renderer && SwfRendererLive(t.renderer, t.world)) {
            LivelyPlaceSwf(t.renderer, px, py, t.base_sx, t.base_sy, t.spin_dir * u * 540.0);
        }
    }

    for (auto& f : s.fx) {
        if (!f.active) continue;
        if (now >= f.expires_ms || !SwfRendererLive(f.renderer, f.world)) {
            LivelyDestroySwf(f.world, f.renderer);
            f = {};
        }
    }
}

void LivelyCleanupAll() {
    HouseLivelyState& s = g_house_lively;
    for (auto& c : s.chases) LivelyReleaseChase(c, s.scene);
    for (auto& t : s.throws) {
        if (t.active) LivelyDestroySwf(t.world, t.renderer);
        t = {};
    }
    for (auto& f : s.fx) {
        if (f.active) LivelyDestroySwf(f.world, f.renderer);
        f = {};
    }
}

struct LivelyCandidate {
    char* cat;
    long long id;
    void* room;
    double x, y;
};

int LivelyGatherIdle(void* scene, LivelyCandidate* out, int cap, bool allow_sit = false) {
    void* const* items = nullptr;
    int count = 0;
    if (!scene || !ComponentList(scene, kHouseCatComponentType, &items, &count)) return 0;
    int n = 0;
    for (int i = 0; i < count && n < cap; ++i) {
        char* cat = static_cast<char*>(items[i]);
        long long id = 0;
        void* room = nullptr;
        double x = 0, y = 0;
        if (LivelyCatEligible(cat, &id, &room, true, allow_sit) && LivelyCatPos(cat, &x, &y)) {
            out[n++] = {cat, id, room, x, y};
        }
    }
    return n;
}

bool LivelyPickPair(const LivelyCandidate* list, int n, bool require_close, bool prefer_clique,
                    bool prefer_rival, int* out_a, int* out_b) {
    int best_a = -1, best_b = -1, best_score = -9999;
    int seen_best = 0;
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            if (list[i].room != list[j].room) continue;
            const double dist = std::hypot(list[i].x - list[j].x, list[i].y - list[j].y);
            if (dist > 8.5) continue;
            const bool close = LivelyAreClose(list[i].id, list[j].id);
            const bool rival = LivelyAreRivals(list[i].id, list[j].id);
            const bool clique = LivelySameClique(list[i].id, list[j].id);
            if (require_close && !close && !clique) continue;
            int score = 0;
            if (close) score += require_close ? 40 : 12;
            if (prefer_clique && clique) score += 25;
            if (prefer_rival && rival) score += 35;
            if (dist <= 3.5) score += 10;
            if (score > best_score) {
                best_score = score;
                best_a = i; best_b = j;
                seen_best = 1;
            } else if (score == best_score && LivelyRoll(static_cast<unsigned int>(++seen_best)) == 0) {
                best_a = i; best_b = j;
            }
        }
    }
    if (best_a < 0) return false;
    *out_a = best_a;
    *out_b = best_b;
    return true;
}

bool LivelyTriggerAction(int kind, bool manual) {
    HouseLivelyState& s = g_house_lively;
    if (!s.scene) return false;
    static LivelyCandidate list[128];
    const bool needs_pair = (kind == kLivelyKiss || kind == kLivelyCuddle || kind == kLivelyGossip ||
                             kind == kLivelyWrestle || kind == kLivelyAmbush || kind == kLivelyChase);
    int n = LivelyGatherIdle(s.scene, list, 128, false);
    if (manual && n < (needs_pair ? 2 : 1)) {
        n = LivelyGatherIdle(s.scene, list, 128, true);
    }
    if (n <= 0) return false;

    if (kind == kLivelyKiss) {
        int a = -1, b = -1;
        if (!LivelyPickPair(list, n, !manual, false, false, &a, &b) &&
            !LivelyPickPair(list, n, false, false, false, &a, &b)) {
            return false;
        }
        const bool smooch = LivelyRoll(2) == 0;
        return LivelyRunPair(list[a].cat, list[b].cat, list[a].id, list[b].id,
                             smooch ? "REATsmoochA" : "REATkissA",
                             smooch ? "REATsmoochB" : "REATkissB",
                             true, 2.0f);
    }
    if (kind == kLivelyCuddle) {
        int a = -1, b = -1;
        if (!LivelyPickPair(list, n, !manual, true, false, &a, &b) &&
            !LivelyPickPair(list, n, false, false, false, &a, &b)) {
            return false;
        }
        const bool bonk = LivelyRoll(2) == 0;
        return LivelyRunPair(list[a].cat, list[b].cat, list[a].id, list[b].id,
                             bonk ? "REATbonkA" : "REATcuddleA",
                             bonk ? "REATbonkB" : "REATcuddleB",
                             true, 1.8f);
    }
    if (kind == kLivelyGossip) {
        int a = -1, b = -1;
        if (!LivelyPickPair(list, n, false, true, false, &a, &b)) return false;
        return LivelyRunPair(list[a].cat, list[b].cat, list[a].id, list[b].id,
                             "REATgossipA", "REATgossipB", false, 1.5f);
    }
    if (kind == kLivelyWrestle) {
        int a = -1, b = -1;
        if (!LivelyPickPair(list, n, false, false, false, &a, &b)) return false;
        const int pick = static_cast<int>(LivelyRoll(3));
        const char* ca = pick == 0 ? "REATwrestleA" : (pick == 1 ? "REATtackleA" : "REATsquabA");
        const char* cb = pick == 0 ? "REATwrestleB" : (pick == 1 ? "REATtackleB" : "REATsquabB");
        return LivelyRunPair(list[a].cat, list[b].cat, list[a].id, list[b].id, ca, cb, false,
                             pick == 2 ? -1.0f : 1.5f);
    }
    if (kind == kLivelyAmbush) {
        int a = -1, b = -1;
        if (!LivelyPickPair(list, n, false, false, true, &a, &b)) return false;
        return LivelyRunPair(list[a].cat, list[b].cat, list[a].id, list[b].id,
                             "REATambushA", "REATambushB", false, 0.8f);
    }
    if (kind == kLivelyChase) {
        int a = -1, b = -1;
        if (!LivelyPickPair(list, n, false, false, false, &a, &b)) return false;
        return LivelyStartChase(list[a].cat, list[b].cat, list[a].id, list[b].id, list[a].room, false);
    }
    if (kind == kLivelyThrow) {
        const int idx = static_cast<int>(LivelyRoll(static_cast<unsigned int>(n)));
        return LivelyStartThrow(list[idx].cat, list[idx].id, list[idx].room);
    }
    if (kind == kLivelyZoomies) {
        const int idx = static_cast<int>(LivelyRoll(static_cast<unsigned int>(n)));
        return LivelyStartChase(list[idx].cat, nullptr, list[idx].id, 0, list[idx].room, true);
    }
    if (kind == kLivelyQuirk) {
        const int idx = static_cast<int>(LivelyRoll(static_cast<unsigned int>(n)));
        const char* clips[3] = {"REATdramFlop", "REATgreebles", "REATcrabHop"};
        return LivelyPlay(list[idx].cat, clips[LivelyRoll(3)]);
    }
    return false;
}

bool HouseLivelyTriggerFromPanel(int kind) {
    return LivelyTriggerAction(kind, true);
}

void HouseLivelyUpdate(void* house) {
    HouseLivelyState& s = g_house_lively;
    if (!house) return;
    void* entity = nullptr;
    void* scene = nullptr;
    if (!ReadAt(house, 0x18, &entity) || !entity || !ReadAt(entity, 0x08, &scene) || !scene) {
        return;
    }
    if (s.house != house) {
        LivelyCleanupAll();
        s.house = house;
        s.scene = scene;
        s.next_auto_ms = GetTickCount64() + 4000;
    } else {
        s.scene = scene;
    }
    const ULONGLONG now = GetTickCount64();
    LivelyAdvanceActive(now);
    if (!s.on || !g_setting_house_lively || s.paused || now < s.next_auto_ms) return;
    const unsigned int base_ms = static_cast<unsigned int>(s.every_sec) * 1000u;
    s.next_auto_ms = now + base_ms + LivelyRoll(base_ms / 2 + 1);

    const int roll = static_cast<int>(LivelyRoll(100));
    int pick = kLivelyQuirk;
    if (roll < 18) pick = kLivelyKiss;
    else if (roll < 33) pick = kLivelyCuddle;
    else if (roll < 46) pick = kLivelyWrestle;
    else if (roll < 60) pick = kLivelyChase;
    else if (roll < 72) pick = kLivelyThrow;
    else if (roll < 82) pick = kLivelyGossip;
    else if (roll < 90) pick = kLivelyAmbush;
    else if (roll < 95) pick = kLivelyZoomies;
    else pick = kLivelyQuirk;

    if (!LivelyTriggerAction(pick, false)) {
        LivelyTriggerAction((LivelyRoll(3) == 0) ? kLivelyZoomies : kLivelyQuirk, false);
    }
}
