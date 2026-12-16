constexpr std::uint32_t kCatAddInjuryRva = 0xCF090;
constexpr std::uint32_t kCatRemoveInjuryRva = 0xCF5F0;
constexpr unsigned char kExpectedCatInjuryPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x50, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54,
};
constexpr std::uint32_t kBattleEndLoopRva = 0x364A80;
constexpr unsigned char kExpectedBattleEndLoopPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83,
};
constexpr int kCatDataInjuryStatsOffset = 0x728;
constexpr int kInjurySlots = 16;
constexpr int kInjuryStatCount = 7;
constexpr int kInjuryNameSize = 16;

using CatInjuryFn = void(__fastcall*)(void* cat, void* name);
using BattleEndLoopFn = void(__fastcall*)(void* closure);
CatInjuryFn g_original_cat_add_injury = nullptr;
BattleEndLoopFn g_original_battle_end_loop = nullptr;
bool g_temp_injury_remove_ok = false;

struct TempInjuryRule {
    char cls[64];
    bool half_stats;
};
constexpr int kMaxTempInjuryRules = 8;
TempInjuryRule g_temp_injury_rules[kMaxTempInjuryRules] = {};
int g_temp_injury_rule_count = 0;

struct TempInjuryCat {
    void* cat;
    long long cat_id;
    int battle;
    int base[kInjurySlots];
    int gained[kInjurySlots];
    char names[kInjurySlots][kInjuryNameSize];
};
constexpr int kMaxTempInjuryCats = 8;
TempInjuryCat g_temp_injury_cats[kMaxTempInjuryCats] = {};
int g_temp_injury_active = 0;
int g_temp_injury_battle = 1;
volatile LONG g_temp_injury_logs = 0;

bool HouseScreenUp();

void BuildTempInjuryRules() {
    g_temp_injury_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_temp_injury_rule_count < kMaxTempInjuryRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "temp_injuries") || !rule.passive[0]) {
            continue;
        }
        TempInjuryRule& out = g_temp_injury_rules[g_temp_injury_rule_count++];
        out = {};
        CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
        char flag[16] = {};
        GetRuleArg(rule.args, "half_stats", flag, sizeof(flag));
        out.half_stats = TextEquals(flag, "true");
    }
    if (g_temp_injury_rule_count > 0) {
        char text[96];
        wsprintfA(text, "rules: %d temp_injuries line(s)", g_temp_injury_rule_count);
        Log(kOwner, text);
    }
}

struct DownedInjuryRule {
    char tag[kIdBufSize];
    char injury[kInjuryNameSize];
};
constexpr int kMaxDownedInjuryRules = 8;
constexpr ULONGLONG kDownedInjuryWindowMs = 3000;
DownedInjuryRule g_downed_injury_rules[kMaxDownedInjuryRules] = {};
int g_downed_injury_rule_count = 0;
volatile LONG g_downed_injury_logs = 0;
bool UnitHasRingTag(void* character, const char* tag);

void BuildDownedInjuryRules() {
    g_downed_injury_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_downed_injury_rule_count < kMaxDownedInjuryRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "downed_injury") || !rule.passive[0]) {
            continue;
        }
        DownedInjuryRule out = {};
        CopyRuleText(out.tag, sizeof(out.tag), rule.passive);
        GetRuleArg(rule.args, "injury", out.injury, sizeof(out.injury));
        if (!out.injury[0]) {
            Log(kOwner, "rules: downed_injury needs injury=<injuries.gon entry>; skipped");
            continue;
        }
        g_downed_injury_rules[g_downed_injury_rule_count++] = out;
    }
}

const char* DownedInjuryFor(const void* cat) {
    if (g_downed_injury_rule_count <= 0 || !cat || !CombatScreenUp()) {
        return nullptr;
    }
    const ULONGLONG now = GetTickCount64();
    for (const LastHit& hit : g_last_hits) {
        if (!hit.target || !hit.source || now - hit.tick > kDownedInjuryWindowMs ||
            ShieldUnitCatData(hit.target) != cat || !FindCharacterTacticsObject(hit.source)) {
            continue;
        }
        for (int i = 0; i < g_downed_injury_rule_count; ++i) {
            if (UnitHasRingTag(hit.source, g_downed_injury_rules[i].tag)) {
                return g_downed_injury_rules[i].injury;
            }
        }
        return nullptr;
    }
    return nullptr;
}

