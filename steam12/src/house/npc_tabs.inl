bool TestPanelWantsMouse();
bool PlaytestCapturesTab();
constexpr std::uint32_t kDrawerUpdateRva = 0x212240;
constexpr unsigned char kExpectedDrawerUpdatePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x6C, 0x24,
};
constexpr int kDrawerRendererOffset = 0x58;
constexpr int kDrawerTransformOffset = 0x60;
constexpr int kDrawerOpenXOffset = 0x150;
constexpr int kDrawerClosedXOffset = 0x158;
constexpr int kTransformXOffset = 0x80;
constexpr int kRendererClipNameOffset = 0xA8;
constexpr int kNpcMapSlot = 11;
constexpr int kNpcHomeSlot = 92;
constexpr int kNpcMapMaxSlots = 320;
constexpr float kNpcMapX = -1745.0f;
constexpr float kNpcMapAway = 6000.0f;
constexpr float kNpcHotspotX = 39.0f, kNpcHotspotY = 296.0f;
constexpr float kNpcCloseTabX = -602.0f, kNpcCloseTabY = -65.0f;
constexpr float kNpcSliceX = -1221.0f, kNpcSliceY = -359.0f;
constexpr float kNpcSliceW = 210.0f, kNpcSliceH = 75.0f;

using DrawerUpdateFn = void(__fastcall*)(void* panel);
void NpcPeopleFrame(void* panel, void* renderer);
bool NpcPeopleOwnsClip(const unsigned char* clip);
DrawerUpdateFn g_original_drawer_update = nullptr;

struct NpcTabs {
    bool on;
    float dx, dy;
    int page;
    int placed_page;
    volatile ULONGLONG tick;
    double x, x_open, x_closed;
    float units;
    unsigned char* child[kNpcMapMaxSlots];
    float child_x[kNpcMapMaxSlots];
    bool down, tab_was_down;
    HWND window;
    WNDPROC previous_proc;
    float bx0, by0, bx1, by1;
    bool slice_engine;
    unsigned char* slice;
    unsigned char* slice_map;
    int slice_slot;
    ULONGLONG slice_tried;
    bool slice_missing;
};
NpcTabs g_npc_tabs = {};
volatile LONG g_logged_npc_tabs_seen = 0;
volatile LONG g_logged_npc_tabs_map = 0;
volatile LONG g_logged_npc_slice = 0;
constexpr int kNpcSliceFrames = 2;
SwfGotoFrameFn g_swf_goto_frame_fn = nullptr;
void NpcSliceBox(int width, int height);

void BuildNpcTabRules() {
    g_npc_tabs = {};
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "npc_tabs")) {
            g_npc_tabs.on = TextEquals(rule.passive, "on");
            g_npc_tabs.dx = static_cast<float>(RuleArgInt(rule.args, "dx", 0));
            g_npc_tabs.dy = static_cast<float>(RuleArgInt(rule.args, "dy", 0));
        }
    }
}

void NpcTabsPlaceMap(void* renderer) {
    NpcTabs& t = g_npc_tabs;
    if (t.page == 0 && t.placed_page == 0) {
        return;
    }
    unsigned char* root = nullptr;
    if (!ReadAt(renderer, static_cast<int>(kRendererClip), &root) || !root ||
        !IsReadableAddress(root + kClipSlotCap, 0x10) || ClipChildCount(root) <= kNpcMapSlot) {
        return;
    }
    unsigned char* const* slots = ClipChildren(root);
    if (!slots || !IsReadableAddress(slots, (kNpcMapSlot + 1) * sizeof(void*))) {
        return;
    }
    unsigned char* map = slots[kNpcMapSlot];
    if (!map || !IsReadableAddress(map, kClipSlots + 0x20)) {
        return;
    }
    const float map_x = reinterpret_cast<const float*>(map + kDoMatrix)[4];
    if (map_x > kNpcMapX - 2.0f && map_x < kNpcMapX + 2.0f) {
        t.units = 1.0f;
    } else if (map_x > (kNpcMapX - 2.0f) * 20.0f && map_x < (kNpcMapX + 2.0f) * 20.0f) {
        t.units = 20.0f;
    } else {
        LogOnce(&g_logged_npc_tabs_map, kOwner, "npc_tabs: the NPC map's layer is not where it should be; left alone");
        return;
    }
    int count = ClipChildCount(map);
    count = count > kNpcMapMaxSlots ? kNpcMapMaxSlots : count;
    unsigned char* const* children = ClipChildren(map);
    if (count <= kNpcHomeSlot || !children || !IsReadableAddress(children, count * sizeof(void*))) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        unsigned char* child = children[i];
        if (!child || i == kNpcHomeSlot || NpcPeopleOwnsClip(child) || child == t.slice ||
            !IsWritableAddress(child + kDoMatrix, 6 * sizeof(float))) {
            continue;
        }
        float* x = reinterpret_cast<float*>(child + kDoMatrix) + 4;
        if (t.child[i] != child) {
            t.child[i] = child;
            t.child_x[i] = *x;
        }
        const float want = t.page == 1 ? t.child_x[i] + kNpcMapAway * t.units : t.child_x[i];
        if (*x != want) {
            *x = want;
        }
    }
    t.placed_page = t.page;
}

