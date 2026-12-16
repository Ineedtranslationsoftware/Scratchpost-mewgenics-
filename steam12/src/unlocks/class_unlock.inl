struct ClassUnlockRule {
    char target[kIdBufSize];
    char from[kIdBufSize];
    char when[16];
    char code[32];
    char sound[96];
    int amount;
    char contains[32];
    char field[32];
    char unlock[64];
    char screen[96];
    int chance;
    int glitch_ms;
};
constexpr int kMaxClassUnlocks = 16;
ClassUnlockRule g_class_unlocks[kMaxClassUnlocks] = {};
int g_class_unlock_count = 0;
constexpr int kUnlockedClassesOffset = 0x38 + 0xC0;
volatile LONG g_class_code_logs = 0;

bool ClassIsUnlocked(const char* class_id, bool* known) {
    *known = false;
    if (!g_game_base || !class_id || !class_id[0]) {
        return false;
    }
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kProgressGlobalRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) {
        return false;
    }
    const char* vector = *slot + kUnlockedClassesOffset;
    if (!IsReadableAddress(vector, sizeof(void*) * 2)) {
        return false;
    }
    const char* begin = *reinterpret_cast<const char* const*>(vector);
    const char* end = *reinterpret_cast<const char* const*>(vector + sizeof(void*));
    if (!begin || !end || end < begin || (end - begin) % 0x20 != 0 ||
        end - begin > 0x20 * 1024 ||
        !IsReadableAddress(begin, static_cast<SIZE_T>(end - begin))) {
        return false;
    }
    *known = true;
    for (const char* entry = begin; entry < end; entry += 0x20) {
        if (StdStringEquals(entry, class_id)) {
            return true;
        }
    }
    return false;
}

int ClassUnlockRuleFor(void* unit, const char* when) {
    if (!unit || !IsReadableAddress(static_cast<const char*>(unit) +
                                        kCharacterFactionOffset, sizeof(int))) {
        return -1;
    }
    const int faction = *reinterpret_cast<const int*>(
        static_cast<const char*>(unit) + kCharacterFactionOffset);
    if (faction != 0 && faction != 1) {
        return -1;
    }
    void* cat = ShieldUnitCatData(unit);
    if (!cat || !IsReadableAddress(static_cast<const char*>(cat) +
                                       kCatDataClassStringOffset, 0x20)) {
        return -1;
    }
    const char* class_string = static_cast<const char*>(cat) + kCatDataClassStringOffset;
    for (int i = 0; i < g_class_unlock_count; ++i) {
        if (!TextEquals(g_class_unlocks[i].when, when) ||
            !StdStringEquals(class_string, g_class_unlocks[i].from)) {
            continue;
        }
        bool known = false;
        if (ClassIsUnlocked(g_class_unlocks[i].target, &known)) {
            continue;
        }
        if (!known) {
            LogOnce(&g_class_code_logs, kOwner,
                    "class_unlock: could not read the unlocked-class list; treating as locked");
        }
        return i;
    }
    return -1;
}

bool DispatchStringEffect(void* unit, const char* effect_id, const char* text) {
    if (!g_original_effect_dispatch || !unit || !text || !text[0]) {
        return false;
    }
    alignas(16) unsigned char node[0xB0] = {};
    GameString* value = reinterpret_cast<GameString*>(node + 0x68);
    GameString* name = reinterpret_cast<GameString*>(node + 0x88);
    GameString effect;
    if (!InitGameString(value, text) || !InitGameString(name, effect_id) ||
        !InitGameString(&effect, effect_id)) {
        return false;
    }
    *reinterpret_cast<int*>(node + 0xA8) = 1;
    g_original_effect_dispatch(&effect, unit, 1, node, unit, nullptr, false, false);
    FreeGameString(&effect);
    FreeGameString(name);
    FreeGameString(value);
    return true;
}

bool ChangeUnitClass(void* unit, const char* class_id) {
    return DispatchStringEffect(unit, "ChangeCatClass", class_id);
}

constexpr std::uint32_t kGonHasChildRva = 0x963E80;
constexpr std::uint32_t kGonGetChildRva = 0x9642E0;
constexpr std::uint32_t kFireProgressionUnlockRva = 0x1D5280;

