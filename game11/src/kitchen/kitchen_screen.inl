constexpr float kKitchenW = 640.0f;
constexpr float kKitchenH = 480.0f;
constexpr std::uint32_t kInventoryScreenInitRva = 0x349F70;
constexpr std::uint32_t kInventoryScreenCloseRva = 0x34D9B0;
constexpr int kKitchenMaxWork = kMaxPantryItems * kMaxKitchenCooks;
constexpr int kKitchenMaxKinds = 21;
constexpr int kKitchenMaxLayers = kMaxBurgerItems + 2;
constexpr int kKitchenBunBottom = -1;
constexpr int kKitchenBunTop = -2;
constexpr float kKitchenShelfTop = 118.0f, kKitchenShelfStep = 48.0f;
const float kKitchenShelfX[3] = {33.0f, 93.0f, 153.0f};
constexpr float kKitchenBoardX = 328.0f, kKitchenBoardBase = 410.0f;
constexpr float kKitchenBunTopX = 572.0f, kKitchenBunBottomX = 490.0f, kKitchenBunY = 436.0f;
constexpr float kKitchenCloseX = 575.0f, kKitchenCloseY = 30.0f;
constexpr float kKitchenTakeX = 470.0f, kKitchenTakeY = 440.0f;
constexpr std::uint32_t kMakeItemRva = 0x2E1320;
constexpr std::uint32_t kInventoryInsertRva = 0x2E13F0;
constexpr std::uint32_t kInventoryGlobalRva = 0x13C7560;
using MakeItemFn = void*(__fastcall*)(void* unused, void* out_equipment, void* name);
using InventoryInsertFn = void(__fastcall*)(void* inventory, void* equipment, int loc, long long cat);

using InventoryScreenInitFn = void(__fastcall*)(void* screen, int loc, void* scene, void* on_close, int flag);
using InventoryScreenCloseFn = void(__fastcall*)(void** captured);
InventoryScreenInitFn g_original_inventory_init = nullptr;
InventoryScreenCloseFn g_original_inventory_close = nullptr;

enum KitchenStation { kKitchenBuild = 0, kKitchenDone };

struct KitchenWork {
    int cat;
    int item;
    int kind;
    bool used;
};

struct KitchenKind {
    char key[40];
    char pic[48];
};

struct KitchenLayer {
    int what;
    float dx;
};

struct KitchenState {
    bool open;
    int station;
    ULONGLONG open_tick, last_tick, station_tick, land_tick;
    KitchenWork work[kKitchenMaxWork];
    int work_count;
    KitchenKind kinds[kKitchenMaxKinds];
    int kind_count;
    KitchenLayer layers[kKitchenMaxLayers];
    int layer_count;
    int falling;
    float falling_x, falling_y, falling_v;
    float mx, my, press_x, press_y;
    bool down;
    int drag;
    int drag_kind;
    HWND window;
    WNDPROC previous_proc;
    float ox, oy, s;
    float dox, doy, ds;
    unsigned int texture;
    int tex_w, tex_h;
    bool copy_broken;
    void* inventory;
    const void* inventory_vtable;
    int inventory_loc;
    float bx0, by0, bx1, by1;
    bool button_down;
};
KitchenState g_kitchen = {};

void KitchenFile(char* out, const char* suffix) {
    wsprintfA(out, "%s%s", g_kitchen_rule.ui, suffix);
}

const OverlayImage* KitchenImage(const char* suffix) {
    char file[192];
    KitchenFile(file, suffix);
    return FindOverlayImage(file);
}

float KitchenPixel() {
    return static_cast<float>(g_kitchen_rule.pixel < 1 ? 1 : g_kitchen_rule.pixel);
}

float KX(float x) { return g_kitchen.dox + x * g_kitchen.ds; }
float KY(float y) { return g_kitchen.doy + y * g_kitchen.ds; }

void KitchenDrawNative(const OverlayImage* image, float x, float y, float alpha = 1.0f) {
    if (!image) {
        return;
    }
    const float p = KitchenPixel();
    x = std::floor(x / p + 0.5f) * p;
    y = std::floor(y / p + 0.5f) * p;
    OverlayImageRect(image, KX(x), KY(y), image->width * p * g_kitchen.ds, image->height * p * g_kitchen.ds,
                     {1.0f, 1.0f, 1.0f, alpha});
}

