constexpr std::uint32_t kEnableWeatherRva = 0x8B0340;
constexpr std::uint32_t kTacticsReceiveDamageRva = 0x832510;
constexpr std::uint32_t kWeatherPieceParticleCleanupRva = 0x907C30;
constexpr std::uint32_t kWindyCleanupRva = 0x908760;
constexpr int kWeatherPieceParticleOffset = 0xC8;
constexpr int kComponentVtableCleanupSlot = 0x168;
constexpr int kWeatherElementSlot = 0x288;
constexpr int kDamageSourcePieceOffset = 0x28;
constexpr int kForecastMaxReal = 16;
constexpr int kForecastMaxRealPieces = 64;

constexpr unsigned char kExpectedEnableWeatherPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
};
constexpr unsigned char kExpectedTacticsReceiveDamagePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48,
    0x89, 0x48, 0x08, 0x55, 0x56, 0x57, 0x41, 0x54,
};

struct ForecastElementClass {
    std::uint32_t vtable;
    std::uint32_t slot_fn;
};
constexpr ForecastElementClass kForecastElementClasses[] = {
    {0x10020F8, 0x907C40},
    {0x0FE3A70, 0x219F30},
    {0x0FEE580, 0x9082A0},
    {0x1044F30, 0x909A80},
    {0x1062AE0, 0x90A650},
    {0x1008BE8, 0x080730},
};
constexpr int kForecastElementClassCount = sizeof(kForecastElementClasses) / sizeof(kForecastElementClasses[0]);

using EnableWeatherFn = char(__fastcall*)(void* world, GameString* name, char force);
using TacticsReceiveDamageFn = std::uint64_t(__fastcall*)(void* object, void* damage, char flag);
using WeatherElementFn = std::uint64_t*(__fastcall*)(void* piece, std::uint64_t* out);

struct ForecastRealWeather {
    char id[kIdBufSize];
    void* battle;
};
ForecastRealWeather g_forecast_real[kForecastMaxReal] = {};

struct ForecastRealPiece {
    const void* piece;
    void* battle;
    char weather[kIdBufSize];
};
ForecastRealPiece g_forecast_real_pieces[kForecastMaxRealPieces] = {};
int g_forecast_real_piece_count = 0;

EnableWeatherFn g_enable_weather = nullptr;
TacticsReceiveDamageFn g_original_tactics_receive_damage = nullptr;
WeatherElementFn g_forecast_element_original[kForecastElementClassCount] = {};
bool g_forecast_enabling = false;
int g_forecast_real_ready = 0;
volatile LONG g_forecast_real_blocked_logs = 0;

const char* ForecastRealPieceWeather(const void* piece) {
    if (!piece) {
        return nullptr;
    }
    for (int i = 0; i < g_forecast_real_piece_count; ++i) {
        const ForecastRealPiece& r = g_forecast_real_pieces[i];
        if (r.piece == piece && r.battle == g_forecast_battle) {
            return r.weather;
        }
    }
    return nullptr;
}

bool ForecastRealTileInside(const char* weather, const BoardPosition& at) {
    for (const ForecastPatch& p : g_forecast_patches) {
        if (p.serial && TextEquals(g_forecast.weathers[p.weather].real, weather) && ForecastPatchHas(p, at)) {
            return true;
        }
    }
    return false;
}

void ForecastRealTileMods(const char* weather, const BoardPosition& at, int* power, int* bonus) {
    *power = 1;
    *bonus = 0;
    for (const ForecastPatch& p : g_forecast_patches) {
        if (p.serial && TextEquals(g_forecast.weathers[p.weather].real, weather) && ForecastPatchHas(p, at)) {
            if (p.power > *power) *power = p.power;
            if (p.bonus > *bonus) *bonus = p.bonus;
        }
    }
}

