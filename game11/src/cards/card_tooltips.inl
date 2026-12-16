struct KeywordTooltipEntry {
    GameString name;
    int stacks;
    unsigned char flag;
    unsigned char pad[3];
};
static_assert(sizeof(KeywordTooltipEntry) == 0x28, "keyword entry size");
KeywordCollectFn g_original_keyword_collect = nullptr;
KeywordListInsertFn g_keyword_list_insert = nullptr;
volatile LONG g_logged_card_keywords = 0;
constexpr int kSpawnDatabaseKeywordsOffset = 0xC98;
constexpr int kMaxMissingKeywordLogs = 16;
char g_missing_keyword_logged[kMaxMissingKeywordLogs][kSigilIdSize] = {};
int g_missing_keyword_log_count = 0;

bool TooltipKeywordExists(const char* name) {
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) {
        return true;
    }
    const char* keywords = *slot + kSpawnDatabaseKeywordsOffset;
    static int verified = 0;
    if (verified == 0) {
        verified = GonNodeType(keywords) == 3 &&
                           GonNodeType(GonFieldNode(keywords, "Bleed")) != 0
                       ? 1
                       : -1;
        if (verified < 0) {
            Log(kOwner, "card tooltip: keyword list not readable, missing-sigil check off");
        }
    }
    return verified < 0 || GonNodeType(GonFieldNode(keywords, name)) != 0;
}

void AppendTooltipKeyword(void* list, const char* name) {
    if (!name || !name[0]) {
        return;
    }
    if (!TooltipKeywordExists(name)) {
        for (int i = 0; i < g_missing_keyword_log_count; ++i) {
            if (TextEquals(g_missing_keyword_logged[i], name)) {
                return;
            }
        }
        if (g_missing_keyword_log_count < kMaxMissingKeywordLogs) {
            lstrcpynA(g_missing_keyword_logged[g_missing_keyword_log_count++], name, kSigilIdSize);
            char text[160];
            wsprintfA(text, "card tooltip: sigil %s has no keyword_tooltips entry, box left out",
                      name);
            Log(kOwner, text);
        }
        return;
    }
    KeywordTooltipEntry entry = {};
    if (!InitGameString(&entry.name, name)) {
        return;
    }
    entry.stacks = 1;
    void* end = static_cast<void**>(list)[1];
    g_keyword_list_insert(list, end, &entry);
    FreeGameString(&entry.name);
}

void ClearTooltipKeywords(void* list) {
    char** vector = static_cast<char**>(list);
    char* begin = vector[0];
    char* end = vector[1];
    if (!begin || !g_game_string_destroy) {
        return;
    }
    for (char* entry = begin; entry < end; entry += sizeof(KeywordTooltipEntry)) {
        g_game_string_destroy(entry);
    }
    vector[1] = begin;
}

const DeckCard* TooltipDeckCard(const char* id) {
    CardDeckState* current = CurrentCardDeck();
    if (current) {
        if (current->loaded >= 0 && current->loaded < current->count &&
            TextEquals(current->cards[current->loaded].id, id)) {
            return &current->cards[current->loaded];
        }
        if (current->has_token && TextEquals(current->token.id, id)) {
            return &current->token;
        }
        for (int i = 0; i < current->count; ++i) {
            if (TextEquals(current->cards[i].id, id)) {
                return &current->cards[i];
            }
        }
    }
    for (const CardDeckState& deck : g_card_decks) {
        if (!deck.character) {
            continue;
        }
        for (int i = 0; i < deck.count; ++i) {
            if (TextEquals(deck.cards[i].id, id)) {
                return &deck.cards[i];
            }
        }
    }
    return nullptr;
}

void __fastcall Hook_KeywordCollect(void* db, void* gon, void* list, char top,
                                    void* context) {
    g_original_keyword_collect(db, gon, list, top, context);
    if (top != 1 || context || !gon || !list || !g_keyword_list_insert ||
        !IsReadableAddress(list, 3 * sizeof(void*)) || GonNodeType(gon) != 3 ||
        GonNodeType(GetGonFieldValue(gon, "card_deck")) != 0) {
        return;
    }
    char id[kIdBufSize];
    if (!IsReadableAddress(static_cast<const char*>(gon) + 0x88,
                           sizeof(GameString)) ||
        !StdStringReadValue(static_cast<const char*>(gon) + 0x88, id,
                            sizeof(id))) {
        return;
    }
    const DeckCard* card = TooltipDeckCard(id);
    if (!card && !GonHasField(gon, "card_cost") &&
        GonNodeType(GetGonFieldValue(gon, "card_sigils")) == 0) {
        return;
    }
    ClearTooltipKeywords(list);
    if (card) {
        for (int i = 0; i < card->base_sigil_count; ++i) {
            AppendTooltipKeyword(list, card->base_sigils[i]);
        }
        for (int i = 0; i < card->sigil_count; ++i) {
            AppendTooltipKeyword(list, card->sigils[i]);
        }
    } else {
        char printed[kMaxBaseSigils][kSigilIdSize] = {};
        const int count = ReadGonStringList(gon, "card_sigils", &printed[0][0],
                                            kSigilIdSize, kMaxBaseSigils);
        for (int i = 0; i < count; ++i) {
            AppendTooltipKeyword(list, printed[i]);
        }
    }
    LogOnce(&g_logged_card_keywords, kOwner,
            "card tooltip: keyword boxes set to the card's sigils");
}

void CardDeckBattleEnd(void* character) {
    CardDeckState* deck = FindCardDeck(character, false);
    if (!deck || !deck->battle) {
        return;
    }
    RemoveTemporaryCards(deck);
    SaveCardDeck(deck);
    deck->battle = nullptr;
    deck->loaded = -1;
    deck->hand_count = 0;
    deck->pick_pending = true;
    CardLog("card_deck: battle over, deck saved, card pick pending");
}
