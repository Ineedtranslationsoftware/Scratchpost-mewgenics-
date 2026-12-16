struct OurEffectRun {
    void* unit;
    void* source;
    int amount;
    const char* text;
};
struct OurEffect {
    const char* name;
    void (*run)(const OurEffectRun& r);
};

void OurStatusLossPercent(void* unit, const char* status, int percent) {
    if (!unit || !status || !status[0] || percent <= 0) {
        return;
    }
    if (percent > 100) percent = 100;
    const int have = ReadUnitStatusStacksAny(unit, status);
    const int remove = have <= 0 ? 0 : (have * percent) / 100;
    if (remove > 0 && DispatchVanillaEffect(unit, status, -remove)) {
        TrackStatusEffect(unit, status, -remove);
    }
    RecordSpentStatus(unit, status, remove);
}

void OurCardCurrency(void* unit, int kind, int amount) {
    CardDeckState* deck = FindCardDeck(unit, false);
    if (!deck || !deck->battle || deck->battle != ReadBattleKey(unit) || amount <= 0) {
        return;
    }
    (kind == 2 ? deck->blood : deck->bones) += amount;
    SpawnCurrencyFxFrom(deck, kind, amount, unit);
}

void RunCureRandomDisorder(const OurEffectRun& r) {
    for (int i = 0; i < r.amount && i < kCatDataDisorderSlotCount && CureOneDisorder(r.unit); ++i) {
    }
}
void RunReloadSpell(const OurEffectRun& r) { ReloadSpellAndUpgrade(r.unit, r.text); }
void RunDoubleRangedNowEffect(const OurEffectRun& r) { ArmDoubleRangedNow(r.unit); }
void RunChangeHunger(const OurEffectRun& r) { ChangeHungerBy(r.unit, r.amount); }
void RunChangeFuel(const OurEffectRun& r) { ChangeFuelBy(r.unit, r.amount); }
void RunNextPhase(const OurEffectRun& r) { PhaseStepsFor(r.unit, r.amount); }
void RunStopWeather(const OurEffectRun& r) { QueueWeatherOff(r.unit, r.text); }
void RunPayHealthEffect(const OurEffectRun& r) {
    if (r.unit && r.amount > 0) PayHealthDirect(r.unit, r.amount);
}
void RunRefillStatusEffect(const OurEffectRun& r) {
    if (!r.unit || !r.text[0]) return;
    char st[kIdBufSize] = {};
    int cap = r.amount;
    const char* colon = nullptr;
    for (const char* p = r.text; *p; ++p) if (*p == ':') { colon = p; break; }
    if (colon) {
        const SIZE_T len = static_cast<SIZE_T>(colon - r.text);
        if (len > 0 && len < sizeof(st)) { MemoryCopyBytes(st, r.text, len); st[len] = 0; }
        int parsed = 0;
        for (const char* p = colon + 1; *p >= '0' && *p <= '9'; ++p) parsed = parsed * 10 + (*p - '0');
        if (parsed > 0) cap = parsed;
    } else {
        CopyRuleText(st, sizeof(st), r.text);
    }
    if (st[0] && cap > 0) RefillStatusDirect(r.unit, st, cap);
}
void RunBlockDamageEffect(const OurEffectRun& r) {
    if (!r.unit) return;
    int mode = 1;
    if (TextEquals(r.text, "round") || r.amount >= 2) mode = 2;
    else if (TextEquals(r.text, "none") || TextEquals(r.text, "0")) mode = 0;
    if (mode > 0) BlockUnitDamageUntil(r.unit, mode);
}
void RunFleeMoveEffect(const OurEffectRun& r) {
    if (r.unit && r.text[0]) FleeUnitWithAbility(r.unit, r.source, r.text);
}
void RunDropCarriedEffect(const OurEffectRun& r) {
    if (r.unit) DropCarriedDirect(r.unit);
}
void RunTakeDebuffs(const OurEffectRun& r) { TransferDebuffs(r.source, r.unit, r.amount >= 2, nullptr); }
void RunGiveDebuffs(const OurEffectRun& r) {
    if (r.source && r.unit && r.source != r.unit) {
        TransferDebuffs(r.unit, r.source, r.amount >= 2, nullptr);
    }
}
void SwapUnitsDirect(void* a, void* b) {
    if (a && b && a != b) SwapCharacterPositions(a, b);
}
void TransformKeepHealthDirect(void* unit, const char* target_id) {
    if (!unit || !target_id || !target_id[0] || UnitIsDead(unit)) return;
    const char* owner_at = static_cast<const char*>(unit) + 0x20;
    if (!IsReadableAddress(owner_at, sizeof(void*))) return;
    const char* owner = *reinterpret_cast<char* const*>(owner_at);
    if (!owner || !IsReadableAddress(owner + 0x4B0, 1) || owner[0x4B0] != 0) return;
    TransformUnitFn transform = TransformUnitCall();
    GameString name;
    if (!transform || !InitGameString(&name, target_id)) return;
    transform(unit, &name, 1, 1, 0);
}
void ForceFaceDirect(void* unit, void* source, const char* mode) {
    if (!unit || !mode || !mode[0] || !g_character_face || UnitIsDead(unit)) return;
    int fx = 0, fy = 0;
    if (TextEquals(mode, "x")) { fx = 1; }
    else if (TextEquals(mode, "-x")) { fx = -1; }
    else if (TextEquals(mode, "y")) { fy = 1; }
    else if (TextEquals(mode, "-y")) { fy = -1; }
    else if (TextEquals(mode, "toward") || TextEquals(mode, "away")) {
        BoardPosition pu = {}, ps = {};
        void* tu = FindCharacterTacticsObject(unit);
        void* ts = source ? FindCharacterTacticsObject(source) : nullptr;
        if (!tu || !ts || !ReadTacticsPosition(tu, &pu) || !ReadTacticsPosition(ts, &ps)) return;
        const int dx = ps.x - pu.x;
        const int dy = ps.y - pu.y;
        if (dx == 0 && dy == 0) return;
        const int sign = TextEquals(mode, "away") ? -1 : 1;
        if (std::abs(dx) >= std::abs(dy)) fx = (dx > 0 ? 1 : -1) * sign;
        else fy = (dy > 0 ? 1 : -1) * sign;
    } else if (TextEquals(mode, "away_from_wall")) {
        int min_x = 0, min_y = 0, max_x = 0, max_y = 0, w = 0, h = 0;
        if (!ReadUnitFootprint(unit, &min_x, &min_y, &max_x, &max_y, &w, &h)) return;
        const int d_left = min_x, d_right = (w - 1) - max_x, d_top = min_y, d_bottom = (h - 1) - max_y;
        int best = d_left; fx = 1; fy = 0;
        if (d_right < best) { best = d_right; fx = -1; fy = 0; }
        if (d_top < best) { best = d_top; fx = 0; fy = 1; }
        if (d_bottom < best) { fx = 0; fy = -1; }
    } else if (TextEquals(mode, "random")) {
        static const int kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        const int pick = NextLandingFacingRandom(4);
        fx = kDirs[pick][0];
        fy = kDirs[pick][1];
    } else {
        return;
    }
    g_character_face(unit, PackBoardPosition(BoardPosition{fx, fy}), 0, 0);
}
void RunSwapPositionsEffect(const OurEffectRun& r) { SwapUnitsDirect(r.source, r.unit); }
void RunTransformKeepHealthEffect(const OurEffectRun& r) { TransformKeepHealthDirect(r.unit, r.text); }
void RunForceFaceEffect(const OurEffectRun& r) { ForceFaceDirect(r.unit, r.source, r.text); }
void RunRemoveStatusPercent(const OurEffectRun& r) {
    if (!r.unit || !r.text[0]) return;
    char status[kIdBufSize] = {};
    int pct = r.amount;
    const char* colon = nullptr;
    for (const char* p = r.text; *p; ++p) {
        if (*p == ':') { colon = p; break; }
    }
    if (colon) {
        const SIZE_T len = static_cast<SIZE_T>(colon - r.text);
        if (len > 0 && len < sizeof(status)) {
            MemoryCopyBytes(status, r.text, len);
            status[len] = 0;
        }
        int parsed = 0;
        for (const char* p = colon + 1; *p >= '0' && *p <= '9'; ++p) {
            parsed = parsed * 10 + (*p - '0');
        }
        if (parsed > 0) pct = parsed;
    } else {
        CopyRuleText(status, sizeof(status), r.text);
    }
    OurStatusLossPercent(r.unit, status, pct);
}
void RunDestroyItemEffect(const OurEffectRun& r) {
    if (!r.unit || UnitIsDead(r.unit)) return;
    DestroyCatItemSlot(r.unit, r.text[0] ? r.text : "any", nullptr);
}

