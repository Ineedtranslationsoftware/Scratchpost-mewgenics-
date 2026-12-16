void __fastcall Hook_CharacterEndMove(void* character, bool flag);

struct HoneyAmbushRule {
    char tag[kIdBufSize];
    char hide[kIdBufSize];
    char reveal[kIdBufSize];
    char tile[24];
    char ability[kIdBufSize];
    int damage;
    bool by_passive;
    bool shove;
};
constexpr int kMaxHoneyAmbushRules = 32;
constexpr int kMaxHoneyAmbushers = 16;
HoneyAmbushRule g_honey_ambush_rules[kMaxHoneyAmbushRules] = {};
int g_honey_ambush_rule_count = 0;

struct HoneyAmbusher {
    void* unit;
    std::uint64_t generation;
    void* battle;
    int rule;
    bool hidden;
    bool under;
    int x;
    int y;
};
HoneyAmbusher g_honey_ambushers[kMaxHoneyAmbushers] = {};
int g_honey_ambusher_count = 0;
int g_honey_under_count = 0;
void* g_honey_ambush_battle = nullptr;

struct HoneyAmbushPending {
    void* ambusher;
    std::uint64_t ambusher_gen;
    void* victim;
    std::uint64_t victim_gen;
    void* battle;
    int rule;
    bool do_attack;
    int x;
    int y;
};
constexpr int kMaxHoneyAmbushPending = 16;
HoneyAmbushPending g_honey_ambush_pending[kMaxHoneyAmbushPending] = {};
int g_honey_ambush_pending_next = 0;

struct WaxalarmRule {
    char tag[kIdBufSize];
    char ability[kIdBufSize];
};
constexpr int kMaxWaxalarmRules = 4;
WaxalarmRule g_waxalarm_rules[kMaxWaxalarmRules] = {};
int g_waxalarm_rule_count = 0;

struct WaxDamageEntry {
    void* unit;
    std::uint64_t generation;
    int total;
};
constexpr int kMaxWaxDamageEntries = 16;
WaxDamageEntry g_wax_damage[kMaxWaxDamageEntries] = {};
void* g_wax_damage_battle = nullptr;

struct WaxMarkPending {
    void* caster;
    std::uint64_t caster_gen;
    void* target;
    std::uint64_t target_gen;
    void* battle;
    char ability[kIdBufSize];
};
constexpr int kMaxWaxMarkPending = 8;
WaxMarkPending g_wax_mark_pending[kMaxWaxMarkPending] = {};
int g_wax_mark_pending_next = 0;

struct StingerArcRule {
    char tag[kIdBufSize];
    char ability[kIdBufSize];
};
constexpr int kMaxStingerArcRules = 4;
StingerArcRule g_stinger_arc_rules[kMaxStingerArcRules] = {};
int g_stinger_arc_rule_count = 0;
void* g_stinger_arc_battle = nullptr;
int g_stinger_arc_round = -1;

struct StingerArcPending {
    void* caster;
    std::uint64_t caster_gen;
    void* victim;
    std::uint64_t victim_gen;
    void* battle;
    char ability[kIdBufSize];
};
constexpr int kMaxStingerArcPending = 16;
StingerArcPending g_stinger_arc_pending[kMaxStingerArcPending] = {};
int g_stinger_arc_pending_next = 0;

volatile LONG g_beehive_extras_logs = 0;

void BeehiveExtrasLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_beehive_extras_logs) <= 120) {
        Log(kOwner, text);
    }
}

