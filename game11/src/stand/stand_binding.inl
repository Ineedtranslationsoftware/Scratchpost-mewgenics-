CharacterRefreshDerivedNameFn g_character_refresh_derived_name = nullptr;

int g_shove_count = 0;
int g_run_pending_depth = 0;
volatile LONG g_logged_stand_spawn_armed = 0;
volatile LONG g_logged_stand_bound = 0;
volatile bool g_stand_command_active = false;
volatile LONG g_logged_stand_leash = 0;
volatile LONG g_logged_stand_link = 0;
volatile LONG g_logged_stand_link_skipped = 0;
volatile LONG g_logged_stand_swap = 0;
volatile LONG g_logged_stand_swap_failed = 0;

bool IsStand(void* character) {
    void* tactics_object = FindCharacterTacticsObject(character);
    if (!tactics_object ||
        !IsReadableAddress(static_cast<const char*>(tactics_object) +
                               kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return false;
    }
    const void* cat_data = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(tactics_object) + kTacticsObjectCatDataOffset);
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "stand_tag") &&
            (CatDataHasLiteralTag(cat_data, rule.passive) ||
             CatDataPointersHaveLiteralTag(cat_data, rule.passive))) {
            return true;
        }
    }
    const char* regions[] = {
        static_cast<const char*>(cat_data),
        static_cast<const char*>(tactics_object),
    };
    const SIZE_T region_sizes[] = {0xC30, 0x1000};
    for (int region_index = 0; region_index < 2; ++region_index) {
        const char* region = regions[region_index];
        if (!region || !IsReadableAddress(region, region_sizes[region_index])) {
            continue;
        }
        for (int rule_index = 0; rule_index < g_gimmick_rule_count;
             ++rule_index) {
            const GimmickRule& rule = g_gimmick_rules[rule_index];
            if (!TextEquals(rule.type, "stand_tag") &&
                !TextEquals(rule.type, "stand_character")) {
                continue;
            }
            const char* identifier = rule.passive;
            const SIZE_T length = StringLength(identifier);
            for (SIZE_T offset = 0;
                 offset + length <= region_sizes[region_index]; offset += 8) {
                if (std::memcmp(region + offset, identifier, length) == 0) {
                    return true;
                }
            }
        }
    }
    return false;
}

constexpr int kMaxStandBindings = 64;
constexpr int kMaxStandNames = 8192;
constexpr int kStandNameKeySize = 96;
struct StandBinding {
    void* owner;
    void* stand;
    std::uint64_t owner_generation;
    std::uint64_t stand_generation;
    std::uint64_t mark_target_generation;
    int last_direction_x;
    int last_direction_y;
    int want_facing_x;
    int want_facing_y;
    int leash;
    int link_percent;
    bool ignored;
    int ai_penalty;
    int turn_gap;
    unsigned ignored_checked_turn;
    bool ignored_confirmed;
    char home_x[96];
    char home_y[96];
    char front_x[96];
    char front_y[96];
    bool mark_pending;
    void* mark_target;
    BoardPosition mark_tile;
    void* mark_strike_node;
    void* mark_empty_node;
    unsigned mark_turn;
    bool mark_ai;
    char mark_status[kIdBufSize];
    void* mark_status_node;
    void* mark_status_unit;
    std::uint64_t mark_status_generation;
    int form_index;
    void* forms_node;
    void* form_strike_node;
    void* form_empty_node;
    void* pending_form_node;
    char form_owner_status[kIdBufSize];
    void* form_owner_status_node;
    bool form_reaction_swap;
    bool form_push_side;
    unsigned push_side_turn;
    BoardPosition push_side_target;
    BoardPosition push_side_tile;
    bool push_side_valid;
};
StandBinding g_stand_bindings[kMaxStandBindings] = {};

volatile bool g_any_stand_ignored = false;
char g_stand_name_keys[kMaxStandNames][kStandNameKeySize] = {};
int g_stand_name_count = 0;
bool g_stand_names_loaded = false;
thread_local void* g_stand_spawn_owner = nullptr;
int g_stand_config_leash = 0;
int g_stand_config_link = 0;
bool g_stand_config_ignored = false;
void* g_stand_config_forms_node = nullptr;
int g_stand_config_ai_penalty = 0;
int g_stand_config_turn_gap = 0;
char g_stand_config_home_x[96] = {};
char g_stand_config_home_y[96] = {};
char g_stand_config_front_x[96] = {};
char g_stand_config_front_y[96] = {};
void* g_pending_command_owner = nullptr;
void* g_pending_command_node = nullptr;
bool g_pending_command_shove = false;
void* g_pending_shove_attacker = nullptr;
volatile LONG g_logged_stand_shove = 0;
volatile LONG g_logged_stand_shove_failed = 0;
volatile LONG g_logged_stand_shove_pushed = 0;
volatile LONG g_logged_stand_command = 0;
volatile LONG g_logged_stand_command_armed = 0;
volatile LONG g_logged_stand_command_mismatch = 0;
volatile LONG g_logged_stand_command_failed = 0;
thread_local bool g_stand_spawn_armed = false;

