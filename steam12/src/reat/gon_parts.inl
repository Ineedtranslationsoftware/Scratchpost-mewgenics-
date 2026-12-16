enum { kPartTier = 1, kPartMinLevel = 2, kPartUnit = 4 };
struct GonPartKind {
    const char* name;
    const char* kind;
    const char* tier_keys;
    int flags;
};
#include "gon_part_names.inl"
constexpr int kGonPartKindCount = sizeof(kGonPartKinds) / sizeof(kGonPartKinds[0]);
constexpr const char* kGonPartCarrier = "FurnitureStats";
constexpr int kGonPartText = 1024;
constexpr int kMaxGonPartFields = 48;

int FindGonPartKind(const char* name) {
    int low = 0, high = kGonPartKindCount - 1;
    while (low <= high) {
        const int mid = (low + high) / 2;
        const int c = std::strcmp(name, kGonPartKinds[mid].name);
        if (c == 0) {
            return mid;
        }
        if (c < 0) {
            high = mid - 1;
        } else {
            low = mid + 1;
        }
    }
    return -1;
}

struct GonPartFields {
    char text[kGonPartText];
    int size;
    bool cut;
    void Clear() {
        text[0] = 0;
        size = 0;
        cut = false;
    }
    void Raw(char c) {
        if (size + 1 >= kGonPartText) {
            cut = true;
            return;
        }
        text[size++] = c;
        text[size] = 0;
    }
    void Add(const char* s, int n) {
        for (int i = 0; i < n; ++i) {
            Raw(s[i] == ' ' ? '_' : s[i]);
        }
    }
    void Number(const char* s) {
        Clear();
        int n = 0;
        while (s[n] >= '0' && s[n] <= '9') {
            ++n;
        }
        Raw(' ');
        Add("tier=", 5);
        if (n == 0 || s[n]) {
            Raw('1');
        } else {
            Add(s, n);
        }
    }
};

void GonPartId(const char* kind, const char* fields, char* out) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (const char* p = kind; *p; ++p) {
        h = (h ^ static_cast<unsigned char>(*p)) * 0x100000001b3ull;
    }
    for (const char* p = fields; *p; ++p) {
        h = (h ^ static_cast<unsigned char>(*p)) * 0x100000001b3ull;
    }
    out[0] = '@';
    for (int i = 0; i < 16; ++i) {
        out[1 + i] = "0123456789ABCDEF"[(h >> (60 - 4 * i)) & 15];
    }
    out[17] = 0;
}

struct GonPart {
    char owner[kIdBufSize];
    int kind;
    int tier;
    bool plain;
    bool done;
    GonPartFields fields;
};
struct GonPartFile {
    GonPart* parts;
    int count;
    int capacity;
    bool heap_owned = false;
};

struct GonToken {
    const char* at;
    int size;
    bool quoted;
    bool Is(char c) const { return !quoted && size == 1 && *at == c; }
    bool Opens() const { return Is('{') || Is('['); }
    bool Closes() const { return Is('}') || Is(']'); }
    int NameSize() const {
        int n = 0;
        while (n < size && at[n] != '.') {
            ++n;
        }
        return n;
    }
    bool Named(const char* s) const {
        const int n = static_cast<int>(StringLength(s));
        return n == NameSize() && MemoryEquals(at, s, n);
    }
};

