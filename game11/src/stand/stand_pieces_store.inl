struct StandSymbolField {
    const char* field;
    const char* symbol;
};
const StandSymbolField kStandSymbolFields[] = {
    {"texture", "fur"}, {"palette", "colour"}, {"body", "body"}, {"head", "head"},
    {"tail", "tail"}, {"arm1", "arms"}, {"arm2", "arms"}, {"leg1", "legs"}, {"leg2", "legs"},
    {"ear1", "ears"}, {"ear2", "ears"}, {"eye1", "eyes"}, {"eye2", "eyes"},
    {"eyebrow1", "eyes"}, {"eyebrow2", "eyes"}, {"mouth", "mouth"},
};

const void* StandPassiveDefinition(const char* id);

const char* StandPieceGroup(const char* id) {
    const void* piece = GonFieldNode(StandPassiveDefinition(id), "stand_piece");
    if (GonNodeType(piece) != 3) {
        return nullptr;
    }
    for (const StandSymbolField& f : kStandSymbolFields) {
        int value = 0;
        if (ReadGonSignedInt(piece, f.field, -1, 1000000, &value)) {
            return f.symbol;
        }
    }
    return nullptr;
}

constexpr int kStandStorePieces = 16;
constexpr int kStandStoreCats = 256;
struct StandCatPieces {
    long long cat_id;
    int level_done;
    int count;
    char ids[kStandStorePieces][kIdBufSize];
};
StandCatPieces* g_stand_store = nullptr;
int g_stand_store_count = 0;
char g_stand_store_path[MAX_PATH * 2] = {};

void StandStoreLog(const char* text) {
    Log(kOwner, text);
}

bool StandStorePath(char* out, int cap) {
    char path[MAX_PATH * 2];
    if (!CardSavePath(path, sizeof(path))) {
        return false;
    }
    const int n = lstrlenA(path);
    const int suffix = lstrlenA(".reat_cards");
    if (n <= suffix || lstrcmpiA(path + n - suffix, ".reat_cards") != 0 || n + 2 >= cap) {
        return false;
    }
    lstrcpyA(path + n - suffix, ".reat_stand");
    lstrcpynA(out, path, cap);
    return true;
}

bool LoadStandStore() {
    char path[MAX_PATH * 2];
    if (!StandStorePath(path, sizeof(path))) {
        return false;
    }
    if (!g_stand_store) {
        g_stand_store = static_cast<StandCatPieces*>(
            HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(StandCatPieces) * kStandStoreCats));
        if (!g_stand_store) return false;
    }
    if (lstrcmpiA(path, g_stand_store_path) == 0) {
        return true;
    }
    lstrcpyA(g_stand_store_path, path);
    g_stand_store_count = 0;
    char* text = ReadCardFile(path);
    for (char* line = text; line && *line && g_stand_store_count < kStandStoreCats;) {
        char* end = line;
        while (*end && *end != '\n') ++end;
        const char next = *end;
        *end = 0;
        if (MemoryEquals(line, "levelups ", 9)) {
            if (!next) break;
            line = end + 1;
            continue;
        }
        StandCatPieces& e = g_stand_store[g_stand_store_count];
        e = {};
        int field = 0;
        for (char* p = line; *p;) {
            while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
            char* word = p;
            while (*p && *p != ' ' && *p != '\t' && *p != '\r') ++p;
            const char saved = *p;
            *p = 0;
            if (word[0]) {
                if (field == 0) {
                    long long v = 0;
                    for (const char* d = word; *d >= '0' && *d <= '9'; ++d) v = v * 10 + (*d - '0');
                    e.cat_id = v;
                } else if (field == 1) {
                    int v = 0;
                    for (const char* d = word; *d >= '0' && *d <= '9'; ++d) v = v * 10 + (*d - '0');
                    e.level_done = v;
                } else if (e.count < kStandStorePieces) {
                    lstrcpynA(e.ids[e.count++], word, kIdBufSize);
                }
                ++field;
            }
            *p = saved;
        }
        if (e.cat_id) ++g_stand_store_count;
        if (!next) break;
        line = end + 1;
    }
    if (text) HeapFree(GetProcessHeap(), 0, text);
    char log[MAX_PATH * 2 + 64];
    wsprintfA(log, "stand pieces: %d cats read from %s", g_stand_store_count, path);
    StandStoreLog(log);
    return true;
}

