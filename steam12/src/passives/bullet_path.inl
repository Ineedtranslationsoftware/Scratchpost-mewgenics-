constexpr int kMaxBulletRules = 16;
constexpr int kMaxBulletPathTokens = 96;
constexpr int kMaxBullets = 160;
constexpr int kMaxBulletSpeed = 16;
constexpr int kMaxBulletMoveSteps = 32;
constexpr int kMaxBulletPathTiles = 256;
constexpr int kMaxBulletHits = 4;
constexpr int kBulletFacingAway = 0;
constexpr int kBulletFacingOwner = 1;
constexpr int kBulletFacingRandom = 2;
constexpr int kBulletFacingFixed = 3;
const BoardPosition kBulletDirs[8] = {{1, 0},  {1, 1},   {0, 1},  {-1, 1},
                                      {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};

struct BulletRule {
    char tag[kIdBufSize];
    char owner_tag[kIdBufSize];
    char tokens[kMaxBulletPathTokens];
    int token_count;
    int speed;
    int facing;
    int fixed_dir;
    int turn;
    int life;
};
BulletRule g_bullet_rules[kMaxBulletRules] = {};
int g_bullet_rule_count = 0;

struct Bullet {
    void* character;
    std::uint64_t generation;
    const void* data;
    void* battle;
    void* owner;
    std::uint64_t owner_generation;
    const void* owner_data;
    int rule;
    int dir;
    int step;
    int moves;
    void* hit[kMaxBulletHits];
    int hit_count;
};
Bullet g_bullets[kMaxBullets] = {};

struct BulletMoveStep {
    void* owner;
    std::uint64_t owner_generation;
    int move;
};
BulletMoveStep g_bullet_move_steps[kMaxBulletMoveSteps] = {};
int g_bullet_move_step_next = 0;
std::uint64_t g_bullet_seed = 0;
volatile LONG g_bullet_logs = 0;
volatile LONG g_bullet_new_logs = 0;

void BulletLog(const char* text) {
    if (g_log && InterlockedIncrement(&g_bullet_logs) <= 160) {
        Log(kOwner, text);
    }
}

int BulletDirIndex(int dx, int dy) {
    dx = dx > 0 ? 1 : dx < 0 ? -1 : 0;
    dy = dy > 0 ? 1 : dy < 0 ? -1 : 0;
    for (int i = 0; i < 8; ++i) {
        if (kBulletDirs[i].x == dx && kBulletDirs[i].y == dy) {
            return i;
        }
    }
    return 0;
}

int ParseBulletPath(const char* text, char* out, int capacity) {
    int count = 0;
    int repeat = 0;
    for (const char* c = text; c && *c; ++c) {
        if (*c >= '0' && *c <= '9') {
            repeat = repeat * 10 + (*c - '0');
            if (repeat > 64) repeat = 64;
            continue;
        }
        if (*c == 'F' || *c == 'W' || *c == 'L' || *c == 'R' || *c == 'l' ||
            *c == 'r' || *c == 'B') {
            const int n = repeat > 0 ? repeat : 1;
            for (int i = 0; i < n && count < capacity; ++i) {
                out[count++] = *c;
            }
        }
        repeat = 0;
    }
    return count;
}

void SetupBulletPaths(std::uintptr_t game_base) {
    g_bullet_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_bullet_rule_count < kMaxBulletRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "bullet_path") || !rule.passive[0]) {
            continue;
        }
        BulletRule& b = g_bullet_rules[g_bullet_rule_count];
        b = {};
        CopyRuleText(b.tag, sizeof(b.tag), rule.passive);
        char text[160] = {};
        if (!GetRuleArg(rule.args, "path", text, sizeof(text)) || !text[0]) {
            CopyRuleText(text, sizeof(text), "F");
        }
        b.token_count = ParseBulletPath(text, b.tokens, kMaxBulletPathTokens);
        if (b.token_count == 0) {
            b.tokens[0] = 'F';
            b.token_count = 1;
        }
        b.speed = RuleArgInt(rule.args, "speed", 1);
        if (b.speed < 0) b.speed = 0;
        if (b.speed > kMaxBulletSpeed) b.speed = kMaxBulletSpeed;
        b.turn = RuleArgInt(rule.args, "turn", 0);
        b.life = RuleArgInt(rule.args, "life", 0);
        b.facing = kBulletFacingAway;
        if (GetRuleArg(rule.args, "facing", text, sizeof(text)) && text[0]) {
            if (TextEquals(text, "owner")) {
                b.facing = kBulletFacingOwner;
            } else if (TextEquals(text, "random")) {
                b.facing = kBulletFacingRandom;
            } else if (!TextEquals(text, "away")) {
                const char* p = text;
                int x = 0, y = 0;
                if (ParseSignedInteger(&p, &x) && *p == ',' && (++p, ParseSignedInteger(&p, &y)) &&
                    (x || y)) {
                    b.facing = kBulletFacingFixed;
                    b.fixed_dir = BulletDirIndex(x, y);
                }
            }
        }
        if (GetRuleArg(rule.args, "owner", text, sizeof(text))) {
            CopyRuleText(b.owner_tag, sizeof(b.owner_tag), text);
        }
        ++g_bullet_rule_count;
    }
    if (g_bullet_rule_count == 0) {
        return;
    }
    if (!g_character_face &&
        PrologueMatches(game_base, kCharacterFaceRva, kExpectedCharacterFacePrologue,
                        sizeof(kExpectedCharacterFacePrologue))) {
        g_character_face = reinterpret_cast<CharacterFaceFn>(game_base + kCharacterFaceRva);
    }
    char text[96];
    wsprintfA(text, "bullet_path ready: %d rule(s)", g_bullet_rule_count);
    Log(kOwner, text);
}

