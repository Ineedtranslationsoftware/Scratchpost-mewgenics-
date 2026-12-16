constexpr int kSpawnDatabaseAbilitiesOffset = 0x198;
constexpr int kMaxGainedSigils = 2;

void LookupCardStats(DeckCard* card, const void* card_gon) {
    card->has_stats = false;
    card->attack = 0;
    card->attack_max = 0;
    card->health = 0;
    const void* spawn = GonFieldNode(card_gon, "spawn");
    char object[kIdBufSize] = {};
    if (GonNodeType(spawn) != 3 ||
        !ReadGonFieldString(spawn, "object", object, sizeof(object)) || !object[0]) {
        return;
    }
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot ||
        !IsReadableAddress(*slot + 0x38, kGonValueStride)) {
        return;
    }
    const void* unit = GonFieldNode(*slot + 0x38, object);
    if (GonNodeType(unit) != 3) {
        return;
    }
    card->has_stats = true;
    const void* properties = GonFieldNode(unit, "properties");
    if (GonNodeType(properties) == 3) {
        ReadGonSignedInt(properties, "health", 0, 9999, &card->health);
    }
    const void* abilities = GonFieldNode(unit, "abilities");
    if (GonNodeType(abilities) != 3 || !g_gon_begin || !g_gon_end) {
        return;
    }
    char attack[kIdBufSize] = {};
    const CardDamageVars vars = CreatureDamageVars(unit);
    if (ReadGonFieldString(abilities, "attack", attack, sizeof(attack)) && attack[0]) {
        card->attack = AbilityBaseDamage(attack, vars, &card->attack_max);
        if (card->attack == 0) {
            const void* passives = GonFieldNode(unit,"passives");
            if (GonNodeType(passives) == 3) {
                int contact = CardGonInt(passives,"SmallRockBehavior",0,9999,0);
                const void* rock = GonFieldNode(passives,"SmallRockBehavior");
                if (GonNodeType(rock) == 3) contact = CardGonInt(rock,"damage",0,9999,0);
                const void* fling = GonFieldNode(passives,"TwisterFling");
                if (GonNodeType(fling) == 3) contact = CardGonInt(fling,"damage",0,9999,0);
                if (contact > 0) card->attack = card->attack_max = contact;
            }
        }
        return;
    }
    if (card->attack > 0) {
        return;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(abilities));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(abilities));
    for (std::uintptr_t entry = begin;
         begin && entry < end && end - begin <= kGonValueStride * 32 && !card->attack;
         entry += kGonValueStride) {
        char key[32] = {};
        StdStringReadValue(reinterpret_cast<const char*>(entry) + 0x88, key, sizeof(key));
        if (TextEquals(key, "move") || TextEquals(key, "attack")) {
            continue;
        }
        GameString text;
        char id[kIdBufSize] = {};
        if (ReadGonValueString(reinterpret_cast<const void*>(entry), &text)) {
            StdStringReadValue(&text, id, sizeof(id));
            if (g_game_string_destroy) {
                g_game_string_destroy(&text);
            }
        }
        if (id[0]) {
            card->attack = AbilityBaseDamage(id, vars, &card->attack_max);
        }
    }
}

