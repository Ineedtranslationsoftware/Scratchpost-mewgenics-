constexpr int kMaxHouseClassRules = 40;
constexpr int kMaxHouseRoomCats = 160;
constexpr ULONGLONG kHouseRoomRefreshMs = 500;
constexpr std::uint32_t kRoomComfortRva = 0x2FA500;
constexpr int kRoomComfortOffset = 0x120;
constexpr int kRoomDiscomfortOffset = 0x128;
constexpr int kRoomComfortDayOffset = 0x130;
constexpr int kRoomCatCountOffset = 0x6C;
constexpr int kCatLovesOffset = 0xBC8;
constexpr int kCatHatesOffset = 0xBD8;
constexpr const char* kHouseInjuryNames[12] = {"str", "dex", "con", "int", "cha", "spd", "lck",
                                              "burned", "bleeding", "poisoned", "cursed", "radiated"};

using HouseCatInitFn = void(__fastcall*)(void* house_cat, void* a, void* b);
using HouseWalkAliasFn = void*(__fastcall*)(void* aliases, void* out);
using HouseAliasFn = void*(__fastcall*)(void* aliases, void* out, const char* key);
constexpr std::uint32_t kHouseAliasEntryRva = 0x20ECC0;
constexpr unsigned char kExpectedHouseAliasEntryPrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x55, 0x56, 0x57, 0x41, 0x54,
};
constexpr std::uint32_t kHouseCatInitRva = 0x206D30;
constexpr unsigned char kExpectedHouseCatInitPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
constexpr std::uint32_t kAnimWalkAliasRva = 0x20EF60;
constexpr unsigned char kExpectedAnimWalkAliasPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41,
};
constexpr int kAnimatorAliasesOffset = 0x78;
constexpr std::uint32_t kHouseGlobalRva = 0x1417940;
constexpr int kHouseFoodOffset = 0xB0;
constexpr int kCatDataNightFlagsOffset = 0xBF8;
constexpr std::uint32_t kCorpseEatenRva = 0x301470;
constexpr std::uint32_t kCorpseEatenAtNightReturnRva = 0x1F2A2F;
constexpr unsigned char kExpectedCorpseEatenPrologue[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8};
constexpr std::uint32_t kRoomPoopRva = 0x2FA5A0;
constexpr unsigned char kExpectedRoomPoopPrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8D, 0x54, 0x24, 0x20, 0x48, 0x8B, 0xD9, 0xE8};
constexpr int kMaxPoopRooms = 32;
using RoomPoopFn = void(__fastcall*)(void* room);
using CorpseEatenFn = void(__fastcall*)(void* corpse);
constexpr std::uint32_t kNpcAcceptsCatRva = 0x2853E0;
constexpr unsigned char kExpectedNpcAcceptsCatPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18};
constexpr int kNpcBeanies = 0;
constexpr int kNpcOrganGrinder = 6;
constexpr std::uint32_t kInventoryMoveRva = 0x2F1580;
constexpr unsigned char kExpectedInventoryMovePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x48,
};
constexpr int kInventoryLocTrash = 2;
constexpr std::uint32_t kLawTrashEraseRva = 0x2F2110;
constexpr unsigned char kExpectedLawTrashErase[] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x44, 0x0F, 0xB6, 0x02};
using LawTrashEraseFn = std::uint64_t(__fastcall*)(void* map, const long long* id);
LawTrashEraseFn g_inventory_erase = nullptr;
using HouseCatUpdateFn = void(__fastcall*)(void* house_cat);
using HouseCatBodyFn = void(__fastcall*)(void* body);
constexpr std::uint32_t kHouseCatBodyStepRva = 0x20D420;
constexpr unsigned char kExpectedHouseCatBodyStepPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x0F, 0x29, 0x74};
constexpr double kHouseGravity = 40.0;
constexpr int kBodyHouseCatOffset = 0x40;
constexpr std::uint32_t kHouseCatMoveRva = 0x20D7E0;
constexpr unsigned char kExpectedHouseCatMovePrologue[] = {
    0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x48, 0x89, 0x48, 0x08, 0x55};
using HouseCatMoveFn = unsigned char*(__fastcall*)(void* body, unsigned char* hits, double* step);
constexpr double kHouseCatBoxHeight = 0.7;
constexpr int kTransformFlipYOffset = 0xC0;
struct CeilingTuning {
    float gravity = 1.0f;
    float feet_gap = 0.0f;
    float ragdoll_pull = 1.0f;
    float walk_margin = 2.0f;
    bool flip = true;
};
CeilingTuning g_ceiling_tune;
using RagdollSimFn = void(__fastcall*)(void* sim);
constexpr std::uint32_t kRagdollSimRva = 0xE0E80;
constexpr unsigned char kExpectedRagdollSimPrologue[] = {
    0x4C, 0x8B, 0xDC, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x8B, 0x41, 0x74, 0x48, 0x8B};
constexpr int kHouseCatRagdollOffset = 0x78;
constexpr int kRagdollPointsOffset = 0x78;
constexpr int kRagdollPointCountOffset = 0x74;
constexpr int kRagdollPointStride = 0x70;
constexpr int kRagdollPointYOffset = 0x38;
constexpr int kRagdollPointPrevYOffset = 0x48;
constexpr int kRagdollPointAccelYOffset = 0x68;

bool HouseCatIsHeld(const void* house_cat);
bool HouseRoomCatSuppressPhysics(const void* house_cat);
bool HouseRoomTryCatchBasement(void* house_cat, double x, double y);
void HouseRoomAfterCatUpdate(void* house_cat);
void LardAfterUpdate(void* house_cat);
bool LivelyCatBusyInChase(long long id);
constexpr unsigned char kExpectedHouseCatUpdatePrologue[] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48};
constexpr int kHouseCatGravityOffset = 0x30;
constexpr int kHouseCatFallSpeedOffset = 0xE0;
constexpr int kHouseCatBodyOffset = 0x38;
constexpr int kBodySpeedXOffset = 0x48;
constexpr int kBodySpeedYOffset = 0x50;
constexpr int kBodyOnGroundOffset = 0x69;
constexpr int kHouseCatLandedOffset = 0x8C;
constexpr int kHouseCatFlungOffset = 0xDB;
constexpr int kRoomGridHeightOffset = 0xF4;
using InventoryMoveFn = void*(__fastcall*)(void* inventory, long long item_id, int loc);
constexpr int kNpcStride = 0x78;
using NpcAcceptsCatFn = unsigned long long(__fastcall*)(void* npcs, int npc, void* cat);
constexpr int kHouseCatWalkSpeedOffset = 0xD0;
constexpr const char* kHouseRandomWalks[4] = {"walk", "walkOld", "walkProud", "walkTimid"};

struct HouseClassRule {
    char class_id[kIdBufSize];
    int fight_start, fight_target, room_fight, breed_want, breed_wanted, liked_less, furniture;
    int str, con, chaos, protect_loved, steal_lover, flip_feelings, crowd, comfort;
    bool flee_hated, alone_only, best_match, take_hits, heal_room, no_grief, hold_grudges, forgiven, borrow;
    char walk[16];
    char stop_clip[16];
    char stand[16];
    int alias_chance;
    int hungry_str, hungry_con, hungry_fight, extra_food;
    bool keep_corpses, no_poop, organ_corpse;
    bool straight, loner_walk, seek_hurt, follow, blink, face_cats, mend_victims, scavenge, unseen_only;
    int ceiling;
    int walk_speed, rest, rest_time, rest_chance, play_dead, stop_chance;
    bool random_walk;
};
struct HouseRoomCat {
    long long id;
    void* room;
    int injuries[12];
    long long hate_id;
    double hate_strength;
    int last_state;
    void* house_cat;
};
struct HouseClassGimmicks {
    HouseClassRule rules[kMaxHouseClassRules];
    int rule_count;
    HouseRoomCat cats[kMaxHouseRoomCats];
    int cat_count;
    ULONGLONG room_tick;
    long long day;
    unsigned int seed;
    CatByIdFn cat_by_id;
    CatInjuryFn add_injury;
    CatInjuryFn remove_injury;
    CatTalkRoomRefreshFn original_comfort;
    HouseCatInitFn original_init;
    RoomPoopFn original_poop;
    CorpseEatenFn original_corpse;
    NpcAcceptsCatFn original_accepts;
    HouseCatCellFn cat_cell;
    InventoryMoveFn move_item;
    HouseCatUpdateFn original_update;
    HouseCatBodyFn original_body;
    RagdollSimFn original_ragdoll;
    HouseCatMoveFn original_move;
    void* ceiling_body;
    int move_depth;
    long long ceiling_ids[16];
    int ceiling_state[16];
    bool ceiling_flipped[16];
    int ceiling_count;
    long long ceiling_day;
    long long mend[16];
    int mend_count;
    char (*scavenge_items)[48];
    char scavenge_kind[1024];
    int scavenge_count;
    bool scavenge_loaded;
    unsigned int frame;
    void* poop_room[kMaxPoopRooms];
    int poop_skipped[kMaxPoopRooms];
    long long poop_day;
    HouseWalkAliasFn walk_entry;
    HouseAliasFn alias_entry;
    AnimPlayFn anim_play;
};
HouseClassGimmicks g_house_class = {};
volatile LONG g_logged_house_class_fight = 0;
volatile LONG g_logged_house_class_breed = 0;
volatile LONG g_logged_house_class_day = 0;
volatile LONG g_logged_house_class_comfort = 0;

