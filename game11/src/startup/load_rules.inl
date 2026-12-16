void BuildMiscRules() {
    g_uncleansable_count = 0;
    g_status_apply_gate_count = 0;
    g_damage_gamble_rule_count = 0;
    g_damage_bonus_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "uncleansable")) {
            if (g_uncleansable_count >= kMaxUncleansableStatuses) {
                continue;
            }
            UncleansableRule& out = g_uncleansable_rules[g_uncleansable_count];
            out = {};
            if (!GetRuleArg(rule.args, "status", out.status, kIdBufSize) || !out.status[0]) {
                Log(kOwner, "rules: uncleansable needs status=");
                continue;
            }
            CopyRuleText(out.passive, kIdBufSize, rule.passive[0] ? rule.passive : "*");
            ++g_uncleansable_count;
            continue;
        }
        if (TextEquals(rule.type, "status_apply_gate") &&
            g_status_apply_gate_count < kMaxStatusApplyGates) {
            StatusApplyGate& out = g_status_apply_gates[g_status_apply_gate_count];
            if (!GetRuleArg(rule.args, "status", out.status, kIdBufSize) ||
                !GetRuleArg(rule.args, "counter", out.counter, kIdBufSize)) {
                Log(kOwner, "rules: status_apply_gate needs status= and counter=");
                continue;
            }
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.min_tier_1 = RuleArgInt(rule.args, "min1", RuleArgInt(rule.args, "min", 1));
            out.min_tier_2 = RuleArgInt(rule.args, "min2", out.min_tier_1);
            ++g_status_apply_gate_count;
        } else if (TextEquals(rule.type, "damage_gamble") &&
                   g_damage_gamble_rule_count < kMaxDamageGambleRules) {
            DamageGambleRule& out = g_damage_gamble_rules[g_damage_gamble_rule_count];
            CopyRuleText(out.passive, kIdBufSize, rule.passive);
            out.chance_tier_1 = RuleArgInt(rule.args, "chance1", RuleArgInt(rule.args, "chance", 0));
            out.chance_tier_2 = RuleArgInt(rule.args, "chance2", out.chance_tier_1);
            out.double_tier_1 = RuleArgInt(rule.args, "double1", RuleArgInt(rule.args, "double", 50));
            out.double_tier_2 = RuleArgInt(rule.args, "double2", out.double_tier_1);
            ++g_damage_gamble_rule_count;
        } else if (TextEquals(rule.type, "damage_taken_bonus") &&
                   g_damage_bonus_rule_count < kMaxDamageBonusRules) {
            DamageTakenBonusRule& out = g_damage_bonus_rules[g_damage_bonus_rule_count];
            CopyRuleText(out.gate, kIdBufSize, rule.passive);
            if (!GetRuleArg(rule.args, "status", out.status, kIdBufSize) ||
                out.status[0] == 0) {
                Log(kOwner, "rules: damage_taken_bonus needs status=");
                continue;
            }
            char kind[16];
            out.all_damage = GetRuleArg(rule.args, "damage", kind, sizeof(kind)) &&
                             TextEquals(kind, "all");
            out.reduce = RuleArgBool(rule.args, "reduce", false);
            ++g_damage_bonus_rule_count;
        }
    }
}

