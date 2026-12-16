constexpr int kMaxCardRules = 4;
constexpr int kMaxCardRuns = 8;
constexpr int kMaxCardTiles = 32;
constexpr int kMaxCardUnits = 192;

struct CardRule {
    char tag[kIdBufSize];
    char ability[kIdBufSize];
    char status[kIdBufSize];
    char gain[kIdBufSize];
    int gain_stacks;
    int range;
};
struct CardRules {
    CardRule rule[kMaxCardRules];
    int count;
};
CardRules g_card_death = {}, g_card_growth = {}, g_card_copy = {}, g_card_wall = {}, g_card_portal = {},
          g_card_trap = {}, g_card_step = {};
volatile LONG g_card_logs = 0;

void CardEnemyLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_card_logs) <= 80) {
        Log(kOwner, text);
    }
}

void AddCardRule(CardRules* list, const GimmickRule& rule, const char* key) {
    if (list->count >= kMaxCardRules || !rule.passive[0]) {
        return;
    }
    CardRule& r = list->rule[list->count];
    r = {};
    CopyRuleText(r.tag, sizeof(r.tag), rule.passive);
    if (key && (!GetRuleArg(rule.args, key, r.ability, sizeof(r.ability)) || !r.ability[0])) {
        Log(kOwner, "rules: an enemy card rule misses its ability; line ignored");
        return;
    }
    GetRuleArg(rule.args, "wake", r.status, sizeof(r.status));
    r.range = RuleArgInt(rule.args, "range", 2);
    char gain[kIdBufSize] = {};
    if (GetRuleArg(rule.args, "gain", gain, sizeof(gain)) && gain[0]) {
        char* colon = gain;
        while (*colon && *colon != ':') {
            ++colon;
        }
        const char* number = *colon ? colon + 1 : "1";
        ParseSignedInteger(&number, &r.gain_stacks);
        *colon = 0;
        lstrcpynA(r.gain, gain, sizeof(r.gain));
    }
    ++list->count;
}

void BuildCardTitleRules();
void BuildEnemyCardRules() {
    BuildCardTitleRules();
    g_card_death.count = g_card_growth.count = g_card_copy.count = g_card_wall.count = 0;
    g_card_portal.count = g_card_trap.count = g_card_step.count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "death_near")) {
            AddCardRule(&g_card_death, rule, "marker");
        } else if (TextEquals(rule.type, "object_growth")) {
            AddCardRule(&g_card_growth, rule, "spread");
        } else if (TextEquals(rule.type, "copy_seen")) {
            AddCardRule(&g_card_copy, rule, "laser");
        } else if (TextEquals(rule.type, "wall_move")) {
            AddCardRule(&g_card_wall, rule, nullptr);
        } else if (TextEquals(rule.type, "portal_pair")) {
            AddCardRule(&g_card_portal, rule, nullptr);
        } else if (TextEquals(rule.type, "teleport_trap")) {
            AddCardRule(&g_card_trap, rule, "hit");
        } else if (TextEquals(rule.type, "step_spawn")) {
            AddCardRule(&g_card_step, rule, "ability");
        }
    }
}

struct CardUnitRef {
    void* unit;
    void* battle;
    std::uint64_t generation;
};

bool CardRefSet(CardUnitRef* ref, void* unit) {
    *ref = {unit, ReadBattleKey(unit), 0};
    return ref->battle && ReadCharacterGeneration(unit, &ref->generation);
}

bool CardRefIs(const CardUnitRef& ref, void* unit) {
    return unit && ref.unit == unit && CharacterGenerationIs(unit, ref.generation) &&
           ReadBattleKey(unit) == ref.battle;
}

bool CardRefLive(const CardUnitRef& ref) {
    return CardRefIs(ref, ref.unit) && ReactingUnitAlive(ref.unit);
}

int CardSteps(const BoardPosition& a, const BoardPosition& b) {
    return (a.x > b.x ? a.x - b.x : b.x - a.x) + (a.y > b.y ? a.y - b.y : b.y - a.y);
}

bool CardTile(void* unit, BoardPosition* out) {
    void* tactics = unit ? FindCharacterTacticsObject(unit) : nullptr;
    return tactics && ReadTacticsPosition(tactics, out);
}

bool CardIsObject(void* unit) {
    unsigned char inanimate = 0;
    if (!unit || (ReadAt(unit, kCharacterBounceExcludedOffset, &inanimate) && inanimate)) {
        return true;
    }
    const void* gon = BulletUnitData(unit);
    for (int depth = 0; depth < 4 && GonNodeType(gon) == 3; ++depth) {
        const void* properties = GonFieldNode(gon, "properties");
        const void* type = GonNodeType(properties) == 3 && GonHasField(properties, "type")
                               ? GonFieldNode(properties, "type") : nullptr;
        if (type && GonNodeType(type) != 0) {
            return GonListHasText(type, "object") == 1;
        }
        gon = BulletParentData(gon);
    }
    return false;
}

const CardRule* CardRuleForUnit(const CardRules& list, void* unit) {
    for (int i = 0; i < list.count; ++i) {
        if (unit && UnitHasRingTag(unit, list.rule[i].tag)) {
            return &list.rule[i];
        }
    }
    return nullptr;
}

