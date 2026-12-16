enum WhistleKind {
    kWhistleViolence, kWhistleMagic, kWhistleSprint, kWhistleSubstance, kWhistleFood,
    kWhistleDegrade, kWhistleWeapon, kWhistleMascot, kWhistleCleanse, kWhistleKinds,
};
const char* const kWhistleKindNames[kWhistleKinds] = {
    "violence", "magic", "sprint", "substance", "food", "degrade", "weapon", "mascot", "cleanse",
};
enum WhistleLock { kWhistleLockNone, kWhistleLockBasic, kWhistleLockSpells, kWhistleLockItems };
constexpr int kMaxWhistleIgnore = 8;
constexpr int kMaxWhistleCats = 12;
constexpr int kMaxWhistlePending = 16;

struct WhistleSetup {
    bool on;
    bool resolved;
    int rule;
    char tag[kIdBufSize];
    char humans[kIdBufSize];
    char punish[kIdBufSize];
    int mark;
    char whistle[kWhistleKinds][kIdBufSize];
    int ignore_count;
    char ignore[kMaxWhistleIgnore][kIdBufSize];
};
WhistleSetup g_whistle = {};

struct WhistlePenalty {
    int kind;
    const void* gon;
    unsigned order;
    int lock;
    int doom;
    bool seen;
    bool attached;
    TurnDisorderSlot slot;
};
struct WhistleCat {
    void* cat;
    void* battle;
    int count;
    WhistlePenalty pen[kWhistleKinds];
};
WhistleCat g_whistle_cats[kMaxWhistleCats] = {};
unsigned g_whistle_order = 0;

struct WhistlePending {
    void* cat;
    void* referee;
    void* battle;
    int kind;
};
WhistlePending g_whistle_pending[kMaxWhistlePending] = {};
int g_whistle_pending_next = 0;

struct WhistleSpawnWatch {
    void* cat;
    void* battle;
    int doom;
    int before_count;
    void* before[48];
};
WhistleSpawnWatch g_whistle_spawn = {};

volatile LONG g_logged_whistle_setup = 0;
volatile LONG g_logged_whistle_given = 0;
volatile LONG g_logged_whistle_ended = 0;
volatile LONG g_logged_whistle_punish = 0;
volatile LONG g_logged_whistle_cleanse = 0;
volatile LONG g_logged_whistle_block = 0;
volatile LONG g_whistle_logs = 0;

void BuildWhistleRule() {
    g_whistle = {};
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "whistle") || !rule.passive[0]) {
            continue;
        }
        g_whistle.on = true;
        g_whistle.rule = i;
        CopyRuleText(g_whistle.tag, kIdBufSize, rule.passive);
        GetRuleArg(rule.args, "humans", g_whistle.humans, kIdBufSize);
        GetRuleArg(rule.args, "punish", g_whistle.punish, kIdBufSize);
        g_whistle.mark = RuleArgInt(rule.args, "mark", 4);
        ForEachRuleListId(rule.args, "ignore", [](const char* id) {
            if (g_whistle.ignore_count < kMaxWhistleIgnore) {
                lstrcpynA(g_whistle.ignore[g_whistle.ignore_count++], id, kIdBufSize);
            }
            return false;
        });
        return;
    }
}

bool WhistleReady() {
    if (!g_whistle.on) {
        return false;
    }
    if (!g_whistle.resolved) {
        const GimmickRule& rule = g_gimmick_rules[g_whistle.rule];
        ForEachRuleListId(rule.args, "whistles", [](const char* id) {
            const void* gon = AbilityDefinitionGon(id);
            char kind[24] = {};
            if (gon && ReadGonFieldString(gon, "whistle_rule", kind, sizeof(kind))) {
                for (int k = 0; k < kWhistleKinds; ++k) {
                    if (TextEquals(kind, kWhistleKindNames[k])) {
                        lstrcpynA(g_whistle.whistle[k], id, kIdBufSize);
                        g_whistle.resolved = true;
                    }
                }
            }
            return false;
        });
        if (g_whistle.resolved) {
            LogOnce(&g_logged_whistle_setup, kOwner, "whistle: the rules are set up");
        }
    }
    return g_whistle.resolved;
}

