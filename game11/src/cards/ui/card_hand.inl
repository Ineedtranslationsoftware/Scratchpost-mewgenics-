float HandScale(int width, int height, int cards) {
    int s = height * g_setting_ui_scale / 100 / 180;
    if (s < 2) s = 2;
    while (s > 2 && cards * (kCardW + 4) * s > width * 0.95f) --s;
    return static_cast<float>(s);
}

constexpr DWORD kCardDealMs = 280;
struct CardMotion { bool ready; float x, y, angle; };
CardMotion g_card_motion[kMaxHandCards] = {};
const CardDeckState* g_card_motion_owner = nullptr;
int g_card_motion_page = -1;
DWORD g_card_motion_tick = 0;

void CardArrow(const CardUiRect& r, bool right, OverlayColor color) {
    const float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
    const float dx = r.w * 0.25f, dy = r.h * 0.3f;
    const float sign = right ? 1.0f : -1.0f;
    OverlayTriangle(cx + sign * dx, cy, color, cx - sign * dx, cy - dy, color,
                    cx - sign * dx, cy + dy, color);
}

void CardCloseGlyph(const CardUiRect& r, float s, OverlayColor color) {
    OverlayLine(r.x + r.w * .25f, r.y + r.h * .25f,
                r.x + r.w * .75f, r.y + r.h * .75f, s, color);
    OverlayLine(r.x + r.w * .75f, r.y + r.h * .25f,
                r.x + r.w * .25f, r.y + r.h * .75f, s, color);
}

void CardHandHit(const CardUiRect& r, int selection, float angle = 0) {
    const int i = g_card_hand_button_count++;
    g_card_hand_buttons[i] = r;
    g_card_hand_button_indices[i] = selection;
    g_card_hand_button_angles[i] = angle;
}

