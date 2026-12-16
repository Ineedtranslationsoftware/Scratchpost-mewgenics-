constexpr std::uint32_t kAiDecideRva = 0x137EF0;
constexpr unsigned char kExpectedAiDecidePrologue[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58,
                                                       0x10, 0x48, 0x89, 0x70, 0x18, 0x55};
constexpr std::uint32_t kAbilityIsSpellRva = 0x043DE0;
constexpr unsigned char kExpectedAbilityIsSpellPrologue[] = {0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B,
                                                             0x81, 0x08, 0x07, 0x00, 0x00};
constexpr std::uint32_t kAbilityCounterExemptRva = 0x043E80;
constexpr unsigned char kExpectedAbilityCounterExemptPrologue[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80,
                                                                   0xB9, 0x82, 0x01, 0x00, 0x00, 0x00};
constexpr SIZE_T kCharacterControllerOffset = 0x68;
constexpr SIZE_T kTurnActionAbilityOffset = 0x08;
constexpr SIZE_T kTurnActionFreeFlagOffset = 0x30;
constexpr int kTurnActionCastAbility = 2;
constexpr int kTurnActionNothing = 0;
constexpr int kAbilityPayCostSlot = 3;

using AiDecideFn = void*(__fastcall*)(void* controller, void* turn_action);
using AbilityTestFn = bool(__fastcall*)(const void* ability);
using AbilityPayCostFn = void(__fastcall*)(void* ability);
AiDecideFn g_original_ai_decide = nullptr;
AbilityTestFn g_ability_is_spell = nullptr;
AbilityTestFn g_ability_counter_exempt = nullptr;
int g_stand_counter_tests_state = 0;

struct StandCounter {
    void* unit;
    std::uint64_t generation;
    void* owner;
    std::uint64_t owner_generation;
    int charges;
};
constexpr int kMaxStandCounters = 32;
StandCounter g_stand_counters[kMaxStandCounters] = {};

bool StandCounterTestsReady() {
    if (g_stand_counter_tests_state == 0) {
        const bool ok = g_game_base &&
                        PrologueMatches(g_game_base, kAbilityIsSpellRva, kExpectedAbilityIsSpellPrologue,
                                        sizeof(kExpectedAbilityIsSpellPrologue)) &&
                        PrologueMatches(g_game_base, kAbilityCounterExemptRva, kExpectedAbilityCounterExemptPrologue,
                                        sizeof(kExpectedAbilityCounterExemptPrologue));
        g_stand_counter_tests_state = ok ? 1 : -1;
        if (ok) {
            g_ability_is_spell = reinterpret_cast<AbilityTestFn>(g_game_base + kAbilityIsSpellRva);
            g_ability_counter_exempt = reinterpret_cast<AbilityTestFn>(g_game_base + kAbilityCounterExemptRva);
        } else {
            Log(kOwner, "stand counter: the game's spell tests did not match; mark_counterspell off");
        }
    }
    return g_stand_counter_tests_state > 0;
}

void AddStandCounters(void* owner, void* target) {
    const int n = StandPowerSum(owner, "mark_counterspell");
    if (n <= 0 || !target) {
        return;
    }
    std::uint64_t generation = 0;
    ReadCharacterGeneration(target, &generation);
    StandCounter* slot = nullptr;
    for (StandCounter& c : g_stand_counters) {
        if (c.charges > 0 && c.unit == target && c.generation == generation) {
            slot = &c;
            break;
        }
    }
    for (int i = 0; !slot && i < kMaxStandCounters; ++i) {
        StandCounter& c = g_stand_counters[i];
        if (c.charges <= 0 || !StandOrderUnitLive(c.unit, c.generation)) {
            c = {};
            c.unit = target;
            c.generation = generation;
            slot = &c;
        }
    }
    if (!slot) {
        return;
    }
    slot->owner = owner;
    ReadCharacterGeneration(owner, &slot->owner_generation);
    slot->charges = slot->charges + n > 99 ? 99 : slot->charges + n;
}

void StandCounterDecision(void* controller, void* turn_action) {
    StandCounter* hit = nullptr;
    for (StandCounter& c : g_stand_counters) {
        void* unit_controller = nullptr;
        if (c.charges > 0 && StandOrderUnitLive(c.unit, c.generation) &&
            ReadAt(c.unit, kCharacterControllerOffset, &unit_controller) && unit_controller == controller) {
            hit = &c;
            break;
        }
    }
    char* action = static_cast<char*>(turn_action);
    if (!hit || !IsWritableAddress(action, kTurnActionFreeFlagOffset + 1) ||
        *reinterpret_cast<int*>(action) != kTurnActionCastAbility || action[kTurnActionFreeFlagOffset] != 0) {
        return;
    }
    void* ability = *reinterpret_cast<void**>(action + kTurnActionAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x710) || !StandCounterTestsReady() ||
        g_ability_counter_exempt(ability) || !g_ability_is_spell(ability)) {
        return;
    }
    void* const* vtable = *reinterpret_cast<void* const* const*>(ability);
    if (!vtable || !IsReadableAddress(vtable + kAbilityPayCostSlot, sizeof(void*)) ||
        !IsExecutableAddress(vtable[kAbilityPayCostSlot], 16)) {
        return;
    }
    reinterpret_cast<AbilityPayCostFn>(vtable[kAbilityPayCostSlot])(ability);
    *reinterpret_cast<int*>(action) = kTurnActionNothing;
    --hit->charges;
    if (StandOrderUnitLive(hit->owner, hit->owner_generation)) {
        int dir_x = 0, dir_y = 0;
        StandStrikeDirection(hit->owner, hit->unit, &dir_x, &dir_y);
        char animation[kIdBufSize] = "howl";
        StandPowerText(hit->owner, "counter_animation", animation, sizeof(animation));
        StandOverlayStrike(hit->owner, hit->unit, dir_x, dir_y, false, animation);
    }
}

int ClairBrainUpdateBefore(void* brain);
void ClairBrainUpdateAfter(void* brain, void* out, int pending);

void CounterspellMarkDecision(void* controller, void* turn_action);

void* __fastcall Hook_AiDecide(void* controller, void* turn_action) {
    AiDecideFn original = g_original_ai_decide;
    if (!original) {
        return turn_action;
    }
    const int clair_pending = ClairBrainUpdateBefore(controller);
    void* result = original(controller, turn_action);
    ClairBrainUpdateAfter(controller, turn_action, clair_pending);
    if (controller && turn_action) {
        StandCounterDecision(controller, turn_action);
        CounterspellMarkDecision(controller, turn_action);
    }
    return result;
}
