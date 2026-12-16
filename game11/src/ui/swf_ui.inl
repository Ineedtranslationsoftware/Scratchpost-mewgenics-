#include "swf_ui_manifest.inl"

bool g_setting_swf_ui = true;

constexpr std::uint32_t kSwfNewEntityRva = 0x96B3E0;
constexpr unsigned char kExpectedSwfNewEntityPrologue[] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0xB0, 0x04, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xF9,
};
constexpr std::uint32_t kSwfAddRendererRva = 0x05A3D0;
constexpr unsigned char kExpectedSwfAddRendererPrologue[] = {
    0x40, 0x53, 0x55, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x80, 0xB9, 0xB0, 0x04, 0x00, 0x00, 0x00,
};
constexpr std::uint32_t kSwfSetLayerRva = 0x98CE00;
constexpr unsigned char kExpectedSwfSetLayerPrologue[] = {
    0x8B, 0x41, 0x54, 0x89, 0x51, 0x54,
};
constexpr std::uint32_t kSwfCreateClipRva = 0x9BB890;
constexpr unsigned char kExpectedSwfCreateClipPrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x56,
};
constexpr std::uint32_t kSwfTransformMatrixRva = 0x9B4C90;
constexpr unsigned char kExpectedSwfTransformMatrixPrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xDA, 0x48, 0x8D, 0x54, 0x24, 0x20,
};
constexpr std::uint32_t kSwfDestroyEntityRva = 0x94EBA0;
constexpr unsigned char kExpectedSwfDestroyEntityPrologue[] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x71, 0x18, 0x48, 0x85, 0xF6, 0x0F, 0x84, 0xFC,
};

using SwfNewEntityFn = void*(__fastcall*)(void* world);
using SwfAddRendererFn = void*(__fastcall*)(void* world, void* entity, const char* clip);
using SwfSetLayerFn = void(__fastcall*)(void* renderer, int layer);
using SwfCreateClipFn = unsigned char*(__fastcall*)(void* unused, GameString* name);
using SwfTransformMatrixFn = float*(__fastcall*)(void* transform, float* out);
using SwfDestroyEntityFn = void(__fastcall*)(void* component);

constexpr int kSwfDoFlags = 0x08;
constexpr int kSwfDoBounds = 0x50;
constexpr int kSwfDoMatrix = 0x60;
constexpr int kSwfDoColor = 0x78;
constexpr int kSwfClipSlotCap = 0xA8;
constexpr int kSwfClipSlotCount = 0xAC;
constexpr int kSwfClipSlots = 0xB0;
constexpr int kSwfClipDefinition = 0xD0;
constexpr int kSwfClipFrame = 0xD8;
constexpr int kSwfRendererTransform = 0x40;
constexpr int kSwfRendererVisible = 0x51;
constexpr int kSwfRendererLayer = 0x54;
constexpr int kSwfRendererCull = 0x7A;
constexpr int kSwfRendererSelfCull = 0x7B;
constexpr int kSwfRendererClip = 0x80;
constexpr int kSwfWorldClosing = 0x4B0;

enum SwfScreen { kSwfScreenBattle, kSwfScreenInventory, kSwfScreenLevelUp, kSwfScreenHouse, kSwfScreenNpcMap,
                 kSwfScreenCatMenu, kSwfScreenHouseFrame, kSwfScreenDebugConsole, kSwfScreenGround, kSwfScreenCount };
const char* const kSwfScreenNames[kSwfScreenCount] = {"CombatMenu", "PlaceholderInventoryScreen", "LevelUpPane",
                                                      "HouseStatusUI", "NPCMenu", "CatMenu", "HouseForeground",
                                                      "DebugConsole", "HouseEnvironmentForeground"};
constexpr int kSwfScreenCollar = kSwfScreenInventory;
enum SwfLayerBand { kSwfBandBoard, kSwfBandPanel, kSwfBandTop, kSwfBandCount };

struct SwfScreenRef {
    void* renderer;
    ULONGLONG seen;
    void* recent[4];
    int next;
};
SwfScreenRef g_swf_screens[kSwfScreenCount] = {};

struct SwfHost {
    int group, screen, band;
    void* world;
    void* renderer;
    unsigned char* root;
    unsigned char** copies;
    int* frame_now;
    unsigned char* shown;
    int pool;
    int state;
    int next;
    int shown_count;
    float units;
    float map[6];
    float inv[6];
    bool map_ok;
    bool wanted;
    int tries;
    ULONGLONG made;
    void* failed_world;
    bool map_logged;
};
constexpr int kMaxSwfHosts = 24;
SwfHost g_swf_hosts[kMaxSwfHosts] = {};

struct SwfUiEngine {
    int state;
    SwfNewEntityFn new_entity;
    SwfAddRendererFn add_renderer;
    SwfSetLayerFn set_layer;
    SwfCreateClipFn create_clip;
    SwfGotoFrameFn goto_frame;
    SwfTransformMatrixFn transform_matrix;
    SwfDestroyEntityFn destroy_entity;
    signed char symbol_ok[kSwfGroupCount];
};
SwfUiEngine g_swf = {};

int g_swf_group = -1;
int g_swf_screen = kSwfScreenBattle;
int g_swf_band = kSwfBandPanel;
bool g_swf_frame_open = false;
int g_swf_frame_width = 0, g_swf_frame_height = 0;
volatile LONG g_swf_logs = 0;
volatile LONG g_logged_swf_engine = 0;
volatile LONG g_swf_miss_logs = 0;

void SwfLog(const char* text) {
    if (InterlockedIncrement(&g_swf_logs) <= 80) {
        Log(kOwner, text);
    }
}

