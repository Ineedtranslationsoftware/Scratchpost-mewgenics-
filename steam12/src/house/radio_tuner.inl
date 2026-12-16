constexpr std::uint32_t kHouseUpdateRva = 0x1EE7C0;
constexpr unsigned char kExpectedHouseUpdatePrologue[] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48,
};
constexpr std::uint32_t kRadioStartRva = 0x2512E0;
constexpr unsigned char kExpectedRadioStartPrologue[] = {
    0x4C, 0x89, 0x4C, 0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x48,
};
constexpr std::uint32_t kRadioNextRva = 0x251DB0;
constexpr unsigned char kExpectedRadioNextPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr std::uint32_t kHouseMusicRva = 0x8BB90;
constexpr unsigned char kExpectedHouseMusicPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0x79, 0x18, 0xBA, 0x10,
};
constexpr std::uint32_t kRadioFadeRva = 0x1176878;
constexpr int kRadioListNameOffset = 0x60;
constexpr ULONGLONG kHouseAliveMs = 300;
constexpr int kMaxRadioStations = 12;
constexpr float kRadioTabScale = 0.36f;
constexpr float kRadioPaperScale = 1.3f;
constexpr float kRadioTabW = 183.0f, kRadioTabH = 223.0f;
constexpr float kRadioPaperW = 223.0f, kRadioPaperH = 183.0f;
enum RadioKnob { kRadioTune = 0, kRadioNext, kRadioTalk, kRadioKnobCount };
const float kRadioKnobX[kRadioKnobCount] = {0.29f, 0.56f, 0.83f};
constexpr float kRadioKnobY = 0.56f, kRadioKnobR = 0.105f;

using HouseUpdateFn = void(__fastcall*)(void* house);
using RadioStartFn = void(__fastcall*)(void* music, void* list, void* first, void* state, double fade);
using RadioNextFn = void(__fastcall*)(void* music, double fade);
using HouseMusicFn = void*(__fastcall*)(void* component);
HouseUpdateFn g_original_house_update = nullptr;
RadioStartFn g_original_radio_start = nullptr;
RadioNextFn g_radio_next = nullptr;
HouseMusicFn g_house_music = nullptr;
bool HouseCatTalkEnabled();
bool CatBondsWanted();
void CatBondsHouseUpdate(void* house);

struct RadioStation {
    char list[16];
    char name[40];
    bool checked, usable;
};

struct RadioTuner {
    bool on;
    float x, y;
    RadioStation stations[kMaxRadioStations];
    int count;
    int pick;
    bool talk;
    int turn;
    int next_spins;
    void* house;
    volatile ULONGLONG house_tick;
    bool open, tab_down;
    HWND window;
    WNDPROC previous_proc;
    float s;
    float tx0, ty0, tx1, ty1;
    float px0, py0, px1, py1;
};
RadioTuner g_radio = {};
volatile LONG g_logged_radio_house = 0;
volatile LONG g_logged_radio_swap = 0;

void BuildRadioRules() {
    RadioTuner& r = g_radio;
    r.on = false;
    r.pick = 0;
    r.talk = true;
    r.turn = 0;
    r.x = 390.0f;
    r.y = -8.0f;
    CopyRuleText(r.stations[0].list, sizeof(r.stations[0].list), "all");
    CopyRuleText(r.stations[0].name, sizeof(r.stations[0].name), "Radio");
    r.stations[0].checked = r.stations[0].usable = true;
    r.count = 1;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "radio_tuner")) {
            r.on = TextEquals(rule.passive, "on");
            r.x = static_cast<float>(RuleArgInt(rule.args, "x", 390));
            r.y = static_cast<float>(RuleArgInt(rule.args, "y", -8));
        } else if (TextEquals(rule.type, "radio_station")) {
            const SIZE_T length = StringLength(rule.passive);
            if (length == 0 || length > 15 || TextEquals(rule.passive, "all")) {
                Log(kOwner, "radio_station: the list name needs 1-15 letters (not `all`); skipped");
                continue;
            }
            if (r.count >= kMaxRadioStations) {
                Log(kOwner, "radio_station: too many stations; the rest are ignored");
                break;
            }
            RadioStation& s = r.stations[r.count++];
            s = {};
            CopyRuleText(s.list, sizeof(s.list), rule.passive);
            const char* name = rule.args;
            while (*name == ' ') {
                ++name;
            }
            CopyRuleText(s.name, sizeof(s.name), name[0] ? name : rule.passive);
        }
    }
    char settings[MAX_PATH];
    char saved[16] = {};
    if (r.on && BuildSettingsPath(settings, sizeof(settings), "reabandoned_settings.ini")) {
        GetPrivateProfileStringA("radio", "station", "all", saved, sizeof(saved), settings);
        for (int i = 1; i < r.count; ++i) {
            if (TextEquals(saved, r.stations[i].list)) {
                r.pick = i;
            }
        }
        r.talk = GetPrivateProfileIntA("radio", "talk", 1, settings) != 0;
    }
}