void KitchenDrawFoot(const OverlayImage* image, float x, float bottom, float alpha = 1.0f) {
    if (image) {
        const float p = KitchenPixel();
        KitchenDrawNative(image, x - image->width * p * 0.5f, bottom - image->height * p, alpha);
    }
}

void KitchenDrawMid(const OverlayImage* image, float x, float y, float alpha = 1.0f) {
    if (image) {
        const float p = KitchenPixel();
        KitchenDrawNative(image, x - image->width * p * 0.5f, y - image->height * p * 0.5f, alpha);
    }
}

void KitchenRect(float x, float y, float w, float h, OverlayColor c) {
    OverlayQuad(KX(x), KY(y), c, KX(x + w), KY(y), c, KX(x + w), KY(y + h), c, KX(x), KY(y + h), c);
}

void KitchenDrawCount(int value, float x, float y) {
    const OverlayImage* font = KitchenImage("_px_digits.png");
    if (!font || font->width <= 0) {
        return;
    }
    const float p = KitchenPixel();
    const int cells = 11;
    const float cw = static_cast<float>(font->width / cells);
    char text[12];
    wsprintfA(text, "x%d", value);
    const int n = lstrlenA(text);
    x = std::floor(x / p + 0.5f) * p - n * (cw - 1.0f) * p;
    y = std::floor(y / p + 0.5f) * p;
    for (int i = 0; i < n; ++i) {
        const int cell = text[i] == 'x' ? 10 : text[i] - '0';
        OverlayImagePart(font, cell * cw / font->width, 0.0f, (cell + 1) * cw / font->width, 1.0f,
                         KX(x), KY(y), cw * p * g_kitchen.ds, font->height * p * g_kitchen.ds,
                         {1.0f, 1.0f, 1.0f, 1.0f});
        x += (cw - 1.0f) * p;
    }
}

const OverlayImage* KitchenKindImage(int kind) {
    return kind >= 0 && kind < g_kitchen.kind_count ? KitchenImage(g_kitchen.kinds[kind].pic) : nullptr;
}

const OverlayImage* KitchenKindBigImage(int kind) {
    if (kind < 0 || kind >= g_kitchen.kind_count) return nullptr;
    char big[64];
    wsprintfA(big, "_px_big_%s", g_kitchen.kinds[kind].pic + 8);
    const OverlayImage* image = KitchenImage(big);
    return image ? image : KitchenKindImage(kind);
}

const OverlayImage* KitchenWhatImage(int what) {
    if (what == kKitchenBunBottom) return KitchenImage("_px_big_bun_bottom.png");
    if (what == kKitchenBunTop) return KitchenImage("_px_big_bun_top.png");
    return what >= 0 && what < g_kitchen.work_count ? KitchenKindBigImage(g_kitchen.work[what].kind) : nullptr;
}

int KitchenKindLeft(int kind) {
    int n = 0;
    for (int i = 0; i < g_kitchen.work_count; ++i) {
        n += g_kitchen.work[i].kind == kind && !g_kitchen.work[i].used ? 1 : 0;
    }
    return n;
}

int KitchenTakeKind(int kind) {
    for (int i = 0; i < g_kitchen.work_count; ++i) {
        if (g_kitchen.work[i].kind == kind && !g_kitchen.work[i].used) {
            g_kitchen.work[i].used = true;
            return i;
        }
    }
    return -1;
}

void KitchenFillShelves() {
    KitchenState& k = g_kitchen;
    k.work_count = 0;
    k.kind_count = 0;
    if (!LoadPantry()) {
        return;
    }
    for (int c = 0; c < g_kitchen_cook_count; ++c) {
        for (int p = 0; p < g_pantry_count; ++p) {
            const PantryCat& cat = g_pantry[p];
            if (cat.cat_id != g_kitchen_cooks[c]) continue;
            for (int i = 0; i < cat.count && k.work_count < kKitchenMaxWork; ++i) {
                int kind = -1;
                for (int j = 0; j < k.kind_count && kind < 0; ++j) {
                    if (TextEquals(k.kinds[j].key, cat.items[i].key)) kind = j;
                }
                if (kind < 0) {
                    const char* pic = KitchenFoodPic(cat.items[i].key);
                    if (!pic || k.kind_count >= kKitchenMaxKinds) continue;
                    kind = k.kind_count++;
                    lstrcpynA(k.kinds[kind].key, cat.items[i].key, sizeof(k.kinds[kind].key));
                    wsprintfA(k.kinds[kind].pic, "_px_ing_%s.png", pic);
                }
                KitchenWork& w = k.work[k.work_count++];
                w.cat = p;
                w.item = i;
                w.kind = kind;
                w.used = false;
            }
        }
    }
}

