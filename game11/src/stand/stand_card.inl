constexpr int kStandCardPieces = 16;
constexpr float kStandCardW = 430.0f, kStandCardH = 400.0f;
constexpr float kStandCardWidthUnits = 395.0f;
constexpr float kStandSlateW = 200.0f;
constexpr float kStandDiscX = 225.0f, kStandDiscY = 200.0f, kStandDiscPic = 486.0f;
const char* const kStandDiscSectors[] = {"head", "ears", "eyes", "mouth", "body",
                                         "arms", "legs", "tail", "fur", "colour"};
constexpr int kStandDiscSectorCount = sizeof(kStandDiscSectors) / sizeof(kStandDiscSectors[0]);
constexpr float kStandDiscStep = 360.0f / kStandDiscSectorCount;
constexpr float kStandFigureBox[4] = {0.02f, 0.13f, 0.445f, 0.97f};
constexpr float kStandFigureAspect = 220.0f / 120.0f;
constexpr float kStandFigureFeet[2] = {0.555f, 0.977f};
constexpr float kStandNameX = 26.0f, kStandNameBaseline = 31.0f, kStandNameMaxW = 146.0f;
const char* const kStandFigureSlots[] = {"tail", "leg_l", "leg_r", "body", "arm_l", "arm_r",
                                         "head", "eyes", "brows", "mouth", "ear_l", "ear_r"};
constexpr int kStandFigureSlotCount = sizeof(kStandFigureSlots) / sizeof(kStandFigureSlots[0]);
struct StandPieceSlots {
    const char* field;
    const char* slot1;
    const char* slot2;
};
const StandPieceSlots kStandPieceSlots[] = {
    {"body", "body", nullptr},     {"head", "head", nullptr},     {"tail", "tail", nullptr},
    {"arm1", "arm_l", "arm_r"},    {"arm2", "arm_l", "arm_r"},    {"leg1", "leg_l", "leg_r"},
    {"leg2", "leg_l", "leg_r"},    {"ear1", "ear_l", "ear_r"},    {"ear2", "ear_l", "ear_r"},
    {"eye1", "eyes", nullptr},     {"eye2", "eyes", nullptr},     {"eyebrow1", "brows", nullptr},
    {"eyebrow2", "brows", nullptr}, {"mouth", "mouth", nullptr},
};
struct StandFigurePic {
    int slot;
    bool layer;
    char path[96];
};
constexpr int kStandFigurePics = 64;

struct StandLetter {
    unsigned short cp;
    short x, y, w, h, dx, dy;
    short adv10;
};
struct StandLetters {
    StandLetter letters[1024];
    int count;
    int em, baseline;
    bool tried;
};
StandLetters g_stand_letters = {};
StandLetters g_stand_engrave = {};
constexpr float kStandEngraveR0 = 54.0f;
constexpr float kStandEngraveGap = 3.0f;
constexpr float kStandEngraveMaxW = 146.0f;
constexpr float kStandSymbolR = 212.0f, kStandSymbolSide = 0.0f, kStandSymbolCell = 26.0f;
constexpr float kStandEmptyAlpha = 0.38f;
constexpr float kStandPointerTip = 228.0f;
constexpr float kStandPointerW = 30.0f, kStandPointerH = 36.0f;
constexpr float kStandPlateGap = 4.0f, kStandPlateTextLeft = 24.0f, kStandPlateNameBase = 32.0f;
constexpr float kStandPlateNameScale = 0.75f, kStandPlateSym = 20.0f, kStandPlateTextScale = 1.2f;
constexpr float kStandPlateDescBase = 58.0f, kStandPlateLineH = 19.0f, kStandPlateBottom = 22.0f;
constexpr int kStandPlateMaxLines = 8;
constexpr int kStandDescCap = 512;
constexpr float kStandPlateBorder = 20.0f;

struct StandCardState {
    int hovered;
    void* text_owner;
    ULONGLONG text_time;
    wchar_t name[96];
    char pieces[kStandCardPieces][kIdBufSize];
    wchar_t piece_names[kStandCardPieces][48];
    wchar_t piece_descs[kStandCardPieces][kStandDescCap];
    const char* piece_symbols[kStandCardPieces];
    int piece_count;
    StandFigurePic pics[kStandFigurePics];
    int pic_count;
    int figure_scale;
    int look;
    int layer_look;
    float angle, target;
    float box_x0, box_y0, box_x1, box_y1;
    HWND window;
    WNDPROC previous_proc;
};
StandCardState g_stand_card = {-1};

