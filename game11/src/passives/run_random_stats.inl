constexpr std::uint32_t kStatModsRva = 0xC0B80;
constexpr unsigned char kExpectedStatModsPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x44, 0x88, 0x4C,
    0x24, 0x20, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55,
};
using StatModsFn = void*(__fastcall*)(void* cat, int* out, int* base, std::uint64_t a4,
                                      std::uint64_t a5);
StatModsFn g_original_stat_mods = nullptr;

constexpr std::uint32_t kClassTooltipRva = 0xE6D80;
constexpr unsigned char kExpectedClassTooltipPrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C,
    0x24, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54,
};
using ClassTooltipFn = void(__fastcall*)(void* class_name, void* target);
ClassTooltipFn g_original_class_tooltip = nullptr;
constexpr std::uint32_t kClassTagBoxUpdateRva = 0x1402A0;
constexpr unsigned char kExpectedClassTagBoxUpdatePrologue[] = {
    0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83,
    0xEC, 0x50, 0x48, 0x8B, 0x41, 0x18, 0x48, 0x8B,
};
using ClassTagBoxUpdateFn = void(__fastcall*)(void* box);
ClassTagBoxUpdateFn g_original_class_tag_box_update = nullptr;
constexpr int kClassTagBoxCatIdOffset = 0x90;
constexpr int kClassTagBoxScreenOffset = 0x38;
constexpr int kCollarScreenSelectedCatOffset = 0xD0;
constexpr int kGonChildrenBeginOffset = 0x38;
constexpr int kGonNumberOffset = 0x50;
constexpr int kGonTextOffset = 0x68;
constexpr int kGonKeyOffset = 0x88;
constexpr int kGonTypeOffset = 0xA8;

constexpr int kRunStatCount = 7;
constexpr int kMaxRunStatRules = 4;
constexpr int kMaxRunStatCats = 256;
constexpr ULONGLONG kRunStatsPathCheckMs = 5000;
const char* const kRunStatKeys[kRunStatCount] = {"str", "dex", "con", "int",
                                                 "spd", "cha", "lck"};

struct RunStatRule {
    char cls[64];
    int low;
    int high;
    int count_min;
    int count_max;
    bool no_zero;
    int spin_count;
};
RunStatRule g_run_stat_rules[kMaxRunStatRules] = {};
int g_run_stat_rule_count = 0;

struct RunStatCat {
    long long cat_id;
    int bonus[kRunStatCount];
    bool fought;
};
struct RunStatTable {
    RunStatCat cats[kMaxRunStatCats];
    int count;
    bool loaded;
    ULONGLONG checked;
    char path[MAX_PATH * 2];
};
RunStatTable g_run_stats = {};
long long g_run_stats_tooltip_cat = 0;
bool g_run_stats_tooltip_known = false;
bool g_run_stats_tooltip_worn = false;
constexpr ULONGLONG kRunStatsSpinMs = 70;
RunStatCat g_run_stats_spin = {};
ULONGLONG g_run_stats_spin_tick = 0;
int g_run_stats_spin_rule = -1;
int g_run_stats_spin_calls = 0;
std::uint32_t g_run_stats_glitch_seed = 0;
char g_run_stats_glitch_key[128] = {};
ULONGLONG g_run_stats_spin_window = 0;
volatile LONG g_logged_run_stats_spin = 0;
void* g_run_stats_battle = nullptr;
alignas(16) unsigned char g_run_stats_nodes[kRunStatCount][kGonValueStride] = {};
volatile LONG g_run_stat_logs = 0;

