constexpr const char* kScribbleMoonOwner = "ClassGimmicks.ScribbleMoon";
volatile LONG g_logged_enemy_within = 0;
volatile LONG g_logged_far_targets = 0;
const int g_scribble_moon_flash_id = 0;

bool EnemyWithinAllowed(void* ability) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || keys->requires_enemy_within <= 0) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition at;
    StatueEnemies enemies;
    if (!caster || !StatueCasterPosition(caster, &at) || !CollectStatueEnemies(caster, nullptr, &enemies)) {
        return false;
    }
    const bool close_enough = StatueEnemyDistance(enemies, at) <= keys->requires_enemy_within;
    if (close_enough) {
        LogOnce(&g_logged_enemy_within, kOwner, "requires_enemy_within: an enemy is close, usable");
    }
    return close_enough;
}

bool TileHoldsAnyUnit(void* reference, const BoardPosition& p) {
    const void* const* objects = nullptr;
    std::uint32_t object_count = 0;
    if (!ReadBoardCellObjects(reference, p, &objects, &object_count)) {
        return false;
    }
    for (std::uint32_t i = 0; i < object_count && i < 16; ++i) {
        void* unit = nullptr;
        if (ReadTacticsObjectCharacter(objects[i], &unit) && unit && !UnitIsDead(unit)) {
            return true;
        }
    }
    return false;
}

volatile LONG g_logged_far_tile = 0;
bool FarTargetAllowed(void* ability, std::uint64_t target) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->target_far_from_enemies) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition tile;
    int width = 0;
    int height = 0;
    if (!caster || !ReadBoardPosition(target, &tile) || !ReadTacticsGridSize(caster, &width, &height) ||
        width <= 0 || width > 64 || height <= 0 || height > 64) {
        return false;
    }
    if (TileHoldsAnyUnit(caster, tile)) {
        return false;
    }
    StatueEnemies enemies;
    if (!CollectStatueEnemies(caster, nullptr, &enemies) || enemies.count == 0) {
        return true;
    }
    int best = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const BoardPosition p = {x, y};
            const int d = StatueEnemyDistance(enemies, p);
            if (d > best && !TileHoldsAnyUnit(caster, p)) {
                best = d;
            }
        }
    }
    const bool allowed = StatueEnemyDistance(enemies, tile) >= best;
    if (allowed) {
        LogOnce(&g_logged_far_tile, kOwner, "target_far_from_enemies: a free tile farthest from the enemies");
    }
    return allowed;
}

bool FilterFarFromEnemiesTargets(void* ability) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->target_far_from_enemies ||
        !IsReadableAddress(static_cast<const char*>(ability) + kAbilityTargetListOffset,
                           sizeof(std::uint32_t) * 4)) {
        return true;
    }
    auto* vector = reinterpret_cast<std::uint32_t*>(static_cast<char*>(ability) + kAbilityTargetListOffset);
    const std::uint32_t count = vector[1];
    auto** targets = reinterpret_cast<std::uint64_t**>(vector + 2);
    if (count == 0 || count > 4096 || !*targets ||
        !IsWritableAddress(*targets, count * sizeof(std::uint64_t))) {
        return count != 0;
    }
    void* caster = AbilityCaster(ability);
    StatueEnemies enemies;
    if (!caster || !CollectStatueEnemies(caster, nullptr, &enemies) || enemies.count == 0) {
        return true;
    }
    int best = -1;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p;
        if (ReadBoardPosition((*targets)[i], &p) && !TileHoldsAnyUnit(caster, p)) {
            const int d = StatueEnemyDistance(enemies, p);
            if (d > best) {
                best = d;
            }
        }
    }
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p;
        if (ReadBoardPosition((*targets)[i], &p) && !TileHoldsAnyUnit(caster, p) &&
            StatueEnemyDistance(enemies, p) == best) {
            (*targets)[kept++] = (*targets)[i];
        }
    }
    vector[1] = kept;
    LogOnce(&g_logged_far_targets, kOwner, "target_far_from_enemies: kept the farthest tiles");
    return kept > 0;
}

const GimmickRule* FindScribbleMoonRule(void* character) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "scribble_moon") && rule.passive[0] &&
            CharacterHasStrictTag(character, rule.passive)) {
            return &rule;
        }
    }
    return nullptr;
}

int CountTaggedOnBoard(void* reference, const char* tag) {
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(reference, &width, &height) || width <= 0 || width > 64 || height <= 0 ||
        height > 64) {
        return 0;
    }
    int count = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const void* const* objects = nullptr;
            std::uint32_t object_count = 0;
            if (!ReadBoardCellObjects(reference, BoardPosition{x, y}, &objects, &object_count)) {
                continue;
            }
            for (std::uint32_t i = 0; i < object_count && i < 16; ++i) {
                void* unit = nullptr;
                if (ReadTacticsObjectCharacter(objects[i], &unit) && unit && !UnitIsDead(unit) &&
                    CharacterHasStrictTag(unit, tag)) {
                    ++count;
                }
            }
        }
    }
    return count;
}