int ReadGonStringList(const void* gon, const char* field, char* out, int size, int cap) {
    const void* list = GetGonFieldValue(gon, field);
    if (GonNodeType(list) == 0 || !g_gon_begin || !g_gon_end) {
        return 0;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    int count = 0;
    for (std::uintptr_t entry = begin;
         begin && entry < end &&
         end - begin <= kGonValueStride * (cap > 64 ? cap : 64) && count < cap;
         entry += kGonValueStride) {
        GameString text;
        if (!ReadGonValueString(reinterpret_cast<const void*>(entry), &text)) {
            continue;
        }
        char* value = out + count * size;
        if (StdStringReadValue(&text, value, size) && value[0]) {
            ++count;
        }
        if (g_game_string_destroy) {
            g_game_string_destroy(&text);
        }
    }
    return count;
}

void LookupCardCost(DeckCard* card) {
    card->cost = 0;
    card->cost_kind = 0;
    card->base_uses = 0;
    if (!g_game_base || !IsReadableAddress(reinterpret_cast<const void*>(
                                               g_game_base + kSpawnDatabaseRva),
                                           sizeof(void*))) {
        return;
    }
    const char* database = *reinterpret_cast<const char* const*>(
        g_game_base + kSpawnDatabaseRva);
    if (!database || !IsReadableAddress(database + kSpawnDatabaseAbilitiesOffset,
                                        kGonValueStride)) {
        return;
    }
    const void* gon = GonFieldNode(database + kSpawnDatabaseAbilitiesOffset,
                                   card->id);
    if (GonNodeType(gon) != 3) {
        return;
    }
    const void* cost = GonFieldNode(gon, "cost");
    if (GonNodeType(cost) == 3) {
        ReadGonSignedInt(cost, "mana", 0, 999, &card->cost);
    }
    ReadGonSignedInt(gon, "card_uses", 1, 99, &card->base_uses);
    card->repeatable = ReadGonBool(gon, "card_repeatable", false);
    LookupCardStats(card, gon);
    char kind[16] = {};
    if (ReadGonFieldString(gon, "card_cost", kind, sizeof(kind))) {
        card->cost_kind = lstrcmpiA(kind, "bones") == 0   ? 1
                          : lstrcmpiA(kind, "blood") == 0 ? 2
                                                          : 0;
    }
    card->tag_count = ReadGonStringList(gon, "tags", card->tags[0], kCardTagSize,
                                        kMaxCardTags);
    card->base_sigil_count = ReadGonStringList(gon, "card_sigils", card->base_sigils[0],
                                               kSigilIdSize, kMaxBaseSigils);
    card->base_attack = card->attack;
    card->base_attack_max = card->attack_max;
    card->base_health = card->health;
    char from[24] = {};
    card->attack_from = 0;
    if (ReadGonFieldString(gon, "card_attack_from", from, sizeof(from))) {
        card->attack_from = TextEquals(from, "half_bones")      ? kAttackHalfBones
                            : TextEquals(from, "spilled_blood") ? kAttackSpilledBlood
                            : TextEquals(from, "mirror")        ? kAttackMirror
                            : TextEquals(from, "hand_cards")    ? kAttackHandCards
                            : TextEquals(from, "bell")          ? kAttackBell
                                                                : 0;
        if (card->attack_from) {
            card->attack = card->attack_max = -1;
        }
    }
    card->ouroboros = ReadGonBool(gon, "card_ouroboros", false);
    card->transform_after = 0;
    ReadGonSignedInt(gon, "card_transform_after_sacrifices", 1, 99, &card->transform_after);
    const void* into = GetGonFieldValue(gon, "card_transform_into");
    card->transform_node = GonNodeType(into) != 0 ? into : nullptr;
    card->sacrifice_lives = 0;
    ReadGonSignedInt(gon, "card_sacrifice_lives", 1, 99, &card->sacrifice_lives);
    const void* on = GetGonFieldValue(gon, "card_sacrifice_toggle_on");
    const void* off = GetGonFieldValue(gon, "card_sacrifice_toggle_off");
    card->toggle_on = GonNodeType(on) != 0 ? on : nullptr;
    card->toggle_off = GonNodeType(off) != 0 ? off : nullptr;
    card->ouroboros_attack = 1;
    card->ouroboros_health = 1;
    ReadGonSignedInt(gon, "card_ouroboros_attack", 0, 999, &card->ouroboros_attack);
    ReadGonSignedInt(gon, "card_ouroboros_health", 0, 999, &card->ouroboros_health);
    card->chime = ReadGonBool(gon, "card_chime", false);
    const void* keeper = GetGonFieldValue(gon, "card_chime_keeper");
    card->chime_keeper = GonNodeType(keeper) != 0 ? keeper : nullptr;
    card->unsacrificable = ReadGonBool(gon, "card_unsacrificable", false);
    const void* dry = GetGonFieldValue(gon, "card_out_of_cards");
    card->out_of_cards = GonNodeType(dry) != 0 ? dry : nullptr;
}

const void* AbilityDefinitionGon(const char* id) {
    if (!id || !id[0] || !g_game_base) {
        return nullptr;
    }
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot ||
        !IsReadableAddress(*slot + kSpawnDatabaseAbilitiesOffset, kGonValueStride)) {
        return nullptr;
    }
    const void* gon = GonFieldNode(*slot + kSpawnDatabaseAbilitiesOffset, id);
    return GonNodeType(gon) == 3 ? gon : nullptr;
}

