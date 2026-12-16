constexpr std::uint32_t kTinkererExplosionRva = 0x8E7C50;
constexpr unsigned char kExpectedTinkererExplosionPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x4C,
    0x89, 0x48, 0x20, 0x48, 0x89, 0x48, 0x08, 0x55,
};
constexpr std::uint64_t kExplosionElementBits = 0x40;
constexpr std::uint64_t kExplosionElementBit = 1ull << 16;
constexpr int kExplosionNewId = -1;
constexpr SIZE_T kDamageInstanceOriginOffset = 0x9C;

struct GameCharacterVector {
    std::uint32_t capacity;
    std::uint32_t count;
    void** data;
};
using TinkererExplosionFn = void(__fastcall*)(void* source, void* ability, void* passive,
                                              std::uint64_t center, int damage, void* exploding,
                                              GameCharacterVector* skip, std::uint64_t elements,
                                              GameString* particle, int flag, int radius,
                                              int id);
TinkererExplosionFn g_tinkerer_explosion = nullptr;
bool g_tinkerer_explosion_checked = false;

constexpr int kMaxExplosiveStrip = 4;
struct ExplosiveAttackRule {
    char passive[kIdBufSize];
    int per[2];
    int max_radius;
    char strip[kMaxExplosiveStrip][kIdBufSize];
    int strip_count;
    char strip_class[kIdBufSize];
};
constexpr int kMaxExplosiveAttackRules = 2;
ExplosiveAttackRule g_explosive_attack_rules[kMaxExplosiveAttackRules] = {};
int g_explosive_attack_count = 0;

struct ExplosiveAttackPending {
    void* source;
    void* target;
    void* battle;
    BoardPosition center;
    int damage;
    int radius;
};
constexpr int kMaxExplosiveAttackPending = 8;
ExplosiveAttackPending g_explosive_attack_pending[kMaxExplosiveAttackPending] = {};

struct ExplosiveAttackApply {
    void* ability;
    void* source;
    void* battle;
    BoardPosition center;
    void* target;
    int damage;
};
constexpr int kExplosiveApplyDepth = 8;
ExplosiveAttackApply g_explosive_apply = {};
ExplosiveAttackApply g_explosive_apply_stack[kExplosiveApplyDepth] = {};
int g_explosive_apply_depth = 0;
int g_explosive_apply_overflow = 0;
void* g_explosive_done_ability = nullptr;

constexpr int kMaxExplosiveBlasts = 8;
ExplosiveAttackPending g_explosive_blasts[kMaxExplosiveBlasts] = {};
int g_explosive_blast_next = 0;

volatile LONG g_logged_explosive_attack = 0;
volatile LONG g_logged_explosive_attack_empty = 0;
volatile LONG g_logged_explosive_attack_ring = 0;
volatile LONG g_logged_explosive_attack_fail = 0;
volatile LONG g_logged_explosive_attack_full = 0;
volatile LONG g_logged_explosive_attack_strip = 0;
volatile LONG g_logged_explosive_attack_preview = 0;

void BuildExplosiveAttackRules() {
    g_explosive_attack_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_explosive_attack_count < kMaxExplosiveAttackRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "explosive_attack")) {
            continue;
        }
        ExplosiveAttackRule& out = g_explosive_attack_rules[g_explosive_attack_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        out.per[0] = RuleArgInt(rule.args, "per1", 4);
        out.per[1] = RuleArgInt(rule.args, "per2", out.per[0]);
        out.max_radius = RuleArgInt(rule.args, "max", 4);
        char list[kIdBufSize * kMaxExplosiveStrip] = {};
        if (GetRuleArg(rule.args, "strip", list, sizeof(list))) {
            const char* p = list;
            while (*p && out.strip_count < kMaxExplosiveStrip) {
                SIZE_T n = 0;
                while (p[n] && p[n] != ',') ++n;
                if (n > 0 && n < kIdBufSize) {
                    CopyRuleToken(out.strip[out.strip_count++], kIdBufSize, p, n);
                }
                p += n;
                if (*p == ',') ++p;
            }
        }
        GetRuleArg(rule.args, "strip_class", out.strip_class, sizeof(out.strip_class));
        if (out.passive[0] && out.per[0] > 0 && out.per[1] > 0 && out.max_radius > 0) {
            ++g_explosive_attack_count;
        }
    }
    for (ExplosiveAttackPending& pending : g_explosive_attack_pending) {
        pending = {};
    }
    for (ExplosiveAttackPending& blast : g_explosive_blasts) {
        blast = {};
    }
    g_explosive_apply = {};
    g_explosive_apply_depth = 0;
    g_explosive_apply_overflow = 0;
    g_explosive_done_ability = nullptr;
}

