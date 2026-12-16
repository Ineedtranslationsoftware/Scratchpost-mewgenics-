constexpr int kAbilityElementsOffset = 0x358;
constexpr int kAbilitySplashElementsOffset = 0x4A8;
constexpr int kCharacterMoveAbilityOffset = 0xD0;
constexpr int kMaxUnitReactionRules = 48;
constexpr int kMaxUnitReactionSlots = 48;

struct UnitReactionRule {
    char tag[kIdBufSize];
    char ability[kIdBufSize];
    int element;
    bool enemy_spell;
    bool ranged;
    bool corpse_pop;
    char corpse_tag[kIdBufSize];
    bool death;
    char death_tag[kIdBufSize];
    bool prime;
    int moves;
    int range;
    bool at_caster;
    bool at_self;
    bool per_fight;
    bool enemy_turn_end;
    int near_steps;
    bool behind;
    bool behind_line;
    char while_status[kIdBufSize];
    char remove[kIdBufSize];
    bool still_while_primed;
    bool wake;
    bool at_ahead;
    bool by_passive;
    char give[160];
};

int EvalPassiveFormula(const char* expr, void* unit, int fallback, int tier = 1);

int DispatchGiveList(const char* list_text, void* target, void* source) {
    if (!list_text || !list_text[0] || !target) {
        return 0;
    }
    void* formula_unit = source ? source : target;
    int applied = 0;
    const char* p = list_text;
    while (*p) {
        while (*p == '+' || *p == ' ') ++p;
        if (!*p) break;
        const char* name_start = p;
        while (*p && *p != ':' && *p != '+' && *p != ' ') ++p;
        const SIZE_T name_len = static_cast<SIZE_T>(p - name_start);
        int amount = 1;
        if (*p == ':') {
            ++p;
            const char* val_start = p;
            int depth = 0;
            while (*p) {
                if (*p == '(') { ++depth; ++p; continue; }
                if (*p == ')') { if (depth > 0) --depth; ++p; continue; }
                if (depth == 0) {
                    if (*p == ' ') break;
                    if (*p == '+') {
                        const char* q = p + 1;
                        bool has_colon = false;
                        while (*q && *q != '+' && *q != ' ' && *q != '(') {
                            if (*q == ':') { has_colon = true; break; }
                            ++q;
                        }
                        if (has_colon) break;
                    }
                }
                ++p;
            }
            const SIZE_T val_len = static_cast<SIZE_T>(p - val_start);
            if (val_len > 0 && val_len < 64) {
                char expr[64];
                MemoryCopyBytes(expr, val_start, val_len);
                expr[val_len] = 0;
                amount = EvalPassiveFormula(expr, formula_unit, 1, 1);
            }
        }
        if (name_len > 0 && name_len < kIdBufSize && amount != 0) {
            char name[kIdBufSize];
            MemoryCopyBytes(name, name_start, name_len);
            name[name_len] = 0;
            if (DispatchStatusThroughChain(target, name, amount, formula_unit)) {
                ++applied;
            }
        }
    }
    return applied;
}

bool UnitMatchesReactionOwner(void* unit, const UnitReactionRule& rule) {
    if (!unit || !rule.tag[0]) return false;
    return rule.by_passive ? CharacterHasPassive(unit, rule.tag, nullptr) : UnitHasRingTag(unit, rule.tag);
}
UnitReactionRule g_unit_reaction_rules[kMaxUnitReactionRules] = {};
int g_unit_reaction_rule_count = 0;

struct UnitReactionSeen {
    void* unit;
    void* battle;
    int rule;
    unsigned turn;
};
UnitReactionSeen g_unit_reaction_seen[kMaxUnitReactionSlots] = {};
int g_unit_reaction_seen_next = 0;

struct UnitReactionPending {
    void* unit;
    void* caster;
    int rule;
};
UnitReactionPending g_unit_reaction_pending[kMaxUnitReactionSlots] = {};
int g_unit_reaction_pending_next = 0;

std::uint64_t g_unit_reaction_random = 0;
volatile LONG g_logged_unit_reaction_queued = 0;
volatile LONG g_unit_reaction_logs = 0;
volatile LONG g_logged_unit_reaction_missing = 0;

