constexpr std::uint32_t kCatStatusSetRva = 0xF10B0;
constexpr unsigned char kExpectedCatStatusSetPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr std::uint32_t kStatByNameRva = 0x1BC050;
constexpr unsigned char kExpectedStatByNamePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48,
};
constexpr std::uint32_t kCatByIdRva = 0xDC150;
constexpr unsigned char kExpectedCatByIdPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x10, 0x57,
};
constexpr std::uint32_t kCatTalkRoomRefreshRva = 0x2FA500;
constexpr unsigned char kExpectedCatTalkRoomRefreshPrologue[] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x41, 0x20, 0x48, 0x8B, 0xF9, 0x48, 0x8B, 0x88,
};
constexpr std::uint32_t kCatTalkStatTotalRva = 0xC64F0;
constexpr unsigned char kExpectedCatTalkStatTotalPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr std::uint32_t kCatTalkCatInfoStatReturnRva = 0xE74B4;
constexpr std::uint32_t kHouseReadoutsRva = 0x1ECE10;
constexpr std::uint32_t kHouseReadoutsEndRva = 0x1EE7C0;
constexpr int kProgressCatsOffset = 0x598;
constexpr int kCatStatusCatOffset = 0x78;
constexpr int kCatStatusSerialOffset = 0x80;
constexpr int kHouseCatIdOffset = 0x80;
constexpr int kCatStatusDrawerOffset = 0x38;
constexpr int kCatStatusRendererOffset = 0x40;
constexpr int kRendererShownOffset = 0x51;
constexpr float kCatBubbleTailX = 0.59f;
constexpr DWORD kCatTalkFileLimit = 16u * 1024u * 1024u;
constexpr int kMaxCatLineConds = 6;
constexpr int kCatTalkTextCapacity = 320;
constexpr float kCatBubbleW = 406.0f, kCatBubbleH = 254.0f;
constexpr float kCatBubbleScale = 0.72f;

using CatStatusSetFn = void(__fastcall*)(void* status, void* house_cat, char force);
using StatByNameFn = double(__fastcall*)(void* stats, void* name);
using CatByIdFn = void*(__fastcall*)(void* cats, std::uint64_t id);
using CatTalkRoomRefreshFn = void(__fastcall*)(void* room);
using CatTalkFurnitureFn = void*(__fastcall*)(void* room);
using CatTalkStatTotalFn = int*(__fastcall*)(const void* cat, int* out, const void* context,
                                           std::uint64_t flags, unsigned char mode);
CatStatusSetFn g_original_cat_status_set = nullptr;
StatByNameFn g_original_stat_by_name = nullptr;
CatByIdFn g_cat_by_id = nullptr;
CatTalkRoomRefreshFn g_cat_talk_room_refresh = nullptr;
CatTalkStatTotalFn g_original_cat_talk_stat_total = nullptr;

enum class CatTalkEvent {
    None, RunStart, Paranoia, Starving, BossBefore, BossHome, BossReturn, Birth, Tie, Lost, Won, Kill,
    Bullied, Healed, Grief,
    ExileRisk, TurfWar, CrampedRage, CheatRisk, RivalRoom, RumorRisk, CultRisk, CabinFever,
};
constexpr const char* kCatTalkEventNames[] = {
    "", "run_start", "paranoia", "starving", "boss_before", "boss_home", "boss_return",
    "birth", "tie", "lost", "won", "kill", "bullied", "healed", "grief",
    "exile_risk", "turf_war", "cramped_rage", "cheat_risk", "rival_room", "rumor_risk", "cult_risk", "cabin_fever",
};
enum CatTalkStatId {
    CatAppeal, CatComfort, CatStimulation, CatHealth, CatEvolution, CatInt, CatCha,
    CatSkittish, CatOutgoing, CatBossy, CatImpulsive, CatFriendly, CatGroup, CatFriends, CatEnemies, CatBest, CatWorst,
    CatStatCount
};
constexpr const char* kCatTalkStatNames[] = {"appeal", "comfort", "stimulation", "health", "evolution", "int", "cha",
                                             "skittish", "outgoing", "bossy", "impulsive", "friendly", "group",
                                             "friends", "enemies", "best", "worst"};
