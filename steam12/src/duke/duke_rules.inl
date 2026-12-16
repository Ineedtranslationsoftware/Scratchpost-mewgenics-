constexpr int kMaxDukeRules = 8;

struct DukeStatusBonusRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    int per1;
    int per2;
    int consume;
    bool enemies_only;
};
DukeStatusBonusRule g_duke_status_bonus[kMaxDukeRules] = {};
int g_duke_status_bonus_count = 0;

bool HasOnUnitKillRules();
void FireOnUnitKillDirect(void* killer, void* victim, int victim_hp_before, bool by_basic, int victim_max_hp = 0);

struct DukeProximityRule {
    char passive[kIdBufSize];
    char status[kIdBufSize];
    int amount;
    int range;
    int chance1;
    int chance2;
};
DukeProximityRule g_duke_proximity[kMaxDukeRules] = {};
int g_duke_proximity_count = 0;

struct DukeEffectSwapRule {
    char passive[kIdBufSize];
    char from[kIdBufSize];
    char to[kIdBufSize];
};
DukeEffectSwapRule g_duke_effect_swap[kMaxDukeRules] = {};
int g_duke_effect_swap_count = 0;

struct DukeFamiliarDamageRule {
    char passive[kIdBufSize];
    char ability[kIdBufSize];
    int percent1;
    int percent2;
    int base;
};
DukeFamiliarDamageRule g_duke_familiar_damage[kMaxDukeRules] = {};
int g_duke_familiar_damage_count = 0;

volatile LONG g_logged_duke_familiar_damage = 0;
volatile LONG g_logged_duke_tiger_armed = 0;
volatile LONG g_logged_duke_tiger_counter = 0;
volatile LONG g_logged_duke_tiger_behind = 0;
volatile LONG g_logged_duke_status_bonus = 0;
volatile LONG g_logged_duke_ability_bonus = 0;
volatile LONG g_logged_duke_swarm_bonus = 0;

bool UnitHasRingTag(void* character, const char* tag);

int SwarmNeighbours(void* victim, void* attacker, const char* tag) {
    void* object = FindCharacterTacticsObject(victim);
    BoardPosition here{};
    if (!object || !ReadTacticsPosition(object, &here)) {
        return 0;
    }
    static const int kSides[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    void* seen[4] = {};
    int count = 0;
    for (const auto& d : kSides) {
        const BoardPosition at = {here.x + d[0], here.y + d[1]};
        void* other = FindCharacterAtPosition(victim, at);
        if (!other || other == attacker || other == victim || !UnitHasRingTag(other, tag)) {
            continue;
        }
        bool again = false;
        for (int i = 0; i < count; ++i) {
            again = again || seen[i] == other;
        }
        const char* base = static_cast<const char*>(other);
        if (again || !IsReadableAddress(base + kCharacterCurrentHealthOffset, sizeof(int)) ||
            *reinterpret_cast<const int*>(base + kCharacterCurrentHealthOffset) <= 0) {
            continue;
        }
        seen[count++] = other;
    }
    return count;
}

volatile LONG g_logged_duke_proximity = 0;
volatile LONG g_logged_duke_swap = 0;
volatile LONG g_logged_duke_prune = 0;
volatile LONG g_logged_duke_grapple = 0;
volatile LONG g_logged_duke_familiar_death = 0;

void BuildDukeRules() {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        const char* args = rule.args;
        if (TextEquals(rule.type, "status_damage_bonus") &&
            g_duke_status_bonus_count < kMaxDukeRules) {
            DukeStatusBonusRule& out = g_duke_status_bonus[g_duke_status_bonus_count];
            if (!GetRuleArg(args, "status", out.status, kIdBufSize) || !out.status[0]) {
                Log(kOwner, "rules: status_damage_bonus needs status=");
                continue;
            }
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.per1 = RuleArgInt(args, "per1", 1);
            out.per2 = RuleArgInt(args, "per2", out.per1);
            out.consume = RuleArgInt(args, "consume", 0);
            char flag[16] = {};
            out.enemies_only = !GetRuleArg(args, "enemies", flag, sizeof(flag)) ||
                               !TextEquals(flag, "false");
            ++g_duke_status_bonus_count;
        } else if (TextEquals(rule.type, "turn_end_proximity") &&
                   g_duke_proximity_count < kMaxDukeRules) {
            DukeProximityRule& out = g_duke_proximity[g_duke_proximity_count];
            if (!GetRuleArg(args, "status", out.status, kIdBufSize) || !out.status[0]) {
                Log(kOwner, "rules: turn_end_proximity needs status=");
                continue;
            }
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.amount = RuleArgInt(args, "amount", 1);
            out.range = RuleArgInt(args, "range", 2);
            out.chance1 = RuleArgInt(args, "chance1", 100);
            out.chance2 = RuleArgInt(args, "chance2", out.chance1);
            ++g_duke_proximity_count;
        } else if (TextEquals(rule.type, "familiar_damage") &&
                   g_duke_familiar_damage_count < kMaxDukeRules) {
            DukeFamiliarDamageRule& out =
                g_duke_familiar_damage[g_duke_familiar_damage_count];
            if (!GetRuleArg(args, "ability", out.ability, kIdBufSize) || !out.ability[0]) {
                Log(kOwner, "rules: familiar_damage needs ability=");
                continue;
            }
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.percent1 = RuleArgInt(args, "percent1", 100);
            out.percent2 = RuleArgInt(args, "percent2", out.percent1);
            out.base = 0;
            ++g_duke_familiar_damage_count;
        } else if (TextEquals(rule.type, "effect_swap") &&
                   g_duke_effect_swap_count < kMaxDukeRules) {
            DukeEffectSwapRule& out = g_duke_effect_swap[g_duke_effect_swap_count];
            if (!GetRuleArg(args, "from", out.from, kIdBufSize) ||
                !GetRuleArg(args, "to", out.to, kIdBufSize) || !out.from[0] ||
                !out.to[0]) {
                Log(kOwner, "rules: effect_swap needs from= and to=");
                continue;
            }
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            ++g_duke_effect_swap_count;
        }
    }
}