void SetupUnitReactions() {
    g_unit_reaction_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_unit_reaction_rule_count < kMaxUnitReactionRules; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        const bool is_unit_react = TextEquals(rule.type, "unit_reaction");
        const bool is_corpse = TextEquals(rule.type, "passive_on_corpse_pop");
        const bool is_spell = TextEquals(rule.type, "passive_on_enemy_spell");
        const bool is_elem = TextEquals(rule.type, "passive_on_element_used");
        const bool is_wake = TextEquals(rule.type, "passive_on_wake");
        const bool is_turn_end = TextEquals(rule.type, "passive_on_enemy_turn_end");
        if ((!is_unit_react && !is_corpse && !is_spell && !is_elem && !is_wake && !is_turn_end) || !rule.passive[0]) {
            continue;
        }
        UnitReactionRule out = {};
        out.element = -1;
        out.by_passive = !is_unit_react || rule.passive[0] == '@';
        char text[16] = {};
        bool when_ok = true;
        if (is_corpse) {
            out.corpse_pop = true;
            GetRuleArg(rule.args, "tag", out.corpse_tag, sizeof(out.corpse_tag));
        } else if (is_spell) {
            out.enemy_spell = true;
        } else if (is_wake) {
            out.wake = true;
        } else if (is_turn_end) {
            out.enemy_turn_end = true;
        } else if (is_elem) {
            char elem[32] = {};
            if (!GetRuleArg(rule.args, "element", elem, sizeof(elem)) || !elem[0]) {
                Log(kOwner, "rules: PassiveOnElementUsed needs element");
                continue;
            }
            out.element = ElementIdFromName(elem);
            if (out.element < 0) {
                out.element = ElementBitFromText(elem);
            }
            when_ok = out.element >= 0 && out.element <= 63;
        } else {
            char when[48] = {};
            if (!GetRuleArg(rule.args, "when", when, sizeof(when)) || !when[0]) {
                Log(kOwner, "rules: unit_reaction needs when=");
                continue;
            }
            char* part = when;
            while (part && when_ok) {
                char* bar = part;
                while (*bar && *bar != '|') {
                    ++bar;
                }
                char* next = *bar ? bar + 1 : nullptr;
                *bar = 0;
                if (TextEquals(part, "enemy_spell")) {
                    out.enemy_spell = true;
                } else if (TextEquals(part, "wake")) {
                    out.wake = true;
                } else if (TextEquals(part, "enemy_turn_end")) {
                    out.enemy_turn_end = true;
                } else if (TextEquals(part, "ranged")) {
                    out.ranged = true;
                } else if (TextEquals(part, "death")) {
                    out.death = true;
                } else if (lstrlenA(part) > 6 && part[0] == 'd' && part[1] == 'e' && part[5] == ':') {
                    out.death = true;
                    lstrcpynA(out.death_tag, part + 6, sizeof(out.death_tag));
                } else if (TextEquals(part, "corpse_pop")) {
                    out.corpse_pop = true;
                } else if (lstrlenA(part) > 11 && part[0] == 'c' && part[6] == '_' && part[10] == ':') {
                    out.corpse_pop = true;
                    lstrcpynA(out.corpse_tag, part + 11, sizeof(out.corpse_tag));
                } else if (lstrlenA(part) > 8 && part[0] == 'e' && part[1] == 'l' && part[7] == ':') {
                    out.element = ElementIdFromName(part + 8);
                    if (out.element < 0) {
                        out.element = ElementBitFromText(part + 8);
                    }
                    when_ok = out.element >= 0 && out.element <= 63;
                } else {
                    when_ok = false;
                }
                part = next;
            }
        }
        if (!when_ok || (out.element < 0 && !out.enemy_spell && !out.ranged && !out.corpse_pop &&
                         !out.enemy_turn_end && !out.death && !out.wake)) {
            Log(kOwner, "rules: unit_reaction when= takes element:<Name>, ranged, enemy_spell, enemy_turn_end, "
                        "death[:<tag>], wake or corpse_pop[:<tag>], joined by |");
            continue;
        }
        GetRuleArg(rule.args, "ability", out.ability, sizeof(out.ability));
        GetRuleArg(rule.args, "remove", out.remove, sizeof(out.remove));
        GetRuleArg(rule.args, "give", out.give, sizeof(out.give));
        GetRuleArg(rule.args, "while", out.while_status, sizeof(out.while_status));
        text[0] = 0;
        GetRuleArg(rule.args, "still_while_primed", text, sizeof(text));
        out.still_while_primed = TextEquals(text, "true");
        text[0] = 0;
        GetRuleArg(rule.args, "prime", text, sizeof(text));
        out.prime = TextEquals(text, "true");
        out.near_steps = RuleArgInt(rule.args, "near", 0);
        text[0] = 0;
        GetRuleArg(rule.args, "behind", text, sizeof(text));
        out.behind_line = TextEquals(text, "line");
        out.behind = out.behind_line || TextEquals(text, "true");
        text[0] = 0;
        out.moves = RuleArgInt(rule.args, "move", 0);
        if (out.moves > 8) {
            out.moves = 8;
        }
        if (!out.ability[0] && out.moves <= 0 && !out.remove[0] && !out.give[0]) {
            Log(kOwner, "rules: unit_reaction needs ability=, move=, remove= or give=");
            continue;
        }
        out.range = RuleArgInt(rule.args, "range", 0);
        GetRuleArg(rule.args, "target", text, sizeof(text));
        out.at_caster = TextEquals(text, "caster");
        out.at_self = TextEquals(text, "self");
        out.at_ahead = TextEquals(text, "ahead");
        text[0] = 0;
        GetRuleArg(rule.args, "limit", text, sizeof(text));
        out.per_fight = TextEquals(text, "fight");
        lstrcpynA(out.tag, rule.passive, sizeof(out.tag));
        g_unit_reaction_rules[g_unit_reaction_rule_count++] = out;
    }
}

