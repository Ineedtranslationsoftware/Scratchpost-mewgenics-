constexpr int kRerollDealMs = 280;

void DrawStone(const char* kind, const DeckCard* card, const CardUiRect& r, float s,
               bool active, float brightness = 1.0f) {
    if (active) {
        CardRect(r.x - s, r.y - s, r.w + 2 * s, r.h + 2 * s, kCardGold);
        CardRect(r.x, r.y, r.w, r.h, {0.10f, 0.08f, 0.08f, 1.0f});
    }
    if (card) {
        DrawPixelCard(*card, r.x, r.y, s, 0);
        return;
    }
    const OverlayImage* art = CardArt("other_stone_", kind);
    if (art) {
        OverlayImageRect(art, r.x, r.y, art->width * s, art->height * s,
                         {brightness, brightness, brightness, 1});
        return;
    }
    const OverlayColor chalk = {0.87f * brightness, 0.73f * brightness, 0.66f * brightness, 1.0f};
    CardRect(r.x + s, r.y + s, r.w - 2 * s, s, chalk);
    CardRect(r.x + s, r.y + r.h - 2 * s, r.w - 2 * s, s, chalk);
    CardRect(r.x + s, r.y + s, s, r.h - 2 * s, chalk);
    CardRect(r.x + r.w - 2 * s, r.y + s, s, r.h - 2 * s, chalk);
}

void DrawSacrificeStones(const CardDeckState& deck, int width, int height) {
    int scale = height * g_setting_ui_scale / 100 / 200;
    if (scale < 2) scale = 2;
    const float s = static_cast<float>(scale), t = s < 2 ? 2 : s;
    const float gap = 26 * s;
    const float row_w = 2 * kCardW * s + gap;
    const float sx = (width - row_w) / 2;
    const float sy = height * 0.06f + 20 * s;
    const int mode = g_card_pick.mode;
    const float panel_h = kCardH * s + 34 * s + (mode == 3 ? 30 * s : 0);
    DrawTablePanel(sx - 16 * s, sy - 22 * s, row_w + 32 * s, panel_h, s, 0, 0);
    CardLabel(width / 2.0f, sy - 16 * s, t, "THE SACRIFICE STONES", kCardGold, true);
    g_stone_slots[0] = {sx, sy, kCardW * s, kCardH * s};
    g_stone_slots[1] = {sx + kCardW * s + gap, sy, kCardW * s, kCardH * s};
    const DeckCard* sacrifice = mode >= 2 && g_card_pick.sacrifice >= 0 &&
                                        g_card_pick.sacrifice < deck.count
                                    ? &deck.cards[g_card_pick.sacrifice] : nullptr;
    const DeckCard* host = mode >= 3 && g_card_pick.host >= 0 && g_card_pick.host < deck.count
                               ? &deck.cards[g_card_pick.host] : nullptr;
    DrawStone("sacrifice", sacrifice, g_stone_slots[0], s, mode == 1);
    DrawStone("host", host, g_stone_slots[1], s, mode == 2);
    const OverlayColor soft = {0.70f, 0.62f, 0.55f, 1.0f};
    CardLabel(g_stone_slots[0].x + kCardW * s / 2, sy + kCardH * s + 4 * s, t, "SACRIFICE",
              mode == 1 ? kCardGold : soft, true);
    CardLabel(g_stone_slots[1].x + kCardW * s / 2, sy + kCardH * s + 4 * s, t, "HOST",
              mode == 2 ? kCardGold : soft, true);
    if (sacrifice) {
        CardLabel(width / 2.0f, sy + kCardH * s / 2 - 3 * t, t, ">", kCardGold, true);
    }
    g_stone_confirm = {};
    g_hoard_button_count = 0;
    g_hoard_prev = g_hoard_next = g_hoard_close = {};
    if (mode == 3) {
        const char* label = "SACRIFICE";
        const float w = (CardTextWidth(label) + 8) * t;
        g_stone_confirm = {width / 2.0f - w / 2, sy + kCardH * s + 20 * s, w, 12 * t};
        CardRect(g_stone_confirm.x - s, g_stone_confirm.y - s, g_stone_confirm.w + 2 * s,
                 g_stone_confirm.h + 2 * s, kCardGold);
        CardRect(g_stone_confirm.x, g_stone_confirm.y, g_stone_confirm.w, g_stone_confirm.h,
                 {0.35f, 0.08f, 0.10f, 1.0f});
        CardLabel(width / 2.0f, g_stone_confirm.y + 3 * t, t, label, kCardPaper, true);
        return;
    }
    int list[kMaxDeckCards];
    const int n = MergeCandidates(&deck, list);
    const float area_top = sy - 22 * s + panel_h + 6 * s;
    DrawCardIndexGrid(deck, list, n, g_card_pick.grid_selected,
                      mode == 1 ? "CHOOSE THE SACRIFICE" : "CHOOSE THE HOST",
                      width, height, area_top, height - area_top, 1);
}

