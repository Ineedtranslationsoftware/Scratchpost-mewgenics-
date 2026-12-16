constexpr int kMaxBondCats = 320;
constexpr int kMaxBondPending = 64;
constexpr int kMaxBondClassMods = 64;
constexpr float kNoBond = -1000.0f;
constexpr int kBondLovesOffset = 0xBC8;
constexpr int kBondHatesOffset = 0xBD8;
constexpr int kBondBodySexOffset = 0x58;
constexpr int kBondGenderOffset = 0x5C;
constexpr int kBondDayOffset = 0x580;
constexpr int kBondRoomComfortOffset = 0x120;
constexpr int kBondBirthDayOffset = 0xC38;
constexpr int kBondDisorderOffsets[2] = {0x960, 0x988};
constexpr ULONGLONG kBondPathCheckMs = 4000;
constexpr ULONGLONG kBondTerritoryMs = 3000;
constexpr ULONGLONG kBondFeelCacheMs = 1500;
constexpr int kMaxBondTerritories = 64;
constexpr int kMaxBondFeelCache = 32;
constexpr std::uint32_t kHouseFeelingRva = 0x20D230;
constexpr unsigned char kExpectedHouseFeelingPrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20};
constexpr std::uint32_t kCatFightWantRva = 0xD7860;
constexpr unsigned char kExpectedCatFightWantPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x30, 0x48, 0x8B, 0x81, 0x48, 0x0C, 0x00,
};
constexpr int kHouseCatAnimatorOffset = 0x68;
constexpr int kHouseCatStateOffset = 0x94;
constexpr int kHouseCatHeldOffset = 0xDA;
constexpr int kAnimatorFacingOffset = 0x14C;
constexpr const char* kBondInjuryNames[12] = {"str", "dex", "con", "int", "cha", "spd", "lck",
                                              "burned", "bleeding", "poisoned", "cursed", "radiated"};
enum BondMoment { kMomentGroom, kMomentPlay, kMomentHiss, kMomentSwat, kMomentAnswer, kMomentFurniture, kMomentShared,
                  kMomentCount };
constexpr int kFurniturePieceType = 0x3F2;
constexpr int kPieceRoomOffset = 0x48;
constexpr int kPieceShapeOffset = 0x50;
constexpr int kPieceDataOffset = 0x318;
constexpr int kPieceShapeSize = 24;
constexpr std::uint32_t kPieceCellRva = 0x3009B0;
constexpr unsigned char kExpectedPieceCellPrologue[] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40,
                                                        0x48, 0x8B, 0x49, 0x38};
constexpr std::uint32_t kHouseCatCellRva = 0x20C7D0;
constexpr unsigned char kExpectedHouseCatCellPrologue[] = {0x4C, 0x8B, 0x41, 0x40, 0x0F, 0x57, 0xD2, 0x48, 0x8B, 0x81,
                                                           0xE8, 0x00, 0x00, 0x00};
constexpr int kHouseCatTimerOffset = 0xC0;
constexpr int kMaxBondPieces = 160;
constexpr int kMaxBondFurnitureRules = 32;
constexpr ULONGLONG kBondActivityMs = 1000;
constexpr ULONGLONG kBondShareMs = 20000;
constexpr int kMaxFurnitureClips = 12;
enum BondRest { kRestNone = 0, kRestSit = 4, kRestLay = 5, kRestSleep = 6 };
struct BondFurnitureRule {
    char match[24];
    char clips[kMaxFurnitureClips][16];
    int clip_count;
    int rest;
    int trait;
    int chance;
    bool face;
};
struct BondPiece {
    void* piece;
    void* room;
    int minx, maxx, miny, maxy;
    int rule;
    long long last_user;
    ULONGLONG last_tick;
};
using PieceCellFn = int*(__fastcall*)(void* piece, int* out, std::uint64_t cell, void* grid);
using HouseCatCellFn = int*(__fastcall*)(void* house_cat, int* out);

enum BondTrait { kSkittish, kOutgoing, kBossy, kImpulsive, kFriendly, kTraitCount };
constexpr const char* kBondTraitNames[kTraitCount] = {"skittish", "outgoing", "bossy", "impulsive", "friendly"};
constexpr char kBondTraitLetters[kTraitCount] = {'S', 'O', 'B', 'I', 'F'};

struct BondCat {
    long long id;
    int trait[kTraitCount];
    int group;
    long long first_day, last_seen;
    long long mom, dad;
    long long tended_day;
    long long grief_until;
    int flags;
    bool used;
    bool newcomer;
    bool kitten;
};
struct BondTerritory {
    int group;
    void* room;
    int count;
};
struct BondFeel {
    void* a;
    void* b;
    int result;
    bool bully;
    ULONGLONG tick;
};
struct BondPair {
    long long a, b;
};
struct BondBirth {
    void* child;
    long long mom, dad, day;
};
struct CatBondRules {
    bool on;
    int fade, same_group, other_group, family, stranger, loves, hates, nudge, room;
    int litter, fight, jealous, join, join_chance, leave, leave_chance, kitten_days, forget_days;
    int like, dislike, territory, loves_at, hates_at, want, fightiness;
    int groom, play, hiss, bully, bully_bond, tend, grief_days, grief_bond, cannibal;
    int activity, activity_per, share;
    int group_sleep, group_fight, group_back, group_kill;
};
constexpr int kMaxBondConditions = 128;
constexpr int kBondSlotsOffset = 0x910;
constexpr int kBondSlotCount = 4;
constexpr int kBondSlotSize = 0x28;
struct BondCondition {
    char id[kIdBufSize];
    int add[kTraitCount];
    int like, dislike;
    int daily;
    bool no_play;
};
struct BondConditionSum {
    int add[kTraitCount];
    int like, dislike, daily;
    bool no_play;
};
struct BondClassMod {
    char cls[kIdBufSize];
    int add[kTraitCount];
};
struct CatBonds {
    CatBondRules rules;
    BondClassMod mods[kMaxBondClassMods];
    int mod_count;
    BondCat cats[kMaxBondCats];
    float bond[kMaxBondCats][kMaxBondCats];
    int next_group;
    long long day;
    bool loaded;
    char path[MAX_PATH * 2];
    ULONGLONG path_tick;
    BondBirth births[kMaxBondPending];
    int birth_count;
    BondPair litters[kMaxBondPending];
    int litter_count;
    BondPair fights[kMaxBondPending];
    int fight_count;
    BondPair wins[kMaxBondPending];
    int win_count;
    BondPair kills[kMaxBondPending];
    int kill_count;
    BondCondition conditions[kMaxBondConditions];
    int condition_count;
    unsigned int seed;
    BondTerritory territory[kMaxBondTerritories];
    int territory_count;
    ULONGLONG territory_tick;
    BondFeel feel[kMaxBondFeelCache];
    int feel_next;
    BondFeel last;
    BondFeel moment;
    int moment_kind;
    const char* moment_reply;
    int moments[kMomentCount];
    struct {
        void* animator;
        int index;
    } anims[kMaxBondCats];
    int anim_count;
    BondFurnitureRule furniture_rules[kMaxBondFurnitureRules];
    int furniture_rule_count;
    BondPiece pieces[kMaxBondPieces];
    int piece_count;
    void* scene;
    ULONGLONG activity_tick;
};
using HouseFeelingFn = std::uint64_t(__fastcall*)(void* a, void* b);
using CatFightWantFn = double(__fastcall*)(void* cat, void* other);
CatBonds g_bonds = {};
constexpr int kNoteFields = 5;
struct BondNote {
    bool on;
    int x, y, scale;
    unsigned char* clip;
    unsigned char* root;
    int slot;
    long long cat_id;
    ULONGLONG fill_tick, tried_tick;
    char name[16];
    int attaches;
    bool shown;
};
BondNote g_bond_note = {};
CatByIdFn g_bond_cat_by_id = nullptr;
CatTalkRoomRefreshFn g_bond_room_refresh = nullptr;
HouseFeelingFn g_original_house_feeling = nullptr;
CatFightWantFn g_original_cat_fight_want = nullptr;
AnimPlayFn g_bond_anim_play = nullptr;
CatInjuryFn g_bond_remove_injury = nullptr;
PieceCellFn g_bond_piece_cell = nullptr;
HouseCatCellFn g_bond_cat_cell = nullptr;
StatByNameFn g_bond_stat_by_name = nullptr;
volatile LONG g_logged_bond_scene = 0;
volatile LONG g_logged_bond_full = 0;

void BuildCatBondRules() {
    CatBonds& s = g_bonds;
    CatBondRules& r = s.rules;
    r = {};
    s.mod_count = 0;
    s.furniture_rule_count = 0;
    s.condition_count = 0;
    g_bond_note.on = false;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        const char* a = rule.args;
        if (TextEquals(rule.type, "cat_bonds")) {
            r.on = TextEquals(rule.passive, "on");
            r.fade = RuleArgInt(a, "fade", 10);
            r.same_group = RuleArgInt(a, "same_group", 15);
            r.other_group = RuleArgInt(a, "other_group", -10);
            r.family = RuleArgInt(a, "family", 25);
            r.stranger = RuleArgInt(a, "stranger", -30);
            r.loves = RuleArgInt(a, "loves", 30);
            r.hates = RuleArgInt(a, "hates", -30);
            r.nudge = RuleArgInt(a, "nudge", 10);
            r.room = RuleArgInt(a, "room", 1);
            r.litter = RuleArgInt(a, "litter", 20);
            r.fight = RuleArgInt(a, "fight", -25);
            r.jealous = RuleArgInt(a, "jealous", -15);
            r.join = RuleArgInt(a, "join", 40);
            r.join_chance = RuleArgInt(a, "join_chance", 25);
            r.leave = RuleArgInt(a, "leave", -40);
            r.leave_chance = RuleArgInt(a, "leave_chance", 25);
            r.kitten_days = RuleArgInt(a, "kitten_days", 5);
            r.forget_days = RuleArgInt(a, "forget_days", 20);
            r.like = RuleArgInt(a, "like", 35);
            r.dislike = RuleArgInt(a, "dislike", -35);
            r.territory = RuleArgInt(a, "territory", 15);
            r.loves_at = RuleArgInt(a, "loves_at", 50);
            r.hates_at = RuleArgInt(a, "hates_at", -50);
            r.want = RuleArgInt(a, "want", 50);
            r.fightiness = RuleArgInt(a, "fightiness", 50);
            r.groom = RuleArgInt(a, "groom", 5);
            r.play = RuleArgInt(a, "play", 3);
            r.hiss = RuleArgInt(a, "hiss", -5);
            r.bully = RuleArgInt(a, "bully", 10);
            r.bully_bond = RuleArgInt(a, "bully_bond", -50);
            r.tend = RuleArgInt(a, "tend", 25);
            r.grief_days = RuleArgInt(a, "grief_days", 2);
            r.grief_bond = RuleArgInt(a, "grief_bond", 40);
            r.cannibal = RuleArgInt(a, "cannibal", -20);
            r.activity = RuleArgInt(a, "activity", 2);
            r.activity_per = RuleArgInt(a, "activity_per", 1);
            r.share = RuleArgInt(a, "share", 10);
            r.group_sleep = RuleArgInt(a, "group_sleep", 2);
            r.group_fight = RuleArgInt(a, "group_fight", 15);
            r.group_back = RuleArgInt(a, "group_back", -10);
            r.group_kill = RuleArgInt(a, "group_kill", -30);
        } else if (TextEquals(rule.type, "cat_condition") && s.condition_count >= kMaxBondConditions) {
            Log(kOwner, "cat_bonds: more than 128 cat_condition lines; the rest are left out");
        } else if (TextEquals(rule.type, "cat_condition") && rule.passive[0]) {
            BondCondition& c = s.conditions[s.condition_count++];
            c = {};
            CopyRuleText(c.id, kIdBufSize, rule.passive);
            for (int t = 0; t < kTraitCount; ++t) {
                c.add[t] = RuleArgInt(a, kBondTraitNames[t], 0);
            }
            c.like = RuleArgInt(a, "like", 0);
            c.dislike = RuleArgInt(a, "dislike", 0);
            c.daily = RuleArgInt(a, "daily", 0);
            c.no_play = RuleArgInt(a, "no_play", 0) != 0;
        } else if (TextEquals(rule.type, "cat_note")) {
            BondNote& n = g_bond_note;
            n.on = TextEquals(rule.passive, "on");
            n.x = RuleArgInt(a, "x", -655);
            n.y = RuleArgInt(a, "y", 130);
            n.scale = RuleArgInt(a, "scale", 100);
        } else if (TextEquals(rule.type, "cat_furniture") && rule.passive[0] &&
                   s.furniture_rule_count < kMaxBondFurnitureRules) {
            BondFurnitureRule& f = s.furniture_rules[s.furniture_rule_count];
            f = {};
            CopyRuleText(f.match, sizeof(f.match), rule.passive);
            char clip_list[256] = {};
            if (GetRuleArg(a, "clip", clip_list, sizeof(clip_list))) {
                const char* p = clip_list;
                while (*p && f.clip_count < kMaxFurnitureClips) {
                    const char* start = p;
                    while (*p && *p != ',') {
                        ++p;
                    }
                    const SIZE_T len = static_cast<SIZE_T>(p - start);
                    if (len > 0 && len < sizeof(f.clips[0])) {
                        CopyRuleToken(f.clips[f.clip_count], sizeof(f.clips[0]), start, len);
                        ++f.clip_count;
                    }
                    if (*p == ',') {
                        ++p;
                    }
                }
            }
            char text[16] = {};
            GetRuleArg(a, "rest", text, sizeof(text));
            f.rest = TextEquals(text, "sit") ? kRestSit : TextEquals(text, "lay") ? kRestLay
                     : TextEquals(text, "sleep") ? kRestSleep : kRestNone;
            text[0] = 0;
            GetRuleArg(a, "trait", text, sizeof(text));
            f.trait = -1;
            for (int t = 0; t < kTraitCount; ++t) {
                f.trait = TextEquals(text, kBondTraitNames[t]) ? t : f.trait;
            }
            f.chance = RuleArgInt(a, "chance", 30);
            f.face = RuleArgInt(a, "face", 0) != 0;
            if (f.clip_count > 0 || f.rest != kRestNone) {
                ++s.furniture_rule_count;
            }
        } else if (TextEquals(rule.type, "cat_personality") && rule.passive[0] && s.mod_count < kMaxBondClassMods) {
            BondClassMod& m = s.mods[s.mod_count++];
            CopyRuleText(m.cls, kIdBufSize, rule.passive);
            for (int t = 0; t < kTraitCount; ++t) {
                m.add[t] = RuleArgInt(a, kBondTraitNames[t], 0);
            }
        }
    }
}

