struct BloodUnit {
    void* unit;
    void* battle;
    int value;
    int floor;
};
constexpr int kMaxBloodUnits = 64;
BloodUnit g_blood_units[kMaxBloodUnits] = {};
int g_blood_unit_next = 0;

void RegisterBloodUnit(void* unit, int value) {
    void* battle = ReadBattleKey(unit);
    if (!unit || !battle) {
        return;
    }
    BloodUnit* slot = nullptr;
    for (BloodUnit& entry : g_blood_units) {
        if (entry.unit == unit) {
            slot = &entry;
            if (entry.battle != battle) {
                entry.floor = 0;
            }
            break;
        }
    }
    if (!slot) {
        slot = &g_blood_units[g_blood_unit_next];
        g_blood_unit_next = (g_blood_unit_next + 1) % kMaxBloodUnits;
        slot->floor = 0;
    }
    slot->unit = unit;
    slot->battle = battle;
    slot->value = value > slot->floor ? value : slot->floor;
}

void ClearBloodFloor(void* unit) {
    for (BloodUnit& entry : g_blood_units) {
        if (entry.unit == unit) {
            entry.floor = 0;
        }
    }
}

void SetBloodFloor(void* unit, int floor) {
    RegisterBloodUnit(unit, floor);
    for (BloodUnit& entry : g_blood_units) {
        if (entry.unit == unit) {
            entry.floor = floor;
            entry.value = entry.value > floor ? entry.value : floor;
        }
    }
}

int BloodValueOf(void* unit, void* battle) {
    for (const BloodUnit& entry : g_blood_units) {
        if (entry.unit == unit && entry.battle == battle) {
            return entry.value;
        }
    }
    return 0;
}

bool IsTerrainSummon(void* unit);

bool IsSacrificableUnit(void* unit) {
    if (!unit || !FollowUpCharacterAlive(unit) || IsTerrainSummon(unit)) {
        return false;
    }
    void* battle = ReadBattleKey(unit);
    if (!battle) {
        return false;
    }
    for (const BloodUnit& entry : g_blood_units) {
        if (entry.unit == unit && entry.battle == battle) {
            return true;
        }
    }
    return false;
}

bool EscrybaUnitIsControlled(void* unit);

bool EscrybaSameTeam(void* caster, void* unit) {
    if (!caster || !unit ||
        !IsReadableAddress(static_cast<const char*>(caster) + kCharacterFactionOffset, sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(unit) + kCharacterFactionOffset, sizeof(int))) return false;
    const int a = *reinterpret_cast<const int*>(static_cast<const char*>(caster) + kCharacterFactionOffset);
    const int b = *reinterpret_cast<const int*>(static_cast<const char*>(unit) + kCharacterFactionOffset);
    return a != 0 && a == b;
}

bool EscrybaProtectedUnitUncached(void* unit) {
    if (!unit || !IsReadableAddress(static_cast<const char*>(unit) + 0x240, sizeof(void*))) return true;
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(unit) + 0x240);
    const char* const* database = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    bool found_definition = false;
    int player_cat = -1;
    for (int depth = 0; depth < 8 && GonNodeType(gon) == 3; ++depth) {
        found_definition = true;
        char id[kIdBufSize] = {};
        if (IsReadableAddress(static_cast<const char*>(gon) + 0x88, sizeof(GameString)) &&
            StdStringReadValue(static_cast<const char*>(gon) + 0x88, id, sizeof(id)) &&
            (TextEquals(id, "PyrophinaFamiliar") || TextEquals(id, "ZaratanaFamiliar"))) return true;
        const void* props = GonFieldNode(gon, "properties");
        const void* player = GonFieldNode(props, "is_player_cat");
        if (player_cat < 0 && GonNodeType(player) != 0) player_cat = GonValueIsTrue(player) ? 1 : 0;
        char parent[kIdBufSize] = {};
        if (!ReadGonFieldString(gon, "variant_of", parent, sizeof(parent)) || !parent[0] ||
            !g_game_base || !IsReadableAddress(database, sizeof(void*)) || !*database) break;
        gon = GonFieldNode(*database + 0x38, parent);
    }
    return player_cat == 1 || (!found_definition && CharacterHasCatData(unit));
}

