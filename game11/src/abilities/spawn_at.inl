volatile LONG g_logged_spawn_off_board = 0;

struct SpawnExprVars {
    int x, y, w, h, fx, fy, tx, ty;
};

struct SpawnExprParser {
    const char* p;
    const SpawnExprVars* vars;
    bool ok;
    int depth;
};

void SpawnExprSkip(SpawnExprParser& e) {
    while (*e.p == ' ') {
        ++e.p;
    }
}

int SpawnExprSum(SpawnExprParser& e);

int SpawnExprAtom(SpawnExprParser& e) {
    SpawnExprSkip(e);
    if (++e.depth > 24) {
        e.ok = false;
        return 0;
    }
    int value = 0;
    const char c = *e.p;
    if (c == '(') {
        ++e.p;
        value = SpawnExprSum(e);
        SpawnExprSkip(e);
        if (*e.p != ')') {
            e.ok = false;
        } else {
            ++e.p;
        }
    } else if (c == '-') {
        ++e.p;
        value = -SpawnExprAtom(e);
    } else if (c == '+') {
        ++e.p;
        value = SpawnExprAtom(e);
    } else if (c >= '0' && c <= '9') {
        while (*e.p >= '0' && *e.p <= '9') {
            value = value * 10 + (*e.p - '0');
            if (value > 100000) {
                e.ok = false;
                value = 100000;
            }
            ++e.p;
        }
    } else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
        char name[8];
        int length = 0;
        while (((*e.p >= 'a' && *e.p <= 'z') || (*e.p >= 'A' && *e.p <= 'Z')) &&
               length < 7) {
            name[length++] = *e.p++;
        }
        name[length] = 0;
        SpawnExprSkip(e);
        if (*e.p == '(') {
            ++e.p;
            const int first = SpawnExprSum(e);
            SpawnExprSkip(e);
            int second = 0;
            const bool two_args = (*e.p == ',');
            if (two_args) {
                ++e.p;
                second = SpawnExprSum(e);
                SpawnExprSkip(e);
            }
            if (*e.p != ')') {
                e.ok = false;
            } else {
                ++e.p;
            }
            if (TextEquals(name, "min") && two_args) {
                value = first < second ? first : second;
            } else if (TextEquals(name, "max") && two_args) {
                value = first > second ? first : second;
            } else if (TextEquals(name, "abs") && !two_args) {
                value = first < 0 ? -first : first;
            } else {
                e.ok = false;
            }
        } else if (TextEquals(name, "x")) {
            value = e.vars->x;
        } else if (TextEquals(name, "y")) {
            value = e.vars->y;
        } else if (TextEquals(name, "w")) {
            value = e.vars->w;
        } else if (TextEquals(name, "h")) {
            value = e.vars->h;
        } else if (TextEquals(name, "fx")) {
            value = e.vars->fx;
        } else if (TextEquals(name, "fy")) {
            value = e.vars->fy;
        } else if (TextEquals(name, "tx")) {
            value = e.vars->tx;
        } else if (TextEquals(name, "ty")) {
            value = e.vars->ty;
        } else {
            e.ok = false;
        }
    } else {
        e.ok = false;
    }
    --e.depth;
    return value;
}

int SpawnExprProduct(SpawnExprParser& e) {
    int value = SpawnExprAtom(e);
    for (;;) {
        SpawnExprSkip(e);
        const char op = *e.p;
        if (op != '*' && op != '/' && op != '%') {
            return value;
        }
        ++e.p;
        const int right = SpawnExprAtom(e);
        if (op == '*') {
            value = value * right;
        } else if (right == 0) {
            e.ok = false;
        } else {
            value = op == '/' ? value / right : value % right;
        }
        if (value > 1000000 || value < -1000000) {
            e.ok = false;
            value = 0;
        }
    }
}

int SpawnExprSum(SpawnExprParser& e) {
    int value = SpawnExprProduct(e);
    for (;;) {
        SpawnExprSkip(e);
        const char op = *e.p;
        if (op != '+' && op != '-') {
            return value;
        }
        ++e.p;
        const int right = SpawnExprProduct(e);
        value = op == '+' ? value + right : value - right;
    }
}