void DownedInjurySwap(const void* cat, void* name) {
    const char* swap = DownedInjuryFor(cat);
    GameString* s = static_cast<GameString*>(name);
    char id[kInjuryNameSize] = {};
    if (!swap || !IsWritableAddress(s, sizeof(GameString)) || s->capacity != 0x0F ||
        !StdStringReadValue(name, id, sizeof(id)) || TextEquals(id, swap)) {
        return;
    }
    InitGameString(s, swap);
    if (InterlockedIncrement(&g_downed_injury_logs) <= 20) {
        char text[120];
        wsprintfA(text, "downed_injury: %s became %s (the last hit was a tagged unit's)", id, swap);
        Log(kOwner, text);
    }
}

const TempInjuryRule* TempInjuryRuleForCat(const void* cat) {
    const char* c = static_cast<const char*>(cat);
    if (!c || g_temp_injury_rule_count <= 0 ||
        !IsReadableAddress(c + kCatDataClassStringOffset, 0x20)) {
        return nullptr;
    }
    for (int r = 0; r < g_temp_injury_rule_count; ++r) {
        if (StdStringEquals(c + kCatDataClassStringOffset, g_temp_injury_rules[r].cls)) {
            return &g_temp_injury_rules[r];
        }
    }
    return nullptr;
}

long long TempInjuryCatId(const void* cat) {
    const char* c = static_cast<const char*>(cat);
    if (!c || !IsReadableAddress(c + kCatDataCatIdOffset, sizeof(long long))) {
        return 0;
    }
    return *reinterpret_cast<const long long*>(c + kCatDataCatIdOffset);
}

int* TempInjuryCounts(void* cat) {
    char* c = static_cast<char*>(cat);
    if (!c || !IsWritableAddress(c + kCatDataInjuryStatsOffset,
                                 kCatDataInjuryCountsOffset + kInjurySlots * sizeof(int) -
                                     kCatDataInjuryStatsOffset)) {
        return nullptr;
    }
    return reinterpret_cast<int*>(c + kCatDataInjuryCountsOffset);
}

TempInjuryCat* FindTempInjuryCat(long long cat_id) {
    if (!cat_id || g_temp_injury_active <= 0) {
        return nullptr;
    }
    for (TempInjuryCat& e : g_temp_injury_cats) {
        if (e.cat_id == cat_id) {
            return &e;
        }
    }
    return nullptr;
}

void TempInjuryLog(const char* what, long long cat_id, int number) {
    if (InterlockedIncrement(&g_temp_injury_logs) > 60) {
        return;
    }
    char text[160];
    wsprintfA(text, "temp_injuries: cat %I64d %s (%d)", cat_id, what, number);
    Log(kOwner, text);
}

int RemainingBattleInjuries(const TempInjuryCat& e, int slot, int live) {
    if (slot < 0 || slot >= kInjurySlots || !e.names[slot][0] || live <= e.base[slot]) return 0;
    const int extra = live - e.base[slot];
    return extra < e.gained[slot] ? extra : e.gained[slot];
}

bool KeepBattleInjury(TempInjuryCat& e, int slot, int live) {
    if (!RemainingBattleInjuries(e, slot, live)) return false;
    ++e.base[slot];
    --e.gained[slot];
    return true;
}

void UndoTempInjuries(TempInjuryCat* e, void* cat, const char* why) {
    int removed = 0;
    int* counts = TempInjuryCounts(cat);
    if (counts && g_temp_injury_remove_ok && g_game_base && TempInjuryCatId(cat) == e->cat_id) {
        const CatInjuryFn remove =
            reinterpret_cast<CatInjuryFn>(g_game_base + kCatRemoveInjuryRva);
        for (int slot = 0; slot < kInjurySlots; ++slot) {
            int left = RemainingBattleInjuries(*e, slot, counts[slot]);
            for (; left > 0 && e->names[slot][0]; --left) {
                GameString name;
                if (!InitGameString(&name, e->names[slot])) {
                    break;
                }
                remove(cat, &name);
                ++removed;
            }
        }
    }
    TempInjuryLog(why, e->cat_id, removed);
    MemoryZeroBytes(e, sizeof(*e));
    if (g_temp_injury_active > 0) {
        --g_temp_injury_active;
    }
}

