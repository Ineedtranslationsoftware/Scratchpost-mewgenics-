volatile LONG g_touch_of_death_enabled = 0;
LastCardCast g_last_card_cast = {};
constexpr ULONGLONG kSigilSpawnWindowMs = 4000;
constexpr int kLastCardToken = -2;

int g_touch_of_death_unit_next = 0;

struct FledglingUnit {
    void* unit;
    void* battle;
    CardDeckState* deck;
    int card;
};
constexpr int kMaxFledglingUnits = 16;
FledglingUnit g_fledgling_units[kMaxFledglingUnits] = {};
int g_fledgling_next = 0;
void* g_evolving_unit = nullptr;

const void* CardEvolutionNode(const DeckCard& card) {
    const void* gon = AbilityDefinitionGon(card.id);
    const void* node = gon ? GetGonFieldValue(gon, "card_evolves_into") : nullptr;
    return GonNodeType(node) != 0 ? node : nullptr;
}

void ForgetFledglingUnit(void* unit) {
    for (FledglingUnit& entry : g_fledgling_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
        }
    }
}

void RegisterFledglingUnit(void* unit, const LastCardCast& last) {
    FledglingUnit& entry = g_fledgling_units[g_fledgling_next];
    g_fledgling_next = (g_fledgling_next + 1) % kMaxFledglingUnits;
    entry = {unit, last.battle, last.deck, last.card};
    CardLog("card_sigil: registered a Fledgling evolution");
}

void ForgetSigilFxUnit(void* unit);
void ForgetReturnOnDeathUnit(void* unit);

void ForgetCardSigilUnit(void* unit) {
    ForgetStruckAddUnit(unit);
    ForgetBellistUnit(unit);
    ForgetDoubleDeathUnit(unit);
    ForgetHitDrawUnit(unit);
    ForgetRemoveOnDeathUnit(unit);
    ForgetClingerUnit(unit);
    ForgetGiftOnDeathUnit(unit);
    ForgetSummonOrigin(unit);
    ForgetTouchOfDeathUnit(unit);
    ForgetSigilHiddenUnit(unit);
    ForgetSigilEconomyUnit(unit);
    ForgetReturnOnDeathUnit(unit);
    ForgetFledglingUnit(unit);
    ForgetSigilFxUnit(unit);
}

void EvolveFledglings(void* owner) {
    g_evolving_unit = nullptr;
    for (FledglingUnit& entry : g_fledgling_units) {
        CardDeckState* deck = entry.deck;
        void* unit = entry.unit;
        if (!unit || !deck || deck->character != owner) {
            continue;
        }
        const bool alive =
            deck->battle == entry.battle && ReadBattleKey(unit) == entry.battle &&
            entry.card >= 0 && entry.card < deck->count &&
            IsReadableAddress(static_cast<char*>(unit) + kCharacterCurrentHealthOffset,
                              sizeof(int)) &&
            *reinterpret_cast<const int*>(static_cast<char*>(unit) +
                                          kCharacterCurrentHealthOffset) > 0;
        void* object = alive ? FindCharacterTacticsObject(unit) : nullptr;
        BoardPosition tile;
        const void* node = alive ? CardEvolutionNode(deck->cards[entry.card]) : nullptr;
        if (!node || !object || !ReadTacticsPosition(object, &tile)) {
            entry.unit = nullptr;
            continue;
        }
        int slot = -1;
        for (int i = 0; i < kMaxAutoPlays && slot < 0; ++i) {
            if (!g_auto_plays[i].deck) {
                slot = i;
            }
        }
        if (slot < 0 || !AddTemporaryHandCardFromNode(deck, node)) {
            CardLog("card_sigil: Fledgling could not evolve (hand full?); tries next turn");
            continue;
        }
        const DeckCard& from = deck->cards[entry.card];
        DeckCard& evolved = deck->cards[deck->count - 1];
        evolved.uses_left = 1;
        for (int s = 0; s < from.sigil_count && evolved.sigil_count < kMaxGainedSigils; ++s) {
            if (!CardHasSigil(evolved, from.sigils[s])) {
                lstrcpynA(evolved.sigils[evolved.sigil_count++], from.sigils[s], kSigilIdSize);
            }
        }
        entry.unit = nullptr;
        ForgetCardSigilUnit(unit);
        SpawnSigilFxAt(owner, tile, "REATSigilFledgling");
        g_evolving_unit = unit;
        DispatchDirectStatus(unit, "DeleteObject", 1, unit, nullptr);
        g_auto_plays[slot] = {deck, deck->battle, nullptr, tile, deck->count - 1, 0};
        if (!QueueGameCallback(owner, &RunAutoPlay, static_cast<std::uintptr_t>(slot))) {
            RunAutoPlay(static_cast<std::uintptr_t>(slot));
        }
        char text[128];
        wsprintfA(text, "card_sigil: %s evolved into %s", from.id, evolved.id);
        CardLog(text);
    }
}

