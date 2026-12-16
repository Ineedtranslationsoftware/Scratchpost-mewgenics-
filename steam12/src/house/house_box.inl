#include "house_box_brain.h"

constexpr ULONGLONG kBoxFirstMs = 45000;
constexpr ULONGLONG kBoxEveryMs = 90000;
constexpr ULONGLONG kBoxLongestMs = 240000;
constexpr int kBoxFurnitureFrame = 540;
constexpr double kBoxCellPx = 30.0;
constexpr double kBoxSwatHit = 0.22;
constexpr double kBoxWalkSpeed = 1.6;
constexpr double kBoxScrapScale = 0.027;

struct HouseBoxCat {
    long long id;
    house_box::Player player;
    double saved_speed;
    ULONGLONG walk_ms, hurt_ms;
};
struct HouseBox {
    void* house;
    void* scene;
    bool on;
    house_box::Box box;
    HouseRoom room;
    void* world;
    void* renderer;
    void* scraps[house_box::kScraps];
    int layer;
    const char* draw_error;
    bool drawn;
    bool scrap_ready[house_box::kScraps];
    float scrap_matrix[house_box::kScraps][6];
    HouseBoxCat cats[house_box::kMaxPlayers];
    ULONGLONG next_ms, tick_ms, start_ms, join_ms, sound_ms;
    bool probed[2], has_clip[2];
};
HouseBox g_house_box = {};

bool HouseBoxCatBusy(long long id) {
    for (const auto& c : g_house_box.cats) {
        if (id > 0 && c.id == id) return true;
    }
    return false;
}

void HouseBoxSound(const char* group) {
    void* component = SwfScreenRenderer(kSwfScreenHouse);
    void* entity = nullptr;
    GameString name = {};
    if (g_setting_sounds && g_character_play_sound && component && ReadAt(component, 0x18, &entity) && entity &&
        InitGameString(&name, group)) {
        g_character_play_sound(component, &name);
    }
}

void HouseBoxCatStop(HouseBoxCat& c, char* cat) {
    if (c.saved_speed > 0.05 && IsWritableAddress(cat + kHouseCatWalkSpeedOffset, sizeof(double))) {
        *reinterpret_cast<double*>(cat + kHouseCatWalkSpeedOffset) = c.saved_speed;
    }
    c.saved_speed = 0.0;
    int state = 0;
    if (ReadAt(cat, kHouseCatStateOffset, &state) && state == 7) LivelySetStanding(cat);
}

void HouseBoxCatRelease(HouseBoxCat& c, char* cat) {
    if (cat) {
        if (HouseCatIsHeld(cat) || cat[kHouseCatFlungOffset]) {
            if (c.saved_speed > 0.05 && IsWritableAddress(cat + kHouseCatWalkSpeedOffset, sizeof(double))) {
                *reinterpret_cast<double*>(cat + kHouseCatWalkSpeedOffset) = c.saved_speed;
            }
        } else {
            HouseBoxCatStop(c, cat);
        }
    }
    c = {};
}

void HouseBoxCleanup() {
    HouseBox& s = g_house_box;
    for (auto& c : s.cats) {
        if (c.id) HouseBoxCatRelease(c, LivelyFindCatById(s.scene, c.id));
    }
    LivelyDestroySwf(s.world, s.renderer);
    for (auto& r : s.scraps) {
        LivelyDestroySwf(s.world, r);
        r = nullptr;
    }
    s.renderer = s.world = nullptr;
    s.on = false;
}

