constexpr std::uint32_t kParticleCreateRva = 0x1C0EB0;
constexpr std::uint32_t kSceneNewEntityRva = 0x96B3E0;
constexpr std::uint32_t kParticlePrewarmRva = 0x9CB980;
constexpr int kSceneUnloadingOffset = 0x4B0;
constexpr int kParticleTransformOffset = 0x50;
constexpr int kTransformPositionOffset = 0x80;
constexpr int kForecastMaxList = 24;
constexpr int kForecastMaxWeathers = 64;
constexpr int kForecastMaxCasters = 4;
constexpr int kForecastMaxPatches = 48;
constexpr int kForecastMaxInside = 256;
constexpr int kForecastMaxUnits = 256;
constexpr int kForecastMaxGroups = 8;
constexpr int kForecastMaxItems = 4;

constexpr unsigned char kExpectedParticleCreatePrologue[] = {
    0x40, 0x53, 0x55, 0x41, 0x56, 0x48, 0x83, 0xEC,
    0x40, 0x80, 0xB9, 0xB0, 0x04, 0x00, 0x00, 0x00,
};
constexpr unsigned char kExpectedSceneNewEntityPrologue[] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9,
    0xB0, 0x04, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xF9,
};
constexpr unsigned char kExpectedParticlePrewarmPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48,
    0x89, 0x70, 0x10, 0x48, 0x89, 0x78, 0x18, 0x55,
};

using ParticleCreateFn = void*(__fastcall*)(void* scene, void* entity, const char* name);
using SceneNewEntityFn = void*(__fastcall*)(void* scene);
using ParticlePrewarmFn = void(__fastcall*)(void* particle, double seconds, int steps);

struct ForecastItem {
    char name[160];
    int amount;
};
struct ForecastGroup {
    int chance;
    int count;
    ForecastItem items[kForecastMaxItems];
};
struct ForecastList {
    int count;
    ForecastGroup groups[kForecastMaxGroups];
};
struct ForecastWeather {
    char id[kIdBufSize];
    char look[kIdBufSize];
    char icon[kIdBufSize];
    bool damaging;
    bool corpses;
    char skip_if[kIdBufSize];
    char real[kIdBufSize];
    char family[16];
    char element[16];
    ForecastList end;
    ForecastList start;
    ForecastList inside;
};

struct ForecastRule {
    bool on;
    char cls[kIdBufSize];
    int list;
    int damaging;
    int weather_count;
    ForecastWeather weathers[kForecastMaxWeathers];
};
ForecastRule g_forecast = {};
int g_forecast_loaded_rules = -1;

constexpr int kForecastMaxPassiveRules = 12;
constexpr int kForecastMaxFx = 32;
constexpr int kForecastMaxRadius = 4;
struct ForecastPassiveRule {
    char passive[kIdBufSize];
    int list[2];
    char family[2][16];
    int grow[2];
    int boost[2];
    int power[2];
    int drift[2];
    int toward[2];
    bool crazy[2];
    int ring[2];
    bool basic_once[2];
    int basic_extra[2];
    int list_times[2];
    bool cross[2];
    int places[2];
    ForecastList ally_wet[2];
    ForecastList while_wet[2];
    ForecastList while_burned[2];
    ForecastList while_hot[2];
    char enemy_family[16];
    ForecastList enemy_inside[2];
};
ForecastPassiveRule g_forecast_passives[kForecastMaxPassiveRules] = {};
int g_forecast_passive_count = 0;

struct ForecastMods {
    int list;
    bool water;
    bool fire;
    int grow;
    int boost;
    int power;
    int drift;
    int toward;
    bool crazy;
    int ring;
    bool basic_once;
    int basic_extra;
    int list_times;
    bool cross;
    int places;
};

struct ForecastCaster {
    void* unit;
    void* battle;
    int round;
    int count;
    int weathers[kForecastMaxList];
    int picked;
    bool placed;
    int placements;
    bool rolled;
    int basic_uses;
};
ForecastCaster g_forecast_casters[kForecastMaxCasters] = {};

struct ForecastPatch {
    int serial;
    int weather;
    BoardPosition at;
    int radius;
    int ring;
    int width;
    int height;
    int power;
    int bonus;
    int drift;
    int toward;
    bool crazy;
    bool cross;
    void* owner;
    int fx_count;
    void* fx[kForecastMaxFx];
};
ForecastPatch g_forecast_patches[kForecastMaxPatches] = {};
int g_forecast_next_serial = 1;

struct ForecastInside {
    void* unit;
    std::uint64_t generation;
    int patch;
};
ForecastInside g_forecast_inside[kForecastMaxInside] = {};

struct ForecastHeld {
    void* unit;
    std::uint64_t generation;
    int rule;
    int kind;
    int tier;
};
constexpr int kForecastMaxHeld = 128;
ForecastHeld g_forecast_held[kForecastMaxHeld] = {};

struct ForecastSnailHalf {
    void* caster;
    int count;
    void* chosen[64];
};
ForecastSnailHalf g_forecast_snail = {};

void* g_forecast_pending_clear = nullptr;

struct ForecastPendingPlace {
    void* caster;
    void* battle;
    int weather;
    BoardPosition at;
};
ForecastPendingPlace g_forecast_pending_place = {};

void* g_forecast_battle = nullptr;
void* g_forecast_active = nullptr;
int g_forecast_round = -1;
int g_forecast_pending_pick = -1;
int g_forecast_hover = -1;
CardUiRect g_forecast_rows[kForecastMaxList] = {};
int g_forecast_row_count = 0;
HWND g_forecast_window = nullptr;
WNDPROC g_forecast_previous_proc = nullptr;
std::uint32_t g_forecast_rng = 0;
int g_forecast_ready = 0;
ParticleCreateFn g_particle_create = nullptr;
SceneNewEntityFn g_scene_new_entity = nullptr;
ParticlePrewarmFn g_particle_prewarm = nullptr;
volatile LONG g_forecast_logs = 0;

void LogForecast(const char* text, const char* id = nullptr, int number = 0) {
    if (!g_log || InterlockedIncrement(&g_forecast_logs) > 400) {
        return;
    }
    char line[200];
    wsprintfA(line, "forecast: %s (%s, %d)", text, id ? id : "-", number);
    Log(kOwner, line);
}

int ForecastNumber(const char* text) {
    int value = 0;
    bool negative = *text == '-';
    if (negative) ++text;
    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (*text++ - '0');
    }
    return negative ? -value : value;
}

void ParseForecastList(const char* text, ForecastList* out) {
    *out = {};
    const char* p = text;
    while (*p && out->count < kForecastMaxGroups) {
        ForecastGroup& g = out->groups[out->count];
        g = {};
        g.chance = 100;
        while (*p && *p != ',') {
            if (*p == '@') {
                g.chance = ForecastNumber(p + 1);
                while (*p && *p != ',') ++p;
                break;
            }
            if (*p == '+') {
                ++p;
                continue;
            }
            ForecastItem item = {};
            int n = 0;
            while (*p && *p != ':' && *p != '+' && *p != '@' && *p != ',' && n + 1 < static_cast<int>(sizeof(item.name))) {
                item.name[n++] = *p++;
            }
            item.amount = 1;
            if (*p == ':') {
                item.amount = ForecastNumber(p + 1);
                ++p;
                while (*p == '-' || (*p >= '0' && *p <= '9')) ++p;
            }
            if (item.name[0] && g.count < kForecastMaxItems) {
                g.items[g.count++] = item;
            }
        }
        if (*p == ',') ++p;
        if (g.count) ++out->count;
    }
}

bool ForecastTierArg(const char* args, const char* key, int tier, char* out, SIZE_T cap) {
    char key2[48];
    wsprintfA(key2, "%s2", key);
    out[0] = 0;
    if (tier >= 2 && GetRuleArg(args, key2, out, cap)) {
        return true;
    }
    return GetRuleArg(args, key, out, cap);
}

int ForecastTierInt(const char* args, const char* key, int tier, int fallback) {
    char v[32];
    return ForecastTierArg(args, key, tier, v, sizeof(v)) && v[0] ? ForecastNumber(v) : fallback;
}

void ForecastTierList(const char* args, const char* key, int tier, ForecastList* out) {
    static char v[1024];
    *out = {};
    if (ForecastTierArg(args, key, tier, v, sizeof(v)) && !TextEquals(v, "none")) {
        ParseForecastList(v, out);
    }
}