bool AbilityHasElement(const void* ability, int element) {
    const char* base = static_cast<const char*>(ability);
    static const int kOffsets[] = {kAbilityElementsOffset, kAbilitySplashElementsOffset};
    for (int offset : kOffsets) {
        const char* bits = base + offset + (element / 32) * 4;
        if (IsReadableAddress(bits, sizeof(std::uint32_t)) &&
            (*reinterpret_cast<const std::uint32_t*>(bits) & (1u << (element % 32)))) {
            return true;
        }
    }
    return false;
}

bool AbilityIsRangedAttack(const void* ability) {
    const char* base = static_cast<const char*>(ability);
    if (!IsReadableAddress(base + kAbilityDamageKindOffset, sizeof(int)) ||
        !IsReadableAddress(base + kAbilityDamageRangedFlagOffset, 1)) {
        return false;
    }
    return *reinterpret_cast<const int*>(base + kAbilityDamageKindOffset) == 1 &&
           (*reinterpret_cast<const unsigned char*>(base + kAbilityDamageRangedFlagOffset) & 0x20) != 0;
}

bool AbilityIsTurnSpell(const void* ability, void* caster) {
    if (!caster || caster != g_current_turn_character) {
        return false;
    }
    const char* base = static_cast<const char*>(caster);
    if (!IsReadableAddress(base + kCharacterMoveAbilityOffset, 2 * sizeof(void*))) {
        return false;
    }
    return ability != *reinterpret_cast<void* const*>(base + kCharacterMoveAbilityOffset) &&
           !DukeAbilityIsBasicAttack(caster, ability);
}

bool ReactingUnitAlive(void* unit) {
    char* base = static_cast<char*>(unit);
    return unit && IsReadableAddress(base + kCharacterCurrentHealthOffset, sizeof(int)) &&
           *reinterpret_cast<const int*>(base + kCharacterCurrentHealthOffset) > 0 &&
           IsReadableAddress(base + 0x4C2, 1) && base[0x4C2] == 0;
}

bool UnitReactionAllowed(void* unit, int rule) {
    void* battle = ReadBattleKey(unit);
    const bool per_fight = g_unit_reaction_rules[rule].per_fight;
    for (UnitReactionSeen& seen : g_unit_reaction_seen) {
        if (seen.unit == unit && seen.rule == rule && seen.battle == battle) {
            if (per_fight || seen.turn == g_turn_number) {
                return false;
            }
            seen.turn = g_turn_number;
            return true;
        }
    }
    g_unit_reaction_seen[g_unit_reaction_seen_next] = {unit, battle, rule, g_turn_number};
    g_unit_reaction_seen_next = (g_unit_reaction_seen_next + 1) % kMaxUnitReactionSlots;
    return true;
}

