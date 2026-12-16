constexpr std::uint32_t kFindChildByNameRva = 0x5B690;
constexpr unsigned char kExpectedFindChildByNamePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10, 0x57, 0x48,
};
constexpr std::uint32_t kClipHasLabelRva = 0x9CAED0;
constexpr unsigned char kExpectedClipHasLabelPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48,
};
constexpr std::uint32_t kWideStringAssignRva = 0x5C460;
constexpr unsigned char kExpectedWideStringAssignPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89,
};
using FindChildByNameFn = unsigned char*(__fastcall*)(void* clip, GameString* name);
using ClipHasLabelFn = bool(__fastcall*)(void* clip, GameString* label);
using WideStringAssignFn = void*(__fastcall*)(void* wide, const wchar_t* text,
                                              unsigned long long length);

constexpr int kMaxPreviewRules = 4;
constexpr int kMaxPreviewIcons = 32;
constexpr int kPreviewTextCap = 160;
constexpr std::size_t kCombatButtonClipOffset = 0x48;
constexpr std::size_t kCombatButtonTooltipDesc = 0x1D8;

struct PreviewRule {
    char passive[kIdBufSize];
    int depth[2];
    char label[64];
    char then[64];
    bool icon;
    float icon_scale, icon_x, icon_y, icon_step;
};
PreviewRule g_preview_rules[kMaxPreviewRules] = {};
int g_preview_rule_count = 0;

struct PreviewIcon {
    void* button;
    int index;
    unsigned char* host;
    unsigned char* clip;
    char label[kIdBufSize];
};
PreviewIcon g_preview_icons[kMaxPreviewIcons] = {};
int g_preview_icon_next = 0;

struct PreviewCalls {
    bool checked, ok;
    CreateClipFn create;
    AddChildFn add_child;
    FindChildByNameFn find_child;
    ClipHasLabelFn has_label;
    ClipGotoLabelFn goto_label;
    WideStringAssignFn assign;
    CopyPlacementFn copy_placement;
};
PreviewCalls g_preview_calls = {};
bool g_preview_icons_failed = false;

struct PreviewCache {
    void* button;
    int count;
    char ids[kEvolveQueueDepth][kIdBufSize];
    char labels[kEvolveQueueDepth][kIdBufSize];
    wchar_t line[kPreviewTextCap];
    int length;
};
constexpr int kMaxPreviewCaches = 16;
PreviewCache g_preview_caches[kMaxPreviewCaches] = {};
int g_preview_cache_next = 0;
volatile LONG g_logged_preview_calls = 0;

volatile LONG g_logged_preview_tooltip = 0;
volatile LONG g_logged_preview_icon = 0;

void BuildPreviewRules() {
    g_preview_rule_count = 0;
    for (int i = 0; i < g_gimmick_rule_count && g_preview_rule_count < kMaxPreviewRules;
         ++i) {
        const GimmickRule& rule = g_gimmick_rules[i];
        if (!TextEquals(rule.type, "evolve_preview")) {
            continue;
        }
        PreviewRule& out = g_preview_rules[g_preview_rule_count];
        out = {};
        CopyRuleText(out.passive, kIdBufSize, rule.passive);
        out.depth[0] = RuleArgInt(rule.args, "depth1", 1);
        out.depth[1] = RuleArgInt(rule.args, "depth2", out.depth[0]);
        GetRuleArg(rule.args, "label", out.label, sizeof(out.label));
        GetRuleArg(rule.args, "then", out.then, sizeof(out.then));
        char flag[16] = {};
        out.icon = !GetRuleArg(rule.args, "icon", flag, sizeof(flag)) || !TextEquals(flag, "false");
        out.icon_scale = RuleArgInt(rule.args, "icon_scale", 42) / 100.0f;
        out.icon_x = static_cast<float>(RuleArgInt(rule.args, "icon_x", 40));
        out.icon_y = static_cast<float>(RuleArgInt(rule.args, "icon_y", 36));
        out.icon_step = static_cast<float>(RuleArgInt(rule.args, "icon_step", 26));
        ++g_preview_rule_count;
    }
}