void LoadForecastRule() {
    if (g_forecast_loaded_rules == g_gimmick_rule_count) {
        return;
    }
    g_forecast_loaded_rules = g_gimmick_rule_count;
    g_forecast.on = false;
    g_forecast.weather_count = 0;
    g_forecast_passive_count = 0;
    static char value[1024];
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "forecast")) {
            g_forecast.on = true;
            lstrcpynA(g_forecast.cls, rule.passive, sizeof(g_forecast.cls));
            g_forecast.list = RuleArgInt(rule.args, "list", 10);
            g_forecast.damaging = RuleArgInt(rule.args, "damaging", 3);
            if (g_forecast.list < 1) g_forecast.list = 1;
            if (g_forecast.list > kForecastMaxList) g_forecast.list = kForecastMaxList;
            if (g_forecast.damaging < 0) g_forecast.damaging = 0;
            if (g_forecast.damaging > g_forecast.list) g_forecast.damaging = g_forecast.list;
        } else if (TextEquals(rule.type, "forecast_weather") && g_forecast.weather_count < kForecastMaxWeathers) {
            ForecastWeather& w = g_forecast.weathers[g_forecast.weather_count++];
            w = {};
            lstrcpynA(w.id, rule.passive, sizeof(w.id));
            GetRuleArg(rule.args, "look", w.look, sizeof(w.look));
            if (!GetRuleArg(rule.args, "icon", w.icon, sizeof(w.icon))) {
                wsprintfA(w.icon, "weather_%s", w.id);
            }
            w.damaging = RuleArgInt(rule.args, "damaging", 0) != 0;
            w.corpses = RuleArgInt(rule.args, "corpses", 0) != 0;
            GetRuleArg(rule.args, "skip_if", w.skip_if, sizeof(w.skip_if));
            GetRuleArg(rule.args, "real", w.real, sizeof(w.real));
            GetRuleArg(rule.args, "family", w.family, sizeof(w.family));
            GetRuleArg(rule.args, "element", w.element, sizeof(w.element));
            if (GetRuleArg(rule.args, "end", value, sizeof(value))) ParseForecastList(value, &w.end);
            if (GetRuleArg(rule.args, "start", value, sizeof(value))) ParseForecastList(value, &w.start);
            if (GetRuleArg(rule.args, "inside", value, sizeof(value))) ParseForecastList(value, &w.inside);
        } else if (TextEquals(rule.type, "forecast_passive") && g_forecast_passive_count < kForecastMaxPassiveRules) {
            ForecastPassiveRule& r = g_forecast_passives[g_forecast_passive_count++];
            r = {};
            lstrcpynA(r.passive, rule.passive, sizeof(r.passive));
            GetRuleArg(rule.args, "enemy_family", r.enemy_family, sizeof(r.enemy_family));
            for (int t = 1; t <= 2; ++t) {
                const int k = t - 1;
                r.list[k] = ForecastTierInt(rule.args, "list", t, 0);
                ForecastTierArg(rule.args, "family", t, r.family[k], sizeof(r.family[k]));
                r.grow[k] = ForecastTierInt(rule.args, "grow", t, 0);
                r.boost[k] = ForecastTierInt(rule.args, "boost", t, 0);
                r.power[k] = ForecastTierInt(rule.args, "power", t, 1);
                r.drift[k] = ForecastTierInt(rule.args, "drift", t, 0);
                r.toward[k] = ForecastTierInt(rule.args, "toward", t, 0);
                r.crazy[k] = ForecastTierInt(rule.args, "crazy", t, 0) != 0;
                r.ring[k] = ForecastTierInt(rule.args, "ring", t, 0);
                r.basic_once[k] = ForecastTierInt(rule.args, "basic_once", t, 0) != 0;
                r.basic_extra[k] = ForecastTierInt(rule.args, "basic_extra", t, 0);
                r.list_times[k] = ForecastTierInt(rule.args, "list_times", t, 1);
                r.cross[k] = ForecastTierInt(rule.args, "cross", t, 0) != 0;
                r.places[k] = ForecastTierInt(rule.args, "places", t, 1);
                ForecastTierList(rule.args, "ally_wet", t, &r.ally_wet[k]);
                ForecastTierList(rule.args, "while_wet", t, &r.while_wet[k]);
                ForecastTierList(rule.args, "while_burned", t, &r.while_burned[k]);
                ForecastTierList(rule.args, "while_hot", t, &r.while_hot[k]);
                ForecastTierList(rule.args, "enemy_inside", t, &r.enemy_inside[k]);
            }
        }
    }
}

bool ForecastReady() {
    if (g_forecast_ready == 0) {
        const bool ok =
            g_game_base &&
            PrologueMatches(g_game_base, kParticleCreateRva, kExpectedParticleCreatePrologue,
                            sizeof(kExpectedParticleCreatePrologue)) &&
            PrologueMatches(g_game_base, kSceneNewEntityRva, kExpectedSceneNewEntityPrologue,
                            sizeof(kExpectedSceneNewEntityPrologue)) &&
            PrologueMatches(g_game_base, kParticlePrewarmRva, kExpectedParticlePrewarmPrologue,
                            sizeof(kExpectedParticlePrewarmPrologue));
        if (ok) {
            g_particle_create = reinterpret_cast<ParticleCreateFn>(g_game_base + kParticleCreateRva);
            g_scene_new_entity = reinterpret_cast<SceneNewEntityFn>(g_game_base + kSceneNewEntityRva);
            g_particle_prewarm = reinterpret_cast<ParticlePrewarmFn>(g_game_base + kParticlePrewarmRva);
        } else {
            Log(kOwner, "forecast: particle bytes did not match; patches have no look");
        }
        g_forecast_ready = ok ? 1 : -1;
    }
    return g_forecast_ready == 1;
}

std::uint32_t ForecastRandom() {
    if (g_forecast_rng == 0) {
        g_forecast_rng = static_cast<std::uint32_t>(GetTickCount64()) | 1u;
    }
    std::uint32_t x = g_forecast_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_forecast_rng = x;
    return x;
}

bool IsForecasterUnit(void* unit) {
    if (!g_forecast.on || !unit) {
        return false;
    }
    void* cat = ShieldUnitCatData(unit);
    if (!cat || !IsReadableAddress(static_cast<const char*>(cat) + kCatDataClassStringOffset, 0x20)) {
        return false;
    }
    return StdStringEquals(static_cast<const char*>(cat) + kCatDataClassStringOffset, g_forecast.cls);
}

bool ForecastUnitAlive(void* unit) {
    return unit &&
           IsReadableAddress(static_cast<const char*>(unit) + kCharacterCurrentHealthOffset, sizeof(int)) &&
           *reinterpret_cast<const int*>(static_cast<const char*>(unit) + kCharacterCurrentHealthOffset) > 0;
}

bool ForecastUnitTile(void* unit, BoardPosition* out) {
    return ReadTacticsPosition(FindCharacterTacticsObject(unit), out);
}

bool ForecastBoardSize(void* reference, int* width, int* height) {
    const char* grid = static_cast<const char*>(ReadNativeAuraGrid(reference));
    if (!grid || !IsReadableAddress(grid + kGridWidthOffset, 2 * sizeof(int))) {
        return false;
    }
    *width = *reinterpret_cast<const int*>(grid + kGridWidthOffset);
    *height = *reinterpret_cast<const int*>(grid + kGridHeightOffset);
    return *width > 0 && *width <= 64 && *height > 0 && *height <= 64;
}

void ForecastPush(void* unit, void* reference, int tiles) {
    void* object = FindCharacterTacticsObject(unit);
    BoardPosition at{};
    int width = 0, height = 0;
    if (!object || !g_original_tactics_move || !ReadTacticsPosition(object, &at) ||
        !ForecastBoardSize(reference, &width, &height)) {
        return;
    }
    static const int kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    const int* d = kDirs[ForecastRandom() % 4];
    BoardPosition to = at;
    for (int k = 0; k < tiles; ++k) {
        const BoardPosition next{to.x + d[0], to.y + d[1]};
        if (next.x < 0 || next.y < 0 || next.x >= width || next.y >= height ||
            FindBlockerAtPosition(reference, next)) {
            break;
        }
        to = next;
    }
    if (to.x == at.x && to.y == at.y) {
        return;
    }
    g_original_tactics_move(object, PackBoardPosition(to), true, true);
    if (!UnitIsDead(unit)) {
        Hook_CharacterEndMove(unit, true);
    }
}

int ForecastPassiveTier(void* unit, const ForecastPassiveRule& r) {
    int level = 0;
    if (!unit || !r.passive[0] || !CharacterHasPassive(unit, r.passive, &level)) {
        return 0;
    }
    return level >= 2 ? 2 : 1;
}

ForecastMods ForecastModsOf(void* unit) {
    ForecastMods m = {};
    m.power = 1;
    m.list_times = 1;
    m.places = 1;
    for (int i = 0; i < g_forecast_passive_count; ++i) {
        const ForecastPassiveRule& r = g_forecast_passives[i];
        const int t = ForecastPassiveTier(unit, r);
        if (!t) continue;
        const int k = t - 1;
        if (r.list[k] > 0 && (m.list == 0 || r.list[k] < m.list)) m.list = r.list[k];
        if (TextEquals(r.family[k], "water")) m.water = true;
        if (TextEquals(r.family[k], "fire")) m.fire = true;
        m.grow += r.grow[k];
        m.boost += r.boost[k];
        if (r.power[k] > m.power) m.power = r.power[k];
        if (r.drift[k] > m.drift) m.drift = r.drift[k];
        if (r.toward[k] > m.toward) m.toward = r.toward[k];
        m.crazy = m.crazy || r.crazy[k];
        if (r.ring[k] > m.ring) m.ring = r.ring[k];
        m.basic_once = m.basic_once || r.basic_once[k];
        m.basic_extra += r.basic_extra[k];
        if (r.list_times[k] > m.list_times) m.list_times = r.list_times[k];
        m.cross = m.cross || r.cross[k];
        if (r.places[k] > m.places) m.places = r.places[k];
    }
    return m;
}

int g_forecast_scale_power = 1;
int g_forecast_scale_bonus = 0;

int ForecastScaled(int amount) {
    if (amount > 0) return amount * g_forecast_scale_power + g_forecast_scale_bonus;
    return amount * g_forecast_scale_power;
}

bool ForecastIsEnemy(void* a, void* b) {
    return g_vanilla_character_is_enemy && a && b && a != b && g_vanilla_character_is_enemy(a, b, 0);
}

void ForecastApplyItem(void* unit, void* reference, const ForecastItem& item, int sign) {
    const char* name = item.name;
    const int amount = ForecastScaled(item.amount);
    if (TextEquals(name, "damage")) {
        if (sign > 0) DispatchVanillaEffect(unit, "HealthGain", -amount, unit);
        return;
    }
    if (TextEquals(name, "push")) {
        if (sign > 0) ForecastPush(unit, reference, amount);
        return;
    }
    if (TextEquals(name, "revive")) {
        if (sign > 0) DispatchVanillaEffect(unit, "Revive", item.amount, unit);
        return;
    }
    char choice[160];
    int options = 1;
    for (const char* c = name; *c; ++c) options += *c == '/';
    int pick = options > 1 ? static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(options)) : 0;
    const char* p = name;
    while (pick > 0 && *p) {
        if (*p++ == '/') --pick;
    }
    int n = 0;
    while (*p && *p != '/' && n + 1 < static_cast<int>(sizeof(choice))) choice[n++] = *p++;
    choice[n] = 0;
    if (choice[0]) {
        DispatchVanillaEffect(unit, choice, sign * amount, unit);
        if (options > 1) LogForecast("random pick", choice, sign * amount);
    }
}

void ForecastApplyList(void* unit, void* reference, const ForecastList& list, int sign, bool roll) {
    for (int g = 0; g < list.count; ++g) {
        const ForecastGroup& group = list.groups[g];
        if (roll && group.chance < 100 && static_cast<int>(ForecastRandom() % 100) >= group.chance) {
            continue;
        }
        for (int i = 0; i < group.count; ++i) {
            ForecastApplyItem(unit, reference, group.items[i], sign);
        }
    }
}