void KitchenOpen() {
    KitchenState& k = g_kitchen;
    k.open = true;
    k.station = kKitchenBuild;
    k.open_tick = k.last_tick = k.station_tick = GetTickCount64();
    k.layer_count = 0;
    k.falling = 0;
    k.drag = 0;
    k.down = false;
    KitchenFillShelves();
}

void KitchenClose() {
    KitchenState& k = g_kitchen;
    for (int i = 0; i < k.work_count; ++i) k.work[i].used = false;
    k.layer_count = 0;
    k.falling = 0;
    k.open = false;
}

float KitchenThick(int what) {
    const OverlayImage* image = KitchenWhatImage(what);
    return image ? image->height * KitchenPixel() * 0.33f : 12.0f;
}

float KitchenStackTop() {
    float y = kKitchenBoardBase;
    for (int i = 0; i < g_kitchen.layer_count; ++i) y -= KitchenThick(g_kitchen.layers[i].what);
    return y;
}

void KitchenLand() {
    KitchenState& k = g_kitchen;
    const int what = k.falling - 3;
    k.falling = 0;
    if (k.layer_count >= kKitchenMaxLayers) {
        if (what >= 0) k.work[what].used = false;
        return;
    }
    KitchenLayer& l = k.layers[k.layer_count++];
    l.what = what;
    l.dx = k.falling_x - kKitchenBoardX;
    l.dx = l.dx < -80.0f ? -80.0f : (l.dx > 80.0f ? 80.0f : l.dx);
    k.land_tick = GetTickCount64();
    if (what == kKitchenBunTop) {
        k.station = kKitchenDone;
        k.station_tick = GetTickCount64() + 500;
    }
}

void KitchenDrawBurger(float cx, float base, float alpha) {
    const KitchenState& k = g_kitchen;
    float y = base;
    for (int i = 0; i < k.layer_count; ++i) {
        KitchenDrawFoot(KitchenWhatImage(k.layers[i].what), cx + k.layers[i].dx, y, alpha);
        y -= KitchenThick(k.layers[i].what);
    }
}

bool KitchenNear(float x, float y, float cx, float cy, float rx, float ry) {
    return std::fabs(x - cx) <= rx && std::fabs(y - cy) <= ry;
}

bool KitchenOnTake(float x, float y) {
    const OverlayImage* b = KitchenImage("_px_btn_take.png");
    const float p = KitchenPixel();
    return b && KitchenNear(x, y, kKitchenTakeX, kKitchenTakeY, b->width * p * 0.5f, b->height * p * 0.5f);
}

bool KitchenHasBottomBun() {
    for (int i = 0; i < g_kitchen.layer_count; ++i) {
        if (g_kitchen.layers[i].what == kKitchenBunBottom) return true;
    }
    return g_kitchen.falling == kKitchenBunBottom + 3;
}

int KitchenIngredientCount();

bool KitchenBurgerFull() {
    return KitchenIngredientCount() + (g_kitchen.falling >= 3 ? 1 : 0) >= kMaxBurgerItems;
}

int KitchenIngredientCount() {
    int n = 0;
    for (int i = 0; i < g_kitchen.layer_count; ++i) n += g_kitchen.layers[i].what >= 0 ? 1 : 0;
    return n;
}