void NpcSliceFrame(void* renderer) {
    NpcTabs& t = g_npc_tabs;
    if (!t.slice_engine || t.slice_missing) {
        return;
    }
    unsigned char* root = nullptr;
    if (!ReadAt(renderer, static_cast<int>(kRendererClip), &root) || !root ||
        !IsReadableAddress(root + kClipSlotCap, 0x10) || ClipChildCount(root) <= kNpcMapSlot) {
        return;
    }
    unsigned char* const* root_slots = ClipChildren(root);
    unsigned char* map = root_slots && IsReadableAddress(root_slots, (kNpcMapSlot + 1) * sizeof(void*))
                             ? root_slots[kNpcMapSlot]
                             : nullptr;
    if (!map || !IsReadableAddress(map, kClipSlots + 0x20)) {
        return;
    }
    const float map_x = reinterpret_cast<const float*>(map + kDoMatrix)[4];
    float units = 0.0f;
    if (map_x > kNpcMapX - 2.0f && map_x < kNpcMapX + 2.0f) {
        units = 1.0f;
    } else if (map_x > (kNpcMapX - 2.0f) * 20.0f && map_x < (kNpcMapX + 2.0f) * 20.0f) {
        units = 20.0f;
    } else {
        return;
    }
    unsigned char* const* slots = ClipChildren(map);
    const int count = ClipChildCount(map);
    const bool here = t.slice && t.slice_map == map && t.slice_slot >= 0 && t.slice_slot < count && slots &&
                      IsReadableAddress(slots + t.slice_slot, sizeof(void*)) && slots[t.slice_slot] == t.slice;
    if (!here) {
        t.slice = nullptr;
        const ULONGLONG now = GetTickCount64();
        if (now - t.slice_tried < 2000) {
            return;
        }
        t.slice_tried = now;
        unsigned char* home = count > kNpcHomeSlot && slots && IsReadableAddress(slots, (kNpcHomeSlot + 1) * sizeof(void*))
                                  ? slots[kNpcHomeSlot]
                                  : nullptr;
        GameString symbol;
        if (!home || !IsReadableAddress(home, kDoMinSize) || !InitGameString(&symbol, "REATNpcSlice")) {
            return;
        }
        unsigned char* clip = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol);
        if (!clip || !IsWritableAddress(clip, kClipFrame + 4)) {
            t.slice_missing = true;
            Log(kOwner, "npc_tabs: REATNpcSlice not found (is the new reatHouseNpcs.swf in swfs/?); the TAB slice is "
                        "drawn over the screen");
            return;
        }
        reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(clip, home);
        *reinterpret_cast<const char**>(clip + kDoName) = "reatnpcslice";
        t.slice_slot = count;
        reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(map, clip, false);
        t.slice = clip;
        t.slice_map = map;
        LogOnce(&g_logged_npc_slice, kOwner, "npc_tabs: the TAB slice is a clip in the NPC map");
    }
    unsigned char* c = t.slice;
    if (!IsWritableAddress(c, kClipFrame + 4)) {
        return;
    }
    const float* map_matrix = reinterpret_cast<const float*>(map + kDoMatrix);
    float* m = reinterpret_cast<float*>(c + kDoMatrix);
    m[0] = 1.0f;
    m[1] = 1.0f;
    m[2] = 0.0f;
    m[3] = 0.0f;
    m[4] = (kNpcSliceX + t.dx) * units - map_matrix[4];
    m[5] = (kNpcSliceY + t.dy) * units - map_matrix[5];
    const int frame = t.page == 0 ? 0 : kNpcSliceFrames - 1;
    if (*reinterpret_cast<const int*>(c + kClipFrame) != frame && g_swf_goto_frame_fn) {
        g_swf_goto_frame_fn(c, frame);
    }
    c[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
    c[kDoFlags] |= kDoVisible;
}

