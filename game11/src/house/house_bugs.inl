#include "house_bugs_brain.h"

constexpr ULONGLONG kBugFirstMs = 12000;
constexpr ULONGLONG kBugEveryMs = 25000;
constexpr double kBugScale = 1.5;
constexpr double kBugSneakSpeed = 1.1;
constexpr int kRoachSplatFrame = 5;

struct HouseBugCat {
    long long id;
    char* cat;
    house_bugs::Hunter hunter;
    bool alias_set, falling;
    char saved_walk[32];
    double saved_speed;
    ULONGLONG walk_ms;
};
struct HouseBugs {
    void* house;
    void* scene;
    bool on;
    house_bugs::Bug bug;
    HouseRoom room;
    void* world;
    void* renderer;
    double scale_x, scale_y;
    int frame;
    int splat;
    HouseBugCat cats[house_bugs::kMaxHunters];
    ULONGLONG next_ms, tick_ms;
    bool probed[2], has_clip[2];
};
HouseBugs g_house_bugs = {};

bool HouseBugCatBusy(long long id) {
    for (const auto& c : g_house_bugs.cats) {
        if (id > 0 && c.id == id) return true;
    }
    return false;
}

bool HouseBugCatInAir(const void* house_cat) {
    for (const auto& c : g_house_bugs.cats) {
        if (c.id && c.cat == house_cat && c.hunter.stage == house_bugs::Jump) return true;
    }
    return false;
}

void HouseBugCatStopSneak(HouseBugCat& c, char* cat) {
    if (c.alias_set) {
        LivelyRestoreWalkAlias(cat, c.saved_walk);
        c.alias_set = false;
    }
    if (c.saved_speed > 0.05 && IsWritableAddress(cat + kHouseCatWalkSpeedOffset, sizeof(double))) {
        *reinterpret_cast<double*>(cat + kHouseCatWalkSpeedOffset) = c.saved_speed;
    }
    c.saved_speed = 0.0;
    int state = 0;
    if (ReadAt(cat, kHouseCatStateOffset, &state) && state == 7) LivelySetStanding(cat);
}

void HouseBugCatLanded(char* cat) {
    LivelySetStanding(cat);
    char* body = nullptr;
    if (ReadAt(cat, kHouseCatBodyOffset, &body) && body &&
        IsWritableAddress(body + kBodySpeedXOffset, kBodyOnGroundOffset - kBodySpeedXOffset + 1)) {
        *reinterpret_cast<double*>(body + kBodySpeedXOffset) = 0.0;
        *reinterpret_cast<double*>(body + kBodySpeedYOffset) = 0.0;
        body[kBodyOnGroundOffset] = 1;
    }
}

bool HouseBugCatPlace(char* cat, double x, double y) {
    char* tr = nullptr;
    if (!ReadAt(cat, 0x40, &tr) || !tr || !IsWritableAddress(tr, 0xC9)) return false;
    *reinterpret_cast<double*>(tr + 0x80) = x;
    *reinterpret_cast<double*>(tr + 0x88) = y;
    tr[0xC8] = 1;
    return true;
}

void HouseBugCatRelease(HouseBugCat& c, char* cat) {
    if (cat) {
        const bool taken = HouseCatIsHeld(cat) || cat[kHouseCatFlungOffset];
        if (c.hunter.stage == house_bugs::Jump && !taken && HouseBugCatPlace(cat, c.hunter.x1, c.hunter.y1)) {
            HouseBugCatLanded(cat);
        }
        if (c.alias_set) LivelyRestoreWalkAlias(cat, c.saved_walk);
        c.alias_set = false;
        if (!taken && c.hunter.stage == house_bugs::Sneak) HouseBugCatStopSneak(c, cat);
        else if (c.saved_speed > 0.05 && IsWritableAddress(cat + kHouseCatWalkSpeedOffset, sizeof(double))) {
            *reinterpret_cast<double*>(cat + kHouseCatWalkSpeedOffset) = c.saved_speed;
        }
    }
    c = {};
}

