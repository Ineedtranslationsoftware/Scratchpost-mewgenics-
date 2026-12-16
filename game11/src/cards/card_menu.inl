void DrawBoneToken(int h, int x, int y, int u, float r, float g, float b) {
    static const char* kRows[4] = {"##.....##", "#########", "#########",
                                   "##.....##"};
    const int s = (u + 1) / 2;
    for (int pass = 0; pass < 2; ++pass) {
        const int dx = pass == 0 ? s : 0;
        for (int row = 0; row < 4; ++row) {
            for (int col = 0; col < 9; ++col) {
                if (kRows[row][col] == '#') {
                    if (pass == 0) {
                        OverlayRect(h, x + col * u + dx, y + row * u + dx, u, u,
                                    0.02f, 0.05f, 0.03f);
                    } else {
                        OverlayRect(h, x + col * u, y + row * u, u, u, r, g, b);
                    }
                }
            }
        }
    }
}

void DrawBoneRow(int h, int x, int y, int u, int bones) {
    const float r = 0.92f, g = 0.88f, b = 0.76f;
    const int shown = bones < 10 ? bones : 10;
    for (int i = 0; i < shown; ++i) {
        DrawBoneToken(h, x + i * 11 * u, y + u, u, r, g, b);
    }
    char text[16];
    wsprintfA(text, "%d", bones);
    PanelText(h, x + shown * 11 * u + (shown ? u * 2 : 0), y, u, text, r, g, b);
}

bool g_card_key_previous[5] = {};

void SpawnPlayFx(const CardDeckState* deck, const DeckCard& card, bool sacrifice, int selection);

bool ActivateCardHandSelection(CardDeckState* deck, int selected) {
    const int draws = deck->has_token ? 2 : 1;
    const int sacrifice = deck->has_sacrifice ? 1 : 0;
    if (deck->hoard_pending) {
        return false;
    }
    if (selected < draws) {
        const bool squirrel = deck->has_token && selected == 0;
        const int before = deck->hand_count;
        if (!DrawOneCard(deck, squirrel)) return false;
        if (deck->hand_count > before) {
            StartCardDrawAnimation(deck, squirrel);
            QueueCardSound("REATCardDraw", kCardSoundBattle);
        } else {
            QueueCardSound("REATCardOpen", kCardSoundBattle);
        }
        g_card_menu_selected = draws + sacrifice + deck->hand_count - 1;
        return true;
    }
    g_card_draw_fx.active = false;
    const bool sacrifice_card = sacrifice && selected == draws;
    const int hand_index = selected - draws - sacrifice;
    const DeckCard* played = sacrifice_card ? &deck->sacrifice : nullptr;
    if (!played && hand_index >= 0 && hand_index < deck->hand_count) {
        const int index = deck->hand[hand_index];
        played = index == kLoadedToken ? &deck->token
               : (index >= 0 && index < deck->count ? &deck->cards[index] : nullptr);
    }
    const DeckCard shown = played ? *played : DeckCard{};
    bool loaded = sacrifice_card ? LoadSacrifice(deck) : LoadCard(deck, hand_index);
    if (loaded) {
        g_card_menu_open = false;
        if (played) SpawnPlayFx(deck, shown, sacrifice_card, selected);
    }
    return loaded;
}

