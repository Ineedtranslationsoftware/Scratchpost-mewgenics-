constexpr int kMaxTurnDisorderRules = 32;
constexpr int kMaxTurnDisorderOwners = 16;
constexpr int kSpawnDatabasePassivePoolsOffset = 0x458;

struct TurnDisorderRule {
    char passive[kIdBufSize];
    char pool[kIdBufSize];
    char skip[1024];
    bool popup;
    bool hold[2];
    int turns[2];
};
TurnDisorderRule g_turn_disorder_rules[kMaxTurnDisorderRules] = {};
int g_turn_disorder_rule_count = 0;

struct TurnDisorderSlot {
    GameString id;
    int level;
    int pad;
};
static_assert(sizeof(TurnDisorderSlot) == 0x28, "CatData passive slot size");

struct TurnDisorderOwner {
    void* character;
    bool attached;
    int generation;
    int turns_left;
    TurnDisorderSlot slot;
};
TurnDisorderOwner g_turn_disorder_owners[kMaxTurnDisorderOwners] = {};
int g_turn_disorder_next = 0;
CharacterPassiveSlotFn g_character_attach_passive = nullptr;
CharacterPassiveSlotFn g_character_detach_passive = nullptr;
volatile LONG g_logged_turn_disorder_attach = 0;
volatile LONG g_logged_turn_disorder_cure = 0;
volatile LONG g_logged_turn_disorder_missing = 0;
volatile LONG g_turn_disorder_logs = 0;

void BuildTurnDisorderRules() {
    g_turn_disorder_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_turn_disorder_rule_count < kMaxTurnDisorderRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "turn_disorder") && !TextEquals(rule.type, "temp_passive")) {
            continue;
        }
        TurnDisorderRule& out = g_turn_disorder_rules[g_turn_disorder_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        if (!GetRuleArg(rule.args, "pool", out.pool, sizeof(out.pool)) || !out.pool[0]) {
            Log(kOwner, "turn_disorder: rule without pool= ignored");
            continue;
        }
        GetRuleArg(rule.args, "skip", out.skip, sizeof(out.skip));
        char flag[16] = {};
        GetRuleArg(rule.args, "popup", flag, sizeof(flag));
        out.popup = TextEquals(flag, "true");
        flag[0] = 0;
        GetRuleArg(rule.args, "hold1", flag, sizeof(flag));
        out.hold[0] = TextEquals(flag, "true");
        flag[0] = 0;
        GetRuleArg(rule.args, "hold2", flag, sizeof(flag));
        out.hold[1] = flag[0] ? TextEquals(flag, "true") : out.hold[0];
        out.turns[0] = RuleArgInt(rule.args, "turns1", RuleArgInt(rule.args, "turns", 1));
        if (out.turns[0] < 1) out.turns[0] = 1;
        out.turns[1] = RuleArgInt(rule.args, "turns2", out.turns[0]);
        if (out.turns[1] < 1) out.turns[1] = 1;
        if (out.turns[0] > 1) out.hold[0] = true;
        if (out.turns[1] > 1) out.hold[1] = true;
        ++g_turn_disorder_rule_count;
    }
}

int FindTurnDisorderRule(void* character, int* tier_out) {
    for (int i = 0; i < g_turn_disorder_rule_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(character, g_turn_disorder_rules[i].passive, &level)) {
            if (tier_out) {
                *tier_out = level >= 2 ? 1 : 0;
            }
            return i;
        }
    }
    return -1;
}

TurnDisorderOwner* FindTurnDisorderOwner(void* character, bool create) {
    for (TurnDisorderOwner& owner : g_turn_disorder_owners) {
        if (owner.character == character) {
            return &owner;
        }
    }
    if (!create) {
        return nullptr;
    }
    for (int tries = 0; tries < kMaxTurnDisorderOwners; ++tries) {
        TurnDisorderOwner& owner = g_turn_disorder_owners[g_turn_disorder_next];
        g_turn_disorder_next = (g_turn_disorder_next + 1) % kMaxTurnDisorderOwners;
        if (!owner.attached) {
            owner.character = character;
            owner.generation = 0;
            return &owner;
        }
    }
    TurnDisorderOwner& owner = g_turn_disorder_owners[g_turn_disorder_next];
    g_turn_disorder_next = (g_turn_disorder_next + 1) % kMaxTurnDisorderOwners;
    owner.attached = false;
    owner.character = character;
    owner.generation = 0;
    return &owner;
}

bool TurnDisorderListed(const char* list, const char* id) {
    const SIZE_T id_length = StringLength(id);
    const char* cursor = list;
    while (*cursor) {
        const char* start = cursor;
        while (*cursor && *cursor != ',') {
            ++cursor;
        }
        const SIZE_T length = static_cast<SIZE_T>(cursor - start);
        if (length == id_length && MemoryEquals(start, id, length)) {
            return true;
        }
        if (*cursor == ',') {
            ++cursor;
        }
    }
    return false;
}