void UndoOldTempInjuries(void* cat) {
    if (g_temp_injury_active <= 0) {
        return;
    }
    TempInjuryCat* e = FindTempInjuryCat(TempInjuryCatId(cat));
    if (e && e->battle != g_temp_injury_battle) {
        UndoTempInjuries(e, cat, "old battle's injuries taken back");
    }
}

void NoteTempInjury(void* cat, const int* before, const char* name) {
    const int* counts = TempInjuryCounts(cat);
    const long long cat_id = TempInjuryCatId(cat);
    if (!counts || !cat_id) {
        return;
    }
    for (int slot = 0; slot < kInjurySlots; ++slot) {
        const int more = counts[slot] - before[slot];
        if (more <= 0) {
            continue;
        }
        TempInjuryCat* e = FindTempInjuryCat(cat_id);
        if (!e) {
            for (TempInjuryCat& free_slot : g_temp_injury_cats) {
                if (!free_slot.cat_id) {
                    e = &free_slot;
                    break;
                }
            }
            if (!e) {
                TempInjuryLog("has no free slot, this injury stays", cat_id, slot);
                return;
            }
            MemoryZeroBytes(e, sizeof(*e));
            e->cat = cat;
            e->cat_id = cat_id;
            e->battle = g_temp_injury_battle;
            MemoryCopyBytes(e->base, before, sizeof(e->base));
            ++g_temp_injury_active;
        }
        e->cat = cat;
        if (before[slot] < e->base[slot]) e->base[slot] = before[slot];
        e->gained[slot] = RemainingBattleInjuries(*e, slot, before[slot]) + more;
        lstrcpynA(e->names[slot], name, kInjuryNameSize);
        TempInjuryLog("got a battle injury, slot", cat_id, slot);
    }
}

struct InjuryCastRule;
const InjuryCastRule* InjuryCastRuleForCat(const void* cat);
void InjuryCastAfterGain(void* cat);

void HitInjuryNoteAdd(void* cat, const char* name);

void __fastcall Hook_CatAddInjury(void* cat, void* name) {
    CatInjuryFn original = g_original_cat_add_injury;
    if (!original) {
        return;
    }
    bool watch = false;
    char id[kInjuryNameSize] = {};
    int before[kInjurySlots] = {};
    DownedInjurySwap(cat, name);
    if (g_temp_injury_remove_ok && TempInjuryRuleForCat(cat)) {
        UndoOldTempInjuries(cat);
        const int* counts = TempInjuryCounts(cat);
        if (counts && CombatScreenUp() && StdStringReadValue(name, id, sizeof(id)) && id[0]) {
            MemoryCopyBytes(before, counts, sizeof(before));
            watch = true;
        }
    }
    const bool casts = InjuryCastRuleForCat(cat) != nullptr;
    original(cat, name);
    if (watch) {
        NoteTempInjury(cat, before, id);
        const int* after = TempInjuryCounts(cat);
        bool added = false;
        for (int slot = 0; after && slot < kInjurySlots && !added; ++slot) {
            added = after[slot] > before[slot];
        }
        if (added) {
            HitInjuryNoteAdd(cat, id);
        }
    }
    if (casts && CombatScreenUp()) {
        InjuryCastAfterGain(cat);
    }
}

void TempInjuriesBattleEnd(void* character) {
    if (g_temp_injury_active <= 0) {
        return;
    }
    void* cat = ShieldUnitCatData(character);
    TempInjuryCat* e = cat ? FindTempInjuryCat(TempInjuryCatId(cat)) : nullptr;
    if (e) {
        UndoTempInjuries(e, cat, "left the battle, injuries taken back");
    }
}

void __fastcall Hook_BattleEndLoop(void* closure) {
    for (TempInjuryCat& e : g_temp_injury_cats) {
        if (g_temp_injury_active > 0 && e.cat_id && e.battle == g_temp_injury_battle) {
            UndoTempInjuries(&e, e.cat, "battle over, injuries taken back");
        }
    }
    if (g_original_battle_end_loop) {
        g_original_battle_end_loop(closure);
    }
}

void TempInjuriesNewLevel() {
    ++g_temp_injury_battle;
}

void PollTempInjuries() {
    if (g_temp_injury_active <= 0 || !HouseScreenUp()) {
        return;
    }
    for (TempInjuryCat& e : g_temp_injury_cats) {
        if (e.cat_id && e.battle == g_temp_injury_battle) {
            e.battle = 0;
        }
    }
}

