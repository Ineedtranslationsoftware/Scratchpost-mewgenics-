constexpr std::uint32_t kMinibossIntroRva = 0x3AF710;
constexpr unsigned char kExpectedMinibossIntroPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x4C, 0x89, 0x4C, 0x24, 0x20, 0x56,
};
constexpr std::uint32_t kGonFileLoadRva = 0x62F70;
constexpr unsigned char kExpectedGonFileLoadPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr std::uint32_t kGonFileCacheRva = 0x1403190;
constexpr int kGonFileRootOffset = 0x28;
constexpr std::uint32_t kEntityRendererRva = 0x710F0;
constexpr unsigned char kExpectedEntityRendererPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x33,
};
constexpr int kQuoteBoxDepth = 38;
constexpr int kDisplayParentOffset = 0x38;
constexpr int kDisplayMatrixOffset = 0x60;
constexpr int kRendererRootClipOffset = 0x80;
constexpr int kClipSlotCapacityOffset = 0xA8;
constexpr int kClipSlotCountOffset = 0xAC;
constexpr int kClipSlotsOffset = 0xB0;
constexpr int kClipFrameOffset = 0xD8;

using MinibossIntroFn = void**(__fastcall*)(void** scene, void* entity, void* id, void** extra);
using GonFileLoadFn = void*(__fastcall*)(void* cache, GameString* path, char flag, char load);
using EntityRendererFn = void*(__fastcall*)(void* entity);
MinibossIntroFn g_original_miniboss_intro = nullptr;
GonFileLoadFn g_gon_file_load = nullptr;
EntityRendererFn g_entity_renderer = nullptr;
DisplayFindChildFn g_quote_find_child = nullptr;

struct MinibossQuoteRule {
    bool on;
    float x;
    float y;
    int start;
    int end;
};
MinibossQuoteRule g_miniboss_quote_rule = {};

struct MinibossQuoteIntro {
    void* renderer;
    unsigned char* clip;
    unsigned char* box;
    float units;
    float parked[6];
};
MinibossQuoteIntro g_miniboss_quote_intro = {};
volatile LONG g_logged_miniboss_quote = 0;
volatile LONG g_logged_miniboss_quote_shown = 0;
volatile LONG g_logged_miniboss_quote_skip = 0;

struct QuoteBoxKey {
    float a, b, c, d, dx, dy;
};
constexpr QuoteBoxKey kQuotePopIn[] = {
    {0.183f, 0.053f, -0.021f, 0.393f, -67.45f, -122.25f},
    {0.198f, 0.058f, -0.023f, 0.486f, -63.8f, -114.65f},
    {0.425f, 0.139f, 0.056f, 1.891f, -9.6f, -2.3f},
    {0.48f, 0.151f, 0.031f, 1.839f, -9.0f, -2.05f},
    {1.341f, 0.164f, -0.187f, 1.037f, -0.2f, 0.2f},
    {1.322f, 0.163f, -0.183f, 1.022f, -0.15f, -0.6f},
    {1.037f, 0.143f, -0.126f, 0.798f, 0.75f, -13.35f},
    {1.032f, 0.145f, -0.13f, 0.817f, 0.75f, -12.45f},
    {0.949f, 0.171f, -0.199f, 1.106f, 0.0f, 0.0f},
    {0.951f, 0.171f, -0.198f, 1.098f, -0.05f, 0.0f},
};
constexpr QuoteBoxKey kQuoteRest = {0.984f, 0.177f, -0.177f, 0.984f, 0.0f, 0.0f};
constexpr float kQuoteDriftX = 0.13f;
constexpr float kQuoteDriftY = 0.052f;
constexpr QuoteBoxKey kQuotePopOut[] = {
    {0.986f, 0.178f, -0.177f, 0.978f, 0.0f, 0.0f},
    {1.0f, 0.18f, -0.178f, 0.938f, 0.0f, 4.15f},
    {1.037f, 0.187f, -0.177f, 0.83f, 0.0f, 15.45f},
    {1.026f, 0.198f, -0.184f, 0.883f, 0.0f, 13.5f},
    {0.946f, 0.272f, -0.227f, 1.26f, 0.0f, -0.55f},
    {0.876f, 0.263f, -0.213f, 1.181f, -4.0f, -8.55f},
    {0.397f, 0.156f, -0.113f, 0.627f, -32.0f, -64.55f},
};
constexpr int kQuotePopInFrames = sizeof(kQuotePopIn) / sizeof(kQuotePopIn[0]);
constexpr int kQuotePopOutFrames = sizeof(kQuotePopOut) / sizeof(kQuotePopOut[0]);

