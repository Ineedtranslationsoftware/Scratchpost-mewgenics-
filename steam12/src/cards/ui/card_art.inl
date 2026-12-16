constexpr OverlayColor kCardInk = {0.12f, 0.08f, 0.08f, 1.0f};
constexpr OverlayColor kCardPaper = {0.90f, 0.77f, 0.66f, 1.0f};
constexpr OverlayColor kCardGold = {0.98f, 0.76f, 0.36f, 1.0f};
constexpr OverlayColor kCardBlood = {0.56f, 0.08f, 0.20f, 1.0f};
constexpr OverlayColor kCardBone = {0.97f, 0.86f, 0.61f, 1.0f};
constexpr OverlayColor kCardMana = {0.45f, 0.65f, 1.00f, 1.0f};
constexpr OverlayColor kCardWhite = {1.0f, 1.0f, 1.0f, 1.0f};
constexpr int kCardW = 32;
constexpr int kCardH = 49;

struct CardArtLayout {
    int portrait_x, portrait_y, cost_x, cost_y, sigil_x, sigil_y;
    int attack_x, attack_y, health_x, health_y;
};
CardArtLayout g_card_layout = {2, 9, 16, 1, 11, 36, 4, 38, 23, 38};
bool g_card_layout_read = false;

void ReadCardLayout() {
    if (g_card_layout_read) return;
    g_card_layout_read = true;
    char path[MAX_PATH];
    if (!BuildConfigPath(path, sizeof(path), "ui/TaintedNecromancer/layout.txt")) return;
    char* text = ReadCardFile(path);
    if (!text) return;
    struct { const char* name; int* x; int* y; } parts[] = {
        {"portrait", &g_card_layout.portrait_x, &g_card_layout.portrait_y},
        {"cost", &g_card_layout.cost_x, &g_card_layout.cost_y},
        {"sigil", &g_card_layout.sigil_x, &g_card_layout.sigil_y},
        {"attack", &g_card_layout.attack_x, &g_card_layout.attack_y},
        {"health", &g_card_layout.health_x, &g_card_layout.health_y},
    };
    for (const char* line = text; *line;) {
        for (auto& part : parts) {
            const int n = lstrlenA(part.name);
            if (MemoryEquals(line, part.name, n) && line[n] == ' ') {
                const char* p = line + n;
                while (*p == ' ') ++p;
                *part.x = LeadingNumber(p);
                while (*p >= '0' && *p <= '9') ++p;
                while (*p == ' ') ++p;
                *part.y = LeadingNumber(p);
            }
        }
        while (*line && *line != '\n') ++line;
        if (*line) ++line;
    }
    HeapFree(GetProcessHeap(), 0, text);
}

const OverlayImage* CardArt(const char* prefix, const char* name) {
    char path[160];
    wsprintfA(path, "ui/TaintedNecromancer/%s%s.png", prefix, name);
    return FindOverlayImage(path);
}

void CardArtInBox(const OverlayImage* art, int box_w, int box_h, float x, float y,
                  float s, OverlayColor tint) {
    if (art->width <= box_w && art->height <= box_h) {
        OverlayImageRect(art, x, y, art->width * s, art->height * s, tint);
        return;
    }
    float p = static_cast<float>(static_cast<int>(
        CardMin(box_w * s / art->width, box_h * s / art->height)));
    if (p < 1) p = 1;
    const float w = art->width * p, h = art->height * p;
    OverlayImageRect(art, x + (box_w * s - w) / 2, y + (box_h * s - h) / 2, w, h, tint);
}

void CardArtInscryptionScale(const OverlayImage* art, int box_w, int box_h, float x, float y,
                             float s, OverlayColor tint) {
    if (art->width <= box_w && art->height <= box_h) {
        OverlayImageRect(art, x, y, art->width * s, art->height * s, tint);
        return;
    }
    float p = static_cast<float>(static_cast<int>(s / 3 + 0.5f));
    if (p < 1) p = 1;
    const float w = art->width * p, h = art->height * p;
    OverlayImageRect(art, x + (box_w * s - w) / 2, y + (box_h * s - h) / 2, w, h, tint);
}

int CardArtBoxW(const OverlayImage* art, int box_w) {
    return art && art->width <= box_w ? art->width : box_w;
}

