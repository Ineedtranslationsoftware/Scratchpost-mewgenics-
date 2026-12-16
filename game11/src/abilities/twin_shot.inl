constexpr const char* kTwinOwner = "ClassGimmicks.TwinShot";
constexpr int kMaxTwinFlights = 16;
constexpr double kTwinSideStart = 0.45;

struct TwinFlight {
    void* projectile;
    void* ability;
    double sx, sz, ex, ez;
    int side;
    bool copied;
    ULONGLONG seen;
};
TwinFlight g_twin_flights[kMaxTwinFlights] = {};
volatile LONG g_logged_twin_start = 0;
volatile LONG g_logged_twin_copy = 0;
volatile LONG g_logged_twin_copy_fail = 0;
volatile LONG g_logged_twin_hit = 0;
volatile LONG g_logged_twin_callback = 0;
volatile LONG g_logged_twin_arrived = 0;
volatile LONG g_logged_twin_attack_id = 0;
constexpr int kProjAttackIdOffset = 0x38;
constexpr std::uint32_t kNewAttackIdRva = 0x2B9430;
constexpr unsigned char kExpectedNewAttackIdPrologue[] = {
    0x48, 0x8B, 0x05, 0x29, 0x85, 0x10, 0x01, 0x48, 0xB9,
};
using NewAttackIdFn = std::int64_t(__fastcall*)();

bool TwinNewAttackId(void* twin) {
    if (!g_game_base || !PrologueMatches(g_game_base, kNewAttackIdRva, kExpectedNewAttackIdPrologue,
                                         sizeof(kExpectedNewAttackIdPrologue)) ||
        !IsWritableAddress(static_cast<char*>(twin) + kProjAttackIdOffset, sizeof(std::int64_t))) {
        LogOnce(&g_logged_twin_attack_id, kTwinOwner,
                "twin_shot: attack id call bytes did not match; the twin's hit may be ignored");
        return false;
    }
    const auto next = reinterpret_cast<NewAttackIdFn>(g_game_base + kNewAttackIdRva);
    *reinterpret_cast<std::int64_t*>(static_cast<char*>(twin) + kProjAttackIdOffset) = next();
    return true;
}
constexpr int kProjHitFunctionOffset = 0x58;
constexpr int kProjHitImplOffset = 0x90;
constexpr int kProjBounceImplOffset = 0x120;

bool TwinReadPtr(const void* base, int offset, void** out) {
    if (!base || !IsReadableAddress(static_cast<const char*>(base) + offset, sizeof(void*))) {
        return false;
    }
    *out = *reinterpret_cast<void* const*>(static_cast<const char*>(base) + offset);
    return true;
}

std::uintptr_t TwinImplVtableRva(const void* projectile, int offset) {
    void* impl = nullptr;
    void* vtable = nullptr;
    if (!TwinReadPtr(projectile, offset, &impl) || !impl || !TwinReadPtr(impl, 0, &vtable) || !vtable) {
        return 0;
    }
    const std::uintptr_t v = reinterpret_cast<std::uintptr_t>(vtable);
    return v > g_game_base ? v - g_game_base : 0;
}

bool TwinCopyHit(void* twin, const void* first) {
    char* t = static_cast<char*>(twin);
    void* first_impl = nullptr;
    void* twin_impl = nullptr;
    if (!TwinReadPtr(first, kProjHitImplOffset, &first_impl) || !first_impl ||
        !TwinReadPtr(twin, kProjHitImplOffset, &twin_impl) ||
        !IsWritableAddress(t + kProjHitFunctionOffset, 0x40)) {
        return false;
    }
    using CopyFn = void*(__fastcall*)(void* self, void* where);
    using DeleteFn = void(__fastcall*)(void* self, bool dealloc);
    void* const* first_vt = *reinterpret_cast<void* const* const*>(first_impl);
    if (twin_impl) {
        void* const* twin_vt = *reinterpret_cast<void* const* const*>(twin_impl);
        reinterpret_cast<DeleteFn>(twin_vt[4])(twin_impl, twin_impl != t + kProjHitFunctionOffset);
        *reinterpret_cast<void**>(t + kProjHitImplOffset) = nullptr;
    }
    void* copy = reinterpret_cast<CopyFn>(first_vt[0])(first_impl, t + kProjHitFunctionOffset);
    *reinterpret_cast<void**>(t + kProjHitImplOffset) = copy;
    return copy != nullptr;
}
constexpr int kProjCurrentTileOffset = 0x180;
void* g_twin_updating = nullptr;

