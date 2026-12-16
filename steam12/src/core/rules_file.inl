constexpr int kMaxGimmickRules = 1 << 20;
struct GimmickRule {
    char type[32];
    char passive[kIdBufSize];
    char args[1024];
};
ScratchpostList<GimmickRule> g_gimmick_rules = {};
int& g_gimmick_rule_count = g_gimmick_rules.count;

void CopyRuleToken(char* out, SIZE_T capacity, const char* text, SIZE_T length) {
    if (!out || capacity == 0) {
        return;
    }
    if (length >= capacity) {
        length = capacity - 1;
    }
    MemoryCopyBytes(out, text, length);
    out[length] = 0;
}

bool GetRuleArg(const char* args, const char* key, char* out, SIZE_T capacity) {
    const SIZE_T key_length = StringLength(key);
    const char* cursor = args;
    while (*cursor) {
        while (*cursor == ' ') {
            ++cursor;
        }
        const char* token = cursor;
        while (*cursor && *cursor != ' ') {
            ++cursor;
        }
        const SIZE_T length = static_cast<SIZE_T>(cursor - token);
        if (length > key_length && token[key_length] == '=' &&
            MemoryEquals(token, key, key_length)) {
            if (out && capacity > 0) {
                CopyRuleToken(out, capacity, token + key_length + 1,
                              length - key_length - 1);
            }
            return true;
        }
    }
    return false;
}

int RuleArgInt(const char* args, const char* key, int fallback) {
    char text[16];
    if (!GetRuleArg(args, key, text, sizeof(text)) || text[0] == 0) {
        return fallback;
    }
    int index = 0;
    int sign = 1;
    if (text[0] == '-') {
        sign = -1;
        index = 1;
    }
    int value = 0;
    for (; text[index]; ++index) {
        if (text[index] < '0' || text[index] > '9' || value > 100000) {
            return fallback;
        }
        value = value * 10 + (text[index] - '0');
    }
    return value * sign;
}

int ElementBitFromText(const char* text) {
    static const struct { const char* name; int bit; } kNames[] = {
        {"Electric", 1}, {"Fire", 2},   {"Water", 3},   {"Grass", 4},      {"Ice", 5},
        {"Earth", 6},    {"Wind", 7},   {"Holy", 8},    {"Rock", 9},       {"Metal", 10},
        {"Poison", 11},  {"Dust", 12},  {"Shadow", 13}, {"Blood", 14},     {"Mutate", 15},
        {"Explosion", 16}, {"Gravity", 17}, {"Conducted", 18},
    };
    if (!text) return -1;
    for (const auto& e : kNames) {
        if (TextEquals(text, e.name)) return e.bit;
    }
    if (text[0] < '0' || text[0] > '9') return -1;
    int value = 0;
    for (const char* c = text; *c; ++c) {
        if (*c < '0' || *c > '9' || value > 100) return -1;
        value = value * 10 + (*c - '0');
    }
    return value <= 31 ? value : -1;
}

bool RuleArgBool(const char* args, const char* key, bool fallback) {
    char text[16];
    if (!GetRuleArg(args, key, text, sizeof(text)) || text[0] == 0) {
        return fallback;
    }
    return TextEquals(text, "true") || TextEquals(text, "1");
}

void CopyRuleText(char* out, SIZE_T capacity, const char* text) {
    CopyRuleToken(out, capacity, text, StringLength(text));
}

bool HasGimmickRuleType(const char* type) {
    if (!type || !type[0]) return false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, type)) return true;
    }
    return false;
}
