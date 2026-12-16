constexpr const char* kThirdOwner = "ClassGimmicks.ThirdSide";
constexpr std::uint32_t kPlayerBrainDecideRva = 0x7789C0;
constexpr unsigned char kExpectedPlayerBrainDecidePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18, 0x4C,
};
constexpr std::uint32_t kBrainAiDecideRva = 0x8B4860;
constexpr unsigned char kExpectedBrainAiDecidePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x49,
};
constexpr int kBrainCharacterOffset = 0x38;
constexpr int kBrainAiDrivenOffset = 0x2B0;
constexpr int kCharacterDownedFlag = 0x4C2;
using BrainDecideFn = void*(__fastcall*)(void* brain, void* out, void* a3, void* a4);
BrainDecideFn g_original_player_brain_decide = nullptr;
BrainDecideFn g_brain_ai_decide = nullptr;

struct ThirdSideRule {
    char owner[kIdBufSize];
    char cls[64];
    char shunned[kIdBufSize];
    int prefer;
};
ThirdSideRule g_third_rule = {};
bool g_third_rule_on = false;

void* g_third_owner = nullptr;
std::uint64_t g_third_owner_generation = 0;
void* g_third_owner_cat = nullptr;
void* g_third_battle = nullptr;
void* g_third_scanned_battle = nullptr;
void* g_third_level = nullptr;
bool g_third_lost = false;
int g_third_enemy_side[kCharacterFactionFieldCount] = {2, 2, 2};
constexpr int kMaxThirdBrains = 16;
void* g_third_ai_brains[kMaxThirdBrains] = {};

struct ThirdFlip {
    void* unit;
    std::uint64_t generation;
    int faction[kCharacterFactionFieldCount];
};
constexpr int kMaxThirdFlips = 16;
ThirdFlip g_third_flips[kMaxThirdFlips] = {};

struct ThirdReclaim {
    void* unit;
    void* battle;
    int stage;
};
ThirdReclaim g_third_reclaims[kMaxThirdFlips] = {};

volatile LONG g_logged_third_owner = 0;
volatile LONG g_logged_third_ai = 0;
volatile LONG g_logged_third_enemy = 0;
volatile LONG g_logged_third_shunned = 0;
volatile LONG g_logged_third_lost = 0;
volatile LONG g_logged_third_flip = 0;
volatile LONG g_logged_third_unflip = 0;
volatile LONG g_logged_third_reclaim = 0;
volatile LONG g_logged_third_reclaim_turn = 0;
volatile LONG g_logged_third_prefer = 0;
volatile LONG g_logged_third_levels = 0;

void BuildThirdSideRules() {
    g_third_rule_on = false;
    g_third_rule = {};
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "third_side")) {
            continue;
        }
        CopyRuleText(g_third_rule.owner, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "class", g_third_rule.cls, sizeof(g_third_rule.cls));
        GetRuleArg(rule.args, "shunned", g_third_rule.shunned, sizeof(g_third_rule.shunned));
        g_third_rule.prefer = RuleArgInt(rule.args, "prefer", 0);
        g_third_rule_on = true;
        break;
    }
    g_third_owner = nullptr;
    g_third_battle = nullptr;
    g_third_scanned_battle = nullptr;
}

int ThirdFaction(void* unit) {
    int f[kCharacterFactionFieldCount] = {};
    return unit && ReadFactionFields(unit, f) ? f[0] : 0;
}

bool ThirdStanding(void* unit) {
    const char* p = static_cast<const char*>(unit);
    return unit && SpiralUnitIsAlive(unit) && IsReadableAddress(p + kCharacterDownedFlag, 1) &&
           !p[kCharacterDownedFlag];
}

bool ThirdIsOwnerType(void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<const char*>(character) + kTacticsObjectCatDataOffset, sizeof(void*))) {
        return false;
    }
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
    if (g_third_rule.cls[0] &&
        (!cat || !IsReadableAddress(cat + kCatDataClassStringOffset, 0x20) ||
         !StdStringEquals(cat + kCatDataClassStringOffset, g_third_rule.cls))) {
        return false;
    }
    return TextEquals(g_third_rule.owner, "*") || OwnerHasId(character, g_third_rule.owner);
}

void* ThirdOwnerFor(void* unit) {
    if (!g_third_owner || !unit) {
        return nullptr;
    }
    if (!BulletUnitLive(g_third_owner, g_third_owner_generation) ||
        ReadBattleKey(g_third_owner) != g_third_battle) {
        return nullptr;
    }
    return ReadBattleKey(unit) == g_third_battle ? g_third_owner : nullptr;
}