void TempInjuriesBeforeStats(void* cat) {
    if (g_temp_injury_active > 0) {
        UndoOldTempInjuries(cat);
    }
}

void HalfInjuryStats(const void* cat, int* out) {
    const TempInjuryRule* rule = TempInjuryRuleForCat(cat);
    const char* c = static_cast<const char*>(cat);
    if (!rule || !rule->half_stats || !out ||
        !IsReadableAddress(c + kCatDataInjuryStatsOffset, kInjuryStatCount * sizeof(int)) ||
        !IsWritableAddress(out, kInjuryStatCount * sizeof(int))) {
        return;
    }
    const int* penalty = reinterpret_cast<const int*>(c + kCatDataInjuryStatsOffset);
    for (int i = 0; i < kInjuryStatCount; ++i) {
        if (penalty[i] < 0) {
            const int lost = -penalty[i];
            out[i] += lost - lost / 2;
        }
    }
}

struct InjuryCastEntry {
    int slot;
    char ability[kIdBufSize];
    int from;
    int every;
};
constexpr int kMaxInjuryCastEntries = 32;
struct InjuryCastRule {
    char cls[64];
    InjuryCastEntry entries[kMaxInjuryCastEntries];
    int count;
};
constexpr int kMaxInjuryCastRules = 4;
InjuryCastRule g_injury_cast_rules[kMaxInjuryCastRules] = {};
int g_injury_cast_rule_count = 0;

struct InjuryCastCat {
    long long cat_id;
    void* battle;
    void* character;
    int applied[kInjurySlots];
};
constexpr int kMaxInjuryCastCats = 8;
InjuryCastCat g_injury_cast_cats[kMaxInjuryCastCats] = {};

struct InjuryCastPending {
    void* unit;
    void* battle;
    void* node;
};
constexpr int kMaxInjuryCastPending = 128;
InjuryCastPending g_injury_cast_pending[kMaxInjuryCastPending] = {};
int g_injury_cast_pending_next = 0;
int g_injury_cast_pending_live = 0;
volatile LONG g_logged_injury_cast = 0;
volatile LONG g_logged_injury_cast_missing = 0;
volatile LONG g_logged_injury_cast_key = 0;

const char* const kInjurySlotNames[] = {"str", "dex", "con", "int", "cha", "spd", "lck",
                                        "burned", "bleeding", "poisoned", "cursed", "radiated"};

int InjurySlotOf(const char* key) {
    for (int i = 0; i < static_cast<int>(sizeof(kInjurySlotNames) / sizeof(kInjurySlotNames[0])); ++i) {
        if (TextEquals(key, kInjurySlotNames[i])) {
            return i;
        }
    }
    int value = 0;
    int digits = 0;
    for (; key[digits] >= '0' && key[digits] <= '9' && digits < 3; ++digits) {
        value = value * 10 + (key[digits] - '0');
    }
    return (digits > 0 && !key[digits] && value < kInjurySlots) ? value : -1;
}

void ParseInjuryCastArgs(InjuryCastRule& out, const char* args) {
    const char* cursor = args;
    while (*cursor) {
        while (*cursor == ' ') {
            ++cursor;
        }
        const char* token = cursor;
        while (*cursor && *cursor != ' ') {
            ++cursor;
        }
        const char* eq = token;
        while (eq < cursor && *eq != '=') {
            ++eq;
        }
        if (eq == token || eq >= cursor) {
            continue;
        }
        char key[16];
        CopyRuleToken(key, sizeof(key), token, static_cast<SIZE_T>(eq - token));
        const int slot = InjurySlotOf(key);
        if (slot < 0) {
            LogOnce(&g_logged_injury_cast_key, kOwner,
                    "rules: injury_cast has an injury name it does not know (use the id number); skipped");
            continue;
        }
        const char* item = eq + 1;
        while (item < cursor && out.count < kMaxInjuryCastEntries) {
            const char* end = item;
            while (end < cursor && *end != ',') {
                ++end;
            }
            InjuryCastEntry& e = out.entries[out.count];
            e = {};
            e.slot = slot;
            e.from = 1;
            e.every = 1;
            const char* p = item;
            while (p < end && *p != ':') {
                ++p;
            }
            CopyRuleToken(e.ability, sizeof(e.ability), item, static_cast<SIZE_T>(p - item));
            for (int field = 0; p < end; ++field) {
                ++p;
                int value = 0;
                while (p < end && *p >= '0' && *p <= '9') {
                    value = value * 10 + (*p - '0');
                    ++p;
                }
                if (field == 0 && value > 0) {
                    e.from = value;
                } else if (field == 1 && value > 0) {
                    e.every = value;
                }
                while (p < end && *p != ':') {
                    ++p;
                }
            }
            if (e.ability[0]) {
                ++out.count;
            }
            item = end < cursor ? end + 1 : end;
        }
    }
}

