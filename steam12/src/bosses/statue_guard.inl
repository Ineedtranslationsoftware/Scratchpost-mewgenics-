constexpr int kStatueMaxEnemies = 32;
constexpr int kStatueNoEnemy = 999;
volatile LONG g_logged_statue_push = 0;
volatile LONG g_logged_statue_land = 0;
volatile LONG g_logged_statue_carry = 0;

struct StatueEnemies {
    BoardPosition at[kStatueMaxEnemies];
    int count;
};

bool CollectStatueEnemies(void* side, void* skip, StatueEnemies* out) {
    out->count = 0;
    int width = 0;
    int height = 0;
    if (!side || !g_vanilla_character_is_enemy || !ReadTacticsGridSize(side, &width, &height) ||
        width <= 0 || width > 64 || height <= 0 || height > 64) {
        return false;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            void* unit = FindCharacterAtPosition(side, BoardPosition{x, y});
            if (!unit || unit == side || unit == skip || UnitIsDead(unit) ||
                !g_vanilla_character_is_enemy(side, unit, 0)) {
                continue;
            }
            if (out->count < kStatueMaxEnemies) {
                out->at[out->count++] = BoardPosition{x, y};
            }
        }
    }
    return true;
}

int StatueEnemyDistance(const StatueEnemies& enemies, const BoardPosition& p) {
    return REAT::Board::Nearest(enemies, p, kStatueNoEnemy);
}

bool StatueCasterPosition(void* caster, BoardPosition* out) {
    void* object = caster ? FindCharacterTacticsObject(caster) : nullptr;
    return object && ReadTacticsPosition(object, out);
}

bool CarryStepIsUnsafe(void* mover, void* carried_object, const BoardPosition& from, const BoardPosition& to) {
    void* carried = nullptr;
    ReadTacticsObjectCharacter(carried_object, &carried);
    StatueEnemies enemies;
    if (!CollectStatueEnemies(mover, carried, &enemies) || enemies.count == 0) {
        return false;
    }
    const bool unsafe = StatueEnemyDistance(enemies, to) < StatueEnemyDistance(enemies, from);
    if (unsafe) {
        LogOnce(&g_logged_statue_carry, kOwner, "carry_tag: a carrier let go to keep it away from enemies");
    }
    return unsafe;
}

bool StatuePushTargetAllowed(void* ability, std::uint64_t target) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || keys->statue_push_safer <= 0) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition at;
    BoardPosition from;
    int width = 0;
    int height = 0;
    if (!caster || !ReadBoardPosition(target, &at) || !StatueCasterPosition(caster, &from) ||
        !ReadTacticsGridSize(caster, &width, &height)) {
        return false;
    }
    void* unit = FindCharacterAtPosition(caster, at);
    if (!unit || unit == caster || UnitIsDead(unit)) {
        return false;
    }
    const int dx = at.x > from.x ? 1 : (at.x < from.x ? -1 : 0);
    const int dy = at.y > from.y ? 1 : (at.y < from.y ? -1 : 0);
    if (dx == 0 && dy == 0) {
        return false;
    }
    BoardPosition end = at;
    for (int i = 0; i < keys->statue_push_safer; ++i) {
        const BoardPosition next = {end.x + dx, end.y + dy};
        if (next.x < 0 || next.y < 0 || next.x >= width || next.y >= height ||
            FindBlockerAtPosition(caster, next)) {
            break;
        }
        end = next;
    }
    if (end.x == at.x && end.y == at.y) {
        return false;
    }
    StatueEnemies enemies;
    if (!CollectStatueEnemies(caster, unit, &enemies) || enemies.count == 0) {
        return false;
    }
    const bool safer = StatueEnemyDistance(enemies, end) > StatueEnemyDistance(enemies, at);
    if (safer) {
        LogOnce(&g_logged_statue_push, kOwner, "statue_push_safer: a push that moves it away from enemies");
    }
    return safer;
}

