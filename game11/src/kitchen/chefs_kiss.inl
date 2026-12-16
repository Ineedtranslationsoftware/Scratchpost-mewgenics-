constexpr std::uint32_t kTacticsRemoveFromBoardRva = 0x832B80;
constexpr int kMaxPantryItems = 96;
constexpr int kMaxPantryCats = 64;
constexpr int kMaxPantryPending = 64;
constexpr int kMaxKitchenCooks = 4;
constexpr int kMaxKitchenFoods = 40;
constexpr int kMaxKitchenEffects = 24;
constexpr int kMaxBurgers = 64;
constexpr int kMaxBurgerItems = 16;

using TacticsRemoveFromBoardFn = void(__fastcall*)(void* tactics, unsigned char keep);

struct KitchenRule {
    char passive[kIdBufSize];
    int hunger;
    char hunger_words[96];
    int max;
    int pixel;
    char ui[96];
    int button_x, button_y;
    char item[kIdBufSize];
    char eat[kIdBufSize];
    char desc_mark[48];
    char desc_head[32];
    char bonus2[48];
};
KitchenRule g_kitchen_rule = {};
bool g_kitchen_rule_on = false;

struct PantryItem {
    char key[40];
    int stacks;
};

struct PantryCat {
    long long cat_id;
    int count;
    PantryItem items[kMaxPantryItems];
};
PantryCat* g_pantry = nullptr;
int g_pantry_count = 0;
char g_pantry_path[MAX_PATH * 2] = {};

struct PantryPending {
    long long cat_id;
    void* battle;
    PantryItem item;
};
PantryPending g_pantry_pending[kMaxPantryPending] = {};
int g_pantry_pending_count = 0;

long long g_kitchen_cooks[kMaxKitchenCooks] = {};
int g_kitchen_cook_count = 0;
void* g_kitchen_cooks_battle = nullptr;

long long g_kitchen_cook_tier[kMaxKitchenCooks] = {};

struct KitchenFood {
    char key[40];
    char pic[32];
    char eat[96];
};
KitchenFood g_kitchen_foods[kMaxKitchenFoods] = {};
int g_kitchen_food_count = 0;

struct KitchenEffect {
    char effect[32];
    char text[80];
};
KitchenEffect g_kitchen_effects[kMaxKitchenEffects] = {};
int g_kitchen_effect_count = 0;

struct KitchenBurger {
    int id;
    int tier;
    int count;
    PantryItem items[kMaxBurgerItems];
};
KitchenBurger g_burgers[kMaxBurgers] = {};
int g_burger_count = 0;
int g_burger_next = 1;

