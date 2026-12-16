struct FxTile {
    bool ok;
    float x, y;
    int grid_w, grid_h;
};
constexpr int kCardSoundBattle = 0;
constexpr int kCardSoundPick = 1;

constexpr int kMaxCardDecks = 8;
constexpr int kMaxDeckCards = 128;
constexpr int kMaxHandCards = 128;
constexpr int kCardHandPageSize = 8;
constexpr int kCatDataCatIdOffset = 0xC48;
constexpr std::uint32_t kStringsDatabaseRva = 0x14024A0;

constexpr std::uint32_t kSpawnDatabaseRva = 0x1404970;

constexpr int kMaxCardSigils = 4;
constexpr int kMaxBaseSigils = 3;
constexpr int kGainedSigilBit = 1 << kMaxBaseSigils;
constexpr int kSigilIdSize = 48;
constexpr int kMaxCardTags = 6;
constexpr int kCardTagSize = 24;

struct DeckCard {
    void* node;
    char id[kIdBufSize];
    char name[32];
    char caption[16];
    int uses_left;
    int cost;
    int cost_kind;
    int base_uses;
    bool has_stats;
    int attack;
    int attack_max;
    int health;
    char sigils[kMaxCardSigils][kSigilIdSize];
    int sigil_count;
    char base_sigils[kMaxBaseSigils][kSigilIdSize];
    int base_sigil_count;
    char tags[kMaxCardTags][kCardTagSize];
    int tag_count;
    bool temporary;
    unsigned char random_mask;
    bool merged;
    char random_origin[kSigilIdSize];
    bool repeatable;
    unsigned char attack_from;
    bool ouroboros;
    int counter;
    int transform_after;
    const void* transform_node;
    int sacrifice_lives;
    const void* toggle_on;
    const void* toggle_off;
    int ouroboros_attack;
    int ouroboros_health;
    bool chime;
    const void* chime_keeper;
    bool unsacrificable;
    const void* out_of_cards;
    int base_attack;
    int base_attack_max;
    int base_health;
};
constexpr unsigned char kAttackHalfBones = 1;
constexpr unsigned char kAttackSpilledBlood = 2;
constexpr unsigned char kAttackMirror = 3;
constexpr unsigned char kAttackHandCards = 4;
constexpr unsigned char kAttackBell = 5;

struct CardDeckState {
    void* character;
    const void* gon;
    const void* rabbit_node;
    const void* bee_node;
    void* battle;
    long long cat_id;
    int bones;
    int blood;
    int count;
    DeckCard cards[kMaxDeckCards];
    int hand[kMaxHandCards];
    int hand_count;
    bool hand_initialized;
    bool drawn_this_turn;
    bool played_this_battle[kMaxDeckCards];
    bool starter_given;
    int loaded;
    int played_this_turn;
    int per_turn;
    DeckCard sacrifice;
    bool has_sacrifice;
    bool sacrificed_this_turn;
    int sacrifices_this_turn;
    int morsel_attack;
    int morsel_health;
    int starvations;
    int ouroboros;
    DeckCard token;
    bool has_token;
    int token_max;
    int tokens_drawn;
    bool pick_pending;
    bool unlimited_uses;
    bool hoard_pending;
    int hoard_extra;
    char next_play_sigil[kSigilIdSize];
};
constexpr int kLoadedSacrifice = -2;
constexpr int kLoadedToken = -3;
CardDeckState g_card_decks[kMaxCardDecks] = {};
bool g_card_menu_open = false;
int g_card_menu_selected = 0;
ULONG g_card_seed = 0;
volatile LONG g_card_deck_logs = 0;
volatile LONG g_logged_card_deck_non_cat = 0;

void CardLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_card_deck_logs) <= 1000) {
        Log(kOwner, text);
    }
}

int CardRandom(int n) {
    if (n <= 1) {
        return 0;
    }
    if (!g_card_seed) {
        g_card_seed = GetTickCount() | 1;
    }
    g_card_seed = g_card_seed * 1103515245u + 12345u;
    return static_cast<int>((g_card_seed >> 16) % static_cast<ULONG>(n));
}

int CardGonInt(const void* gon, const char* name, int minimum, int maximum,
               int fallback) {
    int value = fallback;
    return ReadGonSignedInt(gon, name, minimum, maximum, &value) ? value
                                                                 : fallback;
}

