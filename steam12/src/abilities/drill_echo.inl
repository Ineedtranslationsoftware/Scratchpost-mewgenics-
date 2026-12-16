constexpr int kMaxDrillRules = 4;
constexpr int kMaxDrillSteps = 16;
constexpr int kMaxDrillMelt = 32;

struct DrillRule {
    char owner[kIdBufSize];
    char echo[48];
    char image[kIdBufSize];
    char step[48];
};
DrillRule g_drill_rules[kMaxDrillRules] = {};
int g_drill_rule_count = 0;

struct DrillCapture {
    void* caster;
    std::uint64_t generation;
    void* ability;
    char spawn[48];
    int passes;
    int count;
    signed char tiles[kMaxBlitzLine][2];
    int waits;
    BoardPosition from;
    BlitzHop kept;
};
DrillCapture g_drill_capture = {};

struct DrillRun {
    void* owner;
    std::uint64_t generation;
    char echo[48];
    char image[kIdBufSize];
    int count;
    int next;
    int xy[kMaxDrillSteps][2];
};
DrillRun g_drill_run = {};

struct DrillMelt {
    bool used;
    void* battle;
    int count;
    void* units[kMaxDrillMelt];
};
DrillMelt g_drill_melt = {};

void* g_drill_battle = nullptr;
int g_drill_round = -1;
volatile LONG g_drill_logs = 0;

void LogDrill(const char* text) {
    if (g_log && InterlockedIncrement(&g_drill_logs) <= 120) {
        Log(kOwner, text);
    }
}

void BuildDrillEchoRules() {
    g_drill_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_drill_rule_count < kMaxDrillRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "drill_echo") || !rule.passive[0]) {
            continue;
        }
        DrillRule& r = g_drill_rules[g_drill_rule_count];
        r = {};
        if (!GetRuleArg(rule.args, "echo", r.echo, sizeof(r.echo)) || !r.echo[0] ||
            !GetRuleArg(rule.args, "image", r.image, sizeof(r.image)) || !r.image[0]) {
            Log(kOwner, "drill_echo: a rule needs echo= and image=; skipped");
            continue;
        }
        CopyRuleText(r.owner, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "step", r.step, sizeof(r.step));
        ++g_drill_rule_count;
    }
}

const DrillRule* DrillRuleFor(void* unit) {
    for (int i = 0; unit && i < g_drill_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_drill_rules[i].owner)) {
            return &g_drill_rules[i];
        }
    }
    return nullptr;
}

bool DrillOwner(void* unit) {
    return DrillRuleFor(unit) != nullptr;
}

bool DrillIsImage(void* unit) {
    for (int i = 0; unit && i < g_drill_rule_count; ++i) {
        if (UnitHasRingTag(unit, g_drill_rules[i].image)) {
            return true;
        }
    }
    return false;
}

void DrillAddTile(int x, int y) {
    DrillCapture& c = g_drill_capture;
    for (int i = 0; i < c.count; ++i) {
        if (c.tiles[i][0] == x && c.tiles[i][1] == y) {
            return;
        }
    }
    if (c.count < kMaxBlitzLine) {
        c.tiles[c.count][0] = static_cast<signed char>(x);
        c.tiles[c.count][1] = static_cast<signed char>(y);
        ++c.count;
    }
}

bool DrillCapturing(void* ability) {
    return ability && g_drill_capture.caster && g_drill_capture.ability == ability;
}

void DrillNoteArea(void* ability, const std::uint32_t* native) {
    if (!DrillCapturing(ability) || !native || !IsReadableAddress(native, sizeof(std::uint32_t) * 4)) {
        return;
    }
    const std::uint32_t n = native[1];
    const std::uint64_t* tiles = *reinterpret_cast<const std::uint64_t* const*>(native + 2);
    if (n == 0 || n > 256 || !tiles || !IsReadableAddress(tiles, n * sizeof(std::uint64_t))) {
        return;
    }
    for (std::uint32_t i = 0; i < n; ++i) {
        BoardPosition p = {};
        if (ReadBoardPosition(tiles[i], &p)) {
            DrillAddTile(p.x, p.y);
        }
    }
}

