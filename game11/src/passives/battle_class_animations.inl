constexpr std::uint32_t kCharacterGraphicsSetupRva = 0xF1150;
constexpr unsigned char kExpectedCharacterGraphicsSetupPrologue[] = {
    0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54,
};
using CharacterGraphicsSetupFn = void*(__fastcall*)(void* character, void* name,
                                                   std::uint64_t flag);
CharacterGraphicsSetupFn g_original_character_graphics_setup = nullptr;

constexpr int kMaxClassLookRules = 4;
constexpr int kMaxClassLookSets = 48;
constexpr int kMaxClassLookPairs = 12;
constexpr int kMaxClassLookKeys = 24;
constexpr int kClassLookNameSize = 32;
constexpr int kMaxClassLookCats = 32;

struct ClassLookPair {
    char from[kClassLookNameSize];
    char to[kClassLookNameSize];
};
struct ClassLookSet {
    char cls[64];
    ClassLookPair pairs[kMaxClassLookPairs];
    int pair_count;
};
struct ClassLookRule {
    char cls[64];
    ClassLookSet sets[kMaxClassLookSets];
    int set_count;
    char keys[kMaxClassLookKeys][kClassLookNameSize];
    int key_count;
    bool read;
};
ClassLookRule g_class_look_rules[kMaxClassLookRules] = {};
int g_class_look_rule_count = 0;

struct ClassLookCat {
    long long cat_id;
    int rule;
    int set;
    bool fresh;
    void* battle;
};
ClassLookCat g_class_look_cats[kMaxClassLookCats] = {};
int g_class_look_cat_next = 0;
void* g_class_look_battle = nullptr;
std::uint64_t g_class_look_random = 0;
volatile LONG g_class_look_logs = 0;

void BuildClassLookRules() {
    g_class_look_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_class_look_rule_count < kMaxClassLookRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "battle_class_animations")) {
            continue;
        }
        char pool[sizeof(rule.args)] = {};
        if (!GetRuleArg(rule.args, "pool", pool, sizeof(pool)) || !pool[0]) {
            Log(kOwner, "battle_class_animations: rule without pool= ignored");
            continue;
        }
        ClassLookRule& out = g_class_look_rules[g_class_look_rule_count];
        out = {};
        CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
        for (const char* c = pool; *c && out.set_count < kMaxClassLookSets;) {
            const char* name = c;
            while (*c && *c != ',') {
                ++c;
            }
            const SIZE_T length = static_cast<SIZE_T>(c - name);
            if (length > 0) {
                CopyRuleToken(out.sets[out.set_count++].cls, sizeof(out.sets[0].cls), name,
                              length);
            }
            if (*c) {
                ++c;
            }
        }
        if (out.set_count < 2) {
            Log(kOwner, "battle_class_animations: a pool needs at least 2 classes; rule ignored");
            continue;
        }
        ++g_class_look_rule_count;
    }
    if (g_class_look_rule_count > 0) {
        char text[96];
        wsprintfA(text, "rules: %d battle_class_animations line(s)", g_class_look_rule_count);
        Log(kOwner, text);
    }
}

bool ReadGonText(const void* value, char* out, SIZE_T capacity) {
    GameString read;
    if (!ReadGonValueString(value, &read)) {
        return false;
    }
    const bool ok = StdStringReadValue(&read, out, capacity) && out[0];
    if (g_game_string_destroy) {
        g_game_string_destroy(&read);
    }
    return ok;
}