void SaveCardDeck(const CardDeckState* deck);
void RemoveTemporaryCards(CardDeckState* deck);

void SaveMissedBattleEnd(CardDeckState* deck) {
    if (!deck || !deck->battle || !deck->gon || !deck->cat_id) {
        return;
    }
    RemoveTemporaryCards(deck);
    SaveCardDeck(deck);
    deck->battle = nullptr;
    deck->loaded = -1;
    deck->hand_count = 0;
    CardLog("card_deck: a battle ended without the leaving-battle save; its card uses saved now");
}

CardDeckState* FindCardDeck(void* character, bool create) {
    if (!character) {
        return nullptr;
    }
    CardDeckState* free_slot = nullptr;
    for (CardDeckState& deck : g_card_decks) {
        if (deck.character == character) {
            return &deck;
        }
        if (!deck.character && !free_slot) {
            free_slot = &deck;
        }
    }
    if (!create) {
        return nullptr;
    }
    if (!free_slot) {
        void* battle = ReadBattleKey(character);
        for (CardDeckState& deck : g_card_decks) {
            if (deck.battle != battle) {
                free_slot = &deck;
                break;
            }
        }
    }
    if (!free_slot) {
        free_slot = &g_card_decks[0];
    }
    SaveMissedBattleEnd(free_slot);
    MemoryZeroBytes(free_slot, sizeof(*free_slot));
    free_slot->character = character;
    free_slot->loaded = -1;
    return free_slot;
}

long long CardCatIdQuiet(void* character);
void BuildCardDeck(CardDeckState* deck, void* battle);
void CardBoonBattleStart(CardDeckState* deck);

void NoteCardDeckHolder(void* ability) {
    void* owner = AbilityCaster(ability);
    if (!owner || !IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                                     sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    const long long cat_id = CardCatIdQuiet(owner);
    if (!cat_id) {
        LogOnce(&g_logged_card_deck_non_cat, kOwner,
                "card_deck: ignored a deck ability on a unit that is not a cat");
        return;
    }
    CardDeckState* deck = FindCardDeck(owner, true);
    if (!deck) {
        return;
    }
    if (deck->gon != gon) {
        deck->gon = gon;
        deck->battle = nullptr;
    }
    void* battle = ReadBattleKey(owner);
    if (battle && deck->battle != battle) {
        for (CardDeckState& other : g_card_decks) {
            if (&other != deck && other.character && other.cat_id == cat_id) {
                deck->pick_pending = deck->pick_pending || other.pick_pending;
                MemoryZeroBytes(&other, sizeof(other));
            }
        }
        BuildCardDeck(deck, battle);
        CardBoonBattleStart(deck);
    }
}

long long CardCatIdQuiet(void* character) {
    const char* cat_data =
        static_cast<const char*>(ShieldUnitCatData(character));
    if (!cat_data || !IsReadableAddress(cat_data + kCatDataCatIdOffset,
                                        sizeof(long long))) {
        return 0;
    }
    return *reinterpret_cast<const long long*>(cat_data + kCatDataCatIdOffset);
}

long long CardCatId(void* character) {
    const char* cat_data =
        static_cast<const char*>(ShieldUnitCatData(character));
    if (!cat_data || !IsReadableAddress(cat_data + kCatDataCatIdOffset,
                                        sizeof(long long))) {
        CardLog("card_deck: cat id: no cat data for the unit");
        return 0;
    }
    return *reinterpret_cast<const long long*>(cat_data + kCatDataCatIdOffset);
}

bool CardSavePath(char* out, int cap) {
    char root[MAX_PATH];
    const DWORD length = GetEnvironmentVariableA("APPDATA", root, MAX_PATH);
    if (length == 0 || length > MAX_PATH - 64) {
        return false;
    }
    char pattern[MAX_PATH * 2];
    wsprintfA(pattern, "%s\\Glaiel Games\\Mewgenics\\*", root);
    WIN32_FIND_DATAA user = {};
    HANDLE users = FindFirstFileA(pattern, &user);
    if (users == INVALID_HANDLE_VALUE) {
        return false;
    }
    FILETIME newest = {};
    bool found = false;
    do {
        if (!(user.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
            user.cFileName[0] == '.') {
            continue;
        }
        char saves[MAX_PATH * 2];
        wsprintfA(saves, "%s\\Glaiel Games\\Mewgenics\\%s\\saves\\*campaign0?.sav",
                  root, user.cFileName);
        WIN32_FIND_DATAA save = {};
        HANDLE files = FindFirstFileA(saves, &save);
        if (files == INVALID_HANDLE_VALUE) {
            continue;
        }
        do {
            const int n = lstrlenA(save.cFileName);
            if (n < 4 || lstrcmpiA(save.cFileName + n - 4, ".sav") != 0) {
                continue;
            }
            if (!found || CompareFileTime(&save.ftLastWriteTime, &newest) > 0) {
                char path[MAX_PATH * 2];
                wsprintfA(path, "%s\\Glaiel Games\\Mewgenics\\%s\\saves\\%s.reat_cards",
                          root, user.cFileName, save.cFileName);
                if (lstrlenA(path) < cap) {
                    lstrcpyA(out, path);
                    newest = save.ftLastWriteTime;
                    found = true;
                }
            }
        } while (FindNextFileA(files, &save));
        FindClose(files);
    } while (FindNextFileA(users, &user));
    FindClose(users);
    return found;
}

char* ReadCardFile(const char* path) {
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return nullptr;
    }
    const DWORD size = GetFileSize(file, nullptr);
    char* text = size < (1u << 22)
                     ? static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size + 1))
                     : nullptr;
    DWORD read = 0;
    if (text && !ReadFile(file, text, size, &read, nullptr)) {
        read = 0;
    }
    CloseHandle(file);
    if (text) {
        text[read] = 0;
    }
    return text;
}