bool PickTurnDisorder(void* character, const TurnDisorderRule& rule, char* out,
                      SIZE_T capacity) {
    const char* const* table =
        reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(table, sizeof(void*)) || !*table || !g_gon_begin ||
        !g_gon_end) {
        return false;
    }
    const void* list = GonFieldNode(*table + kSpawnDatabasePassivePoolsOffset, rule.pool);
    if (GonNodeType(list) == 0) {
        return false;
    }
    const char* cat = static_cast<const char*>(ShieldUnitCatData(character));
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || end <= begin || end - begin > kGonValueStride * 1024) {
        return false;
    }
    out[0] = 0;
    std::uint64_t eligible = 0;
    for (std::uintptr_t entry = begin; entry < end; entry += kGonValueStride) {
        GameString read;
        if (!ReadGonValueString(reinterpret_cast<const void*>(entry), &read)) {
            continue;
        }
        char id[kIdBufSize] = {};
        StdStringReadValue(&read, id, sizeof(id));
        if (g_game_string_destroy) {
            g_game_string_destroy(&read);
        }
        if (!id[0] || TurnDisorderListed(rule.skip, id)) {
            continue;
        }
        bool owned = false;
        for (int i = 0; cat && i < kInheritedSlots && !owned; ++i) {
            owned = StdStringEquals(cat + kPassiveArrayOffset + i * kPassiveArrayStride, id);
        }
        if (owned) {
            continue;
        }
        ++eligible;
        if (NextEvolveRandom() % eligible == 0) {
            lstrcpynA(out, id, static_cast<int>(capacity));
        }
    }
    return out[0] != 0;
}

void DetachTurnDisorder(TurnDisorderOwner* owner, bool refresh, const char* why) {
    if (!owner || !owner->attached) {
        return;
    }
    owner->attached = false;
    ++owner->generation;
    if (g_character_detach_passive) {
        g_character_detach_passive(owner->character, &owner->slot);
    }
    if (refresh && g_character_refresh_abilities) {
        g_character_refresh_abilities(owner->character);
    }
    LogOnce(&g_logged_turn_disorder_cure, kOwner, "turn_disorder: a turn disorder was cured");
    if (g_log && InterlockedIncrement(&g_turn_disorder_logs) <= 40) {
        char text[192];
        char id[kIdBufSize];
        StdStringReadValue(&owner->slot.id, id, sizeof(id));
        wsprintfA(text, "turn_disorder: %s cured (%s)", id, why);
        Log(kOwner, text);
    }
}

void TurnDisorderTurnBegin(void* character) {
    if (g_turn_disorder_rule_count == 0 || !character) {
        return;
    }
    TurnDisorderOwner* owner = FindTurnDisorderOwner(character, false);
    if (owner && owner->attached && owner->turns_left > 1) {
        --owner->turns_left;
        return;
    }
    DetachTurnDisorder(owner, true, "turn start");
    int tier = 0;
    const int index = FindTurnDisorderRule(character, &tier);
    if (index < 0 || !g_character_attach_passive || !g_character_detach_passive) {
        return;
    }
    const TurnDisorderRule& rule = g_turn_disorder_rules[index];
    char id[kIdBufSize];
    if (!PickTurnDisorder(character, rule, id, sizeof(id))) {
        LogOnce(&g_logged_turn_disorder_missing, kOwner,
                "turn_disorder: pool not found or nothing left to pick");
        return;
    }
    owner = FindTurnDisorderOwner(character, true);
    if (!owner) {
        return;
    }
    FreeGameString(&owner->slot.id);
    if (!InitGameString(&owner->slot.id, id)) {
        return;
    }
    owner->slot.level = 1;
    owner->slot.pad = 0;
    owner->attached = true;
    owner->turns_left = rule.turns[tier] > 0 ? rule.turns[tier] : 1;
    ++owner->generation;
    g_character_attach_passive(character, &owner->slot);
    if (g_character_refresh_abilities) {
        g_character_refresh_abilities(character);
    }
    InterlockedIncrement(&g_passive_cache_generation);
    if (rule.popup) {
        const char* const* table =
            reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
        const void* definition =
            (IsReadableAddress(table, sizeof(void*)) && *table)
                ? GonFieldNode(*table + kSpawnDatabasePassivesOffset, id)
                : nullptr;
        void* name = GonNodeType(definition) != 0 ? GetGonFieldValue(definition, "name")
                                                   : nullptr;
        if (GonNodeType(name) != 0) {
            DispatchVanillaEffect(character, "ShowText", 1, nullptr, name);
        }
    }
    LogOnce(&g_logged_turn_disorder_attach, kOwner,
            "turn_disorder: a turn disorder was attached");
    if (g_log && InterlockedIncrement(&g_turn_disorder_logs) <= 40) {
        char text[192];
        wsprintfA(text, "turn_disorder: %s for this turn%s", id,
                  rule.hold[tier] ? " (held to the next turn)" : "");
        Log(kOwner, text);
    }
}

void RunTurnDisorderCure(std::uintptr_t payload) {
    const int index = static_cast<int>(payload & 0xFF);
    const int generation = static_cast<int>(payload >> 8);
    if (index < 0 || index >= kMaxTurnDisorderOwners) {
        return;
    }
    TurnDisorderOwner* owner = &g_turn_disorder_owners[index];
    if (owner->attached && owner->generation == generation) {
        DetachTurnDisorder(owner, true, "turn end");
    }
}

void TurnDisorderTurnEnd(void* character) {
    if (g_turn_disorder_rule_count == 0 || !character) {
        return;
    }
    TurnDisorderOwner* owner = FindTurnDisorderOwner(character, false);
    if (!owner || !owner->attached) {
        return;
    }
    int tier = 0;
    const int index = FindTurnDisorderRule(character, &tier);
    if (index >= 0 && g_turn_disorder_rules[index].hold[tier]) {
        return;
    }
    const std::uintptr_t payload =
        static_cast<std::uintptr_t>(owner - g_turn_disorder_owners) |
        (static_cast<std::uintptr_t>(owner->generation) << 8);
    if (!QueueGameCallback(character, &RunTurnDisorderCure, payload)) {
        DetachTurnDisorder(owner, true, "turn end, not queued");
    }
}

void TurnDisorderBattleEnd(void* character) {
    if (g_turn_disorder_rule_count == 0 || !character) {
        return;
    }
    DetachTurnDisorder(FindTurnDisorderOwner(character, false), false, "battle end");
}
