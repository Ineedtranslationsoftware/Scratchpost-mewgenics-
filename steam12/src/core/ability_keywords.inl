constexpr int kMaxWeepingAngelEffects = 16;

struct WeepingAngelConfigEntry {
    const void* ability;
    int effect_count;
    struct Effect {
        char name[kIdBufSize];
        int amount;
    } effects[kMaxWeepingAngelEffects];
};

const void* AbilityDefinitionKey(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                           sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
}

constexpr int kScourgeMenuAbsent = 0, kScourgeMenuOptIn = 1, kScourgeMenuOptOut = 2;

struct AbilityKeywordInfo {
    const void* gon;
    bool ricochet;
    bool shotgun;
    bool spiral_throw;
    int curve_curl;
    int twin_shot;
    int split_shot;
    int split_shot_range;
    int edge_damage;
    bool third_side_reclaim;
    bool bullet_paths;
    bool life_pattern;
    bool spit;
    bool spit_hits_allies;
    bool stand_command;
    bool stand_shove;
    bool stand_mark;
    bool stand_arrow;
    bool stand_form;
    bool stand_mark_move;
    int stand_needs_mark;
    int must_be_close_to;
    int stand_target_mark;
    bool stand_spawn;
    bool stand_return;
    bool weeping_check;
    bool weeping_angel_los_probe;
    bool debug_probe;
    bool spawn_expr;
    bool bonus_debuff;
    bool edge_bonus;
    bool halve_status;
    bool spend_record;
    bool zero_health;
    bool restore_health;
    bool shield_start;
    bool shield_end;
    bool shield_probe;
    bool shield_restore;
    bool lunaticui;
    bool card_deck;
    int card_cost;
    int blood_value;
    bool blood_spawn;
    bool starvation_mark;
    bool sacrifice_blood;
    int only_sacrificable_beyond;
    int only_units_beyond_range_minus;
    bool roll_to_units;
    bool store_pickup;
    bool snack;
    bool copy_elements;
    int copy_elements_power;
    char target_must_have_status[32];
    bool grab_status;
    bool eat_consumable;
    bool whistle_move;
    bool whistle_spawn;
    bool card_toss;
    bool card_dupe;
    char give_sigil[48];
    int give_sigil_to;
    char module_id[32];
    char module_install[32];
    int module_uses;
    bool module_restore;
    bool module_half;
    bool module_upgrade;
    bool module_restore_current;
    bool module_dump;
    int module_all_damage;
    int module_mirror;
    bool module_lock;
    bool module_lock_upgrade;
    bool module_no_upgrades;
    bool module_compress;
    bool module_spends_install;
    bool straight_shot;
    bool up_always;
    bool up_knockback;
    int up_targets;
    int up_crit;
    std::uint32_t up_elements[2];
    unsigned char up_flags;
    bool multi_pick_store;
    bool multi_pick_fire;
    bool multi_pick_once;
    bool throw_grappled_only;
    char throw_only_tag[48];
    char fling_tag[48];
    bool fling_enemies;
    bool cant_target_inanimate;
    int statue_push_safer;
    bool statue_land_safest;
    char throw_toward_tag[48];
    char throw_into_tag[48];
    int requires_enemy_within;
    bool target_far_from_enemies;
    int launch_blast;
    int target_far_wall;
    bool target_far_wall_random;
    char board_ring_fill[48];
    int board_ring_crush;
    char board_ring_middle[48];
    int round_every;
    char ready_when_absent[48];
    char requires_absent[48];
    bool stomach_quiet;
    char stomach_zone[16];
    int round_first;
    bool round_invert;
    int turn_every;
    int turn_cycle;
    int turn_slot;
    char turn_group[24];
    bool no_repeat;
    char turn_random[24];
    int fuel_cost;
    int fuel_change;
    char board_ring_owner_animation[32];
    char board_ring_avoid[48];
    int cast_count;
    char cast_count_ability[48];
    int kill_heal_per_max_health;
    bool target_far_half;
    int crit_at_temp_injuries;
    int hit_disorder;
    bool conduct;
    bool burst;
    int side_wound;
    int damage_per_injury;
    int cauterize;
    char demon_tag[32];
    int demon_health;
    int demon_per_levels;
    char control_mark[48];
    char screensaver_step[48];
    int prime_facing;
    bool prime_fixed;
    int shells;
    int shell_radius;
    char shell_ability[48];
    char ally_cast[48];
    char ally_cast_tag[48];
    bool wrap_dash;
    bool pocket_load;
    char pocket_give[64];
    int pocket_give_count;
    int pocket_next_aoe;
    bool pocket_self_shot;
    bool pocket_volley;
    bool pocket_give_front;
    bool pocket_give_clear;
    char pocket_compact[64];
    bool pocket_switch;
    char pocket_cook[256];
    int pocket_cook_count;
    bool drive_by;
    int move_uses;
    int crit_pellets;
    int crit_pellets_multiply;
    char stand_move[32];
    bool stand_order;
    bool stand_order_now;
    bool stand_order_on_hit;
    char crit_on_status[64];
    int screen_flash;
    int screen_flash_ms;
    bool scene_warn;
    bool scene_place;
    char scene_place_object[48];
    int scene_strike;
    char scene_shift_now[16];
    int wall_swap;
    char wall_swap_object[48];
    int drop_warn;
    int drop_land;
    int drop_land_from;
    int crack_path;
    bool crack_mirror;
    bool crack_from_target;
    int blitz_path;
    char blitz_image[48];
    char blitz_land[48];
    char blitz_cut[48];
    char blitz_end[48];
    bool blitz_echo;
    char drill_image[48];
    bool forced_only;
    int change_tile_rounds;
    int spawn_cap;
    char spawn_cap_tag[kIdBufSize];
    bool break_blocks;
    bool break_block_ahead;
    bool los_only;
    bool care_zone;
    bool forecast_place;
    bool forecast_tile_only;
    int open_scourge_monitor;
    bool parse_clean;
};