bool CatBondsWanted() {
    return g_bonds.rules.on && g_setting_house_bonds;
}

int BondClamp(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

int BondRoll(int range) {
    CatBonds& s = g_bonds;
    s.seed = s.seed * 1664525u + 1013904223u;
    return range > 0 ? static_cast<int>((s.seed >> 8) % static_cast<unsigned int>(range)) : 0;
}

char* BondCatData(long long id) {
    void* director = nullptr;
    void* cats = nullptr;
    if (!g_bond_cat_by_id || id <= 0 ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &director) ||
        !director || !ReadAt(director, kProgressCatsOffset, &cats) || !cats) {
        return nullptr;
    }
    void* data = g_bond_cat_by_id(cats, static_cast<std::uint64_t>(id));
    return data && IsReadableAddress(data, 0xC58) ? static_cast<char*>(data) : nullptr;
}

long long BondDataId(const void* data) {
    long long id = 0;
    ReadAt(data, kCatDataCatIdOffset, &id);
    return id;
}

void BondCatName(long long id, char* out, int cap) {
    out[0] = 0;
    const char* data = BondCatData(id);
    SIZE_T size = 0, wide_cap = 0;
    if (!data || !ReadAt(data + kCatDataNameOffset, 0x10, &size) || !ReadAt(data + kCatDataNameOffset, 0x18, &wide_cap) ||
        size == 0 || size > 60) {
        return;
    }
    const wchar_t* text = wide_cap > 7 ? *reinterpret_cast<const wchar_t* const*>(data + kCatDataNameOffset)
                                       : reinterpret_cast<const wchar_t*>(data + kCatDataNameOffset);
    if (!text || !IsReadableAddress(text, size * sizeof(wchar_t))) {
        return;
    }
    const int n = WideCharToMultiByte(CP_UTF8, 0, text, static_cast<int>(size), out, cap - 1, nullptr, nullptr);
    out[n > 0 ? n : 0] = 0;
}

int BondIndex(long long id) {
    if (!id) {
        return -1;
    }
    for (int i = 0; i < kMaxBondCats; ++i) {
        if (g_bonds.cats[i].used && g_bonds.cats[i].id == id) {
            return i;
        }
    }
    return -1;
}

void BondClearSlot(int i) {
    CatBonds& s = g_bonds;
    s.cats[i] = {};
    for (int j = 0; j < kMaxBondCats; ++j) {
        s.bond[i][j] = kNoBond;
        s.bond[j][i] = kNoBond;
    }
}

int BondAddCat(long long id) {
    for (int i = 0; i < kMaxBondCats; ++i) {
        if (!g_bonds.cats[i].used) {
            BondClearSlot(i);
            g_bonds.cats[i].used = true;
            g_bonds.cats[i].id = id;
            g_bonds.cats[i].tended_day = -1;
            g_bonds.cats[i].grief_until = -1;
            return i;
        }
    }
    LogOnce(&g_logged_bond_full, kOwner, "cat_bonds: 320 cats known, newer cats are left out");
    return -1;
}

void BondAdd(int i, int j, float amount) {
    CatBonds& s = g_bonds;
    if (i < 0 || j < 0 || i == j || s.bond[i][j] == kNoBond) {
        return;
    }
    float v = s.bond[i][j] + amount;
    v = v < -100.0f ? -100.0f : (v > 100.0f ? 100.0f : v);
    s.bond[i][j] = v;
    s.bond[j][i] = v;
}

bool BondFamily(const BondCat& a, const BondCat& b) {
    return (a.mom && (a.mom == b.id || a.mom == b.mom || a.mom == b.dad)) ||
           (a.dad && (a.dad == b.id || a.dad == b.mom || a.dad == b.dad)) ||
           (b.mom && b.mom == a.id) || (b.dad && b.dad == a.id);
}

float BondBaseline(int i, int j) {
    const CatBonds& s = g_bonds;
    const CatBondRules& r = s.rules;
    const BondCat& a = s.cats[i];
    const BondCat& b = s.cats[j];
    return static_cast<float>((a.group == b.group ? r.same_group : r.other_group) + (BondFamily(a, b) ? r.family : 0));
}

BondConditionSum BondConditionsOf(const char* data) {
    const CatBonds& s = g_bonds;
    BondConditionSum sum = {};
    const char* slots = data ? data + kBondSlotsOffset : nullptr;
    if (s.condition_count == 0 || !slots || !IsReadableAddress(slots, kBondSlotCount * kBondSlotSize)) {
        return sum;
    }
    for (int slot = 0; slot < kBondSlotCount; ++slot) {
        for (int c = 0; c < s.condition_count; ++c) {
            const BondCondition& k = s.conditions[c];
            if (!StdStringEquals(slots + slot * kBondSlotSize, k.id)) {
                continue;
            }
            for (int t = 0; t < kTraitCount; ++t) {
                sum.add[t] += k.add[t];
            }
            sum.like += k.like;
            sum.dislike += k.dislike;
            sum.daily += k.daily;
            sum.no_play = sum.no_play || k.no_play;
        }
    }
    return sum;
}

int BondTraitNow(int i, int t, const char* data) {
    const CatBonds& s = g_bonds;
    int v = s.cats[i].trait[t];
    if (data && IsReadableAddress(data + kCatDataClassStringOffset, 0x20)) {
        for (int m = 0; m < s.mod_count; ++m) {
            if (StdStringEquals(data + kCatDataClassStringOffset, s.mods[m].cls)) {
                v += s.mods[m].add[t];
                break;
            }
        }
    }
    v += BondConditionsOf(data).add[t];
    return BondClamp(v, 0, 10);
}

enum BondHabit { kHabitGroomer, kHabitSparrer, kHabitRummager, kHabitKlepto, kHabitBully, kHabitWeirdo,
                 kHabitHermit, kHabitLoafer, kHabitBouncer, kHabitWatchcat, kHabitDoorPopper,
                 kHabitTrashGobbler, kHabitInstigator, kHabitWingcat, kHabitCopycat, kHabitClinger,
                 kHabitShredder, kHabitHoarder, kHabitCount };
static_assert(kHabitCount == static_cast<int>(house_rework::JobCount),
              "BondHabit must match house_rework::Job");
static_assert(kHabitGroomer == static_cast<int>(house_rework::JobGroomer) &&
              kHabitSparrer == static_cast<int>(house_rework::JobSparrer) &&
              kHabitRummager == static_cast<int>(house_rework::JobRummager) &&
              kHabitKlepto == static_cast<int>(house_rework::JobKlepto) &&
              kHabitBully == static_cast<int>(house_rework::JobBully) &&
              kHabitWeirdo == static_cast<int>(house_rework::JobWeirdo) &&
              kHabitHermit == static_cast<int>(house_rework::JobHermit) &&
              kHabitLoafer == static_cast<int>(house_rework::JobLoafer) &&
              kHabitBouncer == static_cast<int>(house_rework::JobBouncer) &&
              kHabitWatchcat == static_cast<int>(house_rework::JobWatchcat) &&
              kHabitDoorPopper == static_cast<int>(house_rework::JobDoorPopper) &&
              kHabitTrashGobbler == static_cast<int>(house_rework::JobTrashGobbler) &&
              kHabitInstigator == static_cast<int>(house_rework::JobInstigator) &&
              kHabitWingcat == static_cast<int>(house_rework::JobWingcat) &&
              kHabitCopycat == static_cast<int>(house_rework::JobCopycat) &&
              kHabitClinger == static_cast<int>(house_rework::JobClinger) &&
              kHabitShredder == static_cast<int>(house_rework::JobShredder) &&
              kHabitHoarder == static_cast<int>(house_rework::JobHoarder),
              "BondHabit order must match house_rework::Job");
constexpr const char* kBondHabitKeys[kHabitCount] = {
    "CAT_NOTE_HABIT_GROOMER", "CAT_NOTE_HABIT_SPARRER", "CAT_NOTE_HABIT_RUMMAGER", "CAT_NOTE_HABIT_KLEPTO",
    "CAT_NOTE_HABIT_BULLY", "CAT_NOTE_HABIT_WEIRDO", "CAT_NOTE_HABIT_HERMIT", "CAT_NOTE_HABIT_LOAFER",
    "CAT_NOTE_HABIT_BOUNCER", "CAT_NOTE_HABIT_WATCHCAT", "CAT_NOTE_HABIT_DOOR_POPPER",
    "CAT_NOTE_HABIT_TRASH_GOBBLER", "CAT_NOTE_HABIT_INSTIGATOR", "CAT_NOTE_HABIT_WINGCAT",
    "CAT_NOTE_HABIT_COPYCAT", "CAT_NOTE_HABIT_CLINGER", "CAT_NOTE_HABIT_SHREDDER", "CAT_NOTE_HABIT_HOARDER",
};
house_plan::Override HouseCondition(const char* data) {
    bool rabies=false,depression=false;
    if(data) for(int off:kBondDisorderOffsets) {
        if(!IsReadableAddress(data+off,0x20)) return house_plan::Override::None;
        rabies |= StdStringEquals(data+off,"Rabies");
        depression |= StdStringEquals(data+off,"Depression");
    }
    if(rabies==depression) return house_plan::Override::None;
    return rabies ? house_plan::Override::Rabies : house_plan::Override::Depression;
}
int HouseCombo(int i,const char* data) {
    return house_rework::ComboID(
        BondTraitNow(i, kSkittish, data), BondTraitNow(i, kOutgoing, data), BondTraitNow(i, kBossy, data),
        BondTraitNow(i, kImpulsive, data), BondTraitNow(i, kFriendly, data),
        static_cast<std::uint64_t>(g_bonds.cats[i].id));
}
int BondHouseHabit(int i, const char* data) {
    {
        auto condition=HouseCondition(data);
        if(condition==house_plan::Override::Rabies) return house_rework::JobBully;
        if(condition==house_plan::Override::Depression) return house_rework::JobHermit;
    }
    return static_cast<int>(house_rework::DefaultJob(HouseCombo(i,data)));
}

void BondRandomTraits(BondCat& c) {
    for (int t = 0; t < kTraitCount; ++t) {
        c.trait[t] = (BondRoll(11) + BondRoll(11)) / 2;
    }
}

void BondMeet(int i, int j, const char* data_i, const char* data_j) {
    CatBonds& s = g_bonds;
    const CatBondRules& r = s.rules;
    const BondCat& a = s.cats[i];
    const BondCat& b = s.cats[j];
    float v = 0.0f;
    if ((a.newcomer && !a.kitten) || (b.newcomer && !b.kitten)) {
        v = static_cast<float>(r.stranger);
    } else {
        v = BondBaseline(i, j);
        long long loves = -1, hates = -1;
        if ((ReadAt(data_i, kBondLovesOffset, &loves) && loves == b.id) ||
            (ReadAt(data_j, kBondLovesOffset, &loves) && loves == a.id)) {
            v += static_cast<float>(r.loves);
        }
        if ((ReadAt(data_i, kBondHatesOffset, &hates) && hates == b.id) ||
            (ReadAt(data_j, kBondHatesOffset, &hates) && hates == a.id)) {
            v += static_cast<float>(r.hates);
        }
    }
    if (r.nudge > 0) {
        v += static_cast<float>(BondRoll(r.nudge * 2 + 1) - r.nudge);
    }
    v = v < -100.0f ? -100.0f : (v > 100.0f ? 100.0f : v);
    s.bond[i][j] = v;
    s.bond[j][i] = v;
}

void CatBondsReset() {
    CatBonds& s = g_bonds;
    for (int i = 0; i < kMaxBondCats; ++i) {
        s.cats[i] = {};
        for (int j = 0; j < kMaxBondCats; ++j) {
            s.bond[i][j] = kNoBond;
        }
    }
    s.next_group = 2;
    s.day = -1;
}

