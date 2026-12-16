constexpr int kMaxRandomTextRules = 4;
constexpr int kRandomTextPoolMax = 512;
constexpr int kRandomTextKeySize = 96;
struct RandomTextRule {
    char base_key[kRandomTextKeySize];
    char pool_path[MAX_PATH];
    char (*keys)[kRandomTextKeySize];
    int count;
    bool loaded;
};
RandomTextRule g_random_text_rules[kMaxRandomTextRules] = {};
int g_random_text_count = 0;
SIZE_T g_random_text_min_len = 1000;
SIZE_T g_random_text_max_len = 0;
volatile LONG g_random_text_counter = 0;
volatile LONG g_logged_random_text = 0;

void LoadRandomTextPool(RandomTextRule* rule) {
    rule->loaded = true;
    char path[MAX_PATH + 64];
    if (!BuildSettingsPath(path, sizeof(path), rule->pool_path)) {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        Log(kOwner, "random_text: pool file not found");
        return;
    }
    const DWORD size = GetFileSize(file, nullptr);
    if (size == 0 || size == INVALID_FILE_SIZE || size > 1024u * 1024u) {
        CloseHandle(file);
        return;
    }
    char* text = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size));
    char (*keys)[kRandomTextKeySize] =
        static_cast<char(*)[kRandomTextKeySize]>(HeapAlloc(
            GetProcessHeap(), 0,
            static_cast<SIZE_T>(kRandomTextPoolMax) * kRandomTextKeySize));
    DWORD read = 0;
    if (!text || !keys || !ReadFile(file, text, size, &read, nullptr)) {
        CloseHandle(file);
        if (text) HeapFree(GetProcessHeap(), 0, text);
        if (keys) HeapFree(GetProcessHeap(), 0, keys);
        return;
    }
    CloseHandle(file);
    int count = 0;
    DWORD cursor = 0;
    while (cursor < read && count < kRandomTextPoolMax) {
        const DWORD line_start = cursor;
        bool in_quotes = false;
        while (cursor < read &&
               (in_quotes || (text[cursor] != '\n' && text[cursor] != '\r'))) {
            if (text[cursor] == '"') {
                in_quotes = !in_quotes;
            }
            ++cursor;
        }
        DWORD field_end = line_start;
        while (field_end < cursor && text[field_end] != ',') {
            ++field_end;
        }
        while (cursor < read && (text[cursor] == '\n' || text[cursor] == '\r')) {
            ++cursor;
        }
        const DWORD key_length = field_end - line_start;
        if (key_length == 0 || key_length >= kRandomTextKeySize ||
            (key_length == 3 && text[line_start] == 'K' &&
             text[line_start + 1] == 'E' && text[line_start + 2] == 'Y')) {
            continue;
        }
        MemoryCopyBytes(keys[count], text + line_start, key_length);
        keys[count][key_length] = 0;
        ++count;
    }
    HeapFree(GetProcessHeap(), 0, text);
    rule->keys = keys;
    rule->count = count;
    Log(kOwner, "random_text: loaded a message pool");
}
