constexpr int kMaxDebuffRedirectRules = 4;

struct DebuffRedirectRule {
    char passive[kIdBufSize];
    int area[2];
};
DebuffRedirectRule g_debuff_redirect_rules[kMaxDebuffRedirectRules] = {};
int g_debuff_redirect_rule_count = 0;
ULONG g_debuff_redirect_seed = 0;
volatile LONG g_logged_debuff_redirect = 0;

void BuildDebuffRedirectRules() {
    g_debuff_redirect_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_debuff_redirect_rule_count < kMaxDebuffRedirectRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "debuff_redirect")) {
            continue;
        }
        DebuffRedirectRule& out = g_debuff_redirect_rules[g_debuff_redirect_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        out.area[0] = RuleArgInt(rule.args, "area1", 1);
        out.area[1] = RuleArgInt(rule.args, "area2", out.area[0]);
        ++g_debuff_redirect_rule_count;
    }
}

using DebuffRemovableFn = std::uint32_t(__fastcall*)(void* status_name);

constexpr std::uint32_t kStatusIsDebuffRva = 0x82F710;
constexpr unsigned char kExpectedStatusIsDebuffPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x8B,
};
using StatusIsDebuffFn = bool(__fastcall*)(void* status_name, int amount);
StatusIsDebuffFn g_status_is_debuff = nullptr;
bool g_status_is_debuff_checked = false;

bool StatusIsDebuff(void* status_name, int amount) {
    if (!g_status_is_debuff_checked) {
        g_status_is_debuff_checked = true;
        if (g_game_base && PrologueMatches(g_game_base, kStatusIsDebuffRva, kExpectedStatusIsDebuffPrologue,
                                           sizeof(kExpectedStatusIsDebuffPrologue))) {
            g_status_is_debuff = reinterpret_cast<StatusIsDebuffFn>(g_game_base + kStatusIsDebuffRva);
        } else {
            Log(kOwner, "the game's debuff check did not match: nothing counts as a debuff");
        }
    }
    return g_status_is_debuff && status_name && g_status_is_debuff(status_name, amount);
}

bool DebuffRedirectEnemyUp(void* owner, void* unit) {
    int health = 0;
    if (!owner || !unit || unit == owner || !g_vanilla_character_is_enemy ||
        !g_vanilla_character_is_enemy(owner, unit, 0) ||
        !ReadAt(unit, kCharacterCurrentHealthOffset, &health) || health <= 0) {
        return false;
    }
    const unsigned char* bytes = static_cast<const unsigned char*>(unit);
    if (!IsReadableAddress(bytes + kCharacterBounceExcludedOffset, 1) || bytes[kCharacterBounceExcludedOffset] != 0) {
        return false;
    }
    return IsReadableAddress(bytes + 0x4C2, 1) && bytes[0x4C2] == 0;
}

void* DebuffRedirectTarget(void* effect_name, void* target, int amount, void* source) {
    if (g_debuff_redirect_rule_count <= 0 || !effect_name || !target || amount <= 0 ||
        source == target || g_game_base == 0) {
        return nullptr;
    }
    int area = -1;
    for (int i = 0; i < g_debuff_redirect_rule_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(target, g_debuff_redirect_rules[i].passive, &level)) {
            area = g_debuff_redirect_rules[i].area[level >= 2 ? 1 : 0];
            break;
        }
    }
    if (area < 0) {
        return nullptr;
    }
    if (!StatusIsDebuff(effect_name, amount)) {
        return nullptr;
    }
    BoardPosition at;
    if (area > 0 && !ReadTacticsPosition(FindCharacterTacticsObject(target), &at)) {
        return nullptr;
    }
    constexpr int kMaxUnits = 96;
    void* units[kMaxUnits];
    const int n = CollectBoardUnits(target, units, kMaxUnits);
    void* picks[kMaxUnits];
    int count = 0;
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        bool seen = false;
        for (int k = 0; k < count; ++k) {
            if (picks[k] == unit) seen = true;
        }
        if (seen || !DebuffRedirectEnemyUp(target, unit)) {
            continue;
        }
        if (area > 0) {
            BoardPosition p;
            if (!ReadTacticsPosition(FindCharacterTacticsObject(unit), &p)) {
                continue;
            }
            const int dx = p.x - at.x, dy = p.y - at.y;
            if (dx < -area || dx > area || dy < -area || dy > area) {
                continue;
            }
        }
        picks[count++] = unit;
    }
    if (count == 0) {
        return nullptr;
    }
    if (!g_debuff_redirect_seed) {
        g_debuff_redirect_seed = GetTickCount() | 1;
    }
    g_debuff_redirect_seed = g_debuff_redirect_seed * 1103515245u + 12345u;
    LogOnce(&g_logged_debuff_redirect, kOwner, "debuff_redirect: a debuff on the owner went to an enemy");
    return picks[(g_debuff_redirect_seed >> 16) % static_cast<ULONG>(count)];
}
