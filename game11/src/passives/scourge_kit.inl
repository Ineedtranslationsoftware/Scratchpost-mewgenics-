constexpr int kMaxHitInjuryRules = 2;
constexpr int kMaxDirInjuryRules = 2;
constexpr int kDirInjuryGroups = 4;
constexpr int kDirInjuryKeys = 6;

struct DirInjuryRule {
    char cls[64];
    int chance;
    int key_count[kDirInjuryGroups];
    char keys[kDirInjuryGroups][kDirInjuryKeys][kInjuryNameSize];
    char names[kIdBufSize];
};
DirInjuryRule g_dir_injury_rules[kMaxDirInjuryRules] = {};
int g_dir_injury_rule_count = 0;

struct DirInjuryPending {
    void* unit;
    std::uint64_t generation;
    void* battle;
    char key[kInjuryNameSize];
    char names[kIdBufSize];
};
DirInjuryPending g_dir_injury_pending[8] = {};
int g_dir_injury_pending_next = 0;

constexpr int kMaxHitDisorderSlots = 64;
struct HitDisorderSlot {
    void* unit;
    std::uint64_t generation;
    int battle;
    TurnDisorderSlot slot;
};
HitDisorderSlot g_hit_disorders[kMaxHitDisorderSlots] = {};
char g_hit_disorder_list[1024] = {};
struct HitDisorderPending {
    void* unit;
    std::uint64_t generation;
    void* battle;
    int count;
};
HitDisorderPending g_hit_disorder_pending[8] = {};
int g_hit_disorder_pending_next = 0;

struct SideWoundRule {
    int id;
    char status[3][48];
    int stacks[3];
};
SideWoundRule g_side_wound_rules[4] = {};
int g_side_wound_rule_count = 0;

struct ScourgeFollow {
    int kind;
    void* unit;
    std::uint64_t generation;
    void* battle;
    void* other;
    int a, b;
    void* node;
};
ScourgeFollow g_scourge_follow[16] = {};
int g_scourge_follow_next = 0;
constexpr int kMaxRoundInjuries = 16;
constexpr int kMaxLastStandUnits = 8;
constexpr int kMaxLastStandAllies = 16;

struct HitInjuryRule {
    char passive[kIdBufSize];
    int round_tier;
};
HitInjuryRule g_hit_injury_rules[kMaxHitInjuryRules] = {};
int g_hit_injury_rule_count = 0;

struct RoundInjury {
    void* unit;
    std::uint64_t generation;
    void* battle;
    int round;
    char name[kInjuryNameSize];
};
RoundInjury g_round_injuries[kMaxRoundInjuries] = {};
void* g_hit_injury_window = nullptr;

struct HitInjuryPending {
    void* unit;
    std::uint64_t generation;
    void* battle;
    bool round;
};
HitInjuryPending g_hit_injury_pending[8] = {};
int g_hit_injury_pending_next = 0;

char g_last_stand_passive[kIdBufSize] = {};
char g_last_stand_status[48] = {};
char g_last_stand_names[kIdBufSize] = {};
struct LastStandUnit {
    void* unit;
    std::uint64_t generation;
    void* battle;
    int tier;
    bool used;
    int ally_count;
    void* allies[kMaxLastStandAllies];
    std::uint64_t ally_generation[kMaxLastStandAllies];
};
LastStandUnit g_last_stand_units[kMaxLastStandUnits] = {};
volatile LONG g_scourge_kit_logs = 0;

void ScourgeKitLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_scourge_kit_logs) <= 40) {
        Log(kOwner, text);
    }
}

void ParseDirInjuryKeys(const char* args, const char* name, DirInjuryRule& out, int group) {
    char list[96] = {};
    if (!GetRuleArg(args, name, list, sizeof(list))) {
        return;
    }
    const char* p = list;
    while (*p && out.key_count[group] < kDirInjuryKeys) {
        char* key = out.keys[group][out.key_count[group]];
        int n = 0;
        while (*p && *p != ',') {
            if (n < kInjuryNameSize - 1) {
                key[n++] = *p;
            }
            ++p;
        }
        key[n] = 0;
        if (n > 0) {
            ++out.key_count[group];
        }
        if (*p == ',') {
            ++p;
        }
    }
}