void LoadStandNames() {
    if (g_stand_names_loaded) {
        return;
    }
    g_stand_names_loaded = true;

    const char* names_file = "data/text/standnames.csv";
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "stand_names")) {
            names_file = g_gimmick_rules[i].passive;
            break;
        }
    }
    char path[MAX_PATH + 64];
    if (!BuildConfigPath(path, sizeof(path), names_file)) {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        char parent[MAX_PATH + 64];
        wsprintfA(parent, "../%s", names_file);
        if (BuildConfigPath(path, sizeof(path), parent)) {
            file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        }
    }
    if (file == INVALID_HANDLE_VALUE) {
        Log(kOwner, "stand names: the name pool file was not found");
        return;
    }
    const DWORD size = GetFileSize(file, nullptr);
    if (size == 0 || size == INVALID_FILE_SIZE || size > 4u * 1024u * 1024u) {
        CloseHandle(file);
        return;
    }
    char* text = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size));
    if (!text) {
        CloseHandle(file);
        return;
    }
    DWORD read = 0;
    const BOOL ok = ReadFile(file, text, size, &read, nullptr);
    CloseHandle(file);
    if (!ok) {
        HeapFree(GetProcessHeap(), 0, text);
        return;
    }

    DWORD cursor = 0;
    while (cursor < read && g_stand_name_count < kMaxStandNames) {
        const DWORD line_start = cursor;
        while (cursor < read && text[cursor] != '\n' && text[cursor] != '\r') {
            ++cursor;
        }
        DWORD field_end = line_start;
        while (field_end < cursor && text[field_end] != ',') {
            ++field_end;
        }
        while (cursor < read && (text[cursor] == '\n' || text[cursor] == '\r')) {
            ++cursor;
        }
        const DWORD key_length = field_end - line_start;
        if (key_length == 0 || key_length >= kStandNameKeySize ||
            (key_length == 3 && text[line_start] == 'K' &&
             text[line_start + 1] == 'E' && text[line_start + 2] == 'Y')) {
            continue;
        }
        char* key = g_stand_name_keys[g_stand_name_count];
        MemoryCopyBytes(key, text + line_start, key_length);
        key[key_length] = 0;
        ++g_stand_name_count;
    }
    HeapFree(GetProcessHeap(), 0, text);
    if (g_stand_name_count > 0) {
        Log(kOwner, "loaded stand name pool");
    }
}

StandBinding* FindStandBindingForStand(const void* stand);
const char* StandRunNameFor(void* owner);

void AssignRandomStandName(void* stand) {
    if (!stand || !g_string_assign || !g_character_refresh_derived_name ||
        !IsWritableAddress(static_cast<char*>(stand) + 0x248,
                           sizeof(GameString))) {
        return;
    }
    LoadStandNames();
    if (g_stand_name_count == 0) {
        return;
    }
    const StandBinding* binding = FindStandBindingForStand(stand);
    const char* key = binding ? StandRunNameFor(binding->owner) : nullptr;
    if (!key) {
        const ULONG_PTR seed = reinterpret_cast<ULONG_PTR>(stand) ^
                               static_cast<ULONG_PTR>(GetTickCount64());
        key = g_stand_name_keys[seed % g_stand_name_count];
    }
    g_string_assign(static_cast<char*>(stand) + 0x248, key, StringLength(key));
    g_character_refresh_derived_name(stand);
}

volatile LONG g_logged_stand_binding_stale = 0;
bool ReadCharacterGeneration(const void* character, std::uint64_t* out) {
    if (!character ||
        !IsReadableAddress(static_cast<const char*>(character) - 8,
                           sizeof(std::uint64_t))) {
        return false;
    }
    *out = *reinterpret_cast<const std::uint64_t*>(
        static_cast<const char*>(character) - 8);
    return true;
}

bool CharacterGenerationIs(const void* character, std::uint64_t generation) {
    std::uint64_t now = 0;
    return ReadCharacterGeneration(character, &now) && now == generation;
}

bool StandBindingIsLive(const StandBinding& binding) {
    if (!binding.owner || !binding.stand ||
        !CharacterGenerationIs(binding.owner, binding.owner_generation) ||
        !CharacterGenerationIs(binding.stand, binding.stand_generation)) {
        return false;
    }
    void* stand_object = FindCharacterTacticsObject(binding.stand);
    void* back = nullptr;
    if (!stand_object || !ReadTacticsObjectCharacter(stand_object, &back) ||
        back != binding.stand) {
        return false;
    }
    return FindCharacterTacticsObject(binding.owner) != nullptr;
}

StandBinding* FindStandBindingForOwner(const void* owner) {
    if (!owner) {
        return nullptr;
    }
    for (StandBinding& binding : g_stand_bindings) {
        if (binding.owner == owner) {
            if (!StandBindingIsLive(binding)) {
                LogOnce(&g_logged_stand_binding_stale, kOwner,
                        "stand: dropped a stale stand binding from an earlier battle");
                MemoryZeroBytes(&binding, sizeof(binding));
                return nullptr;
            }
            return &binding;
        }
    }
    return nullptr;
}