void* DukeDamageSource(const void* damage_instance) {
    if (!damage_instance || !IsReadableAddress(damage_instance, sizeof(void*))) {
        return nullptr;
    }
    void* object = *reinterpret_cast<void* const*>(damage_instance);
    if (!object) {
        return nullptr;
    }
    void* converted = nullptr;
    if (ReadTacticsObjectCharacter(object, &converted) && converted &&
        FindCharacterTacticsObject(converted) == object) {
        return converted;
    }
    return FindCharacterTacticsObject(object) ? object : nullptr;
}

int DukePassiveLevel(void* character, const char* passive) {
    int level = 0;
    if (!character || !passive || !passive[0] ||
        !CharacterHasPassive(character, passive, &level)) {
        return 0;
    }
    return level >= 2 ? 2 : 1;
}

bool DukeIsEnemy(void* a, void* b) {
    return g_vanilla_character_is_enemy && a && b &&
           g_vanilla_character_is_enemy(a, b, 0);
}

bool DukeAlive(void* character) {
    return character &&
           IsReadableAddress(static_cast<const char*>(character) +
                                 kCharacterCurrentHealthOffset,
                             sizeof(int)) &&
           *reinterpret_cast<const int*>(static_cast<const char*>(character) +
                                         kCharacterCurrentHealthOffset) > 0;
}

bool DukeIsFamiliar(void* character) {
    if (!character || CharacterHasCatData(character) ||
        !IsReadableAddress(static_cast<const char*>(character) + kCharacterFactionOffset,
                           sizeof(int))) {
        return false;
    }
    const int faction = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterFactionOffset);
    return faction == 0 || faction == 1;
}

const void* DukeAbilityGon(const void* ability) {
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<const void* const*>(static_cast<const char*>(ability) +
                                                 0x28);
}

void* g_duke_applying_ability = nullptr;
void* g_duke_trigger_ability = nullptr;

struct DukePendingHit {
    void* victim;
    void* source;
    char consume_status[kIdBufSize];
    int consume;
    char tiger_counter[kIdBufSize];
    bool tiger_behind;
};
DukePendingHit g_duke_pending = {};