bool EvaluateSpawnExpression(const char* text, const SpawnExprVars& vars,
                             int* result) {
    SpawnExprParser e = {text, &vars, true, 0};
    const int value = SpawnExprSum(e);
    SpawnExprSkip(e);
    if (!e.ok || *e.p != 0) {
        return false;
    }
    *result = value;
    return true;
}

struct PendingRelativeSpawn {
    void* owner;
    ULONGLONG tick;
    char expr_x[96];
    char expr_y[96];
    char object[kIdBufSize];
    bool overlap;
    bool skip_occupied;
};

constexpr int kMaxPendingRelativeSpawns = 12;
constexpr ULONGLONG kRelativeSpawnArmMs = 10000;
PendingRelativeSpawn g_pending_spawns[kMaxPendingRelativeSpawns] = {};
int g_pending_spawn_count = 0;
volatile LONG g_logged_spawn_expired = 0;
volatile LONG g_logged_spawn_other_unit = 0;
volatile LONG g_logged_spawn_no_data = 0;

const void* BulletUnitData(void* character);
bool UnitIsNamed(void* unit, const char* name);

bool ReadSpawnExpression(const void* gon, const char* key, char* out) {
    char raw[100];
    out[0] = 0;
    if (!ReadGonFieldString(gon, key, raw, sizeof(raw))) {
        return false;
    }
    const char* start = raw;
    SIZE_T length = StringLength(raw);
    if (length >= 2 && raw[0] == '"' && raw[length - 1] == '"') {
        ++start;
        length -= 2;
    }
    if (length == 0 || length >= 96) {
        return false;
    }
    MemoryCopyBytes(out, start, length);
    out[length] = 0;
    return true;
}

bool ArmRelativeSpawn(const void* ability) {
    if (!ability || !AbilityKeywords(ability)->spawn_expr) {
        return false;
    }
    if (!IsReadableAddress(static_cast<const char*>(ability) + 0x10,
                           sizeof(void*)) ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon) {
        return false;
    }
    PendingRelativeSpawn armed = {};
    const bool has_x = ReadSpawnExpression(REAT::FieldHome(gon, "spawn", "spawn_at_x"), "spawn_at_x", armed.expr_x);
    const bool has_y = ReadSpawnExpression(REAT::FieldHome(gon, "spawn", "spawn_at_y"), "spawn_at_y", armed.expr_y);
    if (!has_x && !has_y) {
        return false;
    }
    armed.owner = *reinterpret_cast<void* const*>(
        static_cast<const char*>(ability) + 0x10);
    armed.tick = GetTickCount64();
    armed.overlap = ReadGonBool(gon, "spawn_overlap", false);
    armed.skip_occupied = ReadGonBool(gon, "spawn_skip_occupied", false);
    const void* spawn = GonFieldNode(gon, "spawn");
    if (GonNodeType(spawn) != 3 ||
        !ReadGonFieldString(spawn, "object", armed.object, sizeof(armed.object))) {
        armed.object[0] = 0;
    }
    int slot = -1;
    for (int i = 0; i < kMaxPendingRelativeSpawns; ++i) {
        if (!g_pending_spawns[i].tick) {
            slot = i;
            break;
        }
        if (slot < 0 || g_pending_spawns[i].tick < g_pending_spawns[slot].tick) {
            slot = i;
        }
    }
    if (!g_pending_spawns[slot].tick) {
        ++g_pending_spawn_count;
    }
    g_pending_spawns[slot] = armed;
    return true;
}

void ArmFixedSpawn(void* owner, const char* object, const BoardPosition& tile, bool overlap) {
    if (!owner || !object || !object[0]) {
        return;
    }
    PendingRelativeSpawn armed = {};
    wsprintfA(armed.expr_x, "%d", tile.x);
    wsprintfA(armed.expr_y, "%d", tile.y);
    armed.owner = owner;
    armed.tick = GetTickCount64();
    armed.overlap = overlap;
    armed.skip_occupied = !overlap;
    lstrcpynA(armed.object, object, sizeof(armed.object));
    int slot = -1;
    for (int i = 0; i < kMaxPendingRelativeSpawns; ++i) {
        if (!g_pending_spawns[i].tick) {
            slot = i;
            break;
        }
        if (slot < 0 || g_pending_spawns[i].tick < g_pending_spawns[slot].tick) {
            slot = i;
        }
    }
    if (!g_pending_spawns[slot].tick) {
        ++g_pending_spawn_count;
    }
    g_pending_spawns[slot] = armed;
}