void BuildScourgeKitRules() {
    g_hit_injury_rule_count = 0;
    g_dir_injury_rule_count = 0;
    g_hit_disorder_list[0] = 0;
    g_side_wound_rule_count = 0;
    g_last_stand_passive[0] = g_last_stand_status[0] = g_last_stand_names[0] = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "side_wound") && g_side_wound_rule_count < 4) {
            SideWoundRule& out = g_side_wound_rules[g_side_wound_rule_count];
            out = {};
            out.id = RuleArgInt(rule.args, "id", 0);
            if (out.id <= 0) {
                char digits[8] = {};
                CopyRuleText(digits, sizeof(digits), rule.passive);
                out.id = digits[0] >= '1' && digits[0] <= '4' && !digits[1] ? digits[0] - '0' : 0;
            }
            const char* sides[] = {"front", "side", "back"};
            int found = 0;
            for (int s = 0; s < 3; ++s) {
                char value[64] = {};
                if (!GetRuleArg(rule.args, sides[s], value, sizeof(value))) {
                    continue;
                }
                char* colon = value;
                while (*colon && *colon != ':') {
                    ++colon;
                }
                int stacks = 1;
                if (*colon == ':') {
                    *colon = 0;
                    stacks = 0;
                    for (const char* d = colon + 1; *d >= '0' && *d <= '9'; ++d) {
                        stacks = stacks * 10 + (*d - '0');
                    }
                }
                if (value[0] && stacks > 0) {
                    lstrcpynA(out.status[s], value, sizeof(out.status[s]));
                    out.stacks[s] = stacks;
                    ++found;
                }
            }
            if (out.id > 0 && found > 0) {
                ++g_side_wound_rule_count;
            } else {
                Log(kOwner, "rules: side_wound needs an id 1..4 and front= / side= / back=; line ignored");
            }
        } else if (TextEquals(rule.type, "hit_disorder")) {
            if (!GetRuleArg(rule.args, "from", g_hit_disorder_list, sizeof(g_hit_disorder_list))) {
                g_hit_disorder_list[0] = 0;
                Log(kOwner, "rules: hit_disorder needs from=; line ignored");
            }
        } else if (TextEquals(rule.type, "dir_injury") && g_dir_injury_rule_count < kMaxDirInjuryRules && rule.passive[0]) {
            DirInjuryRule& out = g_dir_injury_rules[g_dir_injury_rule_count];
            out = {};
            CopyRuleText(out.cls, sizeof(out.cls), rule.passive);
            out.chance = RuleArgInt(rule.args, "chance", 100);
            ParseDirInjuryKeys(rule.args, "front", out, 0);
            ParseDirInjuryKeys(rule.args, "side", out, 1);
            ParseDirInjuryKeys(rule.args, "back", out, 2);
            ParseDirInjuryKeys(rule.args, "magic", out, 3);
            if (out.chance > 0 && GetRuleArg(rule.args, "names", out.names, sizeof(out.names))) {
                ++g_dir_injury_rule_count;
            } else {
                Log(kOwner, "rules: dir_injury needs chance= and names=; line ignored");
            }
        } else if (TextEquals(rule.type, "hit_injury") && g_hit_injury_rule_count < kMaxHitInjuryRules && rule.passive[0]) {
            HitInjuryRule& out = g_hit_injury_rules[g_hit_injury_rule_count++];
            out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.round_tier = RuleArgInt(rule.args, "round_tier", 0);
        } else if (TextEquals(rule.type, "last_stand") && rule.passive[0]) {
            CopyRuleText(g_last_stand_passive, sizeof(g_last_stand_passive), rule.passive);
            if (!GetRuleArg(rule.args, "status", g_last_stand_status, sizeof(g_last_stand_status))) {
                g_last_stand_status[0] = 0;
            }
            if (!GetRuleArg(rule.args, "names", g_last_stand_names, sizeof(g_last_stand_names))) {
                g_last_stand_names[0] = 0;
            }
        }
    }
}

int ScourgeTempInjuryTotal(void* unit) {
    void* cat = unit ? ShieldUnitCatData(unit) : nullptr;
    int* counts = cat ? TempInjuryCounts(cat) : nullptr;
    TempInjuryCat* e = counts ? FindTempInjuryCat(TempInjuryCatId(cat)) : nullptr;
    if (!e || e->battle != g_temp_injury_battle) {
        return 0;
    }
    int total = 0;
    for (int slot = 0; slot < kInjurySlots; ++slot) {
        total += RemainingBattleInjuries(*e, slot, counts[slot]);
    }
    return total;
}

int ScourgeInjuryTotal(void* unit) {
    void* cat = unit ? ShieldUnitCatData(unit) : nullptr;
    const int* counts = cat ? TempInjuryCounts(cat) : nullptr;
    return REAT::Care::ScourgeInjuries<kInjurySlots>(counts).total;
}

