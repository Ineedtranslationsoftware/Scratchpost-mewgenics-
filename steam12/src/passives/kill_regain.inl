char g_kill_regain_passive[kMaxKillRegainRules][kIdBufSize] = {};
char g_kill_regain_status[kMaxKillRegainRules][2][kIdBufSize] = {};
int g_kill_regain_bonus[kMaxKillRegainRules] = {};
int g_kill_regain_any_level[kMaxKillRegainRules] = {};
char g_kill_regain_halve_passive[kMaxKillRegainRules][kIdBufSize] = {};

struct SpentEntry {
    void* character;
    char status[kIdBufSize];
    int amount;
    ULONGLONG record_stamp;
    ULONGLONG kill_stamp;
    int kill_stale;
};
constexpr int kMaxSpentEntries = 32;
constexpr ULONGLONG kSpentWindowMs = 4000;
SpentEntry g_spent_entries[kMaxSpentEntries] = {};
int g_spent_next = 0;
volatile LONG g_logged_kill_regain = 0;
volatile LONG g_logged_kill_correction = 0;

constexpr bool kKillRegainDiag = false;

volatile LONG g_spent_diag_logs = 0;

void LogSpentNumbers(const char* what, const char* status, int a, int b) {
    if (!kKillRegainDiag || !g_log ||
        InterlockedIncrement(&g_spent_diag_logs) > 80) {
        return;
    }
    char text[200];
    wsprintfA(text, "kill_regain diag: %s %s a=%d b=%d", what, status, a, b);
    Log(kOwner, text);
}

SpentEntry* FindSpentEntry(void* character, const char* status) {
    for (SpentEntry& entry : g_spent_entries) {
        if (entry.character == character && TextEquals(entry.status, status)) {
            return &entry;
        }
    }
    SpentEntry* target = &g_spent_entries[g_spent_next];
    g_spent_next = (g_spent_next + 1) % kMaxSpentEntries;
    *target = SpentEntry{};
    target->character = character;
    CopyRuleText(target->status, sizeof(target->status), status);
    return target;
}

void RecordSpentStatus(void* character, const char* status, int amount) {
    if (!character || !status || !status[0]) {
        return;
    }
    SpentEntry* entry = FindSpentEntry(character, status);
    const ULONGLONG now = GetTickCount64();
    LogSpentNumbers("spend recorded", status, amount,
                    entry->kill_stamp ? 1 : 0);
    if (entry->kill_stamp && now - entry->kill_stamp <= kSpentWindowMs) {
        const int correction = (amount > 0 ? amount : 0) - entry->kill_stale;
        entry->kill_stamp = 0;
        entry->kill_stale = 0;
        entry->amount = 0;
        entry->record_stamp = 0;
        if (correction != 0) {
            LogOnce(&g_logged_kill_correction, kOwner,
                    "kill_regain: the kill came before the spend; corrected");
            if (DispatchVanillaEffect(character, status, correction)) {
                TrackStatusEffect(character, status, correction);
            }
        }
        return;
    }
    entry->kill_stamp = 0;
    entry->amount = amount > 0 ? amount : 0;
    entry->record_stamp = now;
}

int TakeSpentStatus(void* character, const char* status, bool arm) {
    SpentEntry* entry = FindSpentEntry(character, status);
    const ULONGLONG now = GetTickCount64();
    const bool fresh =
        entry->record_stamp && now - entry->record_stamp <= kSpentWindowMs;
    const int amount = entry->amount;
    LogSpentNumbers("kill takes record", status, amount, fresh ? 1 : 0);
    entry->amount = 0;
    entry->record_stamp = 0;
    if (arm && !fresh) {
        entry->kill_stamp = now;
        entry->kill_stale = amount;
    } else {
        entry->kill_stamp = 0;
        entry->kill_stale = 0;
    }
    return amount;
}

bool CharacterOwnsKillRegainPassive(void* character) {
    for (int i = 0; i < g_kill_regain_count; ++i) {
        if (CharacterHasPassive(character, g_kill_regain_passive[i], nullptr)) {
            return true;
        }
    }
    return false;
}

void ApplyKillRegain(void* attacker, bool victim_is_cat, bool arm) {
    for (int i = 0; i < g_kill_regain_count; ++i) {
        int level = 1;
        if (!CharacterHasPassive(attacker, g_kill_regain_passive[i], &level)) {
            continue;
        }
        if (level < g_kill_regain_any_level[i] && !victim_is_cat) {
            continue;
        }
        for (int k = 0; k < 2; ++k) {
            const char* status = g_kill_regain_status[i][k];
            if (!status[0]) {
                continue;
            }
            int spent = TakeSpentStatus(attacker, status, arm);
            int halve_level = 1;
            if (g_kill_regain_halve_passive[i][0] &&
                CharacterHasPassive(attacker, g_kill_regain_halve_passive[i],
                                    &halve_level)) {
                spent = halve_level >= 2 ? 0 : spent / 2;
            }
            const int amount = spent + g_kill_regain_bonus[i];
            if (amount <= 0) {
                continue;
            }
            LogOnce(&g_logged_kill_regain, kOwner,
                    "kill_regain: the owner killed an ally and got buffs back");
            if (DispatchVanillaEffect(attacker, status, amount)) {
                TrackStatusEffect(attacker, status, amount);
            }
        }
    }
}