void BuildHouseClassRules() {
    HouseClassGimmicks& g = g_house_class;
    g.rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g.rule_count < kMaxHouseClassRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "house_class") || !rule.passive[0]) {
            continue;
        }
        HouseClassRule& r = g.rules[g.rule_count++];
        const char* a = rule.args;
        HouseNightCopy(r.class_id, sizeof(r.class_id), rule.passive);
        r.fight_start = RuleArgInt(a, "fight_start", 100);
        r.fight_target = RuleArgInt(a, "fight_target", 100);
        r.room_fight = RuleArgInt(a, "room_fight", 100);
        r.breed_want = RuleArgInt(a, "breed_want", 100);
        r.breed_wanted = RuleArgInt(a, "breed_wanted", 100);
        r.liked_less = RuleArgInt(a, "liked_less", 100);
        r.furniture = RuleArgInt(a, "furniture", 100);
        r.str = RuleArgInt(a, "str", 0);
        r.con = RuleArgInt(a, "con", 0);
        r.chaos = RuleArgInt(a, "chaos", 0);
        r.protect_loved = RuleArgInt(a, "protect_loved", 0);
        r.steal_lover = RuleArgInt(a, "steal_lover", 0);
        r.flip_feelings = RuleArgInt(a, "flip_feelings", 0);
        r.crowd = RuleArgInt(a, "crowd", 0);
        r.comfort = RuleArgInt(a, "comfort", 0);
        r.flee_hated = RuleArgInt(a, "flee_hated", 0) != 0;
        r.alone_only = RuleArgInt(a, "alone_only", 0) != 0;
        r.best_match = RuleArgInt(a, "best_match", 0) != 0;
        r.take_hits = RuleArgInt(a, "take_hits", 0) != 0;
        r.heal_room = RuleArgInt(a, "heal_room", 0) != 0;
        r.no_grief = RuleArgInt(a, "no_grief", 0) != 0;
        r.hold_grudges = RuleArgInt(a, "hold_grudges", 0) != 0;
        r.forgiven = RuleArgInt(a, "forgiven", 0) != 0;
        r.borrow = RuleArgInt(a, "borrow", 0) != 0;
        GetRuleArg(a, "walk", r.walk, sizeof(r.walk));
        GetRuleArg(a, "stop_clip", r.stop_clip, sizeof(r.stop_clip));
        GetRuleArg(a, "stand", r.stand, sizeof(r.stand));
        r.alias_chance = RuleArgInt(a, "alias_chance", 100);
        r.walk_speed = RuleArgInt(a, "walk_speed", 0);
        r.random_walk = RuleArgInt(a, "random_walk", 0) != 0;
        char rest[8] = {};
        GetRuleArg(a, "rest", rest, sizeof(rest));
        r.rest = TextEquals(rest, "sit") ? 4 : TextEquals(rest, "lay") ? 5 : TextEquals(rest, "sleep") ? 6 : 0;
        r.rest_time = RuleArgInt(a, "rest_time", 60);
        r.rest_chance = RuleArgInt(a, "rest_chance", 100);
        r.play_dead = RuleArgInt(a, "play_dead", -1);
        r.stop_chance = RuleArgInt(a, "stop_chance", 30);
        r.hungry_str = RuleArgInt(a, "hungry_str", 0);
        r.hungry_con = RuleArgInt(a, "hungry_con", 0);
        r.hungry_fight = RuleArgInt(a, "hungry_fight", 100);
        r.extra_food = RuleArgInt(a, "extra_food", 0);
        r.keep_corpses = RuleArgInt(a, "keep_corpses", 0) != 0;
        r.no_poop = RuleArgInt(a, "no_poop", 0) != 0;
        r.organ_corpse = RuleArgInt(a, "organ_corpse", 0) != 0;
        r.straight = RuleArgInt(a, "straight", 0) != 0;
        r.loner_walk = RuleArgInt(a, "loner_walk", 0) != 0;
        r.seek_hurt = RuleArgInt(a, "seek_hurt", 0) != 0;
        r.follow = RuleArgInt(a, "follow", 0) != 0;
        r.blink = RuleArgInt(a, "blink", 0) != 0;
        r.face_cats = RuleArgInt(a, "face_cats", 0) != 0;
        r.mend_victims = RuleArgInt(a, "mend_victims", 0) != 0;
        r.scavenge = RuleArgInt(a, "scavenge", 0) != 0;
        r.unseen_only = RuleArgInt(a, "unseen_only", 0) != 0;
        r.ceiling = RuleArgInt(a, "ceiling", 0);
    }
}

int HouseClassRoll(int n) {
    HouseClassGimmicks& g = g_house_class;
    if (!g.seed) {
        g.seed = static_cast<unsigned int>(GetTickCount64()) | 1u;
    }
    g.seed ^= g.seed << 13;
    g.seed ^= g.seed >> 17;
    g.seed ^= g.seed << 5;
    return n > 0 ? static_cast<int>(g.seed % static_cast<unsigned int>(n)) : 0;
}

long long HouseClassId(const void* data) {
    long long id = 0;
    ReadAt(data, kCatDataCatIdOffset, &id);
    return id;
}

char* HouseClassData(long long id) {
    HouseClassGimmicks& g = g_house_class;
    void* director = nullptr;
    void* cats = nullptr;
    if (!g.cat_by_id || id <= 0 ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &director) ||
        !director || !ReadAt(director, kProgressCatsOffset, &cats) || !cats) {
        return nullptr;
    }
    void* data = g.cat_by_id(cats, static_cast<std::uint64_t>(id));
    return data && IsReadableAddress(data, 0xC58) ? static_cast<char*>(data) : nullptr;
}

const HouseClassRule* HouseClassRuleOf(const void* data) {
    HouseClassGimmicks& g = g_house_class;
    char class_id[kIdBufSize] = {};
    if (g.rule_count == 0 || !HouseNightClassOf(data, class_id, sizeof(class_id))) {
        return nullptr;
    }
    for (int i = 0; i < g.rule_count; ++i) {
        const HouseClassRule& r = g.rules[i];
        if (!TextEquals(r.class_id, class_id)) {
            continue;
        }
        if (!r.borrow) {
            return &r;
        }
        int others = 0;
        for (int k = 0; k < g.rule_count; ++k) {
            others += g.rules[k].borrow ? 0 : 1;
        }
        if (others == 0) {
            return nullptr;
        }
        const unsigned long long mix =
            static_cast<unsigned long long>(HouseClassId(data)) * 2654435761ull + static_cast<unsigned long long>(g.day + 7) * 40503ull;
        int pick = static_cast<int>((mix >> 3) % static_cast<unsigned long long>(others));
        for (int k = 0; k < g.rule_count; ++k) {
            if (!g.rules[k].borrow && pick-- == 0) {
                return &g.rules[k];
            }
        }
        return nullptr;
    }
    return nullptr;
}

HouseRoomCat* HouseClassRoomCat(long long id) {
    HouseClassGimmicks& g = g_house_class;
    for (int i = 0; i < g.cat_count; ++i) {
        if (g.cats[i].id == id) {
            return &g.cats[i];
        }
    }
    return nullptr;
}

void* HouseClassRoomOf(long long id) {
    const HouseRoomCat* c = HouseClassRoomCat(id);
    return c ? c->room : nullptr;
}

int HouseClassRoomCount(void* room) {
    HouseClassGimmicks& g = g_house_class;
    int n = 0;
    for (int i = 0; i < g.cat_count; ++i) {
        n += room && g.cats[i].room == room ? 1 : 0;
    }
    return n;
}

long long HouseClassFeeling(const void* data, int offset, double* strength) {
    long long id = -1;
    double s = 0.0;
    ReadAt(data, offset, &id);
    ReadAt(data, offset + 8, &s);
    if (strength) {
        *strength = s;
    }
    return id;
}

void HouseClassSetFeeling(char* data, int offset, long long id, double strength) {
    if (data && IsWritableAddress(data + offset, 16)) {
        *reinterpret_cast<long long*>(data + offset) = id;
        *reinterpret_cast<double*>(data + offset + 8) = strength;
    }
}

void HouseClassHouseUpdate(void* house);
void HouseClassTrackStates(void* const* items, int count);
bool HouseClassInjured(const char* data);
void HouseClassLoadScavengerItems();
const char* HouseClassScavengerPick(char kind);
bool HouseClassGiveItem(const char* id);
struct HouseClassRule;
void HouseClassCeilingInit(void* house_cat, const HouseClassRule* r);
int HouseClassCeilingSlot(long long id);
bool HouseClassCeilingActive(long long id);

double HouseClassFightWant(void* cat, void* other, double value) {
    HouseClassGimmicks& g = g_house_class;
    if (g.rule_count == 0 || value == 0.0 || !cat || !other) {
        return value;
    }
    const long long a_id = HouseClassId(cat), b_id = HouseClassId(other);
    const HouseClassRule* a = HouseClassRuleOf(cat);
    const HouseClassRule* b = HouseClassRuleOf(other);
    void* room = HouseClassRoomOf(a_id);
    if (a) {
        if (a->fight_start == 0 || (a->flee_hated && HouseClassFeeling(cat, kCatHatesOffset, nullptr) == b_id) ||
            (a->alone_only && HouseClassRoomCount(room) != 2)) {
            return 0.0;
        }
        if (value > 0.0) {
            value *= a->fight_start / 100.0;
        }
        long long flags = 0;
        if (a->hungry_fight != 100 && ReadAt(cat, kCatDataNightFlagsOffset, &flags) && (flags & 4)) {
            value = (value > 0.3 ? value : 0.3) * a->hungry_fight / 100.0;
        }
    }
    if (b) {
        if (b->fight_target == 0 || (b->alone_only && HouseClassRoomCount(HouseClassRoomOf(b_id)) != 2)) {
            return 0.0;
        }
        if (value > 0.0) {
            value *= b->fight_target / 100.0;
        }
    }
    for (int i = 0; room && i < g.cat_count && value > 0.0; ++i) {
        const HouseRoomCat& c = g.cats[i];
        if (c.room != room || c.id == a_id || c.id == b_id) {
            continue;
        }
        const HouseClassRule* r = HouseClassRuleOf(HouseClassData(c.id));
        if (r && r->room_fight != 100) {
            value *= r->room_fight / 100.0;
        }
    }
    LogOnce(&g_logged_house_class_fight, kOwner, "house_class: a class changed a night fight urge");
    return value;
}