struct SigilDescCacheEntry {
    char id[kSigilIdSize];
    char text[320];
};
constexpr int kSigilDescCacheSize = 48;
SigilDescCacheEntry g_sigil_desc_cache[kSigilDescCacheSize] = {};
int g_sigil_desc_cache_next = 0;

bool LookupSigilDescription(const char* sigil, char* out, int cap) {
    out[0] = 0;
    StringsLookupFn lookup = g_original_strings_lookup;
    if (!lookup && g_game_base &&
        PrologueMatches(g_game_base, kStringsLookupRva, kExpectedStringsLookupPrologue,
                        sizeof(kExpectedStringsLookupPrologue))) {
        lookup = reinterpret_cast<StringsLookupFn>(g_game_base + kStringsLookupRva);
    }
    if (!lookup || !sigil || !sigil[0]) {
        return false;
    }
    char key[kSigilIdSize + 24];
    int n = wsprintfA(key, "ABILITY_%s", sigil);
    for (int i = 8; i < n; ++i) {
        if (key[i] >= 'a' && key[i] <= 'z') key[i] = static_cast<char>(key[i] - 'a' + 'A');
    }
    lstrcatA(key, "_DESC");
    GameString game_key;
    if (!InitGameString(&game_key, key)) {
        return false;
    }
    struct WideString {
        union {
            wchar_t inline_text[8];
            wchar_t* heap;
        };
        unsigned long long size;
        unsigned long long capacity;
    } text = {};
    lookup(reinterpret_cast<void*>(g_game_base + kStringsDatabaseRva), &text, &game_key);
    FreeGameString(&game_key);
    const wchar_t* w = text.capacity >= 8 ? text.heap : text.inline_text;
    if (!w || text.size == 0 || text.size > 2000) {
        return false;
    }
    bool same_as_key = text.size == static_cast<unsigned long long>(lstrlenA(key));
    for (unsigned long long i = 0; same_as_key && i < text.size; ++i) {
        same_as_key = w[i] == static_cast<wchar_t>(key[i]);
    }
    if (same_as_key) {
        return false;
    }
    int length = 0;
    int depth = 0;
    for (unsigned long long i = 0; i < text.size && length < cap - 1; ++i) {
        wchar_t c = w[i];
        if (c == L'[') { ++depth; continue; }
        if (c == L']') { if (depth > 0) --depth; continue; }
        if (depth > 0) continue;
        if (c == L'\n' || c == L'\r' || c == L'\t') c = L' ';
        if (c < 32 || c >= 128) continue;
        if (c == L' ' && (length == 0 || out[length - 1] == ' ')) continue;
        out[length++] = static_cast<char>(c);
    }
    while (length > 0 && out[length - 1] == ' ') --length;
    out[length] = 0;
    return length > 0;
}

const char* SigilDescription(const char* sigil) {
    if (!sigil || !sigil[0]) return "";
    for (const SigilDescCacheEntry& entry : g_sigil_desc_cache) {
        if (entry.id[0] && TextEquals(entry.id, sigil)) return entry.text;
    }
    SigilDescCacheEntry& slot = g_sigil_desc_cache[g_sigil_desc_cache_next];
    g_sigil_desc_cache_next = (g_sigil_desc_cache_next + 1) % kSigilDescCacheSize;
    lstrcpynA(slot.id, sigil, sizeof(slot.id));
    LookupSigilDescription(sigil, slot.text, sizeof(slot.text));
    return slot.text;
}