void BuildInjuryCastRules() {
    g_injury_cast_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_injury_cast_rule_count < kMaxInjuryCastRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "injury_cast") || !rule.passive[0]) {
            continue;
        }
        InjuryCastRule& out = g_injury_cast_rules[g_injury_cast_rule_count];
        out = {};
        CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
        ParseInjuryCastArgs(out, rule.args);
        if (out.count > 0) {
            ++g_injury_cast_rule_count;
        }
    }
    if (g_injury_cast_rule_count > 0) {
        char text[96];
        wsprintfA(text, "rules: %d injury_cast line(s), %d cast(s) on the first", g_injury_cast_rule_count,
                  g_injury_cast_rules[0].count);
        Log(kOwner, text);
    }
}

const InjuryCastRule* InjuryCastRuleForCat(const void* cat) {
    const char* c = static_cast<const char*>(cat);
    if (!c || g_injury_cast_rule_count <= 0 ||
        !IsReadableAddress(c + kCatDataClassStringOffset, 0x20)) {
        return nullptr;
    }
    for (int r = 0; r < g_injury_cast_rule_count; ++r) {
        if (StdStringEquals(c + kCatDataClassStringOffset, g_injury_cast_rules[r].cls)) {
            return &g_injury_cast_rules[r];
        }
    }
    return nullptr;
}

void RunInjuryCast(std::uintptr_t payload) {
    InjuryCastPending& entry = g_injury_cast_pending[payload % kMaxInjuryCastPending];
    void* unit = entry.unit;
    void* node = entry.node;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (g_injury_cast_pending_live > 0) {
        --g_injury_cast_pending_live;
    }
    if (!unit || !node || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
        return;
    }
    DispatchEffectNode(unit, "ForceUseAbility", node);
    LogOnce(&g_logged_injury_cast, kOwner, "injury_cast: a cat cast an injury's ability");
}

void QueueInjuryCast(void* unit, const char* ability) {
    const void* gon = AbilityDefinitionGon(ability);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) == 0) {
        LogOnce(&g_logged_injury_cast_missing, kOwner,
                "injury_cast: a cast ability is missing or has no self_force field");
        return;
    }
    const int slot = g_injury_cast_pending_next;
    g_injury_cast_pending_next = (slot + 1) % kMaxInjuryCastPending;
    g_injury_cast_pending[slot] = {unit, ReadBattleKey(unit), node};
    ++g_injury_cast_pending_live;
    if (!QueueGameCallback(unit, &RunInjuryCast, static_cast<std::uintptr_t>(slot))) {
        RunInjuryCast(static_cast<std::uintptr_t>(slot));
    }
}

void InjuryCastSync(void* unit) {
    void* cat = ShieldUnitCatData(unit);
    const InjuryCastRule* rule = InjuryCastRuleForCat(cat);
    if (!rule || UnitIsDead(unit) || !FollowUpCharacterAlive(unit)) {
        return;
    }
    const int* counts = TempInjuryCounts(cat);
    const long long cat_id = TempInjuryCatId(cat);
    void* battle = ReadBattleKey(unit);
    if (!counts || !cat_id || !battle) {
        return;
    }
    InjuryCastCat* state = nullptr;
    InjuryCastCat* spare = nullptr;
    for (InjuryCastCat& c : g_injury_cast_cats) {
        if (c.cat_id == cat_id) {
            state = &c;
            break;
        }
        if (!spare && (!c.cat_id || c.battle != battle)) {
            spare = &c;
        }
    }
    if (!state) {
        if (!spare) {
            return;
        }
        state = spare;
        MemoryZeroBytes(state, sizeof(*state));
        state->cat_id = cat_id;
    }
    if (state->battle != battle) {
        MemoryZeroBytes(state->applied, sizeof(state->applied));
        state->battle = battle;
        g_injury_cast_pending_live = 0;
    }
    state->character = unit;
    for (int slot = 0; slot < kInjurySlots; ++slot) {
        while (state->applied[slot] < counts[slot]) {
            if (g_injury_cast_pending_live >= kMaxInjuryCastPending - rule->count) {
                return;
            }
            const int nth = ++state->applied[slot];
            for (int i = 0; i < rule->count; ++i) {
                const InjuryCastEntry& e = rule->entries[i];
                if (e.slot == slot && nth >= e.from && (nth - e.from) % e.every == 0) {
                    QueueInjuryCast(unit, e.ability);
                }
            }
        }
    }
}