void BuildRunStatRules() {
    g_run_stat_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_run_stat_rule_count < kMaxRunStatRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "run_random_stats")) {
            continue;
        }
        RunStatRule& out = g_run_stat_rules[g_run_stat_rule_count];
        CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
        out.low = RuleArgInt(rule.args, "min", -2);
        out.high = RuleArgInt(rule.args, "max", 2);
        if (out.high < out.low) {
            const int swap = out.low;
            out.low = out.high;
            out.high = swap;
        }
        const int count = RuleArgInt(rule.args, "count", kRunStatCount);
        out.count_min = RuleArgInt(rule.args, "count_min", count);
        out.count_max = RuleArgInt(rule.args, "count_max", count);
        out.count_min = out.count_min < 1 ? 1 : (out.count_min > kRunStatCount ? kRunStatCount : out.count_min);
        out.count_max = out.count_max < out.count_min ? out.count_min
                        : (out.count_max > kRunStatCount ? kRunStatCount : out.count_max);
        char flag[16] = {};
        GetRuleArg(rule.args, "no_zero", flag, sizeof(flag));
        out.no_zero = TextEquals(flag, "true") && (out.low != 0 || out.high != 0);
        out.spin_count = RuleArgInt(rule.args, "spin_count", 0);
        out.spin_count = out.spin_count < 0 ? 0
                         : (out.spin_count > kRunStatCount ? kRunStatCount : out.spin_count);
        ++g_run_stat_rule_count;
    }
    if (g_run_stat_rule_count > 0) {
        char text[96];
        wsprintfA(text, "rules: %d run_random_stats line(s)", g_run_stat_rule_count);
        Log(kOwner, text);
    }
}

bool RunStatsPath(char* out, int cap) {
    if (!CardSavePath(out, cap)) {
        return false;
    }
    const int n = lstrlenA(out);
    const int suffix = lstrlenA(".reat_cards");
    if (n < suffix || lstrcmpiA(out + n - suffix, ".reat_cards") != 0 ||
        n - suffix + lstrlenA(".reat_runstats") >= cap) {
        return false;
    }
    lstrcpyA(out + n - suffix, ".reat_runstats");
    return true;
}

bool ParseRunStatNumber(const char** cursor, long long* value) {
    const char* c = *cursor;
    while (*c == ' ') {
        ++c;
    }
    const bool negative = *c == '-';
    if (negative) {
        ++c;
    }
    if (*c < '0' || *c > '9') {
        return false;
    }
    long long v = 0;
    while (*c >= '0' && *c <= '9') {
        v = v * 10 + (*c - '0');
        ++c;
    }
    *value = negative ? -v : v;
    *cursor = c;
    return true;
}

void LoadRunStats() {
    RunStatTable& s = g_run_stats;
    const ULONGLONG now = GetTickCount64();
    if (s.checked && now - s.checked < kRunStatsPathCheckMs) {
        return;
    }
    s.checked = now;
    char path[MAX_PATH * 2];
    if (!RunStatsPath(path, sizeof(path))) {
        return;
    }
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
    for (const char* c = text; *c && s.count < kMaxRunStatCats;) {
        long long id = 0;
        RunStatCat e = {};
        bool ok = ParseRunStatNumber(&c, &id) && id != 0;
        for (int i = 0; ok && i < kRunStatCount; ++i) {
            long long v = 0;
            ok = ParseRunStatNumber(&c, &v) && v > -100 && v < 100;
            e.bonus[i] = static_cast<int>(v);
        }
        long long fought = 0;
        if (ok && ParseRunStatNumber(&c, &fought)) {
            e.fought = fought != 0;
        }
        if (ok) {
            e.cat_id = id;
            s.cats[s.count++] = e;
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

void SaveRunStats() {
    RunStatTable& s = g_run_stats;
    if (!s.loaded || !s.path[0]) {
        return;
    }
    const SIZE_T cap = static_cast<SIZE_T>(s.count) * 72 + 1;
    char* out = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, cap));
    if (!out) {
        return;
    }
    SIZE_T used = 0;
    for (int i = 0; i < s.count; ++i) {
        const int* b = s.cats[i].bonus;
        used += wsprintfA(out + used, "%I64d %d %d %d %d %d %d %d %d\r\n", s.cats[i].cat_id, b[0],
                          b[1], b[2], b[3], b[4], b[5], b[6], s.cats[i].fought ? 1 : 0);
    }
    HANDLE file = CreateFileA(s.path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, out, static_cast<DWORD>(used), &written, nullptr);
        CloseHandle(file);
    } else {
        Log(kOwner, "run_random_stats: could not write the run's stat file");
    }
    HeapFree(GetProcessHeap(), 0, out);
}

int RunStatRuleForClass(const char* cls) {
    for (int r = 0; r < g_run_stat_rule_count; ++r) {
        if (TextEquals(cls, g_run_stat_rules[r].cls)) {
            return r;
        }
    }
    return -1;
}