void RunPlaySoundEffect(const OurEffectRun& r) {
    if (!r.text[0]) return;
    if (ScratchpostContent() && !g_setting_sounds) return;
    const bool prev = g_setting_sounds;
    g_setting_sounds = true;
    PlayModSound(r.text);
    g_setting_sounds = prev;
}
void RunDrawSpellEffect(const OurEffectRun& r) { SpellDeckEffectDraw(r.unit, r.amount); }
void RunDiscardSpellEffect(const OurEffectRun& r) { SpellDeckEffectDiscard(r.unit, r.text, r.amount); }
void RunAddSpellToDeckEffect(const OurEffectRun& r) { SpellDeckEffectAdd(r.unit, r.text, r.amount); }
void RunRestoreUsesEffect(const OurEffectRun& r) { RestoreVanillaUses(r.unit, r.text, r.amount); }
void RunKeepTempInjuryEffect(const OurEffectRun& r) { KeepTempInjuryEffect(r.unit, r.text, r.amount); }
void RunRedeemSin(const OurEffectRun& r) { SinRedeemOldest(r.unit); }
void RunGainBlood(const OurEffectRun& r) { OurCardCurrency(r.unit, 2, r.amount); }
void RunGainBones(const OurEffectRun& r) { OurCardCurrency(r.unit, 1, r.amount); }