ForecastCaster* ForecastCasterOf(void* unit, bool create) {
    void* battle = ReadBattleKey(unit);
    for (ForecastCaster& c : g_forecast_casters) {
        if (c.unit == unit && c.battle == battle) {
            return &c;
        }
    }
    if (!create) {
        return nullptr;
    }
    for (ForecastCaster& c : g_forecast_casters) {
        if (!c.unit || c.battle != battle) {
            c = {};
            c.unit = unit;
            c.battle = battle;
            c.round = -1;
            return &c;
        }
    }
    return nullptr;
}

bool ForecastFamilyOk(const ForecastWeather& w, const ForecastMods& m) {
    if (!m.water && !m.fire) return true;
    return (m.water && TextEquals(w.family, "water")) || (m.fire && TextEquals(w.family, "fire"));
}

void ForecastRoll(ForecastCaster& c, int size = -1) {
    const ForecastMods mods = ForecastModsOf(c.unit);
    int want = size >= 0 ? size : (mods.list > 0 ? mods.list : g_forecast.list) * mods.list_times;
    if (want > kForecastMaxList) want = kForecastMaxList;
    const int min_damaging = g_forecast.damaging < want ? g_forecast.damaging : want;
    const int n = g_forecast.weather_count;
    int order[kForecastMaxWeathers];
    for (int i = 0; i < n; ++i) order[i] = i;
    for (int i = n - 1; i > 0; --i) {
        const int j = static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(i + 1));
        const int t = order[i];
        order[i] = order[j];
        order[j] = t;
    }
    bool used[kForecastMaxWeathers] = {};
    c.count = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int k = 0; k < n && c.count < want; ++k) {
            const int i = order[k];
            if (used[i] || !ForecastFamilyOk(g_forecast.weathers[i], mods)) continue;
            if (pass == 0 && (!g_forecast.weathers[i].damaging || c.count >= min_damaging)) continue;
            used[i] = true;
            c.weathers[c.count++] = i;
        }
    }
    for (int i = c.count - 1; i > 0; --i) {
        const int j = static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(i + 1));
        const int t = c.weathers[i];
        c.weathers[i] = c.weathers[j];
        c.weathers[j] = t;
    }
    c.picked = 0;
    LogForecast("rolled the list", c.count > 0 ? g_forecast.weathers[c.weathers[0]].id : nullptr, c.count);
}

void* ForecastMakeParticle(void* reference, const BoardPosition& at, const char* name) {
    if (!name || !name[0] || !ForecastReady()) {
        return nullptr;
    }
    const char* holder = static_cast<const char*>(reference) + 0x18;
    if (!IsReadableAddress(holder, sizeof(void*)) || !*reinterpret_cast<const char* const*>(holder)) {
        return nullptr;
    }
    const char* entity = *reinterpret_cast<const char* const*>(holder);
    if (!IsReadableAddress(entity + 8, sizeof(void*))) {
        return nullptr;
    }
    char* scene = *reinterpret_cast<char* const*>(entity + 8);
    if (!scene || !IsReadableAddress(scene + kSceneUnloadingOffset, 1) || scene[kSceneUnloadingOffset]) {
        return nullptr;
    }
    void* fresh = g_scene_new_entity(scene);
    char* particle = fresh ? static_cast<char*>(g_particle_create(scene, fresh, name)) : nullptr;
    if (!particle || !IsReadableAddress(particle + kParticleTransformOffset, sizeof(void*))) {
        LogForecast("particle not made", name, 0);
        return nullptr;
    }
    char* transform = *reinterpret_cast<char**>(particle + kParticleTransformOffset);
    if (transform && IsReadableAddress(transform + kTransformPositionOffset, 3 * sizeof(double))) {
        double* p = reinterpret_cast<double*>(transform + kTransformPositionOffset);
        p[0] = at.x + 0.5;
        p[1] = 0.0;
        p[2] = at.y + 0.5;
    }
    g_particle_prewarm(particle, 5.0, 30);
    return particle;
}

constexpr std::uint32_t kForecastDestroyEntityRva = 0x94EBA0;
constexpr unsigned char kExpectedForecastDestroyEntityPrologue[] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x71, 0x18, 0x48, 0x85, 0xF6, 0x0F, 0x84, 0xFC,
};
using ForecastDestroyEntityFn = void(__fastcall*)(void* component);
ForecastDestroyEntityFn g_forecast_destroy_entity = nullptr;
int g_forecast_destroy_ready = 0;

void ForecastPlaceFx(void* fx, double x, double y) {
    char* particle = static_cast<char*>(fx);
    if (!particle || !IsReadableAddress(particle + kParticleTransformOffset, sizeof(void*))) {
        return;
    }
    char* transform = *reinterpret_cast<char**>(particle + kParticleTransformOffset);
    if (transform && IsReadableAddress(transform + 0x38, 0x60)) {
        double* now = reinterpret_cast<double*>(transform + kTransformPositionOffset);
        double* before = reinterpret_cast<double*>(transform + 0x38);
        now[0] = before[0] = x;
        now[2] = before[2] = y;
    }
}

void ForecastRingLook(ForecastPatch& p, void* reference) {
    const char* look = g_forecast.weathers[p.weather].look;
    for (int c = p.ring - 2; c + 1 >= 0; c -= 3) {
        const int x0 = c, y0 = c, x1 = p.width - 1 - c, y1 = p.height - 1 - c;
        if (x1 < x0 || y1 < y0) continue;
        auto put = [&](int x, int y) {
            if (p.fx_count >= kForecastMaxFx) return;
            if (void* fx = ForecastMakeParticle(reference, BoardPosition{x, y}, look)) p.fx[p.fx_count++] = fx;
        };
        for (int x = x0;; x += 3) {
            if (x > x1) x = x1;
            put(x, y0);
            if (y1 != y0) put(x, y1);
            if (x == x1) break;
        }
        for (int y = y0 + 3; y < y1; y += 3) {
            put(x0, y);
            if (x1 != x0) put(x1, y);
        }
    }
}

void ForecastPatchLook(ForecastPatch& p, void* reference) {
    p.fx_count = 0;
    if (p.ring > 0) {
        ForecastRingLook(p, reference);
        return;
    }
    const int r = p.radius < 1 ? 1 : p.radius;
    for (int iy = 0; iy < r; ++iy) {
        for (int ix = 0; ix < r && p.fx_count < kForecastMaxFx; ++ix) {
            const BoardPosition at{p.at.x - (r - 1) + 2 * ix, p.at.y - (r - 1) + 2 * iy};
            if (void* fx = ForecastMakeParticle(reference, at, g_forecast.weathers[p.weather].look)) {
                p.fx[p.fx_count++] = fx;
            }
        }
    }
}

void ForecastPatchMoveLook(ForecastPatch& p) {
    if (p.ring > 0) return;
    const int r = p.radius < 1 ? 1 : p.radius;
    for (int i = 0; i < p.fx_count; ++i) {
        const int ix = i % r;
        const int iy = i / r;
        ForecastPlaceFx(p.fx[i], p.at.x - (r - 1) + 2 * ix + 0.5, p.at.y - (r - 1) + 2 * iy + 0.5);
    }
}

void ForecastPatchDropLook(ForecastPatch& p) {
    if (g_forecast_destroy_ready == 0) {
        const bool ok = PrologueMatches(g_game_base, kForecastDestroyEntityRva, kExpectedForecastDestroyEntityPrologue,
                                        sizeof(kExpectedForecastDestroyEntityPrologue));
        if (ok) {
            g_forecast_destroy_entity = reinterpret_cast<ForecastDestroyEntityFn>(g_game_base + kForecastDestroyEntityRva);
        }
        g_forecast_destroy_ready = ok ? 1 : -1;
    }
    for (int i = 0; i < p.fx_count; ++i) {
        if (g_forecast_destroy_entity && p.fx[i] && IsReadableAddress(p.fx[i], 0x20)) {
            g_forecast_destroy_entity(p.fx[i]);
        } else {
            ForecastPlaceFx(p.fx[i], -1000.0, -1000.0);
        }
        p.fx[i] = nullptr;
    }
    p.fx_count = 0;
}

bool ForecastPatchHas(const ForecastPatch& p, const BoardPosition& at) {
    if (p.ring > 0) {
        if (at.x < 0 || at.y < 0 || at.x >= p.width || at.y >= p.height) return false;
        int depth = at.x;
        if (at.y < depth) depth = at.y;
        if (p.width - 1 - at.x < depth) depth = p.width - 1 - at.x;
        if (p.height - 1 - at.y < depth) depth = p.height - 1 - at.y;
        return depth < p.ring;
    }
    const int r = p.radius < 1 ? 1 : p.radius;
    const int dx = at.x - p.at.x;
    const int dy = at.y - p.at.y;
    if (p.cross) {
        return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= r;
    }
    return dx >= -r && dx <= r && dy >= -r && dy <= r;
}

void ForecastPatchBounds(const ForecastPatch& p, BoardPosition* lo, BoardPosition* hi) {
    if (p.ring > 0) {
        *lo = {0, 0};
        *hi = {p.width - 1, p.height - 1};
        return;
    }
    const int r = p.radius < 1 ? 1 : p.radius;
    *lo = {p.at.x - r, p.at.y - r};
    *hi = {p.at.x + r, p.at.y + r};
}

bool ForecastInsidePatch(const BoardPosition& unit, const BoardPosition& patch) {
    const int dx = unit.x - patch.x;
    const int dy = unit.y - patch.y;
    return dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1;
}

ForecastPatch* ForecastPatchBySerial(int serial) {
    for (ForecastPatch& p : g_forecast_patches) {
        if (serial && p.serial == serial) {
            return &p;
        }
    }
    return nullptr;
}

ForecastInside* ForecastFindInside(void* unit, int patch) {
    for (ForecastInside& e : g_forecast_inside) {
        if (e.unit == unit && e.patch == patch) {
            return &e;
        }
    }
    return nullptr;
}

void ForecastRealForget();

void ForecastNoteBattle(void* battle) {
    if (battle == g_forecast_battle) {
        return;
    }
    ForecastRealForget();
    for (ForecastPatch& p : g_forecast_patches) p = {};
    for (ForecastInside& e : g_forecast_inside) e = {};
    for (ForecastHeld& h : g_forecast_held) h = {};
    g_forecast_snail = {};
    g_forecast_battle = battle;
    g_forecast_round = -1;
}

void ForecastBattleEnd() {
    if (g_forecast_battle) {
        LogForecast("battle over, patches dropped");
    }
    ForecastNoteBattle(nullptr);
}

