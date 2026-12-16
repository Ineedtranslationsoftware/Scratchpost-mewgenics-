int g_struck_add_unit_next = 0;
int g_summon_origin_next = 0;

struct StarvationPending {
    CardDeckState* deck;
    void* battle;
    int number;
    ULONGLONG tick;
};
StarvationPending g_starvation_pending = {};
constexpr ULONGLONG kStarvationPendingMs = 10000;

bool DeckOutOfCards(const CardDeckState* deck) {
    return CardsInDrawPile(deck) == 0 &&
           !(deck->has_token && deck->tokens_drawn < deck->token_max);
}

void CardDeckOutOfCardsTurn(CardDeckState* deck) {
    if (!deck || !deck->battle || !deck->character || !deck->gon ||
        !DeckOutOfCards(deck)) {
        return;
    }
    for (SummonOrigin& entry : g_summon_origins) {
        if (!entry.unit || entry.deck != deck || entry.battle != deck->battle ||
            entry.card < 0 || entry.card >= deck->count) {
            continue;
        }
        const void* grow = deck->cards[entry.card].out_of_cards;
        if (grow && FollowUpCharacterAlive(entry.unit) &&
            DispatchEffectNode(entry.unit, "ForceUseAbility", const_cast<void*>(grow))) {
            CardLog("card_deck: out of cards, a card_out_of_cards summon grew");
        }
    }
    void* spawn = GetGonFieldValue(deck->gon, "card_starvation");
    if (GonNodeType(spawn) == 0) {
        return;
    }
    ++deck->starvations;
    g_starvation_pending = {deck, deck->battle, deck->starvations, GetTickCount64()};
    char text[80];
    wsprintfA(text, "card_deck: out of cards, Starvation %d comes", deck->starvations);
    CardLog(text);
    if (!DispatchEffectNode(deck->character, "ForceUseAbility", spawn)) {
        CardLog("card_deck: the card_starvation ability could not be cast");
    }
}

void StarvationArrived(void* unit) {
    StarvationPending pending = g_starvation_pending;
    g_starvation_pending = {};
    CardDeckState* deck = pending.deck;
    if (!unit || !deck || !pending.battle || pending.battle != ReadBattleKey(unit) ||
        deck->battle != pending.battle ||
        GetTickCount64() - pending.tick > kStarvationPendingMs) {
        return;
    }
    const int steps = pending.number - 1;
    int attack = 0;
    int health = 0;
    ReadGonSignedInt(deck->gon, "card_starvation_grow_attack", 0, 999, &attack);
    ReadGonSignedInt(deck->gon, "card_starvation_grow_health", 0, 999, &health);
    if (steps > 0 && attack > 0) {
        DispatchVanillaEffect(unit, "DamageUp", steps * attack);
    }
    if (steps > 0 && health > 0) {
        DispatchVanillaEffect(unit, "MaxHPUp", steps * health);
        DispatchVanillaEffect(unit, "HealthGain", steps * health);
    }
    int late_from = 0;
    void* late = GetGonFieldValue(deck->gon, "card_starvation_late");
    if (GonNodeType(late) != 0 &&
        ReadGonSignedInt(deck->gon, "card_starvation_late_from", 1, 99, &late_from) &&
        pending.number >= late_from) {
        DispatchEffectNode(unit, "ForceUseAbility", late);
    }
    char text[96];
    wsprintfA(text, "card_deck: Starvation %d is +%d/+%d", pending.number,
              steps > 0 ? steps * attack : 0, steps > 0 ? steps * health : 0);
    CardLog(text);
}

