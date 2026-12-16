constexpr int kMaxBombFlings = 8;
constexpr int kMaxBombFlingUnits = 128;

struct PendingBombFling {
    void* caster;
    void* battle;
    BoardPosition tile;
    char tag[48];
    bool enemies;
};
PendingBombFling g_bomb_flings[kMaxBombFlings] = {};
int g_bomb_fling_next = 0;
volatile LONG g_logged_bomb_fling = 0;
volatile LONG g_logged_bomb_fling_none = 0;
volatile LONG g_logged_bomb_fling_blocked = 0;
volatile LONG g_logged_bomb_fling_empty = 0;
volatile LONG g_logged_juggle = 0;

bool FlingSideFits(void* caster, void* unit, bool enemies) {
    if (!enemies) {
        return true;
    }
    int caster_side = 0;
    int unit_side = 0;
    return ReadAt(caster, kCharacterFactionOffset, &caster_side) &&
           ReadAt(unit, kCharacterFactionOffset, &unit_side) &&
           (caster_side == 2) != (unit_side == 2);
}

void* NearestTaggedUnit(void* caster, const char* tag, bool enemies = false) {
    void* caster_object = FindCharacterTacticsObject(caster);
    BoardPosition from;
    if (!tag || !tag[0] || !caster_object || !ReadTacticsPosition(caster_object, &from)) {
        return nullptr;
    }
    void* units[kMaxBombFlingUnits];
    const int n = CollectBoardUnits(caster, units, kMaxBombFlingUnits);
    void* best = nullptr;
    int best_distance = 0;
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        if (!unit || unit == caster || ReadHealthPlusShield(unit) <= 0 ||
            !UnitHasRingTag(unit, tag) || !FlingSideFits(caster, unit, enemies)) {
            continue;
        }
        void* object = FindCharacterTacticsObject(unit);
        BoardPosition at;
        if (!object || !ReadTacticsPosition(object, &at)) {
            continue;
        }
        const int dx = at.x > from.x ? at.x - from.x : from.x - at.x;
        const int dy = at.y > from.y ? at.y - from.y : from.y - at.y;
        const int distance = dx > dy ? dx : dy;
        if (!best || distance < best_distance) {
            best = unit;
            best_distance = distance;
        }
    }
    return best;
}

struct FlungMark {
    void* unit;
    void* battle;
    unsigned seq;
};
constexpr int kMaxFlungMarks = 32;
FlungMark g_flung_marks[kMaxFlungMarks] = {};
int g_flung_mark_next = 0;
unsigned g_fling_seq = 0;

unsigned FlungSeqOf(void* unit) {
    void* battle = ReadBattleKey(unit);
    for (const FlungMark& mark : g_flung_marks) {
        if (mark.unit == unit && mark.battle == battle) {
            return mark.seq;
        }
    }
    return 0;
}

void MarkFlung(void* unit) {
    void* battle = ReadBattleKey(unit);
    for (FlungMark& mark : g_flung_marks) {
        if (mark.unit == unit && mark.battle == battle) {
            mark.seq = ++g_fling_seq;
            return;
        }
    }
    g_flung_marks[g_flung_mark_next] = {unit, battle, ++g_fling_seq};
    g_flung_mark_next = (g_flung_mark_next + 1) % kMaxFlungMarks;
}

void* PickFlingUnit(void* caster, const char* tag, bool enemies) {
    void* caster_object = FindCharacterTacticsObject(caster);
    BoardPosition from;
    if (!tag || !tag[0] || !caster_object || !ReadTacticsPosition(caster_object, &from)) {
        return nullptr;
    }
    void* units[kMaxBombFlingUnits];
    const int n = CollectBoardUnits(caster, units, kMaxBombFlingUnits);
    void* best = nullptr;
    unsigned best_seq = 0;
    int best_distance = 0;
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        if (!unit || unit == caster || ReadHealthPlusShield(unit) <= 0 ||
            !UnitHasRingTag(unit, tag) || !FlingSideFits(caster, unit, enemies)) {
            continue;
        }
        void* object = FindCharacterTacticsObject(unit);
        BoardPosition at;
        if (!object || !ReadTacticsPosition(object, &at)) {
            continue;
        }
        const int dx = at.x > from.x ? at.x - from.x : from.x - at.x;
        const int dy = at.y > from.y ? at.y - from.y : from.y - at.y;
        const int distance = dx > dy ? dx : dy;
        const unsigned seq = FlungSeqOf(unit);
        if (!best || seq < best_seq || (seq == best_seq && distance < best_distance)) {
            best = unit;
            best_seq = seq;
            best_distance = distance;
        }
    }
    return best;
}

