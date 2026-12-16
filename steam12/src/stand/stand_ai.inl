AiScoreCharacterFn g_original_ai_score_character = nullptr;

constexpr int kMaxAiIgnoreRules = 4;
char g_ai_ignore_passive[kMaxAiIgnoreRules][kIdBufSize] = {};
int g_ai_ignore_percent[kMaxAiIgnoreRules][2] = {};
int g_ai_ignore_penalty[kMaxAiIgnoreRules] = {};
int g_ai_redirect_percent[kMaxAiIgnoreRules] = {};
int g_ai_ignore_count = 0;

bool IsIgnoredStand(void* character) {
    StandBinding* binding = FindFlaggedStand(character);
    return binding && binding->ignored;
}

volatile LONG g_logged_stand_ai_penalty = 0;
volatile LONG g_logged_ai_ignore = 0;
struct AiIgnoreDecision {
    void* decider;
    void* target;
    bool ignoring;
};
constexpr int kMaxAiIgnoreDecisions = 256;
AiIgnoreDecision g_ai_ignore_decisions[kMaxAiIgnoreDecisions] = {};
int g_ai_ignore_next = 0;

int AiIgnorePenalty(void* decider, void* target) {
    for (int i = 0; i < g_ai_ignore_count; ++i) {
        int level = 1;
        if (!CharacterHasPassive(target, g_ai_ignore_passive[i], &level)) {
            continue;
        }
        const int percent = g_ai_ignore_percent[i][level >= 2 ? 1 : 0];
        if (percent <= 0 || !g_vanilla_character_is_enemy ||
            !g_vanilla_character_is_enemy(decider, target, 0)) {
            return 0;
        }
        for (const AiIgnoreDecision& d : g_ai_ignore_decisions) {
            if (d.decider == decider && d.target == target) {
                return d.ignoring ? g_ai_ignore_penalty[i] : 0;
            }
        }
        const bool ignoring = NextSuperstateRoll(100) < percent;
        g_ai_ignore_decisions[g_ai_ignore_next] = {decider, target, ignoring};
        g_ai_ignore_next = (g_ai_ignore_next + 1) % kMaxAiIgnoreDecisions;
        LogOnce(&g_logged_ai_ignore, kOwner,
                "ai_ignore: an enemy rolled whether to ignore an owner");
        return ignoring ? g_ai_ignore_penalty[i] : 0;
    }
    return 0;
}

struct AiRedirectHolderCache {
    unsigned turn;
    void* holder;
};
AiRedirectHolderCache g_ai_redirect_holders[kMaxAiIgnoreRules] = {};
struct AiRedirectRoll {
    void* decider;
    unsigned turn;
    bool redirect;
};
constexpr int kMaxAiRedirectRolls = 128;
AiRedirectRoll g_ai_redirect_rolls[kMaxAiRedirectRolls] = {};
int g_ai_redirect_next = 0;
volatile LONG g_logged_ai_redirect = 0;

double AiRedirectAdjust(void* decider, void* touched, double score) {
    if (!g_vanilla_character_is_enemy) {
        return score;
    }
    for (int i = 0; i < g_ai_ignore_count; ++i) {
        if (g_ai_redirect_percent[i] <= 0) {
            continue;
        }
        AiRedirectHolderCache& cache = g_ai_redirect_holders[i];
        const unsigned turn = g_turn_number;
        if (cache.turn != turn) {
            cache.turn = turn;
            cache.holder = FindPassiveHolderOnBoard(
                decider, g_ai_ignore_passive[i], 2);
        }
        void* holder = cache.holder;
        if (!holder || holder == decider ||
            !g_vanilla_character_is_enemy(decider, holder, 0)) {
            continue;
        }
        if (AiIgnorePenalty(decider, holder) <= 0) {
            continue;
        }
        const bool touches_holder = touched == holder;
        if (!touches_holder &&
            (score >= 0.0 || g_vanilla_character_is_enemy(decider, touched, 0))) {
            continue;
        }
        bool redirect = false;
        bool found = false;
        for (const AiRedirectRoll& roll : g_ai_redirect_rolls) {
            if (roll.decider == decider && roll.turn == turn) {
                redirect = roll.redirect;
                found = true;
                break;
            }
        }
        if (!found) {
            redirect = NextSuperstateRoll(100) < g_ai_redirect_percent[i];
            g_ai_redirect_rolls[g_ai_redirect_next] = {decider, turn, redirect};
            g_ai_redirect_next = (g_ai_redirect_next + 1) % kMaxAiRedirectRolls;
        }
        if (redirect) {
            LogOnce(&g_logged_ai_redirect, kOwner,
                    "ai_ignore redirect2: an enemy turned on its own side this turn");
            if (touches_holder) {
                if (score > 0.0) {
                    score = 0.0;
                }
                return score - static_cast<double>(g_ai_ignore_penalty[i]);
            }
            return -score;
        }
    }
    return score;
}

