constexpr int kCatBubbleLines = 3;
constexpr float kCatBubbleFontPx = 29.0f;
constexpr float kCatBubbleRoom = 300.0f;
constexpr float kCatBubbleFieldMiddle = 20.5f;
constexpr float kCatBubbleMiddleX = 203.0f - 0.59f * 406.0f;
constexpr float kCatBubbleMiddleY = -0.6f * 254.0f;
constexpr int kCatBubbleLayerReach = 12;
constexpr std::uint32_t kFollowTransformRva = 0x200890;
constexpr unsigned char kExpectedFollowTransformPrologue[] = {
    0x40, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0xB0, 0x04, 0x00, 0x00,
};
constexpr int kHouseCatTransformSlot = 0x40;
using FollowTransformFn = void*(__fastcall*)(void* world, void* entity, void* transform_slot);

struct CatBubble {
    bool engine;
    bool missing;
    bool probed;
    void* world;
    void* renderer;
    unsigned char* lines[kCatBubbleLines];
    float units;
    int state;
    ULONGLONG made, retry_at;
    const void* cat;
    std::uint32_t text_version;
    ULONGLONG ready_at;
    bool route_logged;
};
CatBubble g_cat_bubble = {};
ClipFindFn g_bubble_clip_find = nullptr;
TextFieldSetFn g_bubble_text_set = nullptr;
WideSetTextFn g_bubble_wide_set = nullptr;
FollowTransformFn g_bubble_follow = nullptr;

bool CatBubbleOverlayWanted() {
    const CatBubble& b = g_cat_bubble;
    return !b.engine || b.missing || !g_setting_swf_ui;
}

void CatBubbleForget(bool destroy) {
    CatBubble& b = g_cat_bubble;
    if (destroy && b.renderer && b.state > 0 && SwfRendererLive(b.renderer, b.world)) {
        g_swf.destroy_entity(b.renderer);
    }
    const bool engine = b.engine, missing = b.missing, probed = b.probed, route_logged = b.route_logged;
    b = {};
    b.engine = engine;
    b.missing = missing;
    b.probed = probed;
    b.route_logged = route_logged;
}

void CatBubbleShow(bool on) {
    CatBubble& b = g_cat_bubble;
    if (b.state == 2 && b.renderer && SwfRendererLive(b.renderer, b.world)) {
        static_cast<unsigned char*>(b.renderer)[kSwfRendererVisible] = on ? 1 : 0;
    }
}

void CatBubbleMake(void* world, void* cat_renderer, void* house_cat) {
    CatBubble& b = g_cat_bubble;
    const ULONGLONG now = GetTickCount64();
    if (now < b.retry_at) {
        return;
    }
    b.retry_at = now + 2000;
    if (!b.probed) {
        b.probed = true;
        GameString name = {};
        InitGameString(&name, "REATCatBubble");
        if (!g_swf.create_clip(nullptr, &name)) {
            b.missing = true;
            Log(kOwner, "cat_talk: REATCatBubble not found (is the new reatHouseNpcs.swf in swfs/?); the bubble is "
                        "drawn over the screen");
            return;
        }
    }
    int cat_layer = 0;
    if (!ReadAt(cat_renderer, kSwfRendererLayer, &cat_layer)) {
        return;
    }
    void* entity = g_swf.new_entity(world);
    void* renderer = entity ? g_swf.add_renderer(world, entity, "REATCatBubble") : nullptr;
    unsigned char dying = 1;
    if (!renderer || !ReadAt(entity, 0x18, &dying) || dying ||
        !g_bubble_follow(world, entity, static_cast<char*>(house_cat) + kHouseCatTransformSlot)) {
        if (renderer) {
            g_swf.destroy_entity(renderer);
        }
        Log(kOwner, "cat_talk: the game made no renderer for the bubble; tried again later");
        return;
    }
    const unsigned long long cameras = SwfLayerCameras(world, cat_layer);
    int layer = cat_layer;
    for (int step = kCatBubbleLayerReach; step >= 1 && cameras; --step) {
        if (SwfLayerCameras(world, cat_layer + step) == cameras) {
            layer = cat_layer + step;
            break;
        }
    }
    g_swf.set_layer(renderer, layer);
    static_cast<unsigned char*>(renderer)[kSwfRendererVisible] = 0;
    SwfLogLayers(world, kSwfScreenCatMenu);
    b.world = world;
    b.renderer = renderer;
    b.cat = house_cat;
    b.state = 1;
    b.made = now;
    char text[120];
    wsprintfA(text, "cat_talk: the bubble is a game object on layer %d (the cat's %d)", layer, cat_layer);
    Log(kOwner, text);
}