struct GonTextReader {
    const char* p;
    const char* end;
    bool Next(GonToken* t) {
        for (;;) {
            while (p < end && (static_cast<unsigned char>(*p) <= ' ' || *p == ',' || *p == ':' || *p == '=' ||
                               static_cast<unsigned char>(*p) == 0xEF || static_cast<unsigned char>(*p) == 0xBB ||
                               static_cast<unsigned char>(*p) == 0xBF)) {
                ++p;
            }
            if (p >= end) {
                return false;
            }
            if (*p == '#' || (*p == '/' && p + 1 < end && p[1] == '/')) {
                while (p < end && *p != '\n') {
                    ++p;
                }
                continue;
            }
            if (*p == '/' && p + 1 < end && p[1] == '*') {
                p += 2;
                while (p + 1 < end && !(*p == '*' && p[1] == '/')) {
                    ++p;
                }
                p = p + 2 < end ? p + 2 : end;
                continue;
            }
            break;
        }
        if (*p == '{' || *p == '}' || *p == '[' || *p == ']') {
            *t = {p++, 1, false};
            return true;
        }
        if (*p == '"') {
            const char* a = ++p;
            while (p < end && *p != '"') {
                p += *p == '\\' && p + 1 < end ? 2 : 1;
            }
            *t = {a, static_cast<int>(p - a), true};
            p = p < end ? p + 1 : end;
            return true;
        }
        const char* a = p;
        while (p < end && static_cast<unsigned char>(*p) > ' ' && *p != ',' && *p != ':' && *p != '=' && *p != '{' &&
               *p != '}' && *p != '[' && *p != ']' && *p != '"') {
            ++p;
        }
        *t = {a, static_cast<int>(p - a), false};
        return true;
    }
};

bool ReadGonPartValue(GonTextReader* r, GonToken v, GonPartFields* out) {
    if (!v.Opens()) {
        out->Add(v.at, v.size);
        return true;
    }
    const bool list = v.Is('[');
    GonToken t;
    for (bool first = true; r->Next(&t); first = false) {
        if (t.Closes()) {
            return true;
        }
        if (t.Opens()) {
            return false;
        }
        if (!first) {
            out->Raw(list ? ',' : '+');
        }
        out->Add(t.at, t.size);
        if (!list) {
            GonToken value;
            if (!r->Next(&value) || value.Opens() || value.Closes()) {
                return false;
            }
            out->Raw(':');
            out->Add(value.at, value.size);
        }
    }
    return false;
}

constexpr int kMaxGonDepth = 48;

void ReadGonParts(const char* text, int size, bool passives_file, GonPartFile* file) {
    GonTextReader r = {text, text + size};
    static GonToken path[kMaxGonDepth];
    int depth = 0;
    GonToken key;
    while (r.Next(&key)) {
        if (key.Closes()) {
            depth = depth > 0 ? depth - 1 : 0;
            continue;
        }
        if (key.Opens()) {
            if (depth >= kMaxGonDepth) {
                return;
            }
            path[depth++] = {};
            continue;
        }
        const bool in_list = depth > 0 && path[depth - 1].size == 0;
        GonTextReader ahead = r;
        GonToken value;
        if (!ahead.Next(&value)) {
            return;
        }
        if (in_list && !value.Opens()) {
            continue;
        }
        r = ahead;
        char name[kIdBufSize];
        CopyRuleToken(name, sizeof(name), key.at, key.size);
        bool tooltips = false;
        for (int i = 0; i < depth; ++i) {
            tooltips = tooltips || path[i].Named("keyword_tooltips");
        }
        const int kind = depth > 0 && !in_list && !tooltips ? FindGonPartKind(name) : -1;
        if (kind < 0) {
            if (value.Opens()) {
                if (depth >= kMaxGonDepth) {
                    return;
                }
                path[depth++] = value.Is('[') ? GonToken{} : key;
            }
            continue;
        }
        if (file->count >= file->capacity) {
            if (file->heap_owned) {
                const int next_cap = file->capacity > 0 ? file->capacity * 2 : 512;
                GonPart* grown = static_cast<GonPart*>(HeapReAlloc(
                    GetProcessHeap(), HEAP_ZERO_MEMORY, file->parts,
                    static_cast<SIZE_T>(next_cap) * sizeof(GonPart)));
                if (grown) {
                    file->parts = grown;
                    file->capacity = next_cap;
                }
            }
            if (file->count >= file->capacity) {
                Log(kOwner, "passive parts: too many in one file; the rest are ignored");
                return;
            }
        }
        GonPart& part = file->parts[file->count];
        MemoryZeroBytes(&part, sizeof(part));
        part.kind = kind;
        CopyRuleToken(part.owner, sizeof(part.owner), path[0].at, path[0].NameSize());
        if (depth > 1) {
            part.tier = path[1].Named("1") ? 1 : path[1].Named("2") ? 2 : 0;
        }
        const int list_depth = part.tier ? 2 : 1;
        part.plain = !(kGonPartKinds[kind].flags & kPartUnit) && passives_file && depth == list_depth + 1 && path[list_depth].Named("passives");
        bool ok = true;
        if (value.Is('{')) {
            for (;;) {
                GonToken field, first;
                if (!r.Next(&field)) {
                    return;
                }
                if (field.Closes()) {
                    break;
                }
                if (field.Opens() || !r.Next(&first) || first.Closes()) {
                    ok = false;
                    break;
                }
                part.fields.Raw(' ');
                part.fields.Add(field.at, field.size);
                part.fields.Raw('=');
                if (!ReadGonPartValue(&r, first, &part.fields)) {
                    ok = false;
                    break;
                }
            }
        } else if (value.Opens()) {
            ok = false;
        } else {
            char number[24];
            CopyRuleToken(number, sizeof(number), value.at, value.size);
            part.fields.Number(number);
        }
        if (!ok || part.fields.cut) {
            char log[kIdBufSize * 2 + 100];
            wsprintfA(log, "passive parts: %s in %s could not be read; the rest of its file is ignored", name, part.owner);
            Log(kOwner, log);
            return;
        }
        ++file->count;
    }
}