bool StandLookupText(const char* key, wchar_t* out, int cap) {
    out[0] = 0;
    StringsLookupFn lookup = g_original_strings_lookup;
    if (!lookup && g_game_base &&
        PrologueMatches(g_game_base, kStringsLookupRva, kExpectedStringsLookupPrologue,
                        sizeof(kExpectedStringsLookupPrologue))) {
        lookup = reinterpret_cast<StringsLookupFn>(g_game_base + kStringsLookupRva);
    }
    GameString game_key;
    if (!lookup || !key || !key[0] || !InitGameString(&game_key, key)) {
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
    if (!w || text.size == 0 || text.size >= static_cast<unsigned long long>(cap) ||
        !IsReadableAddress(w, static_cast<SIZE_T>(text.size) * sizeof(wchar_t))) {
        return false;
    }
    MemoryCopyBytes(out, w, static_cast<SIZE_T>(text.size) * sizeof(wchar_t));
    out[text.size] = 0;
    return true;
}

void StandWideFromAscii(const char* text, wchar_t* out, int cap) {
    int i = 0;
    for (; text && text[i] && i < cap - 1; ++i) {
        out[i] = static_cast<unsigned char>(text[i]);
    }
    out[i] = 0;
}

void StandUiText(const char* key, const char* fallback, wchar_t* out, int cap) {
    wchar_t as_key[96];
    StandWideFromAscii(key, as_key, 96);
    if (!StandLookupText(key, out, cap) || !out[0] || lstrcmpW(out, as_key) == 0) {
        StandWideFromAscii(fallback, out, cap);
    }
}

const wchar_t* StandPartWord(const char* part) {
    struct PartWord {
        const char* part;
        const char* key;
        const char* english;
    };
    static const PartWord kWords[] = {
        {"head", "REAT_STAND_PART_HEAD", "Head"},       {"ears", "REAT_STAND_PART_EARS", "Ears"},
        {"eyes", "REAT_STAND_PART_EYES", "Eyes"},       {"eyebrows", "REAT_STAND_PART_BROWS", "Brows"},
        {"mouth", "REAT_STAND_PART_MOUTH", "Mouth"},    {"body", "REAT_STAND_PART_BODY", "Body"},
        {"arms", "REAT_STAND_PART_ARMS", "Arms"},       {"legs", "REAT_STAND_PART_LEGS", "Legs"},
        {"tail", "REAT_STAND_PART_TAIL", "Tail"},       {"fur", "REAT_STAND_PART_FUR", "Fur"},
        {"colour", "REAT_STAND_PART_COLOUR", "Colour"},
    };
    constexpr int kCount = sizeof(kWords) / sizeof(kWords[0]);
    static wchar_t words[kCount][32];
    static bool read[kCount];
    for (int i = 0; part && i < kCount; ++i) {
        if (lstrcmpA(kWords[i].part, part) == 0) {
            if (!read[i]) {
                StandUiText(kWords[i].key, kWords[i].english, words[i], 32);
                read[i] = true;
            }
            return words[i];
        }
    }
    return nullptr;
}

void StandAddPiecePics(StandCardState& c, const char* id, const char* slot) {
    int index = -1;
    for (int i = 0; i < kStandFigureSlotCount; ++i) {
        if (lstrcmpA(kStandFigureSlots[i], slot) == 0) index = i;
    }
    for (int layer = 0; index >= 0 && layer < 2; ++layer) {
        char path[96];
        wsprintfA(path, "ui/TaintedMonk/%s_%s__%s.png", layer ? "over" : "fig", slot, id);
        bool known = false;
        for (int i = 0; i < c.pic_count; ++i) {
            known = known || lstrcmpA(c.pics[i].path, path) == 0;
        }
        char full[MAX_PATH];
        if (known || c.pic_count >= kStandFigurePics || !BuildConfigPath(full, sizeof(full), path) ||
            GetFileAttributesA(full) == INVALID_FILE_ATTRIBUTES) {
            continue;
        }
        StandFigurePic& p = c.pics[c.pic_count++];
        p.slot = index;
        p.layer = layer != 0;
        lstrcpynA(p.path, path, sizeof(p.path));
    }
}

struct StandLook {
    char fur[96];
    unsigned char* tile;
    int tile_w, tile_h;
    bool tried_tile;
    bool has_colour;
    unsigned char colour[3];
};
constexpr int kStandLooks = 16;
StandLook g_stand_looks[kStandLooks] = {};
int g_stand_look_count = 0;
unsigned char g_stand_palette[256][3];
int g_stand_palette_state = 0;
constexpr int kStandFurMid = 200, kStandColourMid = 150;

bool StandPaletteColour(int row, unsigned char out[3]) {
    if (g_stand_palette_state == 0) {
        g_stand_palette_state = 2;
        char full[MAX_PATH];
        int w = 0, h = 0;
        unsigned char* px = BuildConfigPath(full, sizeof(full), "ui/TaintedMonk/palette.png")
                                ? DecodePng(full, &w, &h) : nullptr;
        if (px && w >= 2) {
            for (int r = 0; r < 256 && r < h; ++r) {
                for (int k = 0; k < 3; ++k) g_stand_palette[r][k] = px[(r * w + 1) * 4 + k];
            }
            g_stand_palette_state = 1;
        }
        if (px) HeapFree(GetProcessHeap(), 0, px);
    }
    if (g_stand_palette_state != 1 || row < 0 || row > 255) {
        return false;
    }
    for (int k = 0; k < 3; ++k) out[k] = g_stand_palette[row][k];
    return true;
}

int StandLookIndex(const char* fur, bool has_colour, const unsigned char colour[3]) {
    if (!fur[0] && !has_colour) {
        return -1;
    }
    for (int i = 0; i < g_stand_look_count; ++i) {
        const StandLook& L = g_stand_looks[i];
        if (lstrcmpA(L.fur, fur) == 0 && L.has_colour == has_colour &&
            (!has_colour || MemoryEquals(L.colour, colour, 3))) {
            return i;
        }
    }
    if (g_stand_look_count >= kStandLooks) {
        return -1;
    }
    StandLook& L = g_stand_looks[g_stand_look_count];
    lstrcpynA(L.fur, fur, sizeof(L.fur));
    L.has_colour = has_colour;
    for (int k = 0; k < 3; ++k) L.colour[k] = has_colour ? colour[k] : 0;
    return g_stand_look_count++;
}

void StandDressPixels(int look, unsigned char* pixels, int width, int height) {
    if (look < 0 || look >= g_stand_look_count) {
        return;
    }
    StandLook& L = g_stand_looks[look];
    if (L.fur[0] && !L.tried_tile) {
        L.tried_tile = true;
        char full[MAX_PATH];
        if (BuildConfigPath(full, sizeof(full), L.fur)) L.tile = DecodePng(full, &L.tile_w, &L.tile_h);
    }
    const bool fur = L.tile && L.tile_w > 0 && L.tile_h > 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned char* p = pixels + (y * width + x) * 4;
            if (!p[3]) continue;
            int rgb[3] = {p[0], p[1], p[2]};
            if (fur) {
                const int f = L.tile[((y % L.tile_h) * L.tile_w + x % L.tile_w) * 4];
                for (int& v : rgb) v = v * f / kStandFurMid > 255 ? 255 : v * f / kStandFurMid;
            }
            if (L.has_colour) {
                const int lum = (rgb[0] * 299 + rgb[1] * 587 + rgb[2] * 114) / 1000;
                const int lift = lum > 175 ? (lum - 175) * 7 / 10 : 0;
                for (int k = 0; k < 3; ++k) {
                    const int v = L.colour[k] * lum / kStandColourMid + lift;
                    rgb[k] = v > 255 ? 255 : v;
                }
            }
            for (int k = 0; k < 3; ++k) p[k] = static_cast<unsigned char>(rgb[k]);
        }
    }
}