double HouseClassBreedWant(void* cat, void* other, double value, CatAttractionFn original, double extra) {
    HouseClassGimmicks& g = g_house_class;
    if (g.rule_count == 0 || !(value > 0.0) || !cat || !other) {
        return value;
    }
    const HouseClassRule* a = HouseClassRuleOf(cat);
    const HouseClassRule* b = HouseClassRuleOf(other);
    const long long a_id = HouseClassId(cat), b_id = HouseClassId(other);
    if (a) {
        if (a->alone_only && HouseClassRoomCount(HouseClassRoomOf(a_id)) != 2) {
            return 0.0;
        }
        value *= a->breed_want / 100.0;
        if (a->best_match && original) {
            void* room = HouseClassRoomOf(a_id);
            long long best = -1;
            double best_want = 0.0;
            for (int i = 0; room && i < g.cat_count; ++i) {
                if (g.cats[i].room != room || g.cats[i].id == a_id) {
                    continue;
                }
                char* other_data = HouseClassData(g.cats[i].id);
                const double w = other_data ? original(cat, other_data, extra) : 0.0;
                if (w > best_want) {
                    best_want = w;
                    best = g.cats[i].id;
                }
            }
            if (best > 0 && best != b_id) {
                return 0.0;
            }
        }
    }
    if (b) {
        if (b->alone_only && HouseClassRoomCount(HouseClassRoomOf(b_id)) != 2) {
            return 0.0;
        }
        value *= b->breed_wanted / 100.0;
    }
    LogOnce(&g_logged_house_class_breed, kOwner, "house_class: a class changed a kitten urge");
    return value;
}

void HouseClassFightStats(const void* cat, int* result) {
    HouseClassGimmicks& g = g_house_class;
    if (g.rule_count == 0) {
        return;
    }
    if (const HouseClassRule* r = HouseClassRuleOf(cat)) {
        result[0] += r->str;
        result[2] += r->con;
        long long flags = 0;
        if ((r->hungry_str || r->hungry_con) && ReadAt(cat, kCatDataNightFlagsOffset, &flags) && (flags & 4)) {
            result[0] += r->hungry_str;
            result[2] += r->hungry_con;
        }
        if (r->chaos > 0) {
            result[0] += HouseClassRoll(2 * r->chaos + 1) - r->chaos;
            result[2] += HouseClassRoll(2 * r->chaos + 1) - r->chaos;
        }
    }
    const long long id = HouseClassId(cat);
    for (int i = 0; i < g.cat_count; ++i) {
        const char* data = HouseClassData(g.cats[i].id);
        const HouseClassRule* r = data ? HouseClassRuleOf(data) : nullptr;
        if (r && r->protect_loved > 0 && HouseClassFeeling(data, kCatLovesOffset, nullptr) == id) {
            result[2] += r->protect_loved;
            break;
        }
    }
}

long long HouseClassToday();

void HouseClassRemoveOneInjury(char* data) {
    HouseClassGimmicks& g = g_house_class;
    if (!data) {
        return;
    }
    int* counts = reinterpret_cast<int*>(data + kCatDataInjuryCountsOffset);
    if (!g.remove_injury || !IsWritableAddress(counts, 12 * sizeof(int))) {
        return;
    }
    int pick = -1, seen = 0;
    for (int injury = 0; injury < 12; ++injury) {
        if (counts[injury] > 0 && HouseClassRoll(++seen) == 0) {
            pick = injury;
        }
    }
    GameString name;
    if (pick >= 0 && InitGameString(&name, kHouseInjuryNames[pick])) {
        g.remove_injury(data, &name);
        QueueCatTalkEvent(static_cast<std::uint64_t>(HouseClassId(data)), CatTalkEvent::Healed);
    }
}

bool HouseClassInjured(const char* data) {
    const int* counts = reinterpret_cast<const int*>(data + kCatDataInjuryCountsOffset);
    if (!IsReadableAddress(counts, 12 * sizeof(int))) {
        return false;
    }
    for (int k = 0; k < 12; ++k) {
        if (counts[k] > 0) {
            return true;
        }
    }
    return false;
}

void HouseClassNewDay() {
    const bool rested = false;
    HouseClassGimmicks& g = g_house_class;
    char line[200];
    int healed = 0, stolen = 0, flipped = 0, moved = 0;
    for (int i = 0; i < g.cat_count; ++i) {
        HouseRoomCat& me = g.cats[i];
        char* data = HouseClassData(me.id);
        const HouseClassRule* r = data ? HouseClassRuleOf(data) : nullptr;
        if (!r || data[kCatDataDeadOffset]) {
            continue;
        }
        double love_strength = 0.0;
        const long long love = HouseClassFeeling(data, kCatLovesOffset, &love_strength);
        if (r->take_hits && love > 0 && g.add_injury && g.remove_injury) {
            HouseRoomCat* friend_cat = HouseClassRoomCat(love);
            char* friend_data = HouseClassData(love);
            const int* now = friend_data ? reinterpret_cast<const int*>(friend_data + kCatDataInjuryCountsOffset) : nullptr;
            if (friend_cat && friend_cat->room == me.room && now && IsReadableAddress(now, 12 * sizeof(int))) {
                for (int k = 0; k < 12; ++k) {
                    for (int extra = now[k] - friend_cat->injuries[k]; extra > 0; --extra) {
                        GameString off, on;
                        if (InitGameString(&off, kHouseInjuryNames[k]) && InitGameString(&on, kHouseInjuryNames[k])) {
                            g.remove_injury(friend_data, &off);
                            g.add_injury(data, &on);
                            ++moved;
                        }
                    }
                }
            }
        }
        void* house_global = nullptr;
        if (!rested && r->extra_food > 0 && ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kHouseGlobalRva), &house_global) &&
            house_global && IsWritableAddress(static_cast<char*>(house_global) + kHouseFoodOffset, sizeof(int))) {
            int* food = reinterpret_cast<int*>(static_cast<char*>(house_global) + kHouseFoodOffset);
            *food = *food > r->extra_food ? *food - r->extra_food : 0;
        }
        if (r->heal_room) {
            int picked = -1, seen = 0;
            for (int k = 0; k < g.cat_count; ++k) {
                const char* other = g.cats[k].room == me.room ? HouseClassData(g.cats[k].id) : nullptr;
                if (other && !other[kCatDataDeadOffset] && HouseClassInjured(other) && HouseClassRoll(++seen) == 0) {
                    picked = k;
                }
            }
            if (picked >= 0) {
                HouseClassRemoveOneInjury(HouseClassData(g.cats[picked].id));
                ++healed;
            }
        }
        if (r->steal_lover > 0 && HouseClassRoll(100) < r->steal_lover) {
            int picked = -1, seen = 0;
            for (int k = 0; k < g.cat_count; ++k) {
                const char* other = g.cats[k].room == me.room && g.cats[k].id != me.id ? HouseClassData(g.cats[k].id) : nullptr;
                const long long their = other ? HouseClassFeeling(other, kCatLovesOffset, nullptr) : -1;
                if (their > 0 && their != me.id && HouseClassData(their) && HouseClassRoll(++seen) == 0) {
                    picked = k;
                }
            }
            if (picked >= 0) {
                const long long lover = HouseClassFeeling(HouseClassData(g.cats[picked].id), kCatLovesOffset, nullptr);
                HouseClassSetFeeling(HouseClassData(lover), kCatLovesOffset, me.id, 0.5);
                HouseClassSetFeeling(data, kCatLovesOffset, lover, 0.5);
                ++stolen;
            }
        }
        if (r->flip_feelings > 0 && HouseClassRoll(100) < r->flip_feelings) {
            double hs = 0.0, ls = 0.0;
            const long long l = HouseClassFeeling(data, kCatLovesOffset, &ls);
            const long long h = HouseClassFeeling(data, kCatHatesOffset, &hs);
            if (l > 0 || h > 0) {
                HouseClassSetFeeling(data, kCatLovesOffset, h, hs);
                HouseClassSetFeeling(data, kCatHatesOffset, l, ls);
                ++flipped;
            }
        }
        if (r->forgiven || r->liked_less != 100) {
            for (int k = 0; k < g.cat_count; ++k) {
                char* other = g.cats[k].id != me.id ? HouseClassData(g.cats[k].id) : nullptr;
                if (!other) {
                    continue;
                }
                double s = 0.0;
                if (r->forgiven && HouseClassFeeling(other, kCatHatesOffset, &s) == me.id) {
                    s *= 0.5;
                    HouseClassSetFeeling(other, kCatHatesOffset, s < 0.1 ? -1 : me.id, s < 0.1 ? 0.0 : s);
                }
                if (r->liked_less != 100 && HouseClassFeeling(other, kCatLovesOffset, &s) == me.id) {
                    s *= r->liked_less / 100.0;
                    HouseClassSetFeeling(other, kCatLovesOffset, s < 0.05 ? -1 : me.id, s < 0.05 ? 0.0 : s);
                }
            }
        }
        if (r->hold_grudges) {
            for (int k = 0; k < g.cat_count; ++k) {
                HouseRoomCat& c = g.cats[k];
                char* other = c.room == me.room ? HouseClassData(c.id) : nullptr;
                if (!other) {
                    continue;
                }
                double s = 0.0;
                const long long h = HouseClassFeeling(other, kCatHatesOffset, &s);
                if (h > 0 && h == c.hate_id && s < c.hate_strength) {
                    HouseClassSetFeeling(other, kCatHatesOffset, h, c.hate_strength);
                }
            }
        }
    }
    int scavengers = 0, found = 0;
    for (int i = 0; i < g.cat_count; ++i) {
        const char* data = HouseClassData(g.cats[i].id);
        const HouseClassRule* r = data && !data[kCatDataDeadOffset] ? HouseClassRuleOf(data) : nullptr;
        scavengers += r && r->scavenge ? 1 : 0;
    }
    if (!rested && scavengers > 0) {
        if (!g.scavenge_loaded) {
            HouseClassLoadScavengerItems();
        }
        found += HouseClassGiveItem(HouseClassScavengerPick('c')) ? 1 : 0;
        if (HouseClassRoll(100) < (scavengers * 10 < 30 ? scavengers * 10 : 30)) {
            found += HouseClassGiveItem(HouseClassScavengerPick('g')) ? 1 : 0;
        }
    }
    for (int m = 0; m < g.mend_count; ++m) {
        char* victim = HouseClassData(g.mend[m]);
        if (victim && !victim[kCatDataDeadOffset] && HouseClassInjured(victim)) {
            HouseClassRemoveOneInjury(victim);
            ++healed;
        }
    }
    g.mend_count = 0;
    for (int i = 0; i < g.cat_count; ++i) {
        HouseRoomCat& c = g.cats[i];
        const char* data = HouseClassData(c.id);
        const int* counts = data ? reinterpret_cast<const int*>(data + kCatDataInjuryCountsOffset) : nullptr;
        if (counts && IsReadableAddress(counts, 12 * sizeof(int))) {
            for (int k = 0; k < 12; ++k) {
                c.injuries[k] = counts[k];
            }
        }
        if (data) {
            c.hate_id = HouseClassFeeling(data, kCatHatesOffset, &c.hate_strength);
        }
    }
    wsprintfA(line, "house_class: day %d, healed %d, lovers stolen %d, feelings flipped %d, hits taken %d, scavenged %d",
              static_cast<int>(g.day), healed, stolen, flipped, moved, found);
    Log(kOwner, line);
}