std::uint64_t NextUnitReactionRandom() {
    if (!g_unit_reaction_random) {
        g_unit_reaction_random = (GetTickCount64() * 0x9E3779B97F4A7C15ULL) | 1;
    }
    g_unit_reaction_random ^= g_unit_reaction_random << 13;
    g_unit_reaction_random ^= g_unit_reaction_random >> 7;
    g_unit_reaction_random ^= g_unit_reaction_random << 17;
    return g_unit_reaction_random;
}

bool ClosestUnitTile(void* unit, BoardPosition* out, int* distance = nullptr) {
    BoardPosition here{};
    void* tactics = FindCharacterTacticsObject(unit);
    void* grid = ReadNativeAuraGrid(unit);
    if (!tactics || !ReadTacticsPosition(tactics, &here) || !grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset, sizeof(void*))) {
        return false;
    }
    const int width = *reinterpret_cast<const int*>(static_cast<const char*>(grid) + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(static_cast<const char*>(grid) + kGridHeightOffset);
    const char* cells = *reinterpret_cast<const char* const*>(static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells || width <= 0 || width > 64 || height <= 0 || height > 64) {
        return false;
    }
    int best = 1 << 30;
    int ties = 0;
    for (int c = 0; c < width * height; ++c) {
        const char* cell = cells + c * kGridCellStride;
        if (!IsReadableAddress(cell, kGridCellStride)) {
            continue;
        }
        const void* const* objects = *reinterpret_cast<const void* const* const*>(cell + kGridCellObjectsOffset);
        const std::uint32_t count = *reinterpret_cast<const std::uint32_t*>(cell + kGridCellObjectCountOffset);
        if (!objects || count > 16 || !IsReadableAddress(objects, count * sizeof(void*))) {
            continue;
        }
        const int x = c % width;
        const int y = c / width;
        const int d = (x > here.x ? x - here.x : here.x - x) + (y > here.y ? y - here.y : here.y - y);
        for (std::uint32_t i = 0; i < count; ++i) {
            void* other = nullptr;
            if (!objects[i] || !ReadTacticsObjectCharacter(objects[i], &other) || !other || other == unit ||
                !ReactingUnitAlive(other) ||
                !IsReadableAddress(static_cast<char*>(other) + kCharacterBounceExcludedOffset, 1) ||
                *(static_cast<unsigned char*>(other) + kCharacterBounceExcludedOffset) != 0 ||
                UnitDataHasTag(other, "pickup") > 0) {
                continue;
            }
            if (d < best) {
                best = d;
                ties = 0;
            }
            if (d == best) {
                ++ties;
                if (NextUnitReactionRandom() % static_cast<std::uint64_t>(ties) == 0) {
                    *out = BoardPosition{x, y};
                }
            }
        }
    }
    if (distance) {
        *distance = best;
    }
    return best < (1 << 30);
}

bool CastUnitAbilityAt(void* unit, const char* ability_id, const BoardPosition& target,
                       const BoardPosition* facing_override = nullptr, bool let_prime = false) {
    if (!g_character_find_ability || !g_game_base || !unit || !ability_id || !ability_id[0]) {
        return false;
    }
    GameString name;
    void* ability = nullptr;
    if (InitGameString(&name, ability_id)) {
        ability = g_character_find_ability(unit, &name, true);
        FreeGameString(&name);
    }
    BoardPosition here{};
    void* tactics = FindCharacterTacticsObject(unit);
    if (!ability || !tactics || !ReadTacticsPosition(tactics, &here)) {
        return false;
    }
    const int dx = target.x - here.x;
    const int dy = target.y - here.y;
    BoardPosition facing{};
    if (facing_override) {
        facing = *facing_override;
    } else if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) {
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
    action[0x30] = let_prime ? 0 : 1;
    auto do_action = reinterpret_cast<CharacterDoActionFn>(g_game_base + kCharacterDoActionRva);
    do_action(unit, action, true);
    return true;
}

bool UnitReactionInLineBehind(void* unit, void* setter, const BoardPosition& here, const BoardPosition& there,
                              int fx, int fy) {
    const int steps = fx ? (here.x - there.x) * fx : (here.y - there.y) * fy;
    if (steps <= 0 || (fx ? there.y != here.y : there.x != here.x)) {
        return false;
    }
    for (int k = 1; k < steps; ++k) {
        void* blocker = FindBlockerAtPosition(unit, BoardPosition{here.x - fx * k, here.y - fy * k});
        if (blocker && blocker != setter && UnitDataHasTag(blocker, "pickup") <= 0) {
            return false;
        }
    }
    return true;
}