void BuildBeehiveExtraRules() {
    g_honey_ambush_rule_count = 0;
    g_waxalarm_rule_count = 0;
    g_stinger_arc_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) {
            continue;
        }
        if (TextEquals(rule.type, "honey_ambush") &&
            g_honey_ambush_rule_count < kMaxHoneyAmbushRules) {
            HoneyAmbushRule& r = g_honey_ambush_rules[g_honey_ambush_rule_count++];
            r = {};
            CopyRuleText(r.tag, kIdBufSize, rule.passive);
            r.by_passive = rule.passive[0] == '@';
            r.damage = RuleArgInt(rule.args, "damage", r.by_passive ? 0 : 6);
            GetRuleArg(rule.args, "hide", r.hide, kIdBufSize);
            GetRuleArg(rule.args, "reveal", r.reveal, kIdBufSize);
            GetRuleArg(rule.args, "tile", r.tile, sizeof(r.tile));
            if (!r.tile[0]) CopyRuleText(r.tile, sizeof(r.tile), "Honey");
            GetRuleArg(rule.args, "ability", r.ability, sizeof(r.ability));
            r.shove = RuleArgBool(rule.args, "shove", true);
        } else if (TextEquals(rule.type, "waxalarm_mark") && g_waxalarm_rule_count < kMaxWaxalarmRules) {
            WaxalarmRule& r = g_waxalarm_rules[g_waxalarm_rule_count];
            r = {};
            CopyRuleText(r.tag, kIdBufSize, rule.passive);
            if (GetRuleArg(rule.args, "ability", r.ability, kIdBufSize) && r.ability[0]) {
                ++g_waxalarm_rule_count;
            }
        } else if (TextEquals(rule.type, "stinger_arc") && g_stinger_arc_rule_count < kMaxStingerArcRules) {
            StingerArcRule& r = g_stinger_arc_rules[g_stinger_arc_rule_count];
            r = {};
            CopyRuleText(r.tag, kIdBufSize, rule.passive);
            if (GetRuleArg(rule.args, "ability", r.ability, kIdBufSize) && r.ability[0]) {
                ++g_stinger_arc_rule_count;
            }
        }
    }
}

bool BeehiveExtraLive(void* unit, std::uint64_t gen) {
    return unit && CharacterGenerationIs(unit, gen) && FollowUpCharacterAlive(unit);
}

HoneyAmbusher* FindHoneyAmbusher(void* unit) {
    if (!unit) {
        return nullptr;
    }
    void* battle = ReadBattleKey(unit);
    for (int i = 0; i < g_honey_ambusher_count; ++i) {
        HoneyAmbusher& a = g_honey_ambushers[i];
        if (a.unit == unit && a.battle == battle && CharacterGenerationIs(unit, a.generation)) {
            return &a;
        }
    }
    return nullptr;
}

bool HoneyAmbushDive(HoneyAmbusher& a) {
    void* tactics = FindCharacterTacticsObject(a.unit);
    BoardPosition p{};
    if (a.under || !tactics || !ReadTacticsPosition(tactics, &p) || p.x < 0 || p.y < 0) {
        return false;
    }
    a.x = p.x;
    a.y = p.y;
    a.hidden = true;
    if (!StomachMove(a.unit, StomachOffMapTile(), false)) {
        BeehiveExtrasLog("honey_ambush: could not go under; hides on the board");
        return false;
    }
    a.under = true;
    ++g_honey_under_count;
    BeehiveExtrasLog("honey_ambush: went under its honey tile");
    return true;
}

bool HoneyAmbushSurface(HoneyAmbusher& a, void* reference) {
    if (!a.under) {
        return true;
    }
    const BoardPosition tile{a.x, a.y};
    if (!reference || FindBlockerAtPosition(reference, tile) ||
        !StomachMove(a.unit, PackBoardPosition(tile), true)) {
        return false;
    }
    a.under = false;
    if (g_honey_under_count > 0) {
        --g_honey_under_count;
    }
    return true;
}

