struct StandDeathSave {
    void* owner;
    std::uint64_t generation;
    const void* node;
};
constexpr int kMaxStandDeathSaves = 16;
StandDeathSave g_stand_death_saves[kMaxStandDeathSaves] = {};
int g_stand_death_save_next = 0;

const void* StandDeathSaveNode(const StandOverlay& s) {
    static char owned[kStandStorePieces + kInheritedSlots][kIdBufSize];
    const int n = StandOwnerPowerPassives(ShieldUnitCatData(StandPieceOwner(s)), g_stand_overlay_rules[s.rule].pieces,
                                          g_stand_overlay_rules[s.rule].powers, owned,
                                          kStandStorePieces + kInheritedSlots);
    const void* found = nullptr;
    for (int i = 0; i < n; ++i) {
        const void* power = GonFieldNode(StandPassiveDefinition(owned[i]), "stand_power");
        void* save = GonNodeType(power) == 3 ? GonFieldNode(power, "death_save") : nullptr;
        if (GonNodeType(save) == 3) {
            found = save;
        }
    }
    return found;
}

void RunStandDeathSave(std::uintptr_t payload) {
    if (payload >= static_cast<std::uintptr_t>(kMaxStandDeathSaves)) {
        return;
    }
    const StandDeathSave& d = g_stand_death_saves[payload];
    if (d.owner && d.node && CharacterGenerationIs(d.owner, d.generation)) {
        DispatchEffectNode(d.owner, "ForceUseAbility", const_cast<void*>(d.node));
    }
}

bool StandDeathSaveRefuses(void* character) {
    if (!character || UnitIsDead(character)) {
        return false;
    }
    StandOverlay* s = FindStandOverlay(character);
    if (!s || s->piece_owner != s->owner) {
        return false;
    }
    std::uint64_t generation = 0;
    if (!ReadCharacterGeneration(character, &generation)) {
        return false;
    }
    for (const StandDeathSave& d : g_stand_death_saves) {
        if (d.owner == character && d.generation == generation) {
            return false;
        }
    }
    const void* node = StandDeathSaveNode(*s);
    int* current = reinterpret_cast<int*>(static_cast<char*>(character) + kCharacterCurrentHealthOffset);
    if (!node || !IsWritableAddress(current, sizeof(int))) {
        return false;
    }
    const int slot = g_stand_death_save_next;
    g_stand_death_save_next = (slot + 1) % kMaxStandDeathSaves;
    g_stand_death_saves[slot] = {character, generation, node};
    *current = 1;
    if (!QueueGameCallback(character, &RunStandDeathSave, static_cast<std::uintptr_t>(slot))) {
        RunStandDeathSave(static_cast<std::uintptr_t>(slot));
    }
    return true;
}