void HouseClassNightWin(std::uint64_t winner, std::uint64_t loser) {
    HouseClassGimmicks& g = g_house_class;
    const HouseClassRule* r = g.rule_count ? HouseClassRuleOf(HouseClassData(static_cast<long long>(winner))) : nullptr;
    if (r && r->mend_victims && g.mend_count < 16) {
        g.mend[g.mend_count++] = static_cast<long long>(loser);
    }
}

void HouseClassLoadScavengerItems() {
    HouseClassGimmicks& g = g_house_class;
    g.scavenge_loaded = true;
    char path[MAX_PATH + 64];
    if (!BuildSettingsPath(path, sizeof(path), "scavenger_items.txt")) {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        Log(kOwner, "house_class: scavenger_items.txt not found");
        return;
    }
    const DWORD size = GetFileSize(file, nullptr);
    char* text = size && size < 256u * 1024u ? static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size + 1)) : nullptr;
    g.scavenge_items = static_cast<char(*)[48]>(HeapAlloc(GetProcessHeap(), 0, 1024 * 48));
    DWORD read = 0;
    if (!text || !g.scavenge_items || !ReadFile(file, text, size, &read, nullptr)) {
        CloseHandle(file);
        return;
    }
    CloseHandle(file);
    text[read] = 0;
    for (DWORD i = 0; i < read && g.scavenge_count < 1024;) {
        DWORD end = i;
        while (end < read && text[end] != '\n' && text[end] != '\r') {
            ++end;
        }
        if (end - i > 2 && (text[i] == 'c' || text[i] == 'g') && text[i + 1] == ' ' && end - i - 2 < 47) {
            MemoryCopyBytes(g.scavenge_items[g.scavenge_count], text + i + 2, end - i - 2);
            g.scavenge_items[g.scavenge_count][end - i - 2] = 0;
            g.scavenge_kind[g.scavenge_count++] = text[i];
        }
        i = end;
        while (i < read && (text[i] == '\n' || text[i] == '\r')) {
            ++i;
        }
    }
    HeapFree(GetProcessHeap(), 0, text);
}

const char* HouseClassScavengerPick(char kind) {
    HouseClassGimmicks& g = g_house_class;
    const char* picked = nullptr;
    int seen = 0;
    for (int i = 0; i < g.scavenge_count; ++i) {
        if (g.scavenge_kind[i] == kind && HouseClassRoll(++seen) == 0) {
            picked = g.scavenge_items[i];
        }
    }
    return picked;
}

bool HouseClassGiveItem(const char* id) {
    if (!id || !g_house_class.move_item || !g_string_assign || !g_game_string_destroy || !g_game_base ||
        !IsReadableAddress(reinterpret_cast<void*>(g_game_base + kInventoryGlobalRva), sizeof(void*))) {
        return false;
    }
    void* inventory = *reinterpret_cast<void**>(g_game_base + kInventoryGlobalRva);
    if (!inventory || !IsReadableAddress(inventory, 0x80)) {
        return false;
    }
    alignas(16) unsigned char equipment[0x80] = {};
    GameString name;
    MemoryZeroBytes(&name, sizeof(name));
    name.capacity = 15;
    g_string_assign(&name, id, StringLength(id));
    auto make = reinterpret_cast<MakeItemFn>(g_game_base + kMakeItemRva);
    auto insert = reinterpret_cast<InventoryInsertFn>(g_game_base + kInventoryInsertRva);
    make(nullptr, equipment, &name);
    const long long item_id = *reinterpret_cast<long long*>(equipment);
    insert(inventory, equipment, 1, -1);
    g_house_class.move_item(inventory, item_id, kInventoryLocTrash);
    g_game_string_destroy(equipment + 0x08);
    g_game_string_destroy(equipment + 0x28);
    return true;
}

bool HouseClassNoGrief(long long id) {
    HouseClassGimmicks& g = g_house_class;
    void* room = HouseClassRoomOf(id);
    for (int i = 0; room && i < g.cat_count; ++i) {
        if (g.cats[i].room != room) {
            continue;
        }
        const HouseClassRule* r = HouseClassRuleOf(HouseClassData(g.cats[i].id));
        if (r && r->no_grief) {
            return true;
        }
    }
    return false;
}

void HouseClassHouseUpdate(void* house) {
    HouseClassGimmicks& g = g_house_class;
    if (g.rule_count == 0 || !house || !g.cat_by_id) {
        return;
    }
    void* entity = nullptr;
    void* scene = nullptr;
    void* const* items = nullptr;
    int count = 0;
    if (!ReadAt(house, 0x18, &entity) || !entity || !ReadAt(entity, 0x08, &scene) || !scene ||
        !ComponentList(scene, kHouseCatComponentType, &items, &count)) {
        return;
    }
    HouseClassTrackStates(items, count);
    const ULONGLONG now = GetTickCount64();
    if (now - g.room_tick < kHouseRoomRefreshMs) {
        return;
    }
    g.room_tick = now;
    HouseRoomCat fresh[kMaxHouseRoomCats];
    int n = 0;
    for (int k = 0; k < count && n < kMaxHouseRoomCats; ++k) {
        char* cat = static_cast<char*>(items[k]);
        void* room = nullptr;
        long long id = 0;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] != 0 ||
            !cat[kHouseCatHomeOffset] || !ReadAt(cat, kHouseCatHolderOffset, &room) || !room ||
            !ReadAt(cat, kHouseCatIdOffset, &id) || id <= 0) {
            continue;
        }
        HouseRoomCat c = {};
        if (const HouseRoomCat* old = HouseClassRoomCat(id)) {
            c = *old;
        } else if (const char* data = HouseClassData(id)) {
            const int* counts = reinterpret_cast<const int*>(data + kCatDataInjuryCountsOffset);
            for (int i = 0; i < 12 && IsReadableAddress(counts, 12 * sizeof(int)); ++i) {
                c.injuries[i] = counts[i];
            }
            c.hate_id = HouseClassFeeling(data, kCatHatesOffset, &c.hate_strength);
        }
        c.id = id;
        c.room = room;
        c.house_cat = cat;
        fresh[n++] = c;
    }
    for (int i = 0; i < n; ++i) {
        g.cats[i] = fresh[i];
    }
    g.cat_count = n;
    long long day = -1;
    if (!ReadAt(PostCreatorDirector(), kBondDayOffset, &day) || day < 0) {
        return;
    }
    if (g.day < 0 || day < g.day) {
        g.day = day;
        return;
    }
    if (day != g.day) {
        g.day = day;
        HouseClassNewDay();
        LogOnce(&g_logged_house_class_day, kOwner, "house_class: a new house day");
    }
}

const HouseClassRule* HouseClassRuleOfHouseCat(const void* house_cat) {
    long long id = 0;
    return ReadAt(house_cat, kHouseCatIdOffset, &id) && id > 0 ? HouseClassRuleOf(HouseClassData(id)) : nullptr;
}

int HouseClassPlayDead(void* animator) {
    HouseClassGimmicks& g = g_house_class;
    void* entity = nullptr;
    void* scene = nullptr;
    void* const* items = nullptr;
    int count = 0;
    if (g.rule_count == 0 || !ReadAt(animator, 0x18, &entity) || !ReadAt(entity, 0x08, &scene) ||
        !ComponentList(scene, kHouseCatComponentType, &items, &count)) {
        return -1;
    }
    for (int i = 0; i < count; ++i) {
        void* owner = nullptr;
        if (ReadAt(items[i], 0x18, &owner) && owner == entity) {
            const HouseClassRule* r = HouseClassRuleOfHouseCat(items[i]);
            return r ? r->play_dead : -1;
        }
    }
    return -1;
}

bool HouseClassPlay(void* house_cat, const char* label) {
    HouseClassGimmicks& g = g_house_class;
    void* animator = nullptr;
    GameString name, fallback;
    if (!g.anim_play || !ReadAt(house_cat, kHouseCatAnimatorOffset, &animator) || !animator ||
        !MakeShortGameString(&name, label) || !MakeShortGameString(&fallback, "_DEFAULT")) {
        return false;
    }
    alignas(16) unsigned char callback[0x48] = {};
    return g.anim_play(animator, &name, &fallback, callback, 0, 0) != 0;
}

bool HouseClassCatCell(void* cat, int* cell) {
    HouseClassGimmicks& g = g_house_class;
    cell[0] = cell[1] = 0;
    return g.cat_cell && g.cat_cell(cat, cell) != nullptr;
}

bool HouseClassWalking(const char* other) {
    int state = 0;
    return ReadAt(other, kHouseCatStateOffset, &state) && state == 7;
}

int HouseClassRoomMates(void* cat, void* room, void* const* items, int count, char** mates, int (*cells)[2]) {
    int n = 0;
    for (int k = 0; k < count && n < 32; ++k) {
        char* other = static_cast<char*>(items[k]);
        void* other_room = nullptr;
        if (!other || other == cat || !IsReadableAddress(other, kHouseCatHolderOffset + 8) || other[kComponentDying] != 0 ||
            !other[kHouseCatHomeOffset] || other[kHouseCatHeldOffset] || !ReadAt(other, kHouseCatHolderOffset, &other_room) ||
            other_room != room || !HouseClassCatCell(other, cells[n])) {
            continue;
        }
        mates[n++] = other;
    }
    return n;
}

void HouseClassFaceWalker(void* cat, void* room, void* const* items, int count) {
    char* mates[32];
    int cells[32][2];
    int me[2];
    void* animator = nullptr;
    if (!HouseClassCatCell(cat, me) || !ReadAt(cat, kHouseCatAnimatorOffset, &animator) || !animator ||
        !IsWritableAddress(static_cast<char*>(animator) + kAnimatorFacingOffset, sizeof(int))) {
        return;
    }
    const int n = HouseClassRoomMates(cat, room, items, count, mates, cells);
    int best = -1, best_d = 1 << 30;
    for (int i = 0; i < n; ++i) {
        const int d = (cells[i][0] - me[0]) * (cells[i][0] - me[0]) + (cells[i][1] - me[1]) * (cells[i][1] - me[1]);
        if (HouseClassWalking(mates[i]) && d < best_d && cells[i][0] != me[0]) {
            best = i;
            best_d = d;
        }
    }
    if (best >= 0) {
        *reinterpret_cast<int*>(static_cast<char*>(animator) + kAnimatorFacingOffset) = cells[best][0] > me[0] ? 1 : -1;
    }
}