void RegisterHoneyAmbushers(void* reference) {
    if (g_honey_ambush_rule_count <= 0 || !reference) {
        return;
    }
    void* battle = ReadBattleKey(reference);
    if (!battle) {
        return;
    }
    if (battle != g_honey_ambush_battle) {
        g_honey_ambush_battle = battle;
        g_honey_ambusher_count = 0;
        g_honey_under_count = 0;
        MemoryZeroBytes(g_honey_ambushers, sizeof(g_honey_ambushers));
    }
    void* units[192];
    const int n = CollectBoardUnits(reference, units, 192);
    for (int i = 0; i < n && g_honey_ambusher_count < kMaxHoneyAmbushers; ++i) {
        void* u = units[i];
        if (!u || UnitIsDead(u) || FindHoneyAmbusher(u)) {
            continue;
        }
        int matched = -1;
        for (int r = 0; r < g_honey_ambush_rule_count && matched < 0; ++r) {
            const bool hit = g_honey_ambush_rules[r].by_passive
                                 ? CharacterHasPassive(u, g_honey_ambush_rules[r].tag, nullptr)
                                 : UnitHasRingTag(u, g_honey_ambush_rules[r].tag);
            if (hit) {
                matched = r;
            }
        }
        if (matched < 0) {
            continue;
        }
        std::uint64_t gen = 0;
        void* tactics = FindCharacterTacticsObject(u);
        BoardPosition p{};
        if (!tactics || !ReadTacticsPosition(tactics, &p) || !ReadCharacterGeneration(u, &gen)) {
            continue;
        }
        const HoneyAmbushRule& mr = g_honey_ambush_rules[matched];
        if (TextEquals(mr.tile, "Honey") || TextEquals(mr.tile, "HoneyTile")) {
            PlaceHole(u, p.x, p.y, HoneyTileArt(), true, 0);
        } else if (!TextEquals(mr.tile, "none") && mr.tile[0] && g_game_base) {
            void* grid = nullptr;
            if (ReadAt(u, kHoleCharacterGrid, &grid) && grid) {
                auto tile_at = reinterpret_cast<HoleGridTileAtFn>(g_game_base + kHoleGridTileAtRva);
                if (void* ground = tile_at(grid, PackBoardPosition(p), 0)) {
                    ChangeTileByName(ground, mr.tile);
                }
            }
        }
        HoneyAmbusher& a = g_honey_ambushers[g_honey_ambusher_count++];
        a = {u, gen, battle, matched, true, false, p.x, p.y};
        BeehiveExtrasLog("honey_ambush: registered hidden ambusher on honey tile");
        HoneyAmbushDive(a);
    }
}

bool HoneyAmbushShove(void* victim) {
    void* victim_tactics = FindCharacterTacticsObject(victim);
    BoardPosition vpos{};
    int width = 0, height = 0;
    if (!victim_tactics || !ReadTacticsPosition(victim_tactics, &vpos) || !g_original_tactics_move ||
        !ReadTacticsGridSize(victim, &width, &height)) {
        return false;
    }
    static const int kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    BoardPosition best{};
    int choices = 0;
    for (int d = 0; d < 4; ++d) {
        const BoardPosition cand{vpos.x + kDirs[d][0], vpos.y + kDirs[d][1]};
        if (cand.x < 0 || cand.y < 0 || cand.x >= width || cand.y >= height) {
            continue;
        }
        if (!CableCellHasGround(victim, cand.x, cand.y) || FindBlockerAtPosition(victim, cand)) {
            continue;
        }
        ++choices;
        if (NextUnitReactionRandom() % static_cast<std::uint64_t>(choices) == 0) {
            best = cand;
        }
    }
    if (choices <= 0) {
        return false;
    }
    g_original_tactics_move(victim_tactics, PackBoardPosition(best), true, true);
    if (!UnitIsDead(victim)) {
        Hook_CharacterEndMove(victim, true);
    }
    return true;
}

