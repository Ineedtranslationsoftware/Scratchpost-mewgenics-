float FxClamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
float FxEaseOut(float u) { u = FxClamp01(u); return 1 - (1 - u) * (1 - u); }
float FxEaseIn(float u) { u = FxClamp01(u); return u * u; }
float FxEaseInOut(float u) { u = FxClamp01(u); return u * u * (3 - 2 * u); }
constexpr float kFxPi = 3.14159265f;

unsigned FxHash(unsigned a, unsigned b) {
    unsigned h = a * 2654435761u ^ (b * 2246822519u + 0x9E3779B9u);
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}
float FxRand(unsigned a, unsigned b) { return (FxHash(a, b) & 0xFFFF) / 65535.0f; }

int FxAge(DWORD now, DWORD start) { return static_cast<int>(now - start); }

constexpr std::uint32_t kCharacterPlaySoundRva = 0xF6370;
constexpr unsigned char kExpectedCharacterPlaySoundPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24,
    0x10, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xFA,
};
using CharacterPlaySoundFn = void(__fastcall*)(void* component, GameString* name);
CharacterPlaySoundFn g_character_play_sound = nullptr;

struct CardSoundRequest {
    const char* group;
    int place;
};
constexpr int kMaxCardSounds = 8;
CardSoundRequest g_card_sounds[kMaxCardSounds] = {};
int g_card_sound_count = 0;

void QueueCardSound(const char* group, int place) {
    if (!g_setting_sounds || !g_character_play_sound || !group || !group[0]) {
        return;
    }
    for (int i = 0; i < g_card_sound_count; ++i) {
        if (TextEquals(g_card_sounds[i].group, group)) {
            return;
        }
    }
    if (g_card_sound_count < kMaxCardSounds) {
        g_card_sounds[g_card_sound_count++] = {group, place};
    }
}

void* CardSoundComponent(int place) {
    if (place == kCardSoundPick) {
        return g_card_pick.screen;
    }
    return CombatScreenUp() ? g_panel_turn_unit : nullptr;
}

void FlushCardSounds() {
    const int n = g_card_sound_count;
    g_card_sound_count = 0;
    for (int i = 0; i < n && g_character_play_sound; ++i) {
        void* component = CardSoundComponent(g_card_sounds[i].place);
        if (!component ||
            !IsReadableAddress(static_cast<char*>(component) + 0x18, sizeof(void*)) ||
            !*reinterpret_cast<void**>(static_cast<char*>(component) + 0x18)) {
            continue;
        }
        GameString name = {};
        SIZE_T length = 0;
        for (const char* c = g_card_sounds[i].group; *c && length < 15; ++c) {
            name.inline_or_ptr[length++] = *c;
        }
        name.size = length;
        name.capacity = 15;
        g_character_play_sound(component, &name);
    }
}

bool CaptureFxTile(void* unit, FxTile* out) {
    *out = {};
    BoardPosition position = {};
    int grid_w = 0;
    int grid_h = 0;
    void* object = unit ? FindCharacterTacticsObject(unit) : nullptr;
    if (!object || !ReadTacticsGridSize(unit, &grid_w, &grid_h) ||
        !ReadTacticsPosition(object, &position) || grid_w <= 0 || grid_w > 64 ||
        grid_h <= 0 || grid_h > 64) {
        return false;
    }
    *out = {true, static_cast<float>(position.x), static_cast<float>(position.y), grid_w, grid_h};
    return true;
}

bool g_card_fx_force_board = false;

bool FxBoardShown() { return g_card_fx_force_board || CombatScreenUp(); }

bool FxTileScreen(const FxTile& tile, int width, int height, float* x, float* y,
                  float* tile_w) {
    *tile_w = height * g_board_calib.tile / 1000.0f;
    return tile.ok && BoardTileToScreen(width, height, tile.grid_w, tile.grid_h, tile.x,
                                        tile.y, x, y);
}

struct CardCornerLayout {
    const CardDeckState* deck;
    DWORD seen;
    float bs;
    CardUiRect panel;
    CardUiRect stack;
    float icon_x[3];
    float icon_y[3];
    float icon_pixel;
};
CardCornerLayout g_card_corner = {};

bool CardCornerShown(const CardDeckState* deck, DWORD now) {
    return deck && g_card_corner.deck == deck && g_card_corner.seen &&
           FxAge(now, g_card_corner.seen) < 250;
}

