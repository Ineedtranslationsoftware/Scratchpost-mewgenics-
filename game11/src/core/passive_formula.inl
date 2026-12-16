int ReadUnitStatusStacksAny(void* unit, const char* status);
int ReadCurrentHealth(void* unit);
thread_local int g_formula_base_mana = 0;

struct PassiveValue {
    int plain;
    char expr[32];
};

bool PassiveIsPlainInt(const char* s, int* out) {
    if (!s || !s[0]) return false;
    while (*s == ' ' || *s == '_') ++s;
    int sign = 1;
    if (*s == '-') { sign = -1; ++s; }
    else if (*s == '+') { ++s; }
    if (*s < '0' || *s > '9') return false;
    long long v = 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s++ - '0');
        if (v > 2000000000LL) v = 2000000000LL;
    }
    while (*s == ' ' || *s == '_') ++s;
    if (*s != 0) return false;
    if (out) *out = static_cast<int>(sign * v);
    return true;
}

int PassiveFormulaReadVar(const char* name, void* unit, int tier) {
    if (!name || !name[0]) return 0;
    if (TextEquals(name, "tier") || TextEquals(name, "level")) return tier;
    if (TextEquals(name, "mana") || TextEquals(name, "base_mana")) return g_formula_base_mana;
    if (!unit) return 0;
    static const char* const kStats[7] = {"str", "dex", "con", "int", "spd", "cha", "lck"};
    for (int i = 0; i < 7; ++i) {
        if (TextEquals(name, kStats[i])) {
            int val = 0;
            return ReadAt(unit, 0x5BC + i * 4, &val) ? val : 0;
        }
    }
    if (TextEquals(name, "hp") || TextEquals(name, "health")) {
        return ReadCurrentHealth(unit);
    }
    if (TextEquals(name, "max_hp") || TextEquals(name, "max_health")) {
        int mh = 0;
        return ReadAt(unit, kCharacterMaxHealthOffset, &mh) ? mh : 0;
    }
    if (TextEquals(name, "missing_hp") || TextEquals(name, "missing_health")) {
        int mh = 0;
        if (!ReadAt(unit, kCharacterMaxHealthOffset, &mh)) return 0;
        const int cur = ReadCurrentHealth(unit);
        return mh > cur ? mh - cur : 0;
    }
    if (TextEquals(name, "shield")) {
        const int total = ReadHealthPlusShield(unit);
        const int hp = ReadCurrentHealth(unit);
        return total > hp ? total - hp : 0;
    }
    if (TextEquals(name, "hp_plus_shield") || TextEquals(name, "health_plus_shield")) {
        return ReadHealthPlusShield(unit);
    }
    if (TextEquals(name, "round")) {
        const int r = BattleRound(unit);
        return r >= 0 ? r : 0;
    }
    return 0;
}

struct PassiveFormulaParser {
    const char* p;
    void* unit;
    int tier;
    bool ok;

    void SkipPad() {
        while (*p == ' ' || *p == '\t' || *p == '_') ++p;
    }

    int ParseExpr() {
        int lhs = ParseTerm();
        for (;;) {
            SkipPad();
            if (*p == '+') {
                ++p;
                lhs += ParseTerm();
            } else if (*p == '-') {
                ++p;
                lhs -= ParseTerm();
            } else {
                break;
            }
        }
        return lhs;
    }

    int ParseTerm() {
        int lhs = ParseUnary();
        for (;;) {
            SkipPad();
            if (*p == '*') {
                ++p;
                lhs *= ParseUnary();
            } else if (*p == '/') {
                ++p;
                const int rhs = ParseUnary();
                lhs = rhs != 0 ? (lhs / rhs) : 0;
            } else if (*p == '%') {
                ++p;
                const int rhs = ParseUnary();
                lhs = rhs != 0 ? (lhs % rhs) : 0;
            } else {
                break;
            }
        }
        return lhs;
    }

    int ParseUnary() {
        SkipPad();
        if (*p == '-') { ++p; return -ParseUnary(); }
        if (*p == '+') { ++p; return ParseUnary(); }
        return ParsePrimary();
    }

