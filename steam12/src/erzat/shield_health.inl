constexpr int kCharacterShieldOffset = 0x4B4;
struct ShieldCarryEntry {
    void* character;
    int two_con;
    int carry;
    int health;
    int max_health;
    void* grid;
    void* died_grid;
    int last_shield;
    void* carried_grid;
    void* cat_data;
    void* started_character;
    void* died_character;
    void* carried_character;
};
constexpr int kMaxShieldCarryEntries = 32;
ShieldCarryEntry g_shield_carry[kMaxShieldCarryEntries] = {};
volatile LONG g_shield_diag_logs = 0;

void* ShieldUnitCatData(void* character) {
    if (!character || !IsReadableAddress(static_cast<const char*>(character) + 0x88,
                                         sizeof(void*))) {
        return nullptr;
    }
    return *reinterpret_cast<void* const*>(static_cast<const char*>(character) + 0x88);
}

ShieldCarryEntry* MatchShieldEntry(void* character) {
    if (!character) {
        return nullptr;
    }
    void* cat = ShieldUnitCatData(character);
    for (ShieldCarryEntry& entry : g_shield_carry) {
        if (entry.character == character &&
            (!entry.cat_data || entry.cat_data == cat)) {
            return &entry;
        }
    }
    if (!cat) {
        return nullptr;
    }
    for (ShieldCarryEntry& entry : g_shield_carry) {
        if (entry.character && entry.cat_data == cat) {
            entry.character = character;
            return &entry;
        }
    }
    return nullptr;
}

ShieldCarryEntry* FindShieldCarry(void* character) {
    if (ShieldCarryEntry* found = MatchShieldEntry(character)) {
        if (!found->cat_data) {
            found->cat_data = ShieldUnitCatData(character);
        }
        return found;
    }
    ShieldCarryEntry* free_slot = nullptr;
    for (ShieldCarryEntry& entry : g_shield_carry) {
        if (!free_slot && !entry.character) {
            free_slot = &entry;
        }
    }
    if (!free_slot) {
        free_slot = &g_shield_carry[0];
    }
    *free_slot = {};
    free_slot->cat_data = ShieldUnitCatData(character);
    free_slot->character = character;
    free_slot->two_con = 0;
    free_slot->carry = -1;
    free_slot->health = 0;
    free_slot->max_health = 0;
    free_slot->grid = nullptr;
    return free_slot;
}

volatile LONG g_shield_units_known = 0;
volatile LONG g_shield_restore_logs = 0;
volatile LONG g_shield_class_logs = 0;

bool SameShieldBattle(void* grid, void* grid_character, void* character) {
    void* now = ReadBattleKey(character);
    return now && grid == now && grid_character == character;
}

bool HasShieldOnlyPassiveRule();
bool UnitHasShieldOnlyPassive(void* character, bool* carry_over_out);

bool IsShieldOnlyClassUnit(void* character) {
    if (UnitHasShieldOnlyPassive(character, nullptr)) {
        return true;
    }
    void* cat = ShieldUnitCatData(character);
    if (!cat || !IsReadableAddress(static_cast<const char*>(cat) +
                                       kCatDataClassStringOffset,
                                   0x20)) {
        return false;
    }
    const auto* class_string =
        static_cast<const char*>(cat) + kCatDataClassStringOffset;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "shield_only_class") &&
            StdStringEquals(class_string, g_gimmick_rules[i].passive)) {
            return true;
        }
    }
    return false;
}

bool HasShieldOnlyClassRule() {
    if (HasShieldOnlyPassiveRule()) {
        return true;
    }
    static LONG state = 0;
    if (state == 0) {
        LONG found = 1;
        for (int i = 0; i < g_gimmick_rule_count; ++i) {
            if (TextEquals(g_gimmick_rules[i].type, "shield_only_class")) {
                found = 2;
            }
        }
        if (g_gimmick_rule_count > 0) {
            state = found;
        }
        return found == 2;
    }
    return state == 2;
}

