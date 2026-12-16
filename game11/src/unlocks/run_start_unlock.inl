constexpr std::uint32_t kStartAdventureBodyRva = 0x3B10B0;
constexpr unsigned char kExpectedStartAdventureBodyPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74,
    0x24, 0x20, 0x55, 0x57, 0x41, 0x54, 0x41, 0x56,
};
using StartAdventureBodyFn = void(__fastcall*)(void* lambda_data);
StartAdventureBodyFn g_original_start_adventure_body = nullptr;
constexpr int kFoolUnlockChance = 10;

struct RunStartState {
    bool armed;
};
RunStartState g_run_start = {false};
std::uint64_t g_run_start_random = 0;
volatile LONG g_run_start_logs = 0;

void AddBuiltInRunStartUnlocks() {
    for (int i = 0; i < g_class_unlock_count; ++i) {
        if (TextEquals(g_class_unlocks[i].target, "TaintedJester") &&
            TextEquals(g_class_unlocks[i].when, "run_start")) {
            return;
        }
    }
    if (g_class_unlock_count >= kMaxClassUnlocks) {
        return;
    }
    ClassUnlockRule& rule = g_class_unlocks[g_class_unlock_count++];
    rule = {};
    lstrcpynA(rule.target, "TaintedJester", sizeof(rule.target));
    lstrcpynA(rule.from, "Jester", sizeof(rule.from));
    lstrcpynA(rule.when, "run_start", sizeof(rule.when));
    lstrcpynA(rule.unlock, "reat_unlock_TaintedJester", sizeof(rule.unlock));
    rule.chance = kFoolUnlockChance;
    rule.glitch_ms = 1200;
}

void StandNamesNewRun();
void RunStatsNewRun();
void SinsNewRun();
void CheckPostCreatorRetroactiveUnlock();
void QueueCatTalkRunStart();
void HouseYardRestoreInventory(void* specific_inventory);

void MoundIncineratorRememberGear();
void GearSoloRememberRun();
void MoundTicketForgetFight();
void MoundCouchRememberRun();
void MoundFloodDeparted();

void RunStartGrantArm();

void __fastcall Hook_StartAdventureBody(void* lambda_data) {
    RunStartGrantArm();
    HouseYardRestoreInventory(nullptr);
    if (g_original_start_adventure_body) {
        HouseReworkEvent(house_rework::Event::DepartureBefore);
        HouseAwayLeaving();
        g_original_start_adventure_body(lambda_data);
        HouseReworkEvent(house_rework::Event::DepartureAfter);
        HouseAwayLeft();
        MoundIncineratorRememberGear();
        MoundCouchRememberRun();
        MoundTicketForgetFight();
        GearSoloRememberRun();
        MoundFloodDeparted();
        QueueCatTalkRunStart();
    }
    CheckPostCreatorRetroactiveUnlock();
    StandNamesNewRun();
    RunStatsNewRun();
    SinsNewRun();
    for (int i = 0; i < g_class_unlock_count; ++i) {
        if (TextEquals(g_class_unlocks[i].when, "run_start")) {
            g_run_start.armed = true;
            Log(kOwner, "class_unlock (run_start): a new run started");
            return;
        }
    }
}

int RunStartRoll(int range) {
    if (!g_run_start_random) {
        LARGE_INTEGER counter = {};
        QueryPerformanceCounter(&counter);
        g_run_start_random = static_cast<std::uint64_t>(counter.QuadPart) ^
                             (static_cast<std::uint64_t>(GetTickCount64()) << 17) ^
                             0xD1B54A32D192ED03ull;
    }
    g_run_start_random ^= g_run_start_random << 13;
    g_run_start_random ^= g_run_start_random >> 7;
    g_run_start_random ^= g_run_start_random << 17;
    return static_cast<int>(g_run_start_random % static_cast<std::uint64_t>(range));
}

struct RunStartGlitchJob {
    void* unit;
    int rule;
};
RunStartGlitchJob g_run_start_glitch = {};

void FinishRunStartGlitch(std::uintptr_t) {
    RunStartGlitchJob job = g_run_start_glitch;
    g_run_start_glitch = {};
    if (!job.unit || !HealthFieldsReadable(job.unit) ||
        *reinterpret_cast<const int*>(static_cast<const char*>(job.unit) +
                                      kCharacterCurrentHealthOffset) <= 0 ||
        ClassUnlockRuleFor(job.unit, "run_start") != job.rule) {
        Log(kOwner, "class_unlock (run_start): glitched unit gone or changed, no class change");
        return;
    }
    ConvertUnitForRule(job.unit, job.rule);
}

void CheckRunStartUnlocks(void* character) {
    if (!g_run_start.armed || !character ||
        !IsReadableAddress(static_cast<const char*>(character) + kCharacterFactionOffset,
                           sizeof(int))) {
        return;
    }
    const int turn_faction = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterFactionOffset);
    if ((turn_faction != 0 && turn_faction != 1) || !ShieldUnitCatData(character)) {
        return;
    }
    void* cats[16];
    const int n = CollectPlayerCats(character, cats, 16);
    if (n <= 0) {
        return;
    }
    g_run_start.armed = false;
    for (int i = 0; i < g_class_unlock_count; ++i) {
        const ClassUnlockRule& r = g_class_unlocks[i];
        if (!TextEquals(r.when, "run_start")) {
            continue;
        }
        void* candidates[16];
        int count = 0;
        for (int c = 0; c < n; ++c) {
            if (ClassUnlockRuleFor(cats[c], "run_start") == i) {
                candidates[count++] = cats[c];
            }
        }
        if (count == 0) {
            if (g_log && InterlockedIncrement(&g_run_start_logs) <= 40) {
                char text[200];
                wsprintfA(text,
                          "class_unlock (run_start): no %s on the team (or %s already unlocked), %d cats checked",
                          r.from, r.target, n);
                Log(kOwner, text);
            }
            continue;
        }
        const int chance = r.chance > 0 ? r.chance : 100;
        const int roll = RunStartRoll(100);
        if (g_log && InterlockedIncrement(&g_run_start_logs) <= 40) {
            char text[160];
            wsprintfA(text, "class_unlock (run_start): %s roll %d of 100, needs below %d",
                      r.target, roll, chance);
            Log(kOwner, text);
        }
        if (roll < chance) {
            void* unit = candidates[RunStartRoll(count)];
            if (r.glitch_ms > 0 && !g_run_start_glitch.unit &&
                StartUnitGlitch(unit, r.glitch_ms, &FinishRunStartGlitch, 0)) {
                g_run_start_glitch = {unit, i};
            } else {
                ConvertUnitForRule(unit, i);
            }
        }
    }
}
