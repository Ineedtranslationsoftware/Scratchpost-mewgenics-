volatile LONG g_module_upgrade_refresh_logs = 0;

struct ModuleAttackInfo {
    void* character;
    char id[32];
    bool straight;
    int max_targets;
    double crit;
    std::uint32_t elements[2];
    unsigned char b26A, b26B, b26D, b179, b17A, b17B;
};
constexpr int kMaxModuleAttackInfos = 64;
ModuleAttackInfo g_module_attack_infos[kMaxModuleAttackInfos] = {};
int g_module_attack_info_next = 0;

void RecordModuleAttackInfo(void* ability, const AbilityKeywordInfo* keywords) {
    void* caster = *reinterpret_cast<void* const*>(
        static_cast<const char*>(ability) + 0x10);
    if (!caster) {
        return;
    }
    ModuleAttackInfo* slot = nullptr;
    for (ModuleAttackInfo& info : g_module_attack_infos) {
        if (info.character == caster && TextEquals(info.id, keywords->module_id)) {
            slot = &info;
            break;
        }
    }
    if (!slot) {
        slot = &g_module_attack_infos[g_module_attack_info_next];
        g_module_attack_info_next = (g_module_attack_info_next + 1) % kMaxModuleAttackInfos;
        *slot = {};
        slot->character = caster;
        CopyIdStringInto(slot->id, sizeof(slot->id), keywords->module_id);
    }
    const char* base = static_cast<const char*>(ability);
    slot->straight = keywords->straight_shot;
    slot->max_targets = *reinterpret_cast<const int*>(base + 0x158);
    slot->crit = *reinterpret_cast<const double*>(base + 0x258);
    slot->elements[0] = *reinterpret_cast<const std::uint32_t*>(base + 0x358);
    slot->elements[1] = *reinterpret_cast<const std::uint32_t*>(base + 0x35C);
    slot->b26A = static_cast<unsigned char>(base[0x26A]);
    slot->b26B = static_cast<unsigned char>(base[0x26B]);
    slot->b26D = static_cast<unsigned char>(base[0x26D]);
    slot->b179 = static_cast<unsigned char>(base[0x179]);
    slot->b17A = static_cast<unsigned char>(base[0x17A]);
    slot->b17B = static_cast<unsigned char>(base[0x17B]);
}

bool ModuleUpgradeWouldChange(const AbilityKeywordInfo* keywords, void* caster) {
    if (keywords->up_always) {
        return true;
    }
    const char* id = CurrentModuleId(caster);
    const ModuleAttackInfo* info = nullptr;
    for (const ModuleAttackInfo& candidate : g_module_attack_infos) {
        if (candidate.character == caster && TextEquals(candidate.id, id)) {
            info = &candidate;
            break;
        }
    }
    if (!info) {
        return true;
    }
    std::uint32_t elements[2] = {info->elements[0], info->elements[1]};
    int crit = 0;
    unsigned char have = 0;
    if (info->b26A & 0x08) have |= 1;
    if (info->b26A & 0x10) have |= 2;
    if (info->b26B & 0x04) have |= 4;
    if (info->b26D & 0x01) have |= 8;
    if (info->b17A) have |= 16;
    if (info->b179) have |= 32;
    if (info->b17B) have |= 64;
    if (const ModuleUpgradeEntry* entry = FindModuleUpgrades(caster, id, false)) {
        for (int i = 0; i < entry->count; ++i) {
            const ModuleUpgrade& up = entry->upgrades[i];
            elements[0] |= up.elements[0];
            elements[1] |= up.elements[1];
            crit += up.crit;
            if (up.ignore_shield) have |= 1;
            if (up.cant_miss) have |= 2;
            if (up.ignore_immunity) have |= 4;
            if (up.full_force) have |= 8;
            if (up.shot_pierce) have |= 16;
            if (up.shot_targeted) have |= 32;
            if (up.shot_boomerang) have |= 64;
        }
    }
    if (keywords->up_knockback && !(info->b26A & 0x40)) {
        return true;
    }
    if (keywords->up_targets > 0 && info->max_targets > 0) {
        return true;
    }
    if (keywords->up_crit > 0 && info->crit > -1.0 &&
        info->crit + crit / 100.0 < 1.0) {
        return true;
    }
    const std::uint32_t want0 = keywords->up_elements[0] & ~(1u << 22);
    if ((want0 & ~elements[0]) || (keywords->up_elements[1] & ~elements[1])) {
        return true;
    }
    unsigned char want = keywords->up_flags;
    if (!info->straight) {
        want &= static_cast<unsigned char>(~(16 | 32 | 64));
    }
    return (want & ~have) != 0;
}

