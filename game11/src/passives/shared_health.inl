bool g_shared_health_any = false;
volatile LONG g_shared_health_logs = 0;
volatile LONG g_logged_shared_health_no_owner = 0;
constexpr int kMaxSharedHealthParts = 128;
volatile LONG g_logged_shared_health_owner_gone = 0;

constexpr int kCharacterMaxHealthBaseOffset = 0x5E8;
constexpr int kCharacterConStatOffset = 0x5C4;

void SetupSharedHealth() {
    g_shared_health_any = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        g_shared_health_any =
            g_shared_health_any || TextEquals(g_gimmick_rules[i].type, "shared_health");
    }
}

bool SharedHealthMirror(int rule_index) {
    return rule_index >= 0 && RuleArgBool(g_gimmick_rules[rule_index].args, "mirror", false);
}

int SharedHealthRule(void* character) {
    if (!g_shared_health_any || !character) {
        return -1;
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "shared_health") && rule.passive[0] &&
            UnitHasRingTag(character, rule.passive)) {
            return i;
        }
    }
    return -1;
}

struct SharedHealthPool {
    void* owner;
    std::uint32_t serial;
    bool summed;
};
constexpr int kMaxSharedHealthPools = 8;
SharedHealthPool g_shared_health_pools[kMaxSharedHealthPools] = {};
int g_shared_health_pool_next = 0;

std::uint32_t ObjectSerial(void* unit) {
    const char* at = static_cast<const char*>(unit) + 0x8;
    return IsReadableAddress(at, sizeof(std::uint32_t)) ? *reinterpret_cast<const std::uint32_t*>(at)
                                                        : 0;
}

SharedHealthPool* FindSharedHealthPool(void* owner) {
    const std::uint32_t serial = ObjectSerial(owner);
    for (SharedHealthPool& pool : g_shared_health_pools) {
        if (pool.owner == owner && pool.serial == serial) {
            return &pool;
        }
    }
    SharedHealthPool& pool = g_shared_health_pools[g_shared_health_pool_next];
    g_shared_health_pool_next = (g_shared_health_pool_next + 1) % kMaxSharedHealthPools;
    pool = {owner, serial, false};
    return &pool;
}

void* FindSharedHealthOwner(void* any_unit, const char* owner_tag) {
    if (!g_turn_manager_getter || !owner_tag[0]) {
        return nullptr;
    }
    void* manager = g_turn_manager_getter(any_unit);
    if (!manager || !IsReadableAddress(static_cast<char*>(manager) + 0x118, 0x18)) {
        return nullptr;
    }
    TurnNode* sentinel = *reinterpret_cast<TurnNode**>(static_cast<char*>(manager) + 0x118);
    int guard = 0;
    for (TurnNode* node = sentinel ? sentinel->next : nullptr; node && node != sentinel;
         node = node->next) {
        if (++guard > 256 || !IsReadableAddress(node, sizeof(TurnNode))) {
            break;
        }
        void* unit = node->character;
        if (unit && !UnitIsDead(unit) && FollowUpCharacterAlive(unit) &&
            UnitHasRingTag(unit, owner_tag)) {
            return unit;
        }
    }
    return nullptr;
}

int CollectSharedHealthParts(void* reference, const char* tag, void** out, int capacity) {
    void* units[192];
    const int count = CollectBoardUnits(reference, units, 192);
    int parts = 0;
    for (int i = 0; i < count && parts < capacity; ++i) {
        if (!UnitIsDead(units[i]) && UnitHasRingTag(units[i], tag)) {
            out[parts++] = units[i];
        }
    }
    return parts;
}

int ReadMaxHealth(void* unit) {
    const char* at = static_cast<const char*>(unit) + kCharacterMaxHealthOffset;
    return IsReadableAddress(at, sizeof(int)) ? *reinterpret_cast<const int*>(at) : 0;
}

void WriteMaxHealth(void* unit, int value) {
    char* max_at = static_cast<char*>(unit) + kCharacterMaxHealthOffset;
    char* base_at = static_cast<char*>(unit) + kCharacterMaxHealthBaseOffset;
    const char* con_at = static_cast<const char*>(unit) + kCharacterConStatOffset;
    if (!IsWritableAddress(max_at, sizeof(int)) || !IsWritableAddress(base_at, sizeof(int)) ||
        !IsReadableAddress(con_at, sizeof(int))) {
        return;
    }
    *reinterpret_cast<int*>(base_at) = value - *reinterpret_cast<const int*>(con_at) * 4;
    *reinterpret_cast<int*>(max_at) = value;
}

