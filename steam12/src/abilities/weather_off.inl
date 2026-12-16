constexpr std::uint32_t kWorldOfUnitRva = 0x4A010;
constexpr std::uint32_t kWorldModifierListRva = 0x8D05B0;
constexpr std::uint32_t kComponentRemoveRva = 0x785000;
constexpr int kSpawnDatabaseWeatherOffset = 0xB38;
constexpr int kWorldWeatherNamesOffset = 0x1B8;
constexpr int kModifierGonLineOffset = 0x68;
constexpr int kComponentRemovedOffset = 0x75;
constexpr int kMaxWeatherOffPending = 8;
constexpr int kMaxWeatherPieces = 64;

constexpr unsigned char kExpectedWorldOfUnitPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0x79, 0x18, 0xBA, 0xCD,
};
constexpr unsigned char kExpectedWorldModifierListPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C,
    0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0xB8, 0x60,
};
constexpr unsigned char kExpectedComponentRemovePrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79,
    0x75, 0x00, 0x48, 0x8B, 0xD9, 0x75, 0x41, 0x48,
};

using WorldOfUnitFn = void*(__fastcall*)(void* unit);
using WorldModifierListFn = void*(__fastcall*)(void* world);
using ComponentRemoveFn = void(__fastcall*)(void* component);

struct WeatherOffPending {
    void* caster;
    void* battle;
    char weather[48];
};
WeatherOffPending g_weather_off_pending[kMaxWeatherOffPending] = {};
int g_weather_off_pending_next = 0;
int g_weather_off_ready = 0;
WorldOfUnitFn g_world_of_unit = nullptr;
WorldModifierListFn g_world_modifier_list = nullptr;
ComponentRemoveFn g_component_remove = nullptr;
volatile LONG g_weather_off_logs = 0;

bool WeatherOffReady() {
    if (g_weather_off_ready == 0) {
        const bool ok =
            g_game_base && g_game_string_destroy &&
            PrologueMatches(g_game_base, kWorldOfUnitRva, kExpectedWorldOfUnitPrologue,
                            sizeof(kExpectedWorldOfUnitPrologue)) &&
            PrologueMatches(g_game_base, kWorldModifierListRva,
                            kExpectedWorldModifierListPrologue,
                            sizeof(kExpectedWorldModifierListPrologue)) &&
            PrologueMatches(g_game_base, kComponentRemoveRva, kExpectedComponentRemovePrologue,
                            sizeof(kExpectedComponentRemovePrologue));
        if (ok) {
            g_world_of_unit = reinterpret_cast<WorldOfUnitFn>(g_game_base + kWorldOfUnitRva);
            g_world_modifier_list =
                reinterpret_cast<WorldModifierListFn>(g_game_base + kWorldModifierListRva);
            g_component_remove =
                reinterpret_cast<ComponentRemoveFn>(g_game_base + kComponentRemoveRva);
        } else {
            Log(kOwner, "StopWeather: game bytes did not match; StopWeather is off");
        }
        g_weather_off_ready = ok ? 1 : -1;
    }
    return g_weather_off_ready == 1;
}

void LogWeatherOff(const char* text, const char* weather, int number) {
    if (!g_log || InterlockedIncrement(&g_weather_off_logs) > 40) {
        return;
    }
    char line[160];
    wsprintfA(line, "StopWeather: %s (%s, %d)", text, weather ? weather : "-", number);
    Log(kOwner, line);
}

bool WeatherEffectLines(const char* weather, const char** begin, const char** end) {
    const char* const* slot =
        reinterpret_cast<const char* const*>(g_game_base + kSpawnDatabaseRva);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) {
        return false;
    }
    const void* entry = GonFieldNode(*slot + kSpawnDatabaseWeatherOffset, weather);
    if (GonNodeType(entry) == 0) {
        return false;
    }
    const char* effects = static_cast<const char*>(GonFieldNode(entry, "effects"));
    const int type = GonNodeType(effects);
    if (type == 3 || type == 4) {
        if (!IsReadableAddress(effects + 0x38, 2 * sizeof(void*))) {
            return false;
        }
        *begin = *reinterpret_cast<const char* const*>(effects + 0x38);
        *end = *reinterpret_cast<const char* const*>(effects + 0x40);
    } else if (type != 0) {
        *begin = effects;
        *end = effects + kGonValueStride;
    } else {
        return false;
    }
    return *begin && *end > *begin;
}