void PollCardMenu(HDC dc) {
    if (CardPickVisible()) { g_card_menu_open = false; return; }
    const int keys[5] = {g_key_card_menu, g_key_card_left, g_key_card_right,
                         g_key_card_pick, g_key_card_close};
    HWND window = WindowFromDC(dc);
    const bool focus = window && GetForegroundWindow() == window;
    bool pressed[5] = {};
    for (int i = 0; i < 5; ++i) {
        const bool down =
            focus && keys[i] && (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
        pressed[i] = down && !g_card_key_previous[i];
        g_card_key_previous[i] = down;
    }
    CardDeckState* deck = CurrentCardDeck();
    if (!deck) {
        g_card_menu_open = false;
        return;
    }
    if (!g_card_menu_open) {
        return;
    }
    if (pressed[4]) {
        g_card_menu_open = false;
        return;
    }
    if (deck->hoard_pending) {
        const int count = CardMenuCardCount(deck);
        if (count <= 0) {
            deck->hoard_pending = false;
            deck->hoard_extra = 0;
            return;
        }
        if (g_card_hoard_selected >= count) g_card_hoard_selected = count - 1;
        if (pressed[1]) g_card_hoard_selected = (g_card_hoard_selected + count - 1) % count;
        if (pressed[2]) g_card_hoard_selected = (g_card_hoard_selected + 1) % count;
        if (pressed[3]) TakeHoardCard(deck, g_card_hoard_selected);
        return;
    }
    const int sacrifice_slots = deck->has_sacrifice ? 1 : 0;
    const int draw_slots = deck->has_token ? 2 : 1;
    const int special_slots = sacrifice_slots + draw_slots;
    const int n = special_slots + deck->hand_count;
    if (n <= 0) {
        return;
    }
    if (g_card_menu_selected >= n) {
        g_card_menu_selected = n - 1;
    }
    if (pressed[1]) {
        g_card_menu_selected = (g_card_menu_selected + n - 1) % n;
    }
    if (pressed[2]) {
        g_card_menu_selected = (g_card_menu_selected + 1) % n;
    }
    if (!pressed[3]) {
        return;
    }
    ActivateCardHandSelection(deck, g_card_menu_selected);
}

void DrawBloodDrop(int h, int x, int y, int u) {
    static const char* kRows[6] = {"..#..", ".###.", ".###.", "#####", "#####",
                                   ".###."};
    const int s = (u + 1) / 2;
    for (int pass = 0; pass < 2; ++pass) {
        for (int row = 0; row < 6; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (kRows[row][col] != '#') {
                    continue;
                }
                if (pass == 0) {
                    OverlayRect(h, x + col * u + s, y + row * u + s, u, u, 0.05f,
                                0.02f, 0.02f);
                } else {
                    OverlayRect(h, x + col * u, y + row * u, u, u, 0.80f, 0.08f,
                                0.10f);
                }
            }
        }
    }
}

void DrawBloodRow(int h, int x, int y, int u, int blood) {
    const int shown = blood < 10 ? blood : 10;
    for (int i = 0; i < shown; ++i) {
        DrawBloodDrop(h, x + i * 7 * u, y, u);
    }
    char text[16];
    wsprintfA(text, "%d", blood);
    PanelText(h, x + shown * 7 * u + (shown ? u * 2 : 0), y, u, text, 0.90f, 0.25f,
              0.25f);
}

const char* SigilDisplayName(const char* sigil) {
    static DeckCard cache[32] = {};
    static int cached = 0;
    for (int i = 0; i < cached; ++i) {
        if (TextEquals(cache[i].id, sigil)) {
            return cache[i].name;
        }
    }
    DeckCard& entry = cache[cached < 32 ? cached++ : 31];
    lstrcpynA(entry.id, sigil, sizeof(entry.id));
    LookupCardName(&entry);
    return entry.name;
}

void DrawCardCost(int h, int x, int y, int u, const DeckCard& card) {
    char text[16];
    if (card.cost_kind == 1) {
        DrawBoneToken(h, x, y + u, u, 0.92f, 0.88f, 0.76f);
        wsprintfA(text, "%d", card.cost);
        PanelText(h, x + 11 * u, y, u, text, 0.92f, 0.88f, 0.76f);
    } else if (card.cost_kind == 2) {
        DrawBloodDrop(h, x, y, u);
        wsprintfA(text, "%d", card.cost);
        PanelText(h, x + 7 * u, y, u, text, 0.90f, 0.25f, 0.25f);
    } else if (card.cost > 0) {
        wsprintfA(text, "%d MANA", card.cost);
        PanelText(h, x, y, u, text, 0.45f, 0.65f, 1.00f);
    }
}

bool BloodDropsVisible() {
    if (!g_setting_card_menu || !CombatScreenUp() || !g_panel_turn_unit) {
        return false;
    }
    void* battle = ReadBattleKey(g_panel_turn_unit);
    if (!battle) {
        return false;
    }
    bool owner = false;
    for (const CardDeckState& deck : g_card_decks) {
        owner = owner || (deck.character && deck.battle == battle);
    }
    if (!owner) {
        return false;
    }
    for (const BloodUnit& entry : g_blood_units) {
        if (entry.unit && entry.battle == battle) {
            return true;
        }
    }
    return false;
}

bool CardNamePrefix(const char* text, const char* prefix) {
    while (*prefix) {
        char a = *text++, b = *prefix++;
        if (a >= 'a' && a <= 'z') a -= 'a' - 'A';
        if (b >= 'a' && b <= 'z') b -= 'a' - 'A';
        if (a != b) return false;
    }
    return true;
}

void CompactCardName(char* name) {
    const char* start = name;
    if (CardNamePrefix(start, "Summon")) start += 6;
    while (*start == ' ' || *start == ':') ++start;
    if (*start && start != name) {
        int i = 0;
        do { name[i] = start[i]; } while (start[i++]);
    }
}

