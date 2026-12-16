constexpr int kMaxSins = 8;
constexpr int kMaxSinRiders = 3;
constexpr int kMaxSinEntries = 96;
constexpr int kMaxSinCats = 256;
constexpr int kMaxSinBattles = 8;
constexpr ULONGLONG kSinPathCheckMs = 5000;

struct SinRider {
    char status[32];
    int per;
};
struct SinWhen {
    char kind[24];
    int arg;
    char text[48];
};
constexpr int kMaxSinWhens = 4;
struct SinRule {
    char name[24];
    char status[48];
    int max;
    SinRider self[kMaxSinRiders];
    int self_count;
    SinRider demon[kMaxSinRiders];
    int demon_count;
    SinWhen when[kMaxSinWhens];
    int when_count;
    char turn_status[32];
    int turn_per;
    int turn_chance;
    SinRider attract;
    SinRider pull_to_top;
    SinRider bounty;
    int bounty_range;
    SinRider coin_demon;
    SinRider low_health;
    int low_percent;
};
SinRule g_sin_rules[kMaxSins] = {};
int g_sin_rule_count = 0;
char g_sin_class[64] = {};
char g_sin_names_ability[kIdBufSize] = {};
volatile LONG g_sin_logs = 0;

struct SinCat {
    long long cat_id;
    int count;
    unsigned char order[kMaxSinEntries];
};
struct SinTable {
    char path[MAX_PATH * 2];
    bool loaded;
    ULONGLONG checked;
    int count;
    SinCat cats[kMaxSinCats];
};
SinTable g_sin_table = {};

struct SinBattle {
    void* unit;
    std::uint64_t generation;
    void* battle;
    long long cat_id;
    bool applied;
    bool walked;
    int ally_hits;
    int food_pickups;
    int leeched;
    int stat_gains;
    int turns;
    int alpha_turns;
    int coins_spent;
    int shown[kMaxSins];
    bool low_on[kMaxSins];
};
SinBattle g_sin_battles[kMaxSinBattles] = {};
int g_sin_battle_next = 0;

int SinnerDemonsOf(void* sinner, void** out, int max);
int g_sin_dispatch_depth = 0;
struct SinDispatchScope {
    SinDispatchScope() { ++g_sin_dispatch_depth; }
    ~SinDispatchScope() { --g_sin_dispatch_depth; }
};
bool SinnerUnitIsDemon(void* unit);

void SinLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_sin_logs) <= 48) {
        Log(kOwner, text);
    }
}

int ParseSinRiders(const char* text, SinRider* out) {
    int count = 0;
    const char* c = text;
    while (*c && count < kMaxSinRiders) {
        const char* end = c;
        while (*end && *end != ',') {
            ++end;
        }
        const char* colon = c;
        while (colon < end && *colon != ':') {
            ++colon;
        }
        if (colon > c) {
            SinRider& r = out[count];
            CopyRuleToken(r.status, sizeof(r.status), c, static_cast<SIZE_T>(colon - c));
            r.per = 1;
            if (colon < end) {
                const char* n = colon + 1;
                const bool negative = *n == '-';
                if (negative) {
                    ++n;
                }
                int v = 0;
                while (n < end && *n >= '0' && *n <= '9') {
                    v = v * 10 + (*n - '0');
                    ++n;
                }
                r.per = negative ? -v : v;
            }
            if (r.status[0] && r.per != 0) {
                ++count;
            }
        }
        c = *end ? end + 1 : end;
    }
    return count;
}