struct GonPartField {
    const char* key;
    int key_size;
    const char* value;
    int value_size;
};

int SplitGonPartFields(const char* text, GonPartField* out) {
    int count = 0;
    while (*text && count < kMaxGonPartFields) {
        while (*text == ' ') {
            ++text;
        }
        GonPartField f = {text, 0, nullptr, 0};
        while (*text && *text != '=') {
            ++text;
        }
        f.key_size = static_cast<int>(text - f.key);
        f.value = *text ? ++text : text;
        while (*text && *text != ' ') {
            ++text;
        }
        f.value_size = static_cast<int>(text - f.value);
        if (f.key_size > 0) {
            out[count++] = f;
        }
    }
    return count;
}

const GonPartField* FindGonPartField(const GonPartField* fields, int count, const GonPartField& like) {
    for (int i = 0; i < count; ++i) {
        if (fields[i].key_size == like.key_size && MemoryEquals(fields[i].key, like.key, like.key_size)) {
            return &fields[i];
        }
    }
    return nullptr;
}

bool IsGonPartTier(const GonPartField& f) {
    return f.key_size == 4 && MemoryEquals(f.key, "tier", 4);
}

int GonPartTierKey(const GonPartKind& kind, const GonPartField& f) {
    const char* p = kind.tier_keys;
    while (*p) {
        const char* a = p;
        while (*p && *p != ' ') {
            ++p;
        }
        const bool star = p[-1] == '*';
        const int n = static_cast<int>(p - a) - (star ? 1 : 0);
        if (n == f.key_size && MemoryEquals(a, f.key, n)) {
            return star ? 2 : 1;
        }
        while (*p == ' ') {
            ++p;
        }
    }
    return 0;
}

void AddGonPartArg(GonPartFields* out, const GonPartField& f, const char* suffix) {
    if (out->size) {
        out->Raw(' ');
    }
    out->Add(f.key, f.key_size);
    out->Add(suffix, static_cast<int>(StringLength(suffix)));
    out->Raw('=');
    out->Add(f.value, f.value_size);
}