volatile LONG g_logged_bullet_tag_scan = 0;

const void* BulletUnitData(void* character) {
    const char* field = static_cast<const char*>(character) + kCharacterGonOffset;
    if (!character || !IsReadableAddress(field, sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<const void* const*>(field);
}

bool BulletPropertiesHaveTag(const void* properties, const char* tag) {
    if (GonNodeType(properties) != 3) {
        return false;
    }
    const void* hidden = GonFieldNode(properties, "hidden_tag");
    const void* tags = GonFieldNode(properties, "tag");
    return (GonNodeType(hidden) != 0 && GonListHasText(hidden, tag) == 1) ||
           (GonNodeType(tags) != 0 && GonListHasText(tags, tag) == 1);
}

const void* BulletParentData(const void* gon) {
    const char* const* table = reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    char parent[kIdBufSize] = {};
    if (!ReadGonFieldString(gon, "variant_of", parent, sizeof(parent)) || !parent[0] ||
        !IsReadableAddress(table, sizeof(void*)) || !*table) {
        return nullptr;
    }
    return GonFieldNode(*table + 0x38, parent);
}

int BulletRuleFor(void* character) {
    if (!character || g_bullet_rule_count == 0) {
        return -1;
    }
    const void* gon = BulletUnitData(character);
    if (GonNodeType(gon) != 3) {
        LogOnce(&g_logged_bullet_tag_scan, kOwner,
                "bullet_path: a unit without readable data; its tags were scanned");
        for (int i = 0; i < g_bullet_rule_count; ++i) {
            if (CharacterHasStrictTag(character, g_bullet_rules[i].tag)) {
                return i;
            }
        }
        return -1;
    }
    for (int depth = 0; depth < 4 && GonNodeType(gon) == 3; ++depth) {
        const void* properties = GonFieldNode(gon, "properties");
        for (int i = 0; i < g_bullet_rule_count; ++i) {
            if (BulletPropertiesHaveTag(properties, g_bullet_rules[i].tag)) {
                return i;
            }
        }
        gon = BulletParentData(gon);
    }
    return -1;
}

struct BulletTagMemo {
    const void* gon;
    void* battle;
    unsigned hash;
    bool result;
};
constexpr unsigned kBulletTagMemoSize = 256;
BulletTagMemo g_bullet_tag_memo[kBulletTagMemoSize] = {};

bool BulletUnitHasTag(void* character, const char* tag) {
    const void* gon = BulletUnitData(character);
    if (GonNodeType(gon) != 3) {
        return CharacterHasStrictTag(character, tag);
    }
    BulletTagMemo* memo = nullptr;
    unsigned hash = 2166136261u;
    void* const battle = ReadBattleKey(character);
    if (tag) {
        for (const char* c = tag; *c; ++c) {
            hash = (hash ^ static_cast<unsigned char>(*c)) * 16777619u;
        }
        const unsigned slot =
            (static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(gon) >> 4) * 2654435761u ^ hash) %
            kBulletTagMemoSize;
        memo = &g_bullet_tag_memo[slot];
        if (memo->gon == gon && memo->battle == battle && memo->hash == hash) {
            return memo->result;
        }
    }
    const void* const data = gon;
    bool result = false;
    for (int depth = 0; depth < 4 && GonNodeType(gon) == 3; ++depth) {
        if (BulletPropertiesHaveTag(GonFieldNode(gon, "properties"), tag)) {
            result = true;
            break;
        }
        gon = BulletParentData(gon);
    }
    if (memo) {
        *memo = {data, battle, hash, result};
    }
    return result;
}

bool BulletUnitLive(void* character, std::uint64_t generation) {
    int health = 0;
    return character && CharacterGenerationIs(character, generation) &&
           FindCharacterTacticsObject(character) &&
           ReadAt(character, kCharacterCurrentHealthOffset, &health) && health > 0;
}

bool BulletEntryLive(const Bullet& b) {
    return b.character && b.rule >= 0 && b.rule < g_bullet_rule_count &&
           BulletUnitLive(b.character, b.generation) &&
           ReadBattleKey(b.character) == b.battle && b.data &&
           BulletUnitData(b.character) == b.data;
}

Bullet* FindBullet(void* character) {
    for (Bullet& b : g_bullets) {
        if (b.character == character && BulletEntryLive(b)) {
            return &b;
        }
    }
    return nullptr;
}

bool BulletOwnerValid(const Bullet& b) {
    if (!BulletUnitLive(b.owner, b.owner_generation) || ReadBattleKey(b.owner) != b.battle ||
        BulletUnitData(b.owner) != b.owner_data) {
        return false;
    }
    const BulletRule& r = g_bullet_rules[b.rule];
    return !r.owner_tag[0] || BulletUnitHasTag(b.owner, r.owner_tag);
}

int NextBulletRandom(int below) {
    if (g_bullet_seed == 0) {
        g_bullet_seed = (GetTickCount64() * 0x9E3779B97F4A7C15ULL) | 1;
    }
    std::uint64_t x = g_bullet_seed;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_bullet_seed = x;
    return below > 0 ? static_cast<int>((x >> 33) % static_cast<std::uint64_t>(below)) : 0;
}

void FaceBullet(void* character, int dir) {
    const BoardPosition d = kBulletDirs[dir & 7];
    const BoardPosition face = d.x != 0 ? BoardPosition{d.x, 0} : BoardPosition{0, d.y};
    const std::uint64_t packed = PackBoardPosition(face);
    char* lock = static_cast<char*>(character) + kCharacterLockOrientationOffset;
    if (!IsWritableAddress(lock, sizeof(std::uint64_t))) {
        return;
    }
    *reinterpret_cast<std::uint64_t*>(lock) = packed;
    if (g_character_face) {
        g_character_face(character, packed, 0, 0);
    }
}

int BulletStartDir(const BulletRule& r, void* bullet, void* owner) {
    int dir = 0;
    if (r.facing == kBulletFacingFixed) {
        dir = r.fixed_dir;
    } else if (r.facing == kBulletFacingRandom) {
        dir = NextBulletRandom(8);
    } else if (r.facing == kBulletFacingOwner) {
        int x = 0, y = 0;
        if (ReadTacticsObjectFacingVector(FindCharacterTacticsObject(owner), &x, &y)) {
            dir = BulletDirIndex(x, y);
        }
    } else {
        int min_x = 0, min_y = 0, max_x = 0, max_y = 0, w = 0, h = 0;
        BoardPosition at;
        if (ReadUnitFootprint(owner, &min_x, &min_y, &max_x, &max_y, &w, &h) &&
            ReadTacticsPosition(FindCharacterTacticsObject(bullet), &at)) {
            const double dx = at.x - (min_x + max_x) / 2.0;
            const double dy = at.y - (min_y + max_y) / 2.0;
            if (dx != 0.0 || dy != 0.0) {
                double eighths = std::atan2(dy, dx) / (3.14159265358979323846 / 4.0);
                int k = static_cast<int>(eighths >= 0 ? eighths + 0.5 : eighths - 0.5);
                dir = ((k % 8) + 8) % 8;
            }
        }
    }
    return (((dir + r.turn) % 8) + 8) % 8;
}

Bullet* RegisterBullet(void* character, int rule, void* owner, bool picked_up) {
    Bullet* slot = nullptr;
    for (Bullet& b : g_bullets) {
        if (!BulletEntryLive(b)) {
            slot = &b;
            break;
        }
    }
    if (!slot) {
        BulletLog("bullet_path: too many bullets on the board; this one stays still");
        return nullptr;
    }
    Bullet b = {};
    b.character = character;
    b.data = BulletUnitData(character);
    b.battle = ReadBattleKey(character);
    b.owner = owner;
    b.owner_data = BulletUnitData(owner);
    b.rule = rule;
    if (!b.data || !ReadCharacterGeneration(character, &b.generation) ||
        !ReadCharacterGeneration(owner, &b.owner_generation)) {
        BulletLog("bullet_path: a bullet could not be registered (no data or stamp)");
        return nullptr;
    }
    b.dir = BulletStartDir(g_bullet_rules[rule], character, owner);
    *slot = b;
    FaceBullet(character, b.dir);
    if (g_log && InterlockedIncrement(&g_bullet_new_logs) <= 64) {
        char name[64] = {};
        StdStringReadValue(static_cast<const char*>(character) + 0x248, name, sizeof(name));
        BoardPosition at = {};
        ReadTacticsPosition(FindCharacterTacticsObject(character), &at);
        char text[220];
        wsprintfA(text, "bullet_path: %s %s at %d,%d (rule %d, direction %d,%d)",
                  name[0] ? name : "?", picked_up ? "picked up as a bullet" : "is a bullet",
                  at.x, at.y, rule, kBulletDirs[b.dir].x, kBulletDirs[b.dir].y);
        Log(kOwner, text);
    }
    return slot;
}

void BulletHitTile(Bullet& b, const BoardPosition& tile);

struct BulletSpawnHit {
    void* character;
    std::uint64_t generation;
};
constexpr int kMaxBulletSpawnHits = 32;
BulletSpawnHit g_bullet_spawn_hits[kMaxBulletSpawnHits] = {};
int g_bullet_spawn_hit_next = 0;

void RunBulletSpawnHit(std::uintptr_t payload) {
    BulletSpawnHit& h = g_bullet_spawn_hits[payload % kMaxBulletSpawnHits];
    void* character = h.character;
    const std::uint64_t generation = h.generation;
    h = {};
    Bullet* b = character ? FindBullet(character) : nullptr;
    BoardPosition at;
    if (!b || b->generation != generation || !BulletOwnerValid(*b) ||
        !ReadTacticsPosition(FindCharacterTacticsObject(character), &at)) {
        return;
    }
    BulletHitTile(*b, at);
}

void QueueBulletSpawnHit(const Bullet& b) {
    const int slot = g_bullet_spawn_hit_next;
    g_bullet_spawn_hit_next = (slot + 1) % kMaxBulletSpawnHits;
    g_bullet_spawn_hits[slot] = {b.character, b.generation};
    if (!QueueGameCallback(b.owner, &RunBulletSpawnHit, static_cast<std::uintptr_t>(slot))) {
        g_bullet_spawn_hits[slot] = {};
    }
}

void BulletAfterPlace(void* character) {
    if (g_bullet_rule_count == 0 || !character) {
        return;
    }
    const int rule = BulletRuleFor(character);
    if (rule < 0) {
        return;
    }
    if (FindBullet(character)) {
        return;
    }
    for (Bullet& b : g_bullets) {
        if (b.character == character) {
            b = {};
        }
    }
    void* owner = g_current_turn_character;
    const BulletRule& r = g_bullet_rules[rule];
    if (!owner || owner == character || (r.owner_tag[0] && !BulletUnitHasTag(owner, r.owner_tag))) {
        return;
    }
    if (Bullet* b = RegisterBullet(character, rule, owner, false)) {
        QueueBulletSpawnHit(*b);
    }
}

void PopBullet(Bullet& b, const char* why) {
    void* character = b.character;
    const bool live = BulletEntryLive(b);
    b = {};
    if (!live) {
        return;
    }
    DispatchVanillaEffect(character, "Die", 1, character);
    char text[120];
    wsprintfA(text, "bullet_path: a bullet vanished (%s)", why);
    BulletLog(text);
}

char NextBulletMove(const BulletRule& r, int* dir, int* step) {
    for (int guard = 0; guard <= r.token_count; ++guard) {
        const char token = r.tokens[*step];
        *step = (*step + 1) % r.token_count;
        if (token == 'L') { *dir = (*dir + 6) % 8; continue; }
        if (token == 'R') { *dir = (*dir + 2) % 8; continue; }
        if (token == 'l') { *dir = (*dir + 7) % 8; continue; }
        if (token == 'r') { *dir = (*dir + 1) % 8; continue; }
        if (token == 'B') { *dir = (*dir + 4) % 8; continue; }
        return token;
    }
    return 'W';
}

void BulletHitTile(Bullet& b, const BoardPosition& tile);

void StepBullet(Bullet& b) {
    if (!BulletEntryLive(b)) {
        b = {};
        return;
    }
    const BulletRule& r = g_bullet_rules[b.rule];
    const char token = NextBulletMove(r, &b.dir, &b.step);
    if (token == 'F') {
        void* tactics = FindCharacterTacticsObject(b.character);
        BoardPosition at;
        int width = 0, height = 0;
        if (!tactics || !ReadTacticsPosition(tactics, &at) ||
            !ReadTacticsGridSize(b.character, &width, &height)) {
            b = {};
            return;
        }
        const BoardPosition next = {at.x + kBulletDirs[b.dir].x, at.y + kBulletDirs[b.dir].y};
        if (next.x < 0 || next.y < 0 || next.x >= width || next.y >= height) {
            PopBullet(b, "left the board");
            return;
        }
        MoveWithMirrorSlide(tactics, next);
        FaceBullet(b.character, b.dir);
        BulletHitTile(b, next);
    }
    ++b.moves;
    if (r.life > 0 && b.moves >= r.life) {
        PopBullet(b, "life over");
    }
}

void RunBulletMoveStep(std::uintptr_t payload) {
    BulletMoveStep& s = g_bullet_move_steps[payload % kMaxBulletMoveSteps];
    void* owner = s.owner;
    const std::uint64_t generation = s.owner_generation;
    const int move = s.move;
    s = {};
    if (!owner || !BulletUnitLive(owner, generation)) {
        return;
    }
    for (Bullet& b : g_bullets) {
        if (b.owner == owner && b.owner_generation == generation && BulletEntryLive(b) &&
            g_bullet_rules[b.rule].speed >= move && BulletOwnerValid(b)) {
            StepBullet(b);
        }
    }
}

void BulletsTurnBegin(void* character) {
    if (g_bullet_rule_count == 0 || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    for (Bullet& b : g_bullets) {
        if (!b.character) {
            continue;
        }
        if (b.battle != battle || !BulletEntryLive(b)) {
            b = {};
            continue;
        }
        if (!BulletOwnerValid(b)) {
            PopBullet(b, "its owner is gone");
        }
    }
    bool can_own = false;
    for (int i = 0; i < g_bullet_rule_count; ++i) {
        can_own = can_own || (g_bullet_rules[i].owner_tag[0] &&
                              BulletUnitHasTag(character, g_bullet_rules[i].owner_tag));
    }
    if (can_own) {
        constexpr int kMaxUnits = 256;
        static void* units[kMaxUnits];
        const int n = CollectBoardUnits(character, units, kMaxUnits);
        for (int i = 0; i < n; ++i) {
            const int rule = BulletRuleFor(units[i]);
            if (rule < 0 || !g_bullet_rules[rule].owner_tag[0] ||
                !BulletUnitHasTag(character, g_bullet_rules[rule].owner_tag) ||
                FindBullet(units[i])) {
                continue;
            }
            for (Bullet& b : g_bullets) {
                if (b.character == units[i]) {
                    b = {};
                }
            }
            RegisterBullet(units[i], rule, character, true);
        }
    }
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(character, &generation)) {
        return;
    }
    int moves = 0;
    for (Bullet& b : g_bullets) {
        if (b.owner != character || b.owner_generation != generation || !BulletEntryLive(b)) {
            continue;
        }
        b.hit_count = 0;
        if (g_bullet_rules[b.rule].speed > moves) {
            moves = g_bullet_rules[b.rule].speed;
        }
    }
    for (int move = 1; move <= moves; ++move) {
        const int slot = g_bullet_move_step_next;
        g_bullet_move_step_next = (slot + 1) % kMaxBulletMoveSteps;
        g_bullet_move_steps[slot] = {character, generation, move};
        if (!QueueGameCallback(character, &RunBulletMoveStep, static_cast<std::uintptr_t>(slot))) {
            RunBulletMoveStep(static_cast<std::uintptr_t>(slot));
        }
    }
}

int BulletPathTiles(void* owner, std::uint64_t* out, int capacity) {
    int count = 0;
    if (!owner || g_bullet_rule_count == 0) {
        return 0;
    }
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(owner, &generation)) {
        return 0;
    }
    for (const Bullet& b : g_bullets) {
        if (b.owner != owner || b.owner_generation != generation || !BulletEntryLive(b)) {
            continue;
        }
        const BulletRule& r = g_bullet_rules[b.rule];
        BoardPosition at;
        int width = 0, height = 0;
        if (!ReadTacticsPosition(FindCharacterTacticsObject(b.character), &at) ||
            !ReadTacticsGridSize(b.character, &width, &height)) {
            continue;
        }
        int dir = b.dir;
        int step = b.step;
        int moves = b.moves;
        for (int move = 0; move < r.speed; ++move) {
            if (r.life > 0 && moves >= r.life) {
                break;
            }
            const char token = NextBulletMove(r, &dir, &step);
            ++moves;
            if (token != 'F') {
                continue;
            }
            at = {at.x + kBulletDirs[dir].x, at.y + kBulletDirs[dir].y};
            if (at.x < 0 || at.y < 0 || at.x >= width || at.y >= height) {
                break;
            }
            const std::uint64_t packed = PackBoardPosition(at);
            bool known = false;
            for (int i = 0; i < count && !known; ++i) {
                known = out[i] == packed;
            }
            if (!known && count < capacity) {
                out[count++] = packed;
            }
        }
    }
    return count;
}

