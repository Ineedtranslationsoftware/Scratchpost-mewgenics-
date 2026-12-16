constexpr std::size_t kCursorModeOffset = 0xC0;
constexpr std::size_t kCursorShownOffset = 0xF8;
constexpr std::size_t kCursorNameOffset = 0xD8;
using CursorFrameFn = void(__fastcall*)(void* cursor);
CursorFrameFn g_original_cursor_frame = nullptr;
HDC g_overlay_dc = nullptr;
bool g_overlay_drawn_early = false;
int g_cursor_state_seen = -1;
volatile LONG g_cursor_state_logs = 0;
volatile LONG g_logged_overlay_early = 0;

void SetCursorPicture(char* cursor, const char* name) {
    char* s = cursor + kCursorNameOffset;
    if (!IsWritableAddress(s, 0x20)) {
        return;
    }
    const std::size_t capacity = *reinterpret_cast<const std::size_t*>(s + 0x18);
    char* text = capacity > 15 ? *reinterpret_cast<char**>(s) : s;
    const std::size_t length = static_cast<std::size_t>(lstrlenA(name));
    if (length > capacity || !text || !IsWritableAddress(text, length + 1)) {
        return;
    }
    MemoryCopyBytes(text, name, length + 1);
    *reinterpret_cast<std::size_t*>(s + 0x10) = length;
}
