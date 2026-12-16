constexpr int kDoubleRangedActiveOffset = 0xF0;
constexpr int kDoubleRangedNowTries = 3;
constexpr int kMaxDoubleRangedNowPending = 8;

bool ReadCharacterGeneration(const void* character, std::uint64_t* out);
bool CharacterGenerationIs(const void* character, std::uint64_t generation);

struct DoubleRangedNowPending {
    void* unit;
    void* battle;
    std::uint64_t generation;
    int tries;
};
DoubleRangedNowPending g_double_ranged_now_pending[kMaxDoubleRangedNowPending] = {};
int g_double_ranged_now_next = 0;
volatile LONG g_double_ranged_now_logs = 0;

void RunDoubleRangedNow(std::uintptr_t payload) {
    DoubleRangedNowPending& entry = g_double_ranged_now_pending[payload % kMaxDoubleRangedNowPending];
    void* unit = entry.unit;
    if (!unit || ReadBattleKey(unit) != entry.battle ||
        !CharacterGenerationIs(unit, entry.generation)) {
        entry.unit = nullptr;
        return;
    }
    char* status = FindLiveStatusByName(unit, "NextTurnDoubleRangedDamage");
    if (status && IsWritableAddress(status + kDoubleRangedActiveOffset, 1)) {
        status[kDoubleRangedActiveOffset] = 1;
        entry.unit = nullptr;
        if (g_log && InterlockedIncrement(&g_double_ranged_now_logs) <= 24) {
            Log(kOwner, "DoubleRangedNow: double ranged damage is on this turn");
        }
        return;
    }
    if (--entry.tries > 0 && QueueGameCallback(unit, &RunDoubleRangedNow, payload)) {
        return;
    }
    entry.unit = nullptr;
    if (g_log && InterlockedIncrement(&g_double_ranged_now_logs) <= 24) {
        Log(kOwner, "DoubleRangedNow: no NextTurnDoubleRangedDamage on the caster");
    }
}

void ArmDoubleRangedNow(void* caster) {
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(caster, &generation)) {
        return;
    }
    const int slot = g_double_ranged_now_next;
    g_double_ranged_now_next = (slot + 1) % kMaxDoubleRangedNowPending;
    g_double_ranged_now_pending[slot] = {caster, ReadBattleKey(caster), generation,
                                         kDoubleRangedNowTries};
    if (!QueueGameCallback(caster, &RunDoubleRangedNow, static_cast<std::uintptr_t>(slot))) {
        RunDoubleRangedNow(static_cast<std::uintptr_t>(slot));
    }
}