void ForecastUpdateInside(void* reference) {
    static void* units[kForecastMaxUnits];
    const int n = CollectBoardUnits(reference, units, kForecastMaxUnits);
    for (ForecastInside& e : g_forecast_inside) {
        if (!e.unit) continue;
        const ForecastPatch* patch = ForecastPatchBySerial(e.patch);
        BoardPosition at;
        const bool alive = ForecastUnitAlive(e.unit) && CharacterGenerationIs(e.unit, e.generation);
        if (alive && patch && ForecastUnitTile(e.unit, &at) && ForecastPatchHas(*patch, at)) {
            continue;
        }
        void* unit = e.unit;
        e = {};
        if (alive && patch) {
            g_forecast_scale_power = patch->power < 1 ? 1 : patch->power;
            g_forecast_scale_bonus = patch->bonus;
            ForecastApplyList(unit, reference, g_forecast.weathers[patch->weather].inside, -1, false);
            g_forecast_scale_power = 1;
            g_forecast_scale_bonus = 0;
        }
    }
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        BoardPosition at;
        if (!ForecastUnitAlive(unit) || IsForecasterUnit(unit) || !ForecastUnitTile(unit, &at)) {
            continue;
        }
        for (const ForecastPatch& p : g_forecast_patches) {
            if (!p.serial || !ForecastPatchHas(p, at) || ForecastFindInside(unit, p.serial)) {
                continue;
            }
            const ForecastList& inside = g_forecast.weathers[p.weather].inside;
            if (inside.count == 0) {
                continue;
            }
            ForecastInside* slot = nullptr;
            for (ForecastInside& e : g_forecast_inside) {
                if (!e.unit) {
                    slot = &e;
                    break;
                }
            }
            if (!slot) break;
            slot->unit = unit;
            slot->patch = p.serial;
            ReadCharacterGeneration(unit, &slot->generation);
            g_forecast_scale_power = p.power < 1 ? 1 : p.power;
            g_forecast_scale_bonus = p.bonus;
            ForecastApplyList(unit, reference, inside, 1, false);
            g_forecast_scale_power = 1;
            g_forecast_scale_bonus = 0;
        }
    }
}

void ForecastRoundEffects(void* reference, bool end) {
    static void* units[kForecastMaxUnits];
    const int n = CollectBoardUnits(reference, units, kForecastMaxUnits);
    for (const ForecastPatch& p : g_forecast_patches) {
        if (!p.serial) continue;
        const ForecastWeather& w = g_forecast.weathers[p.weather];
        const ForecastList& list = end ? w.end : w.start;
        const ForecastList* enemy_list = nullptr;
        if (end && p.owner) {
            for (int r = 0; r < g_forecast_passive_count && !enemy_list; ++r) {
                const ForecastPassiveRule& rule = g_forecast_passives[r];
                const int t = ForecastPassiveTier(p.owner, rule);
                if (t && rule.enemy_inside[t - 1].count && TextEquals(rule.enemy_family, w.family)) {
                    enemy_list = &rule.enemy_inside[t - 1];
                }
            }
        }
        if (list.count == 0 && !enemy_list) continue;
        g_forecast_scale_power = p.power < 1 ? 1 : p.power;
        g_forecast_scale_bonus = p.bonus;
        int hit = 0;
        for (int i = 0; i < n; ++i) {
            void* unit = units[i];
            BoardPosition at;
            if (IsForecasterUnit(unit) || (!w.corpses && !ForecastUnitAlive(unit)) || !ForecastUnitTile(unit, &at) ||
                !ForecastPatchHas(p, at)) {
                continue;
            }
            if (enemy_list && ForecastUnitAlive(unit) && ForecastIsEnemy(p.owner, unit)) {
                ForecastApplyList(unit, reference, *enemy_list, 1, true);
            }
            int stacks = 0;
            if (list.count == 0 || (w.skip_if[0] && ReadLiveStatusStacksByName(unit, w.skip_if, &stacks) && stacks > 0)) {
                continue;
            }
            ForecastApplyList(unit, reference, list, 1, true);
            ++hit;
        }
        g_forecast_scale_power = 1;
        g_forecast_scale_bonus = 0;
        LogForecast(end ? "round end" : "round start", w.id, hit);
    }
}

void ForecastRealOnPlace(void* caster, const char* weather);

void ForecastPatchLeaveAll(const ForecastPatch& p, void* reference) {
    for (ForecastInside& e : g_forecast_inside) {
        if (!e.unit || e.patch != p.serial) continue;
        void* unit = e.unit;
        const bool alive = ForecastUnitAlive(unit) && CharacterGenerationIs(unit, e.generation);
        e = {};
        if (alive) {
            g_forecast_scale_power = p.power < 1 ? 1 : p.power;
            g_forecast_scale_bonus = p.bonus;
            ForecastApplyList(unit, reference, g_forecast.weathers[p.weather].inside, -1, false);
            g_forecast_scale_power = 1;
            g_forecast_scale_bonus = 0;
        }
    }
}

void ForecastPatchSetWeather(ForecastPatch& p, int weather, void* reference) {
    ForecastPatchLeaveAll(p, reference);
    ForecastPatchDropLook(p);
    p.weather = weather;
    ForecastPatchLook(p, reference);
    ForecastRealOnPlace(reference, g_forecast.weathers[weather].real);
}

void ForecastClampToBoard(BoardPosition* at, void* reference) {
    int width = 10, height = 10;
    ForecastBoardSize(reference, &width, &height);
    if (at->x < 0) at->x = 0;
    if (at->y < 0) at->y = 0;
    if (at->x >= width) at->x = width - 1;
    if (at->y >= height) at->y = height - 1;
}

bool ForecastNearestEnemy(void* owner, const BoardPosition& from, void* reference, BoardPosition* out) {
    static void* units[kForecastMaxUnits];
    const int n = CollectBoardUnits(reference, units, kForecastMaxUnits);
    int best = 1 << 30;
    for (int i = 0; i < n; ++i) {
        BoardPosition at{};
        if (!ForecastUnitAlive(units[i]) || !ForecastIsEnemy(owner, units[i]) || !ForecastUnitTile(units[i], &at)) {
            continue;
        }
        const int d = (at.x > from.x ? at.x - from.x : from.x - at.x) + (at.y > from.y ? at.y - from.y : from.y - at.y);
        if (d < best) {
            best = d;
            *out = at;
        }
    }
    return best < (1 << 30);
}

void ForecastPatchesShift(void* reference) {
    for (ForecastPatch& p : g_forecast_patches) {
        if (!p.serial) continue;
        if (p.crazy && g_forecast.weather_count > 1) {
            int w = p.weather;
            for (int tries = 0; tries < 8 && w == p.weather; ++tries) {
                w = static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(g_forecast.weather_count));
            }
            ForecastPatchSetWeather(p, w, reference);
            LogForecast("crazy patch changed", g_forecast.weathers[w].id, p.serial);
        }
        if (p.ring > 0) {
            const int full = ((p.width < p.height ? p.width : p.height) + 1) / 2;
            if (p.ring < full) {
                ++p.ring;
                ForecastPatchDropLook(p);
                ForecastPatchLook(p, reference);
                LogForecast("ring closed in", g_forecast.weathers[p.weather].id, p.ring);
            }
            continue;
        }
        BoardPosition to = p.at;
        BoardPosition target{};
        if (p.toward > 0 && ForecastNearestEnemy(p.owner, p.at, reference, &target)) {
            for (int k = 0; k < p.toward; ++k) {
                if (to.x == target.x && to.y == target.y) break;
                const int dx = target.x - to.x;
                const int dy = target.y - to.y;
                if ((dx > 0 ? dx : -dx) >= (dy > 0 ? dy : -dy)) {
                    to.x += dx > 0 ? 1 : -1;
                } else {
                    to.y += dy > 0 ? 1 : -1;
                }
            }
        } else if (p.drift > 0) {
            static const int kDirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
            const int* d = kDirs[ForecastRandom() % 8];
            const int tiles = 1 + static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(p.drift));
            to.x += d[0] * tiles;
            to.y += d[1] * tiles;
        }
        ForecastClampToBoard(&to, reference);
        if (to.x != p.at.x || to.y != p.at.y) {
            p.at = to;
            ForecastPatchMoveLook(p);
            LogForecast("patch moved", g_forecast.weathers[p.weather].id, to.x * 100 + to.y);
        }
    }
}

void ForecastRoundTick(void* reference) {
    const int round = BattleRound(reference);
    if (round < 0) {
        return;
    }
    if (g_forecast_round < 0) {
        g_forecast_round = round;
        return;
    }
    if (round == g_forecast_round) {
        return;
    }
    g_forecast_round = round;
    LogForecast("new round", nullptr, round);
    ForecastRoundEffects(reference, true);
    ForecastPatchesShift(reference);
    ForecastUpdateInside(reference);
    ForecastRoundEffects(reference, false);
}

void ForecastPlace(void* caster, int weather, const BoardPosition& at) {
    const ForecastMods mods = ForecastModsOf(caster);
    if (mods.crazy && g_forecast.weather_count > 0) {
        weather = static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(g_forecast.weather_count));
    }
    for (ForecastPatch& p : g_forecast_patches) {
        if (p.serial) continue;
        p = {};
        p.serial = g_forecast_next_serial++;
        p.weather = weather;
        p.at = at;
        p.radius = 1 + mods.grow;
        if (p.radius > kForecastMaxRadius) p.radius = kForecastMaxRadius;
        p.power = mods.power < 1 ? 1 : mods.power;
        p.bonus = mods.boost;
        p.drift = mods.drift;
        p.toward = mods.toward;
        p.crazy = mods.crazy;
        p.cross = mods.cross;
        p.owner = caster;
        if (mods.ring > 0) {
            int width = 10, height = 10;
            ForecastBoardSize(caster, &width, &height);
            p.ring = mods.ring;
            p.width = width;
            p.height = height;
            p.at = {width / 2, height / 2};
            p.drift = 0;
            p.toward = 0;
            p.cross = false;
        }
        ForecastPatchLook(p, caster);
        LogForecast("patch placed", g_forecast.weathers[weather].id, at.x * 100 + at.y);
        ForecastRealOnPlace(caster, g_forecast.weathers[weather].real);
        ForecastUpdateInside(caster);
        return;
    }
    LogForecast("too many patches", g_forecast.weathers[weather].id, kForecastMaxPatches);
}

