constexpr std::uintptr_t kMissilePickReturnRva = 0x267841;
constexpr int kMaxMissileHomeRules = 4;
struct MissileHomeRule {
    char ability[kIdBufSize];
    char ability2[kIdBufSize];
    char status[kIdBufSize];
};
MissileHomeRule g_missile_home_rules[kMaxMissileHomeRules] = {};
int g_missile_home_rule_count = 0;
volatile LONG g_logged_missile_home = 0;

void BuildMissileHomeRules() {
    g_missile_home_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_missile_home_rule_count < kMaxMissileHomeRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "missile_home")) {
            continue;
        }
        MissileHomeRule& out = g_missile_home_rules[g_missile_home_rule_count];
        out = {};
        CopyRuleText(out.ability, sizeof(out.ability), rule.passive);
        wsprintfA(out.ability2, "%.90s2", out.ability);
        if (out.ability[0] && GetRuleArg(rule.args, "status", out.status, sizeof(out.status)) && out.status[0]) {
            ++g_missile_home_rule_count;
        }
    }
}

bool MissileHomeOwns(void* source, const char* ability_id) {
    GameString id;
    if (!g_character_find_ability || !InitGameString(&id, ability_id)) {
        return false;
    }
    void* ability = g_character_find_ability(source, &id, true);
    FreeGameString(&id);
    return ability != nullptr;
}

bool MissileHomeUnitListed(void* unit) {
    const unsigned char* bytes = static_cast<const unsigned char*>(unit);
    if (!IsReadableAddress(bytes + 0x4C2, 1) || bytes[0x4C2] != 0) {
        return false;
    }
    void* object = FindCharacterTacticsObject(unit);
    BoardPosition at;
    return object && IsReadableAddress(static_cast<const char*>(object) + 0x60, 1) &&
           *(static_cast<const char*>(object) + 0x60) == 0 && ReadTacticsPosition(object, &at);
}

bool MissileHomeFilter(void* source, void* target, std::uintptr_t back, bool enemy) {
    if (!enemy || g_missile_home_rule_count == 0 || back != kMissilePickReturnRva || !source || !target) {
        return enemy;
    }
    int rule = -1;
    for (int i = 0; i < g_missile_home_rule_count && rule < 0; ++i) {
        if (MissileHomeOwns(source, g_missile_home_rules[i].ability) ||
            MissileHomeOwns(source, g_missile_home_rules[i].ability2)) {
            rule = i;
        }
    }
    if (rule < 0) {
        return enemy;
    }
    const char* status = g_missile_home_rules[rule].status;
    int stacks = 0;
    if (ReadLiveStatusStacksByName(target, status, &stacks) && stacks > 0) {
        return true;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    const int count = CollectBoardUnits(source, units, kMaxUnits);
    for (int k = 0; k < count; ++k) {
        void* unit = units[k];
        int unit_stacks = 0;
        int health = 0;
        if (unit != source && unit != target && MissileHomeUnitListed(unit) &&
            ReadAt(unit, kCharacterCurrentHealthOffset, &health) && health > 0 &&
            ReadLiveStatusStacksByName(unit, status, &unit_stacks) && unit_stacks > 0 &&
            Hook_CharacterIsEnemy(source, unit, 0)) {
            LogOnce(&g_logged_missile_home, kOwner, "missile_home: Sparkles were kept to units with the status");
            return false;
        }
    }
    return enemy;
}
