constexpr bool kSevenPassiveLocatorOnly = false;

constexpr bool kEnableTaintedTwoAttachmentProbe = false;

BindPassiveHandlerFn g_original_bind_passive_handler = nullptr;
BindPassiveOwnerLookupFn g_original_bind_passive_owner_lookup = nullptr;
volatile LONG g_logged_seven_hook = 0;
volatile LONG g_logged_seven_gate = 0;
volatile LONG g_logged_seven_action = 0;
volatile LONG g_logged_seven_dispatch = 0;
volatile LONG g_logged_seven_passive_hook = 0;
volatile LONG g_logged_seven_locator = 0;
volatile LONG g_attach_debug_calls = 0;
volatile LONG g_bind_passive_probe_active = 0;
void* g_bind_passive_lookup_result = nullptr;
void* g_bind_passive_collection_owner = nullptr;

struct SevenActionFrame {
    void* actor;
    std::int64_t finalized_damage;
    std::int64_t self_health_cost;
    int dispatched_triggers;
};

SevenActionFrame g_seven_action{};
int g_seven_action_depth = 0;

bool FindTaintedTwo(const void* cat_data, int* level_out) {
    return FindPassiveInCatData(cat_data, "TaintedTwo", level_out);
}

bool FindTaintedTwoBinding(const void* owner, int* level_out) {
    return FindPassiveBinding(owner, "TaintedTwo", level_out);
}

void RememberTaintedTwo(void* character) {
    if (!character) {
        return;
    }
    for (int i = 0; i < kMaxTaintedTwoOwners; ++i) {
        if (g_tainted_two_owners[i].character == character) {
            return;
        }
    }
    for (int i = 0; i < kMaxTaintedTwoOwners; ++i) {
        if (!g_tainted_two_owners[i].character) {
            g_tainted_two_owners[i].character = character;
            g_tainted_two_owners[i].level = 1;
            return;
        }
    }
}

int LogTaintedTwoFields(const void* base, SIZE_T bytes, const char* region) {
    if (!base || !region || !IsReadableAddress(base, bytes)) {
        return 0;
    }

    int matches = 0;
    for (SIZE_T offset = 0; offset + sizeof(GameString) <= bytes; offset += 8) {
        const auto* field = static_cast<const char*>(base) + offset;
        if (StdStringEquals(field, "TaintedTwo")) {
            LogRegionOffset(region, offset);
            ++matches;
        }
    }
    return matches;
}

void DumpTaintedTwoStorage(void* character) {
    LogAddress("TaintedTwo owner Character = ", character);
    if (!character || !IsReadableAddress(character, 0x1000)) {
        Log(kSevenOwner,
            "TaintedTwo locator could not safely read the Character object");
        return;
    }

    int matches = LogTaintedTwoFields(character, 0x1000, "Character");

    for (SIZE_T offset = 0; offset + sizeof(void*) <= 0x1000; offset += 8) {
        const void* pointer_field = static_cast<const char*>(character) + offset;
        if (!IsReadableAddress(pointer_field, sizeof(void*))) {
            continue;
        }
        const void* pointed_to = *reinterpret_cast<const void* const*>(pointer_field);
        if (!pointed_to || pointed_to == character) {
            continue;
        }
        const int nested = LogTaintedTwoFields(
            pointed_to, 0xC30, "Character-owned pointed object");
        if (nested > 0) {
            LogOffset("Character pointer field", offset);
            LogAddress("Character pointer target = ", pointed_to);
            matches += nested;
        }
    }

    const void* tactics_container = nullptr;
    const void* tactics_object = nullptr;
    const void* cat_data = nullptr;
    if (IsReadableAddress(static_cast<const char*>(character) +
                              kCharacterTacticsContainerOffset,
                          sizeof(void*))) {
        tactics_container = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(character) + kCharacterTacticsContainerOffset);
    }
    if (tactics_container &&
        IsReadableAddress(static_cast<const char*>(tactics_container) +
                              kCharacterTacticsObjectOffset,
                          sizeof(void*))) {
        tactics_object = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(tactics_container) + kCharacterTacticsObjectOffset);
    }
    if (tactics_object &&
        IsReadableAddress(static_cast<const char*>(tactics_object) +
                              kTacticsObjectCatDataOffset,
                          sizeof(void*))) {
        cat_data = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(tactics_object) + kTacticsObjectCatDataOffset);
    }
    if (tactics_container) {
        LogAddress("Tactics container = ", tactics_container);
        matches += LogTaintedTwoFields(tactics_container, 0x1000,
                                       "Tactics container");
    }
    if (tactics_object) {
        LogAddress("Tactics object = ", tactics_object);
        matches += LogTaintedTwoFields(tactics_object, 0x1000,
                                       "Tactics object");
    }
    if (cat_data) {
        LogAddress("CatData = ", cat_data);
        matches += LogTaintedTwoFields(cat_data, 0xC30, "CatData");
    }

    if (matches == 0) {
        Log(kSevenOwner,
            "TaintedTwo was not found in the bounded Character/pointer/CatData scans");
    } else {
        Log(kSevenOwner,
            "TaintedTwo locator finished; the preceding offsets identify storage candidates");
    }
}