bool SwfUiEngineReady() {
    SwfUiEngine& e = g_swf;
    if (e.state == 0) {
        e.state = -1;
        if (g_game_base &&
            PrologueMatches(g_game_base, kSwfNewEntityRva, kExpectedSwfNewEntityPrologue,
                            sizeof(kExpectedSwfNewEntityPrologue)) &&
            PrologueMatches(g_game_base, kSwfAddRendererRva, kExpectedSwfAddRendererPrologue,
                            sizeof(kExpectedSwfAddRendererPrologue)) &&
            PrologueMatches(g_game_base, kSwfSetLayerRva, kExpectedSwfSetLayerPrologue,
                            sizeof(kExpectedSwfSetLayerPrologue)) &&
            PrologueMatches(g_game_base, kSwfCreateClipRva, kExpectedSwfCreateClipPrologue,
                            sizeof(kExpectedSwfCreateClipPrologue)) &&
            PrologueMatches(g_game_base, kSwfDestroyEntityRva, kExpectedSwfDestroyEntityPrologue,
                            sizeof(kExpectedSwfDestroyEntityPrologue)) &&
            PrologueMatches(g_game_base, kSwfGotoFrameRva, kExpectedSwfGotoFramePrologue,
                            sizeof(kExpectedSwfGotoFramePrologue)) &&
            PrologueMatches(g_game_base, kSwfTransformMatrixRva, kExpectedSwfTransformMatrixPrologue,
                            sizeof(kExpectedSwfTransformMatrixPrologue)) &&
            CameraAnchorReady()) {
            const std::uintptr_t b = g_game_base;
            e.new_entity = reinterpret_cast<SwfNewEntityFn>(b + kSwfNewEntityRva);
            e.add_renderer = reinterpret_cast<SwfAddRendererFn>(b + kSwfAddRendererRva);
            e.set_layer = reinterpret_cast<SwfSetLayerFn>(b + kSwfSetLayerRva);
            e.create_clip = reinterpret_cast<SwfCreateClipFn>(b + kSwfCreateClipRva);
            e.goto_frame = reinterpret_cast<SwfGotoFrameFn>(b + kSwfGotoFrameRva);
            e.transform_matrix = reinterpret_cast<SwfTransformMatrixFn>(b + kSwfTransformMatrixRva);
            e.destroy_entity = reinterpret_cast<SwfDestroyEntityFn>(b + kSwfDestroyEntityRva);
            e.state = 1;
        }
        LogOnce(&g_logged_swf_engine, kOwner,
                e.state > 0 ? "swf ui: engine calls found; screen pictures can be game clips"
                            : "swf ui: engine bytes did not match; screen pictures stay overlay drawing");
    }
    return e.state > 0;
}

bool SwfWorldOpen(void* world) {
    unsigned char closing = 1;
    return world && ReadAt(world, kSwfWorldClosing, &closing) && !closing;
}

void* SwfRendererWorld(void* renderer) {
    void* entity = nullptr;
    void* world = nullptr;
    return renderer && ReadAt(renderer, 0x18, &entity) && ReadAt(entity, 0x08, &world) ? world : nullptr;
}

bool SwfRendererLive(void* renderer, void* world) {
    void* const* items = nullptr;
    int count = 0;
    if (!renderer || !SwfWorldOpen(world) || !ComponentList(world, kRendererComponentType, &items, &count)) {
        return false;
    }
    for (int i = 0; i < count; ++i) {
        if (items[i] == renderer) {
            unsigned char dying = 1;
            return ReadAt(renderer, 0x0F, &dying) && !dying;
        }
    }
    return false;
}

void SwfUiSawScreen(int screen, void* renderer) {
    if (screen < 0 || screen >= kSwfScreenCount || !renderer) {
        return;
    }
    SwfScreenRef& s = g_swf_screens[screen];
    s.renderer = renderer;
    s.seen = GetTickCount64();
    if (screen != kSwfScreenBattle) {
        s.recent[s.next] = renderer;
        s.next = (s.next + 1) % 4;
    }
}

void SwfUiSawClip(void* renderer, const char* name) {
    if (std::strncmp(name, "HouseForeground", sizeof("HouseForeground") - 1) == 0 ||
        std::strncmp(name, "REATHouseForeground", sizeof("REATHouseForeground") - 1) == 0) {
        SwfUiSawScreen(kSwfScreenHouseFrame, renderer);
        return;
    }
    for (int screen = 1; screen < kSwfScreenCount; ++screen) {
        if (TextEquals(name, kSwfScreenNames[screen])) {
            SwfUiSawScreen(screen, renderer);
        }
    }
}

void* SwfScreenRenderer(int screen) {
    SwfScreenRef& s = g_swf_screens[screen];
    if (screen == kSwfScreenBattle) {
        return s.renderer && GetTickCount64() - s.seen <= 1500 ? s.renderer : nullptr;
    }
    void* best = nullptr;
    int best_layer = -1;
    for (void*& r : s.recent) {
        if (!r) continue;
        if (!SwfRendererLive(r, SwfRendererWorld(r))) {
            r = nullptr;
            continue;
        }
        int layer = 0;
        if (ReadAt(r, kSwfRendererLayer, &layer) && layer > best_layer) {
            best_layer = layer;
            best = r;
        }
    }
    s.renderer = best;
    return best;
}

bool NativeDebugConsoleOpen() {
    unsigned char visible = 0;
    const void* renderer = SwfScreenRenderer(kSwfScreenDebugConsole);
    return renderer && ReadAt(renderer, kSwfRendererVisible, &visible) && visible != 0;
}

SwfHost* SwfFindHost(int group, int screen, int band) {
    for (SwfHost& h : g_swf_hosts) {
        if (h.pool > 0 && h.group == group && h.screen == screen && h.band == band) {
            return &h;
        }
    }
    return nullptr;
}

void SwfForgetHost(SwfHost& h, bool destroy) {
    if (destroy && h.renderer && h.state > 0 && SwfRendererLive(h.renderer, h.world)) {
        g_swf.destroy_entity(h.renderer);
    }
    if (h.copies) HeapFree(GetProcessHeap(), 0, h.copies);
    if (h.frame_now) HeapFree(GetProcessHeap(), 0, h.frame_now);
    if (h.shown) HeapFree(GetProcessHeap(), 0, h.shown);
    h = {};
}

int SwfClipCount(const unsigned char* clip) {
    return static_cast<int>(*reinterpret_cast<const std::uint32_t*>(clip + kSwfClipSlotCount));
}

unsigned char* const* SwfClipSlots(const unsigned char* clip) {
    const std::uint32_t cap = *reinterpret_cast<const std::uint32_t*>(clip + kSwfClipSlotCap);
    return cap > 4 ? *reinterpret_cast<unsigned char* const* const*>(clip + kSwfClipSlots)
                   : reinterpret_cast<unsigned char* const*>(clip + kSwfClipSlots);
}

bool SwfSymbolLoaded(int group) {
    SwfUiEngine& e = g_swf;
    if (e.symbol_ok[group] == 0) {
        char lib[24];
        wsprintfA(lib, "%sLib", kSwfGroups[group].symbol);
        GameString name = {};
        InitGameString(&name, lib);
        unsigned char* probe = e.create_clip(nullptr, &name);
        e.symbol_ok[group] = probe ? 1 : -1;
        char text[160];
        wsprintfA(text, probe ? "swf ui: %s found" : "swf ui: %s not found (is its reatHud swf in swflist?); "
                                                    "its pictures stay overlay drawing",
                  kSwfGroups[group].symbol);
        SwfLog(text);
    }
    return e.symbol_ok[group] > 0;
}