void StandCardReadTexts(const StandOverlay& s) {
    StandCardState& c = g_stand_card;
    const ULONGLONG now = GetTickCount64();
    if (c.text_owner == s.owner && now - c.text_time < 2000) {
        return;
    }
    const bool fresh = c.text_owner != s.owner;
    c.text_owner = s.owner;
    c.text_time = now;
    const char* key = StandRunNameFor(StandPieceOwner(s));
    if (!key || !StandLookupText(key, c.name, 96) || !c.name[0]) {
        lstrcpyW(c.name, L"Guardian Spirit");
    }
    c.piece_count = 0;
    c.pic_count = 0;
    c.figure_scale = 100;
    char fur[96] = {};
    bool has_colour = false;
    unsigned char colour[3] = {};
    const StandOverlayRule& r = g_stand_overlay_rules[s.rule];
    const SIZE_T prefix = StringLength(r.pieces);
    static char owned[kStandCardPieces][kIdBufSize];
    const int owned_count = StandOwnerPieces(ShieldUnitCatData(StandPieceOwner(s)), prefix ? r.pieces : nullptr,
                                             owned, kStandCardPieces);
    for (int i = 0; i < owned_count && c.piece_count < kStandCardPieces; ++i) {
        const char* id = owned[i];
        const int n = c.piece_count++;
        lstrcpynA(c.pieces[n], id, kIdBufSize);
        const void* definition = StandPassiveDefinition(id);
        char name_key[kIdBufSize] = {};
        if (!ReadGonFieldString(definition, "name", name_key, sizeof(name_key)) ||
            !StandLookupText(name_key, c.piece_names[n], 48)) {
            StandWideFromAscii(id, c.piece_names[n], 48);
        }
        char desc_key[kIdBufSize] = {};
        if (!ReadGonFieldString(definition, "desc", desc_key, sizeof(desc_key)) ||
            !StandLookupText(desc_key, c.piece_descs[n], kStandDescCap)) {
            c.piece_descs[n][0] = 0;
        }
        c.piece_symbols[n] = nullptr;
        const void* piece = GonFieldNode(definition, "stand_piece");
        for (const StandSymbolField& f : kStandSymbolFields) {
            int value = 0;
            if (!c.piece_symbols[n] && GonNodeType(piece) == 3 &&
                ReadGonSignedInt(piece, f.field, -1, 1000000, &value)) {
                c.piece_symbols[n] = f.symbol;
            }
        }
        for (const StandPieceSlots& f : kStandPieceSlots) {
            int value = 0;
            if (GonNodeType(piece) == 3 && ReadGonSignedInt(piece, f.field, -1, 1000000, &value)) {
                StandAddPiecePics(c, id, f.slot1);
                if (f.slot2) StandAddPiecePics(c, id, f.slot2);
            }
        }
        int scale = 0;
        if (GonNodeType(piece) == 3 && ReadGonSignedInt(piece, "card_scale", 10, 400, &scale)) {
            c.figure_scale = scale;
        }
        int value = 0;
        if (GonNodeType(piece) == 3 && ReadGonSignedInt(piece, "texture", -1, 1000000, &value)) {
            char path[128];
            char full[MAX_PATH];
            wsprintfA(path, "ui/TaintedMonk/fur__%s.png", id);
            if (BuildConfigPath(full, sizeof(full), path) &&
                GetFileAttributesA(full) != INVALID_FILE_ATTRIBUTES) {
                lstrcpynA(fur, path, sizeof(fur));
            }
        }
        if (GonNodeType(piece) == 3 && ReadGonSignedInt(piece, "palette", 0, 255, &value) &&
            StandPaletteColour(value, colour)) {
            has_colour = true;
        }
    }
    c.look = StandLookIndex(fur, has_colour, colour);
    c.layer_look = StandLookIndex("", has_colour, colour);
    if (fresh) {
        int sector = -1;
        for (int pass = 0; pass < 2 && sector < 0; ++pass) {
            for (int j = c.piece_count - 1; j >= 0 && sector < 0; --j) {
                if (pass == 0 && !c.piece_descs[j][0]) continue;
                for (int i = 0; i < kStandDiscSectorCount; ++i) {
                    if (c.piece_symbols[j] && lstrcmpA(c.piece_symbols[j], kStandDiscSectors[i]) == 0) sector = i;
                }
            }
        }
        c.angle = c.target = sector > 0 ? -kStandDiscStep * sector : 0.0f;
    }
}