void InjuryCastTurnBegin(void* character) {
    if (g_injury_cast_rule_count <= 0 || !character) {
        return;
    }
    void* cats[16];
    const int count = CollectPlayerCats(character, cats, 16);
    for (int i = 0; i < count; ++i) {
        InjuryCastSync(cats[i]);
    }
}

void InjuryCastAfterGain(void* cat) {
    const long long cat_id = TempInjuryCatId(cat);
    if (!cat_id) {
        return;
    }
    for (InjuryCastCat& c : g_injury_cast_cats) {
        if (c.cat_id != cat_id || !c.character) {
            continue;
        }
        if (ShieldUnitCatData(c.character) == cat && ReadBattleKey(c.character) == c.battle) {
            InjuryCastSync(c.character);
        }
        return;
    }
}

constexpr SIZE_T kDamageInstanceCritMultiplierOffset = 0x50;
constexpr SIZE_T kDamageInstanceFlagsOffset = 0x59;
constexpr unsigned char kDamageInstanceCritFlag = 8;

struct InjuryCritRule {
    char cls[64];
    int slot;
    int damage;
    char status[kIdBufSize];
};
constexpr int kMaxInjuryCritRules = 4;
InjuryCritRule g_injury_crit_rules[kMaxInjuryCritRules] = {};
int g_injury_crit_rule_count = 0;
bool g_injury_crit_watching = false;
bool g_injury_crit_rolled = false;
volatile LONG g_logged_injury_crit = 0;

struct InjuryCritWatch {
    void* attacker;
    const InjuryCritRule* rule;
    int count;
    bool flagged;
    bool prev_watching;
    bool prev_rolled;
};

void BuildInjuryCritRules() {
    g_injury_crit_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_injury_crit_rule_count < kMaxInjuryCritRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "injury_crit") || !rule.passive[0]) {
            continue;
        }
        InjuryCritRule& out = g_injury_crit_rules[g_injury_crit_rule_count];
        out = {};
        CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
        char key[16] = {};
        GetRuleArg(rule.args, "injury", key, sizeof(key));
        out.slot = InjurySlotOf(key);
        out.damage = RuleArgInt(rule.args, "damage", 0);
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        if (out.slot >= 0 && (out.damage != 0 || out.status[0])) {
            ++g_injury_crit_rule_count;
        } else {
            Log(kOwner, "rules: injury_crit needs injury= and damage= or status=; line ignored");
        }
    }
}

int InjuryCritCount(void* attacker, void* victim, const InjuryCritRule** rule_out) {
    if (g_injury_crit_rule_count <= 0 || !attacker || attacker == victim) {
        return 0;
    }
    void* cat = ShieldUnitCatData(attacker);
    const char* c = static_cast<const char*>(cat);
    if (!c || !IsReadableAddress(c + kCatDataClassStringOffset, 0x20)) {
        return 0;
    }
    const int* counts = TempInjuryCounts(cat);
    for (int r = 0; counts && r < g_injury_crit_rule_count; ++r) {
        const InjuryCritRule& rule = g_injury_crit_rules[r];
        if (StdStringEquals(c + kCatDataClassStringOffset, rule.cls) && counts[rule.slot] > 0) {
            *rule_out = &rule;
            return counts[rule.slot];
        }
    }
    return 0;
}

const void* InjuryCritDamageFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (g_injury_crit_rule_count <= 0 || !victim || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const InjuryCritRule* rule = nullptr;
    const int count = InjuryCritCount(DamageInstanceAttacker(damage_instance), victim, &rule);
    if (count <= 0 || rule->damage == 0) {
        return damage_instance;
    }
    if (buffer != damage_instance) {
        MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    }
    double multiplier = 0.0;
    MemoryCopyBytes(&multiplier, buffer + kDamageInstanceCritMultiplierOffset, sizeof(multiplier));
    multiplier *= 1.0 + count * rule->damage / 100.0;
    MemoryCopyBytes(buffer + kDamageInstanceCritMultiplierOffset, &multiplier, sizeof(multiplier));
    return buffer;
}