void BuildSinRules() {
    g_sin_rule_count = 0;
    g_sin_class[0] = 0;
    g_sin_names_ability[0] = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "sin_names")) {
            CopyRuleText(g_sin_names_ability, sizeof(g_sin_names_ability), rule.passive);
            if (!GetRuleArg(rule.args, "class", g_sin_class, sizeof(g_sin_class))) {
                g_sin_class[0] = 0;
            }
            continue;
        }
        if (!TextEquals(rule.type, "sin")) {
            continue;
        }
        if (g_sin_rule_count >= kMaxSins) {
            Log(kOwner, "rules: too many sin lines, the rest are ignored");
            break;
        }
        SinRule& out = g_sin_rules[g_sin_rule_count];
        out = {};
        CopyRuleText(out.name, sizeof(out.name), rule.passive);
        char text[160] = {};
        if (!out.name[0] || !GetRuleArg(rule.args, "status", out.status, sizeof(out.status)) || !out.status[0]) {
            Log(kOwner, "rules: a sin line needs a name and status=; line ignored");
            continue;
        }
        if (GetRuleArg(rule.args, "max", text, sizeof(text))) {
            out.max = 0;
            for (const char* c = text; *c >= '0' && *c <= '9'; ++c) {
                out.max = out.max * 10 + (*c - '0');
            }
        }
        if (GetRuleArg(rule.args, "self", text, sizeof(text))) {
            out.self_count = ParseSinRiders(text, out.self);
        }
        if (GetRuleArg(rule.args, "demon", text, sizeof(text))) {
            out.demon_count = ParseSinRiders(text, out.demon);
        }
        if (GetRuleArg(rule.args, "when", text, sizeof(text))) {
            const char* c = text;
            while (*c && out.when_count < kMaxSinWhens) {
                const char* end = c;
                while (*end && *end != ',') {
                    ++end;
                }
                const char* colon = c;
                while (colon < end && *colon != ':') {
                    ++colon;
                }
                SinWhen& w = out.when[out.when_count];
                CopyRuleToken(w.kind, sizeof(w.kind), c, static_cast<SIZE_T>(colon - c));
                w.arg = 0;
                w.text[0] = 0;
                if (colon < end && (colon[1] < '0' || colon[1] > '9')) {
                    CopyRuleToken(w.text, sizeof(w.text), colon + 1, static_cast<SIZE_T>(end - colon - 1));
                }
                for (const char* n = colon + 1; colon < end && n < end && *n >= '0' && *n <= '9'; ++n) {
                    w.arg = w.arg * 10 + (*n - '0');
                }
                if (w.kind[0]) {
                    ++out.when_count;
                }
                c = *end ? end + 1 : end;
            }
        }
        if (GetRuleArg(rule.args, "turn_status", text, sizeof(text))) {
            SinRider turn[1] = {};
            if (ParseSinRiders(text, turn) == 1) {
                lstrcpynA(out.turn_status, turn[0].status, sizeof(out.turn_status));
                out.turn_per = turn[0].per;
            }
        }
        out.turn_chance = RuleArgInt(rule.args, "turn_chance", 0);
        SinRider one[1] = {};
        if (GetRuleArg(rule.args, "attract", text, sizeof(text)) && ParseSinRiders(text, one) == 1) {
            out.attract = one[0];
        }
        if (GetRuleArg(rule.args, "pull_to_top", text, sizeof(text)) && ParseSinRiders(text, one) == 1) {
            out.pull_to_top = one[0];
        }
        if (GetRuleArg(rule.args, "bounty", text, sizeof(text)) && ParseSinRiders(text, one) == 1) {
            out.bounty = one[0];
        }
        out.bounty_range = RuleArgInt(rule.args, "bounty_range", 3);
        if (GetRuleArg(rule.args, "coin_demon", text, sizeof(text)) && ParseSinRiders(text, one) == 1) {
            out.coin_demon = one[0];
        }
        if (GetRuleArg(rule.args, "low_health", text, sizeof(text)) && ParseSinRiders(text, one) == 1) {
            out.low_health = one[0];
        }
        out.low_percent = RuleArgInt(rule.args, "low_percent", 50);
        ++g_sin_rule_count;
    }
    if (g_sin_rule_count > 0 && !g_sin_class[0]) {
        Log(kOwner, "rules: sin lines without a sin_names class line do nothing");
    }
}

int SinIndex(const char* name) {
    for (int i = 0; i < g_sin_rule_count; ++i) {
        if (TextEquals(g_sin_rules[i].name, name)) {
            return i;
        }
    }
    return -1;
}

bool SinPath(char* out, int cap) {
    if (!CardSavePath(out, cap)) {
        return false;
    }
    const int n = lstrlenA(out);
    const int suffix = lstrlenA(".reat_cards");
    if (n < suffix || lstrcmpiA(out + n - suffix, ".reat_cards") != 0 ||
        n - suffix + lstrlenA(".reat_sins") >= cap) {
        return false;
    }
    lstrcpyA(out + n - suffix, ".reat_sins");
    return true;
}

void SinTableParse(SinTable& s, const char* text) {
    s.count = 0;
    for (const char* c = text; c && *c && s.count < kMaxSinCats;) {
        long long id = 0;
        SinCat e = {};
        if (ParseRunStatNumber(&c, &id) && id != 0) {
            e.cat_id = id;
            long long v = 0;
            while (*c && *c != '\r' && *c != '\n' && e.count < kMaxSinEntries && ParseRunStatNumber(&c, &v)) {
                if (v >= 0 && v < kMaxSins) {
                    e.order[e.count++] = static_cast<unsigned char>(v);
                }
            }
            s.cats[s.count++] = e;
        }
        while (*c && *c != '\n') {
            ++c;
        }
        if (*c) {
            ++c;
        }
    }
}

SIZE_T SinTableWrite(const SinTable& s, char* out, SIZE_T cap) {
    SIZE_T used = 0;
    for (int i = 0; i < s.count; ++i) {
        if (s.cats[i].count <= 0 || used + 24 + s.cats[i].count * 4 + 3 >= cap) {
            continue;
        }
        used += wsprintfA(out + used, "%I64d", s.cats[i].cat_id);
        for (int k = 0; k < s.cats[i].count; ++k) {
            used += wsprintfA(out + used, " %d", s.cats[i].order[k]);
        }
        used += wsprintfA(out + used, "\r\n");
    }
    if (used < cap) {
        out[used] = 0;
    }
    return used;
}

bool SinCatAdd(SinCat& cat, int sin, int max) {
    if (sin < 0 || sin >= kMaxSins || cat.count >= kMaxSinEntries) {
        return false;
    }
    if (max > 0) {
        int have = 0;
        for (int k = 0; k < cat.count; ++k) {
            have += cat.order[k] == sin ? 1 : 0;
        }
        if (have >= max) {
            return false;
        }
    }
    cat.order[cat.count++] = static_cast<unsigned char>(sin);
    return true;
}