int DukeCurrentHealth(void* character) {
    if (!character || !IsReadableAddress(static_cast<const char*>(character) +
                                             kCharacterCurrentHealthOffset,
                                         sizeof(int))) {
        return 0;
    }
    return *reinterpret_cast<const int*>(static_cast<const char*>(character) +
                                         kCharacterCurrentHealthOffset);
}

bool DukeAbilityId(const void* ability, char* out, SIZE_T size) {
    out[0] = 0;
    if (!ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x28, sizeof(void*))) {
        return false;
    }
    const char* gon =
        *reinterpret_cast<const char* const*>(static_cast<const char*>(ability) + 0x28);
    return gon && IsReadableAddress(gon + 0x88, sizeof(GameString)) &&
           StdStringReadValue(gon + 0x88, out, size) && out[0];
}

bool DukeAbilityIsBasicAttack(void* character, const void* ability) {
    if (!character || !ability ||
        !IsReadableAddress(static_cast<char*>(character) + 0xD8, sizeof(void*))) {
        return false;
    }
    const void* basic = *reinterpret_cast<void* const*>(static_cast<char*>(character) + 0xD8);
    if (!basic) {
        return false;
    }
    if (basic == ability) {
        return true;
    }
    char basic_id[kIdBufSize];
    char ability_id[kIdBufSize];
    return DukeAbilityId(basic, basic_id, sizeof(basic_id)) &&
           DukeAbilityId(ability, ability_id, sizeof(ability_id)) &&
           TextEquals(basic_id, ability_id);
}

bool DukeIsSummon(void* unit) {
    return unit && (IsSacrificableUnit(unit) || DukeIsFamiliar(unit));
}

struct DukePendingSacrificeKill {
    void* caster;
    void* target;
    const void* ability;
    int health;
    bool by_basic;
};
DukePendingSacrificeKill g_duke_sacrifice_kill = {};

void DukeOnSacrifice(void* caster, void* target, const void* ability) {
    if (HasOnUnitKillRules() && target && DukeAlive(target)) {
        g_duke_sacrifice_kill.caster = caster;
        g_duke_sacrifice_kill.target = target;
        g_duke_sacrifice_kill.ability = ability;
        g_duke_sacrifice_kill.health = DukeCurrentHealth(target);
        g_duke_sacrifice_kill.by_basic = true;
    }
}

int DukeAbilityBaseDamage(const char* ability_id) {
    const void* gon = AbilityDefinitionGon(ability_id);
    void* instance = gon ? GetGonFieldValue(gon, "damage_instance") : nullptr;
    int damage = 0;
    if (GonNodeType(instance) == 0 ||
        !ReadGonSignedInt(instance, "damage", 0, 999, &damage)) {
        return 0;
    }
    return damage;
}

struct DukeTigerArm {
    void* unit;
    void* battle;
    char counter[kIdBufSize];
    bool behind;
};
constexpr int kMaxDukeTigers = 8;
DukeTigerArm g_duke_tigers[kMaxDukeTigers] = {};

DukeTigerArm* FindDukeTiger(void* unit) {
    for (DukeTigerArm& arm : g_duke_tigers) {
        if (arm.unit == unit && arm.unit) {
            if (arm.battle != ReadBattleKey(unit)) {
                arm.unit = nullptr;
                return nullptr;
            }
            return &arm;
        }
    }
    return nullptr;
}