void HouseBugsCleanup() {
    HouseBugs& s = g_house_bugs;
    for (auto& c : s.cats) {
        if (c.id) HouseBugCatRelease(c, LivelyFindCatById(s.scene, c.id));
    }
    LivelyDestroySwf(s.world, s.renderer);
    s.renderer = s.world = nullptr;
    s.on = false;
}

bool HouseBugTile(const HouseRoom& room, double x, int radius, double* out_x, double* out_y) {
    const int col = static_cast<int>(std::floor(x - room.x));
    int nx = 0, ny = 0;
    if (!RoomFindTile(room, col, radius, &nx, &ny)) return false;
    *out_x = nx == col ? x : room.x + nx + 0.5;
    *out_y = room.y + ny;
    return true;
}

int HouseBugPoop(void* house, const void* grid) {
    void* const* pieces = nullptr;
    int count = 0, found = 0;
    if (!HouseRoomComponents(house, kFurniturePieceType, &pieces, &count)) return 0;
    for (int i = 0; i < count; ++i) {
        void* at = nullptr;
        if (HouseLawFurnitureMatches(static_cast<const char*>(pieces[i]), "poop", &at) && at == grid) ++found;
    }
    return found;
}

void HouseBugShow(HouseBugs& s) {
    if (!s.renderer || !SwfRendererLive(s.renderer, s.world)) {
        s.renderer = nullptr;
        return;
    }
    const house_bugs::Bug& b = s.bug;
    const double wiggle = b.kind == house_bugs::Roach && b.mood == house_bugs::Moving ? 7.0 * std::sin(b.age * 38.0) : 0.0;
    LivelyPlaceSwf(s.renderer, house_bugs::BuzzX(b), house_bugs::BuzzY(b) + 0.05, b.dir * s.scale_x, s.scale_y, wiggle);
    const int frame = b.mood == house_bugs::Squashed ? kRoachSplatFrame : 0;
    unsigned char* clip = nullptr;
    if (b.kind != house_bugs::Roach || frame == s.frame || !g_swf.goto_frame ||
        !ReadAt(s.renderer, kSwfRendererClip, &clip) || !clip || !IsWritableAddress(clip + kSwfDoPlayFlags, 1)) {
        return;
    }
    g_swf.goto_frame(clip, frame);
    clip[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
    s.frame = frame;
    if (frame == kRoachSplatFrame) {
        unsigned char* const* inside = ClipChildren(clip);
        if (ClipChildCount(clip) > 0 && inside && IsReadableAddress(inside, sizeof(void*)) && inside[0] &&
            IsWritableAddress(inside[0] + kSwfDoPlayFlags, 1)) {
            g_swf.goto_frame(inside[0], s.splat);
            inside[0][kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
        }
    }
}

bool HouseBugsStart(void* house, int kind) {
    HouseBugs& s = g_house_bugs;
    if (s.on || !s.scene) return false;
    static LivelyCandidate list[128];
    const int n = LivelyGatherIdle(s.scene, list, 128, true);
    if (n <= 0) return false;
    auto roll = [](int range) { return static_cast<int>(LivelyRoll(static_cast<unsigned int>(range))); };
    int tickets = 0;
    void* grid = nullptr;
    bool dirty = false;
    for (int i = 0; i < n; ++i) {
        bool seen = false;
        int here = 0;
        for (int k = 0; k < n; ++k) {
            seen = seen || (k < i && list[k].room == list[i].room);
            here += list[k].room == list[i].room ? 1 : 0;
        }
        if (seen) continue;
        const bool poop = HouseBugPoop(house, list[i].room) > 0;
        const int weight = here + (poop ? 6 : 0);
        tickets += weight;
        if (roll(tickets) < weight) {
            grid = list[i].room;
            dirty = poop;
        }
    }
    HouseRoom room = {};
    if (!LivelyRoomOfGrid(grid, room) || room.width < 5) return false;
    const bool fly = kind < 0 ? roll(100) < (dirty ? 75 : 40) : kind == house_bugs::Fly;
    const double high = room.height - 1.0 < 4.2 ? room.height - 1.0 : 4.2;
    s.room = room;
    s.bug = house_bugs::Hatch(fly ? house_bugs::Fly : house_bugs::Roach, room.x + 1.2, room.x + room.width - 1.2,
                              room.y + 1.0, room.y + high, roll);
    int hunters = 0;
    char* model = nullptr;
    for (int left = n; left > 0 && hunters < house_bugs::kMaxHunters; --left) {
        const int pick = roll(left);
        const LivelyCandidate c = list[pick];
        list[pick] = list[left - 1];
        if (c.room != grid) continue;
        model = model ? model : c.cat;
        s.cats[hunters] = {};
        s.cats[hunters].id = c.id;
        s.cats[hunters++].hunter = house_bugs::Noticed(c.x, c.y, s.bug.x, roll);
    }
    s.on = hunters > 0;
    s.renderer = s.world = nullptr;
    s.frame = -1;
    s.splat = roll(5);
    const char* symbol = fly ? "Critter_Fly" : "Critter_Cockroach";
    void* cat_renderer = nullptr;
    int layer = 16;
    if (s.on && SwfUiEngineReady() && g_setting_swf_ui && LivelyProbeClip(symbol, s.probed[fly], s.has_clip[fly]) &&
        ReadAt(model, 0x48, &cat_renderer) && cat_renderer && (s.world = SwfRendererWorld(cat_renderer)) != nullptr) {
        ReadAt(cat_renderer, kSwfRendererLayer, &layer);
        LivelyCatScale(model, &s.scale_x, &s.scale_y);
        s.scale_x *= kBugScale;
        s.scale_y *= kBugScale;
        void* entity = g_swf.new_entity(s.world);
        s.renderer = entity ? g_swf.add_renderer(s.world, entity, symbol) : nullptr;
        if (s.renderer) {
            g_swf.set_layer(s.renderer, LivelySafeLayer(s.world, layer));
            HouseBugShow(s);
        }
    }
    return s.on;
}

void HouseBugCatStep(HouseBugs& s, HouseBugCat& c, double dt, ULONGLONG now) {
    using namespace house_bugs;
    char* cat = LivelyFindCatById(s.scene, c.id);
    void* grid = nullptr;
    Hunter& h = c.hunter;
    int state = 0;
    if (!cat || HouseCatIsHeld(cat) || cat[kHouseCatHeldOffset] || cat[kHouseCatFlungOffset] ||
        !ReadAt(cat, kHouseCatHolderOffset, &grid) || grid != s.room.grid || !ReadAt(cat, kHouseCatStateOffset, &state) ||
        (h.stage != Jump && !LivelyCatPos(cat, &h.x, &h.y))) {
        HouseBugCatRelease(c, cat);
        return;
    }
    c.cat = cat;
    bool clear = true;
    for (const auto& other : s.cats) clear = clear && !(other.id && other.hunter.stage == Jump);
    auto roll = [](int range) { return static_cast<int>(LivelyRoll(static_cast<unsigned int>(range))); };
    auto land = [&](double want, double* x, double* y) {
        return want >= s.bug.left && want <= s.bug.right && HouseBugTile(s.room, want, 1, x, y) && *y <= h.y + 2.6;
    };
    const Stage was = h.stage;
    const bool changed = StepHunter(h, s.bug, dt, clear && !LivelyAnimatorBusy(cat), roll, land);
    const double dx = BuzzX(s.bug) - h.x;

    if (changed && was == Sneak) HouseBugCatStopSneak(c, cat);
    if (changed && was == Jump) {
        HouseBugCatPlace(cat, h.x1, h.y1);
        h.x = h.x1;
        h.y = h.y1;
        HouseBugCatLanded(cat);
        LivelyPlay(cat, h.hit ? "eating" : roll(2) ? "cleanSelf" : "REATdramFlop", "cleanSelf");
    }
    switch (h.stage) {
    case Notice:
        break;
    case Stare:
    case Wiggle:
        if (state == 2 || state == 7) LivelySetStanding(cat);
        if (std::abs(dx) > 0.3) LivelySetFacing(cat, dx > 0.0 ? 1 : -1);
        if (changed && h.stage == Wiggle) {
            LivelySetStanding(cat);
            LivelyPlay(cat, "buttWiggle");
        }
        break;
    case Sneak:
        if (changed) {
            LivelySetStanding(cat);
            ReadAt(cat, kHouseCatWalkSpeedOffset, &c.saved_speed);
            c.alias_set = LivelySetWalkAlias(cat, "walkTimid", c.saved_walk, sizeof(c.saved_walk));
            c.walk_ms = 0;
        }
        if (now >= c.walk_ms) {
            c.walk_ms = now + 600;
            double to = s.bug.x + h.side * kSneakGap;
            if (to < s.bug.left || to > s.bug.right) to = s.bug.x - h.side * kSneakGap;
            LivelyCommandWalk(cat, s.room, static_cast<int>(std::floor(to - s.room.x)), kBugSneakSpeed, nullptr, nullptr);
        }
        break;
    case Jump: {
        if (changed) {
            LivelySetStanding(cat);
            LivelySetFacing(cat, h.x1 >= h.x0 ? 1 : -1);
            LivelyPlay(cat, "jumpUp", "swat");
            c.falling = false;
        }
        if (!c.falling && h.time >= h.flight * 0.5) {
            c.falling = true;
            LivelyPlay(cat, "jumpDown");
        }
        double x = 0.0, y = 0.0;
        Flight(h, &x, &y);
        if (!HouseBugCatPlace(cat, x, y)) HouseBugCatRelease(c, cat);
        break;
    }
    case After:
        break;
    case Done:
        HouseBugCatRelease(c, cat);
        break;
    }
}

void HouseBugsUpdate(void* house) {
    HouseBugs& s = g_house_bugs;
    void* entity = nullptr;
    void* scene = nullptr;
    if (!house || !ReadAt(house, 0x18, &entity) || !entity || !ReadAt(entity, 0x08, &scene) || !scene) return;
    const ULONGLONG now = GetTickCount64();
    if (s.house != house || s.scene != scene || now - s.tick_ms > 2000) {
        if (s.house == house && s.scene == scene) {
            HouseBugsCleanup();
        } else {
            s.on = false;
            s.renderer = s.world = nullptr;
            for (auto& c : s.cats) c = {};
        }
        s.house = house;
        s.scene = scene;
        s.next_ms = now + kBugFirstMs;
        s.tick_ms = now;
        return;
    }
    const double dt = now - s.tick_ms < 50 ? static_cast<double>(now - s.tick_ms) / 1000.0 : 0.05;
    s.tick_ms = now;
    if (!HouseLivelyWanted() || g_house_lively.paused) {
        if (s.on) HouseBugsCleanup();
        return;
    }
    if (!s.on) {
        if (now >= s.next_ms && HouseScreenUp()) {
            s.next_ms = now + (HouseBugsStart(house, -1) ? kBugEveryMs : 5000);
        }
        return;
    }
    auto roll = [](int range) { return static_cast<int>(LivelyRoll(static_cast<unsigned int>(range))); };
    auto spot = [&](double want, double* x) {
        double y = 0.0;
        return HouseBugTile(s.room, want, 0, x, &y) && y <= s.room.y + 1.01;
    };
    house_bugs::StepBug(s.bug, dt, roll, spot);
    bool left = s.bug.mood != house_bugs::Gone;
    for (auto& c : s.cats) {
        if (c.id) HouseBugCatStep(s, c, dt, now);
        left = left || c.id != 0;
    }
    if (s.bug.mood == house_bugs::Gone) {
        LivelyDestroySwf(s.world, s.renderer);
        s.renderer = nullptr;
    } else {
        HouseBugShow(s);
    }
    if (!left) {
        HouseBugsCleanup();
        s.next_ms = now + kBugEveryMs + LivelyRoll(static_cast<unsigned int>(kBugEveryMs));
    }
}

bool HouseBugsTest(int kind) {
    HouseBugs& s = g_house_bugs;
    if (!HouseScreenUp() || !HouseLivelyWanted()) return false;
    HouseBugsCleanup();
    return HouseBugsStart(s.house, kind);
}
