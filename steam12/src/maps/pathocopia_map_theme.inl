constexpr std::uint32_t kPathoMapReturnRva = 0x3A7DF0;
constexpr std::uint32_t kPathoMapShowRva = 0x22A2A0;
constexpr std::uint32_t kPathoMusicManagerRva = 0x8BB90;
constexpr std::uint32_t kPathoMusicSelectRva = 0x24EDE0;
constexpr unsigned char kPathoMapReturnBytes[] = {
    0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x55,0x57,0x41,0x54,0x41,0x56
};
constexpr unsigned char kPathoMapShowBytes[] = {
    0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20,0x55
};
constexpr unsigned char kPathoMusicManagerBytes[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0x79, 0x18, 0xBA, 0x10,
};
constexpr unsigned char kPathoMusicSelectBytes[] = {
    0x48,0x8b,0xc4,0x48,0x89,0x58,0x18,0x48,0x89,0x50,0x10,0x48,0x89,0x48,0x08,0x55
};
using PathoMapFn = void(__fastcall*)(void*);
using PathoMusicManagerFn = void*(__fastcall*)(void*);
using PathoMusicSelectFn = void(__fastcall*)(void*, GameString*, double, char);
PathoMapFn g_patho_original_return = nullptr;
PathoMapFn g_patho_original_show = nullptr;
PathoMusicManagerFn g_patho_music_manager = nullptr;
PathoMusicSelectFn g_patho_music_select = nullptr;
volatile LONG g_patho_theme_logs = 0;

bool PathoIsRouteNode(const char* name) {
    return name && (TextEquals(name, "reat_pathocopia") || TextEquals(name, "reat_patho_battle") ||
                    TextEquals(name, "reat_patho_event") || TextEquals(name, "reat_patho_hard"));
}

bool TrenchIsRouteNode(const char* name) {
    return name && std::strncmp(name, "reat_trench_", sizeof("reat_trench_") - 1) == 0 &&
           name[sizeof("reat_trench_") - 1] != '\0';
}

struct MapMusicRule {
    char chapter[48];
    char nodes[256];
    char music[64];
    char fallback[64];
};
ScratchpostList<MapMusicRule> g_map_music_rules = {};
int& g_map_music_count = g_map_music_rules.count;

void BuildMapMusicRules() {
    g_map_music_rules.Clear();
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "map_music") || !rule.passive[0]) continue;
        MapMusicRule out = {};
        CopyRuleText(out.chapter, sizeof(out.chapter), rule.passive);
        GetRuleArg(rule.args, "nodes", out.nodes, sizeof(out.nodes));
        if (!out.nodes[0]) GetRuleArg(rule.args, "node", out.nodes, sizeof(out.nodes));
        GetRuleArg(rule.args, "music", out.music, sizeof(out.music));
        GetRuleArg(rule.args, "fallback", out.fallback, sizeof(out.fallback));
        if (out.music[0]) {
            g_map_music_rules.Push(out);
        }
    }
}

bool MapMusicNodeMatches(const char* node_list, const char* node_name) {
    if (!node_list || !node_list[0]) return true;
    if (!node_name || !node_name[0]) return false;
    const char* p = node_list;
    while (*p) {
        while (*p == ',' || *p == ' ') ++p;
        if (!*p) break;
        char tok[96] = {};
        int n = 0;
        while (*p && *p != ',' && *p != ' ' && n < 95) tok[n++] = *p++;
        tok[n] = 0;
        if (n == 1 && tok[0] == '*') return true;
        if (n > 1 && tok[n - 1] == '*') {
            if (std::strncmp(node_name, tok, static_cast<std::size_t>(n - 1)) == 0) return true;
        } else if (TextEquals(node_name, tok)) {
            return true;
        }
    }
    return false;
}