int SinCatTakeOldest(SinCat& cat) {
    if (cat.count <= 0) {
        return -1;
    }
    const int sin = cat.order[0];
    for (int k = 1; k < cat.count; ++k) {
        cat.order[k - 1] = cat.order[k];
    }
    --cat.count;
    return sin;
}

bool SinWhenPlain(const SinWhen& w, const char* kind) {
    return TextEquals(w.kind, kind) && w.arg <= 0 && !w.text[0];
}

bool SinWhenCrossed(const SinWhen& w, const char* kind, int before, int after) {
    return TextEquals(w.kind, kind) && w.arg > 0 && before < w.arg && after >= w.arg;
}

bool SinWhenText(const SinWhen& w, const char* kind, const char* text) {
    return TextEquals(w.kind, kind) && w.text[0] && TextEquals(w.text, text);
}

int SinCoinsOfName(const char* name) {
    if (!name || !(name[0] == 'C' && name[1] == 'o' && name[2] == 'i' && name[3] == 'n')) {
        return 0;
    }
    if (!name[4]) {
        return 1;
    }
    int coins = 0;
    const char* c = name + 4;
    for (; *c >= '0' && *c <= '9'; ++c) {
        coins = coins * 10 + (*c - '0');
    }
    return *c ? 0 : coins;
}

bool SinIdHasForbidden(const char* id) {
    for (const char* c = id; c && *c; ++c) {
        if (StringLength(c) >= 9 && MemoryEquals(c, "Forbidden", 9)) {
            return true;
        }
    }
    return false;
}

bool SinTextHasConsequence(const wchar_t* text) {
    const wchar_t* needle = L"consequence";
    for (const wchar_t* c = text; c && *c; ++c) {
        int i = 0;
        while (needle[i] && c[i] && (c[i] | 0x20) == needle[i]) {
            ++i;
        }
        if (!needle[i]) {
            return true;
        }
    }
    return false;
}

bool SinIsStealName(const char* id) {
    if (!id || TextEquals(id, "StealTurn")) {
        return false;
    }
    for (const char* c = id; *c; ++c) {
        const SIZE_T left = StringLength(c);
        if (left >= 5 && MemoryEquals(c, "Steal", 5) && !(left >= 7 && MemoryEquals(c, "Stealth", 7))) {
            return true;
        }
    }
    return false;
}

bool SinIsLowHealth(int health, int max_health, int percent) {
    return max_health > 0 && health > 0 && health * 100 < max_health * percent;
}

void LoadSins(bool force = false) {
    SinTable& s = g_sin_table;
    const ULONGLONG now = GetTickCount64();
    if (!force && s.checked && now - s.checked < kSinPathCheckMs) {
        return;
    }
    s.checked = now;
    char path[MAX_PATH * 2];
    if (!SinPath(path, sizeof(path))) {
        return;
    }
    if (s.loaded && lstrcmpiA(s.path, path) == 0) {
        return;
    }
    s.count = 0;
    s.loaded = true;
    lstrcpyA(s.path, path);
    char* text = ReadCardFile(path);
    if (!text) {
        return;
    }
    SinTableParse(s, text);
    HeapFree(GetProcessHeap(), 0, text);
}

void SaveSins() {
    SinTable& s = g_sin_table;
    if (!s.loaded || !s.path[0]) {
        return;
    }
    const SIZE_T cap = static_cast<SIZE_T>(s.count) * (24 + kMaxSinEntries * 3) + 1;
    char* out = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, cap));
    if (!out) {
        return;
    }
    const SIZE_T used = SinTableWrite(s, out, cap);
    HANDLE file = CreateFileA(s.path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(file, out, static_cast<DWORD>(used), &written, nullptr);
        CloseHandle(file);
    } else {
        Log(kOwner, "sins: could not write the run's sin file");
    }
    HeapFree(GetProcessHeap(), 0, out);
}

SinCat* FindSinCat(long long cat_id, bool make) {
    LoadSins();
    SinTable& s = g_sin_table;
    for (int i = 0; i < s.count; ++i) {
        if (s.cats[i].cat_id == cat_id) {
            return &s.cats[i];
        }
    }
    if (!make || !s.loaded) {
        return nullptr;
    }
    if (s.count >= kMaxSinCats) {
        int drop = 0;
        for (int i = 0; i < s.count; ++i) {
            if (s.cats[i].count == 0) {
                drop = i;
                break;
            }
        }
        s.cats[drop] = s.cats[--s.count];
    }
    SinCat& e = s.cats[s.count++];
    e = {};
    e.cat_id = cat_id;
    return &e;
}

void SinsNewRun() {
    if (g_sin_rule_count == 0) {
        return;
    }
    LoadSins(true);
    if (!g_sin_table.loaded) {
        return;
    }
    g_sin_table.count = 0;
    SaveSins();
    for (SinBattle& b : g_sin_battles) {
        b = {};
    }
    SinLog("sins: a new run started, every cat's sins are gone");
}

