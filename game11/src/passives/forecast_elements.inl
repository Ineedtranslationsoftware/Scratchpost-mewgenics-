constexpr std::uint32_t kAffectingElementsRva = 0x11B250;
constexpr std::uint32_t kElementConditionReturnRva = 0x254E71;
constexpr std::uint32_t kStrToElementRva = 0x2DCDA0;
constexpr int kForecastMusicElement = 40;
constexpr std::uint64_t kCopyableElements = 0x3FFFEull;
constexpr std::uint64_t kSpotElements = kCopyableElements | (1ull << 33) | (1ull << 40);

constexpr unsigned char kExpectedAffectingElementsPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48, 0x83,
};
constexpr unsigned char kExpectedStrToElementPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74,
    0x24, 0x20, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x57,
};

using AffectingElementsFn = std::uint32_t*(__fastcall*)(void* character, std::uint32_t* out);
using StrToElementFn = int(__fastcall*)(void* name);
AffectingElementsFn g_original_affecting_elements = nullptr;
StrToElementFn g_original_str_to_element = nullptr;
volatile LONG g_logged_copy_elements = 0;

void* g_copy_elements_target = nullptr;
std::uint64_t g_copy_elements_mask = 0;
int g_copy_elements_factor = 1;
volatile LONG g_logged_copy_elements_power = 0;

struct CopyElementsState {
    bool on;
    std::uint64_t bits_was;
    void* target_was;
    std::uint64_t mask_was;
    int factor_was;
};

