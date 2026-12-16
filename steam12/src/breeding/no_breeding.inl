using CatAttractionFn = double(__fastcall*)(void* cat, void* other, double extra);
CatAttractionFn g_original_cat_attraction = nullptr;

constexpr int kMaxNoBreedingRules = 4;
constexpr int kNoBreedingSlotsOffset = 0x910;
constexpr int kNoBreedingSlotCount = 4;
constexpr int kNoBreedingSlotSize = 0x28;
char g_no_breeding_ids[kMaxNoBreedingRules][kIdBufSize] = {};
int g_no_breeding_count = 0;
volatile LONG g_logged_no_breeding = 0;

void BuildNoBreedingRules() {
    g_no_breeding_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_no_breeding_count < kMaxNoBreedingRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "no_breeding") && rule.passive[0]) {
            CopyRuleText(g_no_breeding_ids[g_no_breeding_count++], kIdBufSize, rule.passive);
        }
    }
}

bool CatBreedingBlocked(const void* cat) {
    const char* slots = static_cast<const char*>(cat) + kNoBreedingSlotsOffset;
    if (!cat || !IsReadableAddress(slots, kNoBreedingSlotCount * kNoBreedingSlotSize)) {
        return false;
    }
    for (int s = 0; s < kNoBreedingSlotCount; ++s) {
        for (int i = 0; i < g_no_breeding_count; ++i) {
            if (StdStringEquals(slots + s * kNoBreedingSlotSize, g_no_breeding_ids[i])) {
                return true;
            }
        }
    }
    return false;
}

double CatBondsWant(void* cat, void* other, double value);
double HouseClassBreedWant(void* cat, void* other, double value, CatAttractionFn original, double extra);

thread_local double g_mound_breed_factor = 1.0;

double __fastcall Hook_CatAttraction(void* cat, void* other, double extra) {
    CatAttractionFn original = g_original_cat_attraction;
    if (g_no_breeding_count > 0 && (CatBreedingBlocked(cat) || CatBreedingBlocked(other))) {
        LogOnce(&g_logged_no_breeding, kOwner, "no_breeding: a cat with the passive was left out of pairing");
        return 0.0;
    }
    return g_mound_breed_factor * HouseClassBreedWant(cat, other, CatBondsWant(cat, other, original ? original(cat, other, extra) : 0.0),
                               original, extra);
}