long long SinCatId(void* unit) {
    const char* cat = static_cast<const char*>(ShieldUnitCatData(unit));
    if (!cat || !IsReadableAddress(cat + 0xC48, sizeof(long long)) ||
        !IsReadableAddress(cat + kCatDataClassStringOffset, 0x20)) {
        return 0;
    }
    if (!g_sin_class[0] || !StdStringEquals(cat + kCatDataClassStringOffset, g_sin_class)) {
        return 0;
    }
    return *reinterpret_cast<const long long*>(cat + 0xC48);
}

bool SinUnitCounts(void* unit) {
    return g_sin_rule_count > 0 && unit && !SinnerUnitIsDemon(unit) && SinCatId(unit) != 0 &&
           FollowUpCharacterAlive(unit) && ReadBattleKey(unit);
}

SinBattle* FindSinBattle(void* unit, bool make) {
    void* battle = ReadBattleKey(unit);
    for (SinBattle& b : g_sin_battles) {
        if (b.unit == unit && b.battle == battle && CharacterGenerationIs(unit, b.generation)) {
            return &b;
        }
    }
    if (!make) {
        return nullptr;
    }
    SinBattle& b = g_sin_battles[g_sin_battle_next];
    g_sin_battle_next = (g_sin_battle_next + 1) % kMaxSinBattles;
    b = {};
    b.unit = unit;
    b.battle = battle;
    b.cat_id = SinCatId(unit);
    if (!ReadCharacterGeneration(unit, &b.generation)) {
        b = {};
        return nullptr;
    }
    return &b;
}

void SinShowStacks(void* unit, int sin, int from, int to) {
    if (from == to) {
        return;
    }
    SinDispatchScope scope;
    const SinRule& rule = g_sin_rules[sin];
    if (to > from) {
        DispatchStatusThroughChain(unit, rule.status, to - from, unit);
        return;
    }
    char field[48];
    wsprintfA(field, "sin_%s", rule.name);
    const void* gon = g_sin_names_ability[0] ? AbilityDefinitionGon(g_sin_names_ability) : nullptr;
    void* node = gon ? GetGonFieldValue(gon, field) : nullptr;
    if (GonNodeType(node) == 0) {
        node = nullptr;
    }
    RemoveStatusThroughChain(unit, node, rule.status, unit);
    if (node && to > 0) {
        DispatchStatusThroughChain(unit, rule.status, to, unit);
    }
}

void SinRiders(void* unit, const SinRider* riders, int count, int stacks) {
    SinDispatchScope scope;
    for (int i = 0; i < count && stacks != 0; ++i) {
        DispatchStatusThroughChain(unit, riders[i].status, riders[i].per * stacks, unit);
    }
}

void SinBattleChange(SinBattle& b, int sin, int delta) {
    if (delta == 0 || sin < 0 || sin >= g_sin_rule_count) {
        return;
    }
    const SinRule& rule = g_sin_rules[sin];
    const int to = b.shown[sin] + delta < 0 ? 0 : b.shown[sin] + delta;
    delta = to - b.shown[sin];
    if (delta == 0) {
        return;
    }
    SinShowStacks(b.unit, sin, b.shown[sin], to);
    b.shown[sin] = to;
    SinRiders(b.unit, rule.self, rule.self_count, delta);
    if (to == 0 && b.low_on[sin]) {
        SinDispatchScope scope;
        b.low_on[sin] = false;
        DispatchStatusThroughChain(b.unit, rule.low_health.status, -rule.low_health.per, b.unit);
    }
    void* demons[16];
    const int n = SinnerDemonsOf(b.unit, demons, 16);
    for (int d = 0; d < n; ++d) {
        SinRiders(demons[d], rule.demon, rule.demon_count, delta);
    }
}

void SinApplyBattle(void* unit) {
    if (!SinUnitCounts(unit)) {
        return;
    }
    SinBattle* b = FindSinBattle(unit, true);
    if (!b || b->applied) {
        return;
    }
    b->applied = true;
    const SinCat* cat = FindSinCat(b->cat_id, false);
    if (!cat) {
        return;
    }
    int counts[kMaxSins] = {};
    for (int k = 0; k < cat->count; ++k) {
        if (cat->order[k] < g_sin_rule_count) {
            ++counts[cat->order[k]];
        }
    }
    for (int s = 0; s < g_sin_rule_count; ++s) {
        SinBattleChange(*b, s, counts[s]);
    }
    char text[96];
    wsprintfA(text, "sins: a Sinner came in with %d sin(s)", cat->count);
    SinLog(text);
}

bool SinGain(void* unit, int sin) {
    if (sin < 0 || sin >= g_sin_rule_count || !SinUnitCounts(unit)) {
        return false;
    }
    SinApplyBattle(unit);
    SinBattle* b = FindSinBattle(unit, true);
    SinCat* cat = b ? FindSinCat(b->cat_id, true) : nullptr;
    const SinRule& rule = g_sin_rules[sin];
    if (!cat || !SinCatAdd(*cat, sin, rule.max)) {
        return false;
    }
    SaveSins();
    SinBattleChange(*b, sin, 1);
    char text[96];
    wsprintfA(text, "sins: a Sinner gained %s", rule.name);
    SinLog(text);
    return true;
}