volatile LONG g_logged_temp_crit = 0;
volatile LONG g_logged_injury_damage = 0;
const void* TempInjuryCritFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (!victim || !damage_instance || !buffer || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const void* ability = *reinterpret_cast<const void* const*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x30)) {
        return damage_instance;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (k->crit_at_temp_injuries <= 0 && k->damage_per_injury <= 0) {
        return damage_instance;
    }
    void* attacker = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(damage_instance) + 0x10);
    if (!attacker || attacker == victim) {
        return damage_instance;
    }
    const bool crit = k->crit_at_temp_injuries > 0 && ScourgeTempInjuryTotal(attacker) >= k->crit_at_temp_injuries;
    const int extra = k->damage_per_injury > 0 ? k->damage_per_injury * ScourgeInjuryTotal(attacker) : 0;
    if (!crit && extra <= 0) {
        return damage_instance;
    }
    if (buffer != damage_instance) {
        MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    }
    if (crit) {
        const double chance = 1.0;
        MemoryCopyBytes(buffer + kDamageInstanceCritChanceOffset, &chance, sizeof(chance));
        LogOnce(&g_logged_temp_crit, kOwner, "crit_at_temp_injuries: enough temporary injuries, a sure crit");
    }
    if (extra > 0) {
        int* amount = reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset);
        *amount += extra;
        LogOnce(&g_logged_injury_damage, kOwner, "damage_per_injury: more damage for the caster's injuries");
    }
    return buffer;
}

int HitInjuryTierOf(void* unit, bool* round) {
    *round = false;
    for (int r = 0; r < g_hit_injury_rule_count; ++r) {
        int level = 0;
        if (CharacterHasPassive(unit, g_hit_injury_rules[r].passive, &level) && level > 0) {
            *round = g_hit_injury_rules[r].round_tier > 0 && level == g_hit_injury_rules[r].round_tier;
            return level;
        }
    }
    return 0;
}

void RunHitInjury(std::uintptr_t payload) {
    const HitInjuryPending p = g_hit_injury_pending[payload % 8];
    g_hit_injury_pending[payload % 8] = {};
    if (!p.unit || !CharacterGenerationIs(p.unit, p.generation) || ReadBattleKey(p.unit) != p.battle ||
        UnitIsDead(p.unit) || !FollowUpCharacterAlive(p.unit)) {
        return;
    }
    g_hit_injury_window = p.round ? p.unit : nullptr;
    DispatchVanillaEffect(p.unit, "RandomInjury", 1, p.unit);
    g_hit_injury_window = nullptr;
    ScourgeKitLog(p.round ? "hit_injury: a hit gave an injury for this round" : "hit_injury: a hit gave an injury");
}

void HitInjuryNoteAdd(void* cat, const char* name) {
    void* unit = g_hit_injury_window;
    if (!unit || !cat || ShieldUnitCatData(unit) != cat || !name || !name[0]) {
        return;
    }
    for (RoundInjury& slot : g_round_injuries) {
        if (slot.unit && CharacterGenerationIs(slot.unit, slot.generation) && ReadBattleKey(slot.unit) == slot.battle) {
            continue;
        }
        slot = {};
        if (!ReadCharacterGeneration(unit, &slot.generation)) {
            return;
        }
        slot.unit = unit;
        slot.battle = ReadBattleKey(unit);
        slot.round = BattleRound(unit);
        if (slot.round < 0) {
            slot = {};
            return;
        }
        lstrcpynA(slot.name, name, sizeof(slot.name));
        return;
    }
}

void RoundInjuriesTurnBegin(void* reference) {
    if (!g_temp_injury_remove_ok || !g_game_base) {
        return;
    }
    const int round = BattleRound(reference);
    void* battle = ReadBattleKey(reference);
    const CatInjuryFn remove = reinterpret_cast<CatInjuryFn>(g_game_base + kCatRemoveInjuryRva);
    for (RoundInjury& slot : g_round_injuries) {
        if (!slot.unit) {
            continue;
        }
        if (!CharacterGenerationIs(slot.unit, slot.generation) || ReadBattleKey(slot.unit) != slot.battle) {
            slot = {};
            continue;
        }
        if (slot.battle != battle || round < 0 || round <= slot.round) {
            continue;
        }
        void* cat = ShieldUnitCatData(slot.unit);
        int* counts = cat ? TempInjuryCounts(cat) : nullptr;
        TempInjuryCat* e = counts ? FindTempInjuryCat(TempInjuryCatId(cat)) : nullptr;
        for (int s = 0; e && s < kInjurySlots; ++s) {
            if (!TextEquals(e->names[s], slot.name) || RemainingBattleInjuries(*e, s, counts[s]) <= 0) {
                continue;
            }
            GameString name;
            if (InitGameString(&name, slot.name)) {
                remove(cat, &name);
                if (e->gained[s] > 0) {
                    --e->gained[s];
                }
                ScourgeKitLog("hit_injury: a round's injury went at the next round");
            }
            break;
        }
        slot = {};
    }
}

