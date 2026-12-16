constexpr const char* kOwner = "Scratchpost";
constexpr const char* kSculptureOwner = "Scratchpost.Sculpture";
constexpr const char* kSevenOwner = "Scratchpost.TaintedTwo";
constexpr const char* kSuperstateOwner = "Scratchpost.Superstate";
constexpr const char* kWeepingAngelOwner = "Scratchpost.WeepingAngel";
MewjectorApi::LogFn g_log = nullptr;
volatile LONG g_superstate_outcome_logs = 0;

void Log(const char* owner, const char* message) {
    if (g_log) {
        g_log(owner, message);
    }
}

void LogOnce(volatile LONG* flag, const char* owner, const char* message) {
    if (g_log && InterlockedCompareExchange(flag, 1, 0) == 0) {
        g_log(owner, message);
    }
}

void LogSuperstateOutcome(const char* message) {
    if (g_log && InterlockedIncrement(&g_superstate_outcome_logs) <= 16) {
        g_log(kSuperstateOwner, message);
    }
}

SIZE_T AppendText(char* out, SIZE_T position, SIZE_T cap, const char* text) {
    if (!out || !text || position >= cap) {
        return position;
    }
    while (text[0] && position + 1 < cap) {
        out[position++] = *text++;
    }
    out[position] = 0;
    return position;
}

SIZE_T AppendHex(char* out, SIZE_T position, SIZE_T cap,
                 std::uintptr_t value) {
    static const char kHex[] = "0123456789ABCDEF";
    position = AppendText(out, position, cap, "0x");
    for (int shift = static_cast<int>(sizeof(value) * 8) - 4;
         shift >= 0 && position + 1 < cap; shift -= 4) {
        out[position++] = kHex[(value >> shift) & 0x0F];
    }
    if (position < cap) {
        out[position] = 0;
    }
    return position;
}

void LogAddress(const char* prefix, const void* address) {
    char message[160];
    message[0] = 0;
    SIZE_T position = AppendText(message, 0, sizeof(message), prefix);
    position = AppendHex(message, position, sizeof(message),
                         reinterpret_cast<std::uintptr_t>(address));
    Log(kSevenOwner, message);
}

void LogOffset(const char* prefix, SIZE_T offset) {
    char message[160];
    message[0] = 0;
    SIZE_T position = AppendText(message, 0, sizeof(message), prefix);
    position = AppendText(message, position, sizeof(message), " + ");
    AppendHex(message, position, sizeof(message), offset);
    Log(kSevenOwner, message);
}

void LogRegionOffset(const char* region, SIZE_T offset) {
    char message[160];
    message[0] = 0;
    SIZE_T position = AppendText(message, 0, sizeof(message), region);
    position = AppendText(message, position, sizeof(message), " + ");
    position = AppendHex(message, position, sizeof(message), offset);
    position = AppendText(message, position, sizeof(message),
                          " contains TaintedTwo");
    Log(kSevenOwner, message);
}

void LogAttachName(const char* overload, const char* passive_id) {
    char message[192];
    message[0] = 0;
    SIZE_T position = AppendText(message, 0, sizeof(message),
                                  "passive attach ");
    position = AppendText(message, position, sizeof(message), overload);
    position = AppendText(message, position, sizeof(message), ": ");
    position = AppendText(message, position, sizeof(message), passive_id);
    Log(kSevenOwner, message);
}