bool WhistleListHas(const char* key, const char* id) {
    return id && id[0] &&
           ForEachRuleListId(g_gimmick_rules[g_whistle.rule].args, key,
                             [id](const char* listed) { return TextEquals(listed, id); });
}

bool WhistleIgnored(const void* ability) {
    char id[kIdBufSize] = {};
    if (!DukeAbilityId(ability, id, sizeof(id))) {
        return false;
    }
    for (int i = 0; i < g_whistle.ignore_count; ++i) {
        if (TextEquals(id, g_whistle.ignore[i])) {
            return true;
        }
    }
    return false;
}

bool WhistlePlayerCat(void* unit) {
    return unit && PlayerSideUnit(unit) && CharacterHasCatData(unit) && FollowUpCharacterAlive(unit);
}

WhistleCat* FindWhistleCat(void* cat, bool create) {
    void* battle = ReadBattleKey(cat);
    WhistleCat* free_slot = nullptr;
    for (WhistleCat& wc : g_whistle_cats) {
        if (wc.cat == cat && wc.battle == battle) {
            return &wc;
        }
        if (!wc.cat && !free_slot) {
            free_slot = &wc;
        }
    }
    if (!create || !free_slot || !battle) {
        return nullptr;
    }
    *free_slot = {};
    free_slot->cat = cat;
    free_slot->battle = battle;
    for (WhistlePenalty& p : free_slot->pen) {
        p.kind = -1;
    }
    return free_slot;
}

void* WhistleReferee(void* cat, void* skip = nullptr) {
    constexpr int kMaxUnits = 128;
    void* units[kMaxUnits];
    const int n = CollectBoardUnits(cat, units, kMaxUnits);
    BoardPosition here{};
    void* tactics = FindCharacterTacticsObject(cat);
    const bool placed = tactics && ReadTacticsPosition(tactics, &here);
    void* best = nullptr;
    int best_d = 1 << 30;
    for (int i = 0; i < n; ++i) {
        void* unit = units[i];
        if (unit == cat || unit == skip || !FollowUpCharacterAlive(unit) ||
            !UnitHasRingTag(unit, g_whistle.tag)) {
            continue;
        }
        BoardPosition at{};
        void* ut = FindCharacterTacticsObject(unit);
        int d = 0;
        if (placed && ut && ReadTacticsPosition(ut, &at)) {
            d = std::abs(at.x - here.x) + std::abs(at.y - here.y);
        }
        if (d < best_d) {
            best_d = d;
            best = unit;
        }
    }
    return best;
}

bool WhistleCatTile(void* cat, BoardPosition* out) {
    void* tactics = FindCharacterTacticsObject(cat);
    return tactics && ReadTacticsPosition(tactics, out);
}

void WhistleRefreshAbilities(void* cat) {
    if (g_character_refresh_abilities && FollowUpCharacterAlive(cat)) {
        g_character_refresh_abilities(cat);
    }
}

void WhistleEnd(WhistleCat* wc, int kind, bool cleansed, bool quiet) {
    WhistlePenalty& p = wc->pen[kind];
    if (p.kind < 0) {
        return;
    }
    void* cat = wc->cat;
    const void* gon = p.gon;
    const bool alive = !quiet && FollowUpCharacterAlive(cat);
    char status[kIdBufSize] = {};
    int stacks = 0;
    if (alive && !cleansed && gon && ReadGonFieldString(gon, "whistle_clear", status, sizeof(status)) &&
        status[0]) {
        RemoveStatusThroughChain(cat, GonFieldNode(gon, "whistle_clear"), status, cat);
    }
    if (p.attached && g_character_detach_passive) {
        g_character_detach_passive(cat, &p.slot);
        InterlockedIncrement(&g_passive_cache_generation);
    }
    FreeGameString(&p.slot.id);
    status[0] = 0;
    stacks = 0;
    if (alive && gon && ReadGonFieldString(gon, "whistle_status", status, sizeof(status)) && status[0] &&
        ReadLiveStatusStacksByName(cat, status, &stacks) && stacks > 0) {
        if (stacks > 1) {
            DispatchStatusThroughChain(cat, status, -1, cat);
        } else {
            RemoveStatusThroughChain(cat, GonFieldNode(gon, "whistle_status"), status, cat);
        }
    }
    const bool refresh = p.attached || p.lock != kWhistleLockNone;
    MemoryZeroBytes(&p, sizeof(p));
    p.kind = -1;
    --wc->count;
    if (refresh && alive) {
        WhistleRefreshAbilities(cat);
    }
    LogOnce(&g_logged_whistle_ended, kOwner, "whistle: a penalty ended");
}