void DumpTaintedTwoBindingCollection(void* collection_owner) {
    if (!collection_owner ||
        !IsReadableAddress(static_cast<const char*>(collection_owner) + 0x420,
                           sizeof(void*) * 3)) {
        Log(kSevenOwner,
            "bind_passive binding collection header was unreadable");
        return;
    }

    const auto* vector = static_cast<const char*>(collection_owner) + 0x420;
    const auto* begin = *reinterpret_cast<const char* const*>(vector);
    const auto* end = *reinterpret_cast<const char* const*>(vector + 8);
    LogAddress("bind_passive binding vector begin = ", begin);
    LogAddress("bind_passive binding vector end = ", end);
    if (!begin || !end) {
        Log(kSevenOwner,
            "bind_passive binding vector had a null begin or end");
        return;
    }

    const std::uintptr_t begin_value = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t end_value = reinterpret_cast<std::uintptr_t>(end);
    if (end_value < begin_value || end_value - begin_value > 0x1000 ||
        !IsReadableAddress(begin, static_cast<SIZE_T>(end_value - begin_value))) {
        Log(kSevenOwner,
            "bind_passive binding vector span was outside the safe range");
        return;
    }

    const SIZE_T span = static_cast<SIZE_T>(end_value - begin_value);
    const SIZE_T record_count = span / 0x30;
    LogOffset("bind_passive stored binding record count", record_count);
    for (SIZE_T record_index = 0; record_index < record_count &&
                                  record_index < 32; ++record_index) {
        const auto* record = begin + record_index * 0x30;
        LogOffset("bind_passive stored binding record", record_index);
        for (SIZE_T field_offset = 0; field_offset < 0x30; field_offset += 8) {
            const auto* field = record + field_offset;
            const std::uintptr_t value =
                *reinterpret_cast<const std::uintptr_t*>(field);
            LogAddress("  stored binding field = ",
                       reinterpret_cast<const void*>(value));
            if (value && StdStringEquals(reinterpret_cast<const void*>(value),
                                         "TaintedTwo")) {
                LogOffset("  TaintedTwo pointer field offset",
                          record_index * 0x30 + field_offset);
            }
        }
    }
}

void* __fastcall Hook_BindPassiveOwnerLookup(void* owner) {
    BindPassiveOwnerLookupFn original = g_original_bind_passive_owner_lookup;
    if (!original) {
        return nullptr;
    }

    void* result = original(owner);
    if (InterlockedCompareExchange(&g_bind_passive_probe_active, 0, 0) != 0 &&
        result && IsReadableAddress(static_cast<const char*>(result) + 0x68,
                                    sizeof(void*))) {
        void* collection_owner = *reinterpret_cast<void* const*>(
            static_cast<const char*>(result) + 0x68);
        g_bind_passive_lookup_result = result;
        g_bind_passive_collection_owner = collection_owner;
        LogAddress("bind_passive owner lookup result = ", result);
        LogAddress("bind_passive binding collection owner = ", collection_owner);
    }
    return result;
}

void ProbeTaintedTwoAfterAttachment(void* character) {
    if (!kEnableTaintedTwoAttachmentProbe || !character) {
        return;
    }
    for (int i = 0; i < kMaxTaintedTwoOwners; ++i) {
        if (g_tainted_two_owners[i].character == character) {
            return;
        }
    }

    return;
    Log(kSevenOwner,
        "found TaintedTwo in the owner CatData during a post-attachment probe");
    RememberTaintedTwo(character);
    DumpTaintedTwoStorage(character);
}

