constexpr int kCharacterFactionFieldCount = 3;

struct ControlMarkEntry {
    void* unit;
    void* battle;
    char owner[48];
};
struct ControlledEntry {
    void* unit;
    void* battle;
    void* owner;
    int faction[kCharacterFactionFieldCount];
};
constexpr int kMaxControlMarks = 32;
ControlMarkEntry g_control_marks[kMaxControlMarks] = {};
ControlledEntry g_controlled[kMaxControlMarks] = {};
bool EscrybaUnitIsControlled(void* unit) {
    void* battle = ReadBattleKey(unit);
    for (const ControlledEntry& entry : g_controlled) {
        if (entry.unit == unit && entry.battle == battle && battle) return true;
    }
    return false;
}
bool g_control_any = false;
volatile LONG g_control_logs = 0;

bool ReadFactionFields(void* unit, int* out) {
    const char* at = static_cast<const char*>(unit) + kCharacterFactionOffset;
    if (!IsReadableAddress(at, sizeof(int) * kCharacterFactionFieldCount)) {
        return false;
    }
    for (int i = 0; i < kCharacterFactionFieldCount; ++i) {
        out[i] = reinterpret_cast<const int*>(at)[i];
    }
    return true;
}

void WriteFactionFields(void* unit, const int* values) {
    char* at = static_cast<char*>(unit) + kCharacterFactionOffset;
    if (!IsWritableAddress(at, sizeof(int) * kCharacterFactionFieldCount)) {
        return;
    }
    for (int i = 0; i < kCharacterFactionFieldCount; ++i) {
        reinterpret_cast<int*>(at)[i] = values[i];
    }
}

const char* ControlMarkOwnerOf(const void* damage_instance) {
    if (!damage_instance || !IsReadableAddress(damage_instance, kDamageInstanceBytes)) {
        return nullptr;
    }
    void* ability = *reinterpret_cast<void* const*>(static_cast<const unsigned char*>(damage_instance) +
                                                    kDamageInstanceAbilityOffset);
    if (!ability || !IsReadableAddress(ability, 0x30)) {
        return nullptr;
    }
    const AbilityKeywordInfo* k = AbilityKeywords(ability);
    return k->control_mark[0] ? k->control_mark : nullptr;
}

void ControlMarkAfterHit(void* character, const char* owner_tag, int before) {
    if (!character || !owner_tag || ReadHealthPlusShield(character) >= before || UnitIsDead(character)) {
        return;
    }
    void* battle = ReadBattleKey(character);
    ControlMarkEntry* free_slot = nullptr;
    for (ControlMarkEntry& mark : g_control_marks) {
        if (mark.unit == character && mark.battle == battle && TextEquals(mark.owner, owner_tag)) {
            return;
        }
        if (!free_slot && (!mark.unit || mark.battle != battle)) {
            free_slot = &mark;
        }
    }
    if (!free_slot) {
        return;
    }
    free_slot->unit = character;
    free_slot->battle = battle;
    CopyRuleText(free_slot->owner, sizeof(free_slot->owner), owner_tag);
    g_control_any = true;
    if (g_log && InterlockedIncrement(&g_control_logs) <= 40) {
        Log(kOwner, "control_mark: a unit was marked for its controller's next turn");
    }
}

void RestoreControlled(void* owner, void* battle) {
    for (ControlledEntry& entry : g_controlled) {
        if (!entry.unit) {
            continue;
        }
        if (owner ? entry.owner != owner
                  : entry.battle == battle && !UnitIsDead(entry.owner) &&
                        FollowUpCharacterAlive(entry.owner)) {
            continue;
        }
        if (ReadBattleKey(entry.unit) == entry.battle) {
            WriteFactionFields(entry.unit, entry.faction);
        }
        entry = {};
        if (g_log && InterlockedIncrement(&g_control_logs) <= 40) {
            Log(kOwner, "control_mark: a controlled unit went back to its side");
        }
    }
}

