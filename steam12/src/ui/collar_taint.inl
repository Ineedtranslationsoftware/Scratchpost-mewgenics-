using TierPageFn = int (*)();
using TierCountFn = int (*)(int);

struct CollarTaintState {
    TierPageFn page;
    TierCountFn count;
    int lookup_wait;
    int last_page;
    ULONGLONG black_since;
};
CollarTaintState g_collar_taint = {nullptr, nullptr, 0, -1, 0};
volatile LONG g_logged_collar_toggle_old = 0;

constexpr float kCollarNoteX = 0.0461f;
constexpr float kCollarNoteY = 0.266f;
constexpr float kCollarNoteW = 0.1172f;
constexpr ULONGLONG kCollarBlackMs = 380;

bool ResolveTierToggle() {
    CollarTaintState& s = g_collar_taint;
    if (s.page && s.count) {
        return true;
    }
    if (s.lookup_wait-- > 0) {
        return false;
    }
    s.lookup_wait = 120;
    HMODULE toggle = GetModuleHandleA("class_tier_toggle.dll");
    if (!toggle) {
        return false;
    }
    s.page = reinterpret_cast<TierPageFn>(GetProcAddress(toggle, "ClassTierToggle_Page"));
    s.count = reinterpret_cast<TierCountFn>(GetProcAddress(toggle, "ClassTierToggle_TierCount"));
    if (!s.page || !s.count) {
        s.page = nullptr;
        s.count = nullptr;
        LogOnce(&g_logged_collar_toggle_old, kOwner,
                "collar taint: class_tier_toggle.dll is an older build (no page exports); "
                "no TAB note or tainted UI");
        return false;
    }
    Log(kOwner, "collar taint: found class_tier_toggle.dll");
    return true;
}

int CollarScreenPage() {
    if (!g_setting_tainted_collar_ui || !ResolveTierToggle()) {
        return -1;
    }
    return g_collar_taint.page();
}

constexpr std::size_t kClipRenderer = 0x40;

constexpr int kInventoryScreenFrames = 29;
constexpr int kInventoryCollarsFrame = 22;
struct TaintSpot {
    unsigned short depth, rank;
    float x, y;
    bool host;
};
constexpr TaintSpot kTaintSpots[] = {
    {1, 0, -34.5f, -42.3f, true},
    {3, 1, 88.75f, 237.0f, false},
    {5, 2, 0.0f, 0.0f, false},
    {7, 4, 230.6f, 129.55f, false},
    {38, 9, 0.0f, 0.0f, false},
    {39, 10, 26.95f, 728.55f, false},
    {41, 12, 151.3f, 406.75f, false},
    {43, 14, 0.0f, 0.0f, false},
    {170, 70, 941.0f, 22.0f, false},
    {172, 71, 1257.2f, 677.95f, false},
    {175, 73, 905.9f, 113.85f, false},
    {177, 74, 1136.2f, 131.9f, false},
};
constexpr int kMaxTaintPieces = 16;
volatile LONG g_logged_taint_slots = 0;

struct TaintCopy {
    void* renderer;
    ULONGLONG made;
    unsigned char* screen;
    unsigned char* host;
    unsigned char* clip;
    unsigned char* pieces[kMaxTaintPieces];
    int piece_count;
    bool give_up;
};
constexpr int kMaxTaintCopies = 4;
constexpr ULONGLONG kTaintCopyWindowMs = 5000;
struct TaintScreens {
    TaintCopy copies[kMaxTaintCopies];
    int next;
    ULONGLONG opened;
    bool calls_checked, calls_ok;
};
TaintScreens g_taint = {};

constexpr int kMaxTaintBoxes = 100;
constexpr std::size_t kComponentDying = 0x0F;
constexpr std::size_t kComponentEntity = 0x18;
constexpr std::size_t kEntityDead = 0x18;
constexpr int kBoxShapeSlot = 1;
constexpr float kTaintBoxTint[3] = {123.0f / 226.0f, 91.0f / 226.0f, 86.0f / 226.0f};
struct TaintBox {
    void* renderer;
    unsigned char* clip;
    unsigned char* shape;
    float own[3];
    bool give_up;
};
struct TaintBoxes {
    TaintBox boxes[kMaxTaintBoxes];
    int count;
    bool batch_open;
};
TaintBoxes g_taint_boxes = {};
volatile LONG g_logged_taint_box = 0;
volatile LONG g_logged_taint_box_fail = 0;

