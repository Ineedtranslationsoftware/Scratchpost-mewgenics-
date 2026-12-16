constexpr std::uint32_t kTransformUnitRva = 0x8F3C90;
constexpr unsigned char kExpectedTransformUnitPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x44, 0x88, 0x44,
    0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55,
};
using TransformUnitFn = void*(__fastcall*)(void* unit, GameString* name, char keep_turn,
                                           char keep_health, char flag);

constexpr int kMaxTransformKeepRules = 4;
char g_transform_keep_tags[kMaxTransformKeepRules][kIdBufSize] = {};
int g_transform_keep_count = 0;
volatile LONG g_transform_keep_logs = 0;
volatile LONG g_logged_transform_keep_bytes = 0;

void BuildTransformKeepHealthRules() {
    g_transform_keep_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "transform_keep_health")) {
            continue;
        }
        if (g_transform_keep_count >= kMaxTransformKeepRules) {
            Log(kOwner, "rules: too many transform_keep_health lines, the rest are ignored");
            break;
        }
        char* tag = g_transform_keep_tags[g_transform_keep_count];
        CopyRuleText(tag, kIdBufSize, rule.passive);
        if (!tag[0]) {
            Log(kOwner, "rules: transform_keep_health needs a tag; line ignored");
            continue;
        }
        ++g_transform_keep_count;
    }
}

TransformUnitFn TransformUnitCall() {
    if (!g_game_base) {
        return nullptr;
    }
    if (!PrologueMatches(g_game_base, kTransformUnitRva, kExpectedTransformUnitPrologue,
                         sizeof(kExpectedTransformUnitPrologue)) &&
        !IsMewjectorHookEntry(g_game_base, kTransformUnitRva)) {
        LogOnce(&g_logged_transform_keep_bytes, kOwner,
                "transform_keep_health: transform bytes did not match; TransformNow left alone");
        return nullptr;
    }
    return reinterpret_cast<TransformUnitFn>(g_game_base + kTransformUnitRva);
}

bool TransformKeepHealth(void* effect_name, const char* effect, void* target, void* node) {
    if (!g_transform_keep_count || !target || !node || !TextEquals(effect, "TransformNow")) {
        return false;
    }
    int rule = -1;
    for (int i = 0; i < g_transform_keep_count && rule < 0; ++i) {
        if (CharacterHasStrictTag(target, g_transform_keep_tags[i])) {
            rule = i;
        }
    }
    if (rule < 0) {
        return false;
    }
    const char* owner_at = static_cast<const char*>(target) + 0x20;
    if (!IsReadableAddress(owner_at, sizeof(void*))) {
        return false;
    }
    const char* owner = *reinterpret_cast<char* const*>(owner_at);
    if (!owner || !IsReadableAddress(owner + 0x4B0, 1) || owner[0x4B0] != 0) {
        return false;
    }
    TransformUnitFn transform = TransformUnitCall();
    GameString name;
    if (!transform || !ReadGonValueString(node, &name)) {
        return false;
    }
    char new_id[kIdBufSize] = {};
    StdStringReadValue(&name, new_id, sizeof(new_id));
    const int old_health = ReadCurrentHealth(target);
    void* unit = transform(target, &name, 1, 1, 0);
    if (g_log && InterlockedIncrement(&g_transform_keep_logs) <= 12) {
        char text[200];
        wsprintfA(text, "transform_keep_health %s: became %s with %d health (had %d)",
                  g_transform_keep_tags[rule], new_id, unit ? ReadCurrentHealth(unit) : -1, old_health);
        Log(kOwner, text);
    }
    if (g_game_string_destroy && effect_name) {
        g_game_string_destroy(effect_name);
    }
    return true;
}
