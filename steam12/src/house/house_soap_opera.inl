constexpr std::uint32_t kPushInterstitialRva = 0x1F2160;
constexpr std::uint32_t kDestroyInterstitialRva = 0x1EC830;
constexpr std::uint32_t kCatMutatePieceRva = 0xD18C0;
constexpr std::uint32_t kHouseGenerateStraysRva = 0x1F8860;
constexpr std::uint32_t kProgressIntMapGetRva = 0x63C10;
constexpr std::uint32_t kCatManagerCreateRva = 0xDC090;
constexpr std::uint32_t kCustomCatsGlobalRva = 0x1404970;
constexpr std::uint32_t kGonFindRva = 0x9643E0;
constexpr std::uint32_t kCatInitRandomRva = 0xBBFF0;
constexpr std::uint32_t kCatLoadCustomGonRva = 0x7553B0;
constexpr std::uint32_t kSceneCreateEntityRva = 0x98CC20;
constexpr std::uint32_t kSceneAddHouseCatRva = 0x202250;
constexpr int kBondFlagPolycule = 2;

constexpr unsigned char kGenerateStraysPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41
};
constexpr unsigned char kProgressIntMapGetPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89
};
constexpr unsigned char kCatManagerCreatePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18
};
constexpr unsigned char kGonFindPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10
};
constexpr unsigned char kCatInitRandomPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54
};
constexpr unsigned char kCatLoadCustomPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10
};
constexpr unsigned char kSceneCreateEntityPrologue[] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0xB0, 0x04
};
constexpr unsigned char kSceneAddHouseCatPrologue[] = {
    0x40, 0x53, 0x55, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x80
};

struct GameWString {
    wchar_t inline_or_ptr[8];
    SIZE_T size;
    SIZE_T capacity;
};
static_assert(sizeof(GameWString) == 0x20, "GameWString must match MSVC std::wstring");

struct GameInterstitial {
    GameString anim;
    GameString result_anim;
    GameString room_bg;
    GameWString text_before;
    GameWString text_after;
    unsigned char flag0;
    unsigned char flag1;
    unsigned char padA2[6];
    std::uint32_t ids_cap;
    std::uint32_t ids_count;
    std::uint64_t* ids_ptr;
    void* cats_begin;
    void* cats_end;
    void* cats_cap;
    void* cats2_begin;
    void* cats2_end;
    void* cats2_cap;
    unsigned char flagE8;
    unsigned char padE9[7];
};
static_assert(sizeof(GameInterstitial) == 0xF0, "GameInterstitial must be 0xF0 bytes");

using PushInterstitialFn = void(__fastcall*)(void* report_vec, void* interstitial);
using DestroyInterstitialFn = void(__fastcall*)(void* interstitial);
using WideStringAssignFn = void*(__fastcall*)(void* dst_wstr, const wchar_t* src, SIZE_T len);
using CatMutatePieceFn = char(__fastcall*)(void* cat_data, int part_id, void* tag_str);
using SoapNightFn = void*(__fastcall*)(void* house, void* report);
using GenerateStraysFn = void(__fastcall*)(void* house);
using ProgressIntMapGetFn = void*(__fastcall*)(void* map_ptr, void* out_pair, GameString* key);
using CatManagerCreateFn = void*(__fastcall*)(void* cats_mgr, std::uintptr_t unused, int gender_mode);
using GonFindFn = void*(__fastcall*)(void* gon_obj, GameString* key);
using CatInitRandomFn = void(__fastcall*)(void* cat_data, std::uintptr_t unused, int gender_mode, char flag);
using CatLoadCustomGonFn = void(__fastcall*)(void* cat_parts, void* gon_obj);
using SceneCreateEntityFn = void*(__fastcall*)(void* scene);
using SceneAddHouseCatFn = void*(__fastcall*)(void* scene, void* entity, void* cat_id_ptr);

enum SoapEpisodeKind {
    kSoapNone = -1,
    kSoapLearn = 0,
    kSoapCatCult,
    kSoapPolyGala,
    kSoapCaughtCheat,
    kSoapCheatPoly,
    kSoapCliqueExile,
    kSoapTurfWar,
    kSoapEnemyLover,
    kSoapRumorMill,
    kSoapItemGift,
    kSoapFriendship,
    kSoapGoodbye,
    kSoapEnraged,
    kSoapDepressed,
    kSoapStyleChange,
    kSoapKittenPile,
    kSoapMamaBird,
    kSoapPlayOutside,
    kSoapEscape,
    kSoapEscapeReturn,
    kSoapTransition,
    kSoapZoomies,
    kSoapPantryRaid,
    kSoapSharedGroom,
    kSoapWarmSpotHog,
    kSoapElderStory,
    kSoapCouchCoins,
    kSoapDeadMouse,
    kSoapSmallBox,
    kSoapBugHunt,
    kSoapTrashDiver,
    kSoapWindowWatch,
    kSoapMidnightChorus,
    kSoapHairball,
    kSoapMirrorFight,
    kSoapStrayWindow,
    kSoapManyMeows,
    kSoapHeIsComing,
    kSoapBurglar,
    kSoapMutationSurge,
    kSoapPurrClinic,
    kSoapAlleySmuggler,
    kSoapMindSwap,
    kSoapKindCount,
};

constexpr const char* kSoapKindNames[kSoapKindCount] = {
    "big brain time",
    "normal cat behavior nothing to see here",
    "dont ask",
    "jerry springer moment",
    "actually this works too",
    "you cant sit with us",
    "west side story with paws",
    "wattpad fanfic arc",
    "spilling the catnip tea",
    "illegal cat contraband",
    "just guys being dudes",
    "dramatic anime exit",
    "touching grass denied",
    "staring at the wall at 3am",
    "who is this diva",
    "certified eepy puddle",
    "ubereats dead bird edition",
    "touching actual grass",
    "went to buy milk brb",
    "came back with the milk",
    "my friend asked me to add cats transitioning lmao",
    "3am demon laps",
    "fatass midnight snack",
    "free spa day",
    "this pillow is mine now",
    "back in my day meow",
    "cat tax evasion",
    "romantic rodent delivery",
    "if i fits i sits",
    "moth tactical strike",
    "dumpster gremlin hours",
    "neighborhood watch",
    "2am opera no one asked for",
    "what did you even eat",
    "losing an argument with glass",
    "pspsps through the glass",
    "the meowing",
    "he is coming.",
    "home alone but cats",
    "glowing floorboards moment",
    "magical healing vibrations",
    "totally legal alley trade",
    "freaky friday oops",
};

constexpr const char* kSoapLearnAbilities[] = {
    "Block", "Rest", "Brace", "Groom", "Roll", "SharpenClaws", "Reach", "ManaDrain", "SoothingGlow",
};
constexpr const char* kSoapLearnPassives[] = {
    "SelfAssured", "Amped", "Furious", "MetalDetector", "Leader", "ETank", "Careful",
    "DirtyClaws", "LateBloomer", "Study", "SkillShare", "NaturalHealing",
};
constexpr const char* kSoapCultDisorders[] = {
    "OCD", "Empath", "PTSD", "Depression", "Dyskinesia", "Rabies",
};

constexpr int kNightLogMaxEntries = 48;
constexpr int kNightLogMaxCats = 4;

struct NightLogEntry {
    char anim[40];
    char room_bg[24];
    char before[220];
    char after[220];
    long long cat_ids[kNightLogMaxCats];
    int cat_count;
};

struct NightLogState {
    SRWLOCK lock;
    bool loaded;
    char save_path[MAX_PATH];
    long long day;
    int count;
    NightLogEntry entries[kNightLogMaxEntries];
};
NightLogState g_night_log = {SRWLOCK_INIT, false, {}, -1, 0, {}};

struct EscapedCatState {
    bool loaded;
    char save_path[MAX_PATH];
    long long cat_id;
    int nights_until_return;
    long long escaped_day;
};
EscapedCatState g_escaped_cat = {};

struct HouseSoapState {
    bool on;
    bool ready;
    int chance;
    int forced_next;
    unsigned int seed;
    int pending_extra_strays;
    bool pending_rift_kittenball;
    PushInterstitialFn push_interstitial;
    DestroyInterstitialFn destroy_interstitial;
    WideStringAssignFn wstring_assign;
    CatMutatePieceFn mutate_piece;
    SetBonusAbilityFn set_ability;
    SetBonusPassiveFn set_passive;
    CatByIdFn cat_by_id;
    StatByNameFn stat_by_name;
    RoomAddCatFn room_add_cat;
    SoapNightFn original_night;
    GenerateStraysFn original_generate_strays;
    ProgressIntMapGetFn progress_int_get;
    CatManagerCreateFn cat_create;
    GonFindFn gon_find;
    CatInitRandomFn cat_init_random;
    CatLoadCustomGonFn cat_load_custom;
    SceneCreateEntityFn scene_create_entity;
    SceneAddHouseCatFn scene_add_house_cat;
    char last_log[160];
};
HouseSoapState g_house_soap = {};

unsigned int SoapRoll(unsigned int range) {
    g_house_soap.seed = g_house_soap.seed * 1664525u + 1013904223u;
    return range > 0 ? ((g_house_soap.seed >> 8) % range) : 0;
}

void BuildHouseSoapOperaRules() {
    HouseSoapState& s = g_house_soap;
    s.on = false;
    s.chance = 75;
    s.forced_next = kSoapNone;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "house_soap_opera")) {
            s.on = TextEquals(rule.passive, "on");
            s.chance = RuleArgInt(rule.args, "chance", 75);
            if (s.chance < 0) s.chance = 0;
            if (s.chance > 100) s.chance = 100;
        }
    }
}

void HouseSoapForceNext(int kind) {
    if (kind >= kSoapNone && kind < kSoapKindCount) {
        g_house_soap.forced_next = kind;
    }
}

bool SoapSidecarPath(const char* suffix, char* out, int cap) {
    if (!suffix || !CardSavePath(out, cap)) return false;
    const int n = lstrlenA(out);
    const int old_len = lstrlenA(".reat_cards");
    const int new_len = lstrlenA(suffix);
    if (n < old_len || lstrcmpiA(out + n - old_len, ".reat_cards") != 0 || n - old_len + new_len >= cap) {
        return false;
    }
    lstrcpyA(out + n - old_len, suffix);
    return true;
}

long long SoapCurrentDay() {
    long long day = -1;
    void* director = nullptr;
    if (ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &director) &&
        director) {
        ReadAt(director, kBondDayOffset, &day);
    }
    return day;
}

int* SoapHouseFoodPtr() {
    void* house_global = nullptr;
    if (ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kHouseGlobalRva), &house_global) &&
        house_global && IsWritableAddress(static_cast<char*>(house_global) + kHouseFoodOffset, sizeof(int))) {
        return reinterpret_cast<int*>(static_cast<char*>(house_global) + kHouseFoodOffset);
    }
    return nullptr;
}

bool SoapAddFood(int delta) {
    int* food = SoapHouseFoodPtr();
    if (!food) return false;
    int v = *food + delta;
    if (v < 0) v = 0;
    *food = v;
    return true;
}

bool SoapAddCoins(int delta) {
    int* coins = HouseCoins();
    if (!coins) return false;
    int v = *coins + delta;
    if (v < 0) v = 0;
    *coins = v;
    return true;
}

char* SoapCatData(long long id) {
    if (char* d = BondCatData(id)) return d;
    void* director = nullptr;
    void* cats = nullptr;
    if (!g_house_soap.cat_by_id || id <= 0 ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &director) ||
        !director || !ReadAt(director, kProgressCatsOffset, &cats) || !cats) {
        return nullptr;
    }
    void* data = g_house_soap.cat_by_id(cats, static_cast<std::uint64_t>(id));
    return data && IsReadableAddress(data, 0xC58) ? static_cast<char*>(data) : nullptr;
}

void SoapCatWideName(long long id, wchar_t* out, int cap) {
    out[0] = 0;
    const char* data = SoapCatData(id);
    SIZE_T size = 0, wide_cap = 0;
    if (!data || !ReadAt(data + kCatDataNameOffset, 0x10, &size) || !ReadAt(data + kCatDataNameOffset, 0x18, &wide_cap) ||
        size == 0 || size >= static_cast<SIZE_T>(cap)) {
        lstrcpynW(out, L"Cat", cap);
        return;
    }
    const wchar_t* text = wide_cap > 7 ? *reinterpret_cast<const wchar_t* const*>(data + kCatDataNameOffset)
                                       : reinterpret_cast<const wchar_t*>(data + kCatDataNameOffset);
    if (text && IsReadableAddress(text, size * sizeof(wchar_t))) {
        MemoryCopyBytes(out, text, size * sizeof(wchar_t));
        out[size] = 0;
    } else {
        lstrcpynW(out, L"Cat", cap);
    }
}

void SoapSaveEscaped() {
    char path[MAX_PATH] = {};
    if (!SoapSidecarPath(".reat_escaped", path, sizeof(path))) return;
    lstrcpynA(g_escaped_cat.save_path, path, sizeof(g_escaped_cat.save_path));
    g_escaped_cat.loaded = true;
    HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    char buf[96] = {};
    wsprintfA(buf, "%I64d %d %I64d\n", g_escaped_cat.cat_id, g_escaped_cat.nights_until_return, g_escaped_cat.escaped_day);
    DWORD written = 0;
    WriteFile(file, buf, static_cast<DWORD>(lstrlenA(buf)), &written, nullptr);
    CloseHandle(file);
}

void SoapLoadEscaped(const char* path) {
    g_escaped_cat.loaded = true;
    lstrcpynA(g_escaped_cat.save_path, path, sizeof(g_escaped_cat.save_path));
    g_escaped_cat.cat_id = 0;
    g_escaped_cat.nights_until_return = 0;
    g_escaped_cat.escaped_day = -1;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    char buf[128] = {};
    DWORD got = 0;
    if (ReadFile(file, buf, sizeof(buf) - 1, &got, nullptr) && got > 0) {
        buf[got] = 0;
        const char* cur = buf;
        long long cid = 0, n = 0, ed = -1;
        if (BondReadInt(&cur, &cid) && BondReadInt(&cur, &n)) {
            BondReadInt(&cur, &ed);
            if (cid > 0 && n > 0) {
                g_escaped_cat.cat_id = cid;
                g_escaped_cat.nights_until_return = static_cast<int>(n);
                g_escaped_cat.escaped_day = ed;
            }
        }
    }
    CloseHandle(file);
}

bool SoapIsCatEscaped(long long cat_id) {
    return cat_id > 0 && g_escaped_cat.cat_id == cat_id && g_escaped_cat.nights_until_return > 0;
}