void ShowSharedHealth(void* const* parts, int count, void* owner) {
    const int max_health = ReadMaxHealth(owner);
    const int health = ReadCurrentHealth(owner);
    for (int i = 0; i < count; ++i) {
        if (max_health > 0 && ReadMaxHealth(parts[i]) != max_health) {
            WriteMaxHealth(parts[i], max_health);
        }
        WriteCurrentHealth(parts[i], health < 1 ? 1 : health);
    }
}

void* SharedHealthOwnerFor(void* part, int rule_index, void** parts, int* part_count) {
    const GimmickRule& rule = g_gimmick_rules[rule_index];
    char owner_tag[kIdBufSize] = {};
    GetRuleArg(rule.args, "owner", owner_tag, sizeof(owner_tag));
    void* owner = FindSharedHealthOwner(part, owner_tag);
    *part_count = CollectSharedHealthParts(part, rule.passive, parts, kMaxSharedHealthParts);
    if (!owner) {
        LogOnce(&g_logged_shared_health_no_owner, kOwner,
                "shared_health: no living owner in the turn list");
        return nullptr;
    }
    SharedHealthPool* pool = FindSharedHealthPool(owner);
    if (!pool->summed) {
        pool->summed = true;
        if (RuleArgBool(rule.args, "sum", false) && *part_count > 0) {
            int total = 0;
            for (int i = 0; i < *part_count; ++i) {
                total += ReadMaxHealth(parts[i]);
            }
            WriteMaxHealth(owner, total);
            WriteCurrentHealth(owner, total);
        }
        if (g_log) {
            char text[120];
            wsprintfA(text, "shared_health: pool set up, %d parts, owner health %d/%d", *part_count,
                      ReadCurrentHealth(owner), ReadMaxHealth(owner));
            Log(kOwner, text);
        }
    }
    return owner;
}

void SharedHealthTurnBegin(void* character) {
    if (!g_shared_health_any || !character) {
        return;
    }
    for (int r = 0; r < g_gimmick_rule_count; ++r) {
        if (!TextEquals(g_gimmick_rules[r].type, "shared_health")) {
            continue;
        }
        void* parts[kMaxSharedHealthParts];
        const int count =
            CollectSharedHealthParts(character, g_gimmick_rules[r].passive, parts, kMaxSharedHealthParts);
        if (count == 0) {
            continue;
        }
        if (SharedHealthMirror(r)) {
            continue;
        }
        int ignored = 0;
        void* owner = SharedHealthOwnerFor(parts[0], r, parts, &ignored);
        if (owner) {
            ShowSharedHealth(parts, count, owner);
        }
    }
}

struct SharedHealthWatchState {
    int rule;
    int before;
    int raw;
};

bool SharedHealthWatch(void* character, const void* damage_instance, SharedHealthWatchState* watch) {
    watch->rule = -1;
    if (!g_shared_health_any || !character || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(character) + 0x4C2)) {
        return false;
    }
    const unsigned char* instance = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(instance + kDamageInstanceTypeOffset);
    if (type == 3 || type == 5) {
        return false;
    }
    const int rule = SharedHealthRule(character);
    if (rule < 0) {
        return false;
    }
    watch->rule = rule;
    watch->before = ReadSegmentHealth(character);
    watch->raw = *reinterpret_cast<const int*>(instance + kDamageInstanceAmountOffset);
    return true;
}

struct SharedHealthPending {
    void* owner;
    void* battle;
    void* parts[kMaxSharedHealthParts];
    int count;
    bool used;
    bool owner_dies;
};
constexpr int kMaxSharedHealthPending = 4;
SharedHealthPending g_shared_health_pending[kMaxSharedHealthPending] = {};
int g_shared_health_pending_next = 0;

void RunSharedHealthDeath(std::uintptr_t slot_value) {
    SharedHealthPending& p = g_shared_health_pending[slot_value % kMaxSharedHealthPending];
    if (!p.used) {
        return;
    }
    p.used = false;
    for (int i = 0; i < p.count; ++i) {
        if (p.parts[i] && ReadBattleKey(p.parts[i]) == p.battle && !UnitIsDead(p.parts[i])) {
            DispatchVanillaEffect(p.parts[i], "Die", 1, p.parts[i]);
        }
    }
    Log(kOwner, "shared_health: pool ran out, every part died");
    if (p.owner_dies && p.owner && ReadBattleKey(p.owner) == p.battle && !UnitIsDead(p.owner)) {
        DispatchVanillaEffect(p.owner, "Die", 1, p.owner);
        Log(kOwner, "shared_health: owner_dies, the owner went with its parts");
    }
}