void BuildKitchenRules() {
    g_kitchen_rule_on = false;
    g_kitchen_food_count = 0;
    g_kitchen_effect_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "kitchen_food") && g_kitchen_food_count < kMaxKitchenFoods) {
            KitchenFood& food = g_kitchen_foods[g_kitchen_food_count];
            food = {};
            CopyRuleText(food.key, sizeof(food.key), rule.passive);
            GetRuleArg(rule.args, "eat", food.eat, sizeof(food.eat));
            if (GetRuleArg(rule.args, "pic", food.pic, sizeof(food.pic)) && food.pic[0]) {
                ++g_kitchen_food_count;
            }
            continue;
        }
        if (TextEquals(rule.type, "kitchen_effect") && g_kitchen_effect_count < kMaxKitchenEffects) {
            KitchenEffect& effect = g_kitchen_effects[g_kitchen_effect_count];
            effect = {};
            CopyRuleText(effect.effect, sizeof(effect.effect), rule.passive);
            if (GetRuleArg(rule.args, "text", effect.text, sizeof(effect.text))) {
                for (char* c = effect.text; *c; ++c) {
                    if (*c == '_') *c = ' ';
                }
                ++g_kitchen_effect_count;
            }
            continue;
        }
        if (!TextEquals(rule.type, "kitchen") || g_kitchen_rule_on) {
            continue;
        }
        KitchenRule& out = g_kitchen_rule;
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        out.hunger = RuleArgInt(rule.args, "hunger", 0);
        GetRuleArg(rule.args, "hunger_words", out.hunger_words, sizeof(out.hunger_words));
        out.max = RuleArgInt(rule.args, "max", 60);
        out.max = out.max < 1 ? 1 : (out.max > kMaxPantryItems ? kMaxPantryItems : out.max);
        out.pixel = RuleArgInt(rule.args, "pixel", 3);
        GetRuleArg(rule.args, "ui", out.ui, sizeof(out.ui));
        out.button_x = RuleArgInt(rule.args, "button_x", 20);
        out.button_y = RuleArgInt(rule.args, "button_y", 20);
        GetRuleArg(rule.args, "item", out.item, sizeof(out.item));
        GetRuleArg(rule.args, "eat", out.eat, sizeof(out.eat));
        if (!GetRuleArg(rule.args, "desc_mark", out.desc_mark, sizeof(out.desc_mark))) {
            lstrcpyA(out.desc_mark, "A_burger.");
        }
        for (char* c = out.desc_mark; *c; ++c) {
            if (*c == '_') *c = ' ';
        }
        GetRuleArg(rule.args, "bonus2", out.bonus2, sizeof(out.bonus2));
        if (!GetRuleArg(rule.args, "desc_head", out.desc_head, sizeof(out.desc_head))) {
            lstrcpyA(out.desc_head, "Use:");
        }
        for (char* c = out.desc_head; *c; ++c) {
            if (*c == '_') *c = ' ';
        }
        g_kitchen_rule_on = true;
    }
}

const KitchenFood* KitchenFoodFor(const char* key) {
    const KitchenFood* any = nullptr;
    for (int i = 0; i < g_kitchen_food_count; ++i) {
        if (TextEquals(g_kitchen_foods[i].key, key)) return &g_kitchen_foods[i];
        if (TextEquals(g_kitchen_foods[i].key, "*")) any = &g_kitchen_foods[i];
    }
    return any;
}

const char* KitchenFoodPic(const char* key) {
    const KitchenFood* food = KitchenFoodFor(key);
    return food ? food->pic : nullptr;
}

int KitchenOwnerTier(void* character) {
    int level = 0;
    if (!g_kitchen_rule_on || !character ||
        !CharacterHasPassive(character, g_kitchen_rule.passive, &level)) {
        return 0;
    }
    return level < 1 ? 1 : level;
}

bool PantryPath(char* out, int cap) {
    char path[MAX_PATH * 2];
    if (!CardSavePath(path, sizeof(path))) {
        return false;
    }
    const int n = lstrlenA(path);
    const int suffix = lstrlenA(".reat_cards");
    if (n <= suffix || lstrcmpiA(path + n - suffix, ".reat_cards") != 0 || n + 2 >= cap) {
        return false;
    }
    lstrcpyA(path + n - suffix, ".reat_pantry");
    lstrcpynA(out, path, cap);
    return true;
}