unsigned char* HouseBoxInside(void* renderer, int frame, bool set_frame) {
    unsigned char* clip = nullptr;
    if (!ReadAt(renderer, kSwfRendererClip, &clip) || !clip || !IsWritableAddress(clip + kSwfDoPlayFlags, 1)) {
        return nullptr;
    }
    if (set_frame) {
        if (!g_swf.goto_frame) return nullptr;
        g_swf.goto_frame(clip, frame);
        clip[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
    }
    constexpr int depth = 1;
    if (!IsReadableAddress(clip, kSwfClipFrame + sizeof(int)) || ClipChildCount(clip) <= depth) return nullptr;
    unsigned char* const* inside = ClipChildren(clip);
    if (!inside || !IsReadableAddress(inside, (depth + 1) * sizeof(void*))) return nullptr;
    unsigned char* art = inside[depth];
    auto* r = static_cast<unsigned char*>(renderer);
    if (!art || !IsWritableAddress(art, kSwfDoColor + 8 * sizeof(float)) ||
        !IsWritableAddress(clip + kSwfDoFlags, 2) || !IsWritableAddress(r + kSwfRendererVisible, 1) ||
        !IsWritableAddress(r + kSwfRendererCull, 2)) return nullptr;
    r[kSwfRendererCull] = r[kSwfRendererSelfCull] = 0;
    clip[kSwfDoFlags] = static_cast<unsigned char>((clip[kSwfDoFlags] & ~0x03) | 0x60);
    art[kSwfDoFlags] = static_cast<unsigned char>((art[kSwfDoFlags] & ~0x03) | 0x60);
    r[kSwfRendererVisible] = 1;
    return art;
}

void HouseBoxPose(float* m, const float* local, double x, double y, double angle, double scale) {
    const double c = std::cos(angle) * scale, n = -std::sin(angle) * scale;
    m[0] = static_cast<float>(c * local[0] - n * local[2]);
    m[2] = static_cast<float>(n * local[0] + c * local[2]);
    m[3] = static_cast<float>(c * local[3] - n * local[1]);
    m[1] = static_cast<float>(n * local[3] + c * local[1]);
    m[4] = static_cast<float>(x * kBoxCellPx + c * local[4] - n * local[5]);
    m[5] = static_cast<float>(-y * kBoxCellPx + n * local[4] + c * local[5]);
}

void HouseBoxShow(HouseBox& s) {
    const house_box::Box& b = s.box;
    if (!b.burst) {
        s.draw_error = "house_box: renderer missing from scene";
        if (!s.renderer || !SwfRendererLive(s.renderer, s.world)) {
            s.drawn = false;
            return;
        }
        s.drawn = false;
        unsigned char* clip = nullptr;
        s.draw_error = "house_box: Furniture clip unavailable";
        int frame = -1;
        if (!ReadAt(s.renderer, kSwfRendererClip, &clip) || !clip || !ReadAt(clip, kSwfClipFrame, &frame)) return;
        unsigned char* inside = HouseBoxInside(s.renderer, kBoxFurnitureFrame, frame != kBoxFurnitureFrame);
        s.draw_error = "house_box: Furniture did not reach frame 540";
        if (!ReadAt(clip, kSwfClipFrame, &frame) || frame != kBoxFurnitureFrame) return;
        s.draw_error = "house_box: frame 540 missing writable art at depth 1";
        if (!inside) return;
        s.draw_error = nullptr;
        clip[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
        s.drawn = true;
        const double worn = b.health <= 0.0 ? 1.0 : 1.0 - b.health / b.full;
        const float local[6] = {static_cast<float>(0.873 * (1.0 + 0.04 * worn)),
                                static_cast<float>(1.0 - 0.10 * worn), 0.0f, static_cast<float>(0.14 * worn), 0.0f, 0.0f};
        HouseBoxPose(reinterpret_cast<float*>(inside + kSwfDoMatrix), local, b.x, b.y, b.angle, 2.0 * house_box::kHalf);
        return;
    }
    const double left = house_box::kScrapSeconds - b.since;
    const float alpha = left < 1.5 ? static_cast<float>(left > 0.0 ? left / 1.5 : 0.0) : 1.0f;
    for (int i = 0; i < house_box::kScraps; ++i) {
        if (!s.scraps[i] || !SwfRendererLive(s.scraps[i], s.world)) {
            if (s.scrap_ready[i]) s.scraps[i] = nullptr;
            continue;
        }
        const house_box::Scrap& p = b.scraps[i];
        if (unsigned char* inside = HouseBoxInside(s.scraps[i], p.piece, !s.scrap_ready[i])) {
            float* matrix = reinterpret_cast<float*>(inside + kSwfDoMatrix);
            if (!s.scrap_ready[i]) {
                MemoryCopyBytes(s.scrap_matrix[i], matrix, sizeof(s.scrap_matrix[i]));
                s.scrap_ready[i] = true;
            }
            HouseBoxPose(matrix, s.scrap_matrix[i], p.x, p.y + 0.08, p.angle * (3.141592653589793 / 180.0),
                         kBoxScrapScale * kBoxCellPx);
            float* color = reinterpret_cast<float*>(inside + kSwfDoColor);
            const bool pale = p.piece < 5;
            color[0] = pale ? 0.73f : 0.96f;
            color[1] = pale ? 0.68f : 0.95f;
            color[2] = pale ? 0.47f : 0.60f;
            color[3] = alpha;
            color[4] = color[5] = color[6] = 0.30f;
            color[7] = 0.0f;
        }
    }
}

void* HouseBoxRenderer(HouseBox& s, const char* symbol, int probe) {
    if (!s.world || !SwfUiEngineReady() || !g_setting_swf_ui || !LivelyProbeClip(symbol, s.probed[probe], s.has_clip[probe])) {
        return nullptr;
    }
    void* entity = g_swf.new_entity(s.world);
    void* renderer = entity ? g_swf.add_renderer(s.world, entity, symbol) : nullptr;
    if (renderer) g_swf.set_layer(renderer, s.layer);
    return renderer;
}

struct HouseBoxView {
    double left, right, bottom, top;

    bool Read() {
        auto& o = g_overview;
        AcquireSRWLockShared(&o.lock);
        const bool ok = o.cam_ok && o.cam_a != 0 && o.cam_d != 0;
        if (ok) {
            left = (o.range_l - o.cam_e) / o.cam_a;
            right = (o.range_r - o.cam_e) / o.cam_a;
            bottom = (o.range_b - o.cam_f) / o.cam_d;
            top = (o.range_t - o.cam_f) / o.cam_d;
        }
        ReleaseSRWLockShared(&o.lock);
        if (!ok) return false;
        if (left > right) std::swap(left, right);
        if (bottom > top) std::swap(bottom, top);
        return std::isfinite(left) && std::isfinite(right) && std::isfinite(bottom) && std::isfinite(top) &&
               right > left && top > bottom;
    }

    bool TestDrop(const HouseRoom& room, double& x, double& y) const {
        const double lo = (std::max)(room.x + 2.0, left + 1.0);
        const double hi = (std::min)(room.x + room.width - 2.0, right - 1.0);
        y = (std::min)(room.y + (std::min)(5.0, room.height - 1.2), top - 0.8);
        if (lo > hi || room.y + 1.0 < bottom || y < room.y + 1.8) return false;
        x = (std::max)(lo, (std::min)(hi, (left + right) * 0.5));
        return true;
    }
};

bool HouseBoxStart(bool test = false) {
    HouseBox& s = g_house_box;
    if (s.on || !s.scene) return false;
    static LivelyCandidate list[128];
    const int n = LivelyGatherIdle(s.scene, list, 128, true);
    if (n <= 0) return false;
    auto roll = [](int range) { return static_cast<int>(LivelyRoll(static_cast<unsigned int>(range))); };
    HouseRoom room = {};
    HouseBoxView view = {};
    if (test && !view.Read()) return false;
    double drop_x = 0, drop_y = 0;
    int eligible = 0;
    for (int i = 0; i < n; ++i) {
        HouseRoom candidate = {};
        if (LivelyRoomOfGrid(list[i].room, candidate) && candidate.width >= 7 && candidate.height >= 3 &&
            (!test || view.TestDrop(candidate, drop_x, drop_y))) {
            list[eligible++] = list[i];
        }
    }
    if (!eligible) return false;
    const LivelyCandidate& first = list[roll(eligible)];
    if (!LivelyRoomOfGrid(first.room, room)) return false;
    if (test && !view.TestDrop(room, drop_x, drop_y)) return false;
    void* cat_renderer = nullptr;
    if (!ReadAt(first.cat, 0x48, &cat_renderer) || !cat_renderer) return false;
    s.world = SwfRendererWorld(cat_renderer);
    s.layer = 16;
    ReadAt(cat_renderer, kSwfRendererLayer, &s.layer);
    s.layer = LivelySafeLayer(s.world, s.layer);
    s.renderer = HouseBoxRenderer(s, "Furniture", 0);
    if (!s.renderer) return false;
    s.room = room;
    const double high = room.height - 1.2 < 5.0 ? room.height - 1.2 : 5.0;
    if (!test) {
        drop_x = house_box::Between(roll, room.x + 2.0, room.x + room.width - 2.0);
        drop_y = room.y + high;
    }
    s.box = house_box::Drop(drop_x, drop_y,
                            room.x + 1.0, room.x + room.width - 1.0, room.y + 1.0, room.y + room.height - 0.2, roll);
    s.drawn = false;
    for (auto& ready : s.scrap_ready) ready = false;
    s.start_ms = GetTickCount64();
    s.join_ms = s.start_ms + 900;
    s.on = true;
    s.tick_ms = s.start_ms;
    Log(kOwner, "house_box: waiting for Furniture renderer");
    return true;
}

void HouseBoxJoin(HouseBox& s, ULONGLONG now) {
    if (now < s.join_ms || s.box.burst) return;
    s.join_ms = now + 1500 + LivelyRoll(2500);
    HouseBoxCat* slot = nullptr;
    int playing = 0;
    for (auto& c : s.cats) {
        playing += c.id ? 1 : 0;
        slot = c.id ? slot : &c;
    }
    const int enough = 2 + static_cast<int>(LivelyRoll(house_box::kMaxPlayers - 1));
    if (!slot || playing >= enough) return;
    static LivelyCandidate list[128];
    const int n = LivelyGatherIdle(s.scene, list, 128, true);
    int seen = 0;
    const LivelyCandidate* pick = nullptr;
    for (int i = 0; i < n; ++i) {
        if (list[i].room == s.room.grid && LivelyRoll(static_cast<unsigned int>(++seen)) == 0) pick = &list[i];
    }
    if (!pick) return;
    auto roll = [](int range) { return static_cast<int>(LivelyRoll(static_cast<unsigned int>(range))); };
    *slot = {};
    slot->id = pick->id;
    slot->player = house_box::Joins(pick->x, pick->y, roll);
}

void HouseBoxCatStep(HouseBox& s, HouseBoxCat& c, double dt, ULONGLONG now) {
    using namespace house_box;
    char* cat = LivelyFindCatById(s.scene, c.id);
    void* grid = nullptr;
    int state = 0;
    Player& p = c.player;
    if (!cat || HouseCatIsHeld(cat) || cat[kHouseCatHeldOffset] || cat[kHouseCatFlungOffset] ||
        !ReadAt(cat, kHouseCatHolderOffset, &grid) || grid != s.room.grid ||
        !ReadAt(cat, kHouseCatStateOffset, &state) || !LivelyCatPos(cat, &p.x, &p.y)) {
        HouseBoxCatRelease(c, cat);
        return;
    }
    auto roll = [](int range) { return static_cast<int>(LivelyRoll(static_cast<unsigned int>(range))); };
    Box& b = s.box;
    const double dx = b.x - p.x;
    if (!b.burst && p.stage != Swat && now >= c.hurt_ms && std::hypot(b.vx, b.vy) > 6.0 && std::abs(dx) < 0.9 &&
        b.y > p.y - 0.2 && b.y < p.y + 1.5) {
        c.hurt_ms = now + 2500;
        HouseBoxCatStop(c, cat);
        LivelySetStanding(cat);
        LivelySetFacing(cat, dx > 0.0 ? 1 : -1);
        LivelyPlay(cat, "REATscareJump", "hit");
        Enter(p, Watch, 1.3);
        return;
    }
    const Stage was = p.stage;
    const bool struck = p.struck;
    const bool changed = StepPlayer(p, b, dt, kBoxSwatHit, roll);
    if (p.struck && !struck && InReach(b, p.x, p.y)) HouseBoxSound("Cat_Impact_Furniture_Soft");
    if (changed && was == Come) HouseBoxCatStop(c, cat);
    switch (p.stage) {
    case Notice:
        break;
    case Come:
        if (changed) {
            LivelySetStanding(cat);
            if (c.saved_speed <= 0.0) ReadAt(cat, kHouseCatWalkSpeedOffset, &c.saved_speed);
            c.walk_ms = 0;
        }
        if (now >= c.walk_ms && !LivelyAnimatorBusy(cat)) {
            c.walk_ms = now + 450;
            double to = b.x + (p.x >= b.x ? 1.1 : -1.1);
            if (to < s.room.x + 1.2 || to > s.room.x + s.room.width - 1.2) to = b.x + (p.x >= b.x ? -1.1 : 1.1);
            LivelyCommandWalk(cat, s.room, static_cast<int>(std::floor(to - s.room.x)), kBoxWalkSpeed, nullptr, nullptr);
        }
        break;
    case Ready:
    case Watch:
        if (state == 2 || state == 7) LivelySetStanding(cat);
        if (std::abs(dx) > 0.25) LivelySetFacing(cat, dx > 0.0 ? 1 : -1);
        break;
    case Swat:
        if (changed) {
            LivelySetStanding(cat);
            LivelySetFacing(cat, dx > 0.0 ? 1 : -1);
            LivelyPlay(cat, "swat");
        }
        break;
    case Done:
        if (b.burst && roll(100) < 40) LivelyPlay(cat, "playfulRoll");
        HouseBoxCatRelease(c, cat);
        break;
    }
}

void HouseBoxUpdate(void* house) {
    HouseBox& s = g_house_box;
    void* entity = nullptr;
    void* scene = nullptr;
    if (!house || !ReadAt(house, 0x18, &entity) || !entity || !ReadAt(entity, 0x08, &scene) || !scene) return;
    const ULONGLONG now = GetTickCount64();
    if (s.house != house || s.scene != scene || now - s.tick_ms > 2000) {
        if (s.house == house && s.scene == scene) {
            HouseBoxCleanup();
        } else {
            s.on = false;
            s.renderer = s.world = nullptr;
            for (auto& r : s.scraps) r = nullptr;
            for (auto& c : s.cats) c = {};
        }
        s.house = house;
        s.scene = scene;
        s.next_ms = now + kBoxFirstMs;
        s.tick_ms = now;
        return;
    }
    const double dt = now - s.tick_ms < 50 ? static_cast<double>(now - s.tick_ms) / 1000.0 : 0.05;
    s.tick_ms = now;
    if (!HouseLivelyWanted() || g_house_lively.paused) {
        if (s.on) HouseBoxCleanup();
        return;
    }
    if (!s.on) {
        if (now >= s.next_ms && HouseScreenUp() && !HouseBoxStart()) s.next_ms = now + 8000;
        return;
    }
    auto roll = [](int range) { return static_cast<int>(LivelyRoll(static_cast<unsigned int>(range))); };
    if (!s.box.burst) {
        const bool ready = s.drawn;
        HouseBoxShow(s);
        if (!s.drawn) {
            if (!ready && now - s.start_ms < 2000) return;
            Log(kOwner, s.draw_error);
            HouseBoxCleanup();
            s.next_ms = now + 8000;
            return;
        }
        if (!ready) {
            s.start_ms = now;
            s.join_ms = now + 900;
            char msg[180];
            wsprintfA(msg, "house_box: Furniture frame 540 ready, layer %d, position (%d, %d), room %dx%d",
                      s.layer, (int)s.box.x, (int)s.box.y, s.room.width, s.room.height);
            Log(kOwner, msg);
            HouseBoxView view = {};
            if (view.Read()) {
                wsprintfA(msg, "house_box: view x=%d..%d y=%d..%d, active=%d, cameras=%d",
                          (int)view.left, (int)view.right, (int)view.bottom, (int)view.top,
                          (int)ComponentActive(s.renderer), (int)(SwfLayerCameras(s.world, s.layer) != 0));
                Log(kOwner, msg);
            }
        }
    }
    const bool was_whole = !s.box.burst;
    if (was_whole && now - s.start_ms > kBoxLongestMs) s.box.health = 0.0;
    HouseBoxJoin(s, now);
    for (auto& c : s.cats) {
        if (c.id) HouseBoxCatStep(s, c, dt, now);
    }
    house_box::StepBox(s.box, dt, roll);
    if (was_whole && s.box.burst) {
        LivelyDestroySwf(s.world, s.renderer);
        s.renderer = nullptr;
        for (auto& r : s.scraps) r = HouseBoxRenderer(s, "Gibs_Box", 1);
        HouseBoxSound("Cat_Impact_Floor_Hard");
        HouseBoxSound("Paper_Appear");
        LivelyScareNearby(s.scene, s.room.grid, 0, s.box.x, s.box.y);
    } else if (s.box.knock > 3.5 && now >= s.sound_ms) {
        s.sound_ms = now + 140;
        HouseBoxSound(s.box.knock > 9.0 ? "Cat_Impact_Furniture_Hard" : "Cat_Impact_Furniture_Soft");
    }
    if (s.box.burst) HouseBoxShow(s);
    if (s.box.burst && s.box.since >= house_box::kScrapSeconds) {
        HouseBoxCleanup();
        s.next_ms = now + kBoxEveryMs + LivelyRoll(static_cast<unsigned int>(kBoxEveryMs));
    }
}

bool HouseBoxTest() {
    if (!HouseScreenUp() || !HouseLivelyWanted() || g_house_lively.paused) return false;
    HouseBoxCleanup();
    return HouseBoxStart(true);
}