bool ShieldUnitIdentityOk(void* character) {
    if (!character || !IsReadableAddress(static_cast<const char*>(character) +
                                             kCharacterFactionOffset,
                                         sizeof(int))) {
        return false;
    }
    const int faction = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterFactionOffset);
    if (faction >= 2) {
        return false;
    }
    return !HasShieldOnlyClassRule() || IsShieldOnlyClassUnit(character);
}

ShieldCarryEntry* ShieldUnitEntry(void* character) {
    if (!ShieldUnitIdentityOk(character)) {
        return nullptr;
    }
    ShieldCarryEntry* entry =
        g_shield_units_known ? MatchShieldEntry(character) : nullptr;
    if (entry && entry->health > 0) {
        return entry;
    }
    if (!HasShieldOnlyClassRule() || !IsShieldOnlyClassUnit(character) ||
        !HealthFieldsReadable(character)) {
        return nullptr;
    }
    const int max_health = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterMaxHealthOffset);
    if (max_health <= 0) {
        return nullptr;
    }
    entry = FindShieldCarry(character);
    if (!entry) {
        return nullptr;
    }
    entry->health = max_health;
    entry->max_health = max_health;
    InterlockedExchange(&g_shield_units_known, 1);
    if (g_log && InterlockedIncrement(&g_shield_class_logs) <= 20) {
        char text[160];
        wsprintfA(text, "shield_health: shield-only class unit found by class, health %d",
                  max_health);
        Log(kOwner, text);
    }
    return entry;
}

void RestoreShieldUnitHealth(void* character, const char* when) {
    if (!character || (!g_shield_units_known && !HasShieldOnlyClassRule())) {
        return;
    }
    ShieldCarryEntry* entry = ShieldUnitEntry(character);
    if (!entry || entry->health <= 0 || !HealthFieldsReadable(character)) {
        return;
    }
    int* current = reinterpret_cast<int*>(static_cast<char*>(character) +
                                          kCharacterCurrentHealthOffset);
    int* maximum = reinterpret_cast<int*>(static_cast<char*>(character) +
                                          kCharacterMaxHealthOffset);
    if (*current > 0 && *maximum > 0) {
        return;
    }
    if (SameShieldBattle(entry->grid, entry->started_character, character)) {
        return;
    }
    const int old_current = *current;
    const int old_maximum = *maximum;
    if (*maximum <= 0) {
        *maximum = entry->max_health;
    }
    if (*current <= 0) {
        *current = entry->health < *maximum ? entry->health : *maximum;
    }
    if (g_log && InterlockedIncrement(&g_shield_restore_logs) <= 20) {
        char text[200];
        wsprintfA(text,
                  "shield_health restore (%s): health %d/%d -> %d/%d",
                  when, old_current, old_maximum, *current, *maximum);
        Log(kOwner, text);
    }
}

void LogShieldDiag(const char* what, void* character, int a, int b) {
    if (!g_log || InterlockedIncrement(&g_shield_diag_logs) > 40) {
        return;
    }
    char text[300];
    const char* base = static_cast<const char*>(character);
    int words[8] = {};
    if (character && IsReadableAddress(base + 0x4A8, sizeof(words))) {
        for (int i = 0; i < 8; ++i) {
            words[i] = *reinterpret_cast<const int*>(base + 0x4A8 + i * 4);
        }
    }
    wsprintfA(text,
              "shield_health diag: %s a=%d b=%d | +4A8..+4C4: %d %d %d %d %d %d %d %d",
              what, a, b, words[0], words[1], words[2], words[3], words[4],
              words[5], words[6], words[7]);
    Log(kOwner, text);
}

int* ShieldField(void* character) {
    if (!character ||
        !IsReadableAddress(static_cast<const char*>(character) +
                               kCharacterShieldOffset,
                           sizeof(int))) {
        return nullptr;
    }
    return reinterpret_cast<int*>(static_cast<char*>(character) +
                                  kCharacterShieldOffset);
}

