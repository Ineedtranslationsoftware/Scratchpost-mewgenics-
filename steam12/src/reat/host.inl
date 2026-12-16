struct ScratchpostPack {
    char root[MAX_PATH];
    bool reabandoned;
    int part_rules;
    int mech_rules;
};
ScratchpostList<ScratchpostPack> g_scratchpost_packs = {};
int& g_scratchpost_count = g_scratchpost_packs.count;
int g_scratchpost_content = -1;
bool g_scratchpost_discovered = false;
char g_scratchpost_host_folder[MAX_PATH] = "Scratchpost";
bool ScratchpostContent() { return g_scratchpost_content >= 0; }

bool ScratchpostPath(char* dest, SIZE_T cap, const char* parent, const char* child) {
    const SIZE_T n = StringLength(parent), m = StringLength(child);
    if (!n || !m || n + m + 2 > cap) return false;
    MemoryCopyBytes(dest, parent, n);
    dest[n] = '\\';
    MemoryCopyBytes(dest+n+1, child, m+1);
    return true;
}
bool ScratchpostExists(const char* parent, const char* child) {
    char path[MAX_PATH];
    return ScratchpostPath(path, sizeof(path), parent, child) && GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}
bool ScratchpostPackageName(const char* name) {
    if (!name || !*name || name[0] == '.' || name[StringLength(name)-1] == '.') return false;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(name); *p; ++p)
        if (*p < 32 || std::strchr("\\/:*?\"<>|", *p)) return false;
    return true;
}
bool ScratchpostDiscover(const char* root) {
    g_scratchpost_discovered = true;
    g_scratchpost_packs.Clear();
    g_scratchpost_content = -1;
    char path[MAX_PATH];
    if (!ScratchpostPath(path, sizeof(path), root, "modlist.txt")) return false;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    static char lines[65537];
    DWORD size = GetFileSize(f, nullptr), got = 0;
    bool ok = size < sizeof(lines) && ReadFile(f, lines, size, &got, nullptr) && got == size;
    CloseHandle(f);
    if (!ok || std::memchr(lines, 0, size)) return false;
    lines[size] = 0;
    char* p = lines;
    if (size >= 3 && !std::memcmp(p, "\xEF\xBB\xBF", 3)) p += 3;
    bool listed = false;
    const char* host_name = g_scratchpost_host_folder[0] ? g_scratchpost_host_folder : "Scratchpost";
    while (*p) {
        char* first = p;
        while (*p && *p != '\r' && *p != '\n') ++p;
        char* end = p;
        if (*p) *p++ = 0;
        while (*first == ' ' || *first == '\t') ++first;
        while (end > first && (end[-1]==' ' || end[-1]=='\t')) *--end = 0;
        if (!*first || *first == '#' || !ScratchpostPackageName(first)) continue;
        if (lstrcmpiA(first, host_name)==0) { listed = true; continue; }
        char folder[MAX_PATH];
        if (!ScratchpostPath(folder, sizeof(folder), root, first)) continue;
        const DWORD attr = GetFileAttributesA(folder);
        if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY) ||
            (attr & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (ScratchpostExists(folder,"Dll\\class_gimmicks.dll") || ScratchpostExists(folder,"Dll\\scratchpost.dll")) {
            Log(kOwner,"Another enabled mod ships a legacy or duplicate runtime. Skipping Scratchpost hooks.");
            return false;
        }
        if (!ScratchpostPath(path, sizeof(path), folder, "scratchpost.ini") ||
            GetFileAttributesA(path)==INVALID_FILE_ATTRIBUTES) continue;
        if (GetPrivateProfileIntA("Scratchpost","api",0,path)!=1) {
            Log(kOwner,"Skipping consumer with missing or incompatible Scratchpost API version");
            Log(kOwner,folder);
            continue;
        }
        bool duplicate = false;
        for (int i=0; i<g_scratchpost_count; ++i)
            if (!lstrcmpiA(folder,g_scratchpost_packs[i].root)) duplicate = true;
        if (duplicate) continue;
        const int idx = g_scratchpost_count;
        ScratchpostPack* pack = g_scratchpost_packs.Emplace();
        if (!pack) return false;
        lstrcpynA(pack->root, folder, sizeof(pack->root));
        pack->reabandoned = GetPrivateProfileIntA("Scratchpost","reabandoned",0,path)==1;
        if (pack->reabandoned) {
            if (ScratchpostContent() || !ScratchpostExists(folder,"reabandoned_settings.ini") ||
                !ScratchpostExists(folder,"Dll\\Scratchpost")) {
                Log(kOwner,"Select exactly one complete ReAbandoned package if using its profile");
                return false;
            }
            g_scratchpost_content = idx;
        }
    }
    return listed && g_scratchpost_count > 0;
}

bool ScratchpostStart() {
    if (GetModuleHandleA("class_gimmicks.dll") || GetModuleHandleA("scratchpost.dll") != g_module) return false;
    char root[MAX_PATH];
    DWORD n = GetModuleFileNameA(g_module, root, MAX_PATH);
    if (!n || n>=MAX_PATH) return false;
    for (int i=0; i<3; ++i) {
        char* slash = std::strrchr(root,'\\');
        if (!slash) return false;
        if (i==2) {
            if (!ScratchpostPackageName(slash+1)) return false;
            lstrcpynA(g_scratchpost_host_folder, slash+1, sizeof(g_scratchpost_host_folder));
        }
        *slash=0;
    }
    return ScratchpostDiscover(root);
}