bool CatBondsPath(char* out, int cap) {
    if (!CardSavePath(out, cap)) {
        return false;
    }
    const int n = lstrlenA(out);
    const int suffix = lstrlenA(".reat_cards");
    if (n < suffix || lstrcmpiA(out + n - suffix, ".reat_cards") != 0 || n - suffix + lstrlenA(".reat_bonds") >= cap) {
        return false;
    }
    lstrcpyA(out + n - suffix, ".reat_bonds");
    return true;
}

const char* BondSkip(const char* c) {
    while (*c == ' ' || *c == '\t') {
        ++c;
    }
    return c;
}

bool BondReadInt(const char** cursor, long long* out) {
    const char* c = BondSkip(*cursor);
    const bool negative = *c == '-';
    if (negative) {
        ++c;
    }
    if (*c < '0' || *c > '9') {
        return false;
    }
    long long v = 0;
    while (*c >= '0' && *c <= '9') {
        v = v * 10 + (*c - '0');
        ++c;
    }
    *out = negative ? -v : v;
    *cursor = c;
    return true;
}

bool BondReadScore(const char** cursor, float* out) {
    const char* c = BondSkip(*cursor);
    const bool negative = *c == '-';
    long long whole = 0;
    if (!BondReadInt(cursor, &whole)) {
        return false;
    }
    float v = static_cast<float>(whole < 0 ? -whole : whole);
    c = *cursor;
    if (*c == '.' && c[1] >= '0' && c[1] <= '9') {
        v += static_cast<float>(c[1] - '0') / 10.0f;
        c += 2;
        while (*c >= '0' && *c <= '9') {
            ++c;
        }
        *cursor = c;
    }
    *out = negative ? -v : v;
    return true;
}

bool BondWord(const char** cursor, const char* word) {
    const char* c = *cursor;
    while (*word && *c == *word) {
        ++c;
        ++word;
    }
    if (*word || *c != ' ') {
        return false;
    }
    *cursor = c;
    return true;
}

void CatBondsLoadFile(const char* path) {
    CatBonds& s = g_bonds;
    CatBondsReset();
    s.loaded = true;
    lstrcpyA(s.path, path);
    char* text = ReadCardFile(path);
    if (!text) {
        Log(kOwner, "cat_bonds: no bonds file for this save yet");
        return;
    }
    int cats = 0, bonds = 0;
    for (const char* c = text; *c;) {
        long long v[14] = {};
        if (BondWord(&c, "day")) {
            BondReadInt(&c, &s.day);
        } else if (BondWord(&c, "next_group")) {
            if (BondReadInt(&c, &v[0]) && v[0] > 1) {
                s.next_group = static_cast<int>(v[0]);
            }
        } else if (BondWord(&c, "cat")) {
            int k = 0;
            while (k < 14 && BondReadInt(&c, &v[k])) {
                ++k;
            }
            const int i = k >= 11 && BondIndex(v[0]) < 0 ? BondAddCat(v[0]) : -1;
            if (i >= 0) {
                BondCat& cat = s.cats[i];
                for (int t = 0; t < kTraitCount; ++t) {
                    cat.trait[t] = BondClamp(static_cast<int>(v[1 + t]), 0, 10);
                }
                cat.group = static_cast<int>(v[6]);
                cat.first_day = v[7];
                cat.last_seen = v[8];
                cat.mom = v[9];
                cat.dad = v[10];
                cat.grief_until = k >= 12 ? v[11] : -1;
                cat.flags = k >= 13 ? static_cast<int>(v[12]) : 0;
                cat.tended_day = k >= 14 ? v[13] : -1;
                ++cats;
            }
        } else if (BondWord(&c, "bond")) {
            float score = 0.0f;
            if (BondReadInt(&c, &v[0]) && BondReadInt(&c, &v[1]) && BondReadScore(&c, &score)) {
                const int i = BondIndex(v[0]);
                const int j = BondIndex(v[1]);
                if (i >= 0 && j >= 0 && i != j) {
                    score = score < -100.0f ? -100.0f : (score > 100.0f ? 100.0f : score);
                    s.bond[i][j] = score;
                    s.bond[j][i] = score;
                    ++bonds;
                }
            }
        }
        while (*c && *c != '\n') {
            ++c;
        }
        if (*c) {
            ++c;
        }
    }
    HeapFree(GetProcessHeap(), 0, text);
    char line[160];
    wsprintfA(line, "cat_bonds: read %d cats and %d bonds (day %I64d)", cats, bonds, s.day);
    Log(kOwner, line);
}

void BondFormatScore(float v, char* out) {
    int tenths = static_cast<int>(v * 10.0f + (v < 0.0f ? -0.5f : 0.5f));
    const char* sign = tenths < 0 ? "-" : "";
    if (tenths < 0) {
        tenths = -tenths;
    }
    wsprintfA(out, "%s%d.%d", sign, tenths / 10, tenths % 10);
}

void CatBondsSave() {
    CatBonds& s = g_bonds;
    if (!s.loaded || !s.path[0]) {
        return;
    }
    int cats = 0;
    for (int i = 0; i < kMaxBondCats; ++i) {
        cats += s.cats[i].used ? 1 : 0;
    }
    const SIZE_T cap = static_cast<SIZE_T>(cats) * 200 + static_cast<SIZE_T>(cats) * cats * 24 + 1024;
    char* out = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, cap));
    if (!out) {
        return;
    }
    SIZE_T used = 0;
    used += wsprintfA(out + used,
                      "# ReAbandoned cat bonds (work in progress)\r\nversion 2\r\n"
                      "# cat <id> <skittish> <outgoing> <bossy> <impulsive> <friendly> <group> <first day> "
                      "<last seen> <mom> <dad> <grieves until> <flags> <tended day>\r\n# bond <id> <id> <score -100..100>\r\n"
                      "day %I64d\r\nnext_group %d\r\n",
                      s.day, s.next_group);
    for (int i = 0; i < kMaxBondCats && used + 200 < cap; ++i) {
        const BondCat& c = s.cats[i];
        if (!c.used) {
            continue;
        }
        char name[100];
        BondCatName(c.id, name, sizeof(name));
        used += wsprintfA(out + used, "cat %I64d %d %d %d %d %d %d %I64d %I64d %I64d %I64d %I64d %d %I64d # %s\r\n", c.id,
                          c.trait[0], c.trait[1], c.trait[2], c.trait[3], c.trait[4], c.group, c.first_day,
                          c.last_seen, c.mom, c.dad, c.grief_until, c.flags, c.tended_day, name);
    }
    for (int i = 0; i < kMaxBondCats; ++i) {
        for (int j = i + 1; j < kMaxBondCats && used + 64 < cap; ++j) {
            if (s.cats[i].used && s.cats[j].used && s.bond[i][j] != kNoBond) {
                char score[24];
                BondFormatScore(s.bond[i][j], score);
                used += wsprintfA(out + used, "bond %I64d %I64d %s\r\n", s.cats[i].id, s.cats[j].id, score);
            }
        }
    }
    char temp[MAX_PATH * 2 + 8];
    wsprintfA(temp,"%s.tmp",s.path);
    HANDLE file = CreateFileA(temp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    bool ok=false;
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written=0;
        ok=WriteFile(file,out,static_cast<DWORD>(used),&written,nullptr) && written==used && FlushFileBuffers(file);
        CloseHandle(file);
        if (ok) ok=MoveFileExA(temp,s.path,MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)!=0;
        if (!ok) DeleteFileA(temp);
    }
    if (!ok) Log(kOwner,"cat_bonds: atomic save failed; previous file preserved");
    HeapFree(GetProcessHeap(), 0, out);
}

void CatBondsBirth(void* child, void* parent_a, void* parent_b) {
    CatBonds& s = g_bonds;
    if (!CatBondsWanted() || !child || !parent_a || !parent_b) {
        return;
    }
    const long long a = BondDataId(parent_a);
    const long long b = BondDataId(parent_b);
    int sex_a = 0, sex_b = 0, gender_a = 0, gender_b = 0;
    ReadAt(parent_a, kBondBodySexOffset, &sex_a);
    ReadAt(parent_b, kBondBodySexOffset, &sex_b);
    ReadAt(parent_a, kBondGenderOffset, &gender_a);
    ReadAt(parent_b, kBondGenderOffset, &gender_b);
    const bool b_is_mom = (sex_b == 1 && sex_a != 1) || (sex_a == sex_b && gender_b == 1 && gender_a != 1);
    long long day = 0;
    ReadAt(PostCreatorDirector(), kBondDayOffset, &day);
    if (s.birth_count < kMaxBondPending) {
        s.births[s.birth_count++] = {child, b_is_mom ? b : a, b_is_mom ? a : b, day};
    }
    for (int i = 0; i < s.litter_count; ++i) {
        if ((s.litters[i].a == a && s.litters[i].b == b) || (s.litters[i].a == b && s.litters[i].b == a)) {
            return;
        }
    }
    if (s.litter_count < kMaxBondPending) {
        s.litters[s.litter_count++] = {a, b};
    }
}

void CatBondsNightFight(std::uint64_t a, std::uint64_t b) {
    CatBonds& s = g_bonds;
    if (CatBondsWanted() && a && b && s.fight_count < kMaxBondPending) {
        s.fights[s.fight_count++] = {static_cast<long long>(a), static_cast<long long>(b)};
    }
}

void CatBondsNightWin(std::uint64_t winner, std::uint64_t loser) {
    CatBonds& s = g_bonds;
    if (CatBondsWanted() && winner && loser && s.win_count < kMaxBondPending) {
        s.wins[s.win_count++] = {static_cast<long long>(winner), static_cast<long long>(loser)};
    }
}

void CatBondsNightKill(std::uint64_t killer, std::uint64_t victim) {
    CatBonds& s = g_bonds;
    if (CatBondsWanted() && killer && victim && s.kill_count < kMaxBondPending) {
        s.kills[s.kill_count++] = {static_cast<long long>(killer), static_cast<long long>(victim)};
    }
}

bool BondsReady() {
    return CatBondsWanted() && g_bonds.loaded && g_bonds.day >= 0;
}

int BondHouseIndex(void* house_cat, char** data) {
    long long id = 0;
    if (!ReadAt(house_cat, kHouseCatIdOffset, &id) || id <= 0) {
        return -1;
    }
    const int i = BondIndex(id);
    if (i >= 0 && data) {
        *data = BondCatData(id);
    }
    return i;
}

bool BondYoungKitten(int i) {
    const BondCat& c = g_bonds.cats[i];
    return c.mom && g_bonds.day - c.first_day < g_bonds.rules.kitten_days;
}

bool HouseClassNoGrief(long long id);

bool MoundIncineratorPlaced();
bool MoundDoorsOff();
void MoundChuteKittenGone(long long id, long long mom, long long dad, long long day);
void MoundUrnCatDied(long long id, const char* data, long long mom, long long dad);

constexpr int kTinkHouseSize = 15;
bool BondStakesLive() { return SaveHasFlag("reatTinkCats"); }
bool BondGracePeriod() { return CatBondsWanted() && !BondStakesLive(); }

bool BondGrieving(int i) {
    return g_bonds.cats[i].grief_until >= g_bonds.day && BondStakesLive() && !MoundIncineratorPlaced();
}

void* BondTerritoryOf(int group) {
    for (int t = 0; t < g_bonds.territory_count; ++t) {
        if (g_bonds.territory[t].group == group) {
            return g_bonds.territory[t].room;
        }
    }
    return nullptr;
}

int BondFeeling(int i, int j, const char* data_i, void* room_j) {
    const CatBonds& s = g_bonds;
    const CatBondRules& r = s.rules;
    const float bond = s.bond[i][j];
    if (bond == kNoBond) {
        return -1;
    }
    const BondConditionSum cond = BondConditionsOf(data_i);
    const float like_at = static_cast<float>(r.like - (BondTraitNow(i, kFriendly, data_i) - 5) * 3 - cond.like);
    float hate_at = static_cast<float>(r.dislike + (BondTraitNow(i, kSkittish, data_i) - 5) * 2 +
                                       (BondTraitNow(i, kBossy, data_i) - 5) * 2 + cond.dislike);
    if (s.cats[j].group != s.cats[i].group && room_j && room_j == BondTerritoryOf(s.cats[i].group)) {
        hate_at += static_cast<float>(r.territory);
    }
    if (bond >= like_at && !cond.no_play) {
        return 1;
    }
    return bond <= hate_at ? 2 : 0;
}

bool BondBullyRoll(int i, int j, const char* data_i, const char* data_j) {
    long long born_i = 0, born_j = 0;
    if (!data_i || !data_j || !ReadAt(data_i, kBondBirthDayOffset, &born_i) ||
        !ReadAt(data_j, kBondBirthDayOffset, &born_j) || born_i >= born_j) {
        return false;
    }
    const int mean = BondTraitNow(i, kBossy, data_i) + BondTraitNow(i, kImpulsive, data_i) - 10;
    return mean > 0 && BondRoll(1000) < g_bonds.rules.bully * mean;
}

