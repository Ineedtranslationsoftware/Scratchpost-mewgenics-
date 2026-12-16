bool TextContainsCaseInsensitive(const char* haystack, const char* needle) {
    if (!haystack || !needle || !needle[0]) return false;
    if (TextEquals(needle, "*")) return true;
    const SIZE_T nlen = StringLength(needle);
    for (const char* h = haystack; *h; ++h) {
        SIZE_T i = 0;
        while (i < nlen && h[i]) {
            unsigned char a = static_cast<unsigned char>(h[i]);
            unsigned char b = static_cast<unsigned char>(needle[i]);
            if (a >= 'A' && a <= 'Z') a = static_cast<unsigned char>(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b - 'A' + 'a');
            if (a != b) break;
            ++i;
        }
        if (i == nlen) return true;
    }
    return false;
}

bool TileNameMatchesPattern(const char* tile_class, const char* pattern) {
    if (!tile_class || !tile_class[0] || !pattern || !pattern[0]) return false;
    const char* p = pattern;
    while (*p) {
        while (*p == ',' || *p == ' ') ++p;
        if (!*p) break;
        char token[48] = {};
        int n = 0;
        while (*p && *p != ',' && *p != ' ' && n < 47) token[n++] = *p++;
        token[n] = 0;
        if (TextEquals(token, "*")) {
            if (!TextContainsCaseInsensitive(tile_class, "Blank")) return true;
        } else if (TextContainsCaseInsensitive(tile_class, token)) {
            return true;
        }
    }
    return false;
}

struct MovedRule {
    char passive[kIdBufSize];
    int tier;
    int min_steps;
    bool once_per_turn;
    OpenEffectList effects;
};
ScratchpostList<MovedRule> g_on_moved_rules = {};
int& g_on_moved_count = g_on_moved_rules.count;

struct FacingChangedRule {
    char passive[kIdBufSize];
    int tier;
    bool once_per_turn;
    OpenEffectList effects;
};
ScratchpostList<FacingChangedRule> g_on_facing_rules = {};
int& g_on_facing_count = g_on_facing_rules.count;

struct MoveTriggerSeen {
    void* unit;
    void* battle;
    int kind;
    int rule;
    unsigned turn;
    int counter;
};
constexpr int kMaxMoveTriggerSeen = 64;
MoveTriggerSeen g_move_trigger_seen[kMaxMoveTriggerSeen] = {};
int g_move_trigger_seen_next = 0;

MoveTriggerSeen* FindMoveTriggerSeen(void* unit, int kind, int rule) {
    void* battle = ReadBattleKey(unit);
    for (MoveTriggerSeen& s : g_move_trigger_seen) {
        if (s.unit == unit && s.battle == battle && s.kind == kind && s.rule == rule) return &s;
    }
    MoveTriggerSeen& slot = g_move_trigger_seen[g_move_trigger_seen_next];
    g_move_trigger_seen_next = (g_move_trigger_seen_next + 1) % kMaxMoveTriggerSeen;
    slot = {unit, battle, kind, rule, 0, 0};
    return &slot;
}

struct TileTurnRule {
    char passive[kIdBufSize];
    int tier;
    char tile[32];
    int turns;
    bool reset_off_tile;
    OpenEffectList effects;
};
ScratchpostList<TileTurnRule> g_tile_turn_rules = {};
int& g_tile_turn_count = g_tile_turn_rules.count;

struct TileTurnState {
    void* unit;
    void* battle;
    int rule;
    int turns;
};
constexpr int kMaxTileTurnStates = 64;
TileTurnState g_tile_turn_states[kMaxTileTurnStates] = {};
int g_tile_turn_state_next = 0;

struct PickupCollectRule {
    char passive[kIdBufSize];
    int tier;
    int every;
    char match[48];
    bool once_per_turn;
    OpenEffectList effects;
};
ScratchpostList<PickupCollectRule> g_pickup_collect_rules = {};
int& g_pickup_collect_count = g_pickup_collect_rules.count;

