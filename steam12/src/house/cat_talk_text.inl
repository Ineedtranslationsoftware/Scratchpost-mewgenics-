constexpr std::uint32_t kCatTalkLocaleFindRva = 0x4CD20;
constexpr unsigned char kExpectedCatTalkLocaleFindPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x69,
};
constexpr unsigned char kExpectedCatTalkWideFreePrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x51, 0x18, 0x48, 0x8B, 0xD9, 0x48, 0x83, 0xFA,
};
constexpr int kCatTalkRowCount = 3;
constexpr int kCatTalkRowCapacity = 128;

using CatTalkLocaleFindFn = void*(__fastcall*)(const void* map, void* result, const GameString* key, std::uint64_t hash);
CatTalkLocaleFindFn g_cat_talk_locale_find = nullptr;
bool g_cat_talk_game_text = false;
volatile LONG g_cat_talk_missing_text = 0;

const char* CatTalkFindLocaleEntry(const void* map, const char* key) {
    GameString game_key = {};
    if (!g_cat_talk_locale_find || !IsReadableAddress(map, 0x38) || !InitGameString(&game_key, key)) {
        return nullptr;
    }
    std::uint64_t hash = 0xcbf29ce484222325ull;
    for (const char* p = key; *p; ++p) {
        hash = (hash ^ static_cast<unsigned char>(*p)) * 0x100000001b3ull;
    }
    const char* result[2] = {};
    g_cat_talk_locale_find(map, result, &game_key, hash);
    FreeGameString(&game_key);
    return result[1];
}

bool CopyCatTalkWide(const void* text, const char* key, wchar_t (&out)[kCatTalkTextCapacity]) {
    unsigned long long count = 0;
    const wchar_t* chars = WideStringText(text, &count);
    if (!count || !chars) {
        return false;
    }
    bool is_key = count == StringLength(key);
    for (SIZE_T i = 0; is_key && i < count; ++i) {
        is_key = chars[i] == static_cast<unsigned char>(key[i]);
    }
    if (is_key) {
        return false;
    }
    SIZE_T length = count < kCatTalkTextCapacity ? static_cast<SIZE_T>(count) : kCatTalkTextCapacity - 1;
    if (length < count) {
        --length;
        if (chars[length - 1] >= 0xD800 && chars[length - 1] <= 0xDBFF) {
            --length;
        }
    }
    std::memcpy(out, chars, length * sizeof(*out));
    if (length < count) {
        out[length++] = L'\u2026';
    }
    out[length] = 0;
    return true;
}

bool ResolveCatTalkText(const char* ref, wchar_t (&out)[kCatTalkTextCapacity]) {
    out[0] = 0;
    if (*ref != '@') {
        return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ref, -1, out, kCatTalkTextCapacity) > 1;
    }
    const char* key = ref + 1;
    if (g_cat_talk_game_text) {
        ForecastWide text = {};
        const bool found = GameTextOfKey(key, &text) && CopyCatTalkWide(&text, key, out);
        FreeGameWide(&text);
        if (found) {
            return true;
        }
    }
    const auto* database = reinterpret_cast<const void*>(g_game_base + kStringsDatabaseRva);
    const char* english = CatTalkFindLocaleEntry(database, "en");
    const char* entry = english ? CatTalkFindLocaleEntry(english + 0x30, key) : nullptr;
    if (entry && CopyCatTalkWide(entry + 0x30, key, out)) {
        return true;
    }
    LogOnce(&g_cat_talk_missing_text, kOwner, "cat_talk: a dialogue key has no text in the localization table");
    return false;
}

constexpr int kCatTalkDataNameOffset = 0x18;
constexpr int kCatTalkDataDeadOffset = 0x7AC;

wchar_t CatTalkWideLower(wchar_t c) {
    return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c - L'A' + L'a') : c;
}

bool CatTalkWideContainsI(const wchar_t* hay, const wchar_t* needle) {
    if (!hay || !needle || !*needle) {
        return false;
    }
    for (const wchar_t* h = hay; *h; ++h) {
        const wchar_t* a = h;
        const wchar_t* b = needle;
        while (*a && *b && CatTalkWideLower(*a) == CatTalkWideLower(*b)) {
            ++a;
            ++b;
        }
        if (!*b) {
            return true;
        }
    }
    return false;
}

