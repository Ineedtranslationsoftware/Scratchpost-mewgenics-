constexpr int kMaxCarriedBombMoves = 12;
constexpr int kMaxCarriedBombPending = 8;

struct CarriedBombRule {
    char owner[kIdBufSize];
    char object[kIdBufSize];
    char grab[kIdBufSize];
    char drop[kIdBufSize];
    char moves[kMaxCarriedBombMoves][kIdBufSize];
    int move_count;
    int first_more;
    int more_under;
    int double_under;
    char solo[kIdBufSize];
    char side[kIdBufSize];
    char side_push[kIdBufSize];
    int slip;
    int speed;
    char shove[kIdBufSize];
    char rally[kIdBufSize];
    char helper[kIdBufSize];
    char pass[kIdBufSize];
    int pass_steps;
    int chase_damage;
};
CarriedBombRule g_bomb_rule = {};
bool g_bomb_on = false;

enum { kBombCastMove, kBombCastSides, kBombCastRally };
struct CarriedBombPending {
    int kind;
    int move;
    int axis;
};

struct CarriedBombState {
    void* battle;
    int scans;
    void* owner;
    std::uint64_t owner_generation;
    const void* owner_data;
    void* object;
    std::uint64_t object_generation;
    int pick[2];
    int axis[2];
    void* ability[2];
    const void* ability_gon[2];
    int last;
    bool window;
    bool slipping;
    unsigned slip_turn;
    BoardPosition fire_at;
    CarriedBombPending pending[kMaxCarriedBombPending];
    int pending_count;
    int knocks;
    int steps;
    BoardPosition seen_at;
    bool seen;
    void* shoved;
    std::uint64_t shoved_generation;
    void* helper;
    std::uint64_t helper_generation;
};
CarriedBombState g_bomb = {};
volatile LONG g_bomb_logs = 0;

void __fastcall Hook_CharacterEndMove(void* character, bool flag);

void BombLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_bomb_logs) <= 160) {
        Log(kOwner, text);
    }
}

void BuildCarriedBombRules() {
    g_bomb_on = false;
    g_bomb_rule = {};
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "carried_bomb")) {
            continue;
        }
        if (g_bomb_on) {
            Log(kOwner, "rules: only one carried_bomb line is used, the rest are ignored");
            break;
        }
        CarriedBombRule& out = g_bomb_rule;
        CopyRuleText(out.owner, sizeof(out.owner), rule.passive);
        GetRuleArg(rule.args, "object", out.object, sizeof(out.object));
        GetRuleArg(rule.args, "grab", out.grab, sizeof(out.grab));
        GetRuleArg(rule.args, "drop", out.drop, sizeof(out.drop));
        char text[768] = {};
        if (GetRuleArg(rule.args, "moves", text, sizeof(text))) {
            out.move_count = SplitRuleList(text, out.moves, kMaxCarriedBombMoves);
        }
        out.first_more = out.move_count;
        if (GetRuleArg(rule.args, "more", text, sizeof(text))) {
            out.move_count += SplitRuleList(text, out.moves + out.move_count, kMaxCarriedBombMoves - out.move_count);
        }
        out.more_under = RuleArgInt(rule.args, "more_under", 0);
        out.double_under = RuleArgInt(rule.args, "double_under", 0);
        GetRuleArg(rule.args, "solo", out.solo, sizeof(out.solo));
        GetRuleArg(rule.args, "side", out.side, sizeof(out.side));
        GetRuleArg(rule.args, "side_push", out.side_push, sizeof(out.side_push));
        out.slip = RuleArgInt(rule.args, "slip", 6);
        out.speed = RuleArgInt(rule.args, "speed", 1);
        GetRuleArg(rule.args, "shove", out.shove, sizeof(out.shove));
        GetRuleArg(rule.args, "rally", out.rally, sizeof(out.rally));
        GetRuleArg(rule.args, "helper", out.helper, sizeof(out.helper));
        GetRuleArg(rule.args, "pass", out.pass, sizeof(out.pass));
        out.pass_steps = RuleArgInt(rule.args, "pass_steps", 3);
        out.chase_damage = RuleArgInt(rule.args, "chase_damage", 100);
        if (out.chase_damage < 0 || out.chase_damage > 100) {
            out.chase_damage = 100;
        }
        if (!out.owner[0] || !out.object[0] || !out.grab[0] || !out.drop[0] || out.first_more <= 0 ||
            out.slip < 1 || out.slip > 30 || out.speed < 1 || out.speed > 8 || out.pass_steps < 1 ||
            out.pass_steps > 10) {
            Log(kOwner, "rules: carried_bomb needs object=, grab=, drop= and moves=; line ignored");
            g_bomb_rule = {};
            continue;
        }
        g_bomb_on = true;
    }
}