bool CardHasTag(const DeckCard& card, const char* tag) {
    for (int i = 0; i < card.tag_count; ++i) {
        if (lstrcmpiA(card.tags[i], tag) == 0) {
            return true;
        }
    }
    return false;
}

bool CardHasSigil(const DeckCard& card, const char* sigil) {
    for (int i = 0; i < card.sigil_count; ++i) {
        if (TextEquals(card.sigils[i], sigil)) {
            return true;
        }
    }
    for (int i = 0; i < card.base_sigil_count; ++i) {
        if (TextEquals(card.base_sigils[i], sigil)) {
            return true;
        }
    }
    return false;
}

void ApplySigilToUnit(void* unit, const char* sigil) {
    const void* gon = AbilityDefinitionGon(sigil);
    void* passives = gon ? GonFieldNode(gon, "sigil_passives") : nullptr;
    char text[128];
    if (GonNodeType(passives) != 3) {
        wsprintfA(text, "card_sigil: %s has no sigil_passives block", sigil);
        CardLog(text);
        return;
    }
    DispatchEffectNode(unit, "ApplyPassives", passives);
    wsprintfA(text, "card_sigil: gave %s to a summon", sigil);
    CardLog(text);
}

void ResetCardBattleHand(CardDeckState* deck) {
    deck->hoard_pending = false;
    deck->hoard_extra = 0;
    deck->hand_count = 0;
    deck->tokens_drawn = 0;
    deck->hand_initialized = false;
    deck->drawn_this_turn = false;
    MemoryZeroBytes(deck->played_this_battle, sizeof(deck->played_this_battle));
    deck->loaded = -1;
    deck->morsel_attack = 0;
    deck->morsel_health = 0;
    deck->starvations = 0;
    deck->next_play_sigil[0] = 0;
}

constexpr int kStartSlotSize = 24;
constexpr int kMaxStartSlots = 32;

bool CardFitsStartSlot(const DeckCard& card, const char* slot,
                       const char (*pool)[kIdBufSize], int pool_count) {
    if (lstrcmpiA(slot, "deck") == 0 || lstrcmpiA(slot, "any") == 0) return true;
    if (lstrcmpiA(slot, "pool") == 0) {
        for (int k = 0; k < pool_count; ++k)
            if (TextEquals(card.id, pool[k])) return true;
        return false;
    }
    char kind[16] = {};
    int i = 0;
    while (slot[i] && slot[i] != '_' && i < 15) {
        kind[i] = slot[i];
        ++i;
    }
    if (slot[i] != '_') return false;
    const int want = lstrcmpiA(kind, "bones") == 0   ? 1
                     : lstrcmpiA(kind, "blood") == 0 ? 2
                     : lstrcmpiA(kind, "mana") == 0  ? 0
                                                     : -1;
    if (want < 0 || card.cost_kind != want) return false;
    const char* p = slot + i + 1;
    if (*p < '0' || *p > '9') return false;
    int low = 0;
    while (*p >= '0' && *p <= '9') low = low * 10 + (*p++ - '0');
    int high = low;
    if (*p == '_') {
        ++p;
        high = 0;
        while (*p >= '0' && *p <= '9') high = high * 10 + (*p++ - '0');
    }
    return card.cost >= low && card.cost <= high;
}

int PickStartSlots(DeckCard* cards, int count, const char (*slots)[kStartSlotSize],
                   int slot_count, const char (*pool)[kIdBufSize], int pool_count) {
    int picked = 0;
    for (int s = 0; s < slot_count && picked < count; ++s) {
        int candidates[kMaxDeckCards];
        int n = 0;
        for (int pass = 0; pass < 3 && n == 0; ++pass) {
            const char* rule = pass == 0 ? slots[s] : pass == 1 ? "pool" : "deck";
            for (int i = picked; i < count; ++i) {
                if (CardFitsStartSlot(cards[i], rule, pool, pool_count)) candidates[n++] = i;
            }
        }
        if (!n) break;
        const int j = candidates[CardRandom(n)];
        const DeckCard swap = cards[picked];
        cards[picked] = cards[j];
        cards[j] = swap;
        ++picked;
    }
    return picked;
}