void NightLogCleanText(const wchar_t* src, SIZE_T len, char* out, int cap) {
    if (!out || cap <= 0) return;
    out[0] = 0;
    if (!src || len == 0) return;
    char raw[512] = {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, src, static_cast<int>(len), raw, sizeof(raw) - 1, nullptr, nullptr);
    if (n <= 0) return;
    raw[n] = 0;

    int o = 0;
    bool prev_space = true;
    for (int i = 0; i < n && o < cap - 1;) {
        if (raw[i] == '[') {
            int j = i + 1;
            while (j < n && raw[j] != ']' && j - i < 40) ++j;
            if (j < n && raw[j] == ']') {
                char tag[44] = {};
                const int tlen = j - i - 1;
                if (tlen > 0 && tlen < 42) {
                    MemoryCopyBytes(tag, raw + i + 1, static_cast<SIZE_T>(tlen));
                    tag[tlen] = 0;
                }
                const char* rep = nullptr;
                if (tag[0] == 'i' && tag[1] == 'm' && tag[2] == 'g' && tag[3] == ':') {
                    const char* nm = tag + 4;
                    if (lstrcmpiA(nm, "str") == 0) rep = "STR";
                    else if (lstrcmpiA(nm, "dex") == 0) rep = "DEX";
                    else if (lstrcmpiA(nm, "con") == 0) rep = "CON";
                    else if (lstrcmpiA(nm, "int") == 0) rep = "INT";
                    else if (lstrcmpiA(nm, "spd") == 0) rep = "SPD";
                    else if (lstrcmpiA(nm, "cha") == 0) rep = "CHA";
                    else if (lstrcmpiA(nm, "lck") == 0) rep = "LCK";
                    else if (lstrcmpiA(nm, "hp") == 0 || lstrcmpiA(nm, "health") == 0) rep = "HP";
                    else if (lstrcmpiA(nm, "food") == 0) rep = "food";
                    else if (lstrcmpiA(nm, "coin") == 0 || lstrcmpiA(nm, "coins") == 0) rep = "coins";
                    else rep = "";
                } else if (tag[0] == '/' || tag[0] == 'c' || tag[0] == 'a' || tag[0] == 's' || tag[0] == 'b' ||
                           tag[0] == 'i' || tag[0] == 'u') {
                    rep = "";
                }
                if (rep) {
                    for (const char* r = rep; *r && o < cap - 1; ++r) {
                        out[o++] = *r;
                        prev_space = false;
                    }
                    i = j + 1;
                    continue;
                }
            }
        }
        unsigned char ch = static_cast<unsigned char>(raw[i]);
        if (ch == 0xE2 && i + 2 < n && static_cast<unsigned char>(raw[i + 1]) == 0x80 &&
            (static_cast<unsigned char>(raw[i + 2]) == 0x94 || static_cast<unsigned char>(raw[i + 2]) == 0x93)) {
            if (!prev_space && o < cap - 2) {
                out[o++] = ',';
                out[o++] = ' ';
                prev_space = true;
            }
            i += 3;
            continue;
        }
        if (ch == 0xE2 && i + 2 < n && static_cast<unsigned char>(raw[i + 1]) == 0x80) {
            const unsigned char c3 = static_cast<unsigned char>(raw[i + 2]);
            if (c3 == 0x98 || c3 == 0x99) {
                out[o++] = '\'';
                prev_space = false;
                i += 3;
                continue;
            }
            if (c3 == 0x9C || c3 == 0x9D) {
                out[o++] = '"';
                prev_space = false;
                i += 3;
                continue;
            }
        }
        if (ch == '\r' || ch == '\n' || ch == '\t' || ch == ' ') {
            if (!prev_space) {
                out[o++] = ' ';
                prev_space = true;
            }
            ++i;
            continue;
        }
        if (ch >= 32 && ch < 127) {
            out[o++] = static_cast<char>(ch);
            prev_space = false;
        }
        ++i;
    }
    while (o > 0 && out[o - 1] == ' ') --o;
    out[o] = 0;
}

void NightLogReadGameWString(const GameWString& ws, char* out, int cap) {
    out[0] = 0;
    if (ws.size == 0 || ws.size > 4096) return;
    const wchar_t* ptr = ws.capacity > 7 ? *reinterpret_cast<const wchar_t* const*>(ws.inline_or_ptr) : ws.inline_or_ptr;
    if (!ptr || !IsReadableAddress(ptr, ws.size * sizeof(wchar_t))) return;
    NightLogCleanText(ptr, ws.size, out, cap);
}

void NightLogSaveLocked() {
    char path[MAX_PATH] = {};
    if (!SoapSidecarPath(".reat_night_log", path, sizeof(path))) return;
    lstrcpynA(g_night_log.save_path, path, sizeof(g_night_log.save_path));
    g_night_log.loaded = true;
    HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    char hdr[64] = {};
    wsprintfA(hdr, "v1 %I64d %d\n", g_night_log.day, g_night_log.count);
    DWORD written = 0;
    WriteFile(file, hdr, static_cast<DWORD>(lstrlenA(hdr)), &written, nullptr);
    for (int i = 0; i < g_night_log.count; ++i) {
        const NightLogEntry& e = g_night_log.entries[i];
        char line[640] = {};
        wsprintfA(line, "%s\t%s\t%d\t%I64d,%I64d,%I64d,%I64d\t%s\t%s\n",
                  e.anim[0] ? e.anim : "-",
                  e.room_bg[0] ? e.room_bg : "room1",
                  e.cat_count,
                  e.cat_count > 0 ? e.cat_ids[0] : 0LL,
                  e.cat_count > 1 ? e.cat_ids[1] : 0LL,
                  e.cat_count > 2 ? e.cat_ids[2] : 0LL,
                  e.cat_count > 3 ? e.cat_ids[3] : 0LL,
                  e.before,
                  e.after);
        WriteFile(file, line, static_cast<DWORD>(lstrlenA(line)), &written, nullptr);
    }
    CloseHandle(file);
}

void NightLogLoad(const char* path) {
    AcquireSRWLockExclusive(&g_night_log.lock);
    g_night_log.loaded = true;
    lstrcpynA(g_night_log.save_path, path, sizeof(g_night_log.save_path));
    g_night_log.day = -1;
    g_night_log.count = 0;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        ReleaseSRWLockExclusive(&g_night_log.lock);
        return;
    }
    static char buf[32768];
    DWORD got = 0;
    if (ReadFile(file, buf, sizeof(buf) - 1, &got, nullptr) && got > 0) {
        buf[got] = 0;
        char* p = buf;
        if (p[0] == 'v' && p[1] == '1' && p[2] == ' ') {
            const char* cur = p + 3;
            long long d = -1;
            if (BondReadInt(&cur, &d)) g_night_log.day = d;
            while (*p && *p != '\n') ++p;
            if (*p == '\n') ++p;
        }
        while (*p && g_night_log.count < kNightLogMaxEntries) {
            char* line = p;
            while (*p && *p != '\n') ++p;
            if (*p == '\n') *p++ = 0;
            const int len = lstrlenA(line);
            if (len > 0 && line[len - 1] == '\r') line[len - 1] = 0;
            if (!line[0]) continue;
            char* fields[6] = {};
            int nf = 0;
            fields[nf++] = line;
            for (char* c = line; *c && nf < 6; ++c) {
                if (*c == '\t') {
                    *c = 0;
                    fields[nf++] = c + 1;
                }
            }
            if (nf < 5) continue;
            NightLogEntry e = {};
            if (!TextEquals(fields[0], "-")) lstrcpynA(e.anim, fields[0], sizeof(e.anim));
            lstrcpynA(e.room_bg, fields[1], sizeof(e.room_bg));
            const char* ccnt = fields[2];
            long long cnt = 0;
            BondReadInt(&ccnt, &cnt);
            if (cnt < 0) cnt = 0;
            if (cnt > kNightLogMaxCats) cnt = kNightLogMaxCats;
            e.cat_count = static_cast<int>(cnt);
            const char* cid_cur = fields[3];
            for (int k = 0; k < kNightLogMaxCats; ++k) {
                long long id = 0;
                if (BondReadInt(&cid_cur, &id)) e.cat_ids[k] = id;
                if (*cid_cur == ',') ++cid_cur;
            }
            lstrcpynA(e.before, fields[4], sizeof(e.before));
            if (nf >= 6) lstrcpynA(e.after, fields[5], sizeof(e.after));
            if (e.before[0] || e.after[0]) {
                g_night_log.entries[g_night_log.count++] = e;
            }
        }
    }
    CloseHandle(file);
    ReleaseSRWLockExclusive(&g_night_log.lock);
}

void NightLogCaptureFromReport(void* report) {
    if (!report || !IsReadableAddress(report, 16)) return;
    const GameInterstitial* begin = nullptr;
    const GameInterstitial* end = nullptr;
    if (!ReadAt(report, 0x00, &begin) || !ReadAt(report, 0x08, &end) || end < begin) return;
    const std::intptr_t total = end - begin;
    if (total < 0 || total > 256) return;
    if (total > 0 && !IsReadableAddress(begin, static_cast<SIZE_T>(total) * sizeof(GameInterstitial))) return;

    AcquireSRWLockExclusive(&g_night_log.lock);
    g_night_log.day = SoapCurrentDay();
    g_night_log.count = 0;
    for (std::intptr_t i = 0; i < total && g_night_log.count < kNightLogMaxEntries; ++i) {
        const GameInterstitial& it = begin[i];
        NightLogEntry e = {};
        StdStringReadValue(&it.anim, e.anim, sizeof(e.anim));
        StdStringReadValue(&it.room_bg, e.room_bg, sizeof(e.room_bg));
        NightLogReadGameWString(it.text_before, e.before, sizeof(e.before));
        NightLogReadGameWString(it.text_after, e.after, sizeof(e.after));
        if (!e.before[0] && !e.after[0]) continue;
        auto add_id = [&](long long id) {
            if (id <= 0 || e.cat_count >= kNightLogMaxCats) return;
            for (int k = 0; k < e.cat_count; ++k) {
                if (e.cat_ids[k] == id) return;
            }
            e.cat_ids[e.cat_count++] = id;
        };
        if (it.ids_count > 0 && it.ids_count <= 32 && it.ids_ptr &&
            IsReadableAddress(it.ids_ptr, static_cast<SIZE_T>(it.ids_count) * sizeof(std::uint64_t))) {
            for (std::uint32_t k = 0; k < it.ids_count; ++k) {
                add_id(static_cast<long long>(it.ids_ptr[k]));
            }
        }
        if (e.cat_count == 0 && it.cats_begin && it.cats_end && it.cats_end > it.cats_begin) {
            const char* cb = static_cast<const char*>(it.cats_begin);
            const char* ce = static_cast<const char*>(it.cats_end);
            const std::intptr_t bytes = ce - cb;
            const std::intptr_t n_cats = bytes / 0xC58;
            if (n_cats > 0 && n_cats <= 16 && IsReadableAddress(cb, static_cast<SIZE_T>(n_cats) * 0xC58)) {
                for (std::intptr_t k = 0; k < n_cats; ++k) {
                    long long cid = 0;
                    if (ReadAt(cb + k * 0xC58, 0xC48, &cid)) add_id(cid);
                }
            }
        }
        g_night_log.entries[g_night_log.count++] = e;
    }
    NightLogSaveLocked();
    ReleaseSRWLockExclusive(&g_night_log.lock);
}

void HouseSoapTickHouse(void* house) {
    char log_path[MAX_PATH] = {};
    if (SoapSidecarPath(".reat_night_log", log_path, sizeof(log_path))) {
        if (!g_night_log.loaded || lstrcmpiA(g_night_log.save_path, log_path) != 0) {
            NightLogLoad(log_path);
        }
    }
    char esc_path[MAX_PATH] = {};
    if (SoapSidecarPath(".reat_escaped", esc_path, sizeof(esc_path))) {
        if (!g_escaped_cat.loaded || lstrcmpiA(g_escaped_cat.save_path, esc_path) != 0) {
            SoapLoadEscaped(esc_path);
        }
    }
    if (g_escaped_cat.cat_id <= 0 || g_escaped_cat.nights_until_return <= 0 || !house) return;
    const long long now_day = SoapCurrentDay();
    if (now_day >= 0 && g_escaped_cat.escaped_day >= 0 && now_day > g_escaped_cat.escaped_day + 3) {
        g_escaped_cat.cat_id = 0;
        g_escaped_cat.nights_until_return = 0;
        SoapSaveEscaped();
        return;
    }
    void* const* cat_items = nullptr;
    int cat_n = 0;
    if (!HouseRoomComponents(house, kHouseCatComponentType, &cat_items, &cat_n)) return;
    for (int i = 0; i < cat_n; ++i) {
        char* hc = static_cast<char*>(cat_items[i]);
        long long id = 0;
        if (!hc || !IsReadableAddress(hc, kHouseCatIdOffset + 8) || !ReadAt(hc, kHouseCatIdOffset, &id) ||
            id != g_escaped_cat.cat_id) {
            continue;
        }
        char* tr = nullptr;
        if (ReadAt(hc, 0x40, &tr) && tr && IsWritableAddress(tr, 0xC9)) {
            auto* pos = reinterpret_cast<double*>(tr + 0x80);
            pos[0] = -9999.0;
            pos[1] = -9999.0;
            tr[0xC8] = 1;
        }
        break;
    }
}

double SoapRoomStat(void* room_grid, const char* stat_name) {
    if (!room_grid || !stat_name) return 0.0;
    if (TextEquals(stat_name, "Comfort")) {
        double c = 1.0;
        if (ReadAt(room_grid, kBondRoomComfortOffset, &c) && c > -100.0 && c < 100.0) {
            return c * 10.0 - 10.0;
        }
    }
    StatByNameFn fn = g_house_soap.stat_by_name ? g_house_soap.stat_by_name : g_bond_stat_by_name;
    const void* vtable = nullptr;
    CatTalkFurnitureFn get_furniture = nullptr;
    if (!fn || !ReadAt(room_grid, 0, &vtable) || !ReadAt(vtable, 0x118, &get_furniture) ||
        !IsExecutableAddress(reinterpret_cast<const void*>(get_furniture), 1)) {
        return 0.0;
    }
    void* furniture = get_furniture(room_grid);
    GameString key = {};
    if (!furniture || !InitGameString(&key, stat_name)) return 0.0;
    const double val = fn(furniture, &key);
    return (val > -1000.0 && val < 1000.0) ? val : 0.0;
}

void SoapRoomBg(void* room_grid, const char* room_key, char* out, int cap) {
    out[0] = 0;
    if (room_grid && IsReadableAddress(static_cast<const char*>(room_grid) + 0xB8, 0x20) &&
        StdStringReadValue(static_cast<const char*>(room_grid) + 0xB8, out, cap) && out[0]) {
        return;
    }
    if (room_key && (std::strstr(room_key, "Attic") || std::strstr(room_key, "attic"))) {
        lstrcpynA(out, "attic", cap);
    } else {
        lstrcpynA(out, "room1", cap);
    }
}

void SoapFormatCaption(const char* csv_key, const wchar_t* fallback,
                       const wchar_t* c1, const wchar_t* c2, const wchar_t* c3, const wchar_t* c4,
                       const wchar_t* extra, wchar_t* out, int cap) {
    wchar_t tmpl[kCatTalkTextCapacity] = {};
    char ref[64];
    wsprintfA(ref, "@%s", csv_key);
    if (!ResolveCatTalkText(ref, tmpl) || !tmpl[0]) {
        lstrcpynW(tmpl, fallback, kCatTalkTextCapacity);
    }
    auto match_tok = [](const wchar_t* p, const wchar_t* tok) -> int {
        int i = 0;
        while (tok[i] && p[i] == tok[i]) ++i;
        return tok[i] == 0 ? i : 0;
    };
    int o = 0;
    for (const wchar_t* p = tmpl; *p && o < cap - 1;) {
        const wchar_t* rep = nullptr;
        int skip = 0;
        if ((skip = match_tok(p, L"{cat1}")) > 0) rep = c1;
        else if ((skip = match_tok(p, L"{cat2}")) > 0) rep = c2;
        else if ((skip = match_tok(p, L"{cat3}")) > 0) rep = c3;
        else if ((skip = match_tok(p, L"{cat4}")) > 0) rep = c4;
        else if ((skip = match_tok(p, L"{extra}")) > 0) rep = extra;
        if (rep && skip > 0) {
            for (const wchar_t* r = rep; *r && o < cap - 1; ++r) out[o++] = *r;
            p += skip;
        } else {
            out[o++] = *p++;
        }
    }
    out[o] = 0;
}

struct SoapAwayText {
    wchar_t after[kCatTalkTextCapacity];
};
SoapAwayText* g_soap_away = nullptr;