bool UnitReactionChecks(void* unit, void* setter, const UnitReactionRule& rule) {
    void* primed = nullptr;
    if (rule.still_while_primed && ReadAt(unit, kCharacterPrimedAbilityOffset, &primed) && primed) {
        return false;
    }
    if (rule.while_status[0] && ReadStatusStacks(unit, rule.while_status) <= 0) {
        return false;
    }
    if (rule.near_steps <= 0 && !rule.behind) {
        return true;
    }
    void* tactics = FindCharacterTacticsObject(unit);
    void* setter_tactics = setter ? FindCharacterTacticsObject(setter) : nullptr;
    BoardPosition here{};
    BoardPosition there{};
    if (!tactics || !setter_tactics || !ReadTacticsPosition(tactics, &here) ||
        !ReadTacticsPosition(setter_tactics, &there)) {
        return false;
    }
    if (rule.near_steps > 0 && (there.x > here.x ? there.x - here.x : here.x - there.x) +
                                 (there.y > here.y ? there.y - here.y : here.y - there.y) > rule.near_steps) {
        return false;
    }
    if (rule.behind) {
        int fx = 0;
        int fy = 0;
        if (!ReadTacticsObjectFacingVector(tactics, &fx, &fy)) {
            return false;
        }
        if (rule.behind_line ? !UnitReactionInLineBehind(unit, setter, here, there, fx, fy)
                             : (there.x != here.x - fx || there.y != here.y - fy)) {
            return false;
        }
    }
    return true;
}

bool UnitReactionTarget(void* unit, void* caster, const UnitReactionRule& rule, BoardPosition* out) {
    int distance = 0;
    if (rule.at_ahead) {
        void* tactics = FindCharacterTacticsObject(unit);
        BoardPosition here{};
        int fx = 0, fy = 0, width = 0, height = 0;
        if (!tactics || !ReadTacticsPosition(tactics, &here) || !ReadTacticsObjectFacingVector(tactics, &fx, &fy) ||
            (fx == 0 && fy == 0) || !ReadTacticsGridSize(unit, &width, &height)) {
            return false;
        }
        for (int k = 2; k >= 1; --k) {
            const int x = here.x + fx * k, y = here.y + fy * k;
            if (x >= 0 && y >= 0 && x < width && y < height) {
                *out = BoardPosition{x, y};
                return true;
            }
        }
        return false;
    }
    if (rule.at_self) {
        void* tactics = FindCharacterTacticsObject(unit);
        return tactics && ReadTacticsPosition(tactics, out);
    }
    if (rule.at_caster) {
        void* caster_tactics = ReactingUnitAlive(caster) ? FindCharacterTacticsObject(caster) : nullptr;
        if (!caster_tactics || !ReadTacticsPosition(caster_tactics, out)) {
            return false;
        }
        if (rule.range <= 0) {
            return true;
        }
        BoardPosition here{};
        void* tactics = FindCharacterTacticsObject(unit);
        if (!tactics || !ReadTacticsPosition(tactics, &here)) {
            return false;
        }
        distance = (out->x > here.x ? out->x - here.x : here.x - out->x) +
                   (out->y > here.y ? out->y - here.y : here.y - out->y);
    } else if (!ClosestUnitTile(unit, out, &distance)) {
        return false;
    }
    return rule.range <= 0 || distance <= rule.range;
}

void UnitReactionCast(void* unit, void* caster, const UnitReactionRule& rule) {
    BoardPosition target{};
    const bool aimed = UnitReactionTarget(unit, caster, rule, &target);
    BoardPosition facing{};
    bool faced = false;
    if (rule.at_ahead) {
        void* tactics = FindCharacterTacticsObject(unit);
        faced = tactics && ReadTacticsObjectFacingVector(tactics, &facing.x, &facing.y);
    }
    if (!aimed || !CastUnitAbilityAt(unit, rule.ability, target, faced ? &facing : nullptr, rule.prime)) {
        LogOnce(&g_logged_unit_reaction_missing, kOwner,
                "unit_reaction: no ability or nothing to aim at; the unit didn't react");
        return;
    }
    if (g_log && InterlockedIncrement(&g_unit_reaction_logs) <= 30) {
        char text[128];
        wsprintfA(text, "unit_reaction: %s cast at %d,%d", rule.ability, target.x, target.y);
        Log(kOwner, text);
    }
}

