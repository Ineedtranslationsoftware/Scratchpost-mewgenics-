constexpr int kConsoleMaxLines = 64;
constexpr int kConsoleLineLength = 72;
constexpr int kConsoleRiseMs = 90;
constexpr int kConsoleLineMs = 55;
constexpr int kConsoleHoldMs = 900;
constexpr int kConsoleFadeMs = 450;

struct ConsoleScreenState {
    ULONGLONG start;
    int count;
    char lines[kConsoleMaxLines][kConsoleLineLength];
};
ConsoleScreenState g_console = {};

void StartConsoleScreen(const char* file) {
    char path[MAX_PATH + 64];
    if (!BuildConfigPath(path, sizeof(path), file)) {
        return;
    }
    HANDLE handle = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        Log(kOwner, "console screen: text file missing");
        return;
    }
    char buf[kConsoleMaxLines * kConsoleLineLength];
    DWORD read = 0;
    const BOOL ok = ReadFile(handle, buf, sizeof(buf), &read, nullptr);
    CloseHandle(handle);
    if (!ok) {
        return;
    }
    int count = 0;
    int length = 0;
    for (DWORD i = 0; i < read && count < kConsoleMaxLines; ++i) {
        const char ch = buf[i];
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            g_console.lines[count++][length] = 0;
            length = 0;
            continue;
        }
        if (length < kConsoleLineLength - 1) {
            g_console.lines[count][length++] = ch;
        }
    }
    if (length > 0 && count < kConsoleMaxLines) {
        g_console.lines[count++][length] = 0;
    }
    g_console.count = count;
    g_console.start = count > 0 ? GetTickCount64() : 0;
    Log(kOwner, "console screen: shown");
}

int ConsoleTextEndMs() {
    return kConsoleRiseMs + g_console.count * kConsoleLineMs + kConsoleHoldMs;
}

bool ConsoleScreenVisible() {
    if (!g_console.start) {
        return false;
    }
    if (GetTickCount64() - g_console.start >=
        static_cast<ULONGLONG>(ConsoleTextEndMs() + kConsoleFadeMs)) {
        g_console.start = 0;
        return false;
    }
    return true;
}

void DrawConsoleScreen(int width, int height) {
    const int t = static_cast<int>(GetTickCount64() - g_console.start);
    const int text_end = ConsoleTextEndMs();
    float a = 1.0f;
    if (t < kConsoleRiseMs) {
        a = static_cast<float>(t) / kConsoleRiseMs;
    } else if (t >= text_end) {
        a = 1.0f - static_cast<float>(t - text_end) / kConsoleFadeMs;
    }
    if (a < 0.0f) {
        a = 0.0f;
    }
    if (BeginShaderLayer(width, height)) {
        const OverlayColor black = {0.0f, 0.0f, 0.0f, a};
        GradientRect(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), black,
                     black, black, black);
        EndShaderLayer();
    }
    if (t < kConsoleRiseMs || t >= text_end) {
        return;
    }
    const int u = height / 220 > 1 ? height / 220 : 1;
    const int line_h = 10 * u;
    const int margin = 6 * u;
    const int fit = (height - 2 * margin) / line_h > 1 ? (height - 2 * margin) / line_h : 1;
    int shown = (t - kConsoleRiseMs) / kConsoleLineMs + 1;
    if (shown > g_console.count) {
        shown = g_console.count;
    }
    const int first = shown > fit ? shown - fit : 0;
    for (int i = first; i < shown; ++i) {
        const char* line = g_console.lines[i];
        const bool red = line[0] == '!';
        const int y = margin + (i - first) * line_h;
        if (red) {
            PanelTextPass(height, margin, y, u, line + 1, 0.80f, 0.14f, 0.13f);
        } else {
            PanelTextPass(height, margin, y, u, line, 0.86f, 0.85f, 0.78f);
        }
    }
}
