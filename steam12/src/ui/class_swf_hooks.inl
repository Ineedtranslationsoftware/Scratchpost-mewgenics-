constexpr std::uint32_t kClassSwfClearChildrenRva = 0x9BA750;
constexpr std::size_t kClassSwfShaderOverride = 0x98;
constexpr std::size_t kClassSwfLevelUpCatOffset = 0xA0;
constexpr std::size_t kClassSwfLevelUpDisplayOffset = 0xB0;
constexpr int kClassSwfLevelUpDisplayRendererOffset = 0x38;
using ClassSwfClearChildrenFn = void(__fastcall*)(void* clip);

enum ClassSwfSlotKind : int {
    kClassSwfNameTag = 0,
    kClassSwfMedallion = 1,
    kClassSwfCombatBg = 2,
};

struct ClassUiSymbolRule {
    int slot;
    char symbol[kIdBufSize];
    void* custom_def;
    void* probe_clip;
    bool checked;
    volatile LONG logged_swap;
    volatile LONG logged_missing;
};
ScratchpostList<ClassUiSymbolRule> g_class_ui_symbols = {};
int& g_class_ui_symbol_count = g_class_ui_symbols.count;

struct LevelUpLookRule {
    char class_name[kIdBufSize];
    char clip_symbol[kIdBufSize];
    int frame;
    float r, g, b;
    bool has_tint;
};
ScratchpostList<LevelUpLookRule> g_levelup_look_rules = {};
int& g_levelup_look_count = g_levelup_look_rules.count;

struct ClassSwfSavedDef {
    void* clip;
    void* vanilla_def;
};
struct ClassSwfSavedCx {
    void* clip;
    float cx[8];
};
constexpr int kMaxClassSwfSaved = 48;

struct ClassSwfRuntime {
    ClipGotoLabelFn original_goto_label;
    ClassSwfClearChildrenFn clear_children;
    ClassSwfSavedDef saved[3][kMaxClassSwfSaved];
    int saved_next[3];
    void* fallback_vanilla_def[3];
    ClassSwfSavedCx combat_bg_cx[kMaxClassSwfSaved];
    int combat_bg_cx_next;
    bool levelup_checked;
    bool levelup_ok;
    DisplayFindChildFn find_child;
    SwfGotoFrameFn goto_frame;
    volatile LONG logged_levelup;
    volatile LONG logged_levelup_missing;
};
ClassSwfRuntime g_class_swf = {};
thread_local bool g_in_class_swf_hook = false;

float ParseRuleFloat(const char* text, float fallback) {
    if (!text || !text[0]) return fallback;
    const char* p = text;
    while (*p == ' ' || *p == '_') ++p;
    float sign = 1.0f;
    if (*p == '-') { sign = -1.0f; ++p; }
    else if (*p == '+') { ++p; }
    bool any = false;
    double val = 0.0;
    while (*p >= '0' && *p <= '9') {
        any = true;
        val = val * 10.0 + (*p++ - '0');
    }
    if (*p == '.') {
        ++p;
        double frac = 0.1;
        while (*p >= '0' && *p <= '9') {
            any = true;
            val += (*p++ - '0') * frac;
            frac *= 0.1;
        }
    }
    if (!any) return fallback;
    return static_cast<float>(val * sign);
}

float NormalizeColorChannel(float v) {
    if (v > 1.001f) v /= 255.0f;
    if (v < 0.0f) v = 0.0f;
    if (v > 2.0f) v = 2.0f;
    return v;
}

void AddClassUiSymbol(int slot, const char* symbol) {
    if (!symbol || !symbol[0]) return;
    for (int i = 0; i < g_class_ui_symbol_count; ++i) {
        if (g_class_ui_symbols[i].slot == slot && TextEquals(g_class_ui_symbols[i].symbol, symbol)) {
            return;
        }
    }
    ClassUiSymbolRule entry = {};
    entry.slot = slot;
    CopyRuleText(entry.symbol, sizeof(entry.symbol), symbol);
    g_class_ui_symbols.Push(entry);
}