void SinRedeemOldest(void* unit) {
    if (!SinUnitCounts(unit)) {
        return;
    }
    SinApplyBattle(unit);
    SinBattle* b = FindSinBattle(unit, true);
    SinCat* cat = b ? FindSinCat(b->cat_id, false) : nullptr;
    const int sin = cat ? SinCatTakeOldest(*cat) : -1;
    if (sin < 0) {
        return;
    }
    SaveSins();
    SinBattleChange(*b, sin, -1);
    char text[96];
    wsprintfA(text, "sins: a Sinner redeemed %s", sin < g_sin_rule_count ? g_sin_rules[sin].name : "?");
    SinLog(text);
}

void SinGainWhen(void* unit, const char* kind) {
    for (int s = 0; s < g_sin_rule_count; ++s) {
        const SinRule& rule = g_sin_rules[s];
        for (int w = 0; w < rule.when_count; ++w) {
            if (SinWhenPlain(rule.when[w], kind)) {
                SinGain(unit, s);
                break;
            }
        }
    }
}

void SinGainCross(void* unit, const char* kind, int before, int after) {
    for (int s = 0; s < g_sin_rule_count; ++s) {
        const SinRule& rule = g_sin_rules[s];
        for (int w = 0; w < rule.when_count; ++w) {
            if (SinWhenCrossed(rule.when[w], kind, before, after)) {
                SinGain(unit, s);
                break;
            }
        }
    }
}

void SinGainWhenText(void* unit, const char* kind, const char* text) {
    for (int s = 0; s < g_sin_rule_count; ++s) {
        const SinRule& rule = g_sin_rules[s];
        for (int w = 0; w < rule.when_count; ++w) {
            if (SinWhenText(rule.when[w], kind, text)) {
                SinGain(unit, s);
                break;
            }
        }
    }
}

bool SinUnitTile(void* unit, BoardPosition* out) {
    void* tactics = unit ? FindCharacterTacticsObject(unit) : nullptr;
    return tactics && ReadTacticsPosition(tactics, out);
}

bool SinHostile(void* sinner, void* unit) {
    if (!unit || unit == sinner || UnitIsDead(unit) || !FollowUpCharacterAlive(unit) || SinnerUnitIsDemon(unit) ||
        !IsReadableAddress(static_cast<const char*>(unit) + kCharacterFactionOffset, sizeof(int))) {
        return false;
    }
    const int faction = *reinterpret_cast<const int*>(static_cast<const char*>(unit) + kCharacterFactionOffset);
    return faction != 0 && !EscrybaSameTeam(sinner, unit);
}

void SinAttract(void* from, void* sinner, const SinRider& r, int count) {
    BoardPosition here{};
    if (count <= 0 || !SinUnitTile(from, &here)) {
        return;
    }
    constexpr int kMaxUnits = 192;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(sinner, units, kMaxUnits);
    bool used[kMaxUnits] = {};
    for (int k = 0; k < count; ++k) {
        int best = -1, best_distance = 1 << 30;
        for (int i = 0; i < n; ++i) {
            BoardPosition at{};
            if (used[i] || !SinHostile(sinner, units[i]) || !SinUnitTile(units[i], &at)) {
                continue;
            }
            const int d = (at.x > here.x ? at.x - here.x : here.x - at.x) + (at.y > here.y ? at.y - here.y : here.y - at.y);
            if (d < best_distance) {
                best_distance = d;
                best = i;
            }
        }
        if (best < 0) {
            return;
        }
        used[best] = true;
        DispatchStatusThroughChain(units[best], r.status, r.per, from);
    }
}

void SinLowHealthCheck(void* unit) {
    SinBattle* b = FindSinBattle(unit, false);
    if (!b) {
        return;
    }
    int health = 0, max_health = 0;
    if (!ReadAt(unit, kCharacterCurrentHealthOffset, &health) || !ReadAt(unit, kCharacterMaxHealthOffset, &max_health) ||
        max_health <= 0) {
        return;
    }
    for (int s = 0; s < g_sin_rule_count; ++s) {
        const SinRule& rule = g_sin_rules[s];
        if (!rule.low_health.status[0]) {
            continue;
        }
        const bool low = b->shown[s] > 0 && SinIsLowHealth(health, max_health, rule.low_percent);
        if (low != b->low_on[s]) {
            SinDispatchScope scope;
            b->low_on[s] = low;
            DispatchStatusThroughChain(unit, rule.low_health.status, low ? rule.low_health.per : -rule.low_health.per,
                                       unit);
        }
    }
}

void SinTurnBeginAny(void* unit) {
    for (SinBattle& b : g_sin_battles) {
        if (!b.unit) {
            continue;
        }
        b.stat_gains = 0;
        if (b.unit != unit && b.battle == ReadBattleKey(unit) && CharacterGenerationIs(b.unit, b.generation)) {
            SinLowHealthCheck(b.unit);
        }
    }
}

struct SinTurnCount {
    void* unit;
    void* battle;
    int round;
    int turns;
};
SinTurnCount g_sin_turn_counts[64] = {};
int g_sin_turn_count_next = 0;