void BuildCardDeck(CardDeckState* deck, void* battle) {
    for (DeckCard& slot : deck->cards) {
        slot.temporary = false;
        slot.random_mask = 0;
    }
    deck->battle = battle;
    deck->bones = 0;
    deck->blood = 0;
    deck->count = 0;
    deck->starter_given = false;
    ResetCardBattleHand(deck);
    deck->played_this_turn = 0;
    deck->has_token = false;
    MemoryZeroBytes(&deck->token, sizeof(deck->token));
    deck->rabbit_node = GetGonFieldValue(deck->gon, "card_rabbit");
    deck->bee_node = GetGonFieldValue(deck->gon, "card_bee");
    const int uses = CardGonInt(deck->gon, "card_uses", 1, 99, 2);
    deck->per_turn = CardGonInt(deck->gon, "card_per_turn", 1, 99, 1);
    deck->unlimited_uses = ReadGonBool(deck->gon, "card_unlimited_uses", false);
    void* token = GonFieldNode(deck->gon, "card_token");
    GameString token_text;
    if (GonNodeType(token) != 0 &&
        ReadGonValueString(token, &token_text)) {
        const bool read = StdStringReadValue(&token_text, deck->token.id,
                                             sizeof(deck->token.id));
        if (g_game_string_destroy) {
            g_game_string_destroy(&token_text);
        }
        if (read && deck->token.id[0]) {
            deck->token.node = token;
            deck->token.uses_left = 0;
            LookupCardName(&deck->token);
            LookupCardCost(&deck->token);
            deck->has_token = true;
            deck->token_max = CardGonInt(deck->gon, "card_token_max", 0, 99, 10);
        }
    }
    const void* list = GetGonFieldValue(deck->gon, "card_deck");
    if (!list || !g_gon_begin || !g_gon_end) {
        return;
    }
    const std::uintptr_t begin =
        reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || begin >= end || end - begin > kGonValueStride * 256) {
        return;
    }
    for (std::uintptr_t entry = begin;
         entry < end && deck->count < kMaxDeckCards; entry += kGonValueStride) {
        GameString text;
        if (!ReadGonValueString(reinterpret_cast<const void*>(entry), &text)) {
            continue;
        }
        DeckCard& card = deck->cards[deck->count];
        const bool read = StdStringReadValue(&text, card.id, sizeof(card.id));
        if (g_game_string_destroy) {
            g_game_string_destroy(&text);
        }
        if (read && card.id[0]) {
            if (deck->has_token && TextEquals(card.id, deck->token.id)) {
                continue;
            }
            card.node = reinterpret_cast<void*>(entry);
            card.counter = 0;
            card.uses_left = uses;
            card.sigil_count = 0;
            card.merged = false;
            ++deck->count;
        }
    }
    DeckCard starter = {};
    char starter_id[kIdBufSize] = {};
    ReadGonFieldString(deck->gon, "card_starter", starter_id, sizeof(starter_id));
    for (int i = 0; i < deck->count; ++i) {
        if (TextEquals(deck->cards[i].id, starter_id)) starter = deck->cards[i];
    }
    deck->cat_id = CardCatId(deck->character);
    deck->ouroboros = 0;
    for (CardDeckState& other : g_card_decks) {
        if (&other != deck && deck->cat_id && other.cat_id == deck->cat_id &&
            other.battle && other.battle != battle) {
            SaveMissedBattleEnd(&other);
        }
    }
    const bool restored = LoadSavedDeck(deck);
    for (int i = 0; i < deck->count; ++i) {
        DeckCard& card = deck->cards[i];
        if (card.ouroboros && card.counter > 0) {
            if (card.counter > deck->ouroboros) deck->ouroboros = card.counter;
            card.counter = 0;
        }
    }
    if (!ReadGonBool(deck->gon, "card_keep_bones", false)) deck->bones = 0;
    if (!restored) {
        const int start =
            CardGonInt(deck->gon, "card_start", 0, kMaxDeckCards, 0);
        static char slots[kMaxStartSlots][kStartSlotSize];
        const int slot_count = ReadGonStringList(deck->gon, "card_start_slots", slots[0],
                                                 kStartSlotSize, kMaxStartSlots);
        if (slot_count > 0) {
            static char slot_pool[kMaxDeckCards][kIdBufSize];
            const int pool_count = ReadGonStringList(deck->gon, "card_start_pool", slot_pool[0],
                                                     kIdBufSize, kMaxDeckCards);
            for (int i = 0; i < deck->count; ++i) LookupCardCost(&deck->cards[i]);
            deck->count = PickStartSlots(deck->cards, deck->count, slots, slot_count,
                                         slot_pool, pool_count);
        } else if (start > 0 && start < deck->count) {
            static char pool[kMaxDeckCards][kIdBufSize];
            const int pool_count = ReadGonStringList(deck->gon, "card_start_pool", pool[0],
                                                     kIdBufSize, kMaxDeckCards);
            int pooled = 0;
            for (int i = 0; i < deck->count && pool_count > 0; ++i) {
                for (int k = 0; k < pool_count; ++k) {
                    if (TextEquals(deck->cards[i].id, pool[k])) {
                        const DeckCard swap = deck->cards[pooled];
                        deck->cards[pooled++] = deck->cards[i];
                        deck->cards[i] = swap;
                        break;
                    }
                }
            }
            for (int i = 0; i < start; ++i) {
                const int limit = i < pooled ? pooled : deck->count;
                const int j = i + CardRandom(limit - i);
                const DeckCard swap = deck->cards[i];
                deck->cards[i] = deck->cards[j];
                deck->cards[j] = swap;
            }
            deck->count = start;
        }
        for (int i = 0; i < deck->count; ++i) {
            const int own_uses = CardGonInt(AbilityDefinitionGon(deck->cards[i].id),"card_uses",1,99,0);
            if (own_uses > 0) {
                deck->cards[i].uses_left = own_uses;
            }
        }
    }
    for (int i = 0; i < deck->count; ++i) {
        LookupCardName(&deck->cards[i]);
        LookupCardCost(&deck->cards[i]);
        if (TextEquals(deck->cards[i].id, starter_id)) deck->starter_given = true;
    }
    bool opening_playable = false;
    for (int i = 0; i < deck->count; ++i) {
        const DeckCard& card = deck->cards[i];
        opening_playable = opening_playable || (card.uses_left > 0 &&
            (card.cost == 0 || (card.cost_kind == 1 && card.cost <= deck->bones) ||
             (card.cost_kind == 2 && card.cost <= deck->blood + (deck->has_token ? 1 : 0))));
    }
    if (!opening_playable && !deck->starter_given && starter.node && deck->count < kMaxDeckCards) {
        LookupCardName(&starter);
        LookupCardCost(&starter);
        starter.uses_left = starter.base_uses > 0 ? starter.base_uses : uses;
        deck->cards[deck->count++] = starter;
        deck->starter_given = true;
    }
    if (!restored) SaveCardDeck(deck);
    deck->has_sacrifice = false;
    deck->sacrificed_this_turn = false;
    deck->sacrifices_this_turn = 0;
    void* sacrifice = GonFieldNode(deck->gon, "card_sacrifice");
    GameString sacrifice_text;
    if (GonNodeType(sacrifice) != 0 &&
        ReadGonValueString(sacrifice, &sacrifice_text)) {
        const bool read = StdStringReadValue(&sacrifice_text, deck->sacrifice.id,
                                             sizeof(deck->sacrifice.id));
        if (g_game_string_destroy) {
            g_game_string_destroy(&sacrifice_text);
        }
        if (read && deck->sacrifice.id[0]) {
            deck->sacrifice.node = sacrifice;
            deck->sacrifice.uses_left = 1;
            LookupCardName(&deck->sacrifice);
            LookupCardCost(&deck->sacrifice);
            deck->has_sacrifice = true;
        }
    }
    char text[128];
    wsprintfA(text, "card_deck: cat %I64d, %s deck of %d cards", deck->cat_id,
              restored ? "restored saved" : "new", deck->count);
    CardLog(text);
}