void CatBondsTalkStats(const void* house_cat, const char* data, int* values, bool* known);

struct CatLineCond {
    CatTalkStatId stat;
    char op;
    int value;
};

struct CatLine {
    char cls[kIdBufSize];
    CatLineCond conds[kMaxCatLineConds];
    int cond_count;
    CatTalkEvent event;
    bool fallback;
    char text[200];
};

struct CatTalkStats {
    int values[CatStatCount];
    bool known[CatStatCount];
};

struct CatTalk {
    bool on;
    float x, y, lift;
    CatLine* lines;
    int line_count;
    int line_capacity;
    int* candidates;
    double appeal;
    ULONGLONG appeal_tick;
    const void* stats_for_cat;
    int intelligence, charisma;
    void* status;
    void* cat;
    std::uint64_t cat_serial;
    int line;
    std::uint32_t speech_version;
    wchar_t spoken[kCatTalkTextCapacity];
};
CatTalk g_cat_talk = {};
volatile LONG g_logged_cat_talk_seen = 0;

#include "cat_talk_text.inl"

bool HouseCatTalkEnabled() {
    return g_cat_talk.on && g_setting_house_cat_talk && g_cat_talk.line_count > 0;
}

#include "cat_talk_events.inl"

char CatTalkLower(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool EnsureCatTalkCapacity(CatTalk& t, int needed) {
    if (needed <= t.line_capacity) {
        return t.lines != nullptr && t.candidates != nullptr;
    }
    int next = t.line_capacity > 0 ? t.line_capacity : 2048;
    while (next < needed) {
        if (next > 0x10000000) {
            return false;
        }
        next *= 2;
    }
    HANDLE heap = GetProcessHeap();
    const SIZE_T lines_bytes = static_cast<SIZE_T>(next) * sizeof(CatLine);
    const SIZE_T cand_bytes = static_cast<SIZE_T>(next) * sizeof(int);
    CatLine* new_lines = t.lines
        ? static_cast<CatLine*>(HeapReAlloc(heap, HEAP_ZERO_MEMORY, t.lines, lines_bytes))
        : static_cast<CatLine*>(HeapAlloc(heap, HEAP_ZERO_MEMORY, lines_bytes));
    if (!new_lines) {
        return false;
    }
    t.lines = new_lines;
    int* new_cands = t.candidates
        ? static_cast<int*>(HeapReAlloc(heap, 0, t.candidates, cand_bytes))
        : static_cast<int*>(HeapAlloc(heap, 0, cand_bytes));
    if (!new_cands) {
        return false;
    }
    t.candidates = new_cands;
    t.line_capacity = next;
    return true;
}

void AddCatTalkRule(CatTalk& t, const char* type, const char* passive, const char* args) {
    if (TextEquals(type, "cat_talk")) {
        t.on = TextEquals(passive, "on");
        t.x = static_cast<float>(RuleArgInt(args, "x", 493));
        t.y = static_cast<float>(RuleArgInt(args, "y", 500));
        t.lift = static_cast<float>(RuleArgInt(args, "lift", 110));
        return;
    }
    if (TextEquals(type, "cat_bubble")) {
        char ev[32] = {}, cond[96] = {}, txt[200] = {};
        GetRuleArg(args, "event", ev, sizeof(ev));
        GetRuleArg(args, "cond", cond, sizeof(cond));
        GetRuleArg(args, "text", txt, sizeof(txt));
        if (!txt[0]) return;
        const bool fb = RuleArgBool(args, "fallback", false);
        char rebuilt[360] = {};
        SIZE_T at = 0;
        if (ev[0]) { at = AppendText(rebuilt, at, sizeof(rebuilt), "event="); at = AppendText(rebuilt, at, sizeof(rebuilt), ev); at = AppendText(rebuilt, at, sizeof(rebuilt), " "); }
        if (cond[0]) { at = AppendText(rebuilt, at, sizeof(rebuilt), cond); at = AppendText(rebuilt, at, sizeof(rebuilt), " "); }
        if (fb) { at = AppendText(rebuilt, at, sizeof(rebuilt), "fallback "); }
        at = AppendText(rebuilt, at, sizeof(rebuilt), ": ");
        AppendText(rebuilt, at, sizeof(rebuilt), txt);
        t.on = true;
        AddCatTalkRule(t, "cat_line", passive[0] ? passive : "any", rebuilt);
        return;
    }
    if (!TextEquals(type, "cat_line")) {
        return;
    }
    if (!EnsureCatTalkCapacity(t, t.line_count + 1)) {
        Log(kOwner, "cat_line: out of memory; the rest are ignored");
        return;
    }
    CatLine line = {};
    if (!TextEquals(passive, "any")) {
        CopyRuleText(line.cls, sizeof(line.cls), passive);
    }
    const char* c = args;
    bool bad = false;
    while (*c && *c != ':') {
        while (*c == ' ') {
            ++c;
        }
        if (!*c || *c == ':') {
            break;
        }
        if (std::strncmp(c, "fallback", 8) == 0 && (c[8] == ' ' || c[8] == ':')) {
            line.fallback = true;
            c += 8;
            continue;
        }
        if (std::strncmp(c, "event=", 6) == 0) {
            c += 6;
            const char* start = c;
            while (*c && *c != ' ' && *c != ':') {
                ++c;
            }
            char event[24];
            const SIZE_T len = static_cast<SIZE_T>(c - start);
            if (!len || len >= sizeof(event) || line.event != CatTalkEvent::None) {
                bad = true;
                break;
            }
            CopyRuleToken(event, sizeof(event), start, len);
            for (int e = 1; e < _countof(kCatTalkEventNames); ++e) {
                if (TextEquals(event, kCatTalkEventNames[e])) {
                    line.event = static_cast<CatTalkEvent>(e);
                    break;
                }
            }
            if (line.event == CatTalkEvent::None) {
                bad = true;
                break;
            }
            continue;
        }
        CatLineCond cond = {};
        char stat[16] = {};
        int n = 0;
        while (*c && *c != '<' && *c != '>' && *c != '=' && *c != '?' && *c != ' ' && *c != ':' && n < 15) {
            stat[n++] = CatTalkLower(*c++);
        }
        if (n == 0 || (*c != '<' && *c != '>' && *c != '=' && *c != '?')) {
            bad = true;
            break;
        }
        cond.stat = CatStatCount;
        for (int s = 0; s < CatStatCount; ++s) {
            if (TextEquals(stat, kCatTalkStatNames[s])) {
                cond.stat = static_cast<CatTalkStatId>(s);
                break;
            }
        }
        if (cond.stat == CatStatCount) {
            bad = true;
            break;
        }
        cond.op = *c++;
        if (cond.op != '?') {
            if (*c == '=' && cond.op != '=') {
                cond.op = cond.op == '<' ? 'l' : 'g';
                ++c;
            }
            int sign = 1;
            if (*c == '-') {
                sign = -1;
                ++c;
            }
            if (*c < '0' || *c > '9') {
                bad = true;
                break;
            }
            while (*c >= '0' && *c <= '9') {
                cond.value = cond.value * 10 + (*c++ - '0');
            }
            cond.value *= sign;
        }
        if ((*c != ' ' && *c != ':') || line.cond_count >= kMaxCatLineConds) {
            bad = true;
            break;
        }
        line.conds[line.cond_count++] = cond;
    }
    if (bad || *c != ':') {
        Log(kOwner, "cat_line: a line needs `<Class or any> [stat<N ...] : @TEXT_KEY`; skipped");
        return;
    }
    ++c;
    while (*c == ' ') {
        ++c;
    }
    if (!*c) {
        return;
    }
    CopyRuleText(line.text, sizeof(line.text), c);
    t.lines[t.line_count++] = line;
}

void ReadCatTalkDialogueFile(CatTalk& t, const char* name) {
    char path[MAX_PATH + 64];
    if (!BuildConfigPath(path, sizeof(path), name)) {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    const DWORD size = GetFileSize(file, nullptr);
    if (size == 0 || size == INVALID_FILE_SIZE || size > kCatTalkFileLimit) {
        CloseHandle(file);
        return;
    }
    char* buf = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size));
    if (!buf) {
        CloseHandle(file);
        return;
    }
    DWORD read = 0;
    const BOOL ok = ReadFile(file, buf, size, &read, nullptr);
    CloseHandle(file);
    if (ok) {
        DWORD i = 0;
        while (i < read) {
            const DWORD start = i;
            while (i < read && buf[i] != '\n' && buf[i] != '\r') {
                ++i;
            }
            const DWORD end = i;
            while (i < read && (buf[i] == '\n' || buf[i] == '\r')) {
                ++i;
            }
            DWORD cursor = start;
            auto skip_blanks = [&]() {
                while (cursor < end && (buf[cursor] == ' ' || buf[cursor] == '\t')) {
                    ++cursor;
                }
            };
            auto take_token = [&](DWORD* token_start) {
                skip_blanks();
                *token_start = cursor;
                while (cursor < end && buf[cursor] != ' ' && buf[cursor] != '\t') {
                    ++cursor;
                }
                return cursor - *token_start;
            };
            skip_blanks();
            if (cursor >= end || buf[cursor] == '#') {
                continue;
            }
            DWORD type_start = 0;
            const DWORD type_length = take_token(&type_start);
            DWORD id_start = 0;
            const DWORD id_length = take_token(&id_start);
            if (type_length == 0 || id_length == 0) {
                continue;
            }
            skip_blanks();
            char type[32];
            char passive[kIdBufSize];
            char args[1024];
            CopyRuleToken(type, sizeof(type), buf + type_start, type_length);
            CopyRuleToken(passive, sizeof(passive), buf + id_start, id_length);
            CopyRuleToken(args, sizeof(args), buf + cursor, end - cursor);
            AddCatTalkRule(t, type, passive, args);
        }
    }
    HeapFree(GetProcessHeap(), 0, buf);
}