void AddGonPartRule(const GonPartKind& kind, const char* passive, const GonPartFields& args) {
    if (args.cut) {
        Log(kOwner, "passive parts: a part is too long; it is ignored");
        return;
    }
    GimmickRule* rule = g_gimmick_rules.Emplace();
    if (!rule) {
        Log(kOwner, "passive parts: out of memory allocating rule");
        return;
    }
    CopyRuleText(rule->type, sizeof(rule->type), kind.kind);
    CopyRuleText(rule->passive, sizeof(rule->passive), passive);
    CopyRuleText(rule->args, sizeof(rule->args), args.text);
}

void OwnGonPartArgs(const GonPart& part, GonPartFields* out) {
    GonPartField f[kMaxGonPartFields];
    const GonPartKind& kind = kGonPartKinds[part.kind];
    const int count = SplitGonPartFields(part.fields.text, f);
    for (int i = 0; i < count; ++i) {
        if (IsGonPartTier(f[i])) {
            continue;
        }
        const int tiered = GonPartTierKey(kind, f[i]);
        AddGonPartArg(out, f[i], tiered == 1 ? "1" : "");
        if (tiered) {
            AddGonPartArg(out, f[i], "2");
        }
    }
}

int OwnGonPartTier(const GonPart& part) {
    GonPartField f[kMaxGonPartFields];
    const int count = SplitGonPartFields(part.fields.text, f);
    for (int i = 0; i < count; ++i) {
        if (IsGonPartTier(f[i])) {
            return f[i].value_size == 1 && f[i].value[0] < '2' ? 1 : 2;
        }
    }
    return 0;
}

bool GonPartTierFits(const GonPart& part, int tier) {
    const int own = OwnGonPartTier(part);
    return own == 0 || own == tier;
}

bool MergeGonParts(const GonPart& one, const GonPart& two, GonPartFields* out) {
    GonPartField a[kMaxGonPartFields], b[kMaxGonPartFields];
    const GonPartKind& kind = kGonPartKinds[one.kind];
    const int na = SplitGonPartFields(one.fields.text, a);
    const int nb = SplitGonPartFields(two.fields.text, b);
    if (!GonPartTierFits(one, 1) || !GonPartTierFits(two, 2)) {
        return false;
    }
    for (int i = 0; i < na + nb; ++i) {
        const GonPartField& f = i < na ? a[i] : b[i - na];
        const GonPartField* in_one = FindGonPartField(a, na, f);
        const GonPartField* in_two = FindGonPartField(b, nb, f);
        if (IsGonPartTier(f) || (i >= na && in_one)) {
            continue;
        }
        const int tiered = GonPartTierKey(kind, f);
        if (tiered) {
            if (in_one) {
                AddGonPartArg(out, *in_one, tiered == 1 ? "1" : "");
            }
            if (in_two) {
                AddGonPartArg(out, *in_two, "2");
            }
        } else if (!in_one || !in_two || in_one->value_size != in_two->value_size ||
                   !MemoryEquals(in_one->value, in_two->value, in_one->value_size)) {
            return false;
        } else {
            AddGonPartArg(out, f, "");
        }
    }
    return true;
}

struct GonPartKnown {
    char id[24];
    int level;
};
struct GonPartPlace {
    char id[24];
    char owner[kIdBufSize];
    int tier;
};
ScratchpostStableList<GonPartKnown, 128> g_gon_part_known = {};
int& g_gon_part_known_count = g_gon_part_known.count;
ScratchpostList<GonPartPlace> g_gon_part_places = {};
int& g_gon_part_place_count = g_gon_part_places.count;
int g_gon_part_count = 0;
int g_gon_part_files = 0;

const GonPartKnown* FindKnownGonPart(const char* id) {
    for (int i = 0; i < g_gon_part_known_count; ++i) {
        if (TextEquals(g_gon_part_known[i].id, id)) {
            return &g_gon_part_known[i];
        }
    }
    return nullptr;
}