TinkererExplosionFn TinkererExplosion() {
    if (!g_tinkerer_explosion_checked) {
        g_tinkerer_explosion_checked = true;
        if (g_game_base && PrologueMatches(g_game_base, kTinkererExplosionRva,
                                           kExpectedTinkererExplosionPrologue,
                                           sizeof(kExpectedTinkererExplosionPrologue))) {
            g_tinkerer_explosion = reinterpret_cast<TinkererExplosionFn>(g_game_base +
                                                                         kTinkererExplosionRva);
        } else {
            Log(kOwner, "explosive_attack: the game's explosion did not match, rule off");
        }
    }
    return g_tinkerer_explosion;
}

int ExplosiveAttackRadius(void* source, int damage) {
    for (int i = 0; i < g_explosive_attack_count; ++i) {
        const ExplosiveAttackRule& rule = g_explosive_attack_rules[i];
        const int level = DukePassiveLevel(source, rule.passive);
        if (level <= 0) {
            continue;
        }
        const int radius = 1 + (damage > 0 ? damage : 0) / rule.per[level >= 2 ? 1 : 0];
        return radius < rule.max_radius ? radius : rule.max_radius;
    }
    return 0;
}

const ExplosiveAttackRule* ExplosiveAttackRuleOf(void* source) {
    for (int i = 0; i < g_explosive_attack_count; ++i) {
        if (DukePassiveLevel(source, g_explosive_attack_rules[i].passive) > 0) {
            return &g_explosive_attack_rules[i];
        }
    }
    return nullptr;
}

bool ExplosiveAttackClassIs(void* character, const char* cls) {
    if (!cls || !cls[0]) {
        return true;
    }
    const char* base = static_cast<const char*>(character);
    if (!character || !IsReadableAddress(base + kTacticsObjectCatDataOffset, sizeof(void*))) {
        return false;
    }
    const char* cat = *reinterpret_cast<const char* const*>(base + kTacticsObjectCatDataOffset);
    return cat && IsReadableAddress(cat + kCatDataClassStringOffset, 0x20) &&
           StdStringEquals(cat + kCatDataClassStringOffset, cls);
}

void ExplosiveAttackStrip(void* source) {
    const ExplosiveAttackRule* rule = ExplosiveAttackRuleOf(source);
    if (!rule || rule->strip_count == 0 || !ExplosiveAttackClassIs(source, rule->strip_class)) {
        return;
    }
    for (int i = 0; i < rule->strip_count; ++i) {
        const int stacks = ReadStatusStacks(source, rule->strip[i]);
        if (stacks > 0) {
            DispatchStatusThroughChain(source, rule->strip[i], -stacks, source);
            LogOnce(&g_logged_explosive_attack_strip, kOwner, "explosive_attack: the blast took the owner's ups");
        }
    }
}

int ExplosiveAttackRingDamage(int damage, int radius, int ring) {
    if (ring < 1) ring = 1;
    if (ring > radius) ring = radius;
    const int amount = (damage * (radius + 1 - ring) + radius) / (radius + 1);
    return amount < 1 ? 1 : amount;
}

