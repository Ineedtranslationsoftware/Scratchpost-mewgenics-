LevelUpScreenSetupFn g_original_levelup_setup = nullptr;
ModUiBox g_mod_ui_shown[kMaxModUiBoxes] = {};
int g_mod_ui_shown_count = 0;
ULONGLONG g_mod_ui_shown_tick = 0;

constexpr std::size_t kLevelUpRerollsOffset = 0xE4;

struct CardUiRect {
    float x, y, w, h;
    bool Contains(float px, float py) const {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
};

struct CardPickLayout {
    float s, t, hint, step, x, y;
    CardUiRect panel;
    CardUiRect Card(int index, bool selected) const {
        return {x + index * step, y - (selected ? 3 * s : 0), 32 * s, 49 * s};
    }
};

CardPickLayout MakeCardPickLayout(int width, int height, int count, int scale) {
    CardPickLayout L = {};
    int si = height * scale / 100 / 130;
    if (si < 2) si = 2;
    for (;;) {
        L.s = static_cast<float>(si);
        L.t = static_cast<float>(si * 3 / 4);
        if (L.t < 2) L.t = 2;
        L.step = 42 * L.s;
        const float row = (count + 1) * L.step - 10 * L.s;
        L.panel.w = row + 20 * L.s;
        L.panel.h = 87 * L.s + 50 * L.t;
        if (si <= 2 || (L.panel.w <= width * 0.95f && L.panel.h <= height * 0.94f)) break;
        --si;
    }
    L.hint = static_cast<float>(static_cast<int>(L.t * 2 / 3));
    if (L.hint < 2) L.hint = 2;
    L.panel.x = (width - L.panel.w) / 2;
    L.panel.y = (height - L.panel.h) / 2;
    L.x = L.panel.x + 10 * L.s;
    L.y = L.panel.y + 10 * L.s + 16 * L.t;
    return L;
}

struct CardPickState {
    bool open;
    CardDeckState* deck;
    char* screen;
    DeckCard options[3];
    int count;
    int selected;
    bool previous[4];
    int mode;
    int sacrifice;
    int host;
    int grid_selected;
    bool inscribe;
    char inscribe_sigil[kSigilIdSize];
    int bar;
    int bar_follows;
    bool book_built;
};
CardPickState g_card_pick = {};
CardUiRect g_bar_prev = {}, g_bar_next = {};
void StepSigilBar(int delta);
CardUiRect g_card_draw_piles[2] = {};
CardUiRect g_card_hand_buttons[kCardHandPageSize + 3] = {};
int g_card_hand_button_indices[kCardHandPageSize + 3] = {};
float g_card_hand_button_angles[kCardHandPageSize + 3] = {};
CardUiRect g_card_hand_close = {}, g_card_hand_prev = {}, g_card_hand_next = {};
constexpr int kHoardMaxShown = 48;
CardUiRect g_hoard_buttons[kHoardMaxShown] = {};
int g_hoard_button_count = 0;
int g_hoard_first = 0;
int g_hoard_page_size = 1;
CardUiRect g_hoard_prev = {}, g_hoard_next = {}, g_hoard_close = {};
CardUiRect g_stone_slots[2] = {};
CardUiRect g_stone_confirm = {};
int g_card_hand_page_first = 0;
int g_card_hand_button_count = 0;
struct CardDrawFx {
    bool active;
    bool squirrel;
    DWORD started;
    CardUiRect from, to;
    const CardDeckState* owner;
    int hand_index;
};
CardDrawFx g_card_draw_fx = {};

void StartCardDrawAnimation(CardDeckState* deck, bool squirrel) {
    const CardUiRect source = g_card_draw_piles[squirrel ? 0 : 1];
    if (source.w <= 0 || source.h <= 0) {
        return;
    }
    g_card_draw_fx = {true, squirrel, GetTickCount(), source, {}, deck, deck->hand_count - 1};
}

bool CardHandButtonContains(int index, float x, float y) {
    const CardUiRect& r = g_card_hand_buttons[index];
    const float angle = g_card_hand_button_angles[index];
    const float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    const float dx = x - cx, dy = y - cy;
    return r.Contains(cx + dx * std::cos(angle) + dy * std::sin(angle),
                      cy - dx * std::sin(angle) + dy * std::cos(angle));
}

bool CardPickVisible();

bool CardUiUnderMouse() {
    if (CardPickVisible()) {
        return true;
    }
    if (!g_card_menu_open || !g_overlay_dc) {
        return false;
    }
    CardDeckState* deck = CurrentCardDeck();
    HWND window = WindowFromDC(g_overlay_dc);
    POINT mouse = {};
    if (!deck || !window || !GetCursorPos(&mouse) || !ScreenToClient(window, &mouse)) {
        return false;
    }
    float left = 1e9f, top = 1e9f, right = -1e9f, bottom = -1e9f;
    auto add = [&](const CardUiRect& r) {
        if (r.w <= 0 || r.h <= 0) {
            return;
        }
        if (r.x < left) left = r.x;
        if (r.y < top) top = r.y;
        if (r.x + r.w > right) right = r.x + r.w;
        if (r.y + r.h > bottom) bottom = r.y + r.h;
    };
    if (deck->hoard_pending) {
        add(g_hoard_close);
        add(g_hoard_prev);
        add(g_hoard_next);
        for (int i = 0; i < g_hoard_button_count; ++i) {
            add(g_hoard_buttons[i]);
        }
    }
    add(g_card_hand_close);
    add(g_card_hand_prev);
    add(g_card_hand_next);
    for (int i = 0; i < g_card_hand_button_count; ++i) {
        add(g_card_hand_buttons[i]);
    }
    if (right < left) {
        return false;
    }
    const float pad = (bottom - top) * 0.08f + 6.0f;
    const float x = static_cast<float>(mouse.x);
    const float y = static_cast<float>(mouse.y);
    return x >= left - pad && x < right + pad && y >= top - pad && y < bottom + pad;
}

bool ModUiUnderMouse() {
    if (CardUiUnderMouse()) {
        return true;
    }
    if (g_mod_ui_shown_count == 0 || !g_overlay_dc ||
        GetTickCount64() - g_mod_ui_shown_tick > 250) {
        return false;
    }
    HWND window = WindowFromDC(g_overlay_dc);
    POINT mouse = {};
    if (!window || !GetCursorPos(&mouse) || !ScreenToClient(window, &mouse)) {
        return false;
    }
    const float x = static_cast<float>(mouse.x);
    const float y = static_cast<float>(mouse.y);
    for (int i = 0; i < g_mod_ui_shown_count; ++i) {
        const ModUiBox& box = g_mod_ui_shown[i];
        if (x >= box.x0 && x < box.x1 && y >= box.y0 && y < box.y1) {
            return true;
        }
    }
    return false;
}

CardPickLayout CurrentCardPickLayout(int width, int height) {
    return MakeCardPickLayout(width, height, g_card_pick.count + 1, g_setting_ui_scale);
}

const char* CardKeptSigil(const DeckCard& card, int s) {
    const bool printed = s < card.base_sigil_count;
    const unsigned char bit = static_cast<unsigned char>(
        printed ? 1 << s : kGainedSigilBit << (s - card.base_sigil_count));
    return (card.random_mask & bit) ? card.random_origin : CardSigilAt(card, s);
}

bool MergeCardUsable(const DeckCard& card) {
    return card.uses_left > 0 && !card.temporary;
}

bool SigilTransferable(const char* sigil) {
    const void* gon = AbilityDefinitionGon(sigil);
    return !(gon && ReadGonBool(gon, "sigil_no_transfer", false));
}

int MergeTransferCount(const DeckCard& sacrifice, const DeckCard& host) {
    int room = kMaxGainedSigils - host.sigil_count;
    int count = 0;
    for (int s = 0; s < sacrifice.base_sigil_count + sacrifice.sigil_count && room > 0; ++s) {
        const char* sigil = CardKeptSigil(sacrifice, s);
        if (SigilTransferable(sigil) && !CardHasSigil(host, sigil)) {
            ++count;
            --room;
        }
    }
    return count;
}

int MergeCandidates(const CardDeckState* deck, int* out) {
    int n = 0;
    for (int i = 0; deck && i < deck->count && n < kMaxDeckCards; ++i) {
        const DeckCard& card = deck->cards[i];
        if (!MergeCardUsable(card) || card.merged) {
            continue;
        }
        if (g_card_pick.mode == 1) {
            for (int s = 0; s < card.base_sigil_count + card.sigil_count; ++s) {
                if (SigilTransferable(CardKeptSigil(card, s))) {
                    out[n++] = i;
                    break;
                }
            }
        } else if (i != g_card_pick.sacrifice && g_card_pick.sacrifice >= 0 &&
                   g_card_pick.sacrifice < deck->count &&
                   MergeTransferCount(deck->cards[g_card_pick.sacrifice], card) > 0) {
            out[n++] = i;
        }
    }
    return n;
}

void ApplyCardMerge(CardDeckState* deck, int sacrifice_index, int host_index) {
    DeckCard& sacrifice = deck->cards[sacrifice_index];
    DeckCard& host = deck->cards[host_index];
    char text[160];
    for (int s = 0; s < sacrifice.base_sigil_count + sacrifice.sigil_count &&
                    host.sigil_count < kMaxGainedSigils; ++s) {
        const char* sigil = CardKeptSigil(sacrifice, s);
        if (!SigilTransferable(sigil) || CardHasSigil(host, sigil)) {
            continue;
        }
        lstrcpynA(host.sigils[host.sigil_count++], sigil, kSigilIdSize);
        wsprintfA(text, "card_pick: %s gained %s", host.id, sigil);
        CardLog(text);
    }
    host.merged = true;
    sacrifice.uses_left = 0;
    wsprintfA(text, "card_pick: %s was sacrificed on the stones", sacrifice.id);
    CardLog(text);
}

int InscribeHosts(const CardDeckState* deck, const char* sigil, int* out) {
    int n = 0;
    for (int i = 0; deck && i < deck->count && n < kMaxDeckCards; ++i) {
        const DeckCard& card = deck->cards[i];
        if (MergeCardUsable(card) && card.sigil_count < kMaxGainedSigils &&
            !CardHasSigil(card, sigil)) {
            out[n++] = i;
        }
    }
    return n;
}

int PickCandidates(const CardDeckState* deck, int* out) {
    return g_card_pick.mode == 4 ? InscribeHosts(deck, g_card_pick.inscribe_sigil, out)
                                 : MergeCandidates(deck, out);
}

void ApplyInscription(CardDeckState* deck, int host_index, const char* sigil) {
    DeckCard& host = deck->cards[host_index];
    host.random_mask = static_cast<unsigned char>(
        host.random_mask & ~(kGainedSigilBit << host.sigil_count));
    lstrcpynA(host.sigils[host.sigil_count++], sigil, kSigilIdSize);
    char text[160];
    wsprintfA(text, "card_pick: %s was inscribed with %s", host.id, sigil);
    CardLog(text);
}

void OpenCardPick(CardDeckState* deck) {
    const void* list = GetGonFieldValue(deck->gon, "card_deck");
    if (!list || !g_gon_begin || !g_gon_end) {
        return;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || begin >= end || end - begin > kGonValueStride * 256) {
        return;
    }
    std::uintptr_t entries[kMaxDeckCards];
    int n = 0;
    for (std::uintptr_t entry = begin; entry < end && n < kMaxDeckCards;
         entry += kGonValueStride) {
        entries[n++] = entry;
    }
    char* const screen = g_card_pick.screen;
    g_card_pick = {};
    g_card_pick.deck = deck;
    g_card_pick.screen = screen;
    g_card_pick.sacrifice = -1;
    g_card_pick.host = -1;
    while (n > 0 && g_card_pick.count < 3) {
        const int k = CardRandom(n);
        const std::uintptr_t entry = entries[k];
        entries[k] = entries[--n];
        DeckCard& option = g_card_pick.options[g_card_pick.count];
        GameString text;
        if (!ReadGonValueString(reinterpret_cast<const void*>(entry), &text)) {
            continue;
        }
        const bool read = StdStringReadValue(&text, option.id, sizeof(option.id));
        if (g_game_string_destroy) {
            g_game_string_destroy(&text);
        }
        if (!read || !option.id[0]) {
            continue;
        }
        if (deck->has_token && TextEquals(option.id, deck->token.id)) {
            continue;
        }
        option.node = reinterpret_cast<void*>(entry);
        LookupCardName(&option);
        LookupCardCost(&option);
        option.uses_left = option.base_uses > 0
                               ? option.base_uses
                               : CardGonInt(deck->gon, "card_uses", 1, 99, 2);
        ++g_card_pick.count;
    }
    g_card_pick.open = g_card_pick.count > 0;
    g_card_pick.previous[0] = g_card_pick.previous[1] = g_card_pick.previous[2] = true;
    g_card_pick.previous[3] = true;
    CardLog(g_card_pick.open ? "card_pick: level-up card pick opened"
                             : "card_pick: no cards to offer");
}

bool OpenInscribePick(CardDeckState* deck) {
    static char pool[64][kIdBufSize];
    int n = ReadGonStringList(deck->gon, "card_inscribe_pool", pool[0], kIdBufSize, 64);
    char* const screen = g_card_pick.screen;
    g_card_pick = {};
    g_card_pick.deck = deck;
    g_card_pick.screen = screen;
    g_card_pick.sacrifice = -1;
    g_card_pick.host = -1;
    g_card_pick.inscribe = true;
    int hosts[kMaxDeckCards];
    while (n > 0 && g_card_pick.count < 3) {
        const int k = CardRandom(n);
        char sigil[kIdBufSize];
        lstrcpynA(sigil, pool[k], kIdBufSize);
        --n;
        if (k != n) lstrcpynA(pool[k], pool[n], kIdBufSize);
        if (!sigil[0] || !AbilityDefinitionGon(sigil) || InscribeHosts(deck, sigil, hosts) <= 0) {
            continue;
        }
        DeckCard& option = g_card_pick.options[g_card_pick.count];
        lstrcpynA(option.id, sigil, sizeof(option.id));
        LookupCardName(&option);
        lstrcpynA(option.base_sigils[0], sigil, kSigilIdSize);
        option.base_sigil_count = 1;
        ++g_card_pick.count;
    }
    g_card_pick.open = g_card_pick.count > 0;
    g_card_pick.previous[0] = g_card_pick.previous[1] = g_card_pick.previous[2] = true;
    g_card_pick.previous[3] = true;
    CardLog(g_card_pick.open ? "card_pick: level-up inscription opened"
                             : "card_pick: nothing to inscribe");
    return g_card_pick.open;
}

bool StandCdLevelUp(void* screen, char flag);
void LevelUpLookApply(void* screen);

int g_passive_levelups_state = -1;
int g_passive_levelups_from = 11, g_passive_levelups_every = 4, g_passive_levelups_like = 7;

int PassiveLevelupStandIn(int level) {
    if (g_passive_levelups_state < 0) {
        g_passive_levelups_state = 0;
        for (int i = 0; i < g_gimmick_rule_count; ++i) {
            if (TextEquals(g_gimmick_rules[i].type, "passive_levelups")) {
                const char* args = g_gimmick_rules[i].args;
                g_passive_levelups_from = RuleArgInt(args, "from", 11);
                g_passive_levelups_every = RuleArgInt(args, "every", 4);
                g_passive_levelups_like = RuleArgInt(args, "like", 7);
                if (g_passive_levelups_every < 1) g_passive_levelups_every = 1;
                g_passive_levelups_state = 1;
                Log(kOwner, "passive_levelups: every cat gets passive level-ups past the game's own");
            }
        }
    }
    if (!g_setting_extra_passive_levelups || g_passive_levelups_state != 1 || level < g_passive_levelups_from ||
        (level - g_passive_levelups_from) % g_passive_levelups_every != 0) {
        return 0;
    }
    return g_passive_levelups_like;
}

void __fastcall Hook_LevelUpScreenSetup(void* screen, char flag) {
    LevelUpScreenSetupFn original = g_original_levelup_setup;
    char* level_cat = nullptr;
    int real_level = 0;
    if (screen && IsReadableAddress(static_cast<const char*>(screen) + 0xA0, sizeof(void*))) {
        level_cat = *reinterpret_cast<char* const*>(static_cast<const char*>(screen) + 0xA0);
        if (level_cat && IsWritableAddress(level_cat + 0xC30, sizeof(int))) {
            real_level = *reinterpret_cast<int*>(level_cat + 0xC30);
            const int like = PassiveLevelupStandIn(real_level);
            if (like > 0) {
                *reinterpret_cast<int*>(level_cat + 0xC30) = like;
                char text[96];
                wsprintfA(text, "passive_levelups: level %d gets level %d's choices", real_level, like);
                Log(kOwner, text);
            } else {
                level_cat = nullptr;
            }
        } else {
            level_cat = nullptr;
        }
    }
    if (original) {
        original(screen, flag);
    }
    if (level_cat) {
        *reinterpret_cast<int*>(level_cat + 0xC30) = real_level;
    }
    LevelUpLookApply(screen);
    if (StandCdLevelUp(screen, flag)) {
        return;
    }
    if (g_card_pick.open || !screen ||
        !IsReadableAddress(static_cast<const char*>(screen) + 0xA0, sizeof(void*))) {
        return;
    }
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(screen) + 0xA0);
    if (!cat || !IsReadableAddress(cat + kCatDataCatIdOffset, sizeof(long long))) {
        return;
    }
    const long long cat_id = *reinterpret_cast<const long long*>(cat + kCatDataCatIdOffset);
    for (CardDeckState& deck : g_card_decks) {
        if (deck.character && deck.gon && deck.pick_pending && deck.cat_id == cat_id &&
            cat_id != 0) {
            deck.pick_pending = false;
            g_card_pick.screen = static_cast<char*>(screen);
            const int chance = CardGonInt(deck.gon, "card_inscribe_chance", 0, 100, 0);
            if (chance > 0 && CardRandom(100) < chance && OpenInscribePick(&deck)) {
                return;
            }
            const int max_level = CardGonInt(deck.gon, "card_pick_max_level", 0, 999, 0);
            const int level = IsReadableAddress(cat + 0xC30, sizeof(int))
                                  ? *reinterpret_cast<const int*>(cat + 0xC30) : 0;
            if (max_level > 0 && level > max_level) {
                g_card_pick.screen = nullptr;
                char text[96];
                wsprintfA(text, "card_pick: level %d is past card_pick_max_level %d, no card", level,
                          max_level);
                CardLog(text);
                return;
            }
            OpenCardPick(&deck);
            return;
        }
    }
}

