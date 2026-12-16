struct TestPanel {
    bool ready;
    bool failed;
    bool drawn;
    HWND window;
    WNDPROC previous_proc;
};
TestPanel g_test_panel = {};

void BuildTestPanelRules() {}

bool ConfigMenuEnabled();
bool ConfigMenuIsOpen();
void ConfigMenuToggle();
void ConfigMenuWindow();

bool PlaytestCapturesTab() {
    return ConfigMenuIsOpen();
}

bool TestPanelWantsMouse() {
    const TestPanel& t = g_test_panel;
    return ConfigMenuIsOpen() && t.ready && ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureMouse;
}

LRESULT CALLBACK TestPanelWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    TestPanel& t = g_test_panel;
    const bool camera_drag = g_house_camera.capture != nullptr;
    if (camera_drag && HouseCameraInput(window, message, w, l)) {
        return 0;
    }
    if (ConfigMenuEnabled() && message == WM_KEYDOWN && static_cast<int>(w) == g_key_settings_menu &&
        !(l & (1 << 30))) {
        ConfigMenuToggle();
        return 0;
    }
    if (ConfigMenuIsOpen() && t.ready && ImGui::GetCurrentContext()) {
        ImGui_ImplWin32_WndProcHandler(window, message, w, l);
        const ImGuiIO& io = ImGui::GetIO();
        const bool mouse = message >= WM_MOUSEFIRST && message <= WM_MOUSELAST;
        const bool keys = (message >= WM_KEYFIRST && message <= WM_KEYLAST) || message == WM_CHAR;
        if ((mouse && io.WantCaptureMouse) || (keys && io.WantCaptureKeyboard)) {
            return 0;
        }
    }
    if (!camera_drag && HouseCameraInput(window, message, w, l)) {
        return 0;
    }
    return CallWindowProcW(t.previous_proc, window, message, w, l);
}

const char* TestPanelGlsl() {
    using GetIntegervFn = void(WINAPI*)(unsigned int, int*);
    HMODULE gl = GetModuleHandleA("opengl32.dll");
    auto get = gl ? reinterpret_cast<GetIntegervFn>(GetProcAddress(gl, "glGetIntegerv")) : nullptr;
    int major = 0, mask = 0;
    if (get) {
        get(0x821B, &major);
        get(0x9126, &mask);
    }
    return (mask & 1) ? "#version 150" : "#version 130";
}

void TestPanelFrame(HDC dc) {
    TestPanel& t = g_test_panel;
    const bool config_avail = ConfigMenuEnabled();
    if ((!g_house_rooms.ready && !config_avail) || t.failed || t.drawn || !dc) {
        return;
    }
    t.drawn = true;
    HWND window = WindowFromDC(dc);
    if (!window) {
        return;
    }
    if (!t.previous_proc) {
        t.window = window;
        t.previous_proc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&TestPanelWndProc)));
        Log(kOwner, "ui host / config menu: WndProc ready");
    }
    const bool config_open = ConfigMenuIsOpen();
    const ULONGLONG now_shift = GetTickCount64();
    const bool show_shift = g_setting_house_enabled && g_setting_enable_wip && g_shift_toasts && now_shift < g_shift_until;
    if (!config_open && !show_shift) {
        return;
    }
    if (!t.ready) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        io.FontGlobalScale = 1.35f;
        ImGui::StyleColorsDark();
        const char* glsl = TestPanelGlsl();
        if (!ImGui_ImplWin32_Init(window) || !ImGui_ImplOpenGL3_Init(glsl)) {
            Log(kOwner, "ui host: ImGui could not start; off");
            t.failed = true;
            return;
        }
        t.ready = true;
        char text[80];
        wsprintfA(text, "ui host: ImGui %s started (%s)", IMGUI_VERSION, glsl);
        Log(kOwner, text);
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    if (show_shift) {
        auto* draw = ImGui::GetForegroundDrawList();
        const int alpha = int((std::min)(1.0f, float(g_shift_until - now_shift) / 500.0f) * 255);
        const ImVec2 size = ImGui::CalcTextSize(g_shift_text);
        draw->AddRectFilled(ImVec2(16, 16), ImVec2(40 + size.x, 36 + size.y), IM_COL32(24, 18, 16, alpha), 6);
        draw->AddText(ImVec2(28, 26), IM_COL32(255, 244, 211, alpha), g_shift_text);
    }
    if (config_open) ConfigMenuWindow();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void TestPanelFrameEnd() {
    g_test_panel.drawn = false;
}