int WrapCardText(const char* text, float cx, float y, float width, float pixel,
                 OverlayColor color, bool draw, bool centered = true) {
    int lines = 0;
    const char* p = text;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        char line[160];
        int length = 0;
        const char* best_end = nullptr;
        const char* q = p;
        while (*q && length < static_cast<int>(sizeof(line)) - 1) {
            const char* word_end = q;
            while (*word_end && *word_end != ' ') ++word_end;
            char trial[160];
            int trial_length = length;
            lstrcpynA(trial, line, length + 1);
            if (trial_length > 0) trial[trial_length++] = ' ';
            for (const char* c = q; c < word_end && trial_length < 159; ++c) {
                trial[trial_length++] = *c;
            }
            trial[trial_length] = 0;
            if (length > 0 && CardTextWidth(trial) * pixel > width) break;
            lstrcpynA(line, trial, sizeof(line));
            length = trial_length;
            best_end = word_end;
            q = word_end;
            while (*q == ' ') ++q;
            if (CardTextWidth(line) * pixel > width) break;
        }
        if (!best_end) break;
        line[length] = 0;
        if (draw) CardLabel(cx, y + lines * 10 * pixel, pixel, line, color, centered);
        ++lines;
        p = best_end;
    }
    return lines;
}

struct SigilBookEntry {
    char id[kSigilIdSize];
    char name[32];
    char desc[320];
};
constexpr int kMaxSigilBook = 128;
SigilBookEntry g_sigil_book[kMaxSigilBook] = {};
int g_sigil_book_known = 0;
int g_sigil_book_list[kMaxSigilBook] = {};
int g_sigil_book_count = 0;

int SigilBookEntryFor(const char* id) {
    for (int i = 0; i < g_sigil_book_known; ++i) {
        if (TextEquals(g_sigil_book[i].id, id)) return i;
    }
    if (g_sigil_book_known >= kMaxSigilBook || !AbilityDefinitionGon(id)) return -1;
    SigilBookEntry& entry = g_sigil_book[g_sigil_book_known];
    lstrcpynA(entry.id, id, sizeof(entry.id));
    lstrcpynA(entry.name, SigilDisplayName(id), sizeof(entry.name));
    LookupSigilDescription(id, entry.desc, sizeof(entry.desc));
    return g_sigil_book_known++;
}

void AddSigilBookId(const char* id) {
    if (!id || !id[0]) return;
    const int entry = SigilBookEntryFor(id);
    if (entry < 0) return;
    for (int i = 0; i < g_sigil_book_count; ++i) {
        if (g_sigil_book_list[i] == entry) return;
    }
    if (g_sigil_book_count < kMaxSigilBook) g_sigil_book_list[g_sigil_book_count++] = entry;
}

void AddCardSigilsToBook(const DeckCard& card) {
    for (int i = 0; i < card.base_sigil_count; ++i) AddSigilBookId(card.base_sigils[i]);
    for (int i = 0; i < card.sigil_count; ++i) AddSigilBookId(card.sigils[i]);
}

void BuildSigilBook(const CardDeckState& deck) {
    g_sigil_book_count = 0;
    static char cards[160][kIdBufSize];
    const int n = ReadGonStringList(deck.gon, "card_deck", cards[0], kIdBufSize, 160);
    for (int i = 0; i < n; ++i) {
        const void* gon = AbilityDefinitionGon(cards[i]);
        if (!gon) continue;
        char printed[kMaxBaseSigils][kSigilIdSize] = {};
        const int k = ReadGonStringList(gon, "card_sigils", printed[0], kSigilIdSize, kMaxBaseSigils);
        for (int j = 0; j < k; ++j) AddSigilBookId(printed[j]);
    }
    static char pool[64][kIdBufSize];
    const int p = ReadGonStringList(deck.gon, "card_inscribe_pool", pool[0], kIdBufSize, 64);
    for (int i = 0; i < p; ++i) AddSigilBookId(pool[i]);
    for (int i = 0; i < deck.count; ++i) AddCardSigilsToBook(deck.cards[i]);
    if (deck.has_token) AddCardSigilsToBook(deck.token);
    for (int i = 1; i < g_sigil_book_count; ++i) {
        const int entry = g_sigil_book_list[i];
        int j = i;
        while (j > 0 && lstrcmpiA(g_sigil_book[g_sigil_book_list[j - 1]].name,
                                  g_sigil_book[entry].name) > 0) {
            g_sigil_book_list[j] = g_sigil_book_list[j - 1];
            --j;
        }
        g_sigil_book_list[j] = entry;
    }
    char text[64];
    wsprintfA(text, "card_pick: sigil bar has %d sigils", g_sigil_book_count);
    CardLog(text);
}

