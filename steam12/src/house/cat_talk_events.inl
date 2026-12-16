constexpr std::uint32_t kCatHouseTextContextRva = 0xBD750;
constexpr unsigned char kExpectedCatHouseTextContextPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr std::uint32_t kCatTalkStartHouseBossRva = 0x3C6620;
constexpr unsigned char kExpectedCatTalkStartHouseBossPrologue[] = {
    0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x53, 0x55, 0x56, 0x57, 0x41, 0x56,
};

constexpr std::uint32_t kHouseFightFirstCatReturnRva = 0x1F5348;
constexpr std::uint32_t kHouseFightSecondCatReturnRva = 0x1F5366;
constexpr std::uint32_t kHouseFightWinnerReturnRva = 0x1F570F;
constexpr std::uint32_t kHouseFightFirstDeathReturnRva = 0x1F5DAD;
constexpr std::uint32_t kHouseFightSecondDeathReturnRva = 0x1F6096;
constexpr int kCatTalkPartyOffset = 0x5B8;
constexpr int kCatTalkHouseBossNameOffset = 0x458;
constexpr int kCatTalkHouseBossDaysOffset = 0x478;
constexpr int kCatTalkDayOffset = 0x580;
constexpr int kCatTalkMaxParty = 6;

using CatHouseTextContextFn = void(__fastcall*)(void* cat, void* name);
void CatBondsNightFight(std::uint64_t a, std::uint64_t b);
void CatBondsNightWin(std::uint64_t winner, std::uint64_t loser);
void CatBondsNightKill(std::uint64_t killer, std::uint64_t victim);
using CatTalkStartHouseBossFn = void(__fastcall*)(void* director, void* boss, const void* party);
CatHouseTextContextFn g_original_cat_house_text_context = nullptr;
CatTalkStartHouseBossFn g_original_cat_talk_start_house_boss = nullptr;

struct CatTalkReaction {
    std::uint64_t cat;
    std::int64_t day;
    CatTalkEvent kind;
};
struct CatTalkParty {
    std::uint64_t cats[kCatTalkMaxParty];
    std::uint32_t count;
};
struct CatTalkHouseBoss {
    CatTalkParty party;
    int before;
    std::int64_t day;
    bool started;
    bool cleared;
    std::uint64_t spoken[512];
    int spoken_count;
};
CatTalkReaction g_cat_talk_reactions[512] = {};
int g_cat_talk_reaction_next = 0;
std::uint64_t g_house_fight_pair[2] = {};
CatTalkHouseBoss g_cat_talk_boss = {};
const void* g_cat_talk_save = nullptr;

std::int64_t CatTalkDay() {
    std::int64_t day = 0;
    ReadAt(PostCreatorDirector(), kCatTalkDayOffset, &day);
    return day;
}

void CatTalkCheckSave() {
    const void* save = PostCreatorProgression();
    if (save && save != g_cat_talk_save) {
        g_cat_talk_save = save;
        std::memset(g_cat_talk_reactions, 0, sizeof(g_cat_talk_reactions));
        g_cat_talk_boss = {};
        g_house_fight_pair[0] = g_house_fight_pair[1] = 0;
        g_cat_talk_reaction_next = 0;
    }
}

std::uint64_t CatTalkDataId(const void* data) {
    std::uint64_t id = 0;
    ReadAt(data, kCatDataCatIdOffset, &id);
    return id;
}

bool CatTalkEventIsFight(CatTalkEvent kind) {
    return kind == CatTalkEvent::Won || kind == CatTalkEvent::Lost ||
           kind == CatTalkEvent::Tie || kind == CatTalkEvent::Kill;
}

void QueueCatTalkEvent(std::uint64_t id, CatTalkEvent kind) {
    if (!id || !HouseCatTalkEnabled()) {
        return;
    }
    CatTalkCheckSave();
    const std::int64_t day = CatTalkDay();
    for (CatTalkReaction& queued : g_cat_talk_reactions) {
        if (queued.cat == id &&
            (queued.kind == kind || (CatTalkEventIsFight(queued.kind) && CatTalkEventIsFight(kind)))) {
            queued = {id, day, kind};
            return;
        }
    }
    g_cat_talk_reactions[g_cat_talk_reaction_next] = {id, day, kind};
    g_cat_talk_reaction_next = (g_cat_talk_reaction_next + 1) % _countof(g_cat_talk_reactions);
}

void QueueCatTalkBirth(void* child, void* parent_a, void* parent_b) {
    unsigned char dead = 1;
    if (HouseCatTalkEnabled() && ReadAt(child, 0x7AC, &dead) && !dead) {
        QueueCatTalkEvent(CatTalkDataId(parent_a), CatTalkEvent::Birth);
        QueueCatTalkEvent(CatTalkDataId(parent_b), CatTalkEvent::Birth);
    }
}