std::uint64_t __fastcall Hook_TacticsReceiveDamage(void* object, void* damage, char flag) {
    if (g_forecast_real_piece_count > 0 && damage &&
        IsReadableAddress(static_cast<const char*>(damage) + kDamageSourcePieceOffset, sizeof(void*))) {
        const void* source =
            *reinterpret_cast<const void* const*>(static_cast<const char*>(damage) + kDamageSourcePieceOffset);
        const char* weather = ForecastRealPieceWeather(source);
        BoardPosition at{};
        if (weather && ReadTacticsPosition(object, &at) && !ForecastRealTileInside(weather, at)) {
            if (g_log && InterlockedIncrement(&g_forecast_real_blocked_logs) <= 20) {
                LogForecast("real weather hit outside its patches dropped", weather, at.x * 100 + at.y);
            }
            return 0;
        }
        int power = 1;
        int bonus = 0;
        char* amount_at = static_cast<char*>(damage) + 0x90;
        if (weather) {
            ForecastRealTileMods(weather, at, &power, &bonus);
        }
        if (weather && (power > 1 || bonus > 0) && IsWritableAddress(amount_at, sizeof(int))) {
            int* amount = reinterpret_cast<int*>(amount_at);
            const int was = *amount;
            if (was > 0) *amount = was * power + bonus;
            const std::uint64_t hit = g_original_tactics_receive_damage(object, damage, flag);
            *amount = was;
            return hit;
        }
    }
    return g_original_tactics_receive_damage(object, damage, flag);
}

std::uint64_t* __fastcall ForecastElementStub(void* piece, std::uint64_t* out) {
    WeatherElementFn original = nullptr;
    const std::uintptr_t vtable =
        piece && IsReadableAddress(piece, sizeof(void*)) ? *reinterpret_cast<const std::uintptr_t*>(piece) : 0;
    for (int i = 0; i < kForecastElementClassCount; ++i) {
        if (vtable == g_game_base + kForecastElementClasses[i].vtable) {
            original = g_forecast_element_original[i];
            break;
        }
    }
    if (!original || g_forecast_enabling || ForecastRealPieceWeather(piece)) {
        if (out) *out = 0;
        return out;
    }
    return original(piece, out);
}

void PatchForecastElementSlots() {
    for (int i = 0; i < kForecastElementClassCount; ++i) {
        void** slot = reinterpret_cast<void**>(g_game_base + kForecastElementClasses[i].vtable + kWeatherElementSlot);
        if (!IsReadableAddress(slot, sizeof(void*)) ||
            reinterpret_cast<std::uintptr_t>(*slot) != g_game_base + kForecastElementClasses[i].slot_fn) {
            Log(kOwner, "forecast: a weather element slot did not match; that weather keeps its board element");
            continue;
        }
        DWORD old_protect = 0;
        if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old_protect)) {
            continue;
        }
        g_forecast_element_original[i] = reinterpret_cast<WeatherElementFn>(*slot);
        *slot = reinterpret_cast<void*>(&ForecastElementStub);
        DWORD unused = 0;
        VirtualProtect(slot, sizeof(void*), old_protect, &unused);
    }
}

constexpr std::uint32_t kForecastRandomIntRva = 0x94F270;
constexpr std::uint32_t kForecastStatusApplyRva = 0x76A160;
constexpr std::uint32_t kForecastSceneSettingsRva = 0x49A60;
constexpr int kSceneSettingsQuietOffset = 0xB2;

constexpr unsigned char kExpectedForecastRandomIntPrologue[] = {
    0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x8D, 0x41,
    0x01, 0x49, 0x8B, 0xF0, 0x8B, 0xFA, 0x44, 0x8B,
};
constexpr unsigned char kExpectedForecastStatusApplyPrologue[] = {
    0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x48, 0x20, 0x4C,
    0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x55,
};
constexpr unsigned char kExpectedForecastSceneSettingsPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x20, 0x48, 0x8B, 0x79, 0x18, 0xBA, 0xC7,
};

enum ForecastSlotMode { kForecastSlotSkipOutside, kForecastSlotStrike, kForecastSlotSolar, kForecastSlotJudgement };