int StandSectorPiece(const StandCardState& c, int sector) {
    int piece = -1;
    for (int j = 0; j < c.piece_count; ++j) {
        if (c.piece_symbols[j] && lstrcmpA(c.piece_symbols[j], kStandDiscSectors[sector]) == 0) piece = j;
    }
    return piece;
}

int StandReadingSector(const StandCardState& c) {
    const int i = static_cast<int>(std::floor(-c.target / kStandDiscStep + 0.5f));
    return ((i % kStandDiscSectorCount) + kStandDiscSectorCount) % kStandDiscSectorCount;
}

void LoadStandLetters(StandLetters& L, const char* file) {
    if (L.tried) {
        return;
    }
    L.tried = true;
    char path[MAX_PATH];
    if (!BuildConfigPath(path, sizeof(path), file)) {
        return;
    }
    char* text = ReadCardFile(path);
    if (!text) {
        char line[160];
        wsprintfA(line, "stand card: no %s; those letters are not drawn", file);
        Log(kOwner, line);
        return;
    }
    const char* c = text;
    auto number = [&c]() {
        while (*c == ' ' || *c == '\t') ++c;
        int sign = 1, v = 0;
        if (*c == '-') { sign = -1; ++c; }
        while (*c >= '0' && *c <= '9') { v = v * 10 + (*c - '0'); ++c; }
        return v * sign;
    };
    while (*c) {
        if (*c == 'e') {
            while (*c && *c != ' ') ++c;
            L.em = number();
            while (*c == ' ') ++c;
            while (*c && *c != ' ') ++c;
            L.baseline = number();
        } else if (*c >= '0' && *c <= '9' && L.count < 1024) {
            StandLetter& g = L.letters[L.count++];
            g.cp = static_cast<unsigned short>(number());
            g.x = static_cast<short>(number());
            g.y = static_cast<short>(number());
            g.w = static_cast<short>(number());
            g.h = static_cast<short>(number());
            g.dx = static_cast<short>(number());
            g.dy = static_cast<short>(number());
            g.adv10 = static_cast<short>(number());
        }
        while (*c && *c != '\n') ++c;
        if (*c) ++c;
    }
    HeapFree(GetProcessHeap(), 0, text);
}

const StandLetter* FindStandLetter(const StandLetters& L, wchar_t ch) {
    for (int i = 0; i < L.count; ++i) {
        if (L.letters[i].cp == static_cast<unsigned short>(ch)) {
            return &L.letters[i];
        }
    }
    return nullptr;
}

void StandImagePart(const OverlayImage* image, float sx, float sy, float sw, float sh, float x,
                    float y, float w, float h, OverlayColor tint) {
    if (!image || image->width <= 0 || image->height <= 0) {
        return;
    }
    const float u0 = sx / image->width, v0 = sy / image->height;
    const float u1 = (sx + sw) / image->width, v1 = (sy + sh) / image->height;
    const OverlayPoint tl = {x, y, u0, v0, tint};
    const OverlayPoint tr = {x + w, y, u1, v0, tint};
    const OverlayPoint br = {x + w, y + h, u1, v1, tint};
    const OverlayPoint bl = {x, y + h, u0, v1, tint};
    if (SwfUiImageQuad(image, tl, tr, br, bl)) {
        return;
    }
    OverlayTexturedTriangle(image->texture, tl, tr, br);
    OverlayTexturedTriangle(image->texture, tl, br, bl);
}

void DrawStandName(const wchar_t* text, float x, float y, float k, float max_w) {
    LoadStandLetters(g_stand_letters, "ui/TaintedMonk/letters.txt");
    const OverlayImage* sheet = FindOverlayImage("ui/TaintedMonk/letters.png");
    if (!sheet || g_stand_letters.count == 0) {
        return;
    }
    float width = 0.0f;
    for (const wchar_t* c = text; *c; ++c) {
        const StandLetter* g = FindStandLetter(g_stand_letters, *c);
        width += g ? g->adv10 / 10.0f : g_stand_letters.em * 0.5f;
    }
    const float squeeze = width > max_w ? max_w / width : 1.0f;
    float pen = 0.0f;
    for (const wchar_t* c = text; *c; ++c) {
        const StandLetter* g = FindStandLetter(g_stand_letters, *c);
        if (!g) {
            pen += g_stand_letters.em * 0.5f;
            continue;
        }
        if (g->w > 0) {
            StandImagePart(sheet, g->x, g->y, g->w, g->h, x + (pen + g->dx * squeeze) * k,
                           y + g->dy * k, g->w * squeeze * k, g->h * k, {1, 1, 1, 1});
        }
        pen += g->adv10 / 10.0f * squeeze;
    }
}