bool PreviewCallsReady() {
    PreviewCalls& c = g_preview_calls;
    if (!c.checked) {
        c.checked = true;
        c.ok = g_game_base &&
               PrologueMatches(g_game_base, kCreateClipRva, kExpectedCreateClipPrologue,
                               sizeof(kExpectedCreateClipPrologue)) &&
               PrologueMatches(g_game_base, kAddChildRva, kExpectedAddChildPrologue,
                               sizeof(kExpectedAddChildPrologue)) &&
               PrologueMatches(g_game_base, kFindChildByNameRva,
                               kExpectedFindChildByNamePrologue,
                               sizeof(kExpectedFindChildByNamePrologue)) &&
               PrologueMatches(g_game_base, kClipHasLabelRva, kExpectedClipHasLabelPrologue,
                               sizeof(kExpectedClipHasLabelPrologue)) &&
               (PrologueMatches(g_game_base, kClipGotoLabelRva, kExpectedClipGotoLabelPrologue,
                                sizeof(kExpectedClipGotoLabelPrologue)) ||
                IsMewjectorHookEntry(g_game_base, kClipGotoLabelRva)) &&
               PrologueMatches(g_game_base, kWideStringAssignRva,
                               kExpectedWideStringAssignPrologue,
                               sizeof(kExpectedWideStringAssignPrologue)) &&
               PrologueMatches(g_game_base, kCopyPlacementRva, kExpectedCopyPlacementPrologue,
                               sizeof(kExpectedCopyPlacementPrologue));
        if (c.ok) {
            c.create = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva);
            c.add_child = reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva);
            c.find_child = reinterpret_cast<FindChildByNameFn>(g_game_base + kFindChildByNameRva);
            c.has_label = reinterpret_cast<ClipHasLabelFn>(g_game_base + kClipHasLabelRva);
            c.goto_label = reinterpret_cast<ClipGotoLabelFn>(g_game_base + kClipGotoLabelRva);
            c.assign = reinterpret_cast<WideStringAssignFn>(g_game_base + kWideStringAssignRva);
            c.copy_placement = reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva);
        } else {
            LogOnce(&g_logged_preview_calls, kOwner,
                    "evolve_preview: clip/text function bytes did not match; preview off");
        }
    }
    return c.ok;
}

int FindPreviewRule(void* character, int* depth_out) {
    for (int i = 0; i < g_preview_rule_count; ++i) {
        int level = 1;
        if (CharacterHasPassive(character, g_preview_rules[i].passive, &level)) {
            *depth_out = g_preview_rules[i].depth[level >= 2 ? 1 : 0];
            return i;
        }
    }
    return -1;
}

struct GameWideString {
    union {
        wchar_t inline_text[8];
        wchar_t* heap;
    };
    unsigned long long size;
    unsigned long long capacity;
};

const wchar_t* WideStringText(const void* wide, unsigned long long* size_out) {
    const auto* s = static_cast<const GameWideString*>(wide);
    if (!s || !IsReadableAddress(s, sizeof(*s)) || s->size > 8192 || s->capacity < s->size) {
        return nullptr;
    }
    const wchar_t* text = s->capacity >= 8 ? s->heap : s->inline_text;
    if (!text || !IsReadableAddress(text, (s->size + 1) * sizeof(wchar_t))) {
        return nullptr;
    }
    *size_out = s->size;
    return text;
}

int LookupWideText(const char* key, wchar_t* out, int capacity) {
    out[0] = 0;
    StringsLookupFn lookup = g_original_strings_lookup;
    if (!lookup || !key || !key[0]) {
        return 0;
    }
    GameString game_key;
    if (!InitGameString(&game_key, key)) {
        return 0;
    }
    GameWideString text = {};
    text.capacity = 7;
    lookup(reinterpret_cast<void*>(g_game_base + kStringsDatabaseRva), &text, &game_key);
    FreeGameString(&game_key);
    unsigned long long size = 0;
    const wchar_t* w = WideStringText(&text, &size);
    int length = 0;
    bool same_as_key = w && size == static_cast<unsigned long long>(StringLength(key));
    for (unsigned long long i = 0; same_as_key && i < size; ++i) {
        same_as_key = w[i] == static_cast<wchar_t>(key[i]);
    }
    if (w && !same_as_key) {
        for (unsigned long long i = 0; i < size && length < capacity - 1; ++i) {
            out[length++] = w[i];
        }
    }
    out[length] = 0;
    if (text.capacity >= 8 && text.heap) {
        char* block = reinterpret_cast<char*>(text.heap);
        if (text.capacity * 2 + 2 > 0xFFF) {
            block = *reinterpret_cast<char**>(block - 8);
        }
        HeapFree(GetProcessHeap(), 0, block);
    }
    return length;
}