void StepSigilBar(int delta) {
    const int n = g_sigil_book_count;
    if (n <= 0) return;
    g_card_pick.bar = ((g_card_pick.bar + delta) % n + n) % n;
    QueueCardSound("REATCardDraw", kCardSoundPick);
}

void DrawSigilBar(const CardPickLayout& L, float top) {
    g_bar_prev = g_bar_next = {};
    const int n = g_sigil_book_count;
    const float s = L.s, t = L.t, hint = L.hint;
    const float bottom = L.panel.y + L.panel.h - 4 * s;
    if (n <= 0 || bottom - top < 20 * hint) return;
    int& bar = g_card_pick.bar;
    if (bar < 0 || bar >= n) bar = 0;
    const SigilBookEntry& e = g_sigil_book[g_sigil_book_list[bar]];
    const float left = L.panel.x + 10 * s, right = L.panel.x + L.panel.w - 10 * s;
    const float arrow = 10 * t, gap = 6 * hint;
    const float icon_p = t, square = 13 * icon_p;
    const float name_p = hint + 2;
    const float text_x = left + gap + arrow + gap + square + gap;
    const float text_w = right - gap - arrow - gap - text_x;
    const float room = bottom - top - 8 * hint;
    float desc_p = hint + 1;
    int lines = e.desc[0] ? WrapCardText(e.desc, 0, 0, text_w, desc_p, kCardPaper, false) : 0;
    if (10 * name_p + lines * 10 * desc_p > room && desc_p > 2) {
        desc_p -= 1;
        lines = WrapCardText(e.desc, 0, 0, text_w, desc_p, kCardPaper, false);
    }
    const float text_h = 10 * name_p + lines * 10 * desc_p;
    const float bar_h = (text_h > square ? text_h : square) + 6 * hint;
    const float bar_y = top + (bottom - top - bar_h) / 2;
    CardRect(left - s, bar_y - s, right - left + 2 * s, bar_h + 2 * s, kTableInk);
    CardRect(left, bar_y, right - left, bar_h, {0.08f, 0.08f, 0.10f, 1.0f});
    const float cy = bar_y + bar_h / 2;
    g_bar_prev = {left + gap, cy - arrow / 2, arrow, arrow};
    g_bar_next = {right - gap - arrow, cy - arrow / 2, arrow, arrow};
    CardArrow(g_bar_prev, false, kCardPaper);
    CardArrow(g_bar_next, true, kCardPaper);
    const float ix = left + gap + arrow + gap, iy = cy - square / 2;
    CardRect(ix, iy, square, square, kCardInk);
    CardRect(ix + icon_p, iy + icon_p, 11 * icon_p, 11 * icon_p, kCardPaper);
    DrawPrintedSigil(e.id, ix + 2 * icon_p, iy + 2 * icon_p, icon_p, kCardWhite);
    const float ty = cy - text_h / 2;
    CardLabel(text_x, ty, name_p, e.name, kCardGold, false);
    char count[16];
    wsprintfA(count, "%d/%d", bar + 1, n);
    CardLabel(text_x + (CardTextWidth(e.name) + 6) * name_p, ty + (name_p - hint) * 7, hint, count,
              {0.70f, 0.62f, 0.55f, 1.0f}, false);
    if (lines) WrapCardText(e.desc, text_x, ty + 10 * name_p, text_w, desc_p, kCardPaper, true, false);
}

