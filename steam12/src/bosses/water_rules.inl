constexpr int kWaterElementBit = 3;
constexpr int kMaxWaterRules = 32;

struct StatusRiderRule {
    char gate[kIdBufSize];
    char status[kIdBufSize];
    char rider[kIdBufSize];
    int per;
};
struct ElementMultRule {
    char gate[kIdBufSize];
    char status[kIdBufSize];
    int bit;
    int mult;
};
struct WaterWashRule {
    char gate[kIdBufSize];
    char status[kIdBufSize];
    char node_ability[kIdBufSize];
};
struct DrownRule {
    char tag[kIdBufSize];
    int turns;
};
StatusRiderRule g_status_riders[kMaxWaterRules] = {};
int g_status_rider_count = 0;
ElementMultRule g_element_mults[kMaxWaterRules] = {};
int g_element_mult_count = 0;
WaterWashRule g_water_washes[kMaxWaterRules] = {};
int g_water_wash_count = 0;
DrownRule g_drowns[kMaxWaterRules] = {};
int g_drown_count = 0;
volatile LONG g_water_rule_logs = 0;

int CollectBoardUnits(void* reference, void** out, int max);

void WaterRuleLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_water_rule_logs) <= 40) {
        Log(kOwner, text);
    }
}

void BuildWaterRules() {
    g_status_rider_count = 0;
    g_element_mult_count = 0;
    g_water_wash_count = 0;
    g_drown_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "status_rider") && g_status_rider_count < kMaxWaterRules) {
            StatusRiderRule& r = g_status_riders[g_status_rider_count];
            r = {};
            ReadWatchedStatus(rule, r.status, r.gate);
            GetRuleArg(rule.args, "rider", r.rider, sizeof(r.rider));
            r.per = RuleArgInt(rule.args, "per", 0);
            if (r.status[0] && r.rider[0] && r.per != 0) {
                ++g_status_rider_count;
            } else {
                Log(kOwner, "rules: status_rider needs a status, rider= and per=; line ignored");
            }
        } else if (TextEquals(rule.type, "status_element_mult") && g_element_mult_count < kMaxWaterRules) {
            ElementMultRule& r = g_element_mults[g_element_mult_count];
            r = {};
            ReadWatchedStatus(rule, r.status, r.gate);
            char element[32] = {};
            GetRuleArg(rule.args, "element", element, sizeof(element));
            r.bit = ElementBitFromText(element);
            r.mult = RuleArgInt(rule.args, "mult", 2);
            if (r.status[0] && r.bit >= 0 && r.mult > 0) {
                ++g_element_mult_count;
            } else {
                Log(kOwner, "rules: status_element_mult needs a status and a known element=; line ignored");
            }
        } else if (TextEquals(rule.type, "water_wash") && g_water_wash_count < kMaxWaterRules) {
            WaterWashRule& r = g_water_washes[g_water_wash_count];
            r = {};
            ReadWatchedStatus(rule, r.status, r.gate);
            GetRuleArg(rule.args, "node", r.node_ability, sizeof(r.node_ability));
            if (r.status[0]) {
                ++g_water_wash_count;
            }
        } else if (TextEquals(rule.type, "drown") && g_drown_count < kMaxWaterRules) {
            DrownRule& r = g_drowns[g_drown_count];
            r = {};
            CopyRuleText(r.tag, sizeof(r.tag), rule.passive);
            r.turns = RuleArgInt(rule.args, "turns", 3);
            if (r.tag[0] && r.turns > 0) {
                ++g_drown_count;
            }
        }
    }
}

bool UnitInWater(void* unit) {
    if (!unit || !g_original_affecting_elements) {
        return false;
    }
    return (ForecastAffectingMask(unit, false) >> kWaterElementBit) & 1;
}

void StatusRiderAfter(void* target, const char* status, int amount, void* source) {
    if (!g_status_rider_count || !target || amount <= 0) {
        return;
    }
    for (int i = 0; i < g_status_rider_count; ++i) {
        const StatusRiderRule& r = g_status_riders[i];
        static thread_local bool dispatching[kMaxWaterRules] = {};
        if (!dispatching[i] && TextEquals(status, r.status) && WatchedStatusEnabled(target, r.gate)) {
            dispatching[i] = true;
            DispatchStatusThroughChain(target, r.rider, amount * r.per, source ? source : target);
            dispatching[i] = false;
        }
    }
}

bool ElementMultDamage(void* character, const void* damage_instance, int amount, int* out) {
    if (!g_element_mult_count || !character || !damage_instance || amount <= 0) {
        return false;
    }
    const std::uint32_t elements = *reinterpret_cast<const std::uint32_t*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceElementsOffset);
    int result = amount;
    for (int i = 0; i < g_element_mult_count; ++i) {
        const ElementMultRule& r = g_element_mults[i];
        int stacks = 0;
        if ((elements & (1u << r.bit)) && WatchedStatusEnabled(character, r.gate) && ReadLiveStatusStacksByName(character, r.status, &stacks) && stacks > 0) {
            result = result > 0x3fffffff / r.mult ? 0x3fffffff : result * r.mult;
        }
    }
    if (result == amount) {
        return false;
    }
    WaterRuleLog("status_element_mult: a hit on a marked unit was multiplied");
    *out = result;
    return true;
}

