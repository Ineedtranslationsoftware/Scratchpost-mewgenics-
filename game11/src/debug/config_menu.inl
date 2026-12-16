struct ConfigMenuState {
    bool open;
    char filter[64];
    char status[160];
};
ConfigMenuState g_config_menu = {};

bool ConfigMenuIsOpen() {
    return g_config_menu.open;
}

void ConfigMenuToggle() {
    g_config_menu.open = !g_config_menu.open;
}

bool ConfigMenuEnabled() {
    return ScratchpostContent();
}

bool ConfigMenuMatches(const char* text) {
    if (!g_config_menu.filter[0]) return true;
    if (!text || !text[0]) return false;
    for (const char* p = text; *p; ++p) {
        const char* a = p;
        const char* b = g_config_menu.filter;
        while (*a && *b) {
            char ca = (*a >= 'A' && *a <= 'Z') ? static_cast<char>(*a - 'A' + 'a') : *a;
            char cb = (*b >= 'A' && *b <= 'Z') ? static_cast<char>(*b - 'A' + 'a') : *b;
            if (ca != cb) break;
            ++a;
            ++b;
        }
        if (!*b) return true;
    }
    return false;
}

void ConfigMenuApplyPreset(int preset) {
    g_setting_overlay_ui = true;
    g_raw_stock_ticker = true;
    g_raw_module_panel = true;
    g_setting_erzat_ui_mode = 0;
    g_raw_class_ui = true;
    g_setting_ui_scale = 100;
    g_raw_card_menu = true;
    g_raw_card_fx = true;
    g_raw_tainted_collar_ui = true;
    g_setting_swf_ui_pref = true;

    g_setting_house_enabled = true;
    g_raw_house_overhaul = true;
    g_raw_house_bonds = true;
    g_raw_house_lively = true;
    g_setting_house_lively_seconds = 9;
    g_raw_house_soap_opera = true;
    g_setting_house_soap_opera_chance = 75;
    g_raw_house_class_gimmicks = true;
    g_raw_house_class_idles = true;
    g_raw_house_cat_poses = true;
    g_raw_house_cat_talk = true;
    g_raw_house_radio = true;
    g_raw_house_extra_npcs = true;
    g_raw_house_zoom_camera = true;
    g_raw_house_overview_heads = true;
    g_setting_lunatic_ceiling_chance = 30;
    g_setting_asymmetric_kittens = 75;

    g_setting_butch_hints = true;
    g_setting_unlock_all = false;
    g_setting_levelup_spinner = true;
    g_setting_extra_passive_levelups = true;
    g_setting_soggy_cat = false;
    g_setting_spirit_debug = false;

    g_setting_enable_wip = false;
    g_setting_custom_bosses = true;
    g_setting_own_bosses_only = false;
    g_setting_boss_intro_quotes = true;
    g_setting_map_edges = true;

    g_setting_sounds = true;
    g_setting_skip_animations = false;
    g_setting_missing_ability_guard = true;
    g_setting_missing_ability_warn = true;
    g_setting_indecisive_chance = 30;
    g_setting_main_character_chance = 25;

    if (preset == 1) {
        g_setting_enable_wip = true;
        lstrcpynA(g_config_menu.status, "Preset: Full + WIP", sizeof(g_config_menu.status));
    } else if (preset == 2) {
        g_setting_house_enabled = false;
        lstrcpynA(g_config_menu.status, "Preset: Combat Only", sizeof(g_config_menu.status));
    } else if (preset == 3) {
        g_setting_enable_wip = true;
        g_setting_custom_bosses = false;
        g_setting_own_bosses_only = false;
        g_setting_boss_intro_quotes = false;
        lstrcpynA(g_config_menu.status, "Preset: House Focus", sizeof(g_config_menu.status));
    } else if (preset == 4) {
        g_raw_stock_ticker = false;
        g_raw_card_fx = false;
        g_raw_house_overview_heads = false;
        g_setting_skip_animations = true;
        g_setting_missing_ability_warn = false;
        lstrcpynA(g_config_menu.status, "Preset: Fast / Minimal", sizeof(g_config_menu.status));
    } else {
        lstrcpynA(g_config_menu.status, "Preset: Default", sizeof(g_config_menu.status));
    }
    SyncDerivedUiSettings();
}

