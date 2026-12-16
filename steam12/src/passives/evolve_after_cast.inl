constexpr int kCharacterSpellCountOffset = 0xEC;
constexpr int kCharacterSpellListOffset = 0xF0;
constexpr int kCatDataSpellBaseOffset = 0x890;
constexpr int kSpawnDatabaseClassesOffset = 0x508;
constexpr int kSpawnDatabaseAbilityPoolsOffset = 0x3A8;
constexpr int kMaxEvolveAfterCastRules = 32;
constexpr int kMaxPendingEvolves = 16;
constexpr int kEvolveSnapshotSpells = 8;
constexpr int kEvolveCatSlots = 4;

struct EvolveAfterCastRule {
    char owner[kIdBufSize];
    char cls[64];
    char pool[kIdBufSize];
    bool keep_upgrade;
    bool all;
    bool upgrade2;
};
EvolveAfterCastRule g_evolve_after_cast_rules[kMaxEvolveAfterCastRules] = {};
int g_evolve_after_cast_count = 0;

struct PendingEvolve {
    void* caster;
    const void* definition;
    int spell_index;
    int rule;
    const void* snapshot[kEvolveSnapshotSpells];
};
PendingEvolve g_pending_evolves[kMaxPendingEvolves] = {};
int g_pending_evolve_next = 0;
std::uint64_t g_evolve_random = 0;
volatile LONG g_logged_evolve_after_cast = 0;
volatile LONG g_logged_evolve_skipped = 0;
volatile LONG g_logged_evolve_no_pool = 0;
volatile LONG g_logged_evolve_no_refresh = 0;
volatile LONG g_evolve_after_cast_logs = 0;

void BuildEvolveAfterCastRules() {
    g_evolve_after_cast_count = 0;
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_evolve_after_cast_count < kMaxEvolveAfterCastRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "evolve_after_cast") &&
            !TextEquals(rule.type, "replace_spell_after_cast")) {
            continue;
        }
        EvolveAfterCastRule& out =
            g_evolve_after_cast_rules[g_evolve_after_cast_count];
        out = {};
        CopyRuleText(out.owner, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "class", out.cls, sizeof(out.cls));
        char flag[16] = {};
        GetRuleArg(rule.args, "keep_upgrade", flag, sizeof(flag));
        out.keep_upgrade = TextEquals(flag, "true");
        flag[0] = 0;
        GetRuleArg(rule.args, "all", flag, sizeof(flag));
        out.all = TextEquals(flag, "true");
        flag[0] = 0;
        if (GetRuleArg(rule.args, "scope", flag, sizeof(flag)) && TextEquals(flag, "all")) {
            out.all = true;
        }
        flag[0] = 0;
        GetRuleArg(rule.args, "upgrade2", flag, sizeof(flag));
        out.upgrade2 = TextEquals(flag, "true");
        if (!GetRuleArg(rule.args, "pool", out.pool, sizeof(out.pool)) ||
            !out.pool[0]) {
            Log(kOwner, "evolve_after_cast: rule without pool= ignored");
            continue;
        }
        ++g_evolve_after_cast_count;
    }
}

int FindEvolveAfterCastRule(void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return -1;
    }
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + kTacticsObjectCatDataOffset);
    const bool class_readable =
        cat && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20);
    for (int i = 0; i < g_evolve_after_cast_count; ++i) {
        const EvolveAfterCastRule& rule = g_evolve_after_cast_rules[i];
        if (rule.cls[0] &&
            (!class_readable ||
             !StdStringEquals(cat + kCatDataClassStringOffset, rule.cls))) {
            continue;
        }
        if (!TextEquals(rule.owner, "*") && !OwnerHasId(character, rule.owner)) {
            continue;
        }
        return i;
    }
    return -1;
}

