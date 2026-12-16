namespace REAT { namespace Readers {
inline void Deck(const void* gon, AbilityKeywordInfo& info) {
    info.card_deck = GonNodeType(GetGonFieldValue(gon, "card_deck")) != 0;
    ReadGonSignedInt(gon, "blood_value", 1, 99, &info.blood_value);
    info.sacrifice_blood = GonHasField(gon, "sacrifice_blood");
}

inline void CardsAndSigils(const void* gon, AbilityKeywordInfo& info) {
    info.card_toss = ReadGonBool(gon, "ability_toss_loaded", false);
    info.card_dupe = GonNodeType(GetGonFieldValue(gon, "ability_dupe_loaded")) != 0;
    info.blood_spawn = GonHasField(gon, "blood_spawn");
    info.starvation_mark = GonHasField(gon, "starvation_mark");
    if (ReadGonFieldString(gon, "give_sigil", info.give_sigil,
                           sizeof(info.give_sigil)) &&
        info.give_sigil[0]) {
        char to[16] = {};
        ReadGonFieldString(gon, FieldName(gon, "give_sigil_mode", "give_sigil_to"), to, sizeof(to));
        info.give_sigil_to = lstrcmpiA(to, "random") == 0 ? 2 : 1;
    } else {
        info.give_sigil[0] = 0;
    }
    {
        char cost[16] = {};
        if (ReadGonFieldString(gon, "card_cost", cost, sizeof(cost))) {
            info.card_cost = lstrcmpiA(cost, "bones") == 0   ? 1
                             : lstrcmpiA(cost, "blood") == 0 ? 2
                                                             : 0;
        }
    }
}

}}