constexpr int kAbilityKeywordSlots = 4096;
AbilityKeywordInfo g_ability_keywords[kAbilityKeywordSlots] = {};
AbilityKeywordInfo g_ability_keywords_scratch = {};
const AbilityKeywordInfo g_ability_keywords_none = {};

constexpr int kFormulaPoolSize = 256;
FormulaSet g_formula_pool[kFormulaPoolSize] = {};
int g_formula_pool_used = 1;
unsigned short g_ability_formula_index[kAbilityKeywordSlots] = {};
FormulaSet g_formula_scratch_set = {};
constexpr ULONGLONG kFormulaOverlayMs = 100;
constexpr int kFormulaOverlays = 64;
struct FormulaOverlay {
    const void* ability;
    const AbilityKeywordInfo* base;
    ULONGLONG made;
    AbilityKeywordInfo info;
};
FormulaOverlay g_formula_overlays[kFormulaOverlays] = {};
unsigned g_formula_overlay_next = 0;
volatile LONG g_logged_formula_pool = 0;

const AbilityKeywordInfo* KeywordsWithFormulas(const void* ability, const AbilityKeywordInfo* base,
                                               const FormulaSet* set) {
    if (!set || set->count == 0) {
        return base;
    }
    const ULONGLONG now = GetTickCount64();
    FormulaOverlay* slot = nullptr;
    for (FormulaOverlay& overlay : g_formula_overlays) {
        if (overlay.ability == ability && overlay.base == base) {
            if (now - overlay.made < kFormulaOverlayMs) {
                return &overlay.info;
            }
            slot = &overlay;
            break;
        }
    }
    if (!slot) {
        slot = &g_formula_overlays[g_formula_overlay_next++ % kFormulaOverlays];
    }
    slot->ability = ability;
    slot->base = base;
    slot->made = now;
    slot->info = *base;
    ApplyFormulas(ability, *set, &slot->info);
    return &slot->info;
}

bool ReadWeepingAngelEffects(const void* gon, WeepingAngelConfigEntry* config);
int ElementIdFromName(const char* name);

#include "../reat/ability.inl"
#include "../reat/target_fields.h"
#include "../reat/ability_blocks.h"
#include "../reat/target_block.h"

const AbilityKeywordInfo* AbilityKeywords(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return &g_ability_keywords_none;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon) {
        return &g_ability_keywords_none;
    }
    const std::uintptr_t key = reinterpret_cast<std::uintptr_t>(gon);
    unsigned slot = static_cast<unsigned>((key >> 4) * 2654435761u) %
                    kAbilityKeywordSlots;
    AbilityKeywordInfo* entry = nullptr;
    for (int probe = 0; probe < 16; ++probe) {
        const unsigned at = (slot + probe) % kAbilityKeywordSlots;
        AbilityKeywordInfo& candidate = g_ability_keywords[at];
        if (candidate.gon == gon) {
            const unsigned short index = g_ability_formula_index[at];
            return KeywordsWithFormulas(ability, &candidate, index ? &g_formula_pool[index] : nullptr);
        }
        if (!candidate.gon) {
            entry = &candidate;
            break;
        }
    }
    AbilityKeywordInfo info = {};
    FormulaSet formulas = {};
    {
        FormulaScope scope(&info, sizeof(info), &formulas);
        REAT::ReadAbilityDefinition(gon, info);
        REAT::Targeting::ReadTargetBlock(gon, info);
        REAT::Blocks::ReadAbilityBlocks(gon, info);
    }
    if (!entry) {
        g_ability_keywords_scratch = info;
        g_formula_scratch_set = formulas;
        return KeywordsWithFormulas(ability, &g_ability_keywords_scratch, &g_formula_scratch_set);
    }
    *entry = info;
    const unsigned at = static_cast<unsigned>(entry - g_ability_keywords);
    g_ability_formula_index[at] = 0;
    if (formulas.count > 0) {
        if (g_formula_pool_used < kFormulaPoolSize) {
            g_formula_pool[g_formula_pool_used] = formulas;
            g_ability_formula_index[at] = static_cast<unsigned short>(g_formula_pool_used++);
        } else {
            LogOnce(&g_logged_formula_pool, "ClassGimmicks.Formulas",
                    "too many abilities with formula fields; later ones use their plain defaults");
        }
    }
    const unsigned short index = g_ability_formula_index[at];
    return KeywordsWithFormulas(ability, entry, index ? &g_formula_pool[index] : nullptr);
}

void* AbilityCaster(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                           sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void* const*>(
        static_cast<const char*>(ability) + 0x10);
}

int ElementIdFromName(const char* name) {
    static const struct { const char* name; int id; } kElements[] = {
        {"electric", 1}, {"fire", 2}, {"water", 3}, {"grass", 4},
        {"ice", 5}, {"earth", 6}, {"wind", 7}, {"holy", 8}, {"rock", 9},
        {"metal", 10}, {"dust", 12}, {"heat", 33}, {"poison", 11}, {"shadow", 13},
        {"blood", 14}, {"mutate", 15}, {"explosion", 16}, {"gravity", 17},
        {"heavy", 19}, {"napalm", 22}, {"bloom", 23}, {"creep", 29},
        {"quake", 30}, {"spikes", 32}, {"very_hot", 35},
    };
    for (const auto& element : kElements) {
        if (TextEquals(name, element.name)) {
            return element.id;
        }
    }
    return -1;
}
