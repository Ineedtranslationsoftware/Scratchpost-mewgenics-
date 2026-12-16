bool AddTemporaryHandCard(CardDeckState* deck, const DeckCard& source);
void RegisterSigilFxUnit(void* unit, const char* sigil);

char g_extra_play_sigil[kSigilIdSize] = {};
ULONGLONG g_extra_play_sigil_tick = 0;

void* DeckBonusAbility(CardDeckState* deck) {
    void* owner = deck ? deck->character : nullptr;
    return owner && IsReadableAddress(static_cast<char*>(owner) + 0xE0, sizeof(void*))
               ? *reinterpret_cast<void**>(static_cast<char*>(owner) + 0xE0)
               : nullptr;
}

bool DeckHasLoadedCard(const CardDeckState* deck) {
    return deck && deck->loaded >= 0 && deck->loaded < deck->count;
}

void RefreshPlayedCards(CardDeckState* deck, bool add_use) {
    int back = 0;
    for (int i = 0; i < deck->count; ++i) {
        if (!deck->played_this_battle[i] || deck->cards[i].temporary) {
            continue;
        }
        deck->played_this_battle[i] = false;
        if (add_use) {
            ++deck->cards[i].uses_left;
        }
        if (deck->cards[i].uses_left > 0) {
            ++back;
        }
    }
    char text[96];
    wsprintfA(text, "ability_refresh_cards: %d played cards back in the draw pile", back);
    CardLog(text);
}

void DupeLoadedCard(CardDeckState* deck, bool keep) {
    if (!DeckHasLoadedCard(deck)) {
        CardLog("ability_dupe_loaded: no card in the bonus slot");
        return;
    }
    const DeckCard source = deck->cards[deck->loaded];
    if (!keep) {
        AddTemporaryHandCard(deck, source);
        return;
    }
    if (deck->count >= kMaxDeckCards || deck->hand_count >= kMaxHandCards) {
        CardLog("ability_dupe_loaded: deck or hand full");
        return;
    }
    DeckCard& card = deck->cards[deck->count];
    card = source;
    card.temporary = false;
    card.uses_left = 1;
    deck->played_this_battle[deck->count] = false;
    deck->hand[deck->hand_count++] = deck->count;
    ++deck->count;
    char text[96];
    wsprintfA(text, "ability_dupe_loaded: %s copied into the deck", card.id);
    CardLog(text);
}

void HandToCards(CardDeckState* deck, const void* node) {
    const int had = deck->hand_count;
    for (int i = 0; i < deck->hand_count; ++i) {
        const int card = deck->hand[i];
        if (card >= 0 && card < deck->count) {
            deck->played_this_battle[card] = true;
        }
    }
    deck->hand_count = 0;
    g_card_menu_selected = 0;
    int added = 0;
    for (int i = 0; i < had; ++i) {
        if (AddTemporaryHandCardFromNode(deck, node)) {
            ++added;
        }
    }
    char text[96];
    wsprintfA(text, "ability_hand_to_card: %d cards discarded, %d added", had, added);
    CardLog(text);
}

void ConsumeNextCardSigil(CardDeckState* deck, const DeckCard* card, ULONGLONG play_tick) {
    if (!deck || !deck->next_play_sigil[0]) {
        return;
    }
    char sigil[kSigilIdSize];
    lstrcpynA(sigil, deck->next_play_sigil, kSigilIdSize);
    deck->next_play_sigil[0] = 0;
    constexpr int kMaxRolled = 64;
    static char pool[kMaxRolled][kSigilIdSize];
    const void* gon = AbilityDefinitionGon(sigil);
    const int n = gon ? ReadGonStringList(gon, "sigil_random_from", pool[0], kSigilIdSize,
                                          kMaxRolled)
                      : 0;
    if (n > 0) {
        int options[kMaxRolled];
        int count = 0;
        for (int i = 0; i < n; ++i) {
            if (!card || !CardHasSigil(*card, pool[i])) {
                options[count++] = i;
            }
        }
        if (count > 0) {
            lstrcpynA(sigil, pool[options[CardRandom(count)]], kSigilIdSize);
        }
    }
    lstrcpynA(g_extra_play_sigil, sigil, kSigilIdSize);
    g_extra_play_sigil_tick = play_tick;
    char text[128];
    wsprintfA(text, "ability_next_card_sigil: this play's summon gets %s", sigil);
    CardLog(text);
}

void ApplyExtraPlaySigil(void* unit, const LastCardCast& last) {
    if (!g_extra_play_sigil[0] || g_extra_play_sigil_tick != last.tick) {
        return;
    }
    RegisterSigilFxUnit(unit, g_extra_play_sigil);
    ApplySigilToUnit(unit, g_extra_play_sigil);
    ApplySigilKeywords(unit, g_extra_play_sigil, last.battle);
    ApplyDeckSigilKeywords(unit, g_extra_play_sigil, last);
    g_extra_play_sigil[0] = 0;
    CardLog("ability_next_card_sigil: sigil given to the summon");
}

