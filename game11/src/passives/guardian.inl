constexpr int kMaxGuardianRules = 64;
char g_guardian_passive[kMaxGuardianRules][kIdBufSize] = {};
int g_guardian_count = 0;

struct AllyHitActions {
    bool swap = false;
    bool redirect = false;
    int scale = 1000000;
    int brace = 0;
    int tier = 0;
    bool lethal_only = true;
    int range = 0;
    char give[160] = {};
    char cast[kIdBufSize] = {};
};
AllyHitActions g_ally_hit_actions[kMaxGuardianRules][2];
bool ReadAllyHitActions(const char* args, AllyHitActions& result) {
    AllyHitActions out;
    unsigned seen = 0;
    const char* p = args;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        const char* key = p;
        while (*p && *p != ' ' && *p != '=') ++p;
        if (*p != '=') return false;
        const auto matches = [&](const char* name) {
            return static_cast<size_t>(p-key) == StringLength(name) && MemoryEquals(key,name,p-key);
        };
        unsigned flag = matches("SwapPositions") ? 1 : matches("RedirectDamageToSource") ? 2 :
                        matches("DamageMultiplier") ? 4 : matches("Brace") ? 8 :
                        (matches("Range") || matches("range")) ? 16 :
                        (matches("Give") || matches("give")) ? 32 :
                        (matches("Cast") || matches("cast")) ? 64 :
                        matches("tier") ? 128 : 0;
        if (!flag || (seen & flag)) return false;
        seen |= flag;
        ++p;
        if (flag == 32 || flag == 64) {
            const char* val = p;
            while (*p && *p != ' ') ++p;
            const SIZE_T len = static_cast<SIZE_T>(p - val);
            if (len == 0) return false;
            if (flag == 32) {
                if (len >= sizeof(out.give)) return false;
                MemoryCopyBytes(out.give, val, len);
                out.give[len] = 0;
            } else {
                if (len >= sizeof(out.cast)) return false;
                MemoryCopyBytes(out.cast, val, len);
                out.cast[len] = 0;
            }
            continue;
        }
        if (*p < '0' || *p > '9') return false;
        int n = 0;
        while (*p >= '0' && *p <= '9') {
            n = n*10 + (*p++ - '0');
            if (n > 2147) return false;
        }
        if (flag == 4) {
            int unit = 1000000;
            out.scale = n*unit;
            if (*p == '.') {
                ++p;
                if (*p < '0' || *p > '9') return false;
                while (*p >= '0' && *p <= '9') {
                    if (unit == 1 || out.scale > INT_MAX-(*p-'0')*(unit/10)) return false;
                    unit /= 10;
                    out.scale += (*p++ - '0')*unit;
                }
            }
        } else if (flag == 8) out.brace = n;
        else if (flag == 16) {
            if (n < 1) return false;
            out.range = n;
        }
        else if (flag == 128) {
            if (n < 1 || n > 2) return false;
            out.tier = n;
        }
        else if (n > 1) return false;
        else if (flag == 1) out.swap = n != 0;
        else out.redirect = n != 0;
        if (*p && *p != ' ') return false;
    }
    if (!out.swap && !out.redirect && !out.brace && out.scale == 1000000 && !out.give[0] && !out.cast[0]) return false;
    result = out;
    return true;
}

int AllyHitAmount(int amount, int scale) {
    if (amount <= 0) return amount;
    const auto value = (static_cast<long long>(amount)*scale + 999999)/1000000;
    return value > INT_MAX ? INT_MAX : static_cast<int>(value);
}

void BuildAllyHitRules() {
    g_guardian_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const auto& rule = g_gimmick_rules[i];
        AllyHitActions one, two;
        if (TextEquals(rule.type, "passive_on_ally_lethal_hit") ||
            TextEquals(rule.type, "passive_on_ally_hit")) {
            if (!ReadAllyHitActions(rule.args, one)) {
                Log(kOwner,"PassiveOnAllyHit: invalid or empty actions, skipped");
                continue;
            }
            one.lethal_only = TextEquals(rule.type, "passive_on_ally_lethal_hit");
            two = one;
        } else continue;
        if (g_guardian_count == kMaxGuardianRules) {
            Log(kOwner,"Too many ally hit rules");
            break;
        }
        const int n = g_guardian_count++;
        CopyRuleText(g_guardian_passive[n], kIdBufSize, rule.passive);
        g_ally_hit_actions[n][0] = one;
        g_ally_hit_actions[n][1] = two;
    }
}