ThirdFlip* ThirdFlipOf(void* unit) {
    for (ThirdFlip& f : g_third_flips) {
        if (f.unit && f.unit == unit) return &f;
    }
    return nullptr;
}

ThirdReclaim* ThirdReclaimOf(void* unit) {
    for (ThirdReclaim& r : g_third_reclaims) {
        if (r.unit && r.unit == unit && r.battle == g_third_battle) return &r;
    }
    return nullptr;
}

bool ThirdIsShunned(void* unit) {
    return unit && unit != g_third_owner && (ThirdFaction(unit) == 1 || ThirdFlipOf(unit));
}

void ThirdForgetAiBrains() {
    for (void*& brain : g_third_ai_brains) {
        if (brain && IsWritableAddress(static_cast<char*>(brain) + kBrainAiDrivenOffset, 1)) {
            static_cast<char*>(brain)[kBrainAiDrivenOffset] = 0;
        }
        brain = nullptr;
    }
}

void ThirdUnflip(ThirdFlip& f) {
    if (f.unit && BulletUnitLive(f.unit, f.generation)) {
        WriteFactionFields(f.unit, f.faction);
    }
    f.unit = nullptr;
    LogOnce(&g_logged_third_unflip, kThirdOwner, "third_side: a switched cat is back on the cats' side");
}

void ThirdUnflipAll() {
    for (ThirdFlip& f : g_third_flips) {
        if (f.unit) ThirdUnflip(f);
    }
}

void ThirdCheckSides(void* reference) {
    if (!g_third_owner || g_third_lost || !ThirdOwnerFor(reference)) {
        return;
    }
    constexpr int kMaxUnits = 64;
    void* units[kMaxUnits] = {};
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    bool enemy = false;
    for (int i = 0; i < n && !enemy; ++i) {
        enemy = ThirdFaction(units[i]) == 2 && !ThirdFlipOf(units[i]) && ThirdStanding(units[i]);
    }
    if (enemy) {
        ThirdUnflipAll();
        return;
    }
    for (int i = 0; i < n; ++i) {
        void* u = units[i];
        if (u == g_third_owner || ThirdFaction(u) != 1 || !ThirdStanding(u) || ThirdFlipOf(u)) {
            continue;
        }
        for (ThirdFlip& f : g_third_flips) {
            if (f.unit || !ReadFactionFields(u, f.faction)) continue;
            f.unit = u;
            ReadCharacterGeneration(u, &f.generation);
            WriteFactionFields(u, g_third_enemy_side);
            LogOnce(&g_logged_third_flip, kThirdOwner,
                    "third_side: no enemy left, a standing cat switched sides until it is downed");
            break;
        }
    }
}