bool CatBubbleReady() {
    CatBubble& b = g_cat_bubble;
    if (b.state == 2) {
        return true;
    }
    if (b.state != 1) {
        return false;
    }
    unsigned char* root = nullptr;
    bool found = ReadAt(b.renderer, kSwfRendererClip, &root) && root && IsReadableAddress(root, kSwfClipFrame + 4) &&
                 SwfClipCount(root) >= 2 + kCatBubbleLines;
    for (int i = 0; found && i < kCatBubbleLines; ++i) {
        char name[16];
        wsprintfA(name, "reatline%d", i);
        GameString text = {};
        found = InitGameString(&text, name);
        b.lines[i] = found ? g_bubble_clip_find(root, &text, 0) : nullptr;
        found = b.lines[i] && IsWritableAddress(b.lines[i], 0x270);
    }
    if (!found) {
        if (GetTickCount64() - b.made > 3000) {
            Log(kOwner, "cat_talk: the bubble's text fields never showed up; it is drawn over the screen");
            CatBubbleForget(true);
            b.missing = true;
        }
        return false;
    }
    root[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
    const float tx = reinterpret_cast<const float*>(b.lines[0] + kSwfDoMatrix)[4];
    b.units = tx < -1000.0f || tx > 1000.0f ? 20.0f : 1.0f;
    unsigned char* const* slots = SwfClipSlots(root);
    unsigned char* picture = IsReadableAddress(slots, 2 * sizeof(void*)) ? slots[1] : nullptr;
    if (picture && IsWritableAddress(picture + kSwfDoMatrix, 6 * sizeof(float))) {
        float* m = reinterpret_cast<float*>(picture + kSwfDoMatrix);
        m[0] = m[1] = 0.5f * kCatBubbleScale;
        m[2] = m[3] = 0.0f;
        m[4] = -0.59f * kCatBubbleW * kCatBubbleScale * b.units;
        m[5] = (-g_cat_talk.lift - kCatBubbleH * kCatBubbleScale) * b.units;
    }
    b.state = 2;
    b.ready_at = GetTickCount64();
    return true;
}

void CatBubbleSetText(unsigned char* field, const wchar_t* text) {
    GameWide wide = {};
    wide.capacity = 7;
    g_bubble_wide_set(&wide, text, lstrlenW(text));
    g_bubble_text_set(field, &wide, 0, 1);
}

void CatBubbleWrite(const wchar_t* line) {
    CatBubble& b = g_cat_bubble;
    const CatTalkRows rows = WrapCatTalk(line, kCatBubbleFontPx, kCatBubbleRoom - 8.0f);
    const float q = rows.size / kCatBubbleFontPx;
    const float step = rows.size * 1.05f;
    for (int i = 0; i < kCatBubbleLines; ++i) {
        unsigned char* field = b.lines[i];
        float* m = reinterpret_cast<float*>(field + kSwfDoMatrix);
        const float ry = kCatBubbleMiddleY + (i - (rows.count - 1) * 0.5f) * step;
        const float s = kCatBubbleScale;
        m[0] = q * s;
        m[1] = q * s;
        m[2] = 0.0f;
        m[3] = 0.0f;
        m[4] = s * (kCatBubbleMiddleX - kCatBubbleRoom * 0.5f * q) * b.units;
        m[5] = (s * (ry - kCatBubbleFieldMiddle * q) - g_cat_talk.lift) * b.units;
        CatBubbleSetText(field, i < rows.count ? rows.text[i] : L"");
    }
}

void PollCatBubble(HDC dc) {
    CatBubble& b = g_cat_bubble;
    if (!HouseCatTalkEnabled() || CatBubbleOverlayWanted()) {
        return;
    }
    const bool want = CatTalkVisible();
    void* cat_renderer = nullptr;
    void* world = nullptr;
    if (want && g_cat_talk.cat) {
        int renderers = 0;
        cat_renderer = UnitRenderer(g_cat_talk.cat, &renderers);
        world = SwfRendererWorld(cat_renderer);
    }
    if (b.state > 0) {
        const bool fresh = b.state == 1 && GetTickCount64() - b.made < 3000;
        if (!fresh && !SwfRendererLive(b.renderer, b.world)) {
            CatBubbleForget(false);
        } else if ((world && world != b.world) || (g_cat_talk.cat && g_cat_talk.cat != b.cat)) {
            CatBubbleForget(true);
        }
    }
    if (!want || !cat_renderer || !SwfWorldOpen(world) || g_cat_talk.line < 0) {
        CatBubbleShow(false);
        return;
    }
    if (b.state == 0) {
        CatBubbleMake(world, cat_renderer, g_cat_talk.cat);
        return;
    }
    if (!CatBubbleReady()) {
        return;
    }
    if (b.text_version != g_cat_talk.speech_version) {
        CatBubbleWrite(g_cat_talk.spoken);
        b.text_version = g_cat_talk.speech_version;
    }
    CatBubbleShow(true);
    RECT client = {};
    HWND window = WindowFromDC(dc);
    if (!b.route_logged && GetTickCount64() - b.ready_at > 1000 && window && GetClientRect(window, &client)) {
        b.route_logged = true;
        float route[6] = {};
        const bool ok = SwfEngineMap(b.renderer, client.right, client.bottom, route);
        float cat_route[6] = {};
        SwfEngineMap(cat_renderer, client.right, client.bottom, cat_route);
        char text[260];
        wsprintfA(text, "cat_talk: bubble route %d: [%d %d %d %d %d %d] x1000, the cat's 0,0 at %d,%d (window %dx%d)", ok ? 1 : 0,
                  static_cast<int>(route[0] * 1000), static_cast<int>(route[1] * 1000), static_cast<int>(route[2] * 1000),
                  static_cast<int>(route[3] * 1000), static_cast<int>(route[4] * 1000), static_cast<int>(route[5] * 1000),
                  static_cast<int>(cat_route[4]), static_cast<int>(cat_route[5]), client.right, client.bottom);
        Log(kOwner, text);
    }
}

void InstallCatBubble(std::uintptr_t game_base) {
    CatBubble& b = g_cat_bubble;
    b = {};
    if (!HouseCatTalkEnabled() || !g_original_cat_status_set) {
        return;
    }
    if (!SwfUiEngineReady() ||
        !PrologueMatches(game_base, kClipFindRva, kExpectedClipFindPrologue, 16) ||
        !PrologueMatches(game_base, kTextFieldSetRva, kExpectedTextFieldSetPrologue, 16) ||
        !PrologueMatches(game_base, kWideSetTextRva, kExpectedWideSetTextPrologue, 16) ||
        !PrologueMatches(game_base, kFollowTransformRva, kExpectedFollowTransformPrologue,
                         sizeof(kExpectedFollowTransformPrologue))) {
        Log(kOwner, "cat_talk: bubble clip bytes did not match; the bubble is drawn over the screen");
        return;
    }
    g_bubble_clip_find = reinterpret_cast<ClipFindFn>(game_base + kClipFindRva);
    g_bubble_text_set = reinterpret_cast<TextFieldSetFn>(game_base + kTextFieldSetRva);
    g_bubble_wide_set = reinterpret_cast<WideSetTextFn>(game_base + kWideSetTextRva);
    g_bubble_follow = reinterpret_cast<FollowTransformFn>(game_base + kFollowTransformRva);
    b.engine = true;
    Log(kOwner, "cat_talk: the cat bubble is a game object on the cat");
}