void DrillAfterApply(void* ability, std::uint64_t tile) {
    if (!DrillCapturing(ability)) {
        return;
    }
    BoardPosition p = {};
    if (ReadBoardPosition(tile, &p)) {
        DrillAddTile(p.x, p.y);
    }
}

bool DrillInCapture(int x, int y) {
    for (int i = 0; i < g_drill_capture.count; ++i) {
        if (g_drill_capture.tiles[i][0] == x && g_drill_capture.tiles[i][1] == y) {
            return true;
        }
    }
    return false;
}

void RunDrillImageAfterStep(std::uintptr_t) {
    DrillCapture& c = g_drill_capture;
    if (!c.caster || UnitIsDead(c.caster) || !CharacterGenerationIs(c.caster, c.generation)) {
        c = {};
        return;
    }
    if (!BlitzFree(c.caster, c.from.x, c.from.y)) {
        if (++c.waits < 240 && QueueGameCallback(c.caster, &RunDrillImageAfterStep, 0)) {
            return;
        }
        LogDrill("drill_image: she never left her tile; no image");
        c = {};
        return;
    }
    BlitzRememberEcho(c.caster, c.from.x, c.from.y, c.kept);
    const bool cast = ForceCastOwned(c.caster, c.spawn, c.from, nullptr);
    if (g_log && InterlockedIncrement(&g_drill_logs) <= 120) {
        char text[140];
        wsprintfA(text, "drill_image: image on the tile she left (%d, %d) keeps %d tile(s): %s", c.from.x, c.from.y,
                  c.kept.count, cast ? "cast" : "not cast");
        Log(kOwner, text);
    }
    c = {};
}

void RunDrillImage(std::uintptr_t) {
    DrillCapture& c = g_drill_capture;
    if (!c.caster || UnitIsDead(c.caster) || !CharacterGenerationIs(c.caster, c.generation)) {
        c = {};
        return;
    }
    ++c.passes;
    if ((c.passes < 2 || (c.count == 0 && c.passes < 4)) && QueueGameCallback(c.caster, &RunDrillImage, 0)) {
        return;
    }
    if (c.count == 0) {
        LogDrill("drill_image: the move hit no tile; no image");
        c = {};
        return;
    }
    BoardPosition here = {};
    int width = 0, height = 0;
    void* tactics = FindCharacterTacticsObject(c.caster);
    if (!tactics || !ReadTacticsPosition(tactics, &here) || !ReadTacticsGridSize(c.caster, &width, &height)) {
        c = {};
        return;
    }
    int sx = 0, sy = 0;
    for (int i = 0; i < c.count; ++i) {
        sx += c.tiles[i][0] - here.x;
        sy += c.tiles[i][1] - here.y;
    }
    const int bx = -BlitzSign(sx), by = -BlitzSign(sy);
    const DrillRule* rule = DrillRuleFor(c.caster);
    BoardPosition spot = {};
    int best = 1 << 30;
    if (rule && rule->step[0]) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int x = here.x + dx, y = here.y + dy;
                if ((!dx && !dy) || BlitzBlocked(c.caster, x, y, width, height) || !BlitzFree(c.caster, x, y)) {
                    continue;
                }
                const int ex = dx - bx, ey = dy - by;
                const int score = (ex < 0 ? -ex : ex) + (ey < 0 ? -ey : ey) + (DrillInCapture(x, y) ? 100 : 0);
                if (score < best) {
                    best = score;
                    spot = BoardPosition{x, y};
                }
            }
        }
        if (best != (1 << 30) && ForceCastOwned(c.caster, rule->step, spot, nullptr)) {
            c.from = here;
            c.kept = {};
            c.kept.sx = here.x;
            c.kept.sy = here.y;
            c.kept.dx = -1;
            c.kept.dy = -1;
            for (int i = 0; i < c.count && c.kept.count < kMaxBlitzLine; ++i) {
                if (c.tiles[i][0] != here.x || c.tiles[i][1] != here.y) {
                    c.kept.tiles[c.kept.count][0] = c.tiles[i][0];
                    c.kept.tiles[c.kept.count][1] = c.tiles[i][1];
                    ++c.kept.count;
                }
            }
            c.waits = 0;
            if (g_log && InterlockedIncrement(&g_drill_logs) <= 120) {
                char text[120];
                wsprintfA(text, "drill_image: she steps (%d, %d) -> (%d, %d)", here.x, here.y, spot.x, spot.y);
                Log(kOwner, text);
            }
            if (QueueGameCallback(c.caster, &RunDrillImageAfterStep, 0)) {
                return;
            }
            c = {};
            return;
        }
        LogDrill("drill_image: no step aside; the image goes next to her");
        best = 1 << 30;
    }
    for (int ring = 1; ring <= 2 && best == (1 << 30); ++ring) {
        for (int dy = -ring; dy <= ring; ++dy) {
            for (int dx = -ring; dx <= ring; ++dx) {
                const int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
                if ((adx > ady ? adx : ady) != ring) {
                    continue;
                }
                const int x = here.x + dx, y = here.y + dy;
                if (BlitzBlocked(c.caster, x, y, width, height) || !BlitzFree(c.caster, x, y)) {
                    continue;
                }
                const int ex = dx - bx * ring, ey = dy - by * ring;
                const int score = (ex < 0 ? -ex : ex) + (ey < 0 ? -ey : ey) + (DrillInCapture(x, y) ? 100 : 0);
                if (score < best) {
                    best = score;
                    spot = BoardPosition{x, y};
                }
            }
        }
    }
    if (best == (1 << 30)) {
        LogDrill("drill_image: no free tile next to him; no image");
        c = {};
        return;
    }
    BlitzHop kept = {};
    kept.sx = spot.x;
    kept.sy = spot.y;
    kept.dx = -1;
    kept.dy = -1;
    for (int i = 0; i < c.count && kept.count < kMaxBlitzLine; ++i) {
        if (c.tiles[i][0] != spot.x || c.tiles[i][1] != spot.y) {
            kept.tiles[kept.count][0] = c.tiles[i][0];
            kept.tiles[kept.count][1] = c.tiles[i][1];
            ++kept.count;
        }
    }
    BlitzRememberEcho(c.caster, spot.x, spot.y, kept);
    const bool cast = ForceCastOwned(c.caster, c.spawn, spot, nullptr);
    if (g_log && InterlockedIncrement(&g_drill_logs) <= 120) {
        char text[140];
        wsprintfA(text, "drill_image: image on (%d, %d) keeps %d tile(s): %s", spot.x, spot.y, kept.count,
                  cast ? "cast" : "not cast");
        Log(kOwner, text);
    }
    c = {};
}

