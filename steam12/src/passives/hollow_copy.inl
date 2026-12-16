constexpr int kMaxHollowRules = 2;
char g_hollow_passive[kMaxHollowRules][kIdBufSize] = {};
int g_hollow_percent[kMaxHollowRules][2] = {};
char g_hollow_skip_prefix[kMaxHollowRules][32] = {};
int g_hollow_count = 0;
void* g_hollow_owner = nullptr;
int g_hollow_percent_now = 100;
bool g_hollow_reentry = false;
volatile LONG g_logged_hollow = 0;

int FindHollowRule(void* caster, const void* ability, int* level_out) {
    if (!caster || !CharacterHasLiteralTag(caster, "bug")) {
        return -1;
    }
    for (int i = 0; i < g_hollow_count; ++i) {
        int own_level = 0;
        if (CharacterHasPassive(caster, g_hollow_passive[i], &own_level)) {
            continue;
        }
        const int board_level = PassiveOnBoardLevel(caster, g_hollow_passive[i]);
        if (board_level <= 0) {
            continue;
        }
        if (g_hollow_skip_prefix[i][0]) {
            const void* ability_gon = *reinterpret_cast<const void* const*>(
                static_cast<const char*>(ability) + 0x28);
            char id[kIdBufSize] = {};
            if (ability_gon &&
                IsReadableAddress(static_cast<const char*>(ability_gon) + 0x88,
                                  sizeof(GameString)) &&
                StdStringReadValue(static_cast<const char*>(ability_gon) + 0x88,
                                   id, sizeof(id))) {
                const SIZE_T prefix_length = StringLength(g_hollow_skip_prefix[i]);
                if (MemoryEquals(id, g_hollow_skip_prefix[i], prefix_length)) {
                    return -1;
                }
            }
        }
        *level_out = board_level;
        return i;
    }
    return -1;
}

void ApplyHollowCopies(AbilityApplyAtTileFn original, void* ability,
                       void* caster, std::uint64_t tile, std::uint64_t source,
                       bool flag, int rule, int level) {
    int width = 0;
    int height = 0;
    BoardPosition here;
    BoardPosition bug;
    if (!ReadTacticsGridSize(caster, &width, &height) || width <= 0 ||
        height <= 0 || !ReadBoardPosition(tile, &here) ||
        !ReadTacticsPosition(FindCharacterTacticsObject(caster), &bug)) {
        return;
    }
    const int dx = here.x - bug.x;
    const int dy = here.y - bug.y;
    if (dx == 0 && dy == 0) {
        return;
    }
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;
    const int side_x = adx >= ady ? 0 : 1;
    const int side_y = adx >= ady ? 1 : 0;
    const int sides = level >= 2 ? 2 : 1;
    for (int n = 0; n < sides; ++n) {
        const int sign = n == 0 ? 1 : -1;
        const BoardPosition copy = {here.x + side_x * sign, here.y + side_y * sign};
        if (copy.x < 0 || copy.y < 0 || copy.x >= width || copy.y >= height) {
            continue;
        }
        g_hollow_reentry = true;
        g_hollow_owner = caster;
        g_hollow_percent_now = g_hollow_percent[rule][level >= 2 ? 1 : 0];
        LogOnce(&g_logged_hollow, kOwner,
                "hollow_copy: applied a sideways copy of a bug's ability");
        original(ability, PackBoardPosition(copy), source, flag);
        g_hollow_owner = nullptr;
        g_hollow_reentry = false;
    }
}