void SwfLogLayers(void* world, int screen) {
    static volatile LONG logged = 0;
    void* const* items = nullptr;
    int count = 0;
    const LONG bit = 1L << screen;
    if ((InterlockedOr(&logged, bit) & bit) != 0 || !ComponentList(world, kRendererComponentType, &items, &count)) {
        return;
    }
    char head[96];
    wsprintfA(head, "swf ui: draw layers in the %s screen's world:", kSwfScreenNames[screen]);
    Log(kOwner, head);
    int layers[48];
    int layer_count = 0;
    for (int i = 0; i < count && layer_count < 48; ++i) {
        int layer = 0;
        if (!items[i] || !ReadAt(items[i], kSwfRendererLayer, &layer)) continue;
        bool seen = false;
        for (int k = 0; k < layer_count; ++k) seen = seen || layers[k] == layer;
        if (!seen) layers[layer_count++] = layer;
    }
    for (int k = 0; k < layer_count; ++k) {
        char text[400];
        int used = wsprintfA(text, "swf ui: layer %d:", layers[k]);
        int names = 0;
        for (int i = 0; i < count && used < 360; ++i) {
            int layer = 0;
            if (!items[i] || !ReadAt(items[i], kSwfRendererLayer, &layer) || layer != layers[k]) continue;
            char name[40] = {};
            if (!StdStringReadValue(static_cast<char*>(items[i]) + 0xA8, name, sizeof(name)) || !name[0]) continue;
            if (++names > 8) {
                used += wsprintfA(text + used, " ...");
                break;
            }
            used += wsprintfA(text + used, " %s", name);
        }
        Log(kOwner, text);
    }
}

unsigned long long SwfLayerCameras(void* world, int layer) {
    int count = 0;
    void* const* cameras = nullptr;
    if (layer < 0 || layer > 4096 || !ComponentList(world, kCameraComponentType, &cameras, &count)) {
        return 0;
    }
    unsigned long long set = 0;
    for (int i = 0; i < count && i < 64; ++i) {
        const unsigned int* bits = nullptr;
        if (!ComponentActive(cameras[i]) || !ReadAt(cameras[i], 0xC8, &bits) ||
            !IsReadableAddress(bits + (layer >> 5), sizeof(unsigned int))) {
            continue;
        }
        if ((bits[layer >> 5] >> (layer & 31)) & 1u) {
            set |= 1ULL << i;
        }
    }
    return set;
}

void SwfUiMakeHosts(int screen) {
    if (!g_setting_swf_ui || !SwfUiEngineReady()) {
        return;
    }
    void* ref = SwfScreenRenderer(screen);
    void* world = SwfRendererWorld(ref);
    int ref_layer = 0;
    if (!ref || !SwfWorldOpen(world) || !ReadAt(ref, kSwfRendererLayer, &ref_layer)) {
        return;
    }
    for (SwfHost& h : g_swf_hosts) {
        if (h.pool <= 0 || h.screen != screen || h.state != 0 || !h.wanted) {
            continue;
        }
        if (++h.tries > 3 || !SwfSymbolLoaded(h.group)) {
            h.state = -1;
            h.failed_world = world;
            continue;
        }
        const int band_offset = h.band == kSwfBandBoard ? -1 : (h.band == kSwfBandTop ? 2 : 1);
        const unsigned long long ref_cameras = SwfLayerCameras(world, ref_layer);
        int layer = ref_layer;
        for (int step = band_offset; step != 0; step += step > 0 ? -1 : 1) {
            const int want = ref_layer + step + kSwfGroups[h.group].layer_offset;
            if (ref_cameras && SwfLayerCameras(world, want) == ref_cameras) {
                layer = want;
                break;
            }
        }
        if (screen == kSwfScreenHouseFrame) {
            const int below[] = {8, 7, 5, 4, 3, 2, 1};
            layer = ref_layer;
            for (int step : below) {
                if (ref_cameras && SwfLayerCameras(world, ref_layer - step) == ref_cameras) {
                    layer = ref_layer - step;
                    break;
                }
            }
            if (layer == 10) {
                void* const* items = nullptr;
                int count = 0;
                bool has_room_bg = false;
                if (ComponentList(world, kRendererComponentType, &items, &count)) {
                    for (int i = 0; i < count; ++i) {
                        int item_layer = -1;
                        if (items[i] && ComponentActive(items[i]) &&
                            ReadAt(items[i], kSwfRendererLayer, &item_layer) && item_layer == 10) {
                            has_room_bg = true;
                            break;
                        }
                    }
                }
                if (!has_room_bg) {
                    --h.tries;
                    continue;
                }
            }
            char text[160];
            wsprintfA(text, layer < ref_layer ? "swf ui: house doors / ladders on layer %d (the frame's %d)"
                                              : "swf ui: no layer under the frame (%d) is drawn by its camera; doors / ladders off",
                      layer < ref_layer ? layer : ref_layer, ref_layer);
            SwfLog(text);
            if (layer >= ref_layer) {
                h.state = -1;
                h.failed_world = world;
                continue;
            }
        }
        void* entity = g_swf.new_entity(world);
        void* renderer = entity ? g_swf.add_renderer(world, entity, kSwfGroups[h.group].symbol) : nullptr;
        if (!renderer) {
            SwfLog("swf ui: the game made no renderer for a host clip; tried again later");
            continue;
        }
        g_swf.set_layer(renderer, layer);
        unsigned char* r = static_cast<unsigned char*>(renderer);
        if (IsWritableAddress(r + kSwfRendererVisible, 1)) {
            r[kSwfRendererVisible] = 0;
        }
        if (IsWritableAddress(r + kSwfRendererCull, 2)) {
            r[kSwfRendererCull] = 0;
            r[kSwfRendererSelfCull] = 0;
        }
        SwfLogLayers(world, screen);
        h.world = world;
        h.renderer = renderer;
        h.state = 1;
        h.made = GetTickCount64();
        int got_layer = 0;
        ReadAt(renderer, kSwfRendererLayer, &got_layer);
        char text[200];
        wsprintfA(text, "swf ui: %s made on the %s screen (layer %d, the screen's %d)", kSwfGroups[h.group].symbol,
                  kSwfScreenNames[screen], got_layer, ref_layer);
        SwfLog(text);
    }
}

