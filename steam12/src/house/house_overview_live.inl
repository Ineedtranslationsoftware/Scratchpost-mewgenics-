constexpr int kLiveHeads = 8;
constexpr int kLiveIcons = 40;
constexpr int kLiveLabelSize = 48;
constexpr ULONGLONG kLiveHeadKeepMs = 2000;
constexpr float kLiveHeadArtPx = 135.0f;
constexpr float kLiveIconArtPx = 64.0f;
constexpr std::uint32_t kAddCatPartsRva = 0x8C3D0;
constexpr unsigned char kExpectedAddCatPartsPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57,
};
using OverviewAddCatPartsFn = void*(__fastcall*)(void* world, void* entity, void* const* catdata, GameString* key);

struct LiveHead {
    long long id;
    void* renderer;
    unsigned char* pos;
    ULONGLONG wanted;
    ULONGLONG made;
    void* parts;
    void* data;
    bool armed;
    bool shown;
    bool checked;
};

struct LiveIcon {
    unsigned char* clip;
    char label[kLiveLabelSize];
    bool shown;
};

struct OverviewLive {
    int state;
    bool heads_on;
    OverviewAddCatPartsFn add_parts;
    ClipHasLabelFn has_label;
    ClipGotoLabelFn goto_label;
    CreateClipFn create;
    AddChildFn add_child;
    void* world;
    int layer;
    void* holder;
    unsigned char* root;
    LiveHead heads[kLiveHeads];
    LiveIcon icons[2][kLiveIcons];
    int made[2], used[2];
    unsigned key_serial;
};
OverviewLive g_live = {};

constexpr std::uint32_t kCatPartsPrerenderRva = 0x75EF30;
constexpr unsigned char kExpectedCatPartsPrerenderPrologue[] = {
    0x40, 0x55, 0x53, 0x56, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xD8, 0x48, 0x81, 0xEC, 0x28, 0x01, 0x00, 0x00,
};
using CatPartsPrerenderFn = void(__fastcall*)(void* parts);
CatPartsPrerenderFn g_original_catparts_prerender = nullptr;
volatile LONG g_logged_live_head = 0;
volatile LONG g_logged_live_icons = 0;
volatile LONG g_logged_live_filled = 0;

bool LiveFunctionOk(std::uintptr_t base, std::uint32_t rva, const unsigned char* bytes, std::size_t size,
                    const char* what) {
    if (PrologueMatches(base, rva, bytes, size) || IsMewjectorHookEntry(base, rva)) {
        return true;
    }
    char text[120];
    wsprintfA(text, "house_rooms: the menu's %s code didn't match", what);
    Log(kOwner, text);
    return false;
}

bool OverviewLiveReady() {
    OverviewLive& l = g_live;
    if (l.state == 0) {
        const auto base = g_game_base;
        l.state = -1;
        if (!base || !g_string_assign || !SwfUiEngineReady()) {
            return false;
        }
        const bool has_label = LiveFunctionOk(base, kClipHasLabelRva, kExpectedClipHasLabelPrologue,
                                              sizeof(kExpectedClipHasLabelPrologue), "clip label");
        const bool goto_label = LiveFunctionOk(base, kClipGotoLabelRva, kExpectedClipGotoLabelPrologue,
                                               sizeof(kExpectedClipGotoLabelPrologue), "clip goto");
        const bool create = LiveFunctionOk(base, kCreateClipRva, kExpectedCreateClipPrologue,
                                           sizeof(kExpectedCreateClipPrologue), "make clip");
        const bool add_child = LiveFunctionOk(base, kAddChildRva, kExpectedAddChildPrologue,
                                              sizeof(kExpectedAddChildPrologue), "add child");
        if (has_label && goto_label && create && add_child) {
            l.has_label = reinterpret_cast<ClipHasLabelFn>(base + kClipHasLabelRva);
            l.goto_label = reinterpret_cast<ClipGotoLabelFn>(base + kClipGotoLabelRva);
            l.create = reinterpret_cast<CreateClipFn>(base + kCreateClipRva);
            l.add_child = reinterpret_cast<AddChildFn>(base + kAddChildRva);
        } else {
            Log(kOwner, "house_rooms: the menu shows no ability / passive icons");
        }
        if (LiveFunctionOk(base, kAddCatPartsRva, kExpectedAddCatPartsPrologue, sizeof(kExpectedAddCatPartsPrologue),
                           "cat parts")) {
            l.add_parts = reinterpret_cast<OverviewAddCatPartsFn>(base + kAddCatPartsRva);
        } else {
            Log(kOwner, "house_rooms: the menu shows no heads");
        }
        l.state = l.create || l.add_parts ? 1 : -1;
    }
    return l.state == 1;
}

