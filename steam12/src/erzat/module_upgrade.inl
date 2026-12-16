struct ModuleUpgrade {
    long long weapon_id;
    int damage;
    std::uint32_t elements[2];
    int hits;
    int knockback;
    int aoe;
    int range;
    int targets;
    bool ignore_shield;
    bool cant_miss;
    bool shot_pierce;
    bool shot_targeted;
    int crit;
    bool ignore_immunity;
    bool full_force;
    bool shot_boomerang;
};

struct ModuleUpgradeEntry {
    void* character;
    void* grid;
    char id[32];
    int count;
    ModuleUpgrade upgrades[16];
};
constexpr int kMaxModuleUpgradeEntries = 48;
ModuleUpgradeEntry g_module_upgrades[kMaxModuleUpgradeEntries] = {};
volatile LONG g_module_upgrade_total = 0;
volatile LONG g_module_upgrade_logs = 0;

ModuleUpgradeEntry* FindModuleUpgrades(void* character, const char* id,
                                       bool create) {
    if (!character || !id || !id[0]) {
        return nullptr;
    }
    void* grid = ReadBattleKey(character);
    ModuleUpgradeEntry* free_slot = nullptr;
    for (ModuleUpgradeEntry& entry : g_module_upgrades) {
        if (entry.character == character && TextEquals(entry.id, id)) {
            if (grid && entry.grid && entry.grid != grid) {
                entry.count = 0;
            }
            if (grid) {
                entry.grid = grid;
            }
            return &entry;
        }
        if (!free_slot && (!entry.character ||
                           (grid && entry.grid && entry.grid != grid))) {
            free_slot = &entry;
        }
    }
    if (!create) {
        return nullptr;
    }
    if (!free_slot) {
        free_slot = &g_module_upgrades[0];
    }
    *free_slot = {};
    free_slot->character = character;
    free_slot->grid = grid;
    CopyIdStringInto(free_slot->id, sizeof(free_slot->id), id);
    return free_slot;
}

long long HeldWeaponId(void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<const char*>(character) + 0x88,
                           sizeof(void*))) {
        return -1;
    }
    const char* cat_data = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(character) + 0x88);
    if (!cat_data || !IsReadableAddress(cat_data + 0xAD0, sizeof(long long))) {
        return -1;
    }
    return *reinterpret_cast<const long long*>(cat_data + 0xAD0);
}

void RecordModuleUpgrade(void* ability, void* caster) {
    const char* id = CurrentModuleId(caster);
    ModuleUpgradeEntry* entry = FindModuleUpgrades(caster, id, true);
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!entry || !gon || entry->count >= 16) {
        return;
    }
    int damage = 0;
    if (!ReadNumberField(ability, gon, "module_upgrade_damage", -99, 99, &damage)) {
        damage = 0;
    }
    ModuleUpgrade& upgrade = entry->upgrades[entry->count++];
    upgrade = {};
    upgrade.weapon_id = HeldWeaponId(caster);
    upgrade.damage = damage;
    if (!ReadNumberField(ability, gon, "module_upgrade_hits", -99, 99, &upgrade.hits)) {
        upgrade.hits = 0;
    }
    if (!ReadNumberField(ability, gon, "module_upgrade_knockback", -99, 99,
                          &upgrade.knockback)) {
        upgrade.knockback = 0;
    }
    if (!ReadNumberField(ability, gon, REAT::FieldName(gon, "module_upgrade_max_aoe", "module_upgrade_aoe"), -99, 99, &upgrade.aoe)) {
        upgrade.aoe = 0;
    }
    if (!ReadNumberField(ability, gon, REAT::FieldName(gon, "module_upgrade_max_range", "module_upgrade_range"), -99, 99, &upgrade.range)) {
        upgrade.range = 0;
    }
    if (!ReadNumberField(ability, gon, REAT::FieldName(gon, "module_upgrade_max_targets", "module_upgrade_targets"), -99, 99,
                          &upgrade.targets)) {
        upgrade.targets = 0;
    }
    upgrade.ignore_shield = ReadGonBool(gon, "module_upgrade_ignore_shield", false);
    upgrade.cant_miss = ReadGonBool(gon, "module_upgrade_cant_miss", false);
    upgrade.shot_pierce = ReadGonBool(gon, "module_upgrade_shot_pierce", false);
    upgrade.shot_targeted = ReadGonBool(gon, "module_upgrade_shot_targeted", false);
    if (!ReadNumberField(ability, gon, "module_upgrade_crit", -999, 999, &upgrade.crit)) {
        upgrade.crit = 0;
    }
    upgrade.ignore_immunity = ReadGonBool(gon, "module_upgrade_ignore_immunity", false);
    upgrade.full_force = ReadGonBool(gon, "module_upgrade_full_force", false);
    upgrade.shot_boomerang = ReadGonBool(gon, "module_upgrade_shot_boomerang", false);
    char element_text[96] = {};
    if (ReadGonFieldString(gon, "module_upgrade_elements", element_text,
                           sizeof(element_text))) {
        char* cursor = element_text;
        while (*cursor) {
            while (*cursor == ' ') {
                ++cursor;
            }
            char* word = cursor;
            while (*cursor && *cursor != ' ') {
                ++cursor;
            }
            const bool more = *cursor != 0;
            *cursor = 0;
            const int element = word[0] ? ElementIdFromName(word) : -1;
            if (element >= 0 && element < 64) {
                upgrade.elements[element / 32] |= 1u << (element % 32);
            }
            if (more) {
                ++cursor;
            }
        }
    }
    InterlockedIncrement(&g_module_upgrade_total);
    if (g_log && InterlockedIncrement(&g_module_upgrade_logs) <= 40) {
        char text[200];
        wsprintfA(text, "module %s: upgrade recorded (%d this battle), damage %d, elements %08X%08X, item %d",
                  entry->id, entry->count, damage, upgrade.elements[1],
                  upgrade.elements[0], static_cast<int>(upgrade.weapon_id));
        Log(kOwner, text);
    }
}

struct ModuleAllBonus {
    void* character;
    void* grid;
    int damage;
};
ModuleAllBonus g_module_all_bonus[16] = {};

void AddModuleAllDamage(void* character, int damage) {
    if (!character || damage == 0) {
        return;
    }
    void* grid = ReadBattleKey(character);
    ModuleAllBonus* slot = nullptr;
    for (ModuleAllBonus& entry : g_module_all_bonus) {
        if (entry.character == character) {
            slot = &entry;
            break;
        }
        if (!slot && (!entry.character ||
                      (grid && entry.grid && entry.grid != grid))) {
            slot = &entry;
        }
    }
    if (!slot) {
        slot = &g_module_all_bonus[0];
    }
    if (slot->character != character ||
        (grid && slot->grid && slot->grid != grid)) {
        *slot = {};
        slot->character = character;
    }
    slot->grid = grid;
    slot->damage += damage;
    InterlockedIncrement(&g_module_upgrade_total);
    if (g_log && InterlockedIncrement(&g_module_upgrade_logs) <= 40) {
        char text[120];
        wsprintfA(text, "module all: +%d damage to every module this battle (now %d)",
                  damage, slot->damage);
        Log(kOwner, text);
    }
}