void ThirdSideTurnBegin(void* character) {
    if (!g_third_rule_on || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (battle && battle != g_third_scanned_battle) {
        g_third_scanned_battle = battle;
        g_third_owner = nullptr;
        g_third_owner_cat = nullptr;
        g_third_level = nullptr;
        g_third_lost = false;
        ThirdForgetAiBrains();
        for (ThirdFlip& f : g_third_flips) f = {};
        for (ThirdReclaim& r : g_third_reclaims) r = {};
        constexpr int kMaxUnits = 64;
        void* units[kMaxUnits] = {};
        const int n = CollectBoardUnits(character, units, kMaxUnits);
        for (int i = 0; i < n; ++i) {
            if (!g_third_owner && ThirdFaction(units[i]) == 1 && ThirdIsOwnerType(units[i]) &&
                SpiralUnitIsAlive(units[i])) {
                g_third_owner = units[i];
                ReadCharacterGeneration(units[i], &g_third_owner_generation);
                g_third_owner_cat = *reinterpret_cast<void**>(
                    static_cast<char*>(units[i]) + kTacticsObjectCatDataOffset);
                g_third_battle = battle;
            }
            if (ThirdFaction(units[i]) == 2) {
                ReadFactionFields(units[i], g_third_enemy_side);
            }
        }
        if (g_third_owner) {
            LogOnce(&g_logged_third_owner, kThirdOwner, "third_side: a battle with an owner; the other cats are on their own");
            const void* gon = g_third_rule.shunned[0] ? AbilityDefinitionGon(g_third_rule.shunned) : nullptr;
            void* node = gon ? GonFieldNode(gon, "third_side_shunned") : nullptr;
            for (int i = 0; GonNodeType(node) == 3 && i < n; ++i) {
                if (units[i] != g_third_owner && ThirdFaction(units[i]) == 1 && SpiralUnitIsAlive(units[i])) {
                    DispatchEffectNode(units[i], "ApplyPassives", node);
                    LogOnce(&g_logged_third_shunned, kThirdOwner, "third_side: a cat got the shunned passives");
                }
            }
        }
    }
    if (!g_third_owner) {
        return;
    }
    if (ThirdReclaim* r = ThirdReclaimOf(character)) {
        r->stage = 1;
        LogOnce(&g_logged_third_reclaim_turn, kThirdOwner, "third_side: a reclaimed cat's turn, played by you");
    }
    ThirdCheckSides(character);
}

void ThirdSideTurnEnd(void* character) {
    ThirdReclaim* r = g_third_owner ? ThirdReclaimOf(character) : nullptr;
    if (r && r->stage == 1) {
        *r = {};
    }
}

bool ThirdSideEnemyOverride(void* character, void* target, bool* out) {
    if (!g_third_owner || !character || !target || character == target) {
        return false;
    }
    if (character != g_third_owner && target != g_third_owner) {
        return false;
    }
    void* other = character == g_third_owner ? target : character;
    if (!ThirdOwnerFor(other)) {
        return false;
    }
    if (ThirdReclaimOf(other)) {
        *out = false;
        return true;
    }
    if (ThirdFaction(other) != 1) {
        return false;
    }
    *out = true;
    LogOnce(&g_logged_third_enemy, kThirdOwner, "third_side: the owner and a cat were told they are enemies");
    return true;
}

double ThirdSideAiScore(void* decider, void* touched, double score) {
    if (!g_third_owner || g_third_rule.prefer == 0 || touched != g_third_owner || score <= 0.0 ||
        !ThirdIsShunned(decider) || !ThirdOwnerFor(decider)) {
        return score;
    }
    LogOnce(&g_logged_third_prefer, kThirdOwner, "third_side: an AI cat leaned toward hitting the owner");
    return score * (100.0 + g_third_rule.prefer) / 100.0;
}

bool AiControlledActive(void* character);

void* __fastcall Hook_PlayerBrainDecide(void* brain, void* out, void* a3, void* a4) {
    BrainDecideFn original = g_original_player_brain_decide;
    void* character = nullptr;
    if (g_brain_ai_decide && brain &&
        IsReadableAddress(static_cast<char*>(brain) + kBrainCharacterOffset, sizeof(void*))) {
        character = *reinterpret_cast<void**>(static_cast<char*>(brain) + kBrainCharacterOffset);
    }
    if (character && AiControlledActive(character) &&
        IsWritableAddress(static_cast<char*>(brain) + kBrainAiDrivenOffset, 1)) {
        static_cast<char*>(brain)[kBrainAiDrivenOffset] = 1;
        return g_brain_ai_decide(brain, out, nullptr, a4);
    }
    if (g_third_owner && character && !g_third_lost && ThirdIsShunned(character) && ThirdOwnerFor(character) &&
        IsWritableAddress(static_cast<char*>(brain) + kBrainAiDrivenOffset, 1)) {
        ThirdReclaim* r = ThirdReclaimOf(character);
        if (r && r->stage == 1) {
            static_cast<char*>(brain)[kBrainAiDrivenOffset] = 0;
            return original ? original(brain, out, a3, a4) : out;
        }
        static_cast<char*>(brain)[kBrainAiDrivenOffset] = 1;
        bool known = false;
        for (void* b : g_third_ai_brains) known = known || b == brain;
        for (int i = 0; i < kMaxThirdBrains && !known; ++i) {
            if (!g_third_ai_brains[i]) {
                g_third_ai_brains[i] = brain;
                known = true;
            }
        }
        LogOnce(&g_logged_third_ai, kThirdOwner, "third_side: a cat's turn was handed to the AI");
        return g_brain_ai_decide(brain, out, nullptr, a4);
    }
    return original ? original(brain, out, a3, a4) : out;
}

void ThirdSideOnTrigger(void* ability, void* caster, void* turn_action) {
    if (!g_third_owner || !ability || caster != g_third_owner || !AbilityKeywords(ability)->third_side_reclaim ||
        !turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10, sizeof(std::uint64_t))) {
        return;
    }
    BoardPosition at = {};
    if (!ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(static_cast<const char*>(turn_action) + 0x10), &at)) {
        return;
    }
    void* unit = FindCharacterAtPosition(caster, at);
    if (!unit || unit == g_third_owner || ThirdFaction(unit) != 1 || ThirdFlipOf(unit) || !ThirdStanding(unit)) {
        return;
    }
    if (ThirdReclaimOf(unit)) {
        return;
    }
    for (ThirdReclaim& r : g_third_reclaims) {
        if (!r.unit) {
            r = {unit, g_third_battle, 0};
            LogOnce(&g_logged_third_reclaim, kThirdOwner, "third_side: a cat is a real ally until the end of its next turn");
            return;
        }
    }
}