unsigned char* TaintBoxClip(const TaintBox& b) {
    unsigned char* r = static_cast<unsigned char*>(b.renderer);
    if (!r || !IsReadableAddress(r, kRendererClip + 8) || r[kComponentDying] != 0) {
        return nullptr;
    }
    unsigned char* entity = *reinterpret_cast<unsigned char**>(r + kComponentEntity);
    if (!entity || !IsReadableAddress(entity, kEntityDead + 1) || entity[kEntityDead] != 0) {
        return nullptr;
    }
    unsigned char* clip = *reinterpret_cast<unsigned char**>(r + kRendererClip);
    if (!clip || !IsReadableAddress(clip, kClipFrame + 4) ||
        *reinterpret_cast<void**>(clip + kClipRenderer) != r || (b.clip && clip != b.clip)) {
        return nullptr;
    }
    return clip;
}

void TaintSawBox(void* renderer) {
    TaintBoxes& t = g_taint_boxes;
    if (!t.batch_open || (t.count > 0 && !TaintBoxClip(t.boxes[0]))) {
        t.count = 0;
    }
    t.batch_open = true;
    if (t.count < kMaxTaintBoxes) {
        t.boxes[t.count++] = {renderer, nullptr, nullptr, {1.0f, 1.0f, 1.0f}, false};
    }
}

void CollarTaintSawClip(void* renderer, const char* name) {
    if (TextEquals(name, "InventoryGridClassBGBox")) {
        TaintSawBox(renderer);
        return;
    }
    g_taint_boxes.batch_open = false;
    if (!TextEquals(name, "PlaceholderInventoryScreen")) {
        return;
    }
    TaintCopy& c = g_taint.copies[g_taint.next];
    g_taint.next = (g_taint.next + 1) % kMaxTaintCopies;
    c = {};
    c.renderer = renderer;
    c.made = GetTickCount64();
}

void TaintScreenOpened(bool open) {
    if (open) {
        g_taint.opened = GetTickCount64();
        return;
    }
    g_taint.opened = 0;
    for (TaintCopy& c : g_taint.copies) c = {};
    g_taint_boxes.count = 0;
    g_taint_boxes.batch_open = false;
}

bool TaintCallsOk() {
    if (!g_taint.calls_checked) {
        g_taint.calls_checked = true;
        g_taint.calls_ok = g_game_base &&
                           PrologueMatches(g_game_base, kCreateClipRva, kExpectedCreateClipPrologue,
                                           sizeof(kExpectedCreateClipPrologue)) &&
                           PrologueMatches(g_game_base, kAddChildRva, kExpectedAddChildPrologue,
                                           sizeof(kExpectedAddChildPrologue));
        if (!g_taint.calls_ok) {
            Log(kOwner, "collar taint: engine bytes did not match; no tainted UI");
        }
    }
    return g_taint.calls_ok;
}

unsigned char* TaintCopyClip(const TaintCopy& c) {
    if (!c.renderer || !g_taint.opened || c.made + kTaintCopyWindowMs < g_taint.opened ||
        !IsReadableAddress(static_cast<char*>(c.renderer) + kRendererClip, 8)) {
        return nullptr;
    }
    unsigned char* clip = *reinterpret_cast<unsigned char**>(static_cast<char*>(c.renderer) + kRendererClip);
    if (!clip || !IsReadableAddress(clip, kClipFrame + 4) ||
        *reinterpret_cast<void**>(clip + kClipRenderer) != c.renderer) {
        return nullptr;
    }
    const int* definition = *reinterpret_cast<int* const*>(clip + kClipDefinition);
    if (!definition || !IsReadableAddress(definition, 4) || *definition != kInventoryScreenFrames ||
        *reinterpret_cast<const int*>(clip + kClipFrame) != kInventoryCollarsFrame) {
        return nullptr;
    }
    return clip;
}

bool TaintNear(float value, float want) {
    return std::fabs(value - want) < 0.6f || std::fabs(value - want * 20.0f) < 12.0f;
}

bool TaintSpotMatches(const unsigned char* child, int slot, const TaintSpot& spot) {
    const float* m = reinterpret_cast<const float*>(child + kDoMatrix);
    if (!TaintNear(m[4], spot.x) || !TaintNear(m[5], spot.y)) {
        return false;
    }
    if (spot.x == 0.0f && spot.y == 0.0f) {
        return slot == spot.rank || slot == spot.depth || slot == spot.depth - 1;
    }
    return true;
}