void ConfigMenuKeyCombo(const char* label, char* name_buf, int buf_cap, int* code_out) {
    static const char* const kChoices[] = {
        "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
        "U", "I", "O", "P", "K", "L", "M", "TAB", "LEFT", "RIGHT", "UP", "DOWN",
        "ENTER", "SPACE", "ESCAPE", "BACKSPACE",
    };
    if (!ConfigMenuMatches(label)) return;
    if (ImGui::BeginCombo(label, name_buf)) {
        for (const char* choice : kChoices) {
            const bool sel = lstrcmpiA(name_buf, choice) == 0;
            if (ImGui::Selectable(choice, sel)) {
                lstrcpynA(name_buf, choice, buf_cap);
                *code_out = KeyCodeFromName(choice);
            }
            if (sel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
}

void ConfigMenuWindow() {
    if (!g_config_menu.open) return;

    ImGui::SetNextWindowSize(ImVec2(580, 500), ImGuiCond_FirstUseEver);
    bool open = true;
    char title[80];
    wsprintfA(title, "ReAbandoned Settings (%s)###ReAbandonedConfig", g_key_settings_menu_name);
    if (ImGui::Begin(title, &open)) {
        ImGui::SetNextItemWidth(200.0f);
        ImGui::InputTextWithHint("##cfg_filter", "Search...", g_config_menu.filter, sizeof(g_config_menu.filter));
        ImGui::SameLine();
        if (ImGui::Button("Clear")) g_config_menu.filter[0] = 0;
        ImGui::SameLine();
        ImGui::TextDisabled("(*) = needs restart");

        ImGui::Separator();
        ImGui::TextUnformatted("Presets:");
        ImGui::SameLine();
        if (ImGui::SmallButton("Default")) ConfigMenuApplyPreset(0);
        ImGui::SameLine();
        if (ImGui::SmallButton("Full + WIP")) ConfigMenuApplyPreset(1);
        ImGui::SameLine();
        if (ImGui::SmallButton("Combat Only")) ConfigMenuApplyPreset(2);
        ImGui::SameLine();
        if (ImGui::SmallButton("House Focus")) ConfigMenuApplyPreset(3);
        ImGui::SameLine();
        if (ImGui::SmallButton("Fast / Minimal")) ConfigMenuApplyPreset(4);

        ImGui::Separator();
        if (ImGui::BeginTabBar("cfg_tabs")) {
            if (ImGui::BeginTabItem("House")) {
                if (ConfigMenuMatches("Enable all new house features master off vanilla"))
                    ImGui::Checkbox("Enable all new house features (*)", &g_setting_house_enabled);
                ImGui::Separator();
                ImGui::BeginDisabled(!g_setting_house_enabled);
                if (ConfigMenuMatches("House overhaul doors ladders"))
                    ImGui::Checkbox("House overhaul (*)", &g_raw_house_overhaul);
                if (ConfigMenuMatches("Friendships grudges cat bonds groups note"))
                    ImGui::Checkbox("Friendships & grudges", &g_raw_house_bonds);
                if (ConfigMenuMatches("Lively cats pace")) {
                    ImGui::Checkbox("Lively cats", &g_raw_house_lively);
                    ImGui::SliderInt("Lively pace (sec)", &g_setting_house_lively_seconds, 3, 60);
                }
                if (ConfigMenuMatches("Extra night events soap opera cutscenes chance")) {
                    ImGui::Checkbox("Extra night events", &g_raw_house_soap_opera);
                    ImGui::SliderInt("Extra events chance (%)", &g_setting_house_soap_opera_chance, 0, 100);
                }
                if (ConfigMenuMatches("Class house gimmicks"))
                    ImGui::Checkbox("Class house gimmicks", &g_raw_house_class_gimmicks);
                if (ConfigMenuMatches("Class house idles"))
                    ImGui::Checkbox("Class house idles", &g_raw_house_class_idles);
                if (ConfigMenuMatches("Cat poses loaf play dead"))
                    ImGui::Checkbox("Extra cat poses", &g_raw_house_cat_poses);
                if (ConfigMenuMatches("Cat speech bubbles"))
                    ImGui::Checkbox("Cat speech bubbles", &g_raw_house_cat_talk);
                if (ConfigMenuMatches("House radio"))
                    ImGui::Checkbox("House radio (*)", &g_raw_house_radio);
                if (ConfigMenuMatches("Extra NPCs"))
                    ImGui::Checkbox("Extra house NPCs (*)", &g_raw_house_extra_npcs);
                if (ConfigMenuMatches("Free zoom camera"))
                    ImGui::Checkbox("Free zoom & drag camera", &g_raw_house_zoom_camera);
                if (ConfigMenuMatches("Menu cat heads"))
                    ImGui::Checkbox("Cat heads in house menu", &g_raw_house_overview_heads);
                if (ConfigMenuMatches("Ceiling chance lunatic")) {
                    int v = g_setting_lunatic_ceiling_chance >= 0 ? g_setting_lunatic_ceiling_chance : 30;
                    if (ImGui::SliderInt("Ceiling walk chance (%)", &v, 0, 100))
                        g_setting_lunatic_ceiling_chance = v;
                }
                if (ConfigMenuMatches("Asymmetric kittens"))
                    ImGui::SliderInt("Asymmetric kittens (%)", &g_setting_asymmetric_kittens, 0, 100);
                ImGui::EndDisabled();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Classes")) {
                if (ConfigMenuMatches("Unlock all classes"))
                    ImGui::Checkbox("Unlock all classes", &g_setting_unlock_all);
                if (ConfigMenuMatches("Butch hints"))
                    ImGui::Checkbox("Butch unlock hints", &g_setting_butch_hints);
                if (ConfigMenuMatches("Tainted collar UI"))
                    ImGui::Checkbox("Tainted collar UI", &g_raw_tainted_collar_ui);
                if (ConfigMenuMatches("Level up background"))
                    ImGui::Checkbox("Class level-up backgrounds", &g_setting_levelup_spinner);
                if (ConfigMenuMatches("Unlock readouts"))
                    ImGui::Checkbox("Unlock readouts", &g_raw_class_ui);
                if (ConfigMenuMatches("Extra passive level ups"))
                    ImGui::Checkbox("Extra passive level-ups", &g_setting_extra_passive_levelups);
                if (ConfigMenuMatches("Soggy cat"))
                    ImGui::Checkbox("Soggy cat", &g_setting_soggy_cat);
                if (ConfigMenuMatches("Spirit debug"))
                    ImGui::Checkbox("Spirit picker debug", &g_setting_spirit_debug);
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("World")) {
                if (ConfigMenuMatches("WIP content"))
                    ImGui::Checkbox("WIP content (*)", &g_setting_enable_wip);
                if (ConfigMenuMatches("Custom bosses"))
                    ImGui::Checkbox("Mod bosses in pools", &g_setting_custom_bosses);
                if (ConfigMenuMatches("Only mod bosses"))
                    ImGui::Checkbox("Mod bosses only", &g_setting_own_bosses_only);
                if (ConfigMenuMatches("Boss quotes"))
                    ImGui::Checkbox("Custom boss quotes", &g_setting_boss_intro_quotes);
                if (ConfigMenuMatches("Map borders"))
                    ImGui::Checkbox("Custom map borders (*)", &g_setting_map_edges);
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Gameplay")) {
                if (ConfigMenuMatches("Custom sounds"))
                    ImGui::Checkbox("Mod sounds", &g_setting_sounds);
                if (ConfigMenuMatches("Fast animations"))
                    ImGui::Checkbox("Fast battle animations", &g_setting_skip_animations);
                if (ConfigMenuMatches("Missing spell guard")) {
                    ImGui::Checkbox("Missing spell guard", &g_setting_missing_ability_guard);
                    ImGui::Checkbox("Missing spell popups", &g_setting_missing_ability_warn);
                }
                if (ConfigMenuMatches("Indecisive chance")) {
                    int v = g_setting_indecisive_chance >= 0 ? g_setting_indecisive_chance : 30;
                    if (ImGui::SliderInt("Indecisive swap (%)", &v, 0, 100))
                        g_setting_indecisive_chance = v;
                }
                if (ConfigMenuMatches("Main character chance")) {
                    int v = g_setting_main_character_chance >= 0 ? g_setting_main_character_chance : 25;
                    if (ImGui::SliderInt("Main Character level-up (%)", &v, 0, 100))
                        g_setting_main_character_chance = v;
                }
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("UI")) {
                if (ConfigMenuMatches("HUD overlays"))
                    ImGui::Checkbox("Custom HUD overlays", &g_setting_overlay_ui);
                if (ConfigMenuMatches("UI scale"))
                    ImGui::SliderInt("HUD scale (%)", &g_setting_ui_scale, 50, 200);
                if (ConfigMenuMatches("Stock ticker"))
                    ImGui::Checkbox("Stock ticker", &g_raw_stock_ticker);
                if (ConfigMenuMatches("Module panel Erzat style")) {
                    ImGui::Checkbox("Module panel", &g_raw_module_panel);
                    static const char* const kErzatModes[] = {"Analog", "Device", "Classic"};
                    ImGui::Combo("Automaton HUD (*)", &g_setting_erzat_ui_mode, kErzatModes, 3);
                }
                if (ConfigMenuMatches("Card menu animations")) {
                    ImGui::Checkbox("Card menu", &g_raw_card_menu);
                    ImGui::Checkbox("Card animations", &g_raw_card_fx);
                }
                if (ConfigMenuMatches("Flash HUD clips"))
                    ImGui::Checkbox("Flash HUD clips (*)", &g_setting_swf_ui_pref);
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Keys")) {
                ConfigMenuKeyCombo("Settings menu", g_key_settings_menu_name, sizeof(g_key_settings_menu_name), &g_key_settings_menu);
                ConfigMenuKeyCombo("Card menu", g_key_card_menu_name, sizeof(g_key_card_menu_name), &g_key_card_menu);
                ConfigMenuKeyCombo("Card left", g_key_card_left_name, sizeof(g_key_card_left_name), &g_key_card_left);
                ConfigMenuKeyCombo("Card right", g_key_card_right_name, sizeof(g_key_card_right_name), &g_key_card_right);
                ConfigMenuKeyCombo("Card pick", g_key_card_pick_name, sizeof(g_key_card_pick_name), &g_key_card_pick);
                ConfigMenuKeyCombo("Card close", g_key_card_close_name, sizeof(g_key_card_close_name), &g_key_card_close);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        ImGui::Separator();
        if (ImGui::Button("Save & Apply")) {
            SyncDerivedUiSettings();
            ApplyLiveSettingsToSubsystems();
            if (WriteAllSettingsToIni()) {
                lstrcpynA(g_config_menu.status,
                          RestartRequiredForSettings() ? "Saved. Restart for (*) items." : "Saved and applied.",
                          sizeof(g_config_menu.status));
            } else {
                lstrcpynA(g_config_menu.status, "Save failed.", sizeof(g_config_menu.status));
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Reload")) {
            ReadAllSettingsFromIni(false);
            ApplyLiveSettingsToSubsystems();
            lstrcpynA(g_config_menu.status, "Reloaded.", sizeof(g_config_menu.status));
        }
        ImGui::SameLine();
        if (ImGui::Button("Defaults")) {
            ConfigMenuApplyPreset(0);
        }

        if (RestartRequiredForSettings()) {
            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "Restart needed for (*) changes.");
        }
        if (g_config_menu.status[0]) {
            ImGui::TextUnformatted(g_config_menu.status);
        }
    }
    ImGui::End();
    if (!open) {
        g_config_menu.open = false;
    }
}