bool ReadClassLookPairs(const char* cls, ClassLookPair* pairs, int* count) {
    *count = 0;
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!g_gon_begin || !g_gon_end || !IsReadableAddress(slot, sizeof(void*)) || !*slot) {
        return false;
    }
    const void* node = GonFieldNode(*slot + kSpawnDatabaseClassesOffset, cls);
    if (GonNodeType(node) == 0) {
        return false;
    }
    const void* list = GonFieldNode(GonFieldNode(node, "graphics"), "alt_animations");
    if (GonNodeType(list) == 0) {
        return false;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || end <= begin || end - begin > kGonValueStride * 64) {
        return false;
    }
    for (std::uintptr_t entry = begin; entry < end && *count < kMaxClassLookPairs;
         entry += kGonValueStride) {
        const void* e = reinterpret_cast<const void*>(entry);
        const std::uintptr_t a = reinterpret_cast<std::uintptr_t>(g_gon_begin(e));
        const std::uintptr_t b = reinterpret_cast<std::uintptr_t>(g_gon_end(e));
        if (!a || b < a + 2 * kGonValueStride || b - a > kGonValueStride * 8) {
            continue;
        }
        ClassLookPair& p = pairs[*count];
        if (ReadGonText(reinterpret_cast<const void*>(a), p.from, sizeof(p.from)) &&
            ReadGonText(reinterpret_cast<const void*>(a + kGonValueStride), p.to,
                        sizeof(p.to))) {
            ++*count;
        }
    }
    return *count > 0;
}

void AddClassLookKey(ClassLookRule& rule, const char* key) {
    for (int k = 0; k < rule.key_count; ++k) {
        if (TextEquals(rule.keys[k], key)) {
            return;
        }
    }
    if (rule.key_count < kMaxClassLookKeys) {
        lstrcpynA(rule.keys[rule.key_count++], key, kClassLookNameSize);
    }
}

void ReadClassLookRule(ClassLookRule& rule) {
    if (rule.read) {
        return;
    }
    rule.read = true;
    int kept = 0;
    for (int s = 0; s < rule.set_count; ++s) {
        ClassLookSet set = rule.sets[s];
        if (!ReadClassLookPairs(set.cls, set.pairs, &set.pair_count)) {
            char text[160];
            wsprintfA(text, "battle_class_animations: %s has no alt_animations, left out",
                      set.cls);
            Log(kOwner, text);
            continue;
        }
        rule.sets[kept++] = set;
    }
    rule.set_count = kept;
    for (int s = 0; s < rule.set_count; ++s) {
        for (int p = 0; p < rule.sets[s].pair_count; ++p) {
            AddClassLookKey(rule, rule.sets[s].pairs[p].from);
        }
    }
    ClassLookPair own[kMaxClassLookPairs];
    int own_count = 0;
    if (ReadClassLookPairs(rule.cls, own, &own_count)) {
        for (int p = 0; p < own_count; ++p) {
            AddClassLookKey(rule, own[p].from);
        }
    }
    char text[160];
    wsprintfA(text, "battle_class_animations: %s draws from %d classes, %d animation keys",
              rule.cls, rule.set_count, rule.key_count);
    Log(kOwner, text);
}

int ClassLookRuleFor(const void* cat) {
    if (!cat || !IsReadableAddress(static_cast<const char*>(cat) + kCatDataClassStringOffset,
                                   0x20)) {
        return -1;
    }
    const char* cls = static_cast<const char*>(cat) + kCatDataClassStringOffset;
    for (int i = 0; i < g_class_look_rule_count; ++i) {
        if (StdStringEquals(cls, g_class_look_rules[i].cls)) {
            return i;
        }
    }
    return -1;
}

ClassLookCat* ClassLookCatFor(long long cat_id, int rule) {
    for (ClassLookCat& c : g_class_look_cats) {
        if (c.cat_id == cat_id && c.rule == rule) {
            return &c;
        }
    }
    ClassLookCat& c = g_class_look_cats[g_class_look_cat_next];
    g_class_look_cat_next = (g_class_look_cat_next + 1) % kMaxClassLookCats;
    c = {};
    c.cat_id = cat_id;
    c.rule = rule;
    c.set = -1;
    return &c;
}

int PickClassLookSet(const ClassLookRule& rule, int last) {
    if (!g_class_look_random) {
        LARGE_INTEGER counter = {};
        QueryPerformanceCounter(&counter);
        g_class_look_random = static_cast<std::uint64_t>(counter.QuadPart) ^
                              (static_cast<std::uint64_t>(GetTickCount64()) << 23) ^
                              0xA0761D6478BD642Full;
    }
    g_class_look_random ^= g_class_look_random << 13;
    g_class_look_random ^= g_class_look_random >> 7;
    g_class_look_random ^= g_class_look_random << 17;
    const bool skip = last >= 0 && last < rule.set_count && rule.set_count > 1;
    const int range = skip ? rule.set_count - 1 : rule.set_count;
    int pick = static_cast<int>(g_class_look_random % static_cast<std::uint64_t>(range));
    if (skip && pick >= last) {
        ++pick;
    }
    return pick;
}

