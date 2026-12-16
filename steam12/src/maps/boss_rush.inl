constexpr std::uint32_t kEnterNodeRva = 0x3A6A50;
constexpr unsigned char kExpectedEnterNodePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x55,
    0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
constexpr std::uint32_t kLevelUpdateRva = 0x375E20;
constexpr unsigned char kExpectedLevelUpdatePrologue[] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57, 0x41,
    0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48,
};
constexpr std::uint32_t kPostFightLevelUpRva = 0x3D0570;
constexpr unsigned char kExpectedPostFightLevelUpPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x56, 0x57,
    0x41, 0x56, 0x41, 0x57, 0x48, 0x8B, 0xEC, 0x48,
};
constexpr std::uint32_t kVictoryRewardsRva = 0x3D10E0;
constexpr unsigned char kExpectedVictoryRewardsPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x48,
    0x89, 0x50, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54,
};
constexpr std::uint32_t kCombatMessageRva = 0x97CE00;
constexpr unsigned char kExpectedCombatMessagePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x48,
    0x89, 0x50, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54,
};
constexpr std::uint32_t kOpenLevelUpRva = 0x3DF610;
constexpr unsigned char kExpectedOpenLevelUpPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83,
};
constexpr std::uint32_t kHideMapRva = 0x3CF9D0;
constexpr unsigned char kExpectedHideMapPrologue[] = {
    0x48, 0x83, 0xEC, 0x48, 0x8B, 0x05, 0x9E, 0x6E,
    0xB4, 0x00, 0x48, 0x8D, 0x54, 0x24, 0x20, 0x48,
};
constexpr std::uint32_t kShowMapRva = 0x3CFA20;
constexpr unsigned char kExpectedShowMapPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83,
    0xEC, 0x40, 0x8B, 0x05, 0x48, 0x6E, 0xB4, 0x00,
};
constexpr std::uint32_t kSaveRunRva = 0x3D3B20;
constexpr unsigned char kExpectedSaveRunPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x55,
    0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
constexpr std::uint32_t kPostCombatRva = 0x3D0740;
constexpr unsigned char kExpectedPostCombatPrologue[] = {
    0x40, 0x53, 0x48, 0x81, 0xEC, 0xD0, 0x00, 0x00,
    0x00, 0x48, 0x8B, 0xD9, 0x48, 0x83, 0xB9, 0x70,
};
constexpr std::uint32_t kCanLevelUpRva = 0xD71B0;
constexpr unsigned char kExpectedCanLevelUpPrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B,
    0xD9, 0xE8, 0x12, 0x0E, 0x00, 0x00, 0x84, 0xC0,
};
constexpr std::uint32_t kNewWorldRva = 0x9CC440;
constexpr unsigned char kExpectedNewWorldPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74,
    0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x10, 0x57,
};
constexpr std::uint32_t kWorldEntityRva = 0x98CC20;
constexpr unsigned char kExpectedWorldEntityPrologue[] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9,
    0xB0, 0x04, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xF9,
};

constexpr int kLevelCatsBegin = 0xD0;
constexpr int kLevelCatsEnd = 0xD8;
constexpr int kLevelWaveCount = 0x190;
constexpr int kLevelWave = 0x194;
constexpr int kLevelEndTimer = 0x1A0;
constexpr int kLevelForceWin = 0x1A9;
constexpr int kLevelLost = 0x1AA;
constexpr int kCharacterNoLevelUp = 0xC95;
constexpr int kCharacterBodyGone = 0x4C8;
constexpr int kDirectorNodeType = 0x6D8;
constexpr int kDirectorWorlds = 0x28;
constexpr int kWorldDying = 0x4B0;
constexpr int kLevelUpScreenCallback = 0x320;
constexpr int kMaxBossRushCats = 16;

constexpr std::uint32_t kNodeRefreshRva = 0x234460;
constexpr unsigned char kExpectedNodeRefreshPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
};
constexpr int kMapNodeCleared = 0x188;
constexpr int kMapNodeLocked = 0x189;
constexpr std::uint32_t kStringCopyRva = 0x52E70;
constexpr unsigned char kExpectedStringCopyPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x41,
};
constexpr std::uint32_t kTokenGrowRva = 0x4CFD0;
constexpr unsigned char kExpectedTokenGrowPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57,
};
constexpr int kDirectorTokensBegin = 0x680;
constexpr int kDirectorTokensEnd = 0x688;
constexpr int kDirectorTokensCapacity = 0x690;
constexpr char kBossRushLostToken[] = "reat_rush_lost";