int CharacterSpellIndex(void* character, const void* ability) {
    const char* base = static_cast<const char*>(character);
    if (!character || !ability ||
        !IsReadableAddress(base + kCharacterSpellCountOffset,
                           sizeof(std::uint32_t) + sizeof(void*))) {
        return -1;
    }
    const std::uint32_t count =
        *reinterpret_cast<const std::uint32_t*>(base + kCharacterSpellCountOffset);
    void* const* list =
        *reinterpret_cast<void* const* const*>(base + kCharacterSpellListOffset);
    if (!list || count == 0 || count > 16 ||
        !IsReadableAddress(list, count * sizeof(void*))) {
        return -1;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        if (list[i] == ability) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void* CharacterSpellAt(void* character, int index) {
    const char* base = static_cast<const char*>(character);
    if (!character || index < 0 ||
        !IsReadableAddress(base + kCharacterSpellCountOffset,
                           sizeof(std::uint32_t) + sizeof(void*))) {
        return nullptr;
    }
    const std::uint32_t count =
        *reinterpret_cast<const std::uint32_t*>(base + kCharacterSpellCountOffset);
    void* const* list =
        *reinterpret_cast<void* const* const*>(base + kCharacterSpellListOffset);
    if (!list || static_cast<std::uint32_t>(index) >= count || count > 16 ||
        !IsReadableAddress(list, count * sizeof(void*))) {
        return nullptr;
    }
    return list[index];
}

int SplitSpellLevel(const char* id, int* level_out) {
    const int end = static_cast<int>(StringLength(id));
    int digits = end;
    while (digits > 0 && id[digits - 1] >= '0' && id[digits - 1] <= '9') {
        --digits;
    }
    int level = 1;
    if (digits < end && end - digits <= 3 && digits > 0) {
        level = 0;
        for (int i = digits; i < end; ++i) {
            level = level * 10 + (id[i] - '0');
        }
    } else {
        digits = end;
    }
    if (level_out) {
        *level_out = level;
    }
    return digits;
}

bool SameSpellFamily(const char* a, const char* b) {
    const int la = SplitSpellLevel(a, nullptr);
    const int lb = SplitSpellLevel(b, nullptr);
    if (la != lb) {
        return false;
    }
    for (int i = 0; i < la; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

void BaseSpellId(const char* id, char* out, SIZE_T capacity) {
    lstrcpynA(out, id, static_cast<int>(capacity));
    const int base = SplitSpellLevel(id, nullptr);
    if (base < static_cast<int>(StringLength(id)) && base < static_cast<int>(capacity)) {
        char trimmed[kIdBufSize];
        lstrcpynA(trimmed, id, base + 1 < kIdBufSize ? base + 1 : kIdBufSize);
        if (AbilityDefinitionGon(trimmed)) {
            lstrcpynA(out, trimmed, static_cast<int>(capacity));
        }
    }
}

void UpgradedSpellId(const char* id, char* out, SIZE_T capacity) {
    lstrcpynA(out, id, static_cast<int>(capacity));
    int level = 1;
    const int base = SplitSpellLevel(id, &level);
    char next[kIdBufSize];
    lstrcpynA(next, id, base + 1 < kIdBufSize ? base + 1 : kIdBufSize);
    char number[16];
    wsprintfA(number, "%d", level + 1);
    lstrcatA(next, number);
    if (AbilityDefinitionGon(next)) {
        lstrcpynA(out, next, static_cast<int>(capacity));
    }
}

bool IsUpgradedSpellId(const char* id) {
    int level = 1;
    const int base = SplitSpellLevel(id, &level);
    if (level < 2) {
        return false;
    }
    char trimmed[kIdBufSize];
    lstrcpynA(trimmed, id, base + 1 < kIdBufSize ? base + 1 : kIdBufSize);
    return AbilityDefinitionGon(trimmed) != nullptr;
}

std::uint64_t NextEvolveRandom() {
    if (!g_evolve_random) {
        LARGE_INTEGER counter = {};
        QueryPerformanceCounter(&counter);
        g_evolve_random = static_cast<std::uint64_t>(counter.QuadPart) ^
                          (static_cast<std::uint64_t>(GetTickCount64()) << 21) ^
                          0x9E3779B97F4A7C15ull;
    }
    g_evolve_random ^= g_evolve_random << 13;
    g_evolve_random ^= g_evolve_random >> 7;
    g_evolve_random ^= g_evolve_random << 17;
    return g_evolve_random;
}

const void* EvolvePoolList(const char* pool) {
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) {
        return nullptr;
    }
    const char* data = *slot;
    const void* cls = GonFieldNode(data + kSpawnDatabaseClassesOffset, pool);
    if (GonNodeType(cls) == 3) {
        const void* list = GonFieldNode(cls, "ability_pool");
        if (GonNodeType(list) != 0) {
            return list;
        }
    }
    const void* named = GonFieldNode(data + kSpawnDatabaseAbilityPoolsOffset, pool);
    return GonNodeType(named) != 0 ? named : nullptr;
}

bool PickEvolveSpell(const char* pool, const char* const* held, int held_count,
                     char* out, SIZE_T capacity) {
    const void* list = EvolvePoolList(pool);
    if (!list || !g_gon_begin || !g_gon_end) {
        return false;
    }
    const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(list));
    const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(list));
    if (!begin || end <= begin || end - begin > kGonValueStride * 4096) {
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
        if (!id[0]) {
            continue;
        }
        bool owned = false;
        for (int i = 0; i < held_count && !owned; ++i) {
            owned = held[i][0] && SameSpellFamily(id, held[i]);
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

bool EmptySpellSlot(const char* id) {
    return !id || !id[0] || TextEquals(id, "None");
}

constexpr int kEvolveQueueDepth = 2;
constexpr int kMaxEvolveQueues = 32;
struct EvolveQueue {
    const void* cat;
    int slot;
    int count;
    char held[kIdBufSize];
    char next[kEvolveQueueDepth][kIdBufSize];
};
EvolveQueue g_evolve_queues[kMaxEvolveQueues] = {};
int g_evolve_queue_next = 0;

EvolveQueue* FindEvolveQueue(const void* cat, int slot, bool create) {
    for (EvolveQueue& queue : g_evolve_queues) {
        if (queue.cat == cat && queue.slot == slot) {
            return &queue;
        }
    }
    if (!create) {
        return nullptr;
    }
    EvolveQueue& queue = g_evolve_queues[g_evolve_queue_next];
    g_evolve_queue_next = (g_evolve_queue_next + 1) % kMaxEvolveQueues;
    queue = {};
    queue.cat = cat;
    queue.slot = slot;
    return &queue;
}

int AddQueuedPicks(const void* cat, const char** taken, int count, int capacity) {
    for (EvolveQueue& queue : g_evolve_queues) {
        if (queue.cat != cat) {
            continue;
        }
        for (int k = 0; k < queue.count && count < capacity; ++k) {
            taken[count++] = queue.next[k];
        }
    }
    return count;
}

int EvolveQueueFor(void* character, int slot, int depth,
                   char (*out)[kIdBufSize]) {
    depth = depth > kEvolveQueueDepth ? kEvolveQueueDepth : depth;
    if (!character || slot < 0 || slot >= kEvolveCatSlots || depth <= 0 ||
        !IsReadableAddress(static_cast<char*>(character) + kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return 0;
    }
    const int rule = FindEvolveAfterCastRule(character);
    const char* cat = *reinterpret_cast<const char* const*>(
        static_cast<char*>(character) + kTacticsObjectCatDataOffset);
    if (rule < 0 || !cat ||
        !IsReadableAddress(cat + kAbilityArrayOffset, kEvolveCatSlots * 0x20)) {
        return 0;
    }
    char held_ids[kEvolveCatSlots][kIdBufSize] = {};
    for (int i = 0; i < kEvolveCatSlots; ++i) {
        StdStringReadValue(cat + kAbilityArrayOffset + i * 0x20, held_ids[i],
                           sizeof(held_ids[i]));
    }
    if (EmptySpellSlot(held_ids[slot])) {
        return 0;
    }
    EvolveQueue* queue = FindEvolveQueue(cat, slot, true);
    if (!TextEquals(queue->held, held_ids[slot])) {
        queue->count = 0;
        lstrcpynA(queue->held, held_ids[slot], kIdBufSize);
    }
    while (queue->count < depth) {
        const char* taken[kEvolveCatSlots + kMaxEvolveQueues * kEvolveQueueDepth];
        int count = 0;
        for (int i = 0; i < kEvolveCatSlots; ++i) {
            taken[count++] = held_ids[i];
        }
        count = AddQueuedPicks(cat, taken, count,
                               kEvolveCatSlots + kMaxEvolveQueues * kEvolveQueueDepth);
        char picked[kIdBufSize];
        if (!FreeRepeatPickBack(character, taken, count, picked, sizeof(picked)) &&
            !PickEvolveSpell(g_evolve_after_cast_rules[rule].pool, taken, count, picked,
                             sizeof(picked))) {
            break;
        }
        lstrcpynA(queue->next[queue->count], picked, kIdBufSize);
        ++queue->count;
    }
    const int shown = queue->count < depth ? queue->count : depth;
    for (int k = 0; k < shown; ++k) {
        lstrcpynA(out[k], queue->next[k], kIdBufSize);
    }
    return shown;
}

bool TakeEvolveQueue(const void* cat, int slot, const char* old_id,
                     const char* const* taken, int taken_count, char* out,
                     SIZE_T capacity) {
    EvolveQueue* queue = FindEvolveQueue(cat, slot, false);
    if (!queue) {
        return false;
    }
    bool usable = queue->count > 0 && TextEquals(queue->held, old_id);
    for (int i = 0; usable && i < taken_count; ++i) {
        usable = !(taken[i][0] && SameSpellFamily(queue->next[0], taken[i]));
    }
    if (!usable) {
        queue->count = 0;
        return false;
    }
    lstrcpynA(out, queue->next[0], static_cast<int>(capacity));
    for (int k = 1; k < queue->count; ++k) {
        lstrcpynA(queue->next[k - 1], queue->next[k], kIdBufSize);
    }
    --queue->count;
    return true;
}

void EvolveQueueAdvance(const void* cat, int slot, const char* new_id) {
    if (EvolveQueue* queue = FindEvolveQueue(cat, slot, false)) {
        lstrcpynA(queue->held, new_id, kIdBufSize);
    }
}

void RunPendingEvolve(std::uintptr_t payload) {
    PendingEvolve job = g_pending_evolves[payload % kMaxPendingEvolves];
    g_pending_evolves[payload % kMaxPendingEvolves] = {};
    if (!job.caster || job.rule < 0 || job.rule >= g_evolve_after_cast_count ||
        !g_string_assign ||
        !IsReadableAddress(static_cast<char*>(job.caster) +
                               kCharacterCurrentHealthOffset, sizeof(int)) ||
        *reinterpret_cast<const int*>(static_cast<char*>(job.caster) +
                                      kCharacterCurrentHealthOffset) <= 0) {
        return;
    }
    if (!g_character_refresh_abilities) {
        LogOnce(&g_logged_evolve_no_refresh, kOwner,
                "evolve_after_cast: RefreshAbilities unavailable, nothing evolves");
        return;
    }
    void* ability = CharacterSpellAt(job.caster, job.spell_index);
    if (!ability) {
        return;
    }
    const EvolveAfterCastRule& rule = g_evolve_after_cast_rules[job.rule];
    const void* now = AbilityDefinitionKey(ability);
    if (!rule.all && now != job.definition) {
        for (int i = 0; i < kEvolveSnapshotSpells; ++i) {
            if (i != job.spell_index && job.snapshot[i] == now) {
                LogOnce(&g_logged_evolve_skipped, kOwner,
                        "evolve_after_cast: spell list shifted, left alone");
                return;
            }
        }
    }
    if (job.spell_index >= kEvolveCatSlots ||
        !IsReadableAddress(static_cast<char*>(job.caster) +
                               kTacticsObjectCatDataOffset, sizeof(void*))) {
        return;
    }
    char* cat = *reinterpret_cast<char**>(static_cast<char*>(job.caster) +
                                          kTacticsObjectCatDataOffset);
    if (!cat ||
        !IsWritableAddress(cat + kAbilityArrayOffset, kEvolveCatSlots * 0x20) ||
        !IsWritableAddress(cat + kCatDataSpellBaseOffset, kEvolveCatSlots * 0x20)) {
        return;
    }
    char held_ids[kEvolveCatSlots][kIdBufSize] = {};
    const char* held[kEvolveCatSlots];
    for (int i = 0; i < kEvolveCatSlots; ++i) {
        StdStringReadValue(cat + kAbilityArrayOffset + i * 0x20, held_ids[i],
                           sizeof(held_ids[i]));
        held[i] = held_ids[i];
    }
    int level = 1;
    if (!TextEquals(rule.owner, "*")) {
        CharacterHasPassive(job.caster, rule.owner, &level);
    }
    const bool force_upgrade = rule.upgrade2 && level >= 2;
    char picked_ids[kEvolveCatSlots][kIdBufSize] = {};
    const char* taken[kEvolveCatSlots * 2 + kMaxEvolveQueues * kEvolveQueueDepth];
    for (int i = 0; i < kEvolveCatSlots; ++i) {
        taken[i] = held_ids[i];
        taken[kEvolveCatSlots + i] = picked_ids[i];
    }
    const int taken_count =
        AddQueuedPicks(cat, taken, kEvolveCatSlots * 2,
                       kEvolveCatSlots * 2 + kMaxEvolveQueues * kEvolveQueueDepth);
    int changed = 0;
    for (int i = 0; i < kEvolveCatSlots; ++i) {
        if (rule.all ? EmptySpellSlot(held_ids[i]) : i != job.spell_index) {
            continue;
        }
        char picked[kIdBufSize];
        const bool queued = TakeEvolveQueue(cat, i, held_ids[i], taken, kEvolveCatSlots * 2,
                                            picked, sizeof(picked));
        if (queued && g_log && InterlockedIncrement(&g_evolve_after_cast_logs) <= 40) {
            char text[192];
            wsprintfA(text, "evolve_after_cast: slot %d takes its shown pick %s", i, picked);
            Log(kOwner, text);
        }
        if (!queued &&
            !FreeRepeatPickBack(job.caster, taken, taken_count, picked,
                                sizeof(picked)) &&
            !PickEvolveSpell(rule.pool, taken, taken_count, picked,
                             sizeof(picked))) {
            LogOnce(&g_logged_evolve_no_pool, kOwner,
                    "evolve_after_cast: pool not found or nothing left to pick");
            break;
        }
        const char* old_id = held_ids[i];
        const bool upgraded =
            force_upgrade || (rule.keep_upgrade && IsUpgradedSpellId(old_id));
        char* new_id = picked_ids[i];
        if (upgraded) {
            UpgradedSpellId(picked, new_id, kIdBufSize);
        } else {
            lstrcpynA(new_id, picked, kIdBufSize);
        }
        char* slot = cat + kAbilityArrayOffset + i * 0x20;
        char* base_slot = cat + kCatDataSpellBaseOffset + i * 0x20;
        char base_held[kIdBufSize] = {};
        StdStringReadValue(base_slot, base_held, sizeof(base_held));
        if (SameSpellFamily(old_id, base_held)) {
            char new_base[kIdBufSize];
            BaseSpellId(new_id, new_base, sizeof(new_base));
            g_string_assign(base_slot, new_base, StringLength(new_base));
        }
        g_string_assign(slot, new_id, StringLength(new_id));
        EvolveQueueAdvance(cat, i, new_id);
        ++changed;
        if (g_log && InterlockedIncrement(&g_evolve_after_cast_logs) <= 40) {
            char text[256];
            wsprintfA(text, "evolve_after_cast: slot %d %s -> %s%s", i, old_id,
                      new_id, rule.all ? " (all)" : "");
            Log(kOwner, text);
        }
    }
    if (changed == 0) {
        return;
    }
    g_character_refresh_abilities(job.caster);
    LogOnce(&g_logged_evolve_after_cast, kOwner,
            "evolve_after_cast: a cast spell evolved");
}

struct PendingEvolveInto {
    void* caster;
    const void* definition;
    int spell_index;
    char id[kIdBufSize];
};
PendingEvolveInto g_pending_evolve_into[kMaxPendingEvolves] = {};
int g_pending_evolve_into_next = 0;
volatile LONG g_logged_evolve_into = 0;

void RunPendingEvolveInto(std::uintptr_t payload) {
    PendingEvolveInto job = g_pending_evolve_into[payload % kMaxPendingEvolves];
    g_pending_evolve_into[payload % kMaxPendingEvolves] = {};
    if (!job.caster || !job.id[0] || !g_string_assign || !g_character_refresh_abilities ||
        job.spell_index < 0 || job.spell_index >= kEvolveCatSlots ||
        !IsReadableAddress(static_cast<char*>(job.caster) + kCharacterCurrentHealthOffset, sizeof(int)) ||
        *reinterpret_cast<const int*>(static_cast<char*>(job.caster) + kCharacterCurrentHealthOffset) <= 0) {
        return;
    }
    void* ability = CharacterSpellAt(job.caster, job.spell_index);
    if (!ability || AbilityDefinitionKey(ability) != job.definition ||
        !IsReadableAddress(static_cast<char*>(job.caster) + kTacticsObjectCatDataOffset, sizeof(void*))) {
        return;
    }
    char* cat = *reinterpret_cast<char**>(static_cast<char*>(job.caster) + kTacticsObjectCatDataOffset);
    if (!cat || !IsWritableAddress(cat + kAbilityArrayOffset, kEvolveCatSlots * 0x20) ||
        !IsWritableAddress(cat + kCatDataSpellBaseOffset, kEvolveCatSlots * 0x20)) {
        return;
    }
    char* slot = cat + kAbilityArrayOffset + job.spell_index * 0x20;
    char* base_slot = cat + kCatDataSpellBaseOffset + job.spell_index * 0x20;
    char old_id[kIdBufSize] = {};
    StdStringReadValue(slot, old_id, sizeof(old_id));
    char new_id[kIdBufSize];
    if (IsUpgradedSpellId(old_id)) {
        UpgradedSpellId(job.id, new_id, sizeof(new_id));
    } else {
        lstrcpynA(new_id, job.id, kIdBufSize);
    }
    char base_held[kIdBufSize] = {};
    StdStringReadValue(base_slot, base_held, sizeof(base_held));
    if (SameSpellFamily(old_id, base_held)) {
        char new_base[kIdBufSize];
        BaseSpellId(new_id, new_base, sizeof(new_base));
        g_string_assign(base_slot, new_base, StringLength(new_base));
    }
    g_string_assign(slot, new_id, StringLength(new_id));
    g_character_refresh_abilities(job.caster);
    if (g_log && InterlockedIncrement(&g_evolve_after_cast_logs) <= 40) {
        char text[256];
        wsprintfA(text, "evolve_into: slot %d %s -> %s", job.spell_index, old_id, new_id);
        Log(kOwner, text);
    }
    LogOnce(&g_logged_evolve_into, kOwner, "evolve_into: a cast spell became its next one");
}

void ArmEvolveInto(const void* ability, void* caster) {
    if (!ability || !caster) {
        return;
    }
    const void* gon = DukeAbilityGon(ability);
    char id[kIdBufSize] = {};
    if (!gon || !GonHasField(gon, "evolve_into") || !ReadGonFieldString(gon, "evolve_into", id, sizeof(id)) ||
        !id[0]) {
        return;
    }
    const int index = CharacterSpellIndex(caster, ability);
    if (index < 0 || index >= kEvolveCatSlots) {
        return;
    }
    const int slot = g_pending_evolve_into_next;
    g_pending_evolve_into_next = (g_pending_evolve_into_next + 1) % kMaxPendingEvolves;
    PendingEvolveInto& job = g_pending_evolve_into[slot];
    job = {};
    job.caster = caster;
    job.definition = AbilityDefinitionKey(ability);
    job.spell_index = index;
    lstrcpynA(job.id, id, kIdBufSize);
    if (!QueueGameCallback(caster, &RunPendingEvolveInto, static_cast<std::uintptr_t>(slot))) {
        g_pending_evolve_into[slot] = {};
    }
}

void ArmEvolveAfterCast(const void* ability, void* caster) {
    if (g_evolve_after_cast_count == 0 || !ability || !caster) {
        return;
    }
    const int index = CharacterSpellIndex(caster, ability);
    if (index < 0) {
        return;
    }
    const int rule = FindEvolveAfterCastRule(caster);
    if (rule < 0) {
        return;
    }
    const int slot = g_pending_evolve_next;
    g_pending_evolve_next = (g_pending_evolve_next + 1) % kMaxPendingEvolves;
    PendingEvolve& job = g_pending_evolves[slot];
    job = {};
    job.caster = caster;
    job.definition = AbilityDefinitionKey(ability);
    job.spell_index = index;
    job.rule = rule;
    for (int i = 0; i < kEvolveSnapshotSpells; ++i) {
        job.snapshot[i] = AbilityDefinitionKey(CharacterSpellAt(caster, i));
    }
    if (!QueueGameCallback(caster, &RunPendingEvolve,
                           static_cast<std::uintptr_t>(slot))) {
        g_pending_evolves[slot] = {};
    }
}
