constexpr const char* kAiVisualDefectsFieldName = "ai_generate_visual_defects";

struct AiVisualDefectAbility {
    const void* ability;
    const void* config;
};
constexpr int kMaxAiVisualDefectAbilities = 32;
AiVisualDefectAbility g_ai_visual_defect_abilities[
    kMaxAiVisualDefectAbilities] = {};
LONG g_ai_visual_defect_ability_count = 0;
volatile LONG g_logged_ai_birth_defect = 0;

void RegisterAiVisualDefectAbility(const void* ability) {
    if (!ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                                       sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    const void* config = GetGonFieldValue(gon, kAiVisualDefectsFieldName);
    if (!config || !g_gon_begin || !g_gon_end ||
        !g_gon_begin(config) || !g_gon_end(config)) {
        return;
    }
    const LONG count = InterlockedCompareExchange(
        &g_ai_visual_defect_ability_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_ai_visual_defect_abilities[i].ability ==
            AbilityDefinitionKey(ability)) {
            g_ai_visual_defect_abilities[i].config = config;
            return;
        }
    }
    if (count < kMaxAiVisualDefectAbilities) {
        g_ai_visual_defect_abilities[count].ability =
            AbilityDefinitionKey(ability);
        g_ai_visual_defect_abilities[count].config = config;
        InterlockedExchange(&g_ai_visual_defect_ability_count, count + 1);
    }
}

const void* FindAiVisualDefectConfig(const void* ability) {
    if (!ability) {
        return nullptr;
    }
    const LONG count = InterlockedCompareExchange(
        &g_ai_visual_defect_ability_count, 0, 0);
    for (LONG i = 0; i < count; ++i) {
        if (g_ai_visual_defect_abilities[i].ability ==
            AbilityDefinitionKey(ability)) {
            return g_ai_visual_defect_abilities[i].config;
        }
    }
    return nullptr;
}

bool ApplyAiVisualDefects(void* target, const void* config) {
    if (!target || !config || !g_original_effect_dispatch || !g_gon_begin ||
        !g_gon_end) {
        return false;
    }
    int minimum = 1;
    int maximum = 3;
    ReadGonSignedInt(config, "min_count", 1, 3, &minimum);
    ReadGonSignedInt(config, "max_count", minimum, 3, &maximum);

    const void* parts = GetGonFieldValue(config, "parts");
    if (!parts) {
        return false;
    }
    const void* entries[64] = {};
    int entry_count = 0;
    for (const auto child : REAT::Gon::ReadChildren(parts, 64)) {
        const char* entry = child.node;
        char name[kIdBufSize];
        if (child.Key(name, sizeof(name)) &&
            TextEquals(name, "CatPartsTransform")) {
            entries[entry_count++] = entry;
            continue;
        }
        const void* transform = GonHasField(entry, "CatPartsTransform")
                                    ? GetGonFieldValue(entry, "CatPartsTransform")
                                    : nullptr;
        if (transform) {
            entries[entry_count++] = transform;
        }
    }
    if (entry_count == 0) {
        return false;
    }

    int count = minimum + NextSuperstateRoll(maximum - minimum + 1);
    if (count > entry_count) {
        count = entry_count;
    }
    GameString effect;
    if (!InitGameString(&effect, "CatPartsTransform")) {
        return false;
    }
    for (int i = 0; i < count; ++i) {
        const int chosen = i + NextSuperstateRoll(entry_count - i);
        const void* selected = entries[chosen];
        entries[chosen] = entries[i];
        g_original_effect_dispatch(&effect, target, 1,
                                   const_cast<void*>(selected), target,
                                   nullptr, false, false);
    }
    FreeGameString(&effect);
    return true;
}