volatile LONG g_logged_house_class_unseen = 0;

bool HouseClassOnScreen(void* house_cat, double wx, double wy) {
    int renderers = 0, cameras = 0;
    void* renderer = CameraAnchorReady() ? UnitRenderer(house_cat, &renderers) : nullptr;
    void* camera = renderer ? CameraForRenderer(renderer, &cameras) : nullptr;
    float range[4] = {};
    if (!camera || !g_camera_matrix ||
        !IsReadableAddress(reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva), sizeof(range))) {
        LogOnce(&g_logged_house_class_unseen, kOwner, "house_class: unseen_only can't find the house camera (counts as seen)");
        return true;
    }
    MemoryCopyBytes(range, reinterpret_cast<const void*>(g_game_base + kVirtualScreenRangeRva), sizeof(range));
    alignas(16) float m[16] = {};
    g_camera_matrix(camera, m);
    const float x = static_cast<float>(wx), y = static_cast<float>(wy);
    float div = m[3] * x + m[7] * y + m[15];
    if (div == 0.0f) {
        div = 1.0f;
    }
    const float vx = (m[0] * x + m[4] * y + m[12]) / div;
    const float vy = (m[1] * x + m[5] * y + m[13]) / div;
    const float lo_x = range[0] < range[1] ? range[0] : range[1], hi_x = range[0] < range[1] ? range[1] : range[0];
    const float lo_y = range[2] < range[3] ? range[2] : range[3], hi_y = range[2] < range[3] ? range[3] : range[2];
    const float mx = (hi_x - lo_x) * 0.1f, my = (hi_y - lo_y) * 0.15f;
    return vx > lo_x - mx && vx < hi_x + mx && vy > lo_y - my && vy < hi_y + my;
}

bool HouseClassWalkStart(char* cat, const HouseClassRule* r, void* room, void* const* items, int count) {
    int* target = reinterpret_cast<int*>(cat + 0xF0);
    int me[2];
    if (!IsWritableAddress(target, 2 * sizeof(int)) || !HouseClassCatCell(cat, me)) {
        return false;
    }
    char* mates[32];
    int cells[32][2];
    const int n = HouseClassRoomMates(cat, room, items, count, mates, cells);
    bool moved_target = false;
    if (r->seek_hurt) {
        int pick = -1, seen = 0;
        for (int i = 0; i < n; ++i) {
            long long other_id = 0;
            const char* data = ReadAt(mates[i], kHouseCatIdOffset, &other_id) ? HouseClassData(other_id) : nullptr;
            if (data && HouseClassInjured(data) && HouseClassRoll(++seen) == 0) {
                pick = i;
            }
        }
        if (pick >= 0) {
            target[0] = cells[pick][0];
            target[1] = cells[pick][1];
            moved_target = true;
        }
    }
    if (!moved_target && r->follow && n > 0 && HouseClassRoll(2) == 0) {
        const int pick = HouseClassRoll(n);
        target[0] = cells[pick][0];
        target[1] = cells[pick][1];
        moved_target = true;
    }
    bool drop = false;
    if (r->unseen_only) {
        void* room_transform = nullptr;
        void* cat_transform = nullptr;
        double rx = 0.0, ry = 0.0, cx = 0.0, cy = 0.0;
        if (!ReadAt(room, 0x38, &room_transform) || !room_transform || !ReadAt(room_transform, 0x80, &rx) ||
            !ReadAt(room_transform, 0x88, &ry) || !ReadAt(cat, 0x40, &cat_transform) || !cat_transform ||
            !ReadAt(cat_transform, 0x80, &cx) || !ReadAt(cat_transform, 0x88, &cy) ||
            HouseClassOnScreen(cat, cx, cy + 1.0) || HouseClassOnScreen(cat, rx + target[0], ry + target[1] + 1.0)) {
            drop = true;
        }
    }
    if (r->straight && target[1] != me[1]) {
        drop = true;
    }
    if (r->loner_walk && n > 0 && !moved_target) {
        int crowd_x = 0;
        for (int i = 0; i < n; ++i) {
            crowd_x += cells[i][0];
        }
        const double mean = static_cast<double>(crowd_x) / n;
        const double now_gap = me[0] > mean ? me[0] - mean : mean - me[0];
        const double new_gap = target[0] > mean ? target[0] - mean : mean - target[0];
        drop = drop || new_gap < now_gap;
    }
    if (drop) {
        *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 2;
        return true;
    }
    if (r->blink) {
        void* room_transform = nullptr;
        void* cat_transform = nullptr;
        double rx = 0.0, ry = 0.0;
        if (ReadAt(room, 0x38, &room_transform) && room_transform && ReadAt(room_transform, 0x80, &rx) &&
            ReadAt(room_transform, 0x88, &ry) && ReadAt(cat, 0x40, &cat_transform) && cat_transform &&
            IsWritableAddress(static_cast<char*>(cat_transform) + 0x80, 2 * sizeof(double))) {
            *reinterpret_cast<double*>(static_cast<char*>(cat_transform) + 0x80) = rx + target[0];
            *reinterpret_cast<double*>(static_cast<char*>(cat_transform) + 0x88) = ry + target[1];
        }
    }
    return false;
}

void HouseClassTrackStates(void* const* items, int count) {
    ++g_house_class.frame;
    for (int k = 0; k < count; ++k) {
        char* cat = static_cast<char*>(items[k]);
        long long id = 0;
        int state = 0;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] != 0 ||
            !ReadAt(cat, kHouseCatIdOffset, &id) || !ReadAt(cat, kHouseCatStateOffset, &state)) {
            continue;
        }
        HouseRoomCat* c = HouseClassRoomCat(id);
        if (c && state == c->last_state && (state == 2 || state == 4) && ((g_house_class.frame + k) % 20) == 0) {
            const HouseClassRule* fr = HouseClassRuleOfHouseCat(cat);
            if (fr && fr->face_cats) {
                HouseClassFaceWalker(cat, c->room, items, count);
            }
        }
        if (!c || c->last_state == state) {
            continue;
        }
        const int before = c->last_state;
        c->last_state = state;
        const HouseClassRule* r = HouseClassRuleOfHouseCat(cat);
        if (!r || cat[kHouseCatHeldOffset]) {
            continue;
        }
        if (state == 7 && before != 7 && !LivelyCatBusyInChase(id) && HouseClassWalkStart(cat, r, c->room, items, count)) {
            c->last_state = 2;
            continue;
        }
        if (r->rest && state >= 4 && state <= 6 && (before < 4 || before > 6) && HouseClassRoll(100) < r->rest_chance &&
            IsWritableAddress(cat + kHouseCatTimerOffset, sizeof(double))) {
            *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = r->rest;
            *reinterpret_cast<double*>(cat + kHouseCatTimerOffset) = static_cast<double>(r->rest_time);
            c->last_state = r->rest;
        } else if (r->stop_clip[0] && before == 7 && state == 2 && HouseClassRoll(100) < r->stop_chance) {
            HouseClassPlay(cat, r->stop_clip);
        }
    }
}

void __fastcall Hook_HouseCatInit(void* house_cat, void* a, void* b) {
    HouseClassGimmicks& g = g_house_class;
    if (g.original_init) {
        g.original_init(house_cat, a, b);
    }
    const HouseClassRule* r = g.rule_count ? HouseClassRuleOfHouseCat(house_cat) : nullptr;
    HouseClassCeilingInit(house_cat, r);
    if (!r || (!r->walk[0] && !r->random_walk && !r->walk_speed && !r->stand[0])) {
        return;
    }
    long long cat_id = 0;
    ReadAt(house_cat, kHouseCatIdOffset, &cat_id);
    const bool alias_today = r->alias_chance >= 100 ||
        static_cast<int>(((static_cast<unsigned long long>(cat_id) * 2654435761ull + static_cast<unsigned long long>(g.day + 11) * 97ull) >> 4) % 100) < r->alias_chance;
    void* stand_animator = nullptr;
    if (alias_today && r->stand[0] && g.alias_entry && g_string_assign && ReadAt(house_cat, kHouseCatAnimatorOffset, &stand_animator) && stand_animator) {
        alignas(16) unsigned char stand_out[64] = {};
        g.alias_entry(static_cast<char*>(stand_animator) + kAnimatorAliasesOffset, stand_out, "standingIdle");
        char* stand_node = *reinterpret_cast<char**>(stand_out + 8);
        if (stand_node && IsWritableAddress(stand_node + 0x20, 0x20)) {
            g_string_assign(reinterpret_cast<GameString*>(stand_node + 0x20), r->stand, StringLength(r->stand));
        }
    }
    if (!alias_today && !r->walk_speed) {
        return;
    }
    if (r->walk_speed > 0 && IsWritableAddress(static_cast<char*>(house_cat) + kHouseCatWalkSpeedOffset, sizeof(double))) {
        *reinterpret_cast<double*>(static_cast<char*>(house_cat) + kHouseCatWalkSpeedOffset) = r->walk_speed / 100.0;
    }
    const char* label = alias_today ? r->walk : "";
    if (r->random_walk) {
        long long id = 0;
        ReadAt(house_cat, kHouseCatIdOffset, &id);
        label = kHouseRandomWalks[(static_cast<unsigned long long>(id) * 2654435761ull + static_cast<unsigned long long>(g.day + 3)) % 4];
    }
    void* animator = nullptr;
    if (!label[0] || !g.walk_entry || !g_string_assign || !ReadAt(house_cat, kHouseCatAnimatorOffset, &animator) || !animator) {
        return;
    }
    alignas(16) unsigned char out[64] = {};
    g.walk_entry(static_cast<char*>(animator) + kAnimatorAliasesOffset, out);
    char* node = *reinterpret_cast<char**>(out + 8);
    if (node && IsWritableAddress(node + 0x20, 0x20)) {
        g_string_assign(reinterpret_cast<GameString*>(node + 0x20), label, StringLength(label));
    }
}