int AppendWide(wchar_t* out, int length, int capacity, const wchar_t* text) {
    for (int i = 0; text[i] && length < capacity - 1; ++i) {
        out[length++] = text[i];
    }
    out[length] = 0;
    return length;
}

void PreviewFinalId(void* character, const char* slot_id, const char* pick, char* out) {
    const int rule = FindEvolveAfterCastRule(character);
    if (rule >= 0 && g_evolve_after_cast_rules[rule].keep_upgrade && IsUpgradedSpellId(slot_id)) {
        UpgradedSpellId(pick, out, kIdBufSize);
    } else {
        lstrcpynA(out, pick, kIdBufSize);
    }
}

void PreviewIconLabel(const char* id, char* out) {
    const void* meta = GonFieldNode(AbilityDefinitionGon(id), "meta");
    if (!ReadGonFieldString(meta, "ability_icon", out, kIdBufSize) || !out[0]) {
        const int base = SplitSpellLevel(id, nullptr);
        lstrcpynA(out, id, base + 1 < kIdBufSize ? base + 1 : kIdBufSize);
    }
}

int BuildPreviewLine(const PreviewRule& rule, char (*ids)[kIdBufSize], int count,
                     wchar_t* out, int capacity) {
    int length = 0;
    out[0] = 0;
    for (int k = 0; k < count; ++k) {
        wchar_t word[48];
        if (!LookupWideText(k == 0 ? rule.label : rule.then, word, 48)) {
            lstrcpyW(word, k == 0 ? L"Next:" : L"then");
        }
        length = AppendWide(out, length, capacity, k == 0 ? L"\n" : L", ");
        length = AppendWide(out, length, capacity, word);
        length = AppendWide(out, length, capacity, L" ");
        char name_key[kIdBufSize] = {};
        const void* meta = GonFieldNode(AbilityDefinitionGon(ids[k]), "meta");
        wchar_t name[64];
        if (!ReadGonFieldString(meta, "name", name_key, sizeof(name_key)) ||
            !LookupWideText(name_key, name, 64)) {
            MultiByteToWideChar(CP_UTF8, 0, ids[k], -1, name, 64);
        }
        length = AppendWide(out, length, capacity, name);
    }
    return length;
}

int ApplyPreviewTooltip(char* button, const wchar_t* line, int line_length) {
    void* desc = button + kCombatButtonTooltipDesc;
    if (!IsWritableAddress(desc, 0x20)) {
        return 3;
    }
    unsigned long long size = 0;
    const wchar_t* text = WideStringText(desc, &size);
    if (!text) {
        return 3;
    }
    if (size == 0) {
        return 2;
    }
    const unsigned long long n = static_cast<unsigned long long>(line_length);
    if (size >= n && MemoryEquals(text + size - n, line, n * sizeof(wchar_t))) {
        return 1;
    }
    int marker = 1;
    while (line[marker] && line[marker] != L' ') {
        ++marker;
    }
    ++marker;
    unsigned long long keep = size;
    for (unsigned long long i = size; i >= static_cast<unsigned long long>(marker); --i) {
        if (MemoryEquals(text + i - marker, line, marker * sizeof(wchar_t))) {
            keep = i - marker;
            break;
        }
    }
    constexpr int kBufferCap = 2048;
    static wchar_t buffer[kBufferCap];
    if (keep + n >= kBufferCap) {
        return 4;
    }
    MemoryCopyBytes(buffer, text, keep * sizeof(wchar_t));
    MemoryCopyBytes(buffer + keep, line, n * sizeof(wchar_t));
    buffer[keep + n] = 0;
    g_preview_calls.assign(desc, buffer, keep + n);
    LogOnce(&g_logged_preview_tooltip, kOwner, "evolve_preview: a tooltip got its next-spell line");
    return 0;
}

bool ClipHasChild(const unsigned char* clip, const unsigned char* child) {
    if (!clip || !child || !IsReadableAddress(clip + kClipSlotCap, 0x10)) {
        return false;
    }
    const unsigned int capacity = *reinterpret_cast<const unsigned int*>(clip + kClipSlotCap);
    const unsigned int count = *reinterpret_cast<const unsigned int*>(clip + kClipSlotCount);
    if (count > 4096) {
        return false;
    }
    const unsigned char* const* slots =
        capacity <= 4 ? reinterpret_cast<const unsigned char* const*>(clip + kClipSlots)
                      : *reinterpret_cast<const unsigned char* const* const*>(clip + kClipSlots);
    if (!slots || !IsReadableAddress(slots, count * sizeof(void*))) {
        return false;
    }
    for (unsigned int i = 0; i < count; ++i) {
        if (slots[i] == child) {
            return true;
        }
    }
    return false;
}

