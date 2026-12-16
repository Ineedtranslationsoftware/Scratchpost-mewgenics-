CardUiRect g_card_draw_corner = {};
CardUiRect g_card_hand_target = {};

bool CardDrawReady(const CardDeckState& deck, int remaining) {
    return !deck.drawn_this_turn && deck.hand_count < kMaxHandCards &&
           (remaining > 0 || (deck.has_token && deck.tokens_drawn < deck.token_max));
}

float DrawCardCorner(const CardDeckState& deck, int width, int height, float s,
                     int in_hand, int remaining) {
    float bs = static_cast<float>(static_cast<int>(s / 2));
    if (bs < 2) bs = 2;
    const float t = bs;
    const float room = (kDeckStackMax - 1) * bs;
    const float bw = kCardW * bs + room, bh = kCardH * bs + room;
    const float pad = 4 * bs, row_h = 12 * t;
    char text[64];
    const OverlayImage* hand_icon = CardArt("other_", "hand");
    if (hand_icon) wsprintfA(text, "%d", in_hand);
    else wsprintfA(text, "%d/%d", in_hand, remaining);
    const float hand_w = hand_icon ? (hand_icon->width + 2) * t : 0;
    float column_w = hand_w + CardTextWidth(text) * t;
    if (column_w < 22 * t) column_w = 22 * t;
    const float panel_w = pad + bw + pad + column_w + pad;
    const float panel_h = pad + bh + pad;
    const float panel_x = height * 0.31f;
    const float panel_y = height * 0.04f;
    (void)width;
    DrawTablePanel(panel_x, panel_y, panel_w, panel_h, bs, panel_y + pad - 2 * bs,
                   bh + 4 * bs);
    const float card_x = panel_x + pad, card_y = panel_y + pad;
    g_card_draw_corner = {card_x, card_y, bw, bh};
    const DWORD now = GetTickCount();
    g_card_corner.deck = &deck;
    g_card_corner.seen = now ? now : 1;
    g_card_corner.bs = bs;
    g_card_corner.panel = {panel_x, panel_y, panel_w, panel_h};
    g_card_corner.stack = {card_x, card_y, bw, bh};
    const int layers = remaining ? 1 + (remaining - 1) / 3 : 1;
    const bool nudge = g_setting_card_fx && !g_card_menu_open && CardDrawReady(deck, remaining);
    if (nudge) {
        const float phase = (now % 2600) / 2600.0f;
        const float angle = phase < 0.2f
            ? std::sin(phase / 0.2f * 3 * kFxPi) * 0.07f * (1 - phase / 0.2f) : 0.0f;
        BeginOverlaySway(card_x + kCardW * bs / 2, card_y + kCardH * bs, angle);
    }
    DrawDeckStack(card_x, card_y, bs, layers, remaining ? 1.0f : 0.45f);
    if (nudge) {
        const float pulse = 0.5f + 0.5f * std::sin((now % 1300) / 1300.0f * 2 * kFxPi);
        const OverlayColor rim = WithAlpha(kCardGold, 0.35f + 0.55f * pulse);
        const float last = (layers - 1) * bs;
        const float rx = card_x - bs, ry = card_y - bs;
        const float rw = kCardW * bs + 2 * bs + last, rh = kCardH * bs + 2 * bs + last;
        CardRect(rx, ry, rw, bs, rim);
        CardRect(rx, ry + rh - bs, rw, bs, rim);
        CardRect(rx, ry + bs, bs, rh - 2 * bs, rim);
        CardRect(rx + rw - bs, ry + bs, bs, rh - 2 * bs, rim);
        EndOverlaySway();
    }
    const float cx = card_x + bw + pad;
    float y = card_y + (bh - 3 * row_h + 2 * t) / 2;
    const int blood = deck.blood - CardFxHeldBack(&deck, 2);
    const int bones = deck.bones - CardFxHeldBack(&deck, 1);
    const struct { int kind; int value; } rows[2] = {{2, blood > 0 ? blood : 0},
                                                     {1, bones > 0 ? bones : 0}};
    g_card_corner.icon_pixel = static_cast<float>(static_cast<int>(t / 3 + 0.5f) < 1
                                                      ? 1 : static_cast<int>(t / 3 + 0.5f));
    for (const auto& row : rows) {
        const OverlayColor icon = row.value ? kCardWhite : OverlayColor{1, 1, 1, 0.3f};
        const float iy = row.kind == 1 ? y + t : y;
        const int iw = CardCostIcon(row.kind, cx, iy, t, icon);
        g_card_corner.icon_x[row.kind] = cx + (row.kind == 1 ? 7 : 5) * t / 2;
        g_card_corner.icon_y[row.kind] = iy + (row.kind == 1 ? 5 : 7) * t / 2;
        const float hop = CardFxBounce(&deck, row.kind, now);
        const OverlayColor base = row.value ? kCardPaper : OverlayColor{0.60f, 0.55f, 0.50f, 1.0f};
        const OverlayColor color = {base.r + (kCardGold.r - base.r) * hop,
                                    base.g + (kCardGold.g - base.g) * hop,
                                    base.b + (kCardGold.b - base.b) * hop, 1.0f};
        char number[12];
        wsprintfA(number, "%d", row.value);
        CardLabel(cx + 9 * t, y - hop * 2 * t, t, number, color);
        (void)iw;
        y += row_h;
    }
    if (hand_icon) CardIcon("hand", cx, y - 3 * t, t, kCardPaper);
    CardLabel(cx + hand_w, y, t, text, {0.70f, 0.62f, 0.55f, 1.0f});
    return panel_y - bs;
}

void DrawBloodDrops(int width, int height) {
    void* reference = g_panel_turn_unit;
    void* battle = ReadBattleKey(reference);
    int grid_w = 0;
    int grid_h = 0;
    if (!battle || !ReadTacticsGridSize(reference, &grid_w, &grid_h) ||
        grid_w <= 0 || grid_w > 64 || grid_h <= 0 || grid_h > 64) {
        return;
    }
    const GameView v = GameViewBox(width, height);
    const int vh = static_cast<int>(v.h);
    const float t = static_cast<float>(vh * g_setting_ui_scale / 23000 > 1
                                           ? vh * g_setting_ui_scale / 23000
                                           : 1);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    for (int y = 0; y < grid_h; ++y) {
        for (int x = 0; x < grid_w; ++x) {
            void* unit = FindCharacterAtPosition(reference, BoardPosition{x, y});
            const bool alive =
                unit &&
                IsReadableAddress(static_cast<const char*>(unit) +
                                      kCharacterCurrentHealthOffset,
                                  sizeof(int)) &&
                *reinterpret_cast<const int*>(static_cast<const char*>(unit) +
                                              kCharacterCurrentHealthOffset) > 0;
            const int value = alive && !IsTerrainSummon(unit) ? BloodValueOf(unit, battle) : 0;
            UnitAnchor at = {};
            if (value <= 0 || !(UnitCameraAnchor(unit, width, height, &at) ||
                                UnitScreenAnchor(unit, width, height, &at))) {
                continue;
            }
            char number[8];
            wsprintfA(number, "%d", value);
            const float dx = std::floor(at.x - 6 * t);
            const float dy = std::floor(at.y - at.tile_w * 0.95f);
            CardCostIcon(2, dx, dy, t, kCardWhite);
            CardLabel(dx + 7 * t, dy, t, number, kCardPaper);
        }
    }
    EndShaderLayer();
}