void RunUnitReaction(std::uintptr_t payload) {
    const UnitReactionPending pending = g_unit_reaction_pending[payload % kMaxUnitReactionSlots];
    if (!ReactingUnitAlive(pending.unit) || pending.rule < 0 || pending.rule >= g_unit_reaction_rule_count) {
        return;
    }
    const UnitReactionRule& rule = g_unit_reaction_rules[pending.rule];
    if (rule.moves > 0 && ReactingUnitAlive(pending.caster)) {
        for (int i = 0; i < rule.moves; ++i) {
            DispatchVanillaEffect(pending.unit, "ForceMoveTowards", 1, pending.caster);
        }
        if (g_log && InterlockedIncrement(&g_unit_reaction_logs) <= 30) {
            char text[96];
            wsprintfA(text, "unit_reaction: moving toward the caster (%d moves)", rule.moves);
            Log(kOwner, text);
        }
    }
    if (rule.remove[0]) {
        const int stacks = ReadStatusStacks(pending.unit, rule.remove);
        if (stacks > 0) {
            DispatchStatusThroughChain(pending.unit, rule.remove, -stacks, pending.unit);
            if (g_log && InterlockedIncrement(&g_unit_reaction_logs) <= 30) {
                char text[96];
                wsprintfA(text, "unit_reaction: lost %d %s", stacks, rule.remove);
                Log(kOwner, text);
            }
        }
    }
    if (rule.give[0]) {
        void* give_target = (rule.at_caster && ReactingUnitAlive(pending.caster)) ? pending.caster : pending.unit;
        DispatchGiveList(rule.give, give_target, pending.unit);
    }
    if (rule.ability[0]) {
        UnitReactionCast(pending.unit, pending.caster, rule);
    }
}