struct CardTossPending {
    CardDeckState* deck;
    void* battle;
    BoardPosition tile;
    int card;
};
CardTossPending g_card_toss = {};

void RunCardToss(std::uintptr_t) {
    CardTossPending pending = g_card_toss;
    g_card_toss.deck = nullptr;
    CardDeckState* deck = pending.deck;
    void* owner = deck ? deck->character : nullptr;
    if (!owner || deck->battle != pending.battle || ReadBattleKey(owner) != pending.battle ||
        deck->loaded != pending.card || !DeckHasLoadedCard(deck) || !g_game_base) {
        CardLog("ability_toss_loaded: dropped (card or owner no longer there)");
        return;
    }
    const DeckCard& card = deck->cards[pending.card];
    void* ability = DeckBonusAbility(deck);
    if (!ability || !AbilityHasId(ability, card.id)) {
        CardLog("ability_toss_loaded: the card is not in the bonus slot");
        return;
    }
    void* occupant = FindCharacterAtPosition(owner, pending.tile);
    if (occupant) {
        CardLog("ability_toss_loaded: tile taken, card stays in the bonus slot");
        return;
    }
    void* owner_object = FindCharacterTacticsObject(owner);
    BoardPosition owner_tile = {0, 0};
    if (owner_object) {
        ReadTacticsPosition(owner_object, &owner_tile);
    }
    const int dx = pending.tile.x - owner_tile.x;
    const int dy = pending.tile.y - owner_tile.y;
    BoardPosition facing = {0, 0};
    if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) {
        facing.x = dx < 0 ? -1 : 1;
    } else {
        facing.y = dy < 0 ? -1 : 1;
    }
    alignas(16) unsigned char action[0x88] = {};
    *reinterpret_cast<int*>(action + 0x00) = 2;
    *reinterpret_cast<void**>(action + 0x08) = ability;
    *reinterpret_cast<std::uint64_t*>(action + 0x10) = PackBoardPosition(pending.tile);
    *reinterpret_cast<std::uint64_t*>(action + 0x18) = PackBoardPosition(facing);
    *reinterpret_cast<void**>(action + 0x20) = owner;
    if (IsReadableAddress(static_cast<char*>(owner) - 8, sizeof(void*))) {
        *reinterpret_cast<void**>(action + 0x28) =
            *reinterpret_cast<void**>(static_cast<char*>(owner) - 8);
    }
    action[0x30] = 1;
    auto do_action = reinterpret_cast<CharacterDoActionFn>(g_game_base + kCharacterDoActionRva);
    do_action(owner, action, true);
    char text[96];
    wsprintfA(text, deck->loaded == pending.card ? "ability_toss_loaded: %s did not go off"
                                                 : "ability_toss_loaded: %s played on the tile",
              card.id);
    CardLog(text);
}

void CardSpellsOnTrigger(const void* ability, void* caster, CardDeckState* deck,
                         const void* turn_action) {
    if (!deck || !deck->battle || deck->battle != ReadBattleKey(caster) ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon) {
        return;
    }
    if (ReadGonBool(gon, "ability_refresh_cards", false)) {
        RefreshPlayedCards(deck, ReadGonBool(gon, "ability_refresh_add_use", false));
    }
    char text[kSigilIdSize] = {};
    if (ReadGonFieldString(gon, "ability_dupe_loaded", text, sizeof(text)) && text[0]) {
        DupeLoadedCard(deck, lstrcmpiA(text, "keep") == 0);
    }
    const void* to_card = GetGonFieldValue(gon, "ability_hand_to_card");
    if (GonNodeType(to_card) != 0) {
        HandToCards(deck, to_card);
    }
    text[0] = 0;
    if (ReadGonFieldString(gon, "ability_next_card_sigil", text, sizeof(text)) && text[0]) {
        lstrcpynA(deck->next_play_sigil, text, kSigilIdSize);
        CardLog("ability_next_card_sigil: waiting for the next card played");
    }
    BoardPosition tile;
    if (ReadGonBool(gon, "ability_toss_loaded", false) && DeckHasLoadedCard(deck) && turn_action &&
        IsReadableAddress(static_cast<const char*>(turn_action) + 0x10, sizeof(std::uint64_t)) &&
        ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(
                              static_cast<const char*>(turn_action) + 0x10),
                          &tile)) {
        g_card_toss = {deck, deck->battle, tile, deck->loaded};
        if (!QueueGameCallback(caster, &RunCardToss, 0)) {
            g_card_toss.deck = nullptr;
            CardLog("ability_toss_loaded: could not queue the toss");
        }
    }
}

bool CardSpellBlocked(void* ability, void* caster) {
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (!keywords->card_toss && !keywords->card_dupe) {
        return false;
    }
    CardDeckState* deck = FindCardDeck(caster, false);
    if (!deck || !deck->battle || deck->battle != ReadBattleKey(caster) ||
        !DeckHasLoadedCard(deck)) {
        return true;
    }
    if (keywords->card_toss) {
        void* bonus = DeckBonusAbility(deck);
        return !bonus || CardCostBlocked(bonus, caster);
    }
    return false;
}