bool ReadBindPassiveArgument(void* arguments, char* out, SIZE_T cap) {
    if (!arguments || !out || cap == 0) {
        return false;
    }
    LogAddress("bind_passive raw arguments = ", arguments);
    if (!IsReadableAddress(arguments, sizeof(void*) * 2)) {
        Log(kSevenOwner, "bind_passive raw argument header was unreadable");
        return false;
    }
    const auto* begin = *reinterpret_cast<const char* const*>(arguments);
    const auto* end = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(arguments) + sizeof(void*));
    LogAddress("bind_passive vector begin = ", begin);
    LogAddress("bind_passive vector end = ", end);
    if (!begin || !end) {
        Log(kSevenOwner, "bind_passive vector had a null begin or end");
        return false;
    }
    const std::uintptr_t begin_value = reinterpret_cast<std::uintptr_t>(begin);
    const std::uintptr_t end_value = reinterpret_cast<std::uintptr_t>(end);
    if (end_value < begin_value || end_value - begin_value > 0x400) {
        Log(kSevenOwner, "bind_passive vector span was outside the expected range");
        return false;
    }
    const SIZE_T byte_span = static_cast<SIZE_T>(end_value - begin_value);
    const SIZE_T count = byte_span / sizeof(GameString);
    const auto* first = begin;
    LogAddress("bind_passive first argument string = ", first);
    if (count < 1 || byte_span % sizeof(GameString) != 0 ||
        !IsReadableAddress(first, sizeof(GameString))) {
        Log(kSevenOwner,
            "bind_passive vector did not contain a readable first string");
        return false;
    }
    if (!StdStringReadValue(first, out, cap)) {
        Log(kSevenOwner, "bind_passive first string was not a readable GameString");
        return false;
    }
    return true;
}

void __fastcall Hook_BindPassiveHandler(void* closure, void* arguments) {
    BindPassiveHandlerFn original = g_original_bind_passive_handler;
    if (!original) {
        return;
    }

    char passive_id[kIdBufSize];
    passive_id[0] = 0;
    const bool readable_id =
        ReadBindPassiveArgument(arguments, passive_id, sizeof(passive_id));
    if (readable_id) {
        LogAttachName("bind_passive command", passive_id);
    } else {
        Log(kSevenOwner,
            "bind_passive handler received an unreadable argument vector");
    }

    g_bind_passive_collection_owner = nullptr;
    g_bind_passive_lookup_result = nullptr;
    InterlockedExchange(&g_bind_passive_probe_active, 1);
    original(closure, arguments);
    InterlockedExchange(&g_bind_passive_probe_active, 0);

    if (readable_id && TextEquals(passive_id, "TaintedTwo")) {
        Log(kSevenOwner,
            "captured TaintedTwo at the bind_passive write-side handler");
        LogAddress("bind_passive closure = ", closure);
        LogAddress("bind_passive arguments = ", arguments);
        if (g_bind_passive_lookup_result) {
            DumpTaintedTwoStorage(g_bind_passive_lookup_result);
        }
        if (g_bind_passive_collection_owner) {
            DumpTaintedTwoBindingCollection(g_bind_passive_collection_owner);
        } else {
            Log(kSevenOwner,
                "bind_passive did not expose a binding collection owner");
        }
        if (IsReadableAddress(arguments, sizeof(void*) * 2)) {
            const auto* begin = *reinterpret_cast<const char* const*>(arguments);
            const auto* end = *reinterpret_cast<const char* const*>(
                static_cast<const char*>(arguments) + sizeof(void*));
            if (begin && end && end >= begin &&
                static_cast<std::uintptr_t>(end - begin) <= 0x400) {
                LogTaintedTwoFields(
                    begin, static_cast<SIZE_T>(end - begin),
                    "bind_passive argument vector");
            }
        }
    }
}

void ObserveTaintedTwoAttachment(const char* overload, void* passive_name,
                                 void* character, int level,
                                 const char* passive_id) {
    if (!passive_id) {
        return;
    }
    const LONG call_number = InterlockedIncrement(&g_attach_debug_calls);
    if (kEnableTaintedTwoAttachmentProbe && call_number <= 64) {
        LogAttachName(overload, passive_id);
    }
    if (!TextEquals(passive_id, "TaintedTwo")) {
        return;
    }
    RememberTaintedTwo(character);
    if (!kEnableTaintedTwoAttachmentProbe) {
        return;
    }

    LogOnce(&g_logged_seven_locator, kSevenOwner,
            "captured TaintedTwo; dumping bounded passive-storage candidates");
    LogAddress("TaintedTwo GameString argument = ", passive_name);
    LogAddress("TaintedTwo Character argument = ", character);
    LogAddress("TaintedTwo level argument = ",
               reinterpret_cast<const void*>(static_cast<std::uintptr_t>(level)));
    DumpTaintedTwoStorage(character);
}

bool IsMagicalDamageType(int damage_type) {
    return damage_type == 2 || damage_type == 3 || damage_type == 5;
}

int AddDamageStacks(int amount, int stacks) {
    if (stacks <= 0) {
        return amount;
    }
    return amount > 0x7fffffff - stacks ? 0x7fffffff : amount + stacks;
}
