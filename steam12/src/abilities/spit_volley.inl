constexpr const char* kSpitVolleyOwner = "ClassGimmicks.SpitVolley";
constexpr int kSpitVolleyMaxMultiplier = 8;
BouncyPredicateFn g_original_bouncy_predicate = nullptr;
BouncyOnHitFn g_original_bouncy_on_hit = nullptr;
ProjectileBounceFn g_original_projectile_bounce = nullptr;
volatile LONG g_logged_spit_volley_bounce_hook = 0;
volatile LONG g_logged_spit_volley_fanout = 0;
volatile LONG g_logged_spit_volley_on_hit = 0;
volatile LONG g_logged_spit_volley_collect_failure = 0;
volatile LONG g_logged_spit_volley_no_candidates = 0;
volatile LONG g_spit_collection_stage = 0;
volatile LONG g_spit_collection_width = 0;
volatile LONG g_spit_collection_height = 0;
volatile LONG g_spit_collection_occupied = 0;
volatile LONG g_spit_collection_accepted = 0;
thread_local bool g_spit_bounce_capture_active = false;
thread_local void* g_spit_bounce_capture_projectile = nullptr;
thread_local bool g_spit_bounce_capture_seen = false;
thread_local std::uint64_t g_spit_bounce_capture_target = 0;

bool AbilityIsSpitVolley(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                           sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    (void)gon;
    return AbilityKeywords(ability)->spit;
}

bool SpitVolleyAllyBounceCandidate(const void* closure,
                                   const std::uint64_t* candidate,
                                   void* forced_caster = nullptr,
                                   bool check_visited = true) {
    if (!closure || !candidate ||
        !IsReadableAddress(closure, sizeof(std::uint64_t) * 6) ||
        !IsReadableAddress(candidate, sizeof(std::uint64_t))) {
        return false;
    }

    const auto* captures = static_cast<const std::uint64_t*>(closure);
    void* projectile = reinterpret_cast<void*>(captures[1]);
    if (!projectile ||
        !IsReadableAddress(static_cast<const char*>(projectile) +
                               kProjectileAbilityOffset,
                           sizeof(void*))) {
        return false;
    }
    void* ability = *reinterpret_cast<void* const*>(
        static_cast<const char*>(projectile) + kProjectileAbilityOffset);
    if (!AbilityIsSpitVolley(ability)) {
        return false;
    }
    const bool hits_allies = AbilityKeywords(ability)->spit_hits_allies;
    if (!hits_allies && !forced_caster) {
        return false;
    }

    void* grid = reinterpret_cast<void*>(captures[0]);
    if (!grid || !IsReadableAddress(static_cast<const char*>(grid) +
                                        kGridHeightOffset,
                                    sizeof(int))) {
        return false;
    }
    BoardPosition position;
    if (!ReadBoardPosition(*candidate, &position) || position.x < 0 ||
        position.y < 0 ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridWidthOffset,
                           sizeof(int))) {
        return false;
    }
    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    if (width <= 0 || height <= 0 || position.x >= width ||
        position.y >= height) {
        return false;
    }

    if (!IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset,
                            sizeof(void*))) {
        return false;
    }
    const void* cells = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells) return false;
    const std::size_t cell_index =
        static_cast<std::size_t>(position.y) * static_cast<std::size_t>(width) +
        static_cast<std::size_t>(position.x);
    const char* cell = static_cast<const char*>(cells) +
                       cell_index * kGridCellStride;
    if (!IsReadableAddress(cell, kGridCellObjectCountOffset + sizeof(std::uint32_t)) ||
        !IsReadableAddress(cell + kGridCellObjectsOffset, sizeof(void*))) {
        return false;
    }
    const std::uint32_t object_count = *reinterpret_cast<const std::uint32_t*>(
        cell + kGridCellObjectCountOffset);
    if (object_count == 0) return false;
    InterlockedIncrement(&g_spit_collection_occupied);
    const void* const* objects = *reinterpret_cast<const void* const* const*>(
        cell + kGridCellObjectsOffset);
    if (!objects || object_count > 16 ||
        !IsReadableAddress(objects, object_count * sizeof(void*))) {
        return false;
    }
    void* object = const_cast<void*>(objects[0]);
    if (!object || !IsReadableAddress(static_cast<const char*>(object) +
                                          kTacticsObjectCharacterOffset,
                                      sizeof(void*)) ||
        !IsReadableAddress(static_cast<const char*>(object) +
                               kTacticsObjectTypeOffset,
                           sizeof(unsigned char))) {
        return false;
    }
    const unsigned char object_type = *reinterpret_cast<const unsigned char*>(
        static_cast<const char*>(object) + kTacticsObjectTypeOffset);
    if (object_type != 3) return false;

    void* target = *reinterpret_cast<void* const*>(
        static_cast<const char*>(object) + kTacticsObjectCharacterOffset);
    void* caster = forced_caster;
    if (!caster && captures[2] &&
        IsReadableAddress(reinterpret_cast<const char*>(captures[2]) + 0x38,
                          sizeof(void*))) {
        caster = *reinterpret_cast<void* const*>(
            reinterpret_cast<const char*>(captures[2]) + 0x38);
    }
    if (!target || target == caster || target == reinterpret_cast<void*>(captures[3]) ||
        !IsReadableAddress(static_cast<const char*>(target) +
                                kCharacterBounceExcludedOffset,
                           sizeof(unsigned char)) ||
        *reinterpret_cast<const unsigned char*>(
            static_cast<const char*>(target) + kCharacterBounceExcludedOffset) != 0) {
        return false;
    }
    if (!hits_allies &&
        (!caster || !g_vanilla_character_is_enemy ||
         !g_vanilla_character_is_enemy(caster, target, 0))) {
        return false;
    }

    BoardPosition origin;
    if (!ReadBoardPosition(captures[4], &origin)) return false;
    const int dx = position.x - origin.x;
    const int dy = position.y - origin.y;
    const int distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    if (distance > static_cast<int>(captures[5])) return false;

    if (check_visited &&
        IsReadableAddress(static_cast<const char*>(target) +
                              kCharacterLiveTacticsObjectOffset,
                          sizeof(void*))) {
        void* tactics = *reinterpret_cast<void* const*>(
            static_cast<const char*>(target) + kCharacterLiveTacticsObjectOffset);
        if (tactics &&
            IsReadableAddress(static_cast<const char*>(tactics) +
                                  kTacticsBounceVectorCountOffset,
                              sizeof(std::uint32_t)) &&
            IsReadableAddress(static_cast<const char*>(tactics) +
                                  kTacticsBounceVectorDataOffset,
                              sizeof(void*))) {
            const auto* entries = *reinterpret_cast<const std::uint64_t* const*>(
                static_cast<const char*>(tactics) + kTacticsBounceVectorDataOffset);
            const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(
                static_cast<const char*>(tactics) +
                kTacticsBounceVectorCountOffset);
            if (entries && count <= 256 &&
                IsReadableAddress(entries, static_cast<SIZE_T>(count) *
                                           sizeof(std::uint64_t)) &&
                IsReadableAddress(static_cast<const char*>(projectile) +
                                      kProjectileBounceIdentityOffset,
                                  sizeof(std::uint64_t))) {
                const std::uint64_t identity = *reinterpret_cast<const std::uint64_t*>(
                    static_cast<const char*>(projectile) +
                    kProjectileBounceIdentityOffset);
                for (std::uint32_t i = 0; i < count; ++i) {
                    if (entries[i] == identity) return false;
                }
            }
        }
    }
    return true;
}