bool ReadCharacterGeneration(const void* character, std::uint64_t* out);
struct EscrybaProtectedMemo {
    void* unit;
    std::uint64_t generation;
    bool result;
};
constexpr int kEscrybaProtectedMemoSize = 64;
EscrybaProtectedMemo g_escryba_protected_memo[kEscrybaProtectedMemoSize] = {};
int g_escryba_protected_memo_next = 0;

bool EscrybaProtectedUnit(void* unit) {
    std::uint64_t generation = 0;
    if (!unit || !ReadCharacterGeneration(unit, &generation)) {
        return EscrybaProtectedUnitUncached(unit);
    }
    for (const EscrybaProtectedMemo& memo : g_escryba_protected_memo) {
        if (memo.unit == unit && memo.generation == generation) {
            return memo.result;
        }
    }
    const bool result = EscrybaProtectedUnitUncached(unit);
    g_escryba_protected_memo[g_escryba_protected_memo_next] = {unit, generation, result};
    g_escryba_protected_memo_next = (g_escryba_protected_memo_next + 1) % kEscrybaProtectedMemoSize;
    return result;
}

bool IsEscrybaSacrificeTarget(void* caster, void* unit) {
    if (!caster || !unit || caster == unit || ReadHealthPlusShield(unit) <= 0 || UnitIsDead(unit) ||
        !EscrybaSameTeam(caster, unit) || IsTerrainSummon(unit) || EscrybaProtectedUnit(unit) ||
        EscrybaUnitIsControlled(unit)) return false;
    const char* const blocked[] = {"Charmed", "TempCharmed", "ProbeCharmed", "PetrifyCharmed", "Possessed", "DybbukPossessed"};
    for (const char* status : blocked) {
        if (FindLiveStatusByName(unit, status)) return false;
    }
    return ReadBattleKey(caster) && ReadBattleKey(caster) == ReadBattleKey(unit);
}

struct EscrybaSacrificeMemo {
    void* caster;
    void* unit;
    std::uint64_t generation;
    ULONGLONG tick;
    bool result;
};
constexpr int kEscrybaSacrificeMemoSize = 32;
EscrybaSacrificeMemo g_escryba_sacrifice_memo[kEscrybaSacrificeMemoSize] = {};
int g_escryba_sacrifice_memo_next = 0;

bool IsEscrybaSacrificeTargetThisTick(void* caster, void* unit) {
    std::uint64_t generation = 0;
    if (!caster || !unit || !ReadCharacterGeneration(unit, &generation)) {
        return IsEscrybaSacrificeTarget(caster, unit);
    }
    const ULONGLONG tick = (GetTickCount64() >> 4) + 1;
    for (const EscrybaSacrificeMemo& memo : g_escryba_sacrifice_memo) {
        if (memo.tick == tick && memo.caster == caster && memo.unit == unit && memo.generation == generation) {
            return memo.result;
        }
    }
    const bool result = IsEscrybaSacrificeTarget(caster, unit);
    g_escryba_sacrifice_memo[g_escryba_sacrifice_memo_next] = {caster, unit, generation, tick, result};
    g_escryba_sacrifice_memo_next = (g_escryba_sacrifice_memo_next + 1) % kEscrybaSacrificeMemoSize;
    return result;
}

void* TurnActionTargetUnit(void* caster, const void* turn_action) {
    BoardPosition tile;
    if (!turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10,
                           sizeof(std::uint64_t)) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(
                               static_cast<const char*>(turn_action) + 0x10),
                           &tile)) {
        return nullptr;
    }
    return FindCharacterAtPosition(caster, tile);
}

struct LastCardCast {
    CardDeckState* deck;
    int card;
    void* battle;
    ULONGLONG tick;
};

struct StruckAddUnit {
    void* unit;
    CardDeckState* deck;
    void* battle;
    const void* node;
};
constexpr int kMaxStruckAddUnits = 128;
StruckAddUnit g_struck_add_units[kMaxStruckAddUnits] = {};