void DrawCardTable(const CardDeckState& deck, int width, int height) {
    const int remaining = CardsInDrawPile(&deck);
    const int draws = deck.has_token ? 2 : 1;
    const int specials = draws + (deck.has_sacrifice ? 1 : 0);
    int selected = g_card_menu_selected - specials;
    int first = selected >= 0 ? selected / kCardHandPageSize * kCardHandPageSize :
                g_card_motion_owner == &deck ? g_card_hand_page_first : 0;
    if (first >= deck.hand_count) first = 0;
    const int shown = deck.hand_count - first < kCardHandPageSize ? deck.hand_count - first : kCardHandPageSize;
    g_card_hand_page_first = first;
    int scale = height * g_setting_ui_scale / 100 / 170;
    if (scale < 2) scale = 2;
    const float units = draws * 40.0f + 8 + 32 + (kCardHandPageSize - 1) * 22 + 24;
    while (scale > 1 && units * scale > width * .94f) --scale;
    const float s = static_cast<float>(scale), t = s < 2 ? 2 : s;
    DrawCardCorner(deck, width, height, s, deck.hand_count, remaining);
    g_card_hand_button_count = 0;
    g_card_hand_close = g_card_hand_prev = g_card_hand_next = {};
    if (!g_card_menu_open) { g_card_draw_fx.active = false; return; }
    const DWORD now = GetTickCount();
    const float elapsed = static_cast<float>(now - g_card_draw_fx.started) / kCardDealMs;
    if (g_card_draw_fx.owner != &deck || elapsed >= 1 ||
        g_card_draw_fx.hand_index < first || g_card_draw_fx.hand_index >= first+shown) g_card_draw_fx.active = false;
    if (g_card_motion_owner != &deck || g_card_motion_page != first) {
        MemoryZeroBytes(g_card_motion, sizeof(g_card_motion));
        g_card_motion_owner = &deck; g_card_motion_page = first;
    }
    const DWORD dt = now - g_card_motion_tick;
    const float ease = dt < 90 ? dt / 90.0f : 1.0f;
    g_card_motion_tick = now;
    const float left = (width - units * s) / 2;
    const float y = height * .16f + 16 * s;
    const float fan_left = left + (draws * 40 + 8) * s;
    const float fan_room = (32 + (kCardHandPageSize - 1) * 22) * s;
    const float fan_width = shown > 0 ? (32 + (shown - 1) * 22) * s : 32 * s;
    const float fan_x = fan_left + (fan_room - fan_width) / 2;
    DrawTablePanel(left - 4*s, y - 10*s, draws*40*s, 76*s, s, y + 46*s, 3*s);
    DrawTablePanel(fan_x - 5*s, y - 18*s, fan_width + 10*s, 88*s, s, y + 47*s, 3*s);
    for (int i = 0; i < draws; ++i) {
        const bool squirrel = deck.has_token && i == 0;
        const int pile = squirrel ? deck.token_max - deck.tokens_drawn : remaining;
        const bool ready = !deck.drawn_this_turn && deck.hand_count < kMaxHandCards && pile > 0;
        const CardUiRect r = {left + i*40*s, y, 32*s, 49*s};
        g_card_draw_piles[squirrel ? 0 : 1] = r;
        CardHandHit(r, i);
        if (g_card_menu_selected == i) CardRect(r.x-s, r.y-s, r.w+2*s, r.h+2*s, kCardGold);
        if (pile > 0)
            DrawDeckStack(r.x, r.y, s, squirrel ? 1 + (pile-1)/4 : 1 + (pile-1)/6, ready ? 1.0f : .45f, squirrel);
        else {
            CardRect(r.x, r.y, r.w, r.h, kCardInk);
            CardIcon("hand", r.x+9*s, r.y+18*s, s, {1,1,1,.25f});
        }
        { char count[12]; wsprintfA(count, "%d", pile); CardLabel(r.x+16*s, y+54*s, t, count, kCardPaper, true); }
        CardRect(r.x+14*s, y-8*s, 4*s, 4*s, ready ? kCardGold : kCardInk);
    }
    const float control_x = fan_x + fan_width + 7*s;
    g_card_hand_close = {control_x, y-14*s, 12*s, 12*s};
    CardCloseGlyph(g_card_hand_close, s, kCardPaper);
    if (deck.has_sacrifice) {
        const CardUiRect r = {control_x-2*s, y+5*s, 16*s, 26*s};
        CardHandHit(r, draws);
        CardRect(r.x-s, r.y-s, r.w+2*s, r.h+2*s, g_card_menu_selected == draws ? kCardGold : kCardInk);
        CardRect(r.x, r.y, r.w, r.h, kTableSlate);
        CardIcon("sacrifice", r.x+s, r.y+2*s, s*.9f, deck.sacrificed_this_turn ? OverlayColor{1,1,1,.3f} : kCardGold);
    }
    const DeckCard* loaded = deck.loaded == kLoadedToken ? &deck.token :
        deck.loaded == kLoadedSacrifice ? &deck.sacrifice :
        deck.loaded >= 0 && deck.loaded < deck.count ? &deck.cards[deck.loaded] : nullptr;
    if (loaded) DrawPixelCard(*loaded, control_x-2*s, y+37*s, s*.45f,
                            kCardSelected | (deck.loaded == kLoadedSacrifice ? kCardSacrifice : 0));
    for (int pass = 0; pass < 2; ++pass) for (int j = 0; j < shown; ++j) {
        const int hand_index = first+j;
        const bool picked = g_card_menu_selected == specials+hand_index;
        if (picked != (pass == 1)) continue;
        const int card_index = deck.hand[hand_index];
        const DeckCard& card = card_index == kLoadedToken ? deck.token : deck.cards[card_index];
        const float spread = shown > 1 ? (2.0f*j/(shown-1)-1) : 0;
        const float tx = fan_x + j*22*s;
        const float ty = y + spread*spread*4*s - (picked ? 13*s : 0);
        const float angle = picked ? 0 : spread*.055f;
        CardMotion& motion = g_card_motion[hand_index];
        if (!motion.ready) motion = {true, tx, ty, angle};
        else { motion.x += (tx-motion.x)*ease; motion.y += (ty-motion.y)*ease; motion.angle += (angle-motion.angle)*ease; }
        const CardUiRect r = {motion.x, motion.y, 32*s, 49*s};
        CardHandHit(r, specials+hand_index, motion.angle);
        const bool dealing = g_card_draw_fx.active && g_card_draw_fx.hand_index == hand_index;
        if (dealing) { g_card_draw_fx.to = r; continue; }
        const bool blocked = (card_index != kLoadedToken && deck.played_this_turn >= deck.per_turn) ||
            (card.cost_kind == 1 && card.cost > deck.bones) || (card.cost_kind == 2 && card.cost > deck.blood);
        BeginOverlaySway(r.x+r.w/2, r.y+r.h/2, motion.angle);
        DrawPixelCard(card, r.x, r.y, s, (picked ? kCardSelected : 0) | (blocked ? kCardDim : 0));
        if (card_index != kLoadedToken && ShowCardUses(&deck, card)) { char uses[12]; wsprintfA(uses, "X%d", card.uses_left); CardLabel(r.x+r.w/2, r.y+r.h+3*s, t, uses, kCardPaper, true); }
        EndOverlaySway();
    }
    if (!shown) CardIcon("hand", fan_x+9*s, y+18*s, s, {1,1,1,.3f});
    const int pages = deck.hand_count > 0 ? (deck.hand_count+kCardHandPageSize-1)/kCardHandPageSize : 1;
    if (pages > 1) {
        const float center = fan_left+fan_room/2;
        g_card_hand_prev = {center-24*s, y+70*s, 12*s, 12*s};
        g_card_hand_next = {center+12*s, y+70*s, 12*s, 12*s};
        CardArrow(g_card_hand_prev, false, kCardPaper); CardArrow(g_card_hand_next, true, kCardPaper);
        char page[16]; wsprintfA(page, "%d/%d", first/kCardHandPageSize+1, pages);
        CardLabel(center, y+72*s, t, page, kCardPaper, true);
    }
    if (g_card_draw_fx.active && g_card_draw_fx.to.w > 0) {
        const CardDrawFx& f = g_card_draw_fx;
        const float p = elapsed*elapsed*(3-2*elapsed);
        const float fs = (f.from.w+(f.to.w-f.from.w)*p)/32;
        const float x = f.from.x+(f.to.x-f.from.x)*p;
        const float fy = f.from.y+(f.to.y-f.from.y)*p - std::sin(elapsed*3.14159265f)*10*s;
        g_card_flip_pivot = x+16*fs;
        g_card_flip_scale = std::fabs(1-2*elapsed);
        if (g_card_flip_scale < .05f) g_card_flip_scale = .05f;
        if (elapsed < .5f) {
            const OverlayImage* image = f.squirrel ? CardArt("other_", "squirrel_deck") : CardArt("", "back");
            OverlayImageRect(image, x, fy, 32*fs, 49*fs, kCardWhite);
        } else {
            const int index = deck.hand[f.hand_index];
            DrawPixelCard(index == kLoadedToken ? deck.token : deck.cards[index], x, fy, fs, kCardSelected);
        }
        g_card_flip_scale = 1;
    }
}