void RunScribbleMoon(std::uintptr_t payload) {
    void* boss = reinterpret_cast<void*>(payload);
    int width = 0;
    int height = 0;
    if (!boss || !ReadTacticsGridSize(boss, &width, &height) || width <= 0 || width > 64 || height <= 0 ||
        height > 64) {
        return;
    }
    StartScreenFlashHold(&g_scribble_moon_flash_id, 100, 5000);
    int killed = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            void* unit = FindCharacterAtPosition(boss, BoardPosition{x, y});
            if (!unit || unit == boss || UnitIsDead(unit)) {
                continue;
            }
            DispatchVanillaEffect(unit, "Vaporize", 1, boss);
            ++killed;
        }
    }
    if (!UnitIsDead(boss)) {
        DispatchVanillaEffect(boss, "Vaporize", 1, boss);
    }
    char line[96];
    wsprintfA(line, "the moon came: %d units + the boss vaporized", killed);
    Log(kScribbleMoonOwner, line);
}

void ScribbleEraseCheck(void* character);
void ScribbleMoonTurnBegin(void* character) {
    ScribbleEraseCheck(character);
    const GimmickRule* rule = character ? FindScribbleMoonRule(character) : nullptr;
    if (rule && RuleArgBool(rule->args, "moon", false)) {
        BossMoonTry(character);
    }
}

void ScribbleMoonTurnEnd(void* character) {
    if (!character) {
        return;
    }
    ScribbleEraseCheck(character);
    const GimmickRule* rule = FindScribbleMoonRule(character);
    char tag[kIdBufSize] = {};
    if (!rule || !GetRuleArg(rule->args, "scribble", tag, sizeof(tag)) || !tag[0]) {
        return;
    }
    const int need = RuleArgInt(rule->args, "count", 8);
    const int have = CountTaggedOnBoard(character, tag);
    char line[96];
    wsprintfA(line, "turn end: %d of %d scribbles on the board", have, need);
    Log(kScribbleMoonOwner, line);
    if (have < need) {
        return;
    }
    if (!QueueGameCallback(character, &RunScribbleMoon, reinterpret_cast<std::uintptr_t>(character))) {
        RunScribbleMoon(reinterpret_cast<std::uintptr_t>(character));
    }
}

volatile LONG g_logged_hidden_brace = 0;
bool HiddenBraceDamage(void* character, int amount, int* out) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "hidden_brace") || !rule.passive[0] ||
            !CharacterHasStrictTag(character, rule.passive)) {
            continue;
        }
        const int cut = RuleArgInt(rule.args, "amount", 5);
        *out = amount - cut > 0 ? amount - cut : 0;
        LogOnce(&g_logged_hidden_brace, kOwner, "hidden_brace: a hit was cut");
        return true;
    }
    return false;
}

void* FindTaggedUnitOnBoard(void* reference, const char* tag) {
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(reference, &width, &height) || width <= 0 || width > 64 || height <= 0 ||
        height > 64) {
        return nullptr;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            void* unit = FindCharacterAtPosition(reference, BoardPosition{x, y});
            if (unit && !UnitIsDead(unit) && CharacterHasStrictTag(unit, tag)) {
                return unit;
            }
        }
    }
    return nullptr;
}

void* g_scribble_seen_battle = nullptr;
int g_scribble_seen = 0;
void ScribbleEraseCheck(void* character) {
    if (!character) {
        return;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        char tag[kIdBufSize] = {};
        const int erase = TextEquals(rule.type, "scribble_moon") ? RuleArgInt(rule.args, "erase_damage", 0) : 0;
        if (erase <= 0 || !rule.passive[0] || !GetRuleArg(rule.args, "scribble", tag, sizeof(tag)) || !tag[0]) {
            continue;
        }
        void* boss = FindTaggedUnitOnBoard(character, rule.passive);
        if (!boss) {
            return;
        }
        void* battle = ReadBattleKey(boss);
        const int have = CountTaggedOnBoard(boss, tag);
        if (battle != g_scribble_seen_battle) {
            g_scribble_seen_battle = battle;
            g_scribble_seen = have;
            return;
        }
        if (have < g_scribble_seen) {
            DispatchVanillaEffect(boss, "HealthGain", -erase * (g_scribble_seen - have), boss);
            char line[96];
            wsprintfA(line, "%d scribble(s) erased: the boss loses %d", g_scribble_seen - have,
                      erase * (g_scribble_seen - have));
            Log(kScribbleMoonOwner, line);
        }
        g_scribble_seen = have;
        return;
    }
}
