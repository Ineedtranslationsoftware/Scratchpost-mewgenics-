constexpr std::uint32_t kHashSetContainsStrRva = 0x1D8300;
constexpr std::uint32_t kSaveHasFlagRva = 0x22CB70;
constexpr std::uint32_t kSaveSetFlagRva = 0x22CBC0;

constexpr int kDirectorFlagsOffset = 0x38;
constexpr int kDirectorUnlockedBossesVecOffset = 0x158;
constexpr int kDirectorLockedBossesSetOffset = 0x428;
constexpr int kDirectorProgressionPtrOffset = 0x5A8;
constexpr int kDirectorDebugUnlockAllOffset = 0x78D;

constexpr int kProgressionHouseBossesVecOffset = 0x4A0;
constexpr int kProgressionUnlocksVecOffset = 0x648;
constexpr int kProgressionChapterStatsVecOffset = 0x768;
constexpr int kChapterStatStride = 0x58;
constexpr int kChapterStatClearsOffset = 0x48;

using StrContainerContainsFn = bool(__fastcall*)(void* container, GameString* key);
using SaveHasFlagFn = bool(__fastcall*)(void* flags, GameString* key);
using SaveSetFlagFn = void(__fastcall*)(void* flags, GameString* key, std::uint64_t val);

unsigned char* PostCreatorDirector() {
    if (!g_game_base) {
        return nullptr;
    }
    const auto* slot = reinterpret_cast<unsigned char* const*>(g_game_base + kProgressGlobalRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot || !IsReadableAddress(*slot, 0x7D0)) {
        return nullptr;
    }
    return *slot;
}

unsigned char* PostCreatorProgression() {
    unsigned char* director = PostCreatorDirector();
    if (!director || !IsReadableAddress(director + kDirectorProgressionPtrOffset, sizeof(void*))) {
        return nullptr;
    }
    unsigned char* prog = *reinterpret_cast<unsigned char* const*>(director + kDirectorProgressionPtrOffset);
    if (!prog || !IsReadableAddress(prog, 0x7C0)) {
        return nullptr;
    }
    return prog;
}

bool SafeStringVecContains(const unsigned char* base, int vec_offset, const char* text) {
    if (!base || !text || !text[0] || !IsReadableAddress(base + vec_offset, 2 * sizeof(void*))) {
        return false;
    }
    const char* begin = *reinterpret_cast<const char* const*>(base + vec_offset);
    const char* end = *reinterpret_cast<const char* const*>(base + vec_offset + sizeof(void*));
    if (!begin || !end || end < begin || (end - begin) % 0x20 != 0 || (end - begin) > 0x20 * 4096) {
        return false;
    }
    for (const char* p = begin; p < end; p += 0x20) {
        if (IsReadableAddress(p, 0x20) && StdStringEquals(p, text)) {
            return true;
        }
    }
    return false;
}

bool SafeHashSetContains(unsigned char* set_ptr, const char* text) {
    if (!set_ptr || !text || !text[0] || !g_game_base || !IsReadableAddress(set_ptr, 0x40)) {
        return false;
    }
    const std::uint64_t count = *reinterpret_cast<const std::uint64_t*>(set_ptr + 0x10);
    const void* buckets = *reinterpret_cast<const void* const*>(set_ptr + 0x18);
    if (count == 0 || !buckets || !IsReadableAddress(buckets, 16)) {
        return false;
    }
    GameString key;
    if (!InitGameString(&key, text)) {
        return false;
    }
    const bool found = reinterpret_cast<StrContainerContainsFn>(g_game_base + kHashSetContainsStrRva)(set_ptr, &key);
    FreeGameString(&key);
    return found;
}

bool SaveHasFlag(const char* key_text) {
    unsigned char* director = PostCreatorDirector();
    if (!director || !key_text || !key_text[0]) {
        return false;
    }
    GameString key;
    if (!InitGameString(&key, key_text)) {
        return false;
    }
    return reinterpret_cast<SaveHasFlagFn>(g_game_base + kSaveHasFlagRva)(
        director + kDirectorFlagsOffset, &key);
}