InjuryCritWatch InjuryCritBefore(void* victim, const void* damage_instance) {
    InjuryCritWatch watch = {};
    watch.prev_watching = g_injury_crit_watching;
    watch.prev_rolled = g_injury_crit_rolled;
    if (g_injury_crit_rule_count > 0 && victim && damage_instance &&
        IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        void* attacker = DamageInstanceAttacker(damage_instance);
        watch.count = InjuryCritCount(attacker, victim, &watch.rule);
        if (watch.count > 0) {
            watch.attacker = attacker;
            watch.flagged = (*(static_cast<const unsigned char*>(damage_instance) +
                               kDamageInstanceFlagsOffset) & kDamageInstanceCritFlag) != 0;
        }
    }
    g_injury_crit_watching = watch.count > 0;
    g_injury_crit_rolled = false;
    return watch;
}

void InjuryCritNoteRoll(bool crit_site, bool passed) {
    if (g_injury_crit_watching && crit_site && passed) {
        g_injury_crit_rolled = true;
    }
}

void InjuryCritAfter(void* victim, const InjuryCritWatch& watch) {
    const bool crit = watch.count > 0 && (watch.flagged || g_injury_crit_rolled);
    g_injury_crit_watching = watch.prev_watching;
    g_injury_crit_rolled = watch.prev_rolled;
    if (!crit || !watch.rule->status[0] || UnitIsDead(victim) || !FollowUpCharacterAlive(victim)) {
        return;
    }
    DispatchStatusThroughChain(victim, watch.rule->status, watch.count, watch.attacker);
    LogOnce(&g_logged_injury_crit, kOwner, "injury_crit: a crit gave its status");
}

struct InjurySpellRule {
    char cls[64];
    int slot;
    char status[kIdBufSize];
    char once[kIdBufSize];
    char each[kIdBufSize];
};
constexpr int kMaxInjurySpellRules = 4;
InjurySpellRule g_injury_spell_rules[kMaxInjurySpellRules] = {};
int g_injury_spell_rule_count = 0;

struct InjurySpellUnit {
    void* unit;
    void* battle;
    int last;
};
constexpr int kMaxInjurySpellUnits = 8;
InjurySpellUnit g_injury_spell_units[kMaxInjurySpellUnits] = {};
volatile LONG g_logged_injury_spell = 0;

void BuildInjurySpellRules() {
    g_injury_spell_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_injury_spell_rule_count < kMaxInjurySpellRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "injury_spell") || !rule.passive[0]) {
            continue;
        }
        InjurySpellRule& out = g_injury_spell_rules[g_injury_spell_rule_count];
        out = {};
        CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
        char key[16] = {};
        GetRuleArg(rule.args, "injury", key, sizeof(key));
        out.slot = InjurySlotOf(key);
        if (!GetRuleArg(rule.args, "status", out.status, sizeof(out.status)) || !out.status[0]) {
            CopyRuleText(out.status, sizeof(out.status), "FreeSpell");
        }
        GetRuleArg(rule.args, "once", out.once, sizeof(out.once));
        GetRuleArg(rule.args, "each", out.each, sizeof(out.each));
        if (out.slot >= 0) {
            ++g_injury_spell_rule_count;
        } else {
            Log(kOwner, "rules: injury_spell needs injury=; line ignored");
        }
    }
}

int InjurySpellCount(void* unit, const InjurySpellRule** rule_out) {
    if (g_injury_spell_rule_count <= 0 || !unit || UnitIsDead(unit)) {
        return 0;
    }
    void* cat = ShieldUnitCatData(unit);
    const char* c = static_cast<const char*>(cat);
    if (!c || !IsReadableAddress(c + kCatDataClassStringOffset, 0x20)) {
        return 0;
    }
    const int* counts = TempInjuryCounts(cat);
    for (int r = 0; counts && r < g_injury_spell_rule_count; ++r) {
        const InjurySpellRule& rule = g_injury_spell_rules[r];
        if (StdStringEquals(c + kCatDataClassStringOffset, rule.cls) && counts[rule.slot] > 0) {
            *rule_out = &rule;
            return counts[rule.slot];
        }
    }
    return 0;
}