CardCornerLayout CardCornerForFx(int width, int height) {
    if (g_card_corner.seen) {
        return g_card_corner;
    }
    CardCornerLayout c = {};
    int scale = height * g_setting_ui_scale / 100 / 170;
    if (scale < 2) scale = 2;
    c.bs = static_cast<float>(scale / 2 < 2 ? 2 : scale / 2);
    const float room = (kDeckStackMax - 1) * c.bs;
    const float bw = kCardW * c.bs + room, bh = kCardH * c.bs + room;
    const float pad = 4 * c.bs;
    c.panel = {height * 0.31f, height * 0.04f, pad + bw + pad + 22 * c.bs + pad, pad + bh + pad};
    c.stack = {c.panel.x + pad, c.panel.y + pad, bw, bh};
    (void)width;
    return c;
}

constexpr int kMaxCurrencyFx = 32;
struct CurrencyFx {
    bool active;
    bool held;
    bool sounded;
    bool quiet;
    unsigned char kind;
    int value;
    int index;
    const CardDeckState* deck;
    FxTile from;
    DWORD start;
};
CurrencyFx g_currency_fx[kMaxCurrencyFx] = {};
struct CounterBounce {
    const CardDeckState* deck;
    DWORD at[3];
};
CounterBounce g_counter_bounce[kMaxCardDecks] = {};

void SpawnCurrencyFx(const CardDeckState* deck, int kind, int amount, const FxTile& from,
                     bool quiet) {
    if (!deck || amount <= 0 || (kind != 1 && kind != 2)) {
        return;
    }
    if (!g_setting_card_fx) {
        if (!quiet) QueueCardSound(kind == 1 ? "REATBone" : "REATBlood", kCardSoundBattle);
        return;
    }
    const DWORD now = GetTickCount();
    const bool shown = CardCornerShown(deck, now);
    DWORD start = now;
    for (const CurrencyFx& fx : g_currency_fx) {
        if (fx.active && fx.deck == deck && fx.kind == kind && FxAge(fx.start + 90, start) > 0) {
            start = fx.start + 90;
        }
    }
    const int tokens = amount < 6 ? amount : 6;
    for (int i = 0; i < tokens; ++i) {
        CurrencyFx* slot = &g_currency_fx[0];
        for (CurrencyFx& fx : g_currency_fx) {
            if (!fx.active) {
                slot = &fx;
                break;
            }
            if (FxAge(slot->start, fx.start) > 0) slot = &fx;
        }
        *slot = {};
        slot->active = true;
        slot->held = shown;
        slot->quiet = quiet;
        slot->kind = static_cast<unsigned char>(kind);
        slot->value = i + 1 < tokens ? 1 : amount - (tokens - 1);
        slot->index = i;
        slot->deck = deck;
        slot->from = from;
        slot->start = start + i * 90;
    }
}

void SpawnCurrencyFxFrom(const CardDeckState* deck, int kind, int amount, void* unit,
                         bool quiet) {
    FxTile from = {};
    CaptureFxTile(unit, &from);
    SpawnCurrencyFx(deck, kind, amount, from, quiet);
}

DWORD g_currency_sound_at[3] = {};
void CurrencySound(int kind, DWORD now) {
    if (g_currency_sound_at[kind] && FxAge(now, g_currency_sound_at[kind]) < 300) {
        return;
    }
    g_currency_sound_at[kind] = now ? now : 1;
    QueueCardSound(kind == 1 ? "REATBone" : "REATBlood", kCardSoundBattle);
}

int CardFxHeldBack(const CardDeckState* deck, int kind) {
    int held = 0;
    for (const CurrencyFx& fx : g_currency_fx) {
        if (fx.active && fx.held && fx.deck == deck && fx.kind == kind) {
            held += fx.value;
        }
    }
    return held;
}

void StartCounterBounce(const CardDeckState* deck, int kind, DWORD now) {
    CounterBounce* slot = nullptr;
    for (CounterBounce& b : g_counter_bounce) {
        if (b.deck == deck) slot = &b;
    }
    for (CounterBounce& b : g_counter_bounce) {
        if (!slot && !b.deck) slot = &b;
    }
    if (!slot) slot = &g_counter_bounce[0];
    if (slot->deck != deck) *slot = {};
    slot->deck = deck;
    slot->at[kind] = now ? now : 1;
}

float CardFxBounce(const CardDeckState* deck, int kind, DWORD now) {
    for (const CounterBounce& b : g_counter_bounce) {
        if (b.deck == deck && b.at[kind]) {
            const int t = FxAge(now, b.at[kind]);
            if (t >= 0 && t < 240) return std::sin(t / 240.0f * kFxPi);
        }
    }
    return 0;
}