bool SwapCharacterPositions(void* a, void* b) {
    TacticsObjectMoveFn move = g_original_tactics_move;
    void* object_a = FindCharacterTacticsObject(a);
    void* object_b = FindCharacterTacticsObject(b);
    BoardPosition position_a;
    BoardPosition position_b;
    if (!move || !object_a || !object_b || object_a == object_b ||
        !ReadTacticsPosition(object_a, &position_a) ||
        !ReadTacticsPosition(object_b, &position_b) ||
        !IsWritableAddress(static_cast<char*>(object_a) + 0x61, 1) ||
        !IsWritableAddress(static_cast<char*>(object_b) + 0x61, 1)) {
        return false;
    }
    unsigned char* flag_a = static_cast<unsigned char*>(object_a) + 0x61;
    unsigned char* flag_b = static_cast<unsigned char*>(object_b) + 0x61;
    const unsigned char saved_a = *flag_a;
    const unsigned char saved_b = *flag_b;
    *flag_a = 0;
    *flag_b = 0;
    bool ok = false;
    BoardPosition now;
    move(object_a, PackBoardPosition(position_b), false, true);
    if (ReadTacticsPosition(object_a, &now) && now.x == position_b.x &&
        now.y == position_b.y) {
        move(object_b, PackBoardPosition(position_a), false, true);
        ok = ReadTacticsPosition(object_b, &now) && now.x == position_a.x &&
             now.y == position_a.y;
        if (!ok) {
            move(object_a, PackBoardPosition(position_a), false, true);
        }
    }
    *flag_a = saved_a;
    *flag_b = saved_b;
    return ok;
}

void* FindGuardianFor(void* victim, bool is_lethal, int* level_out, int* rule_out) {
    if (!g_vanilla_character_is_enemy) {
        return nullptr;
    }
    BoardPosition victim_pos = {};
    void* victim_obj = FindCharacterTacticsObject(victim);
    const bool have_victim_pos = victim_obj && ReadTacticsPosition(victim_obj, &victim_pos);
    for (int i = 0; i < g_guardian_count; ++i) {
        void* holder = FindPassiveHolderOnBoard(victim, g_guardian_passive[i], 1);
        if (!holder || holder == victim ||
            g_vanilla_character_is_enemy(holder, victim, 0) ||
            !IsReadableAddress(static_cast<const char*>(holder) +
                                   kCharacterCurrentHealthOffset,
                               sizeof(int)) ||
            *reinterpret_cast<const int*>(static_cast<const char*>(holder) +
                                          kCharacterCurrentHealthOffset) <= 0) {
            continue;
        }
        int level = 1;
        CharacterHasPassive(holder, g_guardian_passive[i], &level);
        const AllyHitActions& action = g_ally_hit_actions[i][level >= 2 ? 1 : 0];
        if (action.tier != 0 && (action.tier == 1 ? level != 1 : level < 2)) {
            continue;
        }
        if (action.lethal_only && !is_lethal) {
            continue;
        }
        if (action.range > 0) {
            BoardPosition holder_pos = {};
            void* holder_obj = FindCharacterTacticsObject(holder);
            if (!have_victim_pos || !holder_obj || !ReadTacticsPosition(holder_obj, &holder_pos)) {
                continue;
            }
            const int dist = std::abs(holder_pos.x - victim_pos.x) + std::abs(holder_pos.y - victim_pos.y);
            if (dist > action.range) {
                continue;
            }
        }
        *level_out = level;
        *rule_out = i;
        return holder;
    }
    return nullptr;
}

void* FindGuardianFor(void* victim, int* level_out, int* rule_out) {
    return FindGuardianFor(victim, true, level_out, rule_out);
}
