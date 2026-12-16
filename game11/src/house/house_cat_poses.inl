constexpr std::uint32_t kHouseCatUpdateRva = 0x1FACC0;
constexpr std::uint32_t kHouseCatUpdateEndRva = 0x1FD5B7;

constexpr const char* kHouseStandingAntics[] = {
    "REATbigYawn",   "REATfloorBug",    "REATfalseAlarm", "REATpounceFlop", "REATpounceProud",
    "REATpounceNope","REATtailCatch",   "REATtailDizzy",  "REATtailSlap",   "REATsneezeBlast",
    "REATsneezeLost","REATsneezeTiny",  "REATbiscuits",   "REATkneadTurbo", "REATkneadSleep",
    "REATliquidCat", "REATsecretBiped", "REATcrabPuff",   "REATzoomieSpin", "REATbellyTrap",
    "REATdramFlop",  "REATgreebles",    "REATcrabHop",
};
constexpr int kHouseStandingAnticCount = sizeof(kHouseStandingAntics) / sizeof(kHouseStandingAntics[0]);

constexpr const char* kHouseSeatedIdles[] = {
    "REATsleepyNod", "REATstickyPaw", "REATtinyBeg",
    "REATsitGroom",  "REATsitOwl",    "REATsitStretch",
};
constexpr int kHouseSeatedIdleCount = sizeof(kHouseSeatedIdles) / sizeof(kHouseSeatedIdles[0]);
constexpr int kHouseClassIdleCount = 5;
constexpr int kMaxHouseClassIdleSets = 64;

struct HouseClassIdleSet {
    const char* class_id;
    char labels[kHouseClassIdleCount][16];
};

struct HouseCatPoses {
    bool on;
    int loaf, play_dead, antics, seated;
    unsigned int seed;
    AnimPlayFn original;
    ClipHasLabelFn has_label;
    CatByIdFn cat_by_id;
    HouseClassIdleSet classes[kMaxHouseClassIdleSets];
    int class_count;
};
HouseCatPoses g_house_cat_poses = {};
volatile LONG g_house_cat_pose_logs = 0;

void BuildHouseCatPoseRules() {
    HouseCatPoses& h = g_house_cat_poses;
    h.on = false;
    h.loaf = 15;
    h.play_dead = 10;
    h.antics = 55;
    h.seated = 55;
    h.class_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "house_cat_poses")) {
            h.on = TextEquals(rule.passive, "on");
            h.loaf = RuleArgInt(rule.args, "loaf", 15);
            h.play_dead = RuleArgInt(rule.args, "play_dead", 10);
            h.antics = RuleArgInt(rule.args, "antics", 55);
            h.seated = RuleArgInt(rule.args, "seated", 55);
        } else if (TextEquals(rule.type, "house_class_idle") && h.class_count < kMaxHouseClassIdleSets) {
            char code[16] = {};
            if (!GetRuleArg(rule.args, "set", code, sizeof(code)) || !code[0] || StringLength(code) > 10) {
                continue;
            }
            HouseClassIdleSet& idle = h.classes[h.class_count++];
            idle.class_id = rule.passive;
            for (int clip = 0; clip < kHouseClassIdleCount; ++clip) {
                wsprintfA(idle.labels[clip], "REAT%s%d", code, clip + 1);
            }
        }
    }
}

unsigned int HousePoseRoll(unsigned int range) {
    HouseCatPoses& h = g_house_cat_poses;
    h.seed = h.seed * 1664525u + 1013904223u;
    return range > 0 ? ((h.seed >> 8) % range) : 0;
}

bool HouseCatHasPose(void* animator, const char* label) {
    int renderers = 0;
    void* renderer = UnitRenderer(animator, &renderers);
    void* clip = nullptr;
    if (!g_house_cat_poses.has_label || !label || !label[0] || !renderer || !ReadAt(renderer, 0x80, &clip) || !clip ||
        !IsReadableAddress(static_cast<char*>(clip) + 0xD0, 8)) {
        return false;
    }
    GameString name = {};
    return InitGameString(&name, label) && g_house_cat_poses.has_label(clip, &name);
}

