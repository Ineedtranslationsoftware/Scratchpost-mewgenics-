constexpr int kMaxMapEdgeRules = 32;
constexpr int kMapEdgeClipFrames = 20;
constexpr int kMapEdgeMaxHidden = 128;
constexpr int kMapEdgeMaxOurs = 4;

struct MapEdgeRule {
    char clip[16];
    char chapter[48];
    char nodes[320];
};
MapEdgeRule g_map_edge_rules[kMaxMapEdgeRules] = {};
int g_map_edge_rule_count = 0;

struct MapEdgeState {
    unsigned char* edge;
    unsigned char* ours[kMapEdgeMaxOurs];
    char ours_name[kMapEdgeMaxOurs][16];
    int ours_count;
    unsigned char* hidden[kMapEdgeMaxHidden];
    int hidden_count;
};
MapEdgeState g_map_edges = {};
volatile LONG g_logged_map_edges = 0;
volatile LONG g_logged_map_edge_missing = 0;
volatile LONG g_logged_map_edge_calls = 0;

void BuildMapEdgeRules() {
    g_map_edge_rule_count = 0;
    if (!g_setting_map_edges) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count && g_map_edge_rule_count < kMaxMapEdgeRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "map_edges")) {
            continue;
        }
        MapEdgeRule& out = g_map_edge_rules[g_map_edge_rule_count];
        out = {};
        const SIZE_T length = StringLength(rule.passive);
        if (length == 0 || length > 15 || !GetRuleArg(rule.args, "chapter", out.chapter, sizeof(out.chapter)) ||
            !out.chapter[0]) {
            Log(kOwner, "rules: map_edges needs a clip name of 15 letters at most and chapter=");
            continue;
        }
        CopyRuleText(out.clip, sizeof(out.clip), rule.passive);
        GetRuleArg(rule.args, "nodes", out.nodes, sizeof(out.nodes));
        ++g_map_edge_rule_count;
    }
}

bool MapEdgeNodeListed(const char* list, const char* node) {
    if (!list[0]) {
        return true;
    }
    if (!node || !node[0]) {
        return false;
    }
    const SIZE_T node_length = StringLength(node);
    const char* at = list;
    while (*at) {
        const char* start = at;
        while (*at && *at != ',') {
            ++at;
        }
        const SIZE_T length = static_cast<SIZE_T>(at - start);
        if (length > 0 && start[length - 1] == '*') {
            if (node_length >= length - 1 && MemoryEquals(node, start, length - 1)) {
                return true;
            }
        } else if (length > 0 && node_length == length && MemoryEquals(node, start, length)) {
            return true;
        }
        if (*at == ',') {
            ++at;
        }
    }
    return false;
}

bool MapEdgeCallsOk() {
    static int checked = 0;
    if (!checked) {
        checked = g_game_base &&
                          PrologueMatches(g_game_base, kCreateClipRva, kExpectedCreateClipPrologue,
                                          sizeof(kExpectedCreateClipPrologue)) &&
                          PrologueMatches(g_game_base, kAddChildRva, kExpectedAddChildPrologue,
                                          sizeof(kExpectedAddChildPrologue)) &&
                          PrologueMatches(g_game_base, kCopyPlacementRva, kExpectedCopyPlacementPrologue,
                                          sizeof(kExpectedCopyPlacementPrologue))
                      ? 1
                      : 2;
        if (checked == 2) {
            LogOnce(&g_logged_map_edge_calls, kOwner, "map_edges: engine bytes did not match; edges stay vanilla");
        }
    }
    return checked == 1;
}

unsigned char* MapEdgeClip(void* screen) {
    if (!screen || !IsReadableAddress(static_cast<char*>(screen) + 0x98, sizeof(void*))) {
        return nullptr;
    }
    unsigned char* renderer = *reinterpret_cast<unsigned char**>(static_cast<char*>(screen) + 0x98);
    if (!renderer || !IsReadableAddress(renderer + kRendererClip, sizeof(void*))) {
        return nullptr;
    }
    unsigned char* root = *reinterpret_cast<unsigned char**>(renderer + kRendererClip);
    if (!root || !IsReadableAddress(root, kClipSlots + 4 * sizeof(void*))) {
        return nullptr;
    }
    const int count = ClipChildCount(root);
    unsigned char* const* children = ClipChildren(root);
    if (count <= 0 || count > 512 || !children || !IsReadableAddress(children, sizeof(void*) * (count < 2 ? count : 2))) {
        return nullptr;
    }
    for (int i = 0; i < count && i < 2; ++i) {
        unsigned char* candidate = children[i];
        if (!candidate || !IsReadableAddress(candidate, kClipFrame + sizeof(int))) {
            continue;
        }
        const int* definition = *reinterpret_cast<int* const*>(candidate + kClipDefinition);
        if (definition && IsReadableAddress(definition, sizeof(int)) && *definition == kMapEdgeClipFrames &&
            IsWritableAddress(candidate, kClipSlots + 4 * sizeof(void*))) {
            return candidate;
        }
    }
    return nullptr;
}

bool MapEdgeIsOurs(const MapEdgeState& s, const unsigned char* child) {
    for (int i = 0; i < s.ours_count; ++i) {
        if (s.ours[i] == child) {
            return true;
        }
    }
    return false;
}