const DirInjuryRule* DirInjuryRuleForCat(const void* cat) {
    const char* c = static_cast<const char*>(cat);
    if (!c || g_dir_injury_rule_count <= 0 || !IsReadableAddress(c + kCatDataClassStringOffset, 0x20)) {
        return nullptr;
    }
    for (int r = 0; r < g_dir_injury_rule_count; ++r) {
        if (StdStringEquals(c + kCatDataClassStringOffset, g_dir_injury_rules[r].cls)) {
            return &g_dir_injury_rules[r];
        }
    }
    return nullptr;
}

int DirInjuryGroupOf(void* character, void* attacker) {
    void* object = FindCharacterTacticsObject(character);
    void* from = attacker ? FindCharacterTacticsObject(attacker) : nullptr;
    BoardPosition at = {}, by = {};
    int fx = 0, fy = 0;
    if (!object || !from || !ReadTacticsPosition(object, &at) || !ReadTacticsPosition(from, &by) ||
        !ReadTacticsObjectFacingVector(object, &fx, &fy)) {
        return 0;
    }
    const int dx = by.x - at.x, dy = by.y - at.y;
    if (dx == 0 && dy == 0) {
        return 0;
    }
    const int along = dx * fx + dy * fy;
    int across = dx * fy - dy * fx;
    across = across < 0 ? -across : across;
    if (along > 0 && along >= across) {
        return 1;
    }
    if (along < 0 && -along >= across) {
        return 3;
    }
    return 2;
}

void RunDirInjury(std::uintptr_t payload) {
    const DirInjuryPending p = g_dir_injury_pending[payload % 8];
    g_dir_injury_pending[payload % 8] = {};
    if (!p.unit || !CharacterGenerationIs(p.unit, p.generation) || ReadBattleKey(p.unit) != p.battle ||
        UnitIsDead(p.unit) || !FollowUpCharacterAlive(p.unit)) {
        return;
    }
    char field[48];
    wsprintfA(field, "dir_injury_%s", p.key);
    const void* gon = AbilityDefinitionGon(p.names);
    void* node = gon ? GetGonFieldValue(gon, field) : nullptr;
    if (!GonNodeType(node)) {
        ScourgeKitLog("dir_injury: the names ability has no line for that injury");
        return;
    }
    DispatchEffectNode(p.unit, "SpecificInjury", node);
    char text[80];
    wsprintfA(text, "dir_injury: a hit gave %s", p.key);
    ScourgeKitLog(text);
}

const void* HitDisorderDefinition(const char* id) {
    const char* const* table = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!id || !id[0] || !IsReadableAddress(table, sizeof(void*)) || !*table) {
        return nullptr;
    }
    const void* d = GonFieldNode(*table + kSpawnDatabasePassivesOffset, id);
    return GonNodeType(d) != 0 ? d : nullptr;
}

bool HitDisorderHas(void* unit, std::uint64_t generation, const char* id) {
    for (HitDisorderSlot& s : g_hit_disorders) {
        if (s.unit == unit && s.generation == generation && s.battle == g_temp_injury_battle) {
            char have[kIdBufSize] = {};
            StdStringReadValue(&s.slot.id, have, sizeof(have));
            if (TextEquals(have, id)) {
                return true;
            }
        }
    }
    const char* cat = static_cast<const char*>(ShieldUnitCatData(unit));
    for (int i = 0; cat && i < kInheritedSlots; ++i) {
        if (StdStringEquals(cat + kPassiveArrayOffset + i * kPassiveArrayStride, id)) {
            return true;
        }
    }
    return false;
}