void AddHashedGonPart(const GonPart& part) {
    char id[24];
    const GonPartKind& kind = kGonPartKinds[part.kind];
    GonPartId(kind.kind, part.fields.text, id);
    if (part.plain && part.tier) {
        GonPartPlace* place = g_gon_part_places.Emplace();
        if (!place) {
            Log(kOwner, "passive parts: out of memory for single-tier part");
            return;
        }
        CopyRuleText(place->id, sizeof(place->id), id);
        CopyRuleText(place->owner, sizeof(place->owner), part.owner);
        place->tier = part.tier;
    }
    if (FindKnownGonPart(id)) {
        return;
    }
    GonPartKnown* known_ptr = g_gon_part_known.Emplace();
    if (!known_ptr) {
        Log(kOwner, "passive parts: out of memory for hashed part");
        return;
    }
    GonPartKnown& known = *known_ptr;
    CopyRuleText(known.id, sizeof(known.id), id);
    const int own = OwnGonPartTier(part);
    known.level = own ? own : part.tier == 2 ? 2 : 1;
    static GonPartFields args;
    args.Clear();
    OwnGonPartArgs(part, &args);
    AddGonPartRule(kind, id, args);
}

void AddGonPartRules(GonPartFile* file) {
    static GonPartFields args;
    GonPart* parts = file->parts;
    g_gon_part_count += file->count;
    for (int i = 0; i < file->count; ++i) {
        GonPart& part = parts[i];
        if (part.done) {
            continue;
        }
        const GonPartKind& kind = kGonPartKinds[part.kind];
        args.Clear();
        if (part.plain && !part.tier) {
            OwnGonPartArgs(part, &args);
            AddGonPartRule(kind, part.owner, args);
            continue;
        }
        if (part.plain) {
            constexpr int kMaxPairs = 32;
            int tiers[2][kMaxPairs];
            int counts[2] = {};
            bool fits = true;
            for (int j = 0; j < file->count; ++j) {
                const GonPart& other = parts[j];
                if (other.plain && other.tier && other.kind == part.kind && TextEquals(other.owner, part.owner)) {
                    int& n = counts[other.tier - 1];
                    fits = fits && n < kMaxPairs;
                    if (n < kMaxPairs) {
                        tiers[other.tier - 1][n++] = j;
                    }
                }
            }
            fits = fits && counts[0] == counts[1];
            for (int j = 0; j < counts[0] && fits; ++j) {
                args.Clear();
                fits = MergeGonParts(parts[tiers[0][j]], parts[tiers[1][j]], &args);
            }
            if (fits) {
                for (int j = 0; j < counts[0]; ++j) {
                    args.Clear();
                    MergeGonParts(parts[tiers[0][j]], parts[tiers[1][j]], &args);
                    AddGonPartRule(kind, part.owner, args);
                    parts[tiers[0][j]].done = parts[tiers[1][j]].done = true;
                }
                continue;
            }
            args.Clear();
            if (GonPartTierFits(part, part.tier) &&
                ((kind.flags & kPartTier) || ((kind.flags & kPartMinLevel) && part.tier == 2))) {
                const char* head = kind.flags & kPartMinLevel ? "min_level=2" : part.tier == 2 ? "tier=2" : "tier=1";
                args.Add(head, static_cast<int>(StringLength(head)));
                OwnGonPartArgs(part, &args);
                AddGonPartRule(kind, part.owner, args);
                continue;
            }
        }
        AddHashedGonPart(part);
    }
}

bool EndsWithText(const char* text, const char* end) {
    const int a = lstrlenA(text), b = lstrlenA(end);
    return a >= b && lstrcmpiA(text + a - b, end) == 0;
}

void ReadGonPartFile(const char* path, bool passives_file, GonPartFile* file) {
    HANDLE in = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (in == INVALID_HANDLE_VALUE) {
        return;
    }
    const DWORD size = GetFileSize(in, nullptr);
    char* text = size && size != INVALID_FILE_SIZE && size < 16u * 1024u * 1024u
                     ? static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size))
                     : nullptr;
    DWORD read = 0;
    if (text && ReadFile(in, text, size, &read, nullptr)) {
        ++g_gon_part_files;
        file->count = 0;
        ReadGonParts(text, static_cast<int>(read), passives_file, file);
        AddGonPartRules(file);
    }
    if (text) {
        HeapFree(GetProcessHeap(), 0, text);
    }
    CloseHandle(in);
}

