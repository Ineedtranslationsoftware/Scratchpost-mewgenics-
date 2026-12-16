void SpawnCurrencyFxFrom(const CardDeckState* deck, int kind, int amount, void* unit,
                         bool quiet = false);
void NoteLastHit(void* target, void* source);

void ClassItemOnTrigger(const void* ability, void* caster, CardDeckState* deck) {
    if (!IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon) {
        return;
    }
    MutateCasterParts(gon, caster);
    MirrorBoardAroundMiddle(gon, caster);
    if (!deck || !deck->battle || deck->battle != ReadBattleKey(caster)) {
        return;
    }
    const void* add = GetGonFieldValue(gon, "ability_add_card");
    if (GonNodeType(add) != 0) {
        CardLog(AddTemporaryHandCardFromNode(deck, add)
                    ? "ability_add_card: card put in the hand"
                    : "ability_add_card: no room or no such card");
    }
    int amount = 0;
    if (ReadGonSignedInt(gon, "ability_add_blood", 1, 99, &amount)) {
        deck->blood += amount;
        SpawnCurrencyFxFrom(deck, 2, amount, caster);
        char text[64];
        wsprintfA(text, "ability_add_blood: +%d, %d blood now", amount, deck->blood);
        CardLog(text);
    }
    if (ReadGonSignedInt(gon, "ability_add_bones", 1, 99, &amount)) {
        deck->bones += amount;
        SpawnCurrencyFxFrom(deck, 1, amount, caster);
        char text[64];
        wsprintfA(text, "ability_add_bones: +%d, %d bones now", amount, deck->bones);
        CardLog(text);
    }
    if (ReadGonBool(gon, "ability_search_deck", false) && CardsInDrawPile(deck) > 0) {
        QueueDeckSearch(deck);
        QueueCardSound("REATCardOpen", kCardSoundBattle);
        CardLog("ability_search_deck: hand menu shows the draw pile");
    }
}

void DukeOnSacrifice(void* caster, void* target, const void* ability);

void CardDeckOnTrigger(const void* ability, void* caster,
                       const void* turn_action) {
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (keywords->blood_value > 0) {
        if (keywords->blood_spawn) {
            ClearBloodFloor(caster);
        }
        RegisterBloodUnit(caster, keywords->blood_value);
        if (keywords->blood_spawn) {
            ApplyCardSigils(caster);
        }
        return;
    }
    if (keywords->starvation_mark) {
        StarvationArrived(caster);
        return;
    }
    PayCardCost(ability, caster);
    CardDeckState* deck = FindCardDeck(caster, false);
    CardSpellsOnTrigger(ability, caster, deck, turn_action);
    ClassItemOnTrigger(ability, caster, deck);
    if (keywords->card_deck) {
        if (deck && deck->battle && deck->battle == ReadBattleKey(caster)) {
            g_card_menu_open = true;
            g_card_menu_selected = 0;
            QueueCardSound("REATCardOpen", kCardSoundBattle);
            CardLog("card_deck: deck used, hand opened");
        }
        return;
    }
    if (keywords->give_sigil[0] && deck && deck->battle &&
        deck->battle == ReadBattleKey(caster)) {
        GiveCardSigil(deck, keywords);
    }
    if (keywords->sacrifice_blood && deck && deck->battle &&
        deck->battle == ReadBattleKey(caster)) {
        void* target = TurnActionTargetUnit(caster, turn_action);
        if (keywords->only_sacrificable_beyond > 0 && !IsEscrybaSacrificeTarget(caster, target)) {
            return;
        }
        g_last_sacrificed_unit = target;
        g_last_sacrificed_tick = GetTickCount64();
        NoteLastHit(target, caster);
        MarkTouchOfDeathSacrifice(target);
        SigilUnitSacrificed(target);
        SummonSacrificed(target);
        MorselOnSacrificed(target, deck);
        DukeOnSacrifice(caster, target, ability);
        if (target && IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                                        sizeof(void*))) {
            const void* ability_gon = *reinterpret_cast<const void* const*>(
                static_cast<const char*>(ability) + 0x28);
            void* force = ability_gon
                              ? GetGonFieldValue(ability_gon, "sacrifice_force_ability")
                              : nullptr;
            if (GonNodeType(force) != 0) {
                QueueSacrificeForceCast(caster, target, deck->battle, force);
            }
        }
        ++deck->sacrifices_this_turn;
        int value = target ? BloodValueOf(target, deck->battle) : 0;
        if (value <= 0) {
            value = 1;
        }
        deck->blood += value;
        QueueCardSound("REATSacrifice", kCardSoundBattle);
        SpawnCurrencyFxFrom(deck, 2, value, target, true);
        SigilFxFire(target, "sigil_blood");
        deck->sacrificed_this_turn = true;
        if (deck->loaded == kLoadedSacrifice) {
            deck->loaded = -1;
        }
        char text[64];
        wsprintfA(text, "card_deck: sacrificed for %d blood, %d blood now",
                  value, deck->blood);
        CardLog(text);
        return;
    }
    if (!deck || deck->loaded == -1 ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                           sizeof(void*))) {
        return;
    }
    const char* gon = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(ability) + 0x28);
    char id[kIdBufSize];
    if (!gon || !IsReadableAddress(gon + 0x88, sizeof(GameString)) ||
        !StdStringReadValue(gon + 0x88, id, sizeof(id))) {
        return;
    }
    if (deck->loaded == kLoadedToken) {
        if (!deck->has_token ||
            !TextEquals(id, deck->token.id)) {
            return;
        }
        deck->loaded = -1;
        g_last_card_cast.deck = deck;
        g_last_card_cast.card = kLastCardToken;
        g_last_card_cast.battle = deck->battle;
        g_last_card_cast.tick = GetTickCount64();
        ConsumeNextCardSigil(deck, nullptr, g_last_card_cast.tick);
        CardLog("card_deck: cast drawn Squirrel");
        return;
    }
    if (deck->loaded < 0 || deck->loaded >= deck->count) {
        return;
    }
    DeckCard& card = deck->cards[deck->loaded];
    if (card.repeatable && TextEquals(id, card.id)) {
        const int index = deck->loaded;
        deck->loaded = -1;
        if (deck->hand_count < kMaxHandCards && !CardInHand(deck, index)) {
            deck->hand[deck->hand_count++] = index;
        }
        g_last_card_cast.deck = deck;
        g_last_card_cast.card = -1;
        g_last_card_cast.battle = deck->battle;
        g_last_card_cast.tick = GetTickCount64();
        char text[96];
        wsprintfA(text, "card_deck: cast repeatable %s, back in the hand", card.id);
        CardLog(text);
        AddCardPlayCard(deck, card.id);
        return;
    }
    if (!TextEquals(id, card.id) || !SpendCardUse(deck, deck->loaded)) {
        return;
    }
    g_last_card_cast.deck = deck;
    g_last_card_cast.card = deck->loaded;
    g_last_card_cast.battle = deck->battle;
    g_last_card_cast.tick = GetTickCount64();
    ConsumeNextCardSigil(deck, &card, g_last_card_cast.tick);
    const int played_index = deck->loaded;
    deck->loaded = -1;
    if (card.uses_left <= 0) {
        SpawnSpentCardFx(deck, card);
    }
    AddCardPlayCard(deck, card.id);
    if (ability == g_auto_play_ability) {
        g_auto_play_ability = nullptr;
        if (deck->played_this_turn > 0) {
            --deck->played_this_turn;
        }
    }
    ApplyCardPlaySigils(deck, played_index);
    char text[96];
    wsprintfA(text, "card_deck: cast %s, %d uses left, discarded for this battle", card.id, card.uses_left);
    CardLog(text);
}

