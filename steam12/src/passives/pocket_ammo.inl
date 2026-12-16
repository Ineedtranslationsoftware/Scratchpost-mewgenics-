constexpr std::uint32_t kPickupCollectByRva = 0x2AFE10;
constexpr unsigned char kExpectedPickupCollectByPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x44, 0x89, 0x44,
    0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55,
};
constexpr std::size_t kPickupOwnerOffset = 0x38;
constexpr std::size_t kPickupCanCollectSlot = 0x558;
constexpr std::size_t kCharacterNameKeyOffset = 0x248;
constexpr std::size_t kCharacterNoCollectFlagOffset = 0x4C2;
using PickupCollectByFn = void(__fastcall*)(void* pickup, void* collector, int amount, bool flag);
using PickupCanCollectFn = bool(__fastcall*)(void* pickup, void* collector, bool flag);
PickupCollectByFn g_original_pickup_collect_by = nullptr;

constexpr int kMaxPocketRules = 4;
constexpr int kMaxPocketAmmo = 24;
constexpr int kMaxPocketStates = 16;
constexpr int kMaxPocketSize = 16;
constexpr ULONGLONG kPocketTurnMs = 260;
constexpr ULONGLONG kPocketLoadMs = 320;
constexpr ULONGLONG kPocketSpentMs = 240;

struct PocketLayout {
    float gun_x = 30.0f, gun_y = 385.0f, disk_x = 60.0f, disk_y = 436.0f;
    float cx = 0.5f, cy = 0.45f, rx = 0.2f, ry = 0.18f;
    int frames = 48, cols = 8, chambers = 8, steps = 6;
    float disk2_dx = 0.62f, disk2_dy = -0.06f, disk2_scale = 0.78f;
};

struct PocketRule {
    char owner[kIdBufSize];
    char cls[64];
    int max;
    char plain[kIdBufSize];
    char ammo[kMaxPocketAmmo][kIdBufSize];
    char match[kMaxPocketAmmo][64];
    char power_words[kMaxPocketAmmo][64];
    bool stack[kMaxPocketAmmo];
    bool fields_read[kMaxPocketAmmo];
    int ammo_count;
    int start;
    int start_ammo;
    int turn;
    int turn_ammo;
    char ui[96];
    PocketLayout layout;
    bool layout_read;
};
PocketRule g_pocket_rules[kMaxPocketRules] = {};
int g_pocket_rule_count = 0;

constexpr int kMaxPocketMods = 16;
constexpr int kMaxPocketScroungePool = 24;
struct PocketMod {
    char passive[kIdBufSize];
    int max[2];
    char suffix[24];
    int multiply[2];
    int scrounge[2];
    int scrounge_min[2];
    unsigned char pool[kMaxPocketScroungePool];
    int pool_count;
    int keep[2];
    char dud_shot[2][kIdBufSize];
    int dud_to;
    int blind[2];
    int food[2];
    char food_words[96];
    int ricoshot[2];
    int dual[2];
};
PocketMod g_pocket_mods[kMaxPocketMods] = {};
int g_pocket_mod_count = 0;
ULONG g_pocket_mod_seed = 0;

void BuildPocketMods() {
    g_pocket_mod_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_pocket_mod_count < kMaxPocketMods; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "pocket_mod")) {
            continue;
        }
        PocketMod& mod = g_pocket_mods[g_pocket_mod_count];
        mod = {};
        CopyRuleText(mod.passive, kIdBufSize, rule.passive);
        mod.max[0] = RuleArgInt(rule.args, "max1", 0);
        mod.max[1] = RuleArgInt(rule.args, "max2", mod.max[0]);
        GetRuleArg(rule.args, "suffix", mod.suffix, sizeof(mod.suffix));
        mod.multiply[0] = RuleArgInt(rule.args, "multiply1", 1);
        mod.multiply[1] = RuleArgInt(rule.args, "multiply2", mod.multiply[0]);
        mod.scrounge[0] = RuleArgInt(rule.args, "scrounge1", 0);
        mod.scrounge[1] = RuleArgInt(rule.args, "scrounge2", mod.scrounge[0]);
        mod.scrounge_min[0] = RuleArgInt(rule.args, "scrounge_min1", mod.scrounge[0]);
        mod.scrounge_min[1] = RuleArgInt(rule.args, "scrounge_min2", mod.scrounge_min[0]);
        mod.keep[0] = RuleArgInt(rule.args, "keep1", 0);
        mod.keep[1] = RuleArgInt(rule.args, "keep2", mod.keep[0]);
        GetRuleArg(rule.args, "dud_shot1", mod.dud_shot[0], kIdBufSize);
        if (!GetRuleArg(rule.args, "dud_shot2", mod.dud_shot[1], kIdBufSize) || !mod.dud_shot[1][0]) {
            CopyRuleText(mod.dud_shot[1], kIdBufSize, mod.dud_shot[0]);
        }
        mod.dud_to = RuleArgInt(rule.args, "dud_to", 0);
        mod.blind[0] = RuleArgInt(rule.args, "blind1", 0);
        mod.blind[1] = RuleArgInt(rule.args, "blind2", mod.blind[0]);
        mod.food[0] = RuleArgInt(rule.args, "food1", 0);
        mod.food[1] = RuleArgInt(rule.args, "food2", mod.food[0]);
        GetRuleArg(rule.args, "food_words", mod.food_words, sizeof(mod.food_words));
        mod.ricoshot[0] = RuleArgInt(rule.args, "ricoshot1", 0);
        mod.ricoshot[1] = RuleArgInt(rule.args, "ricoshot2", mod.ricoshot[0]);
        mod.dual[0] = RuleArgInt(rule.args, "dual1", 0);
        mod.dual[1] = RuleArgInt(rule.args, "dual2", mod.dual[0]);
        char pool[128] = {};
        GetRuleArg(rule.args, "scrounge_pool", pool, sizeof(pool));
        int value = 0;
        bool in_number = false;
        for (const char* c = pool;; ++c) {
            if (*c >= '0' && *c <= '9') {
                value = value * 10 + (*c - '0');
                in_number = true;
                continue;
            }
            if (in_number && value >= 1 && value <= kMaxPocketAmmo && mod.pool_count < kMaxPocketScroungePool) {
                mod.pool[mod.pool_count++] = static_cast<unsigned char>(value);
            }
            value = 0;
            in_number = false;
            if (!*c) {
                break;
            }
        }
        ++g_pocket_mod_count;
    }
}

const PocketMod* PocketModFor(void* character, int* tier, int from = 0, int* index = nullptr) {
    for (int i = from; i < g_pocket_mod_count; ++i) {
        int level = 1;
        if (character && CharacterHasPassive(character, g_pocket_mods[i].passive, &level)) {
            if (tier) *tier = level >= 2 ? 1 : 0;
            if (index) *index = i;
            return &g_pocket_mods[i];
        }
    }
    return nullptr;
}

template <typename Fn>
const PocketMod* ForEachPocketMod(void* character, int* tier_out, Fn each) {
    int index = -1;
    int tier = 0;
    for (const PocketMod* mod = PocketModFor(character, &tier, 0, &index); mod;
         mod = PocketModFor(character, &tier, index + 1, &index)) {
        if (each(mod, tier)) {
            if (tier_out) *tier_out = tier;
            return mod;
        }
    }
    return nullptr;
}

int PocketMaxFor(void* character, const PocketRule& rule) {
    int best = 0;
    ForEachPocketMod(character, nullptr, [&best](const PocketMod* mod, int tier) {
        if (mod->max[tier] > 0 && (best == 0 || mod->max[tier] < best)) best = mod->max[tier];
        return false;
    });
    if (best > 0) {
        return best > kMaxPocketSize ? kMaxPocketSize : best;
    }
    return rule.max;
}

int PocketModRandom(int below) {
    if (below <= 1) {
        return 0;
    }
    if (!g_pocket_mod_seed) {
        g_pocket_mod_seed = GetTickCount() | 1;
    }
    g_pocket_mod_seed = g_pocket_mod_seed * 1103515245u + 12345u;
    return static_cast<int>((g_pocket_mod_seed >> 16) % static_cast<ULONG>(below));
}

struct PocketBarrel {
    int count;
    unsigned char queue[kMaxPocketSize];
    unsigned char power[kMaxPocketSize];
    ULONGLONG load_tick[kMaxPocketSize];
    int fired;
    ULONGLONG turn_tick;
    int big_count;
    unsigned char big_ammo[kMaxPocketSize];
    unsigned char big_power[kMaxPocketSize];
};

struct PocketState {
    void* character;
    void* battle;
    int rule;
    int count;
    unsigned char queue[kMaxPocketSize];
    unsigned char power[kMaxPocketSize];
    ULONGLONG load_tick[kMaxPocketSize];
    int fired;
    ULONGLONG turn_tick;
    int spent_ammo;
    int spent_power;
    ULONGLONG spent_tick;
    int triggers;
    int big_count;
    unsigned char big_ammo[kMaxPocketSize];
    unsigned char big_power[kMaxPocketSize];
    int spent_big_count;
    unsigned char spent_big_ammo[kMaxPocketSize];
    unsigned char spent_big_power[kMaxPocketSize];
    int big_shot;
    PocketBarrel other;
    int barrel;
    int next_barrel;
    int crit_pellets_left;
    int crit_pellets_mult;
    int next_aoe;
    bool next_aoe_on;
};
PocketState g_pocket_states[kMaxPocketStates] = {};

volatile LONG g_logged_pocket_push = 0;
volatile LONG g_logged_pocket_pop = 0;
volatile LONG g_logged_pocket_swap = 0;
volatile LONG g_logged_pocket_no_id = 0;
volatile LONG g_pocket_logs = 0;

void BuildPocketRules() {
    g_pocket_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_pocket_rule_count < kMaxPocketRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "pocket_ammo")) {
            continue;
        }
        PocketRule& out = g_pocket_rules[g_pocket_rule_count];
        out = {};
        CopyRuleText(out.owner, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "class", out.cls, sizeof(out.cls));
        out.max = RuleArgInt(rule.args, "max", 8);
        out.max = out.max < 1 ? 1 : (out.max > kMaxPocketSize ? kMaxPocketSize : out.max);
        GetRuleArg(rule.args, "plain", out.plain, sizeof(out.plain));
        GetRuleArg(rule.args, "ui", out.ui, sizeof(out.ui));
        for (int a = 0; a < kMaxPocketAmmo; ++a) {
            char key[8];
            wsprintfA(key, "ammo%d", a + 1);
            if (GetRuleArg(rule.args, key, out.ammo[out.ammo_count], kIdBufSize) &&
                out.ammo[out.ammo_count][0]) {
                ++out.ammo_count;
            }
        }
        if (!out.plain[0] || out.ammo_count == 0) {
            Log(kOwner, "pocket_ammo: rule without plain= or ammo1= ignored");
            continue;
        }
        out.start_ammo = RuleArgInt(rule.args, "start_ammo", 0);
        out.start = RuleArgInt(rule.args, "start", 0);
        if (out.start_ammo < 1 || out.start_ammo > out.ammo_count) {
            out.start_ammo = 0;
            out.start = 0;
        }
        out.start = out.start < 0 ? 0 : (out.start > out.max ? out.max : out.start);
        out.turn_ammo = RuleArgInt(rule.args, "turn_ammo", out.start_ammo);
        out.turn = RuleArgInt(rule.args, "turn", 0);
        if (out.turn_ammo < 1 || out.turn_ammo > out.ammo_count) {
            out.turn_ammo = 0;
            out.turn = 0;
        }
        out.turn = out.turn < 0 ? 0 : (out.turn > out.max ? out.max : out.turn);
        ++g_pocket_rule_count;
    }
    for (PocketState& state : g_pocket_states) {
        state = {};
    }
}