bool LoadPantry() {
    char path[MAX_PATH * 2];
    if (!PantryPath(path, sizeof(path))) {
        return false;
    }
    if (!g_pantry) {
        g_pantry = static_cast<PantryCat*>(
            HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(PantryCat) * kMaxPantryCats));
        if (!g_pantry) return false;
    }
    if (lstrcmpiA(path, g_pantry_path) == 0) {
        return true;
    }
    lstrcpyA(g_pantry_path, path);
    g_pantry_count = 0;
    g_kitchen_cook_count = 0;
    g_burger_count = 0;
    g_burger_next = 1;
    char* text = ReadCardFile(path);
    for (char* line = text; line && *line && g_pantry_count < kMaxPantryCats;) {
        char* end = line;
        while (*end && *end != '\n') ++end;
        const char next = *end;
        *end = 0;
        if (MemoryEquals(line, "cooks", 5)) {
            g_kitchen_cook_count = 0;
            for (const char* p = line + 5; *p && g_kitchen_cook_count < kMaxKitchenCooks;) {
                while (*p == ' ' || *p == '\r') ++p;
                long long v = 0;
                while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
                int tier = 1;
                if (*p == '*') {
                    ++p;
                    tier = 0;
                    while (*p >= '0' && *p <= '9') tier = tier * 10 + (*p++ - '0');
                }
                if (v) {
                    g_kitchen_cook_tier[g_kitchen_cook_count] = tier;
                    g_kitchen_cooks[g_kitchen_cook_count++] = v;
                }
                while (*p && *p != ' ') ++p;
            }
            if (!next) break;
            line = end + 1;
            continue;
        }
        if (MemoryEquals(line, "burger_next ", 12)) {
            int v = 0;
            for (const char* d = line + 12; *d >= '0' && *d <= '9'; ++d) v = v * 10 + (*d - '0');
            g_burger_next = v > g_burger_next ? v : g_burger_next;
            if (!next) break;
            line = end + 1;
            continue;
        }
        if (MemoryEquals(line, "burger ", 7)) {
            if (g_burger_count < kMaxBurgers) {
                KitchenBurger& b = g_burgers[g_burger_count];
                b = {};
                int field = 0;
                for (char* p = line + 7; *p;) {
                    while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
                    char* word = p;
                    while (*p && *p != ' ' && *p != '\t' && *p != '\r') ++p;
                    const char saved = *p;
                    *p = 0;
                    if (word[0]) {
                        int v = 0;
                        if (field == 0 || field == 1) {
                            for (const char* d = word; *d >= '0' && *d <= '9'; ++d) v = v * 10 + (*d - '0');
                            (field == 0 ? b.id : b.tier) = v;
                        } else if (b.count < kMaxBurgerItems) {
                            char* colon = word;
                            while (*colon && *colon != ':') ++colon;
                            PantryItem& item = b.items[b.count];
                            item.stacks = 0;
                            if (*colon == ':') {
                                *colon = 0;
                                for (const char* d = colon + 1; *d >= '0' && *d <= '9'; ++d) item.stacks = item.stacks * 10 + (*d - '0');
                            }
                            lstrcpynA(item.key, word, sizeof(item.key));
                            if (item.key[0]) ++b.count;
                        }
                        ++field;
                    }
                    *p = saved;
                }
                if (b.id > 0) {
                    g_burger_next = b.id + 1 > g_burger_next ? b.id + 1 : g_burger_next;
                    ++g_burger_count;
                }
            }
            if (!next) break;
            line = end + 1;
            continue;
        }
        PantryCat& cat = g_pantry[g_pantry_count];
        cat.cat_id = 0;
        cat.count = 0;
        int field = 0;
        for (char* p = line; *p;) {
            while (*p == ' ' || *p == '\t' || *p == '\r') ++p;
            char* word = p;
            while (*p && *p != ' ' && *p != '\t' && *p != '\r') ++p;
            const char saved = *p;
            *p = 0;
            if (word[0]) {
                if (field == 0) {
                    long long v = 0;
                    for (const char* d = word; *d >= '0' && *d <= '9'; ++d) v = v * 10 + (*d - '0');
                    cat.cat_id = v;
                } else if (cat.count < kMaxPantryItems) {
                    char* colon = word;
                    while (*colon && *colon != ':') ++colon;
                    PantryItem& item = cat.items[cat.count];
                    item.stacks = 0;
                    if (*colon == ':') {
                        *colon = 0;
                        for (const char* d = colon + 1; *d >= '0' && *d <= '9'; ++d) item.stacks = item.stacks * 10 + (*d - '0');
                    }
                    lstrcpynA(item.key, word, sizeof(item.key));
                    if (item.key[0]) ++cat.count;
                }
                ++field;
            }
            *p = saved;
        }
        if (cat.cat_id) ++g_pantry_count;
        if (!next) break;
        line = end + 1;
    }
    if (text) HeapFree(GetProcessHeap(), 0, text);
    g_burger_next = g_burger_next < 100 ? 100 : g_burger_next;
    return true;
}