int SinCountTurn(void* unit, bool add) {
    void* battle = ReadBattleKey(unit);
    const int round = BattleRound(unit);
    for (SinTurnCount& t : g_sin_turn_counts) {
        if (t.unit == unit && t.battle == battle) {
            if (t.round != round) {
                t.round = round;
                t.turns = 0;
            }
            return add ? ++t.turns : t.turns;
        }
    }
    if (!add) {
        return 0;
    }
    SinTurnCount& t = g_sin_turn_counts[g_sin_turn_count_next];
    g_sin_turn_count_next = (g_sin_turn_count_next + 1) % 64;
    t = {unit, battle, round, 1};
    return 1;
}

void SinTurnBegin(void* unit) {
    SinnerDemonTurnBegin(unit);
    if (g_sin_rule_count == 0 || !unit) {
        return;
    }
    SinTurnBeginAny(unit);
    SinCountTurn(unit, true);
    if (!SinUnitCounts(unit)) {
        return;
    }
    SinApplyBattle(unit);
    SinBattle* b = FindSinBattle(unit, false);
    if (!b) {
        return;
    }
    b->walked = false;
    b->ally_hits = 0;
    b->food_pickups = 0;
    b->leeched = 0;
    ++b->turns;
    SinLowHealthCheck(unit);
    {
        constexpr int kMaxUnits = 192;
        static void* units[kMaxUnits];
        const int n = CollectBoardUnits(unit, units, kMaxUnits);
        const int mine = SinCountTurn(unit, false);
        bool more = false, any = false;
        for (int i = 0; i < n; ++i) {
            void* u = units[i];
            if (!u || u == unit || UnitIsDead(u) || SinnerUnitIsDemon(u) || !EscrybaSameTeam(unit, u)) {
                continue;
            }
            any = true;
            more = true;
            if (SinCountTurn(u, false) >= mine) {
                more = false;
                break;
            }
        }
        if (any && more && mine >= 2) {
            SinGainWhen(unit, "more_turns");
        }
    }
    int alpha = 0;
    if (ReadLiveStatusStacksByName(unit, "AlphaCat", &alpha) && alpha > 0) {
        ++b->alpha_turns;
        SinGainCross(unit, "alpha_turns", b->alpha_turns - 1, b->alpha_turns);
    }
    for (int s = 0; s < g_sin_rule_count; ++s) {
        const SinRule& rule = g_sin_rules[s];
        const int stacks = b->shown[s];
        if (stacks <= 0) {
            continue;
        }
        if (rule.turn_status[0] && rule.turn_chance > 0) {
            const int chance = rule.turn_chance * stacks;
            if (chance >= 100 || static_cast<int>(NextEvolveRandom() % 100) < chance) {
                DispatchStatusThroughChain(unit, rule.turn_status, rule.turn_per, unit);
                char text[96];
                wsprintfA(text, "sins: %s's roll gave %s", rule.name, rule.turn_status);
                SinLog(text);
            }
        }
        if (rule.attract.status[0]) {
            SinAttract(unit, unit, rule.attract, stacks);
            void* demons[16];
            const int n = SinnerDemonsOf(unit, demons, 16);
            for (int d = 0; d < n; ++d) {
                SinAttract(demons[d], unit, rule.attract, stacks);
            }
        }
        constexpr int kMaxUnits = 192;
        static void* units[kMaxUnits];
        if (rule.pull_to_top.status[0] || rule.bounty.status[0]) {
            const int n = CollectBoardUnits(unit, units, kMaxUnits);
            BoardPosition here{};
            const bool placed = SinUnitTile(unit, &here);
            void* top = nullptr;
            int top_health = -1;
            for (int i = 0; i < n; ++i) {
                if (!SinHostile(unit, units[i])) {
                    continue;
                }
                int health = 0;
                if (ReadAt(units[i], kCharacterCurrentHealthOffset, &health) && health > top_health) {
                    top_health = health;
                    top = units[i];
                }
                BoardPosition at{};
                int have = 0;
                if (rule.bounty.status[0] && placed && SinUnitTile(units[i], &at) &&
                    (at.x > here.x ? at.x - here.x : here.x - at.x) + (at.y > here.y ? at.y - here.y : here.y - at.y) <=
                        rule.bounty_range &&
                    !(ReadLiveStatusStacksByName(units[i], rule.bounty.status, &have) && have > 0)) {
                    DispatchStatusThroughChain(units[i], rule.bounty.status, rule.bounty.per, unit);
                }
            }
            int have = 0;
            if (rule.bounty.status[0] && !(ReadLiveStatusStacksByName(unit, rule.bounty.status, &have) && have > 0)) {
                DispatchStatusThroughChain(unit, rule.bounty.status, rule.bounty.per, unit);
            }
            if (rule.pull_to_top.status[0] && top) {
                DispatchStatusThroughChain(unit, rule.pull_to_top.status, rule.pull_to_top.per, top);
            }
        }
    }
}

struct SinForbiddenMemo {
    const void* key;
    bool forbidden;
};
SinForbiddenMemo g_sin_forbidden_memo[32] = {};
int g_sin_forbidden_next = 0;