void DrawCardIndexGrid(const CardDeckState& deck, const int* cards, int n, int& selected,
                       const char* title, int width, int height, float area_top = 0,
                       float area_height = 0, int min_rows = 2) {
    if (area_height <= 0) area_height = static_cast<float>(height) - area_top;
    g_hoard_button_count = 0;
    g_hoard_prev = g_hoard_next = g_hoard_close = {};
    if (n <= 0) return;
    int scale = height * g_setting_ui_scale / 100 / 170;
    if (scale < 2) scale = 2;
    int cols = 1, rows = 1;
    for (;;) {
        cols = static_cast<int>(width * .9f / (38 * scale));
        rows = static_cast<int>((area_height * .8f - 40 * scale) / (62 * scale));
        if (scale <= 1 || (cols >= 6 && rows >= min_rows)) break;
        --scale;
    }
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;
    int page = cols * rows;
    if (page > kHoardMaxShown) page = kHoardMaxShown;
    if (cols > page) cols = page;
    if (selected >= n) selected = n - 1;
    if (selected < 0) selected = 0;
    const int first = selected / page * page;
    const int shown = n - first < page ? n - first : page;
    g_hoard_first = first;
    g_hoard_page_size = page;
    const int pages = (n + page - 1) / page;
    const float s = static_cast<float>(scale), t = s < 2 ? 2 : s;
    const int used_cols = shown < cols ? shown : cols;
    const int used_rows = (shown + cols - 1) / cols;
    const float grid_w = used_cols * 38 * s - 6 * s;
    const float grid_h = used_rows * 62 * s - 2 * s;
    const float pager = pages > 1 ? 18 * s : 0;
    const float left = (width - grid_w) / 2;
    const float top = area_top + (area_height - grid_h - pager) / 2 + 10 * s;
    DrawTablePanel(left - 10 * s, top - 26 * s, grid_w + 20 * s, grid_h + 34 * s + pager, s, 0, 0);
    CardLabel(width / 2.0f, top - 19 * s, t, title, kCardGold, true);
    g_hoard_close = {left + grid_w - 10 * s, top - 23 * s, 12 * s, 12 * s};
    CardCloseGlyph(g_hoard_close, s, kCardPaper);
    for (int j = 0; j < shown; ++j) {
        const int index = first + j;
        const DeckCard& card = deck.cards[cards[index]];
        const bool picked = index == selected;
        const float x = left + (j % cols) * 38 * s;
        const float y = top + (j / cols) * 62 * s - (picked ? 3 * s : 0);
        g_hoard_buttons[g_hoard_button_count++] = {x, y, 32 * s, 49 * s};
        DrawPixelCard(card, x, y, s, picked ? kCardSelected : 0);
        if (ShowCardUses(&deck, card)) {
            char uses[12];
            wsprintfA(uses, "X%d", card.uses_left);
            CardLabel(x + 16 * s, y + 52 * s, t, uses, kCardPaper, true);
        }
    }
    if (pages > 1) {
        const float cy = top + grid_h + 4 * s;
        g_hoard_prev = {width / 2.0f - 36 * s, cy, 12 * s, 12 * s};
        g_hoard_next = {width / 2.0f + 24 * s, cy, 12 * s, 12 * s};
        CardArrow(g_hoard_prev, false, kCardPaper);
        CardArrow(g_hoard_next, true, kCardPaper);
        char label[16];
        wsprintfA(label, "%d/%d", first / page + 1, pages);
        CardLabel(width / 2.0f, cy + 2 * s, t, label, kCardPaper, true);
    }
}