constexpr OurEffect kOurEffects[] = {
    {"CureRandomDisorder", &RunCureRandomDisorder},
    {"ReloadSpell", &RunReloadSpell},
    {"DoubleRangedNow", &RunDoubleRangedNowEffect},
    {"ChangeHunger", &RunChangeHunger},
    {"ChangeFuel", &RunChangeFuel},
    {"NextPhase", &RunNextPhase},
    {"StopWeather", &RunStopWeather},
    {"PayHealth", &RunPayHealthEffect},
    {"RefillStatus", &RunRefillStatusEffect},
    {"BlockDamage", &RunBlockDamageEffect},
    {"FleeMove", &RunFleeMoveEffect},
    {"DropCarried", &RunDropCarriedEffect},
    {"RemoveStatusPercent", &RunRemoveStatusPercent},
    {"TakeDebuffs", &RunTakeDebuffs},
    {"GiveDebuffs", &RunGiveDebuffs},
    {"SwapPositions", &RunSwapPositionsEffect},
    {"TransformKeepHealth", &RunTransformKeepHealthEffect},
    {"ForceFace", &RunForceFaceEffect},
    {"DestroyItem", &RunDestroyItemEffect},
    {"PlaySound", &RunPlaySoundEffect},
    {"DrawSpell", &RunDrawSpellEffect},
    {"DiscardSpell", &RunDiscardSpellEffect},
    {"AddSpellToDeck", &RunAddSpellToDeckEffect},
    {"RestoreUses", &RunRestoreUsesEffect},
    {"KeepTempInjury", &RunKeepTempInjuryEffect},
    {"RedeemSin", &RunRedeemSin},
    {"GainBlood", &RunGainBlood},
    {"GainBones", &RunGainBones},
    {"Conditional_StatThreshold", nullptr},
    {"Conditional_StatusStacks", nullptr},
    {"Conditional_HealthPlusShield", nullptr},
    {"Conditional_LivingTagCount", nullptr},
    {"Conditional_BoardEdge", nullptr},
};

struct OurEffectPending {
    const OurEffect* effect;
    void* unit;
    void* source;
    void* battle;
    std::uint64_t unit_generation;
    std::uint64_t source_generation;
    int amount;
    char text[kIdBufSize];
};
constexpr int kMaxOurEffectPending = 128;
OurEffectPending g_our_effect_pending[kMaxOurEffectPending] = {};
int g_our_effect_next = 0;
volatile LONG g_our_effect_logs = 0;

const OurEffect* FindOurEffect(const void* name) {
    SIZE_T size = 0;
    const char* text = name ? StdStringData(name, &size) : nullptr;
    if (!text || size < 8 || size > 40) {
        return nullptr;
    }
    for (const OurEffect& e : kOurEffects) {
        if (e.name[0] == text[0] && StringLength(e.name) == size && MemoryEquals(e.name, text, size)) {
            return &e;
        }
    }
    return nullptr;
}