void ApplyModuleUpgradeDamage(void* ability) {
    if ((g_module_upgrade_total <= 0 && !g_module_seen) || !ability) {
        return;
    }
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (!keywords->module_id[0]) {
        return;
    }
    RecordModuleAttackInfo(ability, keywords);
    if (g_module_bonus_count > 0 || g_compress_count > 0) {
        void* owner = *reinterpret_cast<void* const*>(
            static_cast<const char*>(ability) + 0x10);
        const ModuleBonus passive =
            g_module_bonus_count > 0 ? ModuleBonusFor(owner) : ModuleBonus{0, 0, 0, 1, 0};
        const int passive_damage =
            CompressBonusFor(owner) + passive.damage -
            (passive.turn_penalty ? passive.turn_penalty * ModuleAttacksThisTurn(owner)
                                  : 0);
        if (passive_damage != 0) {
            char* base = static_cast<char*>(ability);
            int* value = reinterpret_cast<int*>(base + 0x2A0);
            const int kind = *reinterpret_cast<const int*>(base + 0x29C);
            if (*value > 0 ||
                (*value == 0 &&
                 ((static_cast<unsigned>(kind) - 1u) & 0xFFFFFFF4u) == 0)) {
                *value += passive_damage;
                if (*value < 0) {
                    *value = 0;
                }
            }
        }
    }
    if (keywords->module_no_upgrades) {
        return;
    }
    void* caster = *reinterpret_cast<void* const*>(
        static_cast<const char*>(ability) + 0x10);
    bool any = false;
    const ModuleAllBonus* all = nullptr;
    for (const ModuleAllBonus& candidate : g_module_all_bonus) {
        if (candidate.character == caster && candidate.damage != 0) {
            all = &candidate;
            any = true;
            break;
        }
    }
    for (const ModuleUpgradeEntry& candidate : g_module_upgrades) {
        if (candidate.character == caster && candidate.count > 0 &&
            TextEquals(candidate.id, keywords->module_id)) {
            any = true;
            break;
        }
    }
    if (!any) {
        return;
    }
    int all_damage = 0;
    if (all) {
        void* grid = ReadBattleKey(caster);
        if (!grid || !all->grid || grid == all->grid) {
            all_damage = all->damage;
        }
    }
    static ModuleUpgradeEntry no_upgrades = {};
    ModuleUpgradeEntry* entry =
        FindModuleUpgrades(caster, keywords->module_id, false);
    if (!entry) {
        entry = &no_upgrades;
        CopyIdStringInto(entry->id, sizeof(entry->id), keywords->module_id);
    }
    int bonus = all_damage;
    std::uint32_t elements[2] = {};
    int hits = 0;
    int knockback = 0;
    int aoe = 0;
    int range = 0;
    int targets = 0;
    bool ignore_shield = false;
    bool cant_miss = false;
    bool shot_pierce = false;
    bool shot_targeted = false;
    int crit = 0;
    bool ignore_immunity = false;
    bool full_force = false;
    bool shot_boomerang = false;
    for (int i = 0; i < entry->count; ++i) {
        crit += entry->upgrades[i].crit;
        ignore_immunity |= entry->upgrades[i].ignore_immunity;
        full_force |= entry->upgrades[i].full_force;
        shot_boomerang |= entry->upgrades[i].shot_boomerang;
        range += entry->upgrades[i].range;
        targets += entry->upgrades[i].targets;
        ignore_shield |= entry->upgrades[i].ignore_shield;
        cant_miss |= entry->upgrades[i].cant_miss;
        shot_pierce |= entry->upgrades[i].shot_pierce;
        shot_targeted |= entry->upgrades[i].shot_targeted;
        hits += entry->upgrades[i].hits;
        knockback += entry->upgrades[i].knockback;
        aoe += entry->upgrades[i].aoe;
        bonus += entry->upgrades[i].damage;
        elements[0] |= entry->upgrades[i].elements[0];
        elements[1] |= entry->upgrades[i].elements[1];
    }
    char* base = static_cast<char*>(ability);
    if (hits) {
        int* multihit = reinterpret_cast<int*>(base + 0x160);
        multihit[0] = multihit[0] + hits < 1 ? 1 : multihit[0] + hits;
        multihit[1] = multihit[1] + hits < 1 ? 1 : multihit[1] + hits;
    }
    if (knockback) {
        int* value = reinterpret_cast<int*>(base + 0x2BC);
        *value = *value + knockback < 0 ? 0 : *value + knockback;
    }
    if (aoe) {
        int* value = reinterpret_cast<int*>(base + 0xFC);
        *value = *value + aoe < 1 ? 1 : *value + aoe;
    }
    if (range) {
        int* value = reinterpret_cast<int*>(base + 0xDC);
        *value = *value + range < 1 ? 1 : *value + range;
    }
    if (targets) {
        int* value = reinterpret_cast<int*>(base + 0x158);
        if (*value > 0) {
            *value = *value + targets < 1 ? 1 : *value + targets;
        }
    }
    if (ignore_shield) {
        base[0x26A] |= 0x08;
    }
    if (cant_miss) {
        base[0x26A] |= 0x10;
    }
    if (shot_targeted) {
        base[0x179] = 1;
    }
    if (shot_pierce) {
        base[0x17A] = 1;
    }
    if (crit) {
        double* value = reinterpret_cast<double*>(base + 0x258);
        if (*value > -1.0) {
            *value = *value + crit / 100.0 < 0.0 ? 0.0 : *value + crit / 100.0;
        }
    }
    if (ignore_immunity) {
        base[0x26B] |= 0x04;
    }
    if (full_force) {
        base[0x26D] |= 0x01;
    }
    if (shot_boomerang) {
        base[0x17B] = 1;
    }
    if (elements[0] | elements[1]) {
        std::uint32_t* bits = reinterpret_cast<std::uint32_t*>(base + 0x358);
        bits[0] |= elements[0];
        bits[1] |= elements[1];
    }
    if (bonus == 0) {
        return;
    }
    int* damage = reinterpret_cast<int*>(base + 0x2A0);
    const int kind = *reinterpret_cast<const int*>(base + 0x29C);
    if (*damage > 0 ||
        (*damage == 0 && ((static_cast<unsigned>(kind) - 1u) & 0xFFFFFFF4u) == 0)) {
        *damage += bonus;
        if (g_log && InterlockedIncrement(&g_module_upgrade_refresh_logs) <= 12) {
            char text[160];
            wsprintfA(text, "module %s: attack refreshed, +%d damage from earlier upgrades (now %d)",
                      entry->id, bonus, *damage);
            Log(kOwner, text);
        }
    }
}

