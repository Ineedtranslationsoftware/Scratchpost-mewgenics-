bool UnitHasRingTag(void* character, const char* tag);

constexpr int kMaxBasicGrabs = 16;
constexpr int kMaxGrabLookFields = 8;
constexpr int kConsumedStatusComponentId = 0x275;
constexpr int kConsumingStatusComponentId = 0x276;
constexpr int kCharacterCatPartsOffset = 0x90;
constexpr int kCatPartsOverrideMapOffset = 0x828;
constexpr std::uint32_t kCatPartsRefreshRva = 0x75C3B0;
constexpr unsigned char kExpectedCatPartsRefreshPrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x55,
};
using CatPartsRefreshFn = void(__fastcall*)(void* cat_parts);

struct GrabLookField {
    char key[16];
    int value;
};

struct BasicGrab {
    void* target;
    void* holder;
    void* battle;
    void* status_node;
    char status[kIdBufSize];
    bool carry;
    char basic[kIdBufSize];
    char spell[kIdBufSize];
    char knock_off[kIdBufSize];
    char turn_cast[kIdBufSize];
    int knock_by;
    bool knock_random;
    int knock_chance;
    int look_count;
    GrabLookField look[kMaxGrabLookFields];
};
BasicGrab g_basic_grabs[kMaxBasicGrabs] = {};

struct BasicGrabPending {
    void* target;
    void* holder;
    void* battle;
    const void* gon;
};
BasicGrabPending g_basic_grab_pending[kMaxBasicGrabs] = {};
int g_basic_grab_pending_next = 0;

struct BasicGrabPassiveMark {
    void* cat;
    void* battle;
    const void* gon;
};
BasicGrabPassiveMark g_basic_grab_passive_marks[kMaxBasicGrabs] = {};
int g_basic_grab_passive_next = 0;

void* g_basic_grab_knock_off[kMaxBasicGrabs] = {};
int g_basic_grab_knock_off_next = 0;

volatile LONG g_logged_basic_grab = 0;
volatile LONG g_logged_basic_grab_block = 0;
volatile LONG g_logged_basic_grab_release = 0;
volatile LONG g_logged_basic_grab_carry = 0;
volatile LONG g_logged_basic_grab_carry_fail = 0;
volatile LONG g_logged_basic_grab_look = 0;
volatile LONG g_logged_basic_grab_knock_off = 0;
volatile LONG g_logged_basic_grab_knock_off_fail = 0;

const void* BasicGrabAbilityOf(const void* damage_instance) {
    return *reinterpret_cast<const void* const*>(
        static_cast<const char*>(damage_instance) + kDamageInstanceAbilityOffset);
}

bool BasicGrabHasBlock(const void* gon, const char* field) {
    return gon && GonNodeType(GetGonFieldValue(gon, field)) == 3;
}

void BasicGrabForgetOtherBattles(void* reference) {
    void* battle = ReadBattleKey(reference);
    if (!battle) {
        return;
    }
    for (BasicGrab& grab : g_basic_grabs) {
        if (grab.target && grab.battle != battle) {
            MemoryZeroBytes(&grab, sizeof(grab));
        }
    }
}

BasicGrab* FindBasicGrabCarry(void* cat) {
    for (BasicGrab& grab : g_basic_grabs) {
        if (grab.target == cat && grab.carry) {
            return &grab;
        }
    }
    return nullptr;
}

bool BasicGrabCarrying(const BasicGrab& grab) {
    return FollowUpCharacterAlive(grab.holder) && FollowUpCharacterAlive(grab.target) &&
           NativeCharacterHasStatus(grab.holder, kConsumedStatusComponentId) &&
           NativeCharacterHasStatus(grab.target, kConsumingStatusComponentId);
}

bool BasicGrabHeld(const BasicGrab& grab) {
    if (grab.carry) {
        return BasicGrabCarrying(grab);
    }
    if (!FollowUpCharacterAlive(grab.holder) || !FollowUpCharacterAlive(grab.target)) {
        return false;
    }
    void* ht = FindCharacterTacticsObject(grab.holder);
    void* tt = FindCharacterTacticsObject(grab.target);
    BoardPosition h = {}, t = {};
    if (!ht || !tt || !ReadTacticsPosition(ht, &h) || !ReadTacticsPosition(tt, &t) ||
        std::abs(h.x - t.x) > 1 || std::abs(h.y - t.y) > 1) {
        return false;
    }
    int stacks = 0;
    return ReadLiveStatusStacksByName(grab.target, grab.status, &stacks) && stacks > 0;
}