const char* const kFallbackDrop[7] = {"..#..", ".###.", ".###.", "#####", "#####",
                                      "#####", ".###."};
const char* const kFallbackBone[5] = {"##...##", "#######", ".#####.", "#######",
                                      "##...##"};

void CardSprite(const char* const* rows, int count, float x, float y, float s,
                OverlayColor color) {
    for (int row = 0; row < count; ++row) {
        for (int col = 0; rows[row][col]; ++col) {
            if (rows[row][col] == '#') CardRect(x + col * s, y + row * s, s, s, color);
        }
    }
}

int CardCostIcon(int kind, float x, float y, float s, OverlayColor tint) {
    const OverlayImage* art = CardArt("cost_", kind == 1 ? "bone" : "blood");
    if (art) {
        const int bw = kind == 1 ? 7 : 5, bh = kind == 1 ? 5 : 7;
        CardArtInscryptionScale(art, bw, bh, x, y, s, tint);
        return CardArtBoxW(art, bw);
    }
    if (kind == 1) {
        CardSprite(kFallbackBone, 5, x, y, s, kCardBone);
        return 7;
    }
    CardSprite(kFallbackDrop, 7, x, y, s, kCardBlood);
    return 5;
}

void CardNumber(int value, float x, float y, float s, OverlayColor tint) {
    char text[12];
    wsprintfA(text, "%d", value);
    float cx = x;
    for (const char* c = text; *c; ++c) {
        char name[2] = {*c, 0};
        const OverlayImage* art = CardArt("digit_", name);
        if (art) {
            OverlayImageRect(art, cx, y, art->width * s, art->height * s, tint);
            cx += (art->width + 1) * s;
        } else {
            CardText(cx, y, s, name, kCardInk);
            cx += 6 * s;
        }
    }
}

float CardIcon(const char* name, float x, float y, float s, OverlayColor color,
               bool shadow = true) {
    const OverlayImage* art = CardArt("other_", name);
    if (!art) return 0;
    if (shadow) {
        OverlayImageRect(art, x + s, y + s, art->width * s, art->height * s,
                         {0.05f, 0.03f, 0.03f, 0.85f});
    }
    OverlayImageRect(art, x, y, art->width * s, art->height * s, color);
    return art->width * s;
}

const char* ShortKeyName(const char* name) {
    if (TextEquals(name, "LEFT")) return "<";
    if (TextEquals(name, "RIGHT")) return ">";
    if (TextEquals(name, "ENTER") || TextEquals(name, "RETURN")) return "ENT";
    if (TextEquals(name, "ESCAPE")) return "ESC";
    if (TextEquals(name, "SPACE")) return "SPC";
    return name;
}

constexpr int kSigilPatch = 11;

void DrawCardSigil(const char* sigil, float x, float y, float s, OverlayColor color) {
    const OverlayImage* art = CardArt("sigil_", sigil);
    if (art) {
        OverlayImageRect(art, x, y, art->width * s, art->height * s, color);
        return;
    }
    CardRect(x, y, 9 * s, 9 * s, color);
    CardRect(x + s, y + s, 7 * s, 7 * s, kCardPaper);
    char letter[2] = {SigilDisplayName(sigil)[0], 0};
    CardText(x + 2 * s, y + s, s, letter, color);
}

void DrawPrintedSigil(const char* sigil, float x, float y, float s, OverlayColor tint) {
    char path[160];
    wsprintfA(path, "ui/TaintedNecromancer/sigil_%s.png|ink", sigil);
    const OverlayImage* art = FindOverlayImage(path);
    if (art) {
        OverlayImageRect(art, x, y, art->width * s, art->height * s, {tint.r, tint.g, tint.b, 1});
        return;
    }
    DrawCardSigil(sigil, x, y, s, {kCardInk.r * tint.r, kCardInk.g * tint.g, kCardInk.b * tint.b, 1});
}

void DrawSigilPatch(float x, float y, float s, OverlayColor tint) {
    const OverlayImage* art = CardArt("other_", "patch");
    if (art) {
        OverlayImageRect(art, x, y, art->width * s, art->height * s, tint);
        return;
    }
    const float n = static_cast<float>(kSigilPatch);
    CardRect(x, y, n * s, n * s, {58 / 255.0f * tint.r, 45 / 255.0f * tint.g, 45 / 255.0f * tint.b, 1});
    for (int k = 1; k < kSigilPatch - 1; k += 2) {
        const OverlayColor stitch = {113 / 255.0f * tint.r, 68 / 255.0f * tint.g, 49 / 255.0f * tint.b, 1};
        CardRect(x + k * s, y, s, s, stitch);
        CardRect(x + k * s, y + (n - 1) * s, s, s, stitch);
    }
}