bool ModuleAbilityBlocked(void* ability, void* caster) {
    if (!caster) {
        return false;
    }
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    const bool locked = LockedModuleId(caster)[0] != 0;
    if (locked && (keywords->module_restore || keywords->module_dump ||
                   keywords->module_restore_current || keywords->module_lock ||
                   (keywords->module_install[0] && !keywords->module_id[0]))) {
        return true;
    }
    if (keywords->module_lock) {
        return !CurrentModuleId(caster)[0];
    }
    if (keywords->module_upgrade || keywords->module_mirror ||
        keywords->module_dump || keywords->module_restore_current) {
        CurrentModule* current = FindCurrentModule(caster, false);
        if (current && current->no_upgrades && CurrentModuleId(caster)[0]) {
            return true;
        }
    }
    if (keywords->module_restore) {
        return !FindRestorableModule(caster, false);
    }
    if (keywords->module_upgrade) {
        return !CurrentModuleId(caster)[0] ||
               !ModuleUpgradeWouldChange(keywords, caster);
    }
    if (keywords->module_compress) {
        bool zip = false;
        int level = 1;
        for (int i = 0; i < g_compress_count && !zip; ++i) {
            zip = CharacterHasPassive(caster, g_compress_passive[i], &level);
        }
        if (!zip) {
            return true;
        }
        const char* id = CurrentModuleId(caster);
        ModuleUseEntry* entry = id[0] ? FindModuleUse(caster, id, false) : nullptr;
        return !entry || entry->uses <= 0 || entry->used >= entry->uses ||
               TextEquals(LockedModuleId(caster), id);
    }
    if (keywords->module_restore_current) {
        ModuleUseEntry* current =
            FindModuleUse(caster, CurrentModuleId(caster), false);
        return !current || current->uses <= 0 || current->used <= 0;
    }
    if (keywords->module_dump) {
        ModuleUseEntry* current =
            FindModuleUse(caster, CurrentModuleId(caster), false);
        return !current || current->uses <= 0 || current->uses >= 99 ||
               current->used >= current->uses || ModuleDumpArmed(caster, false);
    }
    const char* id = keywords->module_id[0] ? keywords->module_id
                                            : keywords->module_install;
    if (!id[0]) {
        return false;
    }
    if (!keywords->module_id[0] && ModuleIsInstalled(caster, id)) {
        return true;
    }
    if (!keywords->module_id[0] && ModuleSpentThisTurn(caster, id)) {
        return true;
    }
    ModuleUseEntry* entry = FindModuleUse(caster, id, false);
    return entry && entry->uses > 0 && entry->used >= entry->uses;
}