void* ExplosiveAttackOwner(void* ability) {
    if (g_explosive_attack_count == 0 || !ability) {
        return nullptr;
    }
    void* source = AbilityCaster(ability);
    if (!source || !IsReadableAddress(static_cast<const char*>(source) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(source) + 0x4C2) != 0 ||
        ExplosiveAttackRadius(source, 0) <= 0 || !DukeAbilityIsBasicAttack(source, ability)) {
        return nullptr;
    }
    return source;
}

void ExplosiveAttackBlast(const ExplosiveAttackPending& boom) {
    TinkererExplosionFn explode = TinkererExplosion();
    GameReallocFn alloc = GameRealloc();
    if (!explode || !alloc || !boom.source || !FollowUpCharacterAlive(boom.source) ||
        boom.battle != ReadBattleKey(boom.source) || boom.radius <= 0) {
        LogOnce(&g_logged_explosive_attack_fail, kOwner,
                "explosive_attack: no blast (game explosion / realloc missing, or the owner is gone)");
        return;
    }
    alignas(16) GameString particle;
    if (!InitGameString(&particle, "Explosion") || particle.capacity > 0x0F) {
        return;
    }
    alignas(16) GameCharacterVector skip = {};
    skip.data = static_cast<void**>(alloc(nullptr, 2 * sizeof(void*)));
    if (!skip.data) {
        return;
    }
    skip.capacity = 2;
    skip.data[skip.count++] = boom.source;
    if (boom.target && boom.target != boom.source && ReadBattleKey(boom.target) == boom.battle) {
        skip.data[skip.count++] = boom.target;
    }
    g_explosive_blasts[g_explosive_blast_next] = boom;
    g_explosive_blast_next = (g_explosive_blast_next + 1) % kMaxExplosiveBlasts;
    const std::uint64_t center = static_cast<std::uint32_t>(boom.center.x) |
                                 (static_cast<std::uint64_t>(static_cast<std::uint32_t>(boom.center.y))
                                  << 32);
    explode(boom.source, nullptr, nullptr, center,
            ExplosiveAttackRingDamage(boom.damage, boom.radius, boom.radius), nullptr, &skip,
            kExplosionElementBits, &particle, 1, boom.radius, kExplosionNewId);
    LogOnce(&g_logged_explosive_attack, kOwner, "explosive_attack: a basic attack exploded where it landed");
    ExplosiveAttackStrip(boom.source);
}

void RunExplosiveAttack(std::uintptr_t payload) {
    const int slot = static_cast<int>(payload) - 1;
    if (slot < 0 || slot >= kMaxExplosiveAttackPending) {
        return;
    }
    const ExplosiveAttackPending boom = g_explosive_attack_pending[slot];
    g_explosive_attack_pending[slot] = {};
    ExplosiveAttackBlast(boom);
}

void ExplosiveAttackQueue(const ExplosiveAttackPending& boom) {
    for (int i = 0; i < kMaxExplosiveAttackPending; ++i) {
        ExplosiveAttackPending& slot = g_explosive_attack_pending[i];
        if (slot.source && slot.battle == boom.battle) {
            continue;
        }
        slot = boom;
        if (!QueueGameCallback(boom.source, &RunExplosiveAttack, static_cast<std::uintptr_t>(i + 1))) {
            slot = {};
        }
        return;
    }
    LogOnce(&g_logged_explosive_attack_full, kOwner, "explosive_attack: too many blasts waiting, one dropped");
}

void ExplosiveAttackOnTrigger(void* ability, void* caster) {
    if (g_explosive_attack_count == 0) {
        return;
    }
    if (ability && ability == g_explosive_done_ability) {
        g_explosive_done_ability = nullptr;
    }
    for (ExplosiveAttackPending& blast : g_explosive_blasts) {
        if (caster && blast.source == caster) {
            blast = {};
        }
    }
}