int RemoveWeatherPieces(void* world, const char* weather) {
    const char* begin = nullptr;
    const char* end = nullptr;
    if (!WeatherEffectLines(weather, &begin, &end)) {
        return 0;
    }
    const char* list = static_cast<const char*>(g_world_modifier_list(world));
    if (!list || !IsReadableAddress(list, 0x10)) {
        return 0;
    }
    const unsigned count = *reinterpret_cast<const unsigned*>(list + 4);
    char* const* items = *reinterpret_cast<char* const* const*>(list + 8);
    if (count && !IsReadableAddress(items, count * sizeof(void*))) {
        return 0;
    }
    void* pieces[kMaxWeatherPieces];
    int found = 0;
    for (unsigned i = 0; i < count && found < kMaxWeatherPieces; ++i) {
        char* piece = items[i];
        if (!piece || !IsReadableAddress(piece + kModifierGonLineOffset, sizeof(void*)) ||
            piece[kComponentRemovedOffset] != 0) {
            continue;
        }
        const char* line = *reinterpret_cast<const char* const*>(piece + kModifierGonLineOffset);
        if (line >= begin && line < end) {
            pieces[found++] = piece;
        }
    }
    for (int i = 0; i < found; ++i) {
        g_component_remove(pieces[i]);
    }
    return found;
}

bool WeatherIsOn(void* unit, const char* weather) {
    if (!unit || !weather || !weather[0] || !WeatherOffReady()) {
        return false;
    }
    void* world = g_world_of_unit(unit);
    if (!world) {
        return false;
    }
    const char* names = static_cast<const char*>(world) + kWorldWeatherNamesOffset;
    if (!IsReadableAddress(names, 2 * sizeof(void*))) {
        return false;
    }
    const GameString* begin = *reinterpret_cast<const GameString* const*>(names);
    const GameString* end = *reinterpret_cast<const GameString* const*>(names + sizeof(void*));
    if (!begin || end < begin || end - begin > 64 ||
        !IsReadableAddress(begin, static_cast<SIZE_T>(end - begin) * sizeof(GameString))) {
        return false;
    }
    for (const GameString* name = begin; name < end; ++name) {
        char id[64];
        if (StdStringReadValue(name, id, sizeof(id)) && TextEquals(id, weather)) {
            return true;
        }
    }
    return false;
}

int TurnWeatherOff(void* world, const char* weather) {
    char* names = static_cast<char*>(world) + kWorldWeatherNamesOffset;
    if (!IsReadableAddress(names, 2 * sizeof(void*))) {
        return 0;
    }
    GameString** begin_slot = reinterpret_cast<GameString**>(names);
    GameString** end_slot = reinterpret_cast<GameString**>(names + sizeof(void*));
    const bool all = weather[0] == '*' && weather[1] == 0;
    int stopped = 0;
    GameString* name = *begin_slot;
    while (name && name < *end_slot) {
        char id[64];
        if (!StdStringReadValue(name, id, sizeof(id)) || (!all && !TextEquals(id, weather))) {
            ++name;
            continue;
        }
        const int pieces = RemoveWeatherPieces(world, id);
        LogWeatherOff("stopped", id, pieces);
        GameString* last = *end_slot - 1;
        g_game_string_destroy(name);
        if (name < last) {
            std::memmove(name, name + 1, static_cast<SIZE_T>(last - name) * sizeof(GameString));
        }
        std::memset(last, 0, sizeof(GameString));
        last->capacity = 15;
        *end_slot = last;
        ++stopped;
    }
    return stopped;
}

void RunWeatherOff(std::uintptr_t payload) {
    WeatherOffPending& entry = g_weather_off_pending[payload % kMaxWeatherOffPending];
    void* caster = entry.caster;
    entry.caster = nullptr;
    if (!caster || ReadBattleKey(caster) != entry.battle || !WeatherOffReady()) {
        return;
    }
    void* world = g_world_of_unit(caster);
    if (!world) {
        LogWeatherOff("no battle world", entry.weather, 0);
        return;
    }
    if (TurnWeatherOff(world, entry.weather) == 0) {
        LogWeatherOff("that weather is not on", entry.weather, 0);
    }
}

void QueueWeatherOff(void* caster, const char* weather) {
    if (!caster || !weather || !weather[0]) {
        return;
    }
    const int slot = g_weather_off_pending_next;
    g_weather_off_pending_next = (slot + 1) % kMaxWeatherOffPending;
    WeatherOffPending& entry = g_weather_off_pending[slot];
    entry.caster = caster;
    entry.battle = ReadBattleKey(caster);
    lstrcpynA(entry.weather, weather, sizeof(entry.weather));
    if (!QueueGameCallback(caster, &RunWeatherOff, static_cast<std::uintptr_t>(slot))) {
        RunWeatherOff(static_cast<std::uintptr_t>(slot));
    }
}