struct ForecastSlotPatch {
    std::uint32_t vtable;
    int slot;
    std::uint32_t fn;
    int mode;
    void* original;
};
ForecastSlotPatch g_forecast_slot_patches[] = {
    {0x105CAB0, 0x478, 0x907DC0, kForecastSlotSkipOutside, nullptr},
    {0x1044F30, 0x488, 0x909AD0, kForecastSlotSkipOutside, nullptr},
    {0x1044F30, 0x4C8, 0x909A90, kForecastSlotSkipOutside, nullptr},
    {0x1061028, 0x4C0, 0x909520, kForecastSlotSkipOutside, nullptr},
    {0x10A47F0, 0x4C0, 0x909520, kForecastSlotSkipOutside, nullptr},
    {0x104E4E8, 0x4C8, 0x90C860, kForecastSlotSkipOutside, nullptr},
    {0x10323F0, 0x500, 0x909C00, kForecastSlotSkipOutside, nullptr},
    {0x1033EA8, 0x480, 0x909E60, kForecastSlotSkipOutside, nullptr},
    {0x1033EA8, 0x500, 0x909C40, kForecastSlotSkipOutside, nullptr},
    {0x105EAC0, 0x498, 0x909660, kForecastSlotSkipOutside, nullptr},
    {0x1001BA0, 0x498, 0x908F20, kForecastSlotStrike, nullptr},
    {0x102B8F8, 0x498, 0x909140, kForecastSlotStrike, nullptr},
    {0x1062AE0, 0x498, 0x90A850, kForecastSlotStrike, nullptr},
    {0x0FE1A60, 0x130, 0x90DD20, kForecastSlotSolar, nullptr},
    {0x1039ED8, 0x130, 0x90C2F0, kForecastSlotJudgement, nullptr},
};
constexpr int kForecastSlotPatchCount = sizeof(g_forecast_slot_patches) / sizeof(g_forecast_slot_patches[0]);

using ForecastSlotFn = void(__fastcall*)(void* piece, void* a, void* b);
using ForecastRandomIntFn = int(__fastcall*)(int lo, int hi, std::uint64_t* state);
using ForecastStatusApplyFn = void(__fastcall*)(void* piece, void* gon, void* character, void* name, int amount,
                                                void* extra, int flag);
using ForecastSceneSettingsFn = char*(__fastcall*)(void* component);

ForecastRandomIntFn g_original_forecast_random_int = nullptr;
ForecastStatusApplyFn g_original_forecast_status_apply = nullptr;
ForecastSceneSettingsFn g_forecast_scene_settings = nullptr;
bool g_forecast_pick_active = false;
int g_forecast_pick_step = 0;
BoardPosition g_forecast_pick = {};

bool ForecastRealRandomTile(const char* weather, bool centre, BoardPosition* out) {
    int candidates[kForecastMaxPatches];
    int n = 0;
    for (int i = 0; i < kForecastMaxPatches; ++i) {
        const ForecastPatch& p = g_forecast_patches[i];
        if (p.serial && TextEquals(g_forecast.weathers[p.weather].real, weather)) {
            candidates[n++] = i;
        }
    }
    if (n == 0) {
        return false;
    }
    const ForecastPatch& p = g_forecast_patches[candidates[ForecastRandom() % static_cast<std::uint32_t>(n)]];
    BoardPosition t = p.at;
    if (!centre || p.ring > 0) {
        BoardPosition lo{}, hi{};
        ForecastPatchBounds(p, &lo, &hi);
        for (int tries = 0; tries < 40; ++tries) {
            const BoardPosition pick{
                lo.x + static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(hi.x - lo.x + 1)),
                lo.y + static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(hi.y - lo.y + 1))};
            t = pick;
            if (ForecastPatchHas(p, pick)) break;
        }
    }
    if (t.x < 0) t.x = 0;
    if (t.y < 0) t.y = 0;
    if (t.x > 9) t.x = 9;
    if (t.y > 9) t.y = 9;
    *out = t;
    return true;
}