void* BasicGrabCatParts(void* character) {
    if (!character || !IsReadableAddress(static_cast<const char*>(character) + kCharacterCatPartsOffset,
                                         sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void* const*>(static_cast<const char*>(character) + kCharacterCatPartsOffset);
}

char* CatPartsOverrideNode(void* parts, const char* key) {
    char* map = static_cast<char*>(parts) + kCatPartsOverrideMapOffset;
    if (!parts || !IsReadableAddress(map, 0x18)) {
        return nullptr;
    }
    char* head = *reinterpret_cast<char**>(map + 0x08);
    const SIZE_T size = *reinterpret_cast<const SIZE_T*>(map + 0x10);
    if (!head || size > 64 || !IsReadableAddress(head, 0x10)) {
        return nullptr;
    }
    const SIZE_T key_size = static_cast<SIZE_T>(lstrlenA(key));
    char* node = *reinterpret_cast<char**>(head);
    for (SIZE_T i = 0; node && node != head && i < size; ++i) {
        if (!IsReadableAddress(node, 0x38)) {
            return nullptr;
        }
        SIZE_T n = 0;
        const char* text = StdStringData(node + 0x10, &n);
        if (text && n == key_size && MemoryEquals(text, key, n)) {
            return node;
        }
        node = *reinterpret_cast<char**>(node);
    }
    return nullptr;
}

bool CurrentCatPartFrame(void* character, const StandPieceField& field, int* out) {
    if (char* node = CatPartsOverrideNode(BasicGrabCatParts(character), field.key)) {
        *out = *reinterpret_cast<const int*>(node + 0x30);
        return true;
    }
    const char* cat = static_cast<const char*>(ShieldUnitCatData(character));
    const char* frame = cat ? cat + kCatLookOffset + field.offset + kCatPartFrameOffset : nullptr;
    if (!frame || !IsReadableAddress(frame, sizeof(int))) {
        return false;
    }
    *out = *reinterpret_cast<const int*>(frame);
    return true;
}

void RefreshCatParts(void* parts) {
    static CatPartsRefreshFn refresh = nullptr;
    static bool checked = false;
    if (!checked && g_game_base) {
        checked = true;
        if (PrologueMatches(g_game_base, kCatPartsRefreshRva, kExpectedCatPartsRefreshPrologue,
                            sizeof(kExpectedCatPartsRefreshPrologue)) ||
            IsMewjectorHookEntry(g_game_base, kCatPartsRefreshRva)) {
            refresh = reinterpret_cast<CatPartsRefreshFn>(g_game_base + kCatPartsRefreshRva);
        } else {
            Log(kOwner, "grab_status: CatParts refresh bytes did not match; grab_look stays on");
        }
    }
    if (refresh && parts) {
        refresh(parts);
    }
}

void BasicGrabSaveLook(BasicGrab* grab, const void* look) {
    grab->look_count = 0;
    for (const StandPieceField& field : kStandPieceFields) {
        int frame = 0;
        if (field.offset < 0 || grab->look_count >= kMaxGrabLookFields || !GonHasField(look, field.key) ||
            !CurrentCatPartFrame(grab->target, field, &frame)) {
            continue;
        }
        GrabLookField& saved = grab->look[grab->look_count++];
        lstrcpynA(saved.key, field.key, sizeof(saved.key));
        saved.value = frame;
    }
}

void BasicGrabRestoreLook(BasicGrab* grab) {
    if (grab->look_count <= 0 || !FollowUpCharacterAlive(grab->target)) {
        grab->look_count = 0;
        return;
    }
    void* parts = BasicGrabCatParts(grab->target);
    bool changed = false;
    for (int i = 0; i < grab->look_count; ++i) {
        if (char* node = CatPartsOverrideNode(parts, grab->look[i].key)) {
            *reinterpret_cast<int*>(node + 0x30) = grab->look[i].value;
            changed = true;
        }
    }
    grab->look_count = 0;
    if (changed) {
        RefreshCatParts(parts);
        LogOnce(&g_logged_basic_grab_look, kOwner, "grab_status: a cat got its own look back");
    }
}

void BasicGrabRelease(BasicGrab* grab) {
    if (grab->carry) {
        BasicGrabRestoreLook(grab);
    }
    int stacks = 0;
    if (grab->status[0] && FollowUpCharacterAlive(grab->target) &&
        ReadLiveStatusStacksByName(grab->target, grab->status, &stacks) && stacks > 0) {
        if (stacks > 1 || !grab->status_node) {
            DispatchStatusThroughChain(grab->target, grab->status, -1, grab->target);
        } else {
            RemoveStatusThroughChain(grab->target, grab->status_node, grab->status, grab->target);
        }
    }
    MemoryZeroBytes(grab, sizeof(*grab));
    LogOnce(&g_logged_basic_grab_release, kOwner, "grab_status: a grabbed unit was let go");
}

bool BasicGrabWatch(void* victim, const void* damage_instance) {
    if (!StandRealHit(victim, damage_instance)) {
        return false;
    }
    const void* ability = BasicGrabAbilityOf(damage_instance);
    return ability && AbilityKeywords(ability)->grab_status;
}

void RunBasicGrabCarry(std::uintptr_t payload) {
    BasicGrabPending pending = g_basic_grab_pending[payload % kMaxBasicGrabs];
    g_basic_grab_pending[payload % kMaxBasicGrabs] = {};
    void* cat = pending.target;
    void* holder = pending.holder;
    const void* gon = pending.gon;
    if (!cat || !holder || !gon || !FollowUpCharacterAlive(cat) || !FollowUpCharacterAlive(holder) ||
        ReadBattleKey(cat) != pending.battle || ReadBattleKey(holder) != pending.battle ||
        !FindCharacterTacticsObject(holder) || FindBasicGrabCarry(cat) ||
        NativeCharacterHasStatus(cat, kConsumingStatusComponentId) ||
        NativeCharacterHasStatus(cat, kConsumedStatusComponentId) ||
        NativeCharacterHasStatus(holder, kConsumedStatusComponentId)) {
        return;
    }
    BasicGrab* slot = nullptr;
    for (BasicGrab& grab : g_basic_grabs) {
        if (!grab.target) {
            slot = &grab;
            break;
        }
    }
    void* carry = GetGonFieldValue(gon, "grab_carry");
    if (!slot || GonNodeType(carry) != 3) {
        return;
    }
    DispatchVanillaEffect(holder, "Consumed", 1, cat, carry);
    if (!NativeCharacterHasStatus(holder, kConsumedStatusComponentId)) {
        LogOnce(&g_logged_basic_grab_carry_fail, kOwner,
                "grab_status: Consumed did not take; the holder stays on the board");
        return;
    }
    BasicGrab& grab = *slot;
    grab = {};
    grab.target = cat;
    grab.holder = holder;
    grab.battle = pending.battle;
    grab.carry = true;
    ReadGonFieldString(gon, "grab_basic", grab.basic, sizeof(grab.basic));
    ReadGonFieldString(gon, "grab_spell", grab.spell, sizeof(grab.spell));
    if (!ReadGonFieldString(gon, "grab_knock_off", grab.knock_off, sizeof(grab.knock_off)) ||
        !grab.knock_off[0]) {
        lstrcpynA(grab.knock_off, grab.basic, sizeof(grab.knock_off));
    }
    ReadGonFieldString(gon, "grab_turn_cast", grab.turn_cast, sizeof(grab.turn_cast));
    char by[16] = {};
    if (ReadGonFieldString(gon, "grab_knock_by", by, sizeof(by))) {
        grab.knock_by = TextEquals(by, "any") ? 1 : TextEquals(by, "self") ? 2 : 0;
    }
    char to[16] = {};
    grab.knock_random = ReadGonFieldString(gon, "grab_knock_to", to, sizeof(to)) && TextEquals(to, "random");
    if (!ReadGonSignedInt(gon, "grab_knock_chance", 0, 100, &grab.knock_chance)) {
        grab.knock_chance = 100;
    }
    void* look = CharacterHasCatData(cat) ? GetGonFieldValue(gon, "grab_look") : nullptr;
    if (GonNodeType(look) == 3) {
        BasicGrabSaveLook(&grab, look);
        DispatchVanillaEffect(cat, "CatPartsTransform", 1, cat, look);
    }
    void* passives = GetGonFieldValue(gon, "grab_passives");
    bool marked = false;
    for (const BasicGrabPassiveMark& mark : g_basic_grab_passive_marks) {
        marked = marked || (mark.cat == cat && mark.battle == pending.battle && mark.gon == gon);
    }
    if (!marked && GonNodeType(passives) == 3) {
        DispatchVanillaEffect(cat, "ApplyPassives", 1, cat, passives);
        g_basic_grab_passive_marks[g_basic_grab_passive_next] = {cat, pending.battle, gon};
        g_basic_grab_passive_next = (g_basic_grab_passive_next + 1) % kMaxBasicGrabs;
    }
    char status[kIdBufSize] = {};
    int stacks = 0;
    if (ReadGonFieldString(gon, "grab_status", status, sizeof(status)) && status[0] &&
        ReadLiveStatusStacksByName(cat, status, &stacks) && stacks <= 0 &&
        DispatchStatusThroughChain(cat, status, 1, holder)) {
        CopyRuleText(grab.status, kIdBufSize, status);
        grab.status_node = GonFieldNode(gon, "grab_status");
    }
    LogOnce(&g_logged_basic_grab_carry, kOwner, "grab_status: a holder climbed onto a cat");
}

void BasicGrabAfterHit(void* victim, const void* damage_instance, bool missed) {
    if (missed || !FollowUpCharacterAlive(victim)) {
        return;
    }
    void* holder = DamageInstanceAttacker(damage_instance);
    const void* gon = AbilityDefinitionKey(BasicGrabAbilityOf(damage_instance));
    const bool any_unit = gon && ReadGonBool(gon, "grab_any", false);
    if (!holder || holder == victim || !FollowUpCharacterAlive(holder) ||
        (!any_unit && (!g_vanilla_character_is_enemy || !g_vanilla_character_is_enemy(holder, victim, 0)))) {
        return;
    }
    char status[kIdBufSize] = {};
    if (!gon || !ReadGonFieldString(gon, "grab_status", status, sizeof(status)) || !status[0]) {
        return;
    }
    char skip[kIdBufSize] = {};
    if (ReadGonFieldString(gon, "grab_skip_tag", skip, sizeof(skip)) && skip[0] && UnitHasRingTag(victim, skip)) {
        return;
    }
    BasicGrabForgetOtherBattles(victim);
    if (BasicGrabHasBlock(gon, "grab_carry")) {
        if ((!any_unit && !CharacterHasCatData(victim)) || FindBasicGrabCarry(victim)) {
            return;
        }
        for (const BasicGrabPending& pending : g_basic_grab_pending) {
            if (pending.target == victim || pending.holder == holder) {
                return;
            }
        }
        const int slot = g_basic_grab_pending_next;
        g_basic_grab_pending_next = (g_basic_grab_pending_next + 1) % kMaxBasicGrabs;
        g_basic_grab_pending[slot] = {victim, holder, ReadBattleKey(victim), gon};
        if (!QueueGameCallback(holder, &RunBasicGrabCarry, static_cast<std::uintptr_t>(slot))) {
            g_basic_grab_pending[slot] = {};
        }
        return;
    }
    BasicGrab* free_slot = nullptr;
    for (BasicGrab& grab : g_basic_grabs) {
        if (grab.target == victim && grab.holder == holder) {
            return;
        }
        if (!grab.target && !free_slot) {
            free_slot = &grab;
        }
    }
    int before = 0;
    int after = 0;
    if (!free_slot || !ReadLiveStatusStacksByName(victim, status, &before)) {
        return;
    }
    if (!DispatchStatusThroughChain(victim, status, 1, holder) ||
        !ReadLiveStatusStacksByName(victim, status, &after) || after <= before) {
        return;
    }
    *free_slot = {};
    free_slot->target = victim;
    free_slot->holder = holder;
    free_slot->battle = ReadBattleKey(victim);
    free_slot->status_node = GonFieldNode(gon, "grab_status");
    CopyRuleText(free_slot->status, kIdBufSize, status);
    LogOnce(&g_logged_basic_grab, kOwner, "grab_status: a unit was grabbed");
}

bool BasicGrabBlocked(void* ability, void* caster) {
    if (!ability || !caster) {
        return false;
    }
    bool basic_checked = false;
    for (const BasicGrab& grab : g_basic_grabs) {
        if (grab.target != caster || grab.battle != ReadBattleKey(caster)) {
            continue;
        }
        if (!basic_checked) {
            if (!DukeAbilityIsBasicAttack(caster, ability)) {
                return false;
            }
            basic_checked = true;
        }
        if (grab.carry) {
            char id[kIdBufSize] = {};
            if (!grab.basic[0] || (DukeAbilityId(ability, id, sizeof(id)) && TextEquals(id, grab.basic))) {
                continue;
            }
        }
        if (BasicGrabHeld(grab)) {
            LogOnce(&g_logged_basic_grab_block, kOwner, "grab_status: a basic attack is greyed out");
            return true;
        }
    }
    return false;
}

void BasicGrabRefresh(void* reference) {
    if (!reference) {
        return;
    }
    bool any = false;
    for (const BasicGrab& grab : g_basic_grabs) {
        any = any || grab.target != nullptr;
    }
    if (!any) {
        return;
    }
    BasicGrabForgetOtherBattles(reference);
    for (BasicGrab& grab : g_basic_grabs) {
        if (grab.target && !BasicGrabHeld(grab)) {
            BasicGrabRelease(&grab);
        }
    }
}

void RunBasicGrabRefresh(std::uintptr_t payload) {
    BasicGrabRefresh(reinterpret_cast<void*>(payload));
}

void BasicGrabSpellFor(void* character, char* out) {
    out[0] = 0;
    BasicGrab* grab = character ? FindBasicGrabCarry(character) : nullptr;
    if (grab && grab->spell[0] && grab->battle == ReadBattleKey(character) && BasicGrabCarrying(*grab)) {
        lstrcpynA(out, grab->spell, kIdBufSize);
    }
}

void BasicGrabOnTrigger(void* ability, void* caster) {
    if (ability && caster && FindBasicGrabCarry(caster)) {
        QueueGameCallback(caster, &RunBasicGrabRefresh, reinterpret_cast<std::uintptr_t>(caster));
    }
}

bool CastAbilityObjectAt(void* unit, void* ability, const BoardPosition& target) {
    BoardPosition here{};
    void* tactics = FindCharacterTacticsObject(unit);
    if (!g_game_base || !unit || !ability || !tactics || !ReadTacticsPosition(tactics, &here)) {
        return false;
    }
    BoardPosition facing{};
    const int dx = target.x - here.x;
    const int dy = target.y - here.y;
    if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) {
        facing.x = dx < 0 ? -1 : 1;
    } else {
        facing.y = dy < 0 ? -1 : 1;
    }
    alignas(16) unsigned char action[0x90] = {};
    *reinterpret_cast<int*>(action + 0x00) = 2;
    *reinterpret_cast<void**>(action + 0x08) = ability;
    *reinterpret_cast<std::uint64_t*>(action + 0x10) = PackBoardPosition(target);
    *reinterpret_cast<std::uint64_t*>(action + 0x18) = PackBoardPosition(facing);
    *reinterpret_cast<void**>(action + 0x20) = unit;
    if (IsReadableAddress(static_cast<char*>(unit) - 8, sizeof(void*))) {
        *reinterpret_cast<void**>(action + 0x28) = *reinterpret_cast<void**>(static_cast<char*>(unit) - 8);
    }
    action[0x30] = 1;
    auto do_action = reinterpret_cast<CharacterDoActionFn>(g_game_base + kCharacterDoActionRva);
    do_action(unit, action, true);
    return true;
}

void* BasicGrabShakeAbility(void* cat, const char* id) {
    if (IsReadableAddress(static_cast<char*>(cat) + 0xD8, sizeof(void*))) {
        void* basic = *reinterpret_cast<void**>(static_cast<char*>(cat) + 0xD8);
        char basic_id[kIdBufSize] = {};
        if (basic && DukeAbilityId(basic, basic_id, sizeof(basic_id)) && TextEquals(basic_id, id)) {
            return basic;
        }
    }
    if (!g_character_find_ability) {
        return nullptr;
    }
    GameString name;
    void* ability = nullptr;
    if (InitGameString(&name, id)) {
        ability = g_character_find_ability(cat, &name, true);
        FreeGameString(&name);
    }
    return ability;
}

void* BasicGrabAddAbility(void* cat, const char* id) {
    if (!g_extra_slot_calls.add_ability || !AbilityDefinitionGon(id)) {
        return nullptr;
    }
    GameString name;
    if (!InitGameOwnedString(&name, id)) {
        return nullptr;
    }
    void* made = g_extra_slot_calls.add_ability(cat, &name, kAbilitySlotNone);
    if (!made || !IsReadableAddress(made, 0x30) ||
        !IsReadableAddress(*reinterpret_cast<const char* const*>(made) + kAbilityInitSlot, sizeof(void*))) {
        return nullptr;
    }
    auto init = *reinterpret_cast<const AbilityInitFn*>(
        *reinterpret_cast<const char* const*>(made) + kAbilityInitSlot);
    init(made);
    TellPassivesOfSwap(cat, nullptr, made);
    return made;
}

void RunBasicGrabKnockOff(std::uintptr_t payload) {
    void* cat = g_basic_grab_knock_off[payload % kMaxBasicGrabs];
    g_basic_grab_knock_off[payload % kMaxBasicGrabs] = nullptr;
    BasicGrab* grab = cat ? FindBasicGrabCarry(cat) : nullptr;
    if (!grab || !grab->knock_off[0] || grab->battle != ReadBattleKey(cat) || !BasicGrabCarrying(*grab)) {
        return;
    }
    BoardPosition here{};
    void* tactics = FindCharacterTacticsObject(cat);
    if (!tactics || !ReadTacticsPosition(tactics, &here)) {
        return;
    }
    BoardPosition tiles[64];
    int count = 0;
    int w = 0;
    int h = 0;
    if (grab->knock_random && ReadTacticsGridSize(cat, &w, &h) && w > 0 && h > 0) {
        for (int tries = 0; tries < 256 && count < 64; ++tries) {
            const BoardPosition p{static_cast<int>(NextUnitReactionRandom() % static_cast<std::uint64_t>(w)),
                                  static_cast<int>(NextUnitReactionRandom() % static_cast<std::uint64_t>(h))};
            if ((p.x != here.x || p.y != here.y) && DukeTileFree(cat, p)) {
                tiles[count++] = p;
            }
        }
    }
    static const int kSteps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    const int first = static_cast<int>(GetTickCount64() % 4);
    for (int i = 0; i < 4; ++i) {
        tiles[count++] = {here.x + kSteps[(first + i) % 4][0], here.y + kSteps[(first + i) % 4][1]};
    }
    for (int i = 0; i < count; ++i) {
        const BoardPosition tile = tiles[i];
        if (!DukeTileFree(cat, tile)) {
            continue;
        }
        void* ability = BasicGrabShakeAbility(cat, grab->knock_off);
        if (!ability) {
            ability = BasicGrabAddAbility(cat, grab->knock_off);
        }
        if (!ability) {
            LogOnce(&g_logged_basic_grab_knock_off_fail, kOwner,
                    "grab_status: the carrying cat has no knock-off throw to cast; not knocked off");
            return;
        }
        CastAbilityObjectAt(cat, ability, tile);
        QueueGameCallback(cat, &RunBasicGrabRefresh, reinterpret_cast<std::uintptr_t>(cat));
        LogOnce(&g_logged_basic_grab_knock_off, kOwner, "grab_status: an ally's hit knocked the holder off");
        return;
    }
}

bool BasicGrabCarryHitWatch(void* victim, const void* damage_instance) {
    BasicGrab* grab = victim ? FindBasicGrabCarry(victim) : nullptr;
    if (!grab || !grab->knock_off[0] || !StandRealHit(victim, damage_instance)) {
        return false;
    }
    void* attacker = DamageInstanceAttacker(damage_instance);
    if (!attacker || attacker == grab->holder) {
        return false;
    }
    if (grab->knock_by == 2) {
        return attacker == victim;
    }
    if (grab->knock_by == 1) {
        return true;
    }
    return attacker != victim && g_vanilla_character_is_enemy && !g_vanilla_character_is_enemy(attacker, victim, 0);
}

void BasicGrabCarryAfterHit(void* victim, bool missed) {
    BasicGrab* grab = missed || !FollowUpCharacterAlive(victim) ? nullptr : FindBasicGrabCarry(victim);
    if (!grab || (grab->knock_chance < 100 &&
                  static_cast<int>(NextUnitReactionRandom() % 100) >= grab->knock_chance)) {
        return;
    }
    for (void* pending : g_basic_grab_knock_off) {
        if (pending == victim) {
            return;
        }
    }
    const int slot = g_basic_grab_knock_off_next;
    g_basic_grab_knock_off_next = (g_basic_grab_knock_off_next + 1) % kMaxBasicGrabs;
    g_basic_grab_knock_off[slot] = victim;
    if (!QueueGameCallback(victim, &RunBasicGrabKnockOff, static_cast<std::uintptr_t>(slot))) {
        g_basic_grab_knock_off[slot] = nullptr;
    }
}

void* g_basic_grab_turn_cast[kMaxBasicGrabs] = {};
volatile LONG g_logged_basic_grab_turn_cast = 0;

void RunBasicGrabTurnCast(std::uintptr_t payload) {
    void* holder = g_basic_grab_turn_cast[payload % kMaxBasicGrabs];
    g_basic_grab_turn_cast[payload % kMaxBasicGrabs] = nullptr;
    BasicGrab* grab = nullptr;
    for (BasicGrab& g : g_basic_grabs) {
        if (g.target && g.holder == holder && g.carry && g.turn_cast[0]) {
            grab = &g;
        }
    }
    if (!grab || !BasicGrabCarrying(*grab) || grab->battle != ReadBattleKey(grab->target)) {
        return;
    }
    BoardPosition here{};
    void* tactics = FindCharacterTacticsObject(grab->target);
    if (!tactics || !ReadTacticsPosition(tactics, &here)) {
        return;
    }
    void* ability = BasicGrabShakeAbility(holder, grab->turn_cast);
    if (!ability) {
        return;
    }
    static const int kSteps[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}, {1, -1}, {-1, 1}};
    const int first = static_cast<int>(NextUnitReactionRandom() % 8);
    for (int i = 0; i < 8; ++i) {
        const BoardPosition tile{here.x + kSteps[(first + i) % 8][0], here.y + kSteps[(first + i) % 8][1]};
        if (DukeTileFree(grab->target, tile)) {
            CastAbilityObjectAt(holder, ability, tile);
            LogOnce(&g_logged_basic_grab_turn_cast, kOwner, "grab_turn_cast: a rider cast next to the unit it rides");
            return;
        }
    }
}