void BuildCardAcronym(const char* name, char* out, int cap) {
    int count = 0;
    for (int i = 0; name[i] && count < cap-1; ++i) {
        const char c = name[i], prev = i ? name[i-1] : 0;
        const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool prev_letter = (prev >= 'a' && prev <= 'z') || (prev >= 'A' && prev <= 'Z');
        const bool camel = c >= 'A' && c <= 'Z' && prev >= 'a' && prev <= 'z';
        if (letter && (!prev_letter || camel)) out[count++] = c >= 'a' && c <= 'z' ? c-'a'+'A' : c;
        else if (c >= '0' && c <= '9') out[count++] = c;
    }
    out[count] = 0;
}

const char* CardCaption(const DeckCard& card, char* buffer, int cap) {
    if (card.caption[0]) return card.caption;
    BuildCardAcronym(card.name,buffer,cap); return buffer;
}

void CardDisplayName(const char* id, char* out, int cap) {
    const char* s = id;
    if (CardNamePrefix(s, "REAT")) s += 4;
    if (CardNamePrefix(s, "Necro")) s += 5;
    if (CardNamePrefix(s, "Summon")) s += 6;
    int n = 0;
    while (s[n] && n < cap - 1 && n < 20) {
        out[n] = s[n];
        ++n;
    }
    out[n] = 0;
}

void DrawCardMenuLegacy(int width, int height) {
    (void)width;
    CardDeckState* deck = CurrentCardDeck();
    if (!deck) {
        return;
    }
    static const CardDeckState* shown_deck = nullptr;
    static int shown_bones = -1;
    if (deck != shown_deck || deck->bones != shown_bones) {
        shown_deck = deck;
        shown_bones = deck->bones;
        char note[96];
        wsprintfA(note, "card_deck: screen shows deck %p with %d bones", deck,
                  deck->bones);
        CardLog(note);
    }
    const float wr = 0.92f, wg = 0.88f, wb = 0.76f;
    const float sr = 1.00f, sg = 0.80f, sb = 0.25f;
    const float dr = 0.60f, dg = 0.55f, db = 0.46f;
    const int u = height * g_setting_ui_scale / 23000 > 1
                      ? height * g_setting_ui_scale / 23000
                      : 1;
    const int x0 = height * 36 / 100;
    int y = height * 2 / 100;
    const int line = 10 * u;
    int in_deck = 0;
    for (int i = 0; i < deck->count; ++i) {
        if (deck->cards[i].uses_left > 0) {
            ++in_deck;
        }
    }
    char name[kIdBufSize];
    char text[96];
    if (!g_card_menu_open) {
        wsprintfA(text, "HAND %d  DECK %d", deck->hand_count, in_deck);
        PanelText(height, x0, y, u, text, dr, dg, db);
        y += line;
        DrawBoneRow(height, x0, y, u, deck->bones);
        y += line;
        DrawBloodRow(height, x0, y, u, deck->blood);
    } else {
        wsprintfA(text, "HAND   DECK %d", in_deck);
        PanelText(height, x0, y, u, text, wr, wg, wb);
        y += line;
        DrawBoneRow(height, x0, y, u, deck->bones);
        y += line;
        DrawBloodRow(height, x0, y, u, deck->blood);
        y += line + u * 3;
        const int first = deck->has_token ? 2 : 1;
        const int special_slots = first + (deck->has_sacrifice ? 1 : 0);
        for (int i = 0; i < first; ++i, y += line) {
            const bool selected = g_card_menu_selected == i;
            const bool used = deck->drawn_this_turn;
            wsprintfA(text, "%sDRAW %s%s", selected ? ">" : " ",
                      deck->has_token && i == 0 ? "SQUIRREL" : "DECK", used ? " USED" : "");
            PanelText(height, x0, y, u, text, selected ? sr : wr, selected ? sg : wg, selected ? sb : wb);
        }
        if (deck->has_sacrifice) {
            const bool selected = g_card_menu_selected == first;
            const bool used = deck->sacrificed_this_turn;
            wsprintfA(text, "%s%s%s", selected ? ">" : " ", deck->sacrifice.name,
                      used ? "  USED" : "");
            PanelText(height, x0, y, u, text, used ? dr : (selected ? sr : 0.90f),
                      used ? dg : (selected ? sg : 0.30f),
                      used ? db : (selected ? sb : 0.30f));
            y += line;
        }
        const int selected_hand = g_card_menu_selected - special_slots;
        const int page = selected_hand >= 0 ? (selected_hand / kCardHandPageSize) * kCardHandPageSize : 0;
        for (int i = page; i < deck->hand_count && i < page + kCardHandPageSize; ++i, y += line) {
            const DeckCard& card = deck->hand[i] == kLoadedToken ? deck->token : deck->cards[deck->hand[i]];
            lstrcpynA(name, CardCaption(card,text,sizeof(text)), sizeof(name));
            const bool selected = i + special_slots == g_card_menu_selected;
            wsprintfA(text, "%s%s", selected ? ">" : " ", name);
            PanelText(height, x0, y, u, text, selected ? sr : wr,
                      selected ? sg : wg, selected ? sb : wb);
            DrawCardCost(height, x0 + 6 * u * 22, y, u, card);
            if (deck->hand[i] != kLoadedToken) {
                wsprintfA(text, "X%d", card.uses_left);
                PanelText(height, x0 + 6 * u * 30, y, u, text, dr, dg, db);
            }
        }
        if (deck->hand_count == 0) {
            PanelText(height, x0, y, u, " NO CARDS", dr, dg, db);
            y += line;
        }
        y += u * 3;
        if (deck->played_this_turn >= deck->per_turn &&
            (!deck->has_sacrifice || deck->sacrificed_this_turn) &&
            deck->drawn_this_turn) {
            PanelText(height, x0, y, u, "NO MORE CARDS THIS TURN", dr, dg, db);
        } else {
            wsprintfA(text, "%s %s: MOVE  %s: PICK", g_key_card_left_name,
                      g_key_card_right_name, g_key_card_pick_name);
            PanelText(height, x0, y, u, text, dr, dg, db);
        }
        const int picked = g_card_menu_selected - special_slots;
        if (picked >= 0 && picked < deck->hand_count) {
            const DeckCard& card = deck->hand[picked] == kLoadedToken ? deck->token : deck->cards[deck->hand[picked]];
            for (int s = 0; s < card.sigil_count; ++s) {
                y += line;
                wsprintfA(text, " +%s", SigilDisplayName(card.sigils[s]));
                PanelText(height, x0, y, u, text, 0.70f, 0.55f, 0.95f);
            }
        }
    }
    const DeckCard* slot = deck->loaded == kLoadedSacrifice ? &deck->sacrifice
                           : deck->loaded == kLoadedToken ? &deck->token
                           : deck->loaded >= 0 && deck->loaded < deck->count
                               ? &deck->cards[deck->loaded] : nullptr;
    if (slot) {
        char caption[16]; wsprintfA(text, "SLOT: %s", CardCaption(*slot,caption,sizeof(caption)));
        PanelText(height, x0, y + line, u, text, wr, wg, wb);
        DrawCardCost(height, x0 + 6 * u * (lstrlenA(text) + 2), y + line, u, *slot);
    }
}

