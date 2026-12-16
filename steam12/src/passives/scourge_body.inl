struct ScourgeHeat { bool weather; char id[48]; int degrees; };
constexpr int kMaxScourgeHeat = 64, kMaxScourgeThirst = 8, kMaxScourgeBodies = 8, kScourgeFed = 100;
ScourgeHeat g_scourge_heat[kMaxScourgeHeat] = {};
int g_scourge_heat_count = 0;
char g_scourge_thirst[kMaxScourgeThirst][48] = {};
int g_scourge_thirst_count = 0;
int g_scourge_hunger_turn = 0, g_scourge_hunger_bite = 0, g_scourge_hunger_eat = 0;
char g_scourge_infection[kIdBufSize] = {};
bool g_scourge_panels = false;

void BuildScourgeGauges() {
    g_scourge_heat_count = g_scourge_thirst_count = 0;
    g_scourge_hunger_turn = g_scourge_hunger_bite = g_scourge_hunger_eat = 0;
    g_scourge_infection[0] = 0;
    g_scourge_panels = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& r = g_gimmick_rules[i];
        if (!TextEquals(r.type, "scourge_gauge")) continue;
        char chapter[48] = {};
        GetRuleArg(r.args, "chapter", chapter, sizeof(chapter));
        if (TextEquals(r.passive, "heat") && g_scourge_heat_count < kMaxScourgeHeat) {
            ScourgeHeat h = {};
            h.weather = !chapter[0];
            if (h.weather) GetRuleArg(r.args, "weather", h.id, sizeof(h.id));
            else lstrcpynA(h.id, chapter, sizeof(h.id));
            h.degrees = RuleArgInt(r.args, "degrees", 0);
            if (h.id[0] && h.degrees) g_scourge_heat[g_scourge_heat_count++] = h;
        } else if (TextEquals(r.passive, "thirst") && chapter[0] && g_scourge_thirst_count < kMaxScourgeThirst) {
            lstrcpynA(g_scourge_thirst[g_scourge_thirst_count++], chapter, sizeof(g_scourge_thirst[0]));
        } else if (TextEquals(r.passive, "hunger")) {
            g_scourge_hunger_turn = RuleArgInt(r.args, "per_turn", 0);
            g_scourge_hunger_bite = RuleArgInt(r.args, "bite", 0);
            g_scourge_hunger_eat = RuleArgInt(r.args, "eat", 0);
        } else if (TextEquals(r.passive, "infection")) {
            GetRuleArg(r.args, "status", g_scourge_infection, sizeof(g_scourge_infection));
        } else if (TextEquals(r.passive, "panels")) {
            char show[8] = {};
            GetRuleArg(r.args, "show", show, sizeof(show));
            g_scourge_panels = TextEquals(show, "true");
        }
    }
}

struct ScourgeBody {
    void* unit; void* battle;
    int hurt, hurt_before;
    int food;
};
ScourgeBody g_scourge_bodies[kMaxScourgeBodies] = {};

bool ScourgeUnit(void* unit) {
    if (!g_scourge_panels || !unit || g_temp_injury_rule_count <= 0 ||
        !IsReadableAddress(static_cast<const char*>(unit) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(unit) + 0x4C2) != 0) return false;
    const TempInjuryRule* r = TempInjuryRuleForCat(ShieldUnitCatData(unit));
    return r && TextEquals(r->cls, "TarnishedFighter");
}

ScourgeBody* ScourgeBodyOf(void* unit, bool create) {
    void* battle = ReadBattleKey(unit);
    if (!battle) return nullptr;
    ScourgeBody* spare = nullptr;
    for (ScourgeBody& b : g_scourge_bodies) {
        if (b.unit == unit && b.battle == battle) return &b;
        if (!spare && b.battle != battle) spare = &b;
    }
    if (!create || !spare) return nullptr;
    *spare = {unit, battle, 0, 0, kScourgeFed};
    return spare;
}