volatile LONG g_logged_module_dump_armed = 0;
volatile LONG g_logged_module_mirror_armed = 0;
volatile LONG g_module_dump_logs = 0;
void FireModuleDump(AbilityTriggerFn original, void* ability,
                    void* turn_action, void* caster) {
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (!original || !ModuleIsInstalled(caster, keywords->module_id) ||
        !ModuleDumpArmed(caster, true)) {
        return;
    }
    ModuleUseEntry* entry = FindModuleUse(caster, keywords->module_id, false);
    if (!entry || entry->uses <= 0 || entry->used >= entry->uses) {
        return;
    }
    const int extra = entry->uses - entry->used - 1;
    for (int i = 0; i < extra; ++i) {
        original(ability, turn_action);
    }
    entry->used = entry->uses - 1;
    if (g_log && InterlockedIncrement(&g_module_dump_logs) <= 20) {
        char text[160];
        wsprintfA(text, "module %s: dump fired %d extra times, last use next",
                  entry->id, extra);
        Log(kOwner, text);
    }
}

void ModuleAfterCast(void* ability, void* caster) {
    const AbilityKeywordInfo* keywords = AbilityKeywords(ability);
    if (keywords->module_restore) {
        if (caster) {
            g_pending_module_restore = caster;
        }
        return;
    }
    if (keywords->module_upgrade) {
        if (caster) {
            RecordModuleUpgrade(ability, caster);
        }
        return;
    }
    if (keywords->module_compress) {
        int level = 1;
        int rule = -1;
        for (int i = 0; caster && i < g_compress_count; ++i) {
            if (CharacterHasPassive(caster, g_compress_passive[i], &level)) {
                rule = i;
                break;
            }
        }
        if (rule < 0) {
            return;
        }
        const char* id = CurrentModuleId(caster);
        ModuleUseEntry* entry = id[0] ? FindModuleUse(caster, id, false) : nullptr;
        if (!entry || entry->uses <= 0 || entry->used >= entry->uses ||
            TextEquals(LockedModuleId(caster), id)) {
            return;
        }
        ++entry->used;
        if (entry->used >= entry->uses) {
            entry->break_pending = true;
        }
        ShowModuleUses(caster, ability, entry->uses - entry->used);
        SetCompressBonus(caster, CompressBonusFor(caster) +
                                     g_compress_damage[rule][level >= 2 ? 1 : 0]);
        InterlockedIncrement(&g_module_upgrade_total);
        if (g_log && InterlockedIncrement(&g_module_use_logs) <= 40) {
            char text[160];
            wsprintfA(text, "module %s: compressed, next attack +%d damage",
                      id[0] ? id : "(none)", CompressBonusFor(caster));
            Log(kOwner, text);
        }
        return;
    }
    if (keywords->module_all_damage) {
        AddModuleAllDamage(caster, keywords->module_all_damage);
    }
    if (keywords->module_lock && caster) {
        const char* id = CurrentModuleId(caster);
        if (id[0]) {
            LockModule(caster, id);
            ModuleUseEntry* entry = FindModuleUse(caster, id, false);
            if (entry) {
                entry->used = 0;
                entry->break_pending = false;
            }
            ShowModuleUses(caster, ability, 0);
            if (keywords->module_lock_upgrade) {
                g_pending_module_v2 = caster;
            }
            if (g_log && InterlockedIncrement(&g_module_lock_logs) <= 20) {
                char text[120];
                wsprintfA(text, "module %s: locked for the battle, infinite uses", id);
                Log(kOwner, text);
            }
        }
        return;
    }
    if (keywords->module_mirror) {
        ArmModuleMirror(caster, keywords->module_mirror);
        LogOnce(&g_logged_module_mirror_armed, kOwner,
                "module_mirror: armed until the next turn start");
    }
    if (keywords->module_dump) {
        ArmModuleDump(caster);
        LogOnce(&g_logged_module_dump_armed, kOwner,
                "module_dump: armed, the next current-module attack fires all its uses");
        return;
    }
    if (keywords->module_restore_current) {
        ModuleUseEntry* current =
            caster ? FindModuleUse(caster, CurrentModuleId(caster), false)
                   : nullptr;
        if (current && current->uses > 0 && current->used > 0) {
            current->used -= 1 + (g_module_bonus_count > 0
                                      ? ModuleBonusFor(caster).restore
                                      : 0);
            if (current->used < 0) {
                current->used = 0;
            }
            current->break_pending = false;
            ShowModuleUses(caster, ability, current->uses - current->used);
            if (g_log && InterlockedIncrement(&g_module_use_logs) <= 40) {
                char text[160];
                wsprintfA(text, "module %s: current module restored 1 use (%d of %d left)",
                          current->id, current->uses - current->used,
                          current->uses);
                Log(kOwner, text);
            }
        }
        return;
    }
    const bool attack = keywords->module_id[0] != 0;
    const char* id = attack ? keywords->module_id : keywords->module_install;
    if (!caster || !id[0]) {
        return;
    }
    if (attack) {
        CountModuleAttack(caster);
        if (keywords->module_spends_install) {
            MarkModuleSpentThisTurn(caster, id);
        }
        if (CompressBonusFor(caster) != 0) {
            SetCompressBonus(caster, 0);
        }
    }
    if (!attack) {
        SetCurrentModule(caster, id);
        if (CurrentModule* current = FindCurrentModule(caster, false)) {
            const void* install_gon = *reinterpret_cast<const void* const*>(
                static_cast<const char*>(ability) + 0x28);
            current->no_upgrades = keywords->module_no_upgrades;
            current->install_id[0] = 0;
            if (install_gon &&
                IsReadableAddress(static_cast<const char*>(install_gon) + 0x88,
                                  sizeof(GameString))) {
                StdStringReadValue(static_cast<const char*>(install_gon) + 0x88,
                                   current->install_id,
                                   sizeof(current->install_id));
            }
        }
    }
    if (attack && TextEquals(LockedModuleId(caster), id)) {
        if (ModuleUseEntry* locked_entry = FindModuleUse(caster, id, false)) {
            locked_entry->used = 0;
            locked_entry->break_pending = false;
        }
        ShowModuleUses(caster, ability, 0);
        return;
    }
    if (keywords->module_uses <= 0) {
        ShowModuleUses(caster, ability, 0);
        return;
    }
    ModuleUseEntry* entry = FindModuleUse(caster, id, true);
    if (!entry) {
        return;
    }
    entry->uses = keywords->module_uses;
    if (g_module_bonus_count > 0) {
        const ModuleBonus bonus = ModuleBonusFor(caster);
        if (bonus.uses != 0) {
            entry->uses += bonus.uses;
            if (entry->uses < bonus.min_uses) {
                entry->uses = bonus.min_uses;
            }
        }
    }
    if (!attack && !keywords->module_half) {
        const void* gon = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(ability) + 0x28);
        if (gon && IsReadableAddress(static_cast<const char*>(gon) + 0x88,
                                     sizeof(GameString))) {
            StdStringReadValue(static_cast<const char*>(gon) + 0x88,
                               entry->install_id, sizeof(entry->install_id));
        }
        entry->has_half = GonNodeType(GonFieldNode(gon, "module_half_swap")) != 0;
        if (entry->halved && entry->has_half) {
            g_pending_module_half_character = caster;
            g_pending_module_half_entry = entry;
        }
    }
    if (attack && entry->used < entry->uses) {
        ++entry->used;
        if (entry->used >= entry->uses) {
            entry->break_pending = true;
        }
    }
    const int left = entry->uses - entry->used;
    ShowModuleUses(caster, ability, left);
    if (g_log && InterlockedIncrement(&g_module_use_logs) <= 40) {
        char text[200];
        wsprintfA(text, "module %s: %s, %d of %d uses left", entry->id,
                  attack ? "used" : "installed", left, entry->uses);
        Log(kOwner, text);
    }
}

void BreakSpentModules(void* character) {
    if (!character) {
        return;
    }
    for (ModuleUseEntry& entry : g_module_uses) {
        if (entry.character != character || !entry.break_pending) {
            continue;
        }
        entry.break_pending = false;
        if (ModuleIsInstalled(character, entry.id)) {
            SetCurrentModule(character, "");
        }
        DispatchDirectStatus(character, "DestroyWeapon", 1, character,
                             nullptr);
        if (g_log && InterlockedIncrement(&g_module_use_logs) <= 40) {
            char text[160];
            wsprintfA(text, "module %s: out of uses, weapon broken", entry.id);
            Log(kOwner, text);
        }
    }
}