double StandMarkScoreBonus(void* decider, void* touched);
double HungerAiScoreAdjust(void* decider, void* touched, int hits, double score);
double AiSpreadScoreAdjust(void* decider, void* touched, int hits, double score);
double ThirdSideAiScore(void* decider, void* touched, double score);
double ClairOrderScore(void* decider, void* touched, double score);

double __fastcall Hook_AiScoreCharacter(void* evaluator, void* decider,
                                        void* entry, void* preset, int extra) {
    ProfileScope profile_scope(kProfAiScore);
    AiScoreCharacterFn original = g_original_ai_score_character;
    double score = original ? original(evaluator, decider, entry, preset, extra)
                            : 0.0;
    if (decider && entry && IsReadableAddress(entry, sizeof(void*))) {
        score = HungerAiScoreAdjust(decider, *reinterpret_cast<void**>(entry), extra,
                                    score);
        score = AiSpreadScoreAdjust(decider, *reinterpret_cast<void**>(entry), extra, score);
        score = ThirdSideAiScore(decider, *reinterpret_cast<void**>(entry), score);
        score = ClairOrderScore(decider, *reinterpret_cast<void**>(entry), score);
    }
    if (decider && entry && IsReadableAddress(entry, sizeof(void*))) {
        for (const StandBinding& binding : g_stand_bindings) {
            if (binding.stand == decider && binding.mark_pending &&
                binding.mark_ai) {
                score += StandMarkScoreBonus(
                    decider, *reinterpret_cast<void**>(entry));
                break;
            }
        }
    }
    if (g_ai_ignore_count > 0 && decider && entry &&
        IsReadableAddress(entry, sizeof(void*))) {
        void* ignored_target = *reinterpret_cast<void**>(entry);
        if (ignored_target && ignored_target != decider) {
            const int penalty = AiIgnorePenalty(decider, ignored_target);
            if (penalty > 0) {
                if (score > 0.0) {
                    score = 0.0;
                }
                score -= static_cast<double>(penalty);
            }
            score = AiRedirectAdjust(decider, ignored_target, score);
        }
    }
    if (!g_any_stand_ignored || !entry ||
        !IsReadableAddress(entry, sizeof(void*))) {
        return score;
    }
    void* touched = *reinterpret_cast<void**>(entry);
    if (!touched || touched == decider) {
        return score;
    }
    StandBinding* binding = FindFlaggedStand(touched);
    if (!binding || binding->ai_penalty <= 0) {
        return score;
    }
    LogOnce(&g_logged_stand_ai_penalty, kOwner,
            "stand_ai_penalty: an AI action touching the stand was scored down");
    if (score > 0.0) {
        score = 0.0;
    }
    return score - static_cast<double>(binding->ai_penalty);
}

volatile LONG g_logged_stand_ignored = 0;

bool IsSigilHiddenUnit(void* target);

bool ThirdSideEnemyOverride(void* character, void* target, bool* out);
bool HostileToAllOverride(void* a, void* b, bool* out);
bool MissileHomeFilter(void* source, void* target, std::uintptr_t back, bool enemy);

bool __fastcall Hook_CharacterIsEnemy(void* character, void* target,
                                      char include_special_cases) {
    ProfileScope profile_scope(kProfIsEnemy);
    CharacterIsEnemyFn original = g_original_character_is_enemy;
    if (target != character && IsIgnoredStand(target)) {
        LogOnce(&g_logged_stand_ignored, kOwner,
                "stand_ignored_by_enemies: a unit was told the stand is not its enemy");
        return false;
    }
    if (target != character && IsSigilHiddenUnit(target)) {
        return false;
    }
    bool hostile = false;
    if (HostileToAllOverride(character, target, &hostile)) {
        return hostile;
    }
    bool third = false;
    if (ThirdSideEnemyOverride(character, target, &third)) {
        return third;
    }
    const bool enemy = original ? original(character, target, include_special_cases) : false;
    return MissileHomeFilter(character, target,
                             reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base, enemy);
}