void RunHoneyAmbush(std::uintptr_t payload) {
    HoneyAmbushPending entry = g_honey_ambush_pending[payload % kMaxHoneyAmbushPending];
    g_honey_ambush_pending[payload % kMaxHoneyAmbushPending] = {};
    if (!entry.ambusher || !BeehiveExtraLive(entry.ambusher, entry.ambusher_gen) ||
        ReadBattleKey(entry.ambusher) != entry.battle || entry.rule < 0 ||
        entry.rule >= g_honey_ambush_rule_count) {
        return;
    }
    const HoneyAmbushRule& rule = g_honey_ambush_rules[entry.rule];
    HoneyAmbusher* a = FindHoneyAmbusher(entry.ambusher);
    const BoardPosition tile{entry.x, entry.y};
    const bool victim_ok = entry.do_attack && entry.victim && BeehiveExtraLive(entry.victim, entry.victim_gen) &&
                           ReadBattleKey(entry.victim) == entry.battle;
    if (victim_ok && rule.shove) {
        void* vt = FindCharacterTacticsObject(entry.victim);
        BoardPosition vpos{};
        if (vt && ReadTacticsPosition(vt, &vpos) && vpos.x == tile.x && vpos.y == tile.y) {
            HoneyAmbushShove(entry.victim);
        }
    }
    bool up = true;
    if (a && a->under) {
        up = HoneyAmbushSurface(*a, victim_ok ? entry.victim : entry.ambusher);
        if (!up) {
            a->hidden = true;
            BeehiveExtrasLog("honey_ambush: its tile is taken; stung from below and stayed under");
        }
    }
    if (up && rule.reveal[0]) {
        CastUnitAbilityAt(entry.ambusher, rule.reveal, tile);
    }
    if (victim_ok && rule.ability[0] && BeehiveExtraLive(entry.victim, entry.victim_gen)) {
        void* vt = FindCharacterTacticsObject(entry.victim);
        BoardPosition vpos = tile;
        if (vt) ReadTacticsPosition(vt, &vpos);
        CastUnitAbilityAt(entry.ambusher, rule.ability, vpos);
    }
    if (victim_ok && rule.damage > 0 && BeehiveExtraLive(entry.victim, entry.victim_gen)) {
        DealReflectedDamage(entry.victim, entry.ambusher, rule.damage);
    }
    if (up) {
        BeehiveExtrasLog("honey_ambush: came up out of its honey");
    }
}

void QueueHoneyAmbushReveal(HoneyAmbusher* a, void* victim, bool do_attack) {
    if (!a) {
        return;
    }
    a->hidden = false;
    std::uint64_t vgen = 0;
    if (victim && !ReadCharacterGeneration(victim, &vgen)) {
        victim = nullptr;
    }
    const int slot = g_honey_ambush_pending_next;
    g_honey_ambush_pending_next = (slot + 1) % kMaxHoneyAmbushPending;
    g_honey_ambush_pending[slot] = {a->unit, a->generation, victim, vgen, a->battle, a->rule, do_attack, a->x, a->y};
    if (!QueueGameCallback(a->unit, &RunHoneyAmbush, static_cast<std::uintptr_t>(slot))) {
        RunHoneyAmbush(static_cast<std::uintptr_t>(slot));
    }
}

const void* HoneyAmbushDamageFilter(void* character, const void* damage_instance, unsigned char* copy_out) {
    if (g_honey_ambush_rule_count <= 0 || !character || !damage_instance || !copy_out ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1)) {
        return damage_instance;
    }
    const bool preview = *(static_cast<const unsigned char*>(character) + 0x4C2) != 0;
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    const int type = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceTypeOffset);
    if (amount <= 0 || type == 3 || type == 5) {
        return damage_instance;
    }
    HoneyAmbusher* a = FindHoneyAmbusher(character);
    if (!a || !a->hidden) {
        return damage_instance;
    }
    MemoryCopyBytes(copy_out, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(copy_out + kDamageInstanceAmountOffset) = 0;
    if (!preview) {
        BeehiveExtrasLog("honey_ambush: hidden ambusher negated hit and popped out");
        QueueHoneyAmbushReveal(a, nullptr, false);
    }
    return copy_out;
}