void BuildClassSwfRules() {
    g_class_ui_symbols.Clear();
    g_levelup_look_rules.Clear();
    for (int i = 0; i < g_gimmick_rule_count; ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (TextEquals(rule.type, "class_ui")) {
            char sym[kIdBufSize] = {};
            bool multi = false;
            if (GetRuleArg(rule.args, "icon", sym, sizeof(sym)) && sym[0]) {
                AddClassUiSymbol(kClassSwfNameTag, sym);
                multi = true;
            }
            if (GetRuleArg(rule.args, "name_tag", sym, sizeof(sym)) && sym[0]) {
                AddClassUiSymbol(kClassSwfNameTag, sym);
                multi = true;
            }
            if (GetRuleArg(rule.args, "medallion", sym, sizeof(sym)) && sym[0]) {
                AddClassUiSymbol(kClassSwfMedallion, sym);
                multi = true;
            }
            if (GetRuleArg(rule.args, "map_medallion", sym, sizeof(sym)) && sym[0]) {
                AddClassUiSymbol(kClassSwfMedallion, sym);
                multi = true;
            }
            if (GetRuleArg(rule.args, "combat_bg", sym, sizeof(sym)) && sym[0]) {
                AddClassUiSymbol(kClassSwfCombatBg, sym);
                multi = true;
            }
            if (!multi && rule.passive[0] && !TextEquals(rule.passive, "*")) {
                char slot_text[32] = {};
                GetRuleArg(rule.args, "slot", slot_text, sizeof(slot_text));
                if (TextEquals(slot_text, "medallion") || TextEquals(slot_text, "map_medallion")) {
                    AddClassUiSymbol(kClassSwfMedallion, rule.passive);
                } else if (TextEquals(slot_text, "combat_bg") || TextEquals(slot_text, "bg")) {
                    AddClassUiSymbol(kClassSwfCombatBg, rule.passive);
                } else {
                    AddClassUiSymbol(kClassSwfNameTag, rule.passive);
                }
            }
        } else if (TextEquals(rule.type, "levelup_look")) {
            if (!rule.passive[0]) continue;
            LevelUpLookRule out = {};
            CopyRuleText(out.class_name, sizeof(out.class_name), rule.passive);
            GetRuleArg(rule.args, "clip", out.clip_symbol, sizeof(out.clip_symbol));
            out.frame = RuleArgInt(rule.args, "frame", 0);
            if (out.frame < 0) out.frame = 0;
            out.r = 1.0f;
            out.g = 1.0f;
            out.b = 1.0f;
            char tint_buf[96] = {};
            if (GetRuleArg(rule.args, "tint", tint_buf, sizeof(tint_buf)) && tint_buf[0]) {
                char parts[4][32] = {};
                int pn = 0;
                const char* p = tint_buf;
                while (*p && pn < 3) {
                    while (*p == ',' || *p == ' ' || *p == '_') ++p;
                    if (!*p) break;
                    int len = 0;
                    while (*p && *p != ',' && *p != ' ' && *p != '_' && len < 31) {
                        parts[pn][len++] = *p++;
                    }
                    parts[pn][len] = 0;
                    ++pn;
                }
                if (pn >= 3) {
                    out.r = NormalizeColorChannel(ParseRuleFloat(parts[0], 1.0f));
                    out.g = NormalizeColorChannel(ParseRuleFloat(parts[1], 1.0f));
                    out.b = NormalizeColorChannel(ParseRuleFloat(parts[2], 1.0f));
                    out.has_tint = true;
                }
            }
            char ch_buf[32] = {};
            if (GetRuleArg(rule.args, "r", ch_buf, sizeof(ch_buf)) && ch_buf[0]) {
                out.r = NormalizeColorChannel(ParseRuleFloat(ch_buf, 1.0f));
                out.has_tint = true;
            }
            if (GetRuleArg(rule.args, "g", ch_buf, sizeof(ch_buf)) && ch_buf[0]) {
                out.g = NormalizeColorChannel(ParseRuleFloat(ch_buf, 1.0f));
                out.has_tint = true;
            }
            if (GetRuleArg(rule.args, "b", ch_buf, sizeof(ch_buf)) && ch_buf[0]) {
                out.b = NormalizeColorChannel(ParseRuleFloat(ch_buf, 1.0f));
                out.has_tint = true;
            }
            if (out.has_tint || out.clip_symbol[0]) {
                g_levelup_look_rules.Push(out);
            }
        }
    }
}

