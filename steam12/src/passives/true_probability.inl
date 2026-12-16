constexpr std::uint32_t kRollChanceRva = 0x970E50;
constexpr unsigned char kExpectedRollChancePrologue[] = {
    0x48, 0x83, 0xEC, 0x38, 0x0F, 0x57, 0xD2, 0x0F,
    0x29, 0x74, 0x24, 0x20, 0x66, 0x0F, 0x2F, 0xC2,
};
constexpr std::uint32_t kRollHitReturnRva = 0x11581E;
constexpr std::uint32_t kRollCritReturnRva = 0x115CBE;
constexpr std::uint32_t kRollStatusReturnRvas[] = {0x115DBC, 0x116382, 0x116780, 0x1169E4};

using RollChanceFn = bool(__fastcall*)(double chance, double bias, void* rng);
RollChanceFn g_original_roll_chance = nullptr;

char g_true_probability_passive[kIdBufSize] = {};
int g_true_probability_count = 0;
struct TrueProbabilityState {
    void* owner;
    void* battle;
    int level;
};
TrueProbabilityState g_true_probability = {};
void* g_true_probability_hit_victim = nullptr;
void* g_true_probability_hit_attacker = nullptr;
volatile LONG g_logged_true_probability1 = 0;
volatile LONG g_logged_true_probability2 = 0;

struct TrueProbabilityHitScope {
    void* victim_before;
    void* attacker_before;
    TrueProbabilityHitScope(void* victim, const void* damage_instance)
        : victim_before(g_true_probability_hit_victim),
          attacker_before(g_true_probability_hit_attacker) {
        g_true_probability_hit_victim = victim;
        g_true_probability_hit_attacker = damage_instance ? DamageInstanceAttacker(damage_instance) : nullptr;
    }
    ~TrueProbabilityHitScope() {
        g_true_probability_hit_victim = victim_before;
        g_true_probability_hit_attacker = attacker_before;
    }
};

void BuildTrueProbabilityRules() {
    g_true_probability_count = 0;
    g_true_probability_passive[0] = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "true_probability") && rule.passive[0]) {
            CopyRuleText(g_true_probability_passive, kIdBufSize, rule.passive);
            g_true_probability_count = 1;
            break;
        }
    }
    g_true_probability = {};
}

void TrueProbabilityTurnBegin(void* character) {
    if (g_true_probability_count == 0 || !character) {
        return;
    }
    constexpr int kMaxUnits = 96;
    void* units[kMaxUnits];
    const int n = CollectBoardUnits(character, units, kMaxUnits);
    TrueProbabilityState found = {};
    for (int i = 0; i < n; ++i) {
        const int level = DukePassiveLevel(units[i], g_true_probability_passive);
        if (level <= 0 || !DukeAlive(units[i])) {
            continue;
        }
        if (!found.owner || (level == 1 && found.level != 1)) {
            found = {units[i], ReadBattleKey(character), level};
        }
    }
    g_true_probability = found;
}

bool TrueProbabilityLive() {
    const TrueProbabilityState& tp = g_true_probability;
    if (!tp.owner || !tp.battle || !CombatScreenUp()) {
        return false;
    }
    void* turn = g_current_turn_character;
    return turn && ReadBattleKey(turn) == tp.battle && DukeAlive(tp.owner);
}

void TrueProbabilityBattleEnd() {
    g_true_probability = {};
    g_true_probability_hit_victim = nullptr;
    g_true_probability_hit_attacker = nullptr;
}

bool TrueProbabilityOurSide(void* owner, void* unit) {
    return unit && (unit == owner || !DukeIsEnemy(owner, unit));
}

bool TrueProbabilityStatusIsBad(const void* entry) {
    if (!entry || !IsReadableAddress(entry, 0x18)) {
        return false;
    }
    const char* name = *static_cast<const char* const*>(entry);
    char text[kIdBufSize] = {};
    for (int i = 0; i + 1 < kIdBufSize; ++i) {
        if (!name || !IsReadableAddress(name + i, 1) || !name[i]) {
            break;
        }
        text[i] = name[i];
    }
    if (!text[0]) {
        return false;
    }
    if (TextEquals(text, "Die")) {
        return true;
    }
    GameString status;
    if (!InitGameString(&status, text)) {
        return false;
    }
    const int amount = *reinterpret_cast<const int*>(static_cast<const char*>(entry) + 8);
    const bool bad = StatusIsDebuff(&status, amount);
    FreeGameString(&status);
    return bad;
}