void StandImageTurned(const OverlayImage* image, float cx, float cy, float size, float angle) {
    if (!image) {
        return;
    }
    const float r = angle * 0.0174532925f;
    const float co = std::cos(r), si = std::sin(r), h = size * 0.5f;
    auto corner = [&](float dx, float dy, float u, float v) {
        return OverlayPoint{cx + dx * co + dy * si, cy - dx * si + dy * co, u, v, {1, 1, 1, 1}};
    };
    const OverlayPoint tl = corner(-h, -h, 0, 0), tr = corner(h, -h, 1, 0);
    const OverlayPoint br = corner(h, h, 1, 1), bl = corner(-h, h, 0, 1);
    if (SwfUiImageQuad(image, tl, tr, br, bl)) {
        return;
    }
    OverlayTexturedTriangle(image->texture, tl, tr, br);
    OverlayTexturedTriangle(image->texture, tl, br, bl);
}

void StandImagePartTurned(const OverlayImage* image, float sx, float sy, float sw, float sh,
                          float x, float y, float ux, float uy, float vx, float vy, float w,
                          float h, OverlayColor tint = {1, 1, 1, 1}) {
    if (!image || image->width <= 0 || image->height <= 0) {
        return;
    }
    const float u0 = sx / image->width, v0 = sy / image->height;
    const float u1 = (sx + sw) / image->width, v1 = (sy + sh) / image->height;
    const OverlayPoint tl = {x, y, u0, v0, tint};
    const OverlayPoint tr = {x + ux * w, y + uy * w, u1, v0, tint};
    const OverlayPoint br = {x + ux * w + vx * h, y + uy * w + vy * h, u1, v1, tint};
    const OverlayPoint bl = {x + vx * h, y + vy * h, u0, v1, tint};
    if (SwfUiImageQuad(image, tl, tr, br, bl)) {
        return;
    }
    OverlayTexturedTriangle(image->texture, tl, tr, br);
    OverlayTexturedTriangle(image->texture, tl, br, bl);
}

float StandTextWidth(const StandLetters& L, const wchar_t* text, int count) {
    float width = 0.0f;
    for (int i = 0; text && text[i] && i < count; ++i) {
        const StandLetter* g = FindStandLetter(L, text[i]);
        width += g ? g->adv10 / 10.0f : L.em * 0.5f;
    }
    return width;
}

void DrawStandEngraved(const wchar_t* text, int count, float x, float y, float k, float max_w,
                       bool centre, OverlayColor tint = {1, 1, 1, 1}) {
    LoadStandLetters(g_stand_engrave, "ui/TaintedMonk/engrave.txt");
    const OverlayImage* sheet = FindOverlayImage("ui/TaintedMonk/engrave.png");
    if (!sheet || g_stand_engrave.count <= 0 || !text) {
        return;
    }
    const float width = StandTextWidth(g_stand_engrave, text, count);
    const float squeeze = width > max_w ? max_w / width : 1.0f;
    float pen = centre ? -width * squeeze * 0.5f : 0.0f;
    for (int i = 0; text[i] && i < count; ++i) {
        const StandLetter* g = FindStandLetter(g_stand_engrave, text[i]);
        if (!g) {
            pen += g_stand_engrave.em * 0.5f * squeeze;
            continue;
        }
        if (g->w > 0) {
            StandImagePart(sheet, g->x, g->y, g->w, g->h, x + (pen + g->dx * squeeze) * k, y + g->dy * k,
                           g->w * squeeze * k, g->h * k, tint);
        }
        pen += g->adv10 / 10.0f * squeeze;
    }
}

int DrawStandWrapped(const wchar_t* text, float x, float y, float k, float max_w, float line_h,
                     int max_lines, bool draw = true) {
    LoadStandLetters(g_stand_engrave, "ui/TaintedMonk/engrave.txt");
    int start = 0, lines = 0;
    while (text && text[start] && lines < max_lines) {
        while (text[start] == L' ') ++start;
        int end = start, last_space = -1;
        while (text[end]) {
            if (text[end] == L' ') last_space = end;
            if (StandTextWidth(g_stand_engrave, text + start, end - start + 1) > max_w) break;
            ++end;
        }
        if (text[end] && last_space > start) end = last_space;
        if (end == start) end = start + 1;
        if (draw) DrawStandEngraved(text + start, end - start, x, y + lines * line_h * k, k, max_w, false);
        start = end;
        ++lines;
    }
    return lines;
}

void DrawStandSymbol(const char* symbol, float x, float cy, float size, OverlayColor tint) {
    if (!symbol) {
        return;
    }
    char path[64];
    wsprintfA(path, "ui/TaintedMonk/sym_%s.png", symbol);
    const OverlayImage* sym = FindOverlayImage(path);
    if (sym) OverlayImageRect(sym, x, cy - size * 0.5f, size, size, tint);
}

void StandPlate9(const OverlayImage* image, float x, float y, float w, float h, float border, float k) {
    if (!image || image->width <= 0 || image->height <= 0) {
        return;
    }
    const float iw = static_cast<float>(image->width), ih = static_cast<float>(image->height);
    const float b = border * k;
    const float sx[3] = {0, border, iw - border}, sw[3] = {border, iw - 2 * border, border};
    const float sy[3] = {0, border, ih - border}, sh[3] = {border, ih - 2 * border, border};
    const float dx[3] = {x, x + b, x + w - b}, dw[3] = {b, w - 2 * b, b};
    const float dy[3] = {y, y + b, y + h - b}, dh[3] = {b, h - 2 * b, b};
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            if (dw[c] > 0 && dh[r] > 0) {
                StandImagePart(image, sx[c], sy[r], sw[c], sh[r], dx[c], dy[r], dw[c], dh[r], {1, 1, 1, 1});
            }
        }
    }
}