StandBinding* FindStandBindingForStand(const void* stand) {
    if (!stand) {
        return nullptr;
    }
    for (StandBinding& binding : g_stand_bindings) {
        if (binding.stand == stand) {
            if (!StandBindingIsLive(binding)) {
                LogOnce(&g_logged_stand_binding_stale, kOwner,
                        "stand: dropped a stale stand binding from an earlier battle");
                MemoryZeroBytes(&binding, sizeof(binding));
                return nullptr;
            }
            return &binding;
        }
    }
    return nullptr;
}

void RemoveStandMarkStatus(StandBinding* binding);
void RemoveStandFormOwnerStatus(StandBinding* binding);
void ClearStandBinding(StandBinding* binding) {
    if (binding) {
        RemoveStandMarkStatus(binding);
        RemoveStandFormOwnerStatus(binding);
        MemoryZeroBytes(binding, sizeof(*binding));
    }
}

int PickStandForm(void* owner, void* forms, int current, void** node_out);
void ResetStandPendingState();

void ArmStandSpawn(void* owner, const void* ability) {
    g_stand_config_leash = 0;
    g_stand_config_link = 0;
    g_stand_config_ignored = false;
    g_stand_config_ai_penalty = 0;
    g_stand_config_turn_gap = 0;
    g_stand_config_home_x[0] = 0;
    g_stand_config_home_y[0] = 0;
    g_stand_config_front_x[0] = 0;
    g_stand_config_front_y[0] = 0;
    g_stand_config_forms_node = nullptr;
    if (ability &&
        IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                          sizeof(void*))) {
        const void* gon = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(ability) + 0x28);
        int value = 0;
        if (gon && ReadGonSignedInt(gon, "stand_leash", 1, 64, &value)) {
            g_stand_config_leash = value;
        }
        if (gon && ReadGonSignedInt(gon, "stand_health_link", 1, 1000, &value)) {
            g_stand_config_link = value;
        }
        if (gon && ReadGonSignedInt(gon, "stand_turn_after_owner", 1, 16, &value)) {
            g_stand_config_turn_gap = value;
        }
        if (gon && ReadGonSignedInt(gon, "stand_ai_penalty", 1, 1000, &value)) {
            g_stand_config_ai_penalty = value;
        }
        if (gon && GonHasField(gon, "stand_ignored_by_enemies")) {
            g_stand_config_ignored =
                ReadGonBool(gon, "stand_ignored_by_enemies", false);
        }
        if (gon) {
            g_stand_config_forms_node = GonFieldNode(gon, "stand_forms");
            if (g_arrow_carry_owner != owner) {
                ResetStandPendingState();
                void* node = nullptr;
                const int first = PickStandForm(
                    owner, g_stand_config_forms_node, -1, &node);
                if (first >= 0) {
                    g_arrow_carry_owner = owner;
                    g_arrow_carry_node = node;
                    g_arrow_carry_index = first;
                }
            }
            ReadSpawnExpression(gon, "stand_home_x", g_stand_config_home_x);
            ReadSpawnExpression(gon, "stand_home_y", g_stand_config_home_y);
            ReadSpawnExpression(gon, "stand_front_x", g_stand_config_front_x);
            ReadSpawnExpression(gon, "stand_front_y", g_stand_config_front_y);
        }
    }
    ClearStandBinding(FindStandBindingForOwner(owner));
    g_stand_spawn_owner = owner;
    g_stand_spawn_armed = owner != nullptr;
    LogOnce(&g_logged_stand_spawn_armed, kOwner,
            "stand spawn armed from exact ability caster");
}

void FinishArrowSwap(void* owner);

bool BindStandToOwner(void* owner, void* stand) {
    if (!owner || !stand || owner == stand ||
        FindStandBindingForStand(stand) ||
        FindStandBindingForOwner(owner)) {
        return false;
    }
    for (StandBinding& binding : g_stand_bindings) {
        if (!binding.owner && !binding.stand) {
            binding.owner = owner;
            binding.stand = stand;
            ReadCharacterGeneration(owner, &binding.owner_generation);
            ReadCharacterGeneration(stand, &binding.stand_generation);
            binding.last_direction_x = 0;
            binding.last_direction_y = 0;
            binding.leash = g_stand_config_leash;
            binding.link_percent = g_stand_config_link;
            binding.ignored = g_stand_config_ignored;
            binding.ai_penalty = g_stand_config_ai_penalty;
            binding.turn_gap = g_stand_config_turn_gap;
            binding.form_index = -1;
            binding.forms_node = g_stand_config_forms_node;
            FinishArrowSwap(owner);
            if (g_arrow_carry_owner == owner && g_arrow_carry_node) {
                binding.form_index = g_arrow_carry_index;
                binding.pending_form_node = g_arrow_carry_node;
                g_arrow_carry_owner = nullptr;
                g_arrow_carry_node = nullptr;
                g_arrow_carry_index = -1;
            }
            binding.ignored_checked_turn = g_turn_number;
            binding.ignored_confirmed = true;
            if (binding.ignored || binding.ai_penalty > 0) {
                g_any_stand_ignored = true;
            }
            MemoryCopyBytes(binding.home_x, g_stand_config_home_x,
                            sizeof(binding.home_x));
            MemoryCopyBytes(binding.home_y, g_stand_config_home_y,
                            sizeof(binding.home_y));
            MemoryCopyBytes(binding.front_x, g_stand_config_front_x,
                            sizeof(binding.front_x));
            MemoryCopyBytes(binding.front_y, g_stand_config_front_y,
                            sizeof(binding.front_y));
            LogOnce(&g_logged_stand_bound, kOwner,
                    "stand bound to its spawn caster");
            return true;
        }
    }
    return false;
}