volatile LONG g_logged_house_class_corpse = 0;
volatile LONG g_logged_house_class_poop = 0;

void __fastcall Hook_CorpseEaten(void* corpse) {
    HouseClassGimmicks& g = g_house_class;
    const std::uintptr_t caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base;
    if (caller == kCorpseEatenAtNightReturnRva) {
        for (int i = 0; i < g.cat_count; ++i) {
            const char* data = HouseClassData(g.cats[i].id);
            const HouseClassRule* r = data && !data[kCatDataDeadOffset] ? HouseClassRuleOf(data) : nullptr;
            if (r && r->keep_corpses) {
                LogOnce(&g_logged_house_class_corpse, kOwner, "house_class: a corpse was eaten and kept");
                return;
            }
        }
    }
    if (g.original_corpse) {
        g.original_corpse(corpse);
    }
}

bool IsYardRoomGrid(const void* grid);
void* MoundPoopDestination(void* room);

int MoundStickyPoopTimes();

void __fastcall Hook_RoomPoop(void* room) {
    if (IsYardRoomGrid(room)) return;
    HouseClassGimmicks& g = g_house_class;
    if (g.poop_day != g.day) {
        g.poop_day = g.day;
        for (int i = 0; i < kMaxPoopRooms; ++i) {
            g.poop_room[i] = nullptr;
            g.poop_skipped[i] = 0;
        }
    }
    int clean = 0;
    for (int i = 0; i < g.cat_count; ++i) {
        if (g.cats[i].room == room) {
            const HouseClassRule* r = HouseClassRuleOf(HouseClassData(g.cats[i].id));
            clean += r && r->no_poop ? 1 : 0;
        }
    }
    int slot = -1;
    for (int i = 0; i < kMaxPoopRooms && clean > 0; ++i) {
        if (g.poop_room[i] == room || (!g.poop_room[i] && slot < 0)) {
            slot = i;
            if (g.poop_room[i] == room) {
                break;
            }
        }
    }
    if (slot >= 0 && g.poop_skipped[slot] < clean) {
        g.poop_room[slot] = room;
        ++g.poop_skipped[slot];
        LogOnce(&g_logged_house_class_poop, kOwner, "house_class: a room skipped a poop");
        return;
    }
    if (g.original_poop) {
        const int times = MoundStickyPoopTimes();
        for (int i = 0; i < times; ++i) {
            if (void* destination = MoundPoopDestination(room)) g.original_poop(destination);
        }
    }
}

volatile LONG g_logged_house_class_organ = 0;

bool MoundBiohazardAccepts(const void* cat);
bool MoundChuteAccepts(const void* cat);

unsigned long long __fastcall Hook_NpcAcceptsCat(void* npcs, int npc, void* cat) {
    HouseClassGimmicks& g = g_house_class;
    const unsigned long long accepted = g.original_accepts ? g.original_accepts(npcs, npc, cat) : 0;
    if ((accepted & 0xFF) || (npc != kNpcOrganGrinder && npc != kNpcBeanies) || !cat || !npcs) {
        return accepted;
    }
    const char* n = static_cast<const char*>(npcs) + npc * kNpcStride;
    if (!IsReadableAddress(n + 0x48, 0x10) || n[0x48] != 0 || n[0x50] == 0 || n[0x51] == 0) {
        return accepted;
    }
    if (npc == kNpcBeanies) return MoundBiohazardAccepts(cat) ? 1 : accepted;
    if (MoundChuteAccepts(cat)) {
        LogOnce(&g_logged_house_class_organ, kOwner, "mound: the Organ Grinder takes a living kitten");
        return 1;
    }
    const HouseClassRule* r = HouseClassRuleOf(cat);
    if (r && r->organ_corpse) {
        LogOnce(&g_logged_house_class_organ, kOwner, "house_class: the Organ Grinder takes a living cat as a corpse");
        return 1;
    }
    return accepted;
}

volatile LONG g_logged_house_class_ceiling = 0;
volatile LONG g_logged_house_class_ragdoll = 0;
volatile LONG g_logged_house_class_ceiling_walk = 0;

long long HouseClassToday() {
    long long day = -1;
    ReadAt(PostCreatorDirector(), kBondDayOffset, &day);
    return day;
}

int HouseClassCeilingSlot(long long id) {
    HouseClassGimmicks& g = g_house_class;
    if (g.ceiling_day != HouseClassToday()) {
        g.ceiling_day = HouseClassToday();
        g.ceiling_count = 0;
    }
    for (int i = 0; i < g.ceiling_count; ++i) {
        if (g.ceiling_ids[i] == id) {
            return i;
        }
    }
    return -1;
}

enum CeilingState { kCeilOff = 0, kCeilAir = 1, kCeilUp = 2 };

void HouseClassCeilingAdd(long long id) {
    HouseClassGimmicks& g = g_house_class;
    if (g.ceiling_count >= 16) {
        return;
    }
    const int i = g.ceiling_count++;
    g.ceiling_ids[i] = id;
    g.ceiling_state[i] = kCeilAir;
    g.ceiling_flipped[i] = false;
}

void HouseClassCeilingInit(void* house_cat, const HouseClassRule* r) {
    long long id = 0;
    const int ceiling = (r && r->ceiling > 0 && g_setting_lunatic_ceiling_chance >= 0)
                            ? g_setting_lunatic_ceiling_chance
                            : (r ? r->ceiling : 0);
    if (!g_setting_house_class_gimmicks || !r || ceiling <= 0 || !ReadAt(house_cat, kHouseCatIdOffset, &id) || id <= 0 || HouseClassCeilingSlot(id) >= 0) {
        return;
    }
    const unsigned long long mix = static_cast<unsigned long long>(id) * 2654435761ull + static_cast<unsigned long long>(HouseClassToday() + 5) * 40503ull;
    if (static_cast<int>((mix >> 5) % 100) < ceiling) {
        HouseClassCeilingAdd(id);
    }
}

bool HouseClassCeilingActive(long long id) {
    const int slot = HouseClassCeilingSlot(id);
    return slot >= 0 && g_house_class.ceiling_state[slot] == kCeilUp;
}

bool HouseClassCeilingPlace(char* cat, void** room, void** room_transform, double* top, double* floor) {
    double room_y = 0.0;
    int height = 0;
    return !cat[kHouseCatHeldOffset] && cat[kHouseCatHomeOffset] && ReadAt(cat, kHouseCatHolderOffset, room) && *room &&
           ReadAt(*room, 0x38, room_transform) && *room_transform && ReadAt(*room_transform, 0x88, &room_y) &&
           ReadAt(*room, kRoomGridHeightOffset, &height) && height > 2 && height <= 64 &&
           (*top = room_y + height - 1, *floor = room_y + 1, true);
}

int HouseClassCeilingOn(char* cat) {
    HouseClassGimmicks& g = g_house_class;
    long long id = 0;
    if (g.ceiling_count == 0 || !cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) ||
        !ReadAt(cat, kHouseCatIdOffset, &id)) {
        return -1;
    }
    const int slot = HouseClassCeilingSlot(id);
    void* room = nullptr;
    void* room_transform = nullptr;
    double top = 0.0, floor = 0.0;
    return slot >= 0 && HouseClassCeilingPlace(cat, &room, &room_transform, &top, &floor) ? slot : -1;
}

void __fastcall Hook_HouseCatBody(void* body) {
    HouseClassGimmicks& g = g_house_class;
    char* b = static_cast<char*>(body);
    char* cat = nullptr;
    if (b && ReadAt(b, kBodyHouseCatOffset, &cat) && cat && HouseRoomCatSuppressPhysics(cat)) {
        if (IsWritableAddress(b + kBodySpeedXOffset, kBodyOnGroundOffset - kBodySpeedXOffset + 1)) {
            *reinterpret_cast<double*>(b + kBodySpeedXOffset) = 0.0;
            *reinterpret_cast<double*>(b + kBodySpeedYOffset) = 0.0;
            b[kBodyOnGroundOffset] = 1;
        }
        return;
    }
    void* timer = nullptr;
    void* clock = nullptr;
    double dt = 0.0, scale = 0.0, speed = 0.0;
    const int slot = g.ceiling_count > 0 && g.original_move && cat ? HouseClassCeilingOn(cat) : -1;
    if (slot >= 0 && ReadAt(b, 0x18, &timer) && timer && ReadAt(timer, 0x10, &dt) && ReadAt(b, 0x30, &scale) &&
        ReadAt(b, 0x28, &clock) && clock && ReadAt(clock, 0x28, &speed) &&
        IsWritableAddress(b + kBodySpeedYOffset, sizeof(double))) {
        *reinterpret_cast<double*>(b + kBodySpeedYOffset) += (1.0 + g_ceiling_tune.gravity) * dt * scale * speed * kHouseGravity;
        g.ceiling_body = body;
    }
    if (g.original_body) {
        g.original_body(body);
    }
    g.ceiling_body = nullptr;
}