constexpr int kMaxBulletPathAoeStates = 32;
struct BulletPathAoeState {
    void* ability;
    AbilityAoeProviderFn original;
    void** replacement;
};
BulletPathAoeState g_bullet_path_aoe_states[kMaxBulletPathAoeStates] = {};
volatile LONG g_logged_bullet_path_provider = 0;

BulletPathAoeState* FindBulletPathAoeState(const void* ability) {
    for (BulletPathAoeState& state : g_bullet_path_aoe_states) {
        if (state.ability == ability) {
            if (IsReadableAddress(ability, sizeof(void*)) &&
                *reinterpret_cast<void* const* const*>(ability) == state.replacement) {
                return &state;
            }
            state = {};
            return nullptr;
        }
    }
    return nullptr;
}

int LifeTiles(void* owner, std::uint64_t* out, int capacity);
int SceneTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out,
               int capacity);
int BoardRingTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out,
                   int capacity);
int StomachZoneTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out,
                     int capacity);
int WallSwapTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out,
                  int capacity);
int DropTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t* out,
              int capacity);
int CareZoneTiles(void* caster, std::uint64_t* out, int capacity);
int CrackTiles(void* caster, const AbilityKeywordInfo* k, const std::uint32_t* native, std::uint64_t selected,
               std::uint64_t* out, int capacity);