void __fastcall Hook_DrawerUpdate(void* panel) {
    DrawerUpdateFn original = g_original_drawer_update;
    if (!original) {
        return;
    }
    original(panel);
    NpcTabs& t = g_npc_tabs;
    void* renderer = nullptr;
    void* transform = nullptr;
    if (!t.on || !g_setting_enable_wip || !ReadAt(panel, kDrawerRendererOffset, &renderer) || !renderer ||
        !StdStringEquals(static_cast<const char*>(renderer) + kRendererClipNameOffset, "NPCMenu") ||
        !ReadAt(panel, kDrawerTransformOffset, &transform) || !transform ||
        !ReadAt(transform, kTransformXOffset, &t.x) || !ReadAt(panel, kDrawerOpenXOffset, &t.x_open) ||
        !ReadAt(panel, kDrawerClosedXOffset, &t.x_closed)) {
        return;
    }
    t.tick = GetTickCount64();
    LogOnce(&g_logged_npc_tabs_seen, kOwner, "npc_tabs: the NPC map is on the house screen");
    static int logged_state = -1, state_logs = 0;
    const int state = std::abs(t.x - t.x_open) < 40.0 && std::abs(t.x - t.x_open) < std::abs(t.x - t.x_closed);
    if (state != logged_state && state_logs < 8) {
        logged_state = state;
        ++state_logs;
        char line[160];
        wsprintfA(line, "npc_tabs: map %s (x %d, open %d, closed %d)", state ? "open" : "closed",
                  static_cast<int>(t.x), static_cast<int>(t.x_open), static_cast<int>(t.x_closed));
        Log(kOwner, line);
    }
    NpcTabsPlaceMap(renderer);
    NpcSliceFrame(renderer);
    NpcPeopleFrame(panel, renderer);
}

bool NpcMapOpen() {
    const NpcTabs& t = g_npc_tabs;
    if (!t.on || !g_setting_enable_wip || !g_original_drawer_update || GetTickCount64() - t.tick > 300 ||
        CombatScreenUp() || t.x_open == t.x_closed) {
        return false;
    }
    const double to_open = std::abs(t.x - t.x_open), to_closed = std::abs(t.x - t.x_closed);
    return to_open < 40.0 && to_open < to_closed;
}

LRESULT CALLBACK NpcTabsWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    if(TestPanelWantsMouse())return CallWindowProcW(g_npc_tabs.previous_proc,window,message,w,l);
    NpcTabs& t = g_npc_tabs;
    if ((message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_LBUTTONDBLCLK) && NpcMapOpen()) {
        const int wx = static_cast<short>(LOWORD(l)), wy = static_cast<short>(HIWORD(l));
        if (t.bx1 > t.bx0 && wx >= t.bx0 && wx < t.bx1 && wy >= t.by0 && wy < t.by1) {
            if (message == WM_LBUTTONDOWN) {
                t.down = true;
            } else if (message == WM_LBUTTONUP && t.down) {
                t.down = false;
                t.page = 1 - t.page;
            }
            return 0;
        }
        t.down = false;
    }
    return CallWindowProcW(t.previous_proc, window, message, w, l);
}

void PollNpcTabs(HDC dc) {
    NpcTabs& t = g_npc_tabs;
    if (!t.on || !g_setting_enable_wip || !t.tick) {
        return;
    }
    HWND window = WindowFromDC(dc);
    if (window && !t.window) {
        t.previous_proc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&NpcTabsWndProc)));
        if (t.previous_proc) {
            t.window = window;
        }
    }
    const bool tab = window && GetForegroundWindow() == window && (GetAsyncKeyState(VK_TAB) & 0x8000) != 0;
    if (!PlaytestCapturesTab() && tab && !t.tab_was_down && NpcMapOpen()) {
        t.page = 1 - t.page;
    }
    t.tab_was_down = tab;
    RECT client = {};
    if (window && GetClientRect(window, &client)) {
        NpcSliceBox(client.right - client.left, client.bottom - client.top);
    }
}

void NpcSliceBox(int width, int height) {
    NpcTabs& t = g_npc_tabs;
    if (width <= 0 || height <= 0) {
        return;
    }
    const GameView v = GameViewBox(width, height);
    const float s = v.w / 1280.0f;
    const float clip_x = kNpcHotspotX - kNpcCloseTabX + static_cast<float>(t.x - t.x_closed);
    const float clip_y = kNpcHotspotY - kNpcCloseTabY;
    t.bx0 = std::floor(v.x + (clip_x + kNpcSliceX + t.dx) * s);
    t.by0 = std::floor(v.y + (clip_y + kNpcSliceY + t.dy) * s);
    t.bx1 = t.bx0 + std::floor(kNpcSliceW * s);
    t.by1 = t.by0 + std::floor(kNpcSliceH * s);
}