void DrawStandPieceEngraving(const wchar_t* name, const char* symbol, float cx, float cy,
                             float angle, float k) {
    const bool empty = !name || !name[0];
    const OverlayColor tint = {1, 1, 1, empty ? kStandEmptyAlpha : 1.0f};
    if (empty) {
        name = StandPartWord(symbol);
    }
    const float edge = (angle - kStandDiscStep * 0.5f) * 0.0174532925f;
    const float dx = std::cos(edge), dy = -std::sin(edge);
    const float ax = dy, ay = -dx;
    LoadStandLetters(g_stand_engrave, "ui/TaintedMonk/engrave.txt");
    const OverlayImage* sheet = FindOverlayImage("ui/TaintedMonk/engrave.png");
    if (sheet && g_stand_engrave.count > 0 && name) {
        float width = 0.0f;
        for (const wchar_t* c = name; *c; ++c) {
            const StandLetter* g = FindStandLetter(g_stand_engrave, *c);
            width += g ? g->adv10 / 10.0f : g_stand_engrave.em * 0.5f;
        }
        const float squeeze = width > kStandEngraveMaxW ? kStandEngraveMaxW / width : 1.0f;
        const float ox = cx + (dx * kStandEngraveR0 + ax * kStandEngraveGap) * k;
        const float oy = cy + (dy * kStandEngraveR0 + ay * kStandEngraveGap) * k;
        float pen = 0.0f;
        for (const wchar_t* c = name; *c; ++c) {
            const StandLetter* g = FindStandLetter(g_stand_engrave, *c);
            if (!g) {
                pen += g_stand_engrave.em * 0.5f;
                continue;
            }
            if (g->w > 0) {
                const float along = (pen + g->dx * squeeze) * k, down = g->dy * k;
                StandImagePartTurned(sheet, g->x, g->y, g->w, g->h,
                                     ox + dx * along - ax * down, oy + dy * along - ay * down,
                                     dx, dy, -ax, -ay, g->w * squeeze * k, g->h * k, tint);
            }
            pen += g->adv10 / 10.0f * squeeze;
        }
    }
    if (symbol) {
        char path[64];
        wsprintfA(path, "ui/TaintedMonk/sym_%s.png", symbol);
        const OverlayImage* sym = FindOverlayImage(path);
        const float mid = angle * 0.0174532925f;
        const float mx = std::cos(mid), my = -std::sin(mid);
        const float bx = my, by = -mx;
        if (sym) {
            const float h = kStandSymbolCell * 0.5f;
            const float sx = cx + (mx * kStandSymbolR + bx * kStandSymbolSide) * k;
            const float sy = cy + (my * kStandSymbolR + by * kStandSymbolSide) * k;
            StandImagePartTurned(sym, 0, 0, static_cast<float>(sym->width),
                                 static_cast<float>(sym->height),
                                 sx - (mx * h - bx * h) * k, sy - (my * h - by * h) * k, mx, my,
                                 -bx, -by, kStandSymbolCell * k, kStandSymbolCell * k, tint);
        }
    }
}

LRESULT CALLBACK StandCardWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    StandCardState& c = g_stand_card;
    if (message == WM_MOUSEWHEEL && c.hovered >= 0) {
        const int delta = GET_WHEEL_DELTA_WPARAM(w);
        c.target += delta < 0 ? -kStandDiscStep : kStandDiscStep;
        return 0;
    }
    return CallWindowProcW(c.previous_proc, window, message, w, l);
}

void HookStandCardWheel(HWND window) {
    StandCardState& c = g_stand_card;
    if (!window || c.window) {
        return;
    }
    c.previous_proc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&StandCardWndProc)));
    if (c.previous_proc) {
        c.window = window;
        Log(kOwner, "stand card: mouse wheel turns the disc while the card is up");
    }
}

bool StandWorldToWindow(const StandOverlay& s, double wx, double wy, int width, int height,
                        float* px, float* py, float* tile_w) {
    if (!CameraAnchorReady()) {
        return false;
    }
    int cameras = 0;
    void* camera = CameraForRenderer(s.renderer, &cameras);
    if (!camera) {
        return false;
    }
    alignas(16) float m[16] = {};
    g_camera_matrix(camera, m);
    const float x = static_cast<float>(wx);
    const float y = static_cast<float>(wy);
    float w = m[3] * x + m[7] * y + m[15];
    if (w == 0.0f) {
        w = 1.0f;
    }
    const float vx = (m[0] * x + m[4] * y + m[12]) / w;
    const float vy = (m[1] * x + m[5] * y + m[13]) / w;
    float scale = 0;
    if (!VirtualToWindow(vx, vy, width, height, px, py, &scale)) {
        return false;
    }
    const float per_unit = m[0] < 0 ? -m[0] : m[0];
    *tile_w = 2.0f * kBoardIsoScale * per_unit * scale;
    return *tile_w > 1.0f;
}