bool ForecastLowerEquals(const char* text, SIZE_T size, const char* lower) {
    SIZE_T i = 0;
    for (; i < size && lower[i]; ++i) {
        char c = text[i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (c != lower[i]) return false;
    }
    return i == size && lower[i] == 0;
}

int ForecastElementBit(const char* name) {
    if (!name || !name[0]) return -1;
    if (TextEquals(name, "Music") || TextEquals(name, "Musical")) return kForecastMusicElement;
    return ElementBitFromText(name);
}

std::uint64_t ForecastElementMaskAt(void* character, bool with_forecaster) {
    if (!g_forecast.on || !character || !g_forecast_battle) {
        return 0;
    }
    bool any = false;
    for (const ForecastPatch& p : g_forecast_patches) {
        if (p.serial) {
            any = true;
            break;
        }
    }
    BoardPosition at{};
    if (!any || ReadBattleKey(character) != g_forecast_battle || !ForecastUnitTile(character, &at) ||
        (!with_forecaster && IsForecasterUnit(character))) {
        return 0;
    }
    std::uint64_t mask = 0;
    for (const ForecastPatch& p : g_forecast_patches) {
        if (!p.serial || !ForecastPatchHas(p, at)) continue;
        const int bit = ForecastElementBit(g_forecast.weathers[p.weather].element);
        if (bit >= 0) mask |= 1ull << bit;
    }
    return mask;
}

std::uint32_t* __fastcall Hook_AffectingElements(void* character, std::uint32_t* out) {
    const std::uintptr_t back = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base;
    std::uint32_t* result = g_original_affecting_elements(character, out);
    if (result) {
        std::uint64_t extra = g_forecast.on ? ForecastElementMaskAt(character, false) : 0;
        if (back != kElementConditionReturnRva) {
            extra &= ~(1ull << kForecastMusicElement);
        }
        if (g_copy_elements_target && character == g_copy_elements_target && back == kElementConditionReturnRva) {
            extra |= g_copy_elements_mask;
        }
        result[0] |= static_cast<std::uint32_t>(extra);
        result[1] |= static_cast<std::uint32_t>(extra >> 32);
    }
    return result;
}

std::uint64_t ForecastAffectingMask(void* unit, bool with_forecaster) {
    std::uint32_t out[2] = {0, 0};
    g_original_affecting_elements(unit, out);
    return (static_cast<std::uint64_t>(out[0]) | (static_cast<std::uint64_t>(out[1]) << 32)) |
           ForecastElementMaskAt(unit, with_forecaster);
}

std::uint64_t* CopyElementsBits(void* ability) {
    return reinterpret_cast<std::uint64_t*>(static_cast<char*>(ability) + kAbilityDamageInstanceOffsets[0] +
                                            kDamageInstanceElementsOffset);
}

CopyElementsState CopyElementsBefore(void* ability, std::uint64_t tile) {
    CopyElementsState s = {};
    const AbilityKeywordInfo* keys = AbilityKeywords(ability);
    if (!keys || !keys->copy_elements || !g_original_affecting_elements) {
        return s;
    }
    void* caster = AbilityCaster(ability);
    BoardPosition at{};
    if (!caster || !ReadBoardPosition(tile, &at)) {
        return s;
    }
    void* unit = FindCharacterAtPosition(caster, at);
    std::uint64_t* bits = CopyElementsBits(ability);
    if (!unit || !IsWritableAddress(bits, sizeof(*bits))) {
        return s;
    }
    const std::uint64_t mine = ForecastAffectingMask(caster, true);
    const std::uint64_t theirs = ForecastAffectingMask(unit, false);
    const std::uint64_t mask = mine | theirs;
    const int power = keys->copy_elements_power > 1 ? keys->copy_elements_power : 1;
    s.on = true;
    s.bits_was = *bits;
    s.target_was = g_copy_elements_target;
    s.mask_was = g_copy_elements_mask;
    s.factor_was = g_copy_elements_factor;
    *bits |= mask & kCopyableElements;
    g_copy_elements_target = unit;
    g_copy_elements_mask = mask;
    g_copy_elements_factor = ((mine & kSpotElements) ? power : 1) * ((theirs & kSpotElements) ? power : 1);
    if (mask) {
        LogOnce(&g_logged_copy_elements, kOwner, "copy_elements: a hit took its caster's and target's elements");
    }
    return s;
}

void CopyElementsAfter(void* ability, const CopyElementsState& s) {
    if (!s.on) return;
    std::uint64_t* bits = CopyElementsBits(ability);
    if (IsWritableAddress(bits, sizeof(*bits))) *bits = s.bits_was;
    g_copy_elements_target = s.target_was;
    g_copy_elements_mask = s.mask_was;
    g_copy_elements_factor = s.factor_was;
}

const void* CopyElementsDamageFilter(void* victim, const void* damage_instance, unsigned char* buffer) {
    if (g_copy_elements_factor <= 1 || !victim || victim != g_copy_elements_target || !damage_instance ||
        !buffer || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return damage_instance;
    }
    const int amount = *reinterpret_cast<const int*>(
        static_cast<const unsigned char*>(damage_instance) + kDamageInstanceAmountOffset);
    if (amount == 0) {
        return damage_instance;
    }
    MemoryCopyBytes(buffer, damage_instance, kDamageInstanceBytes);
    *reinterpret_cast<int*>(buffer + kDamageInstanceAmountOffset) = amount * g_copy_elements_factor;
    LogOnce(&g_logged_copy_elements_power, kOwner, "copy_elements: a hit got its spots' power");
    return buffer;
}

int __fastcall Hook_StrToElement(void* name) {
    SIZE_T size = 0;
    const char* text = StdStringData(name, &size);
    if (text && (ForecastLowerEquals(text, size, "music") || ForecastLowerEquals(text, size, "musical"))) {
        if (g_game_string_destroy) g_game_string_destroy(name);
        return kForecastMusicElement;
    }
    return g_original_str_to_element(name);
}

void SetupForecastElements(std::uintptr_t game_base) {
    void* original = nullptr;
    if ((PrologueMatches(game_base, kStrToElementRva, kExpectedStrToElementPrologue,
                         sizeof(kExpectedStrToElementPrologue)) ||
         IsMewjectorHookEntry(game_base, kStrToElementRva)) &&
        g_install_hook(kStrToElementRva, 0, reinterpret_cast<void*>(&Hook_StrToElement), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_str_to_element = reinterpret_cast<StrToElementFn>(original);
    } else {
        Log(kOwner, "forecast: element name hook could not go in; an `element Music` check stops the game");
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kAffectingElementsRva, kExpectedAffectingElementsPrologue,
                         sizeof(kExpectedAffectingElementsPrologue)) ||
         IsMewjectorHookEntry(game_base, kAffectingElementsRva)) &&
        g_install_hook(kAffectingElementsRva, 0, reinterpret_cast<void*>(&Hook_AffectingElements), &original, 30,
                       kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_affecting_elements = reinterpret_cast<AffectingElementsFn>(original);
        Log(kOwner, "forecast: units in a patch are in its element");
    } else {
        Log(kOwner, "forecast: element hook could not go in; patches give no element, hits copy none");
    }
}