bool MapScreenWhere(void* screen, char* chapter, SIZE_T chapter_size, char* node, SIZE_T node_size) {
    node[0] = 0;
    if (!screen || !ReadGonFieldString(static_cast<char*>(screen) + 0xB8, "chapter_id", chapter, chapter_size)) {
        return false;
    }
    if (!IsReadableAddress(static_cast<char*>(screen) + 0xA0, sizeof(void*))) return true;
    void* marker = *reinterpret_cast<void**>(static_cast<char*>(screen) + 0xA0);
    if (!marker || !IsReadableAddress(static_cast<char*>(marker) + 0x50, sizeof(void*))) return true;
    void* map_node = *reinterpret_cast<void**>(static_cast<char*>(marker) + 0x50);
    if (!map_node || !StdStringReadValue(static_cast<char*>(map_node) + kMapNodeNameOffset, node, node_size)) {
        node[0] = 0;
    }
    return true;
}

void PathoApplyMapTheme(void* screen) {
    char chapter[48] = {};
    char name[96] = {};
    if (!MapScreenWhere(screen, chapter, sizeof(chapter), name, sizeof(name))) return;
    MapEdgesApply(screen, chapter, name);
    if (g_map_music_count > 0 && g_patho_music_manager && g_patho_music_select) {
        for (int i = 0; i < g_map_music_count; ++i) {
            const MapMusicRule& r = g_map_music_rules[i];
            if (!TextEquals(r.chapter, "*") && !TextEquals(r.chapter, chapter)) continue;
            const bool matched = MapMusicNodeMatches(r.nodes, name);
            const char* picked = matched ? r.music : r.fallback;
            if (!picked || !picked[0]) continue;
            void* manager = g_patho_music_manager(screen);
            GameString group;
            if (manager && InitGameString(&group, picked)) {
                g_patho_music_select(manager, &group, 0.5, 0);
                if (g_log && InterlockedIncrement(&g_patho_theme_logs) <= 20) {
                    char msg[160];
                    wsprintfA(msg, "map_music: chapter %s -> group %s", chapter, picked);
                    Log(kOwner, msg);
                }
            }
            return;
        }
    }
    if (!ScratchpostContent()) return;
    const bool meatworld = TextEquals(chapter, "meatworld");
    const bool bunker = TextEquals(chapter, "bunker");
    if ((!meatworld && !bunker) || !name[0]) return;
    const bool route = meatworld ? PathoIsRouteNode(name) : TrenchIsRouteNode(name);
    if (!g_patho_music_manager || !g_patho_music_select) return;
    void* manager = g_patho_music_manager(screen);
    GameString group;
    const char* music = bunker ? (route ? "reat_trench" : "bunker")
                               : (route ? "reat_pathogenic" : "meatworld");
    if (!manager || !InitGameString(&group, music)) return;
    g_patho_music_select(manager, &group, 0.5, 0);
    if (g_log && InterlockedIncrement(&g_patho_theme_logs) <= 20) {
        Log(kOwner, bunker ? (route ? "Trench map: calm music selected" : "Trench map: Bunker music restored")
                           : (route ? "Pathocopia map: calm music selected" : "Pathocopia map: Meat World music restored"));
    }
}

char g_map_chapter[48] = {};
void RecordMapChapter(void* screen) {
    char chapter[48] = {};
    if (!screen) {
        return;
    }
    if (!ReadGonFieldString(static_cast<char*>(screen) + 0xB8, "chapter_id", chapter, sizeof(chapter))) {
        chapter[0] = 0;
    }
    lstrcpynA(g_map_chapter, chapter, sizeof(g_map_chapter));
}
void CarrierMapShown();
void __fastcall Hook_PathoMapReturn(void* screen) {
    if (ScratchpostContent()) CarrierMapShown();
    if (g_patho_original_return) g_patho_original_return(screen);
    RecordMapChapter(screen);
    PathoApplyMapTheme(screen);
}
void __fastcall Hook_PathoMapShow(void* screen) {
    if (ScratchpostContent()) CarrierMapShown();
    if (g_patho_original_show) g_patho_original_show(screen);
    RecordMapChapter(screen);
    PathoApplyMapTheme(screen);
}