const char* PickHouseCatClip(void* animator, const char* const* list, int count, const char* fallback) {
    if (!list || count <= 0) {
        return fallback;
    }
    const int start = static_cast<int>(HousePoseRoll(static_cast<unsigned int>(count)));
    for (int k = 0; k < count; ++k) {
        const char* label = list[(start + k) % count];
        if (label && label[0] && HouseCatHasPose(animator, label)) {
            return label;
        }
    }
    return fallback;
}

const HouseClassIdleSet* HouseCatClassIdles(void* animator) {
    const HouseCatPoses& h = g_house_cat_poses;
    void* entity = nullptr;
    void* scene = nullptr;
    void* progress = nullptr;
    void* cats = nullptr;
    void* const* items = nullptr;
    int count = 0;
    if (!h.cat_by_id || !h.class_count ||
        !ReadAt(animator, 0x18, &entity) || !ReadAt(entity, 0x08, &scene) ||
        !ComponentList(scene, kHouseCatComponentType, &items, &count) ||
        !ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kProgressGlobalRva), &progress) ||
        !ReadAt(progress, kProgressCatsOffset, &cats) || !cats) {
        return nullptr;
    }
    for (int i = 0; i < count; ++i) {
        void* owner = nullptr;
        std::uint64_t id = 0;
        if (!ReadAt(items[i], 0x18, &owner) || owner != entity || !ComponentActive(items[i]) ||
            !ReadAt(items[i], kHouseCatIdOffset, &id) || !id) {
            continue;
        }
        const char* data = static_cast<const char*>(h.cat_by_id(cats, id));
        char class_id[kIdBufSize] = {};
        if (!data || !StdStringReadValue(data + kCatDataClassStringOffset, class_id, sizeof(class_id))) {
            return nullptr;
        }
        for (int j = 0; j < h.class_count; ++j) {
            if (TextEquals(class_id, h.classes[j].class_id)) {
                return &h.classes[j];
            }
        }
        return nullptr;
    }
    return nullptr;
}

const char* PickHouseStandingAntic(void* animator) {
    const HouseClassIdleSet* idles = g_setting_house_class_idles ? HouseCatClassIdles(animator) : nullptr;
    if (!idles) {
        return PickHouseCatClip(animator, kHouseStandingAntics, kHouseStandingAnticCount, nullptr);
    }
    const int choice = static_cast<int>(HousePoseRoll(kHouseStandingAnticCount + kHouseClassIdleCount));
    const char* pose = choice < kHouseStandingAnticCount
                           ? kHouseStandingAntics[choice]
                           : idles->labels[choice - kHouseStandingAnticCount];
    return HouseCatHasPose(animator, pose)
               ? pose
               : PickHouseCatClip(animator, kHouseStandingAntics, kHouseStandingAnticCount, nullptr);
}

int HouseClassPlayDead(void* animator);

