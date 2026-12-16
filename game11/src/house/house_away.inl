constexpr int kAwayMaxEvents = 3;
constexpr int kAwayMaxPoop = 3;
constexpr int kAwayMaxRecords = 24;
constexpr int kAwayBugLines = 8;
constexpr int kAwayEventChance = 50;
constexpr float kAwaySquadBond = 15.0f;
constexpr int kAwayLineSize = 160;
constexpr int kAwayNoteLines = 4;
constexpr ULONGLONG kAwayLookMs = 2000;
constexpr ULONGLONG kAwaySettleMs = 1000;
constexpr ULONGLONG kAwayStaleMs = 5000;
constexpr ULONGLONG kAwayPingMs = 2500;
constexpr ULONGLONG kAwayNoteMs = 12000;

struct AwayRecord {
    int kind;
    int cat_count;
    long long cats[11];
};

struct HouseAway {
    bool loaded;
    char path[MAX_PATH * 2];
    bool active;
    long long day;
    int wins, count;
    AwayRecord records[kAwayMaxRecords];
    char lines[kAwayMaxRecords][kAwayLineSize];
    long long party[kCatTalkMaxParty];
    int party_count;
    bool fighting;
    SoapWorld look;
    const void* look_save;
    ULONGLONG look_tick;
    ULONGLONG home_since, home_tick, retry_tick;
    char ping[kAwayLineSize];
    ULONGLONG ping_until;
    char note[kAwayNoteLines][kAwayLineSize];
    int note_count;
    ULONGLONG note_until;
};
HouseAway g_house_away = {};

void HouseAwayClear() {
    HouseAway& s = g_house_away;
    s.active = false;
    s.wins = s.count = s.party_count = 0;
    s.fighting = false;
}