bool TriggerProgressionUnlockByName(const char* unlock_id) {
    if (!g_game_base || !unlock_id || !unlock_id[0]) {
        return false;
    }
    const auto* slot = reinterpret_cast<unsigned char* const*>(g_game_base + kProgressGlobalRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot ||
        !IsReadableAddress(*slot + 0x5A8, sizeof(void*))) {
        return false;
    }
    unsigned char* progression = *reinterpret_cast<unsigned char* const*>(*slot + 0x5A8);
    if (!progression || !IsReadableAddress(progression + 0x38, sizeof(void*))) {
        return false;
    }
    void* unlocks = *reinterpret_cast<void* const*>(progression + 0x38);
    if (!unlocks) {
        return false;
    }
    using HasChildFn = bool(__fastcall*)(void* node, GameString* name);
    using GetChildFn = void*(__fastcall*)(void* node, GameString* name);
    using FireFn = void(__fastcall*)(void* progression, void* entry, char force);
    GameString name;
    if (!InitGameString(&name, unlock_id)) {
        return false;
    }
    bool fired = false;
    if (reinterpret_cast<HasChildFn>(g_game_base + kGonHasChildRva)(unlocks, &name)) {
        void* entry = reinterpret_cast<GetChildFn>(g_game_base + kGonGetChildRva)(unlocks, &name);
        if (entry) {
            reinterpret_cast<FireFn>(g_game_base + kFireProgressionUnlockRva)(progression, entry, 0);
            fired = true;
        }
    }
    FreeGameString(&name);
    if (g_log) {
        char text[160];
        wsprintfA(text, fired ? "progression unlock fired: %s"
                              : "progression unlock not found: %s", unlock_id);
        Log(kOwner, text);
    }
    return fired;
}

bool SaveHasFlag(const char* key_text);
void SaveSetFlag(const char* key_text);

bool ConvertUnitForRule(void* unit, int rule) {
    const ClassUnlockRule& r = g_class_unlocks[rule];
    if (!ChangeUnitClass(unit, r.target)) {
        return false;
    }
    if (IsShieldOnlyClassUnit(unit)) {
        ShieldHealthStart(unit);
    }
    PlayModSound(r.sound);
    if (r.screen[0]) {
        StartConsoleScreen(r.screen);
    }
    bool fired_first_intro = false;
    if (MemoryEquals(r.target, "Tainted", 7) && !SaveHasFlag("reat_tainted_intro_shown")) {
        char first_unlock[80];
        wsprintfA(first_unlock, "reat_first_unlock_%s", r.target);
        if (TriggerProgressionUnlockByName(first_unlock)) {
            SaveSetFlag("reat_tainted_intro_shown");
            fired_first_intro = true;
        }
    }
    if (!fired_first_intro) {
        TriggerProgressionUnlockByName(r.unlock);
    }
    if (g_log) {
        char text[160];
        wsprintfA(text, "class_unlock (%s): unit is now %s", r.when, r.target);
        Log(kOwner, text);
    }
    return true;
}

struct ClassCodeState {
    void* unit;
    int rule;
    int progress;
    char typed[32];
    ULONGLONG last_key;
    ULONGLONG granted_until;
    bool previous[4];
};
ClassCodeState g_class_code = {};

void PollClassCodes(HDC dc) {
    if (g_class_unlock_count <= 0) {
        return;
    }
    static const char kKeys[4] = {'Q', 'W', 'E', 'R'};
    bool pressed[4] = {};
    for (int i = 0; i < 4; ++i) {
        const bool down = (GetAsyncKeyState(kKeys[i]) & 0x8000) != 0;
        pressed[i] = down && !g_class_code.previous[i];
        g_class_code.previous[i] = down;
    }
    void* unit = g_panel_turn_unit;
    const ULONGLONG now = GetTickCount64();
    if (unit != g_class_code.unit ||
        (g_class_code.progress && now - g_class_code.last_key > 6000)) {
        g_class_code.unit = unit;
        g_class_code.progress = 0;
        g_class_code.typed[0] = 0;
    }
    HWND window = WindowFromDC(dc);
    if (!unit || !window || GetForegroundWindow() != window) {
        return;
    }
    for (int k = 0; k < 4; ++k) {
        if (!pressed[k]) {
            continue;
        }
        const int rule = ClassUnlockRuleFor(unit, "code");
        if (rule < 0) {
            g_class_code.progress = 0;
            g_class_code.typed[0] = 0;
            return;
        }
        const char* code = g_class_unlocks[rule].code;
        g_class_code.rule = rule;
        g_class_code.last_key = now;
        if (code[g_class_code.progress] == kKeys[k]) {
            ++g_class_code.progress;
        } else {
            g_class_code.progress = code[0] == kKeys[k] ? 1 : 0;
        }
        const int n = g_class_code.progress < 31 ? g_class_code.progress : 31;
        for (int i = 0; i < n; ++i) {
            g_class_code.typed[i] = code[i];
        }
        g_class_code.typed[n] = 0;
        if (code[g_class_code.progress]) {
            continue;
        }
        g_class_code.progress = 0;
        g_class_code.typed[0] = 0;
        if (ConvertUnitForRule(unit, rule)) {
            g_class_code.granted_until = now + 2500;
        }
        return;
    }
}