int BlitzTiles(void* caster, const AbilityKeywordInfo* k, std::uint64_t selected, std::uint64_t* out,
               int capacity);
int BlitzEchoTiles(void* caster, std::uint64_t* out, int capacity);
void DrillNoteArea(void* ability, const std::uint32_t* native);
void LosFilterAoe(void* caster, std::uint32_t* result);

int ForecastPreviewTiles(void* caster, std::uint64_t selected, std::uint64_t* tiles, int max);

std::uint32_t* __fastcall Hook_BulletPathAoeProvider(void* ability, std::uint32_t* path,
                                                     std::uint64_t selected,
                                                     std::uint64_t reference) {
    ProfileScope profile_scope(kProfAoeProvider);
    BulletPathAoeState* state = FindBulletPathAoeState(ability);
    AbilityAoeProviderFn original = state ? state->original : nullptr;
    std::uint32_t* result = original ? original(ability, path, selected, reference) : path;
    if (!state || !result || !g_custom_vector_assign ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x10, sizeof(void*)) ||
        !IsWritableAddress(result, sizeof(std::uint32_t) * 4)) {
        return result;
    }
    void* caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    static std::uint64_t tiles[kMaxBulletPathTiles];
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (keywords->drill_image[0]) {
        DrillNoteArea(ability, result);
        return result;
    }
    if (keywords->forecast_place) {
        const int ring = ForecastPreviewTiles(caster, selected, tiles, kMaxBulletPathTiles);
        if (ring < 0) {
            return result;
        }
        std::uint32_t vector[4] = {static_cast<std::uint32_t>(ring), static_cast<std::uint32_t>(ring), 0, 0};
        *reinterpret_cast<std::uint64_t**>(vector + 2) = tiles;
        g_custom_vector_assign(result, vector);
        return result;
    }
    if (keywords->los_only && !keywords->wall_swap && !keywords->drop_warn && !keywords->drop_land) {
        LosFilterAoe(caster, result);
        return result;
    }
    const int count = keywords->crack_path > 0
                          ? CrackTiles(caster, keywords, result, selected, tiles, kMaxBulletPathTiles)
                      : keywords->blitz_path > 0
                          ? BlitzTiles(caster, keywords, selected, tiles, kMaxBulletPathTiles)
                      : keywords->blitz_echo
                          ? BlitzEchoTiles(caster, tiles, kMaxBulletPathTiles)
                      : keywords->wall_swap
                          ? WallSwapTiles(caster, keywords, tiles, kMaxBulletPathTiles)
                      : keywords->care_zone
                          ? CareZoneTiles(caster, tiles, kMaxBulletPathTiles)
                      : (keywords->drop_warn || keywords->drop_land)
                          ? DropTiles(caster, keywords, tiles, kMaxBulletPathTiles)
                      : keywords->stomach_zone[0]
                          ? StomachZoneTiles(caster, keywords, tiles, kMaxBulletPathTiles)
                      : keywords->life_pattern
                          ? LifeTiles(caster, tiles, kMaxBulletPathTiles)
                      : (keywords->scene_warn || keywords->scene_place || keywords->scene_strike == 1)
                          ? SceneTiles(caster, keywords, tiles, kMaxBulletPathTiles)
                      : (keywords->board_ring_fill[0] || keywords->board_ring_middle[0])
                          ? BoardRingTiles(caster, keywords, tiles, kMaxBulletPathTiles)
                          : BulletPathTiles(caster, tiles, kMaxBulletPathTiles);
    std::uint32_t vector[4] = {static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(count), 0, 0};
    *reinterpret_cast<std::uint64_t**>(vector + 2) = tiles;
    g_custom_vector_assign(result, vector);
    LogOnce(&g_logged_bullet_path_provider, kOwner,
            "bullet_paths: an attack's tiles are its caster's bullets' next paths");
    return result;
}