bool KitchenGiveItem(int id) {
    if (!g_kitchen_rule.item[0] || !g_string_assign || !g_game_string_destroy || !g_game_base ||
        !IsReadableAddress(reinterpret_cast<void*>(g_game_base + kInventoryGlobalRva), sizeof(void*))) {
        return false;
    }
    void* inventory = *reinterpret_cast<void**>(g_game_base + kInventoryGlobalRva);
    if (!inventory || !IsReadableAddress(inventory, 0x40)) {
        return false;
    }
    alignas(16) unsigned char equipment[0x80] = {};
    GameString name;
    MemoryZeroBytes(&name, sizeof(name));
    name.capacity = 15;
    g_string_assign(&name, g_kitchen_rule.item, StringLength(g_kitchen_rule.item));
    auto make = reinterpret_cast<MakeItemFn>(g_game_base + kMakeItemRva);
    auto insert = reinterpret_cast<InventoryInsertFn>(g_game_base + kInventoryInsertRva);
    make(nullptr, equipment, &name);
    *reinterpret_cast<int*>(equipment + kEquipmentAuxOffset) = id;
    insert(inventory, equipment, 0, -1);
    g_game_string_destroy(equipment + 0x08);
    g_game_string_destroy(equipment + 0x28);
    return true;
}

void KitchenTake() {
    KitchenState& k = g_kitchen;
    PantryItem items[kMaxBurgerItems];
    int count = 0;
    int tier = 1;
    for (int i = 0; i < k.layer_count && count < kMaxBurgerItems; ++i) {
        const int what = k.layers[i].what;
        if (what < 0) continue;
        const KitchenWork& w = k.work[what];
        items[count++] = g_pantry[w.cat].items[w.item];
        for (int c = 0; c < g_kitchen_cook_count; ++c) {
            if (g_kitchen_cooks[c] == g_pantry[w.cat].cat_id && g_kitchen_cook_tier[c] > tier) {
                tier = static_cast<int>(g_kitchen_cook_tier[c]);
            }
        }
    }
    if (count == 0) {
        return;
    }
    for (int pass = kMaxPantryItems - 1; pass >= 0; --pass) {
        for (int i = 0; i < k.work_count; ++i) {
            const KitchenWork& w = k.work[i];
            if (!w.used || w.item != pass) continue;
            bool layered = false;
            for (int l = 0; l < k.layer_count; ++l) layered = layered || k.layers[l].what == i;
            if (!layered) continue;
            PantryCat& cat = g_pantry[w.cat];
            for (int j = w.item + 1; j < cat.count; ++j) cat.items[j - 1] = cat.items[j];
            --cat.count;
        }
    }
    const int id = KitchenAddBurger(items, count, tier);
    if (!id || !KitchenGiveItem(id)) {
        Log(kOwner, "kitchen: the burger item could not be made");
    }
    k.layer_count = 0;
    k.open = false;
}

bool KitchenOnClose(float x, float y) {
    const OverlayImage* b = KitchenImage("_px_btn_close.png");
    const float p = KitchenPixel();
    return b && KitchenNear(x, y, kKitchenCloseX, kKitchenCloseY, b->width * p * 0.5f, b->height * p * 0.5f);
}

void KitchenPress(float x, float y) {
    KitchenState& k = g_kitchen;
    k.down = true;
    k.press_x = x;
    k.press_y = y;
    k.drag = 0;
    if (k.station != kKitchenBuild || k.falling) {
        return;
    }
    for (int kind = 0; kind < k.kind_count; ++kind) {
        const float sx = kKitchenShelfX[kind % 3], sy = kKitchenShelfTop + (kind / 3) * kKitchenShelfStep;
        if (KitchenNear(x, y, sx, sy - 16.0f, 28.0f, 22.0f) && KitchenKindLeft(kind) > 0) {
            k.drag = 3;
            k.drag_kind = kind;
            return;
        }
    }
    if (KitchenNear(x, y, kKitchenBunBottomX, kKitchenBunY - 18.0f, 40.0f, 24.0f)) {
        k.drag = kKitchenBunBottom + 3;
    } else if (KitchenNear(x, y, kKitchenBunTopX, kKitchenBunY - 22.0f, 40.0f, 28.0f)) {
        k.drag = kKitchenBunTop + 3;
    }
}

