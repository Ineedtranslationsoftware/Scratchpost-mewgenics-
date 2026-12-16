bool ScratchpostPathMatchesDisk(const char* candidate) {
    if (!candidate || !candidate[0]) {
        return false;
    }
    if (std::strchr(candidate, '*') || std::strchr(candidate, '?')) {
        char parent[MAX_PATH];
        lstrcpynA(parent, candidate, sizeof(parent));
        int slash = -1;
        for (int i = 0; parent[i]; ++i) {
            if (parent[i] == '\\' || parent[i] == '/') {
                slash = i;
            }
        }
        if (slash <= 0) {
            return false;
        }
        parent[slash] = 0;
        const DWORD attr = GetFileAttributesA(parent);
        return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }
    return GetFileAttributesA(candidate) != INVALID_FILE_ATTRIBUTES;
}

bool ScratchpostResolveInPacks(char* out, SIZE_T cap, const char* name, bool skip_content_pack) {
    if (!out || cap == 0 || !name || !name[0]) {
        return false;
    }
    const char* direct = name;
    if (direct[0] == '.' && direct[1] == '.' && (direct[2] == '\\' || direct[2] == '/')) {
        direct += 3;
    }
    for (int i = 0; i < g_scratchpost_count; ++i) {
        if (skip_content_pack && i == g_scratchpost_content) {
            continue;
        }
        char base[MAX_PATH];
        char cand[MAX_PATH];
        if (ScratchpostPath(base, sizeof(base), g_scratchpost_packs[i].root, "Dll") &&
            ScratchpostPath(cand, sizeof(cand), base, name) &&
            ScratchpostPathMatchesDisk(cand)) {
            if (StringLength(cand) + 1 <= cap) {
                lstrcpynA(out, cand, static_cast<int>(cap));
                return true;
            }
        }
        if (direct[0] &&
            ScratchpostPath(cand, sizeof(cand), g_scratchpost_packs[i].root, direct) &&
            ScratchpostPathMatchesDisk(cand)) {
            if (StringLength(cand) + 1 <= cap) {
                lstrcpynA(out, cand, static_cast<int>(cap));
                return true;
            }
        }
    }
    return false;
}

bool BuildConfigPath(char* out, SIZE_T cap, const char* name) {
    if (!out || cap == 0 || !name) {
        return false;
    }
    if (g_scratchpost_discovered) {
        const bool is_reab_ini =
            TextEquals(name, "reabandoned_settings.ini") ||
            TextEquals(name, "..\\reabandoned_settings.ini") ||
            TextEquals(name, "../reabandoned_settings.ini");
        if (ScratchpostContent()) {
            char base[MAX_PATH];
            char primary[MAX_PATH];
            if (!ScratchpostPath(base, sizeof(base), g_scratchpost_packs[g_scratchpost_content].root, "Dll") ||
                !ScratchpostPath(primary, sizeof(primary), base, name)) {
                return false;
            }
            if (is_reab_ini || ScratchpostPathMatchesDisk(primary) ||
                TextEquals(name, "class_gimmicks_rules.txt") ||
                TextEquals(name, "Scratchpost")) {
                if (StringLength(primary) + 1 > cap) return false;
                lstrcpynA(out, primary, static_cast<int>(cap));
                return true;
            }
            if (ScratchpostResolveInPacks(out, cap, name, true)) {
                return true;
            }
            if (StringLength(primary) + 1 > cap) return false;
            lstrcpynA(out, primary, static_cast<int>(cap));
            return true;
        }
        if (is_reab_ini) {
            return false;
        }
        return ScratchpostResolveInPacks(out, cap, name, false);
    }
    char path[MAX_PATH];
    const DWORD n = GetModuleFileNameA(g_module, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) {
        return false;
    }
    int slash = -1;
    for (int i = 0; path[i]; ++i) {
        if (path[i] == '\\' || path[i] == '/') {
            slash = i;
        }
    }
    if (slash < 0) {
        return false;
    }
    const SIZE_T dirlen = static_cast<SIZE_T>(slash) + 1;
    if (dirlen + StringLength(name) + 1 > cap) {
        return false;
    }
    MemoryCopyBytes(out, path, dirlen);
    MemoryCopyBytes(out + dirlen, name, StringLength(name) + 1);
    return true;
}

bool BuildSettingsPath(char* out, SIZE_T cap, const char* name) {
    if (BuildConfigPath(out, cap, name) &&
        GetFileAttributesA(out) != INVALID_FILE_ATTRIBUTES) {
        return true;
    }
    char up[MAX_PATH];
    wsprintfA(up, "..\\%s", name);
    return BuildConfigPath(out, cap, up);
}
