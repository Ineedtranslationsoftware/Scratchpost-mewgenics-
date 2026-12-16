constexpr std::uint32_t kTurnQueueCallbackRva = 0x8E3A20;
constexpr unsigned char kExpectedTurnQueueCallbackPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x55, 0x56, 0x57, 0x48, 0x8D, 0x6C,
};
using TurnQueueCallbackFn = void(__fastcall*)(void* manager, void* function);
TurnQueueCallbackFn g_turn_queue_callback = nullptr;
using QueuedCallbackRun = void (*)(std::uintptr_t payload);
struct QueuedCallback {
    void* const* vtable;
    QueuedCallbackRun run;
    std::uintptr_t payload;
};
const unsigned char g_queued_callback_type[16] = {};

void* __fastcall QueuedCallbackCopy(QueuedCallback* self, void* where) {
    MemoryCopyBytes(where, self, sizeof(QueuedCallback));
    return where;
}

void __fastcall QueuedCallbackCall(QueuedCallback* self) {
    if (self && self->run) {
        self->run(self->payload);
    }
}

const void* __fastcall QueuedCallbackType(QueuedCallback*) {
    return g_queued_callback_type;
}

void __fastcall QueuedCallbackDelete(QueuedCallback*, bool) {}

const void* __fastcall QueuedCallbackGet(QueuedCallback* self) {
    return &self->run;
}

void* const g_queued_callback_vtable[6] = {
    reinterpret_cast<void*>(&QueuedCallbackCopy),
    reinterpret_cast<void*>(&QueuedCallbackCopy),
    reinterpret_cast<void*>(&QueuedCallbackCall),
    reinterpret_cast<void*>(&QueuedCallbackType),
    reinterpret_cast<void*>(&QueuedCallbackDelete),
    reinterpret_cast<void*>(&QueuedCallbackGet),
};

bool QueueGameCallback(void* character, QueuedCallbackRun run,
                       std::uintptr_t payload) {
    if (!g_turn_queue_callback || !g_turn_manager_getter || !character || !run) {
        return false;
    }
    void* manager = g_turn_manager_getter(character);
    if (!manager) {
        return false;
    }
    alignas(16) unsigned char function[0x40] = {};
    auto* callback = reinterpret_cast<QueuedCallback*>(function);
    callback->vtable = g_queued_callback_vtable;
    callback->run = run;
    callback->payload = payload;
    *reinterpret_cast<void**>(function + 0x38) = function;
    g_turn_queue_callback(manager, function);
    return true;
}