void* TrueProbabilityActor() {
    if (g_duke_applying_ability) {
        if (void* caster = AbilityCaster(g_duke_applying_ability)) {
            return caster;
        }
    }
    if (g_duke_trigger_ability) {
        if (void* caster = AbilityCaster(g_duke_trigger_ability)) {
            return caster;
        }
    }
    if (g_true_probability_hit_attacker) {
        return g_true_probability_hit_attacker;
    }
    return g_current_turn_character;
}

int TrueProbabilityTier2(std::uint32_t site, const void* entry) {
    void* owner = g_true_probability.owner;
    void* victim = g_true_probability_hit_victim;
    void* attacker = g_true_probability_hit_attacker;
    if (site == kRollHitReturnRva && victim) {
        return (attacker == owner || !TrueProbabilityOurSide(owner, victim)) ? 1 : -1;
    }
    if (site == kRollCritReturnRva && victim) {
        const bool hurts_us = TrueProbabilityOurSide(owner, victim) &&
                              (victim == owner || (attacker && !TrueProbabilityOurSide(owner, attacker)));
        return hurts_us ? 0 : -1;
    }
    for (std::uint32_t status_site : kRollStatusReturnRvas) {
        if (site != status_site || !victim) {
            continue;
        }
        if (TrueProbabilityStatusIsBad(entry)) {
            const bool hurts_us = TrueProbabilityOurSide(owner, victim) &&
                                  (victim == owner || (attacker && !TrueProbabilityOurSide(owner, attacker)));
            return hurts_us ? 0 : -1;
        }
        return TrueProbabilityOurSide(owner, victim) ? -1 : 0;
    }
    void* actor = TrueProbabilityActor();
    return (actor && !TrueProbabilityOurSide(owner, actor)) ? 0 : -1;
}

bool TrueProbabilityRollResult(double chance, double bias, void* rng, void* caller_rbx,
                               std::uint32_t site) {
    RollChanceFn original = g_original_roll_chance;
    if (!(chance > 0.0 && chance < 1.0) || !TrueProbabilityLive()) {
        return original ? original(chance, bias, rng) : false;
    }
    if (g_true_probability.level == 1) {
        LogOnce(&g_logged_true_probability1, kOwner, "true_probability: a chance was set to 0 (tier 1)");
        return site == kRollHitReturnRva;
    }
    const int forced = TrueProbabilityTier2(site, caller_rbx);
    if (forced < 0) {
        return original ? original(chance, bias, rng) : false;
    }
    LogOnce(&g_logged_true_probability2, kOwner, "true_probability: a bad chance was set to 0 (tier 2)");
    return forced == 1;
}

bool __fastcall TrueProbabilityRoll(double chance, double bias, void* rng, void* caller_rbx) {
    ProfileScope profile_scope(kProfRollChance);
    const std::uint32_t site = static_cast<std::uint32_t>(
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base);
    const bool passed = TrueProbabilityRollResult(chance, bias, rng, caller_rbx, site);
    InjuryCritNoteRoll(site == kRollCritReturnRva, passed);
    return passed;
}

void* BuildTrueProbabilityStub() {
    auto* code = static_cast<unsigned char*>(
        VirtualAlloc(nullptr, 48, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!code) {
        return nullptr;
    }
    const std::uint64_t target = reinterpret_cast<std::uint64_t>(&TrueProbabilityRoll);
    const std::uint64_t rsi_site = g_game_base + kRollStatusReturnRvas[3];
    const unsigned char head[] = {0x49, 0x89, 0xD9, 0x48, 0xB8};
    MemoryCopyBytes(code, head, sizeof(head));
    MemoryCopyBytes(code + 5, &rsi_site, sizeof(rsi_site));
    const unsigned char select[] = {0x48, 0x39, 0x04, 0x24, 0x75, 0x03,
                                    0x49, 0x89, 0xF1, 0x48, 0xB8};
    MemoryCopyBytes(code + 13, select, sizeof(select));
    MemoryCopyBytes(code + 24, &target, sizeof(target));
    code[32] = 0xFF;
    code[33] = 0xE0;
    DWORD old_protect = 0;
    VirtualProtect(code, 48, PAGE_EXECUTE_READ, &old_protect);
    FlushInstructionCache(GetCurrentProcess(), code, 48);
    return code;
}