bool CollectSpitVolleyBounceTargets(void* projectile, void* caster,
                                    std::uint64_t excluded_target,
                                    std::uint64_t* output,
                                    std::uint32_t* output_count,
                                    std::uint32_t output_capacity) {
    InterlockedExchange(&g_spit_collection_stage, 1);
    InterlockedExchange(&g_spit_collection_width, 0);
    InterlockedExchange(&g_spit_collection_height, 0);
    InterlockedExchange(&g_spit_collection_occupied, 0);
    InterlockedExchange(&g_spit_collection_accepted, 0);
    if (!projectile || !caster || !output || !output_count ||
        output_capacity == 0 ||
        !IsReadableAddress(static_cast<const char*>(projectile) +
                               kProjectileSearchOriginOffset,
                            sizeof(std::uint64_t))) {
        return false;
    }
    if (!IsReadableAddress(static_cast<const char*>(projectile) +
                               kProjectileAbilityOffset,
                           sizeof(void*))) {
        return false;
    }
    void* ability = *reinterpret_cast<void**>(
        static_cast<char*>(projectile) + kProjectileAbilityOffset);
    if (!AbilityIsSpitVolley(ability)) {
        return false;
    }
    InterlockedExchange(&g_spit_collection_stage, 2);
    void* tactics = FindCharacterTacticsObject(caster);
    if (!tactics ||
        !IsReadableAddress(static_cast<const char*>(tactics) +
                               kTacticsObjectGridOffset,
                           sizeof(void*))) {
        return false;
    }
    void* grid = *reinterpret_cast<void**>(
        static_cast<char*>(tactics) + kTacticsObjectGridOffset);
    if (!grid || !IsReadableAddress(static_cast<const char*>(grid) +
                                        kGridHeightOffset,
                                    sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridWidthOffset,
                           sizeof(int))) {
        return false;
    }
    InterlockedExchange(&g_spit_collection_stage, 3);
    const int width = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(
        static_cast<const char*>(grid) + kGridHeightOffset);
    if (width <= 0 || height <= 0 || width > 64 || height > 64) {
        return false;
    }
    InterlockedExchange(&g_spit_collection_width, width);
    InterlockedExchange(&g_spit_collection_height, height);
    InterlockedExchange(&g_spit_collection_stage, 4);

    const std::uint64_t origin = *reinterpret_cast<const std::uint64_t*>(
        static_cast<const char*>(projectile) + kProjectileSearchOriginOffset);
    std::uint64_t captures[6] = {
        reinterpret_cast<std::uint64_t>(grid),
        reinterpret_cast<std::uint64_t>(projectile),
        0,
        0,
        origin,
        2,
    };
    BoardPosition origin_position;
    if (!ReadBoardPosition(origin, &origin_position)) return false;
    const int min_x = origin_position.x > 2 ? origin_position.x - 2 : 0;
    const int min_y = origin_position.y > 2 ? origin_position.y - 2 : 0;
    const int max_x = origin_position.x + 2 < width ? origin_position.x + 2
                                                      : width - 1;
    const int max_y = origin_position.y + 2 < height ? origin_position.y + 2
                                                       : height - 1;
    std::uint64_t sorted_tiles[64] = {};
    int sorted_distances[64] = {};
    std::uint32_t sorted_count = 0;
    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            const std::uint64_t tile = PackBoardPosition({x, y});
            if (tile == excluded_target) continue;
            if (!SpitVolleyAllyBounceCandidate(captures, &tile, caster, false)) {
                continue;
            }
            InterlockedIncrement(&g_spit_collection_accepted);
            const int dx = x - origin_position.x;
            const int dy = y - origin_position.y;
            const int distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            if (sorted_count >= 64) continue;
            std::uint32_t insert = sorted_count++;
            while (insert > 0 && sorted_distances[insert - 1] > distance) {
                sorted_tiles[insert] = sorted_tiles[insert - 1];
                sorted_distances[insert] = sorted_distances[insert - 1];
                --insert;
            }
            sorted_tiles[insert] = tile;
            sorted_distances[insert] = distance;
        }
    }
    const std::uint32_t count = sorted_count < output_capacity
                                    ? sorted_count
                                    : output_capacity;
    for (std::uint32_t i = 0; i < count; ++i) output[i] = sorted_tiles[i];
    *output_count = count;
    return count != 0;
}

