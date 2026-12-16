struct SummonOrigin {
    void* unit;
    void* battle;
    CardDeckState* deck;
    int card;
    bool toggled;
};
constexpr int kMaxSummonOrigins = 64;
SummonOrigin g_summon_origins[kMaxSummonOrigins] = {};
int g_variable_attack_registered = 0;

void ForgetSummonOrigin(void* unit) {
    for (SummonOrigin& entry : g_summon_origins) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
        }
    }
}

SummonOrigin* FindSummonOrigin(void* unit) {
    for (SummonOrigin& entry : g_summon_origins) {
        if (entry.unit && entry.unit == unit && entry.deck &&
            entry.deck->battle == entry.battle && entry.card >= 0 &&
            entry.card < entry.deck->count) {
            return &entry;
        }
    }
    return nullptr;
}

bool IsChimeSummon(void* unit) {
    SummonOrigin* origin = unit ? FindSummonOrigin(unit) : nullptr;
    return origin && origin->deck->cards[origin->card].chime &&
           IsReadableAddress(static_cast<char*>(unit) + kCharacterCurrentHealthOffset,
                             sizeof(int)) &&
           *reinterpret_cast<const int*>(static_cast<char*>(unit) +
                                         kCharacterCurrentHealthOffset) > 0;
}

bool IsTerrainSummon(void* unit) {
    SummonOrigin* origin = unit ? FindSummonOrigin(unit) : nullptr;
    if (!origin || !origin->deck->cards[origin->card].unsacrificable) {
        return false;
    }
    for (const BloodUnit& entry : g_blood_units) {
        if (entry.unit == unit && entry.battle == origin->battle && entry.floor > 0) {
            return false;
        }
    }
    return true;
}

int BasicAttackBaseDamage(void* unit) {
    if (!unit || !IsReadableAddress(static_cast<char*>(unit) + 0xD8, sizeof(void*))) {
        return 0;
    }
    const void* ability = *reinterpret_cast<void* const*>(static_cast<char*>(unit) + 0xD8);
    if (!ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return 0;
    }
    const char* gon = *reinterpret_cast<const char* const*>(static_cast<const char*>(ability) + 0x28);
    char id[kIdBufSize] = {};
    if (!gon || !IsReadableAddress(gon + 0x88, sizeof(GameString)) ||
        !StdStringReadValue(gon + 0x88, id, sizeof(id))) {
        return 0;
    }
    int maximum = 0;
    const int damage = AbilityBaseDamage(id, CardDamageVars{}, &maximum);
    return damage > 0 ? damage : 0;
}

int BellAttackValue(void* unit, void* owner) {
    BoardPosition tile;
    BoardPosition owner_tile;
    void* object = FindCharacterTacticsObject(unit);
    void* owner_object = FindCharacterTacticsObject(owner);
    if (!object || !owner_object || !ReadTacticsPosition(object, &tile) ||
        !ReadTacticsPosition(owner_object, &owner_tile)) {
        return 0;
    }
    const int dx = tile.x - owner_tile.x;
    const int dy = tile.y - owner_tile.y;
    int value = 4 - ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy));
    if (value < 0) {
        value = 0;
    }
    for (const SummonOrigin& entry : g_summon_origins) {
        BoardPosition chime;
        if (!entry.unit || entry.unit == unit || !IsChimeSummon(entry.unit)) {
            continue;
        }
        void* chime_object = FindCharacterTacticsObject(entry.unit);
        if (!chime_object || !ReadTacticsPosition(chime_object, &chime)) {
            continue;
        }
        const int cx = chime.x - tile.x;
        const int cy = chime.y - tile.y;
        if ((cx < 0 ? -cx : cx) + (cy < 0 ? -cy : cy) == 1) {
            ++value;
        }
    }
    return value;
}