bool LoadSacrifice(CardDeckState* deck) {
    if (!deck->has_sacrifice || deck->sacrificed_this_turn ||
        deck->loaded == kLoadedSacrifice ||
        (deck->loaded != -1 && deck->hand_count >= kMaxHandCards)) {
        return false;
    }
    if (!DispatchEffectNode(deck->character, "ConjureSingleUseBonusAbility",
                            deck->sacrifice.node)) {
        CardLog("card_deck: could not conjure Sacrifice");
        return false;
    }
    const int previous = deck->loaded;
    if ((previous == kLoadedToken || (previous >= 0 && previous < deck->count &&
        deck->cards[previous].uses_left > 0)) && deck->hand_count < kMaxHandCards) {
        deck->hand[deck->hand_count++] = previous;
    }
    deck->loaded = kLoadedSacrifice;
    CardLog("card_deck: loaded Sacrifice into the bonus slot");
    return true;
}

bool LoadCard(CardDeckState* deck, int hand_index) {
    if (hand_index < 0 || hand_index >= deck->hand_count) {
        return false;
    }
    const int card = deck->hand[hand_index];
    const bool token = card == kLoadedToken;
    if (!token && (card < 0 || card >= deck->count || deck->cards[card].uses_left <= 0 || deck->played_this_battle[card] ||
                   (deck->played_this_turn >= deck->per_turn && !deck->cards[card].repeatable))) return false;
    const DeckCard& selected = token ? deck->token : deck->cards[card];
    if (!DispatchEffectNode(deck->character, "ConjureSingleUseBonusAbility",
                            selected.node)) {
        CardLog("card_deck: could not conjure the card");
        return false;
    }
    const int previous = deck->loaded;
    deck->loaded = card;
    if (previous == kLoadedToken || (previous >= 0 && previous < deck->count &&
        deck->cards[previous].uses_left > 0)) {
        deck->hand[hand_index] = previous;
    } else {
        for (int i = hand_index; i + 1 < deck->hand_count; ++i) {
            deck->hand[i] = deck->hand[i + 1];
        }
        --deck->hand_count;
    }
    char text[96];
    wsprintfA(text, "card_deck: loaded %s into the bonus slot",
              selected.id);
    CardLog(text);
    return true;
}

CardDeckState* CurrentCardDeck() {
    if (!g_setting_card_menu || !CombatScreenUp()) {
        return nullptr;
    }
    void* unit = g_panel_turn_unit;
    CardDeckState* deck = FindCardDeck(unit, false);
    if (!deck || !deck->battle || deck->battle != ReadBattleKey(unit)) {
        return nullptr;
    }
    if (!deck->cat_id || CardCatIdQuiet(unit) != deck->cat_id) {
        return nullptr;
    }
    return deck;
}

bool CardMenuVisible() {
    return CurrentCardDeck() != nullptr;
}