void WhistleEndAll(WhistleCat* wc, bool quiet) {
    for (int k = 0; k < kWhistleKinds; ++k) {
        WhistleEnd(wc, k, false, quiet);
    }
    MemoryZeroBytes(wc, sizeof(*wc));
}

void RunWhistle(std::uintptr_t payload) {
    const WhistlePending pending = g_whistle_pending[payload % kMaxWhistlePending];
    g_whistle_pending[payload % kMaxWhistlePending] = {};
    void* cat = pending.cat;
    void* referee = pending.referee;
    BoardPosition at{};
    if (!WhistlePlayerCat(cat) || !referee || !FollowUpCharacterAlive(referee) ||
        ReadBattleKey(cat) != pending.battle || !WhistleCatTile(cat, &at)) {
        return;
    }
    if (pending.kind < 0) {
        if (g_whistle.punish[0] && CastUnitAbilityAt(referee, g_whistle.punish, at)) {
            LogOnce(&g_logged_whistle_punish, kOwner, "whistle: a referee punished a cat");
        }
        return;
    }
    WhistleCat* wc = FindWhistleCat(cat, true);
    const char* id = g_whistle.whistle[pending.kind];
    const void* gon = AbilityDefinitionGon(id);
    if (!wc || !gon || wc->pen[pending.kind].kind >= 0) {
        return;
    }
    CastUnitAbilityAt(referee, id, at);
    WhistlePenalty& p = wc->pen[pending.kind];
    MemoryZeroBytes(&p, sizeof(p));
    p.kind = pending.kind;
    p.gon = gon;
    p.order = ++g_whistle_order;
    char text[kIdBufSize] = {};
    if (ReadGonFieldString(gon, "whistle_lock", text, sizeof(text))) {
        p.lock = TextEquals(text, "basic") ? kWhistleLockBasic
                 : TextEquals(text, "spells") ? kWhistleLockSpells
                 : TextEquals(text, "items") ? kWhistleLockItems : kWhistleLockNone;
    }
    if (!ReadGonSignedInt(gon, "whistle_doom", 1, 99, &p.doom)) {
        p.doom = 0;
    }
    ++wc->count;
    text[0] = 0;
    if (ReadGonFieldString(gon, "whistle_status", text, sizeof(text)) && text[0]) {
        DispatchStatusThroughChain(cat, text, 1, referee);
    }
    text[0] = 0;
    if (ReadGonFieldString(gon, "whistle_passive", text, sizeof(text)) && text[0] &&
        g_character_attach_passive && InitGameString(&p.slot.id, text)) {
        p.slot.level = 1;
        g_character_attach_passive(cat, &p.slot);
        InterlockedIncrement(&g_passive_cache_generation);
        p.attached = true;
    }
    if (p.attached || p.lock != kWhistleLockNone) {
        WhistleRefreshAbilities(cat);
    }
    LogOnce(&g_logged_whistle_given, kOwner, "whistle: a cat broke a rule and got its penalty");
    if (g_log && InterlockedIncrement(&g_whistle_logs) <= 40) {
        char line[128];
        wsprintfA(line, "whistle: %s broken (%d penalties)", kWhistleKindNames[pending.kind], wc->count);
        Log(kOwner, line);
    }
}