void LogShieldProbe(void* character) {
    if (!g_log || !character) {
        return;
    }
    const char* base = static_cast<const char*>(character);
    for (int line = 0; line < 4; ++line) {
        const int start = 0x440 + line * 0x40;
        if (!IsReadableAddress(base + start, 0x40)) {
            return;
        }
        int w[16];
        for (int i = 0; i < 16; ++i) {
            w[i] = *reinterpret_cast<const int*>(base + start + i * 4);
        }
        char text[400];
        wsprintfA(text,
                  "shield_health probe +%X: %d %d %d %d %d %d %d %d | %d %d %d %d %d %d %d %d",
                  start, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8],
                  w[9], w[10], w[11], w[12], w[13], w[14], w[15]);
        Log(kOwner, text);
    }
}

volatile LONG g_shield_keep_logs = 0;
void KeepShieldUnitHealth(void* character, const char* when) {
    if (!g_shield_units_known || !ShieldUnitIdentityOk(character)) {
        return;
    }
    ShieldCarryEntry* entry = MatchShieldEntry(character);
    if (!entry || entry->health <= 0 || !HealthFieldsReadable(character)) {
        return;
    }
    int* shield = ShieldField(character);
    if (shield) {
        entry->last_shield = *shield;
    }
    if (!shield || *shield <= 0) {
        return;
    }
    int* current = reinterpret_cast<int*>(static_cast<char*>(character) +
                                          kCharacterCurrentHealthOffset);
    int* maximum = reinterpret_cast<int*>(static_cast<char*>(character) +
                                          kCharacterMaxHealthOffset);
    if (*current > 0 && *maximum > 0) {
        return;
    }
    const int old_current = *current;
    if (*maximum <= 0) {
        *maximum = entry->max_health;
    }
    *current = entry->health < *maximum ? entry->health : *maximum;
    if (g_log && InterlockedIncrement(&g_shield_keep_logs) <= 20) {
        char text[200];
        wsprintfA(text, "shield_health keep (%s): health %d -> %d, shield %d",
                  when, old_current, *current, *shield);
        Log(kOwner, text);
    }
}

volatile LONG g_shield_die_logs = 0;

bool ShieldUnitRefusesDeath(void* character) {
    if (!character || (!g_shield_units_known && !HasShieldOnlyClassRule())) {
        return false;
    }
    ShieldCarryEntry* entry = ShieldUnitEntry(character);
    if (!entry || entry->health <= 0 || !HealthFieldsReadable(character)) {
        return false;
    }
    int* shield = ShieldField(character);
    const bool new_battle =
        !SameShieldBattle(entry->grid, entry->started_character, character);
    const int shield_now = shield ? *shield : 0;
    if (!new_battle && shield_now <= 0) {
        return false;
    }
    int* current = reinterpret_cast<int*>(static_cast<char*>(character) +
                                          kCharacterCurrentHealthOffset);
    int* maximum = reinterpret_cast<int*>(static_cast<char*>(character) +
                                          kCharacterMaxHealthOffset);
    if (*maximum <= 0) {
        *maximum = entry->max_health;
    }
    *current = entry->health < *maximum ? entry->health : *maximum;
    if (g_log && InterlockedIncrement(&g_shield_die_logs) <= 20) {
        char text[200];
        wsprintfA(text, "shield_health: death refused (%s), shield %d, health -> %d",
                  new_battle ? "new battle" : "still has shield", shield_now,
                  *current);
        Log(kOwner, text);
    }
    return true;
}

ShieldCarryEntry* FindTrackedShieldUnit(void* character) {
    if (!character || (!g_shield_units_known && !HasShieldOnlyClassRule())) {
        return nullptr;
    }
    return ShieldUnitEntry(character);
}

volatile LONG g_shield_save_logs = 0;