bool ClassSwfDefHasLabel(const void* def, const char* data, SIZE_T len) {
    if (!def || !data || !IsReadableAddress(def, 0x58)) {
        return false;
    }
    const auto* map = static_cast<const unsigned char*>(def) + 0x20;
    const void* head = *reinterpret_cast<const void* const*>(map + 0x08);
    const void* const* buckets = *reinterpret_cast<const void* const* const*>(map + 0x18);
    const std::uint64_t mask = *reinterpret_cast<const std::uint64_t*>(map + 0x30);
    if (!head || !buckets) {
        return false;
    }
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (SIZE_T i = 0; i < len; ++i) {
        hash = (hash ^ static_cast<unsigned char>(data[i])) * 0x100000001b3ULL;
    }
    const void* const* bucket = buckets + (mask & hash) * 2;
    if (!IsReadableAddress(bucket, sizeof(void*) * 2)) {
        return false;
    }
    const unsigned char* last = static_cast<const unsigned char*>(bucket[0]);
    const unsigned char* node = static_cast<const unsigned char*>(bucket[1]);
    if (!node || node == head) {
        return false;
    }
    for (int step = 0; step < 64 && node; ++step) {
        if (!IsReadableAddress(node, 0x30)) {
            return false;
        }
        SIZE_T key_len = 0;
        const char* key_data = StdStringData(node + 0x10, &key_len);
        if (key_data && key_len == len && (len == 0 || std::memcmp(key_data, data, len) == 0)) {
            return true;
        }
        if (node == last) {
            return false;
        }
        node = *reinterpret_cast<const unsigned char* const*>(node + 0x08);
    }
    return false;
}

void* ResolveClassUiDef(ClassUiSymbolRule& entry) {
    if (!entry.checked) {
        entry.checked = true;
        GameString symbol = {};
        if (!InitGameString(&symbol, entry.symbol)) {
            return nullptr;
        }
        unsigned char* probe =
            reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol);
        if (!probe || !IsReadableAddress(probe, kClipFrame + 4)) {
            if (InterlockedCompareExchange(&entry.logged_missing, 1, 0) == 0) {
                char msg[192];
                wsprintfA(msg, "class_ui: symbol '%s' not found in any loaded SWF", entry.symbol);
                Log(kOwner, msg);
            }
            return nullptr;
        }
        void* def = *reinterpret_cast<void**>(probe + kClipDefinition);
        if (!def || !IsReadableAddress(def, 0x58)) {
            return nullptr;
        }
        entry.probe_clip = probe;
        entry.custom_def = def;
        char msg[192];
        wsprintfA(msg, "class_ui: loaded SWF symbol '%s'", entry.symbol);
        Log(kOwner, msg);
    }
    return entry.custom_def;
}

bool ClassSwfIsOurDef(int slot, const void* def) {
    if (!def) return false;
    for (int i = 0; i < g_class_ui_symbol_count; ++i) {
        if (g_class_ui_symbols[i].slot == slot && g_class_ui_symbols[i].custom_def == def) {
            return true;
        }
    }
    return false;
}

void RememberClassSwfVanillaDef(int slot, void* clip, void* def) {
    g_class_swf.fallback_vanilla_def[slot] = def;
    for (int i = 0; i < kMaxClassSwfSaved; ++i) {
        if (g_class_swf.saved[slot][i].clip == clip) {
            if (!g_class_swf.saved[slot][i].vanilla_def) {
                g_class_swf.saved[slot][i].vanilla_def = def;
            }
            return;
        }
    }
    int& next = g_class_swf.saved_next[slot];
    g_class_swf.saved[slot][next] = {clip, def};
    next = (next + 1) % kMaxClassSwfSaved;
}