bool PocketIsOurs(const PocketRule& rule, const char* id);

bool PocketBasicAttackIsOurs(void* character, const PocketRule& rule) {
    if (!IsReadableAddress(static_cast<char*>(character) + 0xD8, sizeof(void*))) {
        return false;
    }
    const void* basic = *reinterpret_cast<void* const*>(static_cast<char*>(character) + 0xD8);
    char current[kIdBufSize] = {};
    return basic && DukeAbilityId(basic, current, sizeof(current)) &&
           PocketIsOurs(rule, current);
}

int FindPocketRule(void* character) {
    if (g_pocket_rule_count == 0 || !character ||
        !IsReadableAddress(static_cast<const char*>(character) + kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return -1;
    }
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
    const bool class_readable = cat && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20);
    for (int i = 0; i < g_pocket_rule_count; ++i) {
        const PocketRule& rule = g_pocket_rules[i];
        if (rule.cls[0] &&
            (!class_readable || !StdStringEquals(cat + kCatDataClassStringOffset, rule.cls))) {
            continue;
        }
        if (TextEquals(rule.owner, "basic")) {
            if (!PocketBasicAttackIsOurs(character, rule)) {
                continue;
            }
        } else if (!TextEquals(rule.owner, "*") && !OwnerHasId(character, rule.owner)) {
            continue;
        }
        return i;
    }
    return -1;
}

int PocketLoadAs(void* character, const PocketRule& rule, int ammo) {
    if (ammo == 0 || ammo != rule.start_ammo) {
        return ammo;
    }
    int to = 0;
    ForEachPocketMod(character, nullptr, [&to, &rule](const PocketMod* m, int) {
        if (m->dud_to >= 1 && m->dud_to <= rule.ammo_count) {
            to = m->dud_to;
            return true;
        }
        return false;
    });
    return to ? to : ammo;
}

int PocketDualMode(void* character) {
    int tier = 0;
    const PocketMod* m = ForEachPocketMod(character, &tier, [](const PocketMod* mod, int t) {
        return mod->dual[t] > 0;
    });
    return m ? m->dual[tier] : 0;
}

void PocketStartBattle(PocketState& state) {
    state.count = 0;
    state.fired = 0;
    state.turn_tick = 0;
    state.spent_ammo = 0;
    state.spent_power = 0;
    state.spent_tick = 0;
    state.triggers = 0;
    state.big_count = 0;
    state.spent_big_count = 0;
    state.other = {};
    state.barrel = 0;
    state.next_barrel = 0;
    state.next_aoe = 0;
    state.next_aoe_on = false;
    const PocketRule& rule = g_pocket_rules[state.rule];
    const int max = PocketMaxFor(state.character, rule);
    for (int i = 0; i < rule.start && state.count < max; ++i) {
        state.load_tick[state.count] = 0;
        state.power[state.count] = 1;
        state.queue[state.count++] = static_cast<unsigned char>(PocketLoadAs(state.character, rule, rule.start_ammo));
    }
}

void PocketSwapBarrels(PocketState& s) {
    PocketBarrel& o = s.other;
    PocketBarrel t = {};
    t.count = s.count;
    t.fired = s.fired;
    t.turn_tick = s.turn_tick;
    t.big_count = s.big_count;
    for (int i = 0; i < kMaxPocketSize; ++i) {
        t.queue[i] = s.queue[i];
        t.power[i] = s.power[i];
        t.load_tick[i] = s.load_tick[i];
        t.big_ammo[i] = s.big_ammo[i];
        t.big_power[i] = s.big_power[i];
    }
    s.count = o.count;
    s.fired = o.fired;
    s.turn_tick = o.turn_tick;
    s.big_count = o.big_count;
    for (int i = 0; i < kMaxPocketSize; ++i) {
        s.queue[i] = o.queue[i];
        s.power[i] = o.power[i];
        s.load_tick[i] = o.load_tick[i];
        s.big_ammo[i] = o.big_ammo[i];
        s.big_power[i] = o.big_power[i];
    }
    o = t;
    s.barrel ^= 1;
    s.spent_ammo = 0;
    s.spent_power = 0;
    s.spent_tick = 0;
}

PocketState* FindPocketState(void* character, bool create) {
    if (!character || g_pocket_rule_count == 0) {
        return nullptr;
    }
    void* battle = ReadBattleKey(character);
    for (PocketState& state : g_pocket_states) {
        if (state.character != character) {
            continue;
        }
        if (!MeterOwnerEnabled(character, g_pocket_rules[state.rule].owner)) return nullptr;
        if (state.battle != battle) {
            state.battle = battle;
            PocketStartBattle(state);
        }
        return &state;
    }
    if (!create) {
        return nullptr;
    }
    const int rule = FindPocketRule(character);
    if (rule < 0) {
        return nullptr;
    }
    PocketState* slot = nullptr;
    for (PocketState& state : g_pocket_states) {
        if (!state.character) {
            slot = &state;
            break;
        }
    }
    if (!slot) {
        for (PocketState& state : g_pocket_states) {
            if (state.battle != battle) {
                slot = &state;
                break;
            }
        }
    }
    if (!slot) {
        return nullptr;
    }
    *slot = {};
    slot->character = character;
    slot->battle = battle;
    slot->rule = rule;
    PocketStartBattle(*slot);
    return slot;
}

void LogPocket(const char* what, const PocketState* state) {
    if (!g_log || !state || InterlockedIncrement(&g_pocket_logs) > 64) {
        return;
    }
    char text[200];
    int cursor = wsprintfA(text, "pocket_ammo: %s (pocket:", what);
    for (int i = 0; i < state->count && cursor < 180; ++i) {
        cursor += wsprintfA(text + cursor, " %d", state->queue[i]);
    }
    wsprintfA(text + cursor, ")");
    Log(kOwner, text);
}

bool PocketNameHasWord(const char* name, const char* word) {
    return REAT::Pocket::PocketNameHasWord(name, word);
}

void PocketReadAmmoFields(PocketRule& rule, int a) {
    if (rule.fields_read[a]) {
        return;
    }
    rule.fields_read[a] = true;
    const void* gon = AbilityDefinitionGon(rule.ammo[a]);
    REAT::Pocket::ReadPickup(gon, rule, a);
}

int PocketPowerForName(const PocketRule& rule, int a, const char* name) {
    return REAT::Pocket::PowerForName(rule.power_words[a], name);
}

int PocketAmmoForName(PocketRule& rule, const char* name) {
    int best = 0;
    int best_length = 0;
    for (int a = 0; a < rule.ammo_count; ++a) {
        PocketReadAmmoFields(rule, a);
        REAT::Pocket::Consider(rule.match[a], name, a, best, best_length);
    }
    return best;
}

int PocketAmmoBeforeCollect(void* pickup, void* collector, bool flag, int* power) {
    const int r = FindPocketRule(collector);
    if (r < 0 || !pickup ||
        !IsReadableAddress(static_cast<char*>(pickup) + kPickupOwnerOffset, sizeof(void*)) ||
        !IsReadableAddress(static_cast<char*>(collector) + kCharacterNoCollectFlagOffset, 1)) {
        return 0;
    }
    void* owner = *reinterpret_cast<void**>(static_cast<char*>(pickup) + kPickupOwnerOffset);
    if (!owner || owner == collector ||
        *(static_cast<unsigned char*>(collector) + kCharacterNoCollectFlagOffset) != 0 ||
        !IsReadableAddress(static_cast<char*>(owner) + kCharacterNameKeyOffset, sizeof(GameString))) {
        return 0;
    }
    void* const* vtable = *reinterpret_cast<void* const* const*>(pickup);
    if (!vtable || !IsReadableAddress(reinterpret_cast<const char*>(vtable) + kPickupCanCollectSlot,
                                      sizeof(void*))) {
        return 0;
    }
    auto can_collect = *reinterpret_cast<PickupCanCollectFn const*>(
        reinterpret_cast<const char*>(vtable) + kPickupCanCollectSlot);
    if (!can_collect || !IsExecutableAddress(reinterpret_cast<const void*>(can_collect), 1) ||
        !can_collect(pickup, collector, flag)) {
        return 0;
    }
    char name[96];
    if (!StdStringReadValue(static_cast<char*>(owner) + kCharacterNameKeyOffset, name,
                            sizeof(name)) ||
        !name[0]) {
        return 0;
    }
    const int ammo = PocketAmmoForName(g_pocket_rules[r], name);
    if (ammo > 0 && power) {
        *power = PocketPowerForName(g_pocket_rules[r], ammo - 1, name);
    }
    return ammo;
}

const char* PocketShotAbility(const PocketRule& rule, int ammo, int power, char* buffer,
                              int size) {
    const char* base = rule.ammo[ammo - 1];
    if (power >= 2 && power <= 9 && !rule.stack[ammo - 1] && rule.power_words[ammo - 1][0]) {
        const int length = lstrlenA(base);
        if (length + 2 < size) {
            CopyRuleText(buffer, size, base);
            buffer[length] = static_cast<char>('0' + power);
            buffer[length + 1] = 0;
            if (AbilityDefinitionGon(buffer)) {
                return buffer;
            }
        }
    }
    return base;
}

const char* PocketShotFor(void* character, const PocketRule& rule, int ammo, int power,
                          char* buffer, int size) {
    const char* base = PocketShotAbility(rule, ammo, power, buffer, size);
    if (ammo == rule.start_ammo) {
        int dud_tier = 0;
        const PocketMod* dud = ForEachPocketMod(character, &dud_tier, [](const PocketMod* m, int t) {
            return m->dud_shot[t][0] != 0;
        });
        if (dud && AbilityDefinitionGon(dud->dud_shot[dud_tier])) {
            lstrcpynA(buffer, dud->dud_shot[dud_tier], size);
            base = buffer;
        }
    }
    int tier = 0;
    const PocketMod* mod = ForEachPocketMod(character, &tier, [](const PocketMod* m, int) { return m->suffix[0] != 0; });
    if (!mod) {
        return base;
    }
    char with[kIdBufSize] = {};
    lstrcpynA(with, base, kIdBufSize);
    const int length = lstrlenA(with);
    const int suffix_length = lstrlenA(mod->suffix);
    if (length + suffix_length + 1 > kIdBufSize || length + suffix_length + 1 > size) {
        return base;
    }
    lstrcpynA(with + length, mod->suffix, suffix_length + 1);
    if (!AbilityDefinitionGon(with)) {
        return base;
    }
    lstrcpynA(buffer, with, size);
    return buffer;
}