void CarryShieldUnitShield(void* character, ShieldCarryEntry* entry) {
    if (!entry->grid || (entry->carried_grid == entry->grid &&
                         entry->carried_character == entry->started_character)) {
        return;
    }
    entry->carried_grid = entry->grid;
    entry->carried_character = entry->started_character;
    if (entry->died_grid && entry->died_grid == entry->grid &&
        entry->died_character == entry->started_character) {
        entry->carry = -1;
        return;
    }
    bool passive_carry = true;
    if (UnitHasShieldOnlyPassive(character, &passive_carry) && !passive_carry) {
        entry->carry = -1;
        return;
    }
    int* shield = ShieldField(character);
    int leftover = shield && *shield > 0 ? *shield : entry->last_shield;
    if (leftover < 0) {
        leftover = 0;
    }
    entry->carry = leftover;
    if (g_log && InterlockedIncrement(&g_shield_save_logs) <= 20) {
        char text[200];
        wsprintfA(text, "shield_health carry: leftover %d (now %d, last seen %d); next battle adds its Con",
                  leftover, shield ? *shield : -1, entry->last_shield);
        Log(kOwner, text);
    }
}

void FixShieldUnitSavedHealth(void* character, const char* which) {
    ShieldCarryEntry* entry = FindTrackedShieldUnit(character);
    if (!entry || entry->health <= 0 || !HealthFieldsReadable(character)) {
        return;
    }
    CarryShieldUnitShield(character, entry);
    if (entry->died_grid && entry->died_grid == entry->grid &&
        entry->died_character == entry->started_character) {
        return;
    }
    const char* base = static_cast<const char*>(character);
    if (!IsReadableAddress(base + 0x88, sizeof(void*))) {
        return;
    }
    char* cat_data = *reinterpret_cast<char* const*>(base + 0x88);
    if (!cat_data || !IsWritableAddress(cat_data + kCatDataSavedHealthOffset,
                                        sizeof(int))) {
        return;
    }
    int* saved = reinterpret_cast<int*>(cat_data + kCatDataSavedHealthOffset);
    int* current = reinterpret_cast<int*>(static_cast<char*>(character) +
                                          kCharacterCurrentHealthOffset);
    const int before = *saved;
    if (before > 0 && *current > 0) {
        return;
    }
    *saved = entry->health;
    *current = entry->health;
    if (g_log && InterlockedIncrement(&g_shield_save_logs) <= 20) {
        char text[200];
        wsprintfA(text, "shield_health save fix (%s): saved health %d -> %d",
                  which, before, *saved);
        Log(kOwner, text);
    }
}

void ShieldHealthStart(void* character) {
    int* shield = ShieldField(character);
    ShieldCarryEntry* entry = FindShieldCarry(character);
    if (!shield || !entry || !HealthFieldsReadable(character)) {
        return;
    }
    ApplyRestoreHealth(character);
    RestoreShieldUnitHealth(character, "battle start");
    const int max_health = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterMaxHealthOffset);
    const int health = *reinterpret_cast<const int*>(
        static_cast<const char*>(character) + kCharacterCurrentHealthOffset);
    if (health > 0 && max_health > 0) {
        entry->health = health;
        entry->max_health = max_health;
        InterlockedExchange(&g_shield_units_known, 1);
    }
    entry->grid = ReadBattleKey(character);
    entry->started_character = character;
    const int con = max_health > 0 ? max_health / 4 : 0;
    entry->two_con = 2 * con;
    const int amount = entry->carry >= 0 ? entry->carry + con : 3 * con;
    LogShieldDiag("start (a=con, b=shield given)", character, con, amount);
    if (amount <= 0) {
        LogShieldDiag("no shield to give, health left alone", character, con,
                      amount);
        return;
    }
    *shield = amount;
    entry->last_shield = amount;
    LogShieldDiag("start done", character, con, *shield);
}

void ShieldHealthEnd(void* character) {
    int* shield = ShieldField(character);
    ShieldCarryEntry* entry = FindShieldCarry(character);
    if (!shield || !entry) {
        return;
    }
    const int leftover = *shield > 0 ? *shield : 0;
    entry->carry = leftover;
    LogShieldDiag("end (a=leftover, b=carried to next battle)", character,
                  leftover, entry->carry);
    ApplyRestoreHealth(character);
    entry->grid = nullptr;
    RestoreShieldUnitHealth(character, "battle end");
}
