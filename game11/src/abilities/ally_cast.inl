constexpr int kMaxAllyCastSlots = 16;

struct AllyCastPending {
    void* unit;
    char ability[48];
    BoardPosition target;
};
AllyCastPending g_ally_cast_pending[kMaxAllyCastSlots] = {};
int g_ally_cast_pending_next = 0;
volatile LONG g_ally_cast_logs = 0;
volatile LONG g_logged_ally_cast_no_cat = 0;
volatile LONG g_logged_ally_cast_missing = 0;

bool RandomCatTile(void* const* units, int count, BoardPosition* out) {
    int seen = 0;
    for (int i = 0; i < count; ++i) {
        void* unit = units[i];
        BoardPosition at{};
        void* tactics = unit ? FindCharacterTacticsObject(unit) : nullptr;
        if (!unit || !ReactingUnitAlive(unit) || !CharacterHasCatData(unit) || !tactics ||
            !ReadTacticsPosition(tactics, &at)) {
            continue;
        }
        ++seen;
        if (NextUnitReactionRandom() % static_cast<std::uint64_t>(seen) == 0) {
            *out = at;
        }
    }
    return seen > 0;
}

void RunAllyCast(std::uintptr_t payload) {
    const AllyCastPending pending = g_ally_cast_pending[payload % kMaxAllyCastSlots];
    if (!ReactingUnitAlive(pending.unit)) {
        return;
    }
    if (!CastUnitAbilityAt(pending.unit, pending.ability, pending.target)) {
        LogOnce(&g_logged_ally_cast_missing, kOwner, "ally_cast: the ally has no such ability; nothing cast");
        return;
    }
    if (g_log && InterlockedIncrement(&g_ally_cast_logs) <= 30) {
        char text[128];
        wsprintfA(text, "ally_cast: %s cast at %d,%d", pending.ability, pending.target.x, pending.target.y);
        Log(kOwner, text);
    }
}

void AllyCastOnTrigger(void* ability, void* caster) {
    if (!ability || !caster) {
        return;
    }
    const AbilityKeywordInfo* info = AbilityKeywords(ability);
    if (!info || !info->ally_cast[0] || !info->ally_cast_tag[0]) {
        return;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(caster, units, kMaxUnits);
    BoardPosition target{};
    if (!RandomCatTile(units, n, &target)) {
        LogOnce(&g_logged_ally_cast_no_cat, kOwner, "ally_cast: no living cat on the board; nothing cast");
        return;
    }
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        if (unit == caster || !ReactingUnitAlive(unit) || !UnitHasRingTag(unit, info->ally_cast_tag) ||
            (g_original_character_is_enemy && g_original_character_is_enemy(unit, caster, 0))) {
            continue;
        }
        const int slot = g_ally_cast_pending_next;
        g_ally_cast_pending_next = (g_ally_cast_pending_next + 1) % kMaxAllyCastSlots;
        AllyCastPending& pending = g_ally_cast_pending[slot];
        pending.unit = unit;
        lstrcpynA(pending.ability, info->ally_cast, sizeof(pending.ability));
        pending.target = target;
        QueueGameCallback(unit, &RunAllyCast, static_cast<std::uintptr_t>(slot));
    }
}