bool CatTalkWideEqI(const wchar_t* a, const wchar_t* b) {
    if (!a || !b) {
        return false;
    }
    while (*a && *b && CatTalkWideLower(*a) == CatTalkWideLower(*b)) {
        ++a;
        ++b;
    }
    return *a == 0 && *b == 0;
}

int CatTalkReadFileUtf8(const wchar_t* path, char* buf, int cap) {
    if (!path || !buf || cap < 2) {
        return 0;
    }
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        return 0;
    }
    DWORD got = 0;
    const BOOL ok = ReadFile(f, buf, static_cast<DWORD>(cap - 1), &got, nullptr);
    CloseHandle(f);
    if (!ok || got == 0) {
        buf[0] = 0;
        return 0;
    }
    buf[got] = 0;
    return static_cast<int>(got);
}

const char* CatTalkVdfNextValue(const char* p, const char* key, char* out, int cap) {
    const int klen = lstrlenA(key);
    while (p && *p) {
        while (*p && *p != '"') {
            ++p;
        }
        if (!*p) {
            return nullptr;
        }
        const char* ks = ++p;
        while (*p && *p != '"') {
            if (*p == '\\' && p[1]) {
                ++p;
            }
            ++p;
        }
        const int found_len = static_cast<int>(p - ks);
        if (*p == '"') {
            ++p;
        }
        bool match = found_len == klen;
        for (int i = 0; match && i < klen; ++i) {
            char a = ks[i];
            char b = key[i];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
            match = a == b;
        }
        while (*p == ' ' || *p == '\t') {
            ++p;
        }
        if (*p != '"') {
            continue;
        }
        ++p;
        int n = 0;
        while (*p && *p != '"') {
            if (*p == '\\' && p[1]) {
                ++p;
            }
            if (match && n < cap - 1) {
                out[n++] = *p;
            }
            ++p;
        }
        if (*p == '"') {
            ++p;
        }
        if (match) {
            out[n] = 0;
            return p;
        }
    }
    return nullptr;
}

bool CatTalkReadDeadName(const char* data, wchar_t* out, int cap) {
    if (!data || !IsReadableAddress(data, 0xC58) || !data[kCatTalkDataDeadOffset]) {
        return false;
    }
    SIZE_T size = 0, wide_cap = 0;
    if (!ReadAt(data + kCatTalkDataNameOffset, 0x10, &size) ||
        !ReadAt(data + kCatTalkDataNameOffset, 0x18, &wide_cap) ||
        size == 0 || size >= static_cast<SIZE_T>(cap)) {
        return false;
    }
    const wchar_t* text = wide_cap > 7 ? *reinterpret_cast<const wchar_t* const*>(data + kCatTalkDataNameOffset)
                                       : reinterpret_cast<const wchar_t*>(data + kCatTalkDataNameOffset);
    if (!text || !IsReadableAddress(text, size * sizeof(wchar_t))) {
        return false;
    }
    std::memcpy(out, text, size * sizeof(wchar_t));
    out[size] = 0;
    return true;
}