bool ApplyOwnSigilVersion(void* unit, const void* card_gon, const char* sigil) {
    void* versions = card_gon ? GonFieldNode(card_gon, "card_sigil_passives") : nullptr;
    void* own = GonNodeType(versions) == 3 ? GonFieldNode(versions, sigil) : nullptr;
    if (GonNodeType(own) != 3) {
        return false;
    }
    DispatchEffectNode(unit, "ApplyPassives", own);
    char text[128];
    wsprintfA(text, "card_sigil: gave the card's own %s to a summon", sigil);
    CardLog(text);
    return true;
}

bool TagSigilRuleSigil(const GimmickRule& rule, const DeckCard& card,
                       const CardDeckState* deck, char* sigil) {
    char tag[kCardTagSize] = {};
    int level = 1;
    if (!TextEquals(rule.type, "card_tag_sigil") ||
        !GetRuleArg(rule.args, "tag", tag, sizeof(tag)) ||
        !GetRuleArg(rule.args, "sigil", sigil, kSigilIdSize) || !CardHasTag(card, tag) ||
        !CharacterHasPassive(deck->character, rule.passive, &level)) {
        return false;
    }
    char tier2[kSigilIdSize] = {};
    if (level >= 2 && GetRuleArg(rule.args, "sigil2", tier2, sizeof(tier2)) && tier2[0]) {
        lstrcpynA(sigil, tier2, kSigilIdSize);
    }
    return true;
}

void RegisterSigilFxUnit(void* unit, const char* sigil);