void MaybeInstallBulletPathAoeProvider(void* ability) {
    if (!ability || !IsReadableAddress(ability, sizeof(void*)) ||
        !IsWritableAddress(ability, sizeof(void*))) {
        return;
    }
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (!(keywords->bullet_paths || keywords->life_pattern || keywords->board_ring_fill[0] ||
          keywords->board_ring_middle[0] || keywords->scene_warn || keywords->scene_place ||
          keywords->scene_strike == 1 || keywords->stomach_zone[0] || keywords->wall_swap ||
          keywords->drop_warn || keywords->drop_land || keywords->los_only || keywords->forecast_place ||
          keywords->crack_path > 0 || keywords->care_zone || keywords->blitz_path > 0 || keywords->blitz_echo ||
          keywords->drill_image[0]) ||
        FindBulletPathAoeState(ability)) {
        return;
    }
    void** original_vtable = *reinterpret_cast<void***>(ability);
    const SIZE_T slot = kAbilityAoeProviderVtableOffset / sizeof(void*);
    if (!original_vtable || slot >= kRicochetVtableSlots ||
        !IsReadableAddress(original_vtable, kRicochetVtableSlots * sizeof(void*))) {
        return;
    }
    auto original = reinterpret_cast<AbilityAoeProviderFn>(original_vtable[slot]);
    if (!IsExecutableAddress(reinterpret_cast<void*>(original), 16) ||
        original_vtable[slot] == reinterpret_cast<void*>(&Hook_BulletPathAoeProvider)) {
        return;
    }
    BulletPathAoeState* free_state = nullptr;
    for (BulletPathAoeState& state : g_bullet_path_aoe_states) {
        if (!state.ability ||
            !IsReadableAddress(state.ability, sizeof(void*)) ||
            *reinterpret_cast<void* const* const*>(state.ability) != state.replacement) {
            state = {};
            free_state = &state;
            break;
        }
    }
    if (!free_state) {
        return;
    }
    void** replacement = static_cast<void**>(
        HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, kRicochetVtableSlots * sizeof(void*)));
    if (!replacement) {
        return;
    }
    for (SIZE_T i = 0; i < kRicochetVtableSlots; ++i) {
        replacement[i] = original_vtable[i];
    }
    replacement[slot] = reinterpret_cast<void*>(&Hook_BulletPathAoeProvider);
    *free_state = {ability, original, replacement};
    *reinterpret_cast<void***>(ability) = replacement;
}