bool PocketIsOurs(const PocketRule& rule, const char* id) {
    if (TextEquals(id, rule.plain)) {
        return true;
    }
    for (int m = 0; m < g_pocket_mod_count; ++m) {
        if ((g_pocket_mods[m].dud_shot[0][0] && TextEquals(id, g_pocket_mods[m].dud_shot[0])) ||
            (g_pocket_mods[m].dud_shot[1][0] && TextEquals(id, g_pocket_mods[m].dud_shot[1]))) {
            return true;
        }
    }
    const int id_length = lstrlenA(id);
    for (int m = 0; m < g_pocket_mod_count; ++m) {
        const int suffix_length = lstrlenA(g_pocket_mods[m].suffix);
        if (suffix_length > 0 && id_length > suffix_length &&
            TextEquals(id + id_length - suffix_length, g_pocket_mods[m].suffix)) {
            char base[kIdBufSize] = {};
            lstrcpynA(base, id, id_length - suffix_length + 1);
            if (PocketIsOurs(rule, base)) {
                return true;
            }
        }
    }
    for (int a = 0; a < rule.ammo_count; ++a) {
        const int length = lstrlenA(rule.ammo[a]);
        if (TextEquals(id, rule.ammo[a]) ||
            (MemoryEquals(id, rule.ammo[a], length) && id[length] >= '2' && id[length] <= '9' &&
             id[length + 1] == 0)) {
            return true;
        }
    }
    return false;
}

int PocketShotMultiplier(void* source) {
    if (g_pocket_mod_count == 0 || !source || !g_duke_applying_ability) {
        return 1;
    }
    int tier = 0;
    const PocketMod* mod = ForEachPocketMod(source, &tier, [](const PocketMod* m, int t) { return m->multiply[t] > 1; });
    if (!mod) {
        return 1;
    }
    const PocketState* state = FindPocketState(source, false);
    char id[kIdBufSize] = {};
    if (!state || AbilityCaster(g_duke_applying_ability) != source ||
        !DukeAbilityId(g_duke_applying_ability, id, sizeof(id))) {
        return 1;
    }
    const PocketRule& rule = g_pocket_rules[state->rule];
    if (TextEquals(id, rule.plain) || !PocketIsOurs(rule, id)) {
        return 1;
    }
    return mod->multiply[tier];
}

int PocketScaleEffect(const char* effect, int amount, void* source) {
    if (amount == 0 || g_pocket_mod_count == 0 || !effect) {
        return amount;
    }
    static const char* const kSkip[] = {"Conditional_", "ForceUse", "ApplyTo", "Spawn", "ForceMove",
                                        "VisualFX", "Transform", "BounceObject", "ObjectOnHit",
                                        "RemoveStatus", "CanApplyTo", "IgnoreDamage", "Collects"};
    for (const char* prefix : kSkip) {
        const int length = lstrlenA(prefix);
        if (MemoryEquals(effect, prefix, length)) {
            return amount;
        }
    }
    const int factor = PocketShotMultiplier(source);
    return factor > 1 ? amount * factor : amount;
}

volatile LONG g_logged_pocket_multiply = 0;

PocketState* PocketApplyingShot(void* attacker, char* id, int size) {
    if (!attacker || !g_duke_applying_ability || AbilityCaster(g_duke_applying_ability) != attacker) {
        return nullptr;
    }
    PocketState* state = FindPocketState(attacker, false);
    if (!state || !DukeAbilityId(g_duke_applying_ability, id, size)) {
        return nullptr;
    }
    const PocketRule& rule = g_pocket_rules[state->rule];
    if (TextEquals(id, rule.plain) || !PocketIsOurs(rule, id)) {
        return nullptr;
    }
    return state;
}

volatile LONG g_logged_pocket_big_hit = 0;

void PocketDispatchPlainEffects(const void* config, void* target, void* source) {
    static const char* const kSkip[] = {"DamageOrHeal", "ForceMove", "Spawn", "Conditional", "ApplyTo",
                                        "Bounce", "ForceUse", "Collects", "Transform", "Explode"};
    void* effects = config ? GetGonFieldValue(config, "effects") : nullptr;
    if (!effects || !g_gon_begin || !g_gon_end) {
        return;
    }
    for (const auto child : REAT::Gon::ReadChildren(effects, 32)) {
        const char* entry = child.node;
        char name[kIdBufSize];
        if (!child.Key(name, sizeof(name))) {
            continue;
        }
        bool skip = false;
        for (const char* prefix : kSkip) {
            skip = skip || MemoryEquals(name, prefix, lstrlenA(prefix));
        }
        GameString value;
        if (skip || !ReadGonValueString(entry, &value)) {
            continue;
        }
        char text[32];
        const bool readable = StdStringReadValue(&value, text, sizeof(text));
        if (g_game_string_destroy) {
            g_game_string_destroy(&value);
        }
        const char* cursor = text;
        int amount = 0;
        if (!readable || !ParseSignedInteger(&cursor, &amount)) {
            continue;
        }
        GameString effect;
        if (InitGameString(&effect, name)) {
            Hook_AbilityEffectDispatch(&effect, target, amount, nullptr, source, nullptr, false, false);
            FreeGameString(&effect);
        }
    }
}

struct PocketBigEffects {
    void* attacker;
    void* victim;
    int rule;
    int count;
    unsigned char parts[kMaxPocketSize];
    unsigned char sizes[kMaxPocketSize];
};
constexpr int kMaxPocketBigEffects = 4;
PocketBigEffects g_pocket_big_effects[kMaxPocketBigEffects] = {};
unsigned g_pocket_big_effects_next = 0;

void RunPocketBigEffects(std::uintptr_t payload) {
    PocketBigEffects& e = g_pocket_big_effects[payload % kMaxPocketBigEffects];
    void* attacker = e.attacker;
    e.attacker = nullptr;
    if (!attacker || !e.victim || !FollowUpCharacterAlive(attacker) || !FollowUpCharacterAlive(e.victim) ||
        e.rule < 0 || e.rule >= g_pocket_rule_count) {
        return;
    }
    const PocketRule& rule = g_pocket_rules[e.rule];
    for (int i = 0; i < e.count && i < kMaxPocketSize; ++i) {
        if (e.parts[i] < 1 || e.parts[i] > rule.ammo_count) {
            continue;
        }
        char sized[kIdBufSize];
        const char* part = PocketShotAbility(rule, e.parts[i], e.sizes[i], sized, sizeof(sized));
        const void* gon = AbilityDefinitionGon(part);
        PocketDispatchPlainEffects(gon ? GetGonFieldValue(gon, "damage_instance") : nullptr, e.victim, attacker);
    }
}

int PocketBigShotDamage(PocketState* state, void* victim, void* attacker, const char* id) {
    PocketRule& rule = g_pocket_rules[state->rule];
    if (state->big_shot < 1 || state->big_shot > rule.ammo_count) {
        return -1;
    }
    const char* big = rule.ammo[state->big_shot - 1];
    const int length = lstrlenA(big);
    if (!MemoryEquals(id, big, length)) {
        return -1;
    }
    const bool real = IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) &&
                      *(static_cast<const unsigned char*>(victim) + 0x4C2) == 0;
    const bool loaded = state->count > 0 && state->queue[0] == state->big_shot && state->big_count > 0;
    const int count = loaded ? state->big_count : state->spent_big_count;
    const unsigned char* parts = loaded ? state->big_ammo : state->spent_big_ammo;
    const unsigned char* sizes = loaded ? state->big_power : state->spent_big_power;
    if (count <= 0) {
        return -1;
    }
    int total = 0;
    for (int i = 0; i < count; ++i) {
        const int ammo = parts[i];
        if (ammo < 1 || ammo > rule.ammo_count) {
            continue;
        }
        char sized[kIdBufSize];
        const char* part = PocketShotAbility(rule, ammo, sizes[i], sized, sizeof(sized));
        const void* gon = AbilityDefinitionGon(part);
        const void* hit = gon ? GetGonFieldValue(gon, "damage_instance") : nullptr;
        int damage = 1;
        if (!hit || !ReadGonSignedInt(hit, "damage", 0, 999, &damage)) {
            damage = 1;
        }
        if (rule.stack[ammo - 1]) {
            damage *= sizes[i];
        }
        total += damage;
    }
    if (real) {
        const unsigned slot = g_pocket_big_effects_next++ % kMaxPocketBigEffects;
        PocketBigEffects& e = g_pocket_big_effects[slot];
        e.attacker = attacker;
        e.victim = victim;
        e.rule = state->rule;
        e.count = count;
        for (int i = 0; i < count; ++i) {
            e.parts[i] = parts[i];
            e.sizes[i] = sizes[i];
        }
        if (!QueueGameCallback(attacker, &RunPocketBigEffects, slot)) {
            e.attacker = nullptr;
        }
    }
    LogOnce(&g_logged_pocket_big_hit, kOwner, "pocket_compact: a Big Shot hit with its shots' damage");
    return total * 2;
}

int PocketFoodBonus(void* attacker, PocketState* state, const char* id) {
    int tier = 0;
    const PocketMod* mod = ForEachPocketMod(attacker, &tier, [](const PocketMod* m, int t) {
        return m->food[t] > 0 && m->food_words[0] != 0;
    });
    if (!mod) {
        return 0;
    }
    PocketRule& rule = g_pocket_rules[state->rule];
    int best = -1;
    int best_length = 0;
    for (int a = 0; a < rule.ammo_count; ++a) {
        const int length = lstrlenA(rule.ammo[a]);
        if (length > best_length && MemoryEquals(id, rule.ammo[a], length)) {
            best = a;
            best_length = length;
        }
    }
    if (best < 0) {
        return 0;
    }
    PocketReadAmmoFields(rule, best);
    const char* words = mod->food_words;
    while (*words) {
        char word[32];
        int n = 0;
        while (*words && *words != ',' && n < 31) {
            word[n++] = *words++;
        }
        word[n] = 0;
        while (*words == ',') {
            ++words;
        }
        if (n > 0 && PocketNameHasWord(rule.match[best], word)) {
            return mod->food[tier];
        }
    }
    return 0;
}

const void* PocketDamageFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (g_pocket_rule_count == 0 || !victim || !damage_instance || !buffer ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    if (amount <= 0) {
        return damage_instance;
    }
    int changed = amount;
    bool sure_crit = false;
    char id[kIdBufSize] = {};
    PocketState* state = PocketApplyingShot(attacker, id, sizeof(id));
    if (state) {
        const int big = PocketBigShotDamage(state, victim, attacker, id);
        if (big >= 0) {
            changed = big + (amount > 1 ? amount - 1 : 0);
        }
        changed += PocketFoodBonus(attacker, state, id);
        if (state->crit_pellets_left > 0 && AbilityKeywords(g_duke_applying_ability)->crit_pellets > 0 &&
            IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) &&
            *(static_cast<const unsigned char*>(victim) + 0x4C2) == 0) {
            --state->crit_pellets_left;
            changed *= state->crit_pellets_mult;
            sure_crit = true;
        }
    }
    const int factor = g_pocket_mod_count > 0 ? PocketShotMultiplier(attacker) : 1;
    if (factor > 1) {
        changed *= factor;
        LogOnce(&g_logged_pocket_multiply, kOwner, "pocket_mod: a pocket shot's damage was multiplied");
    }
    if (changed == amount && !sure_crit) {
        return damage_instance;
    }
    MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = changed;
    if (sure_crit) {
        const double sure = 1.0;
        MemoryCopyBytes(buffer + kDamageInstanceCritChanceOffset, &sure, sizeof(sure));
    }
    return buffer;
}