void DrawInscribeStep(const CardDeckState& deck, int width, int height) {
    int scale = height * g_setting_ui_scale / 100 / 200;
    if (scale < 2) scale = 2;
    const float s = static_cast<float>(scale), t = s < 2 ? 2 : s;
    const float sx = (width - kCardW * s) / 2;
    const float sy = height * 0.06f + 20 * s;
    const char* desc = SigilDescription(g_card_pick.inscribe_sigil);
    const float desc_pixel = t * 3 / 4 < 2 ? 2 : t * 3 / 4;
    const float desc_w = CardMin(width * 0.6f, 150 * desc_pixel);
    const int desc_lines =
        desc[0] ? WrapCardText(desc, 0, 0, desc_w, desc_pixel, kCardPaper, false) : 0;
    const float desc_h = desc_lines ? (desc_lines + 1) * 10 * desc_pixel + 6 * s : 0;
    const float panel_w = desc_lines && desc_w + 20 * s > kCardW * s + 80 * s
                              ? desc_w + 20 * s
                              : kCardW * s + 80 * s;
    const float panel_h = kCardH * s + 34 * s + desc_h;
    DrawTablePanel((width - panel_w) / 2, sy - 22 * s, panel_w, panel_h, s, 0, 0);
    CardLabel(width / 2.0f, sy - 16 * s, t, "INSCRIBE", kCardGold, true);
    if (desc_lines) {
        const int chosen_name = g_card_pick.selected;
        if (chosen_name >= 0 && chosen_name < g_card_pick.count) {
            CardLabel(width / 2.0f, sy + kCardH * s + 8 * s, desc_pixel,
                      g_card_pick.options[chosen_name].name, kCardGold, true);
        }
        WrapCardText(desc, width / 2.0f, sy + kCardH * s + 10 * s + 10 * desc_pixel, desc_w,
                     desc_pixel, kCardPaper, true);
    }
    g_stone_slots[0] = {sx, sy, kCardW * s, kCardH * s};
    g_stone_slots[1] = {};
    g_stone_confirm = {};
    const int chosen = g_card_pick.selected;
    if (chosen >= 0 && chosen < g_card_pick.count) {
        DrawPixelCard(g_card_pick.options[chosen], sx, sy, s, kCardInscribe);
    }
    g_hoard_button_count = 0;
    g_hoard_prev = g_hoard_next = g_hoard_close = {};
    int list[kMaxDeckCards];
    const int n = InscribeHosts(&deck, g_card_pick.inscribe_sigil, list);
    const float area_top = sy - 22 * s + panel_h + 6 * s;
    DrawCardIndexGrid(deck, list, n, g_card_pick.grid_selected, "CHOOSE THE CARD",
                      width, height, area_top, height - area_top, 1);
}