void BasicGrabTurnEnd(void* unit) {
    if (!unit) {
        return;
    }
    for (int i = 0; i < kMaxBasicGrabs; ++i) {
        const BasicGrab& g = g_basic_grabs[i];
        if (g.target && g.holder == unit && g.carry && g.turn_cast[0]) {
            g_basic_grab_turn_cast[i] = unit;
            if (!QueueGameCallback(unit, &RunBasicGrabTurnCast, static_cast<std::uintptr_t>(i))) {
                g_basic_grab_turn_cast[i] = nullptr;
            }
            return;
        }
    }
}

void BasicGrabBattleEnd(void* unit) {
    if (!unit) {
        return;
    }
    for (BasicGrab& grab : g_basic_grabs) {
        if (grab.target == unit) {
            if (grab.carry) {
                BasicGrabRestoreLook(&grab);
            }
            MemoryZeroBytes(&grab, sizeof(grab));
        }
    }
}

void BasicGrabOnUnitDie(void* unit) {
    if (!unit) {
        return;
    }
    for (BasicGrab& grab : g_basic_grabs) {
        if (!grab.target) {
            continue;
        }
        if (grab.target == unit) {
            if (grab.carry && grab.battle == ReadBattleKey(unit)) {
                BasicGrabRestoreLook(&grab);
            }
            MemoryZeroBytes(&grab, sizeof(grab));
        } else if (grab.holder == unit && grab.battle == ReadBattleKey(grab.target)) {
            BasicGrabRelease(&grab);
        }
    }
}