void KitchenRelease(float x, float y) {
    KitchenState& k = g_kitchen;
    k.down = false;
    if (k.drag == 0) {
        if (KitchenOnClose(x, y)) {
            KitchenClose();
        } else if (k.station == kKitchenDone && GetTickCount64() >= k.station_tick && KitchenIngredientCount() > 0 &&
                   KitchenOnTake(x, y)) {
            KitchenTake();
        }
        return;
    }
    const int drag = k.drag;
    k.drag = 0;
    if (k.station != kKitchenBuild || x < 190.0f || x > 470.0f || y > 470.0f) {
        return;
    }
    if (drag == 3 && KitchenBurgerFull()) {
        return;
    }
    if (drag == kKitchenBunBottom + 3 && KitchenHasBottomBun()) {
        return;
    }
    int what = drag - 3;
    if (drag == 3) {
        what = KitchenTakeKind(k.drag_kind);
        if (what < 0) return;
    }
    k.falling = what + 3;
    k.falling_x = x;
    k.falling_y = y;
    k.falling_v = 0.0f;
}

bool KitchenVisible() {
    return g_kitchen.open;
}

bool KitchenButtonVisible() {
    KitchenState& k = g_kitchen;
    if (!g_kitchen_rule_on || !k.inventory || k.inventory_loc != 0 || CombatScreenUp()) {
        return false;
    }
    if (!IsReadableAddress(k.inventory, sizeof(void*)) ||
        *reinterpret_cast<const void* const*>(k.inventory) != k.inventory_vtable) {
        k.inventory = nullptr;
        return false;
    }
    return LoadPantry() && g_kitchen_cook_count > 0;
}

bool KitchenOnButton(int x, int y) {
    const KitchenState& k = g_kitchen;
    return k.bx1 > k.bx0 && x >= k.bx0 && x < k.bx1 && y >= k.by0 && y < k.by1;
}

LRESULT CALLBACK KitchenWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    KitchenState& k = g_kitchen;
    const int wx = static_cast<short>(LOWORD(l)), wy = static_cast<short>(HIWORD(l));
    if (k.open && k.s > 0.0f) {
        const float x = (wx - k.ox) / k.s;
        const float y = (wy - k.oy) / k.s;
        switch (message) {
            case WM_MOUSEMOVE:
                k.mx = x;
                k.my = y;
                return 0;
            case WM_LBUTTONDOWN:
                k.mx = x;
                k.my = y;
                KitchenPress(x, y);
                return 0;
            case WM_LBUTTONUP:
                k.mx = x;
                k.my = y;
                KitchenRelease(x, y);
                return 0;
            case WM_KEYDOWN:
                if (w == VK_ESCAPE) KitchenClose();
                return 0;
            case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
            case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MOUSEWHEEL:
            case WM_KEYUP: case WM_CHAR: case WM_SYSKEYDOWN: case WM_SYSKEYUP:
                return 0;
            default:
                break;
        }
    } else if ((message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_LBUTTONDBLCLK) &&
               KitchenButtonVisible()) {
        if (KitchenOnButton(wx, wy)) {
            if (message == WM_LBUTTONDOWN) {
                k.button_down = true;
            } else if (message == WM_LBUTTONUP && k.button_down) {
                k.button_down = false;
                KitchenOpen();
            }
            return 0;
        }
        k.button_down = false;
    }
    return CallWindowProcW(k.previous_proc, window, message, w, l);
}

void PollKitchen(HDC dc) {
    KitchenState& k = g_kitchen;
    if (!g_kitchen_rule_on || (!k.open && !k.inventory)) {
        return;
    }
    HWND window = WindowFromDC(dc);
    if (window && !k.window) {
        k.previous_proc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&KitchenWndProc)));
        if (k.previous_proc) {
            k.window = window;
        }
    }
    if (k.open && CombatScreenUp()) {
        KitchenClose();
    }
    const ULONGLONG now = GetTickCount64();
    float dt = static_cast<float>(now - k.last_tick);
    dt = dt > 100.0f ? 100.0f : dt;
    k.last_tick = now;
    if (k.open && k.falling) {
        k.falling_v += dt * 0.004f;
        k.falling_y += k.falling_v * dt;
        if (k.falling_y >= KitchenStackTop()) {
            KitchenLand();
        }
    }
}

void __fastcall Hook_InventoryScreenInit(void* screen, int loc, void* scene, void* on_close, int flag) {
    if (g_original_inventory_init) {
        g_original_inventory_init(screen, loc, scene, on_close, flag);
    }
    if (screen && IsReadableAddress(screen, sizeof(void*))) {
        g_kitchen.inventory = screen;
        g_kitchen.inventory_vtable = *reinterpret_cast<const void* const*>(screen);
        g_kitchen.inventory_loc = loc;
    }
}