CatTalkParty ReadCatTalkParty(const void* array) {
    const void* ids = nullptr;
    CatTalkParty party = {};
    if (!ReadAt(array, 4, &party.count) || party.count > kCatTalkMaxParty ||
        !ReadAt(array, 8, &ids) || !party.count ||
        !IsReadableAddress(ids, party.count * sizeof(party.cats[0]))) {
        return {};
    }
    std::memcpy(party.cats, ids, party.count * sizeof(party.cats[0]));
    return party;
}

void QueueCatTalkRunStart() {
    if (!HouseCatTalkEnabled()) {
        return;
    }
    const auto* director = PostCreatorDirector();
    if (!director) {
        return;
    }
    const CatTalkParty party = ReadCatTalkParty(director + kCatTalkPartyOffset);
    for (std::uint32_t i = 0; i < party.count; ++i) {
        QueueCatTalkEvent(party.cats[i], CatTalkEvent::RunStart);
    }
}

void HouseNightTextContext(const void* cat, std::uintptr_t caller);
void HouseClassNightWin(std::uint64_t winner, std::uint64_t loser);
void MoundRingNightWin(std::uint64_t winner, std::uint64_t loser);

void __fastcall Hook_CatHouseTextContext(void* cat, void* name) {
    const std::uintptr_t caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base;
    g_original_cat_house_text_context(cat, name);
    HouseNightTextContext(cat, caller);
    switch (caller) {
        case kHouseFightFirstCatReturnRva:
            CatTalkCheckSave();
            g_house_fight_pair[0] = CatTalkDataId(cat);
            g_house_fight_pair[1] = 0;
            break;
        case kHouseFightSecondCatReturnRva:
            g_house_fight_pair[1] = CatTalkDataId(cat);
            QueueCatTalkEvent(g_house_fight_pair[0], CatTalkEvent::Tie);
            QueueCatTalkEvent(g_house_fight_pair[1], CatTalkEvent::Tie);
            CatBondsNightFight(g_house_fight_pair[0], g_house_fight_pair[1]);
            break;
        case kHouseFightWinnerReturnRva: {
            const std::uint64_t winner = CatTalkDataId(cat);
            if (winner && (winner == g_house_fight_pair[0] || winner == g_house_fight_pair[1])) {
                QueueCatTalkEvent(winner, CatTalkEvent::Won);
                QueueCatTalkEvent(g_house_fight_pair[winner == g_house_fight_pair[0] ? 1 : 0],
                                  CatTalkEvent::Lost);
                CatBondsNightWin(winner, g_house_fight_pair[winner == g_house_fight_pair[0] ? 1 : 0]);
                const auto loser = g_house_fight_pair[winner == g_house_fight_pair[0] ? 1 : 0];
                HouseClassNightWin(winner, loser);
                MoundRingNightWin(winner, loser);
            }
            break;
        }
        case kHouseFightFirstDeathReturnRva:
        case kHouseFightSecondDeathReturnRva: {
            const std::uint64_t victim = CatTalkDataId(cat);
            if (victim && (victim == g_house_fight_pair[0] || victim == g_house_fight_pair[1])) {
                QueueCatTalkEvent(g_house_fight_pair[victim == g_house_fight_pair[0] ? 1 : 0],
                                  CatTalkEvent::Kill);
                CatBondsNightKill(g_house_fight_pair[victim == g_house_fight_pair[0] ? 1 : 0], victim);
            }
            break;
        }
    }
}

int CatTalkHouseBossCount() {
    const void* progression = PostCreatorProgression();
    std::uintptr_t begin = 0, end = 0;
    if (!ReadAt(progression, kProgressionHouseBossesVecOffset, &begin) ||
        !ReadAt(progression, kProgressionHouseBossesVecOffset + 8, &end) ||
        end < begin || (end - begin) % 0x20 != 0 || end - begin > 0x10000) {
        return -1;
    }
    return static_cast<int>((end - begin) / 0x20);
}

void __fastcall Hook_CatTalkStartHouseBoss(void* director, void* boss, const void* party) {
    CatTalkCheckSave();
    g_cat_talk_boss = {};
    g_cat_talk_boss.party = ReadCatTalkParty(party);
    g_cat_talk_boss.before = CatTalkHouseBossCount();
    g_cat_talk_boss.started = g_cat_talk_boss.party.count != 0 && g_cat_talk_boss.before >= 0;
    g_original_cat_talk_start_house_boss(director, boss, party);
}