bool BindFirstUnboundStandToOwner(void* owner) {
    if (!owner || FindStandBindingForOwner(owner)) {
        return false;
    }
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(owner, &width, &height)) {
        return false;
    }
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            void* candidate = FindCharacterAtPosition(owner, {x, y});
            if (candidate && candidate != owner && IsStand(candidate) &&
                !FindStandBindingForStand(candidate)) {
                return BindStandToOwner(owner, candidate);
            }
        }
    }
    return false;
}

void ResolveStandTile(void* owner, const BoardPosition& owner_position,
                      int facing_x, int facing_y,
                      const BoardPosition& stand_position,
                      const char* expr_x, const char* expr_y,
                      BoardPosition* tile);

void ReturnStand(StandBinding* binding, int move_dx = 0,
                        int move_dy = 0) {
    if (!binding || !binding->owner || !binding->stand) {
        ClearStandBinding(binding);
        return;
    }
    void* owner_object = FindCharacterTacticsObject(binding->owner);
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    BoardPosition owner_position;
    BoardPosition stand_position;
    if (!owner_object || !stand_object ||
        !ReadTacticsPosition(owner_object, &owner_position) ||
        !ReadTacticsPosition(stand_object, &stand_position)) {
        return;
    }
    int facing_x = move_dx;
    int facing_y = move_dy;
    if (facing_x != 0 || facing_y != 0) {
        const int abs_x = facing_x < 0 ? -facing_x : facing_x;
        const int abs_y = facing_y < 0 ? -facing_y : facing_y;
        if (abs_x >= abs_y) {
            facing_x = facing_x < 0 ? -1 : 1;
            facing_y = 0;
        } else {
            facing_x = 0;
            facing_y = facing_y < 0 ? -1 : 1;
        }
        binding->last_direction_x = facing_x;
        binding->last_direction_y = facing_y;
    } else if (binding->last_direction_x != 0 ||
               binding->last_direction_y != 0) {
        facing_x = binding->last_direction_x;
        facing_y = binding->last_direction_y;
    } else if (!ReadTacticsObjectFacingVector(owner_object, &facing_x,
                                               &facing_y)) {
        return;
    }
    BoardPosition destination = {
        owner_position.x - facing_x, owner_position.y - facing_y};
    ResolveStandTile(binding->owner, owner_position, facing_x, facing_y,
                     stand_position, binding->home_x, binding->home_y,
                     &destination);
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(binding->owner, &width, &height) ||
        width <= 0 || height <= 0 || destination.x < 0 ||
        destination.y < 0 || destination.x >= width ||
        destination.y >= height) {
        destination = owner_position;
    }
    if (stand_position.x == destination.x && stand_position.y == destination.y) {
        return;
    }
    TacticsObjectMoveFn original = g_original_tactics_move;
    if (original) {
        original(stand_object, PackBoardPosition(destination), true, true);
    }
}

void ReturnStandForOwner(void* owner, int move_dx, int move_dy) {
    ReturnStand(FindStandBindingForOwner(owner), move_dx,
                       move_dy);
}

void MoveStandInFront(void* owner) {
    StandBinding* binding = FindStandBindingForOwner(owner);
    if (!binding || !binding->owner || !binding->stand) {
        return;
    }
    void* owner_object = FindCharacterTacticsObject(binding->owner);
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    BoardPosition owner_position;
    BoardPosition stand_position;
    int facing_x = 0;
    int facing_y = 0;
    if (!owner_object || !stand_object ||
        !ReadTacticsPosition(owner_object, &owner_position) ||
        !ReadTacticsPosition(stand_object, &stand_position)) {
        return;
    }
    ReadTacticsObjectFacingVector(owner_object, &facing_x, &facing_y);
    if (facing_x == 0 && facing_y == 0) {
        facing_x = owner_position.x - stand_position.x;
        facing_y = owner_position.y - stand_position.y;
    }
    const int abs_x = facing_x < 0 ? -facing_x : facing_x;
    const int abs_y = facing_y < 0 ? -facing_y : facing_y;
    if (abs_x == 0 && abs_y == 0) {
        return;
    }
    if (abs_x >= abs_y) {
        facing_x = facing_x < 0 ? -1 : 1;
        facing_y = 0;
    } else {
        facing_x = 0;
        facing_y = facing_y < 0 ? -1 : 1;
    }
    binding->last_direction_x = facing_x;
    binding->last_direction_y = facing_y;
    BoardPosition destination = {owner_position.x + facing_x,
                                  owner_position.y + facing_y};
    ResolveStandTile(binding->owner, owner_position, facing_x, facing_y,
                     stand_position, binding->front_x, binding->front_y,
                     &destination);
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(binding->owner, &width, &height) ||
        width <= 0 || height <= 0 || destination.x < 0 ||
        destination.y < 0 || destination.x >= width ||
        destination.y >= height) {
        destination = owner_position;
    }
    const bool already_there = stand_position.x == destination.x &&
                                stand_position.y == destination.y;
    if (!already_there) {
        TacticsObjectMoveFn original = g_original_tactics_move;
        if (original) {
            original(stand_object, PackBoardPosition(destination), true, true);
        }
    }
}