void __fastcall Hook_InventoryScreenClose(void** captured) {
    void* screen = captured && IsReadableAddress(captured, sizeof(void*)) ? *captured : nullptr;
    if (g_original_inventory_close) {
        g_original_inventory_close(captured);
    }
    if (screen && screen == g_kitchen.inventory) {
        g_kitchen.inventory = nullptr;
        if (g_kitchen.open) {
            KitchenClose();
        }
    }
}

void KitchenDrawShelf(float y) {
    const OverlayColor top = {0.42f, 0.42f, 0.44f, 1.0f}, front = {0.2f, 0.2f, 0.22f, 1.0f};
    OverlayQuad(KX(0.0f), KY(y - 6.0f), top, KX(182.0f), KY(y - 3.0f), top, KX(188.0f), KY(y + 3.0f), top,
                KX(0.0f), KY(y + 3.0f), top);
    OverlayQuad(KX(0.0f), KY(y + 3.0f), front, KX(188.0f), KY(y + 3.0f), front, KX(188.0f), KY(y + 9.0f), front,
                KX(0.0f), KY(y + 9.0f), front);
}

void KitchenDrawBuild() {
    const KitchenState& k = g_kitchen;
    KitchenDrawNative(KitchenImage("_px_build.png"), 0.0f, 0.0f);
    const int rows = k.kind_count > 0 ? (k.kind_count + 2) / 3 : 1;
    for (int row = 0; row < rows; ++row) {
        KitchenDrawShelf(kKitchenShelfTop + row * kKitchenShelfStep);
    }
    for (int kind = 0; kind < k.kind_count; ++kind) {
        const int left = KitchenKindLeft(kind);
        const float sx = kKitchenShelfX[kind % 3], sy = kKitchenShelfTop + (kind / 3) * kKitchenShelfStep;
        KitchenDrawFoot(KitchenKindImage(kind), sx, sy, left > 0 && !KitchenBurgerFull() ? 1.0f : 0.35f);
        KitchenDrawCount(left, sx + 28.0f, sy - 9.0f);
    }
    KitchenDrawFoot(KitchenImage("_px_ing_bun_bottom.png"), kKitchenBunBottomX, kKitchenBunY);
    KitchenDrawFoot(KitchenImage("_px_ing_bun_top.png"), kKitchenBunTopX, kKitchenBunY);
    KitchenDrawBurger(kKitchenBoardX, kKitchenBoardBase, 1.0f);
    if (k.falling) {
        KitchenDrawFoot(KitchenWhatImage(k.falling - 3), k.falling_x, k.falling_y);
    }
    KitchenDrawMid(KitchenImage("_px_btn_close.png"), kKitchenCloseX, kKitchenCloseY);
    if (k.down && k.drag) {
        const OverlayImage* held = k.drag == 3 ? KitchenKindBigImage(k.drag_kind) : KitchenWhatImage(k.drag - 3);
        KitchenDrawMid(held, k.mx, k.my);
    }
}

void KitchenDrawDone(ULONGLONG now) {
    const KitchenState& k = g_kitchen;
    if (now < k.station_tick) {
        KitchenDrawBuild();
        return;
    }
    KitchenDrawNative(KitchenImage("_px_serve.png"), 0.0f, 0.0f);
    KitchenDrawBurger(330.0f, 360.0f, 1.0f);
    const OverlayColor panel = {0.08f, 0.06f, 0.05f, 0.82f};
    KitchenRect(24.0f, 36.0f, 222.0f, 210.0f, panel);
    int counts[kKitchenMaxKinds] = {};
    for (int i = 0; i < k.layer_count; ++i) {
        const int what = k.layers[i].what;
        if (what >= 0) ++counts[k.work[what].kind];
    }
    int slot = 0;
    for (int kind = 0; kind < k.kind_count; ++kind) {
        if (!counts[kind]) continue;
        const float x = 60.0f + (slot % 3) * 72.0f, y = 90.0f + (slot / 3) * 56.0f;
        KitchenDrawFoot(KitchenKindImage(kind), x, y);
        KitchenDrawCount(counts[kind], x + 32.0f, y - 9.0f);
        ++slot;
    }
    if (KitchenIngredientCount() > 0) {
        KitchenDrawMid(KitchenImage("_px_btn_take.png"), kKitchenTakeX, kKitchenTakeY);
    }
    KitchenDrawMid(KitchenImage("_px_btn_close.png"), kKitchenCloseX, kKitchenCloseY);
}