void ApplyCardSigils(void* unit) {
    g_evolving_unit = nullptr;
    ForgetCardSigilUnit(unit);
    ClingerOnSummon(unit);
    const LastCardCast& last = g_last_card_cast;
    if (last.deck && last.card == kLastCardToken && last.deck->has_token &&
        last.battle == ReadBattleKey(unit) &&
        GetTickCount64() - last.tick <= kSigilSpawnWindowMs) {
        for (int i = 0; i < g_gimmick_rule_count; ++i) {
            char sigil[kSigilIdSize] = {};
            if (TagSigilRuleSigil(g_gimmick_rules[i], last.deck->token, last.deck, sigil)) {
                RegisterSigilFxUnit(unit, sigil);
                ApplySigilToUnit(unit, sigil);
                ApplySigilKeywords(unit, sigil, last.battle);
                CardLog("card_sigil: tag sigil on a drawn Squirrel");
            }
        }
        ApplyExtraPlaySigil(unit, last);
        return;
    }
    if (!last.deck || last.card < 0 || last.card >= last.deck->count ||
        last.battle != ReadBattleKey(unit) ||
        GetTickCount64() - last.tick > kSigilSpawnWindowMs) {
        return;
    }
    const DeckCard& card = last.deck->cards[last.card];
    ApplyCardBehaviours(unit, last);
    bool touch_of_death = false;
    bool fledgling = false;
    const bool evolves = CardEvolutionNode(card) != nullptr;
    const void* card_gon = AbilityDefinitionGon(card.id);
    for (int s = 0; s < card.base_sigil_count + card.sigil_count; ++s) {
        const char* sigil = s < card.base_sigil_count ? card.base_sigils[s]
                                                      : card.sigils[s - card.base_sigil_count];
        if (TextEquals(sigil, "REATSigilTouchOfDeath")) {
            touch_of_death = true;
        }
        const bool is_fledgling = TextEquals(sigil, "REATSigilFledgling");
        fledgling = fledgling || is_fledgling;
        RegisterSigilFxUnit(unit, sigil);
        if (!ApplyOwnSigilVersion(unit, card_gon, sigil)) {
            if (!(is_fledgling && evolves)) {
                ApplySigilToUnit(unit, sigil);
            }
            ApplySigilKeywords(unit, sigil, last.battle);
        }
        ApplyDeckSigilKeywords(unit, sigil, last);
        RegisterMorselUnit(unit, sigil, card);
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        char sigil[kSigilIdSize] = {};
        if (!TagSigilRuleSigil(g_gimmick_rules[i], card, last.deck, sigil)) {
            continue;
        }
        RegisterSigilFxUnit(unit, sigil);
        if (!ApplyOwnSigilVersion(unit, card_gon, sigil)) {
            if (!(TextEquals(sigil, "REATSigilFledgling") && evolves)) {
                ApplySigilToUnit(unit, sigil);
            }
            ApplySigilKeywords(unit, sigil, last.battle);
        }
        ApplyDeckSigilKeywords(unit, sigil, last);
        RegisterMorselUnit(unit, sigil, card);
        if (TextEquals(sigil, "REATSigilTouchOfDeath")) {
            touch_of_death = true;
        }
        if (TextEquals(sigil, "REATSigilFledgling")) {
            fledgling = true;
        }
    }
    ApplyExtraPlaySigil(unit, last);
    if (touch_of_death) {
        TouchOfDeathUnit& entry =
            g_touch_of_death_units[g_touch_of_death_unit_next];
        g_touch_of_death_unit_next =
            (g_touch_of_death_unit_next + 1) % kMaxTouchOfDeathUnits;
        entry.unit = unit;
        entry.battle = last.battle;
        entry.sacrificed = false;
        InterlockedExchange(&g_touch_of_death_enabled, 1);
        CardLog("card_sigil: registered Touch of Death summon");
    }
    if (fledgling && evolves) {
        RegisterFledglingUnit(unit, last);
    }
}

void GiveCardSigil(CardDeckState* deck, const AbilityKeywordInfo* keywords) {
    int target = -1;
    if (keywords->give_sigil_to == 2) {
        int pool[kMaxDeckCards];
        int n = 0;
        for (int i = 0; i < deck->count; ++i) {
            if (deck->cards[i].uses_left > 0 &&
                deck->cards[i].sigil_count < kMaxGainedSigils &&
                !CardHasSigil(deck->cards[i], keywords->give_sigil)) {
                pool[n++] = i;
            }
        }
        target = n > 0 ? pool[CardRandom(n)] : -1;
    } else if (deck->loaded >= 0 && deck->loaded < deck->count) {
        target = deck->loaded;
    }
    char text[160];
    if (target < 0) {
        CardLog("card_sigil: no card to give the sigil to");
        return;
    }
    DeckCard& card = deck->cards[target];
    if (card.sigil_count >= kMaxGainedSigils ||
        CardHasSigil(card, keywords->give_sigil)) {
        CardLog("card_sigil: card already has it or is full");
        return;
    }
    lstrcpynA(card.sigils[card.sigil_count++], keywords->give_sigil,
              kSigilIdSize);
    wsprintfA(text, "card_sigil: %s now has %s", card.id, keywords->give_sigil);
    CardLog(text);
}