bool CardFoes(void* a, void* b) {
    int fa = -1, fb = -1;
    return a && b && a != b && ReadAt(a, kCharacterFactionOffset, &fa) && ReadAt(b, kCharacterFactionOffset, &fb) &&
           CandleFactionsOppose(fa, fb);
}

bool CardMoveTo(void* unit, const BoardPosition& to) {
    void* object = FindCharacterTacticsObject(unit);
    if (!object || !g_original_tactics_move) {
        return false;
    }
    g_original_tactics_move(object, PackBoardPosition(to), true, true);
    return true;
}

bool CardFreeTileNear(void* reference, const BoardPosition& at, int reach, BoardPosition* out) {
    int best = reach + 1, ties = 0;
    for (int y = at.y - reach; y <= at.y + reach; ++y) {
        for (int x = at.x - reach; x <= at.x + reach; ++x) {
            const BoardPosition p{x, y};
            const int d = CardSteps(at, p);
            if (d == 0 || d > reach || d > best || !DukeTileFree(reference, p)) {
                continue;
            }
            if (d < best) {
                best = d;
                ties = 0;
            }
            ++ties;
            if (NextUnitReactionRandom() % static_cast<std::uint64_t>(ties) == 0) {
                *out = p;
            }
        }
    }
    return best <= reach;
}

struct CardDeathRun {
    CardUnitRef who;
    const CardRule* rule;
};
constexpr int kMaxCardDeaths = 32;
CardDeathRun g_card_death_runs[kMaxCardDeaths] = {};
int g_card_death_next = 0;

void RunCardDeath(std::uintptr_t slot) {
    const CardDeathRun run = g_card_death_runs[slot % kMaxCardDeaths];
    g_card_death_runs[slot % kMaxCardDeaths] = {};
    if (!run.rule || !CardRefLive(run.who)) {
        return;
    }
    const CardRule& r = *run.rule;
    if (r.status[0] && ReadStatusStacks(run.who.unit, r.status) > 0) {
        const void* gon = AbilityDefinitionGon(r.ability);
        void* node = gon && GonHasField(gon, "wake_status") ? GonFieldNode(gon, "wake_status") : nullptr;
        if (node) {
            RemoveStatusThroughChain(run.who.unit, node, r.status, run.who.unit);
            CardEnemyLog("death_near: a death close by woke a unit");
        } else {
            CardEnemyLog("death_near: the marker ability has no wake_status; the unit stays asleep");
        }
        return;
    }
    if (r.gain[0] && r.gain_stacks) {
        DispatchStatusThroughChain(run.who.unit, r.gain, r.gain_stacks, run.who.unit);
        CardEnemyLog("death_near: a death close by made a unit stronger");
    }
}

void CardAlphaOnDie(void* dead);
void EnemyCardsOnUnitDie(void* dead) {
    CardAlphaOnDie(dead);
    BoardPosition at{};
    if (g_card_death.count == 0 || !dead || CardIsObject(dead) || UnitDataHasTag(dead, "pickup") > 0 ||
        !CardTile(dead, &at)) {
        return;
    }
    void* units[kMaxCardUnits];
    const int n = CollectBoardUnits(dead, units, kMaxCardUnits);
    for (int i = 0; i < n; ++i) {
        BoardPosition here{};
        const CardRule* r = units[i] != dead && ReactingUnitAlive(units[i]) ? CardRuleForUnit(g_card_death, units[i])
                                                                            : nullptr;
        if (!r || !CardTile(units[i], &here) || CardSteps(at, here) > r->range) {
            continue;
        }
        const int slot = g_card_death_next;
        g_card_death_next = (slot + 1) % kMaxCardDeaths;
        g_card_death_runs[slot].rule = r;
        if (!CardRefSet(&g_card_death_runs[slot].who, units[i]) ||
            !QueueGameCallback(units[i], &RunCardDeath, static_cast<std::uintptr_t>(slot))) {
            g_card_death_runs[slot] = {};
        }
    }
}

void* CardTaggedAt(void* reference, const char* tag, const BoardPosition& p, void* skip) {
    const void* const* objects = nullptr;
    std::uint32_t count = 0;
    if (!ReadBoardCellObjects(reference, p, &objects, &count)) {
        return nullptr;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        void* unit = nullptr;
        if (ReadTacticsObjectCharacter(objects[i], &unit) && unit && unit != skip && ReactingUnitAlive(unit) &&
            UnitHasRingTag(unit, tag)) {
            return unit;
        }
    }
    return nullptr;
}

bool CardHostObject(void* unit) {
    void* tactics = unit ? FindCharacterTacticsObject(unit) : nullptr;
    return tactics && ReactingUnitAlive(unit) && CardIsObject(unit) &&
           TacticsObjectLayer(tactics) == kTacticsLayerCharacters && UnitDataHasTag(unit, "pickup") <= 0;
}

bool CardOnObject(void* unit) {
    BoardPosition p{};
    const void* const* objects = nullptr;
    std::uint32_t count = 0;
    if (!CardTile(unit, &p) || !ReadBoardCellObjects(unit, p, &objects, &count)) {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        void* other = nullptr;
        if (ReadTacticsObjectCharacter(objects[i], &other) && other != unit && CardHostObject(other)) {
            return true;
        }
    }
    return false;
}