volatile LONG g_logged_bullet_path_skip = 0;

bool BulletPathApplyAtTile(void* ability, std::uint64_t tile, std::uint64_t source, bool flag,
                           AbilityApplyAtTileFn original) {
    (void)tile;
    (void)source;
    (void)flag;
    if (!ability || !original ||
        !(AbilityKeywords(ability)->bullet_paths || AbilityKeywords(ability)->life_pattern ||
          AbilityKeywords(ability)->blitz_path > 0)) {
        return false;
    }
    LogOnce(&g_logged_bullet_path_skip, kOwner,
            "bullet_paths: the warning attack went off (it hits nothing; its bullets hit as they fly)");
    return true;
}

const char* BulletPathAbilityOf(void* owner, bool life) {
    for (BulletPathAoeState& state : g_bullet_path_aoe_states) {
        if (!state.ability || FindBulletPathAoeState(state.ability) != &state) {
            continue;
        }
        const char* ability = static_cast<const char*>(state.ability);
        const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
        if (AbilityCaster(ability) == owner && (life ? keywords->life_pattern : keywords->bullet_paths) &&
            IsReadableAddress(ability + kAbilityDamageInstanceOffset, kDamageInstanceBytes)) {
            return ability;
        }
    }
    return nullptr;
}

volatile LONG g_logged_bullet_no_ability = 0;
volatile LONG g_bullet_hit_logs = 0;