bool StandOwnerScreenSpot(const StandOverlay& s, int width, int height, float* px, float* py,
                          float* tile_w) {
    void* transform = nullptr;
    double bx = 0, bz = 0;
    int grid_w = 0, grid_h = 0;
    if (!ReadAt(s.owner, 0x38, &transform) || !ReadAt(transform, 0x80, &bx) ||
        !ReadAt(transform, 0x90, &bz) || !ReadTacticsGridSize(s.owner, &grid_w, &grid_h)) {
        return false;
    }
    const double x = (bx - bz) * kBoardIsoScale;
    const double y = (static_cast<double>(grid_w + grid_h) - bx - bz) * kBoardIsoScale * 0.5;
    return StandWorldToWindow(s, x, y, width, height, px, py, tile_w);
}

bool StandScreenSpot(const StandOverlay& s, int width, int height, float* px, float* py,
                     float* tile_w) {
    void* transform = nullptr;
    double bx = 0, bz = 0;
    if (!ReadAt(s.owner, 0x38, &transform) || !ReadAt(transform, 0x80, &bx) ||
        !ReadAt(transform, 0x90, &bz) || !StandOwnerScreenSpot(s, width, height, px, py, tile_w)) {
        return false;
    }
    const double per_unit = *tile_w / (2.0 * kBoardIsoScale);
    *px += static_cast<float>((s.x - (bx - bz) * kBoardIsoScale) * per_unit);
    *py -= static_cast<float>((s.height - (bx + bz) * kBoardIsoScale * 0.5) * per_unit);
    return true;
}

void PollStandCard(HDC dc) {
    StandCardState& c = g_stand_card;
    c.hovered = -1;
    if (g_stand_overlay_rule_count <= 0 || g_stand_engine.state <= 0 || !CombatScreenUp()) {
        return;
    }
    HWND window = WindowFromDC(dc);
    RECT client = {};
    POINT mouse = {};
    if (!window || !GetClientRect(window, &client) || !GetCursorPos(&mouse) ||
        !ScreenToClient(window, &mouse)) {
        return;
    }
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    float best = 0.0f;
    for (int i = 0; i < kMaxStandOverlays; ++i) {
        const StandOverlay& s = g_stand_overlays[i];
        float px = 0, py = 0, tw = 0;
        if (!s.renderer || s.opacity < 0.3 || !StandScreenSpot(s, width, height, &px, &py, &tw)) {
            continue;
        }
        const StandOverlayRule& r = g_stand_overlay_rules[s.rule];
        const float half = static_cast<float>(r.hover_w * r.scale) * tw * 0.5f;
        const float top = py - static_cast<float>(r.hover_h * r.scale) * tw;
        const float bottom = py + tw * 0.08f;
        if (mouse.x < px - half || mouse.x > px + half || mouse.y < top || mouse.y > bottom) {
            continue;
        }
        float ox = 0, oy = 0, otw = 0;
        if (StandOwnerScreenSpot(s, width, height, &ox, &oy, &otw) && mouse.x > ox - otw * 0.3f &&
            mouse.x < ox + otw * 0.3f && mouse.y > oy - otw * 0.5f && mouse.y < oy + otw * 0.05f) {
            continue;
        }
        if (c.hovered < 0 || py > best) {
            c.hovered = i;
            best = py;
            c.box_x0 = px - half;
            c.box_x1 = px + half;
            c.box_y0 = top;
            c.box_y1 = bottom;
        }
    }
    if (c.hovered >= 0) {
        StandCardReadTexts(g_stand_overlays[c.hovered]);
        HookStandCardWheel(window);
        c.angle += (c.target - c.angle) * 0.22f;
        if (std::fabs(c.target - c.angle) < 0.2f) {
            c.angle = c.target;
        }
    }
}

bool StandCardVisible() {
    return g_stand_card.hovered >= 0 && g_stand_overlays[g_stand_card.hovered].renderer;
}