void WaterWashCheck(void* unit) {
    if (!g_water_wash_count || !unit || UnitIsDead(unit) || !UnitInWater(unit)) {
        return;
    }
    for (int i = 0; i < g_water_wash_count; ++i) {
        const WaterWashRule& r = g_water_washes[i];
        int stacks = 0;
        if (!WatchedStatusEnabled(unit, r.gate) || !ReadLiveStatusStacksByName(unit, r.status, &stacks) || stacks <= 0) {
            continue;
        }
        const void* gon = r.node_ability[0] ? AbilityDefinitionGon(r.node_ability) : nullptr;
        void* node = gon && GonHasField(gon, "wash_status") ? GonFieldNode(gon, "wash_status") : nullptr;
        RemoveStatusThroughChain(unit, node, r.status, unit);
        char text[160];
        wsprintfA(text, "water_wash: %d %s washed off in water", stacks, r.status);
        WaterRuleLog(text);
    }
}

struct DrownCount {
    void* unit;
    void* battle;
    int turns;
};
DrownCount g_drown_counts[16] = {};
int g_drown_next = 0;

struct DrownPending {
    void* unit;
    void* battle;
    void* cat;
    std::uint64_t cat_generation;
};
DrownPending g_drown_pending[4] = {};
int g_drown_pending_next = 0;

void RunDrown(std::uintptr_t slot) {
    DrownPending& entry = g_drown_pending[slot % 4];
    const DrownPending d = entry;
    entry = {};
    if (!d.unit || ReadBattleKey(d.unit) != d.battle || UnitIsDead(d.unit)) {
        return;
    }
    if (d.cat && CharacterGenerationIs(d.cat, d.cat_generation) && ReadBattleKey(d.cat) == d.battle &&
        !UnitIsDead(d.cat)) {
        DispatchVanillaEffect(d.cat, "Die", 1, d.unit);
    }
    DispatchVanillaEffect(d.unit, "Die", 1, d.unit);
}

void* DrownPickCat(void* unit) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0, w = 0, h = 0;
    if (!ReadUnitFootprint(unit, &x0, &y0, &x1, &y1, &w, &h)) {
        return nullptr;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    void* close_cats[16];
    int count = 0;
    const int n = CollectBoardUnits(unit, units, kMaxUnits);
    for (int i = 0; i < n && count < 16; ++i) {
        void* who = units[i];
        BoardPosition p{};
        void* tactics = who ? FindCharacterTacticsObject(who) : nullptr;
        if (!who || who == unit || UnitIsDead(who) || !CharacterHasCatData(who) || ReadHealthPlusShield(who) <= 0 ||
            !tactics || !ReadTacticsPosition(tactics, &p)) {
            continue;
        }
        if (p.x >= x0 - 1 && p.x <= x1 + 1 && p.y >= y0 - 1 && p.y <= y1 + 1) {
            close_cats[count++] = who;
        }
    }
    return count ? close_cats[NextSuperstateRoll(count)] : nullptr;
}

void DrownTurnBegin(void* unit) {
    if (!g_drown_count || !unit || UnitIsDead(unit)) {
        return;
    }
    const DrownRule* rule = nullptr;
    for (int i = 0; i < g_drown_count && !rule; ++i) {
        if (g_drowns[i].tag[0] == '@' ? CharacterHasGonPart(unit, g_drowns[i].tag, nullptr)
                                      : CharacterHasStrictTag(unit, g_drowns[i].tag)) {
            rule = &g_drowns[i];
        }
    }
    if (!rule) {
        return;
    }
    void* battle = ReadBattleKey(unit);
    DrownCount* c = nullptr;
    for (DrownCount& e : g_drown_counts) {
        if (e.unit == unit && e.battle == battle) {
            c = &e;
        }
    }
    if (!c) {
        c = &g_drown_counts[g_drown_next];
        g_drown_next = (g_drown_next + 1) % 16;
        *c = {unit, battle, 0};
    }
    c->turns = UnitInWater(unit) ? c->turns + 1 : 0;
    char text[160];
    if (c->turns > 0) {
        wsprintfA(text, "drown %s: turn %d in water (drowns after %d)", rule->tag, c->turns, rule->turns);
        WaterRuleLog(text);
    }
    if (c->turns <= rule->turns) {
        return;
    }
    c->turns = 0;
    const int slot = g_drown_pending_next;
    g_drown_pending_next = (slot + 1) % 4;
    DrownPending entry = {unit, battle, DrownPickCat(unit), 0};
    if (entry.cat && !ReadCharacterGeneration(entry.cat, &entry.cat_generation)) {
        entry.cat = nullptr;
    }
    g_drown_pending[slot] = entry;
    wsprintfA(text, "drown %s: drowns%s", rule->tag, entry.cat ? ", and takes a cat down with him" : "");
    WaterRuleLog(text);
    if (!QueueGameCallback(unit, &RunDrown, static_cast<std::uintptr_t>(slot))) {
        RunDrown(static_cast<std::uintptr_t>(slot));
    }
}