void ExplosiveAttackBeforeApply(void* ability, std::uint64_t tile) {
    if (g_explosive_apply_depth >= kExplosiveApplyDepth) {
        ++g_explosive_apply_overflow;
        return;
    }
    g_explosive_apply_stack[g_explosive_apply_depth++] = g_explosive_apply;
    if (g_explosive_attack_count == 0 || !ability || ability == g_explosive_done_ability) {
        return;
    }
    void* source = ExplosiveAttackOwner(ability);
    BoardPosition center = {};
    if (!source || !ReadBoardPosition(tile, &center)) {
        return;
    }
    g_explosive_apply = {ability, source, ReadBattleKey(source), center, nullptr, 0};
}

void ExplosiveAttackAfterApply(void* ability) {
    if (g_explosive_apply_overflow > 0) {
        --g_explosive_apply_overflow;
        return;
    }
    if (g_explosive_apply_depth <= 0) {
        return;
    }
    const ExplosiveAttackApply landed = g_explosive_apply;
    g_explosive_apply = g_explosive_apply_stack[--g_explosive_apply_depth];
    if (!ability || landed.ability != ability || ability == g_explosive_done_ability) {
        return;
    }
    g_explosive_done_ability = ability;
    int damage = landed.damage;
    if (damage <= 0) {
        const char* own = static_cast<const char*>(ability) + kAbilityDamageInstanceOffset;
        if (IsReadableAddress(own, kDamageInstanceBytes)) {
            damage = *reinterpret_cast<const int*>(own + kDamageInstanceAmountOffset);
        }
        LogOnce(&g_logged_explosive_attack_empty, kOwner, "explosive_attack: a basic attack landed on an empty tile");
    }
    if (damage < 1) {
        damage = 1;
    }
    const int radius = ExplosiveAttackRadius(landed.source, damage);
    if (radius <= 0) {
        return;
    }
    ExplosiveAttackBlast({landed.source, landed.target, landed.battle, landed.center, damage, radius});
}

struct ExplosiveAttackHitEdit {
    int amount;
    bool explosion;
};

int ExplosiveAttackRingHit(void* victim, const unsigned char* hit, void* source) {
    const std::uint64_t elements =
        *reinterpret_cast<const std::uint64_t*>(hit + kDamageInstanceElementsOffset);
    if (!(elements & kExplosionElementBit)) {
        return 0;
    }
    const BoardPosition origin = {
        *reinterpret_cast<const int*>(hit + kDamageInstanceOriginOffset),
        *reinterpret_cast<const int*>(hit + kDamageInstanceOriginOffset + 4)};
    void* battle = ReadBattleKey(source);
    for (const ExplosiveAttackPending& blast : g_explosive_blasts) {
        if (!blast.source || blast.source != source || blast.battle != battle ||
            blast.center.x != origin.x || blast.center.y != origin.y) {
            continue;
        }
        BoardPosition at = {};
        if (!ReadCharacterTile(victim, &at)) {
            return 0;
        }
        const int dx = at.x > origin.x ? at.x - origin.x : origin.x - at.x;
        const int dy = at.y > origin.y ? at.y - origin.y : origin.y - at.y;
        LogOnce(&g_logged_explosive_attack_ring, kOwner, "explosive_attack: a blast hit took its ring's damage");
        return ExplosiveAttackRingDamage(blast.damage, blast.radius, dx + dy);
    }
    return 0;
}

bool ExplosiveAttackWatch(void* victim, const void* damage_instance, ExplosiveAttackPending* out,
                          ExplosiveAttackHitEdit* edit) {
    if (g_explosive_attack_count == 0 || !victim || !damage_instance || !out || !edit ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return false;
    }
    const auto* hit = static_cast<const unsigned char*>(damage_instance);
    const int amount = *reinterpret_cast<const int*>(hit + kDamageInstanceAmountOffset);
    const int kind = *reinterpret_cast<const int*>(hit + kDamageInstanceTypeOffset);
    void* ability = *reinterpret_cast<void* const*>(hit + kDamageInstanceAbilityOffset);
    if (amount <= 0 || kind == 3 || kind == 5) {
        return false;
    }
    void* source = DamageInstanceAttacker(damage_instance);
    if (!source || source == victim) {
        return false;
    }
    if (!ability) {
        const int ring = ExplosiveAttackRingHit(victim, hit, source);
        if (ring > 0 && ring != amount) {
            edit->amount = ring;
        }
        return false;
    }
    if (AbilityCaster(ability) != source) {
        return false;
    }
    if (g_explosive_apply.ability == ability && g_explosive_apply.source == source) {
        if (!g_explosive_apply.target) {
            g_explosive_apply.target = victim;
            g_explosive_apply.damage = amount;
        }
        edit->explosion = true;
        return false;
    }
    if (ability == g_explosive_done_ability || !DukeAbilityIsBasicAttack(source, ability)) {
        return false;
    }
    const int radius = ExplosiveAttackRadius(source, amount);
    BoardPosition center = {};
    if (radius <= 0 || !ReadCharacterTile(victim, &center)) {
        return false;
    }
    g_explosive_done_ability = ability;
    edit->explosion = true;
    *out = {source, victim, ReadBattleKey(victim), center, amount, radius};
    return true;
}