void DrawHoardGrid(const CardDeckState& deck, int width, int height) {
    int cards[kMaxHandCards];
    const int n = CardMenuCards(&deck, cards);
    char title[32] = "TAKE ONE";
    if (deck.hoard_extra > 0) wsprintfA(title, "TAKE ONE  %d MORE", deck.hoard_extra);
    DrawCardIndexGrid(deck, cards, n, g_card_hoard_selected, title, width, height);
}

void DrawCardMenu(int width, int height) {
    CardDeckState* deck = CurrentCardDeck();
    if (!deck) return;
    RefreshCardLiveStats(deck);
    if (!BeginShaderLayer(width, height)) {
        DrawCardMenuLegacy(width, height);
        return;
    }
    DrawCardTable(*deck, width, height);
    if (deck->hoard_pending && g_card_menu_open) {
        DrawHoardGrid(*deck, width, height);
    }
    EndShaderLayer();
}

const char* const kFallbackClover[7] = {".##.##.", "###.###", "###.###", "...#...",
                                        "###.###", "###.###", ".##.##."};

void DrawClover(float x, float y, float s, float brightness) {
    const OverlayImage* art = CardArt("other_", "clover");
    if (art) {
        CardArtInBox(art, 7, 7, x, y, s, {brightness, brightness, brightness, 1.0f});
        return;
    }
    CardSprite(kFallbackClover, 7, x, y, s,
               {0.30f * brightness, 0.72f * brightness, 0.32f * brightness, 1.0f});
}
