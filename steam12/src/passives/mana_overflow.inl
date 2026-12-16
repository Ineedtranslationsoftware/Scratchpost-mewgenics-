constexpr int kMaxManaOverflowRules = 4;
char g_mana_overflow_passive[kMaxManaOverflowRules][kIdBufSize] = {};
int g_mana_overflow_all_level[kMaxManaOverflowRules] = {};
int g_mana_overflow_count = 0;
constexpr int kManaPendingVictims = 24;
struct ManaOverflowPending {
    void* caster;
    int half;
    int victim_count;
    void* victims[kManaPendingVictims];
};
ManaOverflowPending g_mana_pending = {};
volatile LONG g_logged_mana_overflow = 0;

volatile LONG g_logged_halve_status = 0;
void SnapshotSpendRecord(const void* ability, void* caster) {
    if (!ability || !caster ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon) {
        return;
    }
    static const char* const kFields[2] = {"spend_record", "spend_record_2"};
    for (int i = 0; i < 2; ++i) {
        char status[kIdBufSize] = {};
        if (ReadGonFieldString(gon, kFields[i], status, sizeof(status)) &&
            status[0]) {
            RecordSpentStatus(caster, status,
                              ReadTrackedStatusStacks(caster, status));
        }
    }
}

void PrepareManaOverflow(const void* ability, void* caster) {
    g_mana_pending.caster = nullptr;
    g_mana_pending.half = 0;
    g_mana_pending.victim_count = 0;
    int rule = -1;
    int level = 1;
    for (int i = 0; i < g_mana_overflow_count; ++i) {
        if (CharacterHasPassive(caster, g_mana_overflow_passive[i], &level)) {
            rule = i;
            break;
        }
    }
    if (rule < 0 || !ability ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    void* cost = GonFieldNode(gon, "cost");
    int mana = 0;
    if (!cost || !ReadGonSignedInt(cost, "mana", 0, 99, &mana) || mana < 2) {
        return;
    }
    void* damage = GonFieldNode(gon, "damage_instance");
    void* effects = damage ? GonFieldNode(damage, "effects") : nullptr;
    if (effects && GonHasField(effects, "ManaGain")) {
        return;
    }
    const int half = mana / 2;
    if (level >= g_mana_overflow_all_level[rule]) {
        int width = 0;
        int height = 0;
        if (!ReadTacticsGridSize(caster, &width, &height) || width <= 0 ||
            width > 64 || height <= 0 || height > 64 ||
            !g_vanilla_character_is_enemy) {
            return;
        }
        void* seen[32] = {};
        int seen_count = 0;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const BoardPosition position = {x, y};
                void* other = FindCharacterAtPosition(caster, position);
                if (!other || other == caster ||
                    g_vanilla_character_is_enemy(caster, other, 0)) {
                    continue;
                }
                bool duplicate = false;
                for (int k = 0; k < seen_count; ++k) {
                    if (seen[k] == other) duplicate = true;
                }
                if (duplicate || seen_count >= 32) {
                    continue;
                }
                seen[seen_count++] = other;
                LogOnce(&g_logged_mana_overflow, kOwner,
                        "mana_overflow: gave an ally half of the spent mana");
                DispatchVanillaEffect(other, "ManaGain", half);
            }
        }
        return;
    }
    g_mana_pending.caster = caster;
    g_mana_pending.half = half;
}

volatile LONG g_logged_halve_entry = 0;
void ApplyHalveStatus(const void* ability, void* caster) {
    LogOnce(&g_logged_halve_entry, kOwner,
            "halve/spend helper reached ApplyHalveStatus");
    if (!ability || !caster ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon) {
        return;
    }
    static const char* const kFields[2] = {"halve_status", "halve_status_2"};
    static const char* const kReadFields[2] = {"halve_status_read",
                                               "halve_status_2_read"};
    for (int i = 0; i < 2; ++i) {
        char status[kIdBufSize] = {};
        if (!ReadGonFieldString(gon, kFields[i], status, sizeof(status)) ||
            !status[0]) {
            continue;
        }
        char read_status[kIdBufSize] = {};
        if (!ReadGonFieldString(gon, kReadFields[i], read_status,
                                sizeof(read_status)) ||
            !read_status[0]) {
            CopyIdStringInto(read_status, sizeof(read_status), status);
        }
        const int tracked = ReadTrackedStatusStacks(caster, read_status);
        const int remove = tracked / 2;
        if (remove <= 0) {
            RecordSpentStatus(caster, status, 0);
            continue;
        }
        LogOnce(&g_logged_halve_status, kOwner,
                "halve_status removed half of a status");
        if (DispatchVanillaEffect(caster, status, -remove)) {
            TrackStatusEffect(caster, read_status, -remove);
        }
        RecordSpentStatus(caster, status, remove);
    }
}