int CardPickRerolls() {
    char* screen = g_card_pick.screen;
    if (!screen || !IsReadableAddress(screen + kLevelUpRerollsOffset, sizeof(int))) {
        return 0;
    }
    const int left = *reinterpret_cast<int*>(screen + kLevelUpRerollsOffset);
    return left > 0 ? left : 0;
}

void NoteCardPickReroll();

void RerollCardPick() {
    const int left = CardPickRerolls();
    if (left <= 0 || !g_card_pick.deck) {
        CardLog("card_pick: no rerolls left");
        return;
    }
    *reinterpret_cast<int*>(g_card_pick.screen + kLevelUpRerollsOffset) = left - 1;
    NoteCardPickReroll();
    bool previous[4];
    for (int k = 0; k < 4; ++k) previous[k] = g_card_pick.previous[k];
    if (!g_card_pick.inscribe || !OpenInscribePick(g_card_pick.deck)) {
        OpenCardPick(g_card_pick.deck);
    }
    for (int k = 0; k < 4; ++k) g_card_pick.previous[k] = previous[k];
    g_card_pick.selected = g_card_pick.count;
    char text[96];
    wsprintfA(text, "card_pick: rerolled, %d rerolls left", left - 1);
    CardLog(text);
}

void SpawnPickFx(int option);