volatile LONG g_pocket_sync_logs = 0;
void PocketSyncLog(const char* what, const char* current, const char* want) {
    if (g_log && InterlockedIncrement(&g_pocket_sync_logs) <= 24) {
        char text[320];
        wsprintfA(text, "pocket_ammo sync: %s (basic attack %s, wanted %s)", what, current ? current : "?",
                  want ? want : "?");
        Log(kOwner, text);
    }
}

void PocketSync(void* character) {
    PocketState* state = FindPocketState(character, true);
    if (!state || !IsReadableAddress(static_cast<char*>(character) + 0xD8, sizeof(void*))) {
        PocketSyncLog("no pocket state", nullptr, nullptr);
        return;
    }
    const PocketRule& rule = g_pocket_rules[state->rule];
    char sized[kIdBufSize];
    const char* want = state->count > 0
                           ? PocketShotFor(character, rule, state->queue[0], state->power[0], sized,
                                           sizeof(sized))
                           : rule.plain;
    char current[kIdBufSize] = {};
    const void* basic = *reinterpret_cast<void* const*>(static_cast<char*>(character) + 0xD8);
    if (!basic || !DukeAbilityId(basic, current, sizeof(current))) {
        PocketSyncLog("basic attack unreadable", nullptr, want);
        return;
    }
    if (TextEquals(current, want)) {
        return;
    }
    if (!PocketIsOurs(rule, current)) {
        PocketSyncLog("basic attack is not a pocket shot", current, want);
        return;
    }
    const void* gon = AbilityDefinitionGon(want);
    void* node = REAT::Pocket::Id(gon);
    if (GonNodeType(node) == 0) {
        LogOnce(&g_logged_pocket_no_id, kOwner,
                "pocket_ammo: an ammo ability has no pocket_id field");
        PocketSyncLog("no pocket_id", current, want);
        return;
    }
    DispatchEffectNode(character, "TransformBasicAttack", node);
    PocketSyncLog("swapped", current, want);
    LogOnce(&g_logged_pocket_swap, kOwner, "pocket_ammo: basic attack swapped to the next shot");
}

void RunPocketSync(std::uintptr_t payload) {
    void* character = reinterpret_cast<void*>(payload);
    if (character && FollowUpCharacterAlive(character)) {
        PocketSync(character);
    }
}

void QueuePocketSync(void* character) {
    if (!QueueGameCallback(character, &RunPocketSync,
                           reinterpret_cast<std::uintptr_t>(character))) {
        RunPocketSync(reinterpret_cast<std::uintptr_t>(character));
    }
}

bool PocketPushOther(PocketState* state, void* character, int ammo, int power, bool allow_stack = true) {
    const PocketRule& rule = g_pocket_rules[state->rule];
    PocketBarrel& o = state->other;
    if (allow_stack && rule.stack[ammo - 1] && o.count > 0 && o.queue[o.count - 1] == ammo) {
        if (o.power[o.count - 1] < 99) {
            ++o.power[o.count - 1];
        }
        o.load_tick[o.count - 1] = GetTickCount64();
        return true;
    }
    if (o.count >= PocketMaxFor(character, rule)) {
        return false;
    }
    o.load_tick[o.count] = GetTickCount64();
    o.power[o.count] = static_cast<unsigned char>(rule.stack[ammo - 1] ? 1 : power);
    o.queue[o.count++] = static_cast<unsigned char>(ammo);
    return true;
}

bool PocketPushShot(PocketState* state, void* character, int ammo, int power, bool allow_stack = true) {
    const PocketRule& rule = g_pocket_rules[state->rule];
    ammo = PocketLoadAs(character, rule, ammo);
    if (ammo < 1 || ammo > rule.ammo_count) {
        return false;
    }
    PocketReadAmmoFields(g_pocket_rules[state->rule], ammo - 1);
    const bool dual = PocketDualMode(character) == 1;
    if (dual) {
        const int target = state->next_barrel;
        state->next_barrel ^= 1;
        if (target != state->barrel && PocketPushOther(state, character, ammo, power, allow_stack)) {
            LogPocket("loaded into the other barrel", state);
            return true;
        }
    }
    if (allow_stack && rule.stack[ammo - 1] && state->count > 0 && state->queue[state->count - 1] == ammo) {
        const int i = state->count - 1;
        if (state->power[i] < 99) {
            ++state->power[i];
        }
        state->load_tick[i] = GetTickCount64();
        LogPocket("stacked", state);
        return true;
    }
    if (state->count >= PocketMaxFor(character, rule)) {
        if (dual && PocketPushOther(state, character, ammo, power, allow_stack)) {
            LogPocket("barrel in use full, loaded into the other one", state);
            return true;
        }
        LogPocket("pocket full, shot not loaded", state);
        return false;
    }
    state->load_tick[state->count] = GetTickCount64();
    state->power[state->count] = static_cast<unsigned char>(rule.stack[ammo - 1] ? 1 : power);
    state->queue[state->count++] = static_cast<unsigned char>(ammo);
    LogPocket("loaded", state);
    return true;
}

bool PocketPushFront(PocketState* state, void* character, int ammo, int power) {
    const PocketRule& rule = g_pocket_rules[state->rule];
    ammo = PocketLoadAs(character, rule, ammo);
    if (ammo < 1 || ammo > rule.ammo_count) {
        return false;
    }
    PocketReadAmmoFields(g_pocket_rules[state->rule], ammo - 1);
    if (state->count >= PocketMaxFor(character, rule)) {
        LogPocket("pocket full, shot not loaded", state);
        return false;
    }
    for (int i = state->count; i > 0; --i) {
        state->queue[i] = state->queue[i - 1];
        state->power[i] = state->power[i - 1];
        state->load_tick[i] = state->load_tick[i - 1];
    }
    state->queue[0] = static_cast<unsigned char>(ammo);
    state->power[0] = static_cast<unsigned char>(rule.stack[ammo - 1] ? 1 : power);
    state->load_tick[0] = GetTickCount64();
    ++state->count;
    LogPocket("loaded in front", state);
    return true;
}

void PocketClear(PocketState* state) {
    state->count = 0;
    state->big_count = 0;
    state->other.count = 0;
    state->other.big_count = 0;
    state->turn_tick = GetTickCount64();
    LogPocket("emptied", state);
}

void PickupChargeAfterCollect(void* collector);
void PickupCastAfterCollect(void* pickup, void* collector);
bool KitchenTakeFood(void* pickup, void* collector, bool flag);

void WhistleOnPickup(void* pickup, void* collector);
void ScourgeBodyOnPickup(void* pickup, void* collector);
void SinOnPickup(void* pickup, void* collector);

void CountFoodForUnlock(void* pickup, void* collector) {
    if (!pickup || !collector ||
        !IsReadableAddress(static_cast<char*>(pickup) + kPickupOwnerOffset, sizeof(void*))) {
        return;
    }
    const int rule = ClassUnlockRuleFor(collector, "eats");
    void* unit = *reinterpret_cast<void**>(static_cast<char*>(pickup) + kPickupOwnerOffset);
    if (rule < 0 || !unit || UnitDataHasTag(unit, "food") != 1) {
        return;
    }
    CatCounter* counter = FindCatCounter(collector, ReadBattleKey(collector), rule, true);
    ++counter->count;
    char text[96];
    wsprintfA(text, "class_unlock (eats): %d food eaten this battle", counter->count);
    Log(kOwner, text);
    if (counter->count >= RuleAmount(rule, 5) && ConvertUnitForRule(collector, rule)) {
        counter->cat = nullptr;
    }
}

void PassivePickupCollectAfter(void* pickup, void* collector);

void __fastcall Hook_PickupCollectBy(void* pickup, void* collector, int amount, bool flag) {
    PickupCollectByFn original = g_original_pickup_collect_by;
    if (pickup && collector && KitchenTakeFood(pickup, collector, flag)) {
        PickupChargeAfterCollect(collector);
        PickupCastAfterCollect(pickup, collector);
        PassivePickupCollectAfter(pickup, collector);
        return;
    }
    int ammo = 0;
    int power = 1;
    if (g_pocket_rule_count > 0 && pickup && collector) {
        ammo = PocketAmmoBeforeCollect(pickup, collector, flag, &power);
    }
    if (original) {
        original(pickup, collector, amount, flag);
    }
    if (pickup && collector) {
        PickupChargeAfterCollect(collector);
        PickupCastAfterCollect(pickup, collector);
        PassivePickupCollectAfter(pickup, collector);
        CountFoodForUnlock(pickup, collector);
        WhistleOnPickup(pickup, collector);
        ScourgeBodyOnPickup(pickup, collector);
        SinOnPickup(pickup, collector);
    }
    if (ammo <= 0) {
        return;
    }
    PocketState* state = FindPocketState(collector, true);
    if (!state || !PocketPushShot(state, collector, ammo, power)) {
        return;
    }
    LogOnce(&g_logged_pocket_push, kOwner, "pocket_ammo: a pickup went into the pocket");
    QueuePocketSync(collector);
}

struct PocketRicoshotPending {
    void* character;
    BoardPosition at;
    int damage;
};
constexpr int kMaxPocketRicoshots = 8;
PocketRicoshotPending g_pocket_ricoshots[kMaxPocketRicoshots] = {};
unsigned g_pocket_ricoshot_next = 0;
volatile LONG g_logged_pocket_ricoshot = 0;

void* PocketCoinAt(void* reference, const BoardPosition& tile) {
    constexpr int kMaxUnits = 64;
    void* units[kMaxUnits] = {};
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        void* u = units[i];
        BoardPosition at = {};
        void* tactics = u ? FindCharacterTacticsObject(u) : nullptr;
        if (!tactics || !ReadTacticsPosition(tactics, &at) || at.x != tile.x || at.y != tile.y ||
            UnitDataHasTag(u, "pickup") != 1 ||
            !IsReadableAddress(static_cast<char*>(u) + kCharacterNameKeyOffset, sizeof(GameString))) {
            continue;
        }
        char name[96];
        if (StdStringReadValue(static_cast<char*>(u) + kCharacterNameKeyOffset, name, sizeof(name)) &&
            PocketNameHasWord(name, "COIN")) {
            return u;
        }
    }
    return nullptr;
}