std::uint64_t __fastcall Hook_HouseFeeling(void* a, void* b) {
    const std::uint64_t original = g_original_house_feeling ? g_original_house_feeling(a, b) : 0;
    CatBonds& s = g_bonds;
    if (!BondsReady() || !a || !b) {
        return original;
    }
    const ULONGLONG now = GetTickCount64();
    for (const BondFeel& f : s.feel) {
        if (f.a == a && f.b == b && now - f.tick < kBondFeelCacheMs) {
            s.last = f;
            return static_cast<std::uint64_t>(f.result);
        }
    }
    char* data_a = nullptr;
    char* data_b = nullptr;
    const int i = BondHouseIndex(a, &data_a);
    const int j = BondHouseIndex(b, &data_b);
    if (i < 0 || j < 0 || !data_a || !data_b) {
        return original;
    }
    void* room_b = nullptr;
    ReadAt(b, kHouseCatHolderOffset, &room_b);
    int result = 0;
    bool bully = false;
    if (BondYoungKitten(i)) {
        result = s.cats[i].mom == s.cats[j].id ? 1 : 0;
    } else {
        result = BondFeeling(i, j, data_a, room_b);
        if (result < 0) {
            return original;
        }
        if (result == 1 && BondGrieving(i)) {
            result = 0;
        }
        if (result != 1 && BondStakesLive() && BondBullyRoll(i, j, data_a, data_b)) {
            result = 2;
            bully = true;
        }
    }
    BondFeel& f = s.feel[s.feel_next];
    s.feel_next = (s.feel_next + 1) % kMaxBondFeelCache;
    f = {a, b, result, bully, now};
    s.last = f;
    return static_cast<std::uint64_t>(result);
}

double CatBondsWant(void* cat, void* other, double value) {
    if (!(value > 0.0) || !BondsReady() || !BondStakesLive()) {
        return value;
    }
    const int i = BondIndex(BondDataId(cat));
    const int j = BondIndex(BondDataId(other));
    if (i < 0 || j < 0 || g_bonds.bond[i][j] == kNoBond) {
        return value;
    }
    const double factor = 1.0 + g_bonds.bond[i][j] * g_bonds.rules.want / 10000.0;
    return value * (factor > 0.0 ? factor : 0.0);
}

double HouseClassFightWant(void* cat, void* other, double value);

double BondFightWant(void* cat, void* other, double value) {
    if (!BondsReady() || value == 0.0 || !BondStakesLive()) {
        return value;
    }
    const int i = BondIndex(BondDataId(cat));
    const int j = BondIndex(BondDataId(other));
    if (i < 0 || j < 0 || g_bonds.bond[i][j] == kNoBond) {
        return value;
    }
    const double group = (g_bonds.cats[i].group == g_bonds.cats[j].group ? -1.0 : 1.0) * g_bonds.rules.group_fight / 100.0;
    return value - g_bonds.bond[i][j] * g_bonds.rules.fightiness / 10000.0 +
           (BondTraitNow(i, kBossy, static_cast<const char*>(cat)) - 5) * 0.02 + group;
}

double MoundRingFightUrge(double urge);

double __fastcall Hook_CatFightWant(void* cat, void* other) {
    const double value = g_original_cat_fight_want ? g_original_cat_fight_want(cat, other) : 0.0;
    return MoundRingFightUrge(HouseClassFightWant(cat, other, BondFightWant(cat, other, value)));
}

bool BondPlayLabel(void* animator, const char* label) {
    GameString name, fallback;
    if (!g_bond_anim_play || !animator || !MakeShortGameString(&name, label) ||
        !MakeShortGameString(&fallback, "_DEFAULT")) {
        return false;
    }
    alignas(16) unsigned char callback[0x48] = {};
    return g_bond_anim_play(animator, &name, &fallback, callback, 0, 0) != 0;
}

double BondHouseX(void* house_cat) {
    void* transform = nullptr;
    double x = 0.0;
    ReadAt(house_cat, 0x40, &transform);
    ReadAt(transform, 0x80, &x);
    return x;
}

constexpr const char* kBondMournStanding[] = {"REATmournSigh", "REATmournCall", "REATmournPat"};
constexpr const char* kBondPlayClips[] = {"REATzoomieSpin", "REATbellyTrap"};
struct BondPlayPair {
    const char* lead;
    const char* reply;
};
constexpr BondPlayPair kBondPlayPairs[] = {
    {"REATbluffLead", "REATbluffReply"},
    {"REATcopyLead", "REATcopyReply"},
    {"REATSneezeEcA", "REATSneezeEcB"},
    {"REATDblTakeA", "REATDblTakeB"},
    {"REATTailSigA", "REATTailSigB"},
    {"REATFloorBugA", "REATFloorBugB"},
    {"REATFreezeA", "REATFreezeB"},
    {"REATStretchA", "REATStretchB"},
    {"REATSniffA", "REATSniffB"},
    {"REATFlopChA", "REATFlopChB"},
    {"REATPawSparA", "REATPawSparB"},
    {"REATSlowBlinkA", "REATSlowBlinkB"},
    {"REATShuffleA", "REATShuffleB"},
    {"REATPeekabooA", "REATPeekabooB"},
    {"REATYawnLinkA", "REATYawnLinkB"},
    {"REATMeowArgA", "REATMeowArgB"},
    {"REATFalsStrtA", "REATFalsStrtB"},
    {"REATSpinOutA", "REATSpinOutB"},
    {"REATItchRlA", "REATItchRlB"},
    {"REATPancakeA", "REATPancakeB"},
    {"REATwrestleA", "REATwrestleB"},
    {"REATtackleA", "REATtackleB"},
    {"REATcuddleA", "REATcuddleB"},
    {"REATambushA", "REATambushB"},
    {"REATbonkA", "REATbonkB"},
    {"REATgossipA", "REATgossipB"},
    {"REATkissA", "REATkissB"},
    {"REATsmoochA", "REATsmoochB"},
};

void* BondReplyAnimator(void* cat) {
    int state = 0;
    unsigned char held = 1;
    void* animator = nullptr;
    if (!ReadAt(cat, kHouseCatStateOffset, &state) || state != 2 ||
        !ReadAt(cat, kHouseCatHeldOffset, &held) || held ||
        !ReadAt(cat, kHouseCatAnimatorOffset, &animator) || !animator ||
        !IsWritableAddress(static_cast<char*>(animator) + kAnimatorFacingOffset, sizeof(int))) {
        return nullptr;
    }
    return animator;
}

const BondPlayPair* PickBondPlayPair(void* animator, const BondFeel& moment) {
    if (!g_bond_anim_play || !moment.b || moment.b == moment.a || moment.result != 1) {
        return nullptr;
    }
    void* room_a = nullptr;
    void* room_b = nullptr;
    void* partner = BondReplyAnimator(moment.b);
    char* data_b = nullptr;
    const int i = BondHouseIndex(moment.a, nullptr);
    const int j = BondHouseIndex(moment.b, &data_b);
    if (!partner || i < 0 || j < 0 || !data_b || BondGrieving(j) ||
        !ReadAt(moment.a, kHouseCatHolderOffset, &room_a) || !room_a ||
        !ReadAt(moment.b, kHouseCatHolderOffset, &room_b) || room_a != room_b ||
        BondHouseX(moment.a) == BondHouseX(moment.b)) {
        return nullptr;
    }
    const int back = BondYoungKitten(j) ? (g_bonds.cats[j].mom == g_bonds.cats[i].id ? 1 : 0)
                                        : BondFeeling(j, i, data_b, room_a);
    if (back != 1) {
        return nullptr;
    }
    constexpr int count = sizeof(kBondPlayPairs) / sizeof(kBondPlayPairs[0]);
    const int start = BondRoll(count);
    for (int k = 0; k < count; ++k) {
        const BondPlayPair& pair = kBondPlayPairs[(start + k) % count];
        if (HouseCatHasPose(animator, pair.lead) && HouseCatHasPose(partner, pair.reply)) {
            return &pair;
        }
    }
    return nullptr;
}

struct BondBullyPair {
    const char* actor;
    const char* victim;
};
constexpr BondBullyPair kBondBullyPairs[] = {
    {"REATbullySwat", "REATflinchHit"},
    {"REATbullyBop", "REATflinchBop"},
    {"REATbullyTail", "REATflinchHit"},
};

void CatBondsBeforePlay(void* animator, GameString* name) {
    CatBonds& s = g_bonds;
    char now[16] = {};
    if (!BondsReady() || !name || name->capacity != 0x0F || !StdStringReadValue(name, now, sizeof(now))) {
        return;
    }
    void* actor_animator = nullptr;
    const bool from_feeling = s.last.a && GetTickCount64() - s.last.tick < 200 &&
                              ReadAt(s.last.a, kHouseCatAnimatorOffset, &actor_animator) && actor_animator == animator;
    s.moment = {};
    s.moment_reply = nullptr;
    if (from_feeling && (TextEquals(now, "licking") || TextEquals(now, "playfulRoll") ||
                         TextEquals(now, "buttWiggle") || TextEquals(now, "hissing"))) {
        s.moment = s.last;
        s.moment_kind = TextEquals(now, "licking") ? kMomentGroom
                        : TextEquals(now, "hissing") ? (s.last.bully ? kMomentSwat : kMomentHiss)
                                                     : kMomentPlay;
        if (s.moment_kind == kMomentSwat) {
            const int pick = BondRoll(3);
            const char* actor_clip = "swat";
            const char* victim_clip = "hit";
            for (int k = 0; k < 3; ++k) {
                const BondBullyPair& bp = kBondBullyPairs[(pick + k) % 3];
                if (HouseCatHasPose(animator, bp.actor)) {
                    actor_clip = bp.actor;
                    victim_clip = bp.victim;
                    break;
                }
            }
            InitGameString(name, actor_clip);
            s.moment_reply = victim_clip;
        } else if (s.moment_kind == kMomentGroom && s.last.b && BondRoll(100) < 65 &&
                   HouseCatHasPose(animator, "REATgroomLead")) {
            int b_state = 0;
            unsigned char b_held = 1;
            void* b_animator = nullptr;
            char* data_a = nullptr;
            char* data_b = nullptr;
            const int i = BondHouseIndex(s.last.a, &data_a);
            const int j = BondHouseIndex(s.last.b, &data_b);
            void* room_a = nullptr;
            ReadAt(s.last.a, kHouseCatHolderOffset, &room_a);
            if (i >= 0 && j >= 0 && ReadAt(s.last.b, kHouseCatStateOffset, &b_state) && b_state == 2 &&
                ReadAt(s.last.b, kHouseCatHeldOffset, &b_held) && !b_held &&
                ReadAt(s.last.b, kHouseCatAnimatorOffset, &b_animator) && b_animator &&
                HouseCatHasPose(b_animator, "REATgroomReply")) {
                const int back = BondYoungKitten(j) ? (s.cats[j].mom == s.cats[i].id ? 1 : 0)
                                                    : BondFeeling(j, i, data_b, room_a);
                if (back == 1) {
                    InitGameString(name, "REATgroomLead");
                    s.moment_reply = "REATgroomReply";
                }
            }
        } else if (s.moment_kind == kMomentHiss && BondRoll(100) < 40 && HouseCatHasPose(animator, "REATcrabPuff")) {
            InitGameString(name, "REATcrabPuff");
        } else if (s.moment_kind == kMomentPlay) {
            const BondPlayPair* pair = BondRoll(100) < 65 ? PickBondPlayPair(animator, s.moment) : nullptr;
            if (pair && InitGameString(name, pair->lead)) {
                s.moment_reply = pair->reply;
            } else if (BondRoll(100) < 40) {
                const char* clip = PickHouseCatClip(animator, kBondPlayClips, 2, nullptr);
                if (clip) {
                    InitGameString(name, clip);
                }
            }
        }
        return;
    }
    const bool standing = TextEquals(now, "scratching");
    const bool seated = TextEquals(now, "cleanSelf") || TextEquals(now, "stretch");
    if (standing || seated) {
        for (int k = 0; k < s.anim_count; ++k) {
            if (s.anims[k].animator == animator) {
                if (s.cats[s.anims[k].index].used && BondGrieving(s.anims[k].index)) {
                    const char* mourn = standing
                                            ? PickHouseCatClip(animator, kBondMournStanding, 3, "layingIdle")
                                            : (HouseCatHasPose(animator, "REATsitMourn") ? "REATsitMourn" : "layingIdle");
                    InitGameString(name, mourn);
                }
                return;
            }
        }
    }
}