void RunForecastPlace(std::uintptr_t) {
    ForecastPendingPlace job = g_forecast_pending_place;
    g_forecast_pending_place = {};
    if (!job.caster || ReadBattleKey(job.caster) != job.battle) {
        return;
    }
    ForecastNoteBattle(job.battle);
    ForecastPlace(job.caster, job.weather, job.at);
}

void RunForecastInside(std::uintptr_t payload) {
    void* unit = reinterpret_cast<void*>(payload);
    if (g_forecast.on && unit && ReadBattleKey(unit) == g_forecast_battle) {
        ForecastUpdateInside(unit);
    }
}

bool ForecastRealOn(const char* weather, void* battle);

bool ForecastUnitHasStatus(void* unit, const char* status) {
    int stacks = 0;
    return ReadLiveStatusStacksByName(unit, status, &stacks) && stacks > 0;
}

bool ForecastUnitInHotWeather(void* unit) {
    BoardPosition at{};
    if (ForecastUnitTile(unit, &at)) {
        for (const ForecastPatch& p : g_forecast_patches) {
            if (p.serial && TextEquals(g_forecast.weathers[p.weather].family, "fire") && ForecastPatchHas(p, at)) {
                return true;
            }
        }
    }
    void* battle = ReadBattleKey(unit);
    for (int i = 0; i < g_forecast.weather_count; ++i) {
        const ForecastWeather& w = g_forecast.weathers[i];
        const char* id = w.real[0] ? w.real : w.id;
        if (TextEquals(w.family, "fire") && !ForecastRealOn(id, battle) && WeatherIsOn(unit, id)) {
            return true;
        }
    }
    return false;
}

void ForecastAllyBuffs(void* unit) {
    if (g_forecast_passive_count == 0 || !ForecastUnitAlive(unit)) {
        return;
    }
    void* battle = ReadBattleKey(unit);
    for (const ForecastCaster& c : g_forecast_casters) {
        if (!c.unit || c.battle != battle || !ForecastUnitAlive(c.unit) || ForecastIsEnemy(c.unit, unit)) {
            continue;
        }
        for (int r = 0; r < g_forecast_passive_count; ++r) {
            const ForecastPassiveRule& rule = g_forecast_passives[r];
            const int t = ForecastPassiveTier(c.unit, rule);
            if (!t) continue;
            const int k = t - 1;
            if (rule.ally_wet[k].count && ForecastUnitHasStatus(unit, "Wet")) {
                ForecastApplyList(unit, c.unit, rule.ally_wet[k], 1, true);
            }
            const ForecastList* lists[3] = {&rule.while_wet[k], &rule.while_burned[k], &rule.while_hot[k]};
            for (int kind = 0; kind < 3; ++kind) {
                const bool on = kind == 0 ? ForecastUnitHasStatus(unit, "Wet")
                              : kind == 1 ? ForecastUnitHasStatus(unit, "Burn")
                                          : ForecastUnitInHotWeather(unit);
                ForecastHeld* slot = nullptr;
                ForecastHeld* free_slot = nullptr;
                for (ForecastHeld& h : g_forecast_held) {
                    if (h.unit == unit && h.rule == r && h.kind == kind) slot = &h;
                    if (!h.unit && !free_slot) free_slot = &h;
                }
                if (slot && !CharacterGenerationIs(unit, slot->generation)) {
                    *slot = {};
                    slot = nullptr;
                }
                if (on && !slot && lists[kind]->count && free_slot) {
                    free_slot->unit = unit;
                    free_slot->rule = r;
                    free_slot->kind = kind;
                    free_slot->tier = t;
                    ReadCharacterGeneration(unit, &free_slot->generation);
                    ForecastApplyList(unit, c.unit, *lists[kind], 1, false);
                } else if (!on && slot) {
                    const ForecastPassiveRule& was = g_forecast_passives[slot->rule];
                    const int wk = slot->tier - 1;
                    const ForecastList& list =
                        kind == 0 ? was.while_wet[wk] : kind == 1 ? was.while_burned[wk] : was.while_hot[wk];
                    *slot = {};
                    ForecastApplyList(unit, c.unit, list, -1, false);
                }
            }
        }
    }
}

void RunForecastClear(std::uintptr_t) {
    void* caster = g_forecast_pending_clear;
    g_forecast_pending_clear = nullptr;
    if (!caster || ReadBattleKey(caster) != g_forecast_battle) {
        return;
    }
    int gone = 0;
    for (ForecastPatch& p : g_forecast_patches) {
        if (!p.serial) continue;
        ForecastPatchLeaveAll(p, caster);
        ForecastPatchDropLook(p);
        p = {};
        ++gone;
    }
    ForecastRealForget();
    LogForecast("clear sky: patches gone", nullptr, gone);
}

void ForecastPickSnailHalf(void* caster) {
    static void* units[kForecastMaxUnits];
    const int n = CollectBoardUnits(caster, units, kForecastMaxUnits);
    void* enemies[64];
    int m = 0;
    for (int i = 0; i < n && m < 64; ++i) {
        if (ForecastUnitAlive(units[i]) && ForecastIsEnemy(caster, units[i])) enemies[m++] = units[i];
    }
    for (int i = m - 1; i > 0; --i) {
        const int j = static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(i + 1));
        void* t = enemies[i];
        enemies[i] = enemies[j];
        enemies[j] = t;
    }
    g_forecast_snail = {};
    g_forecast_snail.caster = caster;
    g_forecast_snail.count = (m + 1) / 2;
    for (int i = 0; i < g_forecast_snail.count; ++i) g_forecast_snail.chosen[i] = enemies[i];
    LogForecast("snail half picked", nullptr, g_forecast_snail.count * 100 + m);
}

bool ForecastBlocksEffect(const char* effect, void* target, void* source) {
    if (!g_forecast_snail.caster || source != g_forecast_snail.caster ||
        (!TextEquals(effect, "TransformNow") && !TextEquals(effect, "ChangeFaction"))) {
        return false;
    }
    for (int i = 0; i < g_forecast_snail.count; ++i) {
        if (g_forecast_snail.chosen[i] == target) return false;
    }
    return true;
}

int ForecastPreviewTiles(void* caster, std::uint64_t selected, std::uint64_t* tiles, int max) {
    LoadForecastRule();
    if (!g_forecast.on || !caster || !IsForecasterUnit(caster)) {
        return -1;
    }
    const ForecastMods mods = ForecastModsOf(caster);
    if (mods.ring <= 0) {
        BoardPosition aimed;
        if (!mods.cross || !ReadBoardPosition(selected, &aimed)) {
            return -1;
        }
        ForecastPatch shape = {};
        shape.at = aimed;
        shape.radius = 1 + mods.grow > kForecastMaxRadius ? kForecastMaxRadius : 1 + mods.grow;
        shape.cross = true;
        int width = 10, height = 10;
        ForecastBoardSize(caster, &width, &height);
        int count = 0;
        for (int y = aimed.y - shape.radius; y <= aimed.y + shape.radius; ++y) {
            for (int x = aimed.x - shape.radius; x <= aimed.x + shape.radius && count < max; ++x) {
                const BoardPosition at{x, y};
                if (x >= 0 && y >= 0 && x < width && y < height && ForecastPatchHas(shape, at)) {
                    tiles[count++] = PackBoardPosition(at);
                }
            }
        }
        return count;
    }
    ForecastPatch p = {};
    p.ring = mods.ring;
    p.width = 10;
    p.height = 10;
    ForecastBoardSize(caster, &p.width, &p.height);
    int n = 0;
    for (int y = 0; y < p.height; ++y) {
        for (int x = 0; x < p.width && n < max; ++x) {
            const BoardPosition at{x, y};
            if (ForecastPatchHas(p, at)) tiles[n++] = PackBoardPosition(at);
        }
    }
    return n;
}

bool ForecastTileAllowed(void* ability, std::uint64_t target) {
    if (!AbilityKeywords(ability)->forecast_tile_only) {
        return true;
    }
    BoardPosition at;
    void* caster = AbilityCaster(ability);
    if (!g_forecast.on || !caster || !g_forecast_battle || ReadBattleKey(caster) != g_forecast_battle ||
        !ReadBoardPosition(target, &at)) {
        return false;
    }
    for (const ForecastPatch& p : g_forecast_patches) {
        if (p.serial && ForecastPatchHas(p, at)) {
            return true;
        }
    }
    return false;
}

bool ForecastBasicOnceBlocked(void* ability, void* caster) {
    if (!g_forecast.on || !caster || !ability) {
        return false;
    }
    void* battle = ReadBattleKey(caster);
    for (const ForecastCaster& c : g_forecast_casters) {
        if (c.unit == caster && c.battle == battle) {
            return c.basic_uses > 0 && c.basic_uses >= 1 + ForecastModsOf(caster).basic_extra &&
                   DukeAbilityIsBasicAttack(caster, ability);
        }
    }
    return false;
}

void InstallForecastTactical();

void ForecastBeginTurn(void* unit) {
    LoadForecastRule();
    if (!g_forecast.on || !unit || g_forecast.weather_count == 0) {
        return;
    }
    void* battle = ReadBattleKey(unit);
    if (battle) {
        ForecastNoteBattle(battle);
    }
    if (IsForecasterUnit(unit)) {
        g_forecast_active = battle;
        InstallForecastTactical();
    }
    if (!g_forecast_active || battle != g_forecast_active) {
        return;
    }
    ForecastRoundTick(unit);
    ForecastUpdateInside(unit);
    ForecastAllyBuffs(unit);
    if (!IsForecasterUnit(unit)) {
        return;
    }
    ForecastCaster* c = ForecastCasterOf(unit, true);
    if (!c) {
        return;
    }
    if (!c->rolled) {
        c->rolled = true;
        c->round = BattleRound(unit);
        ForecastRoll(*c);
    }
    c->placed = false;
    c->placements = 0;
}

void ForecastEndTurn(void* unit) {
    if (unit && g_forecast_snail.caster == unit) {
        g_forecast_snail = {};
    }
    if (g_forecast.on && unit && g_forecast_active && ReadBattleKey(unit) == g_forecast_active &&
        ReadBattleKey(unit) == g_forecast_battle) {
        ForecastUpdateInside(unit);
    }
}