void RunPocketRicoshot(std::uintptr_t payload) {
    PocketRicoshotPending& p = g_pocket_ricoshots[payload % kMaxPocketRicoshots];
    void* character = p.character;
    p.character = nullptr;
    if (!character || !FollowUpCharacterAlive(character)) {
        return;
    }
    void* coin = PocketCoinAt(character, p.at);
    if (!coin) {
        return;
    }
    DispatchVanillaEffect(coin, "Vaporize", 1);
    constexpr int kMaxUnits = 64;
    void* units[kMaxUnits] = {};
    const int n = CollectBoardUnits(character, units, kMaxUnits);
    void* best = nullptr;
    int best_d2 = 1 << 30;
    for (int i = 0; i < n; ++i) {
        void* u = units[i];
        BoardPosition at = {};
        void* tactics = u ? FindCharacterTacticsObject(u) : nullptr;
        if (!u || u == character || u == coin || !tactics || !ReadTacticsPosition(tactics, &at) ||
            !SpiralUnitIsAlive(u) || !g_vanilla_character_is_enemy ||
            !g_vanilla_character_is_enemy(character, u, 0)) {
            continue;
        }
        if (IsReadableAddress(static_cast<char*>(u) + 0xCD9, 1) && *(static_cast<unsigned char*>(u) + 0xCD9) != 0) {
            continue;
        }
        const int dx = at.x - p.at.x;
        const int dy = at.y - p.at.y;
        const int d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = u;
        }
    }
    if (best) {
        DealReflectedDamage(best, character, p.damage);
        LogOnce(&g_logged_pocket_ricoshot, kOwner, "pocket_mod ricoshot: a shot coin hit the nearest enemy");
    }
}

void PocketRicoshot(void* caster, const void* turn_action) {
    int tier = 0;
    const PocketMod* mod = ForEachPocketMod(caster, &tier, [](const PocketMod* m, int t) {
        return m->ricoshot[t] > 0;
    });
    std::uint64_t raw = 0;
    BoardPosition at = {};
    if (!mod || !ReadTurnActionTarget(turn_action, &raw) || !ReadBoardPosition(raw, &at) ||
        !PocketCoinAt(caster, at)) {
        return;
    }
    const unsigned slot = g_pocket_ricoshot_next++ % kMaxPocketRicoshots;
    g_pocket_ricoshots[slot] = {caster, at, mod->ricoshot[tier]};
    if (!QueueGameCallback(caster, &RunPocketRicoshot, slot)) {
        RunPocketRicoshot(slot);
    }
}

void PocketPopShot(PocketState* state) {
    if (state->big_count > 0 && state->big_shot > 0 && state->queue[0] == state->big_shot) {
        state->spent_big_count = state->big_count;
        for (int i = 0; i < state->big_count; ++i) {
            state->spent_big_ammo[i] = state->big_ammo[i];
            state->spent_big_power[i] = state->big_power[i];
        }
        state->big_count = 0;
    }
    state->spent_ammo = state->queue[0];
    state->spent_power = state->power[0];
    state->spent_tick = GetTickCount64();
    for (int i = 1; i < state->count; ++i) {
        state->queue[i - 1] = state->queue[i];
        state->power[i - 1] = state->power[i];
        state->load_tick[i - 1] = state->load_tick[i];
    }
    --state->count;
    ++state->fired;
    state->turn_tick = GetTickCount64();
}

void PocketAfterTrigger(void* ability, const void* turn_action) {
    if (g_pocket_rule_count == 0 || !ability) {
        return;
    }
    void* caster = AbilityCaster(ability);
    PocketState* state = FindPocketState(caster, false);
    if (!state || state->count == 0) {
        return;
    }
    const PocketRule& rule = g_pocket_rules[state->rule];
    char id[kIdBufSize] = {};
    char sized[kIdBufSize];
    if (!DukeAbilityId(ability, id, sizeof(id))) {
        return;
    }
    char plain_shot[kIdBufSize];
    const char* want = PocketShotFor(caster, rule, state->queue[0], state->power[0], sized, sizeof(sized));
    if (!TextEquals(id, want) &&
        !TextEquals(id, PocketShotAbility(rule, state->queue[0], state->power[0], plain_shot, sizeof(plain_shot)))) {
        return;
    }
    if (!TextEquals(id, want)) {
        PocketSyncLog("fired the plain shot instead of", id, want);
    }
    ++state->triggers;
    if (state->next_aoe > 0 && state->next_aoe_on) {
        DispatchStatusThroughChain(caster, "TempBasicAttackBonusAOE", -state->next_aoe, caster);
        state->next_aoe = 0;
        state->next_aoe_on = false;
        LogPocket("fired the wider shot (pocket_next_aoe)", state);
    }
    state->crit_pellets_left = AbilityKeywords(ability)->crit_pellets;
    state->crit_pellets_mult = AbilityKeywords(ability)->crit_pellets_multiply > 1
                                   ? AbilityKeywords(ability)->crit_pellets_multiply : 1;
    PocketRicoshot(caster, turn_action);
    int keep_tier = 0;
    const PocketMod* keep = ForEachPocketMod(caster, &keep_tier, [](const PocketMod* m, int t) {
        return m->keep[t] > 0;
    });
    if (keep && PocketModRandom(100) < keep->keep[keep_tier]) {
        LogPocket("fired, the shot stays (keep)", state);
        return;
    }
    PocketPopShot(state);
    LogOnce(&g_logged_pocket_pop, kOwner, "pocket_ammo: a shot was fired from the pocket");
    LogPocket("fired", state);
    QueuePocketSync(caster);
}

struct PocketGive {
    void* character;
    int ammo;
    int power;
    int count;
    bool front;
    bool clear;
};
constexpr int kMaxPocketGives = 8;
constexpr int kPocketGiveRandom = -1;
PocketGive g_pocket_gives[kMaxPocketGives] = {};
unsigned g_pocket_give_next = 0;
volatile LONG g_logged_pocket_give = 0;
volatile LONG g_logged_pocket_give_unknown = 0;

int PocketAmmoForId(const PocketRule& rule, const char* id, int* power) {
    *power = 1;
    for (int a = 0; a < rule.ammo_count; ++a) {
        const int length = lstrlenA(rule.ammo[a]);
        if (TextEquals(id, rule.ammo[a])) {
            return a + 1;
        }
        if (MemoryEquals(id, rule.ammo[a], length) && id[length] >= '2' && id[length] <= '9' &&
            id[length + 1] == 0) {
            *power = id[length] - '0';
            return a + 1;
        }
    }
    return 0;
}

int PocketRandomAmmo(PocketRule& rule, const int* used, int used_count) {
    int fresh[kMaxPocketAmmo];
    int any[kMaxPocketAmmo];
    int fresh_count = 0;
    int any_count = 0;
    for (int a = 0; a < rule.ammo_count; ++a) {
        PocketReadAmmoFields(rule, a);
        if (!rule.match[a][0]) {
            continue;
        }
        any[any_count++] = a + 1;
        bool seen = false;
        for (int u = 0; u < used_count && !seen; ++u) {
            seen = used[u] == a + 1;
        }
        if (!seen) {
            fresh[fresh_count++] = a + 1;
        }
    }
    if (fresh_count > 0) {
        return fresh[PocketModRandom(fresh_count)];
    }
    return any_count > 0 ? any[PocketModRandom(any_count)] : 0;
}

void RunPocketGive(std::uintptr_t payload) {
    PocketGive& give = g_pocket_gives[payload % kMaxPocketGives];
    void* character = give.character;
    give.character = nullptr;
    if (!character || !FollowUpCharacterAlive(character)) {
        return;
    }
    PocketState* state = FindPocketState(character, true);
    if (!state || (give.ammo != kPocketGiveRandom &&
                   (give.ammo < 1 || give.ammo > g_pocket_rules[state->rule].ammo_count))) {
        return;
    }
    PocketRule& rule = g_pocket_rules[state->rule];
    if (give.clear) {
        PocketClear(state);
    }
    bool loaded = give.clear;
    int used[16] = {};
    for (int i = 0; i < give.count && i < 16; ++i) {
        int ammo = give.ammo;
        int power = give.power;
        if (ammo == kPocketGiveRandom) {
            ammo = PocketRandomAmmo(rule, used, i);
            power = 1;
            if (ammo <= 0) {
                break;
            }
            used[i] = ammo;
        }
        loaded = (give.front ? PocketPushFront(state, character, ammo, power)
                             : PocketPushShot(state, character, ammo, power)) || loaded;
    }
    if (loaded) {
        LogOnce(&g_logged_pocket_give, kOwner, "pocket_give: a spell loaded a shot into the pocket");
        QueuePocketSync(character);
    }
}

void PocketGiveAfterTrigger(void* ability) {
    if (g_pocket_rule_count == 0 || !ability) {
        return;
    }
    const AbilityKeywordInfo* info = AbilityKeywords(ability);
    void* caster = AbilityCaster(ability);
    if (info->pocket_next_aoe > 0) {
        PocketState* marked = FindPocketState(caster, false);
        if (marked && marked->next_aoe < info->pocket_next_aoe) {
            marked->next_aoe = info->pocket_next_aoe;
        }
    }
    if (!info->pocket_give[0]) {
        return;
    }
    const int r = caster ? FindPocketRule(caster) : -1;
    if (r < 0) {
        return;
    }
    int power = 1;
    int ammo = kPocketGiveRandom;
    if (!TextEquals(info->pocket_give, "random")) {
        ammo = PocketAmmoForId(g_pocket_rules[r], info->pocket_give, &power);
        if (ammo <= 0) {
            LogOnce(&g_logged_pocket_give_unknown, kOwner,
                    "pocket_give: the id is not an ammo of the caster's pocket_ammo rule");
            return;
        }
    }
    const unsigned slot = g_pocket_give_next++ % kMaxPocketGives;
    g_pocket_gives[slot] = {caster, ammo, power, info->pocket_give_count, info->pocket_give_front,
                            info->pocket_give_clear};
    if (info->pocket_volley || !QueueGameCallback(caster, &RunPocketGive, slot)) {
        RunPocketGive(slot);
    }
}

void* g_pocket_self_shots[kMaxPocketGives] = {};
unsigned g_pocket_self_shot_next = 0;
volatile LONG g_logged_pocket_self_shot = 0;

void RunPocketSelfShot(std::uintptr_t payload) {
    void* character = g_pocket_self_shots[payload % kMaxPocketGives];
    g_pocket_self_shots[payload % kMaxPocketGives] = nullptr;
    if (!character || !FollowUpCharacterAlive(character)) {
        return;
    }
    PocketState* state = FindPocketState(character, false);
    if (!state || state->count == 0) {
        return;
    }
    const PocketRule& rule = g_pocket_rules[state->rule];
    const int ammo = state->queue[0];
    if (ammo < 1 || ammo > rule.ammo_count) {
        return;
    }
    char sized[kIdBufSize];
    const char* shot = PocketShotAbility(rule, ammo, state->power[0], sized, sizeof(sized));
    const void* gon = AbilityDefinitionGon(shot);
    const void* self = REAT::Pocket::Self(gon);
    if (!self && !TextEquals(shot, rule.ammo[ammo - 1])) {
        gon = AbilityDefinitionGon(rule.ammo[ammo - 1]);
        self = REAT::Pocket::Self(gon);
    }
    PocketPopShot(state);
    LogPocket("self shot", state);
    if (self) {
        DispatchConfiguredEffects(self, character, character, nullptr, false, false, true);
    }
    LogOnce(&g_logged_pocket_self_shot, kOwner, "pocket_self_shot: a unit shot itself with its oldest shot");
    QueuePocketSync(character);
}

