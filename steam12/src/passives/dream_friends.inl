constexpr int kMaxDreamFriendsRules = 2;
constexpr int kMaxDreamFriendCasts = 8;
struct DreamFriendsRule {
    char passive[kIdBufSize];
    char cast[2][kIdBufSize];
    char status[kIdBufSize];
    int min;
    int max;
};
struct DreamFriendCast {
    void* unit;
    void* battle;
    void* node;
};
DreamFriendsRule g_dream_friends_rules[kMaxDreamFriendsRules] = {};
int g_dream_friends_rule_count = 0;
DreamFriendCast g_dream_friend_casts[kMaxDreamFriendCasts] = {};
int g_dream_friend_cast_next = 0;
bool g_dream_friends_out = false;
volatile LONG g_logged_dream_friends_cast = 0;
volatile LONG g_logged_dream_friends_missing = 0;
volatile LONG g_logged_dream_friends_held = 0;
volatile LONG g_logged_dream_friends_end = 0;

void BuildDreamFriendsRules() {
    g_dream_friends_rule_count = 0;
    g_dream_friends_out = false;
    for (DreamFriendCast& cast : g_dream_friend_casts) {
        cast = {};
    }
    for (int i = 0; i < g_gimmick_rule_count && g_dream_friends_rule_count < kMaxDreamFriendsRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "dream_friends")) {
            continue;
        }
        DreamFriendsRule& out = g_dream_friends_rules[g_dream_friends_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "cast", out.cast[0], kIdBufSize);
        if (!GetRuleArg(rule.args, "cast2", out.cast[1], kIdBufSize) || !out.cast[1][0]) {
            CopyRuleText(out.cast[1], kIdBufSize, out.cast[0]);
        }
        GetRuleArg(rule.args, "status", out.status, sizeof(out.status));
        out.min = RuleArgInt(rule.args, "min", 2);
        out.max = RuleArgInt(rule.args, "max", 3);
        if (out.max < out.min) {
            out.max = out.min;
        }
        if (out.passive[0] && out.cast[0][0] && out.status[0] && out.min > 0 && out.max <= kMaxDreamFriendCasts) {
            ++g_dream_friends_rule_count;
        } else {
            Log(kOwner, "rules: dream_friends needs a passive, cast=, status= and 1 <= min <= max <= 8; line ignored");
        }
    }
}

int DreamFriendStacks(void* unit) {
    if (!unit || !g_dream_friends_out) {
        return 0;
    }
    for (int i = 0; i < g_dream_friends_rule_count; ++i) {
        int stacks = 0;
        if (ReadLiveStatusStacksByName(unit, g_dream_friends_rules[i].status, &stacks) && stacks > 0) {
            return stacks;
        }
    }
    return 0;
}

bool DreamFriendUnit(void* unit) {
    return DreamFriendStacks(unit) > 0;
}

bool DreamFriendRestricted(void* unit) {
    return DreamFriendStacks(unit) == 1;
}

bool DreamFriendsWaiting(void* reference) {
    if (!g_dream_friends_out) {
        return false;
    }
    constexpr int kMaxUnits = 128;
    void* units[kMaxUnits] = {};
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        if (units[i] && units[i] != reference && !UnitIsDead(units[i]) && DreamFriendUnit(units[i])) {
            return true;
        }
    }
    return false;
}

void RunDreamFriendsDismiss(std::uintptr_t payload) {
    void* reference = reinterpret_cast<void*>(payload);
    if (!reference || !FollowUpCharacterAlive(reference)) {
        g_dream_friends_out = false;
        return;
    }
    constexpr int kMaxUnits = 128;
    void* units[kMaxUnits] = {};
    const int n = CollectBoardUnits(reference, units, kMaxUnits);
    for (int i = 0; i < n; ++i) {
        if (units[i] && units[i] != reference && !UnitIsDead(units[i]) && DreamFriendUnit(units[i])) {
            DispatchVanillaEffect(units[i], "Die", 1, units[i]);
        }
    }
    g_dream_friends_out = false;
    LogOnce(&g_logged_dream_friends_end, kOwner, "dream_friends: the dream ended, its friends are gone");
}

void DreamFriendsDismiss(void* reference) {
    if (!g_dream_friends_out || !reference) {
        return;
    }
    if (!QueueGameCallback(reference, &RunDreamFriendsDismiss, reinterpret_cast<std::uintptr_t>(reference))) {
        RunDreamFriendsDismiss(reinterpret_cast<std::uintptr_t>(reference));
    }
}

void RunDreamFriendCast(std::uintptr_t payload) {
    DreamFriendCast& entry = g_dream_friend_casts[payload % kMaxDreamFriendCasts];
    const DreamFriendCast cast = entry;
    entry = {};
    if (!cast.unit || !cast.node || !FollowUpCharacterAlive(cast.unit) || ReadBattleKey(cast.unit) != cast.battle) {
        return;
    }
    DispatchEffectNode(cast.unit, "ForceUseAbility", cast.node);
    LogOnce(&g_logged_dream_friends_cast, kOwner, "dream_friends: a dreamer called a friend");
}

void DreamFriendsOnStart(void* character, DreamUnit* dreamer) {
    if (g_dream_friends_rule_count == 0 || !character || !dreamer || dreamer->friends_cast) {
        return;
    }
    for (int r = 0; r < g_dream_friends_rule_count; ++r) {
        const DreamFriendsRule& rule = g_dream_friends_rules[r];
        const int level = DukePassiveLevel(character, rule.passive);
        if (level <= 0) {
            continue;
        }
        const char* id = rule.cast[level >= 2 ? 1 : 0];
        const void* gon = AbilityDefinitionGon(id);
        void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
        if (GonNodeType(node) == 0) {
            LogOnce(&g_logged_dream_friends_missing, kOwner,
                    "dream_friends: the cast ability is missing or has no self_force field");
            return;
        }
        int count = rule.min;
        for (int i = rule.min; i < rule.max; ++i) {
            if (DreamRoll(50)) {
                ++count;
            }
        }
        dreamer->friends_cast = true;
        g_dream_friends_out = true;
        void* battle = ReadBattleKey(character);
        for (int i = 0; i < count; ++i) {
            const int slot = g_dream_friend_cast_next;
            g_dream_friend_cast_next = (slot + 1) % kMaxDreamFriendCasts;
            g_dream_friend_casts[slot] = {character, battle, node};
            if (!QueueGameCallback(character, &RunDreamFriendCast, static_cast<std::uintptr_t>(slot))) {
                RunDreamFriendCast(static_cast<std::uintptr_t>(slot));
            }
        }
        return;
    }
}

void DreamFriendsAnyTurnBegin(void* character) {
    if (g_dream_friends_rule_count == 0 || !character) {
        return;
    }
    for (DreamUnit& dreamer : g_dream_units) {
        if (!dreamer.unit || !dreamer.held || !MeterOwnerEnabled(dreamer.unit, g_dream_rules[dreamer.rule].owner)) {
            continue;
        }
        if (dreamer.unit != character && DreamFriendUnit(character)) {
            LogOnce(&g_logged_dream_friends_held, kOwner, "dream_friends: the dream is held for a friend's turn");
            continue;
        }
        if (!FollowUpCharacterAlive(dreamer.unit) || ReadBattleKey(dreamer.unit) != dreamer.battle) {
            dreamer.held = false;
            DreamFriendsDismiss(character);
            continue;
        }
        WakeDreamer(dreamer.unit, &dreamer);
    }
}