void BuildMissGainRules() {
    for (int i = 0; i < g_gimmick_rule_count && g_clone_count < kMaxShadowCloneRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "shadow_clone")) {
            const int n = g_clone_count;
            CopyRuleText(g_clone_passive[n], kIdBufSize, rule.passive);
            g_clone_damage1[n] = RuleArgInt(rule.args, "damage1", 1);
            g_clone_percent2[n] = RuleArgInt(rule.args, "percent2", 25);
            g_clone_skip_prefix[n][0] = 0;
            GetRuleArg(rule.args, "skip_prefix", g_clone_skip_prefix[n],
                       sizeof(g_clone_skip_prefix[n]));
            ++g_clone_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count && g_hollow_count < kMaxHollowRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "hollow_copy")) {
            const int n = g_hollow_count;
            CopyRuleText(g_hollow_passive[n], kIdBufSize, rule.passive);
            g_hollow_percent[n][0] = RuleArgInt(rule.args, "percent1", 10);
            g_hollow_percent[n][1] =
                RuleArgInt(rule.args, "percent2", g_hollow_percent[n][0]);
            g_hollow_skip_prefix[n][0] = 0;
            GetRuleArg(rule.args, "skip_prefix", g_hollow_skip_prefix[n],
                       sizeof(g_hollow_skip_prefix[n]));
            ++g_hollow_count;
        }
    }
    BuildAllyHitRules();
    for (int i = 0; i < g_gimmick_rule_count && g_bounce_count < kMaxBounceRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "projectile_bounce")) {
            const int n = g_bounce_count;
            CopyRuleText(g_bounce_passive[n], kIdBufSize, rule.passive);
            g_bounce_percent[n] = RuleArgInt(rule.args, "percent", 50);
            g_bounce_count_tier[n][0] = RuleArgInt(rule.args, "count1", 1);
            g_bounce_count_tier[n][1] = RuleArgInt(rule.args, "count2", 3);
            g_bounce_immune2[n] = RuleArgBool(rule.args, "immune2", true);
            g_bounce_skip_name[n][0] = 0;
            GetRuleArg(rule.args, "skip_name", g_bounce_skip_name[n],
                       sizeof(g_bounce_skip_name[n]));
            ++g_bounce_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_mana_overflow_count < kMaxManaOverflowRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "mana_overflow")) {
            const int n = g_mana_overflow_count;
            CopyRuleText(g_mana_overflow_passive[n], kIdBufSize, rule.passive);
            g_mana_overflow_all_level[n] = RuleArgInt(rule.args, "all_level", 2);
            ++g_mana_overflow_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_heal_regen_count < kMaxHealRegenRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "heal_to_regen") &&
            GetRuleArg(rule.args, "status", g_heal_regen_status[g_heal_regen_count],
                       kIdBufSize) &&
            g_heal_regen_status[g_heal_regen_count][0]) {
            const int n = g_heal_regen_count;
            CopyRuleText(g_heal_regen_passive[n], kIdBufSize, rule.passive);
            g_heal_regen_reduce[n][0] = RuleArgInt(rule.args, "reduce1", 0);
            g_heal_regen_reduce[n][1] =
                RuleArgInt(rule.args, "reduce2", g_heal_regen_reduce[n][0]);
            ++g_heal_regen_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_heal_bonus_count < kMaxHealBonusRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "heal_missing_bonus")) {
            const int n = g_heal_bonus_count;
            CopyRuleText(g_heal_bonus_passive[n], kIdBufSize, rule.passive);
            g_heal_bonus_percent[n][0] = RuleArgInt(rule.args, "percent1", 0);
            g_heal_bonus_percent[n][1] =
                RuleArgInt(rule.args, "percent2", g_heal_bonus_percent[n][0]);
            ++g_heal_bonus_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_random_text_count < kMaxRandomTextRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "random_text") &&
            GetRuleArg(rule.args, "pool",
                       g_random_text_rules[g_random_text_count].pool_path,
                       MAX_PATH)) {
            RandomTextRule& out = g_random_text_rules[g_random_text_count];
            CopyRuleText(out.base_key, kRandomTextKeySize, rule.passive);
            const SIZE_T length = StringLength(out.base_key);
            if (length > 0) {
                if (length < g_random_text_min_len) g_random_text_min_len = length;
                if (length > g_random_text_max_len) g_random_text_max_len = length;
                ++g_random_text_count;
            }
        }
    }
    for (int i = 0; i < g_gimmick_rule_count && g_reflect_count < kMaxReflectRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "reflect_damage")) {
            const int n = g_reflect_count;
            CopyRuleText(g_reflect_passive[n], kIdBufSize, rule.passive);
            g_reflect_percent[n][0] = RuleArgInt(rule.args, "percent1", 0);
            g_reflect_percent[n][1] =
                RuleArgInt(rule.args, "percent2", g_reflect_percent[n][0]);
            g_reflect_ranged_only[n][0] =
                RuleArgBool(rule.args, "ranged_only1", true);
            g_reflect_ranged_only[n][1] =
                RuleArgBool(rule.args, "ranged_only2", false);
            ++g_reflect_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_kill_regain_count < kMaxKillRegainRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "kill_regain") &&
            GetRuleArg(rule.args, "status1",
                       g_kill_regain_status[g_kill_regain_count][0],
                       kIdBufSize) &&
            g_kill_regain_status[g_kill_regain_count][0][0]) {
            GetRuleArg(rule.args, "status2",
                       g_kill_regain_status[g_kill_regain_count][1],
                       kIdBufSize);
            CopyRuleText(g_kill_regain_passive[g_kill_regain_count], kIdBufSize,
                         rule.passive);
            g_kill_regain_bonus[g_kill_regain_count] =
                RuleArgInt(rule.args, "bonus", 1);
            g_kill_regain_any_level[g_kill_regain_count] =
                RuleArgInt(rule.args, "any_ally_level", 2);
            GetRuleArg(rule.args, "also_ally_name",
                       g_kill_regain_ally_name[g_kill_regain_count], kIdBufSize);
            GetRuleArg(rule.args, "halve_passive",
                       g_kill_regain_halve_passive[g_kill_regain_count],
                       kIdBufSize);
            ++g_kill_regain_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_ai_ignore_count < kMaxAiIgnoreRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "ai_ignore")) {
            CopyRuleText(g_ai_ignore_passive[g_ai_ignore_count], kIdBufSize,
                         rule.passive);
            g_ai_ignore_percent[g_ai_ignore_count][0] =
                RuleArgInt(rule.args, "percent1", 0);
            g_ai_ignore_percent[g_ai_ignore_count][1] = RuleArgInt(
                rule.args, "percent2", g_ai_ignore_percent[g_ai_ignore_count][0]);
            g_ai_ignore_penalty[g_ai_ignore_count] =
                RuleArgInt(rule.args, "penalty", 10);
            g_ai_redirect_percent[g_ai_ignore_count] =
                RuleArgInt(rule.args, "redirect2", 0);
            ++g_ai_ignore_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_retaliation_count < kMaxRetaliationRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "retaliation_bonus")) {
            CopyRuleText(g_retaliation_passive[g_retaliation_count],
                         kIdBufSize, rule.passive);
            g_retaliation_percent[g_retaliation_count][0] =
                RuleArgInt(rule.args, "percent1", 0);
            g_retaliation_percent[g_retaliation_count][1] = RuleArgInt(
                rule.args, "percent2",
                g_retaliation_percent[g_retaliation_count][0]);
            ++g_retaliation_count;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count &&
                    g_hit_consume_count < kMaxHitConsumeRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "hit_consume") &&
            GetRuleArg(rule.args, "status",
                       g_hit_consume_status[g_hit_consume_count],
                       kIdBufSize) &&
            g_hit_consume_status[g_hit_consume_count][0]) {
            CopyRuleText(g_hit_consume_passive[g_hit_consume_count],
                         kIdBufSize, rule.passive);
            g_hit_consume_min_level[g_hit_consume_count] =
                RuleArgInt(rule.args, "min_level", 1);
            ++g_hit_consume_count;
        }
    }

}