void RemoveTemporaryCards(CardDeckState* deck) {
    int kept = 0;
    for (int i = 0; i < deck->count; ++i) {
        if (deck->cards[i].temporary) {
            continue;
        }
        if (kept != i) {
            deck->cards[kept] = deck->cards[i];
        }
        ++kept;
    }
    for (int i = kept; i < deck->count; ++i) {
        MemoryZeroBytes(&deck->cards[i], sizeof(deck->cards[i]));
    }
    deck->count = kept;
}

bool AddTemporaryHandCard(CardDeckState* deck, const DeckCard& source) {
    if (!deck || deck->count >= kMaxDeckCards || deck->hand_count >= kMaxHandCards) {
        CardLog("card_sigil: no room for a battle-only card");
        return false;
    }
    DeckCard& card = deck->cards[deck->count];
    card = source;
    card.temporary = true;
    card.uses_left = 1;
    deck->played_this_battle[deck->count] = false;
    deck->hand[deck->hand_count++] = deck->count;
    ++deck->count;
    char text[96];
    wsprintfA(text, "card_sigil: battle-only %s added to the hand", card.id);
    CardLog(text);
    return true;
}

bool AddTemporaryHandCardFromNode(CardDeckState* deck, const void* node) {
    GameString text;
    if (!node || !ReadGonValueString(node, &text)) {
        return false;
    }
    DeckCard card = {};
    const bool read = StdStringReadValue(&text, card.id, sizeof(card.id));
    if (g_game_string_destroy) {
        g_game_string_destroy(&text);
    }
    if (!read || !card.id[0]) {
        return false;
    }
    card.node = const_cast<void*>(node);
    LookupCardName(&card);
    LookupCardCost(&card);
    if (!AddTemporaryHandCard(deck, card)) {
        return false;
    }
    if (card.base_uses > 1) {
        deck->cards[deck->count - 1].uses_left = card.base_uses;
    }
    return true;
}

const char* CardSigilAt(const DeckCard& card, int s) {
    return s < card.base_sigil_count ? card.base_sigils[s]
                                     : card.sigils[s - card.base_sigil_count];
}

void RollRandomSigils(DeckCard& card) {
    constexpr int kMaxRandomSigils = 64;
    for (int s = 0; s < card.base_sigil_count + card.sigil_count; ++s) {
        const bool printed = s < card.base_sigil_count;
        const unsigned char bit = static_cast<unsigned char>(
            printed ? 1 << s : kGainedSigilBit << (s - card.base_sigil_count));
        char* slot = printed ? card.base_sigils[s] : card.sigils[s - card.base_sigil_count];
        const char* origin = (card.random_mask & bit) ? card.random_origin : slot;
        const void* gon = AbilityDefinitionGon(origin);
        static char pool[kMaxRandomSigils][kSigilIdSize];
        const int n = gon ? ReadGonStringList(gon, "sigil_random_from", pool[0],
                                              kSigilIdSize, kMaxRandomSigils)
                          : 0;
        if (n <= 0) {
            continue;
        }
        int options[kMaxRandomSigils];
        int count = 0;
        for (int i = 0; i < n; ++i) {
            if (!CardHasSigil(card, pool[i])) options[count++] = i;
        }
        if (!count) {
            continue;
        }
        if (!(card.random_mask & bit)) {
            lstrcpynA(card.random_origin, slot, kSigilIdSize);
            card.random_mask |= bit;
        }
        lstrcpynA(slot, pool[options[CardRandom(count)]], kSigilIdSize);
        char text[160];
        wsprintfA(text, "card_sigil: %s drew with %s", card.id, slot);
        CardLog(text);
    }
}

