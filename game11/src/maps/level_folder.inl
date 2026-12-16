constexpr std::uint32_t kLevelPickRva = 0x394450;
constexpr unsigned char kExpectedLevelPickPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x4C,
    0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x48,
};
using LevelPickFn = void*(__fastcall*)(void* map, void* out, void* group, void* node, char flag);
LevelPickFn g_original_level_pick = nullptr;

constexpr int kMaxFolderLevels = 128;
char g_folder_level_names[kMaxFolderLevels][64] = {};
char g_folder_level_last[MAX_PATH] = {};
std::uint64_t g_folder_level_random = 0;

std::uint64_t FolderLevelRandom() {
    if (!g_folder_level_random) {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        g_folder_level_random =
            (static_cast<std::uint64_t>(t.QuadPart) ^ GetTickCount64()) | 1;
    }
    std::uint64_t x = g_folder_level_random;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_folder_level_random = x;
    return x;
}

bool FolderLevelDiskPath(const char* rel, const char* suffix, char* out, SIZE_T cap) {
    char name[MAX_PATH];
    if (StringLength(rel) + StringLength(suffix) + 12 >= sizeof(name)) {
        return false;
    }
    wsprintfA(name, "..\\levels\\%s%s", rel, suffix);
    for (int i = 0; name[i]; ++i) {
        if (name[i] == '/') {
            name[i] = '\\';
        }
    }
    return BuildConfigPath(out, cap, name);
}

void PickFolderLevel(void* out) {
    char raw[MAX_PATH];
    if (!g_string_assign || !StdStringReadValue(out, raw, sizeof(raw)) || !raw[0]) {
        return;
    }
    const char* base = raw;
    if (raw[0] == 'l' && raw[1] == 'e' && raw[2] == 'v' && raw[3] == 'e' && raw[4] == 'l' &&
        raw[5] == 's' && raw[6] == '/') {
        base = raw + 7;
    }
    char rel[MAX_PATH];
    lstrcpynA(rel, base, sizeof(rel));
    const SIZE_T rel_len = StringLength(rel);
    if (rel_len > 4 && TextEquals(rel + rel_len - 4, ".lvl")) {
        rel[rel_len - 4] = 0;
    }
    if (!rel[0]) {
        return;
    }
    char path[MAX_PATH];
    if (FolderLevelDiskPath(rel, ".lvl", path, sizeof(path)) &&
        GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) {
        return;
    }
    if (!FolderLevelDiskPath(rel, "\\*.lvl", path, sizeof(path))) {
        return;
    }
    WIN32_FIND_DATAA found{};
    HANDLE find = FindFirstFileA(path, &found);
    if (find == INVALID_HANDLE_VALUE) {
        return;
    }
    int count = 0;
    do {
        const SIZE_T len = StringLength(found.cFileName);
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || len <= 4 ||
            len - 4 >= sizeof(g_folder_level_names[0])) {
            continue;
        }
        MemoryCopyBytes(g_folder_level_names[count], found.cFileName, len - 4);
        g_folder_level_names[count][len - 4] = 0;
        ++count;
    } while (count < kMaxFolderLevels && FindNextFileA(find, &found));
    FindClose(find);
    if (count == 0) {
        return;
    }
    int pick = static_cast<int>(FolderLevelRandom() % static_cast<std::uint64_t>(count));
    char full[MAX_PATH];
    if (StringLength(rel) + 1 + StringLength(g_folder_level_names[pick]) >= sizeof(full)) {
        return;
    }
    wsprintfA(full, "%s/%s", rel, g_folder_level_names[pick]);
    if (count > 1 && TextEquals(full, g_folder_level_last)) {
        pick = (pick + 1 +
                static_cast<int>(FolderLevelRandom() % static_cast<std::uint64_t>(count - 1))) %
               count;
        wsprintfA(full, "%s/%s", rel, g_folder_level_names[pick]);
    }
    lstrcpynA(g_folder_level_last, full, sizeof(g_folder_level_last));
    g_string_assign(out, full, StringLength(full));
    char message[MAX_PATH + 64];
    wsprintfA(message, "level folder %s: %s (of %d)", rel, g_folder_level_names[pick], count);
    Log(kOwner, message);
}

constexpr std::uint32_t kTilesetGameDataRva = 0x13C79D0;
constexpr SIZE_T kCurrentTilesetOffset = 0x14F8;
volatile LONG g_logged_tileset_pool = 0;

void PickPoolTileset() {
    if (!g_string_assign || !g_game_base ||
        !IsReadableAddress(reinterpret_cast<const void*>(g_game_base + kTilesetGameDataRva), sizeof(void*))) {
        return;
    }
    char* game_data = *reinterpret_cast<char**>(g_game_base + kTilesetGameDataRva);
    if (!game_data || !IsReadableAddress(game_data + kCurrentTilesetOffset, 0x20)) {
        return;
    }
    void* current = game_data + kCurrentTilesetOffset;
    char name[96] = {};
    if (!StdStringReadValue(current, name, sizeof(name)) || !name[0]) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "tileset_pool")) {
            continue;
        }
        char picks[512] = {};
        if (!GetRuleArg(rule.args, "pick", picks, sizeof(picks)) || !picks[0]) {
            continue;
        }
        const char* list[16] = {};
        int count = 0;
        bool match = TextEquals(name, rule.passive);
        for (char* p = picks; *p && count < 16;) {
            list[count++] = p;
            while (*p && *p != ',') {
                ++p;
            }
            if (*p == ',') {
                *p++ = 0;
            }
            if (TextEquals(list[count - 1], name)) {
                match = true;
            }
        }
        if (!match || count <= 0) {
            continue;
        }
        const char* pick = list[FolderLevelRandom() % static_cast<std::uint64_t>(count)];
        g_string_assign(current, pick, StringLength(pick));
        LogOnce(&g_logged_tileset_pool, kOwner, "tileset_pool: a fight got a random tileset from its pool");
        return;
    }
}

void* __fastcall Hook_LevelPick(void* map, void* out, void* group, void* node, char flag) {
    if (!g_original_level_pick) {
        return out;
    }
    void* result = g_original_level_pick(map, out, group, node, flag);
    if (node && result) {
        PickFolderLevel(result);
        PickPoolTileset();
    }
    return result;
}

constexpr std::uint32_t kLevelInitRva = 0x35AAF0;
constexpr unsigned char kExpectedLevelInitPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x50, 0x10, 0x55,
    0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41,
};
using LevelInitFn = void(__fastcall*)(void* level, void* name);
LevelInitFn g_original_level_init = nullptr;

void BossRushLevelInit(void* level, const void* name);
void TempInjuriesNewLevel();

void __fastcall Hook_LevelInit(void* level, void* name) {
    TempInjuriesNewLevel();
    if (name) {
        PickFolderLevel(name);
        BossRushLevelInit(level, name);
    }
    if (g_original_level_init) {
        g_original_level_init(level, name);
    }
}
