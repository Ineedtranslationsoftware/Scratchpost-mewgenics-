constexpr std::uint32_t kMakeScreenClipRva = 0x1F2150;
constexpr unsigned char kExpectedMakeScreenClipPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0x41, 0x18, 0x48, 0x8B,
};
constexpr std::uint32_t kSwfSymbolLookupRva = 0x9BB6F0;
constexpr unsigned char kExpectedSwfSymbolLookupPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x48,
};
constexpr std::uint32_t kSwfLibraryRva = 0x13C4A30;
using MakeScreenClipFn = void*(__fastcall*)(void* screen, void* name);
using SwfSymbolLookupFn = void*(__fastcall*)(void* library, void* name);
MakeScreenClipFn g_original_make_screen_clip = nullptr;
SwfSymbolLookupFn g_swf_symbol_lookup = nullptr;

constexpr int kWipClipNameCap = 16;
struct WipMapArtRule {
    char map_clip[kWipClipNameCap];
    char wip_clip[kWipClipNameCap];
    bool require_wip;
};
ScratchpostList<WipMapArtRule> g_wip_map_art = {};
int& g_wip_map_art_count = g_wip_map_art.count;
volatile LONG g_wip_map_art_logs = 0;

bool HasActiveMapArtRules() {
    for (int i = 0; i < g_wip_map_art_count; ++i) {
        if (!g_wip_map_art[i].require_wip || g_setting_enable_wip) {
            return true;
        }
    }
    return false;
}

void BuildWipMapArtRules() {
    g_wip_map_art.Clear();
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        const bool is_wip = TextEquals(rule.type, "wip_map_art");
        const bool is_art = TextEquals(rule.type, "map_art");
        if (!is_wip && !is_art) {
            continue;
        }
        char clip_buf[kIdBufSize] = {};
        if (!GetRuleArg(rule.args, "clip", clip_buf, sizeof(clip_buf)) || !clip_buf[0]) {
            if (!GetRuleArg(rule.args, "to", clip_buf, sizeof(clip_buf)) || !clip_buf[0]) {
                const char* wip = rule.args;
                while (*wip == ' ') ++wip;
                SIZE_T wip_length = 0;
                while (wip[wip_length] && wip[wip_length] != ' ') ++wip_length;
                CopyRuleToken(clip_buf, sizeof(clip_buf), wip, wip_length);
            }
        }
        const SIZE_T map_length = StringLength(rule.passive);
        const SIZE_T wip_length = StringLength(clip_buf);
        if (map_length == 0 || map_length >= kWipClipNameCap || wip_length == 0 ||
            wip_length >= kWipClipNameCap) {
            Log(kOwner, "map_art: a rule needs two clip names of 1-15 letters; skipped");
            continue;
        }
        WipMapArtRule out = {};
        CopyRuleToken(out.map_clip, sizeof(out.map_clip), rule.passive, map_length);
        CopyRuleToken(out.wip_clip, sizeof(out.wip_clip), clip_buf, wip_length);
        out.require_wip = is_wip;
        g_wip_map_art.Push(out);
    }
}

bool SwfHasClip(const char* name) {
    if (!g_swf_symbol_lookup || !g_game_base) {
        return false;
    }
    void* const* slot = reinterpret_cast<void* const*>(g_game_base + kSwfLibraryRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) {
        return false;
    }
    GameString key;
    if (!InitGameString(&key, name)) {
        return false;
    }
    return g_swf_symbol_lookup(*slot, &key) != nullptr;
}

void LogWipMapArt(const char* what, const WipMapArtRule& rule) {
    if (InterlockedIncrement(&g_wip_map_art_logs) > 20) {
        return;
    }
    char text[160];
    wsprintfA(text, "wip_map_art: %s %s -> %s", what, rule.map_clip, rule.wip_clip);
    Log(kOwner, text);
}

void* __fastcall Hook_MakeScreenClip(void* screen, void* name) {
    MakeScreenClipFn original = g_original_make_screen_clip;
    if (!original) {
        return nullptr;
    }
    if (name && g_wip_map_art_count > 0) {
        for (int i = 0; i < g_wip_map_art_count; ++i) {
            const WipMapArtRule& rule = g_wip_map_art[i];
            if (rule.require_wip && !g_setting_enable_wip) {
                continue;
            }
            if (!StdStringEquals(name, rule.map_clip)) {
                continue;
            }
            if (!SwfHasClip(rule.wip_clip)) {
                LogWipMapArt("no SWF has the WIP clip, the map keeps its own:", rule);
                break;
            }
            GameString wip;
            if (!InitGameString(&wip, rule.wip_clip)) {
                break;
            }
            void* clip = original(screen, &wip);
            FreeGameString(&wip);
            LogWipMapArt("map picture", rule);
            return clip;
        }
    }
    return original(screen, name);
}
