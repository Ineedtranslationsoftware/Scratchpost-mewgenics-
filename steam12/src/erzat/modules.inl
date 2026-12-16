constexpr int kMaxCompressRules = 4;
char g_compress_passive[kMaxCompressRules][kIdBufSize] = {};
int g_compress_damage[kMaxCompressRules][2] = {};
int g_compress_count = 0;
struct CompressBonus {
    void* character;
    int damage;
};
CompressBonus g_compress_bonus[16] = {};
constexpr int kMaxModuleBonusRules = 8;
struct ModuleBonusRule {
    char passive[kIdBufSize];
    int uses[2];
    int damage[2];
    int restore[2];
    int min_uses;
    int turn_penalty[2];
};
ModuleBonusRule g_module_bonus_rules[kMaxModuleBonusRules] = {};
int g_module_bonus_count = 0;
struct ModuleBonus {
    int uses;
    int damage;
    int restore;
    int min_uses;
    int turn_penalty;
};

void BuildCompressRules() {
    for (int i = 0; i < g_gimmick_rule_count && g_compress_count < kMaxCompressRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "module_compress")) {
            continue;
        }
        const int n = g_compress_count++;
        CopyRuleText(g_compress_passive[n], kIdBufSize, rule.passive);
        g_compress_damage[n][0] = RuleArgInt(rule.args, "damage1", 1);
        g_compress_damage[n][1] = RuleArgInt(rule.args, "damage2", g_compress_damage[n][0]);
    }
}

int CompressBonusFor(const void* character) {
    for (const CompressBonus& entry : g_compress_bonus) {
        if (character && entry.character == character) {
            return entry.damage;
        }
    }
    return 0;
}

void SetCompressBonus(void* character, int damage) {
    CompressBonus* slot = nullptr;
    for (CompressBonus& entry : g_compress_bonus) {
        if (entry.character == character) {
            slot = &entry;
            break;
        }
        if (!slot && !entry.character) {
            slot = &entry;
        }
    }
    if (!slot) {
        slot = &g_compress_bonus[0];
    }
    slot->character = damage != 0 ? character : nullptr;
    slot->damage = damage;
}

void BuildModuleBonusRules() {
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_module_bonus_count < kMaxModuleBonusRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "module_bonus")) {
            continue;
        }
        ModuleBonusRule& out = g_module_bonus_rules[g_module_bonus_count++];
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        out.uses[0] = RuleArgInt(rule.args, "uses1", 0);
        out.uses[1] = RuleArgInt(rule.args, "uses2", out.uses[0]);
        out.damage[0] = RuleArgInt(rule.args, "damage1", 0);
        out.damage[1] = RuleArgInt(rule.args, "damage2", out.damage[0]);
        out.restore[0] = RuleArgInt(rule.args, "restore1", 0);
        out.restore[1] = RuleArgInt(rule.args, "restore2", out.restore[0]);
        out.min_uses = RuleArgInt(rule.args, "min_uses", 1);
        out.turn_penalty[0] = RuleArgInt(rule.args, "turn_penalty1", 0);
        out.turn_penalty[1] =
            RuleArgInt(rule.args, "turn_penalty2", out.turn_penalty[0]);
    }
}

ModuleBonus ModuleBonusFor(void* character) {
    ModuleBonus total = {0, 0, 0, 1, 0};
    for (int i = 0; character && i < g_module_bonus_count; ++i) {
        int level = 1;
        const ModuleBonusRule& rule = g_module_bonus_rules[i];
        if (!CharacterHasPassive(character, rule.passive, &level)) {
            continue;
        }
        const int tier = level >= 2 ? 1 : 0;
        total.uses += rule.uses[tier];
        total.damage += rule.damage[tier];
        total.restore += rule.restore[tier];
        total.turn_penalty += rule.turn_penalty[tier];
        if (rule.min_uses > total.min_uses) {
            total.min_uses = rule.min_uses;
        }
    }
    return total;
}

struct ModuleUseEntry {
    void* character;
    void* grid;
    char id[32];
    int used;
    int uses;
    bool break_pending;
    char install_id[64];
    bool has_half;
    bool halved;
};
constexpr int kMaxModuleUseEntries = 96;
ModuleUseEntry g_module_uses[kMaxModuleUseEntries] = {};
volatile LONG g_module_use_logs = 0;