void BuildCatTalkRules() {
    CatTalk& t = g_cat_talk;
    HANDLE heap = GetProcessHeap();
    if (t.lines) {
        HeapFree(heap, 0, t.lines);
    }
    if (t.candidates) {
        HeapFree(heap, 0, t.candidates);
    }
    std::memset(&t, 0, sizeof(t));
    t.x = 493.0f;
    t.y = 500.0f;
    t.lift = 110.0f;
    t.line = -1;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        AddCatTalkRule(t, rule.type, rule.passive, rule.args);
    }
    if (ScratchpostContent()) ReadCatTalkDialogueFile(t, "house_cat_dialogue.txt");
}

double __fastcall Hook_StatByName(void* stats, void* name) {
    StatByNameFn original = g_original_stat_by_name;
    if (!original) {
        return 0.0;
    }
    const std::uintptr_t back = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base;
    const bool wanted = back >= kHouseReadoutsRva && back < kHouseReadoutsEndRva && g_cat_talk.on &&
                        StdStringEquals(name, "Appeal");
    const double value = original(stats, name);
    if (wanted) {
        g_cat_talk.appeal = value;
        g_cat_talk.appeal_tick = GetTickCount64();
    }
    return value;
}

void __fastcall Hook_CatStatusSet(void* status, void* house_cat, char force) {
    CatStatusSetFn original = g_original_cat_status_set;
    if (!original) {
        return;
    }
    original(status, house_cat, force);
    g_cat_talk.status = status;
    CheckPostCreatorRetroactiveUnlock();
    LogOnce(&g_logged_cat_talk_seen, kOwner, "cat_talk: the house's cat info is in use");
}