void TakePickedCard() {
    if (g_card_pick.mode == 4) {
        CardDeckState* deck = g_card_pick.deck;
        int list[kMaxDeckCards];
        const int n = deck ? InscribeHosts(deck, g_card_pick.inscribe_sigil, list) : 0;
        if (n <= 0) {
            return;
        }
        ApplyInscription(deck, list[g_card_pick.grid_selected < n ? g_card_pick.grid_selected : n - 1],
                         g_card_pick.inscribe_sigil);
        g_card_pick.open = false;
        g_card_pick.mode = 0;
        QueueCardSound("REATCardPick", kCardSoundPick);
        SaveCardDeck(deck);
        return;
    }
    if (g_card_pick.mode == 3) {
        CardDeckState* deck = g_card_pick.deck;
        if (!deck || g_card_pick.sacrifice < 0 || g_card_pick.host < 0) {
            return;
        }
        ApplyCardMerge(deck, g_card_pick.sacrifice, g_card_pick.host);
        g_card_pick.open = false;
        g_card_pick.mode = 0;
        QueueCardSound("REATCardMerge", kCardSoundPick);
        SaveCardDeck(deck);
        return;
    }
    if (g_card_pick.mode != 0) {
        CardDeckState* deck = g_card_pick.deck;
        int list[kMaxDeckCards];
        const int n = MergeCandidates(deck, list);
        if (!deck || n <= 0) {
            return;
        }
        const int picked = list[g_card_pick.grid_selected < n ? g_card_pick.grid_selected : n - 1];
        if (g_card_pick.mode == 1) {
            g_card_pick.sacrifice = picked;
            g_card_pick.mode = 2;
            g_card_pick.grid_selected = 0;
            if (MergeCandidates(deck, list) <= 0) {
                g_card_pick.mode = 1;
                CardLog("card_pick: no card can take that card's sigils");
            }
            return;
        }
        if (g_card_pick.mode == 2) {
            g_card_pick.host = picked;
            g_card_pick.mode = 3;
            return;
        }
        ApplyCardMerge(deck, g_card_pick.sacrifice, g_card_pick.host);
        g_card_pick.open = false;
        g_card_pick.mode = 0;
        SaveCardDeck(deck);
        return;
    }
    if (g_card_pick.selected == g_card_pick.count + 1) {
        int list[kMaxDeckCards];
        g_card_pick.mode = 1;
        g_card_pick.grid_selected = 0;
        if (MergeCandidates(g_card_pick.deck, list) <= 0) {
            g_card_pick.mode = 0;
            CardLog("card_pick: no card with sigils to sacrifice");
        }
        return;
    }
    if (g_card_pick.selected == g_card_pick.count) {
        RerollCardPick();
        return;
    }
    if (g_card_pick.inscribe) {
        const int i = g_card_pick.selected;
        if (i < 0 || i >= g_card_pick.count) {
            return;
        }
        lstrcpynA(g_card_pick.inscribe_sigil, g_card_pick.options[i].base_sigils[0], kSigilIdSize);
        int list[kMaxDeckCards];
        if (InscribeHosts(g_card_pick.deck, g_card_pick.inscribe_sigil, list) <= 0) {
            CardLog("card_pick: no card can take that sigil");
            return;
        }
        g_card_pick.mode = 4;
        g_card_pick.grid_selected = 0;
        return;
    }
    CardDeckState* deck = g_card_pick.deck;
    const int i = g_card_pick.selected;
    g_card_pick.open = false;
    if (!deck || i < 0 || i >= g_card_pick.count || deck->count >= kMaxDeckCards) {
        CardLog("card_pick: could not add the card");
        return;
    }
    SpawnPickFx(i);
    deck->cards[deck->count] = g_card_pick.options[i];
    deck->cards[deck->count].sigil_count = 0;
    ++deck->count;
    SaveCardDeck(deck);
    char text[128];
    wsprintfA(text, "card_pick: took %s, deck is now %d cards",
              g_card_pick.options[i].id, deck->count);
    CardLog(text);
}