void CatBondsAfterPlay(void* animator) {
    CatBonds& s = g_bonds;
    const BondFeel m = s.moment;
    const int kind = s.moment_kind;
    const char* paired_reply = s.moment_reply;
    s.moment = {};
    s.moment_reply = nullptr;
    void* actor_animator = nullptr;
    if (!m.a || !m.b || !ReadAt(m.a, kHouseCatAnimatorOffset, &actor_animator) || actor_animator != animator) {
        return;
    }
    char* data_a = nullptr;
    char* data_b = nullptr;
    const int i = BondHouseIndex(m.a, &data_a);
    const int j = BondHouseIndex(m.b, &data_b);
    if (i < 0 || j < 0) {
        return;
    }
    const CatBondRules& r = s.rules;
    ++s.moments[kind];
    void* room_a = nullptr;
    ReadAt(m.a, kHouseCatHolderOffset, &room_a);
    const int back = BondYoungKitten(j) ? (s.cats[j].mom == s.cats[i].id ? 1 : 0) : BondFeeling(j, i, data_b, room_a);
    const char* answer = nullptr;
    if (kind == kMomentGroom) {
        BondAdd(i, j, r.groom / 10.0f);
        const int* counts = data_b ? reinterpret_cast<const int*>(data_b + kCatDataInjuryCountsOffset) : nullptr;
        if (counts && IsReadableAddress(counts, 12 * sizeof(int))) {
            for (int k = 0; k < 12; ++k) {
                if (counts[k] > 0) {
                    if (s.cats[j].tended_day != s.day) {
                        s.cats[j].tended_day = s.day;
                        CatBondsSave();
                    }
                    break;
                }
            }
        }
        answer = paired_reply ? paired_reply : (back == 1 ? "licking" : (back == 2 ? "hissing" : nullptr));
    } else if (kind == kMomentPlay) {
        BondAdd(i, j, r.play / 10.0f);
        answer = paired_reply ? paired_reply : (back == 1 ? "playfulRoll" : (back == 2 ? "hissing" : nullptr));
    } else if (kind == kMomentHiss) {
        BondAdd(i, j, r.hiss / 10.0f);
        answer = BondTraitNow(j, kBossy, data_b) >= 6 ? "hissing"
                 : BondTraitNow(j, kSkittish, data_b) >= 6 ? "scaredIdle" : nullptr;
    } else if (kind == kMomentSwat) {
        BondAdd(i, j, r.bully_bond / 10.0f);
        for (int k = 0; k < kMaxBondCats; ++k) {
            if (k != i && k != j && s.cats[k].used && s.cats[k].group == s.cats[j].group) {
                BondAdd(k, i, r.bully_bond / 20.0f);
            }
        }
        QueueCatTalkEvent(static_cast<std::uint64_t>(s.cats[j].id), CatTalkEvent::Bullied);
        answer = paired_reply ? paired_reply : "hit";
    }
    void* b_animator = answer ? BondReplyAnimator(m.b) : nullptr;
    if (!b_animator) {
        return;
    }
    if (kind == kMomentSwat && paired_reply && !HouseCatHasPose(b_animator, paired_reply)) {
        answer = "hit";
    } else if (kind == kMomentPlay && TextEquals(answer, "playfulRoll") && BondRoll(100) < 40) {
        answer = PickHouseCatClip(b_animator, kBondPlayClips, 2, "playfulRoll");
    } else if (kind == kMomentHiss && TextEquals(answer, "hissing") && BondRoll(100) < 40 &&
               HouseCatHasPose(b_animator, "REATcrabPuff")) {
        answer = "REATcrabPuff";
    }
    *reinterpret_cast<int*>(static_cast<char*>(b_animator) + kAnimatorFacingOffset) =
        BondHouseX(m.a) >= BondHouseX(m.b) ? 1 : -1;
    if (BondPlayLabel(b_animator, answer)) {
        ++s.moments[kMomentAnswer];
    }
}

void CatBondsTalkStats(const void* house_cat, const char* data, int* values, bool* known) {
    const CatBonds& s = g_bonds;
    long long id = 0;
    if (!BondsReady() || !house_cat || !values || !known || !ReadAt(house_cat, kHouseCatIdOffset, &id)) {
        return;
    }
    const int i = BondIndex(id);
    if (i < 0) {
        return;
    }
    for (int t = 0; t < kTraitCount; ++t) {
        values[CatSkittish + t] = BondTraitNow(i, t, data);
        known[CatSkittish + t] = true;
    }
    int group = 0, friends = 0, enemies = 0;
    float best = -1000.0f, worst = 1000.0f;
    for (int j = 0; j < kMaxBondCats; ++j) {
        if (!s.cats[j].used || s.cats[j].last_seen != s.day) {
            continue;
        }
        group += s.cats[j].group == s.cats[i].group ? 1 : 0;
        const float v = j == i ? kNoBond : s.bond[i][j];
        if (v == kNoBond) {
            continue;
        }
        friends += v >= static_cast<float>(s.rules.like) ? 1 : 0;
        enemies += v <= static_cast<float>(s.rules.dislike) ? 1 : 0;
        best = v > best ? v : best;
        worst = v < worst ? v : worst;
    }
    values[CatGroup] = group;
    values[CatFriends] = friends;
    values[CatEnemies] = enemies;
    known[CatGroup] = known[CatFriends] = known[CatEnemies] = true;
    if (best > -1000.0f) {
        values[CatBest] = static_cast<int>(best);
        values[CatWorst] = static_cast<int>(worst);
        known[CatBest] = known[CatWorst] = true;
    }
}

void BondRefreshPieces(void* scene) {
    CatBonds& s = g_bonds;
    void* const* items = nullptr;
    int count = 0;
    static BondPiece old[kMaxBondPieces];
    const int old_count = s.piece_count;
    MemoryCopyBytes(old, s.pieces, sizeof(BondPiece) * old_count);
    s.piece_count = 0;
    if (!g_bond_piece_cell || s.furniture_rule_count == 0 || !ComponentList(scene, kFurniturePieceType, &items, &count)) {
        return;
    }
    for (int k = 0; k < count && s.piece_count < kMaxBondPieces; ++k) {
        char* piece = static_cast<char*>(items[k]);
        void* room = nullptr;
        const char* data = nullptr;
        const unsigned char* shape = nullptr;
        char id[64] = {};
        if (!piece || !IsReadableAddress(piece, kPieceDataOffset + 8) || piece[kComponentDying] != 0 ||
            !ReadAt(piece, kPieceRoomOffset, &room) || !room || !ReadAt(piece, kPieceDataOffset, &data) || !data ||
            !StdStringReadValue(data + 8, id, sizeof(id)) || !ReadAt(piece, kPieceShapeOffset, &shape) ||
            !IsReadableAddress(shape, kPieceShapeSize * kPieceShapeSize)) {
            continue;
        }
        int rule = -1;
        for (int r = 0; r < s.furniture_rule_count && rule < 0; ++r) {
            rule = std::strstr(id, s.furniture_rules[r].match) ? r : -1;
        }
        if (rule < 0) {
            continue;
        }
        int lx0 = kPieceShapeSize, lx1 = -1, ly0 = kPieceShapeSize, ly1 = -1;
        for (int y = 0; y < kPieceShapeSize; ++y) {
            for (int x = 0; x < kPieceShapeSize; ++x) {
                if (shape[y * kPieceShapeSize + x]) {
                    lx0 = x < lx0 ? x : lx0;
                    lx1 = x > lx1 ? x : lx1;
                    ly0 = y < ly0 ? y : ly0;
                    ly1 = y > ly1 ? y : ly1;
                }
            }
        }
        if (lx1 < 0) {
            continue;
        }
        int a[2] = {}, b[2] = {};
        g_bond_piece_cell(piece, a, static_cast<std::uint32_t>(lx0) | (static_cast<std::uint64_t>(ly0) << 32), room);
        g_bond_piece_cell(piece, b, static_cast<std::uint32_t>(lx1) | (static_cast<std::uint64_t>(ly1) << 32), room);
        BondPiece& p = s.pieces[s.piece_count++];
        long long user = 0;
        ULONGLONG tick = 0;
        for (int o = 0; o < old_count; ++o) {
            if (old[o].piece == piece) {
                user = old[o].last_user;
                tick = old[o].last_tick;
                break;
            }
        }
        p = {piece, room, a[0] < b[0] ? a[0] : b[0], a[0] < b[0] ? b[0] : a[0], a[1] < b[1] ? a[1] : b[1],
             a[1] < b[1] ? b[1] : a[1], rule, user, tick};
    }
}

double BondRoomStimulation(void* room) {
    const void* vtable = nullptr;
    CatTalkFurnitureFn get_furniture = nullptr;
    if (!g_bond_stat_by_name || !ReadAt(room, 0, &vtable) || !ReadAt(vtable, 0x118, &get_furniture) ||
        !IsExecutableAddress(reinterpret_cast<const void*>(get_furniture), 1)) {
        return 0.0;
    }
    void* furniture = get_furniture(room);
    GameString key = {};
    if (!furniture || !InitGameString(&key, "Stimulation")) {
        return 0.0;
    }
    const double value = g_bond_stat_by_name(furniture, &key);
    return value > -1000.0 && value < 1000.0 ? value : 0.0;
}

void BondActivityTick() {
    CatBonds& s = g_bonds;
    const CatBondRules& r = s.rules;
    void* const* items = nullptr;
    int count = 0;
    if (!g_bond_cat_cell || s.piece_count == 0 || !s.scene || !ComponentList(s.scene, kHouseCatComponentType, &items, &count)) {
        return;
    }
    void* stim_room[16] = {};
    double stim_value[16] = {};
    int stim_count = 0;
    const ULONGLONG now = GetTickCount64();
    for (int k = 0; k < count; ++k) {
        char* cat = static_cast<char*>(items[k]);
        void* room = nullptr;
        int state = 0;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] != 0 ||
            !cat[kHouseCatHomeOffset] || !ReadAt(cat, kHouseCatHolderOffset, &room) || !room ||
            !ReadAt(cat, kHouseCatStateOffset, &state) || state != 2 || cat[kHouseCatHeldOffset]) {
            continue;
        }
        double stim = 0.0;
        int at = 0;
        while (at < stim_count && stim_room[at] != room) {
            ++at;
        }
        if (at == stim_count && stim_count < 16) {
            stim_room[stim_count] = room;
            stim_value[stim_count++] = BondRoomStimulation(room);
        }
        stim = at < 16 ? stim_value[at] : 0.0;
        const int per_mille = r.activity * 10 + static_cast<int>(stim * r.activity_per);
        if (per_mille <= 0 || BondRoll(1000) >= per_mille) {
            continue;
        }
        char* data = nullptr;
        const int i = BondHouseIndex(cat, &data);
        if (i < 0 || BondYoungKitten(i)) {
            continue;
        }
        int cell[2] = {};
        g_bond_cat_cell(cat, cell);
        int pick = -1, weight_sum = 0;
        for (int p = 0; p < s.piece_count; ++p) {
            const BondPiece& piece = s.pieces[p];
            if (piece.room != room || cell[0] < piece.minx - 1 || cell[0] > piece.maxx + 1 || cell[1] < piece.miny - 1 ||
                cell[1] > piece.maxy + 1) {
                continue;
            }
            const BondFurnitureRule& f = s.furniture_rules[piece.rule];
            int weight = f.chance;
            if (f.trait >= 0) {
                weight = weight * BondTraitNow(i, f.trait, data) / 5;
            }
            if (BondGrieving(i) && f.clip_count > 0 && f.rest == kRestNone) {
                weight = 0;
            }
            if (weight > 0 && BondRoll(weight_sum + weight) >= weight_sum) {
                pick = p;
            }
            weight_sum += weight > 0 ? weight : 0;
        }
        if (pick < 0 || BondRoll(100) >= (weight_sum < 100 ? weight_sum : 100)) {
            continue;
        }
        BondPiece& piece = s.pieces[pick];
        const BondFurnitureRule& f = s.furniture_rules[piece.rule];
        void* animator = nullptr;
        if (!ReadAt(cat, kHouseCatAnimatorOffset, &animator) || !animator) {
            continue;
        }
        if (f.face && IsWritableAddress(static_cast<char*>(animator) + kAnimatorFacingOffset, sizeof(int))) {
            *reinterpret_cast<int*>(static_cast<char*>(animator) + kAnimatorFacingOffset) =
                (piece.minx + piece.maxx) >= cell[0] * 2 ? 1 : -1;
        }
        bool done = false;
        const bool try_clip = f.clip_count > 0 && !BondGrieving(i) && (f.rest == kRestNone || BondRoll(100) < 75);
        if (try_clip) {
            const char* chosen = nullptr;
            const int start = BondRoll(f.clip_count);
            for (int c = 0; c < f.clip_count; ++c) {
                const char* label = f.clips[(start + c) % f.clip_count];
                if (HouseCatHasPose(animator, label)) {
                    chosen = label;
                    break;
                }
            }
            if (chosen) {
                done = BondPlayLabel(animator, chosen);
            }
        }
        if (!done && f.rest != kRestNone && IsWritableAddress(cat + kHouseCatTimerOffset, sizeof(double))) {
            const int lo = f.rest == kRestSleep ? 30 : 10;
            const int hi = f.rest == kRestSit ? 40 : (f.rest == kRestLay ? 60 : 120);
            *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = f.rest;
            *reinterpret_cast<double*>(cat + kHouseCatTimerOffset) = static_cast<double>(lo + BondRoll(hi - lo + 1));
            done = true;
        }
        if (!done) {
            continue;
        }
        ++s.moments[kMomentFurniture];
        const int other = piece.last_user && piece.last_user != s.cats[i].id && now - piece.last_tick < kBondShareMs
                              ? BondIndex(piece.last_user) : -1;
        if (other >= 0) {
            BondAdd(i, other, r.share / 10.0f);
            ++s.moments[kMomentShared];
        }
        piece.last_user = s.cats[i].id;
        piece.last_tick = now;
    }
}