void ApplyCardBehaviours(void* unit, const LastCardCast& last) {
    SummonOrigin& entry = g_summon_origins[g_summon_origin_next];
    g_summon_origin_next = (g_summon_origin_next + 1) % kMaxSummonOrigins;
    entry = {unit, last.battle, last.deck, last.card, false};
    const DeckCard& card = last.deck->cards[last.card];
    CardDeckState* morsel_deck = last.deck;
    if (card.cost_kind == 2 && (morsel_deck->morsel_attack > 0 || morsel_deck->morsel_health > 0)) {
        if (morsel_deck->morsel_attack > 0) {
            DispatchVanillaEffect(unit, "DamageUp", morsel_deck->morsel_attack);
        }
        if (morsel_deck->morsel_health > 0) {
            DispatchVanillaEffect(unit, "MaxHPUp", morsel_deck->morsel_health);
            DispatchVanillaEffect(unit, "HealthGain", morsel_deck->morsel_health);
        }
        char text[112];
        wsprintfA(text, "card_sigil: Morsel gave +%d/+%d to the blood card's summon",
                  morsel_deck->morsel_attack, morsel_deck->morsel_health);
        CardLog(text);
        morsel_deck->morsel_attack = 0;
        morsel_deck->morsel_health = 0;
    }
    if (card.attack_from) {
        ++g_variable_attack_registered;
        CardLog("card_sigil: summon attacks with a live value (card_attack_from)");
    }
    const int ouroboros = last.deck->ouroboros;
    if (card.ouroboros && ouroboros > 0) {
        if (card.ouroboros_attack > 0) {
            DispatchVanillaEffect(unit, "DamageUp", ouroboros * card.ouroboros_attack);
        }
        if (card.ouroboros_health > 0) {
            DispatchVanillaEffect(unit, "MaxHPUp", ouroboros * card.ouroboros_health);
            DispatchVanillaEffect(unit, "HealthGain", ouroboros * card.ouroboros_health);
        }
        CardLog("card_sigil: Ouroboros summon starts grown");
    }
    if (card.chime_keeper) {
        RegisterChimeKeeper(unit, last.battle, card.chime_keeper);
    }
    if (card.sacrifice_lives > 0) {
        SigilEconomyUnit* lives = FindSigilEconomyUnit(unit, true);
        if (lives && card.sacrifice_lives > lives->lives) {
            lives->lives = card.sacrifice_lives;
        }
    }
}

void SpawnSigilFx(void* unit, const char* sigil);

void ApplySigilKeywords(void* unit, const char* sigil, void* battle) {
    const void* gon = AbilityDefinitionGon(sigil);
    if (!gon) {
        return;
    }
    if (ReadGonBool(gon, "sigil_ignored_by_enemies", false)) {
        RegisterSigilHiddenUnit(unit, battle, false);
    } else if (ReadGonBool(gon, "sigil_submerge", false)) {
        RegisterSigilHiddenUnit(unit, battle, true, gon);
    }
    if (ReadGonBool(gon, "sigil_double_death", false)) {
        RegisterDoubleDeathUnit(unit, battle);
    }
    const void* cling = GetGonFieldValue(gon, "sigil_cling");
    if (GonNodeType(cling) != 0) {
        RegisterClingerUnit(unit, battle, cling);
    }
    const void* counter = GetGonFieldValue(gon, "sigil_counter_neighbors");
    if (GonNodeType(counter) != 0) {
        RegisterBellistUnit(unit, battle, counter);
    }
    void* on_summon = GetGonFieldValue(gon, "sigil_on_summon");
    if (GonNodeType(on_summon) != 0 &&
        DispatchEffectNode(unit, "ForceUseAbility", on_summon)) {
        CardLog("card_sigil: summon cast its sigil_on_summon ability");
        SpawnSigilFx(unit, sigil);
    }
    int value = 0;
    if (ReadGonSignedInt(gon, "sigil_blood", 1, 99, &value)) {
        SetBloodFloor(unit, value);
        CardLog("card_sigil: summon blood value raised");
    }
    int turn_bones = 0;
    int corpse_bones = 0;
    int lives = 0;
    ReadGonSignedInt(gon, "sigil_turn_bones", 1, 99, &turn_bones);
    ReadGonSignedInt(gon, "sigil_corpse_bones", 1, 99, &corpse_bones);
    ReadGonSignedInt(gon, "sigil_sacrifice_lives", 1, 99, &lives);
    if (turn_bones > 0 || corpse_bones > 0 || lives > 0) {
        SigilEconomyUnit* entry = FindSigilEconomyUnit(unit, true);
        if (entry) {
            if (turn_bones > 0) {
                entry->turn_bones = turn_bones;
                entry->turn_every = 1;
                ReadGonSignedInt(gon, "sigil_turn_bones_every", 1, 99, &entry->turn_every);
            }
            if (corpse_bones > entry->corpse_bones) {
                entry->corpse_bones = corpse_bones;
            }
            if (lives > entry->lives) {
                entry->lives = lives;
            }
            CardLog("card_sigil: registered a bone/sacrifice sigil summon");
        }
    }
}