void RunHitDisorder(std::uintptr_t payload) {
    const HitDisorderPending p = g_hit_disorder_pending[payload % 8];
    g_hit_disorder_pending[payload % 8] = {};
    if (!p.unit || !CharacterGenerationIs(p.unit, p.generation) || ReadBattleKey(p.unit) != p.battle ||
        UnitIsDead(p.unit) || !FollowUpCharacterAlive(p.unit) || !g_character_attach_passive ||
        !g_hit_disorder_list[0]) {
        return;
    }
    bool attached = false;
    for (int n = 0; n < p.count; ++n) {
        char id[kIdBufSize] = {};
        std::uint64_t eligible = 0;
        for (const char* cursor = g_hit_disorder_list; *cursor;) {
            char token[kIdBufSize];
            int length = 0;
            while (*cursor && *cursor != ',') {
                if (length < kIdBufSize - 1) {
                    token[length++] = *cursor;
                }
                ++cursor;
            }
            token[length] = 0;
            if (*cursor == ',') {
                ++cursor;
            }
            if (!length || HitDisorderHas(p.unit, p.generation, token) || !HitDisorderDefinition(token)) {
                continue;
            }
            ++eligible;
            if (NextEvolveRandom() % eligible == 0) {
                lstrcpynA(id, token, sizeof(id));
            }
        }
        HitDisorderSlot* slot = nullptr;
        for (HitDisorderSlot& s : g_hit_disorders) {
            if (!s.unit || s.battle != g_temp_injury_battle) {
                slot = &s;
                break;
            }
        }
        if (!id[0] || !slot) {
            ScourgeKitLog(id[0] ? "hit_disorder: every slot is taken this battle" : "hit_disorder: nothing left to give");
            break;
        }
        FreeGameString(&slot->slot.id);
        if (!InitGameString(&slot->slot.id, id)) {
            break;
        }
        slot->slot.level = 1;
        slot->slot.pad = 0;
        slot->unit = p.unit;
        slot->generation = p.generation;
        slot->battle = g_temp_injury_battle;
        g_character_attach_passive(p.unit, &slot->slot);
        attached = true;
        const void* definition = HitDisorderDefinition(id);
        void* name = definition ? GetGonFieldValue(definition, "name") : nullptr;
        if (GonNodeType(name) != 0) {
            DispatchVanillaEffect(p.unit, "ShowText", 1, nullptr, name);
        }
        char text[96];
        wsprintfA(text, "hit_disorder: gave %.60s", id);
        ScourgeKitLog(text);
    }
    if (attached) {
        if (g_character_refresh_abilities) {
            g_character_refresh_abilities(p.unit);
        }
        InterlockedIncrement(&g_passive_cache_generation);
    }
}

void HitDisorderBattleEnd(void* character) {
    if (!character || !g_character_detach_passive) {
        return;
    }
    bool detached = false;
    for (HitDisorderSlot& s : g_hit_disorders) {
        if (s.unit == character && s.battle == g_temp_injury_battle &&
            CharacterGenerationIs(character, s.generation)) {
            g_character_detach_passive(character, &s.slot);
            s.unit = nullptr;
            detached = true;
        }
    }
    if (detached) {
        ScourgeKitLog("hit_disorder: a cat's disorders came off as it left the battle");
    }
}

const SideWoundRule* SideWoundRuleOf(int id) {
    for (int r = 0; r < g_side_wound_rule_count; ++r) {
        if (g_side_wound_rules[r].id == id) {
            return &g_side_wound_rules[r];
        }
    }
    return nullptr;
}

bool ScourgeUnitInanimate(void* unit) {
    const unsigned char* c = static_cast<const unsigned char*>(unit);
    return !c || !IsReadableAddress(c + kCharacterBounceExcludedOffset, 1) || c[kCharacterBounceExcludedOffset];
}

void RunScourgeFollow(std::uintptr_t payload);
bool LastStandDown(void* unit);

void QueueScourgeFollow(const ScourgeFollow& f) {
    const int slot = g_scourge_follow_next;
    g_scourge_follow_next = (slot + 1) % 16;
    ScourgeFollow& p = g_scourge_follow[slot];
    p = f;
    p.battle = ReadBattleKey(f.unit);
    if (!ReadCharacterGeneration(f.unit, &p.generation)) {
        p = {};
    } else if (!QueueGameCallback(f.unit, &RunScourgeFollow, static_cast<std::uintptr_t>(slot))) {
        RunScourgeFollow(static_cast<std::uintptr_t>(slot));
    }
}