int RunStatRuleForCat(const void* cat) {
    const char* c = static_cast<const char*>(cat);
    if (!c || !IsReadableAddress(c + kCatDataClassStringOffset, 0x20)) {
        return -1;
    }
    for (int r = 0; r < g_run_stat_rule_count; ++r) {
        if (StdStringEquals(c + kCatDataClassStringOffset, g_run_stat_rules[r].cls)) {
            return r;
        }
    }
    return -1;
}

RunStatCat* FindRunStats(long long cat_id) {
    LoadRunStats();
    RunStatTable& s = g_run_stats;
    if (!s.loaded) {
        return nullptr;
    }
    for (int i = 0; i < s.count; ++i) {
        if (s.cats[i].cat_id == cat_id) {
            return &s.cats[i];
        }
    }
    return nullptr;
}

bool RunStatsFitRule(const RunStatCat& e, const RunStatRule& rule) {
    int changed = 0;
    for (int i = 0; i < kRunStatCount; ++i) {
        if (e.bonus[i] != 0) {
            ++changed;
            if (e.bonus[i] < rule.low || e.bonus[i] > rule.high) {
                return false;
            }
        }
    }
    return changed <= rule.count_max && (!rule.no_zero || changed >= rule.count_min);
}

int RollRunStatValue(const RunStatRule& rule) {
    for (int tries = 0; tries < 64; ++tries) {
        const int v = rule.low + RunStartRoll(rule.high - rule.low + 1);
        if (v != 0 || !rule.no_zero) {
            return v;
        }
    }
    return rule.high != 0 ? rule.high : rule.low;
}

void RollRunStats(RunStatCat& e, const RunStatRule& rule) {
    int order[kRunStatCount];
    for (int i = 0; i < kRunStatCount; ++i) {
        order[i] = i;
        e.bonus[i] = 0;
    }
    const int count = rule.count_min + RunStartRoll(rule.count_max - rule.count_min + 1);
    for (int i = 0; i < count; ++i) {
        const int j = i + RunStartRoll(kRunStatCount - i);
        const int swap = order[i];
        order[i] = order[j];
        order[j] = swap;
        e.bonus[order[i]] = RollRunStatValue(rule);
    }
}

const RunStatCat* RunStatsFor(long long cat_id, const RunStatRule& rule, const char* when) {
    RunStatCat* found = FindRunStats(cat_id);
    if (found && RunStatsFitRule(*found, rule)) {
        return found;
    }
    RunStatTable& s = g_run_stats;
    if (!s.loaded || !cat_id) {
        return nullptr;
    }
    if (!found && s.count >= kMaxRunStatCats) {
        for (int i = 1; i < s.count; ++i) {
            s.cats[i - 1] = s.cats[i];
        }
        --s.count;
    }
    RunStatCat& e = found ? *found : s.cats[s.count++];
    e = {};
    e.cat_id = cat_id;
    RollRunStats(e, rule);
    SaveRunStats();
    if (g_log && InterlockedIncrement(&g_run_stat_logs) <= 40) {
        char text[220];
        wsprintfA(text,
                  "run_random_stats: cat %I64d rolled str %d dex %d con %d int %d spd %d cha %d lck %d (%s)",
                  cat_id, e.bonus[0], e.bonus[1], e.bonus[2], e.bonus[3], e.bonus[4],
                  e.bonus[5], e.bonus[6], when);
        Log(kOwner, text);
    }
    return &e;
}

void AddRunRandomStats(const void* cat, int* out) {
    const int r = RunStatRuleForCat(cat);
    const char* c = static_cast<const char*>(cat);
    if (r < 0 || !out || !IsReadableAddress(c + kCatDataCatIdOffset, sizeof(long long))) {
        return;
    }
    const long long cat_id = *reinterpret_cast<const long long*>(c + kCatDataCatIdOffset);
    const RunStatCat* e = cat_id ? RunStatsFor(cat_id, g_run_stat_rules[r], "stats") : nullptr;
    if (e && IsWritableAddress(out, kRunStatCount * sizeof(int))) {
        for (int i = 0; i < kRunStatCount; ++i) {
            out[i] += e->bonus[i];
        }
    }
}