void ApplyCardPlaySigils(CardDeckState* deck, int index) {
    if (!deck || index < 0 || index >= deck->count) {
        return;
    }
    const DeckCard played = deck->cards[index];
    for (int s = 0; s < played.base_sigil_count + played.sigil_count; ++s) {
        const void* gon = AbilityDefinitionGon(CardSigilAt(played, s));
        if (!gon) {
            continue;
        }
        if (ReadGonBool(gon, "sigil_play_copy", false) ||
            GonNodeType(GetGonFieldValue(gon, "sigil_play_add_card")) != 0 ||
            GonNodeType(GetGonFieldValue(gon, "sigil_play_new_hand")) != 0 ||
            ReadGonBool(gon, "sigil_play_search_deck", false)) {
            SpawnSigilFx(deck->character, CardSigilAt(played, s));
        }
        if (ReadGonBool(gon, "sigil_play_copy", false)) {
            AddTemporaryHandCard(deck, played);
        }
        const void* add = GetGonFieldValue(gon, "sigil_play_add_card");
        if (GonNodeType(add) != 0) {
            AddTemporaryHandCardFromNode(deck, add);
        }
        int new_hand = 0;
        if (ReadGonSignedInt(gon, "sigil_play_new_hand", 1, 20, &new_hand)) {
            deck->hand_count = 0;
            int drawn = 0;
            while (drawn < new_hand && DrawPileCard(deck)) {
                ++drawn;
            }
            g_card_menu_selected = 0;
            char text[96];
            wsprintfA(text, "card_sigil: hand discarded, %d new cards drawn", drawn);
            CardLog(text);
        }
        if (ReadGonBool(gon, "sigil_play_search_deck", false) &&
            CardsInDrawPile(deck) > 0) {
            QueueDeckSearch(deck);
            CardLog("card_sigil: hand menu shows the draw pile (search deck)");
        }
    }
}

struct ReturnOnDeathUnit {
    void* unit;
    void* battle;
    CardDeckState* deck;
    int card;
};
constexpr int kMaxReturnOnDeathUnits = 64;
ReturnOnDeathUnit g_return_on_death_units[kMaxReturnOnDeathUnits] = {};
int g_return_on_death_next = 0;

void ForgetReturnOnDeathUnit(void* unit) {
    for (ReturnOnDeathUnit& entry : g_return_on_death_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
        }
    }
}

void RegisterReturnOnDeathUnit(void* unit, CardDeckState* deck, int card, void* battle) {
    if (!unit || !deck || card < 0) {
        return;
    }
    ReturnOnDeathUnit& entry = g_return_on_death_units[g_return_on_death_next];
    g_return_on_death_next = (g_return_on_death_next + 1) % kMaxReturnOnDeathUnits;
    entry = {unit, battle, deck, card};
    CardLog("card_sigil: registered a return-on-death summon");
}

void CardDeckOnUnitDied(void* unit) {
    if (unit && unit == g_evolving_unit) {
        return;
    }
    ForgetFledglingUnit(unit);
    AutoPlayOnUnitDied(unit);
    RemoveCardOnUnitDied(unit);
    GiftCardOnUnitDied(unit);
    OuroborosOnUnitDied(unit);
    for (ReturnOnDeathUnit& entry : g_return_on_death_units) {
        if (!entry.unit || entry.unit != unit) {
            continue;
        }
        CardDeckState* deck = entry.deck;
        const int card = entry.card;
        const bool same_battle = deck && deck->battle && deck->battle == entry.battle;
        entry.unit = nullptr;
        if (!same_battle || card >= deck->count || deck->cards[card].uses_left <= 0 ||
            CardInHand(deck, card) || card == deck->loaded ||
            deck->hand_count >= kMaxHandCards) {
            CardLog("card_sigil: return-on-death card has no uses left (or no room)");
            return;
        }
        deck->played_this_battle[card] = false;
        deck->hand[deck->hand_count++] = card;
        SigilFxFire(unit, "sigil_return_on_death");
        char text[96];
        wsprintfA(text, "card_sigil: %s returned to the hand", deck->cards[card].id);
        CardLog(text);
        return;
    }
}

int g_card_hoard_selected = 0;
bool g_hoard_mouse_armed = false;

int CardMenuCards(const CardDeckState* deck, int* out) {
    if (!deck->hoard_pending) {
        for (int i = 0; i < deck->hand_count; ++i) out[i] = deck->hand[i];
        return deck->hand_count;
    }
    int n = 0;
    for (int i = 0; i < deck->count && n < kMaxHandCards; ++i) {
        if (CardInDrawPile(deck, i)) out[n++] = i;
    }
    return n;
}