CatTalkEvent CatTalkHouseBossEvent(std::uint64_t id) {
    CatTalkHouseBoss& boss = g_cat_talk_boss;
    const std::int64_t day = CatTalkDay();
    if (boss.started && !boss.cleared && CatTalkHouseBossCount() > boss.before) {
        boss.cleared = true;
        boss.day = day;
    }
    if (boss.cleared && day >= boss.day && day - boss.day <= 1) {
        for (int i = 0; i < boss.spoken_count; ++i) {
            if (boss.spoken[i] == id) {
                return CatTalkEvent::None;
            }
        }
        if (boss.spoken_count >= _countof(boss.spoken)) {
            return CatTalkEvent::None;
        }
        boss.spoken[boss.spoken_count++] = id;
        for (std::uint32_t i = 0; i < boss.party.count; ++i) {
            if (boss.party.cats[i] == id) {
                return CatTalkEvent::BossReturn;
            }
        }
        return CatTalkEvent::BossHome;
    }
    std::uint64_t name_size = 0;
    int days = -1;
    const void* progression = PostCreatorProgression();
    if (ReadAt(progression, kCatTalkHouseBossNameOffset + 0x10, &name_size) && name_size &&
        ReadAt(progression, kCatTalkHouseBossDaysOffset, &days) && days == 0) {
        return CatTalkEvent::BossBefore;
    }
    return CatTalkEvent::None;
}

CatTalkEvent HouseUrgentTalkEvent(std::uint64_t id, std::uint64_t roll);

CatTalkEvent CatTalkNextEvent(std::uint64_t id, const void* data, std::uint64_t roll) {
    CatTalkCheckSave();
    CatTalkReaction* pending = nullptr;
    const std::int64_t day = CatTalkDay();
    for (CatTalkReaction& queued : g_cat_talk_reactions) {
        if (queued.cat == id && day >= queued.day &&
            (queued.kind == CatTalkEvent::RunStart || day - queued.day <= 1) &&
            (!pending || queued.day > pending->day ||
             (queued.day == pending->day && queued.kind > pending->kind))) {
            pending = &queued;
        }
    }
    if (pending) {
        const CatTalkEvent kind = pending->kind;
        *pending = {};
        return kind;
    }
    const CatTalkEvent boss = CatTalkHouseBossEvent(id);
    if (boss != CatTalkEvent::None) {
        return boss;
    }
    std::uint64_t flags = 0;
    if (ReadAt(data, 0xBF8, &flags) && (flags & 4)) {
        return CatTalkEvent::Starving;
    }
    const CatTalkEvent urgent = HouseUrgentTalkEvent(id, roll);
    if (urgent != CatTalkEvent::None) {
        return urgent;
    }
    const auto* cat = static_cast<const char*>(data);
    if (cat && (StdStringEquals(cat + 0x960, "Paranoia") ||
                StdStringEquals(cat + 0x988, "Paranoia"))) {
        return CatTalkEvent::Paranoia;
    }
    return CatTalkEvent::None;
}

bool CatTalkFightCallSitesMatch(std::uintptr_t base) {
    constexpr std::uint32_t returns[] = {
        kHouseFightFirstCatReturnRva, kHouseFightSecondCatReturnRva, kHouseFightWinnerReturnRva,
        kHouseFightFirstDeathReturnRva, kHouseFightSecondDeathReturnRva,
    };
    for (const auto caller : returns) {
        unsigned char opcode = 0;
        std::int32_t displacement = 0;
        const auto* image = reinterpret_cast<const void*>(base);
        if (!ReadAt(image, caller - 5, &opcode) || opcode != 0xE8 ||
            !ReadAt(image, caller - 4, &displacement) || caller + displacement != kCatHouseTextContextRva) {
            return false;
        }
    }
    return true;
}

void InstallCatTalkEventHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    void* original = nullptr;
    if (CatTalkFightCallSitesMatch(game_base) &&
        (PrologueMatches(game_base, kCatHouseTextContextRva, kExpectedCatHouseTextContextPrologue,
                         sizeof(kExpectedCatHouseTextContextPrologue)) ||
         IsMewjectorHookEntry(game_base, kCatHouseTextContextRva)) &&
        api.install_hook(kCatHouseTextContextRva, 0, reinterpret_cast<void*>(&Hook_CatHouseTextContext),
                         &original, 30, kOwner) && original && IsExecutableAddress(original, 16)) {
        g_original_cat_house_text_context = reinterpret_cast<CatHouseTextContextFn>(original);
    } else {
        Log(kOwner, "cat_talk: house fight reactions unavailable");
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kCatTalkStartHouseBossRva, kExpectedCatTalkStartHouseBossPrologue,
                         sizeof(kExpectedCatTalkStartHouseBossPrologue)) ||
         IsMewjectorHookEntry(game_base, kCatTalkStartHouseBossRva)) &&
        api.install_hook(kCatTalkStartHouseBossRva, 0, reinterpret_cast<void*>(&Hook_CatTalkStartHouseBoss),
                         &original, 30, kOwner) && original && IsExecutableAddress(original, 16)) {
        g_original_cat_talk_start_house_boss = reinterpret_cast<CatTalkStartHouseBossFn>(original);
    } else {
        Log(kOwner, "cat_talk: house boss party tracking unavailable");
    }
}