void HouseNightFightBonus(const void* cat, std::uintptr_t caller, int* result);

int* __fastcall Hook_CatTalkStatTotal(const void* cat, int* out, const void* context,
                                    std::uint64_t flags, unsigned char mode) {
    const std::uintptr_t caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base;
    int* result = g_original_cat_talk_stat_total(cat, out, context, flags, mode);
    HouseNightFightBonus(cat, caller, result);
    if (caller == kCatTalkCatInfoStatReturnRva && IsReadableAddress(result, 7 * sizeof(int))) {
        g_cat_talk.stats_for_cat = cat;
        g_cat_talk.intelligence = result[4];
        g_cat_talk.charisma = result[6];
    }
    return result;
}

CatTalkStats ReadCatTalkStats(const void* cat, const void* data) {
    const CatTalk& t = g_cat_talk;
    CatTalkStats stats = {};
    if (data && t.stats_for_cat == data) {
        stats.known[CatInt] = stats.known[CatCha] = true;
        stats.values[CatInt] = t.intelligence;
        stats.values[CatCha] = t.charisma;
    } else {
        stats.known[CatInt] = ReadAt(data, 0x700, &stats.values[CatInt]);
        stats.known[CatCha] = ReadAt(data, 0x708, &stats.values[CatCha]);
    }
    if (t.appeal_tick && GetTickCount64() - t.appeal_tick < kHouseAliveMs && std::isfinite(t.appeal)) {
        stats.known[CatAppeal] = true;
        stats.values[CatAppeal] = static_cast<int>(t.appeal);
    }
    CatBondsTalkStats(cat, static_cast<const char*>(data), stats.values, stats.known);
    void* room = nullptr;
    const void* vtable = nullptr;
    CatTalkFurnitureFn get_furniture = nullptr;
    if (!g_cat_talk_room_refresh || !g_original_stat_by_name || !ReadAt(cat, 0xE8, &room) ||
        !ReadAt(room, 0, &vtable) || !ReadAt(vtable, 0x118, &get_furniture) ||
        !IsExecutableAddress(reinterpret_cast<const void*>(get_furniture), 1)) {
        return stats;
    }
    g_cat_talk_room_refresh(room);
    double comfort = 0;
    if (ReadAt(room, 0x120, &comfort) && std::isfinite(comfort)) {
        stats.known[CatComfort] = true;
        stats.values[CatComfort] = static_cast<int>(std::round(comfort * 10.0 - 10.0));
    }
    if (void* furniture = get_furniture(room)) {
        const char* names[] = {"Stimulation", "Health", "Evolution"};
        for (int i = CatStimulation; i <= CatEvolution; ++i) {
            GameString key = {};
            if (InitGameString(&key, names[i - CatStimulation])) {
                const double value = g_original_stat_by_name(furniture, &key);
                if (std::isfinite(value)) {
                    stats.known[i] = true;
                    stats.values[i] = static_cast<int>(value);
                }
            }
        }
    }
    return stats;
}