bool CardInHand(const CardDeckState* deck, int index) {
    for (int i = 0; i < deck->hand_count; ++i) if (deck->hand[i] == index) return true;
    return false;
}

bool CardInDrawPile(const CardDeckState* deck, int index) {
    return index >= 0 && index < deck->count && deck->cards[index].uses_left > 0 &&
           !deck->played_this_battle[index] && index != deck->loaded && !CardInHand(deck, index);
}

int CardsInDrawPile(const CardDeckState* deck) {
    bool held[kMaxDeckCards] = {};
    for (int i = 0; i < deck->hand_count; ++i) {
        const int card = deck->hand[i];
        if (card >= 0 && card < deck->count) held[card] = true;
    }
    int count = 0;
    for (int i = 0; i < deck->count; ++i)
        if (deck->cards[i].uses_left > 0 && !deck->played_this_battle[i] &&
            i != deck->loaded && !held[i]) ++count;
    return count;
}

bool SpendCardUse(CardDeckState* deck, int index) {
    if (!deck || index < 0 || index >= deck->count ||
        deck->played_this_battle[index] || deck->cards[index].uses_left <= 0) return false;
    if (!deck->unlimited_uses || deck->cards[index].temporary) --deck->cards[index].uses_left;
    deck->played_this_battle[index] = true;
    ++deck->played_this_turn;
    return true;
}