struct TimeoutRule {
    char passive[kIdBufSize];
    int tier;
    OpenEffectList effects;
};
ScratchpostList<TimeoutRule> g_timeout_rules = {};
int& g_timeout_count = g_timeout_rules.count;
void* g_passive_timeout_pass_unit = nullptr;

void ArmPassiveTimeoutPass(void* unit) {
    if (unit) g_passive_timeout_pass_unit = unit;
}

void BuildBoardTriggerRules() {
    g_on_moved_rules.Clear();
    g_on_facing_rules.Clear();
    g_tile_turn_rules.Clear();
    g_pickup_collect_rules.Clear();
    g_timeout_rules.Clear();
    MemoryZeroBytes(g_move_trigger_seen, sizeof(g_move_trigger_seen));
    MemoryZeroBytes(g_tile_turn_states, sizeof(g_tile_turn_states));

    static const char* const kMovedRes[] = {"min_steps", "once_per_turn"};
    static const char* const kFacingRes[] = {"once_per_turn"};
    static const char* const kTileRes[] = {"tile", "turns", "reset_off_tile"};
    static const char* const kPickupRes[] = {"every", "match", "once_per_turn"};

    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!rule.passive[0]) continue;
        const int rtier = RuleArgInt(rule.args, "tier", 0);

        if (TextEquals(rule.type, "on_moved")) {
            MovedRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            out.min_steps = RuleArgInt(rule.args, "min_steps", 1);
            if (out.min_steps < 1) out.min_steps = 1;
            out.once_per_turn = RuleArgBool(rule.args, "once_per_turn", false);
            ParseOpenEffects(rule.args, kMovedRes, 2, &out.effects);
            if (out.effects.count > 0) g_on_moved_rules.Push(out);
        } else if (TextEquals(rule.type, "on_facing_changed")) {
            FacingChangedRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            out.once_per_turn = RuleArgBool(rule.args, "once_per_turn", false);
            ParseOpenEffects(rule.args, kFacingRes, 1, &out.effects);
            if (out.effects.count > 0) g_on_facing_rules.Push(out);
        } else if (TextEquals(rule.type, "on_tile_turns")) {
            TileTurnRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            GetRuleArg(rule.args, "tile", out.tile, sizeof(out.tile));
            if (!out.tile[0]) CopyRuleText(out.tile, sizeof(out.tile), "*");
            out.turns = RuleArgInt(rule.args, "turns", 1);
            if (out.turns < 1) out.turns = 1;
            out.reset_off_tile = RuleArgBool(rule.args, "reset_off_tile", true);
            ParseOpenEffects(rule.args, kTileRes, 3, &out.effects);
            if (out.effects.count > 0) g_tile_turn_rules.Push(out);
        } else if (TextEquals(rule.type, "on_pickup_collect")) {
            PickupCollectRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            out.every = RuleArgInt(rule.args, "every", 1);
            if (out.every < 1) out.every = 1;
            GetRuleArg(rule.args, "match", out.match, sizeof(out.match));
            if (!out.match[0]) CopyRuleText(out.match, sizeof(out.match), "*");
            out.once_per_turn = RuleArgBool(rule.args, "once_per_turn", false);
            ParseOpenEffects(rule.args, kPickupRes, 3, &out.effects);
            if (out.effects.count > 0) g_pickup_collect_rules.Push(out);
        } else if (TextEquals(rule.type, "on_turn_timeout")) {
            TimeoutRule out = {};
            CopyRuleText(out.passive, sizeof(out.passive), rule.passive);
            out.tier = rtier;
            ParseOpenEffects(rule.args, nullptr, 0, &out.effects);
            if (out.effects.count > 0) g_timeout_rules.Push(out);
        }
    }
}