void HouseCatPoseSwap(void* animator, GameString* name) {
    if (!g_setting_house_cat_poses) {
        return;
    }
    HouseCatPoses& h = g_house_cat_poses;
    char now[16] = {};
    if (!name || name->capacity != 0x0F || !StdStringReadValue(name, now, sizeof(now))) {
        return;
    }
    const bool standing = TextEquals(now, "scratching");
    const bool seated = TextEquals(now, "cleanSelf") || TextEquals(now, "stretch");
    if (!standing && !seated) {
        return;
    }
    const int roll = static_cast<int>(HousePoseRoll(100u));
    const char* pose = nullptr;
    int play_dead = h.play_dead;
    if (standing) {
        const int class_play_dead = HouseClassPlayDead(animator);
        if (class_play_dead >= 0) {
            play_dead = class_play_dead;
        }
    }
    if (standing) {
        if (roll < h.loaf) {
            pose = HouseCatHasPose(animator, "REATloaf") ? "REATloaf" : nullptr;
        } else if (roll < h.loaf + play_dead) {
            pose = HouseCatHasPose(animator, "REATplayDead") ? "REATplayDead" : nullptr;
        } else if (roll < h.loaf + play_dead + h.antics) {
            pose = PickHouseStandingAntic(animator);
        }
    } else if (roll < h.seated) {
        pose = PickHouseCatClip(animator, kHouseSeatedIdles, kHouseSeatedIdleCount, nullptr);
    }
    if (!pose) {
        return;
    }
    InitGameString(name, pose);
    if (InterlockedIncrement(&g_house_cat_pose_logs) <= 10) {
        char text[96];
        wsprintfA(text, "house_cat_poses: a house cat does %s instead of %s", pose, now);
        Log(kOwner, text);
    }
}

bool CatBondsWanted();
void CatBondsBeforePlay(void* animator, GameString* name);
void CatBondsAfterPlay(void* animator);

char __fastcall Hook_AnimPlay(void* animator, GameString* name, GameString* fallback, void* callback, char flag,
                              int value) {
    HouseCatPoses& h = g_house_cat_poses;
    const std::uintptr_t back = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_game_base;
    const bool house_cat = back >= kHouseCatUpdateRva && back < kHouseCatUpdateEndRva;
    if (house_cat) {
        CheckPostCreatorRetroactiveUnlock();
        CatBondsBeforePlay(animator, name);
        if (h.on) {
            HouseCatPoseSwap(animator, name);
        }
    }
    StanceLookPlay(animator, name);
    const char played = h.original(animator, name, fallback, callback, flag, value);
    if (house_cat) {
        CatBondsAfterPlay(animator);
    }
    return played;
}

void InstallHouseCatPoseHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    HouseCatPoses& h = g_house_cat_poses;
    if (!h.on && g_stance_look.count == 0 && !CatBondsWanted()) {
        return;
    }
    if (!(PrologueMatches(game_base, kAnimPlayRva, kExpectedAnimPlayPrologue, sizeof(kExpectedAnimPlayPrologue)) ||
          IsMewjectorHookEntry(game_base, kAnimPlayRva)) ||
        !PrologueMatches(game_base, kClipHasLabelRva, kExpectedClipHasLabelPrologue,
                         sizeof(kExpectedClipHasLabelPrologue)) ||
        !CameraAnchorReady()) {
        Log(kOwner, "animation play / label bytes did not match; house_cat_poses off");
        return;
    }
    h.has_label = reinterpret_cast<ClipHasLabelFn>(game_base + kClipHasLabelRva);
    if (h.on && h.class_count > 0) {
        if (PrologueMatches(game_base, kCatByIdRva, kExpectedCatByIdPrologue, sizeof(kExpectedCatByIdPrologue))) {
            h.cat_by_id = reinterpret_cast<CatByIdFn>(game_base + kCatByIdRva);
        } else {
            Log(kOwner, "cat lookup bytes did not match; class house idles off");
        }
    }
    h.seed = static_cast<unsigned int>(GetTickCount64());
    void* original = nullptr;
    if (api.install_hook(kAnimPlayRva, 0, reinterpret_cast<void*>(&Hook_AnimPlay), &original, 30, kOwner) && original &&
        IsExecutableAddress(original, 16)) {
        h.original = reinterpret_cast<AnimPlayFn>(original);
        char text[128];
        wsprintfA(text, "installed house_cat_poses (loaf %d%%, play dead %d%%, antics %d%%, seated %d%%, %d class sets)",
                  h.loaf, h.play_dead, h.antics, h.seated, h.cat_by_id ? h.class_count : 0);
        Log(kOwner, text);
    } else {
        Log(kOwner, "failed to install the animation play hook; house_cat_poses off");
    }
}