void RunOurEffect(std::uintptr_t slot) {
    const OurEffectPending p = g_our_effect_pending[slot % kMaxOurEffectPending];
    g_our_effect_pending[slot % kMaxOurEffectPending] = {};
    if (!p.effect || !p.unit || !CharacterGenerationIs(p.unit, p.unit_generation) || ReadBattleKey(p.unit) != p.battle) {
        return;
    }
    const bool source_here = p.source && CharacterGenerationIs(p.source, p.source_generation) &&
                             ReadBattleKey(p.source) == p.battle;
    p.effect->run({p.unit, source_here ? p.source : nullptr, p.amount, p.text});
    if (g_log && InterlockedIncrement(&g_our_effect_logs) <= 60) {
        char text[160];
        wsprintfA(text, "effect %s %d %s", p.effect->name, p.amount, p.text);
        Log(kOwner, text);
    }
}

constexpr const char* kStatCheckNames[7] = {"str", "dex", "con", "int", "spd", "cha", "lck"};
constexpr int kCharacterLiveStatsOffset = 0x5BC;
constexpr int kMaxStatCheckEffects = 8;
enum StatCheckKind : unsigned char {
    kCheckStat = 0,
    kCheckStatusStacks = 1,
    kCheckHealthPlusShield = 2,
    kCheckLivingTagCount = 3,
    kCheckBoardEdge = 4,
};

struct StatCheck {
    void* unit;
    void* source;
    void* battle;
    std::uint64_t unit_generation;
    std::uint64_t source_generation;
    StatCheckKind kind;
    char mode[32];
    char key_text[kIdBufSize];
    int check_amount;
    int check_side;
    int wanted[7];
    bool used[7];
    struct { char name[48]; int amount; } effects[kMaxStatCheckEffects];
    int count;
    int next;
};
constexpr int kMaxStatChecks = 64;
StatCheck g_stat_checks[kMaxStatChecks] = {};
int g_stat_check_next = 0;
volatile LONG g_stat_check_logs = 0;

bool StatCheckHolds(const char* mode, int have, int wanted) {
    if (TextStartsWith(mode, "less_or_equal")) return have <= wanted;
    if (TextStartsWith(mode, "less")) return have < wanted;
    if (TextEquals(mode, "equal")) return have == wanted;
    if (TextEquals(mode, "greater")) return have > wanted;
    return have >= wanted;
}

bool StatCheckPasses(const StatCheck& c) {
    if (c.kind == kCheckStatusStacks) {
        const int have = ReadUnitStatusStacksAny(c.unit, c.key_text);
        return StatCheckHolds(c.mode, have, c.check_amount);
    }
    if (c.kind == kCheckHealthPlusShield) {
        const int have = ReadHealthPlusShield(c.unit);
        return StatCheckHolds(c.mode, have, c.check_amount);
    }
    if (c.kind == kCheckLivingTagCount) {
        const int have = SpawnCapCount(c.unit, c.key_text, c.check_side);
        return StatCheckHolds(c.mode, have, c.check_amount);
    }
    if (c.kind == kCheckBoardEdge) {
        void* tactics = FindCharacterTacticsObject(c.unit);
        BoardPosition pos = {};
        int w = 0, h = 0;
        if (!tactics || !ReadTacticsPosition(tactics, &pos) || !ReadTacticsGridSize(c.unit, &w, &h) || w <= 0 || h <= 0) {
            return false;
        }
        int d = pos.x;
        if (pos.y < d) d = pos.y;
        if ((w - 1 - pos.x) < d) d = w - 1 - pos.x;
        if ((h - 1 - pos.y) < d) d = h - 1 - pos.y;
        return StatCheckHolds(c.mode, d, c.check_amount);
    }
    const SIZE_T length = StringLength(c.mode);
    const bool any = length > 4 && TextEquals(c.mode + length - 4, "_any");
    int stats = 0, held = 0;
    for (int i = 0; i < 7; ++i) {
        int have = 0;
        if (!c.used[i]) {
            continue;
        }
        if (!ReadAt(c.unit, kCharacterLiveStatsOffset + i * 4, &have)) {
            return false;
        }
        ++stats;
        held += StatCheckHolds(c.mode, have, c.wanted[i]) ? 1 : 0;
    }
    return stats > 0 && (any ? held > 0 : held == stats);
}