bool CardFreeHost(void* reference, const char* tag, const BoardPosition& at, int reach, BoardPosition* out) {
    void* units[kMaxCardUnits];
    const int n = CollectBoardUnits(reference, units, kMaxCardUnits);
    int best = reach + 1;
    for (int i = 0; i < n; ++i) {
        BoardPosition p{};
        if (CardHostObject(units[i]) && CardTile(units[i], &p) && CardSteps(at, p) < best &&
            !CardTaggedAt(reference, tag, p, nullptr)) {
            best = CardSteps(at, p);
            *out = p;
        }
    }
    return best <= reach;
}

struct CardGrowthRun {
    CardUnitRef who;
    const CardRule* rule;
    int casts;
    int idle;
    bool waiting;
};
CardGrowthRun g_card_growth_runs[kMaxCardTiles] = {};
void* g_card_growth_battle = nullptr;

void RunCardGrowth(std::uintptr_t slot) {
    CardGrowthRun& run = g_card_growth_runs[slot % kMaxCardTiles];
    BoardPosition here{};
    if (!run.rule || !CardRefLive(run.who) || !CardTile(run.who.unit, &here)) {
        run = {};
        return;
    }
    const CardRule& r = *run.rule;
    if (run.waiting) {
        void* units[kMaxCardUnits];
        const int n = CollectBoardUnits(run.who.unit, units, kMaxCardUnits);
        for (int i = 0; i < n && run.waiting; ++i) {
            void* spawner = nullptr;
            BoardPosition host{};
            if (units[i] == run.who.unit || !UnitHasRingTag(units[i], r.tag) || !ReactingUnitAlive(units[i]) ||
                CardOnObject(units[i]) || !ReadAt(units[i], kCharacterSpawnerOffset, &spawner) ||
                spawner != run.who.unit) {
                continue;
            }
            if (CardFreeHost(run.who.unit, r.tag, here, r.range, &host) && CardMoveTo(units[i], host)) {
                CardEnemyLog("object_growth: spread onto another object");
            }
            run.waiting = false;
            run.idle = 0;
        }
    }
    BoardPosition host{}, free_tile{};
    if (run.waiting) {
        if (++run.idle > 4) {
            run = {};
            return;
        }
    } else if (run.casts < kMaxCardTiles && CardFreeHost(run.who.unit, r.tag, here, r.range, &host) &&
               CardFreeTileNear(run.who.unit, host, 6, &free_tile) &&
               ForceCastOwned(run.who.unit, r.ability, free_tile)) {
        ++run.casts;
        run.waiting = true;
    } else {
        run = {};
        return;
    }
    if (!QueueGameCallback(run.who.unit, &RunCardGrowth, slot)) {
        run = {};
    }
}

void CardGrowthTurnBegin(void* character) {
    if (g_card_growth.count == 0) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (battle && battle != g_card_growth_battle) {
        g_card_growth_battle = battle;
        void* units[kMaxCardUnits];
        const int n = CollectBoardUnits(character, units, kMaxCardUnits);
        for (int i = 0; i < n; ++i) {
            const CardRule* r = ReactingUnitAlive(units[i]) ? CardRuleForUnit(g_card_growth, units[i]) : nullptr;
            BoardPosition here{}, host{};
            if (r && !CardOnObject(units[i]) && CardTile(units[i], &here) &&
                CardFreeHost(units[i], r->tag, here, 64, &host)) {
                CardMoveTo(units[i], host);
            }
        }
    }
    const CardRule* rule = ReactingUnitAlive(character) ? CardRuleForUnit(g_card_growth, character) : nullptr;
    if (!rule) {
        return;
    }
    for (const CardGrowthRun& run : g_card_growth_runs) {
        if (run.rule && CardRefIs(run.who, character)) {
            return;
        }
    }
    for (int i = 0; i < kMaxCardTiles; ++i) {
        CardGrowthRun& run = g_card_growth_runs[i];
        if (run.rule && CardRefLive(run.who)) {
            continue;
        }
        run = {};
        run.rule = rule;
        if (!CardRefSet(&run.who, character) ||
            !QueueGameCallback(character, &RunCardGrowth, static_cast<std::uintptr_t>(i))) {
            run = {};
        }
        return;
    }
}

struct CardCopy {
    CardUnitRef who;
    char next[kIdBufSize];
    char now[kIdBufSize];
    bool casting;
    bool fired;
    int waits;
    bool node_made;
    alignas(16) unsigned char node[0xB0];
};
CardCopy g_card_copies[kMaxCardRuns] = {};

void CardCopyFreeNode(CardCopy* c) {
    if (c->node_made) {
        FreeGameString(reinterpret_cast<GameString*>(c->node + 0x68));
        FreeGameString(reinterpret_cast<GameString*>(c->node + 0x88));
        c->node_made = false;
    }
}

bool CardCopyDispatch(CardCopy* c) {
    CardCopyFreeNode(c);
    MemoryZeroBytes(c->node, sizeof(c->node));
    GameString* value = reinterpret_cast<GameString*>(c->node + 0x68);
    GameString* name = reinterpret_cast<GameString*>(c->node + 0x88);
    if (!InitGameString(value, c->now)) {
        return false;
    }
    if (!InitGameString(name, "ForceUseAbility")) {
        FreeGameString(value);
        return false;
    }
    *reinterpret_cast<int*>(c->node + 0xA8) = 1;
    c->node_made = true;
    return DispatchEffectNode(c->who.unit, "ForceUseAbility", c->node);
}