void PlateStats(const void*,int*);
void* __fastcall Hook_StatMods(void* cat, int* out, int* base, std::uint64_t a4,
                               std::uint64_t a5) {
    TempInjuriesBeforeStats(cat);
    void* result = g_original_stat_mods ? g_original_stat_mods(cat, out, base, a4, a5) : out;
    if (g_run_stat_rule_count > 0) {
        AddRunRandomStats(cat, out);
    }
    PlateStats(cat,out);
    HalfInjuryStats(cat, out);
    return result;
}

void WriteShortGonString(unsigned char* at, const char* text) {
    const SIZE_T length = StringLength(text);
    MemoryZeroBytes(at, 0x20);
    MemoryCopyBytes(at, text, length < 15 ? length : 15);
    *reinterpret_cast<std::uint64_t*>(at + 0x10) = length < 15 ? length : 15;
    *reinterpret_cast<std::uint64_t*>(at + 0x18) = 15;
}

int BuildRunStatNodes(const RunStatCat* e) {
    int n = 0;
    for (int i = 0; i < kRunStatCount; ++i) {
        if (e && e->bonus[i] == 0) {
            continue;
        }
        unsigned char* node = g_run_stats_nodes[n++];
        MemoryZeroBytes(node, kGonValueStride);
        char value[16];
        if (e) {
            wsprintfA(value, "%d", e->bonus[i]);
        } else {
            lstrcpyA(value, "?");
        }
        *reinterpret_cast<int*>(node + kGonTypeOffset) = 2;
        *reinterpret_cast<int*>(node + kGonNumberOffset) = e ? e->bonus[i] : 0;
        WriteShortGonString(node + kGonTextOffset, value);
        WriteShortGonString(node + kGonKeyOffset, kRunStatKeys[i]);
    }
    return n;
}

unsigned char* ClassStatModsNode(const char* cls) {
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) {
        return nullptr;
    }
    const void* class_node = GonFieldNode(*slot + kSpawnDatabaseClassesOffset, cls);
    if (GonNodeType(class_node) == 0) {
        return nullptr;
    }
    unsigned char* node =
        static_cast<unsigned char*>(GonFieldNode(class_node, "stat_mods"));
    const int type = GonNodeType(node);
    if ((type != 3 && type != 4) || !IsWritableAddress(node, kGonValueStride) ||
        !StdStringEquals(node + kGonKeyOffset, "stat_mods")) {
        return nullptr;
    }
    return node;
}

const RunStatCat* RunStatsSpinFace(int r) {
    const ULONGLONG now = GetTickCount64();
    if (now - g_run_stats_spin_window > 1000) {
        g_run_stats_spin_window = now;
        g_run_stats_spin_calls = 0;
    }
    if (++g_run_stats_spin_calls == 3) {
        LogOnce(&g_logged_run_stats_spin, kOwner,
                "run_random_stats: collar tooltip is rebuilt while hovered, slot machine spins");
    }
    if (r != g_run_stats_spin_rule || now - g_run_stats_spin_tick >= kRunStatsSpinMs) {
        RunStatRule face = g_run_stat_rules[r];
        face.no_zero = face.low != 0 || face.high != 0;
        if (face.spin_count > 0) {
            face.count_min = face.spin_count;
            face.count_max = face.spin_count;
        }
        RollRunStats(g_run_stats_spin, face);
        g_run_stats_glitch_seed = static_cast<std::uint32_t>(RunStartRoll(0x40000000)) | 1u;
        g_run_stats_spin_tick = now;
        g_run_stats_spin_rule = r;
    }
    return &g_run_stats_spin;
}

const wchar_t kRunStatsGlitchGlyphs[] = L"#%&@$?!*/\\=~^017\u00df\u00f1\u00e7\u00d1\u00dc\u00bf\u00a1";

void ReverseRunStatsRange(wchar_t* text, std::uint64_t from, std::uint64_t to) {
    while (from + 1 < to) {
        const wchar_t swap = text[from];
        text[from] = text[to - 1];
        text[to - 1] = swap;
        ++from;
        --to;
    }
}