void DrawCurrencyToken(int kind, float cx, float cy, float pixel, float alpha) {
    const OverlayImage* art = CardArt("cost_", kind == 1 ? "bone" : "blood");
    const OverlayColor shadow = {0.05f, 0.03f, 0.03f, 0.75f * alpha};
    if (art) {
        const float w = art->width * pixel, h = art->height * pixel;
        OverlayImageRect(art, cx - w / 2 + pixel, cy - h / 2 + pixel, w, h, shadow);
        OverlayImageRect(art, cx - w / 2, cy - h / 2, w, h, {1, 1, 1, alpha});
        return;
    }
    const float cell = pixel * 3;
    const int rows = kind == 1 ? 5 : 7, cols = kind == 1 ? 7 : 5;
    const OverlayColor c = kind == 1 ? kCardBone : kCardBlood;
    CardSprite(kind == 1 ? kFallbackBone : kFallbackDrop, rows, cx - cols * cell / 2,
               cy - rows * cell / 2, cell, {c.r, c.g, c.b, alpha});
}

void DrawCurrencyFx(int width, int height, DWORD now) {
    for (CurrencyFx& fx : g_currency_fx) {
        if (!fx.active) {
            continue;
        }
        const int t = FxAge(now, fx.start);
        if (t < 0) {
            continue;
        }
        const bool target = CardCornerShown(fx.deck, now);
        if (!target) {
            fx.held = false;
        }
        float ux = 0, uy = 0, tile_w = 0;
        const bool board = FxBoardShown() && FxTileScreen(fx.from, width, height, &ux, &uy, &tile_w);
        if (!board && !target) {
            if (fx.from.ok || t > 1500) fx.active = false;
            continue;
        }
        const OverlayImage* art = CardArt("cost_", fx.kind == 1 ? "bone" : "blood");
        const float art_h = art ? static_cast<float>(art->height) : 21.0f;
        const float board_pixel = board ? tile_w * 0.26f / art_h : g_card_corner.icon_pixel;
        const float corner_pixel = g_card_corner.icon_pixel > 0 ? g_card_corner.icon_pixel : 1;
        const float tx = g_card_corner.icon_x[fx.kind], ty = g_card_corner.icon_y[fx.kind];
        float x0, y0, x1, y1;
        if (board) {
            const float spread = (fx.index % 2 ? 1.0f : -1.0f) * ((fx.index + 1) / 2) * tile_w * 0.13f;
            x0 = ux + spread;
            y0 = uy - tile_w * 0.5f;
            x1 = x0;
            y1 = y0 - tile_w * 0.35f;
        } else {
            x0 = x1 = tx + (fx.index % 3 - 1) * 4 * g_card_corner.bs;
            y0 = ty - 16 * g_card_corner.bs;
            y1 = ty - 11 * g_card_corner.bs;
        }
        const int pop_ms = 200;
        if (t < pop_ms) {
            const float u = t / static_cast<float>(pop_ms);
            const float size = u < 0.6f ? 1.25f * FxEaseOut(u / 0.6f)
                                        : 1.25f - 0.25f * FxEaseOut((u - 0.6f) / 0.4f);
            const float e = FxEaseOut(u);
            DrawCurrencyToken(fx.kind, x0 + (x1 - x0) * e, y0 + (y1 - y0) * e,
                              board_pixel * size, 1);
            if (!target && !fx.sounded && !fx.quiet) {
                fx.sounded = true;
                CurrencySound(fx.kind, now);
            }
            continue;
        }
        if (target) {
            const float u = (t - pop_ms) / 420.0f;
            if (u >= 1) {
                fx.active = false;
                fx.held = false;
                StartCounterBounce(fx.deck, fx.kind, now);
                if (!fx.quiet) {
                    CurrencySound(fx.kind, now);
                }
                continue;
            }
            const float e = u < 0.5f ? 4 * u * u * u : 1 - (2 - 2 * u) * (2 - 2 * u) * (2 - 2 * u) / 2;
            const float cx = (x1 + tx) / 2;
            const float cy = (y1 < ty ? y1 : ty) - (board ? height * 0.08f : 0.0f);
            const float a = (1 - e) * (1 - e), b = 2 * (1 - e) * e, c = e * e;
            DrawCurrencyToken(fx.kind, a * x1 + b * cx + c * tx, a * y1 + b * cy + c * ty,
                              board_pixel + (corner_pixel - board_pixel) * e, 1);
        } else {
            const float u = (t - pop_ms) / 650.0f;
            if (u >= 1) {
                fx.active = false;
                continue;
            }
            DrawCurrencyToken(fx.kind, x1, y1 - tile_w * 0.3f * FxEaseOut(u), board_pixel,
                              1 - FxEaseIn(u));
        }
    }
}

constexpr int kPlayLiftMs = 80;
constexpr int kPlayMs = 380;
struct PlayFx {
    bool active;
    bool sacrifice;
    DeckCard card;
    CardUiRect from;
    float angle;
    DWORD start;
};
PlayFx g_play_fx = {};