void StatCheckStep(std::uintptr_t slot) {
    StatCheck& c = g_stat_checks[slot % kMaxStatChecks];
    if (!c.unit || ReadBattleKey(c.unit) != c.battle ||
        (c.next == 0 && (!CharacterGenerationIs(c.unit, c.unit_generation) || !StatCheckPasses(c)))) {
        c.unit = nullptr;
        return;
    }
    const auto effect = c.effects[c.next++];
    void* const unit = c.unit;
    void* source = c.source && CharacterGenerationIs(c.source, c.source_generation) &&
                   ReadBattleKey(c.source) == c.battle ? c.source : unit;
    const bool more = c.next < c.count;
    if (!more) {
        c.unit = nullptr;
    }
    if (!TextEquals(effect.name, "Die") || !UnitIsDead(unit)) {
        DispatchStatusThroughChain(unit, effect.name, effect.amount, source);
    }
    if (g_log && InterlockedIncrement(&g_stat_check_logs) <= 24) {
        char text[128];
        wsprintfA(text, "Conditional_StatThreshold: held, %s %d", effect.name, effect.amount);
        Log(kOwner, text);
    }
    if (more && !QueueGameCallback(unit, &StatCheckStep, slot)) {
        c.unit = nullptr;
    }
}

void TakeConditionalCheck(const char* check_name, void* unit, void* source, const void* block) {
    StatCheck c = {};
    c.unit = unit;
    c.battle = unit ? ReadBattleKey(unit) : nullptr;
    if (!c.battle || GonNodeType(block) != 3 || !ReadCharacterGeneration(unit, &c.unit_generation)) {
        return;
    }
    if (source && ReadCharacterGeneration(source, &c.source_generation)) {
        c.source = source;
    }
    if (TextEquals(check_name, "Conditional_StatusStacks")) {
        c.kind = kCheckStatusStacks;
        ReadGonFieldString(block, "status", c.key_text, sizeof(c.key_text));
        if (!c.key_text[0]) return;
        ReadGonFieldString(block, "mode", c.mode, sizeof(c.mode));
        ReadGonSignedInt(block, "amount", 0, 99999, &c.check_amount);
    } else if (TextEquals(check_name, "Conditional_HealthPlusShield")) {
        c.kind = kCheckHealthPlusShield;
        ReadGonFieldString(block, "mode", c.mode, sizeof(c.mode));
        ReadGonSignedInt(block, "amount", 0, 999999, &c.check_amount);
    } else if (TextEquals(check_name, "Conditional_LivingTagCount")) {
        c.kind = kCheckLivingTagCount;
        ReadGonFieldString(block, "tag", c.key_text, sizeof(c.key_text));
        if (!c.key_text[0]) return;
        ReadGonFieldString(block, "mode", c.mode, sizeof(c.mode));
        ReadGonSignedInt(block, "amount", 0, 999, &c.check_amount);
        char side[16] = {};
        if (ReadGonFieldString(block, "side", side, sizeof(side))) {
            if (TextEquals(side, "enemies")) c.check_side = 1;
            else if (TextEquals(side, "allies")) c.check_side = 0;
            else c.check_side = 2;
        } else {
            c.check_side = 2;
        }
    } else if (TextEquals(check_name, "Conditional_BoardEdge")) {
        c.kind = kCheckBoardEdge;
        if (GonHasField(block, "max_distance")) {
            CopyRuleText(c.mode, sizeof(c.mode), "less_or_equal");
            ReadGonSignedInt(block, "max_distance", 0, 64, &c.check_amount);
        } else {
            ReadGonFieldString(block, "mode", c.mode, sizeof(c.mode));
            if (!c.mode[0]) CopyRuleText(c.mode, sizeof(c.mode), "less_or_equal");
            ReadGonSignedInt(block, "amount", 0, 64, &c.check_amount);
        }
    } else {
        c.kind = kCheckStat;
        ReadGonFieldString(block, "mode", c.mode, sizeof(c.mode));
        const void* threshold = GonFieldNode(block, "threshold");
        for (int i = 0; i < 7 && GonNodeType(threshold) == 3; ++i) {
            c.used[i] = GonHasField(threshold, kStatCheckNames[i]) &&
                        ReadGonSignedInt(threshold, kStatCheckNames[i], -999, 999, &c.wanted[i]);
        }
    }
    for (const auto child : REAT::Gon::ReadChildren(block, 32)) {
        char name[48] = {};
        int amount = 0;
        if (!child.Key(name, sizeof(name)) || TextEquals(name, "mode") || TextEquals(name, "threshold") ||
            TextEquals(name, "status") || TextEquals(name, "amount") || TextEquals(name, "tag") ||
            TextEquals(name, "side") || TextEquals(name, "max_distance")) {
            continue;
        }
        if (c.count < kMaxStatCheckEffects && !TextEquals(name, "Else") && GonNodeType(child.node) != 3 &&
            ReadGonSignedInt(block, name, -9999, 9999, &amount) && amount != 0) {
            CopyRuleText(c.effects[c.count].name, sizeof(c.effects[0].name), name);
            c.effects[c.count++].amount = amount;
        } else if (g_log && InterlockedIncrement(&g_stat_check_logs) <= 24) {
            char text[128];
            wsprintfA(text, "%s: %s left out, it takes plain effects with a number", check_name, name);
            Log(kOwner, text);
        }
    }
    if (!c.count) {
        return;
    }
    const int slot = g_stat_check_next;
    g_stat_check_next = (slot + 1) % kMaxStatChecks;
    g_stat_checks[slot] = c;
    if (!QueueGameCallback(unit, &StatCheckStep, static_cast<std::uintptr_t>(slot))) {
        g_stat_checks[slot].unit = nullptr;
    }
}