void SavePantry() {
    if (!g_pantry || !g_pantry_path[0]) {
        return;
    }
    const SIZE_T cap = static_cast<SIZE_T>(g_pantry_count) * (32 + kMaxPantryItems * 48) +
                       static_cast<SIZE_T>(g_burger_count) * (40 + kMaxBurgerItems * 48) + 256;
    char* out = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, cap));
    if (!out) return;
    SIZE_T used = 0;
    if (g_kitchen_cook_count > 0) {
        used = AppendText(out, used, cap, "cooks");
        for (int i = 0; i < g_kitchen_cook_count; ++i) {
            char word[48];
            wsprintfA(word, " %I64d*%d", g_kitchen_cooks[i], static_cast<int>(g_kitchen_cook_tier[i]));
            used = AppendText(out, used, cap, word);
        }
        used = AppendText(out, used, cap, "\r\n");
    }
    {
        char head[32];
        wsprintfA(head, "burger_next %d\r\n", g_burger_next);
        used = AppendText(out, used, cap, head);
    }
    for (int i = 0; i < g_burger_count; ++i) {
        const KitchenBurger& b = g_burgers[i];
        char head[48];
        wsprintfA(head, "burger %d %d", b.id, b.tier);
        used = AppendText(out, used, cap, head);
        for (int k = 0; k < b.count; ++k) {
            char word[64];
            wsprintfA(word, " %s:%d", b.items[k].key, b.items[k].stacks);
            used = AppendText(out, used, cap, word);
        }
        used = AppendText(out, used, cap, "\r\n");
    }
    for (int i = 0; i < g_pantry_count; ++i) {
        const PantryCat& cat = g_pantry[i];
        if (cat.count == 0) continue;
        char head[32];
        wsprintfA(head, "%I64d", cat.cat_id);
        used = AppendText(out, used, cap, head);
        for (int k = 0; k < cat.count; ++k) {
            char word[64];
            wsprintfA(word, " %s:%d", cat.items[k].key, cat.items[k].stacks);
            used = AppendText(out, used, cap, word);
        }
        used = AppendText(out, used, cap, "\r\n");
    }
    HANDLE file = CreateFileA(g_pantry_path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, out, static_cast<DWORD>(used), &written, nullptr);
        CloseHandle(file);
    } else {
        Log(kOwner, "kitchen pantry: could not write the file");
    }
    HeapFree(GetProcessHeap(), 0, out);
}

PantryCat* PantryFor(long long cat_id, bool create) {
    if (!cat_id || !LoadPantry()) {
        return nullptr;
    }
    for (int i = 0; i < g_pantry_count; ++i) {
        if (g_pantry[i].cat_id == cat_id) return &g_pantry[i];
    }
    if (!create || g_pantry_count >= kMaxPantryCats) {
        return nullptr;
    }
    PantryCat& cat = g_pantry[g_pantry_count++];
    cat.cat_id = cat_id;
    cat.count = 0;
    return &cat;
}

void PantryAdd(PantryCat* cat, const PantryItem& item) {
    if (cat->count >= g_kitchen_rule.max) {
        for (int i = 1; i < cat->count; ++i) cat->items[i - 1] = cat->items[i];
        --cat->count;
    }
    cat->items[cat->count++] = item;
}

void PantryFlush(long long cat_id, void* keep_battle) {
    bool wrote = false;
    int kept = 0;
    for (int i = 0; i < g_pantry_pending_count; ++i) {
        PantryPending& p = g_pantry_pending[i];
        if ((cat_id && p.cat_id != cat_id) || p.battle == keep_battle) {
            g_pantry_pending[kept++] = p;
            continue;
        }
        PantryCat* cat = PantryFor(p.cat_id, true);
        if (cat) {
            PantryAdd(cat, p.item);
            wrote = true;
        }
    }
    g_pantry_pending_count = kept;
    if (wrote) {
        SavePantry();
    }
}