void SaveRadioPick() {
    char settings[MAX_PATH];
    if (BuildSettingsPath(settings, sizeof(settings), "reabandoned_settings.ini")) {
        WritePrivateProfileStringA("radio", "station", g_radio.stations[g_radio.pick].list, settings);
        WritePrivateProfileStringA("radio", "talk", g_radio.talk ? "1" : "0", settings);
    }
}

bool RadioListUsable(RadioStation& s) {
    if (s.checked) {
        return s.usable;
    }
    if (!g_gon_file_load || !g_game_base) {
        return false;
    }
    GameString path;
    if (!InitGameString(&path, "audio/music/radio.gon")) {
        return false;
    }
    char* file = static_cast<char*>(
        g_gon_file_load(reinterpret_cast<void*>(g_game_base + kGonFileCacheRva), &path, 0, 1));
    FreeGameString(&path);
    if (!file || !IsReadableAddress(file + kGonFileRootOffset, 0xB0)) {
        return false;
    }
    s.checked = true;
    const char* node = static_cast<const char*>(GonFieldNode(file + kGonFileRootOffset, s.list));
    const int type = GonNodeType(node);
    const char* first = nullptr;
    const char* last = nullptr;
    s.usable = (type == 3 || type == 4) && ReadAt(node, 0x38, &first) && ReadAt(node, 0x40, &last) &&
               first && last > first;
    if (!s.usable) {
        char text[160];
        wsprintfA(text, "radio_station: radio.gon has no song list `%s`; station skipped", s.list);
        Log(kOwner, text);
    }
    return s.usable;
}

bool RadioSetShortString(void* string, const char* text) {
    const SIZE_T length = StringLength(text);
    if (length > 0x0F || !IsWritableAddress(string, sizeof(GameString))) {
        return false;
    }
    GameString* s = static_cast<GameString*>(string);
    if (s->capacity != 0x0F) {
        return false;
    }
    MemoryCopyBytes(s->inline_or_ptr, text, length);
    s->inline_or_ptr[length] = 0;
    s->size = length;
    return true;
}

bool HouseScreenUp() {
    return g_radio.house && GetTickCount64() - g_radio.house_tick < kHouseAliveMs && !CombatScreenUp();
}

bool RadioTabVisible() {
    return g_radio.on && g_setting_enable_wip && g_setting_house_radio && g_original_house_update && g_original_radio_start &&
           HouseScreenUp();
}

void RadioRestart(void* music) {
    RadioTuner& r = g_radio;
    double fade = 0.5;
    ReadAt(reinterpret_cast<const void*>(g_game_base), kRadioFadeRva, &fade);
    GameString list, first, state;
    if (!InitGameString(&list, r.stations[r.pick].list) || !InitGameString(&first, "auto") ||
        !InitGameString(&state, r.talk ? "begin" : "songs_only")) {
        return;
    }
    GameString* playing = reinterpret_cast<GameString*>(static_cast<char*>(music) + kRadioListNameOffset);
    if (IsWritableAddress(playing, sizeof(GameString))) {
        char* data = playing->capacity > 0x0F ? *reinterpret_cast<char**>(playing->inline_or_ptr)
                                              : playing->inline_or_ptr;
        if (data && IsWritableAddress(data, 1)) {
            data[0] = 0;
            playing->size = 0;
        }
    }
    SaveRadioPick();
    g_original_radio_start(music, &list, &first, &state, fade);
}

