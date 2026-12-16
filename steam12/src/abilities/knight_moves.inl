constexpr int kMaxKnightRules = 2;

struct KnightMoveRule {
    char tag[kIdBufSize];
    int bishop;
    int rook;
    char land[48];
    char cut[48];
    char dash[48];
};
KnightMoveRule g_knight_rules[kMaxKnightRules] = {};
int g_knight_rule_count = 0;

struct KnightMoveRun {
    void* unit;
    std::uint64_t generation;
    int rule;
    int waits;
};
KnightMoveRun g_knight_run = {};
volatile LONG g_knight_logs = 0;

int ReadStatusStacks(void* character, const char* status);

void LogKnight(const char* text) {
    if (g_log && InterlockedIncrement(&g_knight_logs) <= 120) {
        Log(kOwner, text);
    }
}

void BuildKnightMoveRules() {
    g_knight_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_knight_rule_count < kMaxKnightRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "knight_moves") || !rule.passive[0]) {
            continue;
        }
        KnightMoveRule& r = g_knight_rules[g_knight_rule_count];
        r = {};
        CopyRuleText(r.tag, kIdBufSize, rule.passive);
        r.bishop = RuleArgInt(rule.args, "bishop", 0);
        r.rook = RuleArgInt(rule.args, "rook", 0);
        GetRuleArg(rule.args, "land", r.land, sizeof(r.land));
        GetRuleArg(rule.args, "cut", r.cut, sizeof(r.cut));
        GetRuleArg(rule.args, "dash", r.dash, sizeof(r.dash));
        if ((r.bishop > 0 && !r.land[0]) || (r.rook > 0 && !r.dash[0])) {
            Log(kOwner, "knight_moves: bishop= needs land=, rook= needs dash=; skipped");
            continue;
        }
        r.bishop = r.bishop > 8 ? 8 : r.bishop;
        r.rook = r.rook > 8 ? 8 : r.rook;
        ++g_knight_rule_count;
    }
}

int KnightRuleFor(void* unit) {
    for (int i = 0; unit && i < g_knight_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_knight_rules[i].tag)) {
            return i;
        }
    }
    return -1;
}

int KnightFoeDistance(void* unit, int faction, int x, int y, int width, int height) {
    int best = 1 << 20;
    for (int fy = 0; fy < height; ++fy) {
        for (int fx = 0; fx < width; ++fx) {
            if (BlitzFoeAt(unit, faction, fx, fy)) {
                const int ax = fx > x ? fx - x : x - fx, ay = fy > y ? fy - y : y - fy;
                const int d = ax > ay ? ax : ay;
                best = d < best ? d : best;
            }
        }
    }
    return best;
}

bool KnightPickBishop(void* unit, const KnightMoveRule& rule, BlitzHop* out, int* value) {
    BoardPosition here = {};
    int width = 0, height = 0, faction = -1;
    void* tactics = FindCharacterTacticsObject(unit);
    if (!tactics || !ReadTacticsPosition(tactics, &here) || !ReadTacticsGridSize(unit, &width, &height) ||
        !ReadAt(unit, kCharacterFactionOffset, &faction)) {
        return false;
    }
    int best = -(1 << 30);
    for (int way = 0; way < 4; ++way) {
        const int sx = (way & 1) ? 1 : -1, sy = (way & 2) ? 1 : -1;
        for (int k = 1; k <= rule.bishop; ++k) {
            const int x = here.x + sx * k, y = here.y + sy * k;
            if (BlitzBlocked(unit, x, y, width, height)) {
                break;
            }
            if (!BlitzFree(unit, x, y)) {
                continue;
            }
            BlitzHop hop = {};
            hop.sx = here.x;
            hop.sy = here.y;
            hop.dx = x;
            hop.dy = y;
            int foes = 0;
            for (int i = 1; i < k; ++i) {
                BlitzAddLineTile(&hop, unit, here.x + sx * i, here.y + sy * i, width, height);
                foes += BlitzFoeAt(unit, faction, here.x + sx * i, here.y + sy * i) ? 1 : 0;
            }
            const int d = KnightFoeDistance(unit, faction, x, y, width, height);
            const int score = foes * 100 - d * 4 + k;
            if (score > best) {
                best = score;
                *out = hop;
                *value = foes * 100 - (d < 64 ? d : 64) * 4;
            }
        }
    }
    return best != -(1 << 30);
}