const CardRule* CardCopyRuleOf(void* unit) {
    void* attack = nullptr;
    if (g_card_copy.count == 0 || !unit || !ReadAt(unit, kCharacterMoveAbilityOffset + 8, &attack) || !attack) {
        return nullptr;
    }
    for (int i = 0; i < g_card_copy.count; ++i) {
        if (AbilityHasId(attack, g_card_copy.rule[i].tag)) {
            return &g_card_copy.rule[i];
        }
    }
    return nullptr;
}

CardCopy* CardCopyState(void* unit, bool create) {
    for (CardCopy& c : g_card_copies) {
        if (CardRefIs(c.who, unit)) {
            return &c;
        }
    }
    for (CardCopy& c : g_card_copies) {
        if (create && !CardRefLive(c.who)) {
            c.next[0] = c.now[0] = 0;
            c.casting = c.fired = false;
            c.waits = 0;
            return CardRefSet(&c.who, unit) ? &c : nullptr;
        }
    }
    return nullptr;
}

bool CardCopyable(void* ability, void* caster) {
    void* move = nullptr;
    void* attack = nullptr;
    if (!ReadAt(caster, kCharacterMoveAbilityOffset, &move) ||
        !ReadAt(caster, kCharacterMoveAbilityOffset + 8, &attack) || ability == move || AbilityIsTeleport(ability)) {
        return false;
    }
    bool owned = ability == attack;
    std::uint32_t count = 0;
    void* const* spells = nullptr;
    if (!owned && ReadAt(caster, kCharacterSpellCountOffset, &count) &&
        ReadAt(caster, kCharacterSpellListOffset, &spells) && spells && count <= 64 &&
        IsReadableAddress(spells, count * sizeof(void*))) {
        for (std::uint32_t i = 0; i < count && !owned; ++i) {
            owned = spells[i] == ability;
        }
    }
    const void* gon = nullptr;
    if (!owned || !ReadAt(ability, 0x28, &gon) || !gon) {
        return false;
    }
    const void* tags = GonHasField(gon, "tags") ? GonFieldNode(gon, "tags") : nullptr;
    return !tags || GonListHasText(tags, "noncopyable") != 1;
}

bool CardSees(void* watcher, void* seen) {
    BoardPosition a{}, b{};
    int width = 0, height = 0;
    if (!CardTile(watcher, &a) || !CardTile(seen, &b) || !ReadTacticsGridSize(watcher, &width, &height) ||
        width <= 0 || height <= 0 || width > kSceneSide || height > kSceneSide) {
        return false;
    }
    static unsigned char blocks[kSceneSide * kSceneSide];
    LosBuildBlocks(watcher, width, height, blocks);
    return VisionLine(blocks, width, a.x, a.y, b.x, b.y);
}

void CardLaser(const CardCopy& c) {
    BoardPosition here{};
    int fx = 0, fy = 0, width = 0, height = 0;
    const CardRule* r = CardCopyRuleOf(c.who.unit);
    void* tactics = FindCharacterTacticsObject(c.who.unit);
    if (!r || !tactics || !ReadTacticsPosition(tactics, &here) || !ReadTacticsObjectFacingVector(tactics, &fx, &fy) ||
        !ReadTacticsGridSize(c.who.unit, &width, &height)) {
        return;
    }
    const BoardPosition facing{fx, fy};
    const BoardPosition at{here.x + fx, here.y + fy};
    if (at.x >= 0 && at.y >= 0 && at.x < width && at.y < height) {
        ForceCastOwned(c.who.unit, r->ability, at, &facing);
    }
}

void RunCardCopy(std::uintptr_t slot) {
    CardCopy& c = g_card_copies[slot % kMaxCardRuns];
    if (!c.casting) {
        return;
    }
    if (!CardRefLive(c.who) || c.fired) {
        c.casting = false;
        return;
    }
    if (c.waits == 0 ? (!c.now[0] || !CardCopyDispatch(&c)) : c.waits > 4) {
        c.casting = false;
        CardLaser(c);
        return;
    }
    ++c.waits;
    if (!QueueGameCallback(c.who.unit, &RunCardCopy, slot)) {
        c.casting = false;
    }
}