void BoardTriggersOnMove(void* unit, int steps, bool facing_changed) {
    if (!unit || UnitIsDead(unit)) return;
    if (IsReadableAddress(static_cast<const char*>(unit) + 0x4C2, 1) &&
        *(static_cast<const unsigned char*>(unit) + 0x4C2) != 0) {
        return;
    }
    if (steps > 0 && g_on_moved_count > 0) {
        for (int i = 0; i < g_on_moved_count; ++i) {
            const MovedRule& r = g_on_moved_rules[i];
            if (steps < r.min_steps) continue;
            int level = 1;
            if (!CharacterHasPassive(unit, r.passive, &level) || !TriggerTierMatches(r.tier, level)) continue;
            if (r.once_per_turn) {
                MoveTriggerSeen* s = FindMoveTriggerSeen(unit, 0, i);
                if (s && s->turn == g_turn_number) continue;
                if (s) s->turn = g_turn_number;
            }
            OpenEffectContext ctx = {};
            ctx.self = unit;
            ctx.other = unit;
            ctx.tier = level;
            RunOpenEffects(r.effects, ctx);
        }
    }
    if (facing_changed && g_on_facing_count > 0) {
        for (int i = 0; i < g_on_facing_count; ++i) {
            const FacingChangedRule& r = g_on_facing_rules[i];
            int level = 1;
            if (!CharacterHasPassive(unit, r.passive, &level) || !TriggerTierMatches(r.tier, level)) continue;
            if (r.once_per_turn) {
                MoveTriggerSeen* s = FindMoveTriggerSeen(unit, 1, i);
                if (s && s->turn == g_turn_number) continue;
                if (s) s->turn = g_turn_number;
            }
            OpenEffectContext ctx = {};
            ctx.self = unit;
            ctx.other = unit;
            ctx.tier = level;
            RunOpenEffects(r.effects, ctx);
        }
    }
}

bool UnitStandingOnTilePattern(void* unit, const char* pattern) {
    if (!unit || !pattern || !pattern[0]) return false;
    if (TextContainsCaseInsensitive(pattern, "Water") && UnitInWater(unit)) {
        return true;
    }
    if (!g_game_base) return false;
    void* tactics = nullptr;
    void* grid = nullptr;
    BoardPosition pos = {};
    if (!ReadAt(unit, kCharacterTacticsOffset, &tactics) || !tactics ||
        !ReadAt(unit, kCharacterGridOffset, &grid) || !grid ||
        !ReadTacticsPosition(tactics, &pos)) {
        return false;
    }
    auto tile_at = reinterpret_cast<HoleGridTileAtFn>(g_game_base + kHoleGridTileAtRva);
    void* ground = tile_at(grid, PackBoardPosition(pos), 0);
    if (ground) {
        if (TextContainsCaseInsensitive(pattern, "Honey") && HoneyGroundTile(ground)) {
            return true;
        }
        char cls[32] = {};
        if (TileClassName(ground, cls, sizeof(cls)) && TileNameMatchesPattern(cls, pattern)) {
            return true;
        }
    }
    void* trap = tile_at(grid, PackBoardPosition(pos), 1);
    if (trap) {
        char cls[32] = {};
        if (TileClassName(trap, cls, sizeof(cls)) && TileNameMatchesPattern(cls, pattern)) {
            return true;
        }
    }
    return false;
}

TileTurnState* FindTileTurnState(void* unit, int rule_idx) {
    void* battle = ReadBattleKey(unit);
    for (TileTurnState& s : g_tile_turn_states) {
        if (s.unit == unit && s.battle == battle && s.rule == rule_idx) return &s;
    }
    TileTurnState& slot = g_tile_turn_states[g_tile_turn_state_next];
    g_tile_turn_state_next = (g_tile_turn_state_next + 1) % kMaxTileTurnStates;
    slot = {unit, battle, rule_idx, 0};
    return &slot;
}

