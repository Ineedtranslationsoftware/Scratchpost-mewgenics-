constexpr std::uint32_t kGlotonGetMoveRva = 0xC6250;
constexpr std::uint32_t kGlotonGameDataRva = 0x13C79D0;
constexpr unsigned char kGlotonGetMoveBytes[] = {
    0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x74,
    0x24, 0x10, 0x48, 0x89, 0x7c, 0x24, 0x18, 0x55
};
using GlotonGetMoveFn = void*(__fastcall*)(void*, void*);
GlotonGetMoveFn g_gloton_get_move = nullptr;
volatile LONG g_gloton_logged_innate = 0;
volatile LONG g_gloton_logged_move = 0;
volatile LONG g_gloton_logged_missing = 0;
volatile LONG g_gloton_logged_cost = 0;
volatile LONG g_gloton_logged_refresh = 0;
thread_local void* g_gloton_refresh_character = nullptr;

struct WeaponMoveRule {
    char owner[kIdBufSize];
    char from[kIdBufSize];
    char to[kIdBufSize];
};
constexpr int kMaxWeaponMoves = 64;
WeaponMoveRule g_weapon_moves[kMaxWeaponMoves] = {};
int g_weapon_move_count = 0;

void BuildWeaponMoves() {
    g_weapon_move_count = 0;
    for (int i=0; i<g_gimmick_rule_count; ++i) {
        const auto& line = g_gimmick_rules[i];
        if (!TextEquals(line.type,"weapon_as_move")) continue;
        if (g_weapon_move_count == kMaxWeaponMoves) {
            Log(kOwner,"WeaponAsMove: registration limit reached");
            break;
        }
        WeaponMoveRule rule{};
        CopyRuleText(rule.owner,sizeof(rule.owner),line.passive);
        GetRuleArg(line.args,"from",rule.from,sizeof(rule.from));
        GetRuleArg(line.args,"to",rule.to,sizeof(rule.to));
        if (!rule.owner[0] || TextEquals(rule.owner,"*") || (bool(rule.from[0]) != bool(rule.to[0]))) {
            Log(kOwner,"WeaponAsMove needs an owner and either both from and to or neither");
            continue;
        }
        g_weapon_moves[g_weapon_move_count++] = rule;
    }
}

const WeaponMoveRule* ActiveWeaponMove(void* character, const void* cat, bool cached=false) {
    for (int i=0; i<g_weapon_move_count; ++i) {
        const auto& r = g_weapon_moves[i];
        if (character && (cached ? CharacterHasPassive(character,r.owner,nullptr)
                                 : CharacterHasPassiveUncached(character,r.owner,nullptr))) return &r;
        if (cat && FindPassiveInCatData(cat,r.owner,nullptr)) return &r;
    }
    return nullptr;
}
const char* WeaponMoveId(const WeaponMoveRule& rule, const char* id) {
    return rule.from[0] && TextEquals(rule.from,id) ? rule.to : id;
}
bool ReadCharacterGeneration(const void* character, std::uint64_t* out);
struct MoveSlotOwner {
    void* character;
    void* battle;
    std::uint64_t generation;
    const WeaponMoveRule* rule;
    ULONGLONG retry;
};
MoveSlotOwner g_move_slot_owners[128] = {};
MoveSlotOwner* MoveSlotFor(void* unit, bool create) {
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(unit,&generation)) return nullptr;
    void* battle = ReadBattleKey(unit);
    MoveSlotOwner* empty = nullptr;
    for (auto& slot : g_move_slot_owners) {
        if (slot.character==unit && slot.generation==generation && slot.battle==battle) return &slot;
        if (!empty && (!slot.character || slot.battle!=battle || slot.character==unit)) empty=&slot;
    }
    if (!create || !empty) return nullptr;
    *empty={unit,battle,generation,nullptr,0};
    return empty;
}

bool GlotonLiveWeaponAbility(void* character, char* id, SIZE_T capacity) {
    if (!character || !id || !capacity || !g_character_find_ability) return false;
    GameString name;
    if (!InitGameString(&name, "weapon")) return false;
    void* weapon = g_character_find_ability(character, &name, true);
    FreeGameString(&name);
    if (!weapon || !IsReadableAddress(static_cast<const char*>(weapon) + 0x28, sizeof(void*))) return false;
    const void* gon = *reinterpret_cast<const void* const*>(static_cast<const char*>(weapon) + 0x28);
    if (!gon || !StdStringReadValue(static_cast<const char*>(gon) + 0x88, id, capacity) || !id[0]) return false;
    return true;
}