bool CardCopyAim(void* ability, void* caster, void* turn_action) {
    const void* gon = nullptr;
    char* action = static_cast<char*>(turn_action);
    if (!ReadAt(ability, 0x28, &gon) || !gon || !IsWritableAddress(action + 0x10, 16)) {
        return false;
    }
    const void* target = GonHasField(gon, "target") ? GonFieldNode(gon, "target") : nullptr;
    char mode[32] = {};
    if (target && GonHasField(target, "target_mode") &&
        ReadGonFieldString(target, "target_mode", mode, sizeof(mode)) && TextEquals(mode, "none")) {
        return true;
    }
    BoardPosition here{};
    if (!g_original_ability_target_build || !CardTile(caster, &here) ||
        !g_original_ability_target_build(ability, false, false)) {
        return false;
    }
    const char* list = static_cast<const char*>(ability) + kAbilityTargetListOffset;
    if (!IsReadableAddress(list, 16)) {
        return false;
    }
    const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(list + 4);
    const std::uint64_t* tiles = *reinterpret_cast<const std::uint64_t* const*>(list + 8);
    if (!tiles || count == 0 || count > 4096 || !IsReadableAddress(tiles, count * sizeof(std::uint64_t))) {
        return false;
    }
    const void* damage = GonHasField(gon, "damage_instance") ? GonFieldNode(gon, "damage_instance") : nullptr;
    BoardPosition goals[kMaxCardTiles];
    int goal_count = 0;
    if (damage && GonHasField(damage, "heal")) {
        goals[goal_count++] = here;
    } else {
        void* units[kMaxCardUnits];
        const int n = CollectBoardUnits(caster, units, kMaxCardUnits);
        for (int i = 0; i < n && goal_count < kMaxCardTiles; ++i) {
            if (CardFoes(caster, units[i]) && ReactingUnitAlive(units[i]) && !CardIsObject(units[i]) &&
                CardTile(units[i], &goals[goal_count])) {
                ++goal_count;
            }
        }
    }
    int best = 1 << 30, ties = 0;
    BoardPosition pick{};
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p{};
        if (!ReadBoardPosition(tiles[i], &p)) {
            continue;
        }
        for (int g = 0; g < goal_count; ++g) {
            const int d = CardSteps(p, goals[g]);
            if (d > best) {
                continue;
            }
            if (d < best) {
                best = d;
                ties = 0;
            }
            ++ties;
            if (NextUnitReactionRandom() % static_cast<std::uint64_t>(ties) == 0) {
                pick = p;
            }
        }
    }
    if (ties == 0) {
        return false;
    }
    const int dx = pick.x - here.x, dy = pick.y - here.y;
    if (dx || dy) {
        BoardPosition facing{};
        if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) {
            facing.x = dx < 0 ? -1 : 1;
        } else {
            facing.y = dy < 0 ? -1 : 1;
        }
        *reinterpret_cast<std::uint64_t*>(action + 0x18) = PackBoardPosition(facing);
    }
    *reinterpret_cast<std::uint64_t*>(action + 0x10) = PackBoardPosition(pick);
    return true;
}

struct CardTrapRun {
    CardUnitRef owner;
    CardUnitRef victim;
    const CardRule* rule;
};
CardTrapRun g_card_traps[kMaxCardRuns] = {};
int g_card_trap_next = 0;

void RunCardTrap(std::uintptr_t slot) {
    const CardTrapRun run = g_card_traps[slot % kMaxCardRuns];
    g_card_traps[slot % kMaxCardRuns] = {};
    BoardPosition a{}, b{};
    if (run.rule && CardRefLive(run.owner) && CardRefLive(run.victim) && CardTile(run.owner.unit, &a) &&
        CardTile(run.victim.unit, &b) && CardSteps(a, b) == 1) {
        ForceCastOwned(run.owner.unit, run.rule->ability, b);
    }
}

void CardTrapOnTrigger(void* ability, void* caster, void* turn_action) {
    BoardPosition here{};
    char* action = static_cast<char*>(turn_action);
    if (g_card_trap.count == 0 || !AbilityIsTeleport(ability) ||
        !IsWritableAddress(action + 0x10, sizeof(std::uint64_t)) || !CardTile(caster, &here)) {
        return;
    }
    void* units[kMaxCardUnits];
    const int n = CollectBoardUnits(caster, units, kMaxCardUnits);
    void* owner = nullptr;
    const CardRule* rule = nullptr;
    BoardPosition land{};
    int best = 1 << 30;
    for (int i = 0; i < n; ++i) {
        BoardPosition at{}, spot{};
        const CardRule* r = CardFoes(caster, units[i]) && ReactingUnitAlive(units[i])
                                ? CardRuleForUnit(g_card_trap, units[i]) : nullptr;
        if (!r || !CardTile(units[i], &at) || CardSteps(here, at) >= best) {
            continue;
        }
        if (CardSteps(here, at) == 1) {
            spot = here;
        } else if (!CardFreeTileNear(caster, at, 1, &spot)) {
            continue;
        }
        best = CardSteps(here, at);
        owner = units[i];
        rule = r;
        land = spot;
    }
    if (!owner) {
        return;
    }
    *reinterpret_cast<std::uint64_t*>(action + 0x10) = PackBoardPosition(land);
    const int slot = g_card_trap_next;
    g_card_trap_next = (slot + 1) % kMaxCardRuns;
    g_card_traps[slot].rule = rule;
    if (!CardRefSet(&g_card_traps[slot].owner, owner) || !CardRefSet(&g_card_traps[slot].victim, caster) ||
        !QueueGameCallback(owner, &RunCardTrap, static_cast<std::uintptr_t>(slot))) {
        g_card_traps[slot] = {};
    }
    CardEnemyLog("teleport_trap: a teleport was pulled next to its owner");
}