int DukeDamageAdjust(void* victim, const void* damage_instance, int amount) {
    g_duke_pending = {};
    if (!victim || amount <= 0 || !damage_instance ||
        !IsReadableAddress(damage_instance, kDamageInstanceBytes) ||
        !IsReadableAddress(static_cast<const char*>(victim) + 0x4C2, 1) ||
        *(static_cast<const unsigned char*>(victim) + 0x4C2) != 0) {
        return amount;
    }
    const auto* bytes = static_cast<const unsigned char*>(damage_instance);
    const int type = *reinterpret_cast<const int*>(bytes + kDamageInstanceTypeOffset);
    if (type != 1 && type != 2 && type != 4 && type != 11 && type != 12) {
        return amount;
    }
    void* source = DukeDamageSource(damage_instance);
    if (!source || source == victim) {
        return amount;
    }
    int adjusted = amount;

    if (g_duke_familiar_damage_count > 0 && DukeIsFamiliar(source)) {
        for (int i = 0; i < g_duke_familiar_damage_count; ++i) {
            DukeFamiliarDamageRule& rule = g_duke_familiar_damage[i];
            void* holder = FindPassiveHolderOnBoard(source, rule.passive, 1);
            if (!holder || holder == source || DukeIsEnemy(holder, source)) {
                continue;
            }
            if (rule.base == 0) {
                rule.base = DukeAbilityBaseDamage(rule.ability);
                if (rule.base <= 0) {
                    rule.base = -1;
                    Log(kOwner, "familiar_damage: could not read the ability's damage");
                }
            }
            if (rule.base <= 0) {
                continue;
            }
            const int level = DukePassiveLevel(holder, rule.passive);
            const int percent = level >= 2 ? rule.percent2 : rule.percent1;
            int value = (rule.base * percent + 99) / 100;
            adjusted = value < 1 ? 1 : value;
            LogOnce(&g_logged_duke_familiar_damage, kOwner,
                    "familiar_damage: a familiar hit with the owner's damage");
            break;
        }
    }

    if (DukeTigerArm* tiger = FindDukeTiger(victim)) {
        if (DukeIsEnemy(source, victim)) {
            CopyRuleText(g_duke_pending.tiger_counter, kIdBufSize, tiger->counter);
            g_duke_pending.tiger_behind = tiger->behind;
            tiger->unit = nullptr;
        }
    }

    void* ability = g_duke_applying_ability ? g_duke_applying_ability
                                            : g_duke_trigger_ability;
    if (ability && AbilityCaster(ability) == source) {
        const void* gon = DukeAbilityGon(ability);
        char status[kIdBufSize] = {};
        int per = 1;
        if (gon && ReadGonFieldString(gon, "bonus_damage_status", status, sizeof(status)) &&
            status[0]) {
            ReadGonSignedInt(gon, "bonus_damage_status_per", 1, 50, &per);
            const int stacks = ReadStatusStacks(victim, status);
            if (stacks > 0) {
                adjusted = AddDamageStacks(adjusted, stacks * per);
                LogOnce(&g_logged_duke_ability_bonus, kOwner,
                        "bonus_damage_status: added the victim's stacks to the hit");
            }
        }
        char swarm[kIdBufSize] = {};
        if (gon && ReadGonFieldString(gon, "swarm_bonus", swarm, sizeof(swarm)) && swarm[0]) {
            int swarm_per = 1;
            ReadGonSignedInt(gon, "swarm_bonus_per", 1, 50, &swarm_per);
            const int others = SwarmNeighbours(victim, source, swarm);
            if (others > 0) {
                adjusted = AddDamageStacks(adjusted, others * swarm_per);
                LogOnce(&g_logged_duke_swarm_bonus, kOwner,
                        "swarm_bonus: the swarm next to the victim added to the hit");
            }
        }
    }

    for (int i = 0; i < g_duke_status_bonus_count; ++i) {
        const DukeStatusBonusRule& rule = g_duke_status_bonus[i];
        const int level = DukePassiveLevel(source, rule.passive);
        if (level == 0 || (rule.enemies_only && !DukeIsEnemy(source, victim))) {
            continue;
        }
        const int stacks = ReadStatusStacks(victim, rule.status);
        if (stacks <= 0) {
            continue;
        }
        const int per = level >= 2 ? rule.per2 : rule.per1;
        adjusted = AddDamageStacks(adjusted, stacks * per);
        if (rule.consume > 0) {
            CopyRuleText(g_duke_pending.consume_status, kIdBufSize, rule.status);
            g_duke_pending.consume = rule.consume;
        }
        LogOnce(&g_logged_duke_status_bonus, kOwner,
                "status_damage_bonus: added the victim's stacks to the hit");
    }

    if (g_duke_pending.consume || g_duke_pending.tiger_counter[0]) {
        g_duke_pending.victim = victim;
        g_duke_pending.source = source;
    }
    return adjusted;
}

constexpr int kMaxDukePendingForces = 8;

struct DukePendingTiger {
    void* unit;
    void* attacker;
    void* battle;
    void* node;
    bool behind;
};
DukePendingTiger g_duke_pending_tigers[kMaxDukePendingForces] = {};
int g_duke_pending_tiger_next = 0;