void BondRefreshTerritory(void* house) {
    CatBonds& s = g_bonds;
    void* entity = nullptr;
    void* scene = nullptr;
    void* const* items = nullptr;
    int count = 0;
    s.territory_count = 0;
    s.anim_count = 0;
    if (!ReadAt(house, 0x18, &entity) || !entity || !ReadAt(entity, 0x08, &scene) || !scene ||
        !ComponentList(scene, kHouseCatComponentType, &items, &count)) {
        s.scene = nullptr;
        return;
    }
    s.scene = scene;
    BondRefreshPieces(scene);
    BondTerritory tally[kMaxBondTerritories] = {};
    int tallies = 0;
    for (int k = 0; k < count; ++k) {
        char* cat = static_cast<char*>(items[k]);
        void* room = nullptr;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] != 0 ||
            !cat[kHouseCatHomeOffset] || !ReadAt(cat, kHouseCatHolderOffset, &room) || !room) {
            continue;
        }
        const int i = BondHouseIndex(cat, nullptr);
        if (i < 0) {
            continue;
        }
        void* animator = nullptr;
        if (s.anim_count < kMaxBondCats && ReadAt(cat, kHouseCatAnimatorOffset, &animator) && animator) {
            s.anims[s.anim_count++] = {animator, i};
        }
        int t = 0;
        while (t < tallies && !(tally[t].group == s.cats[i].group && tally[t].room == room)) {
            ++t;
        }
        if (t == tallies) {
            if (tallies >= kMaxBondTerritories) {
                continue;
            }
            tally[tallies++] = {s.cats[i].group, room, 0};
        }
        ++tally[t].count;
    }
    for (int t = 0; t < tallies; ++t) {
        if (tally[t].count < 2) {
            continue;
        }
        int at = 0;
        while (at < s.territory_count && s.territory[at].group != tally[t].group) {
            ++at;
        }
        if (at == s.territory_count) {
            s.territory[s.territory_count++] = tally[t];
        } else if (tally[t].count > s.territory[at].count) {
            s.territory[at] = tally[t];
        }
    }
}

struct BondHere {
    int index;
    char* data;
    void* room;
};

int BondGatherHouse(void* house, BondHere* here, int cap) {
    void* entity = nullptr;
    void* scene = nullptr;
    void* const* items = nullptr;
    int count = 0;
    if (!ReadAt(house, 0x18, &entity) || !entity || !ReadAt(entity, 0x08, &scene) || !scene ||
        !ComponentList(scene, kHouseCatComponentType, &items, &count)) {
        LogOnce(&g_logged_bond_scene, kOwner, "cat_bonds: the house cats could not be listed yet");
        return -1;
    }
    int n = 0;
    for (int k = 0; k < count && n < cap; ++k) {
        char* cat = static_cast<char*>(items[k]);
        long long id = 0;
        void* room = nullptr;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] != 0 ||
            !cat[kHouseCatHomeOffset] || !ReadAt(cat, kHouseCatIdOffset, &id) || id <= 0) {
            continue;
        }
        char* data = BondCatData(id);
        if (!data || data[kCatDataDeadOffset]) {
            continue;
        }
        ReadAt(cat, kHouseCatHolderOffset, &room);
        here[n++] = {-1, data, room};
    }
    return n;
}

int BondRoomComfort(void* room) {
    double comfort = 1.0;
    if (!room) {
        return 0;
    }
    if (g_bond_room_refresh) {
        g_bond_room_refresh(room);
    }
    if (!ReadAt(room, kBondRoomComfortOffset, &comfort) || !(comfort > -100.0 && comfort < 100.0)) {
        return 0;
    }
    const double shown = comfort * 10.0 - 10.0;
    return BondClamp(static_cast<int>(shown < 0.0 ? shown - 0.5 : shown + 0.5), -10, 10);
}

int BondGroupMoves(const BondHere* here, int n, long long day, char* note, int note_cap) {
    CatBonds& s = g_bonds;
    const CatBondRules& r = s.rules;
    int moves = 0;
    int order[kMaxBondCats];
    for (int k = 0; k < n; ++k) {
        order[k] = k;
    }
    for (int k = n - 1; k > 0; --k) {
        const int o = BondRoll(k + 1);
        const int t = order[k];
        order[k] = order[o];
        order[o] = t;
    }
    for (int q = 0; q < n; ++q) {
        const int i = here[order[q]].index;
        BondCat& c = s.cats[i];
        if (day - c.first_day < r.kitten_days && c.mom) {
            continue;
        }
        float own_sum = 0.0f;
        int own_count = 0;
        int best_group = 0;
        float best = -1000.0f;
        for (int k = 0; k < n; ++k) {
            const int g = s.cats[here[k].index].group;
            if (here[k].index == i || g == 0) {
                continue;
            }
            if (g == c.group) {
                own_sum += s.bond[i][here[k].index];
                ++own_count;
                continue;
            }
            float sum = 0.0f;
            int count = 0;
            for (int m = 0; m < n; ++m) {
                if (here[m].index != i && s.cats[here[m].index].group == g) {
                    sum += s.bond[i][here[m].index];
                    ++count;
                }
            }
            if (count > 0 && sum / count > best) {
                best = sum / count;
                best_group = g;
            }
        }
        const float own = own_count > 0 ? own_sum / own_count : -1000.0f;
        char name[64];
        int was = c.group;
        if (best_group && best >= static_cast<float>(r.join) && best > own && BondRoll(100) < r.join_chance) {
            c.group = best_group;
        } else if (own_count > 0 && own < static_cast<float>(r.leave) && BondRoll(100) < r.leave_chance) {
            c.group = s.next_group++;
        }
        if (c.group != was) {
            ++moves;
            BondCatName(c.id, name, sizeof(name));
            const int used = lstrlenA(note);
            if (used + 80 < note_cap) {
                wsprintfA(note + used, "%s%s %d->%d", used ? ", " : "", name[0] ? name : "?", was, c.group);
            }
        }
    }
    return moves;
}

void CatBondsNewDay(void* house, long long day) {
    CatBonds& s = g_bonds;
    const CatBondRules& r = s.rules;
    static BondHere here[kMaxBondCats];
    const int n_all = BondGatherHouse(house, here, kMaxBondCats);
    if (n_all <= 0) {
        return;
    }
    const bool stakes = BondStakesLive();
    const bool first = s.day < 0;
    const long long prev_day = s.day;
    int n = 0, newcomers = 0, kittens = 0;
    char news[600] = {};
    for (int k = 0; k < n_all; ++k) {
        const long long id = BondDataId(here[k].data);
        int i = BondIndex(id);
        if (i < 0) {
            i = BondAddCat(id);
            if (i < 0) {
                continue;
            }
            BondCat& c = s.cats[i];
            c.first_day = day;
            c.newcomer = !first;
            int birth = -1;
            for (int b = 0; b < s.birth_count && birth < 0; ++b) {
                birth = s.births[b].child == here[k].data ? b : -1;
            }
            if (birth >= 0) {
                c.kitten = true;
                c.newcomer = true;
                c.mom = s.births[birth].mom;
                c.dad = s.births[birth].dad;
                s.births[birth] = s.births[--s.birth_count];
                const int mom = BondIndex(c.mom);
                const int dad = BondIndex(c.dad);
                const int parents = (mom >= 0 ? 1 : 0) + (dad >= 0 ? 1 : 0);
                for (int t = 0; t < kTraitCount; ++t) {
                    const int sum = (mom >= 0 ? s.cats[mom].trait[t] : 0) + (dad >= 0 ? s.cats[dad].trait[t] : 0);
                    c.trait[t] = parents ? BondClamp((sum + parents / 2) / parents + BondRoll(5) - 2, 0, 10)
                                         : (BondRoll(11) + BondRoll(11)) / 2;
                }
                c.group = mom >= 0 ? s.cats[mom].group : (dad >= 0 ? s.cats[dad].group : s.next_group++);
            } else {
                BondRandomTraits(c);
                c.group = first ? 1 : s.next_group++;
            }
        }
        BondCat& c = s.cats[i];
        c.last_seen = day;
        here[n] = here[k];
        here[n++].index = i;
        if (c.newcomer) {
            if (c.kitten) {
                ++kittens;
            } else {
                ++newcomers;
            }
            char name[64];
            BondCatName(c.id, name, sizeof(name));
            const int used = lstrlenA(news);
            if (used + 90 < static_cast<int>(sizeof(news))) {
                wsprintfA(news + used, "%s%s%s S%d O%d B%d I%d F%d g%d", used ? ", " : "", name[0] ? name : "?",
                          c.kitten ? " (kitten)" : "", c.trait[0], c.trait[1], c.trait[2], c.trait[3], c.trait[4],
                          c.group);
            }
        }
    }
    int met = 0;
    for (int a = 0; a < n; ++a) {
        for (int b = a + 1; b < n; ++b) {
            if (s.bond[here[a].index][here[b].index] == kNoBond) {
                BondMeet(here[a].index, here[b].index, here[a].data, here[b].data);
                ++met;
            }
        }
    }
    for (int p = 0; p < s.litter_count; ++p) {
        const int a = BondIndex(s.litters[p].a);
        const int b = BondIndex(s.litters[p].b);
        BondAdd(a, b, static_cast<float>(r.litter));
        for (int k = 0; k < n; ++k) {
            const int c = here[k].index;
            long long loves = -1;
            if (c == a || c == b || (s.cats[c].flags & 2) || !ReadAt(here[k].data, kBondLovesOffset, &loves)) {
                continue;
            }
            if (loves == s.litters[p].a) {
                BondAdd(c, b, static_cast<float>(r.jealous));
            } else if (loves == s.litters[p].b) {
                BondAdd(c, a, static_cast<float>(r.jealous));
            }
        }
    }
    for (int p = 0; p < s.fight_count; ++p) {
        BondAdd(BondIndex(s.fights[p].a), BondIndex(s.fights[p].b), static_cast<float>(r.fight));
    }
    int backed = 0, grudges = 0;
    for (int p = 0; p < s.win_count; ++p) {
        const int w = BondIndex(s.wins[p].a);
        const int l = BondIndex(s.wins[p].b);
        for (int k = 0; k < n && w >= 0 && l >= 0; ++k) {
            const int g = here[k].index;
            if (g != w && g != l && s.cats[g].group == s.cats[l].group) {
                BondAdd(g, w, static_cast<float>(r.group_back));
                ++backed;
            }
        }
    }
    const bool incinerator = MoundIncineratorPlaced();
    for (int p = 0; !incinerator && p < s.kill_count; ++p) {
        const int killer = BondIndex(s.kills[p].a);
        const int victim = BondIndex(s.kills[p].b);
        for (int k = 0; k < n && killer >= 0 && victim >= 0; ++k) {
            const int g = here[k].index;
            if (g != killer && g != victim &&
                (s.cats[g].group == s.cats[victim].group ||
                 (s.bond[g][victim] != kNoBond && s.bond[g][victim] >= r.grief_bond))) {
                BondAdd(g, killer, static_cast<float>(r.group_kill));
                ++grudges;
            }
        }
    }
    const int litters = s.litter_count, fights = s.fight_count;
    s.litter_count = s.fight_count = s.win_count = s.kill_count = 0;
    for (int b = 0; b < s.birth_count;) {
        if (day - s.births[b].day > 3) {
            s.births[b] = s.births[--s.birth_count];
        } else {
            ++b;
        }
    }
    int piles = 0;
    if (!first && day > s.day) {
        const long long days = day - s.day < 7 ? day - s.day : 7;
        for (long long d = 0; d < days; ++d) {
            for (int i = 0; i < kMaxBondCats; ++i) {
                for (int j = i + 1; j < kMaxBondCats; ++j) {
                    if (s.cats[i].used && s.cats[j].used && s.bond[i][j] != kNoBond) {
                        BondAdd(i, j, (BondBaseline(i, j) - s.bond[i][j]) * static_cast<float>(r.fade) / 100.0f);
                    }
                }
            }
        }
        for (int a = 0; a < n; ++a) {
            const int comfort = here[a].room ? BondRoomComfort(here[a].room) : 0;
            for (int b = a + 1; b < n; ++b) {
                if (here[b].room != here[a].room || !here[a].room) {
                    continue;
                }
                BondAdd(here[a].index, here[b].index, static_cast<float>(comfort * r.room));
                if (s.cats[here[a].index].group == s.cats[here[b].index].group) {
                    BondAdd(here[a].index, here[b].index, static_cast<float>(r.group_sleep));
                    ++piles;
                }
            }
        }
    }
    char moved[400] = {};
    const int moves = first ? 0 : BondGroupMoves(here, n, day, moved, sizeof(moved));
    int forgotten = 0, grieving = 0;
    for (int i = 0; i < kMaxBondCats; ++i) {
        BondCat& c = s.cats[i];
        if (!c.used || c.last_seen == day) {
            continue;
        }
        const char* data = BondCatData(c.id);
        if (!data || data[kCatDataDeadOffset]) MoundChuteKittenGone(c.id, c.mom, c.dad, day);
        if (data && data[kCatDataDeadOffset]) MoundUrnCatDied(c.id, data, c.mom, c.dad);
        if (stakes && !incinerator && data && data[kCatDataDeadOffset] && r.grief_days > 0) {
            const bool everyone = MoundDoorsOff();
            for (int k = 0; k < n; ++k) {
                const int g = here[k].index;
                if ((everyone || s.cats[g].group == c.group ||
                     (s.bond[g][i] != kNoBond && s.bond[g][i] >= r.grief_bond)) &&
                    !HouseClassNoGrief(s.cats[g].id)) {
                    s.cats[g].grief_until = day + r.grief_days - 1;
                    QueueCatTalkEvent(static_cast<std::uint64_t>(s.cats[g].id), CatTalkEvent::Grief);
                    ++grieving;
                }
            }
        }
        if (!data || data[kCatDataDeadOffset] || day - c.last_seen > r.forget_days) {
            BondClearSlot(i);
            ++forgotten;
        }
    }
    int cannibals = 0;
    for (int k = 0; k < n; ++k) {
        const int i = here[k].index;
        if ((s.cats[i].flags & 1) || !(StdStringEquals(here[k].data + kBondDisorderOffsets[0], "Cannibal") ||
                                       StdStringEquals(here[k].data + kBondDisorderOffsets[1], "Cannibal"))) {
            continue;
        }
        s.cats[i].flags |= 1;
        for (int j = 0; j < kMaxBondCats; ++j) {
            if (j != i && s.cats[j].used) {
                BondAdd(i, j, static_cast<float>(r.cannibal));
            }
        }
        ++cannibals;
    }
    int conditioned = 0;
    for (int k = 0; k < n && !first; ++k) {
        const BondConditionSum c = BondConditionsOf(here[k].data);
        if (c.daily == 0) {
            continue;
        }
        ++conditioned;
        for (int m = 0; m < n; ++m) {
            if (m != k) {
                BondAdd(here[k].index, here[m].index, static_cast<float>(c.daily));
            }
        }
    }
    int healed = 0;
    char cures[300] = {};
    for (int k = 0; k < n && stakes && prev_day >= 0 && g_bond_remove_injury; ++k) {
        const int i = here[k].index;
        int* counts = reinterpret_cast<int*>(here[k].data + kCatDataInjuryCountsOffset);
        if (s.cats[i].tended_day < prev_day ||
            BondRoll(100) >= r.tend || !IsWritableAddress(counts, 12 * sizeof(int))) {
            continue;
        }
        int pick = -1, seen = 0;
        for (int injury = 0; injury < 12; ++injury) {
            if (counts[injury] > 0 && BondRoll(++seen) == 0) {
                pick = injury;
            }
        }
        GameString injury_name;
        if (pick < 0 || !InitGameString(&injury_name, kBondInjuryNames[pick])) {
            continue;
        }
        g_bond_remove_injury(here[k].data, &injury_name);
        QueueCatTalkEvent(static_cast<std::uint64_t>(s.cats[i].id), CatTalkEvent::Healed);
        ++healed;
        char name[64];
        BondCatName(s.cats[i].id, name, sizeof(name));
        const int used = lstrlenA(cures);
        if (used + 80 < static_cast<int>(sizeof(cures))) {
            wsprintfA(cures + used, "%s%s (%s)", used ? ", " : "", name[0] ? name : "?", kBondInjuryNames[pick]);
        }
    }
    int loves_set = 0, hates_set = 0;
    const bool no_lovers = false;
    for (int a = 0; stakes && a < n; ++a) {
        const int i = here[a].index;
        char* di = here[a].data;
        if (!IsWritableAddress(di + kBondLovesOffset, 0x28)) {
            continue;
        }
        int best = -1, worst = -1;
        float best_v = static_cast<float>(r.loves_at), worst_v = static_cast<float>(r.hates_at);
        for (int b = 0; b < n; ++b) {
            const int j = here[b].index;
            const float v = s.bond[i][j];
            if (j == i || v == kNoBond) {
                continue;
            }
            if (v >= best_v && !BondFamily(s.cats[i], s.cats[j]) && g_original_cat_attraction &&
                g_original_cat_attraction(di, here[b].data, 0.0) > 0.0) {
                best = j;
                best_v = v;
            }
            if (v <= worst_v) {
                worst = j;
                worst_v = v;
            }
        }
        long long* loves = reinterpret_cast<long long*>(di + kBondLovesOffset);
        double* loves_strength = reinterpret_cast<double*>(di + kBondLovesOffset + 8);
        long long* hates = reinterpret_cast<long long*>(di + kBondHatesOffset);
        double* hates_strength = reinterpret_cast<double*>(di + kBondHatesOffset + 8);
        if (no_lovers) {
            *loves = -1;
            *loves_strength = 0.0;
        } else if (best >= 0) {
            *loves = s.cats[best].id;
            *loves_strength = best_v / 100.0;
            ++loves_set;
        } else if (*loves != -1) {
            const int j = BondIndex(*loves);
            if (j < 0 || s.bond[i][j] == kNoBond || s.bond[i][j] < r.loves_at / 2.0f) {
                *loves = -1;
                *loves_strength = 0.0;
            }
        }
        if (worst >= 0) {
            *hates = s.cats[worst].id;
            *hates_strength = -worst_v / 100.0;
            ++hates_set;
        } else if (*hates != -1) {
            const int j = BondIndex(*hates);
            if (j < 0 || s.bond[i][j] == kNoBond || s.bond[i][j] > r.hates_at / 2.0f) {
                *hates = -1;
                *hates_strength = 0.0;
            }
        }
    }
    for (int k = 0; k < n; ++k) {
        s.cats[here[k].index].newcomer = false;
        s.cats[here[k].index].kitten = false;
    }
    s.day = day;
    CatBondsSave();
    HouseReworkEvent(house_rework::Event::Morning);
    int groups[kMaxBondCats];
    int group_count = 0;
    for (int k = 0; k < n; ++k) {
        const int g = s.cats[here[k].index].group;
        int seen = 0;
        while (seen < group_count && groups[seen] != g) {
            ++seen;
        }
        if (seen == group_count) {
            groups[group_count++] = g;
        }
    }
    char line[1024];
    wsprintfA(line, "cat_bonds: day %I64d%s: %d cats home, %d groups, %d new bonds; %d new, %d kittens; "
              "%d litters, %d fights; %d switched group%s%s; %d forgotten",
              day, first ? " (first day: everyone starts in group 1)" : "", n, group_count, met, newcomers, kittens,
              litters, fights, moves, moves ? ": " : "", moved, forgotten);
    Log(kOwner, line);
    if (news[0]) {
        wsprintfA(line, "cat_bonds: new cats: %s", news);
        Log(kOwner, line);
    }
    wsprintfA(line, "cat_bonds: since yesterday %d grooms, %d plays, %d hisses, %d swats, %d answers, %d furniture "
              "moments (%d shared); Loves set %d, Hates set %d; %d grieving, %d cannibals marked; groups: %d sleep piles, "
              "%d backed a loser, %d kill grudges; %d cats with a daily passive / disorder; %d healed%s%s",
              s.moments[kMomentGroom], s.moments[kMomentPlay], s.moments[kMomentHiss], s.moments[kMomentSwat],
              s.moments[kMomentAnswer], s.moments[kMomentFurniture], s.moments[kMomentShared], loves_set, hates_set,
              grieving, cannibals, piles, backed, grudges, conditioned, healed, healed ? ": " : "", cures);
    Log(kOwner, line);
    for (int m = 0; m < kMomentCount; ++m) {
        s.moments[m] = 0;
    }
    for (int g = 0; g < group_count && g < 12; ++g) {
        int used = wsprintfA(line, "cat_bonds: group %d:", groups[g]);
        for (int k = 0; k < n && used + 80 < static_cast<int>(sizeof(line)); ++k) {
            const int i = here[k].index;
            if (s.cats[i].group != groups[g]) {
                continue;
            }
            char name[64];
            BondCatName(s.cats[i].id, name, sizeof(name));
            used += wsprintfA(line + used, " %s(%c%d)", name[0] ? name : "?",
                              kBondTraitLetters[kFriendly], BondTraitNow(i, kFriendly, here[k].data));
        }
        Log(kOwner, line);
    }
}