void ApplyClassLookSet(void* unit, const ClassLookRule& rule, int set) {
    const ClassLookSet& s = rule.sets[set];
    for (int k = 0; k < rule.key_count; ++k) {
        const char* to = rule.keys[k];
        for (int p = 0; p < s.pair_count; ++p) {
            if (TextEquals(s.pairs[p].from, rule.keys[k])) {
                to = s.pairs[p].to;
                break;
            }
        }
        AliasAnimation(unit, rule.keys[k], to);
    }
}

void LogClassLook(long long cat_id, const ClassLookRule& rule, int set, const char* when) {
    if (g_log && InterlockedIncrement(&g_class_look_logs) <= 40) {
        char text[200];
        wsprintfA(text, "battle_class_animations: cat %I64d moves like %s (%s)", cat_id,
                  rule.sets[set].cls, when);
        Log(kOwner, text);
    }
}

void ClassLookAfterGraphicsSetup(void* character) {
    void* cat = ShieldUnitCatData(character);
    const int r = ClassLookRuleFor(cat);
    if (r < 0 || !g_anim_alias ||
        !IsReadableAddress(static_cast<const char*>(cat) + kCatDataCatIdOffset,
                           sizeof(long long))) {
        return;
    }
    const long long cat_id =
        *reinterpret_cast<const long long*>(static_cast<const char*>(cat) + kCatDataCatIdOffset);
    ClassLookRule& rule = g_class_look_rules[r];
    ReadClassLookRule(rule);
    if (!cat_id || rule.set_count < 1) {
        return;
    }
    ClassLookCat* c = ClassLookCatFor(cat_id, r);
    void* battle = ReadBattleKey(character);
    if (c->set >= 0 && c->set < rule.set_count && battle && battle == c->battle) {
        ApplyClassLookSet(character, rule, c->set);
        return;
    }
    c->set = PickClassLookSet(rule, c->set);
    c->fresh = true;
    ApplyClassLookSet(character, rule, c->set);
    LogClassLook(cat_id, rule, c->set, "unit setup");
}

void* __fastcall Hook_CharacterGraphicsSetup(void* character, void* name, std::uint64_t flag) {
    void* result = g_original_character_graphics_setup
                       ? g_original_character_graphics_setup(character, name, flag)
                       : nullptr;
    if (g_class_look_rule_count > 0) {
        ClassLookAfterGraphicsSetup(character);
    }
    return result;
}

void ClassLookBattleTurn(void* character) {
    if (g_class_look_rule_count == 0 || !g_anim_alias || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (!battle || battle == g_class_look_battle) {
        return;
    }
    void* cats[16];
    const int n = CollectPlayerCats(character, cats, 16);
    if (n <= 0) {
        return;
    }
    g_class_look_battle = battle;
    for (int i = 0; i < n; ++i) {
        void* cat = ShieldUnitCatData(cats[i]);
        const int r = ClassLookRuleFor(cat);
        if (r < 0 || !IsReadableAddress(static_cast<const char*>(cat) + kCatDataCatIdOffset,
                                        sizeof(long long))) {
            continue;
        }
        const long long cat_id = *reinterpret_cast<const long long*>(
            static_cast<const char*>(cat) + kCatDataCatIdOffset);
        ClassLookRule& rule = g_class_look_rules[r];
        ReadClassLookRule(rule);
        if (!cat_id || rule.set_count < 1) {
            continue;
        }
        ClassLookCat* c = ClassLookCatFor(cat_id, r);
        if (c->battle == battle) {
            continue;
        }
        const bool picked_now = !c->fresh || c->set < 0 || c->set >= rule.set_count;
        if (picked_now) {
            c->set = PickClassLookSet(rule, c->set);
            LogClassLook(cat_id, rule, c->set, "battle start");
        }
        c->fresh = false;
        c->battle = battle;
        ApplyClassLookSet(cats[i], rule, c->set);
        if (picked_now) {
            RefreshAnimation(cats[i]);
        }
    }
}