void SaveSetFlag(const char* key_text) {
    unsigned char* director = PostCreatorDirector();
    if (!director || !key_text || !key_text[0]) {
        return;
    }
    GameString key;
    if (!InitGameString(&key, key_text)) {
        return;
    }
    reinterpret_cast<SaveSetFlagFn>(g_game_base + kSaveSetFlagRva)(
        director + kDirectorFlagsOffset, &key, 1);
    if (IsWritableAddress(director + 0x360, 1)) {
        director[0x360] = 1;
    }
}

void SaveClearFlag(const char* key_text) {
    unsigned char* director = PostCreatorDirector();
    GameString key;
    if (!director || !SaveHasFlag(key_text) || !InitGameString(&key, key_text)) {
        return;
    }
    reinterpret_cast<SaveSetFlagFn>(g_game_base + kSaveSetFlagRva)(
        director + kDirectorFlagsOffset, &key, 0);
    if (IsWritableAddress(director + 0x360, 1)) {
        director[0x360] = 1;
    }
}

bool SaveHasMapgenFlag(const char* flag_name) {
    if (!flag_name || !flag_name[0]) {
        return false;
    }
    char full[128] = {};
    wsprintfA(full, "mapflag_%s", flag_name);
    return SaveHasFlag(full);
}

bool SaveCompletedChapter(const char* chapter) {
    unsigned char* prog = PostCreatorProgression();
    if (!prog || !chapter || !chapter[0] ||
        !IsReadableAddress(prog + kProgressionChapterStatsVecOffset, 2 * sizeof(void*))) {
        return false;
    }
    const char* begin = *reinterpret_cast<const char* const*>(prog + kProgressionChapterStatsVecOffset);
    const char* end = *reinterpret_cast<const char* const*>(prog + kProgressionChapterStatsVecOffset + sizeof(void*));
    if (!begin || !end || end < begin || (end - begin) % kChapterStatStride != 0 ||
        (end - begin) > kChapterStatStride * 256) {
        return false;
    }
    for (const char* entry = begin; entry < end; entry += kChapterStatStride) {
        if (!IsReadableAddress(entry, kChapterStatStride)) {
            break;
        }
        if (StdStringEquals(entry, chapter)) {
            return *reinterpret_cast<const int*>(entry + kChapterStatClearsOffset) > 0;
        }
    }
    return false;
}

bool SaveCompletedHouseBoss(const char* boss) {
    return SafeStringVecContains(PostCreatorProgression(), kProgressionHouseBossesVecOffset, boss);
}

bool SaveHasAdventureUnlock(const char* unlock_id) {
    return SafeStringVecContains(PostCreatorProgression(), kProgressionUnlocksVecOffset, unlock_id);
}

bool IsBossUnlockedInSave(const char* boss_key) {
    unsigned char* director = PostCreatorDirector();
    if (!director || !boss_key || !boss_key[0]) {
        return true;
    }
    if (director[kDirectorDebugUnlockAllOffset] != 0) {
        return true;
    }
    if (SafeStringVecContains(director, kDirectorUnlockedBossesVecOffset, boss_key)) {
        return true;
    }
    if (SafeHashSetContains(director + kDirectorLockedBossesSetOffset, boss_key)) {
        return false;
    }
    return true;
}

bool g_post_creator_retro_busy = false;
DWORD g_post_creator_last_check_ms = 0;

void CheckPostCreatorRetroactiveUnlock() {
    if (g_post_creator_retro_busy) {
        return;
    }
    const DWORD now = GetTickCount();
    if (g_post_creator_last_check_ms && (now - g_post_creator_last_check_ms) < 500) {
        return;
    }
    g_post_creator_last_check_ms = now;
    if (!PostCreatorDirector() || !PostCreatorProgression()) {
        return;
    }
    if (SaveHasMapgenFlag("REATPostCreator") || SaveHasAdventureUnlock("reat_post_creator")) {
        return;
    }
    if (!SaveCompletedChapter("endoftime")) {
        return;
    }
    g_post_creator_retro_busy = true;
    if (TriggerProgressionUnlockByName("reat_post_creator")) {
        Log(kOwner, "post_creator: existing save already beat The Creator -> fired reat_post_creator");
    }
    g_post_creator_retro_busy = false;
}