void SpawnPlayFx(const CardDeckState* deck, const DeckCard& card, bool sacrifice,
                 int selection) {
    (void)deck;
    QueueCardSound("REATCardPlay", kCardSoundBattle);
    if (!g_setting_card_fx) {
        return;
    }
    for (int i = g_card_hand_button_count - 1; i >= 0; --i) {
        if (g_card_hand_button_indices[i] != selection) {
            continue;
        }
        g_play_fx.active = true;
        g_play_fx.sacrifice = sacrifice;
        g_play_fx.card = card;
        g_play_fx.from = g_card_hand_buttons[i];
        g_play_fx.angle = g_card_hand_button_angles[i];
        g_play_fx.start = GetTickCount();
        return;
    }
}

void DrawPlayFx(int width, int height, DWORD now) {
    (void)width;
    (void)height;
    if (!g_play_fx.active) {
        return;
    }
    const int t = FxAge(now, g_play_fx.start);
    if (t < 0 || t >= kPlayMs) {
        g_play_fx.active = false;
        return;
    }
    const CardUiRect& r = g_play_fx.from;
    const float s = r.w / kCardW;
    const float lift = 7 * s;
    float y = r.y, angle = g_play_fx.angle;
    if (t < kPlayLiftMs) {
        const float u = FxEaseOut(t / static_cast<float>(kPlayLiftMs));
        y -= lift * u;
        angle *= 1 - u;
    } else {
        const float u = (t - kPlayLiftMs) / static_cast<float>(kPlayMs - kPlayLiftMs);
        const float travel = r.y + r.h + 4 * s;
        y = r.y - lift - travel * FxEaseIn(u);
        angle = 0;
    }
    BeginOverlaySway(r.x + r.w / 2, y + r.h / 2, angle);
    DrawPixelCard(g_play_fx.card, r.x, y, s, g_play_fx.sacrifice ? kCardSacrifice : 0);
    EndOverlaySway();
}

struct SpentCardFx {
    bool active;
    bool sounded;
    bool burn_ready;
    DeckCard card;
    DWORD start;
    float burn_max;
    float burn[kCardW * kCardH];
};
constexpr int kMaxSpentCardFx = 3;
SpentCardFx g_spent_fx[kMaxSpentCardFx] = {};
constexpr int kSpentOutMs = 240;
constexpr int kSpentMarkMs = 120;
constexpr int kSpentHoldMs = 340;
constexpr int kSpentBurnMs = 760;
constexpr int kSpentBurnAt = kSpentMarkMs + kSpentHoldMs;
constexpr int kSpentTotalMs = kSpentOutMs + kSpentBurnAt + kSpentBurnMs;
constexpr float kSplatScale = 1.5f;
constexpr float kBurnGlow = 0.9f;
constexpr float kBurnEdge = 1.4f;
constexpr OverlayColor kBloodRed = {80 / 255.0f, 32 / 255.0f, 62 / 255.0f, 1.0f};
constexpr OverlayColor kBurnYellow = {1.0f, 0.93f, 0.32f, 1.0f};

struct SplatterBlobs {
    bool read;
    int count;
    float x[16], y[16], grow[16];
    bool face[kCardW * kCardH];
};
SplatterBlobs g_splatter_blobs = {};

unsigned char* ReadCardPixels(const char* file, int* w, int* h) {
    unsigned char* pixels = TakePreloadedPng(file, w, h);
    char full[MAX_PATH];
    if (!pixels && BuildConfigPath(full, sizeof(full), file)) {
        pixels = DecodePng(full, w, h);
    }
    return pixels;
}