void PantryBattleEnd(void* character) {
    if (!g_kitchen_rule_on || !character) {
        return;
    }
    const long long cat_id = CardCatIdQuiet(character);
    if (!cat_id) {
        return;
    }
    void* battle = ReadBattleKey(character);
    bool changed = false;
    if (battle != g_kitchen_cooks_battle && LoadPantry()) {
        g_kitchen_cooks_battle = battle;
        changed = g_kitchen_cook_count > 0;
        g_kitchen_cook_count = 0;
    }
    const int tier = KitchenOwnerTier(character);
    if (tier > 0 && LoadPantry()) {
        bool known = false;
        for (int i = 0; i < g_kitchen_cook_count; ++i) known = known || g_kitchen_cooks[i] == cat_id;
        if (!known && g_kitchen_cook_count < kMaxKitchenCooks) {
            g_kitchen_cook_tier[g_kitchen_cook_count] = tier;
            g_kitchen_cooks[g_kitchen_cook_count++] = cat_id;
            changed = true;
        }
    }
    if (g_pantry_pending_count > 0) {
        PantryFlush(cat_id, reinterpret_cast<void*>(1));
    }
    if (changed) {
        SavePantry();
    }
}

bool KitchenWordIn(const char* key, const char* words) {
    while (*words) {
        char word[32];
        int n = 0;
        while (*words && *words != ',' && n < 31) word[n++] = *words++;
        word[n] = 0;
        while (*words == ',') ++words;
        if (n > 0 && PocketNameHasWord(key, word)) return true;
    }
    return false;
}

bool KitchenTakeFood(void* pickup, void* collector, bool flag) {
    if (!g_kitchen_rule_on || !pickup || !collector || KitchenOwnerTier(collector) == 0 ||
        !g_game_base ||
        !IsReadableAddress(static_cast<char*>(pickup) + kPickupOwnerOffset, sizeof(void*)) ||
        !IsReadableAddress(static_cast<char*>(pickup) + 0x5C, sizeof(int)) ||
        !IsReadableAddress(static_cast<char*>(collector) + kCharacterNoCollectFlagOffset, 1)) {
        return false;
    }
    void* owner = *reinterpret_cast<void**>(static_cast<char*>(pickup) + kPickupOwnerOffset);
    if (!owner || owner == collector ||
        *(static_cast<unsigned char*>(collector) + kCharacterNoCollectFlagOffset) != 0 ||
        !IsReadableAddress(static_cast<char*>(owner) + kCharacterNameKeyOffset, sizeof(GameString)) ||
        !IsReadableAddress(static_cast<char*>(owner) + 0x60, sizeof(void*))) {
        return false;
    }
    void* const* vtable = *reinterpret_cast<void* const* const*>(pickup);
    if (!vtable || !IsReadableAddress(reinterpret_cast<const char*>(vtable) + kPickupCanCollectSlot,
                                      sizeof(void*))) {
        return false;
    }
    auto can_collect = *reinterpret_cast<PickupCanCollectFn const*>(
        reinterpret_cast<const char*>(vtable) + kPickupCanCollectSlot);
    if (!can_collect || !IsExecutableAddress(reinterpret_cast<const void*>(can_collect), 1) ||
        !can_collect(pickup, collector, flag)) {
        return false;
    }
    PantryItem item = {};
    if (!StdStringReadValue(static_cast<char*>(owner) + kCharacterNameKeyOffset, item.key, sizeof(item.key)) ||
        !item.key[0]) {
        return false;
    }
    const long long cat_id = CardCatIdQuiet(collector);
    void* tactics = *reinterpret_cast<void**>(static_cast<char*>(owner) + 0x60);
    if (!cat_id || !tactics) {
        return false;
    }
    item.stacks = *reinterpret_cast<int*>(static_cast<char*>(pickup) + 0x5C);
    *reinterpret_cast<int*>(static_cast<char*>(pickup) + 0x5C) = 0;
    if (IsWritableAddress(static_cast<char*>(pickup) + 0xCC, sizeof(int))) {
        *reinterpret_cast<int*>(static_cast<char*>(pickup) + 0xCC) = 0;
    }
    auto remove = reinterpret_cast<TacticsRemoveFromBoardFn>(g_game_base + kTacticsRemoveFromBoardRva);
    remove(tactics, 1);
    if (g_kitchen_rule.hunger != 0 && KitchenWordIn(item.key, g_kitchen_rule.hunger_words)) {
        HungerState* state = FindHungerState(collector, true);
        if (state) {
            HungerAdd(state, collector, g_kitchen_rule.hunger);
        }
    }
    void* battle = ReadBattleKey(collector);
    PantryFlush(cat_id, battle);
    if (g_pantry_pending_count >= kMaxPantryPending) {
        PantryFlush(0, nullptr);
    }
    if (g_pantry_pending_count < kMaxPantryPending) {
        PantryPending& p = g_pantry_pending[g_pantry_pending_count++];
        p.cat_id = cat_id;
        p.battle = battle;
        p.item = item;
    }
    return true;
}