void BuildMinibossQuoteRule() {
    g_miniboss_quote_rule = {};
    g_miniboss_quote_intro = {};
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "miniboss_quotes")) {
            continue;
        }
        g_miniboss_quote_rule.on = true;
        g_miniboss_quote_rule.x = static_cast<float>(RuleArgInt(rule.args, "x", 1078));
        g_miniboss_quote_rule.y = static_cast<float>(RuleArgInt(rule.args, "y", 255));
        g_miniboss_quote_rule.start = RuleArgInt(rule.args, "start", 140);
        g_miniboss_quote_rule.end = RuleArgInt(rule.args, "end", 300);
        if (g_miniboss_quote_rule.end < g_miniboss_quote_rule.start + kQuotePopInFrames + kQuotePopOutFrames) {
            g_miniboss_quote_rule.end = g_miniboss_quote_rule.start + kQuotePopInFrames + kQuotePopOutFrames;
        }
        return;
    }
}

bool MinibossHasQuotes(const char* id) {
    if (!g_setting_boss_intro_quotes || !g_gon_file_load || !id || !id[0]) {
        return false;
    }
    GameString path;
    if (!InitGameString(&path, "data/boss_cutscene_info.gon")) {
        return false;
    }
    char* file = static_cast<char*>(
        g_gon_file_load(reinterpret_cast<void*>(g_game_base + kGonFileCacheRva), &path, 0, 1));
    FreeGameString(&path);
    if (!file || !IsReadableAddress(file + kGonFileRootOffset, 0xB0)) {
        return false;
    }
    void* entry = GonFieldNode(file + kGonFileRootOffset, id);
    return GonNodeType(entry) != 0 && GonNodeType(GonFieldNode(entry, "quotes")) != 0;
}

void TrackMinibossQuote(void* entity, const void* id_string) {
    char id[kIdBufSize] = {};
    if (!entity || !g_entity_renderer || !g_quote_find_child ||
        !StdStringReadValue(id_string, id, sizeof(id))) {
        return;
    }
    if (!MinibossHasQuotes(id)) {
        LogOnce(&g_logged_miniboss_quote_skip, kOwner, "miniboss_quotes: a miniboss without quotes kept the vanilla intro");
        return;
    }
    void* renderer = g_entity_renderer(entity);
    static const char kName[] = "bossquote";
    GameShortString path = {};
    for (int i = 0; kName[i]; ++i) {
        path.buf[i] = kName[i];
    }
    path.size = sizeof(kName) - 1;
    path.capacity = 15;
    unsigned char* text = renderer ? static_cast<unsigned char*>(g_quote_find_child(renderer, &path)) : nullptr;
    unsigned char* box = nullptr;
    unsigned char* clip = nullptr;
    if (!text || !ReadAt(text, kDisplayParentOffset, &box) || !box ||
        !ReadAt(box, kDisplayParentOffset, &clip) || !clip ||
        !IsWritableAddress(box + kDisplayMatrixOffset, 6 * sizeof(float))) {
        Log(kOwner, "miniboss_quotes: the intro's quote box was not found");
        return;
    }
    const float* m = reinterpret_cast<const float*>(box + kDisplayMatrixOffset);
    float units = 0.0f;
    if (m[5] < -4000.0f) {
        units = 20.0f;
    } else if (m[5] < -100.0f) {
        units = 1.0f;
    }
    if (units == 0.0f) {
        Log(kOwner, "miniboss_quotes: the quote box is not parked above the screen; left alone");
        return;
    }
    g_miniboss_quote_intro = {renderer, clip, box, units, {}};
    for (int i = 0; i < 6; ++i) {
        g_miniboss_quote_intro.parked[i] = m[i];
    }
    LogOnce(&g_logged_miniboss_quote, kOwner, "miniboss_quotes: a miniboss intro will show its quote");
}