void* FindClassSwfVanillaDef(int slot, void* clip) {
    for (int i = 0; i < kMaxClassSwfSaved; ++i) {
        if (g_class_swf.saved[slot][i].clip == clip && g_class_swf.saved[slot][i].vanilla_def) {
            return g_class_swf.saved[slot][i].vanilla_def;
        }
    }
    return g_class_swf.fallback_vanilla_def[slot];
}

void RememberClassSwfCombatBgCx(unsigned char* clip) {
    if (!IsReadableAddress(clip + kDoColorMult, sizeof(float) * 8)) return;
    for (int i = 0; i < kMaxClassSwfSaved; ++i) {
        if (g_class_swf.combat_bg_cx[i].clip == clip) return;
    }
    ClassSwfSavedCx& dst = g_class_swf.combat_bg_cx[g_class_swf.combat_bg_cx_next];
    dst.clip = clip;
    std::memcpy(dst.cx, clip + kDoColorMult, sizeof(dst.cx));
    g_class_swf.combat_bg_cx_next = (g_class_swf.combat_bg_cx_next + 1) % kMaxClassSwfSaved;
}

void RestoreClassSwfCombatBgCx(unsigned char* clip) {
    if (!IsWritableAddress(clip + kDoColorMult, sizeof(float) * 8)) return;
    for (int i = 0; i < kMaxClassSwfSaved; ++i) {
        if (g_class_swf.combat_bg_cx[i].clip == clip) {
            std::memcpy(clip + kDoColorMult, g_class_swf.combat_bg_cx[i].cx, sizeof(float) * 8);
            return;
        }
    }
    const float vanilla_default[8] = {0.25f, 0.25f, 0.25f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    std::memcpy(clip + kDoColorMult, vanilla_default, sizeof(vanilla_default));
}

bool IsVanillaClassSwfCombatBgDef(const void* def) {
    return ClassSwfDefHasLabel(def, "Hunter", 6) &&
           ClassSwfDefHasLabel(def, "Colorless", 9) &&
           ClassSwfDefHasLabel(def, "Jester", 6);
}

void SwapClassSwfClipDef(unsigned char* clip, void* target_def) {
    *reinterpret_cast<void**>(clip + kClipDefinition) = target_def;
    g_class_swf.clear_children(clip);
    *reinterpret_cast<int*>(clip + kClipFrame) = -1;
}

void ClassSwfMaybeSwapIcon(int slot, unsigned char* clip, const GameString* label) {
    SIZE_T len = 0;
    const char* data = StdStringData(label, &len);
    if (!data || len == 0 || !IsWritableAddress(clip, kClipFrame + 4)) return;
    void* cur_def = *reinterpret_cast<void**>(clip + kClipDefinition);
    if (!cur_def) return;
    if (ClassSwfDefHasLabel(cur_def, data, len)) return;

    const bool on_ours = ClassSwfIsOurDef(slot, cur_def);
    for (int i = 0; i < g_class_ui_symbol_count; ++i) {
        ClassUiSymbolRule& entry = g_class_ui_symbols[i];
        if (entry.slot != slot) continue;
        void* custom_def = ResolveClassUiDef(entry);
        if (custom_def && ClassSwfDefHasLabel(custom_def, data, len)) {
            if (!on_ours) {
                RememberClassSwfVanillaDef(slot, clip, cur_def);
            }
            SwapClassSwfClipDef(clip, custom_def);
            if (InterlockedCompareExchange(&entry.logged_swap, 1, 0) == 0) {
                char msg[192];
                wsprintfA(msg, "class_ui: swapped clip to '%s'", entry.symbol);
                Log(kOwner, msg);
            }
            return;
        }
    }
    if (on_ours) {
        void* vanilla_def = FindClassSwfVanillaDef(slot, clip);
        if (vanilla_def) {
            SwapClassSwfClipDef(clip, vanilla_def);
        }
    }
}

void ClassSwfMaybeSwapCombatBg(unsigned char* clip, const GameString* label) {
    SIZE_T len = 0;
    const char* data = StdStringData(label, &len);
    if (!data || len == 0 || !IsWritableAddress(clip, kClipFrame + 4)) return;
    void* cur_def = *reinterpret_cast<void**>(clip + kClipDefinition);
    if (!cur_def) return;

    const bool on_ours = ClassSwfIsOurDef(kClassSwfCombatBg, cur_def);
    if (!on_ours && !IsVanillaClassSwfCombatBgDef(cur_def)) {
        return;
    }
    for (int i = 0; i < g_class_ui_symbol_count; ++i) {
        ClassUiSymbolRule& entry = g_class_ui_symbols[i];
        if (entry.slot != kClassSwfCombatBg) continue;
        void* custom_def = ResolveClassUiDef(entry);
        if (custom_def && ClassSwfDefHasLabel(custom_def, data, len)) {
            if (cur_def != custom_def) {
                if (!on_ours) {
                    RememberClassSwfVanillaDef(kClassSwfCombatBg, clip, cur_def);
                    RememberClassSwfCombatBgCx(clip);
                }
                SwapClassSwfClipDef(clip, custom_def);
                if (InterlockedCompareExchange(&entry.logged_swap, 1, 0) == 0) {
                    char msg[192];
                    wsprintfA(msg, "class_ui: swapped CombatMenu.bg to '%s'", entry.symbol);
                    Log(kOwner, msg);
                }
            }
            if (IsWritableAddress(clip + kClassSwfShaderOverride, sizeof(void*))) {
                *reinterpret_cast<void**>(clip + kClassSwfShaderOverride) = nullptr;
            }
            if (IsWritableAddress(clip + kDoColorMult, sizeof(float) * 8)) {
                const float identity[8] = {1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
                std::memcpy(clip + kDoColorMult, identity, sizeof(identity));
            }
            return;
        }
    }
    if (on_ours) {
        void* vanilla_def = FindClassSwfVanillaDef(kClassSwfCombatBg, clip);
        if (vanilla_def) {
            SwapClassSwfClipDef(clip, vanilla_def);
            RestoreClassSwfCombatBgCx(clip);
        }
    }
}

void __fastcall Hook_ClassSwfGotoLabel(void* clip, GameString* label) {
    if (!g_in_class_swf_hook && g_class_ui_symbol_count > 0 && clip && label &&
        IsReadableAddress(static_cast<const char*>(clip) + kDoName, sizeof(void*))) {
        const char* name =
            *reinterpret_cast<const char* const*>(static_cast<const char*>(clip) + kDoName);
        if (name && IsReadableAddress(name, 3)) {
            if (name[0] == 'b' && name[1] == 'g' && name[2] == '\0') {
                g_in_class_swf_hook = true;
                ClassSwfMaybeSwapCombatBg(static_cast<unsigned char*>(clip), label);
                g_in_class_swf_hook = false;
            } else if (name[0] == 'c' && IsReadableAddress(name, 10)) {
                if (IsReadableAddress(name, 11) && TextEquals(name, "class_icon")) {
                    g_in_class_swf_hook = true;
                    ClassSwfMaybeSwapIcon(kClassSwfNameTag, static_cast<unsigned char*>(clip), label);
                    g_in_class_swf_hook = false;
                } else if (TextEquals(name, "classicon")) {
                    g_in_class_swf_hook = true;
                    ClassSwfMaybeSwapIcon(kClassSwfMedallion, static_cast<unsigned char*>(clip), label);
                    g_in_class_swf_hook = false;
                }
            }
        }
    }
    g_class_swf.original_goto_label(clip, label);
}

void InstallClassSwfHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    if (g_class_ui_symbol_count <= 0) {
        return;
    }
    void* clear_fn = reinterpret_cast<void*>(game_base + kClassSwfClearChildrenRva);
    if (!PrologueMatches(game_base, kCreateClipRva, kExpectedCreateClipPrologue,
                         sizeof(kExpectedCreateClipPrologue)) ||
        !IsExecutableAddress(clear_fn, 16) ||
        !(PrologueMatches(game_base, kClipGotoLabelRva, kExpectedClipGotoLabelPrologue,
                          sizeof(kExpectedClipGotoLabelPrologue)) ||
          IsMewjectorHookEntry(game_base, kClipGotoLabelRva))) {
        Log(kOwner, "class_ui: clip function bytes did not match; custom class SWF swaps off");
        return;
    }
    void* original = nullptr;
    if (api.install_hook(kClipGotoLabelRva, 0, reinterpret_cast<void*>(&Hook_ClassSwfGotoLabel),
                         &original, 25, kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_class_swf.original_goto_label = reinterpret_cast<ClipGotoLabelFn>(original);
        g_class_swf.clear_children = reinterpret_cast<ClassSwfClearChildrenFn>(clear_fn);
        char msg[128];
        wsprintfA(msg, "class_ui: installed SWF class icon/medallion/bg hook (%d registered symbols)",
                  g_class_ui_symbol_count);
        Log(kOwner, msg);
    } else {
        Log(kOwner, "class_ui: failed to install ClipGotoLabel hook");
    }
}

bool LevelUpLookCallsOk() {
    if (!g_class_swf.levelup_checked) {
        g_class_swf.levelup_checked = true;
        g_class_swf.levelup_ok =
            g_game_base &&
            PrologueMatches(g_game_base, kDisplayFindChildRva, kExpectedDisplayFindChildPrologue,
                            sizeof(kExpectedDisplayFindChildPrologue)) &&
            PrologueMatches(g_game_base, kCreateClipRva, kExpectedCreateClipPrologue,
                            sizeof(kExpectedCreateClipPrologue)) &&
            PrologueMatches(g_game_base, kAddChildRva, kExpectedAddChildPrologue,
                            sizeof(kExpectedAddChildPrologue)) &&
            PrologueMatches(g_game_base, kCopyPlacementRva, kExpectedCopyPlacementPrologue,
                            sizeof(kExpectedCopyPlacementPrologue)) &&
            PrologueMatches(g_game_base, kSwfGotoFrameRva, kExpectedSwfGotoFramePrologue,
                            sizeof(kExpectedSwfGotoFramePrologue));
        if (g_class_swf.levelup_ok) {
            g_class_swf.find_child =
                reinterpret_cast<DisplayFindChildFn>(g_game_base + kDisplayFindChildRva);
            g_class_swf.goto_frame =
                reinterpret_cast<SwfGotoFrameFn>(g_game_base + kSwfGotoFrameRva);
        }
    }
    return g_class_swf.levelup_ok;
}

const LevelUpLookRule* FindLevelUpLookRule(const char* cat) {
    if (g_levelup_look_count <= 0 || !cat ||
        !IsReadableAddress(cat + kCatDataClassStringOffset, sizeof(GameString))) {
        return nullptr;
    }
    for (int i = 0; i < g_levelup_look_count; ++i) {
        if (StdStringEquals(cat + kCatDataClassStringOffset, g_levelup_look_rules[i].class_name)) {
            return &g_levelup_look_rules[i];
        }
    }
    return nullptr;
}

void LevelUpLookApply(void* screen) {
    if (g_levelup_look_count <= 0 || !screen || !LevelUpLookCallsOk()) {
        return;
    }
    const char* cat = nullptr;
    void* display = nullptr;
    if (!ReadAt(screen, kClassSwfLevelUpCatOffset, &cat) || !cat ||
        !ReadAt(screen, kClassSwfLevelUpDisplayOffset, &display) || !display) {
        return;
    }
    const LevelUpLookRule* style = FindLevelUpLookRule(cat);
    void* renderer = nullptr;
    void* root = nullptr;
    if (!ReadAt(display, kClassSwfLevelUpDisplayRendererOffset, &renderer) || !renderer ||
        !ReadAt(renderer, kRendererClip, &root) || !root) {
        return;
    }
    static const char kSpinPath[] = "spinnerbg";
    GameShortString path = {};
    for (int i = 0; kSpinPath[i]; ++i) path.buf[i] = kSpinPath[i];
    path.size = sizeof(kSpinPath) - 1;
    path.capacity = 15;
    unsigned char* spinner =
        static_cast<unsigned char*>(g_class_swf.find_child(renderer, &path));
    if (!spinner || !IsWritableAddress(spinner, kClipFrame + 4)) {
        return;
    }
    const int count = ClipChildCount(spinner);
    unsigned char* const* slots = ClipChildren(spinner);
    if (count <= 1 || !slots || !IsReadableAddress(slots, static_cast<std::size_t>(count) * sizeof(void*))) {
        return;
    }
    static constexpr const char kPrefix[] = "sp_lu_";
    for (int i = 0; i < count && i < 64; ++i) {
        unsigned char* ch = slots[i];
        if (!ch || !IsReadableAddress(ch + kDoName, sizeof(void*))) continue;
        const char* nm = *reinterpret_cast<const char* const*>(ch + kDoName);
        if (nm && IsReadableAddress(nm, 7) && MemoryEquals(nm, kPrefix, 6)) {
            if (IsWritableAddress(ch + kDoFlags, 1)) {
                ch[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
            }
        }
    }
    if (!style) {
        return;
    }
    unsigned char* paper = slots[1];
    if (!paper || !IsWritableAddress(paper + kDoColorMult, sizeof(float) * 8)) {
        return;
    }
    if (style->has_tint) {
        float* pcx = reinterpret_cast<float*>(paper + kDoColorMult);
        pcx[0] = style->r;
        pcx[1] = style->g;
        pcx[2] = style->b;
        pcx[3] = 1.0f;
        pcx[4] = 0.0f;
        pcx[5] = 0.0f;
        pcx[6] = 0.0f;
        pcx[7] = 0.0f;
    }
    if (!style->clip_symbol[0]) {
        return;
    }
    static char tag_pool[16][kIdBufSize + 8] = {};
    static int tag_pool_count = 0;
    char want_tag[kIdBufSize + 8] = {};
    wsprintfA(want_tag, "sp_lu_%s", style->clip_symbol);
    const char* stable_tag = nullptr;
    for (int i = 0; i < tag_pool_count; ++i) {
        if (TextEquals(tag_pool[i], want_tag)) {
            stable_tag = tag_pool[i];
            break;
        }
    }
    if (!stable_tag && tag_pool_count < 16) {
        lstrcpynA(tag_pool[tag_pool_count], want_tag, sizeof(tag_pool[0]));
        stable_tag = tag_pool[tag_pool_count++];
    }
    if (!stable_tag) return;

    unsigned char* icons = nullptr;
    for (int i = 0; i < count && i < 64; ++i) {
        unsigned char* ch = slots[i];
        if (!ch || !IsReadableAddress(ch + kDoName, sizeof(void*))) continue;
        const char* nm = *reinterpret_cast<const char* const*>(ch + kDoName);
        if (nm && IsReadableAddress(nm, 7) && TextEquals(nm, stable_tag)) {
            icons = ch;
            break;
        }
    }
    if (!icons) {
        GameString symbol;
        if (!InitGameString(&symbol, style->clip_symbol)) {
            return;
        }
        icons = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol);
        if (!icons || !IsWritableAddress(icons, kClipFrame + 4)) {
            if (InterlockedCompareExchange(&g_class_swf.logged_levelup_missing, 1, 0) == 0) {
                char msg[192];
                wsprintfA(msg, "levelup_look: clip '%s' not found in loaded SWFs", style->clip_symbol);
                Log(kOwner, msg);
            }
            return;
        }
        reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(icons, paper);
        float* m = reinterpret_cast<float*>(icons + kDoMatrix);
        m[0] = 1.0f; m[1] = 1.0f; m[2] = 0.0f; m[3] = 0.0f; m[4] = 0.0f; m[5] = 0.0f;
        float* icx = reinterpret_cast<float*>(icons + kDoColorMult);
        for (int i = 0; i < 4; ++i) {
            icx[i] = 1.0f;
            icx[4 + i] = 0.0f;
        }
        *reinterpret_cast<const char**>(icons + kDoName) = stable_tag;
        icons[kDoFlags] |= kDoVisible;
        reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(spinner, icons, false);
        LogOnce(&g_class_swf.logged_levelup, kOwner, "levelup_look: mounted custom clip inside spinnerbg");
    }
    if (*reinterpret_cast<const int*>(icons + kClipFrame) != style->frame && g_class_swf.goto_frame) {
        g_class_swf.goto_frame(icons, style->frame);
    }
    icons[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
    icons[kDoFlags] |= kDoVisible;
}