void RunSharedHealthOwnerDeath(std::uintptr_t slot_value) {
    SharedHealthPending& p = g_shared_health_pending[slot_value % kMaxSharedHealthPending];
    if (!p.used) {
        return;
    }
    p.used = false;
    if (p.owner && ReadBattleKey(p.owner) == p.battle && !UnitIsDead(p.owner)) {
        DispatchVanillaEffect(p.owner, "Die", 1, p.owner);
        Log(kOwner, "shared_health: the owner took its parts' last hit and died");
    }
}

constexpr ULONGLONG kSharedHealthPopTargetMs = 3200;
constexpr ULONGLONG kSharedHealthPopMinMs = 250;
constexpr ULONGLONG kSharedHealthLastPartMs = 500;
constexpr ULONGLONG kSharedHealthPanicRetryMs = 50;
constexpr ULONGLONG kSharedHealthPanicStartTimeoutMs = 2000;
struct SharedHealthPop {
    void* owner;
    void* battle;
    std::uint32_t owner_serial;
    std::uintptr_t sequence;
    void* parts[kMaxSharedHealthParts];
    std::uint32_t part_serials[kMaxSharedHealthParts];
    int count;
    int next;
    char panic[kIdBufSize];
    ULONGLONG panic_retry_until;
    ULONGLONG panic_at;
    ULONGLONG panic_repeat_ms;
    ULONGLONG panic_min_ms;
    ULONGLONG head_due;
    ULONGLONG gap;
    ULONGLONG due;
    bool active;
    bool queued;
    bool finishing;
};
SharedHealthPop g_shared_health_pop = {};
std::uintptr_t g_shared_health_pop_sequence = 0;
int SnakeOrderTailFirst(void* head, void** parts, int count);

bool SharedHealthPopUnitMatches(void* unit, void* battle, std::uint32_t serial) {
    return unit && ObjectSerial(unit) == serial && ReadBattleKey(unit) == battle && !UnitIsDead(unit);
}

bool SharedHealthStartPop(void* owner, int rule) {
    SharedHealthPop& p = g_shared_health_pop;
    const int ms = RuleArgInt(g_gimmick_rules[rule].args, "pop_ms", 0);
    if (ms <= 0 || !owner) {
        return false;
    }
    if (p.active) {
        return p.owner == owner;
    }
    void* parts[kMaxSharedHealthParts];
    const int count = CollectSharedHealthParts(owner, g_gimmick_rules[rule].passive, parts, kMaxSharedHealthParts);
    if (count == 0) {
        return false;
    }
    p = {};
    p.owner = owner;
    p.battle = ReadBattleKey(owner);
    p.owner_serial = ObjectSerial(owner);
    p.sequence = ++g_shared_health_pop_sequence;
    const auto& args = g_gimmick_rules[rule].args;
    GetRuleArg(args, "panic", p.panic, sizeof(p.panic));
    const int repeat_ms = RuleArgInt(args, "panic_ms", 1000);
    const int min_ms = RuleArgInt(args, "panic_min_ms", 0);
    p.panic_repeat_ms = repeat_ms > 0 ? repeat_ms : 0;
    p.panic_min_ms = min_ms > 0 ? min_ms : 0;
    p.count = SnakeOrderTailFirst(owner, parts, count);
    for (int i = 0; i < p.count; ++i) {
        p.parts[i] = parts[i];
        p.part_serials[i] = ObjectSerial(parts[i]);
    }
    p.gap = static_cast<ULONGLONG>(ms);
    if (p.gap * p.count > kSharedHealthPopTargetMs && p.gap > kSharedHealthPopMinMs) {
        p.gap = kSharedHealthPopTargetMs / p.count;
        if (p.gap < kSharedHealthPopMinMs) {
            p.gap = kSharedHealthPopMinMs;
        }
    }
    const ULONGLONG now = GetTickCount64();
    p.panic_retry_until = now + kSharedHealthPanicStartTimeoutMs;
    p.due = p.panic[0] ? now : now + p.gap;
    p.active = true;
    WriteCurrentHealth(owner, 1);
    if (g_log) {
        char text[120];
        wsprintfA(text, "shared_health: pop chain, %d parts %d ms apart, the owner last", p.count,
                  static_cast<int>(p.gap));
        Log(kOwner, text);
    }
    return true;
}