void LogTaintSlots(unsigned char* const* slots, int count) {
    if (InterlockedCompareExchange(&g_logged_taint_slots, 1, 0) != 0) {
        return;
    }
    char text[200];
    wsprintfA(text, "collar taint: collar screen has %d slots", count);
    Log(kOwner, text);
    for (int i = 0; i < count && i < 160; ++i) {
        const unsigned char* c = slots[i];
        if (!c || !IsReadableAddress(c, kDoMinSize)) {
            continue;
        }
        const float* m = reinterpret_cast<const float*>(c + kDoMatrix);
        wsprintfA(text, "collar taint: slot %d flags %02X ids %u %u %u matrix x100 %d %d %d %d %d %d", i,
                  c[kDoFlags], *reinterpret_cast<const unsigned short*>(c + 0x0C),
                  *reinterpret_cast<const unsigned short*>(c + 0x0E),
                  *reinterpret_cast<const unsigned short*>(c + 0x10),
                  static_cast<int>(m[0] * 100), static_cast<int>(m[1] * 100), static_cast<int>(m[2] * 100),
                  static_cast<int>(m[3] * 100), static_cast<int>(m[4] * 100), static_cast<int>(m[5] * 100));
        Log(kOwner, text);
    }
}

void AttachTaintedCollarUi(TaintCopy& t, unsigned char* screen, int index) {
    if (!TaintCallsOk()) {
        t.give_up = true;
        return;
    }
    const int count = ClipChildCount(screen);
    unsigned char* const* slots = ClipChildren(screen);
    if (count <= 0 || count > 512 || !IsReadableAddress(slots, sizeof(void*) * count)) {
        t.give_up = true;
        Log(kOwner, "collar taint: collar screen children unreadable");
        return;
    }
    LogTaintSlots(slots, count);
    t.piece_count = 0;
    for (const TaintSpot& spot : kTaintSpots) {
        for (int i = 0; i < count; ++i) {
            unsigned char* child = slots[i];
            if (!child || !IsReadableAddress(child, kDoMinSize) || !TaintSpotMatches(child, i, spot)) {
                continue;
            }
            if (spot.host) {
                t.host = child;
            } else if (t.piece_count < kMaxTaintPieces) {
                t.pieces[t.piece_count++] = child;
            }
            break;
        }
    }
    if (!t.host || !IsReadableAddress(t.host, kClipSlots + 32)) {
        t.give_up = true;
        Log(kOwner, "collar taint: background piece not found on the collar screen (see the slot list)");
        return;
    }
    GameString name = {};
    InitGameString(&name, "reatTaintCollar");
    auto create = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva);
    unsigned char* clip = create(nullptr, &name);
    if (!clip || !IsReadableAddress(clip, kClipFrame + 4)) {
        t.give_up = true;
        Log(kOwner, "collar taint: clip reatTaintCollar not found (is reatTaintCollar.swf in swflist?)");
        return;
    }
    clip[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
    reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(t.host, clip, false);
    t.clip = clip;
    t.screen = screen;
    char text[140];
    wsprintfA(text, "collar taint: tainted UI added to collar screen copy %d (%d of %d vanilla pieces found)",
              index, t.piece_count, static_cast<int>(sizeof(kTaintSpots) / sizeof(kTaintSpots[0])) - 1);
    Log(kOwner, text);
}