struct TouchOfDeathUnit {
    void* unit;
    void* battle;
    bool sacrificed;
};
constexpr int kMaxTouchOfDeathUnits = 128;
TouchOfDeathUnit g_touch_of_death_units[kMaxTouchOfDeathUnits] = {};

void ForgetStruckAddUnit(void* unit) {
    for (StruckAddUnit& entry : g_struck_add_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
            entry.deck = nullptr;
            entry.battle = nullptr;
            entry.node = nullptr;
        }
    }
}

void ForgetTouchOfDeathUnit(void* unit) {
    for (TouchOfDeathUnit& entry : g_touch_of_death_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
            entry.battle = nullptr;
            entry.sacrificed = false;
        }
    }
}

struct SigilHiddenUnit {
    void* unit;
    void* battle;
    bool submerge;
    void* turn_seen;
    bool submerged;
    char shroud[16];
    int depth;
};
constexpr int kMaxSigilHiddenUnits = 64;
SigilHiddenUnit g_sigil_hidden_units[kMaxSigilHiddenUnits] = {};
int g_sigil_hidden_next = 0;
volatile LONG g_sigil_hidden_count = 0;
volatile LONG g_logged_sigil_hidden = 0;
volatile LONG g_logged_sigil_submerged = 0;

void ForgetSigilHiddenUnit(void* unit) {
    if (!g_sigil_hidden_count) {
        return;
    }
    for (SigilHiddenUnit& entry : g_sigil_hidden_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
            InterlockedDecrement(&g_sigil_hidden_count);
        }
    }
}

void RegisterSigilHiddenUnit(void* unit, void* battle, bool submerge,
                             const void* gon = nullptr) {
    char shroud[16] = "WaterShroud";
    int depth = 0;
    if (gon) {
        char named[32] = {};
        if (ReadGonFieldString(gon, "sigil_submerge_shroud", named, sizeof(named)) && named[0]) {
            if (StringLength(named) < sizeof(shroud)) {
                lstrcpynA(shroud, named, sizeof(shroud));
            } else {
                CardLog("card_sigil: sigil_submerge_shroud longer than 15 letters, using WaterShroud");
            }
        }
        ReadGonSignedInt(gon, "sigil_submerge_depth", 0, 5000, &depth);
    }
    for (SigilHiddenUnit& entry : g_sigil_hidden_units) {
        if (entry.unit == unit) {
            entry.submerge = entry.submerge && submerge;
            if (submerge) {
                lstrcpynA(entry.shroud, shroud, sizeof(entry.shroud));
                entry.depth = depth;
            }
            return;
        }
    }
    SigilHiddenUnit& entry = g_sigil_hidden_units[g_sigil_hidden_next];
    g_sigil_hidden_next = (g_sigil_hidden_next + 1) % kMaxSigilHiddenUnits;
    if (!entry.unit) {
        InterlockedIncrement(&g_sigil_hidden_count);
    }
    entry.battle = battle;
    entry.submerge = submerge;
    entry.turn_seen = nullptr;
    entry.submerged = false;
    lstrcpynA(entry.shroud, shroud, sizeof(entry.shroud));
    entry.depth = depth;
    entry.unit = unit;
    CardLog(submerge ? "card_sigil: registered a submerging summon"
                     : "card_sigil: registered a summon ignored by enemies");
}

void RefreshSigilHiddenUnits() {
    if (!g_sigil_hidden_count) {
        return;
    }
    for (SigilHiddenUnit& entry : g_sigil_hidden_units) {
        if (!entry.unit) {
            continue;
        }
        const char* unit = static_cast<const char*>(entry.unit);
        const bool live =
            IsReadableAddress(unit + kCharacterCurrentHealthOffset, sizeof(int)) &&
            ReadBattleKey(entry.unit) == entry.battle &&
            *reinterpret_cast<const int*>(unit + kCharacterCurrentHealthOffset) > 0;
        if (!live) {
            entry.unit = nullptr;
            InterlockedDecrement(&g_sigil_hidden_count);
        }
    }
}