void ReadGimmickRuleFile(const char* name, bool optional = false) {
    char path[MAX_PATH + 64];
    if (!BuildConfigPath(path, sizeof(path), name)) {
        Log(kOwner, "rules: could not resolve rules file path");
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        if (!optional) {
            Log(kOwner, "rules: class_gimmicks_rules.txt missing; no passive rules");
        }
        return;
    }
    const DWORD size = GetFileSize(file, nullptr);
    if (size == 0 || size == INVALID_FILE_SIZE || size > 1024u * 1024u) {
        CloseHandle(file);
        return;
    }
    char* buf = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, size));
    if (!buf) {
        CloseHandle(file);
        return;
    }
    DWORD read = 0;
    const BOOL ok = ReadFile(file, buf, size, &read, nullptr);
    CloseHandle(file);
    if (ok) {
        DWORD i = 0;
        while (i < read) {
            const DWORD start = i;
            while (i < read && buf[i] != '\n' && buf[i] != '\r') {
                ++i;
            }
            const DWORD end = i;
            while (i < read && (buf[i] == '\n' || buf[i] == '\r')) {
                ++i;
            }
            DWORD cursor = start;
            auto skip_blanks = [&]() {
                while (cursor < end && (buf[cursor] == ' ' || buf[cursor] == '\t')) {
                    ++cursor;
                }
            };
            auto take_token = [&](DWORD* token_start) {
                skip_blanks();
                *token_start = cursor;
                while (cursor < end && buf[cursor] != ' ' && buf[cursor] != '\t') {
                    ++cursor;
                }
                return cursor - *token_start;
            };
            skip_blanks();
            if (cursor >= end || buf[cursor] == '#') {
                continue;
            }
            DWORD type_start = 0;
            const DWORD type_length = take_token(&type_start);
            DWORD id_start = 0;
            const DWORD id_length = take_token(&id_start);
            if (type_length == 0 || id_length == 0) {
                continue;
            }
            skip_blanks();
            GimmickRule* rule = g_gimmick_rules.Emplace();
            if (!rule) {
                Log(kOwner, "rules: out of memory allocating rule");
                break;
            }
            CopyRuleToken(rule->type, sizeof(rule->type), buf + type_start,
                          type_length);
            CopyRuleToken(rule->passive, sizeof(rule->passive), buf + id_start,
                          id_length);
            CopyRuleToken(rule->args, sizeof(rule->args), buf + cursor,
                          end - cursor);
            if (end - cursor >= sizeof(rule->args)) {
                Log(kOwner, "rules: a rule line is too long, its end was cut off");
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, buf);
}

void ReadAllSettingsFromIni(bool initial_load) {
    char settings[MAX_PATH];
    if (!BuildSettingsPath(settings, sizeof(settings), "reabandoned_settings.ini")) {
        return;
    }
    auto read_key = [&](const char* s1, const char* k1, const char* s2, const char* k2, int fb) {
        char buf[32] = {};
        GetPrivateProfileStringA(s1, k1, "", buf, sizeof(buf), settings);
        if (buf[0]) return std::atoi(buf);
        if (s2 && k2) {
            GetPrivateProfileStringA(s2, k2, "", buf, sizeof(buf), settings);
            if (buf[0]) return std::atoi(buf);
        }
        return fb;
    };

    g_setting_overlay_ui = GetPrivateProfileIntA("ui", "overlay_ui", 1, settings) != 0;
    g_scourge_monitor_enabled = g_setting_overlay_ui;
    g_raw_stock_ticker = GetPrivateProfileIntA("ui", "stock_ticker", 1, settings) != 0;
    g_raw_module_panel = GetPrivateProfileIntA("ui", "module_panel", 1, settings) != 0;
    {
        char erzat_ui[16] = {};
        GetPrivateProfileStringA("ui", "erzat_ui", "analog", erzat_ui, sizeof(erzat_ui), settings);
        if (lstrcmpiA(erzat_ui, "classic") == 0) g_setting_erzat_ui_mode = 2;
        else if (lstrcmpiA(erzat_ui, "device") == 0) g_setting_erzat_ui_mode = 1;
        else g_setting_erzat_ui_mode = 0;
    }
    g_raw_class_ui = read_key("classes", "unlock_ui", "ui", "class_unlock_ui", 1) != 0;
    g_setting_ui_scale = GetPrivateProfileIntA("ui", "ui_scale", 100, settings);
    g_raw_card_menu = GetPrivateProfileIntA("ui", "card_menu", 1, settings) != 0;
    g_raw_card_fx = GetPrivateProfileIntA("ui", "card_fx", 1, settings) != 0;
    g_raw_tainted_collar_ui = read_key("classes", "collar_ui", "ui", "tainted_collar_ui", 1) != 0;
    g_setting_swf_ui_pref = GetPrivateProfileIntA("ui", "swf_ui", 1, settings) != 0;
    if (initial_load) {
        g_setting_swf_ui = g_setting_swf_ui_pref;
    }

    g_setting_house_enabled = read_key("house", "enabled", "house", "house_enabled", 1) != 0;
    g_raw_house_overhaul = read_key("house", "overhaul", "house", "house_overhaul", 1) != 0;
    g_raw_house_bonds = read_key("house", "bonds", "house", "house_bonds", 1) != 0;
    g_raw_house_lively = read_key("house", "lively", "house", "house_lively", 1) != 0;
    g_setting_house_lively_seconds = read_key("house", "lively_pace", "house", "house_lively_seconds", 9);
    g_raw_house_soap_opera = read_key("house", "soap_opera", "house", "house_soap_opera", 1) != 0;
    g_setting_house_soap_opera_chance = read_key("house", "soap_chance", "house", "house_soap_opera_chance", 75);
    g_raw_house_class_gimmicks = read_key("house", "class_gimmicks", "house", "house_class_gimmicks", 1) != 0;
    g_raw_house_class_idles = read_key("house", "class_idles", "house", "house_class_idles", 1) != 0;
    g_raw_house_cat_poses = read_key("house", "cat_poses", "house", "house_cat_poses", 1) != 0;
    g_raw_house_cat_talk = read_key("house", "cat_talk", "house", "house_cat_talk", 1) != 0;
    g_raw_house_radio = read_key("house", "radio", "house", "house_radio", 1) != 0;
    g_raw_house_extra_npcs = read_key("house", "extra_npcs", "house", "house_extra_npcs", 1) != 0;
    g_raw_house_zoom_camera = read_key("house", "zoom_camera", "house", "house_zoom_camera", 1) != 0;
    g_raw_house_overview_heads = read_key("house", "menu_heads", "house", "house_overview_heads", 1) != 0;
    g_setting_lunatic_ceiling_chance = read_key("house", "ceiling_chance", "house", "lunatic_ceiling_chance", -1);
    g_setting_asymmetric_kittens = read_key("house", "asymmetric_kittens", "gameplay", "asymmetric_kittens", 75);

    g_setting_butch_hints = read_key("classes", "butch_hints", "gameplay", "butch_hints", 1) != 0;
    g_setting_unlock_all = read_key("classes", "unlock_all", "gameplay", "unlock_all_classes", 0) != 0;
    g_setting_levelup_spinner = read_key("classes", "levelup_bg", "classes", "levelup_spinner", 1) != 0;
    g_setting_extra_passive_levelups = read_key("classes", "extra_passives", "classes", "extra_passive_levelups", 1) != 0;
    g_setting_soggy_cat = read_key("classes", "soggy_cat", "gameplay", "soggy_cat",
                                   GetPrivateProfileIntA("fun", "soggy_cat", 0, settings)) != 0;
    g_setting_spirit_debug = read_key("classes", "spirit_debug", "gameplay", "guardian_spirit_debug", 0) != 0;

    g_setting_enable_wip = read_key("world", "enable_wip", "gameplay", "enable_wip", 0) != 0;
    g_setting_custom_bosses = GetPrivateProfileIntA("world", "custom_bosses", 1, settings) != 0;
    g_setting_own_bosses_only = read_key("world", "only_mod_bosses", "gameplay", "only_reabandoned_bosses", 0) != 0;
    g_setting_boss_intro_quotes = read_key("world", "boss_quotes", "world", "boss_intro_quotes", 1) != 0;
    g_setting_map_edges = read_key("world", "map_borders", "world", "map_edges", 1) != 0;

    g_setting_sounds = GetPrivateProfileIntA("gameplay", "sounds", 1, settings) != 0;
    g_setting_skip_animations = read_key("gameplay", "fast_anims", "gameplay", "skip_animations", 0) != 0;
    g_setting_missing_ability_guard = read_key("gameplay", "missing_guard", "gameplay", "missing_ability_guard", 1) != 0;
    g_setting_missing_ability_warn = read_key("gameplay", "missing_popups", "gameplay", "missing_ability_warn", 1) != 0;
    g_setting_indecisive_chance = GetPrivateProfileIntA("gameplay", "indecisive_chance", -1, settings);
    g_setting_main_character_chance = read_key("gameplay", "main_char_chance", "gameplay", "main_character_chance", -1);

    g_key_settings_menu = ReadKeySetting(settings, "settings_menu", "F9",
                                         g_key_settings_menu_name, sizeof(g_key_settings_menu_name));
    g_key_card_menu = ReadKeySetting(settings, "card_menu", "U",
                                     g_key_card_menu_name, sizeof(g_key_card_menu_name));
    g_key_card_left = ReadKeySetting(settings, "card_left", "LEFT",
                                     g_key_card_left_name, sizeof(g_key_card_left_name));
    g_key_card_right = ReadKeySetting(settings, "card_right", "RIGHT",
                                      g_key_card_right_name, sizeof(g_key_card_right_name));
    g_key_card_pick = ReadKeySetting(settings, "card_pick", "ENTER",
                                     g_key_card_pick_name, sizeof(g_key_card_pick_name));
    g_key_card_close = ReadKeySetting(settings, "card_close", "ESCAPE",
                                      g_key_card_close_name, sizeof(g_key_card_close_name));

    SyncDerivedUiSettings();
    if (initial_load) {
        CaptureRestartSnapshot();
    }
}

void ApplyLiveSettingsToSubsystems() {
    SyncDerivedUiSettings();
    g_scourge_monitor_enabled = g_setting_overlay_ui;
    g_house_lively.every_sec = g_setting_house_lively_seconds;
    g_house_soap.chance = g_setting_house_soap_opera_chance;
    g_live.heads_on = g_setting_house_overview_heads;
    g_missing_ability_warn = g_setting_missing_ability_warn;
}

bool WriteAllSettingsToIni() {
    if (g_scratchpost_discovered && !ScratchpostContent()) return false;
    char settings[MAX_PATH];
    if (!BuildSettingsPath(settings, sizeof(settings), "reabandoned_settings.ini")) {
        return false;
    }
    auto write_int = [&](const char* sec, const char* key, int val) {
        char buf[32];
        wsprintfA(buf, "%d", val);
        return WritePrivateProfileStringA(sec, key, buf, settings) != 0;
    };
    bool ok = true;
    ok = write_int("house", "enabled", g_setting_house_enabled ? 1 : 0) && ok;
    ok = write_int("house", "overhaul", g_raw_house_overhaul ? 1 : 0) && ok;
    ok = write_int("house", "bonds", g_raw_house_bonds ? 1 : 0) && ok;
    ok = write_int("house", "lively", g_raw_house_lively ? 1 : 0) && ok;
    ok = write_int("house", "lively_pace", g_setting_house_lively_seconds) && ok;
    ok = write_int("house", "soap_opera", g_raw_house_soap_opera ? 1 : 0) && ok;
    ok = write_int("house", "soap_chance", g_setting_house_soap_opera_chance) && ok;
    ok = write_int("house", "class_gimmicks", g_raw_house_class_gimmicks ? 1 : 0) && ok;
    ok = write_int("house", "class_idles", g_raw_house_class_idles ? 1 : 0) && ok;
    ok = write_int("house", "cat_poses", g_raw_house_cat_poses ? 1 : 0) && ok;
    ok = write_int("house", "cat_talk", g_raw_house_cat_talk ? 1 : 0) && ok;
    ok = write_int("house", "radio", g_raw_house_radio ? 1 : 0) && ok;
    ok = write_int("house", "extra_npcs", g_raw_house_extra_npcs ? 1 : 0) && ok;
    ok = write_int("house", "zoom_camera", g_raw_house_zoom_camera ? 1 : 0) && ok;
    ok = write_int("house", "menu_heads", g_raw_house_overview_heads ? 1 : 0) && ok;
    if (g_setting_lunatic_ceiling_chance >= 0) {
        ok = write_int("house", "ceiling_chance", g_setting_lunatic_ceiling_chance) && ok;
    }
    ok = write_int("house", "asymmetric_kittens", g_setting_asymmetric_kittens) && ok;

    ok = write_int("classes", "unlock_all", g_setting_unlock_all ? 1 : 0) && ok;
    ok = write_int("classes", "butch_hints", g_setting_butch_hints ? 1 : 0) && ok;
    ok = write_int("classes", "collar_ui", g_raw_tainted_collar_ui ? 1 : 0) && ok;
    ok = write_int("classes", "unlock_ui", g_raw_class_ui ? 1 : 0) && ok;
    ok = write_int("classes", "levelup_bg", g_setting_levelup_spinner ? 1 : 0) && ok;
    ok = write_int("classes", "extra_passives", g_setting_extra_passive_levelups ? 1 : 0) && ok;
    ok = write_int("classes", "soggy_cat", g_setting_soggy_cat ? 1 : 0) && ok;
    ok = write_int("classes", "spirit_debug", g_setting_spirit_debug ? 1 : 0) && ok;

    ok = write_int("world", "enable_wip", g_setting_enable_wip ? 1 : 0) && ok;
    ok = write_int("world", "custom_bosses", g_setting_custom_bosses ? 1 : 0) && ok;
    ok = write_int("world", "only_mod_bosses", g_setting_own_bosses_only ? 1 : 0) && ok;
    ok = write_int("world", "boss_quotes", g_setting_boss_intro_quotes ? 1 : 0) && ok;
    ok = write_int("world", "map_borders", g_setting_map_edges ? 1 : 0) && ok;

    ok = write_int("gameplay", "sounds", g_setting_sounds ? 1 : 0) && ok;
    ok = write_int("gameplay", "fast_anims", g_setting_skip_animations ? 1 : 0) && ok;
    ok = write_int("gameplay", "missing_guard", g_setting_missing_ability_guard ? 1 : 0) && ok;
    ok = write_int("gameplay", "missing_popups", g_setting_missing_ability_warn ? 1 : 0) && ok;
    if (g_setting_indecisive_chance >= 0) {
        ok = write_int("gameplay", "indecisive_chance", g_setting_indecisive_chance) && ok;
    }
    if (g_setting_main_character_chance >= 0) {
        ok = write_int("gameplay", "main_char_chance", g_setting_main_character_chance) && ok;
    }

    ok = write_int("ui", "overlay_ui", g_setting_overlay_ui ? 1 : 0) && ok;
    ok = write_int("ui", "stock_ticker", g_raw_stock_ticker ? 1 : 0) && ok;
    ok = write_int("ui", "module_panel", g_raw_module_panel ? 1 : 0) && ok;
    const char* erzat = g_setting_erzat_ui_mode == 2 ? "classic"
                                                     : (g_setting_erzat_ui_mode == 1 ? "device" : "analog");
    ok = (WritePrivateProfileStringA("ui", "erzat_ui", erzat, settings) != 0) && ok;
    ok = write_int("ui", "ui_scale", g_setting_ui_scale) && ok;
    ok = write_int("ui", "card_menu", g_raw_card_menu ? 1 : 0) && ok;
    ok = write_int("ui", "card_fx", g_raw_card_fx ? 1 : 0) && ok;
    ok = write_int("ui", "swf_ui", g_setting_swf_ui_pref ? 1 : 0) && ok;

    ok = (WritePrivateProfileStringA("controls", "settings_menu", g_key_settings_menu_name, settings) != 0) && ok;
    ok = (WritePrivateProfileStringA("controls", "card_menu", g_key_card_menu_name, settings) != 0) && ok;
    ok = (WritePrivateProfileStringA("controls", "card_left", g_key_card_left_name, settings) != 0) && ok;
    ok = (WritePrivateProfileStringA("controls", "card_right", g_key_card_right_name, settings) != 0) && ok;
    ok = (WritePrivateProfileStringA("controls", "card_pick", g_key_card_pick_name, settings) != 0) && ok;
    ok = (WritePrivateProfileStringA("controls", "card_close", g_key_card_close_name, settings) != 0) && ok;
    return ok;
}

void LoadGimmickRules() {
    if (ScratchpostContent() || !g_scratchpost_discovered)
        ReadGimmickRuleFile("class_gimmicks_rules.txt");
    if (g_scratchpost_discovered) {
        ScratchpostReadConsumers();
    } else {
        char data[MAX_PATH];
        if (BuildConfigPath(data,sizeof(data),"..\\data")) LoadGonParts(data);
        LoadMechanicBlocks();
    }
    if (ScratchpostContent() || !g_scratchpost_discovered) ReadAllSettingsFromIni(true);
    BuildScourgeSignals();
    BuildElementStatusRules();
    BuildStatusGainRules();
    BuildAuraRules();
    BuildMiscRules();
    BuildBrainShellRules();
    BuildMineRules();
    BuildMissGainRules();
    BuildModuleBonusRules();
    BuildTimerStatusRules();
    BuildCompressRules();
    BuildDukeRules();
    BuildEvolveAfterCastRules();
    BuildFreeRepeatRules();
    BuildTurnDisorderRules();
    BuildPreviewRules();
    BuildClassLookRules();
    BuildRunStatRules();
    BuildSinRules();
    BuildClairRules();
    BuildScourgeKitRules();
    BuildCableRules();
    BuildTempInjuryRules();
    BuildDownedInjuryRules();
    BuildInjuryCastRules();
    BuildInjuryCritRules();
    BuildInjurySpellRules();
    BuildInjuryTurnRules();
    BuildWeaponMoves();
    BuildHungerRules();
    BuildFuelRules();
    BuildPhaseRules();
    BuildThirdSideRules();
    BuildRevengeStatusRules();
    BuildDebuffRedirectRules();
    BuildStatusPowerRules();
    BuildDreamRules();
    BuildMinibossQuoteRule();
    BuildWipMapArtRules();
    BuildPickupChargeRules();
    BuildPickupCastRules();
    BuildPickupSwapRules();
    BuildElementSwapRules();
    BuildStatusTurnEndCastRules();
    BuildKitchenRules();
    BuildCatTalkRules();
    if (ScratchpostContent()) {
        BuildRadioRules();
        BuildNpcTabRules();
        BuildHouseCatPoseRules();
        BuildCatBondRules();
        BuildHouseNightRules();
        BuildHouseClassRules();
        BuildHouseLivelyRules();
        BuildHouseSoapOperaRules();
        BuildTestPanelRules();
        BuildHouseOverviewRules();
        BuildYardFurnitureRules();
    }

    BuildStanceLookRules();
    if (ScratchpostContent()) BuildNpcPeopleRules();
    BuildPocketRules();
    BuildPocketMods();
    BuildStatusCritRules();
    BuildStatusLeechRules();
    BuildExplosiveAttackRules();
    BuildMissingAbilityRules();
    BuildTrueProbabilityRules();
    BuildStreamerRules();
    BuildGrappleHoldRules();
    BuildWhistleRule();
    BuildStepHurtRules();
    BuildWalkAcheRules();
    BuildDisorderExtraRules();
    BuildNoBreedingRules();
    BuildBounceShotRules();
    BuildLaunchLandRules();
    BuildHoneyRules();
    BuildBeehiveExtraRules();
    BuildDieWithRules();
    BuildEnemyCardRules();
    BuildDrillEchoRules();
    BuildKnightMoveRules();
    BuildAnimVariantRules();
    BuildGuardPickRules();
    BuildSnakeBodyRules();
    BuildRefugeRules();
    BuildSelfHitRules();
    BuildMissileHomeRules();
    BuildDreamExtraRules();
    BuildInflictGainRules();
    BuildNoSpawnerHealRules();
    BuildBraceRefillRules();
    BuildHealthGateRules();
    BuildCarriedBombRules();
    BuildCandleSteerRules();
    BuildSceneShiftRules();
    BuildStomachRules();
    BuildWallSwapRules();
    BuildVisionRules();
    BuildRandomRollRules();
    BuildMapEdgeRules();
    BuildSpellMarkRules();
    BuildHiddenStatusRules();
    BuildAbilityKillRules();
    BuildTransformKeepHealthRules();
    BuildRebirthRules();
    BuildWaterRules();
    BuildCombatReactionRules();
    BuildStatusDamagePartRules();
    BuildStatusResourceRules();
    BuildBoardTriggerRules();
    BuildEncounterPartRules();
    BuildAdventureHookRules();
    BuildClassSlotRules();
    BuildClassSwfRules();
    BuildMapMusicRules();
    BuildOptionBarRules();
    BuildModularMechanicRules();
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "stock_market") && !g_stock_rule) {
            CopyRuleText(g_stock_passive, kIdBufSize, g_gimmick_rules[i].passive);
            g_stock_discount[0] = RuleArgInt(g_gimmick_rules[i].args, "discount1", 0);
            g_stock_discount[1] =
                RuleArgInt(g_gimmick_rules[i].args, "discount2", g_stock_discount[0]);
            g_stock_rule = true;
        }
        if (TextEquals(g_gimmick_rules[i].type, "force_basic_attack")) {
            g_force_basic_attack_rule = true;
        }
        if (TextEquals(g_gimmick_rules[i].type, "hit_counter")) {
            g_hit_counter_rule = true;
        }
        if (TextEquals(g_gimmick_rules[i].type, "class_unlock") &&
            g_class_unlock_count < kMaxClassUnlocks) {
            ClassUnlockRule& rule = g_class_unlocks[g_class_unlock_count];
            const char* args = g_gimmick_rules[i].args;
            CopyRuleText(rule.target, kIdBufSize, g_gimmick_rules[i].passive);
            GetRuleArg(args, "from", rule.from, sizeof(rule.from));
            GetRuleArg(args, "when", rule.when, sizeof(rule.when));
            GetRuleArg(args, "code", rule.code, sizeof(rule.code));
            GetRuleArg(args, "sound", rule.sound, sizeof(rule.sound));
            rule.amount = RuleArgInt(args, "amount", 0);
            GetRuleArg(args, "contains", rule.contains, sizeof(rule.contains));
            GetRuleArg(args, "field", rule.field, sizeof(rule.field));
            GetRuleArg(args, "unlock", rule.unlock, sizeof(rule.unlock));
            GetRuleArg(args, "screen", rule.screen, sizeof(rule.screen));
            rule.chance = RuleArgInt(args, "chance", 100);
            rule.glitch_ms = RuleArgInt(args, "glitch", 0);
            if (rule.target[0] && rule.from[0] && rule.when[0] &&
                (!TextEquals(rule.when, "code") || rule.code[0])) {
                ++g_class_unlock_count;
                g_unlock_counts_corpses =
                    g_unlock_counts_corpses || TextEquals(rule.when, "corpses");
            }
        }
        if (TextEquals(g_gimmick_rules[i].type, "class_hint") &&
            g_class_hint_count < kMaxClassHints) {
            ClassHintRule& hint = g_class_hints[g_class_hint_count];
            CopyRuleText(hint.base_key, sizeof(hint.base_key), g_gimmick_rules[i].passive);
            if (GetRuleArg(g_gimmick_rules[i].args, "key", hint.key, sizeof(hint.key)) ||
                GetRuleArg(g_gimmick_rules[i].args, "fallback", hint.key, sizeof(hint.key))) {
                GetRuleArg(g_gimmick_rules[i].args, "class", hint.target, sizeof(hint.target));
                ++g_class_hint_count;
            }
        }
        if (TextEquals(g_gimmick_rules[i].type, "overlay_test") &&
            TextEquals(g_gimmick_rules[i].passive, "on")) {
            g_overlay_enabled = true;
        }
        if (TextEquals(g_gimmick_rules[i].type, "board_overlay_test")) {
            g_board_test = TextEquals(g_gimmick_rules[i].passive, "on");
            const char* args = g_gimmick_rules[i].args;
            g_board_calib.cx = RuleArgInt(args, "cx", g_board_calib.cx);
            g_board_calib.cy = RuleArgInt(args, "cy", g_board_calib.cy);
            g_board_calib.tile = RuleArgInt(args, "tile", g_board_calib.tile);
            g_board_calib.ratio = RuleArgInt(args, "ratio", g_board_calib.ratio);
            g_board_calib.orient = RuleArgInt(args, "orient", g_board_calib.orient) & 7;
            g_board_grid = RuleArgInt(args, "grid", 0) != 0;
        }
    }
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        if (TextEquals(g_gimmick_rules[i].type, "profile") &&
            TextEquals(g_gimmick_rules[i].passive, "on")) {
            LARGE_INTEGER frequency;
            if (QueryPerformanceFrequency(&frequency) && frequency.QuadPart > 0) {
                g_profile_frequency = frequency.QuadPart;
                g_profile_enabled = true;
                Log(kOwner, "profile: timing is ON (rules file: profile on)");
            }
        }
        if (TextEquals(g_gimmick_rules[i].type, "probe_clips") &&
            TextEquals(g_gimmick_rules[i].passive, "on")) {
            g_probe_clips = true;
            Log(kOwner, "probe_clips: logging Shroud/Mask clips (rules file: probe_clips on)");
        }
    }
    if (ScratchpostContent()) AddBuiltInRunStartUnlocks();
    ApplyLiveSettingsToSubsystems();
}