void ForecastEndMove(void* unit) {
    if (!g_forecast.on || !unit || !g_forecast_battle || !g_forecast_active ||
        ReadBattleKey(unit) != g_forecast_active) {
        return;
    }
    if (!QueueGameCallback(unit, &RunForecastInside, reinterpret_cast<std::uintptr_t>(unit))) {
        RunForecastInside(reinterpret_cast<std::uintptr_t>(unit));
    }
}

void ForecastOnTrigger(void* ability, void* caster, void* turn_action) {
    LoadForecastRule();
    if (!g_forecast.on || !ability || !caster) {
        return;
    }
    if (g_forecast_snail.caster == caster) {
        g_forecast_snail = {};
    }
    if (IsForecasterUnit(caster) && DukeAbilityIsBasicAttack(caster, ability) && ForecastModsOf(caster).basic_once) {
        if (ForecastCaster* used = ForecastCasterOf(caster, true)) {
            ++used->basic_uses;
            LogForecast("basic attack used for the battle", nullptr, used->basic_uses);
        }
    }
    if (AbilityGonBool(ability, "forecast_reroll")) {
        ForecastCaster* c = ForecastCasterOf(caster, false);
        if (c && c->count > 0) {
            ForecastRoll(*c, c->count);
        }
    }
    if (AbilityGonBool(ability, "forecast_clear")) {
        g_forecast_pending_clear = caster;
        if (!QueueGameCallback(caster, &RunForecastClear, 0)) {
            RunForecastClear(0);
        }
    }
    if (AbilityGonBool(ability, "forecast_snail_half")) {
        ForecastPickSnailHalf(caster);
    }
    if (!AbilityGonBool(ability, "forecast_place")) {
        return;
    }
    ForecastCaster* c = ForecastCasterOf(caster, false);
    BoardPosition at{};
    if (!c || c->picked < 0 || c->picked >= c->count || !turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10, sizeof(std::uint64_t)) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(static_cast<const char*>(turn_action) + 0x10), &at)) {
        LogForecast("placing attack with no picked weather or tile", nullptr, 0);
        return;
    }
    ++c->placements;
    c->placed = c->placements >= ForecastModsOf(caster).places;
    g_forecast_active = ReadBattleKey(caster);
    g_forecast_pending_place = {caster, g_forecast_active, c->weathers[c->picked], at};
    for (int i = c->picked; i + 1 < c->count; ++i) {
        c->weathers[i] = c->weathers[i + 1];
    }
    --c->count;
    if (c->picked >= c->count) {
        c->picked = 0;
    }
    if (!QueueGameCallback(caster, &RunForecastPlace, 0)) {
        RunForecastPlace(0);
    }
}

ForecastCaster* ForecastListCaster() {
    if (!g_forecast.on || !g_panel_turn_unit || !CombatScreenUp() || !IsForecasterUnit(g_panel_turn_unit)) {
        return nullptr;
    }
    ForecastCaster* c = ForecastCasterOf(g_panel_turn_unit, false);
    return c && c->count > 0 ? c : nullptr;
}

bool ForecastListVisible() {
    return ForecastListCaster() != nullptr;
}

constexpr float kForecastIconBox = 144.0f;
constexpr float kForecastIconScale = 0.3f;

struct ForecastBaroLayout {
    bool read;
    bool ok;
    float height;
    float pivot_x, pivot_y, needle_x, needle_y;
    float icon_x, icon_y, icon_r;
    float left_x, left_y, left_r, right_x, right_y, right_r;
    float mood[5];
};
ForecastBaroLayout g_forecast_baro = {};
float g_forecast_needle = 0.0f;
ULONGLONG g_forecast_needle_tick = 0;

void ReadForecastBaroLayout() {
    if (g_forecast_baro.read) {
        return;
    }
    g_forecast_baro.read = true;
    ForecastBaroLayout& l = g_forecast_baro;
    l.height = 0.13f;
    l.mood[0] = -64.0f;
    l.mood[1] = -32.0f;
    l.mood[2] = 0.0f;
    l.mood[3] = 32.0f;
    l.mood[4] = 64.0f;
    char relative[96];
    char path[MAX_PATH];
    wsprintfA(relative, "ui/%s/barometer_layout.txt", g_forecast.cls);
    char* text = BuildConfigPath(path, sizeof(path), relative) ? ReadCardFile(path) : nullptr;
    if (!text) {
        return;
    }
    struct {
        const char* key;
        float* f;
    } keys[] = {
        {"height", &l.height},   {"pivot_x", &l.pivot_x}, {"pivot_y", &l.pivot_y}, {"needle_x", &l.needle_x},
        {"needle_y", &l.needle_y}, {"icon_x", &l.icon_x}, {"icon_y", &l.icon_y},   {"icon_r", &l.icon_r},
        {"left_x", &l.left_x},   {"left_y", &l.left_y},   {"left_r", &l.left_r},   {"right_x", &l.right_x},
        {"right_y", &l.right_y}, {"right_r", &l.right_r}, {"stormy", &l.mood[0]},  {"rain", &l.mood[1]},
        {"change", &l.mood[2]},  {"fair", &l.mood[3]},    {"dry", &l.mood[4]},
    };
    for (const char* line = text; *line;) {
        for (auto& k : keys) {
            const int n = lstrlenA(k.key);
            if (MemoryEquals(line, k.key, n) && line[n] == ' ') {
                char* end = nullptr;
                const double value = std::strtod(line + n + 1, &end);
                if (end && end != line + n + 1) *k.f = static_cast<float>(value);
            }
        }
        while (*line && *line != '\n') ++line;
        if (*line) ++line;
    }
    HeapFree(GetProcessHeap(), 0, text);
    l.ok = l.height > 0.0f && l.icon_r > 0.0f;
}

int ForecastWeatherMood(const ForecastWeather& w) {
    if (w.damaging) return 0;
    if (TextEquals(w.family, "water")) return 1;
    if (TextEquals(w.family, "fire")) return 4;
    if (TextEquals(w.element, "Holy") || TextEquals(w.element, "Music")) return 3;
    return 2;
}

bool DrawForecastBarometer(const GameView& v, ForecastCaster* c, float ui) {
    ReadForecastBaroLayout();
    const ForecastBaroLayout& l = g_forecast_baro;
    char file[160];
    wsprintfA(file, "ui/%s/barometer.png", g_forecast.cls);
    const OverlayImage* body = l.ok ? FindOverlayImage(file) : nullptr;
    wsprintfA(file, "ui/%s/barometer_needle.png", g_forecast.cls);
    const OverlayImage* needle = body ? FindOverlayImage(file) : nullptr;
    if (!body || !needle || body->height <= 0) {
        return false;
    }
    wsprintfA(file, "ui/%s/barometer_glass.png", g_forecast.cls);
    const OverlayImage* glass = FindOverlayImage(file);
    const float h = std::floor(v.h * l.height * ui + 0.5f);
    const float k = h / static_cast<float>(body->height);
    const float w = body->width * k;
    const float x = std::floor(HudReadoutX(v) + 0.5f);
    const float y = std::floor(v.y + v.h * 0.02f + 0.5f);
    const float shade = c->placed ? 0.6f : 1.0f;
    const OverlayColor tint = {shade, shade, shade, 1.0f};
    OverlayImageRect(body, x, y, w, h, tint);

    const ForecastWeather& weather = g_forecast.weathers[c->weathers[c->picked]];
    const bool crazy = ForecastModsOf(c->unit).crazy;
    wsprintfA(file, "ui/%s/%s.png", g_forecast.cls, crazy ? "weather_CrazyWeather" : weather.icon);
    const float icx = x + l.icon_x * k;
    const float icy = y + l.icon_y * k;
    const float icon = std::floor(l.icon_r * k * 2.0f * 1.15f + 0.5f);
    if (const OverlayImage* pic = FindOverlayImage(file)) {
        OverlayImageRect(pic, icx - icon * 0.5f, icy - icon * 0.5f, icon, icon, tint);
    }

    const ULONGLONG now = GetTickCount64();
    float dt = g_forecast_needle_tick ? static_cast<float>(now - g_forecast_needle_tick) / 1000.0f : 1.0f;
    if (dt > 0.25f) dt = 0.25f;
    g_forecast_needle_tick = now;
    const float target = crazy ? l.mood[4] * std::sin(static_cast<float>(now % 100000) * 0.0035f)
                               : l.mood[ForecastWeatherMood(weather)];
    const float ease = dt * 7.0f > 1.0f ? 1.0f : dt * 7.0f;
    g_forecast_needle += (target - g_forecast_needle) * ease;
    const float tremble = 0.5f * std::sin(static_cast<float>(now % 100000) * 0.011f);
    const float px = x + l.pivot_x * k;
    const float py = y + l.pivot_y * k;
    BeginOverlaySway(px, py, (g_forecast_needle + tremble) * 3.14159265f / 180.0f);
    OverlayImageRect(needle, px - l.needle_x * k, py - l.needle_y * k, needle->width * k, needle->height * k, tint);
    EndOverlaySway();
    if (glass) {
        OverlayImageRect(glass, x, y, w, h, {1.0f, 1.0f, 1.0f, c->placed ? 0.5f : 1.0f});
    }

    const float lx = x + l.left_x * k, ly = y + l.left_y * k, lr = l.left_r * k;
    const float rx = x + l.right_x * k, ry = y + l.right_y * k, rr = l.right_r * k;
    if (!c->placed && c->count > 1 && (g_forecast_hover == 1 || g_forecast_hover == 2)) {
        const bool left = g_forecast_hover == 1;
        SmoothDisc(left ? lx : rx, left ? ly : ry, (left ? lr : rr) * 1.05f, {1.0f, 0.95f, 0.75f, 0.32f},
                   {1.0f, 0.95f, 0.75f, 0.0f}, (left ? lr : rr) * 0.8f);
    }
    g_forecast_rows[0] = {icx - icon * 0.5f, icy - icon * 0.5f, icon, icon};
    g_forecast_rows[1] = {lx - lr, ly - lr, lr * 2.0f, lr * 2.0f};
    g_forecast_rows[2] = {rx - rr, ry - rr, rr * 2.0f, rr * 2.0f};
    g_forecast_row_count = 3;
    return true;
}