void PocketSelfShotAfterTrigger(void* ability) {
    if (g_pocket_rule_count == 0 || !ability || !AbilityKeywords(ability)->pocket_self_shot) {
        return;
    }
    void* caster = AbilityCaster(ability);
    if (!caster || FindPocketRule(caster) < 0) {
        return;
    }
    const unsigned slot = g_pocket_self_shot_next++ % kMaxPocketGives;
    g_pocket_self_shots[slot] = caster;
    if (!QueueGameCallback(caster, &RunPocketSelfShot, slot)) {
        RunPocketSelfShot(slot);
    }
}

constexpr int kMaxPocketVolleys = 4;
constexpr int kMaxPocketVolleyTiles = 8;
struct PocketVolley {
    void* character;
    void* battle;
    int needed;
    int count;
    int next;
    int hits;
    int rewarded;
    bool firing;
    std::uint64_t tiles[kMaxPocketVolleyTiles];
    char stage[kIdBufSize];
    void* reset_node;
};
PocketVolley g_pocket_volleys[kMaxPocketVolleys] = {};
volatile LONG g_logged_pocket_volley = 0;
volatile LONG g_logged_pocket_volley_stuck = 0;
volatile LONG g_pocket_volley_logs = 0;

void PocketVolleyLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_pocket_volley_logs) <= 48) {
        Log(kOwner, text);
    }
}

PocketVolley* FindPocketVolley(void* character, bool create) {
    void* battle = character ? ReadBattleKey(character) : nullptr;
    PocketVolley* empty = nullptr;
    for (PocketVolley& v : g_pocket_volleys) {
        if (v.character && v.battle != battle) {
            MemoryZeroBytes(&v, sizeof(v));
        }
        if (v.character && v.character == character) {
            return &v;
        }
        if (!v.character && !empty) {
            empty = &v;
        }
    }
    if (create && empty) {
        MemoryZeroBytes(empty, sizeof(*empty));
        empty->character = character;
        empty->battle = battle;
    }
    return create ? empty : nullptr;
}

bool PocketVolleyTargetAllowed(void* ability) {
    const AbilityKeywordInfo* info = AbilityKeywords(ability);
    if (!(info->pocket_volley || info->pocket_compact[0]) || info->pocket_give[0]) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    const PocketState* state = caster ? FindPocketState(caster, true) : nullptr;
    return state && state->count > 0;
}

void PocketVolleyNoteHit(void* victim, const void* damage_instance) {
    if (g_pocket_rule_count == 0 || !StandRealHit(victim, damage_instance)) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim) {
        return;
    }
    PocketVolley* v = FindPocketVolley(attacker, false);
    if (v && v->firing) {
        ++v->hits;
    }
}

void EndPocketVolley(PocketVolley* v, const char* why) {
    void* character = v->character;
    if (character && v->rewarded > 0 && FollowUpCharacterAlive(character)) {
        DispatchVanillaEffect(character, "DamageUp", -v->rewarded);
    }
    char text[160];
    wsprintfA(text, "pocket_volley: ended after %d of %d shots, %d hits (%s)", v->next, v->count, v->hits, why);
    PocketVolleyLog(text);
    MemoryZeroBytes(v, sizeof(*v));
}

void RunPocketVolleyStep(std::uintptr_t payload) {
    PocketVolley* v = &g_pocket_volleys[payload % kMaxPocketVolleys];
    void* character = v->character;
    if (!character || !v->firing) {
        return;
    }
    if (!FollowUpCharacterAlive(character) || ReadBattleKey(character) != v->battle) {
        EndPocketVolley(v, "caster gone");
        return;
    }
    if (v->hits > v->rewarded) {
        DispatchVanillaEffect(character, "DamageUp", v->hits - v->rewarded);
        v->rewarded = v->hits;
    }
    PocketState* state = FindPocketState(character, false);
    if (v->next >= v->count || !state || state->count == 0) {
        EndPocketVolley(v, v->next >= v->count ? "every tile shot" : "out of shots");
        return;
    }
    PocketSync(character);
    void* basic = nullptr;
    char id[kIdBufSize] = {};
    const PocketRule& rule = g_pocket_rules[state->rule];
    if (!ReadPointerAt(character, 0xD8, &basic) || !basic || !DukeAbilityId(basic, id, sizeof(id)) ||
        TextEquals(id, rule.plain) || !PocketIsOurs(rule, id)) {
        EndPocketVolley(v, "basic attack is not a shot");
        return;
    }
    char next_shot[kIdBufSize];
    if (!TextEquals(id, PocketShotFor(character, rule, state->queue[0], state->power[0], next_shot,
                                      sizeof(next_shot)))) {
        EndPocketVolley(v, "basic attack is not the next shot");
        return;
    }
    const std::uint64_t raw = v->tiles[v->next++];
    BoardPosition target{};
    BoardPosition here{};
    void* tactics = FindCharacterTacticsObject(character);
    if (!ReadBoardPosition(raw, &target) || !tactics || !ReadTacticsPosition(tactics, &here)) {
        EndPocketVolley(v, "tile unreadable");
        return;
    }
    const int dx = target.x - here.x;
    const int dy = target.y - here.y;
    BoardPosition facing{};
    if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) {
        facing.x = dx < 0 ? -1 : 1;
    } else {
        facing.y = dy < 0 ? -1 : 1;
    }
    alignas(16) unsigned char action[0x90] = {};
    *reinterpret_cast<int*>(action + 0x00) = 2;
    *reinterpret_cast<void**>(action + 0x08) = basic;
    *reinterpret_cast<std::uint64_t*>(action + 0x10) = raw;
    *reinterpret_cast<std::uint64_t*>(action + 0x18) = PackBoardPosition(facing);
    *reinterpret_cast<void**>(action + 0x20) = character;
    if (IsReadableAddress(static_cast<char*>(character) - 8, sizeof(void*))) {
        *reinterpret_cast<void**>(action + 0x28) = *reinterpret_cast<void**>(static_cast<char*>(character) - 8);
    }
    action[0x30] = 1;
    const int triggers_before = state->triggers;
    auto do_action = reinterpret_cast<CharacterDoActionFn>(g_game_base + kCharacterDoActionRva);
    do_action(character, action, true);
    if (state->triggers == triggers_before) {
        LogOnce(&g_logged_pocket_volley_stuck, kOwner, "pocket_volley: DoAction did not fire the shot");
        EndPocketVolley(v, "shot did not fire");
        return;
    }
    LogOnce(&g_logged_pocket_volley, kOwner, "pocket_volley: fired a shot at a picked tile");
    if (!QueueGameCallback(character, &RunPocketVolleyStep, payload)) {
        EndPocketVolley(v, "queue unavailable");
    }
}

void RunPocketVolleyStart(std::uintptr_t payload) {
    PocketVolley* v = &g_pocket_volleys[payload % kMaxPocketVolleys];
    void* character = v->character;
    if (!character) {
        return;
    }
    if (!FollowUpCharacterAlive(character)) {
        MemoryZeroBytes(v, sizeof(*v));
        return;
    }
    ClearPendingFollowUp(character);
    if (v->reset_node && v->stage[0] && g_character_find_ability && g_original_effect_dispatch) {
        GameString name;
        void* stage = nullptr;
        if (InitGameString(&name, v->stage)) {
            stage = g_character_find_ability(character, &name, true);
            FreeGameString(&name);
        }
        GameString effect;
        if (stage && InitGameString(&effect, "TransformAbility")) {
            alignas(8) unsigned char instance[kDamageInstanceBytes];
            MemoryZeroBytes(instance, sizeof(instance));
            *reinterpret_cast<void**>(instance + 0x10) = character;
            *reinterpret_cast<void**>(instance + 0x20) = stage;
            g_original_effect_dispatch(&effect, character, 1, v->reset_node, character, instance, false, false);
            FreeGameString(&effect);
        } else {
            PocketVolleyLog("pocket_volley: the stage to turn back was not found");
        }
    }
    char text[96];
    wsprintfA(text, "pocket_volley: %d tiles picked, firing", v->count);
    PocketVolleyLog(text);
    v->firing = true;
    v->next = 0;
    v->hits = 0;
    v->rewarded = 0;
    RunPocketVolleyStep(payload);
}

void PocketVolleyAfterTrigger(void* ability) {
    if (g_pocket_rule_count == 0 || !ability || !AbilityKeywords(ability)->pocket_volley) {
        return;
    }
    void* caster = AbilityCaster(ability);
    PocketState* state = caster ? FindPocketState(caster, true) : nullptr;
    MultiPickState* picks = caster ? FindMultiPick(caster, false) : nullptr;
    if (!state || !picks || picks->count <= 0) {
        return;
    }
    PocketVolley* v = FindPocketVolley(caster, true);
    if (!v || v->firing) {
        return;
    }
    if (picks->count == 1) {
        MemoryZeroBytes(v, sizeof(*v));
        v->character = caster;
        v->battle = ReadBattleKey(caster);
        v->needed = state->count < kMaxPocketVolleyTiles ? state->count : kMaxPocketVolleyTiles;
    }
    if (picks->count < v->needed) {
        return;
    }
    const FollowUpAbilityEntry* follow = FindFollowUpAbility(ability);
    const void* gon = IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))
                          ? *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28)
                          : nullptr;
    v->reset_node = REAT::Pocket::VolleyReset(gon);
    v->stage[0] = 0;
    if (follow) {
        lstrcpynA(v->stage, follow->follow_up_id, kIdBufSize);
    }
    v->count = picks->count < kMaxPocketVolleyTiles ? picks->count : kMaxPocketVolleyTiles;
    for (int i = 0; i < v->count; ++i) {
        v->tiles[i] = picks->targets[i];
    }
    MemoryZeroBytes(picks, sizeof(*picks));
    const std::uintptr_t slot = static_cast<std::uintptr_t>(v - g_pocket_volleys);
    if (!QueueGameCallback(caster, &RunPocketVolleyStart, slot)) {
        RunPocketVolleyStart(slot);
    }
}

constexpr ULONGLONG kPocketSpentPelletsMs = 4000;

int PocketShotgunPellets(void* ability) {
    if (g_pocket_rule_count == 0 || !ability) {
        return 0;
    }
    const PocketState* state = FindPocketState(AbilityCaster(ability), false);
    char id[kIdBufSize] = {};
    if (!state || !DukeAbilityId(ability, id, sizeof(id))) {
        return 0;
    }
    const PocketRule& rule = g_pocket_rules[state->rule];
    const int spent = state->spent_ammo;
    if (spent >= 1 && spent <= rule.ammo_count && rule.stack[spent - 1] && state->spent_power > 0 &&
        GetTickCount64() - state->spent_tick < kPocketSpentPelletsMs && TextEquals(id, rule.ammo[spent - 1])) {
        return state->spent_power;
    }
    if (state->count == 0) {
        return 0;
    }
    const int ammo = state->queue[0];
    if (ammo < 1 || ammo > rule.ammo_count || !rule.stack[ammo - 1] || !TextEquals(id, rule.ammo[ammo - 1])) {
        return 0;
    }
    return state->power[0];
}