void MoveStandToAttackTile(void* owner, void* turn_action) {
    StandBinding* binding = FindStandBindingForOwner(owner);
    if (!binding || !binding->owner || !binding->stand || !turn_action ||
        !IsReadableAddress(static_cast<const char*>(turn_action) + 0x10,
                           sizeof(std::uint64_t))) {
        return;
    }
    void* owner_object = FindCharacterTacticsObject(binding->owner);
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    BoardPosition owner_position;
    BoardPosition stand_position;
    BoardPosition destination;
    if (!owner_object || !stand_object ||
        !ReadTacticsPosition(owner_object, &owner_position) ||
        !ReadTacticsPosition(stand_object, &stand_position) ||
        !ReadBoardPosition(*reinterpret_cast<const std::uint64_t*>(
                               static_cast<const char*>(turn_action) + 0x10),
                           &destination)) {
        return;
    }
    if (stand_position.x == destination.x &&
        stand_position.y == destination.y) {
        return;
    }
    int dx = destination.x - owner_position.x;
    int dy = destination.y - owner_position.y;
    const int abs_x = dx < 0 ? -dx : dx;
    const int abs_y = dy < 0 ? -dy : dy;
    if (abs_x == 0 && abs_y == 0) {
        return;
    }
    if (abs_x >= abs_y) {
        dx = dx < 0 ? -1 : 1;
        dy = 0;
    } else {
        dx = 0;
        dy = dy < 0 ? -1 : 1;
    }
    binding->last_direction_x = dx;
    binding->last_direction_y = dy;
    void* stand_character = nullptr;
    if (ReadTacticsObjectCharacter(stand_object, &stand_character) &&
        IsWritableAddress(static_cast<void*>(static_cast<char*>(stand_character) +
                                             kCharacterFacingOffset),
                          sizeof(int) * 2)) {
        *reinterpret_cast<int*>(static_cast<char*>(stand_character) +
                                  kCharacterFacingOffset) = dx;
        *reinterpret_cast<int*>(static_cast<char*>(stand_character) +
                                  kCharacterFacingOffset + sizeof(int)) = dy;
    }
    TacticsObjectMoveFn original = g_original_tactics_move;
    if (original) {
        original(stand_object, PackBoardPosition(destination), true, true);
    }
}

void ReturnStandForStand(void* stand) {
    ReturnStand(FindStandBindingForStand(stand));
}

StandBinding* FindFlaggedStand(void* character) {
    if (!g_any_stand_ignored || !character) {
        return nullptr;
    }
    for (StandBinding& binding : g_stand_bindings) {
        if (binding.stand != character ||
            (!binding.ignored && binding.ai_penalty <= 0)) {
            continue;
        }
        const unsigned turn = g_turn_number;
        if (binding.ignored_checked_turn != turn) {
            binding.ignored_checked_turn = turn;
            binding.ignored_confirmed =
                StandBindingIsLive(binding) && IsStand(character);
        }
        return binding.ignored_confirmed ? &binding : nullptr;
    }
    return nullptr;
}

void EnforceStandLeash(void* character) {
    StandBinding* binding = FindStandBindingForOwner(character);
    if (!binding || binding->leash <= 0 || !binding->stand) {
        return;
    }
    void* owner_object = FindCharacterTacticsObject(binding->owner);
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    BoardPosition owner_position;
    BoardPosition stand_position;
    if (!owner_object || !stand_object ||
        !ReadTacticsPosition(owner_object, &owner_position) ||
        !ReadTacticsPosition(stand_object, &stand_position)) {
        return;
    }
    const int dx = stand_position.x - owner_position.x;
    const int dy = stand_position.y - owner_position.y;
    const int ax = dx < 0 ? -dx : dx;
    const int ay = dy < 0 ? -dy : dy;
    const int distance = ax > ay ? ax : ay;
    if (distance > binding->leash) {
        LogOnce(&g_logged_stand_leash, kOwner,
                "stand_leash: pulled a stand back to its owner");
        ReturnStand(binding);
    }
}