void KitchenDrawStation(ULONGLONG now) {
    if (g_kitchen.station == kKitchenBuild) {
        KitchenDrawBuild();
    } else {
        KitchenDrawDone(now);
    }
}

using KitchenCopyTexFn = void(WINAPI*)(unsigned int, int, int, int, int, int, int, int);
using KitchenBindFramebufferFn = void(WINAPI*)(unsigned int, unsigned int);
KitchenCopyTexFn g_kitchen_copy = nullptr;
KitchenBindFramebufferFn g_kitchen_bind_fb = nullptr;
bool g_kitchen_gl_tried = false;

bool KitchenCaptureDraft(int height, int x, int y, int w, int h) {
    KitchenState& k = g_kitchen;
    if (!g_kitchen_gl_tried) {
        g_kitchen_gl_tried = true;
        HMODULE gl = GetModuleHandleA("opengl32.dll");
        if (gl) {
            g_kitchen_copy = reinterpret_cast<KitchenCopyTexFn>(GetProcAddress(gl, "glCopyTexSubImage2D"));
            auto wgl = reinterpret_cast<WglGetProcAddressFn>(GetProcAddress(gl, "wglGetProcAddress"));
            if (wgl) g_kitchen_bind_fb = reinterpret_cast<KitchenBindFramebufferFn>(wgl("glBindFramebuffer"));
        }
    }
    if (k.copy_broken || !g_kitchen_copy || w <= 0 || h <= 0) {
        return false;
    }
    FlushOverlayShapes();
    for (int i = 0; i < 16 && g_sh.get_error() != 0; ++i) {
    }
    if (!k.texture) {
        g_sh.gen_textures(1, &k.texture);
    }
    g_sh.bind_texture(kGlTexture2D, k.texture);
    if (k.tex_w != w || k.tex_h != h) {
        g_sh.tex_parameteri(kGlTexture2D, 0x2801, 0x2600);
        g_sh.tex_parameteri(kGlTexture2D, 0x2800, 0x2600);
        g_sh.tex_parameteri(kGlTexture2D, 0x2802, 0x812F);
        g_sh.tex_parameteri(kGlTexture2D, 0x2803, 0x812F);
        g_sh.tex_image_2d(kGlTexture2D, 0, 0x8058, w, h, 0, 0x1908, 0x1401, nullptr);
        k.tex_w = w;
        k.tex_h = h;
    }
    int read_fb = 0, draw_fb = 0;
    g_gl.get_integerv(kGlReadFramebufferBinding, &read_fb);
    g_gl.get_integerv(kGlDrawFramebufferBinding, &draw_fb);
    const bool rebind = read_fb != draw_fb && g_kitchen_bind_fb;
    if (rebind) g_kitchen_bind_fb(kGlReadFramebuffer, static_cast<unsigned int>(draw_fb));
    g_kitchen_copy(kGlTexture2D, 0, 0, 0, x, height - (y + h), w, h);
    if (rebind) g_kitchen_bind_fb(kGlReadFramebuffer, static_cast<unsigned int>(read_fb));
    g_sh.bind_texture(kGlTexture2D, g_overlay_batch_texture);
    const unsigned int error = g_sh.get_error();
    if (error) {
        k.copy_broken = true;
        char text[128];
        wsprintfA(text, "kitchen: frame copy failed (GL error 0x%X), drawn sharp", error);
        Log(kOwner, text);
        return false;
    }
    return true;
}