bool TakePendingRelativeSpawn(void* placed, PendingRelativeSpawn* taken) {
    if (g_pending_spawn_count <= 0 || !placed || !taken) {
        return false;
    }
    const ULONGLONG now = GetTickCount64();
    const bool has_data = GonNodeType(BulletUnitData(placed)) == 3;
    if (!has_data) {
        LogOnce(&g_logged_spawn_no_data, kOwner,
                "relative spawn: a placed unit had no readable data, matched by order");
    }
    int best = -1;
    bool other_unit = false;
    for (int i = 0; i < kMaxPendingRelativeSpawns; ++i) {
        PendingRelativeSpawn& pending = g_pending_spawns[i];
        if (!pending.tick) {
            continue;
        }
        if (now - pending.tick > kRelativeSpawnArmMs) {
            pending = {};
            --g_pending_spawn_count;
            LogOnce(&g_logged_spawn_expired, kOwner,
                    "relative spawn: nothing was placed in time, arm dropped");
            continue;
        }
        if (placed == pending.owner) {
            continue;
        }
        if (pending.object[0] && has_data && !UnitIsNamed(placed, pending.object)) {
            other_unit = true;
            continue;
        }
        if (best < 0 || pending.tick >= g_pending_spawns[best].tick) {
            best = i;
        }
    }
    if (best < 0) {
        if (other_unit) {
            LogOnce(&g_logged_spawn_other_unit, kOwner,
                    "relative spawn: another kind of unit was placed first, left alone");
        }
        return false;
    }
    *taken = g_pending_spawns[best];
    g_pending_spawns[best] = {};
    --g_pending_spawn_count;
    return true;
}

bool ComputeRelativeSpawnPosition(const PendingRelativeSpawn& spawn,
                                  const BoardPosition& owner_position,
                                  std::uint64_t normal_position,
                                  BoardPosition* destination) {
    void* owner_character = spawn.owner;
    BoardPosition normal;
    if (!ReadBoardPosition(normal_position, &normal)) {
        return false;
    }
    SpawnExprVars vars = {owner_position.x, owner_position.y, 10, 10, 0, 0,
                          normal.x, normal.y};
    int width = 0;
    int height = 0;
    if (ReadTacticsGridSize(owner_character, &width, &height) && width > 0 &&
        width <= 64 && height > 0 && height <= 64) {
        vars.w = width;
        vars.h = height;
    }
    void* owner_object = FindCharacterTacticsObject(owner_character);
    int facing_x = 0;
    int facing_y = 0;
    if (owner_object &&
        ReadTacticsObjectFacingVector(owner_object, &facing_x, &facing_y)) {
        const int abs_x = facing_x < 0 ? -facing_x : facing_x;
        const int abs_y = facing_y < 0 ? -facing_y : facing_y;
        if (abs_x >= abs_y) {
            vars.fx = facing_x < 0 ? -1 : (facing_x > 0 ? 1 : 0);
        } else {
            vars.fy = facing_y < 0 ? -1 : 1;
        }
    }
    BoardPosition result = normal;
    if (spawn.expr_x[0] &&
        !EvaluateSpawnExpression(spawn.expr_x, vars, &result.x)) {
        Log(kOwner, "spawn_at_x is not a valid expression; spawn left in place");
        return false;
    }
    if (spawn.expr_y[0] &&
        !EvaluateSpawnExpression(spawn.expr_y, vars, &result.y)) {
        Log(kOwner, "spawn_at_y is not a valid expression; spawn left in place");
        return false;
    }
    if (result.x < 0 || result.y < 0 || result.x >= vars.w ||
        result.y >= vars.h) {
        LogOnce(&g_logged_spawn_off_board, kOwner,
                "spawn_at expression landed off the board; spawn left in place");
        return false;
    }
    *destination = result;
    return true;
}