    int ParsePrimary() {
        SkipPad();
        if (*p == '(') {
            ++p;
            const int v = ParseExpr();
            SkipPad();
            if (*p == ')') ++p;
            else ok = false;
            return v;
        }
        if (*p >= '0' && *p <= '9') {
            long long v = 0;
            while (*p >= '0' && *p <= '9') {
                v = v * 10 + (*p++ - '0');
                if (v > 2000000000LL) v = 2000000000LL;
            }
            return static_cast<int>(v);
        }
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) {
            char ident[48] = {};
            int len = 0;
            while (((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
                    (*p >= '0' && *p <= '9') || *p == '_') && len < 47) {
                char c = *p++;
                ident[len++] = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
            }
            while (len > 0 && ident[len - 1] == '_') ident[--len] = 0;
            ident[len] = 0;
            SkipPad();
            if (*p == '(') {
                ++p;
                if (TextEquals(ident, "stacks") || TextEquals(ident, "status")) {
                    SkipPad();
                    char st[kIdBufSize] = {};
                    int sl = 0;
                    while (*p && *p != ')' && *p != ' ' && sl < kIdBufSize - 1) {
                        st[sl++] = *p++;
                    }
                    while (sl > 0 && st[sl - 1] == '_') st[--sl] = 0;
                    st[sl] = 0;
                    SkipPad();
                    if (*p == ')') ++p; else ok = false;
                    return unit && st[0] ? ReadUnitStatusStacksAny(unit, st) : 0;
                }
                const int a = ParseExpr();
                SkipPad();
                if (TextEquals(ident, "abs")) {
                    if (*p == ')') ++p; else ok = false;
                    return a < 0 ? -a : a;
                }
                int b = 0;
                if (*p == ',') { ++p; b = ParseExpr(); SkipPad(); }
                if (TextEquals(ident, "min")) {
                    if (*p == ')') ++p; else ok = false;
                    return a < b ? a : b;
                }
                if (TextEquals(ident, "max")) {
                    if (*p == ')') ++p; else ok = false;
                    return a > b ? a : b;
                }
                if (TextEquals(ident, "clamp")) {
                    int hi = b;
                    if (*p == ',') { ++p; hi = ParseExpr(); SkipPad(); }
                    if (*p == ')') ++p; else ok = false;
                    return a < b ? b : (a > hi ? hi : a);
                }
                while (*p && *p != ')') ++p;
                if (*p == ')') ++p;
                return a;
            }
            return PassiveFormulaReadVar(ident, unit, tier);
        }
        ok = false;
        return 0;
    }
};

volatile LONG g_formula_warn_logs = 0;

int EvalPassiveFormula(const char* expr, void* unit, int fallback, int tier) {
    if (!expr || !expr[0]) return fallback;
    int plain = 0;
    if (PassiveIsPlainInt(expr, &plain)) return plain;
    PassiveFormulaParser parser = {expr, unit, tier, true};
    const int val = parser.ParseExpr();
    parser.SkipPad();
    if (!parser.ok || *parser.p != 0) {
        if (g_log && InterlockedIncrement(&g_formula_warn_logs) <= 20) {
            char msg[160];
            wsprintfA(msg, "Scratchpost: malformed passive formula '%s'; using fallback %d", expr, fallback);
            Log(kOwner, msg);
        }
        return fallback;
    }
    return val;
}

PassiveValue ParsePassiveValue(const char* args, const char* key, int fallback) {
    PassiveValue out = {fallback, {}};
    char buf[64] = {};
    if (!GetRuleArg(args, key, buf, sizeof(buf)) || !buf[0]) {
        return out;
    }
    int plain = 0;
    if (PassiveIsPlainInt(buf, &plain)) {
        out.plain = plain;
        return out;
    }
    CopyRuleText(out.expr, sizeof(out.expr), buf);
    return out;
}

PassiveValue ParsePassiveValueTiered(const char* args, const char* key1, const char* key_base, int fallback) {
    char buf[64] = {};
    if (GetRuleArg(args, key1, buf, sizeof(buf)) && buf[0]) {
        return ParsePassiveValue(args, key1, fallback);
    }
    if (key_base && key_base[0]) {
        return ParsePassiveValue(args, key_base, fallback);
    }
    return {fallback, {}};
}

int EvalPassiveValue(const PassiveValue& v, void* unit, int tier = 1) {
    return v.expr[0] ? EvalPassiveFormula(v.expr, unit, v.plain, tier) : v.plain;
}

bool PassiveValueActive(const PassiveValue& v) {
    return v.expr[0] != 0 || v.plain > 0;
}