void KitchenDrawBorder(float x0, float y0, float x1, float y1, float u) {
    const OverlayColor dark = {0.07f, 0.06f, 0.06f, 1.0f}, steel = {0.36f, 0.36f, 0.38f, 1.0f},
                       light = {0.52f, 0.52f, 0.54f, 1.0f}, rivet = {0.62f, 0.62f, 0.63f, 1.0f};
    auto box = [](float a, float b, float c, float d, OverlayColor col) {
        OverlayQuad(a, b, col, c, b, col, c, d, col, a, d, col);
    };
    box(x0 - 4 * u, y0 - 4 * u, x1 + 4 * u, y1 + 4 * u, dark);
    box(x0 - 3 * u, y0 - 3 * u, x1 + 3 * u, y1 + 3 * u, steel);
    box(x0 - 3 * u, y0 - 3 * u, x1 + 3 * u, y0 - 2 * u, light);
    box(x0 - 1 * u, y0 - 1 * u, x1 + 1 * u, y1 + 1 * u, dark);
    for (int i = 0; i < 4; ++i) {
        const float rx = i % 2 ? x1 + 1.5f * u : x0 - 2.5f * u;
        const float ry = i / 2 ? y1 + 1.5f * u : y0 - 2.5f * u;
        box(rx, ry, rx + u, ry + u, rivet);
    }
}

int KitchenUp(int width, int height) {
    const float p = KitchenPixel();
    const int dw = static_cast<int>(kKitchenW / p + 0.999f), dh = static_cast<int>(kKitchenH / p + 0.999f);
    const int up = static_cast<int>(std::fmin(width * 0.94f / dw, height * 0.94f / dh));
    return up < 1 ? 1 : up;
}

void DrawKitchen(int width, int height) {
    KitchenState& k = g_kitchen;
    const ULONGLONG now = GetTickCount64();
    const OverlayColor dim = {0.0f, 0.0f, 0.0f, 0.72f};
    const float W = static_cast<float>(width), H = static_cast<float>(height);
    const float p = KitchenPixel();
    const int dw = static_cast<int>(kKitchenW / p + 0.999f), dh = static_cast<int>(kKitchenH / p + 0.999f);
    const int up = KitchenUp(width, height);
    k.s = static_cast<float>(up) / p;
    k.ox = std::floor((W - dw * up) * 0.5f);
    k.oy = std::floor((H - dh * up) * 0.5f);
    bool crunchy = p > 1.0f && !k.copy_broken && !SwfUiActive();
    if (crunchy) {
        k.ds = 1.0f / p;
        k.dox = k.ox;
        k.doy = k.oy;
        KitchenDrawStation(now);
        crunchy = KitchenCaptureDraft(height, static_cast<int>(k.ox), static_cast<int>(k.oy), dw, dh);
    }
    OverlayQuad(0.0f, 0.0f, dim, W, 0.0f, dim, W, H, dim, 0.0f, H, dim);
    KitchenDrawBorder(k.ox, k.oy, k.ox + dw * up, k.oy + dh * up, static_cast<float>(up));
    if (crunchy) {
        const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
        const float x0 = k.ox, y0 = k.oy, x1 = k.ox + dw * up, y1 = k.oy + dh * up;
        OverlayTexturedTriangle(k.texture, {x0, y0, 0.0f, 1.0f, white}, {x1, y0, 1.0f, 1.0f, white},
                                {x1, y1, 1.0f, 0.0f, white});
        OverlayTexturedTriangle(k.texture, {x0, y0, 0.0f, 1.0f, white}, {x1, y1, 1.0f, 0.0f, white},
                                {x0, y1, 0.0f, 0.0f, white});
        return;
    }
    k.ds = k.s;
    k.dox = k.ox;
    k.doy = k.oy;
    KitchenDrawStation(now);
}

void DrawKitchenButton(int width, int height) {
    KitchenState& k = g_kitchen;
    const OverlayImage* image = KitchenImage("_px_btn_kitchen.png");
    if (!image) {
        k.bx1 = k.bx0 = 0.0f;
        return;
    }
    const int half = KitchenUp(width, height) / 2;
    const float up = static_cast<float>(half < 2 ? 2 : half);
    const float w = image->width * up, h = image->height * up;
    k.bx0 = std::floor(width * g_kitchen_rule.button_x / 1000.0f);
    k.by0 = std::floor(height * g_kitchen_rule.button_y / 1000.0f);
    k.bx1 = k.bx0 + w;
    k.by1 = k.by0 + h;
    OverlayImageRect(image, k.bx0, k.by0, w, h, {1.0f, 1.0f, 1.0f, 1.0f});
}
