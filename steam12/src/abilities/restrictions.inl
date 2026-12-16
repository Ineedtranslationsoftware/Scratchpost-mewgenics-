constexpr const char* kCustomRestrictionName = "must_not_be_close_to";
constexpr const char* kEnemyDistanceRestrictionName = "must_not_be_close_to_enemies";
constexpr const char* kFrontConeRestrictionName =
    "must_not_be_in_enemy_front_cone";
constexpr const char* kFrontConeSourceRestrictionName =
    "must_not_start_in_enemy_front_cone";

constexpr const char* kGrappledTargetFieldName = "must_have_grappled";

struct CustomRestrictionEntry {
    const void* ability;
    int distance;
    bool enemies_only;
    int front_cone_distance;
    int front_cone_source_distance;
    bool requires_grappled;
};

constexpr int kMaxGrappledTargetCacheEntries = 128;
struct GrappledTargetCacheEntry {
    const void* ability;
    std::uint64_t target;
    bool allowed;
};
GrappledTargetCacheEntry
    g_grappled_target_cache[kMaxGrappledTargetCacheEntries] = {};
int g_grappled_target_cache_count = 0;
bool g_grappled_target_cache_active = false;
CustomRestrictionEntry g_custom_restrictions[128] = {};
volatile LONG g_custom_restriction_count = 0;

void RegisterCustomRestriction(const void* ability, int distance, bool enemies_only,
                               int front_cone_distance,
                               int front_cone_source_distance,
                               bool requires_grappled) {
    if (!ability ||
        (distance <= 0 || distance > kMaxCustomRestrictionDistance) &&
            (front_cone_distance <= 0 ||
             front_cone_distance > kMaxCustomRestrictionDistance) &&
            (front_cone_source_distance <= 0 ||
             front_cone_source_distance > kMaxCustomRestrictionDistance) &&
            !requires_grappled) {
        return;
    }
    LONG count = InterlockedCompareExchange(&g_custom_restriction_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_custom_restrictions[i].ability == AbilityDefinitionKey(ability)) {
            if (distance > 0 && distance <= kMaxCustomRestrictionDistance) {
                g_custom_restrictions[i].distance = distance;
                g_custom_restrictions[i].enemies_only = enemies_only;
            }
            if (front_cone_distance > 0 &&
                front_cone_distance <= kMaxCustomRestrictionDistance) {
                g_custom_restrictions[i].front_cone_distance =
                    front_cone_distance;
            }
            if (front_cone_source_distance > 0 &&
                front_cone_source_distance <= kMaxCustomRestrictionDistance) {
                g_custom_restrictions[i].front_cone_source_distance =
                    front_cone_source_distance;
            }
            if (requires_grappled) {
                g_custom_restrictions[i].requires_grappled = true;
            }
            return;
        }
    }
    if (count < static_cast<LONG>(sizeof(g_custom_restrictions) /
                                  sizeof(g_custom_restrictions[0]))) {
        g_custom_restrictions[count].ability = AbilityDefinitionKey(ability);
        g_custom_restrictions[count].distance = distance;
        g_custom_restrictions[count].enemies_only = enemies_only;
        g_custom_restrictions[count].front_cone_distance = front_cone_distance;
        g_custom_restrictions[count].front_cone_source_distance =
            front_cone_source_distance;
        g_custom_restrictions[count].requires_grappled = requires_grappled;
        InterlockedExchange(&g_custom_restriction_count, count + 1);
    }
}

int LookupCustomRestrictionDistance(const void* ability) {
    if (!ability) {
        return 0;
    }
    const LONG count = InterlockedCompareExchange(&g_custom_restriction_count,
                                                  0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_custom_restrictions[i].ability == AbilityDefinitionKey(ability)) {
            return g_custom_restrictions[i].distance;
        }
    }
    return 0;
}

bool CustomRestrictionEnemiesOnly(const void* ability) {
    if (!ability) return false;
    const LONG count = InterlockedCompareExchange(&g_custom_restriction_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_custom_restrictions[i].ability == AbilityDefinitionKey(ability)) {
            return g_custom_restrictions[i].enemies_only;
        }
    }
    return false;
}

int LookupFrontConeRestrictionDistance(const void* ability,
                                       bool source_position) {
    if (!ability) {
        return 0;
    }
    const LONG count = InterlockedCompareExchange(&g_custom_restriction_count,
                                                  0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_custom_restrictions[i].ability == AbilityDefinitionKey(ability)) {
            return source_position
                       ? g_custom_restrictions[i].front_cone_source_distance
                       : g_custom_restrictions[i].front_cone_distance;
        }
    }
    return 0;
}

bool AbilityRequiresGrappled(const void* ability) {
    if (!ability) {
        return false;
    }
    const LONG count = InterlockedCompareExchange(&g_custom_restriction_count,
                                                  0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_custom_restrictions[i].ability == AbilityDefinitionKey(ability)) {
            return g_custom_restrictions[i].requires_grappled;
        }
    }
    return false;
}

void ClearGrappledTargetCache() {
    g_grappled_target_cache_count = 0;
}

bool LookupGrappledTargetCache(const void* ability, std::uint64_t target,
                               bool* allowed) {
    if (!ability || !allowed) {
        return false;
    }
    for (int i = 0; i < g_grappled_target_cache_count; ++i) {
        const GrappledTargetCacheEntry& entry = g_grappled_target_cache[i];
        if (entry.ability == ability && entry.target == target) {
            *allowed = entry.allowed;
            return true;
        }
    }
    return false;
}

