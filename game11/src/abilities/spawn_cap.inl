volatile LONG g_logged_spawn_cap = 0;

int SpawnCapCount(void* caster, const char* tag, int side = 0) {
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int n = CollectBoardUnits(caster, units, kMaxUnits);
    int count = 0;
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        if (!unit || !ReactingUnitAlive(unit) || !UnitHasRingTag(unit, tag)) {
            continue;
        }
        if (side != 2 && unit != caster && g_original_character_is_enemy) {
            const bool enemy = g_original_character_is_enemy(caster, unit, 0);
            if ((side == 0 && enemy) || (side == 1 && !enemy)) {
                continue;
            }
        }
        ++count;
    }
    return count;
}

bool SpawnCapReached(void* ability, void* caster) {
    if (!ability || !caster) {
        return false;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    int side = 0;
    if (const void* gon = AbilityDefinitionKey(ability)) {
        char buf[16] = {};
        if (ReadGonFieldString(gon, "spawn_cap_side", buf, sizeof(buf))) {
            if (TextEquals(buf, "enemies")) side = 1;
            else if (TextEquals(buf, "any")) side = 2;
        }
    }
    return k && REAT::Limits::AtCapacity(k->spawn_cap, k->spawn_cap_tag,
        [caster, side](const char* tag) { return SpawnCapCount(caster, tag, side); });
}