constexpr std::uint32_t kAbilitySourceItemRva = 0x475C0;
constexpr std::size_t kEquipmentAuxOffset = 0x4C;
using AbilitySourceItemFn = void*(__fastcall*)(void* ability);

KitchenBurger* KitchenBurgerById(int id) {
    for (int i = 0; i < g_burger_count; ++i) {
        if (g_burgers[i].id == id) return &g_burgers[i];
    }
    return nullptr;
}

int KitchenAddBurger(const PantryItem* items, int count, int tier) {
    if (!LoadPantry()) {
        return 0;
    }
    if (g_burger_count >= kMaxBurgers) {
        for (int i = 1; i < g_burger_count; ++i) g_burgers[i - 1] = g_burgers[i];
        --g_burger_count;
    }
    int id = g_burger_next;
    for (int i = 0; i < g_burger_count; ++i) id = g_burgers[i].id >= id ? g_burgers[i].id + 1 : id;
    g_burger_next = id + 1;
    KitchenBurger& b = g_burgers[g_burger_count++];
    b = {};
    b.id = id;
    b.tier = tier;
    for (int i = 0; i < count && b.count < kMaxBurgerItems; ++i) b.items[b.count++] = items[i];
    SavePantry();
    return id;
}

template <typename Fn>
void KitchenEachEffect(const char* list, int stacks, Fn fn) {
    while (list && *list) {
        char effect[32];
        int n = 0;
        while (*list && *list != ':' && *list != ',' && n < 31) effect[n++] = *list++;
        effect[n] = 0;
        int amount = 1;
        if (*list == ':') {
            ++list;
            if (*list == 's') {
                amount = stacks;
                ++list;
            } else {
                int sign = 1;
                if (*list == '-') {
                    sign = -1;
                    ++list;
                }
                amount = 0;
                while (*list >= '0' && *list <= '9') amount = amount * 10 + (*list++ - '0');
                amount *= sign;
            }
        }
        while (*list && *list != ',') ++list;
        if (*list == ',') ++list;
        if (n > 0) fn(effect, amount);
    }
}

int KitchenBurgerTotals(const KitchenBurger& b, char effects[][32], int* totals, int cap) {
    int count = 0;
    auto add = [&](const char* effect, int amount) {
        for (int i = 0; i < count; ++i) {
            if (TextEquals(effects[i], effect)) {
                totals[i] += amount;
                return;
            }
        }
        if (count < cap) {
            lstrcpynA(effects[count], effect, 32);
            totals[count++] = amount;
        }
    };
    for (int i = 0; i < b.count; ++i) {
        const KitchenFood* food = KitchenFoodFor(b.items[i].key);
        if (food) KitchenEachEffect(food->eat, b.items[i].stacks, add);
    }
    if (b.tier >= 2 && g_kitchen_rule.bonus2[0]) {
        KitchenEachEffect(g_kitchen_rule.bonus2, 0, add);
    }
    return count;
}

