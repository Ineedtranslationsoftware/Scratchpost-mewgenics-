constexpr std::uint32_t kTrampleDashRouteRva = 0x2DDE90;
constexpr std::uint32_t kTrampleDashEndTileRva = 0x2DE080;
constexpr int kAbilityMaxRangeOffset = 0xDC;
constexpr int kMaxWrapDashTiles = 160;
constexpr int kMaxWrapDashers = 8;

using TrampleDashRouteFn = std::uint32_t*(__fastcall*)(void* ability, std::uint32_t* out, std::uint64_t from,
                                                        std::uint64_t target, std::uint64_t direction);
using TrampleDashEndTileFn = std::uint64_t*(__fastcall*)(void* ability, std::uint64_t* out, std::uint64_t from,
                                                          std::uint64_t direction, int range);
TrampleDashRouteFn g_original_trample_dash_route = nullptr;
TrampleDashEndTileFn g_trample_dash_end_tile = nullptr;

struct WrapDasher {
    void* unit;
    void* battle;
    BoardPosition dir;
};
WrapDasher g_wrap_dashers[kMaxWrapDashers] = {};
int g_wrap_dasher_next = 0;
volatile LONG g_logged_wrap_dash_route = 0;

void NoteWrapDasher(void* unit, const BoardPosition& dir) {
    void* battle = ReadBattleKey(unit);
    for (WrapDasher& dasher : g_wrap_dashers) {
        if (dasher.unit == unit && dasher.battle == battle) {
            dasher.dir = dir;
            return;
        }
    }
    g_wrap_dashers[g_wrap_dasher_next] = {unit, battle, dir};
    g_wrap_dasher_next = (g_wrap_dasher_next + 1) % kMaxWrapDashers;
}

bool WrapDashStep(void* character, const BoardPosition& from, const BoardPosition& to, BoardPosition* dir) {
    const int dx = from.x > to.x ? from.x - to.x : to.x - from.x;
    const int dy = from.y > to.y ? from.y - to.y : to.y - from.y;
    if (!character || (dx <= 1 && dy <= 1)) {
        return false;
    }
    void* battle = ReadBattleKey(character);
    for (const WrapDasher& dasher : g_wrap_dashers) {
        if (dasher.unit == character && dasher.battle == battle) {
            if (dir) {
                *dir = dasher.dir;
            }
            return true;
        }
    }
    return false;
}

std::uint32_t* __fastcall Hook_TrampleDashRoute(void* ability, std::uint32_t* out, std::uint64_t from,
                                                std::uint64_t target, std::uint64_t direction) {
    std::uint32_t* result = g_original_trample_dash_route
                                ? g_original_trample_dash_route(ability, out, from, target, direction)
                                : out;
    const AbilityKeywordInfo* info = ability ? AbilityKeywords(ability) : nullptr;
    if (!info || !info->wrap_dash || !g_trample_dash_end_tile || !g_custom_vector_assign || !out ||
        !IsReadableAddress(out, 0x10)) {
        return result;
    }
    void* caster = AbilityCaster(ability);
    void* tactics = caster ? FindCharacterTacticsObject(caster) : nullptr;
    BoardPosition start{};
    BoardPosition dir{};
    BoardPosition anchor{};
    int min_x = 0, min_y = 0, max_x = 0, max_y = 0, width = 0, height = 0;
    if (!tactics || !ReadBoardPosition(from, &start) || !ReadBoardPosition(direction, &dir) ||
        (dir.x == 0 && dir.y == 0) || dir.x < -1 || dir.x > 1 || dir.y < -1 || dir.y > 1 ||
        !ReadTacticsPosition(tactics, &anchor) ||
        !ReadUnitFootprint(caster, &min_x, &min_y, &max_x, &max_y, &width, &height)) {
        return result;
    }
    const int lo_x = anchor.x - min_x;
    const int hi_x = width - 1 - (max_x - anchor.x);
    const int lo_y = anchor.y - min_y;
    const int hi_y = height - 1 - (max_y - anchor.y);
    int range = kMaxWrapDashTiles - 1;
    if (IsReadableAddress(static_cast<char*>(ability) + kAbilityMaxRangeOffset, sizeof(int))) {
        const int max_range = *reinterpret_cast<const int*>(static_cast<char*>(ability) + kAbilityMaxRangeOffset);
        range = max_range < range ? max_range : range;
    }
    if (hi_x - lo_x < 1 || hi_y - lo_y < 1 || range < 1 || start.x < lo_x || start.x > hi_x || start.y < lo_y ||
        start.y > hi_y) {
        return result;
    }
    static std::uint64_t tiles[kMaxWrapDashTiles];
    std::uint32_t vector[4] = {static_cast<std::uint32_t>(kMaxWrapDashTiles), 0, 0, 0};
    *reinterpret_cast<std::uint64_t**>(vector + 2) = tiles;
    tiles[vector[1]++] = PackBoardPosition(start);
    BoardPosition at = start;
    bool wrapped = false;
    for (int step = 1; step <= range && vector[1] < kMaxWrapDashTiles; ++step) {
        BoardPosition next{at.x + dir.x, at.y + dir.y};
        const bool off = next.x > hi_x || next.x < lo_x || next.y > hi_y || next.y < lo_y;
        if (off && wrapped) {
            break;
        }
        if (next.x > hi_x) next.x = lo_x;
        if (next.x < lo_x) next.x = hi_x;
        if (next.y > hi_y) next.y = lo_y;
        if (next.y < lo_y) next.y = hi_y;
        std::uint64_t end = 0;
        const BoardPosition before{next.x - dir.x, next.y - dir.y};
        g_trample_dash_end_tile(ability, &end, PackBoardPosition(before), direction, 1);
        if (end != PackBoardPosition(next)) {
            break;
        }
        tiles[vector[1]++] = PackBoardPosition(next);
        wrapped = wrapped || off;
        at = next;
    }
    if (!wrapped) {
        return result;
    }
    g_custom_vector_assign(out, vector);
    NoteWrapDasher(caster, dir);
    LogOnce(&g_logged_wrap_dash_route, kOwner, "wrap_dash: a dash route goes round through the board edge");
    return result;
}