void ReadSplatterBlobs() {
    SplatterBlobs& b = g_splatter_blobs;
    if (b.read) {
        return;
    }
    b.read = true;
    for (bool& f : b.face) f = true;
    int w = 0, h = 0;
    if (unsigned char* face = ReadCardPixels("ui/TaintedNecromancer/card_stats.png", &w, &h)) {
        if (w == kCardW && h == kCardH) {
            for (int i = 0; i < kCardW * kCardH; ++i) b.face[i] = face[i * 4 + 3] > 0;
        }
        HeapFree(GetProcessHeap(), 0, face);
    }
    unsigned char* px = ReadCardPixels("ui/TaintedNecromancer/other_Inscryption_sacrifice_splatter.png", &w, &h);
    if (px && w > 0 && h > 0 && w <= 256 && h <= 256) {
        static unsigned char seen[256 * 256];
        static int stack[256 * 256];
        MemoryZeroBytes(seen, sizeof(seen));
        float sizes[16] = {};
        float biggest = 1;
        for (int start = 0; start < w * h && b.count < 16; ++start) {
            const unsigned char* p = px + start * 4;
            const bool dark = p[3] > 0 && p[0] * 3 + p[1] * 6 + p[2] < 70 * 10;
            if (!dark || seen[start]) {
                continue;
            }
            int top = 0, n = 0;
            float sx = 0, sy = 0;
            stack[top++] = start;
            seen[start] = 1;
            while (top) {
                const int i = stack[--top];
                const int x = i % w, y = i / w;
                sx += x + 0.5f;
                sy += y + 0.5f;
                ++n;
                const int next[4] = {x > 0 ? i - 1 : -1, x + 1 < w ? i + 1 : -1,
                                     y > 0 ? i - w : -1, y + 1 < h ? i + w : -1};
                for (int j : next) {
                    if (j < 0 || seen[j]) continue;
                    const unsigned char* q = px + j * 4;
                    if (q[3] > 0 && q[0] * 3 + q[1] * 6 + q[2] < 70 * 10) {
                        seen[j] = 1;
                        stack[top++] = j;
                    }
                }
            }
            if (n < 3) {
                continue;
            }
            const float cx = sx / n * kCardW / w, cy = sy / n * kCardH / h;
            b.x[b.count] = kCardW / 2.0f + (cx - kCardW / 2.0f) * kSplatScale;
            b.y[b.count] = kCardH / 2.0f + (cy - kCardH / 2.0f) * kSplatScale;
            sizes[b.count] = static_cast<float>(n);
            if (n > biggest) biggest = static_cast<float>(n);
            ++b.count;
        }
        for (int k = 0; k < b.count; ++k) b.grow[k] = 0.65f + 0.35f * std::sqrt(sizes[k] / biggest);
    }
    if (px) {
        HeapFree(GetProcessHeap(), 0, px);
    }
    if (!b.count) {
        b.count = 1;
        b.x[0] = kCardW / 2.0f;
        b.y[0] = kCardH / 2.0f;
        b.grow[0] = 1;
    }
}

void PrepareCardBurn(SpentCardFx& fx) {
    ReadSplatterBlobs();
    const SplatterBlobs& b = g_splatter_blobs;
    fx.burn_max = 0;
    const unsigned seed = fx.start * 2654435761u;
    for (int r = 0; r < kCardH; ++r) {
        for (int c = 0; c < kCardW; ++c) {
            float best = 1e9f;
            for (int k = 0; k < b.count; ++k) {
                const float dx = c + 0.5f - b.x[k], dy = r + 0.5f - b.y[k];
                const float d = std::sqrt(dx * dx + dy * dy) / b.grow[k];
                if (d < best) best = d;
            }
            const float t = best + FxRand(static_cast<unsigned>(r * kCardW + c), seed) * 2.2f;
            fx.burn[r * kCardW + c] = t;
            if (t > fx.burn_max) fx.burn_max = t;
        }
    }
    fx.burn_ready = true;
}

void SpawnSpentCardFx(const CardDeckState* deck, const DeckCard& card) {
    (void)deck;
    if (card.temporary) {
        return;
    }
    if (!g_setting_card_fx) {
        QueueCardSound("REATCardGone", kCardSoundBattle);
        return;
    }
    SpentCardFx* slot = &g_spent_fx[0];
    for (SpentCardFx& fx : g_spent_fx) {
        if (!fx.active) {
            slot = &fx;
            break;
        }
        if (FxAge(slot->start, fx.start) > 0) slot = &fx;
    }
    DWORD start = GetTickCount();
    for (const SpentCardFx& fx : g_spent_fx) {
        if (&fx != slot && fx.active && FxAge(fx.start + 400, start) > 0) start = fx.start + 400;
    }
    slot->active = true;
    slot->sounded = false;
    slot->burn_ready = false;
    slot->card = card;
    slot->start = start;
}

void DrawSpentCard(SpentCardFx& fx, float x, float y, float s, float marked, float burned,
                   const OverlayImage* mark) {
    if (burned >= 0 && !fx.burn_ready) {
        PrepareCardBurn(fx);
    }
    const SplatterBlobs& b = g_splatter_blobs;
    g_overlay_clip_count = 0;
    for (int r = 0; r < kCardH; ++r) {
        for (int c = 0; c < kCardW;) {
            if (burned >= 0 && fx.burn[r * kCardW + c] <= burned) {
                ++c;
                continue;
            }
            int end = c;
            while (end < kCardW && !(burned >= 0 && fx.burn[r * kCardW + end] <= burned)) ++end;
            if (g_overlay_clip_count < kMaxOverlayClipRects) {
                g_overlay_clip[g_overlay_clip_count++] = {x + c * s, y + r * s, x + end * s, y + (r + 1) * s};
            }
            c = end;
        }
    }
    if (g_overlay_clip_count) {
        DrawPixelCard(fx.card, x, y, s, 0);
    }
    g_overlay_clip_count = 0;
    if (burned >= 0) {
        for (int r = 0; r < kCardH; ++r) {
            for (int c = 0; c < kCardW; ++c) {
                const float t = fx.burn[r * kCardW + c];
                if (t <= burned || t > burned + kBurnGlow + kBurnEdge || !b.face[r * kCardW + c]) {
                    continue;
                }
                CardRect(x + c * s, y + r * s, s, s, t <= burned + kBurnGlow ? kBurnYellow : kBloodRed);
            }
        }
    }
    if (mark && marked > 0) {
        OverlayImageRect(mark, x, y, kCardW * s, kCardH * s, {1, 1, 1, marked});
    }
}