void ReadGonPartFolder(const char* folder, bool passives_folder, int depth, GonPartFile* file) {
    char pattern[MAX_PATH * 2];
    if (depth > 8 || lstrlenA(folder) + 3 > MAX_PATH) {
        return;
    }
    wsprintfA(pattern, "%s\\*", folder);
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) || found.cFileName[0] == '.' || lstrlenA(folder) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
            continue;
        }
        char path[MAX_PATH * 2];
        wsprintfA(path, "%s\\%s", folder, found.cFileName);
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            ReadGonPartFolder(path, passives_folder || lstrcmpiA(found.cFileName, "passives") == 0, depth + 1, file);
        } else if (EndsWithText(path, ".gon") || EndsWithText(path, ".gon.patch") ||
                   EndsWithText(path, ".gon.append") || EndsWithText(path, ".gon.merge")) {
            ReadGonPartFile(path, passives_folder, file);
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

void LoadGonParts(const char* folder) {
    GonPartFile file = {nullptr, 0, 512, true};
    file.parts = static_cast<GonPart*>(
        HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, static_cast<SIZE_T>(file.capacity) * sizeof(GonPart)));
    if (!file.parts) {
        Log(kOwner, "passive parts: no memory to read the .gon files");
        return;
    }
    ReadGonPartFolder(folder, false, 0, &file);
    HeapFree(GetProcessHeap(), 0, file.parts);
    char text[160];
    wsprintfA(text, "passive parts: %d in %d .gon files, %d of them under a condition or outside a passive",
              g_gon_part_count, g_gon_part_files, g_gon_part_known_count);
    Log(kOwner, text);
}

struct GonPartBinding {
    const char* component;
    std::uint64_t serial;
    char id[24];
    int level;
    bool aura;
};
ScratchpostList<GonPartBinding> g_gon_part_bindings = {};
int& g_gon_part_binding_top = g_gon_part_bindings.count;
volatile LONG g_gon_part_unknown_logs = 0;
volatile LONG g_gon_part_attach_logs = 0;

constexpr int kComponentEnabledOffset = 0x10;
constexpr int kComponentCharacterOffset = 0x38;
constexpr int kGonPartRemovedOffset = 0x75;

bool GonPartAlive(const GonPartBinding& b) {
    return b.component && IsReadableAddress(b.component - 8, 0x80) &&
           *reinterpret_cast<const std::uint64_t*>(b.component - 8) == b.serial &&
           b.component[kGonPartRemovedOffset] == 0;
}

void* GonPartUnit(const GonPartBinding& b) {
    return *reinterpret_cast<void* const*>(b.component + kComponentCharacterOffset);
}

bool CharacterHasGonPart(void* character, const char* id, int* level_out) {
    int best = 0;
    for (int i = 0; i < g_gon_part_place_count; ++i) {
        const GonPartPlace& place = g_gon_part_places[i];
        int level = 1;
        if (place.tier > best && TextEquals(place.id, id) && CharacterHasPassive(character, place.owner, &level) &&
            (level >= 2 ? 2 : 1) == place.tier) {
            best = place.tier;
        }
    }
    for (int i = 0; i < g_gon_part_binding_top; ++i) {
        const GonPartBinding& b = g_gon_part_bindings[i];
        if (b.level <= best || !b.component || !TextEquals(b.id, id) || !GonPartAlive(b) ||
            b.component[kComponentEnabledOffset] == 0) {
            continue;
        }
        void* unit = GonPartUnit(b);
        if (unit && (unit == character || FindCharacterTacticsObject(unit) == character)) {
            best = b.level;
        }
    }
    if (best && level_out) {
        *level_out = best;
    }
    return best != 0;
}