bool SoapPushInterstitial(void* report, const char* anim_label, const char* room_bg,
                          const wchar_t* text_before, const wchar_t* text_after,
                          const std::uint64_t* cat_ids, int cat_count, const char* result = nullptr) {
    HouseSoapState& s = g_house_soap;
    if (g_soap_away) {
        const wchar_t* text = text_after && text_after[0] ? text_after : text_before;
        lstrcpynW(g_soap_away->after, text ? text : L"", kCatTalkTextCapacity);
        return true;
    }
    if (!s.ready || !report || !anim_label || !anim_label[0] || !cat_ids || cat_count <= 0 ||
        !g_string_assign || !s.wstring_assign || !s.push_interstitial || !s.destroy_interstitial) {
        return false;
    }
    if (cat_count > 11) cat_count = 11;
    std::uint64_t local_ids[11] = {};
    for (int i = 0; i < cat_count; ++i) local_ids[i] = cat_ids[i];

    GameInterstitial entry = {};
    entry.anim.capacity = 0x0F;
    entry.result_anim.capacity = 0x0F;
    entry.room_bg.capacity = 0x0F;
    entry.text_before.capacity = 7;
    entry.text_after.capacity = 7;

    g_string_assign(&entry.anim, anim_label, StringLength(anim_label));
    if (result) g_string_assign(&entry.result_anim, result, StringLength(result));
    const char* bg = (room_bg && room_bg[0]) ? room_bg : "room1";
    g_string_assign(&entry.room_bg, bg, StringLength(bg));
    if (text_before && text_before[0]) {
        s.wstring_assign(&entry.text_before, text_before, static_cast<SIZE_T>(lstrlenW(text_before)));
    }
    if (text_after && text_after[0]) {
        s.wstring_assign(&entry.text_after, text_after, static_cast<SIZE_T>(lstrlenW(text_after)));
    }

    entry.ids_cap = static_cast<std::uint32_t>(cat_count);
    entry.ids_count = static_cast<std::uint32_t>(cat_count);
    entry.ids_ptr = local_ids;

    s.push_interstitial(report, &entry);

    entry.ids_ptr = nullptr;
    entry.ids_cap = 0;
    entry.ids_count = 0;
    s.destroy_interstitial(&entry);
    return true;
}

bool SoapCatHasAbility(const char* data, const char* id) {
    if (!data || !id || !id[0]) return true;
    for (int k = 0; k < kInheritedSlots; ++k) {
        if (StdStringEquals(data + kAbilityArrayOffset + k * kAbilityArrayStride, id)) return true;
    }
    return false;
}

bool SoapCatHasPassive(const char* data, const char* id) {
    if (!data || !id || !id[0]) return true;
    for (int k = 0; k < 4; ++k) {
        if (StdStringEquals(data + kPassiveArrayOffset + k * kPassiveArrayStride, id)) return true;
    }
    return false;
}

int SoapFirstOpenAbilitySlot(const char* data) {
    if (!data) return -1;
    for (int k = 0; k < kInheritedSlots; ++k) {
        const char* slot = data + kAbilityArrayOffset + k * kAbilityArrayStride;
        if (StdStringEquals(slot, "None") || StdStringEquals(slot, "")) return k;
    }
    return -1;
}

int SoapFirstOpenPassiveSlot(const char* data, int start_slot, int end_slot) {
    if (!data) return -1;
    for (int k = start_slot; k < end_slot; ++k) {
        const char* slot = data + kPassiveArrayOffset + k * kPassiveArrayStride;
        if (StdStringEquals(slot, "None") || StdStringEquals(slot, "")) return k;
    }
    return -1;
}

bool SoapTeachAbility(char* data, const char* skill_id) {
    if (!data || !skill_id || !skill_id[0] || !g_house_soap.set_ability || !g_string_assign) return false;
    if (SoapCatHasAbility(data, skill_id) || SoapFirstOpenAbilitySlot(data) < 0) return false;
    GameString id = {};
    id.capacity = 0x0F;
    g_string_assign(&id, skill_id, StringLength(skill_id));
    return g_house_soap.set_ability(data, &id, 0) != 0;
}

bool SoapTeachPassive(char* data, const char* passive_id, int slot_start, int slot_end) {
    if (!data || !passive_id || !passive_id[0] || !g_house_soap.set_passive || !g_string_assign ||
        !g_game_string_destroy) {
        return false;
    }
    if (SoapCatHasPassive(data, passive_id)) return false;
    const int slot = SoapFirstOpenPassiveSlot(data, slot_start, slot_end);
    if (slot < 0) return false;
    GameString id = {};
    id.capacity = 0x0F;
    g_string_assign(&id, passive_id, StringLength(passive_id));
    g_house_soap.set_passive(data, &id, slot, 1);
    g_game_string_destroy(&id);
    return true;
}

bool SoapCureSpecificDisorder(char* data, const char* disorder_id) {
    if (!data || !disorder_id || !g_string_assign) return false;
    if (!IsWritableAddress(data + kCatDataDisorderSlotsOffset,
                           kCatDataDisorderSlotCount * kCatDataPassiveSlotSize)) {
        return false;
    }
    for (int i = 0; i < kCatDataDisorderSlotCount; ++i) {
        char* slot = data + kCatDataDisorderSlotsOffset + i * kCatDataPassiveSlotSize;
        if (StdStringEquals(slot, disorder_id)) {
            g_string_assign(slot, "None", 4);
            return true;
        }
    }
    return false;
}

int SoapCountInjuries(const char* data) {
    if (!data || !IsReadableAddress(data + kCatDataInjuryCountsOffset, 12 * sizeof(int))) return 0;
    const int* counts = reinterpret_cast<const int*>(data + kCatDataInjuryCountsOffset);
    return REAT::Care::HouseInjuries(counts).total;
}

bool SoapHealOneInjury(char* data) {
    CatInjuryFn rm = g_bond_remove_injury ? g_bond_remove_injury : g_house_class.remove_injury;
    if (!data || !rm || !IsWritableAddress(data + kCatDataInjuryCountsOffset, 12 * sizeof(int))) return false;
    const int* counts = reinterpret_cast<const int*>(data + kCatDataInjuryCountsOffset);
    int pick = -1, seen = 0;
    for (int i = 0; i < 12; ++i) {
        if (counts[i] > 0 && SoapRoll(static_cast<unsigned int>(++seen)) == 0) pick = i;
    }
    if (pick < 0) return false;
    GameString name = {};
    if (!InitGameString(&name, kBondInjuryNames[pick])) return false;
    rm(data, &name);
    return true;
}

int SoapHealAllInjuries(char* data) {
    int healed = 0;
    for (int guard = 0; guard < 24 && SoapHealOneInjury(data); ++guard) {
        ++healed;
    }
    return healed;
}

bool SoapTryMutate(char* data) {
    if (!data || !g_house_soap.mutate_piece || !g_string_assign) return false;
    const int start = static_cast<int>(SoapRoll(9));
    for (int k = 0; k < 9; ++k) {
        const int part = (start + k) % 9;
        GameString tag = {};
        tag.capacity = 0x0F;
        g_string_assign(&tag, "", 0);
        if (g_house_soap.mutate_piece(data, part, &tag) != 0) {
            return true;
        }
    }
    return false;
}

void SoapSetLoves(char* data, long long target_id, double weight) {
    if (!data || !IsWritableAddress(data + kBondLovesOffset, 0x10)) return;
    *reinterpret_cast<long long*>(data + kBondLovesOffset) = target_id;
    *reinterpret_cast<double*>(data + kBondLovesOffset + 8) = weight;
}

void SoapSetHates(char* data, long long target_id, double weight) {
    if (!data || !IsWritableAddress(data + kBondHatesOffset, 0x10)) return;
    *reinterpret_cast<long long*>(data + kBondHatesOffset) = target_id;
    *reinterpret_cast<double*>(data + kBondHatesOffset + 8) = weight;
}

void SoapSyncGroup(const long long* ids, int count, float bond_delta, bool polycule) {
    if (!BondsReady() || count <= 0) return;
    int group = 0;
    for (int i = 0; i < count; ++i) {
        const int bi = BondIndex(ids[i]);
        if (bi >= 0 && g_bonds.cats[bi].group > 0) {
            group = g_bonds.cats[bi].group;
            break;
        }
    }
    if (group <= 0) group = g_bonds.next_group++;
    for (int i = 0; i < count; ++i) {
        const int bi = BondIndex(ids[i]);
        if (bi < 0) continue;
        g_bonds.cats[bi].group = group;
        if (polycule) g_bonds.cats[bi].flags |= kBondFlagPolycule;
        for (int j = i + 1; j < count; ++j) {
            const int bj = BondIndex(ids[j]);
            if (bj >= 0) BondAdd(bi, bj, bond_delta);
        }
    }
}

void SoapAsciiToWide(const char* src, wchar_t* out, int cap) {
    int n = 0;
    if (src) {
        while (src[n] && n < cap - 1) {
            out[n] = static_cast<wchar_t>(static_cast<unsigned char>(src[n]));
            ++n;
        }
    }
    out[n] = 0;
}

bool SoapSetMinStraysTomorrow(int count) {
    const HouseSoapState& s = g_house_soap;
    if (!s.progress_int_get || !g_string_assign || !g_game_string_destroy || count <= 1) return false;
    void* director = nullptr;
    if (!ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &director) ||
        !director) {
        return false;
    }
    GameString key = {};
    if (!InitGameString(&key, "min_strays_tomorrow")) return false;
    void* pair[2] = {};
    s.progress_int_get(static_cast<char*>(director) + 0x38, pair, &key);
    g_game_string_destroy(&key);
    char* node = static_cast<char*>(pair[0]);
    if (!node || !IsWritableAddress(node + 0x30, sizeof(long long))) return false;
    *reinterpret_cast<long long*>(node + 0x30) = static_cast<long long>(count);
    return true;
}

bool SoapSpawnCustomStray(void* house, const char* custom_name, double dx_offset) {
    const HouseSoapState& s = g_house_soap;
    if (!house || !custom_name || !custom_name[0] || !s.cat_create || !s.gon_find ||
        !s.cat_init_random || !s.cat_load_custom || !s.scene_create_entity ||
        !s.scene_add_house_cat || !g_string_assign || !g_game_string_destroy) {
        return false;
    }
    void* director = nullptr;
    void* cats = nullptr;
    if (!ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &director) ||
        !director || !ReadAt(director, kProgressCatsOffset, &cats) || !cats) {
        return false;
    }
    void* custom_global = nullptr;
    if (!ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kCustomCatsGlobalRva), &custom_global) ||
        !custom_global) {
        return false;
    }
    void* holder = nullptr;
    void* scene = nullptr;
    if (!ReadAt(house, 0x18, &holder) || !holder || !ReadAt(holder, 0x08, &scene) || !scene ||
        !IsReadableAddress(scene, 0x4B1) || static_cast<const char*>(scene)[0x4B0] != 0) {
        return false;
    }
    GameString key = {};
    if (!InitGameString(&key, custom_name)) return false;
    char* gon = static_cast<char*>(s.gon_find(static_cast<char*>(custom_global) + 0x7C8, &key));
    int gon_type = 0;
    const bool has_custom = gon && ReadAt(gon, 0xA8, &gon_type) && gon_type != 0;
    char* cat = static_cast<char*>(s.cat_create(cats, 0, 3));
    if (!cat || !IsReadableAddress(cat, 0xC58)) {
        g_game_string_destroy(&key);
        return false;
    }
    if (has_custom) {
        s.cat_init_random(cat, 0, 3, 0);
        s.cat_load_custom(cat + 0x60, gon);
    }
    g_game_string_destroy(&key);
    void* ent = s.scene_create_entity(scene);
    if (!ent) return false;
    char* hc = static_cast<char*>(s.scene_add_house_cat(scene, ent, cat + 0xC48));
    if (!hc) return false;
    double sx = 0.0, sy = 0.0;
    char* tr = nullptr;
    if (ReadAt(house, 0x90, &sx) && ReadAt(house, 0x98, &sy) &&
        ReadAt(hc, 0x40, &tr) && tr && IsWritableAddress(tr + 0x80, 24)) {
        *reinterpret_cast<double*>(tr + 0x80) = sx + dx_offset;
        *reinterpret_cast<double*>(tr + 0x88) = sy;
        *reinterpret_cast<double*>(tr + 0x90) = 0.0;
    }
    return true;
}

bool MoundCatAwayForNight(const void* cat);
bool MoundRoomBlocksFights(const void* grid);
int MoundEffectiveAge(const void* data,int raw);
bool MoundIsHibernating(const void* data);

struct SoapCat {
    long long id;
    char* cat;
    char* data;
    int room_idx;
    int bond_idx;
    int group;
    int age;
    int gender;
    int body_sex;
    int str_stat;
    int injuries;
    long long mom_id;
    long long loves;
    long long hates;
};

struct SoapRoom {
    void* grid;
    char key[kRoomKeySize];
    char bg[32];
    double x, y;
    int width, height;
    double comfort, stimulation, appeal, mutation, health;
    int cat_indices[64];
    int cat_count;
};

struct SoapWorld {
    SoapRoom rooms[32];
    int room_count;
    SoapCat cats[256];
    int cat_count;
    long long day;
};

bool SoapGatherWorld(void* house, SoapWorld& w) {
    w = {};
    w.day = SoapCurrentDay();
    void* const* room_items = nullptr;
    int room_n = 0;
    if (!HouseRoomComponents(house, kRoomGridComponent, &room_items, &room_n)) return false;
    for (int i = 0; i < room_n && w.room_count < 32; ++i) {
        char* grid = static_cast<char*>(room_items[i]);
        char* tr = nullptr;
        unsigned char dying = 1;
        SoapRoom r = {};
        if (!grid || !ReadAt(grid, kComponentDying, &dying) || dying ||
            !StdStringReadValue(grid + kRoomIdOffset, r.key, sizeof(r.key)) || !r.key[0] ||
            IsYardRoomKey(r.key) ||
            !ReadAt(grid, 0x38, &tr) || !tr ||
            !ReadAt(tr, 0x80, &r.x) || !ReadAt(tr, 0x88, &r.y) ||
            !ReadAt(grid, kRoomGridWidthOffset, &r.width) || !ReadAt(grid, kRoomGridHeightOffset, &r.height)) {
            continue;
        }
        r.grid = grid;
        SoapRoomBg(grid, r.key, r.bg, sizeof(r.bg));
        r.comfort = SoapRoomStat(grid, "Comfort");
        r.stimulation = SoapRoomStat(grid, "Stimulation");
        r.appeal = SoapRoomStat(grid, "Appeal");
        r.mutation = SoapRoomStat(grid, "Evolution");
        if (r.mutation == 0.0) r.mutation = SoapRoomStat(grid, "Mutation");
        r.health = SoapRoomStat(grid, "Health");
        w.rooms[w.room_count++] = r;
    }
    if (w.room_count == 0) return false;

    void* const* cat_items = nullptr;
    int cat_n = 0;
    if (!HouseRoomComponents(house, kHouseCatComponentType, &cat_items, &cat_n)) return false;
    for (int i = 0; i < cat_n && w.cat_count < 256; ++i) {
        char* cat = static_cast<char*>(cat_items[i]);
        long long id = 0;
        void* grid = nullptr;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] != 0 ||
            !cat[kHouseCatHomeOffset] || !ReadAt(cat, kHouseCatIdOffset, &id) || id <= 0 ||
            !ReadAt(cat, kHouseCatHolderOffset, &grid) || !grid) {
            continue;
        }
        char* data = SoapCatData(id);
        if (!data || data[kCatDataDeadOffset] || MoundCatAwayForNight(data)) continue;
        int ri = -1;
        for (int r = 0; r < w.room_count; ++r) {
            if (w.rooms[r].grid == grid) { ri = r; break; }
        }
        if (ri < 0 || w.rooms[ri].cat_count >= 64) continue;
        SoapCat c = {};
        c.id = id;
        c.cat = cat;
        c.data = data;
        c.room_idx = ri;
        c.bond_idx = BondsReady() ? BondIndex(id) : -1;
        c.group = c.bond_idx >= 0 ? g_bonds.cats[c.bond_idx].group : 1;
        c.mom_id = c.bond_idx >= 0 ? g_bonds.cats[c.bond_idx].mom : 0;
        c.age = 10;
        long long born = -1;
        if (w.day >= 0 && ReadAt(data, kBondBirthDayOffset, &born) && born >= 0 && w.day >= born) {
            c.age = MoundEffectiveAge(data,static_cast<int>(w.day - born));
        }
        ReadAt(data, kBondBodySexOffset, &c.body_sex);
        ReadAt(data, kBondGenderOffset, &c.gender);
        ReadAt(data, kCatDataBaseStatsOffset, &c.str_stat);
        c.injuries = SoapCountInjuries(data);
        c.loves = -1;
        c.hates = -1;
        ReadAt(data, kBondLovesOffset, &c.loves);
        ReadAt(data, kBondHatesOffset, &c.hates);
        const int idx = w.cat_count++;
        w.cats[idx] = c;
        w.rooms[ri].cat_indices[w.rooms[ri].cat_count++] = idx;
    }
    return w.cat_count > 0;
}