bool EnemyCardsOnTrigger(void* ability, void* caster, void* turn_action) {
    if ((g_card_copy.count == 0 && g_card_trap.count == 0) || !ability || !caster || !turn_action) {
        return true;
    }
    CardTrapOnTrigger(ability, caster, turn_action);
    if (g_card_copy.count == 0) {
        return true;
    }
    if (const CardRule* rule = CardCopyRuleOf(caster)) {
        CardCopy* c = CardCopyState(caster, true);
        if (c && !c->casting && AbilityHasId(ability, rule->tag)) {
            c->casting = true;
            c->fired = false;
            c->waits = 0;
            if (!QueueGameCallback(caster, &RunCardCopy, static_cast<std::uintptr_t>(c - g_card_copies))) {
                c->casting = false;
            }
        } else if (c && c->casting && !c->fired && c->now[0] && AbilityHasId(ability, c->now)) {
            if (!CardCopyAim(ability, caster, turn_action)) {
                CardEnemyLog("copy_seen: nothing to aim the copied spell at");
                return false;
            }
            c->fired = true;
            CardEnemyLog("copy_seen: a copied spell went off");
        }
        return true;
    }
    char id[kIdBufSize] = {};
    if (caster != g_current_turn_character || !CardCopyable(ability, caster) ||
        !AbilityIdText(ability, id, sizeof(id))) {
        return true;
    }
    void* units[kMaxCardUnits];
    const int n = CollectBoardUnits(caster, units, kMaxCardUnits);
    for (int i = 0; i < n; ++i) {
        if (!CardFoes(caster, units[i]) || !ReactingUnitAlive(units[i]) || !CardCopyRuleOf(units[i]) ||
            ReadStatusStacks(units[i], "Blind") > 0 || !CardSees(units[i], caster)) {
            continue;
        }
        if (CardCopy* c = CardCopyState(units[i], true)) {
            lstrcpynA(c->next, id, sizeof(c->next));
        }
    }
    return true;
}

bool EnemyCardsTargetAllowed(void* ability, std::uint64_t target) {
    for (int i = 0; i < g_card_copy.count; ++i) {
        if (AbilityHasId(ability, g_card_copy.rule[i].tag)) {
            const CardCopy* c = CardCopyState(AbilityCaster(ability), false);
            return c && c->now[0];
        }
    }
    for (int i = 0; i < g_card_wall.count; ++i) {
        if (!AbilityHasId(ability, g_card_wall.rule[i].tag)) {
            continue;
        }
        void* caster = AbilityCaster(ability);
        BoardPosition p{};
        int w = 0, h = 0;
        if (!caster || !ReadBoardPosition(target, &p) || !ReadTacticsGridSize(caster, &w, &h)) {
            return true;
        }
        return BlitzBlocked(caster, p.x - 1, p.y, w, h) || BlitzBlocked(caster, p.x + 1, p.y, w, h) ||
               BlitzBlocked(caster, p.x, p.y - 1, w, h) || BlitzBlocked(caster, p.x, p.y + 1, w, h);
    }
    return true;
}

struct CardWalk {
    CardUnitRef who;
    const CardRule* rule;
    BoardPosition last;
    BoardPosition tiles[kMaxCardTiles];
    int count;
    int next;
    bool queued;
};
CardWalk g_card_walks[kMaxCardRuns] = {};
CardUnitRef g_card_portal_runs[kMaxCardRuns] = {};
int g_card_portal_next = 0;

void RunCardPortal(std::uintptr_t slot) {
    const CardUnitRef who = g_card_portal_runs[slot % kMaxCardRuns];
    g_card_portal_runs[slot % kMaxCardRuns] = {};
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0, width = 0, height = 0;
    if (!CardRefLive(who) || !ReadUnitFootprint(who.unit, &x0, &y0, &x1, &y1, &width, &height) || x0 != x1 ||
        y0 != y1) {
        return;
    }
    for (int r = 0; r < g_card_portal.count; ++r) {
        const char* tag = g_card_portal.rule[r].tag;
        void* in = CardTaggedAt(who.unit, tag, BoardPosition{x0, y0}, who.unit);
        if (!in) {
            continue;
        }
        void* units[kMaxCardUnits];
        const int n = CollectBoardUnits(who.unit, units, kMaxCardUnits);
        BoardPosition out{};
        int found = 0;
        for (int i = 0; i < n; ++i) {
            BoardPosition p{};
            if (units[i] == in || !ReactingUnitAlive(units[i]) || !UnitHasRingTag(units[i], tag) ||
                !CardTile(units[i], &p) || !DukeTileFree(who.unit, p)) {
                continue;
            }
            ++found;
            if (NextUnitReactionRandom() % static_cast<std::uint64_t>(found) == 0) {
                out = p;
            }
        }
        if (found && CardMoveTo(who.unit, out)) {
            CardEnemyLog("portal_pair: a unit went through a portal");
        }
        return;
    }
}

void RunCardStepSpawn(std::uintptr_t slot) {
    CardWalk& w = g_card_walks[slot % kMaxCardRuns];
    if (!w.queued) {
        return;
    }
    if (w.rule && CardRefLive(w.who)) {
        while (w.next < w.count) {
            const BoardPosition p = w.tiles[w.next++];
            if (DukeTileFree(w.who.unit, p) && ForceCastOwned(w.who.unit, w.rule->ability, p)) {
                if (QueueGameCallback(w.who.unit, &RunCardStepSpawn, slot)) {
                    return;
                }
                break;
            }
        }
    }
    w = {};
}