volatile LONG g_logged_pocket_load_full = 0;

bool PocketLoadTargetAllowed(void* ability) {
    if (g_pocket_rule_count == 0 || !AbilityKeywords(ability)->pocket_load) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    const PocketState* state = FindPocketState(caster, true);
    if (!state || state->count < PocketMaxFor(caster, g_pocket_rules[state->rule]) ||
        (PocketDualMode(caster) == 1 && state->other.count < PocketMaxFor(caster, g_pocket_rules[state->rule]))) {
        return true;
    }
    LogOnce(&g_logged_pocket_load_full, kOwner, "pocket_ammo: pocket full, Load Gun can't target");
    return false;
}

struct PocketCompactPending {
    void* character;
    char id[64];
};
constexpr int kMaxPocketCompacts = 4;
PocketCompactPending g_pocket_compacts[kMaxPocketCompacts] = {};
unsigned g_pocket_compact_next = 0;
volatile LONG g_logged_pocket_compact = 0;

void RunPocketCompact(std::uintptr_t payload) {
    PocketCompactPending& p = g_pocket_compacts[payload % kMaxPocketCompacts];
    void* character = p.character;
    p.character = nullptr;
    if (!character || !FollowUpCharacterAlive(character)) {
        return;
    }
    PocketState* state = FindPocketState(character, false);
    if (!state || state->count == 0) {
        return;
    }
    const PocketRule& rule = g_pocket_rules[state->rule];
    int power = 1;
    const int big = PocketAmmoForId(rule, p.id, &power);
    if (big <= 0) {
        LogOnce(&g_logged_pocket_give_unknown, kOwner, "pocket_compact: the id is not an ammo of the pocket_ammo rule");
        return;
    }
    unsigned char parts[kMaxPocketSize];
    unsigned char sizes[kMaxPocketSize];
    int n = 0;
    for (int i = 0; i < state->count; ++i) {
        if (state->big_count > 0 && state->big_shot > 0 && state->queue[i] == state->big_shot) {
            for (int b = 0; b < state->big_count && n < kMaxPocketSize; ++b) {
                parts[n] = state->big_ammo[b];
                sizes[n++] = state->big_power[b];
            }
        } else if (n < kMaxPocketSize) {
            parts[n] = state->queue[i];
            sizes[n++] = state->power[i];
        }
    }
    for (int i = 0; i < n; ++i) {
        state->big_ammo[i] = parts[i];
        state->big_power[i] = sizes[i];
    }
    state->big_count = n;
    state->big_shot = big;
    state->queue[0] = static_cast<unsigned char>(big);
    state->power[0] = 1;
    state->load_tick[0] = GetTickCount64();
    state->count = 1;
    LogOnce(&g_logged_pocket_compact, kOwner, "pocket_compact: the barrel became one Big Shot");
    LogPocket("compacted", state);
    QueuePocketSync(character);
}

void PocketCompactAfterTrigger(void* ability) {
    if (g_pocket_rule_count == 0 || !ability || !AbilityKeywords(ability)->pocket_compact[0]) {
        return;
    }
    void* caster = AbilityCaster(ability);
    if (!caster || FindPocketRule(caster) < 0) {
        return;
    }
    const unsigned slot = g_pocket_compact_next++ % kMaxPocketCompacts;
    g_pocket_compacts[slot].character = caster;
    lstrcpynA(g_pocket_compacts[slot].id, AbilityKeywords(ability)->pocket_compact, 64);
    if (!QueueGameCallback(caster, &RunPocketCompact, slot)) {
        RunPocketCompact(slot);
    }
}

void RunPocketSwitch(std::uintptr_t payload) {
    void* character = reinterpret_cast<void*>(payload);
    if (!character || !FollowUpCharacterAlive(character) || PocketDualMode(character) <= 0) {
        return;
    }
    PocketState* state = FindPocketState(character, false);
    if (!state) {
        return;
    }
    PocketSwapBarrels(*state);
    LogPocket("switched barrels", state);
    QueuePocketSync(character);
}

void PocketSwitchAfterTrigger(void* ability) {
    if (g_pocket_rule_count == 0 || !ability || !AbilityKeywords(ability)->pocket_switch) {
        return;
    }
    void* caster = AbilityCaster(ability);
    if (caster && !QueueGameCallback(caster, &RunPocketSwitch, reinterpret_cast<std::uintptr_t>(caster))) {
        RunPocketSwitch(reinterpret_cast<std::uintptr_t>(caster));
    }
}

struct PocketCookPending {
    void* character;
    char pairs[256];
    int count;
};
constexpr int kMaxPocketCooks = 4;
PocketCookPending g_pocket_cooks[kMaxPocketCooks] = {};
unsigned g_pocket_cook_next = 0;
volatile LONG g_logged_pocket_cook = 0;

int PocketCookedAmmo(const PocketRule& rule, const char* pairs, int ammo) {
    if (ammo < 1 || ammo > rule.ammo_count) {
        return 0;
    }
    const char* from_id = rule.ammo[ammo - 1];
    const int from_length = lstrlenA(from_id);
    for (const char* p = pairs; *p;) {
        while (*p == ' ' || *p == ',' || *p == '"') ++p;
        const char* key = p;
        while (*p && *p != '=' && *p != ',') ++p;
        const int key_length = static_cast<int>(p - key);
        if (*p != '=') {
            continue;
        }
        const char* value = ++p;
        while (*p && *p != ',' && *p != ' ' && *p != '"') ++p;
        const int value_length = static_cast<int>(p - value);
        if (key_length != from_length || !MemoryEquals(key, from_id, from_length) || value_length <= 0 ||
            value_length >= kIdBufSize) {
            continue;
        }
        char to_id[kIdBufSize];
        MemoryCopyBytes(to_id, value, value_length);
        to_id[value_length] = 0;
        int power = 1;
        return PocketAmmoForId(rule, to_id, &power);
    }
    return 0;
}

void RunPocketCook(std::uintptr_t payload) {
    PocketCookPending& entry = g_pocket_cooks[payload % kMaxPocketCooks];
    const PocketCookPending cook = entry;
    entry = {};
    PocketState* state = cook.character && FollowUpCharacterAlive(cook.character)
                             ? FindPocketState(cook.character, false) : nullptr;
    if (!state) {
        return;
    }
    const PocketRule& rule = g_pocket_rules[state->rule];
    int left = cook.count > 0 ? cook.count : 0x7fffffff;
    int cooked = 0;
    for (int i = 0; i < state->count && left > 0; ++i) {
        const int to = PocketCookedAmmo(rule, cook.pairs, state->queue[i]);
        if (to > 0) {
            state->queue[i] = static_cast<unsigned char>(to);
            state->load_tick[i] = GetTickCount64();
            --left;
            ++cooked;
        }
    }
    for (int i = 0; cook.count <= 0 && i < state->other.count; ++i) {
        const int to = PocketCookedAmmo(rule, cook.pairs, state->other.queue[i]);
        if (to > 0) {
            state->other.queue[i] = static_cast<unsigned char>(to);
            ++cooked;
        }
    }
    if (cooked > 0) {
        LogOnce(&g_logged_pocket_cook, kOwner, "pocket_cook: loaded shots were cooked");
        LogPocket("cooked", state);
        QueuePocketSync(cook.character);
    }
}

void PocketCookAfterTrigger(void* ability) {
    if (g_pocket_rule_count == 0 || !ability || !AbilityKeywords(ability)->pocket_cook[0]) {
        return;
    }
    void* caster = AbilityCaster(ability);
    if (!caster || FindPocketRule(caster) < 0) {
        return;
    }
    const unsigned slot = g_pocket_cook_next++ % kMaxPocketCooks;
    g_pocket_cooks[slot].character = caster;
    lstrcpynA(g_pocket_cooks[slot].pairs, AbilityKeywords(ability)->pocket_cook, sizeof(g_pocket_cooks[slot].pairs));
    g_pocket_cooks[slot].count = AbilityKeywords(ability)->pocket_cook_count;
    if (!QueueGameCallback(caster, &RunPocketCook, slot)) {
        RunPocketCook(slot);
    }
}

bool PocketBlindTargetAllowed(void* ability, std::uint64_t target) {
    if (g_pocket_mod_count == 0 || !ability) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    void* basic = nullptr;
    if (!caster || !ReadPointerAt(caster, 0xD8, &basic) || basic != ability) {
        return true;
    }
    int tier = 0;
    const PocketMod* mod = ForEachPocketMod(caster, &tier, [](const PocketMod* m, int t) {
        return m->blind[t] > 0;
    });
    BoardPosition to = {};
    BoardPosition here = {};
    void* tactics = mod ? FindCharacterTacticsObject(caster) : nullptr;
    if (!tactics || !ReadBoardPosition(target, &to) || !ReadTacticsPosition(tactics, &here)) {
        return true;
    }
    const int dx = to.x - here.x;
    const int dy = to.y - here.y;
    return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) > mod->blind[tier];
}

struct MoveUseCount {
    void* character;
    void* battle;
    int used;
};
constexpr int kMaxMoveUseCounts = 16;
MoveUseCount g_move_use_counts[kMaxMoveUseCounts] = {};
volatile LONG g_logged_move_uses = 0;

void RunMoveUseRefresh(std::uintptr_t payload) {
    void* character = reinterpret_cast<void*>(payload);
    if (character && FollowUpCharacterAlive(character)) {
        DispatchVanillaEffect(character, "RefreshMovePoints", 1);
        LogOnce(&g_logged_move_uses, kOwner, "move_uses: the move came back");
    }
}

void MoveUsesAfterTrigger(void* ability) {
    if (!ability || AbilityKeywords(ability)->move_uses <= 1) {
        return;
    }
    void* caster = AbilityCaster(ability);
    if (!caster) {
        return;
    }
    void* battle = ReadBattleKey(caster);
    MoveUseCount* entry = nullptr;
    for (MoveUseCount& e : g_move_use_counts) {
        if (e.character == caster && e.battle == battle) {
            entry = &e;
            break;
        }
        if (!entry && (!e.character || e.battle != battle)) {
            entry = &e;
        }
    }
    if (!entry) {
        return;
    }
    if (entry->character != caster || entry->battle != battle) {
        entry->character = caster;
        entry->battle = battle;
        entry->used = 0;
    }
    if (++entry->used < AbilityKeywords(ability)->move_uses &&
        !QueueGameCallback(caster, &RunMoveUseRefresh, reinterpret_cast<std::uintptr_t>(caster))) {
        RunMoveUseRefresh(reinterpret_cast<std::uintptr_t>(caster));
    }
}

void MoveUsesTurnBegin(void* character) {
    for (MoveUseCount& e : g_move_use_counts) {
        if (e.character == character) {
            e.used = 0;
        }
    }
}

volatile LONG g_logged_pocket_turn_shot = 0;