using EnterNodeFn = void(__fastcall*)(void* map_screen, void* node);
using LevelUpdateFn = void(__fastcall*)(void* level);
using PostFightLevelUpFn = void(__fastcall*)(void* director, void* cats);
using VictoryRewardsFn = int*(__fastcall*)(void* director, int* out, double score);
using CombatMessageFn = void*(__fastcall*)(void* ui, void* text, double a, double b, double c,
                                           char d);
using OpenLevelUpFn = void*(__fastcall*)(void* world, void* parent, void** cat_data);
using DirectorStepFn = void(__fastcall*)(void* director);
using CanLevelUpFn = char(__fastcall*)(void* cat_data);
using NewWorldFn = void*(__fastcall*)(void* worlds, void* name);
using WorldEntityFn = void*(__fastcall*)(void* world);
using NodeRefreshFn = char(__fastcall*)(void* node);
using StringCopyFn = void*(__fastcall*)(void* destination, const void* source);
using TokenGrowFn = void*(__fastcall*)(void* tokens, void* where, const void* value);

EnterNodeFn g_original_enter_node = nullptr;
LevelUpdateFn g_original_level_update = nullptr;
PostFightLevelUpFn g_original_post_fight_level_up = nullptr;
VictoryRewardsFn g_original_victory_rewards = nullptr;
CombatMessageFn g_original_combat_message = nullptr;
OpenLevelUpFn g_open_level_up = nullptr;
DirectorStepFn g_hide_map = nullptr;
DirectorStepFn g_show_map = nullptr;
DirectorStepFn g_save_run = nullptr;
DirectorStepFn g_post_combat = nullptr;
CanLevelUpFn g_can_level_up = nullptr;
NewWorldFn g_new_world = nullptr;
WorldEntityFn g_world_entity = nullptr;
NodeRefreshFn g_original_node_refresh = nullptr;
StringCopyFn g_string_copy = nullptr;
TokenGrowFn g_token_grow = nullptr;

struct BossRushState {
    bool on;
    bool armed;
    bool lost;
    void* level;
    void* node;
    void* director;
    void* cats[kMaxBossRushCats];
    int cat_count;
};
BossRushState g_boss_rush = {};

bool BossRushNode(const void* node) {
    if (!node || !IsReadableAddress(static_cast<const char*>(node) + kMapNodeNameOffset, 0x20)) {
        return false;
    }
    const char* name = static_cast<const char*>(node) + kMapNodeNameOffset;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "boss_rush") && rule.passive[0] &&
            StdStringEquals(name, rule.passive)) {
            return true;
        }
    }
    return false;
}

bool BossRushPath(char* out, int cap) {
    if (!CardSavePath(out, cap)) {
        return false;
    }
    const int n = lstrlenA(out);
    const int suffix = lstrlenA(".reat_cards");
    if (n < suffix || lstrcmpiA(out + n - suffix, ".reat_cards") != 0 ||
        n - suffix + lstrlenA(".reat_bossrush") >= cap) {
        return false;
    }
    lstrcpyA(out + n - suffix, ".reat_bossrush");
    return true;
}