void DrawStandCard(int width, int height) {
    StandCardState& c = g_stand_card;
    const GameView v = GameViewBox(width, height);
    const float k = kStandCardWidthUnits * HudUnit(v) / kStandCardW;
    const float cw = kStandCardW * k, ch = kStandCardH * k;
    const float reach = (kStandDiscX + kStandPointerTip + kStandPointerW) * k;
    float x = c.box_x1 + cw * 0.02f;
    if (x + reach > v.x + v.w) {
        x = c.box_x0 - cw * 0.02f - reach;
    }
    bool any_desc = false;
    for (int j = 0; j < c.piece_count; ++j) any_desc = any_desc || c.piece_descs[j][0] != 0;
    const int read = StandSectorPiece(c, StandReadingSector(c));
    const bool plate = read >= 0 && c.piece_descs[read][0] != 0;
    const float ts = kStandPlateTextScale;
    const float plate_text_w = (kStandCardW - 2.0f * kStandPlateTextLeft) / ts;
    const int lines = plate ? DrawStandWrapped(c.piece_descs[read], 0, 0, k * ts, plate_text_w, kStandPlateLineH,
                                               kStandPlateMaxLines, false)
                            : 0;
    const float plate_h = kStandPlateDescBase + (lines - 1) * kStandPlateLineH * ts + kStandPlateBottom;
    int most_lines = 1;
    for (int j = 0; j < c.piece_count; ++j) {
        if (!c.piece_descs[j][0]) continue;
        const int n = DrawStandWrapped(c.piece_descs[j], 0, 0, k * ts, plate_text_w, kStandPlateLineH,
                                       kStandPlateMaxLines, false);
        if (n > most_lines) most_lines = n;
    }
    const float tallest =
        kStandPlateDescBase + (most_lines - 1) * kStandPlateLineH * ts + kStandPlateBottom;
    const float full_h = ch + (any_desc ? (kStandPlateGap + tallest) * k : 0.0f);
    float y = c.box_y0;
    if (y + full_h > v.y + v.h) {
        y = v.y + v.h - full_h;
    }
    if (y < v.y) {
        y = v.y;
    }
    const float dcx = x + kStandDiscX * k, dcy = y + kStandDiscY * k, ds = kStandDiscPic * k;
    StandImageTurned(FindOverlayImage("ui/TaintedMonk/disc.png"), dcx, dcy, ds, c.angle);
    for (int i = 0; i < kStandDiscSectorCount; ++i) {
        const int j = StandSectorPiece(c, i);
        const wchar_t* name = j >= 0 ? c.piece_names[j] : nullptr;
        DrawStandPieceEngraving(name, kStandDiscSectors[i], dcx, dcy, c.angle + kStandDiscStep * i, k);
    }
    OverlayImageRect(FindOverlayImage("ui/TaintedMonk/disc_pointer.png"), dcx + kStandPointerTip * k,
                     dcy - kStandPointerH * 0.5f * k, kStandPointerW * k, kStandPointerH * k, {1, 1, 1, 1});
    OverlayImageRect(FindOverlayImage("ui/TaintedMonk/slate.png"), x, y, kStandSlateW * k, ch, {1, 1, 1, 1});
    {
        const float bx0 = x + cw * kStandFigureBox[0], by0 = y + ch * kStandFigureBox[1];
        const float bw = cw * (kStandFigureBox[2] - kStandFigureBox[0]);
        const float bh = ch * (kStandFigureBox[3] - kStandFigureBox[1]);
        float fw = bw, fh = bw * kStandFigureAspect;
        if (fh > bh) {
            fh = bh;
            fw = bh / kStandFigureAspect;
        }
        float fx = bx0 + (bw - fw) * 0.5f, fy = by0 + (bh - fh) * 0.5f;
        if (c.figure_scale > 0 && c.figure_scale != 100) {
            const float s = c.figure_scale / 100.0f;
            fx += fw * kStandFigureFeet[0] * (1.0f - s);
            fy += fh * kStandFigureFeet[1] * (1.0f - s);
            fw *= s;
            fh *= s;
        }
        for (int s = 0; s < kStandFigureSlotCount; ++s) {
            const char* own = nullptr;
            for (int i = 0; i < c.pic_count; ++i) {
                if (c.pics[i].slot == s && !c.pics[i].layer) own = c.pics[i].path;
            }
            char path[64];
            if (!own && lstrcmpA(kStandFigureSlots[s], "brows") != 0) {
                wsprintfA(path, "ui/TaintedMonk/fig_%s.png", kStandFigureSlots[s]);
                own = path;
            }
            const char* sl = kStandFigureSlots[s];
            char dressed[128];
            const bool face = lstrcmpA(sl, "eyes") == 0 || lstrcmpA(sl, "brows") == 0 ||
                              lstrcmpA(sl, "mouth") == 0;
            const int look = face ? c.layer_look : c.look;
            if (own && look >= 0) {
                wsprintfA(dressed, "%s|s%d", own, look);
                own = dressed;
            }
            if (own) OverlayImageRect(FindOverlayImage(own), fx, fy, fw, fh, {1, 1, 1, 1});
        }
        for (int s = 0; s < kStandFigureSlotCount; ++s) {
            for (int i = 0; i < c.pic_count; ++i) {
                if (c.pics[i].slot == s && c.pics[i].layer) {
                    char tinted[128];
                    const char* path = c.pics[i].path;
                    if (c.layer_look >= 0) {
                        wsprintfA(tinted, "%s|s%d", path, c.layer_look);
                        path = tinted;
                    }
                    OverlayImageRect(FindOverlayImage(path), fx, fy, fw, fh, {1, 1, 1, 1});
                }
            }
        }
    }
    DrawStandName(c.name, x + kStandNameX * k, y + kStandNameBaseline * k, k, kStandNameMaxW);
    if (plate) {
        const float px = x, py = y + ch + kStandPlateGap * k;
        StandPlate9(FindOverlayImage("ui/TaintedMonk/pick_plaque.png"), px, py, cw, plate_h * k,
                    kStandPlateBorder, k);
        const char* symbol = c.piece_symbols[read];
        const wchar_t* part = StandPartWord(symbol);
        const float right = kStandCardW - kStandPlateTextLeft;
        float name_room = right - kStandPlateTextLeft;
        if (part) {
            const float word = StandTextWidth(g_stand_engrave, part, 32) * ts;
            DrawStandEngraved(part, 32, px + (right - word) * k, py + kStandPlateNameBase * k, k * ts, word / ts,
                              false);
            const float sym_x = right - word - 4.0f - kStandPlateSym;
            DrawStandSymbol(symbol, px + sym_x * k, py + (kStandPlateNameBase - 5.0f) * k, kStandPlateSym * k,
                            {1, 1, 1, 1});
            name_room = sym_x - 10.0f - kStandPlateTextLeft;
        }
        DrawStandName(c.piece_names[read], px + kStandPlateTextLeft * k, py + kStandPlateNameBase * k,
                      k * kStandPlateNameScale, name_room / kStandPlateNameScale);
        DrawStandWrapped(c.piece_descs[read], px + kStandPlateTextLeft * k, py + kStandPlateDescBase * k, k * ts,
                         plate_text_w, kStandPlateLineH, kStandPlateMaxLines);
    }
}