bool CatDataHasGonPart(const void* cat_data, const char* id, int* level_out) {
    for (int i = 0; i < g_gon_part_place_count; ++i) {
        const GonPartPlace& place = g_gon_part_places[i];
        int level = 1;
        if (TextEquals(place.id, id) && FindPassiveInCatData(cat_data, place.owner, &level) &&
            (level >= 2 ? 2 : 1) == place.tier) {
            if (level_out) {
                *level_out = place.tier;
            }
            return true;
        }
    }
    return false;
}

bool ReadGonPartNodeText(const void* node, char* out, int size) {
    GameString text;
    if (!ReadGonValueString(node, &text)) {
        return false;
    }
    const bool ok = StdStringReadValue(&text, out, size);
    if (g_game_string_destroy) {
        g_game_string_destroy(&text);
    }
    return ok;
}

bool GonPartFieldsOfNode(const void* node, GonPartFields* out) {
    static char buffer[kGonPartText];
    out->Clear();
    const int type = GonNodeType(node);
    if (type == 0 || type == 4) {
        return false;
    }
    if (type != 3) {
        out->Number(ReadGonPartNodeText(node, buffer, sizeof(buffer)) ? buffer : "1");
        return true;
    }
    const REAT::Gon::Children fields = REAT::Gon::ReadChildren(node, kMaxGonPartFields);
    if (fields.state == REAT::Gon::State::Empty) {
        return true;
    }
    if (fields.state != REAT::Gon::State::Ready) {
        return false;
    }
    for (const REAT::Gon::Child field : fields) {
        char name[kIdBufSize];
        if (!field.Key(name, sizeof(name))) {
            return false;
        }
        out->Raw(' ');
        out->Add(name, lstrlenA(name));
        out->Raw('=');
        const int kind = field.Type();
        if (kind != 3 && kind != 4) {
            if (!ReadGonPartNodeText(field.node, buffer, sizeof(buffer))) {
                return false;
            }
            out->Add(buffer, lstrlenA(buffer));
            continue;
        }
        const REAT::Gon::Children values = REAT::Gon::ReadChildren(field.node, 128);
        if (values.state == REAT::Gon::State::Empty) {
            continue;
        }
        if (values.state != REAT::Gon::State::Ready) {
            return false;
        }
        for (const REAT::Gon::Child value : values) {
            if (value.ordinal) {
                out->Raw(kind == 4 ? ',' : '+');
            }
            if (kind == 3) {
                if (!value.Key(name, sizeof(name))) {
                    return false;
                }
                out->Add(name, lstrlenA(name));
                out->Raw(':');
            }
            if (!ReadGonPartNodeText(value.node, buffer, sizeof(buffer))) {
                return false;
            }
            out->Add(buffer, lstrlenA(buffer));
        }
    }
    return !out->cut;
}

void RegisterNativeAuraHolder(void* character, const char* passive_id);
void RefreshNativeAurasOf(void* character);

void BindGonPart(void* component, int kind, const GonPartFields& fields) {
    if (!component || !IsReadableAddress(static_cast<char*>(component) - 8, 0x80)) {
        return;
    }
    char id[24];
    GonPartId(kGonPartKinds[kind].kind, fields.text, id);
    const bool aura = TextEquals(kGonPartKinds[kind].kind, "aura");
    const GonPartKnown* known = FindKnownGonPart(id);
    if (known) {
        int slot = 0;
        while (slot < g_gon_part_binding_top && GonPartAlive(g_gon_part_bindings[slot])) {
            ++slot;
        }
        GonPartBinding* bp = (slot < g_gon_part_binding_top) ? &g_gon_part_bindings[slot]
                                                             : g_gon_part_bindings.Emplace();
        if (!bp) {
            Log(kOwner, "passive parts: out of memory for active binding");
            return;
        }
        GonPartBinding& b = *bp;
        b.component = static_cast<const char*>(component);
        b.serial = *reinterpret_cast<const std::uint64_t*>(b.component - 8);
        CopyRuleText(b.id, sizeof(b.id), id);
        b.level = known->level;
        b.aura = aura;
        if (g_log && InterlockedIncrement(&g_gon_part_attach_logs) <= 40) {
            char text[160];
            wsprintfA(text, "passive part %s %s is on a unit", kGonPartKinds[kind].name, id);
            Log(kOwner, text);
        }
    }
    InterlockedIncrement(&g_passive_cache_generation);
    if (aura) {
        void* unit = *reinterpret_cast<void* const*>(static_cast<const char*>(component) + kComponentCharacterOffset);
        if (unit) {
            RegisterNativeAuraHolder(unit, nullptr);
        }
    }
}