bool EnemyCardsStepWatch(void* step) {
    const char* bytes = static_cast<const char*>(step);
    if ((g_card_portal.count == 0 && g_card_step.count == 0) || !step ||
        !IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) ||
        *reinterpret_cast<const int*>(bytes) != kAnimTypeMove || bytes[kAnimNoMoveOffset] != 0 ||
        bytes[kAnimDoneOffset] != 0) {
        return false;
    }
    void* unit = *reinterpret_cast<void* const*>(bytes + kAnimCharacterOffset);
    const CardRule* rule = g_card_step.count && unit && ReactingUnitAlive(unit) ? CardRuleForUnit(g_card_step, unit)
                                                                               : nullptr;
    if (!rule) {
        return true;
    }
    for (const CardWalk& w : g_card_walks) {
        if (w.rule && CardRefIs(w.who, unit)) {
            return true;
        }
    }
    for (CardWalk& w : g_card_walks) {
        if (w.rule && CardRefLive(w.who)) {
            continue;
        }
        w = {};
        if (CardRefSet(&w.who, unit) && CardTile(unit, &w.last)) {
            w.rule = rule;
        } else {
            w = {};
        }
        break;
    }
    return true;
}

void EnemyCardsAfterStep(void* step) {
    const char* bytes = static_cast<const char*>(step);
    if (!IsReadableAddress(bytes, kAnimCharacterOffset + sizeof(void*)) || bytes[kAnimDoneOffset] == 0) {
        return;
    }
    void* unit = *reinterpret_cast<void* const*>(bytes + kAnimCharacterOffset);
    BoardPosition here{};
    if (!unit || !ReactingUnitAlive(unit) || !CardTile(unit, &here)) {
        return;
    }
    for (int i = 0; i < kMaxCardRuns; ++i) {
        CardWalk& w = g_card_walks[i];
        if (!w.rule || !CardRefIs(w.who, unit) || (w.last.x == here.x && w.last.y == here.y) ||
            w.count >= kMaxCardTiles) {
            continue;
        }
        w.tiles[w.count++] = w.last;
        w.last = here;
        if (!w.queued) {
            w.queued = true;
            if (!QueueGameCallback(unit, &RunCardStepSpawn, static_cast<std::uintptr_t>(i))) {
                w = {};
            }
        }
    }
    for (int r = 0; r < g_card_portal.count; ++r) {
        if (!CardTaggedAt(unit, g_card_portal.rule[r].tag, here, unit)) {
            continue;
        }
        for (const CardUnitRef& waiting : g_card_portal_runs) {
            if (CardRefIs(waiting, unit)) {
                return;
            }
        }
        const int slot = g_card_portal_next;
        g_card_portal_next = (slot + 1) % kMaxCardRuns;
        if (!CardRefSet(&g_card_portal_runs[slot], unit) ||
            !QueueGameCallback(unit, &RunCardPortal, static_cast<std::uintptr_t>(slot))) {
            g_card_portal_runs[slot] = {};
        }
        return;
    }
}

struct CardAlphaRule {
    char tag[kIdBufSize];
    char claim[kIdBufSize];
};
CardAlphaRule g_card_alpha = {};
CardUnitRef g_card_alpha_runs[kMaxCardRuns * 2] = {};
int g_card_alpha_next = 0;
constexpr const char* kCardAlphaStatus = "AlphaCat";

void RunCardAlpha(std::uintptr_t slot) {
    const CardUnitRef who = g_card_alpha_runs[slot % (kMaxCardRuns * 2)];
    g_card_alpha_runs[slot % (kMaxCardRuns * 2)] = {};
    BoardPosition at{};
    if (!CardRefLive(who) || !CardTile(who.unit, &at)) {
        return;
    }
    if (slot % 2 == 0) {
        ForceCastOwned(who.unit, g_card_alpha.claim, at);
        CardEnemyLog("alpha_claim: the unit claims the title");
        return;
    }
    const void* gon = AbilityDefinitionGon(g_card_alpha.claim);
    void* node = gon && GonHasField(gon, "wake_status") ? GonFieldNode(gon, "wake_status") : nullptr;
    if (node && FindLiveStatusByName(who.unit, kCardAlphaStatus)) {
        RemoveStatusThroughChain(who.unit, node, kCardAlphaStatus, who.unit);
        CardEnemyLog("alpha_claim: an ally died, the title is gone");
    }
}

void CardAlphaQueue(void* unit, int drop) {
    const int slot = g_card_alpha_next * 2 + drop;
    g_card_alpha_next = (g_card_alpha_next + 1) % kMaxCardRuns;
    if (!CardRefSet(&g_card_alpha_runs[slot], unit) ||
        !QueueGameCallback(unit, &RunCardAlpha, static_cast<std::uintptr_t>(slot))) {
        g_card_alpha_runs[slot] = {};
    }
}

void CardAlphaTurnBegin(void* character) {
    if (!g_card_alpha.tag[0] || !ReactingUnitAlive(character) || !UnitHasRingTag(character, g_card_alpha.tag)) {
        return;
    }
    void* units[kMaxCardUnits];
    const int n = CollectBoardUnits(character, units, kMaxCardUnits);
    for (int i = 0; i < n; ++i) {
        if (CardFoes(character, units[i]) && ReactingUnitAlive(units[i]) &&
            FindLiveStatusByName(units[i], kCardAlphaStatus)) {
            return;
        }
    }
    CardAlphaQueue(character, 0);
}