void UnitReactionOnTrigger(void* ability, void* caster) {
    if (g_unit_reaction_rule_count <= 0 || !ability || !caster) {
        return;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    int n = -1;
    int spell = -1;
    for (int r = 0; r < g_unit_reaction_rule_count; ++r) {
        const UnitReactionRule& rule = g_unit_reaction_rules[r];
        bool by_enemy_spell = false;
        bool set_off = (rule.element >= 0 && AbilityHasElement(ability, rule.element)) ||
                       (rule.ranged && AbilityIsRangedAttack(ability));
        if (!set_off && rule.enemy_spell) {
            if (spell < 0) {
                spell = AbilityIsTurnSpell(ability, caster) ? 1 : 0;
            }
            by_enemy_spell = spell && g_original_character_is_enemy;
            set_off = by_enemy_spell;
        }
        if (!set_off) {
            continue;
        }
        if (n < 0) {
            n = CollectBoardUnits(caster, units, kMaxUnits);
        }
        for (int i = 0; i < n; ++i) {
            void* unit = units[i];
            if (unit == caster || !ReactingUnitAlive(unit) || !UnitMatchesReactionOwner(unit, rule)) {
                continue;
            }
            if (by_enemy_spell && !g_original_character_is_enemy(unit, caster, 0)) {
                continue;
            }
            if (!UnitReactionChecks(unit, caster, rule)) {
                continue;
            }
            BoardPosition in_range{};
            if (rule.ability[0] && rule.range > 0 && !UnitReactionTarget(unit, caster, rule, &in_range)) {
                continue;
            }
            if (!UnitReactionAllowed(unit, r)) {
                continue;
            }
            const int slot = g_unit_reaction_pending_next;
            g_unit_reaction_pending_next = (g_unit_reaction_pending_next + 1) % kMaxUnitReactionSlots;
            g_unit_reaction_pending[slot] = {unit, caster, r};
            if (QueueGameCallback(unit, &RunUnitReaction, static_cast<std::uintptr_t>(slot))) {
                LogOnce(&g_logged_unit_reaction_queued, kOwner, "unit_reaction: a unit was set off");
            }
        }
    }
}

bool CandleFactionsOppose(int a, int b);

void UnitReactionOnDeath(void* dead) {
    if (g_unit_reaction_rule_count <= 0 || !dead) {
        return;
    }
    void* source = nullptr;
    void* killer = nullptr;
    if (!ReadAt(dead, 0x4D8, &source) || !source || !ReadTacticsObjectCharacter(source, &killer) || !killer ||
        killer == dead || !ReactingUnitAlive(killer)) {
        return;
    }
    int killer_side = -1;
    ReadAt(killer, kCharacterFactionOffset, &killer_side);
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    int n = -1;
    for (int r = 0; r < g_unit_reaction_rule_count; ++r) {
        const UnitReactionRule& rule = g_unit_reaction_rules[r];
        if (!rule.death || (rule.death_tag[0] && !UnitHasRingTag(dead, rule.death_tag))) {
            continue;
        }
        if (n < 0) {
            n = CollectBoardUnits(dead, units, kMaxUnits);
        }
        for (int i = 0; i < n; ++i) {
            void* unit = units[i];
            int side = -1;
            if (unit == dead || !ReactingUnitAlive(unit) || !UnitMatchesReactionOwner(unit, rule) ||
                !ReadAt(unit, kCharacterFactionOffset, &side) || !CandleFactionsOppose(side, killer_side) ||
                !UnitReactionChecks(unit, killer, rule) || !UnitReactionAllowed(unit, r)) {
                continue;
            }
            const int slot = g_unit_reaction_pending_next;
            g_unit_reaction_pending_next = (g_unit_reaction_pending_next + 1) % kMaxUnitReactionSlots;
            g_unit_reaction_pending[slot] = {unit, killer, r};
            if (QueueGameCallback(unit, &RunUnitReaction, static_cast<std::uintptr_t>(slot))) {
                LogOnce(&g_logged_unit_reaction_queued, kOwner, "unit_reaction: a unit was set off");
            }
        }
    }
}

void UnitReactionOnCorpsePop(void* corpse) {
    if (g_unit_reaction_rule_count <= 0 || !corpse) {
        return;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    int n = -1;
    for (int r = 0; r < g_unit_reaction_rule_count; ++r) {
        const UnitReactionRule& rule = g_unit_reaction_rules[r];
        if (!rule.corpse_pop || (rule.corpse_tag[0] && !UnitHasRingTag(corpse, rule.corpse_tag))) {
            continue;
        }
        if (n < 0) {
            n = CollectBoardUnits(corpse, units, kMaxUnits);
        }
        for (int i = 0; i < n; ++i) {
            void* unit = units[i];
            if (unit == corpse || !ReactingUnitAlive(unit) || !UnitMatchesReactionOwner(unit, rule) ||
                !UnitReactionChecks(unit, corpse, rule)) {
                continue;
            }
            BoardPosition in_range{};
            if (rule.ability[0] && rule.range > 0 && !UnitReactionTarget(unit, corpse, rule, &in_range)) {
                continue;
            }
            if (!UnitReactionAllowed(unit, r)) {
                continue;
            }
            const int slot = g_unit_reaction_pending_next;
            g_unit_reaction_pending_next = (g_unit_reaction_pending_next + 1) % kMaxUnitReactionSlots;
            g_unit_reaction_pending[slot] = {unit, corpse, r};
            if (QueueGameCallback(unit, &RunUnitReaction, static_cast<std::uintptr_t>(slot))) {
                LogOnce(&g_logged_unit_reaction_queued, kOwner, "unit_reaction: a unit was set off");
            }
        }
    }
}

void UnitReactionOnTurnEnd(void* ender) {
    if (g_unit_reaction_rule_count <= 0 || !ender || !g_original_character_is_enemy) {
        return;
    }
    constexpr int kMaxUnits = 256;
    static void* units[kMaxUnits];
    int n = -1;
    for (int r = 0; r < g_unit_reaction_rule_count; ++r) {
        const UnitReactionRule& rule = g_unit_reaction_rules[r];
        if (!rule.enemy_turn_end) {
            continue;
        }
        if (n < 0) {
            n = CollectBoardUnits(ender, units, kMaxUnits);
        }
        for (int i = 0; i < n; ++i) {
            void* unit = units[i];
            if (unit == ender || !ReactingUnitAlive(unit) || !UnitMatchesReactionOwner(unit, rule) ||
                !g_original_character_is_enemy(unit, ender, 0) || !UnitReactionChecks(unit, ender, rule)) {
                continue;
            }
            BoardPosition in_range{};
            if (rule.ability[0] && rule.range > 0 && !UnitReactionTarget(unit, ender, rule, &in_range)) {
                continue;
            }
            if (!UnitReactionAllowed(unit, r)) {
                continue;
            }
            const int slot = g_unit_reaction_pending_next;
            g_unit_reaction_pending_next = (g_unit_reaction_pending_next + 1) % kMaxUnitReactionSlots;
            g_unit_reaction_pending[slot] = {unit, ender, r};
            if (QueueGameCallback(unit, &RunUnitReaction, static_cast<std::uintptr_t>(slot))) {
                LogOnce(&g_logged_unit_reaction_queued, kOwner, "unit_reaction: a unit was set off");
            }
        }
    }
}

struct UnitReactionWakeCheck {
    void* unit;
    std::uint64_t generation;
};
constexpr int kMaxUnitReactionWakeChecks = 8;
UnitReactionWakeCheck g_unit_reaction_wake_checks[kMaxUnitReactionWakeChecks] = {};
int g_unit_reaction_wake_next = 0;

bool UnitReactionRulesWantWake() {
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "passive_on_wake")) {
            return true;
        }
        char when[48] = {};
        if (TextEquals(g_gimmick_rules[i].type, "unit_reaction") &&
            GetRuleArg(g_gimmick_rules[i].args, "when", when, sizeof(when))) {
            for (char* c = when; *c; ++c) {
                if (c[0] == 'w' && c[1] == 'a' && c[2] == 'k' && c[3] == 'e' && (c == when || c[-1] == '|')) {
                    return true;
                }
            }
        }
    }
    return false;
}