void KitchenBurgerText(const KitchenBurger& b, char* out, int cap) {
    char effects[kMaxKitchenEffects][32];
    int totals[kMaxKitchenEffects] = {};
    const int count = KitchenBurgerTotals(b, effects, totals, kMaxKitchenEffects);
    int used = 0;
    auto put = [&](const char* text) {
        while (*text && used < cap - 1) out[used++] = *text++;
        out[used] = 0;
    };
    out[0] = 0;
    put(g_kitchen_rule.desc_head);
    int shown = 0;
    for (int i = 0; i < count; ++i) {
        const char* text = nullptr;
        for (int e = 0; e < g_kitchen_effect_count && !text; ++e) {
            if (TextEquals(g_kitchen_effects[e].effect, effects[i])) text = g_kitchen_effects[e].text;
        }
        if (!text) continue;
        put(shown ? ", " : " ");
        for (const char* t = text; *t && used < cap - 1; ++t) {
            if (t[0] == '{' && t[1] == 'n' && t[2] == '}') {
                char number[16];
                wsprintfA(number, "%d", totals[i]);
                put(number);
                t += 2;
            } else {
                out[used++] = *t;
                out[used] = 0;
            }
        }
        ++shown;
    }
    if (!shown) put(" nothing");
    put(".");
}

void KitchenDispatch(void* target, const char* effect, int amount) {
    AbilityEffectDispatchFn dispatch = g_effect_dispatch_entry ? g_effect_dispatch_entry : g_original_effect_dispatch;
    GameString name;
    if (!dispatch || !target || !InitGameString(&name, effect)) {
        return;
    }
    dispatch(&name, target, amount, nullptr, target, nullptr, false, false);
    FreeGameString(&name);
}

struct KitchenEatPending {
    void* eater;
    void* battle;
    int id;
};
KitchenEatPending g_kitchen_eat = {};

void RunKitchenEat(std::uintptr_t) {
    KitchenEatPending e = g_kitchen_eat;
    g_kitchen_eat = {};
    KitchenBurger* b = e.id ? KitchenBurgerById(e.id) : nullptr;
    if (!b || !e.eater || !FollowUpCharacterAlive(e.eater) || ReadBattleKey(e.eater) != e.battle) {
        return;
    }
    char effects[kMaxKitchenEffects][32];
    int totals[kMaxKitchenEffects] = {};
    const int count = KitchenBurgerTotals(*b, effects, totals, kMaxKitchenEffects);
    for (int i = 0; i < count; ++i) {
        KitchenDispatch(e.eater, effects[i], totals[i]);
    }
    const int index = static_cast<int>(b - g_burgers);
    for (int i = index + 1; i < g_burger_count; ++i) g_burgers[i - 1] = g_burgers[i];
    --g_burger_count;
    SavePantry();
}

void KitchenBurgerBeforeTrigger(void* ability) {
    if (!g_kitchen_rule_on || !g_kitchen_rule.eat[0] || !ability || !g_game_base) {
        return;
    }
    char id[kIdBufSize] = {};
    if (!DukeAbilityId(ability, id, sizeof(id)) || !TextEquals(id, g_kitchen_rule.eat)) {
        return;
    }
    auto source_item = reinterpret_cast<AbilitySourceItemFn>(g_game_base + kAbilitySourceItemRva);
    void* item = source_item(ability);
    if (!item || !IsReadableAddress(static_cast<char*>(item) + kEquipmentAuxOffset, sizeof(int))) {
        return;
    }
    g_kitchen_eat.eater = AbilityCaster(ability);
    g_kitchen_eat.battle = ReadBattleKey(g_kitchen_eat.eater);
    g_kitchen_eat.id = *reinterpret_cast<int*>(static_cast<char*>(item) + kEquipmentAuxOffset);
}