bool VariableAttackHit(void* victim, const void* damage_instance, int* value) {
    if (!g_variable_attack_registered || !victim || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return false;
    }
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    const int amount = *reinterpret_cast<const int*>(bytes + kDamageInstanceAmountOffset);
    if (amount <= 0 || type == 3 || type == 5) {
        return false;
    }
    void* attacker_object = *reinterpret_cast<void* const*>(damage_instance);
    void* attacker = nullptr;
    if (!attacker_object || !ReadTacticsObjectCharacter(attacker_object, &attacker) ||
        !attacker || attacker == victim) {
        return false;
    }
    SummonOrigin* origin = FindSummonOrigin(attacker);
    if (!origin) {
        return false;
    }
    CardDeckState* deck = origin->deck;
    switch (deck->cards[origin->card].attack_from) {
        case kAttackHalfBones: *value = deck->bones / 2; break;
        case kAttackSpilledBlood: *value = deck->sacrifices_this_turn; break;
        case kAttackMirror: *value = BasicAttackBaseDamage(victim); break;
        case kAttackHandCards: *value = deck->hand_count; break;
        case kAttackBell: *value = BellAttackValue(attacker, deck->character); break;
        default: return false;
    }
    return true;
}

void RefreshCardLiveStats(CardDeckState* deck) {
    if (!deck) {
        return;
    }
    for (int i = 0; i < deck->count; ++i) {
        DeckCard& card = deck->cards[i];
        int live = -1;
        switch (card.attack_from) {
            case kAttackHalfBones: live = deck->bones / 2; break;
            case kAttackSpilledBlood: live = deck->sacrifices_this_turn; break;
            case kAttackHandCards: live = deck->hand_count; break;
            case kAttackMirror:
            case kAttackBell: live = -1; break;
            default:
                if (card.ouroboros && card.base_attack >= 0) {
                    const int grow_attack = deck->ouroboros * card.ouroboros_attack;
                    card.attack = card.base_attack + grow_attack;
                    card.attack_max = card.base_attack_max > card.base_attack
                                          ? card.base_attack_max + grow_attack
                                          : card.attack;
                    card.health = card.base_health + deck->ouroboros * card.ouroboros_health;
                }
                continue;
        }
        card.attack = card.attack_max = live;
    }
}

void TransformCard(CardDeckState* deck, int index) {
    DeckCard& card = deck->cards[index];
    GameString text;
    char id[kIdBufSize] = {};
    if (!card.transform_node || !ReadGonValueString(card.transform_node, &text)) {
        return;
    }
    StdStringReadValue(&text, id, sizeof(id));
    if (g_game_string_destroy) {
        g_game_string_destroy(&text);
    }
    if (!id[0]) {
        return;
    }
    char old_id[kIdBufSize];
    lstrcpynA(old_id, card.id, sizeof(old_id));
    card.node = const_cast<void*>(card.transform_node);
    lstrcpynA(card.id, id, sizeof(card.id));
    card.counter = 0;
    LookupCardName(&card);
    LookupCardCost(&card);
    char message[160];
    wsprintfA(message, "card_sigil: %s became %s", old_id, card.id);
    CardLog(message);
}

void SummonSacrificed(void* unit) {
    SummonOrigin* origin = FindSummonOrigin(unit);
    if (!origin) {
        return;
    }
    DeckCard& card = origin->deck->cards[origin->card];
    if (card.toggle_on || card.toggle_off) {
        SigilEconomyUnit* lives = FindSigilEconomyUnit(unit, false);
        if (lives && lives->lives > 0) {
            origin->toggled = !origin->toggled;
            const void* node = origin->toggled ? card.toggle_on : card.toggle_off;
            if (node && DispatchEffectNode(unit, "ForceUseAbility", const_cast<void*>(node))) {
                CardLog(origin->toggled ? "card_sigil: sacrifice toggle on"
                                        : "card_sigil: sacrifice toggle off");
            }
        }
    }
    if (card.transform_after > 0 && card.transform_node) {
        ++card.counter;
        char text[96];
        wsprintfA(text, "card_sigil: %s sacrificed %d of %d times", card.id, card.counter,
                  card.transform_after);
        CardLog(text);
        if (card.counter >= card.transform_after) {
            TransformCard(origin->deck, origin->card);
        }
    }
}

void OuroborosOnUnitDied(void* unit) {
    SummonOrigin* origin = FindSummonOrigin(unit);
    if (!origin) {
        return;
    }
    const DeckCard& card = origin->deck->cards[origin->card];
    if (card.ouroboros) {
        ++origin->deck->ouroboros;
        char text[96];
        wsprintfA(text, "card_sigil: Ouroboros grew to +%d/+%d for the run",
                  origin->deck->ouroboros * card.ouroboros_attack,
                  origin->deck->ouroboros * card.ouroboros_health);
        CardLog(text);
    }
}