bool BombLive(void* unit, std::uint64_t generation) {
    return unit && CharacterGenerationIs(unit, generation) && !UnitIsDead(unit);
}

bool BombOwnerLive() {
    return BombLive(g_bomb.owner, g_bomb.owner_generation);
}

bool BombObjectLive() {
    return BombLive(g_bomb.object, g_bomb.object_generation);
}

bool BombHeld() {
    return BombOwnerLive() && RefugeHolding(g_bomb.owner);
}

bool BombObjectTile(BoardPosition* out) {
    int width = 0, height = 0;
    return BombOwnerLive() && BombObjectLive() && !RefugeHolding(g_bomb.owner) &&
           ForecastUnitTile(g_bomb.object, out) && ReadTacticsGridSize(g_bomb.owner, &width, &height) &&
           out->x >= 0 && out->y >= 0 && out->x < width && out->y < height;
}

bool BombFind(void* reference) {
    void* battle = reference ? ReadBattleKey(reference) : nullptr;
    if (!g_bomb_on || !battle) {
        return false;
    }
    if (g_bomb.battle != battle) {
        g_bomb = {};
        g_bomb.battle = battle;
        g_bomb.pick[0] = g_bomb.pick[1] = g_bomb.last = -1;
    }
    if (BombOwnerLive() && BombObjectLive()) {
        return true;
    }
    if (g_bomb.object && !BombObjectLive()) {
        g_bomb.object = nullptr;
        g_bomb.scans = 0;
    }
    if (g_bomb.scans >= 6) {
        return BombOwnerLive();
    }
    ++g_bomb.scans;
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        if (UnitIsDead(units[i])) {
            continue;
        }
        if (!BombOwnerLive() && UnitHasRingTag(units[i], g_bomb_rule.owner)) {
            g_bomb.owner = units[i];
            ReadCharacterGeneration(units[i], &g_bomb.owner_generation);
            g_bomb.owner_data = BulletUnitData(units[i]);
            g_bomb.scans = 0;
        } else if (!BombObjectLive() && UnitHasRingTag(units[i], g_bomb_rule.object)) {
            g_bomb.object = units[i];
            ReadCharacterGeneration(units[i], &g_bomb.object_generation);
        }
    }
    return BombOwnerLive();
}