void DrawCardPick(int width, int height) {
    if (!g_card_pick.count) return;
    if (!BeginShaderLayer(width, height)) {
        DrawCardPickLegacy(width, height);
        return;
    }
    if (g_card_pick.mode == 4 && g_card_pick.deck) {
        DrawInscribeStep(*g_card_pick.deck, width, height);
        EndShaderLayer();
        return;
    }
    if (g_card_pick.mode != 0 && g_card_pick.deck) {
        DrawSacrificeStones(*g_card_pick.deck, width, height);
        EndShaderLayer();
        return;
    }
    const CardPickLayout L = CurrentCardPickLayout(width, height);
    const int n = g_card_pick.count;
    const float s = L.s, t = L.t, hint_t = L.hint, step = L.step, x0 = L.x, y = L.y;
    DrawTablePanel(L.panel.x, L.panel.y, L.panel.w, L.panel.h, s, y - 5 * s, (kCardH + 8) * s);
    if (g_card_pick.inscribe) {
        CardLabel(width / 2.0f, L.panel.y + 2 * t, t, "INSCRIBE", kCardGold, true);
    } else {
        CardIcon("hand",width/2.0f-6*t,L.panel.y+2*t,t,kCardPaper);
    }
    char text[128];
    const OverlayColor soft = {0.70f, 0.62f, 0.55f, 1.0f};
    const DWORD now = GetTickCount();
    const float deck_x = x0 + n * step;
    const int reroll_age = g_pick_reroll.start ? FxAge(now, g_pick_reroll.start) : 1 << 20;
    if (reroll_age >= 0 && reroll_age < 260) {
        for (int i = 0; i < g_pick_reroll.count; ++i) {
            const float u = FxEaseIn((reroll_age - i * 30) / 220.0f);
            const float x = x0 + i * step;
            g_overlay_alpha = 1 - 0.6f * u;
            DrawPixelCard(g_pick_reroll.old[i], x + (deck_x - x) * u, y, s,
                          g_pick_reroll.inscribe ? kCardInscribe : 0);
            g_overlay_alpha = 1;
        }
    }
    for (int i = 0; i < n; ++i) {
        const bool selected = i == g_card_pick.selected;
        const DeckCard& card = g_card_pick.options[i];
        const float x = x0 + i * step;
        if (i < 4) g_pick_option_rects[i] = {x, y - (selected ? 3 * s : 0), kCardW * s, kCardH * s};
        const int deal = PickRerollDealAge(i, now);
        if (deal < 0) {
            continue;
        }
        if (deal < kRerollDealMs) {
            if (g_pick_reroll.dealt <= i) {
                g_pick_reroll.dealt = i + 1;
                QueueCardSound("REATCardDraw", kCardSoundPick);
            }
            const float u = FxEaseInOut(deal / static_cast<float>(kRerollDealMs));
            const float fx = deck_x + (x - deck_x) * u;
            const float fy = y - std::sin(u * kFxPi) * 10 * s;
            g_card_flip_pivot = fx + kCardW * s / 2;
            g_card_flip_scale = std::fabs(1 - 2 * u);
            if (g_card_flip_scale < 0.05f) g_card_flip_scale = 0.05f;
            if (u < 0.5f) {
                OverlayImageRect(CardArt("", "back"), fx, fy, kCardW * s, kCardH * s, kCardWhite);
            } else {
                DrawPixelCard(card, fx, fy, s, g_card_pick.inscribe ? kCardInscribe : 0);
            }
            g_card_flip_scale = 1;
            continue;
        }
        DrawPixelCard(card, x, y - (selected ? 3 * s : 0), s,
                      (selected ? kCardSelected : 0) | (g_card_pick.inscribe ? kCardInscribe : 0));
        if (!g_card_pick.inscribe && ShowCardUses(g_card_pick.deck, card)) {
            wsprintfA(text, "X%d", card.uses_left);
            CardLabel(x + kCardW * s / 2, y + (kCardH + 8) * s + 10 * t, hint_t, text, soft, true);
        }
    }
    if (g_pick_reroll.start && reroll_age > kRerollDealStartMs + 4 * kRerollDealGapMs + kRerollDealMs) {
        g_pick_reroll.start = 0;
    }
    if (!g_card_pick.book_built && g_card_pick.deck) {
        BuildSigilBook(*g_card_pick.deck);
        g_card_pick.book_built = true;
    }
    const int chosen = g_card_pick.selected;
    if (g_card_pick.inscribe && chosen >= 0 && chosen < n && g_card_pick.bar_follows != chosen + 1 &&
        g_card_pick.options[chosen].base_sigil_count > 0) {
        g_card_pick.bar_follows = chosen + 1;
        for (int i = 0; i < g_sigil_book_count; ++i) {
            if (TextEquals(g_sigil_book[g_sigil_book_list[i]].id,
                           g_card_pick.options[chosen].base_sigils[0])) {
                g_card_pick.bar = i;
            }
        }
    }
    DrawSigilBar(L, y + (kCardH + 8) * s + 10 * t + 10 * hint_t);
    {
        const float x = x0 + n * step;
        const bool selected = g_card_pick.selected == n;
        const int rerolls = CardPickRerolls();
        const float lift = selected ? 3 * s : 0;
        if (selected) {
            CardRect(x - s, y - lift - s, (kCardW + 3) * s, (kCardH + 3) * s, kCardGold);
        }
        DrawDeckStack(x, y - lift, s, 3, rerolls ? 1.0f : 0.5f);
        const OverlayImage* clover = CardArt("other_", "clover");
        const float cs = 2 * s;
        const float cw = CardArtBoxW(clover, 7) * cs;
        const float ch = (clover && clover->height <= 7 ? clover->height : 7) * cs;
        DrawClover(x + (kCardW * s - cw) / 2, y - lift + (kCardH * s - ch) / 2, cs,
                   rerolls ? 1.0f : 0.4f);
        wsprintfA(text, "X%d", rerolls);
        CardLabel(x + kCardW * s / 2, y + (kCardH + 8) * s, t, text,
                  selected ? kCardGold : rerolls ? kCardPaper : soft, true);
    }
    {
        const float x = x0 + (n + 1) * step;
        const bool selected = g_card_pick.selected == n + 1;
        int list[kMaxDeckCards];
        const int saved_mode = g_card_pick.mode;
        g_card_pick.mode = 1;
        const bool any = g_card_pick.deck && MergeCandidates(g_card_pick.deck, list) > 0;
        g_card_pick.mode = saved_mode;
        const float lift = selected ? 3 * s : 0;
        DrawStone("sacrifice", nullptr, {x, y - lift, kCardW * s, kCardH * s}, s, selected,
                  any ? 1.0f : 0.45f);
        CardLabel(x + kCardW * s / 2, y + (kCardH + 8) * s, t, "MERGE",
                  selected ? kCardGold : any ? kCardPaper : soft, true);
    }
    EndShaderLayer();
}

constexpr std::uint32_t kProgressGlobalRva = 0x1417BD0;