void RadioTurnKnob(void* house, int knob, bool back) {
    RadioTuner& r = g_radio;
    void* music = g_house_music ? g_house_music(house) : nullptr;
    if (!music) {
        Log(kOwner, "radio_tuner: no music controller; knob ignored");
        return;
    }
    if (knob == kRadioTune) {
        for (int step = 1; step <= r.count; ++step) {
            const int index = (r.pick + (back ? r.count - step : step)) % r.count;
            if (RadioListUsable(r.stations[index])) {
                if (index != r.pick) {
                    r.pick = index;
                    RadioRestart(music);
                }
                break;
            }
        }
    } else if (knob == kRadioNext) {
        double fade = 0.5;
        ReadAt(reinterpret_cast<const void*>(g_game_base), kRadioFadeRva, &fade);
        ++r.next_spins;
        g_radio_next(music, fade);
    } else if (knob == kRadioTalk) {
        r.talk = !r.talk;
        RadioRestart(music);
    }
}

void HouseClassHouseUpdate(void* house);
void HouseRoomsUpdate(void* house);
void HouseYardUpdate(void* house);
void HouseLivelyUpdate(void* house);
bool HouseLivelyWanted();
bool HouseRoomsWanted();
void HouseCameraUpdate(void* house);
void HouseOverviewUpdate(void* house);
void HouseCameraBeforeUpdate(void* house);

void __fastcall Hook_HouseUpdate(void* house) {
    HouseUpdateFn original = g_original_house_update;
    if (!original) {
        return;
    }
    HouseCameraBeforeUpdate(house);
    original(house);
    ProfileScope house_scope(kProfHouseUpdate);
    RadioTuner& r = g_radio;
    r.house = house;
    r.house_tick = GetTickCount64();
    LogOnce(&g_logged_radio_house, kOwner, "house screen is up");
    if (g_original_radio_start && r.turn != 0) {
        const int turn = r.turn;
        r.turn = 0;
        RadioTurnKnob(house, (turn < 0 ? -turn : turn) - 1, turn < 0);
    }
    CatBondsHouseUpdate(house);
    HouseClassHouseUpdate(house);
    HouseRoomsUpdate(house);
    {
        ProfileScope yard_scope(kProfHouseYard);
        HouseYardUpdate(house);
    }
    HouseLivelyUpdate(house);
    HouseBugsUpdate(house);
    HouseBoxUpdate(house);
    HouseCameraUpdate(house);
    HouseOverviewUpdate(house);
}

void __fastcall Hook_RadioStart(void* music, void* list, void* first, void* state, double fade) {
    RadioStartFn original = g_original_radio_start;
    if (!original) {
        return;
    }
    RadioTuner& r = g_radio;
    if (r.on && g_setting_enable_wip && StdStringEquals(list, "all")) {
        if (r.pick > 0 && r.pick < r.count && RadioListUsable(r.stations[r.pick])) {
            RadioSetShortString(list, r.stations[r.pick].list);
        }
        if (!r.talk) {
            RadioSetShortString(state, "songs_only");
        }
        LogOnce(&g_logged_radio_swap, kOwner, "radio_tuner: the house radio started with the picks");
    }
    original(music, list, first, state, fade);
}

void RadioKnobSpot(int knob, float* cx, float* cy, float* radius) {
    const RadioTuner& r = g_radio;
    const float w = r.px1 - r.px0, h = r.py1 - r.py0;
    *cx = r.px0 + w * kRadioKnobX[knob];
    *cy = r.py0 + h * kRadioKnobY;
    *radius = w * kRadioKnobR;
}

int RadioKnobAt(int wx, int wy) {
    for (int i = 0; i < kRadioKnobCount; ++i) {
        float cx, cy, radius;
        RadioKnobSpot(i, &cx, &cy, &radius);
        if ((wx - cx) * (wx - cx) + (wy - cy) * (wy - cy) <= radius * radius) {
            return i;
        }
    }
    return -1;
}

LRESULT CALLBACK RadioWndProc(HWND window, UINT message, WPARAM w, LPARAM l) {
    RadioTuner& r = g_radio;
    const bool left = message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_LBUTTONDBLCLK;
    const bool right = message == WM_RBUTTONDOWN || message == WM_RBUTTONUP || message == WM_RBUTTONDBLCLK;
    if ((left || right) && RadioTabVisible()) {
        const int wx = static_cast<short>(LOWORD(l)), wy = static_cast<short>(HIWORD(l));
        if (left && r.tx1 > r.tx0 && wx >= r.tx0 && wx < r.tx1 && wy >= r.ty0 && wy < r.ty1) {
            if (message == WM_LBUTTONDOWN) {
                r.tab_down = true;
            } else if (message == WM_LBUTTONUP && r.tab_down) {
                r.tab_down = false;
                r.open = !r.open;
            }
            return 0;
        }
        r.tab_down = false;
        if (r.open && wx >= r.px0 && wx < r.px1 && wy >= r.py0 && wy < r.py1) {
            const int knob = RadioKnobAt(wx, wy);
            if (knob >= 0 && (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN)) {
                r.turn = right ? -(knob + 1) : knob + 1;
            }
            return 0;
        }
    }
    return CallWindowProcW(r.previous_proc, window, message, w, l);
}