void DrawSpentCardFx(int width, int height, DWORD now) {
    bool any = false;
    for (const SpentCardFx& fx : g_spent_fx) any = any || fx.active;
    if (!any) {
        return;
    }
    const CardCornerLayout c = CardCornerForFx(width, height);
    int hand_scale = height * g_setting_ui_scale / 100 / 170;
    if (hand_scale < 2) hand_scale = 2;
    const float s = static_cast<float>(hand_scale);
    const OverlayImage* mark = CardArt("other_", "Inscryption_sacrifice_mark");
    for (int lane = 0; lane < kMaxSpentCardFx; ++lane) {
        SpentCardFx& fx = g_spent_fx[lane];
        if (!fx.active) {
            continue;
        }
        const int t = FxAge(now, fx.start);
        if (t < 0) {
            continue;
        }
        if (t >= kSpentTotalMs) {
            fx.active = false;
            continue;
        }
        const float bx = c.panel.x + c.panel.w + 6 * c.bs + lane * (kCardW * s + 10 * c.bs);
        const float by = c.panel.y;
        if (t < kSpentOutMs) {
            const float u = FxEaseInOut(t / static_cast<float>(kSpentOutMs));
            const float cs = c.bs + (s - c.bs) * u;
            const float x = c.stack.x + (bx - c.stack.x) * u;
            const float y = c.stack.y + (by - c.stack.y) * u - std::sin(u * kFxPi) * 8 * c.bs;
            g_card_flip_pivot = x + kCardW * cs / 2;
            g_card_flip_scale = std::fabs(1 - 2 * u);
            if (g_card_flip_scale < 0.05f) g_card_flip_scale = 0.05f;
            if (u < 0.5f) {
                OverlayImageRect(CardArt("", "back"), x, y, kCardW * cs, kCardH * cs, kCardWhite);
            } else {
                DrawPixelCard(fx.card, x, y, cs, 0);
            }
            g_card_flip_scale = 1;
            continue;
        }
        const int tm = t - kSpentOutMs;
        if (!fx.sounded) {
            fx.sounded = true;
            QueueCardSound("REATCardGone", kCardSoundBattle);
        }
        float marked = FxClamp01(tm / static_cast<float>(kSpentMarkMs));
        float burned = -1;
        if (tm >= kSpentBurnAt) {
            if (!fx.burn_ready) PrepareCardBurn(fx);
            const float u = FxEaseIn((tm - kSpentBurnAt) / static_cast<float>(kSpentBurnMs));
            burned = u * (fx.burn_max + kBurnGlow + kBurnEdge) - kBurnEdge * 0.5f;
            marked *= 1 - u;
        }
        DrawSpentCard(fx, bx, by, s, marked, burned, mark);
    }
}

struct SigilFx {
    bool active;
    char sigil[kSigilIdSize];
    FxTile at;
    DWORD start;
    int lane;
};
constexpr int kMaxSigilFx = 16;
SigilFx g_sigil_fx[kMaxSigilFx] = {};

void SpawnSigilFxTile(const FxTile& at, const char* sigil) {
    if (!at.ok || !sigil || !sigil[0]) {
        return;
    }
    QueueCardSound("REATSigil", kCardSoundBattle);
    if (!g_setting_card_fx) {
        return;
    }
    const DWORD now = GetTickCount();
    int lane = 0;
    for (const SigilFx& fx : g_sigil_fx) {
        if (fx.active && fx.at.x == at.x && fx.at.y == at.y && FxAge(now, fx.start) < 600) {
            ++lane;
        }
    }
    SigilFx* slot = &g_sigil_fx[0];
    for (SigilFx& fx : g_sigil_fx) {
        if (!fx.active) {
            slot = &fx;
            break;
        }
        if (FxAge(slot->start, fx.start) > 0) slot = &fx;
    }
    *slot = {};
    slot->active = true;
    lstrcpynA(slot->sigil, sigil, kSigilIdSize);
    slot->at = at;
    slot->start = now;
    slot->lane = lane;
}

void SpawnSigilFx(void* unit, const char* sigil) {
    FxTile at = {};
    if (CaptureFxTile(unit, &at)) {
        SpawnSigilFxTile(at, sigil);
    }
}