volatile LONG g_logged_note_clip = 0;
constexpr const char* kNoteTraitKeys[kTraitCount][2] = {
    {"CAT_NOTE_SKITTISH_LO", "CAT_NOTE_SKITTISH_HI"}, {"CAT_NOTE_OUTGOING_LO", "CAT_NOTE_OUTGOING_HI"},
    {"CAT_NOTE_BOSSY_LO", "CAT_NOTE_BOSSY_HI"},       {"CAT_NOTE_IMPULSIVE_LO", "CAT_NOTE_IMPULSIVE_HI"},
    {"CAT_NOTE_FRIENDLY_LO", "CAT_NOTE_FRIENDLY_HI"},
};

void BondCatWideName(long long id, wchar_t* out, int cap) {
    out[0] = 0;
    const char* data = BondCatData(id);
    SIZE_T size = 0, wide_cap = 0;
    if (!data || !ReadAt(data + kCatDataNameOffset, 0x10, &size) || !ReadAt(data + kCatDataNameOffset, 0x18, &wide_cap) ||
        size == 0 || size >= static_cast<SIZE_T>(cap)) {
        return;
    }
    const wchar_t* text = wide_cap > 7 ? *reinterpret_cast<const wchar_t* const*>(data + kCatDataNameOffset)
                                       : reinterpret_cast<const wchar_t*>(data + kCatDataNameOffset);
    if (text && IsReadableAddress(text, size * sizeof(wchar_t))) {
        MemoryCopyBytes(out, text, size * sizeof(wchar_t));
        out[size] = 0;
    }
}

bool BondNoteLine(const char* key, long long name1, long long name2, wchar_t (&out)[kCatTalkTextCapacity]) {
    char ref[48];
    wsprintfA(ref, "@%s", key);
    wchar_t text[kCatTalkTextCapacity];
    if (!ResolveCatTalkText(ref, text)) {
        return false;
    }
    wchar_t names[2][64];
    BondCatWideName(name1, names[0], 64);
    BondCatWideName(name2, names[1], 64);
    int o = 0;
    for (const wchar_t* c = text; *c && o < kCatTalkTextCapacity - 1;) {
        const int which = c[0] == L'{' && c[1] == L'n' && c[2] == L'a' && c[3] == L'm' && c[4] == L'e' &&
                                  (c[5] == L'1' || c[5] == L'2') && c[6] == L'}'
                              ? c[5] - L'1'
                              : -1;
        if (which < 0) {
            out[o++] = *c++;
            continue;
        }
        for (const wchar_t* n = names[which]; *n && o < kCatTalkTextCapacity - 1;) {
            out[o++] = *n++;
        }
        c += 7;
    }
    out[o] = 0;
    return true;
}

int BondNoteLines(void* house_cat, wchar_t (&lines)[kNoteFields][kCatTalkTextCapacity]) {
    const CatBonds& s = g_bonds;
    char* data = nullptr;
    const int i = BondHouseIndex(house_cat, &data);
    if (i < 0) {
        return 0;
    }
    const BondCat& c = s.cats[i];
    int count = 0;
    {
        int order[kTraitCount] = {0, 1, 2, 3, 4};
        int dist[kTraitCount];
        for (int t = 0; t < kTraitCount; ++t) {
            const int v = BondTraitNow(i, t, data);
            dist[t] = v > 5 ? v - 5 : 5 - v;
        }
        for (int a = 0; a < kTraitCount; ++a) {
            for (int b = a + 1; b < kTraitCount; ++b) {
                if (dist[order[b]] > dist[order[a]]) {
                    const int t = order[a];
                    order[a] = order[b];
                    order[b] = t;
                }
            }
        }
        for (int k = 0; k < 2 && dist[order[k]] >= 2 && count < kNoteFields; ++k) {
            const int t = order[k];
            count += BondNoteLine(kNoteTraitKeys[t][BondTraitNow(i, t, data) > 5 ? 1 : 0], 0, 0, lines[count]) ? 1 : 0;
        }
    }
    const int mom = BondYoungKitten(i) ? BondIndex(c.mom) : -1;
    if (mom >= 0 && s.cats[mom].last_seen == s.day) {
        count += BondNoteLine("CAT_NOTE_MOM", s.cats[mom].id, 0, lines[count]) ? 1 : 0;
    } else {
        int best[2] = {-1, -1};
        for (int j = 0; j < kMaxBondCats; ++j) {
            if (j == i || !s.cats[j].used || s.cats[j].last_seen != s.day || s.cats[j].group != c.group ||
                s.bond[i][j] == kNoBond) {
                continue;
            }
            if (best[0] < 0 || s.bond[i][j] > s.bond[i][best[0]]) {
                best[1] = best[0];
                best[0] = j;
            } else if (best[1] < 0 || s.bond[i][j] > s.bond[i][best[1]]) {
                best[1] = j;
            }
        }
        const char* key = best[0] < 0 ? "CAT_NOTE_ALONE" : (best[1] < 0 ? "CAT_NOTE_WITH1" : "CAT_NOTE_WITH2");
        count += BondNoteLine(key, best[0] >= 0 ? s.cats[best[0]].id : 0, best[1] >= 0 ? s.cats[best[1]].id : 0,
                              lines[count]) ? 1 : 0;
    }
    if (BondGrieving(i) && count < kNoteFields) {
        count += BondNoteLine("CAT_NOTE_GRIEF", 0, 0, lines[count]) ? 1 : 0;
    }
    if ((c.flags & 1) && count < kNoteFields) {
        count += BondNoteLine("CAT_NOTE_SHUNNED", 0, 0, lines[count]) ? 1 : 0;
    }
    return count;
}