void ForecastRealJudgementTiles(char* piece, const char* weather) {
    if (!IsReadableAddress(piece + 0xD4, 4 + sizeof(void*) + 4)) {
        return;
    }
    const int count = *reinterpret_cast<int*>(piece + 0xD4);
    int* tiles = *reinterpret_cast<int**>(piece + 0xD8);
    if (count <= 0 || !tiles || !IsReadableAddress(tiles, count * 2 * sizeof(int))) {
        return;
    }
    static BoardPosition pool[100];
    int n = 0;
    for (const ForecastPatch& p : g_forecast_patches) {
        if (!p.serial || !TextEquals(g_forecast.weathers[p.weather].real, weather)) continue;
        BoardPosition lo{}, hi{};
        ForecastPatchBounds(p, &lo, &hi);
        for (int ty = lo.y; ty <= hi.y; ++ty) {
            for (int tx = lo.x; tx <= hi.x; ++tx) {
                const BoardPosition t{tx, ty};
                if (t.x < 0 || t.y < 0 || t.x > 9 || t.y > 9 || !ForecastPatchHas(p, t)) continue;
                bool seen = false;
                for (int k = 0; k < n && !seen; ++k) seen = pool[k].x == t.x && pool[k].y == t.y;
                if (!seen && n < 100) pool[n++] = t;
            }
        }
    }
    const int keep = count < n ? count : n;
    for (int i = 0; i < keep; ++i) {
        const int j = i + static_cast<int>(ForecastRandom() % static_cast<std::uint32_t>(n - i));
        const BoardPosition t = pool[j];
        pool[j] = pool[i];
        pool[i] = t;
        tiles[i * 2] = t.x;
        tiles[i * 2 + 1] = t.y;
    }
    *reinterpret_cast<int*>(piece + 0xD4) = keep;
}

void ForecastSlotRun(int slot, void* self, void* a, void* b) {
    const std::uintptr_t vtable =
        self && IsReadableAddress(self, sizeof(void*)) ? *reinterpret_cast<const std::uintptr_t*>(self) : 0;
    const ForecastSlotPatch* e = nullptr;
    for (const ForecastSlotPatch& p : g_forecast_slot_patches) {
        if (p.slot == slot && vtable == g_game_base + p.vtable) {
            e = &p;
            break;
        }
    }
    if (!e || !e->original) {
        return;
    }
    const ForecastSlotFn original = reinterpret_cast<ForecastSlotFn>(e->original);
    const char* weather = ForecastRealPieceWeather(self);
    if (!weather) {
        original(self, a, b);
        return;
    }
    switch (e->mode) {
        case kForecastSlotSkipOutside: {
            BoardPosition at{};
            if (a && ForecastUnitTile(a, &at) && ForecastRealTileInside(weather, at)) {
                original(self, a, b);
            }
            return;
        }
        case kForecastSlotStrike: {
            g_forecast_pick_active = ForecastRealRandomTile(weather, false, &g_forecast_pick);
            g_forecast_pick_step = 0;
            original(self, a, b);
            g_forecast_pick_active = false;
            return;
        }
        case kForecastSlotSolar: {
            original(self, a, b);
            BoardPosition c{};
            if (ForecastRealRandomTile(weather, true, &c) &&
                IsReadableAddress(static_cast<char*>(self) + 0xC8, 2 * sizeof(int))) {
                *reinterpret_cast<int*>(static_cast<char*>(self) + 0xC8) = c.x;
                *reinterpret_cast<int*>(static_cast<char*>(self) + 0xCC) = c.y;
            }
            return;
        }
        case kForecastSlotJudgement: {
            original(self, a, b);
            ForecastRealJudgementTiles(static_cast<char*>(self), weather);
            return;
        }
        default:
            original(self, a, b);
    }
}

template <int Slot>
void __fastcall ForecastSlotStub(void* self, void* a, void* b) {
    ForecastSlotRun(Slot, self, a, b);
}

void* ForecastSlotStubFor(int slot) {
    switch (slot) {
        case 0x130: return reinterpret_cast<void*>(&ForecastSlotStub<0x130>);
        case 0x478: return reinterpret_cast<void*>(&ForecastSlotStub<0x478>);
        case 0x480: return reinterpret_cast<void*>(&ForecastSlotStub<0x480>);
        case 0x488: return reinterpret_cast<void*>(&ForecastSlotStub<0x488>);
        case 0x498: return reinterpret_cast<void*>(&ForecastSlotStub<0x498>);
        case 0x4C0: return reinterpret_cast<void*>(&ForecastSlotStub<0x4C0>);
        case 0x4C8: return reinterpret_cast<void*>(&ForecastSlotStub<0x4C8>);
        case 0x500: return reinterpret_cast<void*>(&ForecastSlotStub<0x500>);
        default: return nullptr;
    }
}

