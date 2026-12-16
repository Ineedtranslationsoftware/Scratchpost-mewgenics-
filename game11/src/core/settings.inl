bool g_setting_overlay_ui = true;
bool g_setting_stock_ticker = true;
bool g_setting_module_panel = true;
int g_setting_erzat_ui_mode = 0;
bool g_setting_erzat_device = true;
bool g_setting_erzat_analog = true;
bool g_setting_class_ui = true;
int g_setting_ui_scale = 100;
bool g_setting_shader_ui = true;
bool g_setting_card_menu = true;
bool g_setting_card_fx = true;
bool g_setting_tainted_collar_ui = true;

bool g_setting_house_enabled = true;
bool g_setting_house_overhaul = true;
bool g_setting_house_bonds = true;
bool g_setting_house_lively = true;
int g_setting_house_lively_seconds = 9;
bool g_setting_house_soap_opera = true;
int g_setting_house_soap_opera_chance = 75;
bool g_setting_house_class_gimmicks = true;
bool g_setting_house_class_idles = true;
bool g_setting_house_cat_poses = true;
bool g_setting_house_cat_talk = true;
bool g_setting_house_radio = true;
bool g_setting_house_extra_npcs = true;
bool g_setting_house_zoom_camera = true;
bool g_setting_house_overview_heads = true;
int g_setting_lunatic_ceiling_chance = -1;
int g_setting_asymmetric_kittens = 75;

bool g_setting_butch_hints = true;
bool g_setting_unlock_all = false;
bool g_setting_levelup_spinner = true;
bool g_setting_extra_passive_levelups = true;
bool g_setting_soggy_cat = false;
bool g_setting_spirit_debug = false;

bool g_setting_enable_wip = false;
bool g_setting_custom_bosses = true;
bool g_setting_own_bosses_only = false;
bool g_setting_boss_intro_quotes = true;
bool g_setting_map_edges = true;

bool g_setting_sounds = true;
bool g_setting_skip_animations = false;
bool g_setting_missing_ability_guard = true;
bool g_setting_missing_ability_warn = true;
int g_setting_indecisive_chance = -1;
int g_setting_main_character_chance = -1;

int g_key_settings_menu = VK_F9;
int g_key_card_menu = 'U';
int g_key_card_left = VK_LEFT;
int g_key_card_right = VK_RIGHT;
int g_key_card_pick = VK_RETURN;
int g_key_card_close = VK_ESCAPE;
char g_key_settings_menu_name[16] = "F9";
char g_key_card_menu_name[16] = "U";
char g_key_card_left_name[16] = "LEFT";
char g_key_card_right_name[16] = "RIGHT";
char g_key_card_pick_name[16] = "ENTER";
char g_key_card_close_name[16] = "ESCAPE";

bool g_raw_stock_ticker = true;
bool g_raw_module_panel = true;
bool g_raw_class_ui = true;
bool g_raw_card_menu = true;
bool g_raw_card_fx = true;
bool g_raw_tainted_collar_ui = true;
bool g_setting_swf_ui_pref = true;

bool g_raw_house_overhaul = true;
bool g_raw_house_bonds = true;
bool g_raw_house_lively = true;
bool g_raw_house_soap_opera = true;
bool g_raw_house_class_gimmicks = true;
bool g_raw_house_class_idles = true;
bool g_raw_house_cat_poses = true;
bool g_raw_house_cat_talk = true;
bool g_raw_house_radio = true;
bool g_raw_house_extra_npcs = true;
bool g_raw_house_zoom_camera = true;
bool g_raw_house_overview_heads = true;

struct RestartSettingsSnapshot {
    bool captured;
    bool house_enabled;
    bool house_overhaul;
    bool house_radio;
    bool house_extra_npcs;
    bool enable_wip;
    bool map_edges;
    bool swf_ui;
    int erzat_ui_mode;
};
RestartSettingsSnapshot g_restart_snapshot = {};