void CatTalkPickDeadCat(std::uint64_t self_id, std::uint64_t roll, wchar_t* out, int cap) {
    lstrcpynW(out, L"YOUR LAST CAT", cap);
    void* progress = nullptr;
    void* cats = nullptr;
    if (!ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &progress) ||
        !progress || !ReadAt(progress, kProgressCatsOffset, &cats) || !cats) {
        return;
    }
    int found = 0;
    wchar_t cand[64] = {};
    void* head = nullptr;
    if (ReadAt(cats, 0xF0, &head) && head && IsReadableAddress(head, 0x20)) {
        void* node = nullptr;
        if (ReadAt(head, 0x00, &node)) {
            for (int step = 0; step < 4096 && node && node != head; ++step) {
                if (!IsReadableAddress(node, 0x20)) {
                    break;
                }
                std::uint64_t cid = 0;
                const char* data = nullptr;
                void* next = nullptr;
                ReadAt(node, 0x00, &next);
                ReadAt(node, 0x10, &cid);
                ReadAt(node, 0x18, &data);
                if (cid != self_id && CatTalkReadDeadName(data, cand, 64)) {
                    ++found;
                    if (found == 1 || ((roll ^ (cid * 2654435761ull)) % static_cast<std::uint64_t>(found)) == 0) {
                        lstrcpynW(out, cand, cap);
                    }
                }
                node = next;
            }
        }
    }
    if (found == 0 && g_cat_by_id && self_id > 1) {
        for (std::uint64_t k = 1; k <= 64 && k < self_id; ++k) {
            const std::uint64_t probe = self_id - k;
            const char* data = static_cast<const char*>(g_cat_by_id(cats, probe));
            if (CatTalkReadDeadName(data, cand, 64)) {
                ++found;
                if (found == 1 || ((roll ^ (probe * 2654435761ull)) % static_cast<std::uint64_t>(found)) == 0) {
                    lstrcpynW(out, cand, cap);
                }
            }
        }
    }
}

void CatTalkAddUniqueDir(wchar_t dirs[][MAX_PATH], int* count, int max_n, const wchar_t* path) {
    if (!path || !*path || *count >= max_n) {
        return;
    }
    const DWORD attr = GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return;
    }
    for (int i = 0; i < *count; ++i) {
        if (CatTalkWideEqI(dirs[i], path)) {
            return;
        }
    }
    lstrcpynW(dirs[*count], path, MAX_PATH);
    ++(*count);
}

void CatTalkDiscoverSteamDirs(wchar_t roots[4][MAX_PATH], int* root_count,
                              wchar_t apps[8][MAX_PATH], int* apps_count) {
    *root_count = 0;
    *apps_count = 0;
    wchar_t exe[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exe, MAX_PATH) > 0) {
        for (int up = 0; up < 6; ++up) {
            wchar_t* slash = nullptr;
            for (wchar_t* p = exe; *p; ++p) {
                if (*p == L'\\' || *p == L'/') {
                    slash = p;
                }
            }
            if (!slash) {
                break;
            }
            *slash = 0;
            const wchar_t* base = exe;
            for (const wchar_t* p = exe; *p; ++p) {
                if (*p == L'\\' || *p == L'/') {
                    base = p + 1;
                }
            }
            if (CatTalkWideEqI(base, L"steamapps")) {
                CatTalkAddUniqueDir(apps, apps_count, 8, exe);
                if (base > exe) {
                    wchar_t parent[MAX_PATH] = {};
                    const int plen = static_cast<int>(base - exe - 1);
                    if (plen > 0 && plen < MAX_PATH) {
                        std::memcpy(parent, exe, static_cast<SIZE_T>(plen) * sizeof(wchar_t));
                        parent[plen] = 0;
                        CatTalkAddUniqueDir(roots, root_count, 4, parent);
                    }
                }
                break;
            }
        }
    }
    CatTalkAddUniqueDir(roots, root_count, 4, L"C:\\Program Files (x86)\\Steam");
    CatTalkAddUniqueDir(roots, root_count, 4, L"C:\\Program Files\\Steam");
    for (int i = 0; i < *root_count; ++i) {
        wchar_t sub[MAX_PATH] = {};
        wsprintfW(sub, L"%s\\steamapps", roots[i]);
        CatTalkAddUniqueDir(apps, apps_count, 8, sub);
    }
    constexpr int kVdfCap = 32768;
    char* vdf = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, kVdfCap));
    if (vdf) {
        const int initial_apps = *apps_count;
        for (int i = 0; i < initial_apps; ++i) {
            wchar_t vpath[MAX_PATH] = {};
            wsprintfW(vpath, L"%s\\libraryfolders.vdf", apps[i]);
            if (CatTalkReadFileUtf8(vpath, vdf, kVdfCap) <= 0) {
                continue;
            }
            const char* cur = vdf;
            char lib_utf8[MAX_PATH] = {};
            while ((cur = CatTalkVdfNextValue(cur, "path", lib_utf8, MAX_PATH)) != nullptr) {
                wchar_t lib_w[MAX_PATH] = {};
                if (MultiByteToWideChar(CP_UTF8, 0, lib_utf8, -1, lib_w, MAX_PATH) > 1) {
                    CatTalkAddUniqueDir(roots, root_count, 4, lib_w);
                    wchar_t lib_apps[MAX_PATH] = {};
                    wsprintfW(lib_apps, L"%s\\steamapps", lib_w);
                    CatTalkAddUniqueDir(apps, apps_count, 8, lib_apps);
                }
            }
        }
        HeapFree(GetProcessHeap(), 0, vdf);
    }
}