void RegisterMorselUnit(void* unit, const char* sigil, const DeckCard& card) {
    const void* gon = AbilityDefinitionGon(sigil);
    if (!gon || !ReadGonBool(gon, "sigil_morsel", false)) {
        return;
    }
    SigilEconomyUnit* entry = FindSigilEconomyUnit(unit, true);
    if (!entry) {
        return;
    }
    entry->morsel = true;
    entry->morsel_attack = card.has_stats && card.attack > 0 ? card.attack : 0;
    entry->morsel_health = card.has_stats && card.health > 0 ? card.health : 0;
    CardLog("card_sigil: registered a Morsel summon");
}

void MorselOnSacrificed(void* unit, CardDeckState* deck) {
    SigilEconomyUnit* entry = FindSigilEconomyUnit(unit, false);
    if (!deck || !entry || !entry->morsel) {
        return;
    }
    deck->morsel_attack += entry->morsel_attack;
    deck->morsel_health += entry->morsel_health;
    SigilFxFire(unit, "sigil_morsel");
    char text[112];
    wsprintfA(text, "card_sigil: Morsel banked, next blood card gets +%d/+%d",
              deck->morsel_attack, deck->morsel_health);
    CardLog(text);
}

struct HitDrawUnit {
    void* unit;
    CardDeckState* deck;
    void* battle;
    int cards;
};
constexpr int kMaxHitDrawUnits = 32;
HitDrawUnit g_hit_draw_units[kMaxHitDrawUnits] = {};
int g_hit_draw_next = 0;
int g_hit_draw_registered = 0;

void ForgetHitDrawUnit(void* unit) {
    for (HitDrawUnit& entry : g_hit_draw_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
            entry.deck = nullptr;
        }
    }
}

void LooterOnHit(void* victim, const void* damage_instance) {
    if (!g_hit_draw_registered || !victim || !damage_instance) {
        return;
    }
    void* attacker_object = *reinterpret_cast<void* const*>(damage_instance);
    void* attacker = nullptr;
    if (!attacker_object || !ReadTacticsObjectCharacter(attacker_object, &attacker) ||
        !attacker || attacker == victim) {
        return;
    }
    CharacterIsEnemyFn is_enemy = g_original_character_is_enemy;
    for (const HitDrawUnit& entry : g_hit_draw_units) {
        if (entry.unit != attacker || !entry.deck || entry.deck->battle != entry.battle ||
            !is_enemy || !is_enemy(attacker, victim, 0)) {
            continue;
        }
        int drawn = 0;
        while (drawn < entry.cards && DrawPileCard(entry.deck)) {
            ++drawn;
        }
        if (drawn > 0) {
            SigilFxFire(attacker, "sigil_hit_draw");
        }
        char text[96];
        wsprintfA(text, "card_sigil: a looter hit, %d card(s) drawn", drawn);
        CardLog(text);
        return;
    }
}

struct RemoveOnDeathUnit {
    void* unit;
    void* battle;
    CardDeckState* deck;
    int card;
};
constexpr int kMaxRemoveOnDeathUnits = 32;
RemoveOnDeathUnit g_remove_on_death_units[kMaxRemoveOnDeathUnits] = {};
int g_remove_on_death_next = 0;

void ForgetRemoveOnDeathUnit(void* unit) {
    for (RemoveOnDeathUnit& entry : g_remove_on_death_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
        }
    }
}

void SpawnSpentCardFx(const CardDeckState* deck, const DeckCard& card);

void RemoveCardOnUnitDied(void* unit) {
    for (RemoveOnDeathUnit& entry : g_remove_on_death_units) {
        if (!entry.unit || entry.unit != unit) {
            continue;
        }
        entry.unit = nullptr;
        CardDeckState* deck = entry.deck;
        if (deck && deck->battle == entry.battle && entry.card >= 0 &&
            entry.card < deck->count) {
            SigilFxFire(unit, "sigil_death_removes_card");
            if (deck->cards[entry.card].uses_left > 0) {
                SpawnSpentCardFx(deck, deck->cards[entry.card]);
            }
            deck->cards[entry.card].uses_left = 0;
            char text[96];
            wsprintfA(text, "card_sigil: %s is gone from the deck (its summon died)",
                      deck->cards[entry.card].id);
            CardLog(text);
        }
        return;
    }
}

struct GiftOnDeathUnit {
    void* unit;
    void* battle;
    CardDeckState* deck;
};
constexpr int kMaxGiftOnDeathUnits = 32;
GiftOnDeathUnit g_gift_on_death_units[kMaxGiftOnDeathUnits] = {};
int g_gift_on_death_next = 0;

void ForgetGiftOnDeathUnit(void* unit) {
    for (GiftOnDeathUnit& entry : g_gift_on_death_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
        }
    }
}