template <typename AttachCarrier>
bool AttachGonPart(void* name, const void* node, int number, AttachCarrier attach, void** component_out) {
    char id[kIdBufSize];
    if (!StdStringReadValue(name, id, sizeof(id))) {
        return false;
    }
    const int kind = FindGonPartKind(id);
    GameString carrier;
    if (kind < 0 || !InitGameString(&carrier, kGonPartCarrier)) {
        return false;
    }
    GonPartFields fields;
    bool ok = true;
    if (node) {
        ok = GonPartFieldsOfNode(node, &fields);
    } else {
        char digits[16];
        wsprintfA(digits, "%d", number);
        fields.Number(digits);
    }
    *component_out = attach(&carrier);
    if (g_game_string_destroy) {
        g_game_string_destroy(name);
    }
    if (ok) {
        BindGonPart(*component_out, kind, fields);
    } else if (InterlockedIncrement(&g_gon_part_unknown_logs) <= 20) {
        char text[kIdBufSize + 80];
        wsprintfA(text, "passive part %s: its lines could not be read in the fight", id);
        Log(kOwner, text);
    }
    return true;
}

using ConditionalPassiveUpdateFn = void(__fastcall*)(void* passive);
ConditionalPassiveUpdateFn g_original_conditional_update = nullptr;
constexpr int kConditionalActiveOffset = 0x110;

void __fastcall Hook_ConditionalPassiveUpdate(void* passive) {
    const char* at = static_cast<const char*>(passive);
    const char before = at[kConditionalActiveOffset];
    g_original_conditional_update(passive);
    if (at[kConditionalActiveOffset] == before) {
        return;
    }
    InterlockedIncrement(&g_passive_cache_generation);
    void* unit = *reinterpret_cast<void* const*>(at + kComponentCharacterOffset);
    for (int i = 0; unit && i < g_gon_part_binding_top; ++i) {
        const GonPartBinding& b = g_gon_part_bindings[i];
        if (b.aura && GonPartAlive(b) && GonPartUnit(b) == unit) {
            RegisterNativeAuraHolder(unit, nullptr);
            RefreshNativeAurasOf(unit);
            return;
        }
    }
}

void InstallGonPartHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    static constexpr unsigned char prologue[] = {0x40, 0x53, 0x57, 0x48, 0x81, 0xEC, 0x88, 0x00,
                                                 0x00, 0x00, 0x48, 0x8B, 0x01, 0x48, 0x8B, 0xD9};
    void* original = nullptr;
    if ((PrologueMatches(game_base, kConditionalPassiveUpdateRva, prologue, sizeof(prologue)) ||
         IsMewjectorHookEntry(game_base, kConditionalPassiveUpdateRva)) &&
        api.install_hook(kConditionalPassiveUpdateRva, 0, reinterpret_cast<void*>(&Hook_ConditionalPassiveUpdate),
                         &original, 30, "ReAbandonedParts") &&
        original && IsExecutableAddress(original, 16)) {
        g_original_conditional_update = reinterpret_cast<ConditionalPassiveUpdateFn>(original);
        Log(kOwner, "installed the condition hook for passive parts");
    } else {
        Log(kOwner, "passive parts: the condition hook could not go in; auras in conditions react one move later");
    }
}
