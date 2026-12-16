constexpr const char* kShotgunOwner = "ClassGimmicks.Shotgun";
constexpr int kShotgunMaxPellets = 32;
constexpr double kShotgunAimReach = 40.0;
constexpr double kShotgunPi = 3.14159265358979323846;

int PocketShotgunPellets(void* ability);

constexpr std::uint32_t kGameReallocRva = 0xD6D17C;
constexpr unsigned char kExpectedGameReallocPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9,
};
using GameReallocFn = void*(__cdecl*)(void* block, std::size_t bytes);
GameReallocFn g_game_realloc = nullptr;
bool g_game_realloc_checked = false;

GameReallocFn GameRealloc() {
    if (!g_game_realloc_checked) {
        g_game_realloc_checked = true;
        if (g_game_base && PrologueMatches(g_game_base, kGameReallocRva, kExpectedGameReallocPrologue,
                                           sizeof(kExpectedGameReallocPrologue))) {
            g_game_realloc = reinterpret_cast<GameReallocFn>(g_game_base + kGameReallocRva);
        } else {
            Log(kShotgunOwner, "shotgun: the game's realloc did not match, pellets capped by custom_aoe");
        }
    }
    return g_game_realloc;
}

struct ShotgunConfig {
    int pellets;
    int spread;
    int randomness;
};

struct ShotgunConfigState {
    const void* definition;
    ShotgunConfig config;
    FormulaSet formulas;
};

ShotgunConfigState g_shotgun_config_states[16] = {};
std::uint64_t g_shotgun_rng = 0;
volatile LONG g_logged_shotgun_rewrite = 0;
volatile LONG g_logged_shotgun_capacity = 0;

bool AbilityIsShotgun(const void* ability) {
    return ability && AbilityKeywords(ability)->shotgun;
}

#include "../reat/shotgun_config.inl"

ShotgunConfig GetShotgunConfig(void* ability) {
    ShotgunConfig config = {1, 20, 50};
    const void* definition = AbilityDefinitionKey(ability);
    if (!definition) {
        return config;
    }
    for (const ShotgunConfigState& state : g_shotgun_config_states) {
        if (state.definition == definition) {
            ShotgunConfig copy = state.config;
            ApplyFormulas(ability, state.formulas, &copy);
            return copy;
        }
    }
    const void* gon = AbilityKeywords(ability)->gon;
    FormulaSet formulas = {};
    {
        FormulaScope scope(&config, sizeof(config), &formulas);
        REAT::Attacks::ReadShotgun(gon, config);
    }
    for (ShotgunConfigState& state : g_shotgun_config_states) {
        if (!state.definition) {
            state.definition = definition;
            state.config = config;
            state.formulas = formulas;
            break;
        }
    }
    ApplyFormulas(ability, formulas, &config);
    return config;
}

double ShotgunRandom() {
    if (g_shotgun_rng == 0) {
        g_shotgun_rng = GetTickCount64() * 0x9E3779B97F4A7C15ull | 1;
    }
    g_shotgun_rng ^= g_shotgun_rng << 13;
    g_shotgun_rng ^= g_shotgun_rng >> 7;
    g_shotgun_rng ^= g_shotgun_rng << 17;
    return static_cast<double>(g_shotgun_rng >> 11) / 9007199254740992.0;
}

struct ShotgunAim {
    void* caster;
    BoardPosition from;
    BoardPosition selected;
    double angle;
    int reach;
    int width;
    int height;
};