void HoneyAmbushEndMove(void* mover) {
    if (g_honey_ambush_rule_count <= 0 || !mover || UnitIsDead(mover) ||
        !IsReadableAddress(static_cast<const char*>(mover) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(mover) + 0x4C2) != 0) {
        return;
    }
    void* mover_tactics = FindCharacterTacticsObject(mover);
    BoardPosition mpos{};
    int mover_faction = -1;
    if (!mover_tactics || !ReadTacticsPosition(mover_tactics, &mpos) ||
        !ReadAt(mover, kCharacterFactionOffset, &mover_faction)) {
        return;
    }
    void* battle = ReadBattleKey(mover);
    for (int i = 0; i < g_honey_ambusher_count; ++i) {
        HoneyAmbusher& a = g_honey_ambushers[i];
        if (!a.hidden || a.battle != battle || !BeehiveExtraLive(a.unit, a.generation) || a.unit == mover) {
            continue;
        }
        int amb_faction = -1;
        if (!ReadAt(a.unit, kCharacterFactionOffset, &amb_faction) ||
            !CandleFactionsOppose(amb_faction, mover_faction)) {
            continue;
        }
        if (a.x == mpos.x && a.y == mpos.y) {
            QueueHoneyAmbushReveal(&a, mover, true);
            return;
        }
    }
}

void WaxalarmNoteDamage(void* victim, const void* damage_instance) {
    if (g_waxalarm_rule_count <= 0 || !victim || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return;
    }
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    const int type = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceTypeOffset);
    if (amount <= 0 || type == 3 || type == 5) {
        return;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == victim || !WhistlePlayerCat(attacker)) {
        return;
    }
    int af = -1, vf = -1;
    if (!ReadAt(attacker, kCharacterFactionOffset, &af) || !ReadAt(victim, kCharacterFactionOffset, &vf) ||
        !CandleFactionsOppose(af, vf)) {
        return;
    }
    void* battle = ReadBattleKey(victim);
    if (!battle) {
        return;
    }
    if (battle != g_wax_damage_battle) {
        g_wax_damage_battle = battle;
        MemoryZeroBytes(g_wax_damage, sizeof(g_wax_damage));
    }
    std::uint64_t gen = 0;
    if (!ReadCharacterGeneration(attacker, &gen)) {
        return;
    }
    int slot = -1;
    for (int i = 0; i < kMaxWaxDamageEntries; ++i) {
        if (g_wax_damage[i].unit == attacker && g_wax_damage[i].generation == gen) {
            slot = i;
            break;
        }
        if (slot < 0 && !g_wax_damage[i].unit) {
            slot = i;
        }
    }
    if (slot >= 0) {
        g_wax_damage[slot].unit = attacker;
        g_wax_damage[slot].generation = gen;
        g_wax_damage[slot].total += amount;
    }
}

void RunWaxalarmMark(std::uintptr_t payload) {
    WaxMarkPending e = g_wax_mark_pending[payload % kMaxWaxMarkPending];
    g_wax_mark_pending[payload % kMaxWaxMarkPending] = {};
    if (!BeehiveExtraLive(e.caster, e.caster_gen) || !BeehiveExtraLive(e.target, e.target_gen) ||
        ReadBattleKey(e.caster) != e.battle) {
        return;
    }
    void* target_tactics = FindCharacterTacticsObject(e.target);
    BoardPosition pos{};
    if (target_tactics && ReadTacticsPosition(target_tactics, &pos)) {
        CastUnitAbilityAt(e.caster, e.ability, pos);
        BeehiveExtrasLog("waxalarm_mark: marked the highest-damage cat");
    }
}