void SwfGiveUp(SwfHost& h) {
    if (h.renderer && SwfRendererLive(h.renderer, h.world)) {
        g_swf.destroy_entity(h.renderer);
    }
    if (h.copies) HeapFree(GetProcessHeap(), 0, h.copies);
    if (h.frame_now) HeapFree(GetProcessHeap(), 0, h.frame_now);
    if (h.shown) HeapFree(GetProcessHeap(), 0, h.shown);
    h.copies = nullptr;
    h.frame_now = nullptr;
    h.shown = nullptr;
    h.failed_world = h.world;
    h.renderer = nullptr;
    h.root = nullptr;
    h.state = -1;
}

bool SwfHostIntact(const SwfHost& h) {
    unsigned char* root = nullptr;
    if (!ReadAt(h.renderer, kSwfRendererClip, &root) || root != h.root || !IsReadableAddress(root, kSwfClipFrame + 4) ||
        SwfClipCount(root) < h.pool + 1) {
        return false;
    }
    unsigned char* const* slots = SwfClipSlots(root);
    if (!IsReadableAddress(slots, sizeof(void*) * 2) || slots[1] != h.copies[0]) {
        return false;
    }
    char name[24] = {};
    return StdStringReadValue(static_cast<char*>(h.renderer) + 0xA8, name, sizeof(name)) &&
           TextEquals(name, kSwfGroups[h.group].symbol);
}