bool DukeTileFree(void* reference, const BoardPosition& tile) {
    int width = 0;
    int height = 0;
    return ReadTacticsGridSize(reference, &width, &height) && tile.x >= 0 &&
           tile.y >= 0 && tile.x < width && tile.y < height &&
           FindBlockerAtPosition(reference, tile) == nullptr;
}

void RunDukeTiger(std::uintptr_t payload) {
    DukePendingTiger& entry = g_duke_pending_tigers[payload % kMaxDukePendingForces];
    void* unit = entry.unit;
    void* attacker = entry.attacker;
    void* node = entry.node;
    const bool behind = entry.behind;
    void* battle = entry.battle;
    entry.unit = nullptr;
    if (!unit || !node || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
        return;
    }
    void* unit_object = FindCharacterTacticsObject(unit);
    void* attacker_object =
        attacker && FollowUpCharacterAlive(attacker) ? FindCharacterTacticsObject(attacker)
                                                     : nullptr;
    BoardPosition here;
    BoardPosition there;
    if (!unit_object || !attacker_object || !ReadTacticsPosition(unit_object, &here) ||
        !ReadTacticsPosition(attacker_object, &there)) {
        return;
    }
    int dx = there.x - here.x;
    int dy = there.y - here.y;
    const int ax = dx < 0 ? -dx : dx;
    const int ay = dy < 0 ? -dy : dy;
    if (ax >= ay) {
        dx = dx < 0 ? -1 : (dx > 0 ? 1 : 0);
        dy = 0;
    } else {
        dy = dy < 0 ? -1 : 1;
        dx = 0;
    }
    if (dx == 0 && dy == 0) {
        return;
    }
    if (behind && g_original_tactics_move) {
        BoardPosition tile = {there.x + dx, there.y + dy};
        int face_x = 0;
        int face_y = 0;
        if (!DukeTileFree(unit, tile) &&
            ReadTacticsObjectFacingVector(attacker_object, &face_x, &face_y)) {
            const int fx = face_x < 0 ? -face_x : face_x;
            const int fy = face_y < 0 ? -face_y : face_y;
            if (fx >= fy) {
                face_x = face_x < 0 ? -1 : (face_x > 0 ? 1 : 0);
                face_y = 0;
            } else {
                face_y = face_y < 0 ? -1 : 1;
                face_x = 0;
            }
            tile = {there.x - face_x, there.y - face_y};
        }
        if ((tile.x != here.x || tile.y != here.y) && DukeTileFree(unit, tile)) {
            MoveWithMirrorSlide(unit_object, tile, nullptr, true);
            dx = there.x - tile.x;
            dy = there.y - tile.y;
            LogOnce(&g_logged_duke_tiger_behind, kOwner,
                    "tiger_drop: leapt behind the attacker");
        }
    }
    WriteStandFacing(unit, dx, dy);
    if (DispatchEffectNode(unit, "ForceUseAbility", node)) {
        LogOnce(&g_logged_duke_tiger_counter, kOwner, "tiger_drop: cast the counter");
    }
}

void QueueDukeTiger(void* unit, void* attacker, const char* ability_id, bool behind) {
    const void* gon = AbilityDefinitionGon(ability_id);
    void* node = gon ? GetGonFieldValue(gon, "self_force") : nullptr;
    if (GonNodeType(node) == 0) {
        Log(kOwner, "tiger_drop: the counter ability has no self_force field");
        return;
    }
    const int slot = g_duke_pending_tiger_next;
    g_duke_pending_tiger_next = (slot + 1) % kMaxDukePendingForces;
    DukePendingTiger& entry = g_duke_pending_tigers[slot];
    entry.unit = unit;
    entry.attacker = attacker;
    entry.battle = ReadBattleKey(unit);
    entry.node = node;
    entry.behind = behind;
    if (!QueueGameCallback(attacker ? attacker : unit, &RunDukeTiger,
                           static_cast<std::uintptr_t>(slot))) {
        RunDukeTiger(static_cast<std::uintptr_t>(slot));
    }
}