void WaxalarmTurnBegin(void* character) {
    if (g_waxalarm_rule_count <= 0 || !character || UnitIsDead(character)) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (battle && battle != g_wax_damage_battle) {
        g_wax_damage_battle = battle;
        MemoryZeroBytes(g_wax_damage, sizeof(g_wax_damage));
    }
    int matched = -1;
    for (int r = 0; r < g_waxalarm_rule_count && matched < 0; ++r) {
        if (UnitHasRingTag(character, g_waxalarm_rules[r].tag)) {
            matched = r;
        }
    }
    if (matched < 0) {
        return;
    }
    int my_faction = -1;
    if (!ReadAt(character, kCharacterFactionOffset, &my_faction)) {
        return;
    }
    void* units[192];
    const int n = CollectBoardUnits(character, units, 192);
    void* best = nullptr;
    int best_dmg = -1;
    for (int i = 0; i < n; ++i) {
        void* u = units[i];
        int uf = -1;
        if (!u || u == character || UnitIsDead(u) || !WhistlePlayerCat(u) ||
            !ReadAt(u, kCharacterFactionOffset, &uf) || !CandleFactionsOppose(my_faction, uf)) {
            continue;
        }
        int dmg = 0;
        std::uint64_t ugen = 0;
        if (ReadCharacterGeneration(u, &ugen)) {
            for (int k = 0; k < kMaxWaxDamageEntries; ++k) {
                if (g_wax_damage[k].unit == u && g_wax_damage[k].generation == ugen) {
                    dmg = g_wax_damage[k].total;
                    break;
                }
            }
        }
        if (dmg > best_dmg) {
            best_dmg = dmg;
            best = u;
        }
    }
    std::uint64_t cgen = 0, tgen = 0;
    if (!best || !ReadCharacterGeneration(character, &cgen) || !ReadCharacterGeneration(best, &tgen)) {
        return;
    }
    const int slot = g_wax_mark_pending_next;
    g_wax_mark_pending_next = (slot + 1) % kMaxWaxMarkPending;
    WaxMarkPending& p = g_wax_mark_pending[slot];
    p = {character, cgen, best, tgen, battle, {}};
    CopyRuleText(p.ability, kIdBufSize, g_waxalarm_rules[matched].ability);
    if (!QueueGameCallback(character, &RunWaxalarmMark, static_cast<std::uintptr_t>(slot))) {
        RunWaxalarmMark(static_cast<std::uintptr_t>(slot));
    }
}