void SpawnSigilFxAt(void* reference, BoardPosition tile, const char* sigil) {
    int grid_w = 0;
    int grid_h = 0;
    if (reference && ReadTacticsGridSize(reference, &grid_w, &grid_h) && grid_w > 0 && grid_h > 0) {
        SpawnSigilFxTile({true, static_cast<float>(tile.x), static_cast<float>(tile.y), grid_w, grid_h},
                         sigil);
    }
}

struct SigilFxUnit {
    void* unit;
    char sigil[kSigilIdSize];
    int grid_w, grid_h;
};
constexpr int kMaxSigilFxUnits = 128;
SigilFxUnit g_sigil_fx_units[kMaxSigilFxUnits] = {};
int g_sigil_fx_unit_next = 0;

void RegisterSigilFxUnit(void* unit, const char* sigil) {
    if (!unit || !sigil || !sigil[0]) {
        return;
    }
    SigilFxUnit& entry = g_sigil_fx_units[g_sigil_fx_unit_next];
    g_sigil_fx_unit_next = (g_sigil_fx_unit_next + 1) % kMaxSigilFxUnits;
    entry = {};
    entry.unit = unit;
    lstrcpynA(entry.sigil, sigil, kSigilIdSize);
    ReadTacticsGridSize(unit, &entry.grid_w, &entry.grid_h);
}

void ForgetSigilFxUnit(void* unit) {
    for (SigilFxUnit& entry : g_sigil_fx_units) {
        if (entry.unit == unit) entry.unit = nullptr;
    }
}

void SigilFxFire(void* unit, const char* keyword) {
    if (!unit || !keyword) {
        return;
    }
    for (int k = 1; k <= kMaxSigilFxUnits; ++k) {
        const SigilFxUnit& entry =
            g_sigil_fx_units[(g_sigil_fx_unit_next - k + kMaxSigilFxUnits) % kMaxSigilFxUnits];
        if (entry.unit != unit) {
            continue;
        }
        const void* gon = AbilityDefinitionGon(entry.sigil);
        if (!gon || GonNodeType(GetGonFieldValue(gon, keyword)) == 0) {
            continue;
        }
        FxTile at = {};
        if (!CaptureFxTile(unit, &at)) {
            const DeathSpot* spot = FindDeathSpot(unit);
            if (!spot || entry.grid_w <= 0 || entry.grid_h <= 0) {
                return;
            }
            at = {true, static_cast<float>(spot->tile.x), static_cast<float>(spot->tile.y),
                  entry.grid_w, entry.grid_h};
        }
        SpawnSigilFxTile(at, entry.sigil);
        return;
    }
}

void DrawSigilFx(int width, int height, DWORD now) {
    for (SigilFx& fx : g_sigil_fx) {
        if (!fx.active) {
            continue;
        }
        const int t = FxAge(now, fx.start);
        if (t < 0) {
            continue;
        }
        float ux = 0, uy = 0, tile_w = 0;
        if (t >= 1300 || !FxBoardShown() || !FxTileScreen(fx.at, width, height, &ux, &uy, &tile_w)) {
            fx.active = false;
            continue;
        }
        float p = std::floor(tile_w / 34 + 0.5f);
        if (p < 2) p = 2;
        float scale = 1;
        if (t < 150) {
            scale = 0.25f + FxEaseOut(t / 150.0f);
        } else if (t < 270) {
            scale = 1.25f - 0.25f * FxEaseOut((t - 150) / 120.0f);
        }
        float rise = 0, alpha = 1;
        if (t > 950) {
            const float u = (t - 950) / 350.0f;
            rise = tile_w * 0.22f * FxEaseOut(u);
            alpha = 1 - u;
        }
        const float q = p * scale;
        const float size = 13 * q;
        const int lane = fx.lane;
        const float lane_dx = lane == 0 ? 0 : (lane % 2 ? 1.0f : -1.0f) * ((lane + 1) / 2) * 15 * p;
        const float x0 = ux + lane_dx - size / 2;
        const float y0 = uy - tile_w * 1.05f - rise - size / 2;
        g_overlay_alpha = alpha;
        CardRect(x0 + q, y0 + 2 * q, size, size, {0, 0, 0, 0.45f});
        CardRect(x0, y0, size, size, kCardInk);
        CardRect(x0 + q, y0 + q, size - 2 * q, size - 2 * q, kCardPaper);
        DrawPrintedSigil(fx.sigil, x0 + 2 * q, y0 + 2 * q, q, kCardWhite);
        if (t < 320) {
            const OverlayColor gold = WithAlpha(kCardGold, 1 - t / 320.0f);
            CardRect(x0 - q, y0 - q, size + 2 * q, q, gold);
            CardRect(x0 - q, y0 + size, size + 2 * q, q, gold);
            CardRect(x0 - q, y0, q, size, gold);
            CardRect(x0 + size, y0, q, size, gold);
        }
        g_overlay_alpha = 1;
    }
}

