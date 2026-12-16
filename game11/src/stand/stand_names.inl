constexpr int kMaxRunStandNames = 256;
struct RunStandName {
    long long cat_id;
    char key[kStandNameKeySize];
};
struct RunStandNames {
    RunStandName names[kMaxRunStandNames];
    int count;
    bool loaded;
    char path[MAX_PATH * 2];
};
RunStandNames g_run_stand_names = {};

bool StandNamesPath(char* out, int cap) {
    if (!CardSavePath(out, cap)) {
        return false;
    }
    const int n = lstrlenA(out);
    const int suffix = lstrlenA(".reat_cards");
    if (n < suffix || lstrcmpiA(out + n - suffix, ".reat_cards") != 0 ||
        n - suffix + lstrlenA(".reat_stands") >= cap) {
        return false;
    }
    lstrcpyA(out + n - suffix, ".reat_stands");
    return true;
}

void LoadRunStandNames() {
    char path[MAX_PATH * 2];
    if (!StandNamesPath(path, sizeof(path))) {
        return;
    }
    RunStandNames& s = g_run_stand_names;
    if (s.loaded && lstrcmpiA(s.path, path) == 0) {
        return;
    }
    s.count = 0;
    s.loaded = true;
    lstrcpyA(s.path, path);
    char* text = ReadCardFile(path);
    if (!text) {
        return;
    }
    for (const char* c = text; *c && s.count < kMaxRunStandNames;) {
        long long id = 0;
        const bool negative = *c == '-';
        if (negative) {
            ++c;
        }
        while (*c >= '0' && *c <= '9') {
            id = id * 10 + (*c - '0');
            ++c;
        }
        while (*c == ' ') {
            ++c;
        }
        const char* key = c;
        while (*c && *c != ' ' && *c != '\r' && *c != '\n') {
            ++c;
        }
        const int length = static_cast<int>(c - key);
        if (id != 0 && length > 0 && length < kStandNameKeySize) {
            RunStandName& e = s.names[s.count++];
            e.cat_id = negative ? -id : id;
            MemoryCopyBytes(e.key, key, length);
            e.key[length] = 0;
        }
        while (*c && *c != '\n') {
            ++c;
        }
        if (*c) {
            ++c;
        }
    }
    HeapFree(GetProcessHeap(), 0, text);
}

void SaveRunStandNames() {
    RunStandNames& s = g_run_stand_names;
    if (!s.loaded || !s.path[0]) {
        return;
    }
    const SIZE_T cap = static_cast<SIZE_T>(s.count) * (kStandNameKeySize + 32) + 1;
    char* out = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, cap));
    if (!out) {
        return;
    }
    SIZE_T used = 0;
    for (int i = 0; i < s.count; ++i) {
        used += wsprintfA(out + used, "%I64d %s\r\n", s.names[i].cat_id, s.names[i].key);
    }
    HANDLE file = CreateFileA(s.path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, out, static_cast<DWORD>(used), &written, nullptr);
        CloseHandle(file);
    } else {
        Log(kOwner, "stand names: could not write the run's stand name file");
    }
    HeapFree(GetProcessHeap(), 0, out);
}

bool StandNamePerRun(void* owner) {
    void* cat = ShieldUnitCatData(owner);
    if (!cat || !IsReadableAddress(static_cast<const char*>(cat) + kCatDataClassStringOffset,
                                   0x20)) {
        return false;
    }
    const char* class_string = static_cast<const char*>(cat) + kCatDataClassStringOffset;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "stand_name_per_run") &&
            StdStringEquals(class_string, g_gimmick_rules[i].passive)) {
            return true;
        }
    }
    return false;
}

const char* StandRunNameFor(void* owner) {
    if (!owner || !StandNamePerRun(owner)) {
        return nullptr;
    }
    const long long cat_id = CardCatIdQuiet(owner);
    if (!cat_id) {
        return nullptr;
    }
    LoadStandNames();
    if (g_stand_name_count == 0) {
        return nullptr;
    }
    LoadRunStandNames();
    RunStandNames& s = g_run_stand_names;
    for (int i = 0; i < s.count; ++i) {
        if (s.names[i].cat_id == cat_id) {
            return s.names[i].key;
        }
    }
    if (s.count >= kMaxRunStandNames) {
        return nullptr;
    }
    RunStandName& e = s.names[s.count++];
    e.cat_id = cat_id;
    lstrcpynA(e.key, g_stand_name_keys[RunStartRoll(g_stand_name_count)], sizeof(e.key));
    SaveRunStandNames();
    char text[200];
    wsprintfA(text, "stand names: cat %I64d drew %s for this run", cat_id, e.key);
    Log(kOwner, text);
    return e.key;
}

void StandNamesNewRun() {
    char path[MAX_PATH * 2];
    RunStandNames& s = g_run_stand_names;
    s.count = 0;
    if (!StandNamesPath(path, sizeof(path))) {
        s.loaded = false;
        return;
    }
    s.loaded = true;
    lstrcpyA(s.path, path);
    SaveRunStandNames();
    Log(kOwner, "stand names: a new run, every cat draws a new stand name");
}