int ClampSettingInt(int value, int low, int high) {
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

int KeyCodeFromName(const char* name) {
    if (!name || !name[0]) {
        return 0;
    }
    if (!name[1] && ((name[0] >= 'A' && name[0] <= 'Z') ||
                     (name[0] >= '0' && name[0] <= '9'))) {
        return name[0];
    }
    static const struct { const char* name; int code; } kNamed[] = {
        {"LEFT", VK_LEFT},     {"RIGHT", VK_RIGHT},   {"UP", VK_UP},
        {"DOWN", VK_DOWN},     {"ENTER", VK_RETURN},  {"RETURN", VK_RETURN},
        {"SPACE", VK_SPACE},   {"ESC", VK_ESCAPE},    {"ESCAPE", VK_ESCAPE},
        {"TAB", VK_TAB},       {"BACKSPACE", VK_BACK},
    };
    for (const auto& key : kNamed) {
        if (lstrcmpA(name, key.name) == 0) {
            return key.code;
        }
    }
    if (name[0] == 'F' && name[1] >= '1' && name[1] <= '9') {
        const int n = name[2] ? (name[1] - '0') * 10 + (name[2] - '0')
                              : name[1] - '0';
        if (n >= 1 && n <= 12 && (!name[2] || !name[3])) {
            return VK_F1 + n - 1;
        }
    }
    return 0;
}

int ReadKeySetting(const char* settings, const char* field,
                   const char* fallback, char* shown, int shown_cap) {
    char text[16] = {};
    GetPrivateProfileStringA("controls", field, fallback, text, sizeof(text),
                             settings);
    for (char* c = text; *c; ++c) {
        if (*c >= 'a' && *c <= 'z') {
            *c = static_cast<char>(*c - 'a' + 'A');
        }
    }
    int code = KeyCodeFromName(text);
    if (!code) {
        lstrcpynA(text, fallback, sizeof(text));
        code = KeyCodeFromName(text);
    }
    if (shown) {
        lstrcpynA(shown, text, shown_cap);
    }
    return code;
}

void SyncDerivedUiSettings() {
    const bool ui = g_setting_overlay_ui;
    g_setting_stock_ticker = ui && g_raw_stock_ticker;
    g_setting_module_panel = ui && g_raw_module_panel;
    g_setting_erzat_device = ui && (g_setting_erzat_ui_mode != 2);
    g_setting_erzat_analog = g_setting_erzat_device && (g_setting_erzat_ui_mode == 0);
    g_setting_class_ui = ui && g_raw_class_ui;
    g_setting_card_menu = ui && g_raw_card_menu;
    g_setting_card_fx = ui && g_raw_card_fx;
    g_setting_tainted_collar_ui = ui && g_raw_tainted_collar_ui;
    const bool house = g_setting_house_enabled;
    g_setting_house_overhaul = house && g_raw_house_overhaul;
    g_setting_house_bonds = house && g_raw_house_bonds;
    g_setting_house_lively = house && g_raw_house_lively;
    g_setting_house_soap_opera = house && g_raw_house_soap_opera;
    g_setting_house_class_gimmicks = house && g_raw_house_class_gimmicks;
    g_setting_house_class_idles = house && g_raw_house_class_idles;
    g_setting_house_cat_poses = house && g_raw_house_cat_poses;
    g_setting_house_cat_talk = house && g_raw_house_cat_talk;
    g_setting_house_radio = house && g_raw_house_radio;
    g_setting_house_extra_npcs = house && g_raw_house_extra_npcs;
    g_setting_house_zoom_camera = house && g_raw_house_zoom_camera;
    g_setting_house_overview_heads = house && g_raw_house_overview_heads;
    g_setting_ui_scale = ClampSettingInt(g_setting_ui_scale, 50, 200);
    g_setting_house_lively_seconds = ClampSettingInt(g_setting_house_lively_seconds, 3, 60);
    g_setting_house_soap_opera_chance = ClampSettingInt(g_setting_house_soap_opera_chance, 0, 100);
    g_setting_asymmetric_kittens = ClampSettingInt(g_setting_asymmetric_kittens, 0, 100);
    if (g_setting_lunatic_ceiling_chance >= 0) {
        g_setting_lunatic_ceiling_chance = ClampSettingInt(g_setting_lunatic_ceiling_chance, 0, 100);
    }
    if (g_setting_indecisive_chance >= 0) {
        g_setting_indecisive_chance = ClampSettingInt(g_setting_indecisive_chance, 0, 100);
    }
    if (g_setting_main_character_chance >= 0) {
        g_setting_main_character_chance = ClampSettingInt(g_setting_main_character_chance, 0, 100);
    }
}

void CaptureRestartSnapshot() {
    if (g_restart_snapshot.captured) return;
    g_restart_snapshot.captured = true;
    g_restart_snapshot.house_enabled = g_setting_house_enabled;
    g_restart_snapshot.house_overhaul = g_setting_house_overhaul;
    g_restart_snapshot.house_radio = g_setting_house_radio;
    g_restart_snapshot.house_extra_npcs = g_setting_house_extra_npcs;
    g_restart_snapshot.enable_wip = g_setting_enable_wip;
    g_restart_snapshot.map_edges = g_setting_map_edges;
    g_restart_snapshot.swf_ui = g_setting_swf_ui_pref;
    g_restart_snapshot.erzat_ui_mode = g_setting_erzat_ui_mode;
}

bool RestartRequiredForSettings() {
    if (!g_restart_snapshot.captured) return false;
    return g_restart_snapshot.house_enabled != g_setting_house_enabled ||
           g_restart_snapshot.house_overhaul != g_setting_house_overhaul ||
           g_restart_snapshot.house_radio != g_setting_house_radio ||
           g_restart_snapshot.house_extra_npcs != g_setting_house_extra_npcs ||
           g_restart_snapshot.enable_wip != g_setting_enable_wip ||
           g_restart_snapshot.map_edges != g_setting_map_edges ||
           g_restart_snapshot.swf_ui != g_setting_swf_ui_pref ||
           g_restart_snapshot.erzat_ui_mode != g_setting_erzat_ui_mode;
}

void ReadAllSettingsFromIni(bool initial_load);
void ApplyLiveSettingsToSubsystems();
bool WriteAllSettingsToIni();