void RunBombFling(std::uintptr_t payload) {
    PendingBombFling job = g_bomb_flings[payload % kMaxBombFlings];
    g_bomb_flings[payload % kMaxBombFlings] = {};
    if (!job.caster || !FollowUpCharacterAlive(job.caster) ||
        ReadBattleKey(job.caster) != job.battle || !g_original_tactics_move) {
        return;
    }
    void* unit = PickFlingUnit(job.caster, job.tag, job.enemies);
    void* object = unit ? FindCharacterTacticsObject(unit) : nullptr;
    if (!object) {
        LogOnce(&g_logged_bomb_fling_empty, kOwner, "fling_tag: no unit with the tag to fling");
        return;
    }
    if (!DukeTileFree(job.caster, job.tile)) {
        LogOnce(&g_logged_bomb_fling_blocked, kOwner, "fling_tag: the landing tile was taken");
        return;
    }
    MoveWithMirrorSlide(object, job.tile, nullptr, true);
    MarkFlung(unit);
    LogOnce(&g_logged_bomb_fling, kOwner, "fling_tag: flung a unit");
}

void BombFlingOnTrigger(void* ability, void* caster, const void* turn_action) {
    const AbilityKeywordInfo* keywords = ability ? AbilityKeywords(ability) : nullptr;
    if (!keywords || !keywords->fling_tag[0] || !caster) {
        return;
    }
    std::uint64_t raw = 0;
    BoardPosition at;
    if (!ReadTurnActionTarget(turn_action, &raw) || !ReadBoardPosition(raw, &at)) {
        LogOnce(&g_logged_bomb_fling_none, kOwner, "fling_tag: the cast had no readable target tile");
        return;
    }
    const int slot = g_bomb_fling_next;
    g_bomb_fling_next = (g_bomb_fling_next + 1) % kMaxBombFlings;
    PendingBombFling& job = g_bomb_flings[slot];
    job = {};
    job.caster = caster;
    job.battle = ReadBattleKey(caster);
    job.tile = at;
    lstrcpynA(job.tag, keywords->fling_tag, sizeof(job.tag));
    job.enemies = keywords->fling_enemies;
    if (!QueueGameCallback(caster, &RunBombFling, static_cast<std::uintptr_t>(slot))) {
        RunBombFling(static_cast<std::uintptr_t>(slot));
    }
}

bool BombFlingBlocked(void* ability, void* caster) {
    const AbilityKeywordInfo* keywords = ability ? AbilityKeywords(ability) : nullptr;
    if (!keywords || !keywords->fling_tag[0] || !caster) {
        return false;
    }
    return NearestTaggedUnit(caster, keywords->fling_tag, keywords->fling_enemies) == nullptr;
}

struct JuggleGiven {
    void* character;
    void* battle;
    int stacks;
};
JuggleGiven g_juggle_given[8] = {};

JuggleGiven* FindJuggleGiven(void* character) {
    void* battle = ReadBattleKey(character);
    for (JuggleGiven& entry : g_juggle_given) {
        if (entry.character == character && entry.battle == battle) {
            return &entry;
        }
    }
    for (JuggleGiven& entry : g_juggle_given) {
        if (!entry.character || !FollowUpCharacterAlive(entry.character) ||
            ReadBattleKey(entry.character) != entry.battle) {
            entry = {character, battle, 0};
            return &entry;
        }
    }
    return nullptr;
}

void JuggleTurnBegin(void* character) {
    if (!character) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "juggle_bombs") || !rule.passive[0] ||
            !UnitHasRingTag(character, rule.passive)) {
            continue;
        }
        char tag[48] = {};
        char status[kIdBufSize] = {};
        if (!GetRuleArg(rule.args, "tag", tag, sizeof(tag)) ||
            !GetRuleArg(rule.args, "full", status, sizeof(status)) || !tag[0] || !status[0]) {
            continue;
        }
        const int max = RuleArgInt(rule.args, "max", 3);
        void* units[kMaxBombFlingUnits];
        const int n = CollectBoardUnits(character, units, kMaxBombFlingUnits);
        int count = 0;
        for (int k = 0; k < n; ++k) {
            if (units[k] && units[k] != character && ReadHealthPlusShield(units[k]) > 0 &&
                UnitHasRingTag(units[k], tag)) {
                ++count;
            }
        }
        const int want = count >= max ? 1 : 0;
        JuggleGiven* given = FindJuggleGiven(character);
        int have = 0;
        if (!ReadLiveStatusStacksByName(character, status, &have)) {
            have = given && given->stacks > 0 ? given->stacks : 0;
        }
        if (want != have) {
            DispatchStatusThroughChain(character, status, want - have, character);
        }
        if (given) {
            given->stacks = want;
        }
        if (g_log && InterlockedIncrement(&g_logged_juggle) <= 30) {
            char text[160];
            wsprintfA(text, "juggle_bombs: %d of %d on the board, %s %d -> %d", count, max, status,
                      have, want);
            Log(kOwner, text);
        }
    }
}