bool BondNoteInPanel(const BondNote& n, unsigned char* root) {
    unsigned char* const* slots = ClipChildren(root);
    return n.clip && n.root == root && n.slot < ClipChildCount(root) && slots &&
           IsReadableAddress(slots, (n.slot + 1) * sizeof(void*)) && slots[n.slot] == n.clip;
}

bool BondNoteEnsure(unsigned char* root) {
    BondNote& n = g_bond_note;
    if (BondNoteInPanel(n, root)) {
        return true;
    }
    n.clip = nullptr;
    n.cat_id = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - n.tried_tick < 2000) {
        return false;
    }
    n.tried_tick = now;
    unsigned char* sibling = JohnListFind(root, "hater");
    GameString symbol;
    if (!sibling || !InitGameString(&symbol, "REATCatNote")) {
        return false;
    }
    unsigned char* clip = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol);
    if (!clip || !IsWritableAddress(clip, kDoMatrix + 0x18)) {
        LogOnce(&g_logged_note_clip, kOwner, "cat_note: REATCatNote was not found (is reatHouseNpcs.swf in swflist?)");
        return false;
    }
    reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(clip, sibling);
    wsprintfA(n.name, "reatcatnote%d", n.attaches);
    n.attaches = (n.attaches + 1) % 1000;
    *reinterpret_cast<const char**>(clip + kDoName) = n.name;
    n.slot = ClipChildCount(root);
    reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(root, clip, false);
    n.clip = clip;
    n.root = root;
    float* m = reinterpret_cast<float*>(clip + kDoMatrix);
    m[0] = m[1] = n.scale / 100.0f;
    m[2] = m[3] = 0.0f;
    m[4] = static_cast<float>(n.x);
    m[5] = static_cast<float>(n.y);
    char text[96];
    wsprintfA(text, "cat_note: the note is on the cat info (slot %d)", n.slot);
    Log(kOwner, text);
    return true;
}

void BondNoteShow(bool shown) {
    BondNote& n = g_bond_note;
    if (!n.clip || !IsWritableAddress(n.clip + 8, 1) || n.shown == shown) {
        return;
    }
    n.clip[8] = shown ? (n.clip[8] | 0x20) : (n.clip[8] & ~0x20);
    n.shown = shown;
}

void CatBondsNoteFrame() {
    BondNote& n = g_bond_note;
    void* renderer = nullptr;
    unsigned char* root = nullptr;
    if (!n.on || !BondsReady() || !g_cat_talk.status || !g_clip_find || !g_text_field_set || !g_wide_set_text ||
        !ReadAt(g_cat_talk.status, kCatStatusRendererOffset, &renderer) || !renderer || !ReadAt(renderer, 0x80, &root) ||
        !root || !BondNoteEnsure(root)) {
        return;
    }
    void* cat = CatTalkInspected();
    long long id = 0;
    if (!cat || !ReadAt(cat, kHouseCatIdOffset, &id) || BondIndex(id) < 0) {
        BondNoteShow(false);
        n.cat_id = 0;
        return;
    }
    n.shown = false;
    BondNoteShow(true);
    const ULONGLONG now = GetTickCount64();
    if (id == n.cat_id && now - n.fill_tick < 2000) {
        return;
    }
    n.cat_id = id;
    n.fill_tick = now;
    static wchar_t lines[kNoteFields][kCatTalkTextCapacity];
    const int count = BondNoteLines(cat, lines);
    for (int k = 0; k < kNoteFields; ++k) {
        char field_name[16];
        wsprintfA(field_name, "reatnote%d", k);
        JohnListSetText(JohnListFind(n.clip, field_name), k < count ? lines[k] : L"");
    }
}

bool SoapIsCatEscaped(long long cat_id);

int BondLivingAtHome(void* house) {
    static BondHere here[kMaxBondCats];
    const int n = BondGatherHouse(house, here, kMaxBondCats);
    if (n < 0) return n;
    long long ids[kMaxBondCats];
    int count = 0;
    for (int i = 0; i < n; ++i) {
        const long long id = BondDataId(here[i].data);
        if (id <= 0 || SoapIsCatEscaped(id)) continue;
        int j = 0;
        while (j < count && ids[j] != id) ++j;
        if (j == count) ids[count++] = id;
    }
    return count;
}

void BondRecordHouseSize(int residents) {
    if (residents >= kTinkHouseSize && !SaveHasFlag("reatTinkDue") && !BondStakesLive())
        SaveSetFlag("reatTinkDue");
}

void BondTinkVisit(void* house) {
    if (!HouseScreenUp() || BondStakesLive()) return;
    if (!SaveHasFlag("reatTinkDue")) {
        BondRecordHouseSize(BondLivingAtHome(house));
        if (!SaveHasFlag("reatTinkDue")) return;
    }
    void *tutorial = nullptr, *table = nullptr;
    std::uintptr_t play = 0;
    if (!ReadAt(PostCreatorDirector(), 0x5B0, &tutorial) || !tutorial ||
        !ReadAt(tutorial, 0, &table) || !table || !ReadAt(table, 0xE0, &play) ||
        play != g_game_base + 0x913A60 || !IsExecutableAddress(reinterpret_cast<void*>(play), 16)) return;
    GameString key;
    if (!InitGameString(&key, "reat_house_cats")) return;
    using Play = bool(__fastcall*)(void*, GameString*, void*, bool);
    if (reinterpret_cast<Play>(play)(tutorial, &key, nullptr, true))
        SaveSetFlag("reatTinkCats");
}

void CatBondsHouseUpdate(void* house) {
    CatBonds& s = g_bonds;
    if (!CatBondsWanted() || !house) {
        return;
    }
    long long day = -1;
    if (!ReadAt(PostCreatorDirector(), kBondDayOffset, &day) || day < 0) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (!s.loaded || now - s.path_tick > kBondPathCheckMs) {
        s.path_tick = now;
        char path[MAX_PATH * 2];
        if (!CatBondsPath(path, sizeof(path))) {
            return;
        }
        if (!s.loaded || lstrcmpiA(path, s.path) != 0) {
            CatBondsLoadFile(path);
        }
        if (s.day > day) {
            Log(kOwner, "cat_bonds: this save is at an earlier day than its bonds file (a new game?): bonds start over");
            CatBondsReset();
        }
    }
    static ULONGLONG next_visit_check = 0;
    if (day != s.day || now >= next_visit_check) {
        next_visit_check = now + 500;
        BondTinkVisit(house);
    }
    if (day != s.day) {
        CatBondsNewDay(house, day);
    }
    HouseAwayHouseUpdate(house, day);
    if (s.day >= 0 && now - s.territory_tick > kBondTerritoryMs) {
        s.territory_tick = now;
        BondRefreshTerritory(house);
    }
    if (s.day >= 0 && now - s.activity_tick > kBondActivityMs) {
        s.activity_tick = now;
        BondActivityTick();
    }
    CatBondsNoteFrame();
}

void InstallCatBondHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    CatBonds& s = g_bonds;
    if (!s.rules.on) {
        return;
    }
    if (!g_original_house_update ||
        !PrologueMatches(game_base, kCatByIdRva, kExpectedCatByIdPrologue, sizeof(kExpectedCatByIdPrologue))) {
        Log(kOwner, "house update / cat list bytes did not match; cat_bonds off");
        s.rules.on = false;
        return;
    }
    g_bond_cat_by_id = reinterpret_cast<CatByIdFn>(game_base + kCatByIdRva);
    if (PrologueMatches(game_base, kCatTalkRoomRefreshRva, kExpectedCatTalkRoomRefreshPrologue,
                        sizeof(kExpectedCatTalkRoomRefreshPrologue))) {
        g_bond_room_refresh = reinterpret_cast<CatTalkRoomRefreshFn>(game_base + kCatTalkRoomRefreshRva);
    }
    if (!g_original_cat_house_text_context) {
        InstallCatTalkEventHooks(api, game_base);
    }
    if (PrologueMatches(game_base, kAnimPlayRva, kExpectedAnimPlayPrologue, sizeof(kExpectedAnimPlayPrologue)) ||
        IsMewjectorHookEntry(game_base, kAnimPlayRva)) {
        g_bond_anim_play = reinterpret_cast<AnimPlayFn>(game_base + kAnimPlayRva);
    }
    if (PrologueMatches(game_base, kCatRemoveInjuryRva, kExpectedCatInjuryPrologue, sizeof(kExpectedCatInjuryPrologue)) ||
        IsMewjectorHookEntry(game_base, kCatRemoveInjuryRva)) {
        g_bond_remove_injury = reinterpret_cast<CatInjuryFn>(game_base + kCatRemoveInjuryRva);
    }
    if (PrologueMatches(game_base, kPieceCellRva, kExpectedPieceCellPrologue, sizeof(kExpectedPieceCellPrologue)) &&
        PrologueMatches(game_base, kHouseCatCellRva, kExpectedHouseCatCellPrologue, sizeof(kExpectedHouseCatCellPrologue))) {
        g_bond_piece_cell = reinterpret_cast<PieceCellFn>(game_base + kPieceCellRva);
        g_bond_cat_cell = reinterpret_cast<HouseCatCellFn>(game_base + kHouseCatCellRva);
    }
    if (PrologueMatches(game_base, kStatByNameRva, kExpectedStatByNamePrologue, sizeof(kExpectedStatByNamePrologue)) ||
        IsMewjectorHookEntry(game_base, kStatByNameRva)) {
        g_bond_stat_by_name = reinterpret_cast<StatByNameFn>(game_base + kStatByNameRva);
    }
    void* original = nullptr;
    if ((PrologueMatches(game_base, kHouseFeelingRva, kExpectedHouseFeelingPrologue, sizeof(kExpectedHouseFeelingPrologue)) ||
         IsMewjectorHookEntry(game_base, kHouseFeelingRva)) &&
        api.install_hook(kHouseFeelingRva, 0, reinterpret_cast<void*>(&Hook_HouseFeeling), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_house_feeling = reinterpret_cast<HouseFeelingFn>(original);
    }
    original = nullptr;
    if ((PrologueMatches(game_base, kCatFightWantRva, kExpectedCatFightWantPrologue, sizeof(kExpectedCatFightWantPrologue)) ||
         IsMewjectorHookEntry(game_base, kCatFightWantRva)) &&
        api.install_hook(kCatFightWantRva, 0, reinterpret_cast<void*>(&Hook_CatFightWant), &original, 30, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_cat_fight_want = reinterpret_cast<CatFightWantFn>(original);
    }
    BondNote& note = g_bond_note;
    if (note.on) {
        const bool clip_calls =
            PrologueMatches(game_base, kCreateClipRva, kExpectedCreateClipPrologue, sizeof(kExpectedCreateClipPrologue)) &&
            (PrologueMatches(game_base, kAddChildRva, kExpectedAddChildPrologue, sizeof(kExpectedAddChildPrologue)) ||
             IsMewjectorHookEntry(game_base, kAddChildRva)) &&
            (PrologueMatches(game_base, kCopyPlacementRva, kExpectedCopyPlacementPrologue,
                             sizeof(kExpectedCopyPlacementPrologue)) ||
             IsMewjectorHookEntry(game_base, kCopyPlacementRva));
        if (!g_clip_find && (PrologueMatches(game_base, kClipFindRva, kExpectedClipFindPrologue, 16) ||
                             IsMewjectorHookEntry(game_base, kClipFindRva))) {
            g_clip_find = reinterpret_cast<ClipFindFn>(game_base + kClipFindRva);
        }
        if (!g_text_field_set && (PrologueMatches(game_base, kTextFieldSetRva, kExpectedTextFieldSetPrologue, 16) ||
                                  IsMewjectorHookEntry(game_base, kTextFieldSetRva))) {
            g_text_field_set = reinterpret_cast<TextFieldSetFn>(game_base + kTextFieldSetRva);
        }
        if (!g_wide_set_text && PrologueMatches(game_base, kWideSetTextRva, kExpectedWideSetTextPrologue,
                                                sizeof(kExpectedWideSetTextPrologue))) {
            g_wide_set_text = reinterpret_cast<WideSetTextFn>(game_base + kWideSetTextRva);
        }
        if (!g_cat_talk_locale_find) {
            InstallCatTalkText(game_base);
        }
        note.on = clip_calls && g_clip_find && g_text_field_set && g_wide_set_text && HouseCatTalkEnabled();
    }
    s.seed = static_cast<unsigned int>(GetTickCount64());
    CatBondsReset();
    char text[300];
    wsprintfA(text, "installed cat_bonds (kittens %s, fights %s, room comfort %s, feelings %s, fight want %s, "
              "answers %s, tending %s, furniture %s with %d lines, stimulation %s, note %s, %d class lines)",
              g_original_breed ? "on" : "off", g_original_cat_house_text_context ? "on" : "off",
              g_bond_room_refresh ? "on" : "off", g_original_house_feeling ? "on" : "off",
              g_original_cat_fight_want ? "on" : "off", g_bond_anim_play ? "on" : "off",
              g_bond_remove_injury ? "on" : "off", g_bond_piece_cell ? "on" : "off", s.furniture_rule_count,
              g_bond_stat_by_name ? "on" : "off", note.on ? "on" : "off", s.mod_count);
    Log(kOwner, text);
    wsprintfA(text, "cat_bonds: %d cat_condition lines (passives / disorders)", s.condition_count);
    Log(kOwner, text);
}