const void* CarriedBombFilter(void* character, const void* damage_instance, unsigned char* copy) {
    if (!g_bomb_on || g_bomb_rule.chase_damage >= 100 || !g_bomb.owner_data || !character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        BulletUnitData(character) != g_bomb.owner_data || RefugeHolding(character)) {
        return damage_instance;
    }
    const int amount =
        *reinterpret_cast<const int*>(static_cast<const char*>(damage_instance) + kDamageInstanceAmountOffset);
    if (amount <= 0) {
        return damage_instance;
    }
    MemoryCopyBytes(copy, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(copy + kDamageInstanceAmountOffset) =
        static_cast<int>((static_cast<long long>(amount) * g_bomb_rule.chase_damage + 99) / 100);
    return copy;
}

void* BombOwnedAbility(void* unit, const char* id) {
    GameString name;
    void* ability = nullptr;
    if (g_character_find_ability && unit && InitGameString(&name, id)) {
        ability = g_character_find_ability(unit, &name, true);
        FreeGameString(&name);
    }
    return ability;
}

BoardPosition BombFacing(const BoardPosition& tile, int axis) {
    int width = 10, height = 10;
    if (BombOwnerLive()) {
        ReadTacticsGridSize(g_bomb.owner, &width, &height);
    }
    if (axis == 0) {
        return BoardPosition{tile.x * 2 < width ? 1 : -1, 0};
    }
    return BoardPosition{0, tile.y * 2 < height ? 1 : -1};
}

void BombPick() {
    const CarriedBombRule& rule = g_bomb_rule;
    if (!BombOwnerLive()) {
        return;
    }
    const int health = ReadCurrentHealth(g_bomb.owner);
    const int count = rule.more_under > 0 && health > rule.more_under ? rule.first_more : rule.move_count;
    int pool[kMaxCarriedBombMoves];
    int n = 0;
    for (int i = 0; i < count; ++i) {
        if (i != g_bomb.last || count == 1) {
            pool[n++] = i;
        }
    }
    if (n == 0) {
        return;
    }
    const int first = pool[NextUnitReactionRandom() % static_cast<std::uint64_t>(n)];
    int second = -1;
    if (rule.double_under > 0 && health <= rule.double_under && !TextEquals(rule.moves[first], rule.solo)) {
        n = 0;
        for (int i = 0; i < count; ++i) {
            if (i != first && !TextEquals(rule.moves[i], rule.solo)) {
                pool[n++] = i;
            }
        }
        if (n > 0) {
            second = pool[NextUnitReactionRandom() % static_cast<std::uint64_t>(n)];
        }
    }
    g_bomb.pick[0] = first;
    g_bomb.pick[1] = second;
    g_bomb.last = first;
    for (int k = 0; k < 2; ++k) {
        g_bomb.axis[k] = static_cast<int>(NextUnitReactionRandom() % 2);
        g_bomb.ability[k] = g_bomb.pick[k] >= 0 ? BombOwnedAbility(g_bomb.owner, rule.moves[g_bomb.pick[k]]) : nullptr;
        g_bomb.ability_gon[k] = g_bomb.ability[k] ? AbilityDefinitionKey(g_bomb.ability[k]) : nullptr;
    }
    char text[256];
    wsprintfA(text, "carried_bomb: next = %s%s%s", rule.moves[first], second >= 0 ? " + " : "",
              second >= 0 ? rule.moves[second] : "");
    BombLog(text);
}

void CarriedBombDraw(void* unit) {
    if (!g_bomb_on || unit != g_bomb.object || g_bomb.pick[0] < 0 || !g_draw_ability_aoe_call) {
        return;
    }
    BoardPosition at{};
    if (!BombObjectTile(&at) ||
        !IsReadableAddress(static_cast<char*>(g_bomb.owner) + kDangerUnitBrain, sizeof(void*))) {
        return;
    }
    void* brain = *reinterpret_cast<void**>(static_cast<char*>(g_bomb.owner) + kDangerUnitBrain);
    if (!brain) {
        return;
    }
    for (int k = 0; k < 2; ++k) {
        if (g_bomb.pick[k] < 0) {
            continue;
        }
        void* ability = g_bomb.ability[k];
        if (!ability || !IsReadableAddress(ability, 0x30) || AbilityCaster(ability) != g_bomb.owner ||
            AbilityDefinitionKey(ability) != g_bomb.ability_gon[k] ||
            AbilityInCharacterList(g_bomb.owner, kCharacterRetiredCount, kCharacterRetired, ability) ||
            AbilityInCharacterList(g_bomb.owner, kCharacterDoomedCount, kCharacterDoomed, ability)) {
            ability = BombOwnedAbility(g_bomb.owner, g_bomb_rule.moves[g_bomb.pick[k]]);
            g_bomb.ability[k] = ability;
            g_bomb.ability_gon[k] = ability ? AbilityDefinitionKey(ability) : nullptr;
            if (!ability) {
                continue;
            }
        }
        MaybeInstallBulletPathAoeProvider(ability);
        g_draw_ability_aoe_call(brain, ability, PackBoardPosition(at),
                                PackBoardPosition(BombFacing(at, g_bomb.axis[k])), kDangerDrawMode);
    }
}

bool BombQueue(int kind, int move, int axis) {
    if (g_bomb.pending_count >= kMaxCarriedBombPending) {
        return false;
    }
    g_bomb.pending[g_bomb.pending_count++] = {kind, move, axis};
    return true;
}

void CarriedBombOnTrigger(void* ability, void* caster) {
    if (!g_bomb_on || !caster || caster != g_bomb.owner || !BombOwnerLive()) {
        return;
    }
    char id[kIdBufSize] = {};
    BoardPosition at{};
    if (!AbilityIdText(ability, id, sizeof(id)) || !TextEquals(id, g_bomb_rule.grab) || !BombObjectTile(&at)) {
        return;
    }
    g_bomb.fire_at = at;
    g_bomb.knocks = 0;
    g_bomb.window = false;
    for (int k = 0; k < 2; ++k) {
        if (g_bomb.pick[k] < 0) {
            continue;
        }
        BombQueue(kBombCastMove, g_bomb.pick[k], g_bomb.axis[k]);
        if (g_bomb_rule.side_push[0] && TextEquals(g_bomb_rule.moves[g_bomb.pick[k]], g_bomb_rule.side)) {
            BombQueue(kBombCastSides, g_bomb.pick[k], g_bomb.axis[k]);
        }
    }
    g_bomb.pick[0] = g_bomb.pick[1] = -1;
    BombLog("carried_bomb: grabbed, its moves are queued");
}

void BombRunPending() {
    if (g_bomb.pending_count <= 0 || !BombOwnerLive()) {
        g_bomb.pending_count = 0;
        return;
    }
    const CarriedBombPending next = g_bomb.pending[0];
    for (int i = 1; i < g_bomb.pending_count; ++i) {
        g_bomb.pending[i - 1] = g_bomb.pending[i];
    }
    --g_bomb.pending_count;
    const CarriedBombRule& rule = g_bomb_rule;
    BoardPosition here{}, tile{};
    if (next.kind == kBombCastRally) {
        if (ForecastUnitTile(g_bomb.owner, &here) &&
            (ActTwoSpace(g_bomb.owner, here, 4, 100, 1, &tile) || ActTwoSpace(g_bomb.owner, here, 1, 100, 1, &tile))) {
            ForceCastOwned(g_bomb.owner, rule.rally, tile);
        }
        return;
    }
    if (!BombHeld()) {
        int kept = 0;
        for (int i = 0; i < g_bomb.pending_count; ++i) {
            if (g_bomb.pending[i].kind == kBombCastRally) {
                g_bomb.pending[kept++] = g_bomb.pending[i];
            }
        }
        g_bomb.pending_count = kept;
        return;
    }
    const BoardPosition way = BombFacing(g_bomb.fire_at, next.axis);
    if (next.kind == kBombCastMove) {
        ForceCastOwned(g_bomb.owner, rule.moves[next.move], g_bomb.fire_at, &way);
    } else {
        const BoardPosition left{-way.y, way.x};
        const BoardPosition right{way.y, -way.x};
        ForceCastOwned(g_bomb.owner, rule.side_push, g_bomb.fire_at, &left);
        ForceCastOwned(g_bomb.owner, rule.side_push, g_bomb.fire_at, &right);
    }
}

bool BombMovesWaiting() {
    for (int i = 0; i < g_bomb.pending_count; ++i) {
        if (g_bomb.pending[i].kind != kBombCastRally) {
            return true;
        }
    }
    return false;
}

void BombSafePoint() {
    const bool had_moves = BombMovesWaiting();
    BombRunPending();
    if (had_moves && !BombMovesWaiting() && BombHeld()) {
        g_bomb.window = true;
        BombLog("carried_bomb: he holds it until the next cat's turn is over");
    }
}

void RunCarriedBombSlip(std::uintptr_t) {
    g_bomb.slipping = false;
    g_bomb.window = false;
    for (int i = g_bomb.pending_count - 1; i >= 0; --i) {
        if (g_bomb.pending[i].kind != kBombCastRally) {
            for (int j = i + 1; j < g_bomb.pending_count; ++j) {
                g_bomb.pending[j - 1] = g_bomb.pending[j];
            }
            --g_bomb.pending_count;
        }
    }
    BoardPosition here{}, tile{};
    if (!BombHeld() || !ForecastUnitTile(g_bomb.owner, &here)) {
        return;
    }
    if (ActTwoSpace(g_bomb.owner, here, g_bomb_rule.slip, 100, 1, &tile) ||
        ActTwoSpace(g_bomb.owner, here, 2, 100, 1, &tile)) {
        ForceCastOwned(g_bomb.owner, g_bomb_rule.drop, tile);
        BombLog("carried_bomb: it slipped away");
    }
    g_bomb.knocks = 0;
    BombPick();
}

void BombSlip() {
    if (g_bomb.slipping || !BombHeld()) {
        return;
    }
    g_bomb.slipping = true;
    g_bomb.slip_turn = g_turn_number;
    if (!QueueGameCallback(g_bomb.owner, &RunCarriedBombSlip, 0)) {
        RunCarriedBombSlip(0);
    }
}

void CarriedBombOwnerGate(void* unit) {
    if (!g_bomb_on || unit != g_bomb.owner || !BombOwnerLive()) {
        return;
    }
    BombSlip();
    if (g_bomb_rule.rally[0]) {
        BombQueue(kBombCastRally, 0, 0);
    }
}

void RunCarriedBombSwap(std::uintptr_t) {
    void* blocker = g_bomb.shoved;
    g_bomb.shoved = nullptr;
    BoardPosition a{}, b{};
    if (!BombOwnerLive() || !BombLive(blocker, g_bomb.shoved_generation) || BombHeld() ||
        !ForecastUnitTile(g_bomb.owner, &a) || !ForecastUnitTile(blocker, &b) ||
        std::abs(a.x - b.x) + std::abs(a.y - b.y) != 1) {
        return;
    }
    if (SwapCharacterPositions(g_bomb.owner, blocker)) {
        Hook_CharacterEndMove(blocker, true);
        Hook_CharacterEndMove(g_bomb.owner, true);
        BombLog("carried_bomb: he swapped places with a unit in his way");
    }
}

void BombShove() {
    BoardPosition me{}, nut{};
    if (!g_bomb_rule.shove[0] || !BombObjectTile(&nut) || !ForecastUnitTile(g_bomb.owner, &me)) {
        return;
    }
    const int dx = nut.x - me.x;
    const int dy = nut.y - me.y;
    if (std::abs(dx) + std::abs(dy) <= 1) {
        return;
    }
    BoardPosition steps[2];
    int n = 0;
    if (dx != 0) {
        steps[n++] = BoardPosition{me.x + (dx > 0 ? 1 : -1), me.y};
    }
    if (dy != 0) {
        steps[n++] = BoardPosition{me.x, me.y + (dy > 0 ? 1 : -1)};
    }
    void* blocker = nullptr;
    BoardPosition at{};
    for (int i = 0; i < n; ++i) {
        if (DukeTileFree(g_bomb.owner, steps[i])) {
            return;
        }
        void* unit = FindCharacterAtPosition(g_bomb.owner, steps[i]);
        if (!blocker && unit && unit != g_bomb.object && unit != g_bomb.owner && PlayerSideUnit(unit) &&
            !UnitIsDead(unit)) {
            blocker = unit;
            at = steps[i];
        }
    }
    if (!blocker || !ReadCharacterGeneration(blocker, &g_bomb.shoved_generation)) {
        return;
    }
    g_bomb.shoved = blocker;
    if (ForceCastOwned(g_bomb.owner, g_bomb_rule.shove, at) && !QueueGameCallback(g_bomb.owner, &RunCarriedBombSwap, 0)) {
        RunCarriedBombSwap(0);
    }
}

void RunCarriedBombPass(std::uintptr_t) {
    void* helper = g_bomb.helper;
    g_bomb.helper = nullptr;
    BoardPosition me{}, nut{}, boss{};
    if (!BombLive(helper, g_bomb.helper_generation) || !BombObjectTile(&nut) || !ForecastUnitTile(helper, &me) ||
        !ForecastUnitTile(g_bomb.owner, &boss) || std::abs(me.x - nut.x) + std::abs(me.y - nut.y) != 1) {
        return;
    }
    BoardPosition p = nut;
    for (int step = 0; step < g_bomb_rule.pass_steps; ++step) {
        const int dx = boss.x - p.x;
        const int dy = boss.y - p.y;
        if (std::abs(dx) + std::abs(dy) <= 1) {
            break;
        }
        const BoardPosition along_x{p.x + (dx > 0 ? 1 : dx < 0 ? -1 : 0), p.y};
        const BoardPosition along_y{p.x, p.y + (dy > 0 ? 1 : dy < 0 ? -1 : 0)};
        const bool x_first = std::abs(dx) >= std::abs(dy);
        const BoardPosition first = x_first ? along_x : along_y;
        const BoardPosition second = x_first ? along_y : along_x;
        if ((first.x != p.x || first.y != p.y) && DukeTileFree(g_bomb.owner, first)) {
            p = first;
        } else if ((second.x != p.x || second.y != p.y) && DukeTileFree(g_bomb.owner, second)) {
            p = second;
        } else {
            break;
        }
    }
    if (p.x == nut.x && p.y == nut.y) {
        return;
    }
    ForceCastOwned(helper, g_bomb_rule.pass, me);
    if (StomachMove(g_bomb.object, PackBoardPosition(p), true)) {
        Hook_CharacterEndMove(g_bomb.object, true);
    }
    g_bomb.seen = false;
    BombLog("carried_bomb: a helper passed the object on");
}

void BombHelperTurn(void* helper) {
    BoardPosition me{}, nut{};
    if (!g_bomb_rule.pass[0] || !BombObjectTile(&nut) || !ForecastUnitTile(helper, &me) ||
        !ReadCharacterGeneration(helper, &g_bomb.helper_generation)) {
        return;
    }
    if (std::abs(me.x - nut.x) + std::abs(me.y - nut.y) > 1) {
        for (int i = 0; i < 3; ++i) {
            DispatchVanillaEffect(helper, "ForceMoveTowards", 1, g_bomb.object);
        }
    }
    g_bomb.helper = helper;
    if (!QueueGameCallback(helper, &RunCarriedBombPass, 0)) {
        RunCarriedBombPass(0);
    }
}

void CarriedBombTurnBegin(void* unit) {
    if (!g_bomb_on || !BombFind(unit)) {
        return;
    }
    if (g_bomb.slipping && g_turn_number != g_bomb.slip_turn) {
        g_bomb.slipping = false;
    }
    BombSafePoint();
    if (g_bomb.pending_count == 0 && !g_bomb.window && !g_bomb.slipping) {
        if (BombHeld()) {
            g_bomb.window = true;
        } else if (g_bomb.pick[0] < 0 && BombObjectLive()) {
            BombPick();
        }
    }
    g_bomb.seen = BombObjectTile(&g_bomb.seen_at);
    if (unit == g_bomb.owner) {
        g_bomb.steps = 0;
        if (!BombHeld()) {
            BombShove();
        }
    } else if (g_bomb_rule.helper[0] && !UnitIsDead(unit) && UnitHasRingTag(unit, g_bomb_rule.helper)) {
        BombHelperTurn(unit);
    }
}

void CarriedBombTurnEnd(void* unit) {
    if (!g_bomb_on || !unit || !g_bomb.battle || ReadBattleKey(unit) != g_bomb.battle || !BombOwnerLive()) {
        return;
    }
    BoardPosition at{};
    if (g_bomb.seen && PlayerSideUnit(unit) && BombObjectTile(&at) &&
        (at.x != g_bomb.seen_at.x || at.y != g_bomb.seen_at.y) && g_bomb.knocks < g_bomb_rule.speed - 1) {
        ++g_bomb.knocks;
        BombLog("carried_bomb: the object was knocked away, the owner is a step faster");
    }
    g_bomb.seen = false;
    if (unit == g_bomb.owner) {
        BombSafePoint();
        return;
    }
    if (g_bomb.window && WhistlePlayerCat(unit)) {
        BombSlip();
    }
}

void RunCarriedBombStep(std::uintptr_t) {
    if (BombOwnerLive() && !BombHeld()) {
        DispatchVanillaEffect(g_bomb.owner, "RefreshMovePoints", 1);
    }
}

void CarriedBombEndMove(void* unit, bool moved) {
    if (!g_bomb_on || !moved || unit != g_bomb.owner || unit != g_current_turn_character || !BombOwnerLive() ||
        BombHeld() || g_bomb.steps >= g_bomb.knocks) {
        return;
    }
    ++g_bomb.steps;
    QueueGameCallback(unit, &RunCarriedBombStep, 0);
}