WNDPROC g_card_pick_previous_proc = nullptr;
HWND g_card_pick_window = nullptr;

void CardPickBack() {
    if (g_card_pick.mode == 4) {
        g_card_pick.mode = 0;
    } else if (g_card_pick.mode == 3) {
        g_card_pick.mode = 2;
    } else if (g_card_pick.mode == 2) {
        g_card_pick.mode = 1;
        g_card_pick.grid_selected = 0;
    } else if (g_card_pick.mode == 1) {
        g_card_pick.mode = 0;
    }
}

void HandleCardPickPointer(int x, int y, int width, int height, bool activate) {
    if (!CardPickVisible()) return;
    if (g_card_pick.mode != 0) {
        const float fx = static_cast<float>(x), fy = static_cast<float>(y);
        if (g_card_pick.mode == 4 && g_stone_slots[0].Contains(fx, fy)) {
            if (activate) CardPickBack();
            return;
        }
        if (g_stone_slots[0].Contains(fx, fy) && g_card_pick.mode >= 2 && g_card_pick.mode <= 3) {
            if (activate) { g_card_pick.mode = 1; g_card_pick.grid_selected = 0; }
            return;
        }
        if (g_stone_slots[1].Contains(fx, fy) && g_card_pick.mode == 3) {
            if (activate) g_card_pick.mode = 2;
            return;
        }
        if (g_card_pick.mode == 3) {
            if (g_stone_confirm.Contains(fx, fy) && activate) TakePickedCard();
            return;
        }
        if (g_hoard_close.Contains(fx, fy)) {
            if (activate) CardPickBack();
            return;
        }
        const bool prev = g_hoard_prev.Contains(fx, fy);
        if (prev || g_hoard_next.Contains(fx, fy)) {
            if (activate) {
                int list[kMaxDeckCards];
                const int n = PickCandidates(g_card_pick.deck, list);
                const int target = g_hoard_first + (prev ? -g_hoard_page_size : g_hoard_page_size);
                g_card_pick.grid_selected = target < 0 ? 0 : target >= n ? g_hoard_first : target;
            }
            return;
        }
        for (int i = 0; i < g_hoard_button_count; ++i) {
            if (g_hoard_buttons[i].Contains(fx, fy)) {
                g_card_pick.grid_selected = g_hoard_first + i;
                if (activate) TakePickedCard();
                return;
            }
        }
        return;
    }
    const bool bar_prev = g_bar_prev.Contains(static_cast<float>(x), static_cast<float>(y));
    if (bar_prev || g_bar_next.Contains(static_cast<float>(x), static_cast<float>(y))) {
        if (activate) StepSigilBar(bar_prev ? -1 : 1);
        return;
    }
    const CardPickLayout L = CurrentCardPickLayout(width, height);
    int hit = -1;
    for (int i = 0; i < g_card_pick.count + 2; ++i) {
        CardUiRect rect = L.Card(i, false);
        rect.y -= 3 * L.s;
        rect.h += 3 * L.s;
        if (rect.Contains(static_cast<float>(x), static_cast<float>(y))) hit = i;
    }
    if (hit < 0) return;
    g_card_pick.selected = hit;
    if (activate) TakePickedCard();
}