ModuleUseEntry* FindModuleUse(void* character, const char* id, bool create) {
    if (!character || !id || !id[0]) {
        return nullptr;
    }
    void* grid = ReadBattleKey(character);
    ModuleUseEntry* free_slot = nullptr;
    for (ModuleUseEntry& entry : g_module_uses) {
        if (entry.character == character && TextEquals(entry.id, id)) {
            if (grid && entry.grid && entry.grid != grid) {
                entry.used = 0;
                entry.break_pending = false;
                entry.halved = false;
            }
            if (grid) {
                entry.grid = grid;
            }
            return &entry;
        }
        if (!free_slot && (!entry.character ||
                           (grid && entry.grid && entry.grid != grid &&
                            !entry.break_pending))) {
            free_slot = &entry;
        }
    }
    if (!create) {
        return nullptr;
    }
    if (!free_slot) {
        free_slot = &g_module_uses[0];
    }
    *free_slot = {};
    free_slot->character = character;
    free_slot->grid = grid;
    CopyIdStringInto(free_slot->id, sizeof(free_slot->id), id);
    return free_slot;
}

void ShowModuleUses(void* caster, const void* ability, int left) {
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    char status[kIdBufSize] = {};
    if (!gon ||
        !ReadGonFieldString(gon, "module_status", status, sizeof(status)) ||
        !status[0]) {
        return;
    }
    if (void* status_node = GonFieldNode(gon, "module_status")) {
        RemoveStatusThroughChain(caster, status_node, status, caster);
    }
    if (left > 0) {
        DispatchStatusThroughChain(caster, status, left, caster);
    }
}

ULONG g_module_restore_seed = 0;
ModuleUseEntry* FindRestorableModule(void* character, bool pick_random) {
    if (!character) {
        return nullptr;
    }
    void* grid = ReadBattleKey(character);
    ModuleUseEntry* found[kMaxModuleUseEntries];
    int count = 0;
    for (ModuleUseEntry& entry : g_module_uses) {
        if (entry.character == character && entry.used > 0 &&
            entry.install_id[0] && grid && entry.grid == grid) {
            found[count++] = &entry;
        }
    }
    if (count == 0) {
        return nullptr;
    }
    if (!pick_random) {
        return found[0];
    }
    if (!g_module_restore_seed) {
        g_module_restore_seed = GetTickCount() | 1;
    }
    g_module_restore_seed = g_module_restore_seed * 1103515245u + 12345u;
    return found[(g_module_restore_seed >> 16) % static_cast<ULONG>(count)];
}

void* g_pending_module_restore = nullptr;
volatile LONG g_logged_module_restore = 0;

void SetCurrentModule(void* character, const char* id);
void SetCurrentModuleNoUpgrades(void* character, bool value);

