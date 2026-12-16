constexpr std::uint32_t kOnPreSpawnCharacterRva = 0x11BEF0;
constexpr int kMaxPickupSwapRules = 24;
constexpr int kMaxPickupSwapFrom = 16;

using OnPreSpawnCharacterFn = void(__fastcall*)(void* spawner, void* name);
OnPreSpawnCharacterFn g_original_on_pre_spawn = nullptr;

struct PickupSwapRule {
    char passive[kIdBufSize];
    int tier;
    int from_count;
    char from[kMaxPickupSwapFrom][kIdBufSize];
    char to[kIdBufSize];
    int chance;
};
PickupSwapRule g_pickup_swap_rules[kMaxPickupSwapRules] = {};
int g_pickup_swap_rule_count = 0;
std::uint32_t g_pickup_swap_seed = 0;

volatile LONG g_logged_pickup_swap = 0;
volatile LONG g_logged_pickup_swap_roll = 0;

void BuildPickupSwapRules() {
    g_pickup_swap_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_pickup_swap_rule_count < kMaxPickupSwapRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "pickup_swap")) {
            continue;
        }
        PickupSwapRule& out = g_pickup_swap_rules[g_pickup_swap_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        out.tier = RuleArgInt(rule.args, "tier", 0);
        out.chance = RuleArgInt(rule.args, "chance", 100);
        GetRuleArg(rule.args, "to", out.to, sizeof(out.to));
        char list[kIdBufSize * kMaxPickupSwapFrom] = {};
        GetRuleArg(rule.args, "from", list, sizeof(list));
        const char* p = list;
        while (*p && out.from_count < kMaxPickupSwapFrom) {
            int n = 0;
            while (p[n] && p[n] != ',') {
                ++n;
            }
            if (n > 0 && n < kIdBufSize) {
                lstrcpynA(out.from[out.from_count++], p, n + 1);
            }
            p += n;
            if (*p == ',') {
                ++p;
            }
        }
        if (out.to[0] && out.from_count > 0) {
            ++g_pickup_swap_rule_count;
        }
    }
}

int PickupSwapOwnerTier(void* reference, const char* passive) {
    int width = 0;
    int height = 0;
    if (!reference || !ReadTacticsGridSize(reference, &width, &height)) {
        return 0;
    }
    int best = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            void* unit = FindCharacterAtPosition(reference, BoardPosition{x, y});
            int level = 0;
            if (unit && CharacterHasPassive(unit, passive, &level) && DukeAlive(unit)) {
                best = level > best ? level : best;
            }
        }
    }
    return best;
}

std::uint32_t PickupSwapRandom() {
    if (g_pickup_swap_seed == 0) {
        g_pickup_swap_seed = static_cast<std::uint32_t>(GetTickCount64()) | 1u;
    }
    std::uint32_t x = g_pickup_swap_seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_pickup_swap_seed = x;
    return x;
}

double PickupSwapNumber(const char* text) {
    double value = 0.0;
    double scale = 0.0;
    for (const char* c = text; *c; ++c) {
        if (*c >= '0' && *c <= '9') {
            if (scale == 0.0) {
                value = value * 10.0 + (*c - '0');
            } else {
                value += (*c - '0') * scale;
                scale *= 0.1;
            }
        } else if (*c == '.' && scale == 0.0) {
            scale = 0.1;
        } else {
            break;
        }
    }
    return value;
}

const void* PickupSwapUnitGon(const char* id) {
    const char* const* slot = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!g_game_base || !IsReadableAddress(slot, sizeof(void*)) || !*slot ||
        !IsReadableAddress(*slot + 0x38, kGonValueStride)) {
        return nullptr;
    }
    const void* unit = GonFieldNode(*slot + 0x38, id);
    return GonNodeType(unit) == 3 ? unit : nullptr;
}