void SetPieceShown(unsigned char* piece, bool shown) {
    if (shown) {
        piece[kDoFlags] |= kDoVisible;
    } else {
        piece[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
    }
}

void FindTaintBoxShape(TaintBox& b, unsigned char* clip) {
    const int count = ClipChildCount(clip);
    if (count == 0) {
        return;
    }
    unsigned char* const* slots = ClipChildren(clip);
    unsigned char* shape = count > kBoxShapeSlot && IsReadableAddress(slots, sizeof(void*) * count)
                               ? slots[kBoxShapeSlot]
                               : nullptr;
    if (!shape || !IsReadableAddress(shape, kDoMinSize)) {
        b.give_up = true;
        char text[160];
        wsprintfA(text, "collar taint: a collar box has %d slots and no box shape at slot %d; boxes stay vanilla",
                  count, kBoxShapeSlot);
        LogOnce(&g_logged_taint_box_fail, kOwner, text);
        return;
    }
    const float* m = reinterpret_cast<const float*>(shape + kDoColorMult);
    for (int c = 0; c < 3; ++c) b.own[c] = m[c];
    b.clip = clip;
    b.shape = shape;
    LogOnce(&g_logged_taint_box, kOwner, "collar taint: collar boxes tinted");
}

void UpdateTaintBoxes(bool tainted) {
    TaintBoxes& t = g_taint_boxes;
    for (int i = 0; i < t.count; ++i) {
        TaintBox& b = t.boxes[i];
        if (b.give_up) {
            continue;
        }
        unsigned char* clip = TaintBoxClip(b);
        if (!clip) {
            continue;
        }
        if (!b.shape) {
            if (!tainted) {
                continue;
            }
            FindTaintBoxShape(b, clip);
            if (!b.shape) {
                continue;
            }
        }
        if (ClipChildCount(clip) <= kBoxShapeSlot || ClipChildren(clip)[kBoxShapeSlot] != b.shape) {
            b.give_up = true;
            continue;
        }
        float* m = reinterpret_cast<float*>(b.shape + kDoColorMult);
        for (int c = 0; c < 3; ++c) m[c] = tainted ? b.own[c] * kTaintBoxTint[c] : b.own[c];
    }
}

void UpdateTaintedCollarUi(int page) {
    if (page < 0) {
        return;
    }
    const bool tainted = page == 1;
    UpdateTaintBoxes(tainted);
    for (int i = 0; i < kMaxTaintCopies; ++i) {
        TaintCopy& t = g_taint.copies[i];
        if (t.give_up) {
            continue;
        }
        unsigned char* screen = TaintCopyClip(t);
        if (!screen) {
            continue;
        }
        if (t.screen != screen) {
            t.screen = nullptr;
            t.clip = nullptr;
            t.host = nullptr;
            AttachTaintedCollarUi(t, screen, i);
            if (!t.clip) {
                continue;
            }
        }
        SetPieceShown(t.clip, tainted);
        for (int p = 0; p < t.piece_count; ++p) SetPieceShown(t.pieces[p], !tainted);
    }
}

void PlayCollarClick() {
    void* component = nullptr;
    for (const TaintCopy& c : g_taint.copies) {
        if (c.screen && c.renderer) {
            component = c.renderer;
            break;
        }
    }
    if (!g_setting_sounds || !g_character_play_sound || !component ||
        !IsReadableAddress(static_cast<char*>(component) + 0x18, sizeof(void*)) ||
        !*reinterpret_cast<void**>(static_cast<char*>(component) + 0x18)) {
        return;
    }
    GameString name = {};
    InitGameString(&name, "REATTaintClick");
    g_character_play_sound(component, &name);
}

bool CollarBlackUp() {
    CollarTaintState& s = g_collar_taint;
    if (s.black_since && GetTickCount64() - s.black_since >= kCollarBlackMs) {
        s.black_since = 0;
    }
    return s.black_since != 0;
}

bool CollarTaintVisible() {
    CollarTaintState& s = g_collar_taint;
    const int page = CollarScreenPage();
    if (page >= 0 && s.last_page >= 0 && page != s.last_page && (page == 1 || s.last_page == 1)) {
        s.black_since = GetTickCount64();
        PlayCollarClick();
    }
    if ((page >= 0) != (s.last_page >= 0)) {
        TaintScreenOpened(page >= 0);
    }
    s.last_page = page;
    if (page < 0) {
        s.black_since = 0;
    }
    const bool black = CollarBlackUp();
    if (page >= 0) {
        AttachCollarMusic();
    }
    SetCollarMusic(page == 1, black);
    return page >= 0 && (page == 1 || s.count(1) > 0 || black);
}

void DrawCollarNote(const GameView& b, bool tainted) {
    const OverlayImage* note = FindOverlayImage(tainted ? "ui/general/note_tainted.png"
                                                        : "ui/general/note.png");
    if (!note || note->width <= 0) {
        return;
    }
    const float w = b.w * kCollarNoteW;
    const float h = w * note->height / note->width;
    OverlayImageRect(note, b.x + b.w * kCollarNoteX - w * 0.5f, b.y + b.h * kCollarNoteY - h * 0.5f,
                     w, h, {1.0f, 1.0f, 1.0f, 1.0f});
}

void DrawCollarTaint(int width, int height) {
    const int page = CollarScreenPage();
    if (page < 0) {
        return;
    }
    UpdateTaintedCollarUi(page);
    const bool note = page == 1 || g_collar_taint.count(1) > 0;
    const bool black = CollarBlackUp();
    if ((note || black) && BeginShaderLayer(width, height)) {
        const GameView b = GameViewBox(width, height);
        ClipToGameView(b, height);
        if (note) {
            DrawCollarNote(b, page == 1);
        }
        if (black) {
            const OverlayColor c = {0.0f, 0.0f, 0.0f, 1.0f};
            const int clips = SwfUiSuspend();
            GradientRect(b.x, b.y, b.w, b.h, c, c, c, c);
            SwfUiResume(clips);
        }
        EndShaderLayer();
    }
}