void RunCauterize(const ScourgeFollow& f) {
    void* cat = ShieldUnitCatData(f.unit);
    const int total = ScourgeTempInjuryTotal(f.unit);
    TempInjuryCat* e = cat ? FindTempInjuryCat(TempInjuryCatId(cat)) : nullptr;
    if (e && e->battle == g_temp_injury_battle && total > 0) {
        UndoTempInjuries(e, cat, "cauterized: this battle's injuries taken back");
        for (RoundInjury& slot : g_round_injuries) {
            if (slot.unit == f.unit && CharacterGenerationIs(slot.unit, slot.generation)) {
                slot = {};
            }
        }
    }
    BoardPosition at = {};
    void* object = FindCharacterTacticsObject(f.unit);
    if (total > 0 && f.a > 0 && object && ReadTacticsPosition(object, &at)) {
        constexpr int kMaxUnits = 192;
        static void* units[kMaxUnits];
        const int n = CollectBoardUnits(f.unit, units, kMaxUnits);
        for (int i = 0; i < n; ++i) {
            void* u = units[i];
            BoardPosition p = {};
            void* o = u && u != f.unit ? FindCharacterTacticsObject(u) : nullptr;
            if (!o || !ReadTacticsPosition(o, &p) || UnitIsDead(u) || LastStandDown(u) || ScourgeUnitInanimate(u)) {
                continue;
            }
            int x0 = p.x, y0 = p.y, x1 = p.x, y1 = p.y, w = 0, h = 0;
            ReadUnitFootprint(u, &x0, &y0, &x1, &y1, &w, &h);
            if (x1 < x0 || y1 < y0) {
                x0 = x1 = p.x;
                y0 = y1 = p.y;
            }
            if (REAT::Care::Beside(at.x, at.y, x0, y0, x1, y1)) {
                DispatchStatusThroughChain(u, "Burn", total * f.a, f.unit);
            }
        }
    }
    if (f.node && TempInjuryRuleForCat(cat)) {
        DispatchEffectNode(f.unit, "SpecificInjury", f.node);
    }
    char text[96];
    wsprintfA(text, "cauterize: %d injuries burned off", total);
    ScourgeKitLog(text);
}

void RunScourgeFollow(std::uintptr_t payload) {
    const ScourgeFollow f = g_scourge_follow[payload % 16];
    g_scourge_follow[payload % 16] = {};
    if (!f.unit || !CharacterGenerationIs(f.unit, f.generation) || ReadBattleKey(f.unit) != f.battle ||
        UnitIsDead(f.unit) || !FollowUpCharacterAlive(f.unit)) {
        return;
    }
    if (f.kind == 2) {
        const SideWoundRule* r = SideWoundRuleOf(f.a);
        if (r && f.b >= 1 && f.b <= 3 && r->status[f.b - 1][0]) {
            DispatchStatusThroughChain(f.unit, r->status[f.b - 1], r->stacks[f.b - 1], f.other);
            ScourgeKitLog(f.b == 1 ? "side_wound: front" : f.b == 2 ? "side_wound: side" : "side_wound: back");
        }
    } else if (f.kind == 3) {
        RunCauterize(f);
    }
}

void ScourgeKitAfterTrigger(void* ability, void* caster) {
    if (!ability || !caster || !IsReadableAddress(ability, 0x30) || AbilityKeywords(ability)->cauterize <= 0) {
        return;
    }
    const void* gon = IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))
                          ? *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) + 0x28)
                          : nullptr;
    void* node = REAT::Care::CauterizeNode(gon);
    ScourgeFollow f = {};
    f.kind = 3;
    f.unit = caster;
    f.a = AbilityKeywords(ability)->cauterize;
    f.node = GonNodeType(node) ? node : nullptr;
    QueueScourgeFollow(f);
}

LastStandUnit* LastStandOf(void* unit, bool make) {
    void* battle = ReadBattleKey(unit);
    for (LastStandUnit& l : g_last_stand_units) {
        if (l.unit == unit && l.battle == battle && CharacterGenerationIs(unit, l.generation)) {
            return &l;
        }
    }
    if (!make) {
        return nullptr;
    }
    for (LastStandUnit& l : g_last_stand_units) {
        if (!l.unit || !CharacterGenerationIs(l.unit, l.generation) || ReadBattleKey(l.unit) != l.battle) {
            l = {};
            l.unit = unit;
            l.battle = battle;
            if (!ReadCharacterGeneration(unit, &l.generation)) {
                l = {};
                return nullptr;
            }
            return &l;
        }
    }
    return nullptr;
}

bool LastStandDown(void* unit) {
    int health = 1;
    const char* p = static_cast<const char*>(unit);
    return UnitIsDead(unit) || (ReadAt(unit, kCharacterCurrentHealthOffset, &health) && health <= 0) ||
           (IsReadableAddress(p + kCharacterDownedFlag, 1) && p[kCharacterDownedFlag]);
}

void LastStandSet(void* unit, bool on) {
    int have = 0;
    const bool has = ReadLiveStatusStacksByName(unit, g_last_stand_status, &have) && have > 0;
    if (on && !has) {
        DispatchStatusThroughChain(unit, g_last_stand_status, 1, unit);
    } else if (!on && has) {
        const void* gon = g_last_stand_names[0] ? AbilityDefinitionGon(g_last_stand_names) : nullptr;
        void* node = gon ? GetGonFieldValue(gon, "last_stand_status") : nullptr;
        RemoveStatusThroughChain(unit, GonNodeType(node) ? node : nullptr, g_last_stand_status, unit);
    }
}