bool QueueWhistle(void* cat, void* referee, int kind) {
    for (const WhistlePending& pending : g_whistle_pending) {
        if (pending.cat == cat && pending.kind == kind) {
            return false;
        }
    }
    const int slot = g_whistle_pending_next;
    g_whistle_pending_next = (g_whistle_pending_next + 1) % kMaxWhistlePending;
    g_whistle_pending[slot] = {cat, referee, ReadBattleKey(cat), kind};
    if (!QueueGameCallback(cat, &RunWhistle, static_cast<std::uintptr_t>(slot))) {
        g_whistle_pending[slot] = {};
        return false;
    }
    return true;
}

void WhistleBreak(void* cat, int kind) {
    if (!WhistleReady() || !WhistlePlayerCat(cat) || !g_whistle.whistle[kind][0]) {
        return;
    }
    WhistleCat* wc = FindWhistleCat(cat, false);
    if (wc && wc->pen[kind].kind >= 0) {
        return;
    }
    if (void* referee = WhistleReferee(cat)) {
        QueueWhistle(cat, referee, kind);
    }
}

void* WhistleSourceItem(void* ability) {
    if (!ability || !g_game_base) {
        return nullptr;
    }
    auto source_item = reinterpret_cast<AbilitySourceItemFn>(g_game_base + kAbilitySourceItemRva);
    void* item = source_item(ability);
    return item && IsReadableAddress(item, 0x28) ? item : nullptr;
}

long long WhistleSlotUid(void* cat, int offset) {
    const char* data = static_cast<const char*>(ShieldUnitCatData(cat));
    return data && IsReadableAddress(data + offset, sizeof(long long))
               ? *reinterpret_cast<const long long*>(data + offset)
               : -1;
}

void* WhistleMoveAbility(void* cat) {
    const char* c = static_cast<const char*>(cat);
    return IsReadableAddress(c + kCharacterMoveAbilityOffset, sizeof(void*))
               ? *reinterpret_cast<void* const*>(c + kCharacterMoveAbilityOffset)
               : nullptr;
}

bool WhistleIsSpell(void* cat, void* ability) {
    return ability && ability != WhistleMoveAbility(cat) && !DukeAbilityIsBasicAttack(cat, ability) &&
           !WhistleSourceItem(ability) && !WhistleIgnored(ability);
}

void WhistleWatchSpawn(void* cat, int doom);

void WhistleOnTrigger(void* ability, void* caster) {
    if (!g_whistle.on || !ability || !WhistlePlayerCat(caster) || !WhistleReady() || WhistleIgnored(ability)) {
        return;
    }
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (keywords->whistle_spawn) {
        WhistleCat* wc = FindWhistleCat(caster, false);
        int doom = 0;
        for (int k = 0; wc && k < kWhistleKinds; ++k) {
            if (wc->pen[k].kind >= 0 && wc->pen[k].doom > doom) {
                doom = wc->pen[k].doom;
            }
        }
        WhistleWatchSpawn(caster, doom);
    }
    if (ability == WhistleMoveAbility(caster) || DukeAbilityIsBasicAttack(caster, ability)) {
        return;
    }
    if (void* item = WhistleSourceItem(ability)) {
        const long long uid = *reinterpret_cast<const long long*>(item);
        if (uid != -1 && uid == WhistleSlotUid(caster, 0xAD0)) {
            WhistleBreak(caster, kWhistleWeapon);
            return;
        }
        char item_id[kIdBufSize] = {};
        char ability_id[kIdBufSize] = {};
        StdStringReadValue(static_cast<char*>(item) + 0x08, item_id, sizeof(item_id));
        DukeAbilityId(ability, ability_id, sizeof(ability_id));
        if (WhistleListHas("pills", item_id) || WhistleListHas("catnip", ability_id)) {
            WhistleBreak(caster, kWhistleSubstance);
        } else if (WhistleListHas("food", ability_id)) {
            WhistleBreak(caster, kWhistleFood);
        }
        return;
    }
    WhistleBreak(caster, keywords->whistle_move ? kWhistleSprint : kWhistleMagic);
}

int WhistleBoardFamiliars(void* cat, void** out, int max) {
    constexpr int kMaxUnits = 128;
    void* units[kMaxUnits];
    const int n = CollectBoardUnits(cat, units, kMaxUnits);
    int count = 0;
    for (int i = 0; i < n && count < max; ++i) {
        if (units[i] != cat && FollowUpCharacterAlive(units[i]) && DukeIsFamiliar(units[i])) {
            bool seen = false;
            for (int k = 0; k < count; ++k) {
                seen = seen || out[k] == units[i];
            }
            if (!seen) {
                out[count++] = units[i];
            }
        }
    }
    return count;
}