unsigned char* __fastcall Hook_HouseCatMove(void* body, unsigned char* hits, double* step) {
    HouseClassGimmicks& g = g_house_class;
    void* transform = nullptr;
    double* y = nullptr;
    if (!g.original_move) {
        return hits;
    }
    char* cat = nullptr;
    void* room = nullptr;
    bool held_below = false;
    bool snap_up = false;
    double wanted_y = 0.0;
    if (body && g.move_depth == 0 && ReadAt(body, kBodyHouseCatOffset, &cat) && cat) {
        if (HouseRoomCatSuppressPhysics(cat)) {
            if (hits && IsWritableAddress(hits, 4)) {
                hits[0] = hits[1] = hits[2] = hits[3] = 0;
            }
            return hits;
        }
        if (ReadAt(cat, kHouseCatHolderOffset, &room) && !room && ReadAt(body, 0x38, &transform) && transform &&
            step && IsReadableAddress(step, 2 * sizeof(double)) &&
            IsWritableAddress(static_cast<char*>(transform) + 0x80, 2 * sizeof(double))) {
            const double cur_x = *reinterpret_cast<double*>(static_cast<char*>(transform) + 0x80);
            const double cur_y = *reinterpret_cast<double*>(static_cast<char*>(transform) + 0x88);
            const double next_x = cur_x + step[0];
            const double next_y = cur_y + step[1];
            if (HouseCatIsHeld(cat)) {
                if (next_y < 0.0) {
                    held_below = true;
                    wanted_y = next_y;
                }
            } else if (next_y < 0.0) {
                if (!HouseRoomTryCatchBasement(cat, next_x, next_y)) {
                    snap_up = true;
                }
            }
        }
    }
    transform = nullptr;
    if (body && body == g.ceiling_body && g.move_depth == 0 && ReadAt(body, 0x38, &transform) && transform &&
        IsWritableAddress(static_cast<char*>(transform) + 0x88, sizeof(double)) && hits && IsWritableAddress(hits, 2)) {
        y = reinterpret_cast<double*>(static_cast<char*>(transform) + 0x88);
    }
    const double shift = kHouseCatBoxHeight - g_ceiling_tune.feet_gap;
    if (y) {
        *y -= shift;
    }
    ++g.move_depth;
    unsigned char* out = g.original_move(body, hits, step);
    --g.move_depth;
    if (y) {
        *y += shift;
        const unsigned char top = hits[0];
        hits[0] = hits[1];
        hits[1] = top;
    }
    if (held_below && ReadAt(body, 0x38, &transform) && transform &&
        IsWritableAddress(static_cast<char*>(transform) + 0x88, 0x41)) {
        *reinterpret_cast<double*>(static_cast<char*>(transform) + 0x88) = wanted_y;
        static_cast<char*>(transform)[0xC8] = 1;
        if (hits && IsWritableAddress(hits, 2)) {
            hits[1] = 0;
        }
    } else if (snap_up && cat && ReadAt(body, 0x38, &transform) && transform &&
               IsWritableAddress(static_cast<char*>(transform) + 0x88, 0x41)) {
        *reinterpret_cast<double*>(static_cast<char*>(transform) + 0x88) = 0.0;
        static_cast<char*>(transform)[0xC8] = 1;
        if (IsWritableAddress(static_cast<char*>(body) + kBodySpeedYOffset, sizeof(double))) {
            double& vy = *reinterpret_cast<double*>(static_cast<char*>(body) + kBodySpeedYOffset);
            if (vy < 0.0) vy = 0.0;
        }
        void* ragdoll = nullptr;
        void* sim = nullptr;
        char* points = nullptr;
        unsigned int count = 0;
        if (ReadAt(cat, kHouseCatRagdollOffset, &ragdoll) && ragdoll && ReadAt(ragdoll, 0x38, &sim) && sim &&
            ReadAt(sim, kRagdollPointsOffset, &points) && points &&
            ReadAt(sim, kRagdollPointCountOffset, &count) && count > 0 && count < 64 &&
            IsWritableAddress(points, count * kRagdollPointStride)) {
            for (unsigned int k = 0; k < count; ++k) {
                char* pt = points + k * kRagdollPointStride;
                double& py = *reinterpret_cast<double*>(pt + kRagdollPointYOffset);
                double& prev_py = *reinterpret_cast<double*>(pt + kRagdollPointPrevYOffset);
                if (py < 0.0) py = 0.0;
                if (prev_py < 0.0) prev_py = 0.0;
            }
        }
    }
    return out;
}

void __fastcall Hook_RagdollSim(void* sim) {
    HouseClassGimmicks& g = g_house_class;
    if (g.ceiling_count > 0 && sim) {
        for (int i = 0; i < g.cat_count; ++i) {
            char* cat = static_cast<char*>(g.cats[i].house_cat);
            void* ragdoll = nullptr;
            void* own = nullptr;
            if (!cat || HouseClassCeilingSlot(g.cats[i].id) < 0 || !ReadAt(cat, kHouseCatRagdollOffset, &ragdoll) || !ragdoll ||
                !ReadAt(ragdoll, 0x38, &own) || own != sim) {
                continue;
            }
            char* points = nullptr;
            unsigned int count = 0;
            if (HouseClassCeilingOn(cat) >= 0 && ReadAt(sim, kRagdollPointsOffset, &points) && points &&
                ReadAt(sim, kRagdollPointCountOffset, &count) && count > 0 && count < 64 &&
                IsWritableAddress(points, count * kRagdollPointStride)) {
                for (unsigned int k = 0; k < count; ++k) {
                    *reinterpret_cast<double*>(points + k * kRagdollPointStride + kRagdollPointAccelYOffset) +=
                        (1.0 + g_ceiling_tune.ragdoll_pull) * kHouseGravity;
                }
                LogOnce(&g_logged_house_class_ragdoll, kOwner, "house_class: a ceiling cat's ragdoll falls up");
            }
            break;
        }
    }
    if (g.original_ragdoll) {
        g.original_ragdoll(sim);
    }
}

void HouseClassCeilingFlip(char* cat, int slot, bool down) {
    void* transform = nullptr;
    if (!ReadAt(cat, 0x40, &transform) || !transform ||
        !IsWritableAddress(static_cast<char*>(transform) + kTransformFlipYOffset, sizeof(double))) {
        return;
    }
    double& flip = *reinterpret_cast<double*>(static_cast<char*>(transform) + kTransformFlipYOffset);
    const double size = flip < 0.0 ? -flip : flip;
    flip = down ? -size : size;
    if (slot >= 0) {
        g_house_class.ceiling_flipped[slot] = down;
    }
}

void HouseClassCeilingOff(char* cat, int slot) {
    HouseClassGimmicks& g = g_house_class;
    g.ceiling_ids[slot] = 0;
    g.ceiling_state[slot] = kCeilOff;
    if (cat) {
        HouseClassCeilingFlip(cat, slot, false);
    }
}

void HouseClassCeilingWalkTarget(char* cat, double cat_y) {
    void* room = nullptr;
    void* room_transform = nullptr;
    double room_y = 0.0;
    int width = 0, state = 0;
    int* target = reinterpret_cast<int*>(cat + 0xF0);
    if (!ReadAt(cat, kHouseCatStateOffset, &state) || state != 7 || !ReadAt(cat, kHouseCatHolderOffset, &room) || !room ||
        !ReadAt(room, 0x38, &room_transform) || !room_transform || !ReadAt(room_transform, 0x88, &room_y) ||
        !ReadAt(room, 0xF0, &width) || width < 3 || width > 256 || cat_y < room_y ||
        !IsWritableAddress(target, 2 * sizeof(int))) {
        return;
    }
    const int row = static_cast<int>(cat_y - room_y + 0.5);
    const double margin = g_ceiling_tune.walk_margin > 0.0f ? g_ceiling_tune.walk_margin : 0.0;
    const double first = 0.5 + margin;
    int lo = static_cast<int>(first);
    lo += first > lo ? 1 : 0;
    const int hi = static_cast<int>(width - 1.5 - margin);
    if (lo > hi) {
        *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 2;
        return;
    }
    if (target[1] == row && target[0] >= lo && target[0] <= hi) {
        return;
    }
    if (target[0] < lo || target[0] > hi) {
        target[0] = lo + HouseClassRoll(hi - lo + 1);
    }
    target[1] = row;
    LogOnce(&g_logged_house_class_ceiling_walk, kOwner, "house_class: a ceiling cat walks along the ceiling");
}

void __fastcall Hook_HouseCatUpdate(void* house_cat) {
    HouseClassGimmicks& g = g_house_class;
    char* cat = static_cast<char*>(house_cat);
    if (IsWritableAddress(cat + kHouseCatGravityOffset, sizeof(double)) &&
        *reinterpret_cast<double*>(cat + kHouseCatGravityOffset) < 0.0) {
        *reinterpret_cast<double*>(cat + kHouseCatGravityOffset) = -*reinterpret_cast<double*>(cat + kHouseCatGravityOffset);
    }
    const int slot = HouseClassCeilingOn(cat);
    void* body = nullptr;
    char* b = slot >= 0 && ReadAt(cat, kHouseCatBodyOffset, &body) && body &&
              IsWritableAddress(static_cast<char*>(body) + kBodySpeedXOffset, kBodyOnGroundOffset - kBodySpeedXOffset + 1)
                  ? static_cast<char*>(body)
                  : nullptr;
    double* vy = b ? reinterpret_cast<double*>(b + kBodySpeedYOffset) : nullptr;
    double mirrored = 0.0;
    bool mirror = false;
    const bool landed_before = b && cat[kHouseCatLandedOffset];
    if (b) {
        void* transform = nullptr;
        double y = 0.0;
        if (ReadAt(cat, 0x40, &transform) && transform && ReadAt(transform, 0x88, &y)) {
            HouseClassCeilingWalkTarget(cat, y);
        }
        if (!b[kBodyOnGroundOffset] && !cat[kHouseCatFlungOffset] && g_ceiling_tune.flip) {
            mirror = true;
            mirrored = -*vy;
            *vy = mirrored;
        }
    }
    if (g.original_update) {
        g.original_update(house_cat);
    }
    if (mirror && *vy == mirrored) {
        *vy = -mirrored;
    }
    HouseRoomAfterCatUpdate(house_cat);
    LardAfterUpdate(house_cat);
    const int now = HouseClassCeilingOn(cat);
    if (now >= 0 && b) {
        void* room = nullptr;
        void* room_transform = nullptr;
        void* transform = nullptr;
        double top = 0.0, floor = 0.0, y = 0.0;
        const bool up = b[kBodyOnGroundOffset] && HouseClassCeilingPlace(cat, &room, &room_transform, &top, &floor) &&
                        ReadAt(cat, 0x40, &transform) && transform && ReadAt(transform, 0x88, &y) && y > top - 1.0;
        g.ceiling_state[now] = up ? kCeilUp : kCeilAir;
        HouseClassCeilingFlip(cat, now, g_ceiling_tune.flip && !cat[kHouseCatFlungOffset]);
        if (up && !landed_before && cat[kHouseCatLandedOffset]) {
            HouseClassPlay(cat, "REATXMaPlop");
            LogOnce(&g_logged_house_class_ceiling, kOwner, "house_class: a cat fell up and plopped onto the ceiling");
        }
        return;
    }
    if (slot >= 0) {
        HouseClassCeilingFlip(cat, slot, false);
        return;
    }
    void* transform = nullptr;
    double flip = 1.0;
    if (ReadAt(cat, 0x40, &transform) && transform && ReadAt(transform, kTransformFlipYOffset, &flip) && flip == -1.0) {
        HouseClassCeilingFlip(cat, -1, false);
    }
}