void LastStandRefresh(void* reference) {
    if (!g_last_stand_passive[0] || !g_last_stand_status[0] || !reference) {
        return;
    }
    void* battle = ReadBattleKey(reference);
    constexpr int kMaxUnits = 192;
    static void* units[kMaxUnits];
    int n = -1;
    for (LastStandUnit& l : g_last_stand_units) {
        if (!l.unit || l.battle != battle || !CharacterGenerationIs(l.unit, l.generation)) {
            continue;
        }
        int have = 0;
        const bool has = ReadLiveStatusStacksByName(l.unit, g_last_stand_status, &have) && have > 0;
        const bool down = LastStandDown(l.unit);
        if (has && down) {
            l.used = true;
            continue;
        }
        if (l.used || down) {
            if (!down) {
                LastStandSet(l.unit, false);
            }
            continue;
        }
        if (n < 0) {
            n = CollectBoardUnits(reference, units, kMaxUnits);
        }
        for (int i = 0; i < n; ++i) {
            void* u = units[i];
            if (!u || u == l.unit || !EscrybaSameTeam(l.unit, u) || l.ally_count >= kMaxLastStandAllies) {
                continue;
            }
            bool known = false;
            for (int a = 0; a < l.ally_count && !known; ++a) {
                known = l.allies[a] == u && CharacterGenerationIs(u, l.ally_generation[a]);
            }
            if (!known && ReadCharacterGeneration(u, &l.ally_generation[l.ally_count])) {
                l.allies[l.ally_count++] = u;
            }
        }
        int others = 0, others_down = 0;
        for (int a = 0; a < l.ally_count; ++a) {
            ++others;
            void* u = l.allies[a];
            const bool gone = !CharacterGenerationIs(u, l.ally_generation[a]) || ReadBattleKey(u) != battle ||
                              !FindCharacterTacticsObject(u);
            others_down += gone || LastStandDown(u) ? 1 : 0;
        }
        const int need = l.tier >= 2 ? (others < 2 ? others : 2) : others;
        LastStandSet(l.unit, others_down >= need);
    }
}

void ScourgeKitTurnBegin(void* unit) {
    if (!unit) {
        return;
    }
    if (g_hit_injury_rule_count > 0) {
        RoundInjuriesTurnBegin(unit);
    }
    if (g_last_stand_passive[0]) {
        int level = 0;
        if (CharacterHasPassive(unit, g_last_stand_passive, &level) && level > 0) {
            if (LastStandUnit* l = LastStandOf(unit, true)) {
                l->tier = level;
            }
        }
        LastStandRefresh(unit);
    }
}

struct ScourgeKitWatch {
    int before;
    bool last_stand_on;
    int all_stats;
    bool injures;
    int dir;
    int disorders;
    void* attacker;
    int side_rule, side;
};

ScourgeKitWatch ScourgeKitHitBefore(void* character, const void* damage_instance) {
    ScourgeKitWatch w = {-1, false, 0, false, 0, 0, nullptr, 0, 0};
    if (!character) {
        return w;
    }
    w.before = ReadHealthPlusShield(character);
    if (LastStandUnit* l = g_last_stand_status[0] ? LastStandOf(character, false) : nullptr) {
        if (l->used && !LastStandDown(character)) {
            LastStandSet(character, false);
        }
        int have = 0;
        w.last_stand_on = ReadLiveStatusStacksByName(character, g_last_stand_status, &have) && have > 0;
        ReadLiveStatusStacksByName(character, "AllStatsUp", &w.all_stats);
    }
    if (damage_instance && IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        const int type = *reinterpret_cast<const int*>(static_cast<const unsigned char*>(damage_instance) +
                                                       kDamageInstanceTypeOffset);
        void* attacker = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(damage_instance) + 0x10);
        if (!attacker) {
            attacker = DamageInstanceAttacker(damage_instance);
        }
        w.injures = type != 3 && type != 5 && attacker && attacker != character;
        if (w.injures && g_dir_injury_rule_count > 0 && DirInjuryRuleForCat(ShieldUnitCatData(character))) {
            w.dir = type == 2 ? 4 : DirInjuryGroupOf(character, attacker);
            if (w.dir == 0) {
                w.dir = 1 + static_cast<int>(NextEvolveRandom() % 3);
            }
        }
        const void* ability = *reinterpret_cast<const void* const*>(
            static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAbilityOffset);
        const unsigned char* c = static_cast<const unsigned char*>(character);
        if (g_hit_disorder_list[0] && w.injures && ability && IsReadableAddress(ability, 0x30) &&
            AbilityKeywords(ability)->hit_disorder > 0 && !EscrybaSameTeam(attacker, character) &&
            IsReadableAddress(c + kCharacterBounceExcludedOffset, 1) && !c[kCharacterBounceExcludedOffset]) {
            w.disorders = AbilityKeywords(ability)->hit_disorder;
        }
        if (w.injures && ability && IsReadableAddress(ability, 0x30) && !ScourgeUnitInanimate(character)) {
            const AbilityKeywordInfo* k = AbilityKeywords(ability);
            w.attacker = attacker;
            if (k->side_wound > 0 && SideWoundRuleOf(k->side_wound)) {
                w.side_rule = k->side_wound;
                w.side = DirInjuryGroupOf(character, attacker);
                if (w.side == 0) {
                    w.side = 1;
                }
            }
        }
    }
    return w;
}