struct ThirdDownEntry {
    void* unit;
    std::uint64_t generation;
};
ThirdDownEntry g_third_down[64] = {};
int g_third_down_count = 0;

void RunThirdSideLost(std::uintptr_t) {
    for (int i = 0; i < g_third_down_count; ++i) {
        ThirdDownEntry& e = g_third_down[i];
        if (e.unit && BulletUnitLive(e.unit, e.generation)) {
            DispatchVanillaEffect(e.unit, "Die", 1, e.unit);
        }
        e.unit = nullptr;
    }
    g_third_down_count = 0;
    LogOnce(&g_logged_third_lost, kThirdOwner, "third_side: the owner died, the other cats went down");
}

void ThirdSideOnDie(void* character) {
    if (!g_third_owner) {
        return;
    }
    if (ThirdFlip* f = ThirdFlipOf(character)) {
        ThirdUnflip(*f);
        return;
    }
    if (character != g_third_owner || g_third_lost) {
        return;
    }
    g_third_lost = true;
    ThirdUnflipAll();
    constexpr int kMaxUnits = 64;
    void* units[kMaxUnits] = {};
    const int n = CollectBoardUnits(character, units, kMaxUnits);
    g_third_down_count = 0;
    for (int i = 0; i < n; ++i) {
        if (units[i] != character && ThirdFaction(units[i]) == 1 && SpiralUnitIsAlive(units[i])) {
            ThirdDownEntry& e = g_third_down[g_third_down_count++];
            e.unit = units[i];
            ReadCharacterGeneration(units[i], &e.generation);
        }
    }
    if (!QueueGameCallback(character, &RunThirdSideLost, 0)) {
        RunThirdSideLost(0);
    }
}

void ThirdSideAfterDie(void* character) {
    if (g_third_owner && !g_third_lost && character != g_third_owner) {
        ThirdCheckSides(g_third_owner);
    }
}

void ThirdSideNoteLevel(void* level) {
    if (g_third_owner && !g_third_lost && ThirdOwnerFor(g_third_owner)) {
        g_third_level = level;
    }
}

constexpr int kMaxThirdLeveled = 32;
void* g_third_leveled[kMaxThirdLeveled] = {};

bool ThirdSideLeveledThisRound(void* cat_data) {
    for (void* c : g_third_leveled) {
        if (c && c == cat_data) return true;
    }
    return false;
}

void ThirdSideMarkLeveled(void* cat_data) {
    for (void*& c : g_third_leveled) {
        if (!c) {
            c = cat_data;
            return;
        }
    }
}

void ThirdSideNewRound() {
    for (void*& c : g_third_leveled) c = nullptr;
}

bool ThirdSideTakeWonLevel(void** level, void** owner_cat) {
    if (!g_third_level || !g_third_owner_cat || g_third_lost) {
        return false;
    }
    *level = g_third_level;
    *owner_cat = g_third_owner_cat;
    g_third_level = nullptr;
    LogOnce(&g_logged_third_levels, kThirdOwner, "third_side: won, the round of level-ups moves on");
    return true;
}

void InstallThirdSideHooks(MewjectorApi& api, std::uintptr_t game_base) {
    if (!PrologueMatches(game_base, kBrainAiDecideRva, kExpectedBrainAiDecidePrologue,
                         sizeof(kExpectedBrainAiDecidePrologue)) ||
        !PrologueMatches(game_base, kPlayerBrainDecideRva, kExpectedPlayerBrainDecidePrologue,
                         sizeof(kExpectedPlayerBrainDecidePrologue))) {
        Log(kThirdOwner, "third_side: brain bytes did not match; third_side off");
        return;
    }
    g_brain_ai_decide = reinterpret_cast<BrainDecideFn>(game_base + kBrainAiDecideRva);
    void* orig = nullptr;
    if (api.install_hook(kPlayerBrainDecideRva, 0, reinterpret_cast<void*>(&Hook_PlayerBrainDecide),
                         &orig, 30, kThirdOwner) && orig && IsExecutableAddress(orig, 16)) {
        g_original_player_brain_decide = reinterpret_cast<BrainDecideFn>(orig);
        Log(kThirdOwner, "installed third_side PlayerBrain decide hook");
    } else {
        g_brain_ai_decide = nullptr;
        Log(kThirdOwner, "failed to install third_side PlayerBrain decide hook");
    }
}