void DrawForecastList(int width, int height) {
    ForecastCaster* c = ForecastListCaster();
    g_forecast_row_count = 0;
    if (!c || c->picked < 0 || c->picked >= c->count) {
        return;
    }
    const GameView v = GameViewBox(width, height);
    if (!BeginShaderLayer(width, height)) {
        return;
    }
    ClipToGameView(v, height);
    const float ui = g_setting_ui_scale / 100.0f;
    if (DrawForecastBarometer(v, c, ui)) {
        EndShaderLayer();
        return;
    }
    float s = std::floor(v.h / 360.0f * ui + 0.5f);
    if (s < 1.0f) s = 1.0f;
    const float cell = std::floor(kForecastIconBox * kForecastIconScale * v.h / 720.0f * ui + 0.5f);
    const float x = HudReadoutX(v);
    const float y = v.y + v.h * 0.02f;
    const float alpha = c->placed ? 0.45f : 1.0f;
    const ForecastWeather& w = g_forecast.weathers[c->weathers[c->picked]];
    const bool crazy = ForecastModsOf(c->unit).crazy;
    const float arrow = std::floor(cell * 0.28f + 0.5f);
    const float gap = std::floor(cell * 0.08f + 0.5f);
    const float ix = x + arrow + gap;
    char file[160];
    wsprintfA(file, "ui/%s/%s.png", g_forecast.cls, crazy ? "weather_CrazyWeather" : w.icon);
    if (const OverlayImage* icon = FindOverlayImage(file)) {
        OverlayImageRect(icon, ix, y, cell, cell, {1.0f, 1.0f, 1.0f, alpha});
    } else {
        char label[4] = {w.id[0], w.id[1], w.id[2], 0};
        CardLabel(ix + cell * 0.5f, y + cell * 0.4f, s, label, {1.0f, 1.0f, 1.0f, alpha}, true);
    }
    const float cy = y + cell * 0.5f;
    const float lx = x;
    const float rx = ix + cell + gap;
    const OverlayColor ink = {0.05f, 0.04f, 0.06f, 0.8f * alpha};
    const OverlayColor fill = {0.95f, 0.93f, 0.88f, alpha};
    const float o = s;
    OverlayTriangle(lx - o, cy, ink, lx + arrow + o, cy - arrow * 0.6f - o, ink, lx + arrow + o, cy + arrow * 0.6f + o, ink);
    OverlayTriangle(lx, cy, fill, lx + arrow, cy - arrow * 0.6f, fill, lx + arrow, cy + arrow * 0.6f, fill);
    OverlayTriangle(rx + arrow + o, cy, ink, rx - o, cy - arrow * 0.6f - o, ink, rx - o, cy + arrow * 0.6f + o, ink);
    OverlayTriangle(rx + arrow, cy, fill, rx, cy - arrow * 0.6f, fill, rx, cy + arrow * 0.6f, fill);
    g_forecast_rows[0] = {ix, y, cell, cell};
    g_forecast_rows[1] = {lx - o, y, arrow + gap, cell};
    g_forecast_rows[2] = {rx - gap, y, arrow + gap + o, cell};
    g_forecast_row_count = 3;
    EndShaderLayer();
}

LRESULT CALLBACK ForecastWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_MOUSEWHEEL && g_forecast_row_count > 0) {
        ForecastCaster* c = ForecastListCaster();
        const int delta = static_cast<short>(HIWORD(w));
        if (c && !c->placed && c->count > 1 && delta != 0) {
            const int base = g_forecast_pending_pick >= 0 ? g_forecast_pending_pick : c->picked;
            g_forecast_pending_pick = (base + (delta > 0 ? -1 : 1) + c->count) % c->count;
            g_forecast_hover = -1;
            return 0;
        }
    }
    if ((message == WM_MOUSEMOVE || message == WM_LBUTTONDOWN || message == WM_LBUTTONUP ||
         message == WM_LBUTTONDBLCLK) &&
        g_forecast_row_count > 0 && ForecastListVisible()) {
        const float wx = static_cast<short>(LOWORD(l));
        const float wy = static_cast<short>(HIWORD(l));
        int hit = -1;
        for (int i = 0; i < g_forecast_row_count; ++i) {
            if (g_forecast_rows[i].Contains(wx, wy)) {
                hit = i;
                break;
            }
        }
        if (message == WM_MOUSEMOVE) {
            g_forecast_hover = hit;
        } else if (hit >= 0) {
            ForecastCaster* c = ForecastListCaster();
            if (message == WM_LBUTTONUP && c && !c->placed && c->count > 1) {
                const int base = g_forecast_pending_pick >= 0 ? g_forecast_pending_pick : c->picked;
                const int step = hit == 1 ? -1 : 1;
                g_forecast_pending_pick = (base + step + c->count) % c->count;
            }
            return 0;
        }
    }
    return CallWindowProcW(g_forecast_previous_proc, window, message, w, l);
}

void PollForecast(HDC dc) {
    LoadForecastRule();
    if (!g_forecast.on) {
        return;
    }
    HWND window = WindowFromDC(dc);
    if (window && !g_forecast_window) {
        g_forecast_previous_proc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ForecastWndProc)));
        if (g_forecast_previous_proc) {
            g_forecast_window = window;
        }
    }
    const int pick = g_forecast_pending_pick;
    g_forecast_pending_pick = -1;
    ForecastCaster* c = pick >= 0 ? ForecastListCaster() : nullptr;
    if (c && !c->placed && pick < c->count) {
        c->picked = pick;
    }
}

constexpr std::uint32_t kBattleInputRva = 0x81AEE0;
constexpr int kTacticalViewOffset = 0x78;
constexpr std::uint32_t kTooltipManagerRva = 0x13DE660;
constexpr std::uint32_t kTooltipInitRva = 0x5B960;
constexpr std::uint32_t kTooltipCopyRva = 0x5BB60;
constexpr std::uint32_t kTooltipFreeRva = 0x5BAA0;
constexpr std::uint32_t kTooltipSlotRva = 0x60A40;
constexpr std::uint32_t kWideAssignRva = 0x63720;
constexpr std::uint32_t kWideFreeRva = 0x52290;
constexpr std::uint32_t kStringAssignTextRva = 0x521E0;
constexpr std::uint32_t kTooltipShowRva = 0x8CD060;
constexpr int kTooltipDataSize = 0x110;