bool FindStatueToThrow(void* caster, const AbilityKeywordInfo* keys, BoardPosition* out, void** unit_out) {
    BoardPosition c;
    if (!keys || !keys->throw_only_tag[0] || !StatueCasterPosition(caster, &c)) {
        return false;
    }
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            if (ox == 0 && oy == 0) {
                continue;
            }
            const BoardPosition p = {c.x + ox, c.y + oy};
            void* unit = FindCharacterAtPosition(caster, p);
            if (unit && !UnitIsDead(unit) && CharacterHasStrictTag(unit, keys->throw_only_tag)) {
                *out = p;
                *unit_out = unit;
                return true;
            }
        }
    }
    return false;
}

bool StatueLandTargetAllowed(void* ability, std::uint64_t target) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->statue_land_safest) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition tile;
    BoardPosition statue;
    void* unit = nullptr;
    if (!caster || !ReadBoardPosition(target, &tile) || !FindStatueToThrow(caster, keys, &statue, &unit)) {
        return false;
    }
    StatueEnemies enemies;
    if (!CollectStatueEnemies(caster, unit, &enemies) || enemies.count == 0) {
        return false;
    }
    return StatueEnemyDistance(enemies, tile) > StatueEnemyDistance(enemies, statue);
}

bool FilterStatueLandTargets(void* ability) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->statue_land_safest ||
        !IsReadableAddress(static_cast<const char*>(ability) + kAbilityTargetListOffset,
                           sizeof(std::uint32_t) * 4)) {
        return true;
    }
    auto* vector = reinterpret_cast<std::uint32_t*>(static_cast<char*>(ability) + kAbilityTargetListOffset);
    const std::uint32_t count = vector[1];
    auto** targets = reinterpret_cast<std::uint64_t**>(vector + 2);
    if (count > 4096 || (count != 0 && (!*targets ||
                                        !IsWritableAddress(*targets, count * sizeof(std::uint64_t))))) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition statue;
    void* unit = nullptr;
    StatueEnemies enemies;
    if (!caster || !FindStatueToThrow(caster, keys, &statue, &unit) ||
        !CollectStatueEnemies(caster, unit, &enemies) || enemies.count == 0) {
        vector[1] = 0;
        return false;
    }
    int best = StatueEnemyDistance(enemies, statue);
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p;
        if (ReadBoardPosition((*targets)[i], &p)) {
            const int d = StatueEnemyDistance(enemies, p);
            if (d > best) {
                best = d;
            }
        }
    }
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p;
        if (ReadBoardPosition((*targets)[i], &p) && StatueEnemyDistance(enemies, p) == best &&
            best > StatueEnemyDistance(enemies, statue)) {
            (*targets)[kept++] = (*targets)[i];
        }
    }
    vector[1] = kept;
    if (kept > 0) {
        LogOnce(&g_logged_statue_land, kOwner, "statue_land_safest: throw kept to the safest tiles");
    }
    return kept > 0;
}

volatile LONG g_logged_throw_toward = 0;

bool CollectTowardTagUnits(void* caster, const char* tag, StatueEnemies* out) {
    out->count = 0;
    int width = 0;
    int height = 0;
    if (!caster || !tag || !tag[0] || !ReadTacticsGridSize(caster, &width, &height) || width <= 0 ||
        width > 64 || height <= 0 || height > 64) {
        return false;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            void* unit = FindCharacterAtPosition(caster, BoardPosition{x, y});
            if (!unit || UnitIsDead(unit) || !UnitHasRingTag(unit, tag)) {
                continue;
            }
            if (out->count < kStatueMaxEnemies) {
                out->at[out->count++] = BoardPosition{x, y};
            }
        }
    }
    return out->count > 0;
}

bool ThrowTowardTargetAllowed(void* ability, std::uint64_t target) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->throw_toward_tag[0]) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition tile;
    BoardPosition thrown;
    void* unit = nullptr;
    StatueEnemies goal;
    if (!caster || !ReadBoardPosition(target, &tile) || !FindStatueToThrow(caster, keys, &thrown, &unit) ||
        !CollectTowardTagUnits(caster, keys->throw_toward_tag, &goal)) {
        return false;
    }
    return StatueEnemyDistance(goal, tile) < StatueEnemyDistance(goal, thrown);
}