int CardMenuCardCount(const CardDeckState* deck) {
    int cards[kMaxHandCards];
    return CardMenuCards(deck, cards);
}

void QueueCardSound(const char* group, int place);

bool TakeHoardCard(CardDeckState* deck, int menu_index) {
    int cards[kMaxHandCards];
    const int n = CardMenuCards(deck, cards);
    if (menu_index < 0 || menu_index >= n || deck->hand_count >= kMaxHandCards) {
        return false;
    }
    deck->hand[deck->hand_count++] = cards[menu_index];
    RollRandomSigils(deck->cards[cards[menu_index]]);
    if (deck->hoard_extra > 0 && n > 1) {
        --deck->hoard_extra;
        g_card_hoard_selected = 0;
        g_hoard_mouse_armed = false;
    } else {
        deck->hoard_pending = false;
        deck->hoard_extra = 0;
    }
    QueueCardSound("REATCardDraw", kCardSoundBattle);
    g_card_menu_selected = (deck->has_token ? 2 : 1) + (deck->has_sacrifice ? 1 : 0) +
                           deck->hand_count - 1;
    char text[96];
    wsprintfA(text, "card_sigil: took %s from the deck", deck->cards[cards[menu_index]].id);
    CardLog(text);
    return true;
}

void CardDeckOnUnitHit(void* unit) {
    if (!unit) {
        return;
    }
    const void* battle = ReadBattleKey(unit);
    if (!battle) {
        return;
    }
    for (const StruckAddUnit& entry : g_struck_add_units) {
        if (entry.unit == unit && entry.deck && entry.battle == battle &&
            entry.deck->battle == battle) {
            if (AddTemporaryHandCardFromNode(entry.deck, entry.node)) {
                CardLog("card_sigil: struck summon put a card in the hand");
                SigilFxFire(unit, "sigil_struck_add_card");
            }
            return;
        }
    }
}

void MarkTouchOfDeathSacrifice(void* unit) {
    if (!unit) {
        return;
    }
    const void* battle = ReadBattleKey(unit);
    if (!battle) {
        return;
    }
    for (TouchOfDeathUnit& entry : g_touch_of_death_units) {
        if (entry.unit == unit && entry.battle == battle) {
            entry.sacrificed = true;
            return;
        }
    }
}

void CardDeckOnTouchOfDeathDeath(void* unit, void* killer) {
    if (!unit) {
        return;
    }
    const void* battle = ReadBattleKey(unit);
    if (!battle) {
        return;
    }
    for (TouchOfDeathUnit& entry : g_touch_of_death_units) {
        if (entry.unit != unit || entry.battle != battle) {
            continue;
        }
        const bool sacrificed = entry.sacrificed;
        entry.unit = nullptr;
        entry.battle = nullptr;
        entry.sacrificed = false;
        if (!sacrificed && killer && killer != unit &&
            ReadBattleKey(killer) == battle) {
            DispatchVanillaEffect(killer, "Doomed", 5);
            SpawnSigilFx(killer, "REATSigilTouchOfDeath");
            CardLog("card_sigil: Touch of Death cursed the killer");
        }
        return;
    }
}

void AddCardPlayCard(CardDeckState* deck, const char* card_id) {
    const void* gon = AbilityDefinitionGon(card_id);
    const void* add = gon ? GetGonFieldValue(gon, "card_play_add_card") : nullptr;
    if (GonNodeType(add) != 0) {
        AddTemporaryHandCardFromNode(deck, add);
    }
}

struct PendingSacrificeCast {
    void* unit;
    void* battle;
    void* node;
};
constexpr int kMaxPendingSacrificeCasts = 8;
PendingSacrificeCast g_pending_sacrifice_casts[kMaxPendingSacrificeCasts] = {};
int g_pending_sacrifice_next = 0;