constexpr int kBulletVictimFaction = 1;

bool CatsSideVictim(void* owner, void* unit) {
    int health = 0;
    int faction = -1;
    return unit && unit != owner &&
           ReadAt(unit, kCharacterCurrentHealthOffset, &health) && health > 0 &&
           ReadAt(unit, kCharacterFactionOffset, &faction) && faction == kBulletVictimFaction &&
           StandUnitIsFoe(owner, unit) && BulletRuleFor(unit) < 0;
}

bool BulletVictimOk(const Bullet& b, void* unit) {
    return unit != b.character && CatsSideVictim(b.owner, unit);
}

void BulletHitUnit(Bullet& b, void* victim);

void BulletHitTile(Bullet& b, const BoardPosition& tile) {
    const void* const* objects = nullptr;
    std::uint32_t count = 0;
    if (!ReadBoardCellObjects(b.character, tile, &objects, &count)) {
        return;
    }
    void* victims[8] = {};
    int victim_count = 0;
    for (std::uint32_t i = 0; i < count && victim_count < 8; ++i) {
        void* unit = nullptr;
        if (TacticsObjectLayer(objects[i]) != kTacticsLayerCharacters ||
            !ReadTacticsObjectCharacter(objects[i], &unit) || !BulletVictimOk(b, unit)) {
            continue;
        }
        bool already = false;
        for (int k = 0; k < b.hit_count && !already; ++k) {
            already = b.hit[k] == unit;
        }
        for (int k = 0; k < victim_count && !already; ++k) {
            already = victims[k] == unit;
        }
        if (!already) {
            victims[victim_count++] = unit;
        }
    }
    for (int i = 0; i < victim_count; ++i) {
        if (b.hit_count < kMaxBulletHits) {
            b.hit[b.hit_count++] = victims[i];
        }
        BulletHitUnit(b, victims[i]);
    }
}

