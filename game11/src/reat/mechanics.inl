bool ReadMechanicBlocks(const char* data, int size) {
    GonTextReader r{data, data + size};
    GonToken type, open, key, value;
    const int start_count = g_gimmick_rule_count;
    auto fail = [&](const char* reason, const char* name) {
        g_gimmick_rule_count = start_count;
        if (g_log) {
            char msg[192];
            wsprintfA(msg, "Scratchpost: rule '%s' %s", name && name[0] ? name : "?", reason);
            Log(kOwner, msg);
        }
        return false;
    };
    while (r.Next(&type)) {
        if (type.Opens() || type.Closes() || !type.size || type.size >= 32 ||
            !r.Next(&open) || !open.Is('{')) {
            return fail("has invalid header or missing '{'", "");
        }
        GimmickRule rule = {};
        CopyRuleToken(rule.type, sizeof(rule.type), type.at, type.size);
        GonPartFields args{};
        for (;;) {
            if (!r.Next(&key)) return fail("ended before closing '}'", rule.type);
            if (key.Is('}')) break;
            if (!key.size || key.Opens() || key.Closes() || !r.Next(&value) || value.Closes()) {
                return fail("has malformed field", rule.type);
            }
            if (key.Named("subject")) {
                if (rule.passive[0] || value.Opens() || !value.size || value.size >= sizeof(rule.passive)) {
                    return fail("has invalid or duplicate 'subject'", rule.type);
                }
                CopyRuleToken(rule.passive, sizeof(rule.passive), value.at, value.size);
                continue;
            }
            if (args.size) args.Raw(' ');
            if (key.Named("positional")) {
                if (value.Opens()) return fail("has non-scalar 'positional'", rule.type);
                for (int j = 0; j < value.size; ++j) args.Raw(value.at[j]);
            } else {
                args.Add(key.at, key.size);
                args.Raw('=');
                if (value.Opens()) {
                    const char close = value.Is('[') ? ']' : '}';
                    if (!ReadGonPartValue(&r, value, &args) || r.p[-1] != close) {
                        return fail("has unclosed '[' or '{' value", rule.type);
                    }
                } else {
                    args.Add(value.at, value.size);
                }
            }
            if (args.cut) return fail("arguments exceeded 1024 characters", rule.type);
        }
        if (!rule.passive[0]) return fail("is missing required 'subject'", rule.type);
        CopyRuleText(rule.args, sizeof(rule.args), args.text);
        if (!g_gimmick_rules.Push(rule)) return fail("out of memory", rule.type);
    }
    return true;
}

bool ReadMechanicFile(const char* path) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = GetFileSize(h, nullptr), got = 0;
    char* buf = n && n <= 1024 * 1024 ? static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, n)) : nullptr;
    const bool ok = buf && ReadFile(h, buf, n, &got, nullptr) && got == n && ReadMechanicBlocks(buf, n);
    if (buf) HeapFree(GetProcessHeap(), 0, buf);
    CloseHandle(h);
    return ok;
}

bool LoadMechanicsFolder(const char* folder) {
    char path[MAX_PATH];
    if (lstrlenA(folder) + 8 >= MAX_PATH) return false;
    wsprintfA(path, "%s\\*.gon", folder);
    WIN32_FIND_DATAA found;
    HANDLE it = FindFirstFileA(path, &found);
    if (it == INVALID_HANDLE_VALUE) return false;
    struct MechanicFileName { char text[MAX_PATH]; };
    ScratchpostList<MechanicFileName> names = {};
    bool ok = true;
    do {
        if (found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (lstrlenA(folder) + 1 + lstrlenA(found.cFileName) >= MAX_PATH) {
            ok = false;
            break;
        }
        MechanicFileName* slot = names.Emplace();
        if (!slot) {
            ok = false;
            break;
        }
        int i = names.count - 1;
        while (i > 0 && lstrcmpiA(names[i - 1].text, found.cFileName) > 0) {
            lstrcpyA(names[i].text, names[i - 1].text);
            --i;
        }
        lstrcpyA(names[i].text, found.cFileName);
    } while (FindNextFileA(it, &found));
    if (GetLastError() != ERROR_NO_MORE_FILES) ok = false;
    FindClose(it);
    if (!ok) {
        names.Free();
        return false;
    }
    for (int i = 0; i < names.count; ++i) {
        wsprintfA(path, "%s\\%s", folder, names[i].text);
        if (!ReadMechanicFile(path)) {
            Log(kOwner, "Scratchpost: could not load this file, skipped all its blocks");
            Log(kOwner, path);
            ok = false;
        }
    }
    const int loaded_files = names.count;
    names.Free();
    return ok && loaded_files > 0;
}

void LoadMechanicBlocks() {
    char folder[MAX_PATH];
    if (!BuildConfigPath(folder, sizeof(folder), "Scratchpost") || !LoadMechanicsFolder(folder)) {
        Log(kOwner, "Scratchpost: check Dll/Scratchpost for missing or malformed .gon files");
    }
}

void ReadWatchedStatus(const GimmickRule& rule, char* status, char* gate) {
    if (GetRuleArg(rule.args, "status", status, kIdBufSize)) {
        CopyRuleText(gate, kIdBufSize, rule.passive);
    } else {
        CopyRuleText(status, kIdBufSize, rule.passive);
        gate[0] = 0;
    }
}

bool WatchedStatusEnabled(void* holder, const char* gate) {
    return !gate[0] || TextEquals(gate, "*") || CharacterHasPassive(holder, gate, nullptr);
}

bool MeterOwnerEnabled(void* holder, const char* owner) {
    return owner[0] != '@' || CharacterHasGonPart(holder, owner, nullptr);
}