bool KnightPickRook(void* unit, const KnightMoveRule& rule, BoardPosition* out, int* value) {
    BoardPosition here = {};
    int width = 0, height = 0, faction = -1;
    void* tactics = FindCharacterTacticsObject(unit);
    if (!tactics || !ReadTacticsPosition(tactics, &here) || !ReadTacticsGridSize(unit, &width, &height) ||
        !ReadAt(unit, kCharacterFactionOffset, &faction)) {
        return false;
    }
    static const int kWays[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int best = 1 << 30, hit_best = 1 << 30;
    bool found = false;
    for (const auto& w : kWays) {
        int run = 0;
        while (run < rule.rook) {
            const int x = here.x + w[0] * (run + 1), y = here.y + w[1] * (run + 1);
            if (BlitzBlocked(unit, x, y, width, height)) {
                break;
            }
            if (BlitzFoeAt(unit, faction, x, y)) {
                if (run + 1 < hit_best) {
                    hit_best = run + 1;
                    *out = BoardPosition{x, y};
                    *value = 100 - 4;
                    found = true;
                }
                break;
            }
            if (!BlitzFree(unit, x, y)) {
                break;
            }
            ++run;
        }
        if (run == 0 || hit_best < (1 << 30)) {
            continue;
        }
        const BoardPosition end{here.x + w[0] * run, here.y + w[1] * run};
        const int d = KnightFoeDistance(unit, faction, end.x, end.y, width, height);
        if (d < best) {
            best = d;
            *out = end;
            *value = -(d < 64 ? d : 64) * 4;
            found = true;
        }
    }
    return found;
}

void RunKnightMoves(std::uintptr_t) {
    KnightMoveRun& r = g_knight_run;
    if (!r.unit || r.rule < 0 || r.rule >= g_knight_rule_count || UnitIsDead(r.unit) ||
        !CharacterGenerationIs(r.unit, r.generation)) {
        r = {};
        return;
    }
    void* primed = nullptr;
    ReadAt(r.unit, kCharacterPrimedAbilityOffset, &primed);
    const bool busy = g_blitz_run.caster == r.unit || primed ||
                      (g_drill_run.owner == r.unit && g_drill_run.next < g_drill_run.count);
    if (busy) {
        if (++r.waits < 400 && QueueGameCallback(r.unit, &RunKnightMoves, 0)) {
            return;
        }
        LogKnight("knight_moves: waited too long; moves now anyway");
    }
    const KnightMoveRule& rule = g_knight_rules[r.rule];
    BlitzHop hop = {};
    BoardPosition end = {};
    int blink_value = 0, dash_value = 0;
    const bool can_blink = rule.bishop > 0 && KnightPickBishop(r.unit, rule, &hop, &blink_value);
    const bool can_dash = rule.rook > 0 && KnightPickRook(r.unit, rule, &end, &dash_value);
    if (g_log && InterlockedIncrement(&g_knight_logs) <= 120) {
        char text[140];
        wsprintfA(text, "knight_moves: blink %s (%d), dash %s (%d)", can_blink ? "ok" : "none", blink_value,
                  can_dash ? "ok" : "none", dash_value);
        Log(kOwner, text);
    }
    if (can_blink && (!can_dash || blink_value >= dash_value)) {
        BlitzRun& b = g_blitz_run;
        b = {};
        b.caster = r.unit;
        b.generation = r.generation;
        lstrcpynA(b.land, rule.land, sizeof(b.land));
        if (hop.count > 0) {
            lstrcpynA(b.cut, rule.cut, sizeof(b.cut));
        }
        b.hop_count = 1;
        b.hops[0] = hop;
        b.cutting = -1;
        if (g_log && InterlockedIncrement(&g_knight_logs) <= 120) {
            char text[120];
            wsprintfA(text, "knight_moves: bishop blink (%d, %d) -> (%d, %d), %d tile(s) cut", hop.sx, hop.sy,
                      hop.dx, hop.dy, hop.count);
            Log(kOwner, text);
        }
        if (!QueueGameCallback(r.unit, &RunBlitzStep, 0)) {
            RunBlitzStep(0);
        }
    } else if (can_dash) {
        const bool cast = ForceCastOwned(r.unit, rule.dash, end, nullptr);
        if (g_log && InterlockedIncrement(&g_knight_logs) <= 120) {
            char text[120];
            wsprintfA(text, "knight_moves: rook dash to (%d, %d): %s", end.x, end.y, cast ? "cast" : "not cast");
            Log(kOwner, text);
        }
    } else {
        LogKnight("knight_moves: nowhere to blink or dash");
    }
    r = {};
}

void KnightMovesTurnBegin(void* character) {
    if (g_knight_rule_count == 0 || !character || UnitIsDead(character)) {
        return;
    }
    const int rule = KnightRuleFor(character);
    if (rule < 0) {
        return;
    }
    KnightMoveRun& r = g_knight_run;
    r = {};
    r.unit = character;
    r.rule = rule;
    ReadCharacterGeneration(character, &r.generation);
    if (!QueueGameCallback(character, &RunKnightMoves, 0)) {
        r = {};
    }
}
