constexpr int kMaxStoreSnackStates = 16;

struct StoreSnackState {
    void* unit;
    void* battle;
    char id[kIdBufSize];
};
StoreSnackState g_store_snack_states[kMaxStoreSnackStates] = {};
int g_store_snack_next = 0;

struct PendingSnack {
    void* caster;
    void* battle;
    BoardPosition tile;
    char id[kIdBufSize];
};
PendingSnack g_snack_applying = {};
PendingSnack g_snack_collects[kMaxStoreSnackStates] = {};
int g_snack_collect_next = 0;
volatile LONG g_logged_store_pickup = 0;
volatile LONG g_logged_snack_spawn = 0;
volatile LONG g_logged_snack_collect = 0;

StoreSnackState* FindStoreSnackState(void* unit, bool create) {
    if (!unit) {
        return nullptr;
    }
    void* battle = ReadBattleKey(unit);
    for (StoreSnackState& state : g_store_snack_states) {
        if (state.unit == unit && state.battle == battle) {
            return &state;
        }
    }
    if (!create) {
        return nullptr;
    }
    StoreSnackState& slot = g_store_snack_states[g_store_snack_next];
    g_store_snack_next = (g_store_snack_next + 1) % kMaxStoreSnackStates;
    slot = {};
    slot.unit = unit;
    slot.battle = battle;
    return &slot;
}

void* StoreSnackUnitAt(void* reference, const BoardPosition& tile, bool want_pickup) {
    const void* const* objects = nullptr;
    std::uint32_t count = 0;
    if (!ReadBoardCellObjects(reference, tile, &objects, &count)) {
        return nullptr;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        void* unit = nullptr;
        if (objects[i] && ReadTacticsObjectCharacter(objects[i], &unit) && unit &&
            (UnitDataHasTag(unit, "pickup") > 0) == want_pickup) {
            return unit;
        }
    }
    return nullptr;
}

bool UnitDataId(void* unit, char* out, SIZE_T capacity) {
    const char* field = static_cast<const char*>(unit) + kCharacterGonOffset;
    if (!unit || !IsReadableAddress(field, sizeof(void*))) {
        return false;
    }
    const char* gon = *reinterpret_cast<const char* const*>(field);
    return gon && IsReadableAddress(gon + 0x88, 0x20) && StdStringReadValue(gon + 0x88, out, capacity) &&
           out[0];
}

void StoreSnackBeforeApply(void* ability, std::uint64_t tile) {
    const AbilityKeywordInfo* keywords = ability ? AbilityKeywords(ability) : nullptr;
    if (!keywords || (!keywords->store_pickup && !keywords->snack)) {
        return;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition at;
    if (!caster || !ReadBoardPosition(tile, &at)) {
        return;
    }
    if (keywords->store_pickup) {
        void* pickup = StoreSnackUnitAt(caster, at, true);
        StoreSnackState* state = pickup ? FindStoreSnackState(caster, true) : nullptr;
        if (!state || !UnitDataId(pickup, state->id, sizeof(state->id))) {
            return;
        }
        DispatchStatusThroughChain(pickup, "Vaporize", 1, caster);
        LogOnce(&g_logged_store_pickup, kOwner, "store_pickup: a pickup was stored");
        return;
    }
    StoreSnackState* state = FindStoreSnackState(caster, false);
    if (!state || !state->id[0]) {
        return;
    }
    g_snack_applying = {caster, ReadBattleKey(caster), at, {}};
    lstrcpynA(g_snack_applying.id, state->id, kIdBufSize);
}

void RunSnackCollect(std::uintptr_t payload) {
    PendingSnack job = g_snack_collects[payload % kMaxStoreSnackStates];
    g_snack_collects[payload % kMaxStoreSnackStates] = {};
    if (!job.caster || !FollowUpCharacterAlive(job.caster) || ReadBattleKey(job.caster) != job.battle) {
        return;
    }
    void* pickup = StoreSnackUnitAt(job.caster, job.tile, true);
    char id[kIdBufSize] = {};
    if (!pickup || !UnitDataId(pickup, id, sizeof(id)) || !TextEquals(id, job.id)) {
        return;
    }
    void* collector = StoreSnackUnitAt(job.caster, job.tile, false);
    if (!collector) {
        collector = job.caster;
    }
    DispatchStatusThroughChain(pickup, "CollectsPickups", 1, collector);
    LogOnce(&g_logged_snack_collect, kOwner, "snack: the stored pickup was eaten");
}

void StoreSnackAfterApply(void* ability) {
    if (!g_snack_applying.caster) {
        return;
    }
    PendingSnack job = g_snack_applying;
    g_snack_applying = {};
    if (!ability || AbilityCaster(ability) != job.caster) {
        return;
    }
    StoreSnackState* state = FindStoreSnackState(job.caster, false);
    if (state) {
        state->id[0] = 0;
    }
    const int slot = g_snack_collect_next;
    g_snack_collect_next = (g_snack_collect_next + 1) % kMaxStoreSnackStates;
    g_snack_collects[slot] = job;
    if (!QueueGameCallback(job.caster, &RunSnackCollect, static_cast<std::uintptr_t>(slot))) {
        RunSnackCollect(static_cast<std::uintptr_t>(slot));
    }
}

void StoreSnackSpawnName(void* name) {
    if (!g_snack_applying.caster || !name || !g_string_assign || !g_snack_applying.id[0]) {
        return;
    }
    g_string_assign(name, g_snack_applying.id, StringLength(g_snack_applying.id));
    LogOnce(&g_logged_snack_spawn, kOwner, "snack: the spawn became the stored pickup");
}

bool StoreSnackBlocked(void* ability, void* caster) {
    const AbilityKeywordInfo* keywords = ability ? AbilityKeywords(ability) : nullptr;
    if (!keywords || !keywords->snack || !caster) {
        return false;
    }
    const StoreSnackState* state = FindStoreSnackState(caster, false);
    return !state || !state->id[0];
}