bool SigilUnitSubmerged(SigilHiddenUnit& entry) {
    void* turn = g_panel_turn_unit;
    if (entry.turn_seen != turn) {
        entry.turn_seen = turn;
        CharacterIsEnemyFn original = g_original_character_is_enemy;
        entry.submerged = turn && turn != entry.unit && original &&
                          original(turn, entry.unit, 0);
        if (entry.submerged) {
            LogOnce(&g_logged_sigil_submerged, kOwner,
                    "card_sigil: a summon submerged for an enemy turn");
        }
    }
    return entry.submerged;
}

const SigilHiddenUnit* FindSigilSubmergeUnit(void* character) {
    if (!g_sigil_hidden_count) {
        return nullptr;
    }
    for (const SigilHiddenUnit& entry : g_sigil_hidden_units) {
        if (entry.unit == character && entry.submerge) {
            return &entry;
        }
    }
    return nullptr;
}

const char* SigilSubmergeShroud(const SigilHiddenUnit* entry) {
    return entry && entry->shroud[0] ? entry->shroud : "WaterShroud";
}

int SigilSubmergeDepth(const SigilHiddenUnit* entry) {
    return entry ? entry->depth : 0;
}

bool PassiveSubmergeHidden(void* target);

bool IsSigilHiddenUnit(void* target) {
    if (!target) {
        return false;
    }
    if (PassiveSubmergeHidden(target)) {
        return true;
    }
    if (!g_sigil_hidden_count) {
        return false;
    }
    for (SigilHiddenUnit& entry : g_sigil_hidden_units) {
        if (entry.unit != target) {
            continue;
        }
        if (entry.submerge && !SigilUnitSubmerged(entry)) {
            return false;
        }
        LogOnce(&g_logged_sigil_hidden, kOwner,
                "card_sigil: a unit was told a hidden summon is not its enemy");
        return true;
    }
    return false;
}

int ClearSubmergedCollision(void** objects, unsigned char* flags, int cap) {
    if (!g_sigil_hidden_count) {
        return 0;
    }
    int count = 0;
    for (SigilHiddenUnit& entry : g_sigil_hidden_units) {
        if (count >= cap || !entry.unit || !entry.submerge || !SigilUnitSubmerged(entry)) {
            continue;
        }
        auto* object = static_cast<unsigned char*>(FindCharacterTacticsObject(entry.unit));
        if (!object || !IsWritableAddress(object + 0x61, 1)) {
            continue;
        }
        objects[count] = object;
        flags[count] = object[0x61];
        object[0x61] = 0;
        ++count;
    }
    return count;
}

void RestoreSubmergedCollision(void** objects, const unsigned char* flags, int count) {
    for (int i = 0; i < count; ++i) {
        auto* object = static_cast<unsigned char*>(objects[i]);
        if (object && IsWritableAddress(object + 0x61, 1)) {
            object[0x61] = flags[i];
        }
    }
}

struct SigilEconomyUnit {
    void* unit;
    void* battle;
    int turn_bones;
    int turn_every;
    int turns_ended;
    int corpse_bones;
    int lives;
    bool morsel;
    int morsel_attack;
    int morsel_health;
};
constexpr int kMaxSigilEconomyUnits = 64;
SigilEconomyUnit g_sigil_economy_units[kMaxSigilEconomyUnits] = {};
int g_sigil_economy_next = 0;

SigilEconomyUnit* FindSigilEconomyUnit(void* unit, bool create) {
    if (!unit) {
        return nullptr;
    }
    void* battle = ReadBattleKey(unit);
    for (SigilEconomyUnit& entry : g_sigil_economy_units) {
        if (entry.unit == unit) {
            if (entry.battle == battle) {
                return &entry;
            }
            entry.unit = nullptr;
        }
    }
    if (!create || !battle) {
        return nullptr;
    }
    SigilEconomyUnit& entry = g_sigil_economy_units[g_sigil_economy_next];
    g_sigil_economy_next = (g_sigil_economy_next + 1) % kMaxSigilEconomyUnits;
    MemoryZeroBytes(&entry, sizeof(entry));
    entry.unit = unit;
    entry.battle = battle;
    return &entry;
}