bool ReadSpitVolleyMultiplier(void* projectile, int* multiplier,
                              void** caster_out) {
    if (!projectile || !multiplier ||
        !IsReadableAddress(static_cast<const char*>(projectile) +
                               kProjectileAbilityOffset,
                           sizeof(void*))) {
        return false;
    }
    void* ability = *reinterpret_cast<void**>(
        static_cast<char*>(projectile) + kProjectileAbilityOffset);
    if (!AbilityIsSpitVolley(ability)) {
        return false;
    }
    if (!IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                           sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<void* const*>(
        static_cast<const char*>(ability) + 0x28);
    int value = 1;
    ReadNumberField(ability, REAT::FieldHome(gon, "target", "bounce_multiplier"), "bounce_multiplier", 1,
                     kSpitVolleyMaxMultiplier, &value);
    *multiplier = value;
    if (caster_out) {
        *caster_out = nullptr;
        if (IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                              sizeof(void*))) {
            *caster_out = *reinterpret_cast<void**>(
                static_cast<char*>(ability) + 0x10);
        }
    }
    return true;
}

void* __fastcall Hook_ProjectileBounce(void* projectile,
                                       std::uint64_t target) {
    ProjectileBounceFn original = g_original_projectile_bounce;
    if (!original) return nullptr;
    if (g_spit_bounce_capture_active &&
        projectile == g_spit_bounce_capture_projectile &&
        !g_spit_bounce_capture_seen) {
        g_spit_bounce_capture_seen = true;
        g_spit_bounce_capture_target = target;
    }
    return original(projectile, target);
}