InjurySpellUnit* FindInjurySpellUnit(void* unit, bool create) {
    void* battle = ReadBattleKey(unit);
    InjurySpellUnit* spare = nullptr;
    for (InjurySpellUnit& u : g_injury_spell_units) {
        if (u.unit == unit && u.battle == battle) {
            return &u;
        }
        if (!spare && (!u.unit || u.battle != battle)) {
            spare = &u;
        }
    }
    if (!create || !spare) {
        return nullptr;
    }
    *spare = {unit, battle, 0};
    return spare;
}

void InjurySpellTurnBegin(void* character) {
    const InjurySpellRule* rule = nullptr;
    if (InjurySpellCount(character, &rule) <= 0 || !FollowUpCharacterAlive(character)) {
        return;
    }
    InjurySpellUnit* state = FindInjurySpellUnit(character, true);
    if (!state) {
        return;
    }
    int stacks = ReadStatusStacks(character, rule->status);
    if (stacks <= 0 && DispatchStatusThroughChain(character, rule->status, 1, character)) {
        stacks = 1;
    }
    state->last = stacks;
}

void InjurySpellAfterTrigger(void* ability, void* caster) {
    const InjurySpellRule* rule = nullptr;
    const int count = InjurySpellCount(caster, &rule);
    if (count <= 0) {
        return;
    }
    InjurySpellUnit* state = FindInjurySpellUnit(caster, false);
    if (!state) {
        return;
    }
    const int now = ReadStatusStacks(caster, rule->status);
    const bool used = now < state->last && CharacterSpellIndex(caster, ability) >= 0;
    state->last = now;
    if (!used || !FollowUpCharacterAlive(caster)) {
        return;
    }
    if (rule->once[0]) {
        QueueInjuryCast(caster, rule->once);
    }
    for (int i = 0; rule->each[0] && i < count &&
                    g_injury_cast_pending_live < kMaxInjuryCastPending - 2; ++i) {
        QueueInjuryCast(caster, rule->each);
    }
    LogOnce(&g_logged_injury_spell, kOwner, "injury_spell: a free spell set off its injury's casts");
}

struct InjuryTurnRule {
    char cls[64];
    int slot;
    char status[kIdBufSize];
    int chance;
    int per;
};
constexpr int kMaxInjuryTurnRules = 4;
InjuryTurnRule g_injury_turn_rules[kMaxInjuryTurnRules] = {};
int g_injury_turn_rule_count = 0;
volatile LONG g_logged_injury_turn = 0;

void BuildInjuryTurnRules() {
    g_injury_turn_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_injury_turn_rule_count < kMaxInjuryTurnRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "injury_turn") || !rule.passive[0]) {
            continue;
        }
        InjuryTurnRule& out = g_injury_turn_rules[g_injury_turn_rule_count];
        out = {};
        CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
        char key[16] = {};
        GetRuleArg(rule.args, "injury", key, sizeof(key));
        out.slot = InjurySlotOf(key);
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        out.chance = RuleArgInt(rule.args, "chance", 100);
        out.per = RuleArgInt(rule.args, "per", 1);
        if (out.slot >= 0 && out.status[0] && out.chance > 0 && out.per != 0) {
            ++g_injury_turn_rule_count;
        } else {
            Log(kOwner, "rules: injury_turn needs injury= and status=; line ignored");
        }
    }
}

void InjuryTurnBegin(void* character) {
    if (g_injury_turn_rule_count <= 0 || !character || UnitIsDead(character) ||
        !FollowUpCharacterAlive(character)) {
        return;
    }
    void* cat = ShieldUnitCatData(character);
    const char* c = static_cast<const char*>(cat);
    if (!c || !IsReadableAddress(c + kCatDataClassStringOffset, 0x20)) {
        return;
    }
    const int* counts = TempInjuryCounts(cat);
    for (int r = 0; counts && r < g_injury_turn_rule_count; ++r) {
        const InjuryTurnRule& rule = g_injury_turn_rules[r];
        const int count = counts[rule.slot];
        if (count <= 0 || !StdStringEquals(c + kCatDataClassStringOffset, rule.cls)) {
            continue;
        }
        if (rule.chance < 100 && static_cast<int>(NextEvolveRandom() % 100) >= rule.chance) {
            continue;
        }
        DispatchStatusThroughChain(character, rule.status, rule.per * count, character);
        LogOnce(&g_logged_injury_turn, kOwner, "injury_turn: a turn start gave an injury's status");
    }
}