bool ApplyModuleInstall(void* character, ModuleUseEntry* entry, bool half) {
    if (!character || !entry || !entry->install_id[0] ||
        !g_character_find_ability) {
        return false;
    }
    GameString id;
    if (!InitGameString(&id, entry->install_id)) {
        return false;
    }
    void* ability = g_character_find_ability(character, &id, true);
    FreeGameString(&id);
    if (!ability || !IsReadableAddress(static_cast<const char*>(ability) + 0x28,
                                       sizeof(void*))) {
        return false;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    void* swap = GonFieldNode(gon, half ? "module_half_swap" : "module_swap");
    void* craft = GonFieldNode(gon, half ? "module_half_craft" : "module_craft");
    const int swap_ok = GonNodeHasPool(swap);
    const int craft_ok = GonNodeHasPool(craft);
    if (g_log && InterlockedIncrement(&g_module_use_logs) <= 40) {
        char text[200];
        wsprintfA(text, "module %s: apply %s%s, swap pool %d, craft pool %d",
                  entry->id, entry->install_id, half ? " (halved)" : "",
                  swap_ok, craft_ok);
        Log(kOwner, text);
    }
    if (!swap_ok && !craft_ok) {
        return false;
    }
    if (swap_ok) {
        DispatchEffectNode(character, "SwapWeapon", swap);
    }
    if (craft_ok) {
        DispatchEffectNode(character, "Craft", craft);
    }
    SetCurrentModule(character, entry->id);
    SetCurrentModuleNoUpgrades(character,
                               AbilityKeywords(ability)->module_no_upgrades);
    ShowModuleUses(character, ability, entry->uses - entry->used);
    return true;
}

void RunPendingModuleRestore(void* character) {
    if (!character || g_pending_module_restore != character) {
        return;
    }
    g_pending_module_restore = nullptr;
    ModuleUseEntry* entry = FindRestorableModule(character, true);
    if (!entry) {
        return;
    }
    const int restore_extra =
        g_module_bonus_count > 0 ? ModuleBonusFor(character).restore : 0;
    const int used_before = entry->used;
    entry->used -= 1 + restore_extra;
    if (entry->used < 0) {
        entry->used = 0;
    }
    entry->break_pending = false;
    const bool was_halved = entry->halved;
    entry->halved = true;
    const bool ok = ApplyModuleInstall(character, entry, entry->has_half);
    if (!ok) {
        entry->used = used_before;
        entry->halved = was_halved;
    }
    if (g_log && InterlockedIncrement(&g_module_use_logs) <= 40) {
        char text[200];
        wsprintfA(text, ok ? "module %s: restored 1 use (%d of %d left), reinstalling %s"
                           : "module %s: restore FAILED (%d of %d left), spell %s not found",
                  entry->id, entry->uses - entry->used, entry->uses,
                  entry->install_id);
        Log(kOwner, text);
    }
}

void* g_pending_module_half_character = nullptr;
ModuleUseEntry* g_pending_module_half_entry = nullptr;

void RunPendingModuleHalf(void* character) {
    if (!character || g_pending_module_half_character != character) {
        return;
    }
    ModuleUseEntry* entry = g_pending_module_half_entry;
    g_pending_module_half_character = nullptr;
    g_pending_module_half_entry = nullptr;
    if (!entry || entry->character != character || !entry->has_half) {
        return;
    }
    const bool ok = ApplyModuleInstall(character, entry, true);
    if (g_log && InterlockedIncrement(&g_module_use_logs) <= 40) {
        char text[160];
        wsprintfA(text, ok ? "module %s: halved this battle, installing the halved version"
                           : "module %s: halved version install FAILED",
                  entry->id);
        Log(kOwner, text);
    }
}

struct CurrentModule {
    void* character;
    void* grid;
    char id[32];
    char install_id[64];
    bool no_upgrades;
};
constexpr int kMaxCurrentModules = 32;
CurrentModule g_current_modules[kMaxCurrentModules] = {};

CurrentModule* FindCurrentModule(void* character, bool create) {
    CurrentModule* free_slot = nullptr;
    for (CurrentModule& entry : g_current_modules) {
        if (entry.character == character) {
            return &entry;
        }
        if (!free_slot && !entry.character) {
            free_slot = &entry;
        }
    }
    if (!create) {
        return nullptr;
    }
    if (!free_slot) {
        free_slot = &g_current_modules[0];
    }
    *free_slot = {};
    free_slot->character = character;
    return free_slot;
}

volatile LONG g_module_seen = 0;
void SetCurrentModule(void* character, const char* id) {
    if (!character) {
        return;
    }
    g_module_seen = 1;
    CurrentModule* entry = FindCurrentModule(character, id && id[0]);
    if (!entry) {
        return;
    }
    entry->grid = ReadBattleKey(character);
    if (!TextEquals(entry->id, id ? id : "")) {
        entry->no_upgrades = false;
    }
    CopyIdStringInto(entry->id, sizeof(entry->id), id ? id : "");
}

void SetCurrentModuleNoUpgrades(void* character, bool value) {
    CurrentModule* entry = FindCurrentModule(character, false);
    if (entry) {
        entry->no_upgrades = value;
    }
}

bool ModuleIsInstalled(void* character, const char* id) {
    CurrentModule* entry = FindCurrentModule(character, false);
    if (!entry || !entry->id[0] || !TextEquals(entry->id, id)) {
        return false;
    }
    void* grid = ReadBattleKey(character);
    return !grid || !entry->grid || grid == entry->grid;
}

const char* CurrentModuleId(void* character) {
    CurrentModule* entry = FindCurrentModule(character, false);
    if (!entry || !entry->id[0]) {
        return "";
    }
    void* grid = ReadBattleKey(character);
    if (grid && entry->grid && grid != entry->grid) {
        return "";
    }
    return entry->id;
}