void TwinNoteHit(void* character) {
    if (g_twin_updating && character) {
        LogOnce(&g_logged_twin_hit, kTwinOwner, "twin_shot: the twin shot's hit reached a unit");
    }
}

TwinFlight* FindTwinFlight(const void* projectile) {
    for (TwinFlight& f : g_twin_flights) {
        if (f.projectile && f.projectile == projectile) {
            return &f;
        }
    }
    return nullptr;
}

TwinFlight* NewTwinFlight(void* projectile) {
    const ULONGLONG now = GetTickCount64();
    TwinFlight* slot = nullptr;
    for (TwinFlight& f : g_twin_flights) {
        if (!f.projectile || now - f.seen > 4000) {
            slot = &f;
            break;
        }
    }
    if (!slot) {
        return nullptr;
    }
    *slot = {};
    slot->projectile = projectile;
    slot->seen = now;
    return slot;
}

int TwinShotPercent(const void* ability) {
    return ability ? AbilityKeywords(ability)->twin_shot : 0;
}

void TwinFlightPosition(const TwinFlight& f, double part, int percent, double* x, double* z) {
    const double dx = f.ex - f.sx;
    const double dz = f.ez - f.sz;
    const double length = std::sqrt(dx * dx + dz * dz);
    double px = 0.0, pz = 0.0;
    if (length > 1e-6) {
        px = -dz / length;
        pz = dx / length;
    }
    const double bow = REAT::Attacks::Bow(length, percent);
    const double out = f.side * (kTwinSideStart * (1.0 - part) + bow * std::sin(kSpiralPi * part));
    *x = f.sx + dx * part + px * out;
    *z = f.sz + dz * part + pz * out;
}

void TwinPin(void* projectile, const TwinFlight& f, int percent) {
    const double total = ReadProjectileDouble(projectile, kProjTotalOffset);
    double part = total > 1e-6 ? ReadProjectileDouble(projectile, kProjTraveledOffset) / total : 1.0;
    part = part < 0.0 ? 0.0 : (part > 1.0 ? 1.0 : part);
    double x = 0.0, z = 0.0;
    TwinFlightPosition(f, part, percent, &x, &z);
    WriteProjectileDouble(projectile, kProjStartXOffset, x);
    WriteProjectileDouble(projectile, kProjEndXOffset, x);
    WriteProjectileDouble(projectile, kProjStartZOffset, z);
    WriteProjectileDouble(projectile, kProjEndZOffset, z);
}

bool TwinBeforeProjectileUpdate(void* projectile) {
    if (!projectile ||
        !IsReadableAddress(static_cast<char*>(projectile) + kProjectileAbilityOffset, sizeof(void*))) {
        return false;
    }
    void* ability = *reinterpret_cast<void**>(static_cast<char*>(projectile) + kProjectileAbilityOffset);
    const int percent = TwinShotPercent(ability);
    if (percent <= 0 ||
        !IsWritableAddress(static_cast<char*>(projectile) + kProjStartXOffset,
                           kProjDoneOffset - kProjStartXOffset + sizeof(int))) {
        return false;
    }
    TwinFlight* f = FindTwinFlight(projectile);
    if (!f) {
        f = NewTwinFlight(projectile);
        if (!f) {
            return false;
        }
        f->ability = ability;
        f->sx = ReadProjectileDouble(projectile, kProjStartXOffset);
        f->sz = ReadProjectileDouble(projectile, kProjStartZOffset);
        f->ex = ReadProjectileDouble(projectile, kProjEndXOffset);
        f->ez = ReadProjectileDouble(projectile, kProjEndZOffset);
        f->side = 1;
        LogOnce(&g_logged_twin_start, kTwinOwner, "twin_shot: a shot started, its twin follows");
    }
    f->seen = GetTickCount64();
    TwinPin(projectile, *f, percent);
    g_twin_updating = f->side < 0 ? projectile : nullptr;
    return true;
}