struct ForecastPrologue {
    std::uint32_t rva;
    unsigned char bytes[16];
};
constexpr ForecastPrologue kForecastTooltipPrologues[] = {
    {kBattleInputRva, {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56}},
    {kTooltipInitRva, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x57}},
    {kTooltipCopyRva, {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x56, 0x57, 0x48, 0x83, 0xEC}},
    {kTooltipFreeRva, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x59, 0x60, 0x48, 0x8B}},
    {kTooltipSlotRva, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57}},
    {kWideAssignRva, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9}},
    {kWideFreeRva, {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x51, 0x18, 0x48, 0x8B, 0xD9, 0x48, 0x83, 0xFA}},
    {kStringAssignTextRva, {0x49, 0xC7, 0xC0, 0xFF, 0xFF, 0xFF, 0xFF, 0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {kTooltipShowRva, {0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55}},
};

using BattleInputFn = void(__fastcall*)(void* self);
using TooltipDataFn = void*(__fastcall*)(void* data);
using TooltipCopyFn = void*(__fastcall*)(void* out, const void* data);
using TooltipSlotFn = void*(__fastcall*)(void* map, const void* key);
using WideAssignFn = void*(__fastcall*)(void* out, const void* text);
using StringAssignTextFn = void*(__fastcall*)(void* out, const char* text);
using TooltipShowFn = void(__fastcall*)(void* manager, void* id, void* data);

BattleInputFn g_original_battle_input = nullptr;
void* g_forecast_battle_input = nullptr;
int g_forecast_tactical_ready = 0;
volatile LONG g_forecast_tooltip_logs = 0;

struct ForecastWide {
    union {
        wchar_t inline_text[8];
        wchar_t* heap;
    };
    unsigned long long size;
    unsigned long long capacity;
};

bool TacticalViewHeld() {
    char* self = static_cast<char*>(g_forecast_battle_input);
    return self && IsReadableAddress(self + kTacticalViewOffset, 1) && self[kTacticalViewOffset] != 0 &&
           CombatScreenUp();
}

bool ForecastTacticalView() {
    return g_forecast_active && TacticalViewHeld();
}

struct ForecastCam {
    float m[16];
    int gw, gh;
    int width, height;
};

bool ForecastReadCam(void* reference, int width, int height, ForecastCam* out) {
    if (!reference || !CameraAnchorReady()) {
        return false;
    }
    int renderers = 0;
    void* renderer = UnitRenderer(reference, &renderers);
    int cameras = 0;
    void* camera = renderer ? CameraForRenderer(renderer, &cameras) : nullptr;
    if (!camera || !ReadTacticsGridSize(reference, &out->gw, &out->gh) || out->gw <= 0 || out->gh <= 0 ||
        out->gw > 64 || out->gh > 64) {
        return false;
    }
    alignas(16) float m[16] = {};
    g_camera_matrix(camera, m);
    for (int i = 0; i < 16; ++i) out->m[i] = m[i];
    out->width = width;
    out->height = height;
    return true;
}

bool ForecastBoardToWindow(const ForecastCam& cam, float bx, float bz, float* px, float* py) {
    const float x = (bx - bz) * kBoardIsoScale;
    const float y = (static_cast<float>(cam.gw + cam.gh) - bx - bz) * kBoardIsoScale * 0.5f;
    float w = cam.m[3] * x + cam.m[7] * y + cam.m[15];
    if (w == 0.0f) w = 1.0f;
    const float vx = (cam.m[0] * x + cam.m[4] * y + cam.m[12]) / w;
    const float vy = (cam.m[1] * x + cam.m[5] * y + cam.m[13]) / w;
    float scale = 0.0f;
    return VirtualToWindow(vx, vy, cam.width, cam.height, px, py, &scale);
}

bool ForecastTileCorners(const ForecastCam& cam, const BoardPosition& t, float xs[4], float ys[4]) {
    const float bx = static_cast<float>(t.x), bz = static_cast<float>(t.y);
    return ForecastBoardToWindow(cam, bx, bz, &xs[0], &ys[0]) && ForecastBoardToWindow(cam, bx + 1, bz, &xs[1], &ys[1]) &&
           ForecastBoardToWindow(cam, bx + 1, bz + 1, &xs[2], &ys[2]) &&
           ForecastBoardToWindow(cam, bx, bz + 1, &xs[3], &ys[3]);
}

OverlayColor ForecastElementColour(const char* element, float alpha) {
    struct Tint {
        const char* element;
        float r, g, b;
    };
    static const Tint kTints[] = {
        {"Water", 0.25f, 0.55f, 1.0f},  {"Ice", 0.7f, 0.92f, 1.0f},     {"Electric", 1.0f, 0.9f, 0.2f},
        {"Wind", 0.82f, 0.95f, 0.86f},  {"Earth", 0.8f, 0.64f, 0.4f},   {"Fire", 1.0f, 0.45f, 0.15f},
        {"Explosion", 1.0f, 0.28f, 0.2f}, {"Gravity", 0.62f, 0.42f, 1.0f}, {"Grass", 0.38f, 0.85f, 0.32f},
        {"Holy", 1.0f, 0.95f, 0.62f},   {"Shadow", 0.5f, 0.25f, 0.65f},   {"Music", 1.0f, 0.52f, 0.82f},
    };
    for (const Tint& t : kTints) {
        if (TextEquals(t.element, element)) return {t.r, t.g, t.b, alpha};
    }
    return {1.0f, 1.0f, 1.0f, alpha};
}

void* ForecastTacticalReference() {
    if (g_panel_turn_unit && ReadBattleKey(g_panel_turn_unit) == g_forecast_battle) return g_panel_turn_unit;
    for (const ForecastCaster& c : g_forecast_casters) {
        if (c.unit && c.battle == g_forecast_battle && ForecastUnitAlive(c.unit)) return c.unit;
    }
    return nullptr;
}

bool ForecastTilesVisible() {
    if (!ForecastTacticalView()) return false;
    for (const ForecastPatch& p : g_forecast_patches) {
        if (p.serial) return true;
    }
    return false;
}

void DrawForecastTiles(int width, int height) {
    ForecastCam cam = {};
    if (!ForecastReadCam(ForecastTacticalReference(), width, height, &cam) || !BeginShaderLayer(width, height)) {
        return;
    }
    const float line = height / 540.0f;
    for (const ForecastPatch& p : g_forecast_patches) {
        if (!p.serial) continue;
        const char* element = g_forecast.weathers[p.weather].element;
        const OverlayColor fill = ForecastElementColour(element, 0.28f);
        const OverlayColor edge = ForecastElementColour(element, 0.75f);
        BoardPosition lo{}, hi{};
        ForecastPatchBounds(p, &lo, &hi);
        for (int ty = lo.y; ty <= hi.y; ++ty) {
            for (int tx = lo.x; tx <= hi.x; ++tx) {
                const BoardPosition t{tx, ty};
                if (t.x < 0 || t.y < 0 || t.x >= cam.gw || t.y >= cam.gh || !ForecastPatchHas(p, t)) continue;
                float xs[4], ys[4];
                if (!ForecastTileCorners(cam, t, xs, ys)) continue;
                OverlayTriangle(xs[0], ys[0], fill, xs[1], ys[1], fill, xs[2], ys[2], fill);
                OverlayTriangle(xs[0], ys[0], fill, xs[2], ys[2], fill, xs[3], ys[3], fill);
                for (int k = 0; k < 4; ++k) {
                    OverlayLine(xs[k], ys[k], xs[(k + 1) % 4], ys[(k + 1) % 4], line, edge);
                }
            }
        }
    }
    EndShaderLayer();
}

bool ForecastPointInQuad(float x, float y, const float xs[4], const float ys[4]) {
    bool pos = false, neg = false;
    for (int k = 0; k < 4; ++k) {
        const float cross = (xs[(k + 1) % 4] - xs[k]) * (y - ys[k]) - (ys[(k + 1) % 4] - ys[k]) * (x - xs[k]);
        if (cross > 0) pos = true;
        if (cross < 0) neg = true;
    }
    return !(pos && neg);
}

bool GameTextOfKey(const char* key, ForecastWide* out) {
    GameString game_key;
    if (!key || !key[0] || !InitGameString(&game_key, key)) return false;
    *out = {};
    reinterpret_cast<StringsLookupFn>(g_game_base + kStringsLookupRva)(
        reinterpret_cast<void*>(g_game_base + kStringsDatabaseRva), out, &game_key);
    FreeGameString(&game_key);
    return out->size > 0;
}

bool ForecastWeatherText(const char* weather, const char* field, ForecastWide* out) {
    const char* const* slot = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) return false;
    const void* entry = GonFieldNode(*slot + kSpawnDatabaseWeatherOffset, weather);
    char key[kIdBufSize] = {};
    if (GonNodeType(entry) == 0 || !ReadGonFieldString(entry, field, key, sizeof(key)) || !key[0]) return false;
    return GameTextOfKey(key, out);
}

bool ShowGameTooltip(const ForecastWide* name, const ForecastWide* desc, const char* id_text) {
    void* manager = *reinterpret_cast<void* const*>(g_game_base + kTooltipManagerRva);
    if (!manager || !IsReadableAddress(manager, 0x140) || !name || !id_text) return false;
    alignas(16) char data[0x200] = {};
    alignas(16) char copy[0x200] = {};
    reinterpret_cast<TooltipDataFn>(g_game_base + kTooltipInitRva)(data);
    reinterpret_cast<StringAssignTextFn>(g_game_base + kStringAssignTextRva)(data + 0x20, "ObjectTooltip");
    const TooltipSlotFn slot_of = reinterpret_cast<TooltipSlotFn>(g_game_base + kTooltipSlotRva);
    const WideAssignFn assign = reinterpret_cast<WideAssignFn>(g_game_base + kWideAssignRva);
    GameString key;
    if (InitGameString(&key, "itemname")) {
        assign(slot_of(data + 0x40, &key), name);
        FreeGameString(&key);
    }
    if (desc && InitGameString(&key, "desc")) {
        assign(slot_of(data + 0x40, &key), desc);
        FreeGameString(&key);
    }
    bool shown = false;
    GameString id;
    if (InitGameString(&id, id_text)) {
        void* data_copy = reinterpret_cast<TooltipCopyFn>(g_game_base + kTooltipCopyRva)(copy, data);
        reinterpret_cast<TooltipShowFn>(g_game_base + kTooltipShowRva)(manager, &id, data_copy);
        shown = true;
    }
    reinterpret_cast<TooltipDataFn>(g_game_base + kTooltipFreeRva)(data);
    return shown;
}

void FreeGameWide(ForecastWide* text) {
    reinterpret_cast<TooltipDataFn>(g_game_base + kWideFreeRva)(text);
}

bool ShowGameTooltipKeys(const char* name_key, const char* desc_key, const char* id_text) {
    ForecastWide name = {}, desc = {};
    if (!GameTextOfKey(name_key, &name)) return false;
    const bool has_desc = GameTextOfKey(desc_key, &desc);
    const bool shown = ShowGameTooltip(&name, has_desc ? &desc : nullptr, id_text);
    FreeGameWide(&name);
    if (has_desc) FreeGameWide(&desc);
    return shown;
}

bool ForecastShowWeatherTooltip(const char* weather, const char* id_text) {
    ForecastWide name = {}, desc = {};
    if (!ForecastWeatherText(weather, "name", &name)) return false;
    const bool has_desc = ForecastWeatherText(weather, "desc", &desc);
    const bool shown = ShowGameTooltip(&name, has_desc ? &desc : nullptr, id_text);
    FreeGameWide(&name);
    if (has_desc) FreeGameWide(&desc);
    if (shown && g_log && InterlockedIncrement(&g_forecast_tooltip_logs) <= 5) {
        LogForecast("weather tooltip shown", weather, 0);
    }
    return shown;
}

void ForecastTacticalHover() {
    if (!ForecastTacticalView() || !g_forecast_window) return;
    void* reference = ForecastTacticalReference();
    RECT rc = {};
    POINT mouse = {};
    if (!reference || !GetClientRect(g_forecast_window, &rc) || !GetCursorPos(&mouse) ||
        !ScreenToClient(g_forecast_window, &mouse)) {
        return;
    }
    ForecastCam cam = {};
    if (!ForecastReadCam(reference, rc.right - rc.left, rc.bottom - rc.top, &cam)) return;
    const float mx = static_cast<float>(mouse.x), my = static_cast<float>(mouse.y);
    for (int y = 0; y < cam.gh; ++y) {
        for (int x = 0; x < cam.gw; ++x) {
            const BoardPosition t{x, y};
            float xs[4], ys[4];
            if (!ForecastTileCorners(cam, t, xs, ys) || !ForecastPointInQuad(mx, my, xs, ys)) continue;
            const ForecastPatch* top = nullptr;
            for (const ForecastPatch& p : g_forecast_patches) {
                if (p.serial && ForecastPatchHas(p, t) && (!top || p.serial > top->serial)) top = &p;
            }
            void* on_tile = FindCharacterAtPosition(reference, t);
            if (top && (!on_tile || VisionUnitHidden(on_tile))) {
                char id_text[48];
                wsprintfA(id_text, "reat_weather_%d_%d", t.x, t.y);
                ForecastShowWeatherTooltip(g_forecast.weathers[top->weather].id, id_text);
            }
            return;
        }
    }
}

bool HoverTipsAfterInput();
void ClairAfterInput(void* input);

void __fastcall Hook_BattleInput(void* self) {
    g_forecast_battle_input = self;
    g_original_battle_input(self);
    if (!HoverTipsAfterInput()) {
        ForecastTacticalHover();
    }
    ClairAfterInput(self);
}

void InstallForecastTactical() {
    if (g_forecast_tactical_ready != 0 || !g_install_hook) return;
    g_forecast_tactical_ready = -1;
    for (const ForecastPrologue& pr : kForecastTooltipPrologues) {
        if (!PrologueMatches(g_game_base, pr.rva, pr.bytes, sizeof(pr.bytes)) &&
            !(pr.rva == kBattleInputRva && IsMewjectorHookEntry(g_game_base, pr.rva))) {
            Log(kOwner, "battle input: bytes did not match; hover tooltips and weather tiles are off");
            return;
        }
    }
    void* original = nullptr;
    if (!g_install_hook(kBattleInputRva, 0, reinterpret_cast<void*>(&Hook_BattleInput), &original, 30, kOwner) ||
        !original || !IsExecutableAddress(original, 16)) {
        Log(kOwner, "battle input: hook could not go in; hover tooltips and weather tiles are off");
        return;
    }
    g_original_battle_input = reinterpret_cast<BattleInputFn>(original);
    g_forecast_tactical_ready = 1;
    Log(kOwner, "battle input: hook in (hover tooltips, weather tiles)");
}