void ForgetSigilEconomyUnit(void* unit) {
    for (SigilEconomyUnit& entry : g_sigil_economy_units) {
        if (entry.unit == unit) {
            entry.unit = nullptr;
        }
    }
}

void* LastHitSource(void* target);
constexpr int kCharacterLastDamageSourceOffset = 0x4D8;

void* CorpseDestroyer(void* corpse) {
    void* destroyer = LastHitSource(corpse);
    if (destroyer) return destroyer;
    void* battle = ReadBattleKey(corpse);
    if (battle && BloodValueOf(corpse, battle) > 0) return corpse;
    void* source = nullptr;
    if (ReadAt(corpse, kCharacterLastDamageSourceOffset, &source) && source &&
        ReadTacticsObjectCharacter(source, &destroyer) && destroyer && destroyer != corpse) {
        return destroyer;
    }
    return g_panel_turn_unit ? g_panel_turn_unit : corpse;
}

bool OnOwnersSide(void* owner, void* unit) {
    if (!owner || !unit) return false;
    if (unit == owner) return true;
    int owner_side = 0, unit_side = 0;
    return ReadAt(owner, kCharacterFactionOffset, &owner_side) &&
           ReadAt(unit, kCharacterFactionOffset, &unit_side) && owner_side == unit_side;
}

void GiveBattleBones(void* battle, int bones, const char* why, const FxTile* from = nullptr,
                     void* destroyer = nullptr) {
    for (CardDeckState& deck : g_card_decks) {
        if (deck.character && deck.battle == battle) {
            if (destroyer && !OnOwnersSide(deck.character, destroyer)) {
                char text[128];
                wsprintfA(text, "card_sigil: %s, destroyed by the other side, no bones", why);
                CardLog(text);
                continue;
            }
            deck.bones += bones;
            SpawnCurrencyFx(&deck, 1, bones, from ? *from : FxTile{});
            char text[128];
            wsprintfA(text, "card_sigil: %s gave %d bones, %d now", why, bones,
                      deck.bones);
            CardLog(text);
        }
    }
}

bool CaptureFxTile(void* unit, FxTile* out);
void SigilFxFire(void* unit, const char* keyword);

void SigilUnitEndTurn(void* unit) {
    SigilEconomyUnit* entry = FindSigilEconomyUnit(unit, false);
    if (!entry || entry->turn_bones <= 0) {
        return;
    }
    ++entry->turns_ended;
    if (entry->turns_ended % (entry->turn_every > 0 ? entry->turn_every : 1) == 0) {
        FxTile from = {};
        CaptureFxTile(unit, &from);
        SigilFxFire(unit, "sigil_turn_bones");
        GiveBattleBones(entry->battle, entry->turn_bones, "turn end", &from);
    }
}

int SigilCorpseBones(void* unit) {
    SigilEconomyUnit* entry = FindSigilEconomyUnit(unit, false);
    const int bones = entry && entry->corpse_bones > 0 ? entry->corpse_bones : 1;
    ForgetSigilEconomyUnit(unit);
    return bones;
}

struct SacrificeSpare {
    void* unit;
    ULONGLONG tick;
};
SacrificeSpare g_sacrifice_spare = {};
constexpr ULONGLONG kSacrificeSpareWindowMs = 5000;

void SigilUnitSacrificed(void* unit) {
    SigilEconomyUnit* entry = FindSigilEconomyUnit(unit, false);
    if (!entry || entry->lives <= 0) {
        return;
    }
    --entry->lives;
    char text[96];
    wsprintfA(text, "card_sigil: Many Lives sacrifice, %d lives left", entry->lives);
    CardLog(text);
    if (entry->lives > 0) {
        g_sacrifice_spare.unit = unit;
        g_sacrifice_spare.tick = GetTickCount64();
        SigilFxFire(unit, "sigil_sacrifice_lives");
    }
}

bool ConsumeSacrificeSpare(void* target) {
    if (!target || g_sacrifice_spare.unit != target) {
        return false;
    }
    const bool fresh = GetTickCount64() - g_sacrifice_spare.tick <= kSacrificeSpareWindowMs;
    g_sacrifice_spare.unit = nullptr;
    return fresh;
}