void CardAlphaOnDie(void* dead) {
    int side = -1;
    if (!g_card_alpha.tag[0] || !dead || CardIsObject(dead) || !ReadAt(dead, kCharacterFactionOffset, &side)) {
        return;
    }
    void* units[kMaxCardUnits];
    const int n = CollectBoardUnits(dead, units, kMaxCardUnits);
    for (int i = 0; i < n; ++i) {
        int mine = -1;
        if (units[i] != dead && ReactingUnitAlive(units[i]) && UnitHasRingTag(units[i], g_card_alpha.tag) &&
            ReadAt(units[i], kCharacterFactionOffset, &mine) && mine == side &&
            FindLiveStatusByName(units[i], kCardAlphaStatus)) {
            CardAlphaQueue(units[i], 1);
        }
    }
}

struct CardCountRule {
    char tag[kIdBufSize];
    int dodge_each;
    int crit_each;
};
struct CardCounted {
    CardUnitRef who;
    int dodge;
    int crit;
};
CardCountRule g_card_counts = {};
CardCounted g_card_counted[32] = {};
CardUnitRef g_card_count_run = {};

CardCounted* CardCountedOf(void* unit) {
    CardCounted* open = nullptr;
    for (CardCounted& c : g_card_counted) {
        if (CardRefIs(c.who, unit)) {
            return &c;
        }
        if (!open && (!c.who.unit || ReadBattleKey(unit) != c.who.battle || !CardRefLive(c.who))) {
            open = &c;
        }
    }
    if (open) {
        *open = {};
        if (!CardRefSet(&open->who, unit)) {
            *open = {};
            return nullptr;
        }
    }
    return open;
}

void RunCardCounts(std::uintptr_t) {
    const CardUnitRef who = g_card_count_run;
    g_card_count_run = {};
    if (!CardRefLive(who)) {
        return;
    }
    void* units[kMaxCardUnits];
    const int n = CollectBoardUnits(who.unit, units, kMaxCardUnits);
    for (int i = 0; i < n; ++i) {
        void* me = units[i];
        int side = -1;
        if (!ReactingUnitAlive(me) || !UnitHasRingTag(me, g_card_counts.tag) ||
            !ReadAt(me, kCharacterFactionOffset, &side)) {
            continue;
        }
        CardCounted* had = CardCountedOf(me);
        if (!had) {
            continue;
        }
        int debuffs = 0, foes = 0;
        for (int k = 0; k < n; ++k) {
            int other = -1;
            if (units[k] == me || !ReactingUnitAlive(units[k]) || CardIsObject(units[k]) ||
                UnitDataHasTag(units[k], "pickup") > 0 || !ReadAt(units[k], kCharacterFactionOffset, &other)) {
                continue;
            }
            if (other == side) {
                debuffs += ComputeWickedBlowBonus(units[k], false, 1, false);
            } else if (CardFoes(me, units[k])) {
                ++foes;
            }
        }
        const int dodge = debuffs * g_card_counts.dodge_each, crit = foes * g_card_counts.crit_each;
        if (dodge != had->dodge) {
            DispatchStatusThroughChain(me, "DodgeChance_Status", dodge - had->dodge, me);
            had->dodge = dodge;
        }
        if (crit != had->crit) {
            DispatchStatusThroughChain(me, "CritChanceUp", crit - had->crit, me);
            had->crit = crit;
        }
    }
}

void CardCountsTurnBegin(void* character) {
    if (g_card_counts.tag[0] && !CardRefLive(g_card_count_run) && CardRefSet(&g_card_count_run, character) &&
        !QueueGameCallback(character, &RunCardCounts, 0)) {
        g_card_count_run = {};
    }
}

void BuildCardTitleRules() {
    g_card_alpha = {};
    g_card_counts = {};
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "alpha_claim")) {
            if (GetRuleArg(rule.args, "claim", g_card_alpha.claim, sizeof(g_card_alpha.claim)) && g_card_alpha.claim[0]) {
                CopyRuleText(g_card_alpha.tag, sizeof(g_card_alpha.tag), rule.passive);
            }
        } else if (TextEquals(rule.type, "live_counts")) {
            CopyRuleText(g_card_counts.tag, sizeof(g_card_counts.tag), rule.passive);
            g_card_counts.dodge_each = RuleArgInt(rule.args, "dodge_per_debuff", 1);
            g_card_counts.crit_each = RuleArgInt(rule.args, "crit_per_foe", 1);
        }
    }
}

void EnemyCardsTurnBegin(void* character) {
    if (!character) {
        return;
    }
    CardGrowthTurnBegin(character);
    CardAlphaTurnBegin(character);
    CardCountsTurnBegin(character);
    for (CardWalk& w : g_card_walks) {
        if (w.rule && !w.queued && CardRefIs(w.who, character)) {
            w = {};
        }
    }
    if (CardCopyRuleOf(character)) {
        if (CardCopy* c = CardCopyState(character, true)) {
            lstrcpynA(c->now, c->next, sizeof(c->now));
            c->next[0] = 0;
            c->casting = false;
        }
    }
}