bool MoundRoomIgnoresCrowding(void* room);
void __fastcall Hook_RoomComfort(void* room) {
    HouseClassGimmicks& g = g_house_class;
    long long before = 0, after = 0;
    ReadAt(room, kRoomComfortDayOffset, &before);
    int real_count=0; const bool rug=MoundRoomIgnoresCrowding(room);
    const bool adjusted=rug && ReadAt(room,kRoomCatCountOffset,&real_count) && real_count>4 &&
        IsWritableAddress(static_cast<char*>(room)+kRoomCatCountOffset,sizeof(int));
    if(adjusted)*reinterpret_cast<int*>(static_cast<char*>(room)+kRoomCatCountOffset)=4;
    if (g.original_comfort) g.original_comfort(room);
    if(adjusted)*reinterpret_cast<int*>(static_cast<char*>(room)+kRoomCatCountOffset)=real_count;
    ReadAt(room, kRoomComfortDayOffset, &after);
    char* r = static_cast<char*>(room);
    if (before == after || g.rule_count == 0 || !IsWritableAddress(r + kRoomComfortOffset, 16)) {
        return;
    }
    int cats_in_room = 0;
    ReadAt(room, kRoomCatCountOffset, &cats_in_room);
    double comfort = *reinterpret_cast<double*>(r + kRoomComfortOffset);
    double crowding = rug ? 1.0 : 1.0 - 0.1 * (cats_in_room > 4 ? cats_in_room - 4 : 0);
    bool changed = false;
    for (int i = 0; i < g.cat_count; ++i) {
        if (g.cats[i].room != room) {
            continue;
        }
        const HouseClassRule* rule = HouseClassRuleOf(HouseClassData(g.cats[i].id));
        if (!rule) {
            continue;
        }
        if (rule->furniture != 100) {
            comfort += (comfort - crowding) * (rule->furniture - 100) / 100.0;
            changed = true;
        }
        if (rule->crowd || rule->comfort) {
            comfort -= 0.1 * rule->crowd + rule->comfort / 100.0;
            changed = true;
        }
    }
    if (changed) {
        *reinterpret_cast<double*>(r + kRoomComfortOffset) = comfort;
        *reinterpret_cast<double*>(r + kRoomDiscomfortOffset) = 1.0 - comfort;
        LogOnce(&g_logged_house_class_comfort, kOwner, "house_class: a class changed a room's Comfort");
    }
}

void InstallHouseClassHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    HouseClassGimmicks& g = g_house_class;
    g.day = -1;
    if (g.rule_count == 0) {
        return;
    }
    if (!PrologueMatches(game_base, kCatByIdRva, kExpectedCatByIdPrologue, sizeof(kExpectedCatByIdPrologue))) {
        Log(kOwner, "house_class: cat list bytes did not match; off");
        g.rule_count = 0;
        return;
    }
    g.cat_by_id = reinterpret_cast<CatByIdFn>(game_base + kCatByIdRva);
    if (PrologueMatches(game_base, kCatRemoveInjuryRva, kExpectedCatInjuryPrologue, sizeof(kExpectedCatInjuryPrologue)) ||
        IsMewjectorHookEntry(game_base, kCatRemoveInjuryRva)) {
        g.remove_injury = reinterpret_cast<CatInjuryFn>(game_base + kCatRemoveInjuryRva);
    }
    if (PrologueMatches(game_base, kCatAddInjuryRva, kExpectedCatInjuryPrologue, sizeof(kExpectedCatInjuryPrologue)) ||
        IsMewjectorHookEntry(game_base, kCatAddInjuryRva)) {
        g.add_injury = reinterpret_cast<CatInjuryFn>(game_base + kCatAddInjuryRva);
    }
    void* original = nullptr;
    if (!g_original_cat_fight_want &&
        (PrologueMatches(game_base, kCatFightWantRva, kExpectedCatFightWantPrologue, sizeof(kExpectedCatFightWantPrologue)) ||
         IsMewjectorHookEntry(game_base, kCatFightWantRva)) &&
        api.install_hook(kCatFightWantRva, 0, reinterpret_cast<void*>(&Hook_CatFightWant), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_cat_fight_want = reinterpret_cast<CatFightWantFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kRoomComfortRva, kExpectedCatTalkRoomRefreshPrologue,
                         sizeof(kExpectedCatTalkRoomRefreshPrologue)) ||
         IsMewjectorHookEntry(game_base, kRoomComfortRva)) &&
        api.install_hook(kRoomComfortRva, 0, reinterpret_cast<void*>(&Hook_RoomComfort), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_comfort = reinterpret_cast<CatTalkRoomRefreshFn>(original);
    }
    if (PrologueMatches(game_base, kInventoryMoveRva, kExpectedInventoryMovePrologue, sizeof(kExpectedInventoryMovePrologue))) {
        g.move_item = reinterpret_cast<InventoryMoveFn>(game_base + kInventoryMoveRva);
    }
    if (PrologueMatches(game_base, kLawTrashEraseRva, kExpectedLawTrashErase, sizeof(kExpectedLawTrashErase))) {
        g_inventory_erase = reinterpret_cast<LawTrashEraseFn>(game_base + kLawTrashEraseRva);
    }
    if (PrologueMatches(game_base, kHouseCatCellRva, kExpectedHouseCatCellPrologue, sizeof(kExpectedHouseCatCellPrologue))) {
        g.cat_cell = reinterpret_cast<HouseCatCellFn>(game_base + kHouseCatCellRva);
    }
    if (PrologueMatches(game_base, kHouseAliasEntryRva, kExpectedHouseAliasEntryPrologue, sizeof(kExpectedHouseAliasEntryPrologue))) {
        g.alias_entry = reinterpret_cast<HouseAliasFn>(game_base + kHouseAliasEntryRva);
    }
    if (PrologueMatches(game_base, kAnimWalkAliasRva, kExpectedAnimWalkAliasPrologue, sizeof(kExpectedAnimWalkAliasPrologue))) {
        g.walk_entry = reinterpret_cast<HouseWalkAliasFn>(game_base + kAnimWalkAliasRva);
    }
    if (PrologueMatches(game_base, kAnimPlayRva, kExpectedAnimPlayPrologue, sizeof(kExpectedAnimPlayPrologue)) ||
        IsMewjectorHookEntry(game_base, kAnimPlayRva)) {
        g.anim_play = reinterpret_cast<AnimPlayFn>(game_base + kAnimPlayRva);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kHouseCatInitRva, kExpectedHouseCatInitPrologue, sizeof(kExpectedHouseCatInitPrologue)) ||
         IsMewjectorHookEntry(game_base, kHouseCatInitRva)) &&
        api.install_hook(kHouseCatInitRva, 0, reinterpret_cast<void*>(&Hook_HouseCatInit), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_init = reinterpret_cast<HouseCatInitFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kCorpseEatenRva, kExpectedCorpseEatenPrologue, sizeof(kExpectedCorpseEatenPrologue)) ||
         IsMewjectorHookEntry(game_base, kCorpseEatenRva)) &&
        api.install_hook(kCorpseEatenRva, 0, reinterpret_cast<void*>(&Hook_CorpseEaten), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_corpse = reinterpret_cast<CorpseEatenFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kRoomPoopRva, kExpectedRoomPoopPrologue, sizeof(kExpectedRoomPoopPrologue)) ||
         IsMewjectorHookEntry(game_base, kRoomPoopRva)) &&
        api.install_hook(kRoomPoopRva, 0, reinterpret_cast<void*>(&Hook_RoomPoop), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_poop = reinterpret_cast<RoomPoopFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kNpcAcceptsCatRva, kExpectedNpcAcceptsCatPrologue, sizeof(kExpectedNpcAcceptsCatPrologue)) ||
         IsMewjectorHookEntry(game_base, kNpcAcceptsCatRva)) &&
        api.install_hook(kNpcAcceptsCatRva, 0, reinterpret_cast<void*>(&Hook_NpcAcceptsCat), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_accepts = reinterpret_cast<NpcAcceptsCatFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kHouseCatUpdateRva, kExpectedHouseCatUpdatePrologue, sizeof(kExpectedHouseCatUpdatePrologue)) ||
         IsMewjectorHookEntry(game_base, kHouseCatUpdateRva)) &&
        api.install_hook(kHouseCatUpdateRva, 0, reinterpret_cast<void*>(&Hook_HouseCatUpdate), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_update = reinterpret_cast<HouseCatUpdateFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kRagdollSimRva, kExpectedRagdollSimPrologue, sizeof(kExpectedRagdollSimPrologue)) ||
         IsMewjectorHookEntry(game_base, kRagdollSimRva)) &&
        api.install_hook(kRagdollSimRva, 0, reinterpret_cast<void*>(&Hook_RagdollSim), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_ragdoll = reinterpret_cast<RagdollSimFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kHouseCatBodyStepRva, kExpectedHouseCatBodyStepPrologue, sizeof(kExpectedHouseCatBodyStepPrologue)) ||
         IsMewjectorHookEntry(game_base, kHouseCatBodyStepRva)) &&
        api.install_hook(kHouseCatBodyStepRva, 0, reinterpret_cast<void*>(&Hook_HouseCatBody), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_body = reinterpret_cast<HouseCatBodyFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kHouseCatMoveRva, kExpectedHouseCatMovePrologue, sizeof(kExpectedHouseCatMovePrologue)) ||
         IsMewjectorHookEntry(game_base, kHouseCatMoveRva)) &&
        api.install_hook(kHouseCatMoveRva, 0, reinterpret_cast<void*>(&Hook_HouseCatMove), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g.original_move = reinterpret_cast<HouseCatMoveFn>(original);
    }
    char text[300];
    wsprintfA(text, "house_class: %d class lines, fight urge %s, comfort %s, injuries %s, walks %s, corpses %s, poop %s, organ %s, gravity %s", g.rule_count,
              g_original_cat_fight_want ? "on" : "off", g.original_comfort ? "on" : "off",
              g.add_injury && g.remove_injury ? "on" : "off", g.original_init && g.walk_entry ? "on" : "off",
              g.original_corpse ? "on" : "off", g.original_poop ? "on" : "off", g.original_accepts ? "on" : "off",
              g.original_update && g.original_body && g.original_ragdoll && g.original_move ? "on" : "off");
    Log(kOwner, text);
}