bool ReadShotgunAim(void* ability, std::uint64_t selected, ShotgunAim* aim) {
    aim->caster = AbilityCaster(ability);
    void* tactics = FindCharacterTacticsObject(aim->caster);
    if (!tactics || !ReadTacticsPosition(tactics, &aim->from) ||
        !ReadBoardPosition(selected, &aim->selected) ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0xFC, sizeof(int)) ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x20, sizeof(void*))) {
        return false;
    }
    const void* grid = *reinterpret_cast<void* const*>(static_cast<const char*>(ability) + 0x20);
    if (!grid || !IsReadableAddress(static_cast<const char*>(grid) + kGridWidthOffset, 8)) {
        return false;
    }
    aim->width = *reinterpret_cast<const int*>(static_cast<const char*>(grid) + kGridWidthOffset);
    aim->height = *reinterpret_cast<const int*>(static_cast<const char*>(grid) + kGridHeightOffset);
    if (aim->width <= 0 || aim->width > 64 || aim->height <= 0 || aim->height > 64) {
        return false;
    }
    aim->reach = *reinterpret_cast<const int*>(static_cast<const char*>(ability) + 0xFC);
    if (aim->reach < 1) {
        aim->reach = 1;
    }
    int dx = aim->selected.x - aim->from.x;
    int dy = aim->selected.y - aim->from.y;
    if (dx == 0 && dy == 0 && !ReadTacticsObjectFacingVector(tactics, &dx, &dy)) {
        return false;
    }
    if (dx == 0 && dy == 0) {
        return false;
    }
    aim->angle = std::atan2(static_cast<double>(dy), static_cast<double>(dx));
    return true;
}

BoardPosition ShotgunPelletEnd(const ShotgunAim& aim, double angle) {
    const double dx = std::cos(angle);
    const double dy = std::sin(angle);
    int x = aim.from.x;
    int y = aim.from.y;
    const int sx = dx > 1.0e-9 ? 1 : dx < -1.0e-9 ? -1 : 0;
    const int sy = dy > 1.0e-9 ? 1 : dy < -1.0e-9 ? -1 : 0;
    const double step_x = sx ? std::fabs(1.0 / dx) : 1.0e30;
    const double step_y = sy ? std::fabs(1.0 / dy) : 1.0e30;
    double next_x = sx ? 0.5 * step_x : 1.0e30;
    double next_y = sy ? 0.5 * step_y : 1.0e30;
    BoardPosition last = aim.from;
    for (int i = 0; i < 100; ++i) {
        if (next_x < next_y) {
            x += sx;
            next_x += step_x;
        } else {
            y += sy;
            next_y += step_y;
        }
        if (x < 0 || y < 0 || x >= aim.width || y >= aim.height) {
            return last;
        }
        const BoardPosition tile = {x, y};
        const int ax = x > aim.from.x ? x - aim.from.x : aim.from.x - x;
        const int ay = y > aim.from.y ? y - aim.from.y : aim.from.y - y;
        if ((ax > ay ? ax : ay) >= aim.reach) {
            return tile;
        }
        void* occupant = FindCharacterAtPosition(aim.caster, tile);
        if (occupant && occupant != aim.caster) {
            return tile;
        }
        last = tile;
    }
    return last;
}

int ShotgunPelletCount(void* ability, const ShotgunConfig& config) {
    int pellets = PocketShotgunPellets(ability);
    if (pellets <= 0) {
        pellets = config.pellets;
    }
    return pellets < 1 ? 1 : (pellets > kShotgunMaxPellets ? kShotgunMaxPellets : pellets);
}