void DukeAfterDamage(void* victim) {
    if (!victim || g_duke_pending.victim != victim) {
        return;
    }
    const DukePendingHit hit = g_duke_pending;
    g_duke_pending = {};
    const bool alive = DukeAlive(victim);
    if (alive && hit.consume > 0 && hit.consume_status[0]) {
        const int have = ReadStatusStacks(victim, hit.consume_status);
        const int remove = hit.consume < have ? hit.consume : have;
        if (remove > 0 &&
            DispatchVanillaEffect(victim, hit.consume_status, -remove, hit.source)) {
            TrackStatusEffect(victim, hit.consume_status, -remove);
        }
    }
    if (alive && hit.tiger_counter[0]) {
        QueueDukeTiger(victim, hit.source, hit.tiger_counter, hit.tiger_behind);
    }
}

bool DukeSwapEffect(const char* effect_id, void* target) {
    if (!effect_id || !target) {
        return false;
    }
    for (int i = 0; i < g_duke_effect_swap_count; ++i) {
        const DukeEffectSwapRule& rule = g_duke_effect_swap[i];
        if (!TextEquals(effect_id, rule.from) ||
            DukePassiveLevel(target, rule.passive) == 0) {
            continue;
        }
        DispatchNativeAuraEffect(target, rule.to, 1, target);
        LogOnce(&g_logged_duke_swap, kOwner, "effect_swap: swapped an effect");
        return true;
    }
    return false;
}

void DukeOnTurnEnd(void* character) {
    if (g_duke_proximity_count == 0 || !DukeAlive(character)) {
        return;
    }
    void* object = FindCharacterTacticsObject(character);
    BoardPosition here;
    if (!object || !ReadTacticsPosition(object, &here)) {
        return;
    }
    for (int i = 0; i < g_duke_proximity_count; ++i) {
        const DukeProximityRule& rule = g_duke_proximity[i];
        void* holder = FindPassiveHolderOnBoard(character, rule.passive, 1);
        if (!holder || holder == character || !DukeIsEnemy(holder, character)) {
            continue;
        }
        void* holder_object = FindCharacterTacticsObject(holder);
        BoardPosition there;
        if (!holder_object || !ReadTacticsPosition(holder_object, &there)) {
            continue;
        }
        const int dx = here.x > there.x ? here.x - there.x : there.x - here.x;
        const int dy = here.y > there.y ? here.y - there.y : there.y - here.y;
        if (dx > rule.range || dy > rule.range ||
            (rule.range >= 2 && dx == rule.range && dy == rule.range)) {
            continue;
        }
        const int level = DukePassiveLevel(holder, rule.passive);
        const int chance = level >= 2 ? rule.chance2 : rule.chance1;
        if (chance < 100 && NextSuperstateRoll(100) >= chance) {
            continue;
        }
        DispatchVanillaEffect(character, rule.status, rule.amount, holder);
        LogOnce(&g_logged_duke_proximity, kOwner,
                "turn_end_proximity: gave a status to a nearby enemy");
    }
}

void* g_duke_death_battle = nullptr;
int g_duke_familiar_deaths = 0;

int DukeFamiliarDeaths(void* reference) {
    void* battle = ReadBattleKey(reference);
    return battle && battle == g_duke_death_battle ? g_duke_familiar_deaths : 0;
}

void DukeOnUnitDie(void* character) {
    if (!DukeIsFamiliar(character)) {
        return;
    }
    void* battle = ReadBattleKey(character);
    if (!battle) {
        return;
    }
    if (battle != g_duke_death_battle) {
        g_duke_death_battle = battle;
        g_duke_familiar_deaths = 0;
    }
    ++g_duke_familiar_deaths;
    LogOnce(&g_logged_duke_familiar_death, kOwner, "prune: counted a familiar death");
}

int DukeLivingFamiliars(void* caster) {
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(caster, &width, &height) || width <= 0 || width > 64 ||
        height <= 0 || height > 64) {
        return 0;
    }
    void* seen[128] = {};
    int seen_count = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const BoardPosition position = {x, y};
            void* unit = FindCharacterAtPosition(caster, position);
            if (!unit || unit == caster || !DukeIsFamiliar(unit) || !DukeAlive(unit)) {
                continue;
            }
            bool already = false;
            for (int i = 0; i < seen_count; ++i) {
                if (seen[i] == unit) {
                    already = true;
                    break;
                }
            }
            if (!already && seen_count < 128) {
                seen[seen_count++] = unit;
            }
        }
    }
    return seen_count;
}