bool NpcSliceOverlayWanted() {
    return g_npc_tabs.slice_missing || !g_npc_tabs.slice_engine;
}

void DrawNpcSlice(int width, int height) {
    NpcTabs& t = g_npc_tabs;
    NpcSliceBox(width, height);
    const GameView v = GameViewBox(width, height);
    const float s = v.w / 1280.0f;
    const OverlayColor ink = {0.16f, 0.15f, 0.15f, 1.0f};
    const OverlayImage* paper = FindOverlayImage("ui/general/npc_slice.png");
    if (paper) {
        OverlayImageRect(paper, t.bx0, t.by0, t.bx1 - t.bx0, t.by1 - t.by0, {1.0f, 1.0f, 1.0f, 1.0f});
    } else {
        CardRect(t.bx0, t.by0, t.bx1 - t.bx0, t.by1 - t.by0, {0.9f, 0.9f, 0.9f, 1.0f});
    }
    const float middle_y = t.by0 + (t.by1 - t.by0) * 0.5f;
    const float key_w = 58.0f * s, key_h = 28.0f * s, line = std::floor(2.0f * s + 0.5f) < 1.0f ? 1.0f : std::floor(2.0f * s + 0.5f);
    const float key_x = t.bx0 + (t.bx1 - t.bx0) * 0.5f - 62.0f * s, key_y = middle_y - key_h * 0.5f;
    CardRect(key_x, key_y, key_w, line, ink);
    CardRect(key_x, key_y + key_h - line, key_w, line, ink);
    CardRect(key_x, key_y, line, key_h, ink);
    CardRect(key_x + key_w - line, key_y, line, key_h, ink);
    const char* page = t.page == 0 ? "1 / 2" : "2 / 2";
    if (!GameFontText(key_x + key_w * 0.5f, middle_y, 17.0f * s, "TAB", ink, true)) {
        CardText(key_x + key_w * 0.5f, middle_y - 3.5f * line, line, "TAB", ink, true);
    }
    if (!GameFontText(key_x + key_w + 14.0f * s, middle_y, 22.0f * s, page, ink)) {
        CardText(key_x + key_w + 14.0f * s, middle_y - 3.5f * line, line, page, ink);
    }
}

void InstallNpcTabHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    if (!g_npc_tabs.on) {
        return;
    }
    if (!g_setting_enable_wip) {
        Log(kOwner, "enable_wip=0: npc_tabs off");
        return;
    }
    if (!PrologueMatches(game_base, kDrawerUpdateRva, kExpectedDrawerUpdatePrologue,
                         sizeof(kExpectedDrawerUpdatePrologue)) &&
        !IsMewjectorHookEntry(game_base, kDrawerUpdateRva)) {
        Log(kOwner, "house drawer bytes did not match; npc_tabs off");
        return;
    }
    void* original = nullptr;
    if (api.install_hook(kDrawerUpdateRva, 0, reinterpret_cast<void*>(&Hook_DrawerUpdate), &original, 30,
                         kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_drawer_update = reinterpret_cast<DrawerUpdateFn>(original);
        Log(kOwner, "enable_wip=1: installed npc_tabs");
        g_npc_tabs.slice_engine =
            PrologueMatches(game_base, kCreateClipRva, kExpectedCreateClipPrologue, sizeof(kExpectedCreateClipPrologue)) &&
            PrologueMatches(game_base, kAddChildRva, kExpectedAddChildPrologue, sizeof(kExpectedAddChildPrologue)) &&
            PrologueMatches(game_base, kCopyPlacementRva, kExpectedCopyPlacementPrologue,
                            sizeof(kExpectedCopyPlacementPrologue)) &&
            PrologueMatches(game_base, kSwfGotoFrameRva, kExpectedSwfGotoFramePrologue,
                            sizeof(kExpectedSwfGotoFramePrologue));
        if (g_npc_tabs.slice_engine) {
            g_swf_goto_frame_fn = reinterpret_cast<SwfGotoFrameFn>(game_base + kSwfGotoFrameRva);
        } else {
            Log(kOwner, "npc_tabs: clip bytes did not match; the TAB slice is drawn over the screen");
        }
    } else {
        Log(kOwner, "failed to install the house drawer hook; npc_tabs off");
    }
}