bool RewriteShotgunRecords(void* ability, std::uint32_t* result, std::uint64_t selected) {
    if (!result || !IsReadableAddress(result, sizeof(std::uint32_t) * 4) ||
        !IsWritableAddress(result, sizeof(std::uint32_t) * 4)) {
        return false;
    }
    std::uint32_t capacity = result[0];
    int* records = *reinterpret_cast<int**>(result + 2);
    if (capacity == 0 || capacity > 256 || !records ||
        !IsWritableAddress(records, capacity * 6 * sizeof(int))) {
        return false;
    }
    ShotgunAim aim;
    if (!ReadShotgunAim(ability, selected, &aim)) {
        return false;
    }
    const ShotgunConfig config = GetShotgunConfig(ability);
    int pellets = ShotgunPelletCount(ability, config);
    if (static_cast<std::uint32_t>(pellets) > capacity && GameRealloc()) {
        void* grown = GameRealloc()(records, static_cast<std::size_t>(pellets) * 6 * sizeof(int));
        if (grown) {
            records = static_cast<int*>(grown);
            *reinterpret_cast<int**>(result + 2) = records;
            capacity = static_cast<std::uint32_t>(pellets);
            result[0] = capacity;
        }
    }
    if (static_cast<std::uint32_t>(pellets) > capacity) {
        LogOnce(&g_logged_shotgun_capacity, kShotgunOwner,
                "shotgun: more pellets than custom_aoe entries, extra pellets dropped");
        pellets = static_cast<int>(capacity);
    }
    const int origin_x = result[1] > 0 ? records[2] : 0;
    const int origin_y = result[1] > 0 ? records[3] : 0;
    const double spread = config.spread * kShotgunPi / 180.0;
    const double mix = config.randomness / 100.0;
    for (int i = 0; i < pellets; ++i) {
        const double even = -spread / 2.0 + spread * (i + 0.5) / pellets;
        const double wild = (ShotgunRandom() - 0.5) * spread;
        const double angle = aim.angle + even + (wild - even) * mix;
        const BoardPosition end = ShotgunPelletEnd(aim, angle);
        int* record = records + i * 6;
        record[0] = aim.from.x + static_cast<int>(std::floor(kShotgunAimReach * std::cos(angle) + 0.5)) -
                    aim.selected.x;
        record[1] = aim.from.y + static_cast<int>(std::floor(kShotgunAimReach * std::sin(angle) + 0.5)) -
                    aim.selected.y;
        record[2] = origin_x;
        record[3] = origin_y;
        record[4] = end.x;
        record[5] = end.y;
    }
    result[1] = static_cast<std::uint32_t>(pellets);
    if (g_log && InterlockedCompareExchange(&g_logged_shotgun_rewrite, 1, 0) == 0) {
        char message[160];
        wsprintfA(message, "shotgun: %d pellets fired (spread %d, random %d, %u slots)", pellets,
                  config.spread, config.randomness, capacity);
        Log(kShotgunOwner, message);
    }
    return true;
}

std::uint32_t* RewriteShotgunAoePath(void* ability, std::uint32_t* path, std::uint64_t selected) {
    if (!path || !IsWritableAddress(path, sizeof(std::uint32_t) * 4)) {
        return path;
    }
    const std::uint32_t capacity = path[0];
    std::uint64_t* tiles = *reinterpret_cast<std::uint64_t**>(path + 2);
    ShotgunAim aim;
    if (capacity == 0 || !tiles || !IsWritableAddress(tiles, capacity * sizeof(std::uint64_t)) ||
        !ReadShotgunAim(ability, selected, &aim)) {
        return path;
    }
    const double half = GetShotgunConfig(ability).spread * kShotgunPi / 360.0;
    std::uint32_t count = 0;
    for (int y = aim.from.y - aim.reach; y <= aim.from.y + aim.reach; ++y) {
        for (int x = aim.from.x - aim.reach; x <= aim.from.x + aim.reach && count < capacity; ++x) {
            if (x < 0 || y < 0 || x >= aim.width || y >= aim.height ||
                (x == aim.from.x && y == aim.from.y)) {
                continue;
            }
            const double dx = x - aim.from.x;
            const double dy = y - aim.from.y;
            const double distance = std::sqrt(dx * dx + dy * dy);
            double off = std::atan2(dy, dx) - aim.angle;
            while (off > kShotgunPi) off -= 2 * kShotgunPi;
            while (off < -kShotgunPi) off += 2 * kShotgunPi;
            if (std::fabs(off) <= half + std::atan(0.5 / distance)) {
                tiles[count++] = PackBoardPosition(BoardPosition{x, y});
            }
        }
    }
    path[1] = count;
    return path;
}