bool SoapMoveCatToOtherRoom(const SoapWorld& w, const SoapCat& c, char* dest_key_out, int cap) {
    dest_key_out[0] = 0;
    if (w.room_count < 2 || MoundRoomLocksHouseCat(c.cat)) return false;
    int best = -1;
    int best_occ = 9999;
    for (int r = 0; r < w.room_count; ++r) {
        if (r == c.room_idx) continue;
        if (w.rooms[r].cat_count < best_occ) {
            best_occ = w.rooms[r].cat_count;
            best = r;
        }
    }
    if (best < 0) return false;
    const SoapRoom& from = w.rooms[c.room_idx];
    const SoapRoom& to = w.rooms[best];
    bool moved = false;
    if (g_house_rooms.ready && g_house_rooms.add) {
        HouseRoom hr_from = {};
        hr_from.grid = from.grid; hr_from.x = from.x; hr_from.y = from.y; hr_from.width = from.width; hr_from.height = from.height;
        lstrcpynA(hr_from.key, from.key, sizeof(hr_from.key));
        HouseRoom hr_to = {};
        hr_to.grid = to.grid; hr_to.x = to.x; hr_to.y = to.y; hr_to.width = to.width; hr_to.height = to.height;
        lstrcpynA(hr_to.key, to.key, sizeof(hr_to.key));
        moved = RoomTransfer(c.cat, hr_from, hr_to, c.id, true);
        if (moved) RoomAssign(c.id, to.key);
    } else if (g_house_soap.room_add_cat) {
        char* tr = nullptr;
        if (ReadAt(c.cat, 0x40, &tr) && tr && IsWritableAddress(tr, 0xC9)) {
            auto* pos = reinterpret_cast<double*>(tr + 0x80);
            const double ox = pos[0], oy = pos[1];
            pos[0] = to.x + to.width * 0.5;
            pos[1] = to.y + 1.1;
            g_house_soap.room_add_cat(to.grid, c.cat);
            void* actual = nullptr;
            if (ReadAt(c.cat, kHouseCatHolderOffset, &actual) && actual == to.grid) {
                tr[0xC8] = 1;
                moved = true;
            } else {
                pos[0] = ox;
                pos[1] = oy;
            }
        }
    }
    if (moved) lstrcpynA(dest_key_out, to.key, cap);
    return moved;
}

float SoapPairBond(const SoapCat& a, const SoapCat& b) {
    if (BondsReady() && a.bond_idx >= 0 && b.bond_idx >= 0 &&
        g_bonds.bond[a.bond_idx][b.bond_idx] != kNoBond) {
        return g_bonds.bond[a.bond_idx][b.bond_idx];
    }
    if (a.loves == b.id || b.loves == a.id) return 60.0f;
    if (a.hates == b.id || b.hates == a.id) return -60.0f;
    return 0.0f;
}

const char* SoapGiveScavengeItem(char tier) {
    if (!g_house_class.scavenge_loaded) HouseClassLoadScavengerItems();
    const char* item = HouseClassScavengerPick(tier);
    if (!item || !HouseClassGiveItem(item)) return nullptr;
    return item;
}

struct SoapProposal {
    int kind;
    int chance_pct;
    int room_idx;
    int cats[11];
    int cat_count;
};

int SoapFillSlots(const SoapWorld& w, std::uint64_t* ids, int have, int want) {
    if (have <= 0) return 0;
    if (want > 11) want = 11;
    int n = have < 11 ? have : 11;
    for (int c = 0; c < w.cat_count && n < want; ++c) {
        const std::uint64_t cid = static_cast<std::uint64_t>(w.cats[c].id);
        bool dup = false;
        for (int j = 0; j < n; ++j) if (ids[j] == cid) { dup = true; break; }
        if (!dup) ids[n++] = cid;
    }
    while (n < want) {
        ids[n] = ids[n % have];
        ++n;
    }
    return n;
}