struct DukePendingPrune {
    void* caster;
    int total;
    int per;
};
DukePendingPrune g_duke_prune = {};

void DukeBeforeTrigger(void* ability, void* turn_action) {
    (void)turn_action;
    const void* gon = DukeAbilityGon(ability);
    void* caster = AbilityCaster(ability);
    if (!gon || !caster || !GonHasField(gon, "prune_stats_per")) {
        return;
    }
    g_duke_prune = {};
    int per = 6;
    ReadGonSignedInt(gon, "prune_stats_per", 1, 99, &per);
    g_duke_prune.caster = caster;
    g_duke_prune.per = per;
    g_duke_prune.total = DukeFamiliarDeaths(caster) + DukeLivingFamiliars(caster);
}

void DukeAfterTrigger(void* ability, void* turn_action) {
    void* caster = AbilityCaster(ability);
    if (g_duke_sacrifice_kill.caster && g_duke_sacrifice_kill.caster == caster &&
        g_duke_sacrifice_kill.ability == ability) {
        const DukePendingSacrificeKill kill = g_duke_sacrifice_kill;
        g_duke_sacrifice_kill = {};
        FireOnUnitKillDirect(kill.caster, kill.target, kill.health, kill.by_basic);
    }
    const void* gon = DukeAbilityGon(ability);
    if (g_duke_prune.caster && g_duke_prune.caster == caster && gon &&
        GonHasField(gon, "prune_stats_per")) {
        const int stacks = g_duke_prune.per > 0 ? g_duke_prune.total / g_duke_prune.per : 0;
        if (stacks > 0) {
            DispatchVanillaEffect(caster, "AllStatsUp", stacks, caster);
        }
        if (g_log && InterlockedIncrement(&g_logged_duke_prune) <= 8) {
            char text[160];
            wsprintfA(text, "prune: %d familiar deaths counted -> All Stats Up %d",
                      g_duke_prune.total, stacks);
            Log(kOwner, text);
        }
        g_duke_prune = {};
    }
    char tiger_counter[kIdBufSize] = {};
    if (gon && caster &&
        ReadGonFieldString(gon, "tiger_drop_counter", tiger_counter, sizeof(tiger_counter)) &&
        tiger_counter[0]) {
        DukeTigerArm* arm = FindDukeTiger(caster);
        if (!arm) {
            for (DukeTigerArm& slot : g_duke_tigers) {
                if (!slot.unit) {
                    arm = &slot;
                    break;
                }
            }
        }
        if (arm) {
            arm->unit = caster;
            arm->battle = ReadBattleKey(caster);
            CopyRuleText(arm->counter, kIdBufSize, tiger_counter);
            arm->behind = ReadGonBool(gon, "tiger_drop_behind", false);
            LogOnce(&g_logged_duke_tiger_armed, kOwner, "tiger_drop: armed");
        }
    }
    if (!gon || !caster || !ReadGonBool(gon, "grapple_to_tile", false)) {
        return;
    }
    std::uint64_t raw = 0;
    BoardPosition target;
    void* caster_object = FindCharacterTacticsObject(caster);
    BoardPosition from;
    if (!g_original_tactics_move || !caster_object ||
        !ReadTurnActionTarget(turn_action, &raw) || !ReadBoardPosition(raw, &target) ||
        !ReadTacticsPosition(caster_object, &from) ||
        (from.x == target.x && from.y == target.y) ||
        FindBlockerAtPosition(caster, target) != nullptr) {
        return;
    }
    int width = 0;
    int height = 0;
    if (!ReadTacticsGridSize(caster, &width, &height) || target.x < 0 ||
        target.y < 0 || target.x >= width || target.y >= height) {
        return;
    }
    MoveWithMirrorSlide(caster_object, target);
    LogOnce(&g_logged_duke_grapple, kOwner,
            "grapple_to_tile: slid the caster onto the empty target tile");
}