bool AddRandomPoolCard(CardDeckState* deck) {
    const void* list = deck ? GetGonFieldValue(deck->gon, "card_deck") : nullptr;
    if (GonNodeType(list) == 0 || !g_gon_begin || !g_gon_end) {
        return false;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || begin >= end || end - begin > kGonValueStride * 256) {
        return false;
    }
    const int n = static_cast<int>((end - begin) / kGonValueStride);
    const std::uintptr_t entry = begin + static_cast<std::uintptr_t>(CardRandom(n)) * kGonValueStride;
    return AddTemporaryHandCardFromNode(deck, reinterpret_cast<const void*>(entry));
}

void GiftCardOnUnitDied(void* unit) {
    for (GiftOnDeathUnit& entry : g_gift_on_death_units) {
        if (!entry.unit || entry.unit != unit) {
            continue;
        }
        if (entry.deck && entry.deck->battle == entry.battle &&
            AddRandomPoolCard(entry.deck)) {
            CardLog("card_sigil: a gift bearer died, random card to the hand");
            SigilFxFire(unit, "sigil_death_random_card");
        }
        return;
    }
}

bool DeckHoldsCardId(const CardDeckState* deck, const char* id) {
    for (int i = 0; i < deck->hand_count; ++i) {
        const int index = deck->hand[i];
        if (index >= 0 && index < deck->count && TextEquals(deck->cards[index].id, id)) {
            return true;
        }
    }
    return deck->loaded >= 0 && deck->loaded < deck->count &&
           TextEquals(deck->cards[deck->loaded].id, id);
}

void RegisterReturnOnDeathUnit(void* unit, CardDeckState* deck, int card, void* battle);

void ApplyDeckSigilKeywords(void* unit, const char* sigil, const LastCardCast& last) {
    const void* gon = AbilityDefinitionGon(sigil);
    if (!gon) {
        return;
    }
    const void* hand_card = GetGonFieldValue(gon, "sigil_hand_card");
    if (GonNodeType(hand_card) != 0 && last.deck) {
        GameString text;
        char id[kIdBufSize] = {};
        if (ReadGonValueString(hand_card, &text)) {
            StdStringReadValue(&text, id, sizeof(id));
            if (g_game_string_destroy) {
                g_game_string_destroy(&text);
            }
        }
        if (id[0] && !DeckHoldsCardId(last.deck, id) &&
            AddTemporaryHandCardFromNode(last.deck, hand_card)) {
            SpawnSigilFx(unit, sigil);
        }
    }
    int hit_draw = 0;
    if (ReadGonSignedInt(gon, "sigil_hit_draw", 1, 10, &hit_draw) && last.deck) {
        HitDrawUnit& entry = g_hit_draw_units[g_hit_draw_next];
        g_hit_draw_next = (g_hit_draw_next + 1) % kMaxHitDrawUnits;
        entry = {unit, last.deck, last.battle, hit_draw};
        ++g_hit_draw_registered;
        CardLog("card_sigil: registered a hit-draw summon");
    }
    if (ReadGonBool(gon, "sigil_death_random_card", false) && last.deck) {
        GiftOnDeathUnit& entry = g_gift_on_death_units[g_gift_on_death_next];
        g_gift_on_death_next = (g_gift_on_death_next + 1) % kMaxGiftOnDeathUnits;
        entry = {unit, last.battle, last.deck};
        CardLog("card_sigil: registered a gift-on-death summon");
    }
    if (ReadGonBool(gon, "sigil_death_removes_card", false) && last.deck && last.card >= 0) {
        RemoveOnDeathUnit& entry = g_remove_on_death_units[g_remove_on_death_next];
        g_remove_on_death_next = (g_remove_on_death_next + 1) % kMaxRemoveOnDeathUnits;
        entry = {unit, last.battle, last.deck, last.card};
        CardLog("card_sigil: registered a remove-on-death summon");
    }
    if (ReadGonBool(gon, "sigil_return_on_death", false)) {
        RegisterReturnOnDeathUnit(unit, last.deck, last.card, last.battle);
    }
    const void* struck = GetGonFieldValue(gon, "sigil_struck_add_card");
    if (GonNodeType(struck) != 0) {
        StruckAddUnit& entry = g_struck_add_units[g_struck_add_unit_next];
        g_struck_add_unit_next = (g_struck_add_unit_next + 1) % kMaxStruckAddUnits;
        entry = {unit, last.deck, last.battle, struck};
        CardLog("card_sigil: registered a struck-add-card summon");
    }
}