PreviewIcon* FindPreviewIcon(void* button, int index, bool create) {
    for (PreviewIcon& icon : g_preview_icons) {
        if (icon.button == button && icon.index == index) {
            return &icon;
        }
    }
    if (!create) {
        return nullptr;
    }
    PreviewIcon& icon = g_preview_icons[g_preview_icon_next];
    g_preview_icon_next = (g_preview_icon_next + 1) % kMaxPreviewIcons;
    icon = {};
    icon.button = button;
    icon.index = index;
    return &icon;
}

void GotoIconLabel(unsigned char* clip, const char* label) {
    GameString check;
    const bool known = InitGameString(&check, label) && g_preview_calls.has_label(clip, &check);
    GameString go;
    if (InitGameString(&go, known ? label : "unknown")) {
        g_preview_calls.goto_label(clip, &go);
    }
}

void SetClipVisible(unsigned char* clip, bool visible) {
    if (clip && IsWritableAddress(clip + kDoFlags, 1)) {
        clip[kDoFlags] = visible ? (clip[kDoFlags] | kDoVisible)
                                 : (clip[kDoFlags] & ~kDoVisible);
    }
}

void PlacePreviewClip(unsigned char* clip, const unsigned char* icon_clip,
                      const PreviewRule* rule, int k) {
    const float* im = reinterpret_cast<const float*>(icon_clip + kDoMatrix);
    float* m = reinterpret_cast<float*>(clip + kDoMatrix);
    const float s = rule->icon_scale;
    const float x = rule->icon_x - rule->icon_step * static_cast<float>(k);
    const float y = rule->icon_y;
    m[0] = im[0] * s;
    m[1] = im[1] * s;
    m[2] = im[2] * s;
    m[3] = im[3] * s;
    m[4] = im[0] * x + im[2] * y + im[4];
    m[5] = im[1] * x + im[3] * y + im[5];
}

int UpdatePreviewIcons(void* button, const PreviewRule* rule, char (*labels)[kIdBufSize],
                       int count) {
    unsigned char* icon_clip = nullptr;
    if (IsReadableAddress(static_cast<char*>(button) + kCombatButtonClipOffset, sizeof(void*))) {
        unsigned char* clip = *reinterpret_cast<unsigned char**>(
            static_cast<char*>(button) + kCombatButtonClipOffset);
        GameString name;
        if (clip && InitGameString(&name, "iconx")) {
            icon_clip = g_preview_calls.find_child(clip, &name);
        }
    }
    unsigned char* host =
        icon_clip && IsReadableAddress(icon_clip + kDoParent, sizeof(void*)) &&
                IsReadableAddress(icon_clip + kDoMatrix, 6 * sizeof(float))
            ? *reinterpret_cast<unsigned char**>(icon_clip + kDoParent)
            : nullptr;
    int shown = 0;
    for (int k = 0; k < kEvolveQueueDepth; ++k) {
        PreviewIcon* icon = FindPreviewIcon(button, k, false);
        const bool alive = icon && icon->clip && ClipHasChild(icon->host, icon->clip);
        if (icon && icon->clip && !alive) {
            icon->clip = nullptr;
        }
        const bool want =
            rule && rule->icon && !g_preview_icons_failed && host && k < count;
        if (!want) {
            if (alive) {
                SetClipVisible(icon->clip, false);
            }
            continue;
        }
        icon = icon ? icon : FindPreviewIcon(button, k, true);
        if (icon->clip && icon->host != host) {
            SetClipVisible(icon->clip, false);
            icon->clip = nullptr;
        }
        if (!icon->clip) {
            GameString symbol;
            unsigned char* clip = InitGameString(&symbol, "AbilityIcon")
                                      ? g_preview_calls.create(nullptr, &symbol)
                                      : nullptr;
            if (!clip || !IsWritableAddress(clip, kDoMatrix + 6 * sizeof(float))) {
                g_preview_icons_failed = true;
                Log(kOwner, "evolve_preview: could not make an AbilityIcon clip; icons off");
                return 0;
            }
            GotoIconLabel(clip, labels[k]);
            g_preview_calls.copy_placement(clip, icon_clip);
            *reinterpret_cast<const char**>(clip + kDoName) = "reatnextspell";
            g_preview_calls.add_child(host, clip, false);
            icon->host = host;
            icon->clip = clip;
            lstrcpynA(icon->label, labels[k], kIdBufSize);
            LogOnce(&g_logged_preview_icon, kOwner, "evolve_preview: a next-spell icon was added");
        } else if (!TextEquals(icon->label, labels[k])) {
            GotoIconLabel(icon->clip, labels[k]);
            lstrcpynA(icon->label, labels[k], kIdBufSize);
        }
        PlacePreviewClip(icon->clip, icon_clip, rule, k);
        SetClipVisible(icon->clip, true);
        ++shown;
    }
    return icon_clip ? shown : -1;
}