void TileTurnsOnTurnBegin(void* unit) {
    if (g_tile_turn_count <= 0 || !unit || UnitIsDead(unit)) return;
    for (int i = 0; i < g_tile_turn_count; ++i) {
        const TileTurnRule& r = g_tile_turn_rules[i];
        int level = 1;
        if (!CharacterHasPassive(unit, r.passive, &level) || !TriggerTierMatches(r.tier, level)) continue;
        TileTurnState* st = FindTileTurnState(unit, i);
        if (!st) continue;
        if (UnitStandingOnTilePattern(unit, r.tile)) {
            ++st->turns;
            if (st->turns >= r.turns) {
                st->turns = 0;
                OpenEffectContext ctx = {};
                ctx.self = unit;
                ctx.other = unit;
                ctx.tier = level;
                RunOpenEffects(r.effects, ctx);
            }
        } else if (r.reset_off_tile) {
            st->turns = 0;
        }
    }
}

void PassiveOnPickupCollected(void* unit, const char* pickup_name) {
    if (g_pickup_collect_count <= 0 || !unit || UnitIsDead(unit)) return;
    for (int i = 0; i < g_pickup_collect_count; ++i) {
        const PickupCollectRule& r = g_pickup_collect_rules[i];
        int level = 1;
        if (!CharacterHasPassive(unit, r.passive, &level) || !TriggerTierMatches(r.tier, level)) continue;
        if (!TextEquals(r.match, "*") && (!pickup_name || !TextContainsCaseInsensitive(pickup_name, r.match))) continue;
        MoveTriggerSeen* s = FindMoveTriggerSeen(unit, 2, i);
        if (!s) continue;
        if (r.once_per_turn && s->turn == g_turn_number) continue;
        ++s->counter;
        if (s->counter % r.every != 0) continue;
        s->turn = g_turn_number;
        OpenEffectContext ctx = {};
        ctx.self = unit;
        ctx.other = unit;
        ctx.tier = level;
        RunOpenEffects(r.effects, ctx);
    }
}

void PassivePickupCollectAfter(void* pickup, void* collector) {
    if (g_pickup_collect_count <= 0 || !pickup || !collector || UnitIsDead(collector)) return;
    char key[128] = {};
    void* pickup_owner = nullptr;
    if (ReadAt(pickup, kPickupOwnerOffset, &pickup_owner) && pickup_owner &&
        IsReadableAddress(static_cast<const char*>(pickup_owner) + kCharacterNameKeyOffset, 0x20)) {
        StdStringReadValue(static_cast<const char*>(pickup_owner) + kCharacterNameKeyOffset, key, sizeof(key));
    }
    PassiveOnPickupCollected(collector, key);
}

bool PassiveTimeoutAction(void* passive_obj, void* unit, void* out) {
    if (g_timeout_count <= 0 || !passive_obj || !unit || !out) return false;
    if (!IsWritableAddress(static_cast<char*>(passive_obj) + 0xC8, 0x18) ||
        *reinterpret_cast<double*>(static_cast<char*>(passive_obj) + 0xC8) > 0.0) {
        return false;
    }
    bool handled = false;
    for (int i = 0; i < g_timeout_count; ++i) {
        const TimeoutRule& r = g_timeout_rules[i];
        int level = 1;
        if (!CharacterHasPassive(unit, r.passive, &level) || !TriggerTierMatches(r.tier, level)) continue;
        handled = true;
        OpenEffectContext ctx = {};
        ctx.self = unit;
        ctx.other = unit;
        ctx.tier = level;
        RunOpenEffects(r.effects, ctx);
    }
    if (!handled) return false;
    *(static_cast<char*>(passive_obj) + 0xD0) = 0;
    MemoryZeroBytes(out, 0x21 * sizeof(std::uint32_t));
    return true;
}

bool PassiveTimeoutTakePass(void** unit_out) {
    if (!g_passive_timeout_pass_unit) return false;
    if (unit_out) *unit_out = g_passive_timeout_pass_unit;
    g_passive_timeout_pass_unit = nullptr;
    return true;
}
