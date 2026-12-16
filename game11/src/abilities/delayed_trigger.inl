constexpr std::uint32_t kDelayedTriggerFireRva = 0x80D3B0;
constexpr int kDelayedTriggerAbilityOffset = 0xF0;
constexpr int kDelayedTriggerCounterOffset = 0x19B;
constexpr int kDelayedTriggerDoneOffset = 0x199;
constexpr int kDelayedTriggerClosureStatusOffset = 8;
constexpr int kDelayedTriggerStacksOffset = 0x5C;
constexpr int kDelayedTriggerTickdownOffset = 0x76;
constexpr int kDelayedTriggerSavedTickdownOffset = 0x19C;
constexpr const char* kDelayedTriggerTurnsFieldName = "delayed_trigger_turns";
constexpr unsigned char kExpectedDelayedTriggerFirePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x81,
    0xEC, 0xB0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xF9,
};
using DelayedTriggerFireFn = void(__fastcall*)(void* closure);
DelayedTriggerFireFn g_original_delayed_trigger_fire = nullptr;
volatile LONG g_logged_delayed_trigger_wait = 0;
volatile LONG g_logged_delayed_trigger_fire = 0;

bool ShouldPostponeDelayedTrigger(char* status) {
    if (!status ||
        !IsReadableAddress(status + kDelayedTriggerAbilityOffset,
                           sizeof(void*)) ||
        !IsReadableAddress(status + kDelayedTriggerCounterOffset, 1) ||
        !IsReadableAddress(status + kDelayedTriggerDoneOffset, 1)) {
        return false;
    }
    if (*reinterpret_cast<const unsigned char*>(status +
                                                kDelayedTriggerDoneOffset)) {
        return false;
    }
    unsigned char& counter =
        *reinterpret_cast<unsigned char*>(status + kDelayedTriggerCounterOffset);
    if (counter == 0) {
        const char* ability = *reinterpret_cast<const char* const*>(
            status + kDelayedTriggerAbilityOffset);
        if (!ability || !IsReadableAddress(ability + 0x28, sizeof(void*))) {
            return false;
        }
        const void* gon = *reinterpret_cast<const void* const*>(ability + 0x28);
        int turns = 0;
        if (!gon ||
            !ReadNamedRestrictionDistance(gon, kDelayedTriggerTurnsFieldName,
                                          &turns) ||
            turns <= 1) {
            return false;
        }
        int max_turns = 20;
        ReadGonSignedInt(gon, "delayed_trigger_max_turns", 1, 250, &max_turns);
        if (turns > max_turns) {
            turns = max_turns;
        }
        counter = static_cast<unsigned char>(turns);
    }
    if (counter > 1) {
        --counter;
        if (IsReadableAddress(status + kDelayedTriggerStacksOffset,
                              sizeof(int))) {
            *reinterpret_cast<int*>(status + kDelayedTriggerStacksOffset) += 1;
        }
        if (IsReadableAddress(status + kDelayedTriggerSavedTickdownOffset,
                              1) &&
            IsReadableAddress(status + kDelayedTriggerTickdownOffset, 1)) {
            unsigned char& saved = *reinterpret_cast<unsigned char*>(
                status + kDelayedTriggerSavedTickdownOffset);
            unsigned char& tickdown = *reinterpret_cast<unsigned char*>(
                status + kDelayedTriggerTickdownOffset);
            if (saved == 0) {
                saved = static_cast<unsigned char>(tickdown + 1);
            }
            tickdown = 0;
        }
        LogOnce(&g_logged_delayed_trigger_wait, kOwner,
                "delayed trigger: postponed a delayed ability by one turn");
        return true;
    }
    if (IsReadableAddress(status + kDelayedTriggerSavedTickdownOffset, 1) &&
        IsReadableAddress(status + kDelayedTriggerTickdownOffset, 1)) {
        unsigned char& saved = *reinterpret_cast<unsigned char*>(
            status + kDelayedTriggerSavedTickdownOffset);
        if (saved != 0) {
            *reinterpret_cast<unsigned char*>(
                status + kDelayedTriggerTickdownOffset) =
                static_cast<unsigned char>(saved - 1);
            saved = 0;
        }
    }
    LogOnce(&g_logged_delayed_trigger_fire, kOwner,
            "delayed trigger: firing a multi-turn delayed ability");
    LogOnce(&g_logged_delayed_trigger_fire, kOwner,
            "delayed trigger: firing a multi-turn delayed ability");
    return false;
}

void LaunchBlastOnDelayedFire(void* ability);

void __fastcall Hook_DelayedTriggerFire(void* closure) {
    DelayedTriggerFireFn original = g_original_delayed_trigger_fire;
    if (!original) {
        return;
    }
    if (closure &&
        IsReadableAddress(static_cast<const char*>(closure) +
                              kDelayedTriggerClosureStatusOffset,
                          sizeof(void*))) {
        char* status = *reinterpret_cast<char* const*>(
            static_cast<const char*>(closure) +
            kDelayedTriggerClosureStatusOffset);
        if (ShouldPostponeDelayedTrigger(status)) {
            return;
        }
        if (status && IsReadableAddress(status + kDelayedTriggerAbilityOffset, sizeof(void*)) &&
            IsReadableAddress(status + kDelayedTriggerDoneOffset, 1) &&
            !*reinterpret_cast<const unsigned char*>(status + kDelayedTriggerDoneOffset)) {
            LaunchBlastOnDelayedFire(*reinterpret_cast<void* const*>(status + kDelayedTriggerAbilityOffset));
        }
    }
    original(closure);
}
