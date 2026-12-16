constexpr std::uint32_t kHouseNightRva = 0x1E8B40;
constexpr std::uint32_t kHouseNightEndRva = 0x1E8B40 + 23715;
constexpr std::uint32_t kHouseNightFightStatReturns[] = {0x1EB4D5, 0x1EB58E, 0x1EB63A, 0x1EB6DA};
constexpr int kMaxHouseNightFightRules = 32;
constexpr int kHouseNightMaxChoices = 10;
constexpr char kHouseNightPrefix[] = "HOUSE_INTERSTITIAL_";

struct HouseNightFightRule {
    char class_id[kIdBufSize];
    int str;
    int con;
};
struct HouseNight {
    bool text_on;
    RandomTextRule pool;
    HouseNightFightRule fights[kMaxHouseNightFightRules];
    int fight_count;
    const void* line_cat;
    bool looked_up;
};
HouseNight g_house_night = {};
volatile LONG g_logged_house_night_text = 0;
volatile LONG g_logged_house_night_fight = 0;

void HouseNightCopy(char* out, SIZE_T cap, const char* text) {
    SIZE_T i = 0;
    for (; text && text[i] && i + 1 < cap; ++i) {
        out[i] = text[i];
    }
    out[i] = 0;
}

void BuildHouseNightRules() {
    HouseNight& h = g_house_night;
    h.text_on = false;
    h.fight_count = 0;
    h.line_cat = nullptr;
    h.looked_up = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "house_night_text")) {
            h.text_on = TextEquals(rule.passive, "on");
            char path[MAX_PATH] = {};
            if (!GetRuleArg(rule.args, "pool", path, sizeof(path)) || !path[0]) {
                HouseNightCopy(path, sizeof(path), "data/text/ReHouseNight.csv");
            }
            if (h.pool.keys) {
                HeapFree(GetProcessHeap(), 0, h.pool.keys);
            }
            h.pool = {};
            HouseNightCopy(h.pool.pool_path, sizeof(h.pool.pool_path), path);
        } else if (TextEquals(rule.type, "house_night_fight") && h.fight_count < kMaxHouseNightFightRules &&
                   rule.passive[0]) {
            HouseNightFightRule& fight = h.fights[h.fight_count++];
            HouseNightCopy(fight.class_id, sizeof(fight.class_id), rule.passive);
            fight.str = RuleArgInt(rule.args, "str", 0);
            fight.con = RuleArgInt(rule.args, "con", 0);
        }
    }
}

bool HouseNightClassOf(const void* cat, char* out, SIZE_T cap) {
    return cat && IsReadableAddress(static_cast<const char*>(cat) + kCatDataClassStringOffset, 32) &&
           StdStringReadValue(static_cast<const char*>(cat) + kCatDataClassStringOffset, out, cap) && out[0];
}

void HouseNightTextContext(const void* cat, std::uintptr_t caller) {
    HouseNight& h = g_house_night;
    if (!h.text_on || caller < kHouseNightRva || caller >= kHouseNightEndRva) {
        return;
    }
    if (h.looked_up || !h.line_cat) {
        h.line_cat = cat;
        h.looked_up = false;
    }
}

void* HouseNightClassLookup(StringsLookupFn original, void* database, void* out_text, void* key,
                            std::uintptr_t caller) {
    HouseNight& h = g_house_night;
    if (!h.text_on || caller < kHouseNightRva || caller >= kHouseNightEndRva || !h.line_cat || !key ||
        !g_string_assign || !g_game_string_destroy || !IsReadableAddress(key, sizeof(GameString))) {
        return nullptr;
    }
    h.looked_up = true;
    const GameString* k = static_cast<const GameString*>(key);
    const SIZE_T len = k->size;
    const SIZE_T prefix = sizeof(kHouseNightPrefix) - 1;
    if (len <= prefix || len >= 64 || k->capacity < len) {
        return nullptr;
    }
    const char* text = k->capacity >= 16 ? *reinterpret_cast<const char* const*>(k->inline_or_ptr)
                                         : k->inline_or_ptr;
    if (!text || !IsReadableAddress(text, len) || !MemoryEquals(text, kHouseNightPrefix, prefix)) {
        return nullptr;
    }
    char class_id[kIdBufSize] = {};
    if (!HouseNightClassOf(h.line_cat, class_id, sizeof(class_id))) {
        return nullptr;
    }
    char base[kRandomTextKeySize];
    const SIZE_T class_len = StringLength(class_id);
    if (len + 1 + class_len + 3 >= sizeof(base)) {
        return nullptr;
    }
    MemoryCopyBytes(base, text, len);
    base[len] = '_';
    MemoryCopyBytes(base + len + 1, class_id, class_len + 1);
    const SIZE_T base_len = len + 1 + class_len;
    if (!h.pool.loaded) {
        LoadRandomTextPool(&h.pool);
    }
    const char* choices[kHouseNightMaxChoices];
    int count = 0;
    for (int i = 0; i < h.pool.count && count < kHouseNightMaxChoices; ++i) {
        const char* candidate = h.pool.keys[i];
        const SIZE_T candidate_len = StringLength(candidate);
        if (!MemoryEquals(candidate, base, base_len)) {
            continue;
        }
        if (candidate_len == base_len ||
            (candidate_len == base_len + 2 && candidate[base_len] == '_' && candidate[base_len + 1] >= '2' &&
             candidate[base_len + 1] <= '9')) {
            choices[count++] = candidate;
        }
    }
    if (count == 0) {
        return nullptr;
    }
    const ULONG_PTR seed = static_cast<ULONG_PTR>(GetTickCount64()) * 2654435761u +
                           static_cast<ULONG_PTR>(InterlockedIncrement(&g_random_text_counter)) * 40503u;
    const char* picked = choices[(seed >> 4) % count];
    GameString swapped;
    MemoryZeroBytes(&swapped, sizeof(swapped));
    swapped.capacity = 15;
    g_string_assign(&swapped, picked, StringLength(picked));
    void* result = original(database, out_text, &swapped);
    g_game_string_destroy(&swapped);
    LogOnce(&g_logged_house_night_text, kOwner, "house_night_text: served a class night line");
    return result;
}

void HouseClassFightStats(const void* cat, int* result);

void HouseNightFightBonus(const void* cat, std::uintptr_t caller, int* result) {
    HouseNight& h = g_house_night;
    if (!result) {
        return;
    }
    bool fight = false;
    for (std::uint32_t rva : kHouseNightFightStatReturns) {
        fight = fight || caller == rva;
    }
    char class_id[kIdBufSize] = {};
    if (!fight || !IsWritableAddress(result, 3 * sizeof(int)) ||
        !HouseNightClassOf(cat, class_id, sizeof(class_id))) {
        return;
    }
    HouseClassFightStats(cat, result);
    for (int i = 0; i < h.fight_count; ++i) {
        if (TextEquals(h.fights[i].class_id, class_id)) {
            result[0] += h.fights[i].str;
            result[2] += h.fights[i].con;
            LogOnce(&g_logged_house_night_fight, kOwner, "house_night_fight: a class bonus in a night fight");
            return;
        }
    }
}