bool LiveGameString(GameString* s, const char* text) {
    MemoryZeroBytes(s, sizeof(*s));
    s->capacity = 0x0F;
    if (!g_string_assign || !text) {
        return false;
    }
    g_string_assign(s, text, StringLength(text));
    return true;
}

void LiveIconLabel(unsigned char* clip, const char* label) {
    OverviewLive& l = g_live;
    GameString check, go;
    const bool known = LiveGameString(&check, label) && l.has_label(clip, &check);
    if (LiveGameString(&go, known ? label : "unknown")) {
        l.goto_label(clip, &go);
    }
}

void LiveDropHead(LiveHead& head) {
    if (head.renderer && SwfRendererLive(head.renderer, g_live.world)) {
        g_swf.destroy_entity(head.renderer);
    }
    head = {};
}

void OverviewLiveDrop() {
    OverviewLive& l = g_live;
    for (LiveHead& head : l.heads) {
        LiveDropHead(head);
    }
    if (l.holder && SwfRendererLive(l.holder, l.world)) {
        g_swf.destroy_entity(l.holder);
    }
    l.holder = nullptr;
    l.root = nullptr;
    l.made[0] = l.made[1] = 0;
}

void* LiveNewRenderer(const char* symbol) {
    OverviewLive& l = g_live;
    void* entity = g_swf.new_entity(l.world);
    void* renderer = entity ? g_swf.add_renderer(l.world, entity, symbol) : nullptr;
    if (renderer) {
        g_swf.set_layer(renderer, l.layer);
        unsigned char* r = static_cast<unsigned char*>(renderer);
        if (IsWritableAddress(r + kSwfRendererCull, 2)) {
            r[kSwfRendererCull] = 0;
            r[kSwfRendererSelfCull] = 0;
        }
    }
    return renderer;
}

unsigned char* LiveRendererRoot(void* renderer) {
    unsigned char* root = nullptr;
    return renderer && ReadAt(renderer, kSwfRendererClip, &root) && root && IsReadableAddress(root, kSwfClipFrame + 4)
               ? root : nullptr;
}