struct CatTalkSteamGameCache {
    bool loaded;
    int count;
    wchar_t names[64][64];
};
CatTalkSteamGameCache g_cat_talk_steam_games = {};

bool CatTalkSkipSteamGame(const wchar_t* name) {
    if (!name || !*name || lstrlenW(name) >= 52) {
        return true;
    }
    static constexpr const wchar_t* kSkip[] = {
        L"mewgenics", L"steamworks", L"proton", L"linux runtime", L"redistributable",
        L"soundtrack", L"dedicated server", L"wallpaper engine", L"steamvr", L"sdk",
    };
    for (const wchar_t* s : kSkip) {
        if (CatTalkWideContainsI(name, s)) {
            return true;
        }
    }
    return false;
}

void CatTalkPickSteamGame(std::uint64_t roll, wchar_t* out, int cap) {
    CatTalkSteamGameCache& c = g_cat_talk_steam_games;
    if (!c.loaded) {
        c.loaded = true;
        wchar_t roots[4][MAX_PATH] = {};
        wchar_t apps[8][MAX_PATH] = {};
        int root_count = 0, apps_count = 0;
        CatTalkDiscoverSteamDirs(roots, &root_count, apps, &apps_count);
        char acf[4096] = {};
        for (int i = 0; i < apps_count && c.count < 64; ++i) {
            wchar_t pat[MAX_PATH] = {};
            wsprintfW(pat, L"%s\\appmanifest_*.acf", apps[i]);
            WIN32_FIND_DATAW fd = {};
            HANDLE h = FindFirstFileW(pat, &fd);
            if (h == INVALID_HANDLE_VALUE) {
                continue;
            }
            do {
                if (c.count >= 64) {
                    break;
                }
                wchar_t fpath[MAX_PATH] = {};
                wsprintfW(fpath, L"%s\\%s", apps[i], fd.cFileName);
                if (CatTalkReadFileUtf8(fpath, acf, sizeof(acf)) <= 0) {
                    continue;
                }
                char gname[128] = {};
                if (!CatTalkVdfNextValue(acf, "name", gname, sizeof(gname))) {
                    continue;
                }
                wchar_t wname[64] = {};
                if (MultiByteToWideChar(CP_UTF8, 0, gname, -1, wname, 64) <= 1 || CatTalkSkipSteamGame(wname)) {
                    continue;
                }
                bool dup = false;
                for (int j = 0; j < c.count; ++j) {
                    if (CatTalkWideEqI(c.names[j], wname)) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    lstrcpynW(c.names[c.count++], wname, 64);
                }
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    if (c.count > 0) {
        lstrcpynW(out, c.names[roll % static_cast<std::uint64_t>(c.count)], cap);
    } else {
        lstrcpynW(out, L"Binding of Isaac", cap);
    }
}

struct CatTalkSteamNameCache {
    bool loaded;
    wchar_t name[64];
};
CatTalkSteamNameCache g_cat_talk_steam_name = {};

void CatTalkGetSteamName(wchar_t* out, int cap) {
    CatTalkSteamNameCache& c = g_cat_talk_steam_name;
    if (!c.loaded) {
        c.loaded = true;
        wchar_t roots[4][MAX_PATH] = {};
        wchar_t apps[8][MAX_PATH] = {};
        int root_count = 0, apps_count = 0;
        CatTalkDiscoverSteamDirs(roots, &root_count, apps, &apps_count);
        constexpr int kUsersCap = 32768;
        char* vdf = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, kUsersCap));
        if (vdf) {
            wchar_t first_persona[64] = {};
            for (int i = 0; i < root_count && !c.name[0]; ++i) {
                wchar_t upath[MAX_PATH] = {};
                wsprintfW(upath, L"%s\\config\\loginusers.vdf", roots[i]);
                if (CatTalkReadFileUtf8(upath, vdf, kUsersCap) <= 0) {
                    continue;
                }
                const char* cur = vdf;
                char persona[128] = {};
                while ((cur = CatTalkVdfNextValue(cur, "PersonaName", persona, sizeof(persona))) != nullptr) {
                    wchar_t wp[64] = {};
                    if (MultiByteToWideChar(CP_UTF8, 0, persona, -1, wp, 64) <= 1) {
                        continue;
                    }
                    if (!first_persona[0]) {
                        lstrcpynW(first_persona, wp, 64);
                    }
                    const char* brace = cur;
                    while (*brace && *brace != '}') {
                        ++brace;
                    }
                    char recent[16] = {};
                    const char* mr = CatTalkVdfNextValue(cur, "MostRecent", recent, sizeof(recent));
                    if (mr && mr <= brace && recent[0] == '1') {
                        lstrcpynW(c.name, wp, 64);
                        break;
                    }
                }
            }
            if (!c.name[0] && first_persona[0]) {
                lstrcpynW(c.name, first_persona, 64);
            }
            HeapFree(GetProcessHeap(), 0, vdf);
        }
        if (!c.name[0]) {
            wchar_t env[64] = {};
            if (GetEnvironmentVariableW(L"USERNAME", env, 64) > 0 && env[0]) {
                lstrcpynW(c.name, env, 64);
            } else {
                lstrcpynW(c.name, L"buddy", 64);
            }
        }
    }
    lstrcpynW(out, c.name, cap);
}

bool CatTalkStartsWithI(const wchar_t* s, const wchar_t* prefix) {
    while (*prefix) {
        if (!*s || CatTalkWideLower(*s) != CatTalkWideLower(*prefix)) {
            return false;
        }
        ++s;
        ++prefix;
    }
    return true;
}

void ExpandCatTalkTokens(wchar_t (&buf)[kCatTalkTextCapacity], std::uint64_t self_id, std::uint64_t roll) {
    bool has_brace = false;
    for (const wchar_t* p = buf; *p; ++p) {
        if (*p == L'{') {
            has_brace = true;
            break;
        }
    }
    if (!has_brace) {
        return;
    }
    wchar_t out[kCatTalkTextCapacity] = {};
    int o = 0;
    for (const wchar_t* c = buf; *c && o < kCatTalkTextCapacity - 1;) {
        const wchar_t* rep = nullptr;
        int skip = 0;
        wchar_t val[64] = {};
        if (CatTalkStartsWithI(c, L"{dead_cat}")) {
            CatTalkPickDeadCat(self_id, roll, val, 64);
            rep = val;
            skip = 10;
        } else if (CatTalkStartsWithI(c, L"{steam_game}")) {
            CatTalkPickSteamGame(roll, val, 64);
            rep = val;
            skip = 12;
        } else if (CatTalkStartsWithI(c, L"{steam_name}")) {
            CatTalkGetSteamName(val, 64);
            rep = val;
            skip = 12;
        }
        if (rep) {
            for (const wchar_t* r = rep; *r && o < kCatTalkTextCapacity - 1; ++r) {
                out[o++] = *r;
            }
            c += skip;
        } else {
            out[o++] = *c++;
        }
    }
    out[o] = 0;
    lstrcpynW(buf, out, kCatTalkTextCapacity);
}

void InstallCatTalkText(std::uintptr_t base) {
    g_cat_talk_game_text =
        (PrologueMatches(base, kStringsLookupRva, kExpectedStringsLookupPrologue, sizeof(kExpectedStringsLookupPrologue)) ||
         IsMewjectorHookEntry(base, kStringsLookupRva)) &&
        PrologueMatches(base, kWideFreeRva, kExpectedCatTalkWideFreePrologue, sizeof(kExpectedCatTalkWideFreePrologue));
    if (PrologueMatches(base, kCatTalkLocaleFindRva, kExpectedCatTalkLocaleFindPrologue,
                        sizeof(kExpectedCatTalkLocaleFindPrologue))) {
        g_cat_talk_locale_find = reinterpret_cast<CatTalkLocaleFindFn>(base + kCatTalkLocaleFindRva);
    }
}

struct CatTalkRows {
    wchar_t text[kCatTalkRowCount][kCatTalkRowCapacity];
    int count;
    float size;
};

bool CatTalkSpace(wchar_t c) {
    return c == L' ' || c == L'\t' || c == L'\r' || c == 0x3000;
}

float CatTalkGlyphWidth(wchar_t c) {
    const int index = c - kGameFontFirst;
    if (index >= 0 && index < kGameFontCols * kGameFontRows) {
        return kGameFontAdvance[index];
    }
    if (c >= 0x0300 && c <= 0x036F) {
        return 0.0f;
    }
    return c >= 0x2E80 ? 1.0f : 0.8f;
}

CatTalkRows WrapCatTalk(const wchar_t* text, float size, float width) {
    CatTalkRows rows = {};
    for (int attempt = 0; attempt < 6; ++attempt, size *= 0.87f) {
        rows = {};
        rows.size = size;
        const wchar_t* line = text;
        while (*line && rows.count < kCatTalkRowCount) {
            while (CatTalkSpace(*line)) {
                ++line;
            }
            if (!*line) {
                break;
            }
            const wchar_t* end = line;
            const wchar_t* break_at = nullptr;
            float advance = 0.0f;
            while (*end && *end != L'\n') {
                const wchar_t c = *end;
                const int units = c >= 0xD800 && c <= 0xDBFF && end[1] >= 0xDC00 && end[1] <= 0xDFFF ? 2 : 1;
                const float next = advance + CatTalkGlyphWidth(c) * size;
                if (end > line && (next > width || end + units - line >= kCatTalkRowCapacity)) {
                    if (break_at && break_at > line) {
                        end = break_at;
                    }
                    break;
                }
                advance = next;
                if (CatTalkSpace(c)) {
                    break_at = end;
                } else if (c >= 0x2E80 || c == L'-') {
                    break_at = end + units;
                }
                end += units;
            }
            const wchar_t* trimmed = end;
            while (trimmed > line && CatTalkSpace(trimmed[-1])) {
                --trimmed;
            }
            const SIZE_T len = static_cast<SIZE_T>(trimmed - line);
            std::memcpy(rows.text[rows.count++], line, len * sizeof(wchar_t));
            line = *end == L'\n' ? end + 1 : end;
        }
        while (CatTalkSpace(*line) || *line == L'\n') {
            ++line;
        }
        if (!*line) {
            return rows;
        }
    }
    if (rows.count) {
        wchar_t* last = rows.text[rows.count - 1];
        int n = lstrlenW(last);
        if (n > 0) {
            --n;
            if (n > 0 && last[n] >= 0xDC00 && last[n] <= 0xDFFF) {
                --n;
            }
        }
        last[n++] = L'\u2026';
        last[n] = 0;
    }
    return rows;
}

struct CatTalkOverlayText {
    OverlayImage image;
    wchar_t text[kCatTalkTextCapacity];
};
CatTalkOverlayText g_cat_talk_overlay_text = {};

bool UploadCatTalkOverlayText(const wchar_t* text) {
    CatTalkOverlayText& cached = g_cat_talk_overlay_text;
    constexpr int width = 480, height = 165;
    const CatTalkRows rows = WrapCatTalk(text, 45.0f, width - 12.0f);
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) {
        return false;
    }
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* memory = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &memory, nullptr, 0);
    HFONT font = CreateFontW(-static_cast<int>(rows.size), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (!bitmap || !memory || !font) {
        if (bitmap) DeleteObject(bitmap);
        if (font) DeleteObject(font);
        DeleteDC(dc);
        return false;
    }
    HGDIOBJ old_bitmap = SelectObject(dc, bitmap);
    HGDIOBJ old_font = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    std::memset(memory, 0, width * height * 4);
    const int spacing = static_cast<int>(rows.size * 1.12f);
    for (int i = 0; i < rows.count; ++i) {
        const int top = (height - spacing * rows.count) / 2 + i * spacing;
        RECT box = {0, top, width, top + spacing};
        DrawTextW(dc, rows.text[i], -1, &box, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    GdiFlush();
    auto* rgba = static_cast<unsigned char*>(memory);
    for (int i = 0; i < width * height; ++i, rgba += 4) {
        rgba[3] = rgba[0];
        rgba[0] = rgba[1] = rgba[2] = 255;
    }
    int saved_texture = 0, saved_buffer = 0, alignment = 0, row_length = 0, skip_rows = 0, skip_pixels = 0;
    g_gl.get_integerv(kGlTextureBinding2D, &saved_texture);
    g_gl.get_integerv(0x88EF, &saved_buffer);
    g_gl.get_integerv(0x0CF5, &alignment);
    g_gl.get_integerv(0x0CF2, &row_length);
    g_gl.get_integerv(0x0CF3, &skip_rows);
    g_gl.get_integerv(0x0CF4, &skip_pixels);
    g_sh.bind_buffer(0x88EC, 0);
    g_sh.pixel_storei(0x0CF5, 4);
    g_sh.pixel_storei(0x0CF2, 0);
    g_sh.pixel_storei(0x0CF3, 0);
    g_sh.pixel_storei(0x0CF4, 0);
    if (!cached.image.texture) {
        g_sh.gen_textures(1, &cached.image.texture);
    }
    if (cached.image.texture) {
        g_sh.bind_texture(kGlTexture2D, cached.image.texture);
        g_sh.tex_image_2d(kGlTexture2D, 0, 0x8058, width, height, 0, 0x1908, 0x1401, memory);
        g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2601);
        g_sh.tex_parameteri(kGlTexture2D, 0x2800, 0x2601);
        g_sh.tex_parameteri(kGlTexture2D, 0x2802, 0x812F);
        g_sh.tex_parameteri(kGlTexture2D, 0x2803, 0x812F);
        cached.image.width = width;
        cached.image.height = height;
        lstrcpynW(cached.text, text, kCatTalkTextCapacity);
    }
    g_sh.bind_texture(kGlTexture2D, saved_texture);
    g_sh.pixel_storei(0x0CF5, alignment);
    g_sh.pixel_storei(0x0CF2, row_length);
    g_sh.pixel_storei(0x0CF3, skip_rows);
    g_sh.pixel_storei(0x0CF4, skip_pixels);
    g_sh.bind_buffer(0x88EC, saved_buffer);
    SelectObject(dc, old_font);
    SelectObject(dc, old_bitmap);
    DeleteObject(font);
    DeleteObject(bitmap);
    DeleteDC(dc);
    return cached.image.texture != 0;
}

void DrawCatTalkText(const wchar_t* text, float x, float y, float size, float width, OverlayColor ink) {
    for (const wchar_t* c = text; *c; ++c) {
        if (*c > 126) {
            CatTalkOverlayText& cached = g_cat_talk_overlay_text;
            if ((cached.image.texture && lstrcmpW(cached.text, text) == 0) || UploadCatTalkOverlayText(text)) {
                const float height = width * cached.image.height / cached.image.width;
                OverlayImageRect(&cached.image, x - width * 0.5f, y - height * 0.5f, width, height, ink);
                return;
            }
            break;
        }
    }
    const CatTalkRows rows = WrapCatTalk(text, size, width);
    for (int i = 0; i < rows.count; ++i) {
        char row[kCatTalkRowCapacity];
        int n = 0;
        for (; rows.text[i][n]; ++n) {
            const wchar_t c = rows.text[i][n];
            row[n] = c <= 126 ? static_cast<char>(c) : '?';
        }
        row[n] = 0;
        const float line_y = y + (i - (rows.count - 1) * 0.5f) * rows.size * 1.05f;
        if (!GameFontText(x, line_y, rows.size, row, ink, true)) {
            CardText(x, line_y - size * 0.19f, size / 21.0f, row, ink, true);
        }
    }
}