void __fastcall Hook_BouncyOnHit(void* bouncy_projectiles,
                                 void* hit_character,
                                 void* projectile) {
    BouncyOnHitFn original = g_original_bouncy_on_hit;
    if (!original) return;

    int multiplier = 1;
    void* caster = nullptr;
    const bool is_spit = ReadSpitVolleyMultiplier(projectile, &multiplier,
                                                  &caster);
    if (!is_spit) {
        original(bouncy_projectiles, hit_character, projectile);
        return;
    }
    LogOnce(&g_logged_spit_volley_on_hit, kSpitVolleyOwner,
            "observed Spit Volley OnHit callback");

    const bool is_initial =
        IsReadableAddress(static_cast<const char*>(projectile) + 0x20C,
                          sizeof(int)) &&
        *reinterpret_cast<const int*>(static_cast<const char*>(projectile) +
                                      0x20C) == 0;
    if (!is_initial) {
        return;
    }

    g_spit_bounce_capture_active = true;
    g_spit_bounce_capture_projectile = projectile;
    g_spit_bounce_capture_seen = false;
    g_spit_bounce_capture_target = 0;
    original(bouncy_projectiles, hit_character, projectile);
    g_spit_bounce_capture_active = false;

    if (!caster || multiplier <= 0) {
        LogOnce(&g_logged_spit_volley_collect_failure, kSpitVolleyOwner,
                "Spit Volley OnHit could not resolve its caster");
        return;
    }
    const std::uint32_t capacity =
        g_spit_bounce_capture_seen
            ? static_cast<std::uint32_t>(multiplier)
            : static_cast<std::uint32_t>(multiplier + 1);
    std::uint64_t alternate_targets[kSpitVolleyMaxMultiplier + 1] = {};
    std::uint32_t alternate_count = 0;
    if (!CollectSpitVolleyBounceTargets(
            projectile, caster,
            g_spit_bounce_capture_seen ? g_spit_bounce_capture_target :
                                          0xFFFFFFFFFFFFFFFFULL,
            alternate_targets, &alternate_count, capacity)) {
        if (g_log && InterlockedCompareExchange(
                          &g_logged_spit_volley_collect_failure, 1, 0) == 0) {
            char message[256];
            message[0] = 0;
            SIZE_T cursor = AppendText(
                message, 0, sizeof(message),
                "Spit Volley candidate scan failed stage=");
            cursor = AppendHex(message, cursor, sizeof(message),
                               static_cast<std::uint64_t>(
                                   g_spit_collection_stage));
            cursor = AppendText(message, cursor, sizeof(message), " grid=");
            cursor = AppendHex(message, cursor, sizeof(message),
                               static_cast<std::uint64_t>(
                                   g_spit_collection_width));
            cursor = AppendText(message, cursor, sizeof(message), "x");
            cursor = AppendHex(message, cursor, sizeof(message),
                               static_cast<std::uint64_t>(
                                   g_spit_collection_height));
            cursor = AppendText(message, cursor, sizeof(message),
                                " occupied=");
            cursor = AppendHex(message, cursor, sizeof(message),
                               static_cast<std::uint64_t>(
                                   g_spit_collection_occupied));
            cursor = AppendText(message, cursor, sizeof(message),
                                " accepted=");
            AppendHex(message, cursor, sizeof(message),
                      static_cast<std::uint64_t>(g_spit_collection_accepted));
            Log(kSpitVolleyOwner, message);
        }
        return;
    }

    ProjectileBounceFn bounce = g_original_projectile_bounce
                                    ? g_original_projectile_bounce
                                    : g_projectile_bounce;
    if (!bounce) return;
    const std::uint32_t start = g_spit_bounce_capture_seen ? 0 : 1;
    if (alternate_count <= start) {
        LogOnce(&g_logged_spit_volley_no_candidates, kSpitVolleyOwner,
                "Spit Volley OnHit found no additional bounce candidates");
        return;
    }
    std::uint32_t spawned = 0;
    for (std::uint32_t i = start; i < alternate_count &&
                                  spawned < static_cast<std::uint32_t>(multiplier);
         ++i) {
        if (bounce(projectile, alternate_targets[i])) ++spawned;
    }
    if (spawned != 0) {
        LogOnce(&g_logged_spit_volley_fanout, kSpitVolleyOwner,
                "multiplied the initial Spit Volley bounce");
    }
}

bool __fastcall Hook_BouncyPredicate(const void* closure,
                                     const std::uint64_t* candidate) {
    BouncyPredicateFn original = g_original_bouncy_predicate;
    const bool vanilla = original ? original(closure, candidate) : false;
    if (vanilla || !SpitVolleyAllyBounceCandidate(closure, candidate)) {
        return vanilla;
    }
    LogOnce(&g_logged_spit_volley_bounce_hook, kSpitVolleyOwner,
            "enabled ally-inclusive Spit Volley bounce candidates");
    return true;
}