void* __fastcall Hook_GlotonGetMove(void* cat_data, void* result) {
    void* returned = g_gloton_get_move ? g_gloton_get_move(cat_data, result) : result;
    if (!cat_data || !result || !g_string_assign || !g_game_base) {
        return returned;
    }
    void* live = g_gloton_refresh_character ? g_gloton_refresh_character : g_current_turn_character;
    if (live && (!IsReadableAddress(static_cast<const char*>(live) + 0x88, sizeof(void*)) ||
                 *reinterpret_cast<const void* const*>(static_cast<const char*>(live) + 0x88) != cat_data)) {
        live = nullptr;
    }
    const auto* rule = ActiveWeaponMove(live,cat_data);
    if (!rule) return returned;
    char live_ability[kIdBufSize] = {};
    if (live && GlotonLiveWeaponAbility(live, live_ability, sizeof(live_ability))) {
        const char* selected = WeaponMoveId(*rule,live_ability);
        g_string_assign(result, selected, StringLength(selected));
        LogOnce(&g_gloton_logged_move, kOwner, "WeaponAsMove: replaced movement with live weapon ability");
        return returned;
    }
    char item_id[kIdBufSize] = {};
    const char* cat = static_cast<const char*>(cat_data);
    if (IsReadableAddress(cat + 0xAD0, 0x28) &&
        *reinterpret_cast<const long long*>(cat + 0xAD0) != -1) {
        StdStringReadValue(cat + 0xAD8, item_id, sizeof(item_id));
    }
    if (!IsReadableAddress(reinterpret_cast<const void*>(g_game_base + kGlotonGameDataRva), sizeof(void*))) {
        return returned;
    }
    const void* game_data = *reinterpret_cast<void* const*>(g_game_base + kGlotonGameDataRva);
    const char* database = static_cast<const char*>(game_data);
    if (!database || !IsReadableAddress(database + 0x508, 0x160)) {
        return returned;
    }
    if (!item_id[0] || TextEquals(item_id, "None")) {
        char class_id[kIdBufSize] = {};
        if (StdStringReadValue(cat + kCatDataClassStringOffset, class_id, sizeof(class_id)) && class_id[0]) {
            const void* class_node = GetGonFieldValue(database + 0x508, class_id);
            const void* innate = GetGonFieldValue(class_node, "innate_items");
            if (ReadGonFieldString(innate, "weapon", item_id, sizeof(item_id)) && item_id[0]) {
                LogOnce(&g_gloton_logged_innate, kOwner, "WeaponAsMove: using class innate weapon");
            }
        }
    }
    if (!item_id[0] || TextEquals(item_id, "None")) {
        LogOnce(&g_gloton_logged_missing, kOwner, "WeaponAsMove: no equipped or innate weapon found");
        return returned;
    }
    const void* item = GetGonFieldValue(database + 0x5B8, item_id);
    char ability_id[kIdBufSize] = {};
    if (ReadGonFieldString(item, "ability", ability_id, sizeof(ability_id)) && ability_id[0] &&
        !TextEquals(ability_id, "None")) {
        const char* selected = WeaponMoveId(*rule,ability_id);
        g_string_assign(result, selected, StringLength(selected));
        LogOnce(&g_gloton_logged_move, kOwner, "WeaponAsMove: replaced movement with weapon ability");
    } else {
        LogOnce(&g_gloton_logged_missing, kOwner, "WeaponAsMove: weapon has no usable ability");
    }
    return returned;
}

void GlotonSyncCombatMove() {
    void* unit = g_current_turn_character;
    if (!g_weapon_move_count || !unit || !g_gloton_get_move ||
        !g_character_refresh_abilities || g_gloton_refresh_character) return;
    const auto* rule = ActiveWeaponMove(unit,nullptr,true);
    auto* slot = MoveSlotFor(unit,rule!=nullptr);
    if (!slot || (!rule && !slot->rule)) return;
    const auto now = GetTickCount64();
    if (rule) {
        char raw[kIdBufSize] = {};
        if (GlotonLiveWeaponAbility(unit,raw,sizeof(raw)) &&
            IsReadableAddress(static_cast<const char*>(unit) + 0xD0, sizeof(void*))) {
            const void* move = *reinterpret_cast<const void* const*>(static_cast<const char*>(unit) + 0xD0);
            if (move && AbilityHasId(move, WeaponMoveId(*rule,raw))) {
                slot->rule = rule;
                return;
            }
        } else if (slot->rule == rule) return;
        if (slot->rule == rule && now < slot->retry) return;
    }
    slot->rule = rule;
    slot->retry = now + 2000;
    void* previous = g_gloton_refresh_character;
    g_gloton_refresh_character = unit;
    g_character_refresh_abilities(unit);
    g_gloton_refresh_character = previous;
    LogOnce(&g_gloton_logged_refresh, kOwner, "WeaponAsMove: refreshed movement after a rule or equipment change");
}

void GlotonApplyMoveCost(void* ability) {
    if (!g_gloton_get_move || !ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x10, sizeof(void*))) return;
    void* caster = *reinterpret_cast<void**>(static_cast<char*>(ability) + 0x10);
    if (!caster || !IsReadableAddress(static_cast<const char*>(caster) + 0xD0, sizeof(void*)) ||
        *reinterpret_cast<void**>(static_cast<char*>(caster) + 0xD0) != ability ||
        !ActiveWeaponMove(caster,nullptr) ||
        !IsWritableAddress(static_cast<char*>(ability) + 0x40, 8) ||
        !IsWritableAddress(static_cast<char*>(ability) + 0x89B, 1)) return;
    *reinterpret_cast<int*>(static_cast<char*>(ability) + 0x40) = 1;
    *reinterpret_cast<int*>(static_cast<char*>(ability) + 0x44) = 0;
    *(static_cast<unsigned char*>(ability) + 0x89B) = 1;
    LogOnce(&g_gloton_logged_cost, kOwner, "WeaponAsMove: applied movement cost to weapon ability");
}