bool SinAbilityIsForbidden(const void* ability) {
    const void* key = AbilityDefinitionKey(ability);
    for (const SinForbiddenMemo& m : g_sin_forbidden_memo) {
        if (m.key && m.key == key) {
            return m.forbidden;
        }
    }
    bool forbidden = false;
    const char* gon = IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))
                          ? *reinterpret_cast<const char* const*>(static_cast<const char*>(ability) + 0x28)
                          : nullptr;
    char id[kIdBufSize] = {};
    if (gon && StdStringReadValue(gon + 0x88, id, sizeof(id))) {
        forbidden = SinIdHasForbidden(id);
    }
    const void* meta = gon ? GonFieldNode(gon, "meta") : nullptr;
    char desc[kIdBufSize] = {};
    static wchar_t text[2048];
    if (!forbidden && GonNodeType(meta) == 3 && ReadGonFieldString(meta, "desc", desc, sizeof(desc)) &&
        StandLookupText(desc, text, 2048)) {
        forbidden = SinTextHasConsequence(text);
    }
    g_sin_forbidden_memo[g_sin_forbidden_next] = {key, forbidden};
    g_sin_forbidden_next = (g_sin_forbidden_next + 1) % 32;
    return forbidden;
}

void SinOnTrigger(void* ability, void* caster) {
    if (g_sin_rule_count == 0 || !ability || !caster) {
        return;
    }
    SinBattle* b = FindSinBattle(caster, false);
    if (!b) {
        return;
    }
    if (IsReadableAddress(static_cast<const char*>(ability) + kAbilityRangeModeStorageOffset, sizeof(int)) &&
        *reinterpret_cast<const int*>(static_cast<const char*>(ability) + kAbilityRangeModeStorageOffset) == 1) {
        b->walked = true;
    }
    if (SinAbilityIsForbidden(ability)) {
        SinGainWhen(caster, "forbidden");
    }
    const char* gon = IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))
                          ? *reinterpret_cast<const char* const*>(static_cast<const char*>(ability) + 0x28)
                          : nullptr;
    const void* meta = gon ? GonFieldNode(gon, "meta") : nullptr;
    char cls[64] = {};
    if (GonNodeType(meta) == 3 && ReadGonFieldString(meta, "class", cls, sizeof(cls)) && cls[0]) {
        SinGainWhenText(caster, "class_spell", cls);
    }
    const void* cost = gon ? GonFieldNode(gon, "cost") : nullptr;
    int coins = 0;
    if (GonNodeType(cost) == 3 && ReadGonSignedInt(cost, "coins", 1, 100000, &coins) && coins > 0) {
        const int before = b->coins_spent;
        b->coins_spent += coins;
        for (int s = 0; s < g_sin_rule_count; ++s) {
            for (int w = 0; w < g_sin_rules[s].when_count; ++w) {
                const SinWhen& when = g_sin_rules[s].when[w];
                if (TextEquals(when.kind, "coin_spend") && before <= when.arg && b->coins_spent > when.arg) {
                    SinGain(caster, s);
                    break;
                }
            }
        }
    }
}

struct SinHitWatch {
    void* attacker;
    bool ally;
    int before;
    int health_before;
    int attacker_health;
    bool mad;
    bool charmed;
    bool lifesteal;
    bool leech;
    bool victim_sinner;
};

SinHitWatch SinHitBefore(void* character, const void* damage_instance) {
    SinHitWatch w = {};
    if (g_sin_rule_count == 0 || !character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return w;
    }
    void* attacker = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(damage_instance) + 0x10);
    if (!attacker) {
        attacker = DamageInstanceAttacker(damage_instance);
    }
    w.victim_sinner = FindSinBattle(character, false) != nullptr;
    if (!attacker || attacker == character || !FindSinBattle(attacker, false)) {
        return w;
    }
    w.attacker = attacker;
    w.ally = EscrybaSameTeam(attacker, character);
    w.before = ReadHealthPlusShield(character);
    ReadAt(character, kCharacterCurrentHealthOffset, &w.health_before);
    ReadAt(attacker, kCharacterCurrentHealthOffset, &w.attacker_health);
    int v = 0;
    w.mad = ReadLiveStatusStacksByName(attacker, "Madness", &v) && v > 0;
    w.charmed = ReadLiveStatusStacksByName(attacker, "Charmed", &v) && v > 0;
    w.leech = ReadLiveStatusStacksByName(attacker, "Leech", &v) && v > 0;
    w.lifesteal = w.leech || (ReadLiveStatusStacksByName(attacker, "Lifesteal", &v) && v > 0);
    return w;
}

