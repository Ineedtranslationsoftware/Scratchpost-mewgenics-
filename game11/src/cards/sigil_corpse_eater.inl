struct AutoPlayPending {
    CardDeckState* deck;
    void* battle;
    void* corpse;
    BoardPosition tile;
    int card;
    int stage;
};
constexpr int kMaxAutoPlays = 8;
AutoPlayPending g_auto_plays[kMaxAutoPlays] = {};
int g_auto_play_next = 0;

const char* CardSigilAt(const DeckCard& card, int s);

bool CardAutoPlaysOnDeath(const DeckCard& card) {
    for (int s = 0; s < card.base_sigil_count + card.sigil_count; ++s) {
        const void* gon = AbilityDefinitionGon(CardSigilAt(card, s));
        if (gon && ReadGonBool(gon, "sigil_auto_play_on_death", false)) {
            return true;
        }
    }
    return false;
}

const char* CardSigilWithKeyword(const DeckCard& card, const char* keyword) {
    for (int s = 0; s < card.base_sigil_count + card.sigil_count; ++s) {
        const void* gon = AbilityDefinitionGon(CardSigilAt(card, s));
        if (gon && GonNodeType(GetGonFieldValue(gon, keyword)) != 0) {
            return CardSigilAt(card, s);
        }
    }
    return nullptr;
}

bool AutoPlayClaimed(const CardDeckState* deck, int card) {
    for (const AutoPlayPending& pending : g_auto_plays) {
        if (pending.deck == deck && pending.card == card) {
            return true;
        }
    }
    return false;
}

void SpawnSigilFxAt(void* reference, BoardPosition tile, const char* sigil);

void RunAutoPlay(std::uintptr_t index) {
    if (index >= static_cast<std::uintptr_t>(kMaxAutoPlays)) {
        return;
    }
    AutoPlayPending& pending = g_auto_plays[index];
    CardDeckState* deck = pending.deck;
    if (!deck) {
        return;
    }
    void* owner = deck->character;
    const int card_index = pending.card;
    const bool usable =
        owner && deck->battle == pending.battle &&
        ReadBattleKey(owner) == pending.battle && card_index >= 0 &&
        card_index < deck->count && deck->cards[card_index].uses_left > 0 &&
        !deck->played_this_battle[card_index] && CardInHand(deck, card_index) &&
        IsReadableAddress(static_cast<char*>(owner) + kCharacterCurrentHealthOffset,
                          sizeof(int)) &&
        *reinterpret_cast<const int*>(static_cast<char*>(owner) +
                                      kCharacterCurrentHealthOffset) > 0;
    if (!usable) {
        pending.deck = nullptr;
        CardLog("card_sigil: auto-play dropped (card or owner no longer usable)");
        return;
    }
    if (pending.stage == 0) {
        pending.stage = 1;
        void* occupant = FindCharacterAtPosition(owner, pending.tile);
        if (occupant && occupant != pending.corpse &&
            IsReadableAddress(static_cast<char*>(occupant) +
                                  kCharacterCurrentHealthOffset, sizeof(int)) &&
            *reinterpret_cast<const int*>(static_cast<char*>(occupant) +
                                          kCharacterCurrentHealthOffset) > 0) {
            pending.deck = nullptr;
            CardLog("card_sigil: auto-play tile taken by another unit; card stays in the hand");
            return;
        }
        void* corpse_object = pending.corpse ? FindCharacterTacticsObject(pending.corpse)
                                             : nullptr;
        BoardPosition corpse_tile;
        if (corpse_object && ReadTacticsPosition(corpse_object, &corpse_tile) &&
            corpse_tile.x == pending.tile.x && corpse_tile.y == pending.tile.y) {
            DispatchVanillaEffect(pending.corpse, "VaporizeCorpse", 1, owner);
            CardLog("card_sigil: auto-play vaporized the corpse on the tile");
            if (QueueGameCallback(owner, &RunAutoPlay, index)) {
                return;
            }
        }
    }
    const DeckCard& card = deck->cards[card_index];
    if (!DispatchEffectNode(owner, "ConjureSingleUseBonusAbility", card.node)) {
        pending.deck = nullptr;
        CardLog("card_sigil: auto-play could not conjure the card");
        return;
    }
    for (int i = 0; i < deck->hand_count; ++i) {
        if (deck->hand[i] != card_index) {
            continue;
        }
        const int previous = deck->loaded;
        if (previous == kLoadedToken ||
            (previous >= 0 && previous < deck->count &&
             deck->cards[previous].uses_left > 0)) {
            deck->hand[i] = previous;
        } else {
            for (int j = i; j + 1 < deck->hand_count; ++j) {
                deck->hand[j] = deck->hand[j + 1];
            }
            --deck->hand_count;
        }
        break;
    }
    deck->loaded = card_index;
    pending.deck = nullptr;
    void* ability = IsReadableAddress(static_cast<char*>(owner) + 0xE0, sizeof(void*))
                        ? *reinterpret_cast<void**>(static_cast<char*>(owner) + 0xE0)
                        : nullptr;
    if (!ability || !AbilityHasId(ability, card.id) || !g_game_base) {
        CardLog("card_sigil: auto-play card is in the bonus slot but not found there; cast it by hand");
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
    g_free_card_ability = ability;
    g_auto_play_ability = ability;
    auto do_action = reinterpret_cast<CharacterDoActionFn>(g_game_base + kCharacterDoActionRva);
    do_action(owner, action, true);
    if (deck->loaded == card_index) {
        g_free_card_ability = nullptr;
        g_auto_play_ability = nullptr;
        CardLog("card_sigil: auto-play cast did not go off; card left in the bonus slot");
    } else {
        char text[96];
        wsprintfA(text, "card_sigil: auto-played %s on the dead unit's tile", card.id);
        CardLog(text);
        const char* sigil = CardSigilWithKeyword(card, "sigil_auto_play_on_death");
        if (sigil) {
            SpawnSigilFxAt(owner, pending.tile, sigil);
        }
    }
}

struct DeathSpot {
    void* unit;
    void* battle;
    BoardPosition tile;
    void* killer;
};
constexpr int kMaxDeathSpots = 8;
DeathSpot g_death_spots[kMaxDeathSpots] = {};
int g_death_spot_next = 0;
volatile LONG g_auto_play_death_logs = 0;

void AutoPlayNoteDeath(void* unit) {
    if (!unit || !g_turn_queue_callback ||
        !IsReadableAddress(static_cast<char*>(unit) + 0x4C2, 1) ||
        *(static_cast<unsigned char*>(unit) + 0x4C2) != 0) {
        return;
    }
    void* object = FindCharacterTacticsObject(unit);
    DeathSpot spot = {unit, ReadBattleKey(unit), {0, 0}, nullptr};
    if (!spot.battle || !object || !ReadTacticsPosition(object, &spot.tile)) {
        return;
    }
    if (IsReadableAddress(static_cast<char*>(unit) + 0x4D8, sizeof(void*))) {
        void* source = *reinterpret_cast<void**>(static_cast<char*>(unit) + 0x4D8);
        void* killer = nullptr;
        if (source && ReadTacticsObjectCharacter(source, &killer) && killer != unit) {
            spot.killer = killer;
        }
    }
    g_death_spots[g_death_spot_next] = spot;
    g_death_spot_next = (g_death_spot_next + 1) % kMaxDeathSpots;
}

const DeathSpot* FindDeathSpot(void* unit) {
    for (int k = 1; k <= kMaxDeathSpots; ++k) {
        const DeathSpot& spot =
            g_death_spots[(g_death_spot_next - k + kMaxDeathSpots) % kMaxDeathSpots];
        if (spot.unit == unit) {
            return &spot;
        }
    }
    return nullptr;
}

void AutoPlayDeathLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_auto_play_death_logs) <= 40) {
        Log(kOwner, text);
    }
}