enum CardDrawFlags { kCardSelected = 1, kCardDim = 2, kCardSacrifice = 4, kCardLoaded = 8, kCardInscribe = 16 };

void DrawPixelCard(const DeckCard& card, float x, float y, float s, int flags) {
    ReadCardLayout();
    const CardArtLayout& L = g_card_layout;
    const OverlayColor tint = (flags & kCardDim) ? OverlayColor{0.55f, 0.50f, 0.50f, 1.0f}
                                                : kCardWhite;
    const float w = kCardW * s, h = kCardH * s;
    CardRect(x + s, y + 2 * s, w, h, {0, 0, 0, 0.45f});
    if (flags & kCardSelected) {
        CardRect(x - s, y - s, w + 2 * s, h + 2 * s, kCardGold);
    }
    const bool stats = card.has_stats && !(flags & kCardSacrifice);
    const OverlayImage* face = CardArt("card_", stats ? "stats" : "blank");
    if (face) {
        OverlayImageRect(face, x, y, w, h, tint);
    } else {
        CardRect(x, y, w, h, kCardPaper);
    }
    if (s >= 1.5f && !(flags & kCardSacrifice)) {
        char buffer[16]; const char* name = CardCaption(card,buffer,sizeof(buffer));
        float pixel = static_cast<float>(static_cast<int>(s * .6f));
        if (pixel < 1) pixel = 1;
        const float room = (card.cost > 0 ? 18 : 27) * s;
        while (pixel > .5f && CardTextWidth(name) * pixel > room) pixel -= .5f;
        CardText(x + 2*s, y + s, pixel, name, kCardInk);
    }
    if (flags & kCardSacrifice) {
        const OverlayImage* sacrifice = CardArt("other_", "sacrifice");
        if (sacrifice) {
            OverlayImageRect(sacrifice,
                x + (L.portrait_x + (28 - sacrifice->width) / 2.0f) * s,
                y + (L.portrait_y + (23 - sacrifice->height) / 2.0f) * s,
                sacrifice->width * s, sacrifice->height * s, kCardGold);
        } else {
            CardLabel(x + w / 2, y + (L.portrait_y + 8) * s, s, "SACR", kCardInk, true);
        }
    }
    const OverlayImage* portrait = (flags & kCardSacrifice) ? nullptr
        : card.id[0] ? CardArt("portrait_", card.id) : nullptr;
    if (portrait && (portrait->width > 28 || portrait->height > 23)) {
        float p = static_cast<float>(static_cast<int>(
            CardMin(28 * s / portrait->width, 23 * s / portrait->height)));
        if (p < 1) p = 1;
        const float pw = portrait->width * p, ph = portrait->height * p;
        OverlayImageRect(portrait, x + L.portrait_x * s + (28 * s - pw) / 2,
                         y + L.portrait_y * s + (23 * s - ph) / 2, pw, ph, tint);
    } else if (portrait) {
        OverlayImageRect(portrait, x + L.portrait_x * s, y + L.portrait_y * s,
                         portrait->width * s, portrait->height * s, tint);
    } else if ((flags & kCardInscribe) && card.base_sigil_count > 0) {
        DrawPrintedSigil(card.base_sigils[0], x + (L.portrait_x + 5) * s, y + (L.portrait_y + 2.5f) * s,
                         2 * s, tint);
    } else if (!(flags & kCardSacrifice)) {
        char initials[5] = {};
        char buffer[16]; lstrcpynA(initials, CardCaption(card,buffer,sizeof(buffer)), 5);
        CardText(x + w / 2, y + (L.portrait_y + 8) * s, s, initials, kCardInk, true);
    }
    if (!(flags & kCardSacrifice)) {
        if (card.cost_kind == 1 || card.cost_kind == 2) {
            const OverlayImage* art = CardArt("cost_", card.cost_kind == 1 ? "bone" : "blood");
            const int iw = CardArtBoxW(art, card.cost_kind == 1 ? 7 : 5);
            const float iy = y + (L.cost_y + (card.cost_kind == 1 ? 1 : 0)) * s;
            if (card.cost > 0 && card.cost <= 3) {
                const int group = card.cost * (iw + 1) - 1;
                float cx = x + (L.cost_x - group / 2) * s;
                for (int i = 0; i < card.cost; ++i, cx += (iw + 1) * s) {
                    CardCostIcon(card.cost_kind, cx, iy, s, tint);
                }
            } else if (card.cost > 3) {
                char text[8];
                wsprintfA(text, "X%d", card.cost);
                const int group = iw + 1 + static_cast<int>(CardTextWidth(text));
                const float cx = x + (L.cost_x - group / 2) * s;
                CardCostIcon(card.cost_kind, cx, iy, s, tint);
                CardText(cx + (iw + 1) * s, y + L.cost_y * s, s, text, kCardInk);
            }
        } else if (card.cost > 0) {
            char text[8];
            wsprintfA(text, "%d", card.cost);
            CardText(x + L.cost_x * s, y + L.cost_y * s, s, text, kCardMana, true);
        }
    }
    if (card.base_sigil_count > 0) {
        const float size = card.base_sigil_count >= 3 ? 6.0f : 9.0f;
        const float scale = s * size / 9.0f;
        const float left = x + (L.sigil_x + 4.5f - card.base_sigil_count * size / 2.0f) * s;
        const float top = y + (L.sigil_y + (9.0f - size) / 2.0f) * s;
        for (int i = 0; i < card.base_sigil_count; ++i) {
            DrawPrintedSigil(card.base_sigils[i], left + i * size * s, top, scale, tint);
        }
    }
    for (int i = 0; i < card.sigil_count && i < kMaxGainedSigils; ++i) {
        const float px = x + (i == 0 ? L.portrait_x + 28 - kSigilPatch : L.portrait_x) * s;
        const float py = y + (L.portrait_y + 23 - kSigilPatch) * s;
        DrawSigilPatch(px, py, s, tint);
        const OverlayColor blue = {0.62f * tint.r, 0.77f * tint.g, 1.0f * tint.b, 1};
        DrawCardSigil(card.sigils[i], px + s, py + s, s, blue);
    }
    if (stats) {
        if (card.attack < 0) CardText(x+L.attack_x*s,y+L.attack_y*s,s*.75f,"?",kCardInk);
        else if (card.attack_max > card.attack) {
            char range[24]; wsprintfA(range,"%d-%d",card.attack,card.attack_max);
            CardText(x+L.attack_x*s,y+L.attack_y*s,s*.65f,range,kCardInk);
        } else CardNumber(card.attack, x + L.attack_x * s, y + L.attack_y * s, s, tint);
        CardNumber(card.health, x + L.health_x * s, y + L.health_y * s, s, tint);
    }
    if (flags & kCardDim) {
        const OverlayImage* lock = CardArt("other_", "lock");
        if (lock) {
            CardIcon("lock", x + (w - lock->width * s) / 2,
                     y + (L.portrait_y + 6) * s, s, kCardPaper);
        }
    }
}

float CardTextPixel(float s) { return s < 3 ? 3.0f : s; }

constexpr int kDeckStackMax = 4;

void DrawDeckStack(float x, float y, float s, int layers, float brightness, bool squirrel = false) {
    if (layers < 1) layers = 1;
    if (layers > kDeckStackMax) layers = kDeckStackMax;
    const float w = kCardW * s, h = kCardH * s;
    const OverlayImage* back = squirrel ? CardArt("other_", "squirrel_deck") : CardArt("", "back");
    const float last = static_cast<float>(layers - 1);
    CardRect(x + (last + 1) * s, y + (last + 2) * s, w, h, {0, 0, 0, 0.45f});
    for (int i = layers - 1; i >= 0; --i) {
        const float cx = x + i * s, cy = y + i * s;
        const float b = brightness * (1.0f - 0.18f * i);
        if (back) {
            OverlayImageRect(back, cx, cy, w, h, {b, b, b, 1.0f});
        } else {
            CardRect(cx, cy, w, h, kCardInk);
            CardRect(cx + s, cy + s, w - 2 * s, h - 2 * s,
                     {kCardBlood.r * b, kCardBlood.g * b, kCardBlood.b * b, 1.0f});
        }
    }
}