void TakeStatCheck(void* unit, void* source, const void* block) {
    TakeConditionalCheck("Conditional_StatThreshold", unit, source, block);
}

bool TakeOurEffect(void* name, void* unit, int amount, const void* value, void* source, const void* damage_instance) {
    const OurEffect* effect = FindOurEffect(name);
    if (!effect) {
        return false;
    }
    if (g_game_string_destroy) {
        g_game_string_destroy(name);
    }
    if (!source && damage_instance) {
        ReadAt(damage_instance, 0x10, &source);
    }
    if (!effect->run) {
        TakeConditionalCheck(effect->name, unit, source, value);
        return true;
    }
    const int slot = g_our_effect_next;
    OurEffectPending p = {effect, unit, source, unit ? ReadBattleKey(unit) : nullptr, 0, 0, amount, {}};
    if (!unit || !ReadCharacterGeneration(unit, &p.unit_generation)) {
        return true;
    }
    if (!source || !ReadCharacterGeneration(source, &p.source_generation)) {
        p.source = nullptr;
    }
    const int kind = GonNodeType(value);
    if (kind == 3 && TextEquals(effect->name, "RemoveStatusPercent")) {
        ReadGonFieldString(value, "status", p.text, sizeof(p.text));
        ReadGonSignedInt(value, "percent", 1, 100, &p.amount);
    } else if (kind == 3 && TextEquals(effect->name, "RefillStatus")) {
        ReadGonFieldString(value, "status", p.text, sizeof(p.text));
        if (!ReadGonSignedInt(value, "max", 1, 9999, &p.amount)) {
            ReadGonSignedInt(value, "amount", 1, 9999, &p.amount);
        }
    } else if (kind != 0 && kind != 3 && kind != 4) {
        GameString text;
        if (ReadGonValueString(value, &text)) {
            StdStringReadValue(&text, p.text, sizeof(p.text));
            if (g_game_string_destroy) {
                g_game_string_destroy(&text);
            }
        }
    }
    g_our_effect_next = (slot + 1) % kMaxOurEffectPending;
    g_our_effect_pending[slot] = p;
    if (!QueueGameCallback(unit, &RunOurEffect, static_cast<std::uintptr_t>(slot))) {
        g_our_effect_pending[slot] = {};
        Log(kOwner, "our effect could not be queued");
    }
    return true;
}

AbilityEffectDispatchFn g_original_our_effects_first = nullptr;

void* __fastcall Hook_OurEffectsFirst(void* effect_name, void* target, int amount, void* effect_context, void* source,
                                      void* damage_instance, bool flag_a, bool flag_b) {
    if (TakeOurEffect(effect_name, target, amount, effect_context, source, damage_instance)) {
        return nullptr;
    }
    return g_original_our_effects_first(effect_name, target, amount, effect_context, source, damage_instance, flag_a,
                                        flag_b);
}

struct OurNameLookup {
    std::uint32_t rva;
    unsigned char bytes[16];
    bool second;
};
#include "our_effects_lookups.h"
constexpr int kOurNameLookupCount = sizeof(kOurNameLookups) / sizeof(kOurNameLookups[0]);
constexpr int kOurShimSize = 0x80;
void* g_our_lookup_originals[kOurNameLookupCount] = {};