const char* FindCardLine(const char* text, long long cat_id) {
    char prefix[32];
    wsprintfA(prefix, "%I64d ", cat_id);
    const int n = lstrlenA(prefix);
    for (const char* line = text; line && *line;) {
        if (MemoryEquals(line, prefix, n)) {
            return line + n;
        }
        while (*line && *line != '\n') {
            ++line;
        }
        if (*line) {
            ++line;
        }
    }
    return nullptr;
}

bool LoadSavedDeck(CardDeckState* deck) {
    char path[MAX_PATH * 2];
    if (!deck->cat_id || !CardSavePath(path, sizeof(path))) {
        return false;
    }
    char* text = ReadCardFile(path);
    const char* line = text ? FindCardLine(text, deck->cat_id) : nullptr;
    if (!line) {
        if (text) {
            HeapFree(GetProcessHeap(), 0, text);
        }
        return false;
    }
    DeckCard saved[kMaxDeckCards];
    int count = 0;
    while (*line && *line != '\r' && *line != '\n' && count < kMaxDeckCards) {
        while (*line == ' ') {
            ++line;
        }
        if (MemoryEquals(line, "bones=", 6)) {
            line += 6;
            deck->bones = 0;
            while (*line >= '0' && *line <= '9') {
                deck->bones = deck->bones * 10 + (*line++ - '0');
            }
            continue;
        }
        if (MemoryEquals(line, "ouroboros=", 10)) {
            line += 10;
            deck->ouroboros = 0;
            while (*line >= '0' && *line <= '9') {
                deck->ouroboros = deck->ouroboros * 10 + (*line++ - '0');
            }
            continue;
        }
        if (MemoryEquals(line, "starter_given=", 14)) {
            line += 14;
            deck->starter_given = *line == '1';
            if (*line == '0' || *line == '1') ++line;
            continue;
        }
        char id[kIdBufSize];
        int n = 0;
        while (*line && *line != ':' && *line != ' ' && *line != '\r' &&
               *line != '\n' && n < kIdBufSize - 1) {
            id[n++] = *line++;
        }
        id[n] = 0;
        int uses = 0;
        if (*line == ':') {
            ++line;
            while (*line >= '0' && *line <= '9') {
                uses = uses * 10 + (*line++ - '0');
            }
        }
        int counter = 0;
        if (*line == '#') {
            ++line;
            while (*line >= '0' && *line <= '9') {
                counter = counter * 10 + (*line++ - '0');
            }
        }
        bool merged = false;
        if (*line == '!') {
            merged = true;
            ++line;
        }
        char sigils[kMaxCardSigils][kSigilIdSize] = {};
        int sigil_count = 0;
        if (*line == ':') {
            ++line;
            while (*line && *line != ' ' && *line != '\r' && *line != '\n') {
                int k = 0;
                while (*line && *line != '+' && *line != ' ' && *line != '\r' &&
                       *line != '\n') {
                    if (k < kSigilIdSize - 1 && sigil_count < kMaxCardSigils) {
                        sigils[sigil_count][k++] = *line;
                    }
                    ++line;
                }
                if (k > 0 && sigil_count < kMaxCardSigils) {
                    ++sigil_count;
                }
                if (*line == '+') {
                    ++line;
                }
            }
        }
        while (*line && *line != ' ' && *line != '\r' && *line != '\n') {
            ++line;
        }
        bool matched = false;
        for (int i = 0; n > 0 && uses > 0 && i < deck->count; ++i) {
            if (TextEquals(deck->cards[i].id, id)) {
                saved[count] = deck->cards[i];
                saved[count].uses_left = uses;
                saved[count].counter = counter;
                saved[count].merged = merged;
                saved[count].sigil_count = sigil_count;
                for (int s = 0; s < sigil_count; ++s) {
                    lstrcpynA(saved[count].sigils[s], sigils[s], kSigilIdSize);
                }
                ++count;
                matched = true;
                break;
            }
        }
        const void* generated_node = nullptr;
        if (TextEquals(id, "REATNecroSummonRabbit")) {
            generated_node = deck->rabbit_node;
        } else if (TextEquals(id, "REATNecroSummonBee")) {
            generated_node = deck->bee_node;
        }
        if (!matched && uses > 0 && generated_node && count < kMaxDeckCards) {
            DeckCard& generated = saved[count++];
            MemoryZeroBytes(&generated, sizeof(generated));
            generated.node = const_cast<void*>(generated_node);
            lstrcpynA(generated.id, id, sizeof(generated.id));
            generated.uses_left = uses;
            generated.counter = counter;
            generated.merged = merged;
            generated.sigil_count = sigil_count;
            for (int s = 0; s < sigil_count; ++s) {
                lstrcpynA(generated.sigils[s], sigils[s], kSigilIdSize);
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, text);
    for (int i = 0; i < count; ++i) {
        deck->cards[i] = saved[i];
    }
    deck->count = count;
    return true;
}

void SaveCardDeck(const CardDeckState* deck) {
    char path[MAX_PATH * 2];
    if (!deck->cat_id) {
        CardLog("card_deck: cat id not found, deck not saved");
        return;
    }
    if (!CardSavePath(path, sizeof(path))) {
        CardLog("card_deck: no campaign save found, deck not saved");
        return;
    }
    {
        char text[MAX_PATH * 2 + 32];
        wsprintfA(text, "card_deck: saving to %s", path);
        CardLog(text);
    }
    char* old_text = ReadCardFile(path);
    const SIZE_T cap = (old_text ? lstrlenA(old_text) : 0) +
                       kMaxDeckCards * (kIdBufSize + 16 + kMaxCardSigils * kSigilIdSize) + 64;
    char* out = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, cap));
    if (!out) {
        if (old_text) {
            HeapFree(GetProcessHeap(), 0, old_text);
        }
        return;
    }
    SIZE_T used = 0;
    char prefix[32];
    wsprintfA(prefix, "%I64d ", deck->cat_id);
    const int prefix_length = lstrlenA(prefix);
    for (const char* line = old_text; line && *line;) {
        const char* end = line;
        while (*end && *end != '\n') {
            ++end;
        }
        if (*end) {
            ++end;
        }
        if (!MemoryEquals(line, prefix, prefix_length)) {
            MemoryCopyBytes(out + used, line, end - line);
            used += end - line;
        }
        line = end;
    }
    if (old_text) {
        HeapFree(GetProcessHeap(), 0, old_text);
    }
    MemoryCopyBytes(out + used, prefix, prefix_length);
    used += prefix_length;
    used += wsprintfA(out + used, "bones=%d ", deck->bones);
    used += wsprintfA(out + used, "starter_given=%d ", deck->starter_given ? 1 : 0);
    if (deck->ouroboros > 0) {
        used += wsprintfA(out + used, "ouroboros=%d ", deck->ouroboros);
    }
    for (int i = 0; i < deck->count; ++i) {
        const DeckCard& card = deck->cards[i];
        if (card.uses_left <= 0 || card.temporary) {
            continue;
        }
        used += wsprintfA(out + used, "%s:%d", card.id, card.uses_left);
        if (card.counter > 0) {
            used += wsprintfA(out + used, "#%d", card.counter);
        }
        if (card.merged) {
            out[used++] = '!';
        }
        for (int s = 0; s < card.sigil_count; ++s) {
            const bool rolled = (card.random_mask & (kGainedSigilBit << s)) != 0;
            used += wsprintfA(out + used, "%s%s", s == 0 ? ":" : "+",
                              rolled ? card.random_origin : card.sigils[s]);
        }
        out[used++] = ' ';
    }
    out[used++] = '\r';
    out[used++] = '\n';
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, out, static_cast<DWORD>(used), &written, nullptr);
        CloseHandle(file);
    } else {
        CardLog("card_deck: could not write the deck file");
    }
    HeapFree(GetProcessHeap(), 0, out);
}