void SaveStandStore() {
    if (!g_stand_store || !g_stand_store_path[0]) {
        return;
    }
    const SIZE_T cap = static_cast<SIZE_T>(g_stand_store_count) * (48 + kStandStorePieces * kIdBufSize) + 16;
    char* out = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, cap));
    if (!out) return;
    SIZE_T used = 0;
    for (int i = 0; i < g_stand_store_count; ++i) {
        const StandCatPieces& e = g_stand_store[i];
        char head[64];
        const unsigned long long id = static_cast<unsigned long long>(e.cat_id);
        char digits[24];
        int nd = 0;
        unsigned long long v = id;
        do { digits[nd++] = static_cast<char>('0' + v % 10); v /= 10; } while (v && nd < 23);
        int hp = 0;
        while (nd) head[hp++] = digits[--nd];
        head[hp] = 0;
        wsprintfA(head + hp, " %d", e.level_done);
        used = AppendText(out, used, cap, head);
        for (int k = 0; k < e.count; ++k) {
            used = AppendText(out, used, cap, " ");
            used = AppendText(out, used, cap, e.ids[k]);
        }
        used = AppendText(out, used, cap, "\r\n");
    }
    HANDLE file = CreateFileA(g_stand_store_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, out, static_cast<DWORD>(used), &written, nullptr);
        CloseHandle(file);
    } else {
        StandStoreLog("stand pieces: could not write the file");
    }
    HeapFree(GetProcessHeap(), 0, out);
}

long long StandCatId(const void* cat_data) {
    const char* cat = static_cast<const char*>(cat_data);
    if (!cat || !IsReadableAddress(cat + kCatDataCatIdOffset, sizeof(long long))) {
        return 0;
    }
    return *reinterpret_cast<const long long*>(cat + kCatDataCatIdOffset);
}

StandCatPieces* StandStoreFor(long long cat_id, bool create) {
    if (!cat_id || !LoadStandStore()) {
        return nullptr;
    }
    for (int i = 0; i < g_stand_store_count; ++i) {
        if (g_stand_store[i].cat_id == cat_id) return &g_stand_store[i];
    }
    if (!create) {
        return nullptr;
    }
    if (g_stand_store_count >= kStandStoreCats) {
        MemoryCopyBytes(g_stand_store, g_stand_store + 1, sizeof(StandCatPieces) * (kStandStoreCats - 1));
        --g_stand_store_count;
    }
    StandCatPieces& e = g_stand_store[g_stand_store_count++];
    e = {};
    e.cat_id = cat_id;
    return &e;
}

void StandStoreAddPiece(StandCatPieces* e, const char* id) {
    if (!e || !id || !id[0]) {
        return;
    }
    const char* group = StandPieceGroup(id);
    int kept = 0;
    for (int i = 0; i < e->count; ++i) {
        const char* g = StandPieceGroup(e->ids[i]);
        const bool same = lstrcmpA(e->ids[i], id) == 0 || (group && g && lstrcmpA(g, group) == 0);
        if (!same) {
            if (kept != i) lstrcpynA(e->ids[kept], e->ids[i], kIdBufSize);
            ++kept;
        }
    }
    e->count = kept;
    if (e->count >= kStandStorePieces) {
        MemoryCopyBytes(e->ids[0], e->ids[1], kIdBufSize * (kStandStorePieces - 1));
        --e->count;
    }
    lstrcpynA(e->ids[e->count++], id, kIdBufSize);
}

int StandOwnerPieces(const void* cat_data, const char* prefix, char (*out)[kIdBufSize], int cap) {
    const char* cat = static_cast<const char*>(cat_data);
    const SIZE_T prefix_length = prefix ? StringLength(prefix) : 0;
    int n = 0;
    for (int i = 0; cat && i < kInheritedSlots && n < cap; ++i) {
        char id[kIdBufSize] = {};
        if (StdStringReadValue(cat + kPassiveArrayOffset + i * kPassiveArrayStride, id, sizeof(id)) &&
            id[0] && prefix_length && MemoryEquals(id, prefix, prefix_length)) {
            lstrcpynA(out[n++], id, kIdBufSize);
        }
    }
    const StandCatPieces* e = StandStoreFor(StandCatId(cat_data), false);
    for (int i = 0; e && i < e->count && n < cap; ++i) {
        lstrcpynA(out[n++], e->ids[i], kIdBufSize);
    }
    return n;
}

int StandOwnerPowerPassives(const void* cat_data, const char* pieces, const char* powers,
                            char (*out)[kIdBufSize], int cap) {
    int n = StandOwnerPieces(cat_data, pieces, out, cap);
    const char* cat = static_cast<const char*>(cat_data);
    const SIZE_T length = powers ? StringLength(powers) : 0;
    const SIZE_T pieces_length = pieces ? StringLength(pieces) : 0;
    for (int i = 0; cat && length && i < kInheritedSlots && n < cap; ++i) {
        const char* slot = cat + kPassiveArrayOffset + i * kPassiveArrayStride;
        char id[kIdBufSize] = {};
        if (!StdStringReadValue(slot, id, sizeof(id)) || !id[0] || !MemoryEquals(id, powers, length) ||
            (pieces_length && MemoryEquals(id, pieces, pieces_length))) {
            continue;
        }
        const int tier = IsReadableAddress(slot + 0x20, sizeof(int)) &&
                                 *reinterpret_cast<const int*>(slot + 0x20) >= 2
                             ? 2 : 1;
        char* o = out[n++];
        lstrcpynA(o, id, kIdBufSize - 2);
        const int end = static_cast<int>(StringLength(o));
        o[end] = '#';
        o[end + 1] = static_cast<char>('0' + tier);
        o[end + 2] = 0;
    }
    return n;
}