void ExplosiveAttackApplyEdit(unsigned char* hit, const ExplosiveAttackHitEdit& edit) {
    if (edit.amount > 0) {
        *reinterpret_cast<int*>(hit + kDamageInstanceAmountOffset) = edit.amount;
    }
    if (edit.explosion) {
        *reinterpret_cast<std::uint64_t*>(hit + kDamageInstanceElementsOffset) |= kExplosionElementBit;
    }
}

struct ExplosivePreviewVtable {
    void** vtable;
    AbilityPathFn path;
    AbilityTilesFn tiles;
};
constexpr int kMaxExplosivePreviewVtables = 8;
ExplosivePreviewVtable g_explosive_preview_vtables[kMaxExplosivePreviewVtables] = {};

struct ExplosivePreviewPass {
    void* ability;
    void* source;
    int radius;
};
thread_local ExplosivePreviewPass g_explosive_preview = {};

const ExplosivePreviewVtable* FindExplosivePreviewVtable(void** vtable) {
    for (const ExplosivePreviewVtable& v : g_explosive_preview_vtables) {
        if (v.vtable && v.vtable == vtable) {
            return &v;
        }
    }
    return nullptr;
}

std::uint64_t __fastcall ExplosivePreviewPath(void* ability, void* out, std::uint64_t path_values, std::uint64_t from,
                                              std::uint64_t to) {
    const ExplosivePreviewVtable* v = FindExplosivePreviewVtable(*static_cast<void***>(ability));
    if (!v || !v->path) {
        return 0;
    }
    const std::uint64_t result = v->path(ability, out, path_values, from, to);
    if (g_explosive_preview.ability && g_explosive_preview.ability == ability && out &&
        IsWritableAddress(out, sizeof(DragPreviewTileList))) {
        static_cast<DragPreviewTileList*>(out)->count = 0;
    }
    return result;
}

std::uint64_t __fastcall ExplosivePreviewTiles(void* ability, void* out, std::uint64_t from, std::uint64_t to) {
    const ExplosivePreviewVtable* v = FindExplosivePreviewVtable(*static_cast<void***>(ability));
    if (!v || !v->tiles) {
        return 0;
    }
    const std::uint64_t result = v->tiles(ability, out, from, to);
    const ExplosivePreviewPass& pass = g_explosive_preview;
    if (!pass.ability || pass.ability != ability || !out || !IsWritableAddress(out, sizeof(DragPreviewTileList))) {
        return result;
    }
    DragPreviewTileList* list = static_cast<DragPreviewTileList*>(out);
    BoardPosition center = {};
    bool have = false;
    if (list->data && list->count >= 1 && list->count <= 200 &&
        IsReadableAddress(list->data, sizeof(std::uint64_t) * list->count)) {
        for (std::uint32_t i = 0; i < list->count && !have; ++i) {
            if (list->data[i] == from || list->data[i] == to) {
                have = ReadBoardPosition(list->data[i], &center);
            }
        }
        if (!have) {
            have = ReadBoardPosition(list->data[0], &center);
        }
    }
    int width = 0;
    int height = 0;
    BoardPosition own = {-1, -1};
    ReadCharacterTile(pass.source, &own);
    static thread_local std::uint64_t blast[64];
    std::uint32_t n = 0;
    if (have && g_custom_vector_assign && ReadTacticsGridSize(pass.source, &width, &height)) {
        for (int dy = -pass.radius; dy <= pass.radius; ++dy) {
            for (int dx = -pass.radius; dx <= pass.radius; ++dx) {
                const int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
                const BoardPosition p = {center.x + dx, center.y + dy};
                if (d < 1 || d > pass.radius || p.x < 0 || p.y < 0 || p.x >= width || p.y >= height ||
                    (p.x == own.x && p.y == own.y) || n >= 64) {
                    continue;
                }
                blast[n++] = PackBoardPosition(p);
            }
        }
    }
    if (n == 0) {
        list->count = 0;
        return result;
    }
    std::uint32_t vector[4] = {n, n, 0, 0};
    *reinterpret_cast<std::uint64_t**>(vector + 2) = blast;
    g_custom_vector_assign(out, vector);
    LogOnce(&g_logged_explosive_attack_preview, kOwner, "explosive_attack: the aim preview shows the blast");
    return result;
}