struct SoapProposal;
bool MoundSoapProposalBlocked(const SoapWorld& w, const SoapProposal& p);
bool MoundBreedingSoapBlocked(const SoapWorld&,const SoapProposal&);
bool SoapExecuteProposal(void* report, const SoapWorld& w, const SoapProposal& p) {
    if (p.room_idx < 0 || p.room_idx >= w.room_count || p.cat_count <= 0) return false;
    for(int i=0;i<p.cat_count && i<11;++i){
        if(p.cats[i]<0 || p.cats[i]>=w.cat_count || MoundIsHibernating(w.cats[p.cats[i]].data))return false;
    }
    const SoapRoom& room = w.rooms[p.room_idx];
    if (MoundSoapProposalBlocked(w, p) || MoundBreedingSoapBlocked(w,p)) return false;
    std::uint64_t ids[11] = {};
    wchar_t names[4][64] = {};
    for (int i = 0; i < p.cat_count && i < 11; ++i) {
        ids[i] = static_cast<std::uint64_t>(w.cats[p.cats[i]].id);
        if (i < 4) SoapCatWideName(w.cats[p.cats[i]].id, names[i], 64);
    }
    wchar_t extra[128] = {};
    wchar_t before[kCatTalkTextCapacity] = {};
    wchar_t after[kCatTalkTextCapacity] = {};

    switch (p.kind) {
    case kSoapLearn: {
        const SoapCat& learner = w.cats[p.cats[0]];
        bool has_mentor = p.cat_count >= 2;
        char learned[64] = {};
        if (has_mentor) {
            const SoapCat& mentor = w.cats[p.cats[1]];
            for (int k = 0; k < kInheritedSlots && !learned[0]; ++k) {
                char cand[64] = {};
                if (StdStringReadValue(mentor.data + kAbilityArrayOffset + k * kAbilityArrayStride, cand, sizeof(cand)) &&
                    cand[0] && !TextEquals(cand, "None") && SoapTeachAbility(learner.data, cand)) {
                    lstrcpynA(learned, cand, sizeof(learned));
                }
            }
            for (int k = 0; k < 2 && !learned[0]; ++k) {
                char cand[64] = {};
                if (StdStringReadValue(mentor.data + kPassiveArrayOffset + k * kPassiveArrayStride, cand, sizeof(cand)) &&
                    cand[0] && !TextEquals(cand, "None") && SoapTeachPassive(learner.data, cand, 0, 2)) {
                    lstrcpynA(learned, cand, sizeof(learned));
                }
            }
        }
        if (!learned[0]) {
            has_mentor = false;
            constexpr int n_ab = sizeof(kSoapLearnAbilities) / sizeof(kSoapLearnAbilities[0]);
            constexpr int n_pa = sizeof(kSoapLearnPassives) / sizeof(kSoapLearnPassives[0]);
            const bool try_pa_first = (SoapRoll(2) == 0);
            if (try_pa_first) {
                const int st = static_cast<int>(SoapRoll(n_pa));
                for (int k = 0; k < n_pa && !learned[0]; ++k) {
                    const char* id = kSoapLearnPassives[(st + k) % n_pa];
                    if (SoapTeachPassive(learner.data, id, 0, 2)) lstrcpynA(learned, id, sizeof(learned));
                }
            }
            if (!learned[0]) {
                const int st = static_cast<int>(SoapRoll(n_ab));
                for (int k = 0; k < n_ab && !learned[0]; ++k) {
                    const char* id = kSoapLearnAbilities[(st + k) % n_ab];
                    if (SoapTeachAbility(learner.data, id)) lstrcpynA(learned, id, sizeof(learned));
                }
            }
            if (!learned[0] && !try_pa_first) {
                const int st = static_cast<int>(SoapRoll(n_pa));
                for (int k = 0; k < n_pa && !learned[0]; ++k) {
                    const char* id = kSoapLearnPassives[(st + k) % n_pa];
                    if (SoapTeachPassive(learner.data, id, 0, 2)) lstrcpynA(learned, id, sizeof(learned));
                }
            }
        }
        if (!learned[0]) return false;
        SoapAsciiToWide(learned, extra, 128);
        SoapFormatCaption(has_mentor ? "HOUSE_SOAP_LEARN_MENTOR" : "HOUSE_SOAP_LEARN_SOLO",
                          has_mentor ? L"{cat1} spent a stimulating night learning tricks from {cat2}!"
                                     : L"{cat1} stayed up all night having a wild epiphany!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_LEARN_RES", L"{cat1} learned {extra}!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "learn", room.bg, before, after, ids, 1);
    }

    case kSoapCatCult: {
        long long cids[5] = {};
        for (int i = 0; i < p.cat_count && i < 5; ++i) cids[i] = w.cats[p.cats[i]].id;
        SoapSyncGroup(cids, p.cat_count < 5 ? p.cat_count : 5, 32.0f, false);
        const SoapCat& priest = w.cats[p.cats[0]];
        if (SoapTryMutate(priest.data)) {
            lstrcpynW(extra, L"a spooky mutation", 128);
        } else {
            constexpr int n_dis = sizeof(kSoapCultDisorders) / sizeof(kSoapCultDisorders[0]);
            const char* dis = kSoapCultDisorders[SoapRoll(n_dis)];
            if (SoapTeachPassive(priest.data, dis, 2, 4)) {
                SoapAsciiToWide(dis, extra, 128);
            } else {
                lstrcpynW(extra, L"unbreakable cult devotion", 128);
            }
        }
        SoapFormatCaption("HOUSE_SOAP_CAT_CULT", L"{cat1} led a midnight ritual in the dark...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_CAT_CULT_RES", L"A secret Cat Cult has formed! {cat1} was blessed ({extra})!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATcatCult", room.bg, before, after, ids, SoapFillSlots(w, ids, p.cat_count, 5));
    }

    case kSoapPolyGala: {
        long long cids[5] = {};
        for (int i = 0; i < p.cat_count && i < 5; ++i) cids[i] = w.cats[p.cats[i]].id;
        SoapSyncGroup(cids, p.cat_count < 5 ? p.cat_count : 5, 30.0f, true);
        if (p.cat_count >= 2) {
            SoapSetLoves(w.cats[p.cats[0]].data, w.cats[p.cats[1]].id, 0.9);
            SoapSetLoves(w.cats[p.cats[1]].data, w.cats[p.cats[0]].id, 0.9);
        }
        SoapFormatCaption("HOUSE_SOAP_POLY_GALA", L"{cat1} threw a lavish gala for the whole room...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_POLY_GALA_RES", L"Hearts tangled into a jealousy free Polycule!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATpolyGala", room.bg, before, after, ids, SoapFillSlots(w, ids, p.cat_count, 5));
    }

    case kSoapCaughtCheat: {
        const SoapCat& a = w.cats[p.cats[0]];
        const SoapCat& b = w.cats[p.cats[1]];
        const SoapCat& c = w.cats[p.cats[2]];
        if (BondsReady()) {
            BondAdd(c.bond_idx, a.bond_idx, -50.0f);
            BondAdd(c.bond_idx, b.bond_idx, -40.0f);
            BondAdd(a.bond_idx, b.bond_idx, 15.0f);
        }
        SoapSetLoves(c.data, -1, 0.0);
        SoapSetHates(c.data, a.id, 0.9);
        SoapSetLoves(a.data, b.id, 0.7);
        SoapFormatCaption("HOUSE_SOAP_CAUGHT_CHEAT", L"{cat3} walked in on {cat1} and {cat2} smooching!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_CAUGHT_CHEAT_RES", L"SCANDAL! {cat3} broke things off with {cat1} in a jealous rage!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATcaughtCheat", room.bg, before, after, ids, 3);
    }

    case kSoapCheatPoly: {
        long long cids[3] = {w.cats[p.cats[0]].id, w.cats[p.cats[1]].id, w.cats[p.cats[2]].id};
        SoapSyncGroup(cids, 3, 35.0f, true);
        SoapSetLoves(w.cats[p.cats[2]].data, w.cats[p.cats[0]].id, 0.9);
        SoapSetLoves(w.cats[p.cats[0]].data, w.cats[p.cats[1]].id, 0.9);
        SoapFormatCaption("HOUSE_SOAP_CHEAT_POLY", L"{cat3} walked in on {cat1} and {cat2} smooching...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_CHEAT_POLY_RES", L"Plot twist! {cat3} hopped right in and now all three are a happy Polycule!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATcheatPoly", room.bg, before, after, ids, 3);
    }

    case kSoapCliqueExile: {
        const SoapCat& exiled = w.cats[p.cats[3]];
        char dest[kRoomKeySize] = {};
        if (!SoapMoveCatToOtherRoom(w, exiled, dest, sizeof(dest))) lstrcpynA(dest, "another corner", sizeof(dest));
        if (BondsReady()) {
            for (int k = 0; k < 3; ++k) BondAdd(w.cats[p.cats[k]].bond_idx, exiled.bond_idx, -25.0f);
            if (exiled.bond_idx >= 0) g_bonds.cats[exiled.bond_idx].group = g_bonds.next_group++;
        }
        SoapAsciiToWide(dest, extra, 128);
        SoapFormatCaption("HOUSE_SOAP_CLIQUE_EXILE", L"{cat1}'s clique decided {cat4} doesn't sit with them anymore!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_CLIQUE_EXILE_RES", L"{cat4} packed up and trudged out to {extra} alone.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATcliqueExile", room.bg, before, after, ids, 4);
    }

    case kSoapTurfWar: {
        long long left[3] = {w.cats[p.cats[0]].id, w.cats[p.cats[1]].id, w.cats[p.cats[2]].id};
        long long right[3] = {w.cats[p.cats[3]].id, w.cats[p.cats[4]].id, w.cats[p.cats[5]].id};
        SoapSyncGroup(left, 3, 18.0f, false);
        SoapSyncGroup(right, 3, 15.0f, false);
        if (BondsReady()) {
            for (int a = 0; a < 3; ++a)
                for (int b = 3; b < 6; ++b)
                    BondAdd(w.cats[p.cats[a]].bond_idx, w.cats[p.cats[b]].bond_idx, -25.0f);
        }
        if (room.health >= 4.0) {
            char dest[kRoomKeySize] = {};
            SoapMoveCatToOtherRoom(w, w.cats[p.cats[3]], dest, sizeof(dest));
        } else if (g_house_class.add_injury) {
            GameString inj = {};
            if (InitGameString(&inj, kHouseInjuryNames[SoapRoll(7)])) {
                g_house_class.add_injury(w.cats[p.cats[3]].data, &inj);
            }
        }
        SoapFormatCaption("HOUSE_SOAP_TURF_WAR", L"{cat1}'s crew and {cat4}'s crew collided in a 3v3 Turf War!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_TURF_WAR_RES", L"{cat1}'s clique claimed the room! {cat4} got roughed up in the scrap.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATturfWar", room.bg, before, after, ids, 6);
    }

    case kSoapEnemyLover: {
        const SoapCat& a = w.cats[p.cats[0]];
        const SoapCat& b = w.cats[p.cats[1]];
        if (BondsReady() && a.bond_idx >= 0 && b.bond_idx >= 0) {
            g_bonds.bond[a.bond_idx][b.bond_idx] = 68.0f;
            g_bonds.bond[b.bond_idx][a.bond_idx] = 68.0f;
            g_bonds.cats[b.bond_idx].group = g_bonds.cats[a.bond_idx].group;
        }
        SoapSetHates(a.data, -1, 0.0);
        SoapSetHates(b.data, -1, 0.0);
        SoapSetLoves(a.data, b.id, 0.85);
        SoapSetLoves(b.data, a.id, 0.85);
        SoapFormatCaption("HOUSE_SOAP_ENEMY_LOVER", L"{cat1} and {cat2} got into another heated spat in the cozy room...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_ENEMY_LOVER_RES", L"Sparks flew! {cat1} and {cat2} are now madly in love!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATenemyLover", room.bg, before, after, ids, 2);
    }

    case kSoapRumorMill: {
        const SoapCat& target = w.cats[p.cats[3]];
        for (int k = 0; k < 3; ++k) {
            if (BondsReady()) BondAdd(w.cats[p.cats[k]].bond_idx, target.bond_idx, -30.0f);
            SoapSetHates(w.cats[p.cats[k]].data, target.id, 0.75);
        }
        SoapFormatCaption("HOUSE_SOAP_RUMOR_MILL", L"{cat1} started whispering juicy rumors about {cat4}...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_RUMOR_MILL_RES", L"Now the whole clique is glaring daggers at {cat4}!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATrumorMill", room.bg, before, after, ids, 4);
    }

    case kSoapItemGift: {
        const char* item = SoapGiveScavengeItem(room.appeal >= 18.0 ? 'g' : 'c');
        if (!item) return false;
        SoapAsciiToWide(item, extra, 128);
        SoapFormatCaption("HOUSE_SOAP_ITEM_GIFT", L"{cat1}'s happy clique pooled together a secret stash!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_ITEM_GIFT_RES", L"They left {extra} in the house trash for you!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", room.bg, before, after, ids, 1);
    }

    case kSoapFriendship: {
        long long cids[2] = {w.cats[p.cats[0]].id, w.cats[p.cats[1]].id};
        SoapSyncGroup(cids, 2, 40.0f, false);
        SoapFormatCaption("HOUSE_SOAP_FRIENDSHIP", L"{cat1} and {cat2} stayed up all night bonding!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_FRIENDSHIP_RES", L"{cat1} and {cat2} are now inseparable besties!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "friendship", room.bg, before, after, ids, 2);
    }

    case kSoapGoodbye: {
        char dest[kRoomKeySize] = {};
        if (!SoapMoveCatToOtherRoom(w, w.cats[p.cats[0]], dest, sizeof(dest))) lstrcpynA(dest, "a quieter spot", sizeof(dest));
        SoapAsciiToWide(dest, extra, 128);
        SoapFormatCaption("HOUSE_SOAP_GOODBYE", L"The whole house gathered as {cat1} dramatically marched out!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_GOODBYE_RES", L"{cat1} relocated to {extra} while everyone watched.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "goodbye", room.bg, before, after, ids, SoapFillSlots(w, ids, p.cat_count, 11));
    }

    case kSoapEnraged: {
        const SoapCat& a = w.cats[p.cats[0]];
        if (BondsReady()) {
            for (int k = 0; k < room.cat_count; ++k) {
                const int idx = room.cat_indices[k];
                if (idx != p.cats[0]) BondAdd(a.bond_idx, w.cats[idx].bond_idx, -15.0f);
            }
        }
        SoapFormatCaption("HOUSE_SOAP_ENRAGED", L"{cat1} snapped from the cramped room chaos!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_ENRAGED_RES", L"{cat1} is fuming and tensions across the room boiled over!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "enraged", room.bg, before, after, ids, 1);
    }

    case kSoapDepressed: {
        const SoapCat& a = w.cats[p.cats[0]];
        char dest[kRoomKeySize] = {};
        if (w.room_count >= 2 && SoapRoll(2) == 0) SoapMoveCatToOtherRoom(w, a, dest, sizeof(dest));
        SoapFormatCaption("HOUSE_SOAP_DEPRESSED", L"{cat1} had a rough, lonely night staring at the ceiling...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_DEPRESSED_RES", L"{cat1} is getting cabin fever. Some company would cheer them up!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "depressed", room.bg, before, after, ids, 1);
    }

    case kSoapStyleChange: {
        const SoapCat& a = w.cats[p.cats[0]];
        if (BondsReady()) {
            for (int k = 0; k < room.cat_count; ++k) {
                const int idx = room.cat_indices[k];
                if (idx != p.cats[0]) BondAdd(a.bond_idx, w.cats[idx].bond_idx, 15.0f);
            }
        }
        SoapFormatCaption("HOUSE_SOAP_STYLE", L"{cat1} felt inspired by the fancy room and tried a bold new vibe!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_SOAP_STYLE_RES", L"{cat1} is feeling fabulous and friendlier than ever!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "styleChange", room.bg, before, after, ids, 1);
    }

    case kSoapKittenPile: {
        if (BondsReady()) {
            for (int i = 0; i < p.cat_count; ++i)
                for (int j = i + 1; j < p.cat_count; ++j)
                    BondAdd(w.cats[p.cats[i]].bond_idx, w.cats[p.cats[j]].bond_idx, 24.0f);
        }
        bool healed = false;
        for (int i = 0; i < p.cat_count; ++i) {
            if (w.cats[p.cats[i]].injuries > 0 && SoapHealOneInjury(w.cats[p.cats[i]].data)) {
                SoapCatWideName(w.cats[p.cats[i]].id, extra, 128);
                healed = true;
                break;
            }
        }
        SoapFormatCaption("HOUSE_EXTRA_KITTEN_PILE", L"{cat1} and {cat2} curled up into a big warm kitten pile.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption(healed ? "HOUSE_EXTRA_KITTEN_PILE_HEAL" : "HOUSE_EXTRA_KITTEN_PILE_RES",
                          healed ? L"The cozy nap healed an injury on {extra}!"
                                 : L"Everyone slept soundly and grew closer together.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, p.cat_count >= 2 ? "friendship" : "styleChange", room.bg, before, after, ids, p.cat_count >= 2 ? 2 : 1);
    }

    case kSoapMamaBird: {
        SoapAddFood(2);
        if (BondsReady() && p.cat_count >= 2) {
            for (int i = 1; i < p.cat_count; ++i) {
                BondAdd(w.cats[p.cats[0]].bond_idx, w.cats[p.cats[i]].bond_idx, 28.0f);
            }
        }
        SoapFormatCaption("HOUSE_EXTRA_MAMA_BIRD", L"{cat1} brought a fresh bird over to feed {cat2}!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_MAMA_BIRD_RES", L"The kittens ate well and left 2 extra food in the house.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", room.bg, before, after, ids, 1);
    }

    case kSoapPlayOutside: {
        if (BondsReady()) {
            for (int i = 0; i < p.cat_count; ++i)
                for (int j = i + 1; j < p.cat_count; ++j)
                    BondAdd(w.cats[p.cats[i]].bond_idx, w.cats[p.cats[j]].bond_idx, 18.0f);
        }
        bool found = false;
        const unsigned int r = SoapRoll(100);
        if (r < 35) {
            SoapAddFood(1);
            lstrcpynW(extra, L"1 food", 128);
            found = true;
        } else if (r < 65) {
            const int c = 2 + static_cast<int>(SoapRoll(3));
            SoapAddCoins(c);
            wsprintfW(extra, L"%d coins", c);
            found = true;
        }
        const bool multi = p.cat_count >= 2;
        SoapFormatCaption(multi ? "HOUSE_EXTRA_PLAY_OUTSIDE_MULTI" : "HOUSE_EXTRA_PLAY_OUTSIDE",
                          multi ? L"{cat1} and {cat2} snuck outside to tumble around in the yard."
                                : L"{cat1} snuck outside to play in the yard all night.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption(found ? "HOUSE_EXTRA_PLAY_OUTSIDE_FIND" : "HOUSE_EXTRA_PLAY_OUTSIDE_RES",
                          found ? L"They brought back {extra} from the yard!"
                                : L"They came back tired, muddy, and happy.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, multi ? "friendship" : "styleChange", "outside", before, after, ids,
                                    multi ? 2 : 1);
    }

    case kSoapEscape: {
        const SoapCat& esc = w.cats[p.cats[0]];
        g_escaped_cat.cat_id = esc.id;
        g_escaped_cat.nights_until_return = 1;
        g_escaped_cat.escaped_day = w.day;
        SoapSaveEscaped();
        SoapFormatCaption("HOUSE_EXTRA_ESCAPE", L"{cat1} slipped out through a cracked window into the night!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_ESCAPE_RES", L"{cat1} is missing from the house for the day.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "depressed", "outside", before, after, ids, 1);
    }

    case kSoapEscapeReturn: {
        g_escaped_cat.cat_id = 0;
        g_escaped_cat.nights_until_return = 0;
        SoapSaveEscaped();
        const unsigned int r = SoapRoll(3);
        if (r == 0) {
            if (const char* item = SoapGiveScavengeItem('c')) {
                SoapAsciiToWide(item, extra, 128);
            } else {
                SoapAddFood(2);
                lstrcpynW(extra, L"2 food", 128);
            }
        } else if (r == 1) {
            const int coins = 3 + static_cast<int>(SoapRoll(4));
            SoapAddCoins(coins);
            wsprintfW(extra, L"%d coins", coins);
        } else {
            SoapAddFood(2);
            lstrcpynW(extra, L"2 food", 128);
        }
        SoapFormatCaption("HOUSE_EXTRA_ESCAPE_RETURN", L"{cat1} strolled right back through the door like nothing happened!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_ESCAPE_RETURN_RES", L"{cat1} dropped {extra} on the floor as a souvenir.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", "outside", before, after, ids, 1);
    }

    case kSoapTransition: {
        const SoapCat& a = w.cats[p.cats[0]];
        if (!IsWritableAddress(a.data + kBondGenderOffset, sizeof(int))) return false;
        int cur = a.gender;
        if (cur < 0 || cur > 2) cur = 0;
        const int next = (cur + 1 + static_cast<int>(SoapRoll(2))) % 3;
        *reinterpret_cast<int*>(a.data + kBondGenderOffset) = next;
        const wchar_t* gword = next == 0 ? L"male" : (next == 1 ? L"female" : L"ditto");
        lstrcpynW(extra, gword, 128);
        const bool cured = SoapCureSpecificDisorder(a.data, "Depression");
        if (BondsReady()) {
            for (int k = 0; k < room.cat_count; ++k) {
                const int idx = room.cat_indices[k];
                if (idx != p.cats[0]) BondAdd(a.bond_idx, w.cats[idx].bond_idx, 12.0f);
            }
        }
        SoapFormatCaption("HOUSE_EXTRA_TRANSITION", L"{cat1} spent a quiet night thinking about who they really are...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption(cured ? "HOUSE_EXTRA_TRANSITION_CURE" : "HOUSE_EXTRA_TRANSITION_RES",
                          cured ? L"{cat1} is now {extra} and shook off their Depression!"
                                : L"{cat1} is feeling much happier as {extra}!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "styleChange", room.bg, before, after, ids, 1);
    }

    case kSoapZoomies: {
        const SoapCat& a = w.cats[p.cats[0]];
        char dest[kRoomKeySize] = {};
        if (!SoapMoveCatToOtherRoom(w, a, dest, sizeof(dest))) lstrcpynA(dest, "the hallway", sizeof(dest));
        if (BondsReady()) {
            for (int k = 0; k < room.cat_count; ++k) {
                const int idx = room.cat_indices[k];
                if (idx != p.cats[0]) BondAdd(a.bond_idx, w.cats[idx].bond_idx, -5.0f);
            }
        }
        SoapAsciiToWide(dest, extra, 128);
        SoapFormatCaption("HOUSE_EXTRA_ZOOMIES", L"{cat1} got sudden 3 AM zoomies and bounced off every wall!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_ZOOMIES_RES", L"{cat1} bolted all the way into {extra} before crashing.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "enraged", room.bg, before, after, ids, 1);
    }

    case kSoapPantryRaid: {
        const int ate = 1 + static_cast<int>(SoapRoll(2));
        SoapAddFood(-ate);
        wsprintfW(extra, L"%d", ate);
        if (BondsReady() && p.cat_count >= 2) {
            BondAdd(w.cats[p.cats[0]].bond_idx, w.cats[p.cats[1]].bond_idx, 20.0f);
        }
        bool healed = false;
        for (int i = 0; i < p.cat_count && !healed; ++i) {
            if (w.cats[p.cats[i]].injuries > 0) healed = SoapHealOneInjury(w.cats[p.cats[i]].data);
        }
        SoapFormatCaption("HOUSE_EXTRA_PANTRY_RAID", L"{cat1} and {cat2} broke into the pantry in the dark!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption(healed ? "HOUSE_EXTRA_PANTRY_RAID_HEAL" : "HOUSE_EXTRA_PANTRY_RAID_RES",
                          healed ? L"They ate {extra} food and slept off an injury on a full belly."
                                 : L"They ate {extra} food and became partners in crime.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", room.bg, before, after, ids, 1);
    }

    case kSoapSharedGroom: {
        const SoapCat& healer = w.cats[p.cats[0]];
        const SoapCat& hurt = w.cats[p.cats[1]];
        SoapHealOneInjury(hurt.data);
        if (BondsReady()) BondAdd(healer.bond_idx, hurt.bond_idx, 22.0f);
        SoapFormatCaption("HOUSE_EXTRA_SHARED_GROOM", L"{cat1} spent the whole night gently grooming {cat2}.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_SHARED_GROOM_RES", L"{cat2} healed an injury and felt much better!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "friendship", room.bg, before, after, ids, 2);
    }

    case kSoapWarmSpotHog: {
        const SoapCat& a = w.cats[p.cats[0]];
        const SoapCat& b = w.cats[p.cats[1]];
        const bool cuddle = (SoapRoll(100) < 55) || w.room_count < 2;
        if (cuddle) {
            if (BondsReady()) BondAdd(a.bond_idx, b.bond_idx, 16.0f);
        } else {
            char dest[kRoomKeySize] = {};
            if (!SoapMoveCatToOtherRoom(w, b, dest, sizeof(dest))) lstrcpynA(dest, "another room", sizeof(dest));
            SoapAsciiToWide(dest, extra, 128);
            if (BondsReady()) BondAdd(a.bond_idx, b.bond_idx, -8.0f);
        }
        SoapFormatCaption("HOUSE_EXTRA_WARM_SPOT", L"{cat1} stole the warmest cushion right out from under {cat2}.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption(cuddle ? "HOUSE_EXTRA_WARM_SPOT_CUDDLE" : "HOUSE_EXTRA_WARM_SPOT_MOVE",
                          cuddle ? L"They gave up arguing and ended up cuddling together anyway."
                                 : L"{cat2} huffed off to sleep in {extra} instead.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, cuddle ? "friendship" : "depressed", room.bg, before, after, ids,
                                    cuddle ? 2 : 1);
    }

    case kSoapElderStory: {
        long long cids[3] = {};
        for (int i = 0; i < p.cat_count && i < 3; ++i) cids[i] = w.cats[p.cats[i]].id;
        SoapSyncGroup(cids, p.cat_count < 3 ? p.cat_count : 3, 24.0f, false);
        SoapFormatCaption("HOUSE_EXTRA_ELDER_STORY", L"Old {cat1} sat up tall telling long stories to {cat2}.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_ELDER_STORY_RES", L"The younger cats listened closely and grew fond of {cat1}.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "learn", room.bg, before, after, ids, 1);
    }

    case kSoapCouchCoins: {
        const int coins = 3 + static_cast<int>(SoapRoll(6));
        SoapAddCoins(coins);
        wsprintfW(extra, L"%d", coins);
        SoapFormatCaption("HOUSE_EXTRA_COUCH_COINS", L"{cat1} clawed furiously under the sofa cushions all night.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_COUCH_COINS_RES", L"Shiny coins rolled out everywhere! You got {extra} coins.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", room.bg, before, after, ids, 1);
    }

    case kSoapDeadMouse: {
        const int food = 1 + static_cast<int>(SoapRoll(2));
        SoapAddFood(food);
        wsprintfW(extra, L"%d", food);
        const bool pair = p.cat_count >= 2;
        if (pair && BondsReady()) BondAdd(w.cats[p.cats[0]].bond_idx, w.cats[p.cats[1]].bond_idx, 18.0f);
        SoapFormatCaption(pair ? "HOUSE_EXTRA_DEAD_MOUSE" : "HOUSE_EXTRA_DEAD_MOUSE_SOLO",
                          pair ? L"{cat1} proudly dragged a dead mouse over to {cat2}!"
                               : L"{cat1} proudly dropped a dead mouse right in the middle of the floor!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_DEAD_MOUSE_RES", L"Gross, but useful. You got {extra} food!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", room.bg, before, after, ids, 1);
    }

    case kSoapSmallBox: {
        if (BondsReady()) {
            for (int i = 0; i < p.cat_count; ++i)
                for (int j = i + 1; j < p.cat_count; ++j)
                    BondAdd(w.cats[p.cats[i]].bond_idx, w.cats[p.cats[j]].bond_idx, 18.0f);
        }
        SoapFormatCaption("HOUSE_EXTRA_SMALL_BOX", L"{cat1} and {cat2} tried cramming into one tiny cardboard box.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_SMALL_BOX_RES", L"Somehow they both fit and slept nose to tail.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, p.cat_count >= 2 ? "friendship" : "styleChange", room.bg, before, after, ids, p.cat_count >= 2 ? 2 : 1);
    }

    case kSoapBugHunt: {
        SoapAddFood(1);
        if (BondsReady()) {
            for (int i = 0; i < p.cat_count; ++i)
                for (int j = i + 1; j < p.cat_count; ++j)
                    BondAdd(w.cats[p.cats[i]].bond_idx, w.cats[p.cats[j]].bond_idx, 14.0f);
        }
        SoapFormatCaption("HOUSE_EXTRA_BUG_HUNT", L"{cat1} and {cat2} chased a huge moth around the ceiling all night!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_BUG_HUNT_RES", L"They finally caught it! You got 1 extra food.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, p.cat_count >= 2 ? "friendship" : "styleChange", room.bg, before, after, ids, p.cat_count >= 2 ? 2 : 1);
    }

    case kSoapTrashDiver: {
        const char* item = SoapGiveScavengeItem('c');
        if (!item) {
            SoapAddCoins(3);
            lstrcpynW(extra, L"3 shiny coins", 128);
        } else {
            SoapAsciiToWide(item, extra, 128);
        }
        SoapFormatCaption("HOUSE_EXTRA_TRASH_DIVER", L"{cat1} dived headfirst into a pile of household junk!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_TRASH_DIVER_RES", L"{cat1} popped back out holding {extra}!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", room.bg, before, after, ids, 1);
    }

    case kSoapWindowWatch: {
        if (BondsReady() && p.cat_count >= 2) {
            BondAdd(w.cats[p.cats[0]].bond_idx, w.cats[p.cats[1]].bond_idx, 22.0f);
        }
        SoapFormatCaption("HOUSE_EXTRA_WINDOW_WATCH", L"{cat1} and {cat2} sat quietly by the window watching shadows outside.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_WINDOW_WATCH_RES", L"The quiet night helped cool things down between them.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, p.cat_count >= 2 ? "friendship" : "styleChange", "outside", before, after, ids, p.cat_count >= 2 ? 2 : 1);
    }

    case kSoapMidnightChorus: {
        if (BondsReady()) {
            for (int i = 0; i < p.cat_count; ++i)
                for (int j = i + 1; j < p.cat_count; ++j)
                    BondAdd(w.cats[p.cats[i]].bond_idx, w.cats[p.cats[j]].bond_idx, 18.0f);
            for (int k = 0; k < room.cat_count; ++k) {
                const int idx = room.cat_indices[k];
                bool singer = false;
                for (int i = 0; i < p.cat_count; ++i) if (p.cats[i] == idx) singer = true;
                if (!singer) BondAdd(w.cats[p.cats[0]].bond_idx, w.cats[idx].bond_idx, -6.0f);
            }
        }
        SoapFormatCaption("HOUSE_EXTRA_CHORUS", L"{cat1} started howling at 2 AM and the whole room joined in!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_CHORUS_RES", L"The singers bonded over their awful concert.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "enraged", room.bg, before, after, ids, 1);
    }

    case kSoapHairball: {
        if (SoapRoll(100) < 40) {
            if (const char* item = SoapGiveScavengeItem('c')) {
                SoapAsciiToWide(item, extra, 128);
            }
        }
        if (!extra[0]) {
            const int coins = 2 + static_cast<int>(SoapRoll(4));
            SoapAddCoins(coins);
            wsprintfW(extra, L"%d coins", coins);
        }
        SoapFormatCaption("HOUSE_EXTRA_HAIRBALL", L"{cat1} spent ten minutes dramatically hacking up a giant hairball.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_HAIRBALL_RES", L"Something shiny rolled out of it! You got {extra}.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "depressed", room.bg, before, after, ids, 1);
    }

    case kSoapMirrorFight: {
        const SoapCat& a = w.cats[p.cats[0]];
        char dest[kRoomKeySize] = {};
        const bool moved = (w.room_count >= 2 && SoapRoll(2) == 0 && SoapMoveCatToOtherRoom(w, a, dest, sizeof(dest)));
        if (moved) {
            SoapAsciiToWide(dest, extra, 128);
        } else if (BondsReady()) {
            for (int k = 0; k < room.cat_count; ++k) {
                const int idx = room.cat_indices[k];
                if (idx != p.cats[0]) BondAdd(a.bond_idx, w.cats[idx].bond_idx, 8.0f);
            }
        }
        SoapFormatCaption("HOUSE_EXTRA_MIRROR_FIGHT", L"{cat1} spotted their own reflection and puffed up ready to fight!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption(moved ? "HOUSE_EXTRA_MIRROR_FIGHT_RES" : "HOUSE_EXTRA_MIRROR_FIGHT_LAUGH",
                          moved ? L"{cat1} spooked themselves straight into {extra}."
                                : L"Everyone watching thought it was hilarious.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "enraged", room.bg, before, after, ids, 1);
    }

    case kSoapStrayWindow: {
        if (SoapRoll(2) == 0) {
            if (const char* item = SoapGiveScavengeItem('c')) {
                SoapAsciiToWide(item, extra, 128);
            }
        }
        if (!extra[0]) {
            SoapAddFood(2);
            lstrcpynW(extra, L"2 food", 128);
        }
        if (BondsReady() && p.cat_count >= 2) {
            BondAdd(w.cats[p.cats[0]].bond_idx, w.cats[p.cats[1]].bond_idx, 12.0f);
        }
        SoapFormatCaption("HOUSE_EXTRA_STRAY_WINDOW", L"A wandering stray peeked through the window at {cat1}.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_STRAY_WINDOW_RES", L"The stray left {extra} on the sill before disappearing.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", "outside", before, after, ids, 1);
    }

    case kSoapManyMeows: {
        g_house_soap.pending_extra_strays = 7;
        SoapFormatCaption("HOUSE_EXTRA_MANY_MEOWS", L"Your cats heard many meows outside in the dark...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_MANY_MEOWS_RES", L"A whole crowd of strays gathered outside the house!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "goodbye", "outside", before, after, ids, SoapFillSlots(w, ids, p.cat_count, 11));
    }

    case kSoapHeIsComing: {
        g_house_soap.pending_rift_kittenball = true;
        SoapFormatCaption("HOUSE_EXTRA_HE_IS_COMING", L"He is coming.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_HE_IS_COMING_RES", L"Something round is waiting outside the house.",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "enraged", "outside", before, after, ids, 1);
    }

    case kSoapBurglar: {
        int best_k = 0;
        for (int i = 1; i < p.cat_count; ++i) {
            if (w.cats[p.cats[i]].str_stat > w.cats[p.cats[best_k]].str_stat) best_k = i;
        }
        const SoapCat& def = w.cats[p.cats[best_k]];
        ids[0] = static_cast<std::uint64_t>(def.id);
        SoapCatWideName(def.id, names[0], 64);
        const bool defended = (def.str_stat >= 6) || (room.cat_count >= 3 && SoapRoll(100) < 65);
        if (defended) {
            const char* item = SoapGiveScavengeItem('g');
            if (!item) item = SoapGiveScavengeItem('c');
            if (item) {
                SoapAsciiToWide(item, extra, 128);
            } else {
                SoapAddCoins(8);
                lstrcpynW(extra, L"8 coins", 128);
            }
        } else {
            int* coins = HouseCoins();
            int* food = SoapHouseFoodPtr();
            if (coins && *coins >= 6 && SoapRoll(2) == 0) {
                const int lost = (*coins >= 10) ? (5 + static_cast<int>(SoapRoll(6))) : *coins;
                SoapAddCoins(-lost);
                wsprintfW(extra, L"%d coins", lost);
            } else if (food && *food > 0) {
                const int lost = (*food >= 3) ? (2 + static_cast<int>(SoapRoll(2))) : *food;
                SoapAddFood(-lost);
                wsprintfW(extra, L"%d food", lost);
            } else {
                lstrcpynW(extra, L"a pair of old socks", 128);
            }
        }
        SoapFormatCaption("HOUSE_EXTRA_BURGLAR", L"A shady stray broke into the house in the middle of the night!",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption(defended ? "HOUSE_EXTRA_BURGLAR_WIN" : "HOUSE_EXTRA_BURGLAR_LOSE",
                          defended ? L"{cat1} chased the burglar out and looted {extra}!"
                                   : L"Nobody stopped them and the burglar stole {extra}!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, defended ? "itemGet" : "enraged", room.bg, before, after, ids, 1);
    }

    case kSoapMutationSurge: {
        int mutated = 0;
        const int cap = p.cat_count < 3 ? p.cat_count : 3;
        for (int i = 0; i < cap; ++i) {
            if (SoapTryMutate(w.cats[p.cats[i]].data)) ++mutated;
        }
        if (mutated <= 0) return false;
        wsprintfW(extra, L"%d", mutated);
        SoapFormatCaption("HOUSE_EXTRA_MUTATION_SURGE", L"Something strange hummed under the floorboards all night...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_MUTATION_SURGE_RES", L"{extra} cats in the room woke up newly mutated!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "REATcatCult", room.bg, before, after, ids, SoapFillSlots(w, ids, p.cat_count, 5));
    }

    case kSoapPurrClinic: {
        int healed_total = 0;
        for (int k = 0; k < room.cat_count; ++k) {
            healed_total += SoapHealAllInjuries(w.cats[room.cat_indices[k]].data);
        }
        if (healed_total <= 0) return false;
        SoapFormatCaption("HOUSE_EXTRA_PURR_CLINIC", L"{cat1} and the room purred in harmony around the wounded all night.",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_PURR_CLINIC_RES", L"Every injury in the room healed before morning!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, p.cat_count >= 2 ? "friendship" : "styleChange", room.bg, before, after, ids, p.cat_count >= 2 ? 2 : 1);
    }

    case kSoapAlleySmuggler: {
        int* coins = HouseCoins();
        if (!coins || *coins < 15) return false;
        const char* item = SoapGiveScavengeItem('g');
        if (!item) item = SoapGiveScavengeItem('c');
        if (!item) return false;
        SoapAddCoins(-15);
        SoapAsciiToWide(item, extra, 128);
        SoapFormatCaption("HOUSE_EXTRA_ALLEY_SMUGGLER", L"{cat1} snuck out to the alley carrying 15 of your coins...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_ALLEY_SMUGGLER_RES", L"{cat1} came back with {extra} stashed in your trash!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "itemGet", "outside", before, after, ids, 1);
    }

    case kSoapMindSwap: {
        if (p.cat_count < 2 || !g_string_assign) return false;
        char* da = w.cats[p.cats[0]].data;
        char* db = w.cats[p.cats[1]].data;
        int slot_a = -1, slot_b = -1;
        char ab_a[64] = {}, ab_b[64] = {};
        for (int sa = 0; sa < kInheritedSlots && slot_a < 0; ++sa) {
            char ca[64] = {};
            if (!StdStringReadValue(da + kAbilityArrayOffset + sa * kAbilityArrayStride, ca, sizeof(ca)) ||
                !ca[0] || TextEquals(ca, "None")) {
                continue;
            }
            for (int sb = 0; sb < kInheritedSlots; ++sb) {
                char cb[64] = {};
                if (!StdStringReadValue(db + kAbilityArrayOffset + sb * kAbilityArrayStride, cb, sizeof(cb)) ||
                    !cb[0] || TextEquals(cb, "None") || TextEquals(ca, cb)) {
                    continue;
                }
                if (!SoapCatHasAbility(da, cb) && !SoapCatHasAbility(db, ca)) {
                    slot_a = sa;
                    slot_b = sb;
                    lstrcpynA(ab_a, ca, sizeof(ab_a));
                    lstrcpynA(ab_b, cb, sizeof(ab_b));
                    break;
                }
            }
        }
        if (slot_a < 0 || slot_b < 0) return false;
        g_string_assign(da + kAbilityArrayOffset + slot_a * kAbilityArrayStride, ab_b, StringLength(ab_b));
        g_string_assign(db + kAbilityArrayOffset + slot_b * kAbilityArrayStride, ab_a, StringLength(ab_a));
        char both[128] = {};
        wsprintfA(both, "%s and %s", ab_a, ab_b);
        SoapAsciiToWide(both, extra, 128);
        SoapFormatCaption("HOUSE_EXTRA_MIND_SWAP", L"{cat1} and {cat2} had the exact same weird dream at once...",
                          names[0], names[1], names[2], names[3], extra, before, kCatTalkTextCapacity);
        SoapFormatCaption("HOUSE_EXTRA_MIND_SWAP_RES", L"They woke up having swapped {extra}!",
                          names[0], names[1], names[2], names[3], extra, after, kCatTalkTextCapacity);
        return SoapPushInterstitial(report, "learn", room.bg, before, after, ids, 1);
    }
    }
    return false;
}

bool SoapBuildForced(const SoapWorld& w, int kind, SoapProposal& out) {
    out = {};
    out.kind = kind;
    int need = 1;
    if (kind == kSoapEnemyLover || kind == kSoapFriendship || kind == kSoapKittenPile || kind == kSoapMamaBird ||
        kind == kSoapPantryRaid || kind == kSoapSharedGroom || kind == kSoapWarmSpotHog || kind == kSoapElderStory ||
        kind == kSoapSmallBox || kind == kSoapBugHunt || kind == kSoapWindowWatch || kind == kSoapMindSwap) {
        need = 2;
    } else if (kind == kSoapCaughtCheat || kind == kSoapCheatPoly || kind == kSoapCatCult || kind == kSoapPolyGala ||
               kind == kSoapMidnightChorus || kind == kSoapMutationSurge) {
        need = 3;
    } else if (kind == kSoapCliqueExile || kind == kSoapRumorMill) {
        need = 4;
    } else if (kind == kSoapTurfWar) {
        need = 6;
    } else if (kind == kSoapGoodbye || kind == kSoapManyMeows) {
        need = 2;
    }

    int best_r = -1;
    for (int r = 0; r < w.room_count; ++r) {
        if (best_r < 0 || w.rooms[r].cat_count > w.rooms[best_r].cat_count) best_r = r;
    }
    if (best_r < 0) return false;
    out.room_idx = best_r;
    const SoapRoom& room = w.rooms[best_r];
    int cap = (kind == kSoapGoodbye || kind == kSoapManyMeows) ? 11
            : (kind == kSoapTurfWar ? 6
            : ((kind == kSoapCatCult || kind == kSoapPolyGala) ? 5 : need));
    for (int k = 0; k < room.cat_count && out.cat_count < cap; ++k) {
        out.cats[out.cat_count++] = room.cat_indices[k];
    }
    for (int c = 0; c < w.cat_count && out.cat_count < cap; ++c) {
        bool dup = false;
        for (int j = 0; j < out.cat_count; ++j) if (out.cats[j] == c) dup = true;
        if (!dup) out.cats[out.cat_count++] = c;
    }
    return out.cat_count >= need || (kind == kSoapManyMeows && out.cat_count >= 1);
}

void SoapGatherProposals(const SoapWorld& w, SoapProposal (&by_kind)[kSoapKindCount], bool (&has_kind)[kSoapKindCount]) {
    const bool protected_house = BondGracePeriod();
    auto offer = [&](const SoapProposal& p) {
        if (protected_house) {
            switch (p.kind) {
            case kSoapCatCult: case kSoapPolyGala: case kSoapCaughtCheat: case kSoapCheatPoly:
            case kSoapCliqueExile: case kSoapTurfWar: case kSoapEnemyLover: case kSoapRumorMill:
            case kSoapGoodbye: case kSoapEnraged: case kSoapDepressed: case kSoapEscape:
            case kSoapWarmSpotHog: case kSoapSharedGroom: return;
            }
        }
        if (p.kind < 0 || p.kind >= kSoapKindCount || p.chance_pct <= 0 || p.cat_count <= 0) return;
        if (!has_kind[p.kind] || SoapRoll(2) == 0) {
            by_kind[p.kind] = p;
            has_kind[p.kind] = true;
        }
    };

    const int* food_ptr = SoapHouseFoodPtr();
    const int house_food = food_ptr ? *food_ptr : 0;
    const int* coins_ptr = HouseCoins();
    const int house_coins = coins_ptr ? *coins_ptr : 0;

    for (int r = 0; r < w.room_count; ++r) {
        const SoapRoom& rm = w.rooms[r];
        if (rm.cat_count <= 0) continue;
        if (rm.stimulation >= 10.0) {
            for (int k = 0; k < rm.cat_count; ++k) {
                const int ci = rm.cat_indices[k];
                if (SoapFirstOpenAbilitySlot(w.cats[ci].data) >= 0 ||
                    SoapFirstOpenPassiveSlot(w.cats[ci].data, 0, 2) >= 0) {
                    SoapProposal p = {};
                    p.kind = kSoapLearn; p.room_idx = r; p.chance_pct = 9;
                    p.cats[p.cat_count++] = ci;
                    int best_m = -1; float best_b = 10.0f;
                    for (int m = 0; m < rm.cat_count; ++m) {
                        if (m == k) continue;
                        const float b = SoapPairBond(w.cats[ci], w.cats[rm.cat_indices[m]]);
                        if (b > best_b) { best_b = b; best_m = rm.cat_indices[m]; }
                    }
                    if (best_m >= 0) p.cats[p.cat_count++] = best_m;
                    offer(p);
                    break;
                }
            }
        }

        const bool spooky_room = rm.mutation >= 3.0 || std::strstr(rm.key, "Attic") || std::strstr(rm.key, "Basement");
        if (spooky_room && rm.cat_count >= 3) {
            SoapProposal p = {};
            p.kind = kSoapCatCult; p.room_idx = r; p.chance_pct = 7;
            for (int k = 0; k < rm.cat_count && p.cat_count < 5; ++k) p.cats[p.cat_count++] = rm.cat_indices[k];
            offer(p);
        }

        if ((rm.appeal >= 8.0 || rm.comfort >= 6.0) && rm.cat_count >= 3) {
            SoapProposal p = {};
            p.kind = kSoapPolyGala; p.room_idx = r; p.chance_pct = 7;
            for (int k = 0; k < rm.cat_count && p.cat_count < 5; ++k) p.cats[p.cat_count++] = rm.cat_indices[k];
            offer(p);
        }

        if (rm.appeal >= 10.0 && rm.cat_count >= 2) {
            SoapProposal p = {};
            p.kind = kSoapItemGift; p.room_idx = r; p.chance_pct = 8;
            p.cats[p.cat_count++] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))];
            offer(p);
        }

        if (rm.appeal >= 8.0 && rm.comfort >= 5.0) {
            SoapProposal p = {};
            p.kind = kSoapStyleChange; p.room_idx = r; p.chance_pct = 7;
            p.cats[p.cat_count++] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))];
            offer(p);
        }

        if (rm.cat_count >= 3) {
            for (int a = 0; a < rm.cat_count; ++a) {
                const int ia = rm.cat_indices[a];
                if (w.cats[ia].loves <= 0) continue;
                int ic = -1, ib = -1;
                for (int k = 0; k < rm.cat_count; ++k) {
                    const int idx = rm.cat_indices[k];
                    if (idx == ia) continue;
                    if (w.cats[idx].id == w.cats[ia].loves) ic = idx;
                    else if (ib < 0) ib = idx;
                }
                if (ic >= 0 && ib >= 0) {
                    const bool poly_twist = rm.comfort >= 5.0 || (SoapRoll(100) < 35);
                    SoapProposal p = {};
                    p.kind = poly_twist ? kSoapCheatPoly : kSoapCaughtCheat;
                    p.room_idx = r; p.chance_pct = 10;
                    p.cats[0] = ia; p.cats[1] = ib; p.cats[2] = ic; p.cat_count = 3;
                    offer(p);
                    break;
                }
            }
        }

        if (rm.comfort >= 3.0 && rm.cat_count >= 2) {
            for (int a = 0; a < rm.cat_count; ++a) {
                bool found = false;
                for (int b = a + 1; b < rm.cat_count && !found; ++b) {
                    const int ia = rm.cat_indices[a], ib = rm.cat_indices[b];
                    if (SoapPairBond(w.cats[ia], w.cats[ib]) <= -20.0f) {
                        SoapProposal p = {};
                        p.kind = kSoapEnemyLover; p.room_idx = r; p.chance_pct = 10;
                        p.cats[0] = ia; p.cats[1] = ib; p.cat_count = 2;
                        offer(p);
                        found = true;
                    }
                }
                if (found) break;
            }
        }

        if (rm.cat_count >= 4) {
            int worst_k = -1; float worst_avg = 999.0f;
            for (int k = 0; k < rm.cat_count; ++k) {
                float sum = 0.0f;
                for (int j = 0; j < rm.cat_count; ++j)
                    if (j != k) sum += SoapPairBond(w.cats[rm.cat_indices[k]], w.cats[rm.cat_indices[j]]);
                const float avg = sum / static_cast<float>(rm.cat_count - 1);
                if (avg < worst_avg) { worst_avg = avg; worst_k = k; }
            }
            if (worst_k >= 0) {
                SoapProposal p = {};
                p.room_idx = r;
                for (int k = 0; k < rm.cat_count && p.cat_count < 3; ++k)
                    if (k != worst_k) p.cats[p.cat_count++] = rm.cat_indices[k];
                p.cats[3] = rm.cat_indices[worst_k]; p.cat_count = 4;
                if (worst_avg <= -12.0f && w.room_count >= 2) {
                    p.kind = kSoapCliqueExile; p.chance_pct = 9; offer(p);
                } else if (rm.stimulation >= 4.0 || rm.cat_count >= 5) {
                    p.kind = kSoapRumorMill; p.chance_pct = 7; offer(p);
                }
            }
        }

        if (rm.cat_count >= 6 && rm.comfort <= 4.0) {
            SoapProposal p = {};
            p.kind = kSoapTurfWar; p.room_idx = r; p.chance_pct = 10;
            for (int k = 0; k < 6; ++k) p.cats[p.cat_count++] = rm.cat_indices[k];
            offer(p);
        }
        if (rm.cat_count >= 5 && w.room_count >= 2) {
            SoapProposal p = {};
            p.kind = kSoapGoodbye; p.room_idx = r; p.chance_pct = 5;
            for (int k = 0; k < rm.cat_count && p.cat_count < 11; ++k) p.cats[p.cat_count++] = rm.cat_indices[k];
            offer(p);
        }
        if (rm.comfort <= -2.0 && rm.cat_count >= 3) {
            SoapProposal p = {};
            p.kind = kSoapEnraged; p.room_idx = r; p.chance_pct = 7;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }
        if (rm.cat_count <= 2 && rm.comfort < 4.0 && rm.appeal < 5.0) {
            SoapProposal p = {};
            p.kind = kSoapDepressed; p.room_idx = r; p.chance_pct = 5;
            p.cats[0] = rm.cat_indices[0]; p.cat_count = 1;
            offer(p);
        }
        if (rm.cat_count >= 2 && rm.comfort >= 0.0) {
            SoapProposal p = {};
            p.kind = kSoapFriendship; p.room_idx = r; p.chance_pct = 6;
            const int a = static_cast<int>(SoapRoll(static_cast<unsigned int>(rm.cat_count)));
            p.cats[0] = rm.cat_indices[a]; p.cats[1] = rm.cat_indices[(a + 1) % rm.cat_count]; p.cat_count = 2;
            offer(p);
        }

        {
            int kits[4] = {}, nk = 0;
            for (int k = 0; k < rm.cat_count && nk < 4; ++k) {
                if (w.cats[rm.cat_indices[k]].age <= 6) kits[nk++] = rm.cat_indices[k];
            }
            if (nk >= 2) {
                SoapProposal p = {};
                p.kind = kSoapKittenPile; p.room_idx = r; p.chance_pct = 14;
                for (int k = 0; k < nk; ++k) p.cats[p.cat_count++] = kits[k];
                offer(p);
            }
        }

        {
            for (int k = 0; k < rm.cat_count; ++k) {
                const int kid = rm.cat_indices[k];
                if (w.cats[kid].age > 6 || w.cats[kid].mom_id <= 0) continue;
                for (int m = 0; m < rm.cat_count; ++m) {
                    if (w.cats[rm.cat_indices[m]].id == w.cats[kid].mom_id) {
                        SoapProposal p = {};
                        p.kind = kSoapMamaBird; p.room_idx = r; p.chance_pct = 15;
                        p.cats[0] = rm.cat_indices[m]; p.cats[1] = kid; p.cat_count = 2;
                        offer(p);
                        break;
                    }
                }
            }
        }

        {
            SoapProposal p = {};
            p.kind = kSoapPlayOutside; p.room_idx = r; p.chance_pct = 7;
            const int st = static_cast<int>(SoapRoll(static_cast<unsigned int>(rm.cat_count)));
            const int want_n = rm.cat_count >= 2 ? (1 + static_cast<int>(SoapRoll(2))) : 1;
            for (int k = 0; k < want_n && k < rm.cat_count; ++k)
                p.cats[p.cat_count++] = rm.cat_indices[(st + k) % rm.cat_count];
            offer(p);
        }

        if (w.cat_count >= 2 && g_escaped_cat.cat_id <= 0) {
            SoapProposal p = {};
            p.kind = kSoapEscape; p.room_idx = r; p.chance_pct = 4;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }

        {
            SoapProposal p = {};
            p.kind = kSoapTransition; p.room_idx = r; p.chance_pct = 5;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }

        if (w.room_count >= 2) {
            SoapProposal p = {};
            p.kind = kSoapZoomies; p.room_idx = r; p.chance_pct = 6;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }

        if (house_food >= 6 && rm.cat_count >= 2) {
            SoapProposal p = {};
            p.kind = kSoapPantryRaid; p.room_idx = r; p.chance_pct = 6;
            const int a = static_cast<int>(SoapRoll(static_cast<unsigned int>(rm.cat_count)));
            p.cats[0] = rm.cat_indices[a]; p.cats[1] = rm.cat_indices[(a + 1) % rm.cat_count]; p.cat_count = 2;
            offer(p);
        }

        if (rm.cat_count >= 2) {
            for (int k = 0; k < rm.cat_count; ++k) {
                const int hurt_i = rm.cat_indices[k];
                if (w.cats[hurt_i].injuries <= 0) continue;
                int helper_i = -1;
                for (int j = 0; j < rm.cat_count; ++j) {
                    if (j == k) continue;
                    if (SoapPairBond(w.cats[rm.cat_indices[j]], w.cats[hurt_i]) >= -5.0f) {
                        helper_i = rm.cat_indices[j]; break;
                    }
                }
                if (helper_i >= 0) {
                    SoapProposal p = {};
                    p.kind = kSoapSharedGroom; p.room_idx = r; p.chance_pct = 11;
                    p.cats[0] = helper_i; p.cats[1] = hurt_i; p.cat_count = 2;
                    offer(p);
                    break;
                }
            }
        }

        if (rm.cat_count >= 2 && rm.comfort >= 2.0) {
            SoapProposal p = {};
            p.kind = kSoapWarmSpotHog; p.room_idx = r; p.chance_pct = 6;
            const int a = static_cast<int>(SoapRoll(static_cast<unsigned int>(rm.cat_count)));
            p.cats[0] = rm.cat_indices[a]; p.cats[1] = rm.cat_indices[(a + 1) % rm.cat_count]; p.cat_count = 2;
            offer(p);
        }

        if (rm.cat_count >= 2) {
            int oldest = rm.cat_indices[0], youngest = rm.cat_indices[0];
            for (int k = 1; k < rm.cat_count; ++k) {
                const int idx = rm.cat_indices[k];
                if (w.cats[idx].age > w.cats[oldest].age) oldest = idx;
                if (w.cats[idx].age < w.cats[youngest].age) youngest = idx;
            }
            if (oldest != youngest && w.cats[oldest].age >= 6 && w.cats[oldest].age >= w.cats[youngest].age + 3) {
                SoapProposal p = {};
                p.kind = kSoapElderStory; p.room_idx = r; p.chance_pct = 8;
                p.cats[0] = oldest; p.cats[1] = youngest; p.cat_count = 2;
                offer(p);
            }
        }

        {
            SoapProposal p = {};
            p.kind = kSoapCouchCoins; p.room_idx = r; p.chance_pct = 6;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }

        {
            SoapProposal p = {};
            p.kind = kSoapDeadMouse; p.room_idx = r; p.chance_pct = 6;
            const int a = static_cast<int>(SoapRoll(static_cast<unsigned int>(rm.cat_count)));
            p.cats[0] = rm.cat_indices[a]; p.cat_count = 1;
            if (rm.cat_count >= 2) {
                p.cats[1] = rm.cat_indices[(a + 1) % rm.cat_count]; p.cat_count = 2;
            }
            offer(p);
        }

        if (rm.cat_count >= 2) {
            SoapProposal p = {};
            p.kind = kSoapSmallBox; p.room_idx = r; p.chance_pct = 6;
            const int a = static_cast<int>(SoapRoll(static_cast<unsigned int>(rm.cat_count)));
            p.cats[0] = rm.cat_indices[a]; p.cats[1] = rm.cat_indices[(a + 1) % rm.cat_count]; p.cat_count = 2;
            offer(p);
        }

        if (rm.cat_count >= 2) {
            SoapProposal p = {};
            p.kind = kSoapBugHunt; p.room_idx = r; p.chance_pct = 6;
            const int a = static_cast<int>(SoapRoll(static_cast<unsigned int>(rm.cat_count)));
            p.cats[0] = rm.cat_indices[a]; p.cats[1] = rm.cat_indices[(a + 1) % rm.cat_count]; p.cat_count = 2;
            offer(p);
        }

        {
            SoapProposal p = {};
            p.kind = kSoapTrashDiver; p.room_idx = r; p.chance_pct = 5;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }

        if (rm.cat_count >= 2) {
            int ia = rm.cat_indices[0], ib = rm.cat_indices[1];
            int ch = 5;
            for (int a = 0; a < rm.cat_count; ++a) {
                for (int b = a + 1; b < rm.cat_count; ++b) {
                    if (SoapPairBond(w.cats[rm.cat_indices[a]], w.cats[rm.cat_indices[b]]) < -5.0f) {
                        ia = rm.cat_indices[a]; ib = rm.cat_indices[b]; ch = 8;
                    }
                }
            }
            SoapProposal p = {};
            p.kind = kSoapWindowWatch; p.room_idx = r; p.chance_pct = ch;
            p.cats[0] = ia; p.cats[1] = ib; p.cat_count = 2;
            offer(p);
        }

        if (rm.cat_count >= 3) {
            SoapProposal p = {};
            p.kind = kSoapMidnightChorus; p.room_idx = r; p.chance_pct = 6;
            for (int k = 0; k < rm.cat_count && p.cat_count < 4; ++k) p.cats[p.cat_count++] = rm.cat_indices[k];
            offer(p);
        }

        {
            SoapProposal p = {};
            p.kind = kSoapHairball; p.room_idx = r; p.chance_pct = 5;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }

        {
            SoapProposal p = {};
            p.kind = kSoapMirrorFight; p.room_idx = r; p.chance_pct = 5;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }

        {
            SoapProposal p = {};
            p.kind = kSoapStrayWindow; p.room_idx = r; p.chance_pct = 5;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            if (rm.cat_count >= 2) { p.cats[1] = rm.cat_indices[(SoapRoll(static_cast<unsigned int>(rm.cat_count - 1)) + 1) % rm.cat_count]; p.cat_count = 2; }
            offer(p);
        }

        {
            SoapProposal p = {};
            p.kind = kSoapBurglar; p.room_idx = r; p.chance_pct = 4;
            for (int k = 0; k < rm.cat_count && p.cat_count < 4; ++k) p.cats[p.cat_count++] = rm.cat_indices[k];
            offer(p);
        }

        if (rm.mutation >= 2.0 && rm.cat_count >= 2) {
            SoapProposal p = {};
            p.kind = kSoapMutationSurge; p.room_idx = r; p.chance_pct = 6;
            for (int k = 0; k < rm.cat_count && p.cat_count < 5; ++k) p.cats[p.cat_count++] = rm.cat_indices[k];
            offer(p);
        }

        if (rm.health >= 3.0 && rm.cat_count >= 2) {
            bool any_hurt = false;
            for (int k = 0; k < rm.cat_count; ++k) if (w.cats[rm.cat_indices[k]].injuries > 0) any_hurt = true;
            if (any_hurt) {
                SoapProposal p = {};
                p.kind = kSoapPurrClinic; p.room_idx = r; p.chance_pct = 12;
                p.cats[0] = rm.cat_indices[0]; p.cats[1] = rm.cat_indices[1]; p.cat_count = 2;
                offer(p);
            }
        }

        if (house_coins >= 15) {
            SoapProposal p = {};
            p.kind = kSoapAlleySmuggler; p.room_idx = r; p.chance_pct = 4;
            p.cats[0] = rm.cat_indices[SoapRoll(static_cast<unsigned int>(rm.cat_count))]; p.cat_count = 1;
            offer(p);
        }

        if (rm.cat_count >= 2) {
            SoapProposal p = {};
            p.kind = kSoapMindSwap; p.room_idx = r; p.chance_pct = 4;
            const int a = static_cast<int>(SoapRoll(static_cast<unsigned int>(rm.cat_count)));
            p.cats[0] = rm.cat_indices[a]; p.cats[1] = rm.cat_indices[(a + 1) % rm.cat_count]; p.cat_count = 2;
            offer(p);
        }
    }

    if (w.cat_count > 0) {
        int r0 = w.cats[0].room_idx;
        SoapProposal p1 = {};
        p1.kind = kSoapManyMeows; p1.room_idx = r0; p1.chance_pct = 4;
        for (int c = 0; c < w.cat_count && p1.cat_count < 6; ++c) p1.cats[p1.cat_count++] = c;
        offer(p1);

        SoapProposal p2 = {};
        p2.kind = kSoapHeIsComing; p2.room_idx = r0; p2.chance_pct = 3;
        p2.cats[0] = static_cast<int>(SoapRoll(static_cast<unsigned int>(w.cat_count))); p2.cat_count = 1;
        offer(p2);
    }
}

bool MoundRestNight();
void HouseSoapOperaOnNight(void* house, void* report) {
    HouseSoapState& s = g_house_soap;
    if (!s.on || !s.ready || !house || !report) return;
    static SoapWorld w;
    if (!SoapGatherWorld(house, w)) return;

    int fired_count = 0;

    if (g_escaped_cat.cat_id > 0 && g_escaped_cat.nights_until_return > 0) {
        --g_escaped_cat.nights_until_return;
        if (g_escaped_cat.nights_until_return <= 0) {
            int found_idx = -1;
            for (int c = 0; c < w.cat_count; ++c) {
                if (w.cats[c].id == g_escaped_cat.cat_id) { found_idx = c; break; }
            }
            if (found_idx >= 0) {
                SoapProposal ret = {};
                ret.kind = kSoapEscapeReturn;
                ret.room_idx = w.cats[found_idx].room_idx;
                ret.cats[0] = found_idx;
                ret.cat_count = 1;
                if (SoapExecuteProposal(report, w, ret)) {
                    ++fired_count;
                    Log(kOwner, "house_extra_events: escaped cat returned home!");
                }
            } else {
                g_escaped_cat.cat_id = 0;
                SoapSaveEscaped();
            }
        } else {
            SoapSaveEscaped();
        }
    }

    if(MoundRestNight()) { if(fired_count>0 && BondsReady()) CatBondsSave(); return; }

    if (s.forced_next != kSoapNone) {
        const int kind = s.forced_next;
        s.forced_next = kSoapNone;
        SoapProposal forced = {};
        if (SoapBuildForced(w, kind, forced) && SoapExecuteProposal(report, w, forced)) {
            if (BondsReady()) CatBondsSave();
            wsprintfA(s.last_log, "house_extra_events: forced %s (%d cats)", kSoapKindNames[kind], forced.cat_count);
            Log(kOwner, s.last_log);
            return;
        }
    }

    if (!g_setting_house_soap_opera || s.chance <= 0) {
        if (fired_count > 0 && BondsReady()) CatBondsSave();
        return;
    }

    SoapProposal by_kind[kSoapKindCount] = {};
    bool has_kind[kSoapKindCount] = {};
    SoapGatherProposals(w, by_kind, has_kind);

    int order[kSoapKindCount] = {};
    for (int i = 0; i < kSoapKindCount; ++i) order[i] = i;
    for (int i = kSoapKindCount - 1; i > 0; --i) {
        const int j = static_cast<int>(SoapRoll(static_cast<unsigned int>(i + 1)));
        const int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
    }

    int last_kind = -1;
    for (int i = 0; i < kSoapKindCount; ++i) {
        const int k = order[i];
        if (!has_kind[k]) continue;
        if (k == kSoapEscape && g_escaped_cat.cat_id > 0) continue;
        const int scaled_permille = (by_kind[k].chance_pct * 10 * s.chance) / 75;
        if (scaled_permille <= 0) continue;
        if (static_cast<int>(SoapRoll(1000)) < scaled_permille) {
            if (SoapExecuteProposal(report, w, by_kind[k])) {
                ++fired_count;
                last_kind = k;
            }
        }
    }

    if (fired_count > 0) {
        if (BondsReady()) CatBondsSave();
        if (last_kind >= 0) {
            wsprintfA(s.last_log, "house_extra_events: fired %d event(s) (last: %s)", fired_count, kSoapKindNames[last_kind]);
        } else {
            wsprintfA(s.last_log, "house_extra_events: fired %d event(s)", fired_count);
        }
        Log(kOwner, s.last_log);
    }
}

void MoundGenerateStrays(void* house, GenerateStraysFn original);
void __fastcall Hook_HouseGenerateStrays(void* house) {
    HouseSoapState& s = g_house_soap;
    if (s.pending_extra_strays > 1) {
        const int want = s.pending_extra_strays;
        s.pending_extra_strays = 0;
        if (SoapSetMinStraysTomorrow(want)) {
            char msg[96];
            wsprintfA(msg, "house_extra_events: queued %d strays for morning!", want);
            Log(kOwner, msg);
        }
    }
    if (s.original_generate_strays) {
        MoundGenerateStrays(house, s.original_generate_strays);
    }
    if (s.pending_rift_kittenball) {
        s.pending_rift_kittenball = false;
        if (SoapSpawnCustomStray(house, "REATRiftKittenBall", -1.2)) {
            Log(kOwner, "house_extra_events: He arrived outside (REATRiftKittenBall).");
        } else {
            Log(kOwner, "house_extra_events: failed to spawn REATRiftKittenBall outside");
        }
    }
}

bool MoundRestNight();
void MoundNightPolicyEnter(void* house);
void MoundNightPolicyLeave();
void* __fastcall Hook_HouseSoapNight(void* house, void* report) {
    MoundNightPolicyEnter(house);
    LivelyCleanupAll();
    HouseBugsCleanup();
    HouseBoxCleanup();
    char* hidden_hc = nullptr;
    char saved_home = 0;
    if (house && g_escaped_cat.cat_id > 0 && g_escaped_cat.nights_until_return > 0) {
        void* const* cat_items = nullptr;
        int cat_n = 0;
        if (HouseRoomComponents(house, kHouseCatComponentType, &cat_items, &cat_n)) {
            for (int i = 0; i < cat_n; ++i) {
                char* hc = static_cast<char*>(cat_items[i]);
                long long id = 0;
                if (hc && IsWritableAddress(hc, kHouseCatHomeOffset + 1) && ReadAt(hc, kHouseCatIdOffset, &id) &&
                    id == g_escaped_cat.cat_id) {
                    hidden_hc = hc;
                    saved_home = hc[kHouseCatHomeOffset];
                    hc[kHouseCatHomeOffset] = 0;
                    break;
                }
            }
        }
    }

    void* res = g_house_soap.original_night ? g_house_soap.original_night(house, report) : report;

    if (hidden_hc && IsWritableAddress(hidden_hc, kHouseCatHomeOffset + 1)) {
        hidden_hc[kHouseCatHomeOffset] = saved_home;
    }

    HouseSoapOperaOnNight(house, report);
    NightLogCaptureFromReport(report);
    MoundNightPolicyLeave();
    return res;
}

void InstallHouseSoapOperaHooks(const MewjectorApi& api, std::uintptr_t base) {
    HouseSoapState& s = g_house_soap;
    if (!s.on) return;
    void* push_fn = reinterpret_cast<void*>(base + kPushInterstitialRva);
    void* destroy_fn = reinterpret_cast<void*>(base + kDestroyInterstitialRva);
    void* wstr_fn = reinterpret_cast<void*>(base + kWideStringAssignRva);
    if (!IsExecutableAddress(push_fn, 16) || !IsExecutableAddress(destroy_fn, 16) ||
        !IsExecutableAddress(wstr_fn, 16) || !g_string_assign) {
        Log(kOwner, "house_extra_events: interstitial helpers unavailable; disabled");
        return;
    }
    if (!(PrologueMatches(base, kHouseNightRva, kRoomNightBytes, sizeof(kRoomNightBytes)) ||
          IsMewjectorHookEntry(base, kHouseNightRva))) {
        Log(kOwner, "house_extra_events: House::EndDay bytes did not match; disabled");
        return;
    }
    void* orig = nullptr;
    if (!api.install_hook(kHouseNightRva, 0, reinterpret_cast<void*>(&Hook_HouseSoapNight), &orig, 35, kOwner) || !orig) {
        Log(kOwner, "house_extra_events: failed to install House::EndDay hook");
        return;
    }
    s.original_night = reinterpret_cast<SoapNightFn>(orig);
    s.push_interstitial = reinterpret_cast<PushInterstitialFn>(push_fn);
    s.destroy_interstitial = reinterpret_cast<DestroyInterstitialFn>(destroy_fn);
    s.wstring_assign = reinterpret_cast<WideStringAssignFn>(wstr_fn);

    bool strays_hooked = false;
    if (PrologueMatches(base, kHouseGenerateStraysRva, kGenerateStraysPrologue, sizeof(kGenerateStraysPrologue)) ||
        IsMewjectorHookEntry(base, kHouseGenerateStraysRva)) {
        void* orig_strays = nullptr;
        if (api.install_hook(kHouseGenerateStraysRva, 0, reinterpret_cast<void*>(&Hook_HouseGenerateStrays),
                             &orig_strays, 35, kOwner) && orig_strays) {
            s.original_generate_strays = reinterpret_cast<GenerateStraysFn>(orig_strays);
            strays_hooked = true;
        }
    }
    if (PrologueMatches(base, kProgressIntMapGetRva, kProgressIntMapGetPrologue, sizeof(kProgressIntMapGetPrologue)) ||
        IsMewjectorHookEntry(base, kProgressIntMapGetRva)) {
        s.progress_int_get = reinterpret_cast<ProgressIntMapGetFn>(base + kProgressIntMapGetRva);
    }
    if (PrologueMatches(base, kCatManagerCreateRva, kCatManagerCreatePrologue, sizeof(kCatManagerCreatePrologue)) ||
        IsMewjectorHookEntry(base, kCatManagerCreateRva)) {
        s.cat_create = reinterpret_cast<CatManagerCreateFn>(base + kCatManagerCreateRva);
    }
    if (PrologueMatches(base, kGonFindRva, kGonFindPrologue, sizeof(kGonFindPrologue)) ||
        IsMewjectorHookEntry(base, kGonFindRva)) {
        s.gon_find = reinterpret_cast<GonFindFn>(base + kGonFindRva);
    }
    if (PrologueMatches(base, kCatInitRandomRva, kCatInitRandomPrologue, sizeof(kCatInitRandomPrologue)) ||
        IsMewjectorHookEntry(base, kCatInitRandomRva)) {
        s.cat_init_random = reinterpret_cast<CatInitRandomFn>(base + kCatInitRandomRva);
    }
    if (PrologueMatches(base, kCatLoadCustomGonRva, kCatLoadCustomPrologue, sizeof(kCatLoadCustomPrologue)) ||
        IsMewjectorHookEntry(base, kCatLoadCustomGonRva)) {
        s.cat_load_custom = reinterpret_cast<CatLoadCustomGonFn>(base + kCatLoadCustomGonRva);
    }
    if (PrologueMatches(base, kSceneCreateEntityRva, kSceneCreateEntityPrologue, sizeof(kSceneCreateEntityPrologue)) ||
        IsMewjectorHookEntry(base, kSceneCreateEntityRva)) {
        s.scene_create_entity = reinterpret_cast<SceneCreateEntityFn>(base + kSceneCreateEntityRva);
    }
    if (PrologueMatches(base, kSceneAddHouseCatRva, kSceneAddHouseCatPrologue, sizeof(kSceneAddHouseCatPrologue)) ||
        IsMewjectorHookEntry(base, kSceneAddHouseCatRva)) {
        s.scene_add_house_cat = reinterpret_cast<SceneAddHouseCatFn>(base + kSceneAddHouseCatRva);
    }

    if (IsExecutableAddress(reinterpret_cast<void*>(base + kCatMutatePieceRva), 16)) {
        s.mutate_piece = reinterpret_cast<CatMutatePieceFn>(base + kCatMutatePieceRva);
    }
    if (IsExecutableAddress(reinterpret_cast<void*>(base + kSetBonusAbilityRva), 16)) {
        s.set_ability = reinterpret_cast<SetBonusAbilityFn>(base + kSetBonusAbilityRva);
    }
    if (IsExecutableAddress(reinterpret_cast<void*>(base + kSetBonusPassiveRva), 16)) {
        s.set_passive = reinterpret_cast<SetBonusPassiveFn>(base + kSetBonusPassiveRva);
    }
    if (PrologueMatches(base, kCatByIdRva, kExpectedCatByIdPrologue, sizeof(kExpectedCatByIdPrologue)) ||
        IsMewjectorHookEntry(base, kCatByIdRva)) {
        s.cat_by_id = reinterpret_cast<CatByIdFn>(base + kCatByIdRva);
    }
    if (PrologueMatches(base, kStatByNameRva, kExpectedStatByNamePrologue, sizeof(kExpectedStatByNamePrologue)) ||
        IsMewjectorHookEntry(base, kStatByNameRva)) {
        s.stat_by_name = reinterpret_cast<StatByNameFn>(base + kStatByNameRva);
    }
    if (PrologueMatches(base, kRoomAddCatRva, kRoomAddCatBytes, sizeof(kRoomAddCatBytes)) ||
        IsMewjectorHookEntry(base, kRoomAddCatRva)) {
        s.room_add_cat = reinterpret_cast<RoomAddCatFn>(base + kRoomAddCatRva);
    }
    if (!g_house_class.move_item &&
        (PrologueMatches(base, kInventoryMoveRva, kExpectedInventoryMovePrologue, sizeof(kExpectedInventoryMovePrologue)) ||
         IsMewjectorHookEntry(base, kInventoryMoveRva))) {
        g_house_class.move_item = reinterpret_cast<InventoryMoveFn>(base + kInventoryMoveRva);
    }
    s.seed = static_cast<unsigned int>(GetTickCount64() ^ 0x50A909E4u);
    s.ready = true;
    char msg[192];
    wsprintfA(msg, "house_extra_events: installed (%d events, chance %d%%, strays=%s, custom_stray=%s)",
              kSoapKindCount, s.chance, strays_hooked ? "on" : "off",
              (s.cat_create && s.cat_load_custom && s.scene_add_house_cat) ? "on" : "off");
    Log(kOwner, msg);
}