void DrawCardPickLegacy(int width, int height) {
    const int u = (height * g_setting_ui_scale / 23000 > 1
                       ? height * g_setting_ui_scale / 23000
                       : 1) + 1;
    const int column = 6 * u * 22;
    const int box_w = column * g_card_pick.count + 8 * u;
    const int box_h = 10 * u * 7;
    const int x0 = (width - box_w) / 2;
    const int y0 = height * 30 / 100;
    OverlayRect(height, x0 - 2 * u, y0 - 2 * u, box_w + 4 * u, box_h + 4 * u, 0.55f,
                0.50f, 0.42f);
    OverlayRect(height, x0, y0, box_w, box_h, 0.06f, 0.05f, 0.05f);
    PanelText(height, x0 + 4 * u, y0 + 3 * u, u, "CHOOSE A CARD", 0.92f, 0.88f, 0.76f);
    char text[64];
    for (int i = 0; i < g_card_pick.count; ++i) {
        const DeckCard& card = g_card_pick.options[i];
        const bool selected = i == g_card_pick.selected;
        const int x = x0 + 4 * u + i * column;
        const int y = y0 + 10 * u * 2;
        char caption[16]; wsprintfA(text, "%s%s", selected ? ">" : " ", CardCaption(card,caption,sizeof(caption)));
        PanelText(height, x, y, u, text, selected ? 1.00f : 0.92f,
                  selected ? 0.80f : 0.88f, selected ? 0.25f : 0.76f);
        DrawCardCost(height, x + 6 * u, y + 10 * u + u, u, card);
        wsprintfA(text, " X%d USES", card.uses_left);
        PanelText(height, x, y + 10 * u * 2 + u, u, text, 0.60f, 0.55f, 0.46f);
    }
    wsprintfA(text, "%s %s: MOVE  %s: TAKE", g_key_card_left_name,
              g_key_card_right_name, g_key_card_pick_name);
    PanelText(height, x0 + 4 * u, y0 + box_h - 10 * u, u, text, 0.60f, 0.55f, 0.46f);
}