void ApplyStandHealthLink(void* character, const void* damage_instance,
                          int amount) {
    StandBinding* binding = FindStandBindingForStand(character);
    if (!binding || binding->link_percent <= 0 || amount <= 0 ||
        !binding->owner || !damage_instance) {
        return;
    }
    void* source = nullptr;
    if (IsReadableAddress(static_cast<const char*>(damage_instance) + 0x10,
                          sizeof(void*))) {
        source = *reinterpret_cast<void* const*>(
            static_cast<const char*>(damage_instance) + 0x10);
    }
    const bool owner_acting =
        g_seven_action_depth != 0 && g_seven_action.actor &&
        (g_seven_action.actor == binding->owner ||
         BruiseCharactersMatch(g_seven_action.actor, binding->owner));
    if (owner_acting ||
        (source && (source == binding->owner ||
                    BruiseCharactersMatch(source, binding->owner)))) {
        LogOnce(&g_logged_stand_link_skipped, kOwner,
                "stand_health_link: ignored damage the owner dealt to its own stand");
        return;
    }
    long long owner_damage =
        static_cast<long long>(amount) * binding->link_percent / 100;
    if (owner_damage < 1) {
        owner_damage = 1;
    }
    if (owner_damage > 0x3fffffff) {
        owner_damage = 0x3fffffff;
    }
    LogOnce(&g_logged_stand_link, kOwner,
            "stand_health_link: passed stand damage on to its owner");
    DispatchVanillaEffect(binding->owner, "HealthGain",
                          -static_cast<int>(owner_damage), binding->stand);
}

bool WriteStandFacing(void* stand, int facing_x, int facing_y) {
    void* stand_object = FindCharacterTacticsObject(stand);
    void* stand_character = nullptr;
    if (!stand_object ||
        !ReadTacticsObjectCharacter(stand_object, &stand_character) ||
        !IsWritableAddress(static_cast<void*>(static_cast<char*>(stand_character) +
                                             kCharacterFacingOffset),
                           sizeof(int) * 2)) {
        return false;
    }
    *reinterpret_cast<int*>(static_cast<char*>(stand_character) +
                            kCharacterFacingOffset) = facing_x;
    *reinterpret_cast<int*>(static_cast<char*>(stand_character) +
                            kCharacterFacingOffset + sizeof(int)) = facing_y;
    return true;
}

volatile LONG g_stand_facing_logs = 0;

void ReapplyStandFacing(void* stand) {
    StandBinding* binding = FindStandBindingForStand(stand);
    if (!binding || (binding->want_facing_x == 0 && binding->want_facing_y == 0)) {
        return;
    }
    int before_x = 0;
    int before_y = 0;
    void* stand_object = FindCharacterTacticsObject(stand);
    const bool had = stand_object &&
                     ReadTacticsObjectFacingVector(stand_object, &before_x,
                                                   &before_y);
    WriteStandFacing(stand, binding->want_facing_x, binding->want_facing_y);
    if (g_log && InterlockedIncrement(&g_stand_facing_logs) <= 12) {
        char message[160];
        message[0] = 0;
        SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                   "stand facing at ability start was (");
        cursor = AppendDecimal(message, cursor, sizeof(message),
                               had ? before_x : 99);
        cursor = AppendText(message, cursor, sizeof(message), ",");
        cursor = AppendDecimal(message, cursor, sizeof(message),
                               had ? before_y : 99);
        cursor = AppendText(message, cursor, sizeof(message), "), wanted (");
        cursor = AppendDecimal(message, cursor, sizeof(message),
                               binding->want_facing_x);
        cursor = AppendText(message, cursor, sizeof(message), ",");
        cursor = AppendDecimal(message, cursor, sizeof(message),
                               binding->want_facing_y);
        AppendText(message, cursor, sizeof(message), ")");
        Log(kOwner, message);
    }
}

bool AbilityHasStandCommand(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    (void)gon;
    return AbilityKeywords(ability)->stand_command;
}

