constexpr SIZE_T kRicochetVtableSlots = 64;
constexpr int kIdBufSize = 96;
StringAssignFn g_string_assign = nullptr;
ProjectileBounceFn g_projectile_bounce = nullptr;
CustomVectorAssignFn g_custom_vector_assign = nullptr;
TacticsObjectMoveFn g_original_tactics_move = nullptr;
StringsLookupFn g_original_strings_lookup = nullptr;

void* volatile g_current_turn_character = nullptr;
volatile unsigned g_turn_number = 0;

CharacterReceiveDamageFn g_original_receive_damage = nullptr;
AbilityEffectDispatchFn g_original_effect_dispatch = nullptr;
GonGetFieldFn g_gon_get_field = nullptr;
GonValueToStringFn g_gon_value_to_string = nullptr;
GonBeginFn g_gon_begin = nullptr;
GonEndFn g_gon_end = nullptr;
GameStringDestroyFn g_game_string_destroy = nullptr;
NativeStatusComponentQueryFn g_native_status_component_query = nullptr;
NativeGameFreeFn g_native_game_free = nullptr;
HMODULE g_module = nullptr;
MewjectorApi::InstallHookFn g_install_hook = nullptr;
std::uintptr_t g_game_base = 0;
AbilityTargetValidFn g_original_ability_target_valid = nullptr;
CharacterFindAbilityFn g_character_find_ability = nullptr;
CharacterRefreshAbilitiesFn g_character_refresh_abilities = nullptr;
CharacterIsEnemyFn g_vanilla_character_is_enemy = nullptr;
CharacterIsEnemyFn g_original_character_is_enemy = nullptr;
TurnManagerGetterFn g_turn_manager_getter = nullptr;
constexpr int kMaxCustomRestrictionDistance = 64;
volatile LONG g_superstate_rng = 0;

int NextSuperstateRoll(int exclusive_max) {
    if (exclusive_max <= 0) {
        return 0;
    }

    LONG state = InterlockedCompareExchange(
        &g_superstate_rng, static_cast<LONG>(GetTickCount() | 1u), 0);
    for (;;) {
        unsigned long next = static_cast<unsigned long>(state);
        next ^= next << 13;
        next ^= next >> 17;
        next ^= next << 5;
        const LONG next_state = static_cast<LONG>(next);
        if (InterlockedCompareExchange(&g_superstate_rng, next_state, state) ==
            state) {
            return static_cast<int>(next % static_cast<unsigned long>(exclusive_max));
        }
        state = InterlockedCompareExchange(&g_superstate_rng, 0, 0);
    }
}