void KitchenBurgerAfterTrigger(void* ability) {
    if (!g_kitchen_eat.id || !g_kitchen_eat.eater) {
        return;
    }
    if (!QueueGameCallback(g_kitchen_eat.eater, &RunKitchenEat, 0)) {
        RunKitchenEat(0);
    }
    (void)ability;
}

constexpr std::uint32_t kItemTooltipRva = 0x7B5480;
using ItemTooltipFn = void*(__fastcall*)(void* self, void* out, void* equipment);
ItemTooltipFn g_original_item_tooltip = nullptr;

bool KitchenWideAt(const wchar_t* text, std::uint64_t size, std::uint64_t at, const char* word) {
    for (std::uint64_t i = 0; word[i]; ++i) {
        if (at + i >= size || text[at + i] != static_cast<unsigned char>(word[i])) return false;
    }
    return true;
}

void KitchenBurgerTooltip(void* out, void* equipment) {
    if (!g_kitchen_rule_on || !g_kitchen_rule.item[0] || !out || !equipment ||
        !IsReadableAddress(static_cast<char*>(equipment) + 0x08, sizeof(GameString)) ||
        !IsReadableAddress(static_cast<char*>(equipment) + kEquipmentAuxOffset, sizeof(int))) {
        return;
    }
    char id[kIdBufSize] = {};
    if (!StdStringReadValue(static_cast<char*>(equipment) + 0x08, id, sizeof(id)) ||
        !TextEquals(id, g_kitchen_rule.item)) {
        return;
    }
    unsigned char* s = static_cast<unsigned char*>(out);
    if (!IsReadableAddress(s, 0x20)) {
        return;
    }
    const std::uint64_t size = *reinterpret_cast<const std::uint64_t*>(s + 0x10);
    const std::uint64_t cap = *reinterpret_cast<const std::uint64_t*>(s + 0x18);
    if (size == 0 || size > 8192 || cap < size) {
        return;
    }
    wchar_t* text = cap > 7 ? *reinterpret_cast<wchar_t**>(s) : reinterpret_cast<wchar_t*>(s);
    if (!text || !IsWritableAddress(text, (size + 1) * sizeof(wchar_t))) {
        return;
    }
    std::uint64_t at = 0;
    while (at < size && !KitchenWideAt(text, size, at, g_kitchen_rule.desc_mark)) ++at;
    if (at >= size) {
        return;
    }
    std::uint64_t end = at + StringLength(g_kitchen_rule.desc_mark);
    for (;;) {
        if (KitchenWideAt(text, size, end, "[nbsp]")) {
            end += 6;
        } else if (end < size && (text[end] == 0xA0 || text[end] == L' ')) {
            ++end;
        } else {
            break;
        }
    }
    if (!LoadPantry()) {
        return;
    }
    const KitchenBurger* b = KitchenBurgerById(*reinterpret_cast<int*>(static_cast<char*>(equipment) + kEquipmentAuxOffset));
    if (!b) {
        return;
    }
    char made[600];
    KitchenBurgerText(*b, made, sizeof(made));
    std::uint64_t n = StringLength(made);
    const std::uint64_t room = end - at;
    n = n > room ? room : n;
    for (std::uint64_t i = 0; i < n; ++i) text[at + i] = static_cast<unsigned char>(made[i]);
    const std::uint64_t cut = room - n;
    for (std::uint64_t i = end; i <= size; ++i) text[i - cut] = text[i];
    *reinterpret_cast<std::uint64_t*>(s + 0x10) = size - cut;
}

void* __fastcall Hook_ItemTooltip(void* self, void* out, void* equipment) {
    void* result = g_original_item_tooltip ? g_original_item_tooltip(self, out, equipment) : out;
    KitchenBurgerTooltip(out, equipment);
    return result;
}