void RunWhistleSpawnCheck(std::uintptr_t) {
    const WhistleSpawnWatch watch = g_whistle_spawn;
    g_whistle_spawn = {};
    if (!WhistlePlayerCat(watch.cat) || ReadBattleKey(watch.cat) != watch.battle) {
        return;
    }
    void* now[48];
    const int n = WhistleBoardFamiliars(watch.cat, now, 48);
    bool any = false;
    for (int i = 0; i < n; ++i) {
        bool old = false;
        for (int k = 0; k < watch.before_count; ++k) {
            old = old || watch.before[k] == now[i];
        }
        if (old) {
            continue;
        }
        any = true;
        if (watch.doom > 0) {
            DispatchStatusThroughChain(now[i], "Doomed", watch.doom, watch.cat);
        }
    }
    if (any) {
        WhistleBreak(watch.cat, kWhistleMascot);
    }
}

void WhistleWatchSpawn(void* cat, int doom) {
    g_whistle_spawn = {};
    g_whistle_spawn.cat = cat;
    g_whistle_spawn.battle = ReadBattleKey(cat);
    g_whistle_spawn.doom = doom;
    g_whistle_spawn.before_count = WhistleBoardFamiliars(cat, g_whistle_spawn.before, 48);
    if (!QueueGameCallback(cat, &RunWhistleSpawnCheck, 0)) {
        g_whistle_spawn = {};
    }
}

bool WhistleViolenceWatch(void* victim, const void* damage_instance) {
    if (!g_whistle.on || !g_whistle.humans[0] || !StandRealHit(victim, damage_instance) ||
        !UnitHasRingTag(victim, g_whistle.humans)) {
        return false;
    }
    return WhistlePlayerCat(DamageInstanceAttacker(damage_instance));
}

void WhistleViolenceAfterHit(const void* damage_instance, bool missed) {
    if (!missed) {
        WhistleBreak(DamageInstanceAttacker(damage_instance), kWhistleViolence);
    }
}

void WhistleOnEffect(void* effect_name, void* target, void* source, int amount) {
    if (!g_whistle.on || !g_whistle.humans[0] || !target || !source || source == target || !g_game_base ||
        !WhistlePlayerCat(source) || !UnitHasRingTag(target, g_whistle.humans)) {
        return;
    }
    if (StatusIsDebuff(effect_name, amount)) {
        WhistleBreak(source, kWhistleDegrade);
    }
}

void WhistleOnPickup(void* pickup, void* collector) {
    if (!g_whistle.on || !pickup || !WhistlePlayerCat(collector) ||
        !IsReadableAddress(static_cast<char*>(pickup) + kPickupOwnerOffset, sizeof(void*))) {
        return;
    }
    void* unit = *reinterpret_cast<void**>(static_cast<char*>(pickup) + kPickupOwnerOffset);
    if (unit && UnitDataHasTag(unit, "food") == 1) {
        WhistleBreak(collector, kWhistleFood);
    }
}

bool WhistleBlocked(void* ability, void* caster) {
    if (!g_whistle.on || !ability || !caster) {
        return false;
    }
    WhistleCat* wc = nullptr;
    for (WhistleCat& c : g_whistle_cats) {
        if (c.cat == caster && c.count > 0) {
            wc = &c;
            break;
        }
    }
    if (!wc || wc->battle != ReadBattleKey(caster)) {
        return false;
    }
    for (const WhistlePenalty& p : wc->pen) {
        bool blocked = false;
        if (p.kind < 0 || p.lock == kWhistleLockNone) {
            continue;
        }
        if (p.lock == kWhistleLockBasic) {
            blocked = DukeAbilityIsBasicAttack(caster, ability) && !WhistleIgnored(ability);
        } else if (p.lock == kWhistleLockSpells) {
            blocked = WhistleIsSpell(caster, ability);
        } else if (void* item = WhistleSourceItem(ability)) {
            const long long uid = *reinterpret_cast<const long long*>(item);
            blocked = uid != -1 && (uid == WhistleSlotUid(caster, 0xAD0) || uid == WhistleSlotUid(caster, 0xB30));
        }
        if (blocked) {
            LogOnce(&g_logged_whistle_block, kOwner, "whistle: a penalty greys out an ability");
            return true;
        }
    }
    return false;
}