void PollRadioTuner(HDC dc) {
    RadioTuner& r = g_radio;
    if (!r.on || !g_setting_enable_wip || !r.house || r.window) {
        return;
    }
    HWND window = WindowFromDC(dc);
    if (window) {
        r.previous_proc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&RadioWndProc)));
        if (r.previous_proc) {
            r.window = window;
        }
    }
}

void DrawRadioKnob(int knob, float angle, const char* label, float s) {
    const OverlayColor ink = {0.16f, 0.15f, 0.15f, 1.0f};
    const OverlayColor face = {0.78f, 0.78f, 0.78f, 1.0f};
    float cx, cy, radius;
    RadioKnobSpot(knob, &cx, &cy, &radius);
    const float line = radius * 0.16f;
    SmoothDisc(cx, cy, radius, ink, ink, 1.5f);
    SmoothDisc(cx, cy, radius - line, face, face, 1.5f);
    OverlayLine(cx, cy, cx + std::cos(angle) * (radius - line), cy + std::sin(angle) * (radius - line), line,
                ink);
    SmoothDisc(cx, cy, line, ink, ink, 1.0f);
    if (!GameFontText(cx, cy + radius + 13.0f * s, 16.0f * s, label, ink, true)) {
        CardText(cx, cy + radius + 6.0f * s, s < 1.0f ? 1.0f : std::floor(s + 0.5f), label, ink, true);
    }
}

void DrawRadioTuner(int width, int height) {
    RadioTuner& r = g_radio;
    const GameView v = GameViewBox(width, height);
    r.s = v.w / 1280.0f;
    const float s = r.s;
    const float pixel = std::floor(1.6f * s + 0.5f) < 1.0f ? 1.0f : std::floor(1.6f * s + 0.5f);
    const OverlayColor white = {1.0f, 1.0f, 1.0f, 1.0f};
    const OverlayColor ink = {0.16f, 0.15f, 0.15f, 1.0f};
    const OverlayColor paper = {0.72f, 0.72f, 0.72f, 1.0f};

    r.tx0 = std::floor(v.x + r.x * s);
    r.ty0 = std::floor(v.y + r.y * s);
    r.tx1 = r.tx0 + std::floor(kRadioTabW * kRadioTabScale * s);
    r.ty1 = r.ty0 + std::floor(kRadioTabH * kRadioTabScale * s);
    const OverlayImage* tab = FindOverlayImage("ui/general/radio_tab.png");
    if (tab) {
        OverlayImageRect(tab, r.tx0, r.ty0, r.tx1 - r.tx0, r.ty1 - r.ty0, white);
    } else {
        CardRect(r.tx0, r.ty0, r.tx1 - r.tx0, r.ty1 - r.ty0, paper);
    }
    if (!GameFontText((r.tx0 + r.tx1) * 0.5f, r.ty0 + (r.ty1 - r.ty0) * 0.6f, 17.0f * s, "Radio", ink, true)) {
        CardText((r.tx0 + r.tx1) * 0.5f, r.ty0 + (r.ty1 - r.ty0) * 0.55f, pixel, "RADIO", ink, true);
    }
    if (!r.open) {
        return;
    }

    const float w = kRadioPaperW * kRadioPaperScale * s, h = kRadioPaperH * kRadioPaperScale * s;
    r.px0 = std::floor((r.tx0 + r.tx1) * 0.5f - w * 0.5f);
    if (r.px0 < v.x) {
        r.px0 = v.x;
    }
    r.py0 = r.ty1 + std::floor(4.0f * s);
    r.px1 = r.px0 + w;
    r.py1 = r.py0 + h;
    const OverlayImage* sheet = FindOverlayImage("ui/general/radio_paper.png");
    if (sheet) {
        OverlayImageRect(sheet, r.px0, r.py0, w, h, white);
    } else {
        CardRect(r.px0, r.py0, w, h, paper);
    }
    const char* name = r.stations[r.pick].name;
    float name_size = 30.0f * s;
    const float name_room = w * 0.74f;
    if (GameFontWidth(name, name_size) > name_room) {
        name_size *= name_room / GameFontWidth(name, name_size);
    }
    if (!GameFontText(r.px0 + w * kRadioKnobX[kRadioNext], r.py0 + h * 0.2f, name_size, name, ink, true)) {
        CardText(r.px0 + w * kRadioKnobX[kRadioNext], r.py0 + h * 0.17f, pixel, name, ink, true);
    }
    const float sweep = 4.712389f;
    const float tune = r.count > 1 ? static_cast<float>(r.pick) / (r.count - 1) : 0.0f;
    DrawRadioKnob(kRadioTune, 2.356194f + tune * sweep, "Tune", s);
    DrawRadioKnob(kRadioNext, -1.570796f + r.next_spins * 0.785398f, "Next", s);
    DrawRadioKnob(kRadioTalk, r.talk ? -0.785398f : -2.356194f, r.talk ? "Talk on" : "Talk off", s);
}