void PatchForecastWeatherSlots() {
    for (ForecastSlotPatch& p : g_forecast_slot_patches) {
        void** slot = reinterpret_cast<void**>(g_game_base + p.vtable + p.slot);
        void* stub = ForecastSlotStubFor(p.slot);
        if (!stub || !IsReadableAddress(slot, sizeof(void*)) ||
            reinterpret_cast<std::uintptr_t>(*slot) != g_game_base + p.fn) {
            Log(kOwner, "forecast: a weather slot did not match; that weather is not kept to its patches");
            continue;
        }
        DWORD old_protect = 0;
        if (!VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &old_protect)) {
            continue;
        }
        p.original = *slot;
        *slot = stub;
        DWORD unused = 0;
        VirtualProtect(slot, sizeof(void*), old_protect, &unused);
    }
}

int __fastcall Hook_ForecastRandomInt(int lo, int hi, std::uint64_t* state) {
    if (g_forecast_pick_active && lo == 0 && hi == 10) {
        const int value = g_forecast_pick_step == 0 ? g_forecast_pick.y : g_forecast_pick.x;
        if (++g_forecast_pick_step >= 2) {
            g_forecast_pick_active = false;
        }
        return value;
    }
    return g_original_forecast_random_int(lo, hi, state);
}

void __fastcall Hook_ForecastStatusApply(void* piece, void* gon, void* character, void* name, int amount, void* extra,
                                        int flag) {
    if (g_forecast_real_piece_count > 0 && character) {
        const char* weather = ForecastRealPieceWeather(piece);
        BoardPosition at{};
        if (weather && (!ForecastUnitTile(character, &at) || !ForecastRealTileInside(weather, at))) {
            return;
        }
    }
    g_original_forecast_status_apply(piece, gon, character, name, amount, extra, flag);
}

constexpr std::uint32_t kWindyGustRva = 0x9089D0;
constexpr std::uint32_t kTileEffectRva = 0x80EC00;
constexpr unsigned char kExpectedWindyGustPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr unsigned char kExpectedTileEffectPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x89, 0x4C, 0x24, 0x20, 0x4C, 0x89, 0x44, 0x24, 0x18, 0x48,
};
using WindyGustFn = void(__fastcall*)(void** holder);
using TileEffectFn = std::int64_t(__fastcall*)(void* scene, void* name, std::uint64_t tile, std::uint64_t direction,
                                               void* function, char flag);
WindyGustFn g_original_windy_gust = nullptr;
TileEffectFn g_original_tile_effect = nullptr;
const char* g_forecast_gust_weather = nullptr;
volatile LONG g_forecast_gust_logs = 0;

void __fastcall Hook_WindyGust(void** holder) {
    const char* weather =
        holder && IsReadableAddress(holder, sizeof(void*)) ? ForecastRealPieceWeather(*holder) : nullptr;
    const char* outer = g_forecast_gust_weather;
    g_forecast_gust_weather = weather;
    g_original_windy_gust(holder);
    g_forecast_gust_weather = outer;
    if (weather && g_log && InterlockedIncrement(&g_forecast_gust_logs) <= 20) {
        LogForecast("real wind gust kept to its patches", weather, 0);
    }
}

std::int64_t __fastcall Hook_TileEffect(void* scene, void* name, std::uint64_t tile, std::uint64_t direction,
                                        void* function, char flag) {
    if (g_forecast_gust_weather) {
        BoardPosition at{};
        if (!ReadBoardPosition(tile, &at) || !ForecastRealTileInside(g_forecast_gust_weather, at)) {
            return 0;
        }
    }
    return g_original_tile_effect(scene, name, tile, direction, function, flag);
}