void* g_scourge_hurt_units[8] = {};
int g_scourge_hurt_depth = 0;
struct ScourgeHurtScope {
    void* unit;
    int before;
    explicit ScourgeHurtScope(void* character) : unit(nullptr), before(0) {
        const int slot = g_scourge_hurt_depth++;
        bool inside = false;
        for (int i = 0; i < slot && i < 8; ++i) inside = inside || g_scourge_hurt_units[i] == character;
        if (slot < 8) g_scourge_hurt_units[slot] = character;
        if (!inside && ScourgeUnit(character)) {
            unit = character;
            before = ReadHealthPlusShield(character);
        }
    }
    ~ScourgeHurtScope() {
        --g_scourge_hurt_depth;
        if (!unit) return;
        const int lost = before - ReadHealthPlusShield(unit);
        if (lost <= 0) return;
        if (ScourgeBody* b = ScourgeBodyOf(unit, true)) b->hurt += lost;
    }
};

void ScourgeFeed(void* unit, int amount) {
    if (amount <= 0 || !ScourgeUnit(unit)) return;
    if (ScourgeBody* b = ScourgeBodyOf(unit, true)) b->food = b->food + amount > kScourgeFed ? kScourgeFed : b->food + amount;
}

void ScourgeBodyTurnBegin(void* unit) {
    if (!ScourgeUnit(unit)) return;
    ScourgeBody* b = ScourgeBodyOf(unit, true);
    if (!b) return;
    b->hurt_before = b->hurt;
    b->hurt = 0;
    b->food = b->food > g_scourge_hunger_turn ? b->food - g_scourge_hunger_turn : 0;
}

void ScourgeBodyOnTrigger(const void* ability, void* caster) {
    if (!ability || (g_scourge_hunger_bite <= 0 && g_scourge_hunger_eat <= 0) || !ScourgeUnit(caster)) return;
    char* cat = static_cast<char*>(ShieldUnitCatData(caster));
    char id[kIdBufSize] = {};
    const void* worn = cat && IsReadableAddress(cat + kCatDataTrinketSlotOffset, kEquipmentBytes)
                           ? ConsumableDefinition(cat + kCatDataTrinketSlotOffset) : nullptr;
    if (worn && ReadGonFieldString(worn, "ability", id, sizeof(id)) && id[0] && AbilityHasId(ability, id)) {
        ScourgeFeed(caster, g_scourge_hunger_eat);
        return;
    }
    char animation[48] = {};
    if (!ReadGonFieldString(GonFieldNode(AbilityDefinitionKey(ability), "graphics"), "animation", animation,
                            sizeof(animation))) return;
    CharLowerA(animation);
    for (const char* p = animation; *p; ++p) {
        if (p[0] == 'b' && p[1] == 'i' && p[2] == 't' && p[3] == 'e') {
            ScourgeFeed(caster, g_scourge_hunger_bite);
            return;
        }
    }
}

void ScourgeBodyOnPickup(void* pickup, void* collector) {
    if (g_scourge_hunger_eat <= 0 || !pickup || !ScourgeUnit(collector) ||
        !IsReadableAddress(static_cast<char*>(pickup) + kPickupOwnerOffset, sizeof(void*))) return;
    void* unit = *reinterpret_cast<void**>(static_cast<char*>(pickup) + kPickupOwnerOffset);
    if (unit && UnitDataHasTag(unit, "food") == 1) ScourgeFeed(collector, g_scourge_hunger_eat);
}

int ScourgeTemperature(void* unit) {
    int degrees = 37;
    for (int i = 0; i < g_scourge_heat_count; ++i) {
        const ScourgeHeat& h = g_scourge_heat[i];
        if (h.weather ? WeatherIsOn(unit, h.id) : TextEquals(h.id, g_map_chapter)) degrees += h.degrees;
    }
    return degrees;
}

bool ScourgeThirstyHere() {
    for (int i = 0; i < g_scourge_thirst_count; ++i)
        if (TextEquals(g_scourge_thirst[i], g_map_chapter)) return true;
    return false;
}
