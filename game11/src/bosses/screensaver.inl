struct ScreensaverState {
    void* unit;
    void* battle;
    int dx;
    int dy;
};
constexpr int kMaxScreensavers = 8;
ScreensaverState g_screensavers[kMaxScreensavers] = {};

struct ScreensaverPending {
    void* unit;
    void* battle;
    char move[48];
};
constexpr int kMaxScreensaverPending = 4;
ScreensaverPending g_screensaver_pending[kMaxScreensaverPending] = {};
int g_screensaver_pending_next = 0;
volatile LONG g_screensaver_logs = 0;
void* g_screensaver_dash_unit = nullptr;

void ArmScreensaverDashDrag(void* character) {
    int level = 0;
    if (!character || character != g_screensaver_dash_unit || !FindDragAroundLevel(character, &level)) {
        return;
    }
    g_screensaver_dash_unit = nullptr;
    g_drag_around_executing_mover = character;
    g_drag_around_disengaged_count = 0;
    g_drag_around_moved_count = 0;
}

ScreensaverState* FindScreensaver(void* unit, void* battle) {
    for (ScreensaverState& s : g_screensavers) {
        if (s.unit == unit && s.battle == battle) {
            return &s;
        }
    }
    for (ScreensaverState& s : g_screensavers) {
        if (!s.unit || ReadBattleKey(s.unit) != s.battle) {
            s = {unit, battle, 0, 0};
            return &s;
        }
    }
    return nullptr;
}

enum ScreensaverTileKind { kScreensaverBlocked = -1, kScreensaverFree = 0, kScreensaverCat = 1 };

struct ScreensaverBox {
    int x0;
    int y0;
    int x1;
    int y1;
};

bool IsScreensaverFollower(void* unit, void* who) {
    const GimmickRule* rule = FindDragTagRule(unit);
    char follower[kIdBufSize] = {};
    return rule && GetRuleArg(rule->args, "follower", follower, sizeof(follower)) && follower[0] &&
           DragUnitHasTag(who, follower);
}

ScreensaverTileKind ScreensaverTile(void* unit, const ScreensaverBox& own, int width, int height, int x, int y) {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return kScreensaverBlocked;
    }
    if (x >= own.x0 && x <= own.x1 && y >= own.y0 && y <= own.y1) {
        return kScreensaverFree;
    }
    const BoardPosition p{x, y};
    if (!FindBlockerAtPosition(unit, p)) {
        return kScreensaverFree;
    }
    void* who = FindCharacterAtPosition(unit, p);
    if (who && who != unit && !UnitIsDead(who)) {
        if (CharacterHasCatData(who)) {
            return kScreensaverCat;
        }
        if (IsScreensaverFollower(unit, who)) {
            return kScreensaverFree;
        }
    }
    return kScreensaverBlocked;
}

ScreensaverTileKind ScreensaverBody(void* unit, const ScreensaverBox& own, int width, int height, int sx, int sy) {
    ScreensaverTileKind kind = kScreensaverFree;
    for (int y = own.y0 + sy; y <= own.y1 + sy; ++y) {
        for (int x = own.x0 + sx; x <= own.x1 + sx; ++x) {
            const ScreensaverTileKind t = ScreensaverTile(unit, own, width, height, x, y);
            if (t == kScreensaverBlocked) {
                return t;
            }
            if (t == kScreensaverCat) {
                kind = t;
            }
        }
    }
    return kind;
}

bool ScreensaverTarget(void* unit, ScreensaverState* s, const BoardPosition& here, const ScreensaverBox& own,
                       int width, int height, BoardPosition* out) {
    for (int tries = 0; tries < 4; ++tries) {
        const int nx = here.x + s->dx;
        const int ny = here.y + s->dy;
        if (ScreensaverBody(unit, own, width, height, s->dx, s->dy) != kScreensaverBlocked) {
            *out = BoardPosition{nx, ny};
            return true;
        }
        const bool block_x = ScreensaverBody(unit, own, width, height, s->dx, 0) == kScreensaverBlocked;
        const bool block_y = ScreensaverBody(unit, own, width, height, 0, s->dy) == kScreensaverBlocked;
        if (block_x) {
            s->dx = -s->dx;
        }
        if (block_y) {
            s->dy = -s->dy;
        }
        if (!block_x && !block_y) {
            s->dx = -s->dx;
            s->dy = -s->dy;
        }
    }
    return false;
}

void RunScreensaverStep(std::uintptr_t slot) {
    ScreensaverPending& entry = g_screensaver_pending[slot % kMaxScreensaverPending];
    const ScreensaverPending d = entry;
    entry = {};
    if (!d.unit || ReadBattleKey(d.unit) != d.battle || UnitIsDead(d.unit)) {
        return;
    }
    void* tactics = FindCharacterTacticsObject(d.unit);
    BoardPosition here{};
    int width = 0, height = 0;
    if (!tactics || !ReadTacticsPosition(tactics, &here) || !ReadTacticsGridSize(d.unit, &width, &height)) {
        return;
    }
    ScreensaverState* s = FindScreensaver(d.unit, d.battle);
    if (!s) {
        return;
    }
    ScreensaverBox own{here.x, here.y, here.x, here.y};
    int fx0 = 0, fy0 = 0, fx1 = 0, fy1 = 0, fw = 0, fh = 0;
    if (ReadUnitFootprint(d.unit, &fx0, &fy0, &fx1, &fy1, &fw, &fh)) {
        own = ScreensaverBox{fx0, fy0, fx1, fy1};
    }
    if (!s->dx) {
        s->dx = own.x0 + own.x1 < width - 1 ? 1 : -1;
        s->dy = own.y0 + own.y1 < height - 1 ? 1 : -1;
    }
    BoardPosition target{};
    bool moved = false;
    if (ScreensaverTarget(d.unit, s, here, own, width, height, &target)) {
        const BoardPosition heading{s->dx, s->dy};
        g_screensaver_dash_unit = d.unit;
        moved = CastUnitAbilityAt(d.unit, d.move, target, &heading);
        g_screensaver_dash_unit = nullptr;
    }
    if (g_log && InterlockedIncrement(&g_screensaver_logs) <= 40) {
        char text[200];
        if (moved) {
            wsprintfA(text, "screensaver_step: (%d, %d) -> (%d, %d), heading (%d, %d)", here.x, here.y, target.x,
                      target.y, s->dx, s->dy);
        } else {
            wsprintfA(text, "screensaver_step: stays at (%d, %d) (boxed in, or no ability %s)", here.x, here.y,
                      d.move);
        }
        Log(kOwner, text);
    }
}

void ScreensaverOnTrigger(void* ability, void* caster) {
    if (!ability || !caster) {
        return;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    if (!k->screensaver_step[0]) {
        return;
    }
    const int slot = g_screensaver_pending_next;
    g_screensaver_pending_next = (slot + 1) % kMaxScreensaverPending;
    ScreensaverPending& entry = g_screensaver_pending[slot];
    entry.unit = caster;
    entry.battle = ReadBattleKey(caster);
    CopyRuleText(entry.move, sizeof(entry.move), k->screensaver_step);
    if (!QueueGameCallback(caster, &RunScreensaverStep, static_cast<std::uintptr_t>(slot))) {
        RunScreensaverStep(static_cast<std::uintptr_t>(slot));
    }
}