void PickupSwapRollPools(char* name, SIZE_T capacity) {
    for (int depth = 0; depth < 4 && g_gon_begin && g_gon_end; ++depth) {
        const void* unit = PickupSwapUnitGon(name);
        const void* pool = unit ? GonFieldNode(unit, "alt_spawn_pool") : nullptr;
        if (GonNodeType(pool) != 3) {
            return;
        }
        const std::uintptr_t begin = reinterpret_cast<std::uintptr_t>(g_gon_begin(pool));
        const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(g_gon_end(pool));
        if (!begin || end <= begin || end - begin > kGonValueStride * 64) {
            return;
        }
        double total = 0.0;
        for (std::uintptr_t e = begin; e < end; e += kGonValueStride) {
            GameString read;
            if (ReadGonValueString(reinterpret_cast<const void*>(e), &read)) {
                char text[32] = {};
                StdStringReadValue(&read, text, sizeof(text));
                if (g_game_string_destroy) {
                    g_game_string_destroy(&read);
                }
                total += PickupSwapNumber(text);
            }
        }
        if (total <= 0.0) {
            return;
        }
        double pick = (PickupSwapRandom() % 1000000u) / 1000000.0 * total;
        for (std::uintptr_t e = begin; e < end; e += kGonValueStride) {
            GameString read;
            double weight = 0.0;
            if (ReadGonValueString(reinterpret_cast<const void*>(e), &read)) {
                char text[32] = {};
                StdStringReadValue(&read, text, sizeof(text));
                if (g_game_string_destroy) {
                    g_game_string_destroy(&read);
                }
                weight = PickupSwapNumber(text);
            }
            if (pick < weight || e + kGonValueStride >= end) {
                StdStringReadValue(reinterpret_cast<const char*>(e) + 0x88, name, capacity);
                break;
            }
            pick -= weight;
        }
        LogOnce(&g_logged_pickup_swap_roll, kOwner, "pickup_swap: rolled a spawn pool by its weights");
    }
}

void BoardRingSpawnSwap(void* spawner, void* name);

void __fastcall Hook_OnPreSpawnCharacter(void* spawner, void* name) {
    OnPreSpawnCharacterFn original = g_original_on_pre_spawn;
    if (original) {
        original(spawner, name);
    }
    BoardRingSpawnSwap(spawner, name);
    StoreSnackSpawnName(name);
    if (g_pickup_swap_rule_count == 0 || !spawner || !name || !g_string_assign) {
        return;
    }
    int tiers[kMaxPickupSwapRules] = {};
    bool any = false;
    for (int i = 0; i < g_pickup_swap_rule_count; ++i) {
        int same = -1;
        for (int j = 0; j < i && same < 0; ++j) {
            if (TextEquals(g_pickup_swap_rules[j].passive, g_pickup_swap_rules[i].passive)) {
                same = j;
            }
        }
        tiers[i] = same >= 0 ? tiers[same] : PickupSwapOwnerTier(spawner, g_pickup_swap_rules[i].passive);
        any = any || tiers[i] > 0;
    }
    if (!any) {
        return;
    }
    char id[kIdBufSize] = {};
    if (!StdStringReadValue(name, id, sizeof(id)) || !id[0]) {
        return;
    }
    char was[kIdBufSize];
    lstrcpynA(was, id, kIdBufSize);
    PickupSwapRollPools(id, sizeof(id));
    for (int i = 0; i < g_pickup_swap_rule_count; ++i) {
        const PickupSwapRule& rule = g_pickup_swap_rules[i];
        if (tiers[i] == 0 || (rule.tier != 0 && tiers[i] != rule.tier)) {
            continue;
        }
        for (int f = 0; f < rule.from_count; ++f) {
            if (TextEquals(id, rule.from[f])) {
                if (rule.chance >= 100 || static_cast<int>(PickupSwapRandom() % 100u) < rule.chance) {
                    lstrcpynA(id, rule.to, kIdBufSize);
                }
                break;
            }
        }
    }
    if (!TextEquals(id, was)) {
        g_string_assign(name, id, StringLength(id));
        LogOnce(&g_logged_pickup_swap, kOwner, "pickup_swap: a spawn came out as another unit");
    }
}