void TwinAfterProjectileUpdate(void* projectile) {
    g_twin_updating = nullptr;
    TwinFlight* f = FindTwinFlight(projectile);
    if (!f) {
        return;
    }
    const char* p = static_cast<const char*>(projectile);
    const bool done = IsReadableAddress(p + kProjDoneOffset, sizeof(int)) &&
                      *reinterpret_cast<const int*>(p + kProjDoneOffset) != 0;
    if (f->side == 1 && !f->copied && !done) {
        f->copied = true;
        const std::uint64_t dest = *reinterpret_cast<const std::uint64_t*>(p + kProjDestTileOffset);
        std::uint64_t* current = reinterpret_cast<std::uint64_t*>(static_cast<char*>(projectile) + kProjCurrentTileOffset);
        const std::uint64_t saved = *current;
        BoardPosition caster_tile = {};
        if (SpiralCasterTile(f->ability, &caster_tile)) {
            *current = PackBoardPosition(caster_tile);
        }
        void* twin = g_projectile_bounce ? g_projectile_bounce(projectile, dest) : nullptr;
        *current = saved;
        TwinFlight* t = twin && IsWritableAddress(static_cast<char*>(twin) + kProjStartXOffset,
                                                  kProjDoneOffset - kProjStartXOffset + sizeof(int))
                            ? NewTwinFlight(twin) : nullptr;
        if (t && g_log && InterlockedCompareExchange(&g_logged_twin_callback, 1, 0) == 0) {
            char text[200];
            wsprintfA(text, "twin_shot: hit impl vtables first %p twin %p, bounce maker first %p twin %p",
                      reinterpret_cast<void*>(TwinImplVtableRva(projectile, kProjHitImplOffset)),
                      reinterpret_cast<void*>(TwinImplVtableRva(twin, kProjHitImplOffset)),
                      reinterpret_cast<void*>(TwinImplVtableRva(projectile, kProjBounceImplOffset)),
                      reinterpret_cast<void*>(TwinImplVtableRva(twin, kProjBounceImplOffset)));
            Log(kTwinOwner, text);
        }
        if (t) {
            const bool copied = TwinCopyHit(twin, projectile);
            TwinNewAttackId(twin);
            LogOnce(&g_logged_twin_copy, kTwinOwner,
                    copied ? "twin_shot: the twin shot was made, with a copy of the first shot's hit"
                           : "twin_shot: the twin shot was made, its hit could not be copied");
            const TwinFlight first = *FindTwinFlight(projectile);
            t->ability = first.ability;
            t->sx = first.sx;
            t->sz = first.sz;
            t->ex = first.ex;
            t->ez = first.ez;
            t->side = -1;
            t->copied = true;
            static_cast<char*>(twin)[kProjOutboundOffset] = 0;
            static_cast<char*>(twin)[kProjPiercingOffset] = 0;
            TwinPin(twin, *t, TwinShotPercent(first.ability));
        } else {
            LogOnce(&g_logged_twin_copy_fail, kTwinOwner,
                    "twin_shot: the twin shot could not be made; one shot only");
        }
        f = FindTwinFlight(projectile);
    }
    if (done && f) {
        if (f->side < 0 && g_log && InterlockedCompareExchange(&g_logged_twin_arrived, 1, 0) == 0) {
            char text[160];
            wsprintfA(text, "twin_shot: the twin shot finished (flown x100 %d of %d)",
                      static_cast<int>(ReadProjectileDouble(projectile, kProjTraveledOffset) * 100),
                      static_cast<int>(ReadProjectileDouble(projectile, kProjTotalOffset) * 100));
            Log(kTwinOwner, text);
        }
        f->projectile = nullptr;
    }
}
