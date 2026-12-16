struct CardCostEntry {
    const void* ability;
    int cost;
};
constexpr int kMaxCardCosts = 64;
CardCostEntry g_card_costs[kMaxCardCosts] = {};
int g_card_cost_next = 0;

const void* g_free_card_ability = nullptr;
const void* g_auto_play_ability = nullptr;
void* g_last_sacrificed_unit = nullptr;
ULONGLONG g_last_sacrificed_tick = 0;

CardDeckState* CardCostDeck(const void* ability, void* caster) {
    if (!ability || !caster || AbilityKeywords(ability)->card_cost == 0) {
        return nullptr;
    }
    CardDeckState* deck = FindCardDeck(caster, false);
    if (!deck || !deck->gon || !deck->battle ||
        deck->battle != ReadBattleKey(caster)) {
        return nullptr;
    }
    return deck;
}

int* CardResource(CardDeckState* deck, const void* ability) {
    return AbilityKeywords(ability)->card_cost == 1 ? &deck->bones : &deck->blood;
}

int RecordedCardCost(const void* ability) {
    for (const CardCostEntry& entry : g_card_costs) {
        if (entry.ability == ability) {
            return entry.cost;
        }
    }
    return 0;
}

void ApplyCardCost(void* ability) {
    void* caster = AbilityCaster(ability);
    if (!CardCostDeck(ability, caster)) {
        return;
    }
    int* mana = reinterpret_cast<int*>(static_cast<char*>(ability) + 0x4C);
    CardCostEntry* slot = nullptr;
    for (CardCostEntry& entry : g_card_costs) {
        if (entry.ability == ability) {
            slot = &entry;
            break;
        }
    }
    if (!slot) {
        slot = &g_card_costs[g_card_cost_next];
        g_card_cost_next = (g_card_cost_next + 1) % kMaxCardCosts;
        slot->ability = ability;
    }
    slot->cost = *mana > 0 ? *mana : 0;
    *mana = 0;
}

bool CardCostBlocked(void* ability, void* caster) {
    if (ability && ability == g_free_card_ability) {
        return false;
    }
    CardDeckState* deck = CardCostDeck(ability, caster);
    return deck && *CardResource(deck, ability) < RecordedCardCost(ability);
}

void PayCardCost(const void* ability, void* caster) {
    if (ability && ability == g_free_card_ability) {
        g_free_card_ability = nullptr;
        CardLog("card_cost: auto-played card, nothing paid");
        return;
    }
    CardDeckState* deck = CardCostDeck(ability, caster);
    const int cost = deck ? RecordedCardCost(ability) : 0;
    if (cost <= 0) {
        return;
    }
    int* resource = CardResource(deck, ability);
    *resource = *resource > cost ? *resource - cost : 0;
    char text[128];
    wsprintfA(text, "card_cost: deck %p paid %d, %d bones %d blood left", deck,
              cost, deck->bones, deck->blood);
    CardLog(text);
}
