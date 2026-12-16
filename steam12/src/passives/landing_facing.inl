constexpr std::uint32_t kCharacterFaceRva = 0x112200;
constexpr unsigned char kExpectedCharacterFacePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr int kCharacterLockOrientationOffset = 0x3AC;
using CharacterFaceFn = void(__fastcall*)(void* character,
                                          std::uint64_t facing, char a,
                                          char b);
CharacterFaceFn g_character_face = nullptr;
bool g_landing_facing_any = false;
volatile LONG g_landing_facing_logs = 0;

struct LandingFacing {
    void* character;
    void* battle;
    int min_x;
    int min_y;
    int max_x;
    int max_y;
};
constexpr int kMaxLandingFacings = 16;
LandingFacing g_landing_facings[kMaxLandingFacings] = {};
int g_landing_facing_next = 0;
std::uint64_t g_landing_facing_seed = 0;

void SetupLandingFacing(std::uintptr_t game_base) {
    g_landing_facing_any = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        g_landing_facing_any = g_landing_facing_any ||
                               TextEquals(g_gimmick_rules[i].type, "landing_facing");
    }
    if (PrologueMatches(game_base, kCharacterFaceRva,
                        kExpectedCharacterFacePrologue,
                        sizeof(kExpectedCharacterFacePrologue))) {
        g_character_face =
            reinterpret_cast<CharacterFaceFn>(game_base + kCharacterFaceRva);
        if (g_landing_facing_any) {
            Log(kOwner, "landing_facing ready (Character::Face found)");
        }
    } else if (g_landing_facing_any) {
        Log(kOwner,
            "Character::Face bytes did not match; landing_facing turns show on the unit's next turn only");
    }
}

bool UnitHasRingTag(void* character, const char* tag);

int LandingFacingRule(void* character) {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "landing_facing") && rule.passive[0] &&
            UnitHasRingTag(character, rule.passive)) {
            return i;
        }
    }
    return -1;
}

bool ReadUnitFootprint(void* character, int* min_x, int* min_y, int* max_x,
                       int* max_y, int* width_out, int* height_out) {
    void* tactics = FindCharacterTacticsObject(character);
    int width = 0;
    int height = 0;
    if (!tactics || !ReadTacticsGridSize(character, &width, &height)) {
        return false;
    }
    *min_x = width;
    *min_y = height;
    *max_x = -1;
    *max_y = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const void* const* objects = nullptr;
            std::uint32_t count = 0;
            if (!ReadBoardCellObjects(character, BoardPosition{x, y}, &objects,
                                      &count)) {
                continue;
            }
            for (std::uint32_t k = 0; k < count; ++k) {
                if (objects[k] == tactics) {
                    if (x < *min_x) *min_x = x;
                    if (y < *min_y) *min_y = y;
                    if (x > *max_x) *max_x = x;
                    if (y > *max_y) *max_y = y;
                    break;
                }
            }
        }
    }
    *width_out = width;
    *height_out = height;
    return *max_x >= 0;
}

int NextLandingFacingRandom(int below) {
    if (g_landing_facing_seed == 0) {
        g_landing_facing_seed = (GetTickCount64() * 0x9E3779B97F4A7C15ULL) | 1;
    }
    std::uint64_t x = g_landing_facing_seed;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_landing_facing_seed = x;
    return below > 0
               ? static_cast<int>((x >> 33) % static_cast<std::uint64_t>(below))
               : 0;
}

void LandingFacingAfterMove(void* character) {
    if (!g_landing_facing_any || !character) {
        return;
    }
    const int rule = LandingFacingRule(character);
    if (rule < 0) {
        return;
    }
    const bool away = RuleArgBool(g_gimmick_rules[rule].args, "away", false);
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0, width = 0, height = 0;
    if (!ReadUnitFootprint(character, &min_x, &min_y, &max_x, &max_y, &width,
                           &height)) {
        return;
    }
    void* battle = ReadBattleKey(character);
    LandingFacing* entry = nullptr;
    for (LandingFacing& e : g_landing_facings) {
        if (e.character == character) {
            entry = &e;
            break;
        }
    }
    if (entry && entry->battle == battle && entry->min_x == min_x &&
        entry->min_y == min_y && entry->max_x == max_x &&
        entry->max_y == max_y) {
        return;
    }
    if (!entry) {
        entry = &g_landing_facings[g_landing_facing_next];
        g_landing_facing_next = (g_landing_facing_next + 1) % kMaxLandingFacings;
    }
    *entry = {character, battle, min_x, min_y, max_x, max_y};

    const BoardPosition facings[4] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    const int distance[4] = {min_x, width - 1 - max_x, min_y,
                             height - 1 - max_y};
    int nearest = distance[0];
    for (int i = 1; i < 4; ++i) {
        if (distance[i] < nearest) nearest = distance[i];
    }
    int allowed[4];
    int count = 0;
    for (int i = 0; i < 4; ++i) {
        if (distance[i] != nearest) allowed[count++] = i;
    }
    if (count == 0) {
        for (int i = 0; i < 4; ++i) allowed[count++] = i;
    }
    BoardPosition chosen = facings[allowed[NextLandingFacingRandom(count)]];
    if (away) {
        for (int i = 0; i < 4; ++i) {
            if (distance[i] == nearest) {
                chosen = BoardPosition{-facings[i].x, -facings[i].y};
                break;
            }
        }
    }
    const std::uint64_t packed = PackBoardPosition(chosen);
    char* lock = static_cast<char*>(character) + kCharacterLockOrientationOffset;
    if (!IsWritableAddress(lock, sizeof(std::uint64_t))) {
        return;
    }
    *reinterpret_cast<std::uint64_t*>(lock) = packed;
    if (g_character_face) {
        g_character_face(character, packed, 0, 0);
    }
    if (g_log && InterlockedIncrement(&g_landing_facing_logs) <= 40) {
        char name[96] = {};
        StdStringReadValue(static_cast<const char*>(character) + 0x248, name,
                           sizeof(name));
        char text[220];
        wsprintfA(text,
                  "landing_facing: %s landed on %d,%d-%d,%d (walls %d %d %d %d away), facing %d,%d%s",
                  name[0] ? name : "?", min_x, min_y, max_x, max_y,
                  distance[0], distance[1], distance[2], distance[3],
                  chosen.x, chosen.y, away ? " (away from the wall)" : "");
        Log(kOwner, text);
    }
}