void DealOwnerAbilityHit(void* owner, const char* ability, void* victim, int dir_x, int dir_y,
                         const char* label);

void BulletHitUnit(Bullet& b, void* victim) {
    const char* ability = BulletPathAbilityOf(b.owner, false);
    if (!ability) {
        LogOnce(&g_logged_bullet_no_ability, kOwner,
                "bullet_path: a bullet met a unit of the cats' side, but its owner has no bullet_paths attack; no hit");
        return;
    }
    DealOwnerAbilityHit(b.owner, ability, victim, kBulletDirs[b.dir].x, kBulletDirs[b.dir].y,
                        "bullet_path: a bullet");
}

void DealOwnerAbilityHit(void* owner, const char* ability, void* victim, int dir_x, int dir_y,
                         const char* label) {
    void* source_object = FindCharacterTacticsObject(owner);
    if (!ability || !source_object || !g_original_receive_damage || !victim) {
        return;
    }
    alignas(8) unsigned char instance[kDamageInstanceBytes];
    MemoryCopyBytes(instance, ability + kAbilityDamageInstanceOffset, kDamageInstanceBytes);
    *reinterpret_cast<void**>(instance) = source_object;
    *reinterpret_cast<void**>(instance + 0x08) = nullptr;
    *reinterpret_cast<void**>(instance + 0x10) = owner;
    *reinterpret_cast<void**>(instance + 0x18) = nullptr;
    *reinterpret_cast<const void**>(instance + 0x20) = ability;
    int* type = reinterpret_cast<int*>(instance + kDamageInstanceTypeOffset);
    if (*type == 0) {
        *type = 2;
    }
    if (*reinterpret_cast<int*>(instance + kDamageInstanceKnockbackOffset) > 0) {
        reinterpret_cast<int*>(instance + kDamageInstanceDirectionOffset)[0] = dir_x;
        reinterpret_cast<int*>(instance + kDamageInstanceDirectionOffset)[1] = dir_y;
    }
    instance[0x5A] = static_cast<unsigned char>(instance[0x5A] | 0x10);
    instance[0x5C] = static_cast<unsigned char>(instance[0x5C] & ~0x20);
    const int amount = *reinterpret_cast<const int*>(instance + kDamageInstanceAmountOffset);
    g_original_receive_damage(victim, instance);
    if (g_log && InterlockedIncrement(&g_bullet_hit_logs) <= 24) {
        char name[64] = {};
        StdStringReadValue(static_cast<const char*>(victim) + 0x248, name, sizeof(name));
        char text[240];
        wsprintfA(text, "%s hit %s (%d damage, type %d)", label ? label : "?", name[0] ? name : "?",
                  amount, *type);
        Log(kOwner, text);
    }
}