void __fastcall LookupName(void* name) {
    if (g_string_assign && FindOurEffect(name)) {
        g_string_assign(name, "ForceUseAbility", 15);
    }
}

void WriteOurShim(unsigned char* at, bool second, void* const* original) {
    static const unsigned char save[] = {
        0x48, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00,
        0x48, 0x89, 0x4C, 0x24, 0x20, 0x48, 0x89, 0x54, 0x24, 0x28, 0x4C, 0x89, 0x44, 0x24, 0x30, 0x4C, 0x89, 0x4C, 0x24, 0x38,
        0x0F, 0x11, 0x44, 0x24, 0x40, 0x0F, 0x11, 0x4C, 0x24, 0x50, 0x0F, 0x11, 0x54, 0x24, 0x60, 0x0F, 0x11, 0x5C, 0x24, 0x70,
    };
    static const unsigned char restore[] = {
        0xFF, 0xD0,
        0x48, 0x8B, 0x4C, 0x24, 0x20, 0x48, 0x8B, 0x54, 0x24, 0x28, 0x4C, 0x8B, 0x44, 0x24, 0x30, 0x4C, 0x8B, 0x4C, 0x24, 0x38,
        0x0F, 0x10, 0x44, 0x24, 0x40, 0x0F, 0x10, 0x4C, 0x24, 0x50, 0x0F, 0x10, 0x54, 0x24, 0x60, 0x0F, 0x10, 0x5C, 0x24, 0x70,
        0x48, 0x81, 0xC4, 0x88, 0x00, 0x00, 0x00,
        0x48, 0xB8,
    };
    static const unsigned char name_second[] = {0x48, 0x8B, 0xCA};
    auto put = [&at](const void* bytes, SIZE_T size) {
        MemoryCopyBytes(at, bytes, size);
        at += size;
    };
    void* call = reinterpret_cast<void*>(&LookupName);
    put(save, sizeof(save));
    if (second) {
        put(name_second, sizeof(name_second));
    }
    put(restore + sizeof(restore) - 2, 2);
    put(&call, sizeof(call));
    put(restore, sizeof(restore));
    put(&original, sizeof(original));
    const unsigned char jump[] = {0xFF, 0x20};
    put(jump, sizeof(jump));
}

int InstallOurNameLookups(const MewjectorApi& api, std::uintptr_t game_base) {
    auto* code = static_cast<unsigned char*>(VirtualAlloc(nullptr, kOurNameLookupCount * kOurShimSize,
                                                           MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    if (!code) {
        return 0;
    }
    for (int i = 0; i < kOurNameLookupCount; ++i) {
        WriteOurShim(code + i * kOurShimSize, kOurNameLookups[i].second, &g_our_lookup_originals[i]);
    }
    DWORD old = 0;
    if (!VirtualProtect(code, kOurNameLookupCount * kOurShimSize, PAGE_EXECUTE_READ, &old)) {
        return 0;
    }
    FlushInstructionCache(GetCurrentProcess(), code, kOurNameLookupCount * kOurShimSize);
    int in = 0;
    for (int i = 0; i < kOurNameLookupCount; ++i) {
        const OurNameLookup& l = kOurNameLookups[i];
        if ((PrologueMatches(game_base, l.rva, l.bytes, sizeof(l.bytes)) || IsMewjectorHookEntry(game_base, l.rva)) &&
            api.install_hook(l.rva, 0, code + i * kOurShimSize, &g_our_lookup_originals[i], 1, "ReAbandonedEffects") &&
            g_our_lookup_originals[i]) {
            ++in;
        } else {
            char text[96];
            wsprintfA(text, "our effects: the name lookup at %X could not be hooked", l.rva);
            Log(kOwner, text);
        }
    }
    return in;
}

void InstallOurEffectsHook(const MewjectorApi& api, std::uintptr_t game_base) {
    InstallOurNameLookups(api, game_base);
    void* original = nullptr;
    if (g_original_effect_dispatch &&
        api.install_hook(kAbilityEffectDispatchRva, 0, reinterpret_cast<void*>(&Hook_OurEffectsFirst), &original, 1,
                         "ReAbandonedEffects") &&
        original && IsExecutableAddress(original, 16)) {
        g_original_our_effects_first = reinterpret_cast<AbilityEffectDispatchFn>(original);
        Log(kOwner, "installed our effects (ChangeHunger, StopWeather, ...)");
    } else {
        Log(kOwner, "our effects could not go in");
    }
}