struct AloneState {
    void* battle;
    bool seen_others;
};
AloneState g_alone = {};

void CheckAloneUnlocks(void* reference) {
    bool any = false;
    for (int i = 0; i < g_class_unlock_count; ++i) {
        any = any || TextEquals(g_class_unlocks[i].when, "alone");
    }
    if (!any || !reference) {
        return;
    }
    void* battle = ReadBattleKey(reference);
    void* grid = ReadNativeAuraGrid(reference);
    if (!battle || !grid ||
        !IsReadableAddress(static_cast<const char*>(grid) + kGridCellsOffset,
                           sizeof(void*))) {
        return;
    }
    if (battle != g_alone.battle) {
        g_alone.battle = battle;
        g_alone.seen_others = false;
    }
    const int width = *reinterpret_cast<const int*>(static_cast<const char*>(grid) +
                                                    kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(static_cast<const char*>(grid) +
                                                     kGridHeightOffset);
    const char* cells = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(grid) + kGridCellsOffset);
    if (!cells || width <= 0 || width > 64 || height <= 0 || height > 64) {
        return;
    }
    void* cats[2] = {};
    int count = 0;
    for (int c = 0; c < width * height && count < 2; ++c) {
        const char* cell = cells + c * kGridCellStride;
        if (!IsReadableAddress(cell, kGridCellStride)) {
            continue;
        }
        const void* const* objects =
            *reinterpret_cast<const void* const* const*>(cell + kGridCellObjectsOffset);
        const std::uint32_t object_count =
            *reinterpret_cast<const std::uint32_t*>(cell + kGridCellObjectCountOffset);
        if (!objects || object_count > 16 ||
            !IsReadableAddress(objects, object_count * sizeof(void*))) {
            continue;
        }
        for (std::uint32_t i = 0; i < object_count; ++i) {
            void* unit = nullptr;
            if (!objects[i] || !ReadTacticsObjectCharacter(objects[i], &unit) || !unit ||
                !ShieldUnitCatData(unit) ||
                !IsReadableAddress(static_cast<const char*>(unit) + kCharacterFactionOffset,
                                   sizeof(int))) {
                continue;
            }
            const int faction = *reinterpret_cast<const int*>(
                static_cast<const char*>(unit) + kCharacterFactionOffset);
            if ((faction != 0 && faction != 1) || unit == cats[0]) {
                continue;
            }
            if (count < 2) {
                cats[count++] = unit;
            }
        }
    }
    if (count >= 2) {
        g_alone.seen_others = true;
        return;
    }
    if (count != 1 || !g_alone.seen_others || !HealthFieldsReadable(cats[0]) ||
        *reinterpret_cast<const int*>(static_cast<const char*>(cats[0]) +
                                      kCharacterCurrentHealthOffset) <= 0) {
        return;
    }
    const int rule = ClassUnlockRuleFor(cats[0], "alone");
    if (rule >= 0 && ConvertUnitForRule(cats[0], rule)) {
        g_alone.seen_others = false;
    }
}

constexpr std::uint32_t kUnlockClassAddRva = 0x240F50;
volatile LONG g_unlock_all_logs = 0;

void PollUnlockAllClasses() {
    static ULONGLONG next_check = 0;
    if (!g_setting_unlock_all || !g_game_base || !g_string_assign ||
        g_class_unlock_count <= 0) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (now < next_check) {
        return;
    }
    next_check = now + 2000;
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kProgressGlobalRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) {
        return;
    }
    using AddUnlockedClassFn = void(__fastcall*)(void* progress, void* class_name);
    auto add = reinterpret_cast<AddUnlockedClassFn>(g_game_base + kUnlockClassAddRva);
    for (int i = 0; i < g_class_unlock_count; ++i) {
        bool known = false;
        if (ClassIsUnlocked(g_class_unlocks[i].target, &known) || !known) {
            continue;
        }
        GameString name;
        MemoryZeroBytes(&name, sizeof(name));
        name.capacity = 15;
        g_string_assign(&name, g_class_unlocks[i].target,
                        StringLength(g_class_unlocks[i].target));
        add(const_cast<char*>(*slot) + 0x38, &name);
        if (g_log && InterlockedIncrement(&g_unlock_all_logs) <= 20) {
            char text[160];
            wsprintfA(text, "unlock_all_classes: unlocked %s", g_class_unlocks[i].target);
            Log(kOwner, text);
        }
    }
}