void** __fastcall Hook_MinibossIntro(void** scene, void* entity, void* id, void** extra) {
    MinibossIntroFn original = g_original_miniboss_intro;
    void** cutscene = original ? original(scene, entity, id, extra) : nullptr;
    if (cutscene && g_miniboss_quote_rule.on) {
        TrackMinibossQuote(entity, id);
    }
    return cutscene;
}

const void* const* ClipSlots(const unsigned char* clip, std::uint32_t* count) {
    std::uint32_t capacity = 0;
    if (!ReadAt(clip, kClipSlotCapacityOffset, &capacity) || !ReadAt(clip, kClipSlotCountOffset, count) ||
        *count > 4096) {
        return nullptr;
    }
    const void* const* slots = reinterpret_cast<const void* const*>(clip + kClipSlotsOffset);
    if (capacity > 4 && !ReadAt(clip, kClipSlotsOffset, &slots)) {
        return nullptr;
    }
    return slots && IsReadableAddress(slots, *count * sizeof(void*)) ? slots : nullptr;
}

bool MinibossQuoteStillUp(const unsigned char* root, const MinibossQuoteIntro& intro) {
    std::uint32_t count = 0;
    if (root != intro.clip) {
        const void* const* children = ClipSlots(root, &count);
        bool found = false;
        for (std::uint32_t i = 0; children && i < count && !found; ++i) {
            found = children[i] == intro.clip;
        }
        if (!found) {
            return false;
        }
    }
    const void* const* slots = ClipSlots(intro.clip, &count);
    return slots && count > static_cast<std::uint32_t>(kQuoteBoxDepth) && slots[kQuoteBoxDepth] == intro.box;
}

void MinibossQuoteBeforeDraw(void* renderer) {
    MinibossQuoteIntro& intro = g_miniboss_quote_intro;
    if (!intro.renderer || renderer != intro.renderer) {
        return;
    }
    unsigned char* root = nullptr;
    int frame0 = 0;
    if (!ReadAt(renderer, kRendererRootClipOffset, &root) || !root || !MinibossQuoteStillUp(root, intro) ||
        !ReadAt(intro.clip, kClipFrameOffset, &frame0)) {
        intro = {};
        return;
    }
    const MinibossQuoteRule& rule = g_miniboss_quote_rule;
    const int frame = frame0 + 1;
    float* m = reinterpret_cast<float*>(intro.box + kDisplayMatrixOffset);
    if (frame < rule.start) {
        return;
    }
    if (frame > rule.end) {
        for (int i = 0; i < 6; ++i) {
            m[i] = intro.parked[i];
        }
        return;
    }
    const int rest_start = rule.start + kQuotePopInFrames;
    const int out_start = rule.end + 1 - kQuotePopOutFrames;
    QuoteBoxKey key = kQuoteRest;
    float x = rule.x;
    float y = rule.y;
    if (frame < rest_start) {
        key = kQuotePopIn[frame - rule.start];
    } else {
        const int rested = (frame < out_start ? frame : out_start) - rest_start;
        x += kQuoteDriftX * rested;
        y += kQuoteDriftY * rested;
        if (frame >= out_start) {
            key = kQuotePopOut[frame - out_start];
        }
    }
    m[0] = key.a;
    m[1] = key.d;
    m[2] = key.b;
    m[3] = key.c;
    m[4] = (x + key.dx) * intro.units;
    m[5] = (y + key.dy) * intro.units;
    LogOnce(&g_logged_miniboss_quote_shown, kOwner, "miniboss_quotes: the quote box is on screen");
}