void MoveCardPickSelection(int delta) {
    if (g_card_pick.mode == 3) {
        return;
    }
    if (g_card_pick.mode != 0) {
        int list[kMaxDeckCards];
        const int n = PickCandidates(g_card_pick.deck, list);
        if (n > 0) {
            g_card_pick.grid_selected = (g_card_pick.grid_selected + delta % n + n) % n;
        }
        return;
    }
    const int count = g_card_pick.count + 2;
    int& selected = g_card_pick.selected;
    selected = (selected + delta % count + count) % count;
}

bool ActivateCardHandSelection(CardDeckState* deck, int selected);

LRESULT CALLBACK CardPickWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (!g_card_pick.open && g_setting_card_menu && CombatScreenUp()) {
        const int x = static_cast<short>(LOWORD(l)), y = static_cast<short>(HIWORD(l));
        CardDeckState* hand_deck = CurrentCardDeck();
        if (hand_deck && (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_MOUSEMOVE)) {
            if (g_card_menu_open && hand_deck->hoard_pending) {
                const float fx = static_cast<float>(x), fy = static_cast<float>(y);
                if (g_hoard_close.Contains(fx, fy)) {
                    if (message == WM_LBUTTONUP) g_card_menu_open = false;
                    return 0;
                }
                const bool prev = g_hoard_prev.Contains(fx, fy);
                if (prev || g_hoard_next.Contains(fx, fy)) {
                    if (message == WM_LBUTTONUP) {
                        const int count = CardMenuCardCount(hand_deck);
                        const int target = g_hoard_first + (prev ? -g_hoard_page_size : g_hoard_page_size);
                        g_card_hoard_selected = target < 0 ? 0 : target >= count ? g_hoard_first : target;
                    }
                    return 0;
                }
                for (int i = 0; i < g_hoard_button_count; ++i) {
                    if (g_hoard_buttons[i].Contains(fx, fy)) {
                        g_card_hoard_selected = g_hoard_first + i;
                        if (message == WM_LBUTTONDOWN) g_hoard_mouse_armed = true;
                        if (message == WM_LBUTTONUP && g_hoard_mouse_armed) {
                            g_hoard_mouse_armed = false;
                            TakeHoardCard(hand_deck, g_card_hoard_selected);
                        }
                        return 0;
                    }
                }
            }
            if (g_card_menu_open) {
                if (g_card_hand_close.Contains(static_cast<float>(x), static_cast<float>(y))) {
                    if (message == WM_LBUTTONUP) { g_card_menu_open = false; g_card_draw_fx.active = false; }
                    return 0;
                }
                const int specials = (hand_deck->has_token ? 2 : 1) + (hand_deck->has_sacrifice ? 1 : 0);
                const bool prev = g_card_hand_prev.Contains(static_cast<float>(x), static_cast<float>(y));
                const bool next = g_card_hand_next.Contains(static_cast<float>(x), static_cast<float>(y));
                if (prev || next) {
                    if (message == WM_LBUTTONUP && hand_deck->hand_count > 0) {
                        const int page = g_card_hand_page_first / kCardHandPageSize;
                        const int last_page = (hand_deck->hand_count - 1) / kCardHandPageSize;
                        const int target = prev ? (page > 0 ? page - 1 : 0) : (page < last_page ? page + 1 : last_page);
                        g_card_menu_selected = specials + target * kCardHandPageSize;
                    }
                    return 0;
                }
                for (int i = g_card_hand_button_count - 1; i >= 0; --i) {
                    if (CardHandButtonContains(i, static_cast<float>(x), static_cast<float>(y))) {
                        g_card_menu_selected = g_card_hand_button_indices[i];
                        if (message == WM_LBUTTONUP) ActivateCardHandSelection(hand_deck, g_card_menu_selected);
                        return 0;
                    }
                }
            }
        }
    }
    if (CardPickVisible()) {
        if (message == WM_MOUSEMOVE || message == WM_LBUTTONUP) {
            RECT client = {};
            if (GetClientRect(window, &client)) {
                HandleCardPickPointer(static_cast<short>(LOWORD(l)), static_cast<short>(HIWORD(l)),
                                      client.right, client.bottom, message == WM_LBUTTONUP);
            }
            return 0;
        }
        switch (message) {
            case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
            case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
            case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MOUSEWHEEL:
            case WM_KEYDOWN: case WM_KEYUP: case WM_CHAR:
            case WM_SYSKEYDOWN: case WM_SYSKEYUP:
                return 0;
            default:
                break;
        }
    }
    return CallWindowProcW(g_card_pick_previous_proc, window, message, w, l);
}