void PreviewCombatMenu(void* combat_menu, bool after) {
    if (g_preview_rule_count == 0 || !combat_menu || !PreviewCallsReady() ||
        !IsReadableAddress(static_cast<char*>(combat_menu) + kCombatMenuButtonsOffset, 0x10)) {
        return;
    }
    void** begin = *reinterpret_cast<void***>(static_cast<char*>(combat_menu) +
                                              kCombatMenuButtonsOffset);
    void** end = *reinterpret_cast<void***>(static_cast<char*>(combat_menu) +
                                            kCombatMenuButtonsEndOffset);
    if (!begin || end < begin || end - begin > 64 ||
        !IsReadableAddress(begin, (end - begin) * sizeof(void*))) {
        return;
    }
    for (void** it = begin; it != end; ++it) {
        void* button = *it;
        if (!button || !StdStringEquals(static_cast<const char*>(button) + kCombatButtonTypeOffset,
                                        "Combat_SpellButton")) {
            continue;
        }
        CombatButtonAbilityInfo info = {};
        const PreviewRule* rule = nullptr;
        char ids[kEvolveQueueDepth][kIdBufSize] = {};
        int count = 0;
        if (ReadCombatButtonAbilityInfo(combat_menu, button, &info) && info.state_kind == 1 &&
            info.ability) {
            void* owner = AbilityCaster(info.ability);
            int depth = 0;
            const int index = owner ? FindPreviewRule(owner, &depth) : -1;
            const int slot = index >= 0 ? CharacterSpellIndex(owner, info.ability) : -1;
            if (index >= 0 && slot >= 0 && slot < kEvolveCatSlots) {
                rule = &g_preview_rules[index];
                char picks[kEvolveQueueDepth][kIdBufSize] = {};
                count = EvolveQueueFor(owner, slot, depth, picks);
                const char* cat = static_cast<const char*>(ShieldUnitCatData(owner));
                char held[kIdBufSize] = {};
                if (cat) {
                    StdStringReadValue(cat + kAbilityArrayOffset + slot * 0x20, held, sizeof(held));
                }
                for (int k = 0; k < count; ++k) {
                    PreviewFinalId(owner, held, picks[k], ids[k]);
                }
            }
        }
        PreviewCache* cache = nullptr;
        for (PreviewCache& entry : g_preview_caches) {
            if (entry.button == button) {
                cache = &entry;
                break;
            }
        }
        if (rule && count > 0) {
            if (!cache) {
                cache = &g_preview_caches[g_preview_cache_next];
                g_preview_cache_next = (g_preview_cache_next + 1) % kMaxPreviewCaches;
                *cache = {};
                cache->button = button;
            }
            bool same = cache->count == count;
            for (int k = 0; same && k < count; ++k) {
                same = TextEquals(cache->ids[k], ids[k]);
            }
            if (!same) {
                cache->count = count;
                for (int k = 0; k < count; ++k) {
                    lstrcpynA(cache->ids[k], ids[k], kIdBufSize);
                    PreviewIconLabel(ids[k], cache->labels[k]);
                }
                cache->length = BuildPreviewLine(*rule, ids, count, cache->line, kPreviewTextCap);
            }
            if (cache->length > 0) {
                ApplyPreviewTooltip(static_cast<char*>(button), cache->line, cache->length);
            }
        }
        if (after) {
            UpdatePreviewIcons(button, rule, cache ? cache->labels : nullptr,
                               rule && cache ? count : 0);
        }
    }
}
