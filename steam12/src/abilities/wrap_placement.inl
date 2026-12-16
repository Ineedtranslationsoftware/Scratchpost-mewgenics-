volatile LONG g_wrap_placement_logs = 0;

void LogWrapPlacement(const void* object, const void* owner_character,
                      const void* owner,
                      std::uint64_t raw_owner_position,
                      std::uint64_t related_owner_position,
                      std::uint64_t related_owner_position_2,
                      std::uint64_t related_owner_position_3,
                      std::uint64_t incoming, std::uint64_t adjusted) {
    if (!g_log || InterlockedIncrement(&g_wrap_placement_logs) > 16) {
        return;
    }
    char message[256];
    message[0] = 0;
    SIZE_T position = AppendText(message, 0, sizeof(message),
                                  "Wrap placement object=");
    position = AppendHex(message, position, sizeof(message),
                         reinterpret_cast<std::uintptr_t>(object));
    position = AppendText(message, position, sizeof(message),
                          " owner_character=");
    position = AppendHex(message, position, sizeof(message),
                         reinterpret_cast<std::uintptr_t>(owner_character));
    position = AppendText(message, position, sizeof(message), " owner=");
    position = AppendHex(message, position, sizeof(message),
                         reinterpret_cast<std::uintptr_t>(owner));
    position = AppendText(message, position, sizeof(message),
                          " raw_position=");
    position = AppendHex(message, position, sizeof(message),
                         raw_owner_position);
    position = AppendText(message, position, sizeof(message),
                          " related_position=");
    position = AppendHex(message, position, sizeof(message),
                         related_owner_position);
    position = AppendText(message, position, sizeof(message),
                          " related2=");
    position = AppendHex(message, position, sizeof(message),
                         related_owner_position_2);
    position = AppendText(message, position, sizeof(message),
                          " related3=");
    position = AppendHex(message, position, sizeof(message),
                         related_owner_position_3);
    position = AppendText(message, position, sizeof(message), " incoming=");
    position = AppendHex(message, position, sizeof(message), incoming);
    position = AppendText(message, position, sizeof(message), " adjusted=");
    AppendHex(message, position, sizeof(message), adjusted);
    Log(kOwner, message);
}