bool ShowCardUses(const CardDeckState* deck, const DeckCard& card) {
    return !deck || !deck->unlimited_uses || card.temporary;
}

int CardBoonValue(const CardDeckState* deck, const char* key) {
    if (!deck || !deck->character) {
        return 0;
    }
    char key1[32], key2[32];
    wsprintfA(key1, "%s1", key);
    wsprintfA(key2, "%s2", key);
    int total = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        int level = 1;
        if (!TextEquals(rule.type, "card_boon") ||
            !CharacterHasPassive(deck->character, rule.passive, &level)) {
            continue;
        }
        const int first = RuleArgInt(rule.args, key1, 0);
        total += level >= 2 ? RuleArgInt(rule.args, key2, first) : first;
    }
    return total;
}

void SpawnCurrencyFx(const CardDeckState* deck, int kind, int amount, const FxTile& from,
                     bool quiet = false);

void CardBoonBattleStart(CardDeckState* deck) {
    const int bones = CardBoonValue(deck, "bones");
    const int blood = CardBoonValue(deck, "blood");
    if (bones <= 0 && blood <= 0) {
        return;
    }
    deck->bones += bones > 0 ? bones : 0;
    deck->blood += blood > 0 ? blood : 0;
    SpawnCurrencyFx(deck, 1, bones, FxTile{});
    SpawnCurrencyFx(deck, 2, blood, FxTile{});
    char text[96];
    wsprintfA(text, "card_boon: battle starts with +%d bones, +%d blood", bones, blood);
    CardLog(text);
}

bool CardBoonRoll(const CardDeckState* deck, const char* key) {
    const int chance = CardBoonValue(deck, key);
    return chance > 0 && CardRandom(100) < chance;
}

void CardBoonAfterDraw(CardDeckState* deck) {
    if (CardBoonRoll(deck, "free_draw")) {
        deck->drawn_this_turn = false;
        CardLog("card_boon: the draw was not used up");
    }
}

void RollRandomSigils(DeckCard& card);
extern int g_card_hoard_selected;
extern bool g_hoard_mouse_armed;

void QueueDeckSearch(CardDeckState* deck) {
    if (deck->hoard_pending) {
        ++deck->hoard_extra;
    } else {
        deck->hoard_pending = true;
        g_card_hoard_selected = 0;
        g_hoard_mouse_armed = false;
    }
    g_card_menu_open = true;
}

bool MagpiePick(CardDeckState* deck) {
    const int queued = deck->hoard_pending ? 1 + deck->hoard_extra : 0;
    if (CardsInDrawPile(deck) <= queued || deck->hand_count + queued >= kMaxHandCards ||
        !CardBoonRoll(deck, "pick_draw")) {
        return false;
    }
    QueueDeckSearch(deck);
    CardLog("card_boon: Magpie's Eye, this draw picks from the draw pile");
    return true;
}