void WhistleRefresh(void* reference) {
    if (!g_whistle.on || !reference) {
        return;
    }
    void* battle = ReadBattleKey(reference);
    bool any = false;
    for (WhistleCat& wc : g_whistle_cats) {
        if (!wc.cat) {
            continue;
        }
        if (battle && wc.battle != battle) {
            WhistleEndAll(&wc, true);
            continue;
        }
        any = any || wc.count > 0;
    }
    if (!any || !battle) {
        return;
    }
    for (WhistleCat& wc : g_whistle_cats) {
        if (!wc.cat || wc.battle != battle || wc.count <= 0) {
            continue;
        }
        if (!FollowUpCharacterAlive(wc.cat)) {
            WhistleEndAll(&wc, true);
            continue;
        }
        if (!WhistleReferee(wc.cat)) {
            WhistleEndAll(&wc, false);
            continue;
        }
        for (int k = 0; k < kWhistleKinds; ++k) {
            WhistlePenalty& p = wc.pen[k];
            char status[kIdBufSize] = {};
            int stacks = 0;
            if (p.kind < 0 || !p.gon || !ReadGonFieldString(p.gon, "whistle_clear", status, sizeof(status)) ||
                !status[0] || !ReadLiveStatusStacksByName(wc.cat, status, &stacks)) {
                continue;
            }
            if (stacks > 0) {
                p.seen = true;
            } else if (p.seen) {
                WhistleEnd(&wc, k, true, false);
                LogOnce(&g_logged_whistle_cleanse, kOwner, "whistle: a cat cleansed a penalty");
                WhistleBreak(wc.cat, kWhistleCleanse);
            }
        }
    }
}

void WhistleRefereeTurnBegin(void* character) {
    if (!g_whistle.on || !g_whistle.punish[0] || !character || !UnitHasRingTag(character, g_whistle.tag)) {
        return;
    }
    void* battle = ReadBattleKey(character);
    for (WhistleCat& wc : g_whistle_cats) {
        if (wc.cat && wc.battle == battle && wc.count >= g_whistle.mark && WhistlePlayerCat(wc.cat)) {
            QueueWhistle(wc.cat, character, -1);
        }
    }
}

void WhistleRefereeTurnEnd(void* character) {
    if (!g_whistle.on || !character || !UnitHasRingTag(character, g_whistle.tag)) {
        return;
    }
    void* battle = ReadBattleKey(character);
    for (WhistleCat& wc : g_whistle_cats) {
        if (!wc.cat || wc.battle != battle || wc.count <= 0) {
            continue;
        }
        int oldest = -1;
        for (int k = 0; k < kWhistleKinds; ++k) {
            if (wc.pen[k].kind >= 0 && (oldest < 0 || wc.pen[k].order < wc.pen[oldest].order)) {
                oldest = k;
            }
        }
        if (oldest >= 0) {
            WhistleEnd(&wc, oldest, false, false);
        }
    }
}

void WhistleRefereeDie(void* unit) {
    if (!g_whistle.on || !unit || !UnitHasRingTag(unit, g_whistle.tag)) {
        return;
    }
    void* battle = ReadBattleKey(unit);
    for (WhistleCat& wc : g_whistle_cats) {
        if (wc.cat && wc.battle == battle && wc.count > 0 && FollowUpCharacterAlive(wc.cat) &&
            !WhistleReferee(wc.cat, unit)) {
            WhistleEndAll(&wc, false);
        }
    }
}

void WhistleUnitGone(void* unit) {
    for (WhistleCat& wc : g_whistle_cats) {
        if (wc.cat == unit) {
            WhistleEndAll(&wc, true);
        }
    }
}