int LivingCatsOnSide(void* reference, int faction, void* const* skip, int skip_count) {
    void* units[64];
    const int count = CollectBoardUnits(reference, units, 64);
    int living = 0;
    for (int i = 0; i < count; ++i) {
        int fields[kCharacterFactionFieldCount] = {};
        bool skipped = false;
        for (int s = 0; s < skip_count; ++s) {
            skipped = skipped || skip[s] == units[i];
        }
        if (!skipped && !UnitIsDead(units[i]) && FollowUpCharacterAlive(units[i]) &&
            CharacterHasCatData(units[i]) && ReadFactionFields(units[i], fields) &&
            fields[0] == faction) {
            ++living;
        }
    }
    return living;
}

void ControlMarkTurnBegin(void* character) {
    if (!g_control_any || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    RestoreControlled(nullptr, battle);
    int owner_side[kCharacterFactionFieldCount] = {};
    void* taken[kMaxControlMarks];
    int taken_count = 0;
    for (ControlMarkEntry& mark : g_control_marks) {
        if (!mark.unit) {
            continue;
        }
        if (mark.battle != ReadBattleKey(mark.unit)) {
            mark = {};
            continue;
        }
        if (!UnitHasRingTag(character, mark.owner)) {
            continue;
        }
        void* unit = mark.unit;
        mark = {};
        if (UnitIsDead(unit) || !FollowUpCharacterAlive(unit) || ReadBattleKey(unit) != battle) {
            continue;
        }
        taken[taken_count++] = unit;
    }
    if (taken_count == 0 || !ReadFactionFields(character, owner_side)) {
        return;
    }
    int side[kCharacterFactionFieldCount] = {};
    if (!ReadFactionFields(taken[0], side) ||
        LivingCatsOnSide(taken[0], side[0], taken, taken_count) == 0) {
        Log(kOwner, "control_mark: no other cat left on that side, no control this turn");
        return;
    }
    for (int i = 0; i < taken_count; ++i) {
        for (ControlledEntry& entry : g_controlled) {
            if (entry.unit) {
                continue;
            }
            if (!ReadFactionFields(taken[i], entry.faction)) {
                break;
            }
            entry.unit = taken[i];
            entry.battle = battle;
            entry.owner = character;
            WriteFactionFields(taken[i], owner_side);
            break;
        }
    }
    if (g_log && InterlockedIncrement(&g_control_logs) <= 40) {
        char text[96];
        wsprintfA(text, "control_mark: %d unit(s) controlled this turn", taken_count);
        Log(kOwner, text);
    }
}

void ControlMarkTurnEnd(void* character) {
    if (g_control_any && character) {
        RestoreControlled(character, nullptr);
    }
}

void ControlMarkBeforeDie(void* character) {
    if (!g_control_any || !character) {
        return;
    }
    void* battle = ReadBattleKey(character);
    void* skip[kMaxControlMarks + 1];
    int skip_count = 0;
    int side = -1;
    for (ControlledEntry& entry : g_controlled) {
        if (!entry.unit || entry.battle != battle) {
            continue;
        }
        if (entry.unit == character) {
            side = entry.faction[0];
            WriteFactionFields(entry.unit, entry.faction);
            entry = {};
            if (g_log && InterlockedIncrement(&g_control_logs) <= 40) {
                Log(kOwner, "control_mark: a controlled unit is dying, it went back to its side first");
            }
            continue;
        }
        skip[skip_count++] = entry.unit;
    }
    int fields[kCharacterFactionFieldCount] = {};
    if (side < 0) {
        if (!ReadFactionFields(character, fields)) {
            return;
        }
        side = fields[0];
    }
    bool from_side = false;
    for (const ControlledEntry& entry : g_controlled) {
        from_side = from_side || (entry.unit && entry.battle == battle && entry.faction[0] == side);
    }
    if (!from_side) {
        return;
    }
    skip[skip_count++] = character;
    if (LivingCatsOnSide(character, side, skip, skip_count) > 0) {
        return;
    }
    for (ControlledEntry& entry : g_controlled) {
        if (!entry.unit || entry.battle != battle || entry.faction[0] != side) {
            continue;
        }
        if (ReadBattleKey(entry.unit) == entry.battle) {
            WriteFactionFields(entry.unit, entry.faction);
        }
        entry = {};
    }
    Log(kOwner, "control_mark: the last free cat of a side is dying, its controlled units went back first");
}