bool TileStrictlyBetween(int ax, int ay, int bx, int by, int tx, int ty) {
    if ((tx == ax && ty == ay) || (tx == bx && ty == by)) {
        return false;
    }
    int x0 = ax, y0 = ay;
    const int dx = bx > ax ? bx - ax : ax - bx;
    const int dy = by > ay ? by - ay : ay - by;
    const int sx = ax < bx ? 1 : -1;
    const int sy = ay < by ? 1 : -1;
    int err = dx - dy;
    int guard = 0;
    while (guard++ < 128) {
        if (x0 == tx && y0 == ty) {
            return true;
        }
        if (x0 == bx && y0 == by) {
            break;
        }
        const int e2 = err * 2;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
    return false;
}

void RunStingerArcZap(std::uintptr_t payload) {
    StingerArcPending e = g_stinger_arc_pending[payload % kMaxStingerArcPending];
    g_stinger_arc_pending[payload % kMaxStingerArcPending] = {};
    if (!BeehiveExtraLive(e.caster, e.caster_gen) || !BeehiveExtraLive(e.victim, e.victim_gen) ||
        ReadBattleKey(e.caster) != e.battle) {
        return;
    }
    void* v_tactics = FindCharacterTacticsObject(e.victim);
    BoardPosition pos{};
    if (v_tactics && ReadTacticsPosition(v_tactics, &pos)) {
        CastUnitAbilityAt(e.caster, e.ability, pos);
    }
}

void BeehiveExtrasBeforeTurnBegin(void* character) {
    if (g_stinger_arc_rule_count <= 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    const int round = BattleRound(character);
    if (!battle || round <= 0) {
        return;
    }
    if (battle != g_stinger_arc_battle) {
        g_stinger_arc_battle = battle;
        g_stinger_arc_round = round;
        return;
    }
    if (round <= g_stinger_arc_round) {
        return;
    }
    g_stinger_arc_round = round;
    void* units[192];
    const int n = CollectBoardUnits(character, units, 192);
    for (int r = 0; r < g_stinger_arc_rule_count; ++r) {
        const StingerArcRule& rule = g_stinger_arc_rules[r];
        void* stingers[32];
        BoardPosition spos[32];
        int sc = 0;
        for (int i = 0; i < n && sc < 32; ++i) {
            void* u = units[i];
            void* t = u && !UnitIsDead(u) && UnitHasRingTag(u, rule.tag) ? FindCharacterTacticsObject(u) : nullptr;
            if (t && ReadTacticsPosition(t, &spos[sc])) {
                stingers[sc++] = u;
            }
        }
        if (sc < 2) {
            continue;
        }
        for (int i = 0; i < n; ++i) {
            void* cat = units[i];
            if (!cat || UnitIsDead(cat) || !WhistlePlayerCat(cat)) {
                continue;
            }
            void* ct = FindCharacterTacticsObject(cat);
            BoardPosition cpos{};
            if (!ct || !ReadTacticsPosition(ct, &cpos)) {
                continue;
            }
            void* zapper = nullptr;
            for (int a = 0; a < sc && !zapper; ++a) {
                for (int b = a + 1; b < sc && !zapper; ++b) {
                    if (TileStrictlyBetween(spos[a].x, spos[a].y, spos[b].x, spos[b].y, cpos.x, cpos.y)) {
                        zapper = stingers[a];
                    }
                }
            }
            if (!zapper) {
                continue;
            }
            DispatchStatusThroughChain(cat, "Stun", 1, zapper);
            std::uint64_t zgen = 0, cgen = 0;
            if (ReadCharacterGeneration(zapper, &zgen) && ReadCharacterGeneration(cat, &cgen)) {
                const int slot = g_stinger_arc_pending_next;
                g_stinger_arc_pending_next = (slot + 1) % kMaxStingerArcPending;
                StingerArcPending& p = g_stinger_arc_pending[slot];
                p = {zapper, zgen, cat, cgen, battle, {}};
                CopyRuleText(p.ability, kIdBufSize, rule.ability);
                if (!QueueGameCallback(zapper, &RunStingerArcZap, static_cast<std::uintptr_t>(slot))) {
                    RunStingerArcZap(static_cast<std::uintptr_t>(slot));
                }
            }
            BeehiveExtrasLog("stinger_arc: zapped and stunned a cat between two electric stingers");
        }
    }
}

void BeehiveExtrasTurnBegin(void* character) {
    if (!character) {
        return;
    }
    RegisterHoneyAmbushers(character);
    if (HoneyAmbusher* a = FindHoneyAmbusher(character)) {
        if (!a->hidden && !UnitIsDead(character)) {
            void* tactics = FindCharacterTacticsObject(character);
            BoardPosition p{};
            void* battle = ReadBattleKey(character);
            if (tactics && ReadTacticsPosition(tactics, &p) && battle) {
                HoleRecord* h = FindHole(battle, p.x, p.y);
                if (h && h->honey && HoleStillOurs(*h)) {
                    const HoneyAmbushRule& rule = g_honey_ambush_rules[a->rule];
                    if (rule.hide[0]) {
                        CastUnitAbilityAt(character, rule.hide, p);
                    }
                    HoneyAmbushDive(*a);
                    BeehiveExtrasLog("honey_ambush: ambusher slipped back into its honey tile");
                }
            }
        }
    }
    WaxalarmTurnBegin(character);
}

bool HoneyAmbushSkipsDraw(void* renderer) {
    if (g_honey_under_count <= 0 || !renderer) {
        return false;
    }
    static ULONGLONG checked_tick = 0;
    static bool fight_on = false;
    const ULONGLONG now = GetTickCount64();
    if (now != checked_tick) {
        checked_tick = now;
        fight_on = CombatScreenUp();
    }
    if (!fight_on) {
        return false;
    }
    void* entity = nullptr;
    if (!ReadAt(renderer, 0x18, &entity) || !entity) {
        return false;
    }
    for (int i = 0; i < g_honey_ambusher_count; ++i) {
        const HoneyAmbusher& a = g_honey_ambushers[i];
        void* unit_entity = nullptr;
        if (a.under && a.unit && CharacterGenerationIs(a.unit, a.generation) && ReadAt(a.unit, 0x18, &unit_entity) &&
            unit_entity == entity) {
            return true;
        }
    }
    return false;
}