void DrillOnTrigger(void* ability, void* caster) {
    if (!ability || !caster || g_drill_rule_count == 0) {
        return;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (!k->drill_image[0]) {
        return;
    }
    DrillCapture& c = g_drill_capture;
    c = {};
    c.caster = caster;
    ReadCharacterGeneration(caster, &c.generation);
    c.ability = ability;
    lstrcpynA(c.spawn, k->drill_image, sizeof(c.spawn));
    if (!QueueGameCallback(caster, &RunDrillImage, 0)) {
        LogDrill("drill_image: no game queue; no image");
        c = {};
    }
}

void* DrillImageAt(void* reference, int x, int y, const char* image_tag) {
    void* unit = FindCharacterAtPosition(reference, BoardPosition{x, y});
    return unit && !UnitIsDead(unit) && UnitHasRingTag(unit, image_tag) ? unit : nullptr;
}

void RunDrillStep(std::uintptr_t) {
    DrillRun& r = g_drill_run;
    if (!r.owner || UnitIsDead(r.owner) || !CharacterGenerationIs(r.owner, r.generation)) {
        r = {};
        return;
    }
    while (r.next < r.count) {
        const int x = r.xy[r.next][0], y = r.xy[r.next][1];
        ++r.next;
        void* image = DrillImageAt(r.owner, x, y, r.image);
        const bool cast = image && ForceCastOwned(image, r.echo, BoardPosition{x, y}, nullptr);
        if (g_log && InterlockedIncrement(&g_drill_logs) <= 120) {
            char text[120];
            wsprintfA(text, "drill_echo: the image on (%d, %d) repeats: %s", x, y,
                      cast ? "cast" : (image ? "not cast" : "gone"));
            Log(kOwner, text);
        }
        if (cast) {
            if (!QueueGameCallback(r.owner, &RunDrillStep, 0)) {
                LogDrill("drill_echo: no game queue; the other images don't repeat");
                r = {};
            }
            return;
        }
    }
    r = {};
}

void RunDrillMelt(std::uintptr_t) {
    DrillMelt& m = g_drill_melt;
    if (!m.used) {
        return;
    }
    m.used = false;
    for (int i = 0; i < m.count; ++i) {
        void* unit = m.units[i];
        if (unit && ReadBattleKey(unit) == m.battle && FollowUpCharacterAlive(unit) && !UnitIsDead(unit)) {
            DispatchVanillaEffect(unit, "Die", 1, unit);
        }
    }
    LogDrill("drill_echo: a new round; last round's images melt");
}

void DrillMeltOld(void* reference, int round) {
    void* battle = ReadBattleKey(reference);
    for (BlitzEcho& e : g_blitz_echoes) {
        if (e.live && e.drill && e.battle == battle && e.round < round) {
            e.live = false;
        }
    }
    if (g_drill_melt.used) {
        RunDrillMelt(0);
    }
    DrillMelt& m = g_drill_melt;
    m = {};
    m.battle = battle;
    void* units[192];
    const int n = CollectBoardUnits(reference, units, 192);
    for (int i = 0; i < n && m.count < kMaxDrillMelt; ++i) {
        if (!units[i] || UnitIsDead(units[i]) || !DrillIsImage(units[i])) {
            continue;
        }
        BoardPosition at = {};
        void* tactics = FindCharacterTacticsObject(units[i]);
        bool kept = false;
        if (tactics && ReadTacticsPosition(tactics, &at)) {
            for (const BlitzEcho& e : g_blitz_echoes) {
                kept = kept || (e.live && e.drill && e.battle == battle && e.ix == at.x && e.iy == at.y);
            }
        }
        if (!kept) {
            m.units[m.count++] = units[i];
        }
    }
    if (m.count == 0) {
        return;
    }
    m.used = true;
    if (!QueueGameCallback(reference, &RunDrillMelt, 0)) {
        RunDrillMelt(0);
    }
}

void DrillTurnBegin(void* character) {
    if (g_drill_rule_count == 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    const int round = BattleRound(character);
    if (battle != g_drill_battle) {
        g_drill_battle = battle;
        g_drill_round = round;
        g_drill_run = {};
        g_drill_capture = {};
        g_drill_melt = {};
    }
    if (round > g_drill_round) {
        g_drill_round = round;
        DrillMeltOld(character, round);
    }
    const DrillRule* rule = DrillRuleFor(character);
    if (!rule || UnitIsDead(character)) {
        return;
    }
    DrillRun& r = g_drill_run;
    r = {};
    r.owner = character;
    ReadCharacterGeneration(character, &r.generation);
    lstrcpynA(r.echo, rule->echo, sizeof(r.echo));
    lstrcpynA(r.image, rule->image, sizeof(r.image));
    const int turn = TurnCountOf(character);
    int born[kMaxDrillSteps] = {};
    for (const BlitzEcho& e : g_blitz_echoes) {
        if (!e.live || !e.drill || e.battle != battle || e.owner != character ||
            e.owner_generation != r.generation || e.round != round || e.born_turn >= turn ||
            r.count >= kMaxDrillSteps) {
            continue;
        }
        int at = r.count++;
        while (at > 0 && born[at - 1] > e.born_turn) {
            born[at] = born[at - 1];
            r.xy[at][0] = r.xy[at - 1][0];
            r.xy[at][1] = r.xy[at - 1][1];
            --at;
        }
        born[at] = e.born_turn;
        r.xy[at][0] = e.ix;
        r.xy[at][1] = e.iy;
    }
    if (g_log && InterlockedIncrement(&g_drill_logs) <= 120) {
        char text[120];
        wsprintfA(text, "drill_echo: his turn %d (round %d), %d image(s) to repeat", turn, round, r.count);
        Log(kOwner, text);
    }
    if (r.count == 0) {
        r = {};
        return;
    }
    if (!QueueGameCallback(character, &RunDrillStep, 0)) {
        RunDrillStep(0);
    }
}