bool HouseAwaySave() {
    HouseAway& s = g_house_away;
    if (!s.loaded || !s.path[0]) {
        return false;
    }
    static char out[kAwayMaxRecords * (kAwayLineSize + 300) + 512];
    int used = wsprintfA(out, "v1 %d %I64d %d %d %d\r\n", s.active ? 1 : 0, s.day, s.wins, s.count, s.party_count);
    for (int i = 0; i < s.party_count; ++i) {
        used += wsprintfA(out + used, "%I64d\r\n", s.party[i]);
    }
    for (int i = 0; i < s.count; ++i) {
        const AwayRecord& r = s.records[i];
        used += wsprintfA(out + used, "%d %d", r.kind, r.cat_count);
        for (int k = 0; k < r.cat_count; ++k) {
            used += wsprintfA(out + used, " %I64d", r.cats[k]);
        }
        used += wsprintfA(out + used, " %s\r\n", s.lines[i]);
    }
    char temp[MAX_PATH * 2 + 8];
    wsprintfA(temp, "%s.tmp", s.path);
    HANDLE file = CreateFileA(temp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    bool ok = WriteFile(file, out, static_cast<DWORD>(used), &written, nullptr) &&
              written == static_cast<DWORD>(used) && FlushFileBuffers(file);
    CloseHandle(file);
    ok = ok && MoveFileExA(temp, s.path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) {
        DeleteFileA(temp);
        Log(kOwner, "house_away: the run could not be saved; the previous file stays");
    }
    return ok;
}

void HouseAwayParse(const char* text) {
    HouseAway& s = g_house_away;
    HouseAwayClear();
    const char* c = text;
    long long head[5] = {};
    if (!BondWord(&c, "v1")) {
        return;
    }
    for (long long& v : head) {
        if (!BondReadInt(&c, &v)) {
            return;
        }
    }
    if (head[2] < 0 || head[2] > 100000 || head[3] < 0 || head[3] > kAwayMaxRecords || head[4] < 0 ||
        head[4] > kCatTalkMaxParty) {
        return;
    }
    auto next_line = [&]() {
        while (*c && *c != '\n') ++c;
        if (*c) ++c;
    };
    for (int i = 0; i < head[4]; ++i) {
        next_line();
        if (!BondReadInt(&c, &s.party[i]) || s.party[i] <= 0) {
            return;
        }
    }
    for (int i = 0; i < head[3]; ++i) {
        next_line();
        long long v[2] = {};
        AwayRecord& r = s.records[i];
        r = {};
        if (!BondReadInt(&c, &v[0]) || !BondReadInt(&c, &v[1]) || v[0] < kSoapNone || v[0] >= kSoapKindCount ||
            v[1] < 0 || v[1] > 11) {
            return;
        }
        r.kind = static_cast<int>(v[0]);
        r.cat_count = static_cast<int>(v[1]);
        for (int k = 0; k < r.cat_count; ++k) {
            if (!BondReadInt(&c, &r.cats[k]) || r.cats[k] <= 0) {
                return;
            }
        }
        c = BondSkip(c);
        int n = 0;
        while (*c && *c != '\r' && *c != '\n' && n < kAwayLineSize - 1) {
            s.lines[i][n++] = *c++;
        }
        s.lines[i][n] = 0;
    }
    s.day = head[1];
    s.wins = static_cast<int>(head[2]);
    s.count = static_cast<int>(head[3]);
    s.party_count = static_cast<int>(head[4]);
    s.active = head[0] == 1;
}

bool HouseAwayReady() {
    HouseAway& s = g_house_away;
    char path[MAX_PATH * 2];
    if (!SoapSidecarPath(".reat_house_away", path, sizeof(path))) {
        return false;
    }
    if (s.loaded && lstrcmpiA(path, s.path) == 0) {
        return true;
    }
    HouseAwayClear();
    s.loaded = true;
    s.home_since = s.ping_until = s.note_until = 0;
    s.look.cat_count = 0;
    lstrcpynA(s.path, path, sizeof(s.path));
    if (char* text = ReadCardFile(path)) {
        HouseAwayParse(text);
        HeapFree(GetProcessHeap(), 0, text);
    }
    return true;
}

void HouseAwayEventLine(const SoapWorld& w, const SoapProposal& p, char* out, int cap) {
    struct Caption {
        int kind;
        const char* many;
        const wchar_t* many_text;
        const char* one;
        const wchar_t* one_text;
    };
    static const Caption captions[] = {
        {kSoapLearn, "HOUSE_SOAP_LEARN_MENTOR", L"{cat1} spent a stimulating night learning tricks from {cat2}!", "HOUSE_SOAP_LEARN_SOLO", L"{cat1} stayed up all night having a wild epiphany!"},
        {kSoapCatCult, "HOUSE_SOAP_CAT_CULT", L"{cat1} led a midnight ritual in the dark...", "HOUSE_SOAP_CAT_CULT", L"{cat1} led a midnight ritual in the dark..."},
        {kSoapPolyGala, "HOUSE_SOAP_POLY_GALA", L"{cat1} threw a lavish gala for the whole room...", "HOUSE_SOAP_POLY_GALA", L"{cat1} threw a lavish gala for the whole room..."},
        {kSoapCaughtCheat, "HOUSE_SOAP_CAUGHT_CHEAT", L"{cat3} walked in on {cat1} and {cat2} smooching!", "HOUSE_SOAP_CAUGHT_CHEAT", L"{cat3} walked in on {cat1} and {cat2} smooching!"},
        {kSoapCheatPoly, "HOUSE_SOAP_CHEAT_POLY", L"{cat3} walked in on {cat1} and {cat2} smooching...", "HOUSE_SOAP_CHEAT_POLY", L"{cat3} walked in on {cat1} and {cat2} smooching..."},
        {kSoapCliqueExile, "HOUSE_SOAP_CLIQUE_EXILE", L"{cat1}'s clique decided {cat4} doesn't sit with them anymore!", "HOUSE_SOAP_CLIQUE_EXILE", L"{cat1}'s clique decided {cat4} doesn't sit with them anymore!"},
        {kSoapTurfWar, "HOUSE_SOAP_TURF_WAR", L"{cat1}'s crew and {cat4}'s crew collided in a 3v3 Turf War!", "HOUSE_SOAP_TURF_WAR", L"{cat1}'s crew and {cat4}'s crew collided in a 3v3 Turf War!"},
        {kSoapEnemyLover, "HOUSE_SOAP_ENEMY_LOVER", L"{cat1} and {cat2} got into another heated spat in the cozy room...", "HOUSE_SOAP_ENEMY_LOVER", L"{cat1} and {cat2} got into another heated spat in the cozy room..."},
        {kSoapRumorMill, "HOUSE_SOAP_RUMOR_MILL", L"{cat1} started whispering juicy rumors about {cat4}...", "HOUSE_SOAP_RUMOR_MILL", L"{cat1} started whispering juicy rumors about {cat4}..."},
        {kSoapItemGift, "HOUSE_SOAP_ITEM_GIFT", L"{cat1}'s happy clique pooled together a secret stash!", "HOUSE_SOAP_ITEM_GIFT", L"{cat1}'s happy clique pooled together a secret stash!"},
        {kSoapFriendship, "HOUSE_SOAP_FRIENDSHIP", L"{cat1} and {cat2} stayed up all night bonding!", "HOUSE_SOAP_FRIENDSHIP", L"{cat1} and {cat2} stayed up all night bonding!"},
        {kSoapGoodbye, "HOUSE_SOAP_GOODBYE", L"The whole house gathered as {cat1} dramatically marched out!", "HOUSE_SOAP_GOODBYE", L"The whole house gathered as {cat1} dramatically marched out!"},
        {kSoapEnraged, "HOUSE_SOAP_ENRAGED", L"{cat1} snapped from the cramped room chaos!", "HOUSE_SOAP_ENRAGED", L"{cat1} snapped from the cramped room chaos!"},
        {kSoapDepressed, "HOUSE_SOAP_DEPRESSED", L"{cat1} had a rough, lonely night staring at the ceiling...", "HOUSE_SOAP_DEPRESSED", L"{cat1} had a rough, lonely night staring at the ceiling..."},
        {kSoapStyleChange, "HOUSE_SOAP_STYLE", L"{cat1} felt inspired by the fancy room and tried a bold new vibe!", "HOUSE_SOAP_STYLE", L"{cat1} felt inspired by the fancy room and tried a bold new vibe!"},
        {kSoapKittenPile, "HOUSE_EXTRA_KITTEN_PILE", L"{cat1} and {cat2} curled up into a big warm kitten pile.", "HOUSE_EXTRA_KITTEN_PILE", L"{cat1} and {cat2} curled up into a big warm kitten pile."},
        {kSoapMamaBird, "HOUSE_EXTRA_MAMA_BIRD", L"{cat1} brought a fresh bird over to feed {cat2}!", "HOUSE_EXTRA_MAMA_BIRD", L"{cat1} brought a fresh bird over to feed {cat2}!"},
        {kSoapPlayOutside, "HOUSE_EXTRA_PLAY_OUTSIDE_MULTI", L"{cat1} and {cat2} snuck outside to tumble around in the yard.", "HOUSE_EXTRA_PLAY_OUTSIDE", L"{cat1} snuck outside to play in the yard all night."},
        {kSoapZoomies, "HOUSE_EXTRA_ZOOMIES", L"{cat1} got sudden 3 AM zoomies and bounced off every wall!", "HOUSE_EXTRA_ZOOMIES", L"{cat1} got sudden 3 AM zoomies and bounced off every wall!"},
        {kSoapPantryRaid, "HOUSE_EXTRA_PANTRY_RAID", L"{cat1} and {cat2} broke into the pantry in the dark!", "HOUSE_EXTRA_PANTRY_RAID", L"{cat1} and {cat2} broke into the pantry in the dark!"},
        {kSoapSharedGroom, "HOUSE_EXTRA_SHARED_GROOM", L"{cat1} spent the whole night gently grooming {cat2}.", "HOUSE_EXTRA_SHARED_GROOM", L"{cat1} spent the whole night gently grooming {cat2}."},
        {kSoapWarmSpotHog, "HOUSE_EXTRA_WARM_SPOT", L"{cat1} stole the warmest cushion right out from under {cat2}.", "HOUSE_EXTRA_WARM_SPOT", L"{cat1} stole the warmest cushion right out from under {cat2}."},
        {kSoapElderStory, "HOUSE_EXTRA_ELDER_STORY", L"Old {cat1} sat up tall telling long stories to {cat2}.", "HOUSE_EXTRA_ELDER_STORY", L"Old {cat1} sat up tall telling long stories to {cat2}."},
        {kSoapCouchCoins, "HOUSE_EXTRA_COUCH_COINS", L"{cat1} clawed furiously under the sofa cushions all night.", "HOUSE_EXTRA_COUCH_COINS", L"{cat1} clawed furiously under the sofa cushions all night."},
        {kSoapDeadMouse, "HOUSE_EXTRA_DEAD_MOUSE", L"{cat1} proudly dragged a dead mouse over to {cat2}!", "HOUSE_EXTRA_DEAD_MOUSE_SOLO", L"{cat1} proudly dropped a dead mouse right in the middle of the floor!"},
        {kSoapSmallBox, "HOUSE_EXTRA_SMALL_BOX", L"{cat1} and {cat2} tried cramming into one tiny cardboard box.", "HOUSE_EXTRA_SMALL_BOX", L"{cat1} and {cat2} tried cramming into one tiny cardboard box."},
        {kSoapBugHunt, "HOUSE_EXTRA_BUG_HUNT", L"{cat1} and {cat2} chased a huge moth around the ceiling all night!", "HOUSE_EXTRA_BUG_HUNT", L"{cat1} and {cat2} chased a huge moth around the ceiling all night!"},
        {kSoapTrashDiver, "HOUSE_EXTRA_TRASH_DIVER", L"{cat1} dived headfirst into a pile of household junk!", "HOUSE_EXTRA_TRASH_DIVER", L"{cat1} dived headfirst into a pile of household junk!"},
        {kSoapWindowWatch, "HOUSE_EXTRA_WINDOW_WATCH", L"{cat1} and {cat2} sat quietly by the window watching shadows outside.", "HOUSE_EXTRA_WINDOW_WATCH", L"{cat1} and {cat2} sat quietly by the window watching shadows outside."},
        {kSoapMidnightChorus, "HOUSE_EXTRA_CHORUS", L"{cat1} started howling at 2 AM and the whole room joined in!", "HOUSE_EXTRA_CHORUS", L"{cat1} started howling at 2 AM and the whole room joined in!"},
        {kSoapHairball, "HOUSE_EXTRA_HAIRBALL", L"{cat1} spent ten minutes dramatically hacking up a giant hairball.", "HOUSE_EXTRA_HAIRBALL", L"{cat1} spent ten minutes dramatically hacking up a giant hairball."},
        {kSoapMirrorFight, "HOUSE_EXTRA_MIRROR_FIGHT", L"{cat1} spotted their own reflection and puffed up ready to fight!", "HOUSE_EXTRA_MIRROR_FIGHT", L"{cat1} spotted their own reflection and puffed up ready to fight!"},
        {kSoapStrayWindow, "HOUSE_EXTRA_STRAY_WINDOW", L"A wandering stray peeked through the window at {cat1}.", "HOUSE_EXTRA_STRAY_WINDOW", L"A wandering stray peeked through the window at {cat1}."},
        {kSoapBurglar, "HOUSE_EXTRA_BURGLAR", L"A shady stray broke into the house in the middle of the night!", "HOUSE_EXTRA_BURGLAR", L"A shady stray broke into the house in the middle of the night!"},
        {kSoapMutationSurge, "HOUSE_EXTRA_MUTATION_SURGE", L"Something strange hummed under the floorboards all night...", "HOUSE_EXTRA_MUTATION_SURGE", L"Something strange hummed under the floorboards all night..."},
        {kSoapPurrClinic, "HOUSE_EXTRA_PURR_CLINIC", L"{cat1} and the room purred in harmony around the wounded all night.", "HOUSE_EXTRA_PURR_CLINIC", L"{cat1} and the room purred in harmony around the wounded all night."},
        {kSoapAlleySmuggler, "HOUSE_EXTRA_ALLEY_SMUGGLER", L"{cat1} snuck out to the alley carrying 15 of your coins...", "HOUSE_EXTRA_ALLEY_SMUGGLER", L"{cat1} snuck out to the alley carrying 15 of your coins..."},
        {kSoapMindSwap, "HOUSE_EXTRA_MIND_SWAP", L"{cat1} and {cat2} had the exact same weird dream at once...", "HOUSE_EXTRA_MIND_SWAP", L"{cat1} and {cat2} had the exact same weird dream at once..."},
    };
    out[0] = 0;
    for (const Caption& c : captions) {
        if (c.kind != p.kind) {
            continue;
        }
        wchar_t names[4][64] = {};
        static wchar_t text[kCatTalkTextCapacity];
        for (int i = 0; i < 4 && i < p.cat_count; ++i) {
            SoapCatWideName(w.cats[p.cats[i]].id, names[i], 64);
        }
        const bool many = p.cat_count >= 2;
        SoapFormatCaption(many ? c.many : c.one, many ? c.many_text : c.one_text, names[0], names[1], names[2], names[3],
                          L"", text, kCatTalkTextCapacity);
        NightLogCleanText(text, static_cast<SIZE_T>(lstrlenW(text)), out, cap);
        return;
    }
}

void HouseAwayText(const char* key, long long cat, char* out, int cap) {
    wchar_t name[64] = {};
    static wchar_t text[kCatTalkTextCapacity];
    if (cat > 0) {
        SoapCatWideName(cat, name, 64);
    }
    SoapFormatCaption(key, L"", name, L"", L"", L"", L"", text, kCatTalkTextCapacity);
    NightLogCleanText(text, static_cast<SIZE_T>(lstrlenW(text)), out, cap);
}

bool HouseAwayKeepsForNight(int kind) {
    return kind == kSoapEscape || kind == kSoapEscapeReturn || kind == kSoapTransition || kind == kSoapManyMeows ||
           kind == kSoapHeIsComing;
}

void HouseAwayLook(void* house) {
    HouseAway& s = g_house_away;
    if (!house || !SoapGatherWorld(house, s.look)) {
        s.look.cat_count = 0;
        return;
    }
    s.look_save = PostCreatorProgression();
    s.look_tick = GetTickCount64();
}

void HouseAwayStayHome(const CatTalkParty& party, SoapWorld& w) {
    const SoapWorld& look = g_house_away.look;
    w = look;
    w.cat_count = 0;
    for (int r = 0; r < w.room_count; ++r) {
        w.rooms[r].cat_count = 0;
    }
    for (int i = 0; i < look.cat_count; ++i) {
        SoapCat c = look.cats[i];
        bool away = false;
        for (std::uint32_t k = 0; k < party.count; ++k) {
            away = away || static_cast<long long>(party.cats[k]) == c.id;
        }
        c.cat = nullptr;
        c.data = away ? nullptr : SoapCatData(c.id);
        if (!c.data || c.data[kCatDataDeadOffset] || SoapIsCatEscaped(c.id) || MoundIsHibernating(c.data)) {
            continue;
        }
        SoapRoom& room = w.rooms[c.room_idx];
        room.cat_indices[room.cat_count++] = w.cat_count;
        w.cats[w.cat_count++] = c;
    }
}

void HouseAwayPlan(const CatTalkParty& party) {
    HouseAway& s = g_house_away;
    HouseAwayClear();
    static SoapWorld w;
    HouseAwayStayHome(party, w);
    const HouseSoapState& soap = g_house_soap;
    static SoapProposal by_kind[kSoapKindCount];
    bool has_kind[kSoapKindCount] = {};
    int weight = 0;
    if (soap.on && soap.ready && g_setting_house_soap_opera && soap.chance > 0 && w.cat_count > 0) {
        SoapGatherProposals(w, by_kind, has_kind);
    }
    for (int k = 0; k < kSoapKindCount; ++k) {
        has_kind[k] = has_kind[k] && !HouseAwayKeepsForNight(k) && !MoundSoapProposalBlocked(w, by_kind[k]) &&
                      !MoundBreedingSoapBlocked(w, by_kind[k]);
        weight += has_kind[k] ? by_kind[k].chance_pct : 0;
    }
    const int chance = kAwayEventChance * soap.chance / 75;
    for (int events = 0; w.cat_count > 0 && s.count < kAwayMaxRecords; ++s.count) {
        AwayRecord& r = s.records[s.count];
        char* line = s.lines[s.count];
        r = {};
        r.kind = kSoapNone;
        line[0] = 0;
        if (events < kAwayMaxEvents && weight > 0 && static_cast<int>(SoapRoll(100)) < chance) {
            int at = static_cast<int>(SoapRoll(static_cast<unsigned int>(weight)));
            int kind = 0;
            while (!has_kind[kind] || at >= by_kind[kind].chance_pct) {
                at -= has_kind[kind] ? by_kind[kind].chance_pct : 0;
                ++kind;
            }
            const SoapProposal& p = by_kind[kind];
            r.kind = kind;
            for (int i = 0; i < p.cat_count && i < 11; ++i) {
                r.cats[r.cat_count++] = w.cats[p.cats[i]].id;
            }
            HouseAwayEventLine(w, p, line, kAwayLineSize);
            has_kind[kind] = false;
            weight -= p.chance_pct;
            ++events;
        } else {
            char key[32];
            wsprintfA(key, "CAT_AWAY_BUG_%d", static_cast<int>(SoapRoll(kAwayBugLines)) + 1);
            HouseAwayText(key, w.cats[SoapRoll(static_cast<unsigned int>(w.cat_count))].id, line, kAwayLineSize);
        }
    }
    for (std::uint32_t k = 0; k < party.count && s.party_count < kCatTalkMaxParty; ++k) {
        s.party[s.party_count++] = static_cast<long long>(party.cats[k]);
    }
    s.day = SoapCurrentDay();
    s.active = true;
    s.home_since = 0;
}

void HouseAwayLeaving() {
    if (!g_setting_house_enabled) return;
    if (g_radio.house && HouseScreenUp()) {
        HouseAwayLook(g_radio.house);
    }
}

void HouseAwayLeft() {
    if (!g_setting_house_enabled) return;
    HouseAway& s = g_house_away;
    if (!HouseAwayReady()) {
        return;
    }
    const bool had = s.active;
    HouseAwayClear();
    const auto* director = PostCreatorDirector();
    CatTalkParty party = {};
    if (director) {
        party = ReadCatTalkParty(director + kCatTalkPartyOffset);
    }
    if (!BondsReady() || !party.count || !s.look.cat_count || s.look_save != PostCreatorProgression()) {
        if (had) HouseAwaySave();
        return;
    }
    HouseAwayPlan(party);
    if (!HouseAwaySave()) {
        HouseAwayClear();
        return;
    }
    char line[120];
    wsprintfA(line, "house_away: the party left, %d lines planned", s.count);
    Log(kOwner, line);
}

void HouseAwayTurn(void* character) {
    if (!g_setting_house_enabled) return;
    if (character) {
        g_house_away.fighting = true;
    }
}

void HouseAwayVictory() {
    if (!g_setting_house_enabled) return;
    HouseAway& s = g_house_away;
    if (!s.fighting) {
        return;
    }
    s.fighting = false;
    if (!CatBondsWanted() || !HouseAwayReady() || !s.active) {
        return;
    }
    ++s.wins;
    if (!HouseAwaySave()) {
        --s.wins;
        return;
    }
    if (s.wins <= s.count && s.lines[s.wins - 1][0]) {
        lstrcpynA(s.ping, s.lines[s.wins - 1], sizeof(s.ping));
        s.ping_until = GetTickCount64() + kAwayPingMs;
    }
}

const SoapCat* HouseAwayFind(const SoapWorld& w, long long id) {
    for (int i = 0; i < w.cat_count && id > 0; ++i) {
        if (w.cats[i].id == id) {
            return w.cats[i].bond_idx >= 0 ? &w.cats[i] : nullptr;
        }
    }
    return nullptr;
}

bool HouseAwayHappens(const SoapWorld& w, const AwayRecord& r, char* out, int cap) {
    SoapProposal p = {};
    p.kind = r.kind;
    for (int i = 0; i < r.cat_count; ++i) {
        int at = -1;
        for (int c = 0; c < w.cat_count && at < 0; ++c) {
            at = w.cats[c].id == r.cats[i] ? c : -1;
        }
        if (at < 0) {
            return false;
        }
        p.cats[p.cat_count++] = at;
    }
    if (p.cat_count == 0) {
        return false;
    }
    p.room_idx = w.cats[p.cats[0]].room_idx;
    static SoapAwayText text;
    text = {};
    g_soap_away = &text;
    const bool happened = SoapExecuteProposal(nullptr, w, p);
    g_soap_away = nullptr;
    if (happened) {
        NightLogCleanText(text.after, static_cast<SIZE_T>(lstrlenW(text.after)), out, cap);
    }
    return happened;
}

int HouseAwayPoop(void* house, const SoapWorld& w, int piles) {
    int rooms[32], count = 0, made = 0;
    for (int r = 0; r < w.room_count; ++r) {
        if (w.rooms[r].cat_count > 0) {
            rooms[count++] = r;
        }
    }
    void* litterbox = MoundSewersGrid(house, 1);
    void* throne = MoundSewersGrid(house, 3);
    for (int i = 0; i < piles && count > 0 && g_house_class.original_poop; ++i) {
        void* room = w.rooms[rooms[SoapRoll(static_cast<unsigned int>(count))]].grid;
        if (room == litterbox) {
            continue;
        }
        Hook_RoomPoop(throne ? throne : room);
        ++made;
    }
    return made;
}

void HouseAwaySettle(void* house) {
    HouseAway& s = g_house_away;
    static SoapWorld w;
    if (!SoapGatherWorld(house, w)) {
        return;
    }
    s.active = false;
    if (!HouseAwaySave()) {
        s.active = true;
        s.retry_tick = GetTickCount64() + kAwayStaleMs;
        return;
    }
    const int done = s.wins < s.count ? s.wins : s.count;
    int events = 0, squad = 0;
    s.note_count = 0;
    for (int i = 0; i < done; ++i) {
        char line[kAwayLineSize] = {};
        if (s.records[i].kind == kSoapNone || !HouseAwayHappens(w, s.records[i], line, sizeof(line))) {
            continue;
        }
        ++events;
        if (line[0] && s.note_count < kAwayNoteLines - 1) {
            lstrcpynA(s.note[s.note_count++], line, kAwayLineSize);
        }
        if (!SoapGatherWorld(house, w)) {
            break;
        }
    }
    auto find = [&](long long id) {
        for (int c = 0; c < w.cat_count; ++c) {
            if (w.cats[c].id == id) return w.cats[c].bond_idx;
        }
        return -1;
    };
    for (int i = 0; i < s.party_count; ++i) {
        for (int j = i + 1; j < s.party_count; ++j) {
            const int a = find(s.party[i]), b = find(s.party[j]);
            if (a >= 0 && b >= 0) {
                BondAdd(a, b, kAwaySquadBond);
                ++squad;
            }
        }
    }
    CatBondsSave();
    const int want = s.wins / 2 < kAwayMaxPoop ? s.wins / 2 : kAwayMaxPoop;
    const int piles = HouseAwayPoop(house, w, want);
    if (piles > 0) {
        HouseAwayText(piles > 1 ? "CAT_AWAY_POOP_MANY" : "CAT_AWAY_POOP", 0, s.note[s.note_count], kAwayLineSize);
        s.note_count += s.note[s.note_count][0] ? 1 : 0;
    }
    for (int i = 0; i < done && s.note_count < kAwayNoteLines; ++i) {
        if (s.records[i].kind == kSoapNone && s.lines[i][0]) {
            lstrcpynA(s.note[s.note_count++], s.lines[i], kAwayLineSize);
        }
    }
    s.note_until = s.note_count > 0 ? GetTickCount64() + kAwayNoteMs : 0;
    char line[160];
    wsprintfA(line, "house_away: back after %d wins: %d events, %d poop, %d squad pairs closer", s.wins, events, piles,
              squad);
    Log(kOwner, line);
    HouseAwayClear();
}

void HouseAwayHouseUpdate(void* house, long long day) {
    HouseAway& s = g_house_away;
    if (!house || !BondsReady() || !HouseScreenUp() || !HouseAwayReady()) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (!s.home_since || now - s.home_tick > kAwaySettleMs) {
        s.home_since = now;
    }
    s.home_tick = now;
    s.fighting = false;
    if (s.active && day < s.day) {
        HouseAwayClear();
        HouseAwaySave();
    } else if (s.active && s.wins > 0 && now - s.home_since >= kAwaySettleMs && now >= s.retry_tick) {
        HouseAwaySettle(house);
    } else if (s.active && s.wins == 0 && now - s.home_since >= kAwayStaleMs) {
        HouseAwayClear();
        HouseAwaySave();
    }
    if (!s.active && now - s.look_tick >= kAwayLookMs) {
        HouseAwayLook(house);
    }
}

bool HouseAwayTest() {
    HouseAway& s = g_house_away;
    if (!g_radio.house || !HouseScreenUp() || !BondsReady() || !HouseAwayReady() || s.active) {
        return false;
    }
    HouseAwayLook(g_radio.house);
    if (s.look_save != PostCreatorProgression() || s.look.cat_count == 0) {
        return false;
    }
    HouseAwayPlan(CatTalkParty{});
    s.wins = 6;
    return true;
}

bool HouseAwayUiVisible() {
    const HouseAway& s = g_house_away;
    const ULONGLONG now = GetTickCount64();
    return (now < s.ping_until && !HouseScreenUp()) || (now < s.note_until && HouseScreenUp() && !NpcMapOpen());
}

void DrawHouseAway(int width, int height) {
    const HouseAway& s = g_house_away;
    const GameView v = GameViewBox(width, height);
    const float k = v.w / 1280.0f;
    const ULONGLONG now = GetTickCount64();
    auto fade = [&](ULONGLONG until) {
        const ULONGLONG left = until - now;
        return left < 500 ? static_cast<float>(left) / 500.0f : 1.0f;
    };
    if (!HouseScreenUp()) {
        const float alpha = fade(s.ping_until);
        const float w = GameFontWidth(s.ping, 14.0f * k) + 34.0f * k, h = 32.0f * k;
        const float x = v.x + 16.0f * k, y = v.y + 16.0f * k;
        if (const auto* img = FindOverlayImage("ui/general/house_ui_card.png")) {
            OverlayImagePart(img, 2.0f / 3.0f, 0.0f, 1.0f, 1.0f, x, y, w, h, WithAlpha(kOverviewWhite, alpha));
        }
        GameFontText(x + w * 0.5f, y + h * 0.5f, 14.0f * k, s.ping, WithAlpha(kOverviewInk, alpha), true);
        return;
    }
    const float alpha = fade(s.note_until);
    char title[kAwayLineSize] = {};
    static wchar_t wide[kCatTalkTextCapacity];
    if (ResolveCatTalkText("@CAT_AWAY_TITLE", wide)) {
        NightLogCleanText(wide, static_cast<SIZE_T>(lstrlenW(wide)), title, sizeof(title));
    }
    float w = GameFontWidth(title, 19.0f * k);
    for (int i = 0; i < s.note_count; ++i) {
        const float line = GameFontWidth(s.note[i], 14.0f * k);
        w = line > w ? line : w;
    }
    w += 56.0f * k;
    const float h = (62.0f + 24.0f * s.note_count) * k;
    const float x = v.x + (v.w - w) * 0.5f, y = v.y + 70.0f * k;
    if (const auto* img = FindOverlayImage("ui/general/house_panel.png")) {
        OverlayImagePart(img, 0.0f, 0.0f, 1.0f, 1.0f, x, y, w, h, WithAlpha(kOverviewWhite, alpha));
    }
    GameFontText(x + w * 0.5f, y + 26.0f * k, 19.0f * k, title, WithAlpha(kOverviewInk, alpha), true);
    for (int i = 0; i < s.note_count; ++i) {
        GameFontText(x + w * 0.5f, y + (54.0f + 24.0f * i) * k, 14.0f * k, s.note[i], WithAlpha(kOverviewInk, alpha), true);
    }
}