void ArmStandCommand(void* owner, const void* ability) {
    const bool shove = ability && AbilityKeywords(ability)->stand_shove;
    if (!owner || !ability || !FindStandBindingForOwner(owner) ||
        !(AbilityHasStandCommand(ability) || shove) || !g_gon_get_field) {
        return;
    }
    void* attacker = nullptr;
    if (shove) {
        attacker = g_current_turn_character;
        if (!attacker || attacker == owner ||
            BruiseCharactersMatch(attacker, owner) ||
            !g_vanilla_character_is_enemy ||
            !g_vanilla_character_is_enemy(owner, attacker, 0)) {
            LogOnce(&g_logged_stand_shove_failed, kOwner,
                    "stand_shove: the current turn's character is not an enemy of the owner; nothing to shove");
            return;
        }
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    GameString key;
    void* node = nullptr;
    if (InitGameString(&key, shove ? "stand_shove" : "stand_command")) {
        node = g_gon_get_field(const_cast<void*>(gon), &key);
        if (g_game_string_destroy) {
            g_game_string_destroy(&key);
        }
    }
    if (!node) {
        return;
    }
    g_pending_command_owner = owner;
    g_pending_command_node = node;
    g_pending_command_shove = shove;
    g_pending_shove_attacker = attacker;
    LogOnce(&g_logged_stand_command_armed, kOwner,
            "stand_command: armed by an owner ability trigger");
}

struct RunPendingDepthGuard {
    RunPendingDepthGuard() { ++g_run_pending_depth; }
    ~RunPendingDepthGuard() { --g_run_pending_depth; }
};

void RunPendingStandCommand(void* character) {
    if (!g_pending_command_owner || !character || g_run_pending_depth > 0) {
        return;
    }
    RunPendingDepthGuard depth_guard;
    StandBinding* pending_binding = FindStandBindingForOwner(g_pending_command_owner);
    StandBinding* action_binding = FindStandBindingForOwner(character);
    const bool same_owner =
        character == g_pending_command_owner ||
        BruiseCharactersMatch(character, g_pending_command_owner) ||
        (pending_binding && pending_binding == action_binding);
    if (!same_owner) {
        LogOnce(&g_logged_stand_command_mismatch, kOwner,
                "stand_command: a different character finished its action; still waiting");
        return;
    }
    void* owner = g_pending_command_owner;
    void* node = g_pending_command_node;
    const bool shove = g_pending_command_shove;
    void* attacker = g_pending_shove_attacker;
    g_pending_command_owner = nullptr;
    g_pending_command_node = nullptr;
    g_pending_command_shove = false;
    g_pending_shove_attacker = nullptr;
    StandBinding* binding = FindStandBindingForOwner(owner);
    if (!binding || !binding->stand || !node || !g_original_effect_dispatch) {
        LogOnce(&g_logged_stand_command_failed, kOwner,
                "stand_command: no bound stand or dispatcher; command dropped");
        return;
    }
    void* stand_object = FindCharacterTacticsObject(binding->stand);
    int facing_x = 0;
    int facing_y = 0;
    if (shove && binding->form_reaction_swap) {
        void* owner_object = FindCharacterTacticsObject(owner);
        BoardPosition owner_tile;
        BoardPosition stand_tile;
        if (!owner_object || !stand_object || !g_original_tactics_move ||
            !ReadTacticsPosition(owner_object, &owner_tile) ||
            !ReadTacticsPosition(stand_object, &stand_tile) ||
            (owner_tile.x == stand_tile.x && owner_tile.y == stand_tile.y)) {
            return;
        }
        void* occupant = FindCharacterAtPosition(owner, stand_tile);
        if (occupant && occupant != binding->stand) {
            LogOnce(&g_logged_stand_swap_failed, kOwner,
                    "stand_form_reaction swap: another unit stands on the stand's tile; no swap");
            return;
        }
        g_original_tactics_move(owner_object, PackBoardPosition(stand_tile),
                                true, true);
        g_original_tactics_move(stand_object, PackBoardPosition(owner_tile),
                                true, true);
        LogOnce(&g_logged_stand_swap, kOwner,
                "stand_form_reaction swap: owner and stand traded places");
        return;
    }
    if (shove && ++g_shove_count > 6) {
        LogOnce(&g_logged_stand_shove_failed, kOwner,
                "stand_shove: more than 6 shoves in one round; dropped");
        return;
    }
    if (shove) {
        void* attacker_object =
            attacker ? FindCharacterTacticsObject(attacker) : nullptr;
        BoardPosition attacker_position;
        int width = 0;
        int height = 0;
        if (!stand_object || !attacker_object ||
            !ReadTacticsPosition(attacker_object, &attacker_position) ||
            !ReadTacticsGridSize(owner, &width, &height) ||
            !g_original_tactics_move) {
            LogOnce(&g_logged_stand_shove_failed, kOwner,
                    "stand_shove: could not read the attacker or the board; shove dropped");
            return;
        }
        static const int kSideX[4] = {1, -1, 0, 0};
        static const int kSideY[4] = {0, 0, 1, -1};
        const int first = NextSuperstateRoll(4);
        bool found = false;
        BoardPosition tile = {0, 0};
        BoardPosition push_to = attacker_position;
        bool push = false;
        for (int pass = 0; pass < 3 && !found; ++pass) {
            for (int i = 0; i < 4 && !found; ++i) {
                const int side = (first + i) % 4;
                const BoardPosition candidate = {
                    attacker_position.x + kSideX[side],
                    attacker_position.y + kSideY[side]};
                const BoardPosition destination = {
                    attacker_position.x - kSideX[side],
                    attacker_position.y - kSideY[side]};
                if (candidate.x < 0 || candidate.y < 0 ||
                    candidate.x >= width || candidate.y >= height) {
                    continue;
                }
                const bool destination_ok =
                    destination.x >= 0 && destination.y >= 0 &&
                    destination.x < width && destination.y < height &&
                    FindBlockerAtPosition(owner, destination) == nullptr;
                if (pass < 2 && !destination_ok) {
                    continue;
                }
                if (pass == 0 &&
                    FindBlockerAtPosition(owner, candidate) != nullptr) {
                    continue;
                }
                tile = candidate;
                facing_x = -kSideX[side];
                facing_y = -kSideY[side];
                push = destination_ok;
                push_to = destination;
                found = true;
            }
        }
        if (!found) {
            LogOnce(&g_logged_stand_shove_failed, kOwner,
                    "stand_shove: no usable tile beside the attacker; shove dropped");
            return;
        }
        g_original_tactics_move(stand_object, PackBoardPosition(tile), true,
                                true);
        LogOnce(&g_logged_stand_shove, kOwner,
                "stand_shove: stand placed beside the attacker");
        if (push) {
            g_original_tactics_move(attacker_object, PackBoardPosition(push_to),
                                    true, true);
            LogOnce(&g_logged_stand_shove_pushed, kOwner,
                    "stand_shove: the attacker was moved one tile away from the stand");
        }
        BoardPosition stand_now;
        if (ReadTacticsPosition(stand_object, &stand_now) &&
            (stand_now.x != tile.x || stand_now.y != tile.y)) {
            if (g_log && InterlockedIncrement(&g_stand_facing_logs) <= 24) {
                char message[160];
                message[0] = 0;
                SIZE_T cursor = AppendText(message, 0, sizeof(message),
                                           "stand_shove: the stand was at (");
                cursor = AppendDecimal(message, cursor, sizeof(message), stand_now.x);
                cursor = AppendText(message, cursor, sizeof(message), ",");
                cursor = AppendDecimal(message, cursor, sizeof(message), stand_now.y);
                cursor = AppendText(message, cursor, sizeof(message), ") after the push, placed on (");
                cursor = AppendDecimal(message, cursor, sizeof(message), tile.x);
                cursor = AppendText(message, cursor, sizeof(message), ",");
                cursor = AppendDecimal(message, cursor, sizeof(message), tile.y);
                AppendText(message, cursor, sizeof(message), "); restoring it");
                Log(kOwner, message);
            }
            g_original_tactics_move(stand_object, PackBoardPosition(tile), true,
                                    true);
        }
    } else {
        MoveStandInFront(owner);
        void* owner_object = FindCharacterTacticsObject(owner);
        if (!owner_object || !stand_object ||
            !ReadTacticsObjectFacingVector(owner_object, &facing_x,
                                           &facing_y)) {
            LogOnce(&g_logged_stand_command_failed, kOwner,
                    "stand_command: could not read the owner's facing; command dropped");
            return;
        }
        const int abs_x = facing_x < 0 ? -facing_x : facing_x;
        const int abs_y = facing_y < 0 ? -facing_y : facing_y;
        if (abs_x == 0 && abs_y == 0) {
            facing_x = binding->last_direction_x;
            facing_y = binding->last_direction_y;
        } else if (abs_x >= abs_y) {
            facing_x = facing_x < 0 ? -1 : 1;
            facing_y = 0;
        } else {
            facing_x = 0;
            facing_y = facing_y < 0 ? -1 : 1;
        }
        if (facing_x == 0 && facing_y == 0) {
            LogOnce(&g_logged_stand_command_failed, kOwner,
                    "stand_command: owner facing is zero; command dropped");
            return;
        }
        binding->last_direction_x = facing_x;
        binding->last_direction_y = facing_y;
    }
    binding->want_facing_x = facing_x;
    binding->want_facing_y = facing_y;
    WriteStandFacing(binding->stand, facing_x, facing_y);
    GameString effect;
    if (!InitGameString(&effect, "ForceUseAbility")) {
        return;
    }
    LogOnce(&g_logged_stand_command, kOwner,
            "stand_command: forcing the stand to cast its commanded ability");
    g_stand_command_active = !shove;
    g_original_effect_dispatch(&effect, binding->stand, 1, node, binding->stand,
                               nullptr, false, false);
    FreeGameString(&effect);
}

volatile LONG g_logged_stand_position_bad = 0;
void ResolveStandTile(void* owner, const BoardPosition& owner_position,
                      int facing_x, int facing_y,
                      const BoardPosition& stand_position,
                      const char* expr_x, const char* expr_y,
                      BoardPosition* tile) {
    if (!expr_x[0] && !expr_y[0]) {
        return;
    }
    SpawnExprVars vars = {owner_position.x, owner_position.y, 10, 10,
                          facing_x, facing_y, stand_position.x,
                          stand_position.y};
    int width = 0;
    int height = 0;
    if (ReadTacticsGridSize(owner, &width, &height) && width > 0 &&
        width <= 64 && height > 0 && height <= 64) {
        vars.w = width;
        vars.h = height;
    }
    BoardPosition result = *tile;
    if ((expr_x[0] && !EvaluateSpawnExpression(expr_x, vars, &result.x)) ||
        (expr_y[0] && !EvaluateSpawnExpression(expr_y, vars, &result.y)) ||
        result.x < 0 || result.y < 0 || result.x >= vars.w ||
        result.y >= vars.h) {
        LogOnce(&g_logged_stand_position_bad, kOwner,
                "stand_home/stand_front expression invalid or off the board; "
                "default tile used");
        return;
    }
    *tile = result;
}