bool CardPickVisible() {
    return g_card_pick.open && g_setting_card_menu;
}

void PollCardPick(HDC dc) {
    if (!CardPickVisible() && !CardMenuVisible()) {
        return;
    }
    HWND window = WindowFromDC(dc);
    if (window && !g_card_pick_window) {
        g_card_pick_previous_proc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
            window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&CardPickWndProc)));
        if (g_card_pick_previous_proc) {
            g_card_pick_window = window;
            CardLog("card_pick: game input blocked while picking");
        }
    }
    if (!CardPickVisible()) return;
    const bool focus = window && GetForegroundWindow() == window;
    const int keys[4] = {g_key_card_left, g_key_card_right, g_key_card_pick, g_key_card_close};
    bool pressed[4] = {};
    for (int k = 0; k < 4; ++k) {
        const bool down = focus && keys[k] && (GetAsyncKeyState(keys[k]) & 0x8000) != 0;
        pressed[k] = down && !g_card_pick.previous[k];
        g_card_pick.previous[k] = down;
    }
    if (pressed[0]) {
        MoveCardPickSelection(-1);
    }
    if (pressed[1]) {
        MoveCardPickSelection(1);
    }
    if (pressed[2]) {
        TakePickedCard();
    }
    if (pressed[3]) {
        CardPickBack();
    }
}