bool InstallForecastGust() {
    void* original = nullptr;
    if (!(PrologueMatches(g_game_base, kWindyGustRva, kExpectedWindyGustPrologue, sizeof(kExpectedWindyGustPrologue)) ||
          IsMewjectorHookEntry(g_game_base, kWindyGustRva)) ||
        !g_install_hook(kWindyGustRva, 0, reinterpret_cast<void*>(&Hook_WindyGust), &original, 30, kOwner) ||
        !original || !IsExecutableAddress(original, 16)) {
        return false;
    }
    g_original_windy_gust = reinterpret_cast<WindyGustFn>(original);
    original = nullptr;
    if (!(PrologueMatches(g_game_base, kTileEffectRva, kExpectedTileEffectPrologue, sizeof(kExpectedTileEffectPrologue)) ||
          IsMewjectorHookEntry(g_game_base, kTileEffectRva)) ||
        !g_install_hook(kTileEffectRva, 0, reinterpret_cast<void*>(&Hook_TileEffect), &original, 30, kOwner) ||
        !original || !IsExecutableAddress(original, 16)) {
        return false;
    }
    g_original_tile_effect = reinterpret_cast<TileEffectFn>(original);
    return true;
}

bool InstallForecastStep2() {
    bool ok = true;
    void* original = nullptr;
    if ((PrologueMatches(g_game_base, kForecastRandomIntRva, kExpectedForecastRandomIntPrologue,
                         sizeof(kExpectedForecastRandomIntPrologue)) ||
         IsMewjectorHookEntry(g_game_base, kForecastRandomIntRva)) &&
        g_install_hook(kForecastRandomIntRva, 0, reinterpret_cast<void*>(&Hook_ForecastRandomInt), &original, 30,
                       kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_forecast_random_int = reinterpret_cast<ForecastRandomIntFn>(original);
    } else {
        ok = false;
    }
    original = nullptr;
    if ((PrologueMatches(g_game_base, kForecastStatusApplyRva, kExpectedForecastStatusApplyPrologue,
                         sizeof(kExpectedForecastStatusApplyPrologue)) ||
         IsMewjectorHookEntry(g_game_base, kForecastStatusApplyRva)) &&
        g_install_hook(kForecastStatusApplyRva, 0, reinterpret_cast<void*>(&Hook_ForecastStatusApply), &original, 30,
                       kOwner) &&
        original && IsExecutableAddress(original, 16)) {
        g_original_forecast_status_apply = reinterpret_cast<ForecastStatusApplyFn>(original);
    } else {
        ok = false;
    }
    if (PrologueMatches(g_game_base, kForecastSceneSettingsRva, kExpectedForecastSceneSettingsPrologue,
                        sizeof(kExpectedForecastSceneSettingsPrologue))) {
        g_forecast_scene_settings = reinterpret_cast<ForecastSceneSettingsFn>(g_game_base + kForecastSceneSettingsRva);
    }
    if (ok && !InstallForecastGust()) {
        Log(kOwner, "forecast: wind gust hooks could not go in; a real wind gust stays board-wide (its hits still kept)");
    }
    if (ok) {
        PatchForecastWeatherSlots();
    } else {
        Log(kOwner, "forecast: step-2 hooks could not go in; only damage weathers are kept to their patches");
    }
    return ok;
}

bool ForecastRealReady() {
    if (g_forecast_real_ready == 0) {
        bool ok = WeatherOffReady() && g_install_hook &&
                  PrologueMatches(g_game_base, kEnableWeatherRva, kExpectedEnableWeatherPrologue,
                                  sizeof(kExpectedEnableWeatherPrologue)) &&
                  (PrologueMatches(g_game_base, kTacticsReceiveDamageRva, kExpectedTacticsReceiveDamagePrologue,
                                   sizeof(kExpectedTacticsReceiveDamagePrologue)) ||
                   IsMewjectorHookEntry(g_game_base, kTacticsReceiveDamageRva));
        if (ok) {
            void* original = nullptr;
            ok = g_install_hook(kTacticsReceiveDamageRva, 0, reinterpret_cast<void*>(&Hook_TacticsReceiveDamage),
                                &original, 30, kOwner) &&
                 original && IsExecutableAddress(original, 16);
            if (ok) {
                g_original_tactics_receive_damage = reinterpret_cast<TacticsReceiveDamageFn>(original);
                g_enable_weather = reinterpret_cast<EnableWeatherFn>(g_game_base + kEnableWeatherRva);
                PatchForecastElementSlots();
                InstallForecastStep2();
            }
        }
        if (!ok) {
            Log(kOwner, "forecast: real weather hooks could not go in; real weathers are off");
        }
        g_forecast_real_ready = ok ? 1 : -1;
    }
    return g_forecast_real_ready == 1;
}

bool ForecastRealOn(const char* weather, void* battle) {
    for (const ForecastRealWeather& r : g_forecast_real) {
        if (r.battle == battle && TextEquals(r.id, weather)) {
            return true;
        }
    }
    return false;
}

int ForecastTakeRealPieces(void* world, const char* weather, void* battle) {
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
    const std::uintptr_t cleanup = g_game_base + kWeatherPieceParticleCleanupRva;
    const std::uintptr_t windy_cleanup = g_game_base + kWindyCleanupRva;
    int taken = 0;
    for (unsigned i = 0; i < count; ++i) {
        char* piece = items[i];
        if (!piece || !IsReadableAddress(piece, kWeatherPieceParticleOffset + sizeof(void*))) {
            continue;
        }
        const char* line = *reinterpret_cast<const char* const*>(piece + 0x68);
        if (line < begin || line >= end) {
            continue;
        }
        if (g_forecast_real_piece_count < kForecastMaxRealPieces) {
            ForecastRealPiece& r = g_forecast_real_pieces[g_forecast_real_piece_count++];
            r.piece = piece;
            r.battle = battle;
            lstrcpynA(r.weather, weather, sizeof(r.weather));
            ++taken;
        }
        const std::uintptr_t* vtable = *reinterpret_cast<const std::uintptr_t* const*>(piece);
        if (!vtable ||
            !IsReadableAddress(reinterpret_cast<const char*>(vtable) + kComponentVtableCleanupSlot, sizeof(void*)) ||
            (vtable[kComponentVtableCleanupSlot / sizeof(void*)] != cleanup &&
             vtable[kComponentVtableCleanupSlot / sizeof(void*)] != windy_cleanup)) {
            continue;
        }
        char* particle = *reinterpret_cast<char**>(piece + kWeatherPieceParticleOffset);
        if (!particle || !IsReadableAddress(particle + kParticleTransformOffset, sizeof(void*))) {
            continue;
        }
        char* transform = *reinterpret_cast<char**>(particle + kParticleTransformOffset);
        if (!transform || !IsReadableAddress(transform + 0x38, 0x60)) {
            continue;
        }
        double* now = reinterpret_cast<double*>(transform + kTransformPositionOffset);
        double* before = reinterpret_cast<double*>(transform + 0x38);
        now[0] = before[0] = -1000.0;
        now[1] = before[1] = -1000.0;
        now[2] = before[2] = -1000.0;
    }
    return taken;
}

void ForecastRealForget() {
    g_forecast_real_piece_count = 0;
    for (ForecastRealWeather& r : g_forecast_real) r = {};
}

void ForecastRealOnPlace(void* caster, const char* weather) {
    if (!weather || !weather[0] || !caster || !ForecastRealReady()) {
        return;
    }
    void* battle = ReadBattleKey(caster);
    if (ForecastRealOn(weather, battle)) {
        return;
    }
    void* world = g_world_of_unit(caster);
    if (!world) {
        return;
    }
    GameString name;
    if (!InitGameString(&name, weather)) {
        return;
    }
    char* quiet = g_forecast_scene_settings ? g_forecast_scene_settings(caster) : nullptr;
    if (quiet && !IsReadableAddress(quiet + kSceneSettingsQuietOffset, 1)) quiet = nullptr;
    const char was_quiet = quiet ? quiet[kSceneSettingsQuietOffset] : 0;
    if (quiet) quiet[kSceneSettingsQuietOffset] = 1;
    g_forecast_enabling = true;
    const bool turned_on = g_enable_weather(world, &name, 0) != 0;
    g_forecast_enabling = false;
    if (quiet) quiet[kSceneSettingsQuietOffset] = was_quiet;
    if (!turned_on) {
        LogForecast("real weather was already on, left board-wide", weather, 0);
        return;
    }
    for (ForecastRealWeather& r : g_forecast_real) {
        if (!r.battle || r.battle != battle) {
            lstrcpynA(r.id, weather, sizeof(r.id));
            r.battle = battle;
            break;
        }
    }
    LogForecast("real weather on, pieces taken", weather, ForecastTakeRealPieces(world, weather, battle));
}