void StoreGrappledTargetCache(const void* ability, std::uint64_t target,
                              bool allowed) {
    if (!ability || g_grappled_target_cache_count >=
                        kMaxGrappledTargetCacheEntries) {
        return;
    }
    g_grappled_target_cache[g_grappled_target_cache_count++] = {
        ability, target, allowed};
}

bool GrappledTargetAllowed(void* ability, std::uint64_t target) {
    if (!AbilityRequiresGrappled(ability)) {
        return true;
    }
    if (!g_native_status_component_query || !g_native_game_free) {
        return true;
    }
    if (g_grappled_target_cache_active) {
        bool cached_allowed = false;
        if (LookupGrappledTargetCache(ability, target, &cached_allowed)) {
            return cached_allowed;
        }
    }
    void* caster = nullptr;
    if (IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                          sizeof(void*))) {
        caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    }
    BoardPosition target_position;
    if (!caster || !ReadBoardPosition(target, &target_position)) {
        if (g_grappled_target_cache_active) {
            StoreGrappledTargetCache(ability, target, false);
        }
        return false;
    }
    void* target_character = FindCharacterAtPosition(caster, target_position);
    const bool allowed =
        target_character &&
        NativeCharacterHasStatus(target_character, kGrappledStatusComponentId);
    if (g_grappled_target_cache_active) {
        StoreGrappledTargetCache(ability, target, allowed);
    }
    return allowed;
}

volatile LONG g_logged_inanimate_target_blocked = 0;

bool InanimateTargetAllowed(void* ability, std::uint64_t target) {
    if (!AbilityKeywords(ability)->cant_target_inanimate ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                           sizeof(void*))) {
        return true;
    }
    void* caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    BoardPosition target_position;
    if (!caster || !ReadBoardPosition(target, &target_position)) {
        return true;
    }
    const void* occupant = FindCharacterAtPosition(caster, target_position);
    if (!occupant ||
        !IsReadableAddress(static_cast<const char*>(occupant) +
                               kCharacterBounceExcludedOffset,
                           sizeof(unsigned char)) ||
        *reinterpret_cast<const unsigned char*>(
            static_cast<const char*>(occupant) +
            kCharacterBounceExcludedOffset) == 0) {
        return true;
    }
    LogOnce(&g_logged_inanimate_target_blocked, kOwner,
            "cant_target_inanimate: a tile with an inanimate unit was not targetable");
    return false;
}

bool FilterGrappledTargetList(void* ability) {
    if (!AbilityRequiresGrappled(ability) || !g_native_status_component_query ||
        !g_native_game_free ||
        !IsReadableAddress(static_cast<const char*>(ability) +
                               kAbilityTargetListOffset,
                           sizeof(std::uint32_t) * 4)) {
        return false;
    }
    auto* vector = reinterpret_cast<std::uint32_t*>(
        static_cast<char*>(ability) + kAbilityTargetListOffset);
    const std::uint32_t count = vector[1];
    auto** targets = reinterpret_cast<std::uint64_t**>(vector + 2);
    if (count > 4096 || (count != 0 && (!*targets || !IsReadableAddress(
                                             *targets,
                                             count * sizeof(std::uint64_t))))) {
        return false;
    }
    std::uint32_t kept = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        if (GrappledTargetAllowed(ability, (*targets)[i])) {
            (*targets)[kept++] = (*targets)[i];
        }
    }
    vector[1] = kept;
    return true;
}

bool ReadNamedRestrictionDistance(const void* gon, const char* name,
                                  int* distance) {
    if (!gon || !name || !distance || !g_gon_get_field || !g_string_assign) {
        return false;
    }
    GameString key;
    InitGameString(&key);
    g_string_assign(&key, name, StringLength(name));
    void* value = g_gon_get_field(const_cast<void*>(gon), &key);
    if (g_game_string_destroy) {
        g_game_string_destroy(&key);
    }
    if (!value) {
        return false;
    }
    GameString number;
    if (!ReadGonValueString(value, &number)) {
        return false;
    }
    const bool valid = GameStringToInt(&number, distance);
    if (g_game_string_destroy) {
        g_game_string_destroy(&number);
    }
    return valid;
}

bool ReadNamedInteger(const void* gon, const char* name, int minimum,
                      int maximum, int* output) {
    if (!gon || !name || !output || !g_gon_get_field || !g_string_assign) {
        return false;
    }
    GameString key;
    InitGameString(&key);
    g_string_assign(&key, name, StringLength(name));
    void* value = g_gon_get_field(const_cast<void*>(gon), &key);
    if (g_game_string_destroy) {
        g_game_string_destroy(&key);
    }
    if (!value) {
        return false;
    }
    GameString number;
    if (!ReadGonValueString(value, &number)) {
        return false;
    }
    int parsed = 0;
    const bool valid = GameStringToInt(&number, &parsed) &&
                       parsed >= minimum && parsed <= maximum;
    if (g_game_string_destroy) {
        g_game_string_destroy(&number);
    }
    if (valid) {
        *output = parsed;
    }
    return valid;
}

#include "../reat/target_registration.inl"

void RegisterAbilityRestrictions(const void* ability) {
    if (!ability || !g_gon_get_field ||
        !g_string_assign ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon) {
        return;
    }

    REAT::Targeting::Register(ability, gon);
}

int CustomRestrictionDistance(const void* ability) {
    return LookupCustomRestrictionDistance(ability);
}