void SinHitAfter(void* character, const SinHitWatch& w) {
    if (w.victim_sinner) {
        SinLowHealthCheck(character);
    }
    SinBattle* b = w.attacker ? FindSinBattle(w.attacker, false) : nullptr;
    if (!b) {
        return;
    }
    int after = 1;
    ReadAt(character, kCharacterCurrentHealthOffset, &after);
    const int health_damage = w.health_before > after ? w.health_before - (after > 0 ? after : 0) : 0;
    const bool his_turn = g_panel_turn_unit == w.attacker;
    if (his_turn && w.ally && ReadHealthPlusShield(character) < w.before) {
        ++b->ally_hits;
        SinGainCross(w.attacker, "ally_hits", b->ally_hits - 1, b->ally_hits);
    }
    if (w.ally && w.health_before > 0 && after <= 0) {
        if (w.mad) {
            SinGainWhen(w.attacker, "ally_down_mad");
        }
        if (w.charmed) {
            SinGainWhen(w.attacker, "ally_down_charmed");
        }
    }
    if (w.lifesteal) {
        int now = 0;
        ReadAt(w.attacker, kCharacterCurrentHealthOffset, &now);
        const int healed = now > w.attacker_health ? now - w.attacker_health : health_damage;
        if (healed > 0) {
            SinGainWhen(w.attacker, "lifesteal");
            if (w.leech && his_turn) {
                b->leeched += healed;
            }
        }
    }
    SinLowHealthCheck(w.attacker);
}

void SinOnPickup(void* pickup, void* collector) {
    SinBattle* b = g_sin_rule_count > 0 && collector ? FindSinBattle(collector, false) : nullptr;
    if (!b || !pickup || !IsReadableAddress(static_cast<char*>(pickup) + kPickupOwnerOffset, sizeof(void*))) {
        return;
    }
    void* unit = *reinterpret_cast<void**>(static_cast<char*>(pickup) + kPickupOwnerOffset);
    char name[96] = {};
    if (!unit) {
        return;
    }
    if (UnitDataHasTag(unit, "food") == 1 && g_panel_turn_unit == collector) {
        ++b->food_pickups;
        SinGainCross(collector, "food_pickups", b->food_pickups - 1, b->food_pickups);
    }
    if (!IsReadableAddress(static_cast<char*>(unit) + kCharacterNameKeyOffset, sizeof(GameString)) ||
        !StdStringReadValue(static_cast<char*>(unit) + kCharacterNameKeyOffset, name, sizeof(name))) {
        return;
    }
    const int coins = SinCoinsOfName(name);
    if (coins <= 0) {
        return;
    }
    SinGainCross(collector, "coin_stack", 0, coins);
    for (int s = 0; s < g_sin_rule_count; ++s) {
        const SinRule& rule = g_sin_rules[s];
        if (rule.coin_demon.status[0] && b->shown[s] > 0) {
            void* demons[16];
            const int n = SinnerDemonsOf(collector, demons, 16);
            for (int d = 0; d < n; ++d) {
                DispatchStatusThroughChain(demons[d], rule.coin_demon.status, rule.coin_demon.per, collector);
            }
        }
    }
}

bool SinIsStatUp(const char* id, int* weight) {
    static const char* const kStats[] = {"StrengthUp", "DexterityUp", "ConstitutionUp", "IntelligenceUp",
                                         "SpeedUp", "CharismaUp", "LuckUp"};
    const char* name = id;
    if (name[0] == 'T' && name[1] == 'e' && name[2] == 'm' && name[3] == 'p') {
        name += 4;
    }
    if (TextEquals(name, "AllStatsUp")) {
        *weight = 7;
        return true;
    }
    for (const char* s : kStats) {
        if (TextEquals(name, s)) {
            *weight = 1;
            return true;
        }
    }
    return false;
}

void SinOnEffect(void* effect_name, const char* id, void* target, int amount, void* source) {
    if (g_sin_rule_count == 0 || !target || g_sin_dispatch_depth > 0) {
        return;
    }
    int weight = 0;
    if (amount > 0 && SinIsStatUp(id, &weight)) {
        if (SinBattle* t = FindSinBattle(target, false)) {
            const int before = t->stat_gains;
            t->stat_gains += amount * weight;
            SinGainCross(target, "stat_gains", before, t->stat_gains);
        }
    }
    if (!source || source == target || !FindSinBattle(source, false) || !EscrybaSameTeam(source, target) ||
        SinnerUnitIsDemon(target)) {
        return;
    }
    if (TextEquals(id, "StealTurn")) {
        SinGainWhen(source, "steal_turn");
        return;
    }
    if (SinIsStealName(id)) {
        SinGainWhen(source, "ally_steal");
    }
    if (amount != 0 && StatusIsDebuff(effect_name, amount)) {
        SinGainWhen(source, "ally_debuff");
    }
}

bool SinNoWalkBefore(void* unit) {
    if (!SinUnitCounts(unit)) {
        return false;
    }
    SinBattle* b = FindSinBattle(unit, false);
    if (!b || b->walked || !g_character_find_ability || !g_original_ability_availability) {
        return false;
    }
    GameString name;
    void* move = nullptr;
    if (InitGameString(&name, "DefaultMove")) {
        move = g_character_find_ability(unit, &name, true);
        FreeGameString(&name);
    }
    return move && g_original_ability_availability(move);
}

void SinNoWalkAfter(void* unit, bool no_walk) {
    if (no_walk) {
        SinGainWhen(unit, "no_walk");
    }
    if (SinBattle* b = g_sin_rule_count > 0 ? FindSinBattle(unit, false) : nullptr) {
        SinGainCross(unit, "leech", 0, b->leeched);
        b->leeched = 0;
    }
}
