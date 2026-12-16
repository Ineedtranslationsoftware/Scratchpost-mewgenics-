bool SameSpellFamily(const char* a, const char* b);
void BaseSpellId(const char* id, char* out, SIZE_T capacity);
int CharacterSpellIndex(void* character, const void* ability);
std::uint64_t NextEvolveRandom();

constexpr int kMaxFreeRepeatRules = 4;
constexpr int kMaxFreeRepeatOwners = 8;
constexpr int kMaxFreeRepeatSpells = 48;

struct FreeRepeatRule {
    char passive[kIdBufSize];
    int back[2];
};
FreeRepeatRule g_free_repeat_rules[kMaxFreeRepeatRules] = {};
int g_free_repeat_rule_count = 0;

struct FreeRepeatOwner {
    void* character;
    void* battle;
    int count;
    char spells[kMaxFreeRepeatSpells][kIdBufSize];
};
FreeRepeatOwner g_free_repeat_owners[kMaxFreeRepeatOwners] = {};
int g_free_repeat_next = 0;
volatile LONG g_logged_free_repeat_cost = 0;
volatile LONG g_logged_free_repeat_back = 0;
volatile LONG g_free_repeat_logs = 0;

void BuildFreeRepeatRules() {
    g_free_repeat_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_free_repeat_rule_count < kMaxFreeRepeatRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "free_repeat_spells")) {
            continue;
        }
        FreeRepeatRule& out = g_free_repeat_rules[g_free_repeat_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        out.back[0] = RuleArgInt(rule.args, "back1", 0);
        out.back[1] = RuleArgInt(rule.args, "back2", out.back[0]);
        ++g_free_repeat_rule_count;
    }
}

int FindFreeRepeatRule(void* character, int* tier_out) {
    for (int i = 0; i < g_free_repeat_rule_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(character, g_free_repeat_rules[i].passive, &level)) {
            if (tier_out) {
                *tier_out = level >= 2 ? 1 : 0;
            }
            return i;
        }
    }
    return -1;
}

FreeRepeatOwner* FindFreeRepeatOwner(void* character, bool create) {
    void* battle = character ? ReadBattleKey(character) : nullptr;
    if (!battle) {
        return nullptr;
    }
    for (FreeRepeatOwner& owner : g_free_repeat_owners) {
        if (owner.character != character) {
            continue;
        }
        if (owner.battle != battle) {
            owner.battle = battle;
            owner.count = 0;
        }
        return &owner;
    }
    if (!create) {
        return nullptr;
    }
    FreeRepeatOwner& owner = g_free_repeat_owners[g_free_repeat_next];
    g_free_repeat_next = (g_free_repeat_next + 1) % kMaxFreeRepeatOwners;
    owner.character = character;
    owner.battle = battle;
    owner.count = 0;
    return &owner;
}

bool AbilityIdText(const void* ability, char* out, SIZE_T capacity) {
    out[0] = 0;
    if (!ability || !IsReadableAddress(ability, 0x30)) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon || !IsReadableAddress(static_cast<const char*>(gon) + 0x88,
                                   sizeof(GameString))) {
        return false;
    }
    StdStringReadValue(static_cast<const char*>(gon) + 0x88, out, capacity);
    return out[0] != 0;
}

void RecordFreeRepeatCast(const void* ability, void* caster) {
    if (g_free_repeat_rule_count == 0 || !ability || !caster ||
        CharacterSpellIndex(caster, ability) < 0 ||
        FindFreeRepeatRule(caster, nullptr) < 0) {
        return;
    }
    char id[kIdBufSize];
    if (!AbilityIdText(ability, id, sizeof(id))) {
        return;
    }
    FreeRepeatOwner* owner = FindFreeRepeatOwner(caster, true);
    if (!owner) {
        return;
    }
    for (int i = 0; i < owner->count; ++i) {
        if (SameSpellFamily(id, owner->spells[i])) {
            return;
        }
    }
    if (owner->count >= kMaxFreeRepeatSpells) {
        return;
    }
    BaseSpellId(id, owner->spells[owner->count], kIdBufSize);
    ++owner->count;
    if (g_log && InterlockedIncrement(&g_free_repeat_logs) <= 24) {
        char text[192];
        wsprintfA(text, "free_repeat_spells: %s cast, %d spell(s) free now",
                  owner->spells[owner->count - 1], owner->count);
        Log(kOwner, text);
    }
}

void ApplyFreeRepeatMana(void* ability) {
    if (g_free_repeat_rule_count == 0 || !ability) {
        return;
    }
    void* caster = AbilityCaster(ability);
    if (!caster) {
        return;
    }
    FreeRepeatOwner* owner = nullptr;
    for (FreeRepeatOwner& entry : g_free_repeat_owners) {
        if (entry.character == caster && entry.count > 0) {
            owner = &entry;
            break;
        }
    }
    if (!owner || owner->battle != ReadBattleKey(caster)) {
        return;
    }
    char* base = static_cast<char*>(ability);
    if (*(base + 0x4B4)) {
        return;
    }
    int* mana = reinterpret_cast<int*>(base + 0x4C);
    if (*mana <= 0) {
        return;
    }
    char id[kIdBufSize];
    if (!AbilityIdText(ability, id, sizeof(id))) {
        return;
    }
    for (int i = 0; i < owner->count; ++i) {
        if (SameSpellFamily(id, owner->spells[i])) {
            *mana = 0;
            LogOnce(&g_logged_free_repeat_cost, kOwner,
                    "free_repeat_spells: a repeat spell costs 0 mana");
            return;
        }
    }
}

bool FreeRepeatPickBack(void* caster, const char* const* taken, int taken_count,
                        char* out, SIZE_T capacity) {
    int tier = 0;
    const int rule = FindFreeRepeatRule(caster, &tier);
    if (rule < 0) {
        return false;
    }
    const int chance = g_free_repeat_rules[rule].back[tier];
    FreeRepeatOwner* owner = FindFreeRepeatOwner(caster, false);
    if (chance <= 0 || !owner || owner->count == 0 ||
        static_cast<int>(NextEvolveRandom() % 100) >= chance) {
        return false;
    }
    out[0] = 0;
    std::uint64_t eligible = 0;
    for (int i = 0; i < owner->count; ++i) {
        bool held = false;
        for (int j = 0; j < taken_count && !held; ++j) {
            held = taken[j][0] && SameSpellFamily(owner->spells[i], taken[j]);
        }
        if (held) {
            continue;
        }
        ++eligible;
        if (NextEvolveRandom() % eligible == 0) {
            lstrcpynA(out, owner->spells[i], static_cast<int>(capacity));
        }
    }
    if (out[0]) {
        LogOnce(&g_logged_free_repeat_back, kOwner,
                "free_repeat_spells: a reroll handed back a spell cast earlier");
    }
    return out[0] != 0;
}