void RunSharedHealthPopStep(std::uintptr_t sequence) {
    SharedHealthPop& p = g_shared_health_pop;
    if (!p.active || p.sequence != sequence) {
        return;
    }
    p.queued = false;
    if (!SharedHealthPopUnitMatches(p.owner, p.battle, p.owner_serial)) {
        p = {};
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (p.panic[0] && !p.panic_at && p.next == 0) {
        if (TryPlayAnimation(p.owner, p.panic)) {
            p.panic_at = now;
            p.head_due = now + p.panic_min_ms;
            p.due = now + p.gap;
            return;
        }
        if (now < p.panic_retry_until) {
            p.due = now + kSharedHealthPanicRetryMs;
            return;
        }
        Log(kOwner, "shared_health: panic clip did not start; continuing the pop chain");
    }
    while (p.next < p.count) {
        const int index = p.next++;
        void* part = p.parts[index];
        if (SharedHealthPopUnitMatches(part, p.battle, p.part_serials[index])) {
            DispatchVanillaEffect(part, "Die", 1, part);
            p.due = now + p.gap;
            if (now + kSharedHealthLastPartMs > p.head_due) {
                p.head_due = now + kSharedHealthLastPartMs;
            }
            if (p.panic_at && p.panic_repeat_ms && now - p.panic_at >= p.panic_repeat_ms &&
                (p.count - p.next) * p.gap >= p.panic_min_ms && p.next < p.count &&
                TryPlayAnimation(p.owner, p.panic)) {
                p.panic_at = now;
            }
            return;
        }
    }
    if (now < p.head_due) {
        p.due = p.head_due;
        return;
    }
    p.finishing = true;
    void* owner = p.owner;
    DispatchVanillaEffect(owner, "Die", 1, owner);
    Log(kOwner, "shared_health: pop chain done, the owner died last");
    p = {};
}

void PollSharedHealthPop() {
    SharedHealthPop& p = g_shared_health_pop;
    if (!p.active) {
        return;
    }
    if (!SharedHealthPopUnitMatches(p.owner, p.battle, p.owner_serial)) {
        p = {};
        return;
    }
    if (p.queued || GetTickCount64() < p.due) {
        return;
    }
    p.queued = QueueGameCallback(p.owner, &RunSharedHealthPopStep, p.sequence);
    if (!p.queued) {
        RunSharedHealthPopStep(p.sequence);
    }
}

bool SharedHealthPopRefusesDeath(void* character) {
    if (!g_shared_health_any || !character || UnitIsDead(character)) {
        return false;
    }
    SharedHealthPop& p = g_shared_health_pop;
    if (p.active && p.owner == character) {
        if (p.finishing) {
            return false;
        }
        WriteCurrentHealth(character, 1);
        return true;
    }
    for (int r = 0; r < g_gimmick_rule_count; ++r) {
        const GimmickRule& rule = g_gimmick_rules[r];
        char owner_tag[kIdBufSize] = {};
        if (!TextEquals(rule.type, "shared_health") || !RuleArgBool(rule.args, "owner_dies", false) ||
            SharedHealthMirror(r) || RuleArgInt(rule.args, "pop_ms", 0) <= 0 ||
            !GetRuleArg(rule.args, "owner", owner_tag, sizeof(owner_tag)) || !UnitHasRingTag(character, owner_tag)) {
            continue;
        }
        if (SharedHealthStartPop(character, r)) {
            return true;
        }
    }
    return false;
}

void SharedHealthMirrorHit(void* character, int rule, int dealt) {
    void* parts[kMaxSharedHealthParts];
    int count = 0;
    void* owner = SharedHealthOwnerFor(character, rule, parts, &count);
    if (!owner) {
        return;
    }
    const int before = ReadCurrentHealth(owner);
    const int after = before - dealt;
    if (g_log && InterlockedIncrement(&g_shared_health_logs) <= 40) {
        char text[120];
        wsprintfA(text, "shared_health: a part lost %d, the owner %d -> %d", dealt, before, after);
        Log(kOwner, text);
    }
    if (after > 0) {
        WriteCurrentHealth(owner, after);
        return;
    }
    WriteCurrentHealth(owner, 1);
    const int slot = g_shared_health_pending_next;
    g_shared_health_pending_next = (slot + 1) % kMaxSharedHealthPending;
    SharedHealthPending& p = g_shared_health_pending[slot];
    p = {};
    p.used = true;
    p.owner = owner;
    p.battle = ReadBattleKey(character);
    if (!QueueGameCallback(character, &RunSharedHealthOwnerDeath, static_cast<std::uintptr_t>(slot))) {
        RunSharedHealthOwnerDeath(static_cast<std::uintptr_t>(slot));
    }
}

void SharedHealthAfterHit(void* character, const SharedHealthWatchState& watch, bool missed) {
    if (watch.rule < 0 || !character || missed) {
        return;
    }
    const int after = ReadSegmentHealth(character);
    int dealt = watch.before - after;
    if (SharedHealthMirror(watch.rule)) {
        if (dealt > 0) {
            SharedHealthMirrorHit(character, watch.rule, dealt);
        }
        return;
    }
    if (after <= 1 && watch.raw > dealt) {
        dealt = watch.raw;
    }
    if (dealt <= 0) {
        return;
    }
    void* parts[kMaxSharedHealthParts];
    int count = 0;
    void* owner = SharedHealthOwnerFor(character, watch.rule, parts, &count);
    if (!owner) {
        if (after <= 1 && watch.raw >= watch.before) {
            const int slot = g_shared_health_pending_next;
            g_shared_health_pending_next = (slot + 1) % kMaxSharedHealthPending;
            SharedHealthPending& p = g_shared_health_pending[slot];
            p = {};
            p.used = true;
            p.battle = ReadBattleKey(character);
            p.count = 1;
            p.parts[0] = character;
            if (!QueueGameCallback(character, &RunSharedHealthDeath,
                                   static_cast<std::uintptr_t>(slot))) {
                RunSharedHealthDeath(static_cast<std::uintptr_t>(slot));
            }
        }
        return;
    }
    const int pool_after = ReadCurrentHealth(owner) - dealt;
    if (g_log && InterlockedIncrement(&g_shared_health_logs) <= 40) {
        char text[120];
        wsprintfA(text, "shared_health: hit for %d, pool %d -> %d", dealt, ReadCurrentHealth(owner),
                  pool_after);
        Log(kOwner, text);
    }
    if (pool_after > 0) {
        WriteCurrentHealth(owner, pool_after);
        ShowSharedHealth(parts, count, owner);
        return;
    }
    WriteCurrentHealth(owner, 1);
    if (RuleArgBool(g_gimmick_rules[watch.rule].args, "owner_dies", false) &&
        SharedHealthStartPop(owner, watch.rule)) {
        return;
    }
    const int slot = g_shared_health_pending_next;
    g_shared_health_pending_next = (slot + 1) % kMaxSharedHealthPending;
    SharedHealthPending& p = g_shared_health_pending[slot];
    p.used = true;
    p.owner_dies = RuleArgBool(g_gimmick_rules[watch.rule].args, "owner_dies", false);
    p.owner = owner;
    p.battle = ReadBattleKey(character);
    p.count = count;
    for (int i = 0; i < count; ++i) {
        p.parts[i] = parts[i];
    }
    if (!QueueGameCallback(character, &RunSharedHealthDeath, static_cast<std::uintptr_t>(slot))) {
        RunSharedHealthDeath(static_cast<std::uintptr_t>(slot));
    }
}

void SharedHealthOnOwnerDie(void* character) {
    if (!g_shared_health_any || !character) {
        return;
    }
    for (int r = 0; r < g_gimmick_rule_count; ++r) {
        const GimmickRule& rule = g_gimmick_rules[r];
        char owner_tag[kIdBufSize] = {};
        if (!TextEquals(rule.type, "shared_health") || !RuleArgBool(rule.args, "owner_dies", false) ||
            SharedHealthMirror(r) || !GetRuleArg(rule.args, "owner", owner_tag, sizeof(owner_tag)) ||
            !UnitHasRingTag(character, owner_tag)) {
            continue;
        }
        const int slot = g_shared_health_pending_next;
        g_shared_health_pending_next = (slot + 1) % kMaxSharedHealthPending;
        SharedHealthPending& p = g_shared_health_pending[slot];
        p = {};
        p.battle = ReadBattleKey(character);
        p.count = CollectSharedHealthParts(character, rule.passive, p.parts, kMaxSharedHealthParts);
        if (p.count == 0) {
            continue;
        }
        p.used = true;
        if (!QueueGameCallback(character, &RunSharedHealthDeath, static_cast<std::uintptr_t>(slot))) {
            RunSharedHealthDeath(static_cast<std::uintptr_t>(slot));
        }
        LogOnce(&g_logged_shared_health_owner_gone, kOwner, "shared_health: owner_dies, the owner died and its parts go");
    }
}