bool PatchExplosivePreviewVtable(void* ability) {
    if (!ability || !IsReadableAddress(ability, sizeof(void*))) {
        return false;
    }
    void** vtable = *static_cast<void***>(ability);
    if (FindExplosivePreviewVtable(vtable)) {
        return true;
    }
    if (!IsReadableAddress(vtable, sizeof(void*) * (kAbilityAoeTilesSlot + 1)) ||
        !IsExecutableAddress(vtable[kAbilityPathSlot], 16) || !IsExecutableAddress(vtable[kAbilityAoeTilesSlot], 16)) {
        return false;
    }
    ExplosivePreviewVtable* slot = nullptr;
    for (ExplosivePreviewVtable& v : g_explosive_preview_vtables) {
        if (!v.vtable) {
            slot = &v;
            break;
        }
    }
    if (!slot) {
        return false;
    }
    void** first = &vtable[kAbilityPathSlot];
    const SIZE_T bytes = sizeof(void*) * (kAbilityAoeTilesSlot - kAbilityPathSlot + 1);
    DWORD old_protect = 0;
    if (!VirtualProtect(first, bytes, PAGE_READWRITE, &old_protect)) {
        return false;
    }
    slot->path = reinterpret_cast<AbilityPathFn>(vtable[kAbilityPathSlot]);
    slot->tiles = reinterpret_cast<AbilityTilesFn>(vtable[kAbilityAoeTilesSlot]);
    slot->vtable = vtable;
    vtable[kAbilityPathSlot] = reinterpret_cast<void*>(&ExplosivePreviewPath);
    vtable[kAbilityAoeTilesSlot] = reinterpret_cast<void*>(&ExplosivePreviewTiles);
    DWORD unused = 0;
    VirtualProtect(first, bytes, old_protect, &unused);
    return true;
}

void ExplosiveAttackPreviewPass(void* brain, void* ability, std::uint64_t target, std::uint64_t other, int mode,
                                DragPreviewDrawFn original) {
    if (!original || !ability || g_explosive_preview.ability || g_explosive_attack_count == 0) {
        return;
    }
    void* source = ExplosiveAttackOwner(ability);
    if (!source) {
        return;
    }
    int damage = 0;
    const char* own = static_cast<const char*>(ability) + kAbilityDamageInstanceOffset;
    if (IsReadableAddress(own, kDamageInstanceBytes)) {
        damage = *reinterpret_cast<const int*>(own + kDamageInstanceAmountOffset);
    }
    const int radius = ExplosiveAttackRadius(source, damage < 1 ? 1 : damage);
    if (radius <= 0 || !PatchExplosivePreviewVtable(ability)) {
        return;
    }
    g_explosive_preview = {ability, source, radius};
    original(brain, ability, target, other, mode);
    g_explosive_preview = {};
}