void MapEdgeSetVisible(unsigned char* piece, bool visible) {
    if (!piece || !IsWritableAddress(piece + kDoFlags, 1)) {
        return;
    }
    if (visible) {
        piece[kDoFlags] |= kDoVisible;
    } else {
        piece[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
    }
}

unsigned char* MapEdgeAdd(unsigned char* edge, unsigned char* const* slots, int count, const char* name) {
    unsigned char* from = nullptr;
    for (int i = 0; i < count && !from; ++i) {
        if (slots[i] && IsReadableAddress(slots[i], kDoMinSize)) {
            from = slots[i];
        }
    }
    GameString symbol;
    if (!from || !InitGameString(&symbol, name)) {
        return nullptr;
    }
    unsigned char* clip = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol);
    if (!clip || !IsWritableAddress(clip, kClipFrame + 4)) {
        if (InterlockedIncrement(&g_logged_map_edge_missing) <= 5) {
            char text[128];
            wsprintfA(text, "map_edges: clip %s not found (is its SWF in swflist?)", name);
            Log(kOwner, text);
        }
        return nullptr;
    }
    reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(clip, from);
    float* m = reinterpret_cast<float*>(clip + kDoMatrix);
    m[0] = 1.0f;
    m[1] = 1.0f;
    m[2] = 0.0f;
    m[3] = 0.0f;
    m[4] = 0.0f;
    m[5] = 0.0f;
    float* cx = reinterpret_cast<float*>(clip + kDoColorMult);
    for (int i = 0; i < 4; ++i) {
        cx[i] = 1.0f;
        cx[4 + i] = 0.0f;
    }
    *reinterpret_cast<const char**>(clip + kDoName) = "reatmapedges";
    clip[kDoFlags] |= kDoVisible;
    reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(edge, clip, false);
    return clip;
}

void MapEdgesApply(void* screen, const char* chapter, const char* node) {
    if (g_map_edge_rule_count == 0 || !chapter || !chapter[0]) {
        return;
    }
    unsigned char* edge = MapEdgeClip(screen);
    if (!edge) {
        return;
    }
    MapEdgeState& s = g_map_edges;
    if (s.edge != edge) {
        s = {};
        s.edge = edge;
    }
    const MapEdgeRule* want = nullptr;
    for (int i = 0; i < g_map_edge_rule_count && !want; ++i) {
        const MapEdgeRule& rule = g_map_edge_rules[i];
        if (TextEquals(chapter, rule.chapter) && MapEdgeNodeListed(rule.nodes, node)) {
            want = &rule;
        }
    }
    const int count = ClipChildCount(edge);
    unsigned char* const* slots = ClipChildren(edge);
    if (count < 0 || count > 1024 || (count > 0 && (!slots || !IsReadableAddress(slots, sizeof(void*) * count)))) {
        return;
    }
    auto here = [&](const unsigned char* piece) {
        for (int i = 0; i < count; ++i) {
            if (slots[i] == piece) {
                return true;
            }
        }
        return false;
    };
    int kept = 0;
    for (int i = 0; i < s.ours_count; ++i) {
        if (here(s.ours[i])) {
            s.ours[kept] = s.ours[i];
            lstrcpynA(s.ours_name[kept], s.ours_name[i], sizeof(s.ours_name[kept]));
            ++kept;
        }
    }
    s.ours_count = kept;
    kept = 0;
    for (int i = 0; i < s.hidden_count; ++i) {
        if (here(s.hidden[i])) {
            s.hidden[kept++] = s.hidden[i];
        }
    }
    s.hidden_count = kept;

    if (!want) {
        for (int i = 0; i < s.hidden_count; ++i) {
            MapEdgeSetVisible(s.hidden[i], true);
        }
        s.hidden_count = 0;
        for (int i = 0; i < s.ours_count; ++i) {
            MapEdgeSetVisible(s.ours[i], false);
        }
        return;
    }
    if (!MapEdgeCallsOk()) {
        return;
    }
    unsigned char* show = nullptr;
    for (int i = 0; i < s.ours_count; ++i) {
        if (TextEquals(s.ours_name[i], want->clip)) {
            show = s.ours[i];
        }
    }
    unsigned char* added = nullptr;
    if (!show) {
        if (s.ours_count >= kMapEdgeMaxOurs) {
            return;
        }
        added = MapEdgeAdd(edge, slots, count, want->clip);
        if (!added) {
            return;
        }
        show = added;
        s.ours[s.ours_count] = show;
        lstrcpynA(s.ours_name[s.ours_count], want->clip, sizeof(s.ours_name[s.ours_count]));
        ++s.ours_count;
    }
    for (int i = 0; i < s.ours_count; ++i) {
        MapEdgeSetVisible(s.ours[i], s.ours[i] == show);
    }
    const int now_count = ClipChildCount(edge);
    unsigned char* const* now_slots = ClipChildren(edge);
    if (now_count <= 0 || now_count > 1024 || !now_slots || !IsReadableAddress(now_slots, sizeof(void*) * now_count)) {
        return;
    }
    for (int i = 0; i < now_count; ++i) {
        unsigned char* piece = now_slots[i];
        if (!piece || MapEdgeIsOurs(s, piece) || !IsReadableAddress(piece + kDoFlags, 1) ||
            !(piece[kDoFlags] & kDoVisible)) {
            continue;
        }
        if (s.hidden_count < kMapEdgeMaxHidden) {
            s.hidden[s.hidden_count++] = piece;
            MapEdgeSetVisible(piece, false);
        }
    }
    if (InterlockedIncrement(&g_logged_map_edges) <= 10) {
        char text[160];
        wsprintfA(text, "map_edges: %s shown on the %s map (%d vanilla pieces hidden)", want->clip, chapter,
                  s.hidden_count);
        Log(kOwner, text);
    }
}