void AutoPlayOnUnitDied(void* unit) {
    if (!unit || !g_turn_queue_callback) {
        return;
    }
    if (unit == g_last_sacrificed_unit &&
        GetTickCount64() - g_last_sacrificed_tick < 10000) {
        AutoPlayDeathLog("card_sigil: death seen: sacrificed, no auto-play");
        return;
    }
    const DeathSpot* noted = FindDeathSpot(unit);
    const DeathSpot spot = noted ? *noted : DeathSpot{nullptr, nullptr, {0, 0}, nullptr};
    if (!spot.unit) {
        AutoPlayDeathLog("card_sigil: death seen: was already dead or off the board before it died");
        return;
    }
    void* battle = spot.battle;
    const bool summon = BloodValueOf(unit, battle) > 0;
    CharacterIsEnemyFn is_enemy = g_original_character_is_enemy;
    bool deck_seen = false;
    bool kind_ok = false;
    for (CardDeckState& deck : g_card_decks) {
        if (!deck.character || deck.character == unit || deck.battle != battle) {
            continue;
        }
        deck_seen = true;
        const bool enemy = is_enemy && is_enemy(deck.character, unit, 0);
        if (!summon && !enemy) {
            continue;
        }
        kind_ok = true;
        for (int i = 0; i < deck.hand_count; ++i) {
            const int index = deck.hand[i];
            if (index < 0 || index >= deck.count || deck.cards[index].uses_left <= 0 ||
                deck.played_this_battle[index] || AutoPlayClaimed(&deck, index) ||
                !CardAutoPlaysOnDeath(deck.cards[index])) {
                continue;
            }
            const int slot = g_auto_play_next;
            g_auto_play_next = (g_auto_play_next + 1) % kMaxAutoPlays;
            g_auto_plays[slot] = {&deck, battle, unit, spot.tile, index, 0};
            if (!QueueGameCallback(deck.character, &RunAutoPlay,
                                   static_cast<std::uintptr_t>(slot))) {
                g_auto_plays[slot].deck = nullptr;
                CardLog("card_sigil: auto-play could not be queued");
                return;
            }
            char text[96];
            wsprintfA(text, "card_sigil: %s will auto-play where a %s died",
                      deck.cards[index].id, enemy ? "enemy" : "summon");
            CardLog(text);
            return;
        }
    }
    AutoPlayDeathLog(!deck_seen ? "card_sigil: death seen: no card deck in this battle"
                     : !kind_ok ? "card_sigil: death seen: an ally that is not a card summon"
                                : "card_sigil: death seen: no Corpse Eater card in the hand");
}