void CardDisplayName(const char* id, char* out, int cap);
void CompactCardName(char* name);
void BuildCardAcronym(const char* name, char* out, int cap);
const void* AbilityDefinitionGon(const char* id);

void LookupCardName(DeckCard* card) {
    CardDisplayName(card->id, card->name, sizeof(card->name));
    BuildCardAcronym(card->name,card->caption,sizeof(card->caption));
    StringsLookupFn lookup = g_original_strings_lookup;
    if (!lookup && g_game_base &&
        PrologueMatches(g_game_base, kStringsLookupRva,
                        kExpectedStringsLookupPrologue,
                        sizeof(kExpectedStringsLookupPrologue))) {
        lookup = reinterpret_cast<StringsLookupFn>(g_game_base + kStringsLookupRva);
    }
    if (!lookup) {
        return;
    }
    char key[kIdBufSize + 16];
    int n = wsprintfA(key, "ABILITY_%s", card->id);
    for (int i = 8; i < n; ++i) {
        if (key[i] >= 'a' && key[i] <= 'z') {
            key[i] = static_cast<char>(key[i] - 'a' + 'A');
        }
    }
    lstrcatA(key, "_NAME");
    const void* definition = AbilityDefinitionGon(card->id);
    const void* meta = definition ? GonFieldNode(definition, "meta") : nullptr;
    char meta_key[kIdBufSize] = {};
    if (meta && ReadGonFieldString(meta, "name", meta_key, sizeof(meta_key)) && meta_key[0]) {
        lstrcpynA(key, meta_key, sizeof(key));
    }
    GameString game_key;
    if (!InitGameString(&game_key, key)) {
        return;
    }
    struct WideString {
        union {
            wchar_t inline_text[8];
            wchar_t* heap;
        };
        unsigned long long size;
        unsigned long long capacity;
    } text = {};
    lookup(reinterpret_cast<void*>(g_game_base + kStringsDatabaseRva), &text,
           &game_key);
    FreeGameString(&game_key);
    const wchar_t* w = text.capacity >= 8 ? text.heap : text.inline_text;
    if (!w || text.size == 0 || text.size > 200) {
        return;
    }
    bool same_as_key = text.size == static_cast<unsigned long long>(lstrlenA(key));
    for (unsigned long long i = 0; same_as_key && i < text.size; ++i) {
        same_as_key = w[i] == static_cast<wchar_t>(key[i]);
    }
    if (same_as_key) {
        return;
    }
    char name[32];
    int length = 0;
    for (unsigned long long i = 0; i < text.size && length < 31; ++i) {
        const wchar_t c = w[i];
        if (c >= 32 && c < 128) {
            name[length++] = static_cast<char>(c);
        }
    }
    name[length] = 0;
    CompactCardName(name);
    if (length == 0) {
        return;
    }
    lstrcpynA(card->name, name, sizeof(card->name));
    BuildCardAcronym(card->name,card->caption,sizeof(card->caption));
}

int LeadingNumber(const char* text) {
    int value = 0;
    while (*text == ' ') {
        ++text;
    }
    while (*text >= '0' && *text <= '9' && value < 10000) {
        value = value * 10 + (*text++ - '0');
    }
    return value;
}