struct PickFx {
    bool active;
    bool sounded;
    DeckCard card;
    CardUiRect from;
    DWORD start;
};
PickFx g_pick_fx = {};
CardUiRect g_pick_option_rects[4] = {};
struct PickRerollFx {
    DWORD start;
    int count;
    bool inscribe;
    int dealt;
    DeckCard old[4];
};
PickRerollFx g_pick_reroll = {};

void SpawnPickFx(int option) {
    if (!g_setting_card_fx || option < 0 || option >= g_card_pick.count || option >= 4 ||
        g_pick_option_rects[option].w <= 0) {
        QueueCardSound("REATCardPick", kCardSoundPick);
        return;
    }
    g_pick_fx = {};
    g_pick_fx.active = true;
    g_pick_fx.card = g_card_pick.options[option];
    g_pick_fx.from = g_pick_option_rects[option];
    g_pick_fx.start = GetTickCount();
}

void NoteCardPickReroll() {
    QueueCardSound("REATShuffle", kCardSoundPick);
    if (!g_setting_card_fx) {
        return;
    }
    g_pick_reroll.count = g_card_pick.count < 4 ? g_card_pick.count : 4;
    for (int i = 0; i < g_pick_reroll.count; ++i) g_pick_reroll.old[i] = g_card_pick.options[i];
    g_pick_reroll.inscribe = g_card_pick.inscribe;
    g_pick_reroll.dealt = 0;
    g_pick_reroll.start = GetTickCount();
    if (!g_pick_reroll.start) g_pick_reroll.start = 1;
}

constexpr int kRerollDealStartMs = 200;
constexpr int kRerollDealGapMs = 90;

int PickRerollDealAge(int i, DWORD now) {
    if (!g_pick_reroll.start) return 1 << 20;
    return FxAge(now, g_pick_reroll.start) - (kRerollDealStartMs + i * kRerollDealGapMs);
}

void DrawPickFx(int width, int height, DWORD now) {
    if (!g_pick_fx.active) {
        return;
    }
    const int t = FxAge(now, g_pick_fx.start);
    if (t < 0) {
        return;
    }
    if (t >= 950) {
        g_pick_fx.active = false;
        return;
    }
    (void)width;
    int scale = height * g_setting_ui_scale / 100 / 170;
    if (scale < 2) scale = 2;
    const float bs = static_cast<float>(scale / 2 < 2 ? 2 : scale / 2);
    const float dx = height * 0.31f + 4 * bs, dy = height * 0.04f + 4 * bs;
    const float deck_alpha = t < 200 ? t / 200.0f : (t > 700 ? 1 - (t - 700) / 250.0f : 1.0f);
    const float bump = t >= 460 && t < 600 ? std::sin((t - 460) / 140.0f * kFxPi) * 3 * bs : 0;
    g_overlay_alpha = deck_alpha;
    DrawDeckStack(dx, dy - bump, bs, 3, 1.0f);
    g_overlay_alpha = 1;
    if (t < 460) {
        const float u = FxEaseInOut(t / 460.0f);
        const CardUiRect& r = g_pick_fx.from;
        const float s0 = r.w / kCardW;
        const float s = s0 + (bs - s0) * u;
        DrawPixelCard(g_pick_fx.card, r.x + (dx - r.x) * u,
                      r.y + (dy - r.y) * u - std::sin(u * kFxPi) * height * 0.06f, s, 0);
    } else if (!g_pick_fx.sounded) {
        g_pick_fx.sounded = true;
        QueueCardSound("REATCardPick", kCardSoundPick);
    }
}

bool CardFxVisible() {
    if (g_play_fx.active || g_pick_fx.active) return true;
    for (const CurrencyFx& fx : g_currency_fx) if (fx.active) return true;
    for (const SpentCardFx& fx : g_spent_fx) if (fx.active) return true;
    for (const SigilFx& fx : g_sigil_fx) if (fx.active) return true;
    return false;
}

void ClearCardFx() {
    MemoryZeroBytes(g_currency_fx, sizeof(g_currency_fx));
    MemoryZeroBytes(g_sigil_fx, sizeof(g_sigil_fx));
    for (SpentCardFx& fx : g_spent_fx) fx.active = false;
    g_play_fx.active = false;
    g_pick_fx.active = false;
}

void DrawCardFx(int width, int height) {
    if (!BeginShaderLayer(width, height)) {
        ClearCardFx();
        return;
    }
    const DWORD now = GetTickCount();
    DrawSigilFx(width, height, now);
    DrawCurrencyFx(width, height, now);
    DrawSpentCardFx(width, height, now);
    DrawPlayFx(width, height, now);
    DrawPickFx(width, height, now);
    EndShaderLayer();
}