void OverviewLiveUpdate(bool open, const long long* want, char* const* want_data, int want_count) {
    OverviewLive& l = g_live;
    if (!open || !OverviewLiveReady()) {
        bool any_live = l.holder != nullptr;
        for (const LiveHead& head : l.heads) {
            if (head.renderer || head.parts) {
                any_live = true;
                break;
            }
        }
        if (any_live) {
            OverviewLiveDrop();
        }
        return;
    }
    SwfHost* host = SwfUiReadyHost(kSwfGen, kSwfScreenHouse);
    if (!host) {
        return;
    }
    if (l.world != host->world) {
        for (LiveHead& head : l.heads) head = {};
        l.holder = nullptr;
        l.root = nullptr;
        l.made[0] = l.made[1] = 0;
        l.world = host->world;
        int layer = 0;
        ReadAt(host->renderer, kSwfRendererLayer, &layer);
        l.layer = SwfLayerCameras(l.world, layer + 1) == SwfLayerCameras(l.world, layer) ? layer + 1 : layer;
    }
    if (l.holder && !SwfRendererLive(l.holder, l.world)) {
        l.holder = nullptr;
        l.root = nullptr;
        l.made[0] = l.made[1] = 0;
    }
    if (l.create && !l.holder) {
        l.holder = LiveNewRenderer("REATMenuLive");
    }
    if (l.holder && !l.root) {
        l.root = LiveRendererRoot(l.holder);
    }
    for (int kind = 0; l.root && kind < 2; ++kind) {
        while (l.made[kind] < kLiveIcons) {
            GameString symbol;
            unsigned char* clip = InitGameString(&symbol, kind ? "PassiveIcon" : "AbilityIcon")
                                      ? l.create(nullptr, &symbol) : nullptr;
            if (!clip || !IsWritableAddress(clip, kDoMatrix + 6 * sizeof(float))) {
                Log(kOwner, "house_rooms: the game made no icon clip; icons off");
                l.made[0] = l.made[1] = kLiveIcons;
                break;
            }
            SetClipVisible(clip, false);
            l.add_child(l.root, clip, false);
            LiveIcon& icon = l.icons[kind][l.made[kind]++];
            icon.clip = clip;
            icon.label[0] = 0;
        }
    }
    if (l.made[0] == kLiveIcons && l.made[1] == kLiveIcons) {
        LogOnce(&g_logged_live_icons, kOwner, "house_rooms: the menu's icon clips are made");
    }
    const ULONGLONG now = GetTickCount64();
    for (LiveHead& head : l.heads) {
        if (head.renderer && !SwfRendererLive(head.renderer, l.world)) {
            head = {};
        }
    }
    bool claimed[kLiveHeads] = {};
    bool missing[kLiveHeads * 2] = {};
    for (int i = 0; l.heads_on && i < want_count; ++i) {
        missing[i] = true;
        for (int h = 0; h < kLiveHeads; ++h) {
            if (!claimed[h] && l.heads[h].renderer && l.heads[h].id == want[i]) {
                claimed[h] = true;
                l.heads[h].wanted = now;
                missing[i] = false;
                break;
            }
        }
    }
    for (int i = 0; l.heads_on && l.add_parts && g_original_catparts_prerender && i < want_count; ++i) {
        if (!missing[i] || !want_data[i]) {
            continue;
        }
        LiveHead* slot = nullptr;
        for (LiveHead& head : l.heads) {
            if (!head.renderer) {
                slot = &head;
                break;
            }
            if (head.wanted != now && (!slot || head.wanted < slot->wanted)) slot = &head;
        }
        if (!slot) {
            break;
        }
        LiveDropHead(*slot);
        void* renderer = LiveNewRenderer("REATHeadHolder");
        if (!renderer) {
            continue;
        }
        *slot = {};
        slot->id = want[i];
        slot->data = want_data[i];
        slot->renderer = renderer;
        slot->wanted = now;
        slot->made = now;
    }
    for (LiveHead& head : l.heads) {
        if (head.renderer && (!l.heads_on || now - head.wanted > kLiveHeadKeepMs)) {
            LiveDropHead(head);
        }
        if (head.renderer && !head.pos) {
            unsigned char* root = LiveRendererRoot(head.renderer);
            unsigned char* const* kids = root ? ClipChildren(root) : nullptr;
            if (kids && ClipChildCount(root) > 1 && IsReadableAddress(kids, 2 * sizeof(void*)) && kids[1] &&
                IsWritableAddress(kids[1], kDoMatrix + 6 * sizeof(float))) {
                head.pos = kids[1];
                SetClipVisible(head.pos, false);
            }
        }
        if (head.renderer && head.pos && !head.parts && head.data) {
            void* entity = nullptr;
            ReadAt(head.renderer, 0x18, &entity);
            GameString name;
            void* data = head.data;
            head.parts = entity && LiveGameString(&name, "xholder") ? l.add_parts(l.world, entity, &data, &name) : nullptr;
            if (!head.parts) {
                LiveDropHead(head);
                continue;
            }
            head.armed = true;
            LogOnce(&g_logged_live_head, kOwner, "house_rooms: a cat head was made for the menu");
        }
        if (head.renderer && head.pos && head.armed && !head.checked && now - head.made > 1000 &&
            !InterlockedCompareExchange(&g_logged_live_filled, 0, 0)) {
            head.checked = true;
            InterlockedExchange(&g_logged_live_filled, 1);
            unsigned char* const* inner = ClipChildren(head.pos);
            unsigned char* slot = ClipChildCount(head.pos) > 1 && inner && IsReadableAddress(inner, 2 * sizeof(void*))
                                      ? inner[1] : nullptr;
            const int kids = slot ? ClipChildCount(slot) : -1;
            void* part = nullptr;
            ReadAt(head.parts, 0x8C8, &part);
            int layer = 0, host_layer = 0;
            unsigned char visible = 0, slot_flags = 0, pos_flags = 0;
            ReadAt(head.renderer, kSwfRendererLayer, &layer);
            ReadAt(head.renderer, kSwfRendererVisible, &visible);
            if (SwfHost* host = SwfUiReadyHost(kSwfGen, kSwfScreenHouse)) ReadAt(host->renderer, kSwfRendererLayer, &host_layer);
            if (slot) ReadAt(slot, 8, &slot_flags);
            ReadAt(head.pos, 8, &pos_flags);
            const float* m = reinterpret_cast<const float*>(head.pos + kDoMatrix);
            char text[260];
            wsprintfA(text, "house_rooms: menu head check: slot children %d (1 = the game's part, 2 = still our box), head part %s, "
                      "layer %d (host %d), renderer visible %d, slot flags %02X, headpos flags %02X, headpos scale x1000 %d %d at %d %d",
                      kids, part ? "made" : "NONE", layer, host_layer, visible, slot_flags, pos_flags,
                      static_cast<int>(m[0] * 1000), static_cast<int>(m[1] * 1000), static_cast<int>(m[4]), static_cast<int>(m[5]));
            Log(kOwner, text);
        }
    }
}

void OverviewLiveBegin() {
    g_live.used[0] = g_live.used[1] = 0;
    for (LiveHead& head : g_live.heads) head.shown = false;
}