void RunSacrificeForceCast(std::uintptr_t payload) {
    PendingSacrificeCast& entry =
        g_pending_sacrifice_casts[payload % kMaxPendingSacrificeCasts];
    void* unit = entry.unit;
    void* battle = entry.battle;
    void* node = entry.node;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) ||
        ReadBattleKey(unit) != battle) {
        return;
    }
    if (DispatchEffectNode(unit, "ForceUseAbility", node)) {
        CardLog("card_deck: the sacrificed summon cast its sacrifice ability");
    }
}

void QueueSacrificeForceCast(void* caster, void* unit, void* battle, void* node) {
    const int slot = g_pending_sacrifice_next;
    g_pending_sacrifice_next = (slot + 1) % kMaxPendingSacrificeCasts;
    g_pending_sacrifice_casts[slot].unit = unit;
    g_pending_sacrifice_casts[slot].battle = battle;
    g_pending_sacrifice_casts[slot].node = node;
    if (!QueueGameCallback(caster, &RunSacrificeForceCast,
                           static_cast<std::uintptr_t>(slot))) {
        RunSacrificeForceCast(static_cast<std::uintptr_t>(slot));
    }
}

constexpr std::uint32_t kSetCatPieceRva = 0xD1FD0;
constexpr unsigned char kSetCatPiecePrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x83, 0xEC, 0x28, 0x85, 0xD2, 0x75, 0x0F,
    0x48, 0xC1, 0xEA, 0x20};

int CatPartIdFromName(const char* name) {
    static const char* const kNames[] = {
        "body", "head", "tail", "legs", "arms", "limbs", "eyes", "eyebrows", "ears",
        "mouth", "texture", "leg1", "leg2", "arm1", "arm2", "eye1", "eye2",
        "eyebrow1", "eyebrow2", "ear1", "ear2"};
    for (int i = 0; i < static_cast<int>(sizeof(kNames) / sizeof(kNames[0])); ++i) {
        if (TextEquals(name, kNames[i])) {
            return i;
        }
    }
    return -1;
}

void MutateCasterParts(const void* gon, void* caster) {
    char pairs[16][24] = {};
    const int count = ReadGonStringList(gon, "ability_mutate", pairs[0], 24, 16);
    if (count < 2) {
        return;
    }
    char* cat = static_cast<char*>(ShieldUnitCatData(caster));
    if (!cat || !IsReadableAddress(cat + 0x4D8, sizeof(int))) {
        CardLog("ability_mutate: no cat data for the caster");
        return;
    }
    if (!PrologueMatches(g_game_base, kSetCatPieceRva, kSetCatPiecePrologue,
                         sizeof(kSetCatPiecePrologue))) {
        CardLog("ability_mutate: the game's piece setter is not where expected, skipped");
        return;
    }
    using SetPieceFn = void(__fastcall*)(void*, std::uint64_t);
    const auto set_piece = reinterpret_cast<SetPieceFn>(g_game_base + kSetCatPieceRva);
    for (int i = 0; i + 1 < count; i += 2) {
        const int part = CatPartIdFromName(pairs[i]);
        const char* text = pairs[i + 1];
        const bool negative = text[0] == '-';
        int id = 0;
        bool ok = text[negative ? 1 : 0] != 0;
        for (const char* c = text + (negative ? 1 : 0); *c && ok; ++c) {
            ok = *c >= '0' && *c <= '9' && id < 100000;
            id = id * 10 + (*c - '0');
        }
        if (part < 0 || !ok) {
            char bad[96];
            wsprintfA(bad, "ability_mutate: skipped '%s %s'", pairs[i], text);
            CardLog(bad);
            continue;
        }
        if (negative) {
            id = -id;
        }
        set_piece(cat, static_cast<std::uint32_t>(part) |
                           (static_cast<std::uint64_t>(static_cast<std::uint32_t>(id)) << 32));
        char done[96];
        wsprintfA(done, "ability_mutate: %s -> %d", pairs[i], id);
        CardLog(done);
    }
}