const char* CatTalkBaseClass(const char* cls) {
    if (!cls || !cls[0]) {
        return nullptr;
    }
    const char* tail = nullptr;
    if (std::strncmp(cls, "Tainted", 7) == 0 && cls[7]) {
        tail = cls + 7;
    } else if (std::strncmp(cls, "Tarnished", 9) == 0 && cls[9]) {
        tail = cls + 9;
    } else {
        return nullptr;
    }
    return TextEquals(tail, "Cleric") ? "Medic" : tail;
}

bool CatLineFits(const CatLine& line, const char* cls, const char* base_cls, const CatTalkStats& stats,
                 CatTalkEvent event) {
    const bool cls_ok = !line.cls[0] || TextEquals(line.cls, cls) || (base_cls && TextEquals(line.cls, base_cls));
    if (!cls_ok || (line.event != CatTalkEvent::None && line.event != event)) {
        return false;
    }
    for (int i = 0; i < line.cond_count; ++i) {
        const CatLineCond& c = line.conds[i];
        if (!stats.known[c.stat]) {
            return false;
        }
        if (c.op == '?') {
            continue;
        }
        const int n = stats.values[c.stat];
        const bool ok = c.op == '<' ? n < c.value : c.op == '>' ? n > c.value : c.op == '=' ? n == c.value :
                        c.op == 'l' ? n <= c.value : n >= c.value;
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool CatTalkHasSpeech(const wchar_t* text) {
    const wchar_t* end = text + lstrlenW(text);
    while (text != end && (CatTalkSpace(*text) || *text == L'\n')) {
        ++text;
    }
    while (text != end && (CatTalkSpace(end[-1]) || end[-1] == L'\n')) {
        --end;
    }
    constexpr wchar_t marker[] = L"PLACEHOLDER";
    return text != end && CompareStringOrdinal(text, static_cast<int>(end - text), marker,
                                               _countof(marker) - 1, TRUE) != CSTR_EQUAL;
}

constexpr int kSharedStandingEventChance = 30;
constexpr int kSharedOneTimeEventChance = 50;

bool CatTalkClassHasLine(const CatTalk& t, const char* cls, const char* base_cls, const CatTalkStats& stats,
                         CatTalkEvent event) {
    for (int i = 0; i < t.line_count; ++i) {
        const CatLine& line = t.lines[i];
        if (line.cls[0] && line.event == event && CatLineFits(line, cls, base_cls, stats, event)) {
            return true;
        }
    }
    return false;
}

CatTalkEvent CatTalkPreferClass(const CatTalk& t, const char* cls, const char* base_cls, const CatTalkStats& stats,
                                CatTalkEvent event, std::uint64_t roll) {
    if (event == CatTalkEvent::None || !t.lines || CatTalkClassHasLine(t, cls, base_cls, stats, event) ||
        !CatTalkClassHasLine(t, cls, base_cls, stats, CatTalkEvent::None)) {
        return event;
    }
    const bool standing = event == CatTalkEvent::Paranoia || event >= CatTalkEvent::ExileRisk;
    const int chance = standing ? kSharedStandingEventChance : kSharedOneTimeEventChance;
    const int pct = static_cast<int>(((roll * 0x9E3779B97F4A7C15ULL) >> 40) % 100);
    return pct < chance ? event : CatTalkEvent::None;
}

int PickCatTalkLine(CatTalk& t, const char* cls, const CatTalkStats& stats, CatTalkEvent event,
                    std::uint64_t self_id, std::uint64_t roll) {
    if (TextEquals(cls, "TaintedTank") && (((roll * 2654435761ULL) >> 16) % 10) != 0) {
        lstrcpynW(t.spoken, L"...", _countof(t.spoken));
        return 0;
    }
    constexpr int kEventPriority = 5;
    const char* base_cls = CatTalkBaseClass(cls);
    event = CatTalkPreferClass(t, cls, base_cls, stats, event, roll);
    int* candidates = t.candidates;
    if (!t.lines || !candidates) {
        t.spoken[0] = 0;
        return -1;
    }
    int priority_limit = 2 * kEventPriority;
    for (;;) {
        int priority = -1;
        int count = 0;
        for (int i = 0; i < t.line_count; ++i) {
            const CatLine& line = t.lines[i];
            if (!CatLineFits(line, cls, base_cls, stats, event)) {
                continue;
            }
            const int sub = line.fallback ? (line.cond_count > 0 ? 1 : 0)
                            : (!line.cls[0] ? 2 : (TextEquals(line.cls, cls) ? 4 : 3));
            const int rank = (line.event != CatTalkEvent::None ? kEventPriority : 0) + sub;
            if (rank >= priority_limit || rank < priority) {
                continue;
            }
            if (rank > priority) {
                priority = rank;
                count = 0;
            }
            candidates[count++] = i;
        }
        if (!count) {
            t.spoken[0] = 0;
            return -1;
        }
        const int start = static_cast<int>(roll % count);
        for (int i = 0; i < count; ++i) {
            const int index = candidates[(start + i) % count];
            if (ResolveCatTalkText(t.lines[index].text, t.spoken) && CatTalkHasSpeech(t.spoken)) {
                ExpandCatTalkTokens(t.spoken, self_id, roll);
                return index;
            }
        }
        priority_limit = priority;
    }
}

void* CatTalkInspected() {
    CatTalk& t = g_cat_talk;
    char* cat = nullptr;
    std::uint64_t serial = 0, own = 0;
    if (!t.status || !ReadAt(t.status, kCatStatusCatOffset, &cat) || !cat ||
        !ReadAt(t.status, kCatStatusSerialOffset, &serial) || !ReadAt(cat, -8, &own) || own != serial) {
        t.cat = nullptr;
        return nullptr;
    }
    void* renderer = nullptr;
    unsigned char shown = 0;
    if (!ReadAt(t.status, kCatStatusRendererOffset, &renderer) || !renderer ||
        !ReadAt(renderer, kRendererShownOffset, &shown) || !shown) {
        t.cat = nullptr;
        return nullptr;
    }
    void* drawer = nullptr;
    void* slide = nullptr;
    double at = 0.0, open = 0.0, closed = 0.0;
    if (ReadAt(t.status, kCatStatusDrawerOffset, &drawer) && drawer &&
        ReadAt(drawer, kDrawerTransformOffset, &slide) && slide && ReadAt(slide, kTransformXOffset, &at) &&
        ReadAt(drawer, kDrawerOpenXOffset, &open) && ReadAt(drawer, kDrawerClosedXOffset, &closed) &&
        open != closed) {
        const double to_open = at > open ? at - open : open - at;
        const double to_closed = at > closed ? at - closed : closed - at;
        if (to_open >= to_closed) {
            t.cat = nullptr;
            return nullptr;
        }
    }
    if (cat == t.cat && serial == t.cat_serial) {
        return cat;
    }
    t.cat = cat;
    t.cat_serial = serial;
    t.line = -1;
    t.spoken[0] = 0;
    char cls[kIdBufSize] = {};
    void* progress = nullptr;
    void* cats = nullptr;
    const char* data = nullptr;
    std::uint64_t id = 0;
    if (g_cat_by_id && ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &progress) &&
        progress && ReadAt(progress, kProgressCatsOffset, &cats) && cats && ReadAt(cat, kHouseCatIdOffset, &id)) {
        data = static_cast<const char*>(g_cat_by_id(cats, id));
        if (data && IsReadableAddress(data + kCatDataClassStringOffset, 0x20)) {
            StdStringReadValue(data + kCatDataClassStringOffset, cls, sizeof(cls));
        }
    }
    const CatTalkStats stats = ReadCatTalkStats(cat, data);
    const std::uint64_t roll = GetTickCount64() / 7 + id;
    const CatTalkEvent event = id && data ? CatTalkNextEvent(id, data, roll) : CatTalkEvent::None;
    t.line = PickCatTalkLine(t, cls, stats, event, id, roll);
    if (t.line >= 0) {
        ++t.speech_version;
    }
    return cat;
}

bool CatTalkVisible() {
    if (!HouseCatTalkEnabled() || !g_original_cat_status_set || !HouseScreenUp()) {
        g_cat_talk.cat = nullptr;
        return false;
    }
    return CatTalkInspected() && g_cat_talk.line >= 0;
}

void DrawCatTalk(int width, int height) {
    const CatTalk& t = g_cat_talk;
    if (t.line < 0) {
        return;
    }
    const GameView v = GameViewBox(width, height);
    const float s = v.w / 1280.0f;
    const float w = kCatBubbleW * kCatBubbleScale * s, h = kCatBubbleH * kCatBubbleScale * s;
    float x = std::floor(v.x + t.x * s), y = std::floor(v.y + t.y * s);
    int renderers = 0, cameras = 0;
    void* renderer = t.cat && CameraAnchorReady() ? UnitRenderer(t.cat, &renderers) : nullptr;
    void* spot = nullptr;
    void* camera = renderer ? CameraForRenderer(renderer, &cameras) : nullptr;
    double cat_x = 0.0, cat_y = 0.0;
    if (camera && ReadAt(renderer, 0x40, &spot) && spot && ReadAt(spot, 0x80, &cat_x) &&
        ReadAt(spot, 0x88, &cat_y)) {
        alignas(16) float m[16] = {};
        g_camera_matrix(camera, m);
        const float wx = static_cast<float>(cat_x), wy = static_cast<float>(cat_y);
        float div = m[3] * wx + m[7] * wy + m[15];
        if (div == 0.0f) {
            div = 1.0f;
        }
        const float vx = (m[0] * wx + m[4] * wy + m[12]) / div;
        const float vy = (m[1] * wx + m[5] * wy + m[13]) / div;
        float px = 0.0f, py = 0.0f, per = 1.0f;
        if (VirtualToWindow(vx, vy, width, height, &px, &py, &per)) {
            const float zoom = std::sqrt(m[0] * m[0] + m[1] * m[1]) * per;
            x = std::floor(px - w * kCatBubbleTailX);
            y = std::floor(py - t.lift * zoom - h);
            x = x < v.x ? v.x : (x + w > v.x + v.w ? v.x + v.w - w : x);
            y = y < v.y ? v.y : (y + h > v.y + v.h ? v.y + v.h - h : y);
        }
    }
    const OverlayImage* bubble = FindOverlayImage("ui/general/cat_bubble.png");
    if (bubble) {
        OverlayImageRect(bubble, x, y, w, h, {1.0f, 1.0f, 1.0f, 1.0f});
    } else {
        CardRect(x, y, w, h * 0.75f, {1.0f, 1.0f, 1.0f, 1.0f});
    }
    const OverlayColor ink = {0.05f, 0.05f, 0.05f, 1.0f};
    const float room = w * 0.74f;
    const float middle_x = x + w * 0.5f, middle_y = y + h * 0.4f;
    DrawCatTalkText(t.spoken, middle_x, middle_y, 21.0f * s, room, ink);
}

void InstallCatTalkHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    if (!HouseCatTalkEnabled() || !g_original_house_update) {
        return;
    }
    if (!PrologueMatches(game_base, kCatByIdRva, kExpectedCatByIdPrologue, sizeof(kExpectedCatByIdPrologue)) ||
        !(PrologueMatches(game_base, kCatStatusSetRva, kExpectedCatStatusSetPrologue,
                          sizeof(kExpectedCatStatusSetPrologue)) ||
          IsMewjectorHookEntry(game_base, kCatStatusSetRva)) ||
        !(PrologueMatches(game_base, kStatByNameRva, kExpectedStatByNamePrologue,
                          sizeof(kExpectedStatByNamePrologue)) ||
          IsMewjectorHookEntry(game_base, kStatByNameRva))) {
        Log(kOwner, "cat info / room stat bytes did not match; cat_talk off");
        return;
    }
    g_cat_by_id = reinterpret_cast<CatByIdFn>(game_base + kCatByIdRva);
    if (PrologueMatches(game_base, kCatTalkRoomRefreshRva, kExpectedCatTalkRoomRefreshPrologue,
                        sizeof(kExpectedCatTalkRoomRefreshPrologue))) {
        g_cat_talk_room_refresh = reinterpret_cast<CatTalkRoomRefreshFn>(game_base + kCatTalkRoomRefreshRva);
    }
    void* orig_set = nullptr;
    void* orig_stat = nullptr;
    if (api.install_hook(kCatStatusSetRva, 0, reinterpret_cast<void*>(&Hook_CatStatusSet), &orig_set, 30, kOwner) &&
        orig_set && IsExecutableAddress(orig_set, 16)) {
        g_original_cat_status_set = reinterpret_cast<CatStatusSetFn>(orig_set);
    }
    if (api.install_hook(kStatByNameRva, 0, reinterpret_cast<void*>(&Hook_StatByName), &orig_stat, 30, kOwner) &&
        orig_stat && IsExecutableAddress(orig_stat, 16)) {
        g_original_stat_by_name = reinterpret_cast<StatByNameFn>(orig_stat);
    }
    char text[120];
    if (g_original_cat_status_set) {
        InstallCatTalkText(game_base);
        InstallCatTalkEventHooks(api, game_base);
        void* original = nullptr;
        if ((PrologueMatches(game_base, kCatTalkStatTotalRva, kExpectedCatTalkStatTotalPrologue,
                             sizeof(kExpectedCatTalkStatTotalPrologue)) ||
             IsMewjectorHookEntry(game_base, kCatTalkStatTotalRva)) &&
            api.install_hook(kCatTalkStatTotalRva, 0, reinterpret_cast<void*>(&Hook_CatTalkStatTotal),
                             &original, 30, kOwner) && original && IsExecutableAddress(original, 16)) {
            g_original_cat_talk_stat_total = reinterpret_cast<CatTalkStatTotalFn>(original);
        }
    }
    wsprintfA(text, "cat_talk %s (%d lines, room stats %s)",
              g_original_cat_status_set ? "installed" : "failed", g_cat_talk.line_count,
              g_original_stat_by_name && g_cat_talk_room_refresh ? "on" : "off");
    Log(kOwner, text);
}