void LivePlace(unsigned char* clip, float scale, float x, float y) {
    SwfHost* host = SwfUiReadyHost(kSwfGen, kSwfScreenHouse);
    if (!host || !clip || !IsWritableAddress(clip + kDoMatrix, 6 * sizeof(float))) {
        return;
    }
    SwfUiLocalMatrix(*host, scale, 0.0f, 0.0f, scale, x, y, reinterpret_cast<float*>(clip + kDoMatrix));
    SetClipVisible(clip, true);
}

void LiveTint(unsigned char* clip, float r, float g, float b, float a) {
    if (!clip || !IsWritableAddress(clip + kSwfDoColor, 8 * sizeof(float))) {
        return;
    }
    float* col = reinterpret_cast<float*>(clip + kSwfDoColor);
    col[0] = r;
    col[1] = g;
    col[2] = b;
    col[3] = a;
    col[4] = col[5] = col[6] = col[7] = 0.0f;
}

bool OverviewLiveHead(long long id, float cx, float cy, float size) {
    OverviewLive& l = g_live;
    if (l.state != 1 || !l.heads_on) {
        return false;
    }
    for (LiveHead& head : l.heads) {
        if (!head.shown && head.renderer && head.id == id && head.pos && SwfRendererLive(head.renderer, l.world)) {
            LivePlace(head.pos, size / kLiveHeadArtPx, cx, cy);
            head.shown = true;
            return true;
        }
    }
    return false;
}

bool OverviewLiveIcon(int kind, const char* label, float x, float y, float size, bool disorder = false,
                      float pop = 0.0f) {
    OverviewLive& l = g_live;
    if (l.state != 1 || !l.root || !SwfRendererLive(l.holder, l.world) || l.used[kind] >= l.made[kind]) {
        return false;
    }
    LiveIcon& icon = l.icons[kind][l.used[kind]++];
    if (!TextEquals(icon.label, label)) {
        LiveIconLabel(icon.clip, label);
        lstrcpynA(icon.label, label, sizeof(icon.label));
    }
    const float grow = 1.0f + 0.16f * pop;
    const float draw_w = size * grow;
    const float ratio = kind == 0 ? (57.0f / 64.0f) : (42.0f / 64.0f);
    const float ox = x - (draw_w - size) * 0.5f;
    const float oy = y - (draw_w - size) * ratio * 0.5f;
    LivePlace(icon.clip, draw_w / kLiveIconArtPx, ox, oy);
    if (disorder) {
        LiveTint(icon.clip, 1.0f, 0.70f, 0.68f, 1.0f);
    } else {
        LiveTint(icon.clip, 1.0f, 1.0f, 1.0f, 1.0f);
    }
    icon.shown = true;
    return true;
}

void OverviewLiveEnd() {
    OverviewLive& l = g_live;
    if (l.state != 1) {
        return;
    }
    const bool holder_live = l.root && SwfRendererLive(l.holder, l.world);
    for (int kind = 0; kind < 2 && holder_live; ++kind) {
        for (int i = l.used[kind]; i < l.made[kind]; ++i) {
            LiveIcon& icon = l.icons[kind][i];
            if (icon.shown) {
                SetClipVisible(icon.clip, false);
                icon.shown = false;
            }
        }
    }
    for (LiveHead& head : l.heads) {
        if (head.renderer && head.pos && !head.shown && SwfRendererLive(head.renderer, l.world)) {
            SetClipVisible(head.pos, false);
        }
    }
}

void __fastcall Hook_CatPartsPrerender(void* parts) {
    if (g_live.world && SwfWorldOpen(g_live.world)) {
        for (const LiveHead& head : g_live.heads) {
            if (head.parts && head.parts == parts && head.renderer && SwfRendererLive(head.renderer, g_live.world)) {
                void* part = nullptr;
                if (!ReadAt(parts, 0x8C8, &part) || !part) {
                    return;
                }
                break;
            }
        }
    }
    g_original_catparts_prerender(parts);
}

void InstallMenuHeadGuard(const MewjectorApi& api, std::uintptr_t base) {
    if (!(PrologueMatches(base, kCatPartsPrerenderRva, kExpectedCatPartsPrerenderPrologue,
                          sizeof(kExpectedCatPartsPrerenderPrologue)) ||
          IsMewjectorHookEntry(base, kCatPartsPrerenderRva))) {
        Log(kOwner, "house_rooms: the cat parts drawing code didn't match; the menu shows no heads");
        return;
    }
    void* original = nullptr;
    if (api.install_hook(kCatPartsPrerenderRva, 0, reinterpret_cast<void*>(&Hook_CatPartsPrerender), &original, 30,
                         kOwner) && original) {
        g_original_catparts_prerender = reinterpret_cast<CatPartsPrerenderFn>(original);
    } else {
        Log(kOwner, "house_rooms: could not hook the cat parts drawing; the menu shows no heads");
    }
}