void ScourgeKitHitAfter(void* character, const ScourgeKitWatch& w) {
    const int before = w.before;
    if (before < 0) {
        return;
    }
    if (g_last_stand_passive[0]) {
        int level = 0;
        if (CharacterHasPassive(character, g_last_stand_passive, &level) && level > 0) {
            if (LastStandUnit* l = LastStandOf(character, true)) {
                l->tier = level;
                int all_stats = 0;
                ReadLiveStatusStacksByName(character, "AllStatsUp", &all_stats);
                if (w.last_stand_on && (LastStandDown(character) || all_stats > w.all_stats)) {
                    l->used = true;
                }
            }
        }
    }
    bool round = false;
    void* cat = ShieldUnitCatData(character);
    if (g_hit_injury_rule_count > 0 && w.injures && ReadHealthPlusShield(character) < before && cat &&
        TempInjuryRuleForCat(cat) && HitInjuryTierOf(character, &round) > 0 && !LastStandDown(character)) {
        const int slot = g_hit_injury_pending_next;
        g_hit_injury_pending_next = (slot + 1) % 8;
        HitInjuryPending& p = g_hit_injury_pending[slot];
        p = {};
        p.unit = character;
        p.battle = ReadBattleKey(character);
        p.round = round;
        if (!ReadCharacterGeneration(character, &p.generation)) {
            p = {};
        } else if (!QueueGameCallback(character, &RunHitInjury, static_cast<std::uintptr_t>(slot))) {
            RunHitInjury(static_cast<std::uintptr_t>(slot));
        }
    }
    const DirInjuryRule* dir_rule = w.dir > 0 && w.injures && cat ? DirInjuryRuleForCat(cat) : nullptr;
    if (dir_rule && ReadHealthPlusShield(character) < before && TempInjuryRuleForCat(cat) &&
        !LastStandDown(character) && dir_rule->key_count[w.dir - 1] > 0 &&
        (dir_rule->chance >= 100 || static_cast<int>(NextEvolveRandom() % 100) < dir_rule->chance)) {
        const int group = w.dir - 1;
        const int slot = g_dir_injury_pending_next;
        g_dir_injury_pending_next = (slot + 1) % 8;
        DirInjuryPending& p = g_dir_injury_pending[slot];
        p = {};
        p.unit = character;
        p.battle = ReadBattleKey(character);
        lstrcpynA(p.key, dir_rule->keys[group][NextEvolveRandom() % dir_rule->key_count[group]], sizeof(p.key));
        lstrcpynA(p.names, dir_rule->names, sizeof(p.names));
        if (!ReadCharacterGeneration(character, &p.generation)) {
            p = {};
        } else if (!QueueGameCallback(character, &RunDirInjury, static_cast<std::uintptr_t>(slot))) {
            RunDirInjury(static_cast<std::uintptr_t>(slot));
        }
    }
    const bool landed = ReadHealthPlusShield(character) < before && !LastStandDown(character);
    if (landed && w.side_rule > 0) {
        ScourgeFollow f = {};
        f.kind = 2;
        f.unit = character;
        f.other = w.attacker;
        f.a = w.side_rule;
        f.b = w.side;
        QueueScourgeFollow(f);
    }
    if (w.disorders > 0 && ReadHealthPlusShield(character) < before && !LastStandDown(character)) {
        const int slot = g_hit_disorder_pending_next;
        g_hit_disorder_pending_next = (slot + 1) % 8;
        HitDisorderPending& p = g_hit_disorder_pending[slot];
        p = {};
        p.unit = character;
        p.battle = ReadBattleKey(character);
        p.count = w.disorders;
        if (!ReadCharacterGeneration(character, &p.generation)) {
            p = {};
        } else if (!QueueGameCallback(character, &RunHitDisorder, static_cast<std::uintptr_t>(slot))) {
            RunHitDisorder(static_cast<std::uintptr_t>(slot));
        }
    }
    if (g_last_stand_passive[0]) {
        LastStandRefresh(character);
    }
}