bool FilterThrowTowardTargets(void* ability) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->throw_toward_tag[0] ||
        !IsReadableAddress(static_cast<const char*>(ability) + kAbilityTargetListOffset,
                           sizeof(std::uint32_t) * 4)) {
        return true;
    }
    auto* vector = reinterpret_cast<std::uint32_t*>(static_cast<char*>(ability) + kAbilityTargetListOffset);
    const std::uint32_t count = vector[1];
    auto** targets = reinterpret_cast<std::uint64_t**>(vector + 2);
    if (count > 4096 || (count != 0 && (!*targets ||
                                        !IsWritableAddress(*targets, count * sizeof(std::uint64_t))))) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition thrown;
    void* unit = nullptr;
    StatueEnemies goal;
    if (!caster || !FindStatueToThrow(caster, keys, &thrown, &unit) ||
        !CollectTowardTagUnits(caster, keys->throw_toward_tag, &goal)) {
        vector[1] = 0;
        return false;
    }
    const int from = StatueEnemyDistance(goal, thrown);
    int best = from;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p;
        if (ReadBoardPosition((*targets)[i], &p)) {
            const int d = StatueEnemyDistance(goal, p);
            if (d < best) {
                best = d;
            }
        }
    }
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p;
        if (ReadBoardPosition((*targets)[i], &p) && best < from && StatueEnemyDistance(goal, p) == best) {
            (*targets)[kept++] = (*targets)[i];
        }
    }
    vector[1] = kept;
    if (kept) {
        LogOnce(&g_logged_throw_toward, kOwner, "throw_toward_tag: a throw lands next to its tagged unit");
    }
    return kept != 0;
}

volatile LONG g_logged_throw_into = 0;

int ThrowIntoCount(void* caster, const char* tag, const BoardPosition& p) {
    int n = 0;
    for (int oy = -1; oy <= 1; ++oy) {
        for (int ox = -1; ox <= 1; ++ox) {
            if (ox == 0 && oy == 0) {
                continue;
            }
            void* unit = FindCharacterAtPosition(caster, BoardPosition{p.x + ox, p.y + oy});
            if (unit && !UnitIsDead(unit) && UnitHasRingTag(unit, tag)) {
                ++n;
            }
        }
    }
    return n;
}

bool ThrowIntoTargetAllowed(void* ability, std::uint64_t target) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->throw_into_tag[0]) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition tile;
    return caster && ReadBoardPosition(target, &tile) && ThrowIntoCount(caster, keys->throw_into_tag, tile) > 0;
}

bool FilterThrowIntoTargets(void* ability) {
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->throw_into_tag[0] ||
        !IsReadableAddress(static_cast<const char*>(ability) + kAbilityTargetListOffset,
                           sizeof(std::uint32_t) * 4)) {
        return true;
    }
    auto* vector = reinterpret_cast<std::uint32_t*>(static_cast<char*>(ability) + kAbilityTargetListOffset);
    const std::uint32_t count = vector[1];
    auto** targets = reinterpret_cast<std::uint64_t**>(vector + 2);
    if (count > 4096 || (count != 0 && (!*targets ||
                                        !IsWritableAddress(*targets, count * sizeof(std::uint64_t))))) {
        return true;
    }
    void* caster = AbilityCaster(ability);
    if (!caster) {
        vector[1] = 0;
        return false;
    }
    int best = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p;
        if (ReadBoardPosition((*targets)[i], &p)) {
            const int n = ThrowIntoCount(caster, keys->throw_into_tag, p);
            if (n > best) {
                best = n;
            }
        }
    }
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        BoardPosition p;
        if (best > 0 && ReadBoardPosition((*targets)[i], &p) &&
            ThrowIntoCount(caster, keys->throw_into_tag, p) == best) {
            (*targets)[kept++] = (*targets)[i];
        }
    }
    vector[1] = kept;
    if (kept) {
        LogOnce(&g_logged_throw_into, kOwner, "throw_into_tag: a throw lands among its tagged units");
    }
    return kept != 0;
}