void PocketTurnBegin(void* character) {
    if (g_pocket_rule_count == 0 || !character || FindPocketRule(character) < 0) {
        return;
    }
    g_corner_meter_unit = character;
    PocketState* state = FindPocketState(character, true);
    if (state) {
        state->next_aoe_on = false;
        if (state->next_aoe > 0) {
            state->next_aoe_on = DispatchStatusThroughChain(character, "TempBasicAttackBonusAOE", state->next_aoe,
                                                            character);
        }
        PocketRule& rule = g_pocket_rules[state->rule];
        if (rule.turn_ammo > 0) {
            PocketReadAmmoFields(rule, rule.turn_ammo - 1);
        }
        bool added = false;
        int tier = 0;
        const PocketMod* mod = ForEachPocketMod(character, &tier, [](const PocketMod* m, int t) {
            return m->scrounge[t] > 0 && m->pool_count > 0;
        });
        if (mod) {
            const int low = mod->scrounge_min[tier] < 1 ? 1 : mod->scrounge_min[tier];
            const int high = mod->scrounge[tier] < low ? low : mod->scrounge[tier];
            const int shots = low + PocketModRandom(high - low + 1);
            for (int i = 0; i < shots; ++i) {
                const int ammo = mod->pool[PocketModRandom(mod->pool_count)];
                if (ammo < 1 || ammo > rule.ammo_count) {
                    continue;
                }
                if (!PocketPushShot(state, character, ammo, 1, false)) {
                    break;
                }
                added = true;
            }
            if (added) {
                LogOnce(&g_logged_pocket_turn_shot, kOwner, "pocket_ammo: turn start shot loaded");
                LogPocket("turn start scrounge", state);
            }
            PocketSync(character);
            QueuePocketSync(character);
            return;
        }
        for (int i = 0; i < rule.turn; ++i) {
            if (!PocketPushShot(state, character, rule.turn_ammo, 1)) {
                break;
            }
            added = true;
        }
        if (added) {
            LogOnce(&g_logged_pocket_turn_shot, kOwner, "pocket_ammo: turn start shot loaded");
            LogPocket("turn start shot", state);
        }
    }
    PocketSync(character);
    QueuePocketSync(character);
}

const PocketState* PocketHudState() {
    void* battle = CornerMeterBattle();
    if (!battle || !g_corner_meter_unit || g_pocket_rule_count == 0 ||
        g_panel_turn_unit != g_corner_meter_unit) {
        return nullptr;
    }
    for (const PocketState& state : g_pocket_states) {
        if (state.character == g_corner_meter_unit && state.battle == battle &&
            ReadBattleKey(state.character) == battle && DukeAlive(state.character) &&
            MeterOwnerEnabled(state.character, g_pocket_rules[state.rule].owner) &&
            g_pocket_rules[state.rule].ui[0]) {
            return &state;
        }
    }
    return nullptr;
}

bool PocketDisplayVisible() {
    return g_pocket_rule_count > 0 && g_setting_class_ui && CombatScreenUp() &&
           PocketHudState() != nullptr;
}

void ReadPocketLayout(PocketRule& rule) {
    if (rule.layout_read) {
        return;
    }
    rule.layout_read = true;
    char relative[128];
    char path[MAX_PATH];
    wsprintfA(relative, "%s_layout.txt", rule.ui);
    if (!BuildConfigPath(path, sizeof(path), relative)) {
        return;
    }
    char* text = ReadCardFile(path);
    if (!text) {
        Log(kOwner, "pocket_ammo: no layout file next to the pictures, defaults used");
        return;
    }
    PocketLayout& l = rule.layout;
    struct {
        const char* key;
        float* f;
        int* i;
    } keys[] = {
        {"gun_x", &l.gun_x, nullptr}, {"gun_y", &l.gun_y, nullptr},
        {"disk_x", &l.disk_x, nullptr}, {"disk_y", &l.disk_y, nullptr},
        {"cx", &l.cx, nullptr}, {"cy", &l.cy, nullptr}, {"rx", &l.rx, nullptr},
        {"ry", &l.ry, nullptr},
        {"frames", nullptr, &l.frames}, {"cols", nullptr, &l.cols},
        {"chambers", nullptr, &l.chambers}, {"steps", nullptr, &l.steps},
        {"disk2_dx", &l.disk2_dx, nullptr}, {"disk2_dy", &l.disk2_dy, nullptr},
        {"disk2_scale", &l.disk2_scale, nullptr},
    };
    for (const char* line = text; *line;) {
        for (auto& k : keys) {
            const int n = lstrlenA(k.key);
            if (MemoryEquals(line, k.key, n) && line[n] == ' ') {
                char* end = nullptr;
                const double value = std::strtod(line + n + 1, &end);
                if (end && end != line + n + 1) {
                    if (k.f) *k.f = static_cast<float>(value);
                    if (k.i) *k.i = static_cast<int>(value);
                }
            }
        }
        while (*line && *line != '\n') ++line;
        if (*line) ++line;
    }
    HeapFree(GetProcessHeap(), 0, text);
    l.frames = l.frames < 1 ? 1 : l.frames;
    l.cols = l.cols < 1 ? 1 : l.cols;
    l.chambers = l.chambers < 1 ? 1 : l.chambers;
    l.steps = l.steps < 1 ? 1 : l.steps;
}

float PocketEase(float t) {
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

void PocketCell(const OverlayImage* image, int cell, int cols, int rows, float x, float y, float w,
                float h, OverlayColor tint) {
    const float u0 = static_cast<float>(cell % cols) / cols;
    const float v0 = static_cast<float>(cell / cols) / rows;
    OverlayImagePart(image, u0, v0, u0 + 1.0f / cols, v0 + 1.0f / rows, x, y, w, h, tint);
}

void DrawPocketCylinder(const PocketRule& rule, const PocketLayout& l, const OverlayImage* disk, ULONGLONG now,
                        float dx, float dy, float fw, float fh, float alpha, int count,
                        const unsigned char* queue, const ULONGLONG* load_tick, int fired, ULONGLONG turn_tick,
                        int spent_ammo) {
    char file[128];
    const OverlayColor white = {1.0f, 1.0f, 1.0f, alpha};
    const int rows = (l.frames + l.cols - 1) / l.cols;
    const int per = l.frames / l.chambers > 0 ? l.frames / l.chambers : 1;
    float lag = 0.0f;
    if (turn_tick && now - turn_tick < kPocketTurnMs) {
        lag = 1.0f - PocketEase(static_cast<float>(now - turn_tick) / kPocketTurnMs);
    }
    const float turned = static_cast<float>(fired % l.chambers) - lag;
    int frame = static_cast<int>(std::floor(turned * l.frames / l.chambers + 0.5f));
    frame = ((frame % l.frames) + l.frames) % l.frames;
    PocketCell(disk, frame, l.cols, rows, dx, dy, fw, fh, white);

    int order[kMaxPocketSize];
    float order_y[kMaxPocketSize];
    const int n = count < kMaxPocketSize ? count : kMaxPocketSize;
    for (int i = 0; i < n; ++i) {
        const int c = (fired + i) % l.chambers;
        const float ang = (static_cast<float>(c * per - frame)) * 6.28318530f / l.frames;
        order[i] = i;
        order_y[i] = l.cy - l.ry * std::cos(ang);
    }
    for (int i = 1; i < n; ++i) {
        for (int j = i; j > 0 && order_y[order[j]] < order_y[order[j - 1]]; --j) {
            const int t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    }
    for (int oi = 0; oi < n; ++oi) {
        const int i = order[oi];
        const int ammo = queue[i];
        if (ammo < 1 || ammo > rule.ammo_count) {
            continue;
        }
        const int c = (fired + i) % l.chambers;
        const int layer = ((frame - c * per) % l.frames + l.frames) % l.frames;
        const ULONGLONG since = now - load_tick[i];
        if (load_tick[i] && since < kPocketLoadMs && lag == 0.0f && layer % per == 0) {
            wsprintfA(file, "%s_load%d.png", rule.ui, ammo);
            const OverlayImage* load = FindOverlayImage(file);
            if (load && load->width > 0) {
                const float e = PocketEase(static_cast<float>(since) / kPocketLoadMs);
                const int step = static_cast<int>(e * (l.steps - 1) + 0.5f);
                PocketCell(load, (layer / per) * l.steps + step, l.steps, l.chambers, dx, dy, fw, fh,
                           {1.0f, 1.0f, 1.0f, (0.4f + 0.6f * e) * alpha});
                continue;
            }
        }
        wsprintfA(file, "%s_shot%d.png", rule.ui, ammo);
        const OverlayImage* shot = FindOverlayImage(file);
        if (shot && shot->width > 0) {
            PocketCell(shot, layer, l.cols, rows, dx, dy, fw, fh, white);
        }
    }
    if (spent_ammo > 0 && spent_ammo <= rule.ammo_count && turn_tick && now - turn_tick < kPocketSpentMs) {
        wsprintfA(file, "%s_load%d.png", rule.ui, spent_ammo);
        const OverlayImage* load = FindOverlayImage(file);
        if (load && load->width > 0) {
            const float tt = static_cast<float>(now - turn_tick) / kPocketSpentMs;
            const int step = l.steps - 1 - static_cast<int>(PocketEase(tt) * (l.steps - 1) + 0.5f);
            PocketCell(load, step, l.steps, l.chambers, dx, dy, fw, fh, {1.0f, 1.0f, 1.0f, (1.0f - tt) * alpha});
        }
    }
}

void DrawPocketDisplay(int width, int height) {
    const PocketState* state = PocketHudState();
    if (!state) {
        return;
    }
    PocketRule& rule = g_pocket_rules[state->rule];
    ReadPocketLayout(rule);
    const PocketLayout& l = rule.layout;
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    char file[128];
    wsprintfA(file, "%s_gun.png", rule.ui);
    const OverlayImage* gun = FindOverlayImage(file);
    wsprintfA(file, "%s_disk.png", rule.ui);
    const OverlayImage* disk = FindOverlayImage(file);
    const float k = HudUnit(v);
    const ULONGLONG now = GetTickCount64();
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    if (gun && gun->width > 0) {
        OverlayImageRect(gun, std::floor(v.x + l.gun_x * k), std::floor(v.y + l.gun_y * k),
                         std::floor(gun->width * k + 0.5f), std::floor(gun->height * k + 0.5f), white);
    }
    if (!disk || disk->width <= 0) {
        EndShaderLayer();
        return;
    }
    const int rows = (l.frames + l.cols - 1) / l.cols;
    const float fw = disk->width / static_cast<float>(l.cols) * k;
    const float fh = disk->height / static_cast<float>(rows) * k;
    const float dx = std::floor(v.x + l.disk_x * k);
    const float dy = std::floor(v.y + l.disk_y * k);
    const int dual = PocketDualMode(state->character);
    if (dual > 0) {
        DrawPocketCylinder(rule, l, disk, now, dx + fw * l.disk2_dx, dy + fh * l.disk2_dy, fw * l.disk2_scale,
                           fh * l.disk2_scale, 0.7f, state->other.count, state->other.queue,
                           state->other.load_tick, state->other.fired, state->other.turn_tick, 0);
    }
    DrawPocketCylinder(rule, l, disk, now, dx, dy, fw, fh, 1.0f, state->count, state->queue, state->load_tick,
                       state->fired, state->turn_tick, state->spent_ammo);
    EndShaderLayer();
}