bool SwfHostReady(SwfHost& h) {
    if (h.state == 2) {
        return true;
    }
    if (h.state != 1) {
        return false;
    }
    unsigned char* root = nullptr;
    if (!ReadAt(h.renderer, kSwfRendererClip, &root) || !root || !IsReadableAddress(root, kSwfClipFrame + 4)) {
        return false;
    }
    const int count = SwfClipCount(root);
    unsigned char* const* slots = SwfClipSlots(root);
    if (count < h.pool + 1 || !IsReadableAddress(slots, sizeof(void*) * (h.pool + 1))) {
        if (count > 0 && GetTickCount64() - h.made > 3000) {
            char text[160];
            wsprintfA(text, "swf ui: %s has %d slots, wanted %d; given up", kSwfGroups[h.group].symbol, count,
                      h.pool + 1);
            SwfLog(text);
            SwfGiveUp(h);
        }
        return false;
    }
    h.copies = static_cast<unsigned char**>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(void*) * h.pool));
    h.frame_now = static_cast<int*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(int) * h.pool));
    h.shown = static_cast<unsigned char*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, h.pool));
    if (!h.copies || !h.frame_now || !h.shown) {
        SwfGiveUp(h);
        return false;
    }
    if (IsWritableAddress(root + kSwfDoFlags, 2)) {
        root[kSwfDoFlags] &= static_cast<unsigned char>(~0x03);
        root[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
    }
    if (IsWritableAddress(root + kSwfDoBounds, 4 * sizeof(float))) {
        float* b = reinterpret_cast<float*>(root + kSwfDoBounds);
        b[0] = -1e6f; b[1] = 1e6f; b[2] = -1e6f; b[3] = 1e6f;
    }
    for (int i = 0; i < h.pool; ++i) {
        unsigned char* c = slots[i + 1];
        if (!c || !IsWritableAddress(c, kSwfClipFrame + 4)) {
            SwfLog("swf ui: a host copy is missing; given up");
            SwfGiveUp(h);
            return false;
        }
        h.copies[i] = c;
        c[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
        if (*reinterpret_cast<const int*>(c + kSwfClipFrame) != 0) {
            g_swf.goto_frame(c, 0);
            c[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
        }
        c[kSwfDoFlags] &= static_cast<unsigned char>(~(0x20 | 0x03));
        h.frame_now[i] = 0;
    }
    const float tx = reinterpret_cast<const float*>(h.copies[0] + kSwfDoMatrix)[4];
    h.units = tx > 50.0f ? 20.0f : 1.0f;
    h.root = root;
    unsigned char* r = static_cast<unsigned char*>(h.renderer);
    if (IsWritableAddress(r + kSwfRendererCull, 2)) {
        r[kSwfRendererCull] = 0;
        r[kSwfRendererSelfCull] = 0;
    }
    r[kSwfRendererVisible] = 1;
    h.state = 2;
    char text[200];
    wsprintfA(text, "swf ui: %s ready, %d copies, matrix unit %d (copy x read %d/100, flags %02X %02X)",
              kSwfGroups[h.group].symbol, h.pool, static_cast<int>(h.units), static_cast<int>(tx * 100),
              h.copies[0][kSwfDoFlags], h.copies[0][kSwfDoPlayFlags]);
    SwfLog(text);
    return true;
}

bool SwfEngineMap(void* renderer, int width, int height, float* m) {
    void* transform = nullptr;
    if (!ReadAt(renderer, kSwfRendererTransform, &transform) || !transform ||
        !IsReadableAddress(static_cast<char*>(transform) + 0x80, 0x40)) {
        return false;
    }
    int cameras = 0;
    void* camera = CameraForRenderer(renderer, &cameras);
    if (!camera) {
        return false;
    }
    alignas(16) float t[16] = {};
    alignas(16) float c[16] = {};
    g_swf.transform_matrix(transform, t);
    g_camera_matrix(camera, c);
    const float pts[3][2] = {{0.0f, 0.0f}, {100.0f, 0.0f}, {0.0f, 100.0f}};
    float out[3][2] = {};
    for (int i = 0; i < 3; ++i) {
        const float x = pts[i][0], y = pts[i][1];
        const float wx = t[0] * x + t[4] * y + t[12];
        const float wy = t[1] * x + t[5] * y + t[13];
        const float wz = t[2] * x + t[6] * y + t[14];
        float w = c[3] * wx + c[7] * wy + c[11] * wz + c[15];
        if (w == 0.0f) w = 1.0f;
        const float vx = (c[0] * wx + c[4] * wy + c[8] * wz + c[12]) / w;
        const float vy = (c[1] * wx + c[5] * wy + c[9] * wz + c[13]) / w;
        float scale = 0.0f;
        if (!VirtualToWindow(vx, vy, width, height, &out[i][0], &out[i][1], &scale)) {
            return false;
        }
    }
    m[0] = (out[1][0] - out[0][0]) / 100.0f;
    m[1] = (out[1][1] - out[0][1]) / 100.0f;
    m[2] = (out[2][0] - out[0][0]) / 100.0f;
    m[3] = (out[2][1] - out[0][1]) / 100.0f;
    m[4] = out[0][0];
    m[5] = out[0][1];
    const float det = m[0] * m[3] - m[1] * m[2];
    return det > 1e-8f && det < 1e8f && m[4] == m[4] && m[5] == m[5];
}

void SwfInvert(const float* m, float* inv) {
    const float det = m[0] * m[3] - m[1] * m[2];
    const float k = det != 0.0f ? 1.0f / det : 0.0f;
    inv[0] = m[3] * k;
    inv[1] = -m[1] * k;
    inv[2] = -m[2] * k;
    inv[3] = m[0] * k;
    inv[4] = -(inv[0] * m[4] + inv[2] * m[5]);
    inv[5] = -(inv[1] * m[4] + inv[3] * m[5]);
}

bool (*g_swf_house_world_to_window)(double wx, double wy, float* x, float* y) = nullptr;

void SwfComputeMap(SwfHost& h, int width, int height) {
    if (h.screen == kSwfScreenHouseFrame) {
        const float world[6] = {1.0f / h.units, 0.0f, 0.0f, 1.0f / h.units, 0.0f, 0.0f};
        MemoryCopyBytes(h.map, world, sizeof(h.map));
        SwfInvert(h.map, h.inv);
        h.map_ok = true;
        return;
    }
    const GameView v = GameViewBox(width, height);
    const float stage[6] = {v.w / 1280.0f / h.units, 0.0f, 0.0f, v.h / 720.0f / h.units, v.x, v.y};
    MemoryCopyBytes(h.map, stage, sizeof(h.map));
    SwfInvert(h.map, h.inv);
    h.map_ok = true;
    if (!h.map_logged) {
        h.map_logged = true;
        float engine[6] = {};
        const bool engine_ok = SwfEngineMap(h.renderer, width, height, engine);
        float screen[6] = {};
        void* ref = SwfScreenRenderer(h.screen);
        const bool screen_ok = ref && SwfEngineMap(ref, width, height, screen);
        int layer = 0, ref_layer = 0;
        ReadAt(h.renderer, kSwfRendererLayer, &layer);
        if (ref) ReadAt(ref, kSwfRendererLayer, &ref_layer);
        char more[200];
        wsprintfA(more, "swf ui:   layer %d (screen %d); the screen's own camera route %d: [%d %d %d %d %d %d]", layer,
                  ref_layer, screen_ok ? 1 : 0, static_cast<int>(screen[0] * 1000), static_cast<int>(screen[1] * 1000),
                  static_cast<int>(screen[2] * 1000), static_cast<int>(screen[3] * 1000),
                  static_cast<int>(screen[4] * 1000), static_cast<int>(screen[5] * 1000));
        char text[300];
        wsprintfA(text, "swf ui: %s on the %s screen, map x1000 [%d %d %d %d %d %d] (camera route %d: [%d %d %d %d %d %d]) "
                  "window %dx%d", kSwfGroups[h.group].symbol, kSwfScreenNames[h.screen],
                  static_cast<int>(stage[0] * 1000), static_cast<int>(stage[1] * 1000), static_cast<int>(stage[2] * 1000),
                  static_cast<int>(stage[3] * 1000), static_cast<int>(stage[4] * 1000), static_cast<int>(stage[5] * 1000),
                  engine_ok ? 1 : 0, static_cast<int>(engine[0] * 1000), static_cast<int>(engine[1] * 1000),
                  static_cast<int>(engine[2] * 1000), static_cast<int>(engine[3] * 1000),
                  static_cast<int>(engine[4] * 1000), static_cast<int>(engine[5] * 1000), width, height);
        SwfLog(text);
        SwfLog(more);
    }
}

SwfHost* SwfCurrentHost() {
    if (!g_swf_frame_open || g_swf_group < 0 || g_swf_group >= kSwfGroupCount || !g_setting_swf_ui ||
        g_swf.state < 0 || g_overlay_clip_count > 0) {
        return nullptr;
    }
    void* ref = SwfScreenRenderer(g_swf_screen);
    if (!ref) {
        return nullptr;
    }
    SwfHost* h = SwfFindHost(g_swf_group, g_swf_screen, g_swf_band);
    if (!h) {
        for (SwfHost& free_slot : g_swf_hosts) {
            if (free_slot.pool <= 0) {
                free_slot = {};
                free_slot.group = g_swf_group;
                free_slot.screen = g_swf_screen;
                free_slot.band = g_swf_band;
                free_slot.pool = kSwfGroups[g_swf_group].pool;
                h = &free_slot;
                break;
            }
        }
        if (!h) {
            return nullptr;
        }
    }
    h->wanted = true;
    if (h->state == 2 && SwfRendererWorld(ref) != h->world) {
        return nullptr;
    }
    if (h->state == 2 && !h->map_ok) {
        SwfComputeMap(*h, g_swf_frame_width, g_swf_frame_height);
    }
    return h->state == 2 && h->map_ok ? h : nullptr;
}

void SwfUiFrameBegin(int width, int height) {
    g_swf_frame_open = true;
    g_swf_frame_width = width;
    g_swf_frame_height = height;
    g_swf_group = -1;
    for (int screen = 1; screen < kSwfScreenCount && width > 0; ++screen) {
        SwfUiMakeHosts(screen);
    }
    bool remake_house_frame = false;
    for (SwfHost& h : g_swf_hosts) {
        if (h.pool <= 0) {
            continue;
        }
        h.wanted = false;
        h.next = 0;
        h.map_ok = false;
        void* ref = SwfScreenRenderer(h.screen);
        if (h.state < 0) {
            if (ref && SwfRendererWorld(ref) != h.failed_world) {
                SwfForgetHost(h, false);
            }
            continue;
        }
        if (h.state == 0) {
            continue;
        }
        const bool fresh = h.state == 1 && GetTickCount64() - h.made < 3000;
        if (!fresh && !SwfRendererLive(h.renderer, h.world)) {
            SwfForgetHost(h, false);
            continue;
        }
        if (h.state == 2 && !SwfHostIntact(h)) {
            SwfLog("swf ui: a host's clip is not the one it was; forgotten");
            SwfForgetHost(h, false);
            continue;
        }
        if (h.state == 2) {
            unsigned char* r = static_cast<unsigned char*>(h.renderer);
            if (IsWritableAddress(r + kSwfRendererCull, 2)) {
                r[kSwfRendererCull] = 0;
                r[kSwfRendererSelfCull] = 0;
            }
            if (IsWritableAddress(h.root + kSwfDoFlags, 1)) {
                h.root[kSwfDoFlags] &= static_cast<unsigned char>(~0x03);
            }
            if (h.screen == kSwfScreenHouseFrame && IsWritableAddress(r + kSwfRendererVisible, 1)) {
                r[kSwfRendererVisible] = 1;
            }
        }
        if (h.state == 2 && h.screen == kSwfScreenHouseFrame) {
            int host_layer = 0;
            void* const* items = nullptr;
            int count = 0;
            if (ReadAt(h.renderer, kSwfRendererLayer, &host_layer) && host_layer == 10 &&
                ComponentList(h.world, kRendererComponentType, &items, &count)) {
                bool past_self = false, behind_new_bg = false;
                for (int i = 0; i < count; ++i) {
                    if (items[i] == h.renderer) {
                        past_self = true;
                        continue;
                    }
                    int item_layer = -1;
                    if (past_self && items[i] && ComponentActive(items[i]) &&
                        ReadAt(items[i], kSwfRendererLayer, &item_layer) && item_layer == 10) {
                        behind_new_bg = true;
                        break;
                    }
                }
                if (behind_new_bg) {
                    const int group = h.group, screen = h.screen, band = h.band, pool = h.pool;
                    SwfForgetHost(h, true);
                    h.group = group;
                    h.screen = screen;
                    h.band = band;
                    h.pool = pool;
                    h.wanted = true;
                    remake_house_frame = true;
                    continue;
                }
            }
        }
        if (ref && SwfRendererWorld(ref) != h.world) {
            SwfForgetHost(h, true);
            continue;
        }
        if (h.state == 1) {
            SwfHostReady(h);
        }
    }
    if (remake_house_frame && width > 0) {
        SwfUiMakeHosts(kSwfScreenHouseFrame);
    }
}

void SwfUiFrameEnd() {
    for (SwfHost& h : g_swf_hosts) {
        if (h.pool <= 0 || h.state != 2) {
            continue;
        }
        const int last = h.shown_count;
        for (int i = h.next; i < last && i < h.pool; ++i) {
            if (h.shown[i]) {
                h.copies[i][kSwfDoFlags] &= static_cast<unsigned char>(~0x20);
                h.shown[i] = 0;
            }
        }
        h.shown_count = h.next;
    }
    g_swf_frame_open = false;
    g_swf_group = -1;
}

void SwfUiUse(int group, int screen = kSwfScreenBattle, int band = kSwfBandPanel) {
    g_swf_group = group;
    g_swf_screen = screen;
    g_swf_band = band;
}

void SwfUiDone() {
    g_swf_group = -1;
}

int SwfUiSuspend() {
    const int group = g_swf_group;
    g_swf_group = -1;
    return group;
}

void SwfUiResume(int group) {
    g_swf_group = group;
}

void SwfOverlayPoint(float* x, float* y) {
    if (g_card_flip_scale != 1.0f) *x = g_card_flip_pivot + (*x - g_card_flip_pivot) * g_card_flip_scale;
    const OverlaySway& w = g_overlay_sway;
    if (w.on) {
        const float dx = *x - w.px;
        const float dy = *y - w.py;
        *x = w.px + dx * w.c - dy * w.s;
        *y = w.py + dx * w.s + dy * w.c;
    }
}

bool SwfShow(SwfHost& h, int frame, float wa, float wb, float wc, float wd, float wtx, float wty, OverlayColor c) {
    if (h.next >= h.pool) {
        if (InterlockedIncrement(&g_swf_miss_logs) <= 20) {
            char text[120];
            wsprintfA(text, "swf ui: %s ran out of copies (%d)", kSwfGroups[h.group].symbol, h.pool);
            Log(kOwner, text);
        }
        return false;
    }
    const int i = h.next++;
    unsigned char* copy = h.copies[i];
    if (h.frame_now[i] != frame) {
        g_swf.goto_frame(copy, frame);
        h.frame_now[i] = frame;
    }
    copy[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
    const float* n = h.inv;
    const float u = 1.0f / h.units;
    const float a = (n[0] * wa + n[2] * wb) * u;
    const float b = (n[1] * wa + n[3] * wb) * u;
    const float cc = (n[0] * wc + n[2] * wd) * u;
    const float d = (n[1] * wc + n[3] * wd) * u;
    const float tx = n[0] * wtx + n[2] * wty + n[4];
    const float ty = n[1] * wtx + n[3] * wty + n[5];
    float* m = reinterpret_cast<float*>(copy + kSwfDoMatrix);
    m[0] = a;
    m[1] = d;
    m[2] = b;
    m[3] = cc;
    m[4] = tx;
    m[5] = ty;
    float* col = reinterpret_cast<float*>(copy + kSwfDoColor);
    col[0] = c.r * g_overlay_tint.r;
    col[1] = c.g * g_overlay_tint.g;
    col[2] = c.b * g_overlay_tint.b;
    col[3] = c.a * g_overlay_alpha;
    col[4] = col[5] = col[6] = col[7] = 0.0f;
    copy[kSwfDoFlags] = static_cast<unsigned char>((copy[kSwfDoFlags] & ~0x03) | 0x60);
    h.shown[i] = 1;
    return true;
}

bool SwfSolve(const float* lx, const float* ly, const float* wx, const float* wy, float* out) {
    const float dx1 = lx[1] - lx[0], dy1 = ly[1] - ly[0];
    const float dx2 = lx[2] - lx[0], dy2 = ly[2] - ly[0];
    const float det = dx1 * dy2 - dx2 * dy1;
    if (det > -1e-9f && det < 1e-9f) {
        return false;
    }
    const float ex1 = wx[1] - wx[0], ex2 = wx[2] - wx[0];
    const float ey1 = wy[1] - wy[0], ey2 = wy[2] - wy[0];
    out[0] = (ex1 * dy2 - ex2 * dy1) / det;
    out[2] = (ex2 * dx1 - ex1 * dx2) / det;
    out[1] = (ey1 * dy2 - ey2 * dy1) / det;
    out[3] = (ey2 * dx1 - ey1 * dx2) / det;
    out[4] = wx[0] - out[0] * lx[0] - out[2] * ly[0];
    out[5] = wy[0] - out[1] * lx[0] - out[3] * ly[0];
    return true;
}

bool SwfSameColor(const OverlayColor& a, const OverlayColor& b) {
    return std::fabs(a.r - b.r) < 0.004f && std::fabs(a.g - b.g) < 0.004f && std::fabs(a.b - b.b) < 0.004f &&
           std::fabs(a.a - b.a) < 0.004f;
}

int SwfCompare(const char* a, const char* b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return static_cast<int>(static_cast<unsigned char>(*a)) - static_cast<int>(static_cast<unsigned char>(*b));
}

const SwfImageDef* SwfFindImage(int group, const char* path) {
    const SwfGroupDef& g = kSwfGroups[group];
    int lo = g.first_image, hi = g.first_image + g.image_count - 1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const int cmp = SwfCompare(kSwfImages[mid].path, path);
        if (cmp == 0) return &kSwfImages[mid];
        if (cmp < 0) lo = mid + 1; else hi = mid - 1;
    }
    return nullptr;
}

void SwfMissLog(const char* what, const char* path, float u0, float v0, float u1, float v1) {
    if (InterlockedIncrement(&g_swf_miss_logs) > 40) {
        return;
    }
    char text[260];
    wsprintfA(text, "swf ui: %s left to the overlay: %s uv x1000 %d,%d .. %d,%d (group %s)", what, path ? path : "?",
              static_cast<int>(u0 * 1000), static_cast<int>(v0 * 1000), static_cast<int>(u1 * 1000),
              static_cast<int>(v1 * 1000), g_swf_group >= 0 ? kSwfGroups[g_swf_group].symbol : "-");
    Log(kOwner, text);
}

int SwfFindCell(const SwfImageDef* img, float u0, float v0, float u1, float v1, float* bx, float* by, float* bw,
                float* bh) {
    const float umin = u0 < u1 ? u0 : u1, umax = u0 < u1 ? u1 : u0;
    const float vmin = v0 < v1 ? v0 : v1, vmax = v0 < v1 ? v1 : v0;
    if (img->cols > 0) {
        const float fc = umin * img->cols, fr = vmin * img->rows;
        const int col = static_cast<int>(std::floor(fc + 0.5f));
        const int row = static_cast<int>(std::floor(fr + 0.5f));
        const float eps = 0.02f;
        if (col < 0 || row < 0 || col >= img->cols || row >= img->rows || std::fabs(fc - col) > eps ||
            std::fabs(fr - row) > eps || std::fabs(umax * img->cols - (col + 1)) > eps ||
            std::fabs(vmax * img->rows - (row + 1)) > eps) {
            return -1;
        }
        *bw = img->width / img->cols;
        *bh = img->height / img->rows;
        *bx = col * *bw;
        *by = row * *bh;
        return row * img->cols + col;
    }
    const float x0 = umin * img->width, x1 = umax * img->width;
    const float y0 = vmin * img->height, y1 = vmax * img->height;
    for (int i = 0; i < img->box_count; ++i) {
        const float* b = kSwfBoxes + (img->first_box + i) * 4;
        if (std::fabs(b[0] - x0) < 0.6f && std::fabs(b[1] - y0) < 0.6f && std::fabs(b[0] + b[2] - x1) < 0.6f &&
            std::fabs(b[1] + b[3] - y1) < 0.6f) {
            *bx = b[0];
            *by = b[1];
            *bw = b[2];
            *bh = b[3];
            return i;
        }
    }
    return -1;
}

bool SwfUiImageQuad(const OverlayImage* image, OverlayPoint tl, OverlayPoint tr, OverlayPoint br, OverlayPoint bl) {
    if (!image || g_overlay_clip_count > 0) {
        return false;
    }
    SwfHost* h = SwfCurrentHost();
    if (!h) {
        return false;
    }
    const SwfImageDef* img = SwfFindImage(h->group, image->path);
    if (!img || !SwfSameColor(tl.c, tr.c) || !SwfSameColor(tl.c, br.c) || !SwfSameColor(tl.c, bl.c)) {
        SwfMissLog(img ? "a shaded picture" : "a picture not in the swf", image->path, tl.u, tl.v, br.u, br.v);
        return false;
    }
    float bx = 0, by = 0, bw = 0, bh = 0;
    const int cell = SwfFindCell(img, tl.u, tl.v, br.u, br.v, &bx, &by, &bw, &bh);
    if (cell < 0) {
        SwfMissLog("a part of a cell", image->path, tl.u, tl.v, br.u, br.v);
        return false;
    }
    OverlayPoint p[3] = {tl, tr, bl};
    float lx[3], ly[3], wx[3], wy[3];
    for (int i = 0; i < 3; ++i) {
        lx[i] = p[i].u * img->width - bx;
        ly[i] = p[i].v * img->height - by;
        wx[i] = p[i].x;
        wy[i] = p[i].y;
        SwfOverlayPoint(&wx[i], &wy[i]);
    }
    float m[6];
    if (!SwfSolve(lx, ly, wx, wy, m)) {
        return true;
    }
    if (!SwfShow(*h, img->first_frame + cell, m[0], m[1], m[2], m[3], m[4], m[5], tl.c)) {
        return false;
    }
    if (g_mod_ui_measuring) {
        float ex = br.x, ey = br.y;
        SwfOverlayPoint(&ex, &ey);
        for (int i = 0; i < 3; ++i) ModUiExtend(wx[i], wy[i]);
        ModUiExtend(ex, ey);
    }
    return true;
}

bool SwfUiCell(const char* path, int cell, float x, float y, float w, float h_px, OverlayColor c) {
    SwfHost* h = SwfCurrentHost();
    if (!h) {
        return false;
    }
    const SwfImageDef* img = SwfFindImage(h->group, path);
    const int cells = img ? (img->cols > 0 ? img->cols * img->rows : img->box_count) : 0;
    if (!img || cell < 0 || cell >= cells) {
        return false;
    }
    const float bw = img->cols > 0 ? img->width / img->cols : kSwfBoxes[(img->first_box + cell) * 4 + 2];
    const float bh = img->cols > 0 ? img->height / img->rows : kSwfBoxes[(img->first_box + cell) * 4 + 3];
    float wx[3] = {x, x + w, x}, wy[3] = {y, y, y + h_px};
    for (int i = 0; i < 3; ++i) SwfOverlayPoint(&wx[i], &wy[i]);
    const float lx[3] = {0.0f, bw, 0.0f}, ly[3] = {0.0f, 0.0f, bh};
    float m[6];
    if (!SwfSolve(lx, ly, wx, wy, m)) {
        return true;
    }
    if (!SwfShow(*h, img->first_frame + cell, m[0], m[1], m[2], m[3], m[4], m[5], c)) {
        return false;
    }
    if (g_mod_ui_measuring) {
        for (int i = 0; i < 3; ++i) ModUiExtend(wx[i], wy[i]);
        ModUiExtend(wx[1] + wx[2] - wx[0], wy[1] + wy[2] - wy[0]);
    }
    return true;
}

bool SwfUiActive() {
    return SwfCurrentHost() != nullptr;
}

bool SwfUiPrim(int frame, float x0, float y0, float x1, float y1, float x2, float y2, OverlayColor c) {
    SwfHost* h = SwfCurrentHost();
    if (!h || frame <= 0 || g_overlay_clip_count > 0) {
        return false;
    }
    float wx[3] = {x0, x1, x2}, wy[3] = {y0, y1, y2};
    for (int i = 0; i < 3; ++i) SwfOverlayPoint(&wx[i], &wy[i]);
    const float lx[3] = {0.0f, kSwfPrimSize, 0.0f}, ly[3] = {0.0f, 0.0f, kSwfPrimSize};
    float m[6];
    if (!SwfSolve(lx, ly, wx, wy, m)) {
        return true;
    }
    if (!SwfShow(*h, frame, m[0], m[1], m[2], m[3], m[4], m[5], c)) {
        return false;
    }
    if (g_mod_ui_measuring) {
        for (int i = 0; i < 3; ++i) ModUiExtend(wx[i], wy[i]);
        ModUiExtend(wx[1] + wx[2] - wx[0], wy[1] + wy[2] - wy[0]);
    }
    return true;
}

bool SwfHasRoom(const SwfHost& h, int n) {
    return h.next + n <= h.pool;
}

bool SwfUiFade(const SwfGroupDef& g, int ramp, float x0, float y0, float x1, float y1, float x2, float y2,
               OverlayColor lo, OverlayColor hi) {
    if (lo.a > 0.0f && !SwfUiPrim(g.white, x0, y0, x1, y1, x2, y2, lo)) return false;
    const float k = lo.a >= 0.999f ? 1.0f : (hi.a - lo.a) / (1.0f - lo.a);
    if (k <= 0.0f) return true;
    return SwfUiPrim(ramp, x0, y0, x1, y1, x2, y2, {hi.r, hi.g, hi.b, k > 1.0f ? 1.0f : k});
}

bool SwfUiColorQuad(float x0, float y0, OverlayColor c0, float x1, float y1, OverlayColor c1, float x2, float y2,
                    OverlayColor c2, float x3, float y3, OverlayColor c3) {
    SwfHost* h = SwfCurrentHost();
    if (!h || !SwfHasRoom(*h, 2)) {
        return false;
    }
    if (std::fabs(x0 + x2 - x1 - x3) > 0.75f || std::fabs(y0 + y2 - y1 - y3) > 0.75f) {
        return false;
    }
    const SwfGroupDef& g = kSwfGroups[h->group];
    if (SwfSameColor(c0, c1) && SwfSameColor(c0, c2) && SwfSameColor(c0, c3)) {
        return c0.a <= 0.0f || SwfUiPrim(g.white, x0, y0, x1, y1, x3, y3, c0);
    }
    if (SwfSameColor(c0, c3) && SwfSameColor(c1, c2)) {
        if (c0.a <= c1.a) return SwfUiFade(g, g.gradx, x0, y0, x1, y1, x3, y3, c0, c1);
        return SwfUiFade(g, g.gradx, x1, y1, x0, y0, x2, y2, c1, c0);
    }
    if (SwfSameColor(c0, c1) && SwfSameColor(c3, c2)) {
        if (c0.a <= c3.a) return SwfUiFade(g, g.grady, x0, y0, x1, y1, x3, y3, c0, c3);
        return SwfUiFade(g, g.grady, x3, y3, x2, y2, x0, y0, c3, c0);
    }
    return false;
}

bool SwfUiTriangle(float ax, float ay, float bx, float by, float cx, float cy, OverlayColor c) {
    SwfHost* h = SwfCurrentHost();
    if (!h) {
        return false;
    }
    return c.a <= 0.0f || SwfUiPrim(kSwfGroups[h->group].tri, ax, ay, bx, by, cx, cy, c);
}

bool SwfUiRect(int x, int y, int w, int h_px, float r, float g, float b) {
    SwfHost* h = SwfCurrentHost();
    if (!h || w <= 0 || h_px <= 0) {
        return h != nullptr;
    }
    const float x0 = static_cast<float>(x), y0 = static_cast<float>(y);
    return SwfUiPrim(kSwfGroups[h->group].white, x0, y0, x0 + w, y0, x0, y0 + h_px, {r, g, b, 1.0f});
}

bool SwfUiDisc(float cx, float cy, float r, float inner, OverlayColor c) {
    SwfHost* h = SwfCurrentHost();
    if (!h) {
        return false;
    }
    int best = 0;
    for (int i = 1; i < kSwfDiscCount; ++i) {
        if (std::fabs(kSwfDiscInner[i] - inner) < std::fabs(kSwfDiscInner[best] - inner)) best = i;
    }
    return c.a <= 0.0f || SwfUiPrim(kSwfGroups[h->group].discs[best], cx - r, cy - r, cx + r, cy - r, cx - r,
                                    cy + r, c);
}

void SwfUiForgetAll() {
    for (SwfHost& h : g_swf_hosts) {
        if (h.pool > 0) SwfForgetHost(h, true);
    }
}

SwfHost* SwfUiReadyHost(int group, int screen) {
    for (SwfHost& h : g_swf_hosts) {
        if (h.pool > 0 && h.group == group && h.screen == screen && h.state == 2 && h.map_ok &&
            SwfRendererLive(h.renderer, h.world)) {
            return &h;
        }
    }
    return nullptr;
}

void SwfUiLocalMatrix(const SwfHost& h, float wa, float wb, float wc, float wd, float wtx, float wty, float* m) {
    const float* n = h.inv;
    const float u = 1.0f / h.units;
    m[0] = (n[0] * wa + n[2] * wb) * u;
    m[1] = (n[1] * wc + n[3] * wd) * u;
    m[2] = (n[1] * wa + n[3] * wb) * u;
    m[3] = (n[0] * wc + n[2] * wd) * u;
    m[4] = n[0] * wtx + n[2] * wty + n[4];
    m[5] = n[1] * wtx + n[3] * wty + n[5];
}