void BossRushRemember(const char* level_name) {
    char path[MAX_PATH * 2];
    if (!BossRushPath(path, sizeof(path))) {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    DWORD written = 0;
    WriteFile(file, level_name, static_cast<DWORD>(StringLength(level_name)), &written, nullptr);
    CloseHandle(file);
}

void BossRushForget() {
    char path[MAX_PATH * 2];
    if (BossRushPath(path, sizeof(path))) {
        DeleteFileA(path);
    }
}

bool BossRushRemembered(const char* level_name) {
    char path[MAX_PATH * 2];
    if (!BossRushPath(path, sizeof(path))) {
        return false;
    }
    char* text = ReadCardFile(path);
    if (!text) {
        return false;
    }
    const bool same = TextEquals(text, level_name);
    HeapFree(GetProcessHeap(), 0, text);
    return same;
}

bool BossRushLevelName(const void* name, char* out, SIZE_T cap) {
    char raw[MAX_PATH];
    if (!StdStringReadValue(name, raw, sizeof(raw)) || !raw[0]) {
        return false;
    }
    const char* base = raw;
    if (raw[0] == 'l' && raw[1] == 'e' && raw[2] == 'v' && raw[3] == 'e' && raw[4] == 'l' &&
        raw[5] == 's' && raw[6] == '/') {
        base = raw + 7;
    }
    lstrcpynA(out, base, static_cast<int>(cap));
    const SIZE_T length = StringLength(out);
    if (length > 4 && TextEquals(out + length - 4, ".lvl")) {
        out[length - 4] = 0;
    }
    return out[0] != 0;
}

void BossRushLevelInit(void* level, const void* name) {
    if (!g_boss_rush.on) {
        return;
    }
    char text[MAX_PATH];
    if (!BossRushLevelName(name, text, sizeof(text)) || TextEquals(text, "blank")) {
        return;
    }
    g_boss_rush.level = nullptr;
    g_boss_rush.lost = false;
    char message[MAX_PATH + 64];
    if (g_boss_rush.armed) {
        g_boss_rush.armed = false;
        g_boss_rush.level = level;
        BossRushRemember(text);
        wsprintfA(message, "boss_rush: fight %s", text);
        Log(kOwner, message);
    } else if (BossRushRemembered(text)) {
        g_boss_rush.level = level;
        wsprintfA(message, "boss_rush: fight %s (continued from a save)", text);
        Log(kOwner, message);
    }
}

char* BossRushDirector() {
    char* director =
        *reinterpret_cast<char* const*>(g_game_base + kProgressGlobalRva);
    if (!director || !IsReadableAddress(director + kDirectorTokensBegin, 3 * sizeof(void*))) {
        return nullptr;
    }
    return director;
}

bool BossRushRunLost() {
    const char* director = BossRushDirector();
    if (!director) {
        return false;
    }
    const char* begin = *reinterpret_cast<const char* const*>(director + kDirectorTokensBegin);
    const char* end = *reinterpret_cast<const char* const*>(director + kDirectorTokensEnd);
    for (const char* token = begin; begin && token < end; token += 0x20) {
        if (StdStringEquals(token, kBossRushLostToken)) {
            return true;
        }
    }
    return false;
}

void BossRushMarkRunLost() {
    char* director = BossRushDirector();
    if (!director || BossRushRunLost()) {
        return;
    }
    GameString token;
    if (!InitGameString(&token, kBossRushLostToken)) {
        return;
    }
    char* end = *reinterpret_cast<char**>(director + kDirectorTokensEnd);
    if (end && end != *reinterpret_cast<char**>(director + kDirectorTokensCapacity)) {
        g_string_copy(end, &token);
        *reinterpret_cast<char**>(director + kDirectorTokensEnd) = end + 0x20;
    } else {
        g_token_grow(director + kDirectorTokensBegin, end, &token);
    }
    FreeGameString(&token);
}

bool RimNodeRefresh(void* node);
void RimNodeRefreshAfter(void* node, bool uncleared);
void RimEnterNode(void* map_screen, void* node);
void SetupRimRing();
void TokenUnlockRefresh(void* node);
void SetupTokenUnlock();

char __fastcall Hook_NodeRefresh(void* node) {
    TokenUnlockRefresh(node);
    const bool rim_uncleared = RimNodeRefresh(node);
    char* n = static_cast<char*>(node);
    if (g_boss_rush.on && n && n != g_boss_rush.node && !n[kMapNodeCleared] &&
        !n[kMapNodeLocked] && BossRushNode(node) && BossRushRunLost()) {
        n[kMapNodeLocked] = 1;
        char name[kIdBufSize] = {};
        StdStringReadValue(n + kMapNodeNameOffset, name, sizeof(name));
        char message[kIdBufSize + 48];
        wsprintfA(message, "boss_rush: %s locked (a boss rush fight was lost)", name);
        Log(kOwner, message);
    }
    const char result = g_original_node_refresh(node);
    RimNodeRefreshAfter(node, rim_uncleared);
    return result;
}

void __fastcall Hook_EnterNode(void* map_screen, void* node) {
    RimEnterNode(map_screen, node);
    if (g_boss_rush.on && node) {
        g_boss_rush.armed = BossRushNode(node);
        g_boss_rush.node = g_boss_rush.armed ? node : nullptr;
        if (!g_boss_rush.armed) {
            BossRushForget();
        }
    }
    if (g_original_enter_node) {
        g_original_enter_node(map_screen, node);
    }
}

bool BossRushCatValid(const char* entry, char** out) {
    if (!IsReadableAddress(entry, 0x10)) {
        return false;
    }
    char* unit = *reinterpret_cast<char* const*>(entry);
    const std::uint64_t serial = *reinterpret_cast<const std::uint64_t*>(entry + 8);
    if (!unit || !IsReadableAddress(unit - 8, 8) ||
        *reinterpret_cast<const std::uint64_t*>(unit - 8) != serial ||
        !IsReadableAddress(unit + kTacticsObjectCatDataOffset, sizeof(void*)) ||
        !IsReadableAddress(unit + kCharacterNoLevelUp, 1)) {
        return false;
    }
    if (!IsReadableAddress(unit + kCharacterBodyGone, 1)) {
        return false;
    }
    *out = unit;
    return true;
}

bool BossRushAnyCatLeft(const char* level) {
    if (!IsReadableAddress(level + kLevelCatsBegin, 2 * sizeof(void*))) {
        return false;
    }
    const char* begin = *reinterpret_cast<const char* const*>(level + kLevelCatsBegin);
    const char* end = *reinterpret_cast<const char* const*>(level + kLevelCatsEnd);
    for (const char* entry = begin; begin && entry < end; entry += 0x10) {
        char* unit = nullptr;
        if (BossRushCatValid(entry, &unit) && !unit[kCharacterBodyGone] &&
            *reinterpret_cast<void* const*>(unit + kTacticsObjectCatDataOffset)) {
            return true;
        }
    }
    return false;
}

int BossRushCollectCats(const char* level) {
    g_boss_rush.cat_count = 0;
    if (!level || !IsReadableAddress(level + kLevelCatsBegin, 2 * sizeof(void*))) {
        return 0;
    }
    const char* begin = *reinterpret_cast<const char* const*>(level + kLevelCatsBegin);
    const char* end = *reinterpret_cast<const char* const*>(level + kLevelCatsEnd);
    for (const char* entry = begin;
         begin && entry < end && g_boss_rush.cat_count < kMaxBossRushCats; entry += 0x10) {
        char* unit = nullptr;
        if (!BossRushCatValid(entry, &unit) || unit[kCharacterBodyGone] ||
            unit[kCharacterNoLevelUp]) {
            continue;
        }
        void* cat_data = *reinterpret_cast<void* const*>(unit + kTacticsObjectCatDataOffset);
        if (!cat_data || !g_can_level_up(cat_data)) {
            continue;
        }
        bool seen = false;
        for (int i = 0; i < g_boss_rush.cat_count; ++i) {
            seen = seen || g_boss_rush.cats[i] == cat_data;
        }
        if (!seen) {
            g_boss_rush.cats[g_boss_rush.cat_count++] = cat_data;
        }
    }
    return g_boss_rush.cat_count;
}

void BossRushLevelUpClosed(std::uintptr_t next);

bool BossRushOpenLevelUp(int from) {
    char* director = static_cast<char*>(g_boss_rush.director);
    if (!director || !IsReadableAddress(director + kDirectorWorlds, sizeof(void*))) {
        return false;
    }
    for (int i = from; i < g_boss_rush.cat_count; ++i) {
        void* cat_data = g_boss_rush.cats[i];
        if (!cat_data || !g_can_level_up(cat_data)) {
            continue;
        }
        GameString name;
        if (!InitGameString(&name, "LevelUp")) {
            return false;
        }
        char* world = static_cast<char*>(
            g_new_world(*reinterpret_cast<void**>(director + kDirectorWorlds), &name));
        if (!world || world[kWorldDying]) {
            return false;
        }
        void* parent = g_world_entity(world);
        void* holder = cat_data;
        char* screen = static_cast<char*>(g_open_level_up(world, parent, &holder));
        if (!screen) {
            return false;
        }
        char* callback = screen + kLevelUpScreenCallback;
        if (!*reinterpret_cast<void**>(callback + 0x38)) {
            auto* queued = reinterpret_cast<QueuedCallback*>(callback);
            queued->vtable = g_queued_callback_vtable;
            queued->run = &BossRushLevelUpClosed;
            queued->payload = static_cast<std::uintptr_t>(i + 1);
            *reinterpret_cast<void**>(callback + 0x38) = callback;
        }
        char message[96];
        wsprintfA(message, "boss_rush: level-up %d of %d", i + 1, g_boss_rush.cat_count);
        Log(kOwner, message);
        return true;
    }
    return false;
}

void BossRushLevelUpClosed(std::uintptr_t next) {
    if (BossRushOpenLevelUp(static_cast<int>(next))) {
        return;
    }
    void* director = g_boss_rush.director;
    g_boss_rush.cat_count = 0;
    g_boss_rush.director = nullptr;
    if (!director) {
        return;
    }
    g_show_map(director);
    g_save_run(director);
    g_post_combat(director);
}

void ThirdSideNoteLevel(void* level);
bool ThirdSideTakeWonLevel(void** level, void** owner_cat);
bool ThirdSideLeveledThisRound(void* cat_data);
void MoundTicketVictory();
void ThirdSideMarkLeveled(void* cat_data);
void ThirdSideNewRound();

void __fastcall Hook_LevelUpdate(void* level) {
    g_original_level_update(level);
    ThirdSideNoteLevel(level);
    if (!level || level != g_boss_rush.level || g_boss_rush.lost) {
        return;
    }
    char* l = static_cast<char*>(level);
    if (!l[kLevelLost]) {
        return;
    }
    if (!BossRushAnyCatLeft(l)) {
        g_boss_rush.level = nullptr;
        BossRushForget();
        Log(kOwner, "boss_rush: lost and every cat's body is destroyed, the run ends");
        return;
    }
    l[kLevelLost] = 0;
    l[kLevelForceWin] = 1;
    *reinterpret_cast<double*>(l + kLevelEndTimer) = 0.0;
    int* wave = reinterpret_cast<int*>(l + kLevelWave);
    const int waves = *reinterpret_cast<const int*>(l + kLevelWaveCount);
    if (*wave <= waves) {
        *wave = waves + 1;
    }
    g_boss_rush.lost = true;
    BossRushMarkRunLost();
    Log(kOwner, "boss_rush: lost, the run goes on; the other boss_rush nodes get locked");
}

int* __fastcall Hook_VictoryRewards(void* director, int* out, double score) {
    if (g_boss_rush.lost && out) {
        for (int i = 0; i < 8; ++i) {
            out[i] = 0;
        }
        if (director) {
            *reinterpret_cast<int*>(static_cast<char*>(director) + kDirectorNodeType) = 0;
        }
        return out;
    }
    return g_original_victory_rewards(director, out, score);
}

bool StdStringStartsWith(const void* s, const char* prefix) {
    SIZE_T size = 0;
    const char* data = StdStringData(s, &size);
    const SIZE_T length = StringLength(prefix);
    return data && size >= length && MemoryEquals(data, prefix, length);
}

void* __fastcall Hook_CombatMessage(void* ui, void* text, double a, double b, double c, char d) {
    if (g_boss_rush.lost && text) {
        if (StdStringStartsWith(text, "Victory_Cheer")) {
            g_string_assign(text, "CombatMessage_Defeat", 20);
        } else if (StdStringEquals(text, "CombatMessage_VictoryWithRewards") ||
                   StdStringEquals(text, "CombatMessage_Victory")) {
            g_game_string_destroy(text);
            return nullptr;
        }
    }
    if (g_setting_enable_wip && text && !g_boss_rush.lost &&
        (StdStringEquals(text,"CombatMessage_VictoryWithRewards") ||
         StdStringEquals(text,"CombatMessage_Victory"))) HouseShiftVictory();
    if (text && !g_boss_rush.lost &&
        (StdStringEquals(text, "CombatMessage_VictoryWithRewards") || StdStringEquals(text, "CombatMessage_Victory"))) {
        HouseAwayVictory();
        MoundTicketVictory();
    }
    return g_original_combat_message(ui, text, a, b, c, d);
}

bool AllyLevelUpTryChain(void* director, void* cats_vec);

void __fastcall Hook_PostFightLevelUp(void* director, void* cats) {
    void* third_level = nullptr;
    void* owner_cat = nullptr;
    if (!g_boss_rush.level && director && ThirdSideTakeWonLevel(&third_level, &owner_cat)) {
        g_boss_rush.director = director;
        const int n = BossRushCollectCats(static_cast<const char*>(third_level));
        void* pick = nullptr;
        for (int i = 0; i < n && !pick; ++i) {
            void* c = g_boss_rush.cats[i];
            if (c != owner_cat && !ThirdSideLeveledThisRound(c)) pick = c;
        }
        int k = 0;
        if (pick) {
            g_boss_rush.cats[k++] = pick;
            ThirdSideMarkLeveled(pick);
            Log(kOwner, "third_side: this fight's level-up goes to the next cat of the round");
        } else {
            g_boss_rush.cats[k++] = owner_cat;
            g_boss_rush.cats[k++] = owner_cat;
            ThirdSideNewRound();
            Log(kOwner, "third_side: every other cat had one, the owner levels up twice");
        }
        g_boss_rush.cat_count = k;
        g_hide_map(director);
        if (BossRushOpenLevelUp(0)) {
            return;
        }
        g_show_map(director);
        g_boss_rush.director = nullptr;
        g_boss_rush.cat_count = 0;
    }
    void* level = g_boss_rush.level;
    if (level && director) {
        const bool lost = g_boss_rush.lost;
        g_boss_rush.level = nullptr;
        g_boss_rush.lost = false;
        BossRushForget();
        if (lost) {
            std::uint32_t none[4] = {};
            g_original_post_fight_level_up(director, none);
            return;
        }
        g_boss_rush.director = director;
        if (BossRushCollectCats(static_cast<const char*>(level)) > 0) {
            g_hide_map(director);
            if (BossRushOpenLevelUp(0)) {
                return;
            }
            g_show_map(director);
        }
        g_boss_rush.director = nullptr;
        Log(kOwner, "boss_rush: won, no cat can level up");
    }
    if (AllyLevelUpTryChain(director, cats)) {
        return;
    }
    g_original_post_fight_level_up(director, cats);
}

bool BossRushHook(std::uintptr_t game_base, std::uint32_t rva, const unsigned char* prologue,
                  SIZE_T length, void* hook, void** original, const char* what) {
    *original = nullptr;
    if (!PrologueMatches(game_base, rva, prologue, length) &&
        !IsMewjectorHookEntry(game_base, rva)) {
        char message[128];
        wsprintfA(message, "boss_rush: %s bytes did not match; boss_rush off", what);
        Log(kOwner, message);
        return false;
    }
    if (!g_install_hook(rva, 0, hook, original, 30, kOwner) || !*original ||
        !IsExecutableAddress(*original, 16)) {
        char message[128];
        wsprintfA(message, "boss_rush: failed to install the %s hook; boss_rush off", what);
        Log(kOwner, message);
        *original = nullptr;
        return false;
    }
    return true;
}

template <typename Fn>
bool BossRushCall(std::uintptr_t game_base, std::uint32_t rva, const unsigned char* prologue,
                  SIZE_T length, Fn* out) {
    if (!PrologueMatches(game_base, rva, prologue, length) &&
        !IsMewjectorHookEntry(game_base, rva)) {
        return false;
    }
    *out = reinterpret_cast<Fn>(game_base + rva);
    return true;
}

void SetupBossRush(std::uintptr_t game_base) {
    g_boss_rush = {};
    SetupRimRing();
    SetupTokenUnlock();
    bool any = false;
    for (int i = 0; i < g_gimmick_rule_count && !any; ++i) {
        any = TextEquals(g_gimmick_rules[i].type, "boss_rush") ||
              TextEquals(g_gimmick_rules[i].type, "rim_ring") ||
              TextEquals(g_gimmick_rules[i].type, "token_unlock") ||
              TextEquals(g_gimmick_rules[i].type, "third_side") ||
              TextEquals(g_gimmick_rules[i].type, "ally_levelup_copy");
    }
    if (!any || !g_install_hook || !g_string_assign || !g_game_string_destroy ||
        !g_original_level_init) {
        if (any) {
            Log(kOwner, "boss_rush: the level load hook or string helpers are missing; boss_rush off");
        }
        return;
    }
    if (!BossRushCall(game_base, kOpenLevelUpRva, kExpectedOpenLevelUpPrologue,
                      sizeof(kExpectedOpenLevelUpPrologue), &g_open_level_up) ||
        !BossRushCall(game_base, kHideMapRva, kExpectedHideMapPrologue,
                      sizeof(kExpectedHideMapPrologue), &g_hide_map) ||
        !BossRushCall(game_base, kShowMapRva, kExpectedShowMapPrologue,
                      sizeof(kExpectedShowMapPrologue), &g_show_map) ||
        !BossRushCall(game_base, kSaveRunRva, kExpectedSaveRunPrologue,
                      sizeof(kExpectedSaveRunPrologue), &g_save_run) ||
        !BossRushCall(game_base, kPostCombatRva, kExpectedPostCombatPrologue,
                      sizeof(kExpectedPostCombatPrologue), &g_post_combat) ||
        !BossRushCall(game_base, kCanLevelUpRva, kExpectedCanLevelUpPrologue,
                      sizeof(kExpectedCanLevelUpPrologue), &g_can_level_up) ||
        !BossRushCall(game_base, kNewWorldRva, kExpectedNewWorldPrologue,
                      sizeof(kExpectedNewWorldPrologue), &g_new_world) ||
        !BossRushCall(game_base, kWorldEntityRva, kExpectedWorldEntityPrologue,
                      sizeof(kExpectedWorldEntityPrologue), &g_world_entity) ||
        !BossRushCall(game_base, kStringCopyRva, kExpectedStringCopyPrologue,
                      sizeof(kExpectedStringCopyPrologue), &g_string_copy) ||
        !BossRushCall(game_base, kTokenGrowRva, kExpectedTokenGrowPrologue,
                      sizeof(kExpectedTokenGrowPrologue), &g_token_grow)) {
        Log(kOwner, "boss_rush: a game function's bytes did not match; boss_rush off");
        return;
    }
    if (!BossRushHook(game_base, kPostFightLevelUpRva, kExpectedPostFightLevelUpPrologue,
                      sizeof(kExpectedPostFightLevelUpPrologue),
                      reinterpret_cast<void*>(&Hook_PostFightLevelUp),
                      reinterpret_cast<void**>(&g_original_post_fight_level_up),
                      "post-fight level-up") ||
        !BossRushHook(game_base, kVictoryRewardsRva, kExpectedVictoryRewardsPrologue,
                      sizeof(kExpectedVictoryRewardsPrologue),
                      reinterpret_cast<void*>(&Hook_VictoryRewards),
                      reinterpret_cast<void**>(&g_original_victory_rewards), "victory reward") ||
        !BossRushHook(game_base, kNodeRefreshRva, kExpectedNodeRefreshPrologue,
                      sizeof(kExpectedNodeRefreshPrologue),
                      reinterpret_cast<void*>(&Hook_NodeRefresh),
                      reinterpret_cast<void**>(&g_original_node_refresh), "map node refresh") ||
        !BossRushHook(game_base, kCombatMessageRva, kExpectedCombatMessagePrologue,
                      sizeof(kExpectedCombatMessagePrologue),
                      reinterpret_cast<void*>(&Hook_CombatMessage),
                      reinterpret_cast<void**>(&g_original_combat_message), "combat message") ||
        !BossRushHook(game_base, kLevelUpdateRva, kExpectedLevelUpdatePrologue,
                      sizeof(kExpectedLevelUpdatePrologue),
                      reinterpret_cast<void*>(&Hook_LevelUpdate),
                      reinterpret_cast<void**>(&g_original_level_update), "level update") ||
        !BossRushHook(game_base, kEnterNodeRva, kExpectedEnterNodePrologue,
                      sizeof(kExpectedEnterNodePrologue),
                      reinterpret_cast<void*>(&Hook_EnterNode),
                      reinterpret_cast<void**>(&g_original_enter_node), "map node enter")) {
        return;
    }
    g_boss_rush.on = true;
    Log(kOwner, "installed boss_rush hooks (map node enter / refresh, level update, rewards, level-ups)");
}