void InstallHouseUpdateHook(const MewjectorApi& api, std::uintptr_t game_base) {
    if (!HouseCatTalkEnabled() && !(g_radio.on && g_setting_enable_wip) && !CatBondsWanted() && !HouseRoomsWanted() &&
        !HouseLivelyWanted()) {
        return;
    }
    void* original = nullptr;
    if ((PrologueMatches(game_base, kHouseUpdateRva, kExpectedHouseUpdatePrologue,
                         sizeof(kExpectedHouseUpdatePrologue)) ||
         IsMewjectorHookEntry(game_base, kHouseUpdateRva)) &&
        api.install_hook(kHouseUpdateRva, 0, reinterpret_cast<void*>(&Hook_HouseUpdate),
                         &original, 30, kOwner) && original && IsExecutableAddress(original, 16)) {
        g_original_house_update = reinterpret_cast<HouseUpdateFn>(original);
    } else {
        Log(kOwner, "house update hook could not be installed");
    }
}

void InstallRadioTunerHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    if (!g_radio.on) {
        return;
    }
    if (!g_setting_enable_wip) {
        Log(kOwner, "enable_wip=0: radio_tuner off");
        return;
    }
    if (!g_original_house_update ||
        !PrologueMatches(game_base, kHouseMusicRva, kExpectedHouseMusicPrologue,
                         sizeof(kExpectedHouseMusicPrologue)) ||
        !(PrologueMatches(game_base, kRadioNextRva, kExpectedRadioNextPrologue,
                          sizeof(kExpectedRadioNextPrologue)) ||
          IsMewjectorHookEntry(game_base, kRadioNextRva)) ||
        !(PrologueMatches(game_base, kGonFileLoadRva, kExpectedGonFileLoadPrologue,
                          sizeof(kExpectedGonFileLoadPrologue)) ||
          IsMewjectorHookEntry(game_base, kGonFileLoadRva)) ||
        !(PrologueMatches(game_base, kRadioStartRva, kExpectedRadioStartPrologue,
                          sizeof(kExpectedRadioStartPrologue)) ||
          IsMewjectorHookEntry(game_base, kRadioStartRva))) {
        Log(kOwner, "house / radio bytes did not match; radio_tuner off");
        return;
    }
    g_house_music = reinterpret_cast<HouseMusicFn>(game_base + kHouseMusicRva);
    g_radio_next = reinterpret_cast<RadioNextFn>(game_base + kRadioNextRva);
    if (!g_gon_file_load) {
        g_gon_file_load = reinterpret_cast<GonFileLoadFn>(game_base + kGonFileLoadRva);
    }
    void* orig_start = nullptr;
    if (api.install_hook(kRadioStartRva, 0, reinterpret_cast<void*>(&Hook_RadioStart), &orig_start, 30,
                         kOwner) &&
        orig_start && IsExecutableAddress(orig_start, 16)) {
        g_original_radio_start = reinterpret_cast<RadioStartFn>(orig_start);
        char text[96];
        wsprintfA(text, "enable_wip=1: installed radio_tuner (%d stations)", g_radio.count);
        Log(kOwner, text);
    } else {
        Log(kOwner, "failed to install the radio_tuner hooks; radio_tuner off");
    }
}