void ReverseRunStatsLines(wchar_t* text, std::uint64_t size) {
    std::uint64_t line = 0;
    while (line < size) {
        std::uint64_t end = line;
        bool markup = false;
        while (end < size && text[end] != L'\n' && text[end] != L'\r') {
            markup = markup || text[end] == L'[' || text[end] == L'{';
            ++end;
        }
        if (!markup) {
            ReverseRunStatsRange(text, line, end);
        } else {
            std::uint64_t run = line;
            int depth = 0;
            for (std::uint64_t i = line; i <= end; ++i) {
                const wchar_t c = i < end ? text[i] : L'\0';
                if (i == end || (depth == 0 && (c == L'[' || c == L'{'))) {
                    if (depth == 0) {
                        ReverseRunStatsRange(text, run, i);
                    }
                }
                if (c == L'[' || c == L'{') {
                    ++depth;
                } else if ((c == L']' || c == L'}') && depth > 0 && --depth == 0) {
                    run = i + 1;
                }
            }
        }
        line = end + 1;
    }
}

void GlitchRunStatsText(void* out_text) {
    unsigned char* s = static_cast<unsigned char*>(out_text);
    if (!s || !IsReadableAddress(s, 0x20)) {
        return;
    }
    const std::uint64_t size = *reinterpret_cast<const std::uint64_t*>(s + 0x10);
    const std::uint64_t cap = *reinterpret_cast<const std::uint64_t*>(s + 0x18);
    if (size == 0 || size > 4096 || cap < size) {
        return;
    }
    wchar_t* text = cap > 7 ? *reinterpret_cast<wchar_t**>(s) : reinterpret_cast<wchar_t*>(s);
    if (!text || !IsWritableAddress(text, size * sizeof(wchar_t))) {
        return;
    }
    ReverseRunStatsLines(text, size);
    int letters = 0;
    int depth = 0;
    for (std::uint64_t i = 0; i < size; ++i) {
        const wchar_t c = text[i];
        depth += (c == L'[' || c == L'{') ? 1 : ((c == L']' || c == L'}') && depth > 0 ? -1 : 0);
        letters += depth == 0 && ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'));
    }
    if (letters == 0) {
        return;
    }
    int pick = static_cast<int>(g_run_stats_glitch_seed % static_cast<std::uint32_t>(letters));
    depth = 0;
    for (std::uint64_t i = 0; i < size; ++i) {
        const wchar_t c = text[i];
        depth += (c == L'[' || c == L'{') ? 1 : ((c == L']' || c == L'}') && depth > 0 ? -1 : 0);
        if (depth == 0 && ((c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z')) && pick-- == 0) {
            const int glyphs = static_cast<int>(sizeof(kRunStatsGlitchGlyphs) / sizeof(wchar_t)) - 1;
            text[i] = kRunStatsGlitchGlyphs[(g_run_stats_glitch_seed >> 11) % glyphs];
            return;
        }
    }
}

void* RunStatsGlitchLookup(StringsLookupFn original, void* database, void* out_text,
                           void* key) {
    if (!g_run_stats_glitch_key[0] || !key || !IsReadableAddress(key, sizeof(GameString))) {
        return nullptr;
    }
    const GameString* k = static_cast<const GameString*>(key);
    const char* text = k->capacity >= 16 ? *reinterpret_cast<const char* const*>(k->inline_or_ptr)
                                         : k->inline_or_ptr;
    if (k->size != StringLength(g_run_stats_glitch_key) || !text ||
        !IsReadableAddress(text, k->size) || !MemoryEquals(text, g_run_stats_glitch_key, k->size)) {
        return nullptr;
    }
    void* result = original(database, out_text, key);
    GlitchRunStatsText(out_text);
    return result;
}

void __fastcall Hook_ClassTooltip(void* class_name, void* target) {
    ClassTooltipFn original = g_original_class_tooltip;
    char cls[64] = {};
    const int r = g_run_stat_rule_count > 0 && class_name &&
                          StdStringReadValue(class_name, cls, sizeof(cls))
                      ? RunStatRuleForClass(cls)
                      : -1;
    unsigned char* node = r >= 0 ? ClassStatModsNode(cls) : nullptr;
    if (!node) {
        if (original) {
            original(class_name, target);
        }
        return;
    }
    const RunStatCat* e = nullptr;
    if (g_run_stats_tooltip_known) {
        if (!g_run_stats_tooltip_worn) {
            e = RunStatsSpinFace(r);
            const char* const* slot =
                reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
            if (IsReadableAddress(slot, sizeof(void*)) && *slot &&
                !ReadGonFieldString(GonFieldNode(GonFieldNode(*slot + kSpawnDatabaseClassesOffset,
                                                              cls),
                                                 "meta"),
                                    "description", g_run_stats_glitch_key,
                                    sizeof(g_run_stats_glitch_key))) {
                g_run_stats_glitch_key[0] = 0;
            }
        } else if (g_run_stats_tooltip_cat > 0) {
            e = RunStatsFor(g_run_stats_tooltip_cat, g_run_stat_rules[r], "collar tooltip");
        }
    }
    const int n = BuildRunStatNodes(e);
    std::uint64_t* children = reinterpret_cast<std::uint64_t*>(node + kGonChildrenBeginOffset);
    const std::uint64_t saved[3] = {children[0], children[1], children[2]};
    const std::uint64_t begin = reinterpret_cast<std::uint64_t>(&g_run_stats_nodes[0][0]);
    children[0] = begin;
    children[1] = begin + static_cast<std::uint64_t>(n) * kGonValueStride;
    children[2] = children[1];
    if (original) {
        original(class_name, target);
    }
    g_run_stats_glitch_key[0] = 0;
    children[0] = saved[0];
    children[1] = saved[1];
    children[2] = saved[2];
}

void __fastcall Hook_ClassTagBoxUpdate(void* box) {
    const char* b = static_cast<const char*>(box);
    long long cat_id = 0;
    bool worn = false;
    if (b && IsReadableAddress(b + kClassTagBoxCatIdOffset, sizeof(long long))) {
        cat_id = *reinterpret_cast<const long long*>(b + kClassTagBoxCatIdOffset);
        worn = cat_id != -1;
        if (cat_id == -1 && IsReadableAddress(b + kClassTagBoxScreenOffset, sizeof(void*))) {
            const char* screen = *reinterpret_cast<const char* const*>(b + kClassTagBoxScreenOffset);
            cat_id = screen && IsReadableAddress(screen + kCollarScreenSelectedCatOffset,
                                                 sizeof(long long))
                         ? *reinterpret_cast<const long long*>(screen +
                                                               kCollarScreenSelectedCatOffset)
                         : 0;
        }
    }
    g_run_stats_tooltip_cat = cat_id;
    g_run_stats_tooltip_worn = worn;
    g_run_stats_tooltip_known = true;
    if (g_original_class_tag_box_update) {
        g_original_class_tag_box_update(box);
    }
    g_run_stats_tooltip_known = false;
    g_run_stats_tooltip_worn = false;
    g_run_stats_tooltip_cat = 0;
}

void RunStatsBattleTurn(void* character) {
    if (g_run_stat_rule_count == 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (!battle || battle == g_run_stats_battle) {
        return;
    }
    void* cats[16];
    const int n = CollectPlayerCats(character, cats, 16);
    if (n <= 0) {
        return;
    }
    g_run_stats_battle = battle;
    bool changed = false;
    for (int i = 0; i < n; ++i) {
        const char* cat = static_cast<const char*>(ShieldUnitCatData(cats[i]));
        if (RunStatRuleForCat(cat) < 0 ||
            !IsReadableAddress(cat + kCatDataCatIdOffset, sizeof(long long))) {
            continue;
        }
        RunStatCat* e = FindRunStats(*reinterpret_cast<const long long*>(cat + kCatDataCatIdOffset));
        if (e && !e->fought) {
            e->fought = true;
            changed = true;
        }
    }
    if (changed) {
        SaveRunStats();
    }
}

void RunStatsNewRun() {
    if (g_run_stat_rule_count == 0) {
        return;
    }
    RunStatTable& s = g_run_stats;
    s.checked = 0;
    LoadRunStats();
    if (!s.loaded) {
        return;
    }
    int kept = 0;
    for (int i = 0; i < s.count; ++i) {
        if (!s.cats[i].fought) {
            s.cats[kept++] = s.cats[i];
        }
    }
    const int dropped = s.count - kept;
    s.count = kept;
    SaveRunStats();
    char text[120];
    wsprintfA(text, "run_random_stats: a new run, %d cat(s) that fought roll again", dropped);
    Log(kOwner, text);
}