void RunUnitReactionWakeCheck(std::uintptr_t payload) {
    const UnitReactionWakeCheck check = g_unit_reaction_wake_checks[payload % kMaxUnitReactionWakeChecks];
    g_unit_reaction_wake_checks[payload % kMaxUnitReactionWakeChecks] = {};
    if (!check.unit || !ReactingUnitAlive(check.unit) || !CharacterGenerationIs(check.unit, check.generation) ||
        ReadStatusStacks(check.unit, "Sleep") > 0) {
        return;
    }
    for (int r = 0; r < g_unit_reaction_rule_count; ++r) {
        const UnitReactionRule& rule = g_unit_reaction_rules[r];
        if (!rule.wake || !UnitMatchesReactionOwner(check.unit, rule) || !UnitReactionChecks(check.unit, nullptr, rule) ||
            !UnitReactionAllowed(check.unit, r)) {
            continue;
        }
        const int slot = g_unit_reaction_pending_next;
        g_unit_reaction_pending_next = (g_unit_reaction_pending_next + 1) % kMaxUnitReactionSlots;
        g_unit_reaction_pending[slot] = {check.unit, nullptr, r};
        LogOnce(&g_logged_unit_reaction_queued, kOwner, "unit_reaction: a unit was set off");
        if (!QueueGameCallback(check.unit, &RunUnitReaction, static_cast<std::uintptr_t>(slot))) {
            RunUnitReaction(static_cast<std::uintptr_t>(slot));
        }
    }
}

void UnitReactionNoteSleepHit(void* sleeper) {
    if (g_unit_reaction_rule_count <= 0 || !sleeper || !ReactingUnitAlive(sleeper) ||
        ReadStatusStacks(sleeper, "Sleep") <= 0) {
        return;
    }
    bool wanted = false;
    for (int r = 0; r < g_unit_reaction_rule_count && !wanted; ++r) {
        wanted = g_unit_reaction_rules[r].wake && UnitMatchesReactionOwner(sleeper, g_unit_reaction_rules[r]);
    }
    if (!wanted) {
        return;
    }
    for (const UnitReactionWakeCheck& c : g_unit_reaction_wake_checks) {
        if (c.unit == sleeper) {
            return;
        }
    }
    const int slot = g_unit_reaction_wake_next;
    g_unit_reaction_wake_next = (g_unit_reaction_wake_next + 1) % kMaxUnitReactionWakeChecks;
    g_unit_reaction_wake_checks[slot] = {sleeper, 0};
    ReadCharacterGeneration(sleeper, &g_unit_reaction_wake_checks[slot].generation);
    if (!QueueGameCallback(sleeper, &RunUnitReactionWakeCheck, static_cast<std::uintptr_t>(slot))) {
        g_unit_reaction_wake_checks[slot] = {};
    }
}