bool DrawOneCard(CardDeckState* deck, bool squirrel, bool opening = false) {
    if (!deck || deck->hand_count >= kMaxHandCards || (!opening && deck->drawn_this_turn)) return false;
    if (squirrel) {
        if (!deck->has_token || deck->tokens_drawn >= deck->token_max) return false;
        ++deck->tokens_drawn;
        deck->hand[deck->hand_count++] = kLoadedToken;
        if (!opening) {
            deck->drawn_this_turn = true;
            CardBoonAfterDraw(deck);
        }
        return true;
    }
    if (MagpiePick(deck)) {
        if (!opening) {
            deck->drawn_this_turn = true;
            CardBoonAfterDraw(deck);
        }
        return true;
    }
    int pool[kMaxDeckCards];
    int n = 0;
    for (int i = 0; i < deck->count; ++i) {
        if (!CardInDrawPile(deck, i)) continue;
        const DeckCard& card = deck->cards[i];
        if (opening && card.cost > 0 &&
            !(card.cost_kind == 1 && card.cost <= deck->bones) &&
            !(card.cost_kind == 2 && card.cost <= deck->blood + (deck->has_token ? 1 : 0))) continue;
        pool[n++] = i;
    }
    if (!n) return false;
    const int drawn = pool[CardRandom(n)];
    deck->hand[deck->hand_count++] = drawn;
    RollRandomSigils(deck->cards[drawn]);
    if (!opening) {
        deck->drawn_this_turn = true;
        CardBoonAfterDraw(deck);
    }
    return true;
}

bool DrawPileCard(CardDeckState* deck) {
    if (!deck || deck->hand_count >= kMaxHandCards) return false;
    if (MagpiePick(deck)) return true;
    int pool[kMaxDeckCards];
    int n = 0;
    for (int i = 0; i < deck->count; ++i) {
        if (CardInDrawPile(deck, i)) pool[n++] = i;
    }
    if (!n) return false;
    const int drawn = pool[CardRandom(n)];
    deck->hand[deck->hand_count++] = drawn;
    RollRandomSigils(deck->cards[drawn]);
    return true;
}

bool AddTemporaryHandCardFromNode(CardDeckState* deck, const void* node);

void AddTestHandCards(CardDeckState* deck) {
    const void* list = GetGonFieldValue(deck->gon, "card_test_hand");
    if (GonNodeType(list) == 0 || !g_gon_begin || !g_gon_end) {
        return;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || begin >= end || end - begin > kGonValueStride * kMaxHandCards) {
        return;
    }
    for (std::uintptr_t entry = begin; entry < end; entry += kGonValueStride) {
        if (AddTemporaryHandCardFromNode(deck, reinterpret_cast<const void*>(entry))) {
            RollRandomSigils(deck->cards[deck->count - 1]);
        }
    }
}

void DrawOpeningHand(CardDeckState* deck, int draws) {
    DrawOneCard(deck, true, true);
    const bool payable = draws > 0 && DrawOneCard(deck, false, true);
    for (int i = payable ? 1 : 0; i < draws; ++i) DrawPileCard(deck);
}

void BeginCardHandTurn(CardDeckState* deck) {
    deck->played_this_turn = 0;
    deck->sacrificed_this_turn = false;
    deck->sacrifices_this_turn = 0;
    deck->drawn_this_turn = false;
    if (!deck->hand_initialized) {
        DrawOpeningHand(deck, CardGonInt(deck->gon, "card_opening_draws", 0, 16, 1));
        AddTestHandCards(deck);
        deck->hand_initialized = true;
    }
}

void CardDeckOutOfCardsTurn(CardDeckState* deck);

void CardDeckBeginTurn(void* character) {
    g_card_menu_open = false;
    g_card_menu_selected = 0;
    CardDeckState* deck = FindCardDeck(character, false);
    if (!deck || !deck->gon) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (!battle) {
        return;
    }
    if (deck->battle != battle) {
        SaveMissedBattleEnd(deck);
        BuildCardDeck(deck, battle);
        CardBoonBattleStart(deck);
    }
    BeginCardHandTurn(deck);
    char text[64];
    wsprintfA(text, "card_deck: retained %d hand cards, draw available", deck->hand_count);
    CardLog(text);
    CardDeckOutOfCardsTurn(deck);
}
