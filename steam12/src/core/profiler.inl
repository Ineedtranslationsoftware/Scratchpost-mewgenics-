enum ProfileId {
    kProfMove,
    kProfEndMove,
    kProfDoAction,
    kProfTrigger,
    kProfTargetBuild,
    kProfTargetValid,
    kProfEffectDispatch,
    kProfReceiveDamage,
    kProfGonGetField,
    kProfBeginTurn,
    kProfEndTurn,
    kProfPathValues,
    kProfCombatMenu,
    kProfAvailability,
    kProfThrowTargets,
    kProfStringsLookup,
    kProfTemporaryApply,
    kProfAttachPassive,
    kProfAbilityParse,
    kProfPassiveAuraBeginTurn,
    kProfRefreshAuras,
    kProfRefreshWeeping,
    kProfRefreshIntimidate,
    kProfProximityMines,
    kProfMoveOriginal,
    kProfAuraRegister,
    kProfPassiveLookup,
    kProfFrame,
    kProfIsEnemy,
    kProfVisualUpdate,
    kProfAiScore,
    kProfApplyAtTile,
    kProfAoeProvider,
    kProfRendererDraw,
    kProfCursorFrame,
    kProfOverlayWanted,
    kProfOverlayDraw,
    kProfVisionPoll,
    kProfFramePolls,
    kProfStandBrainFilter,
    kProfRollChance,
    kProfStreamer,
    kProfReceiveDamageGame,
    kProfAttachPassiveGame,
    kProfClairHover,
    kProfClairAsk,
    kProfHouseUpdate,
    kProfHouseYard,
    kProfMoundTick,
    kProfCount
};
const char* const kProfileNames[kProfCount] = {
    "TacticsObject::Move", "Character::EndMove", "Character::DoAction",
    "Ability::trigger", "Ability target build", "Ability target valid",
    "Effect dispatch", "Receive damage", "Gon get field", "BeginTurn",
    "EndTurn", "Grid path values", "Combat menu update",
    "Ability availability", "Throw targets", "Strings lookup",
    "Temporary apply", "Attach passive", "Ability parse",
    "Passive aura begin turn", "  RefreshNativeAuras",
    "  RefreshWeepingAngelProbes", "  RefreshIntimidateState",
    "  TriggerProximityMines", "  Move: the game's own Move",
    "  RegisterNativeAuraHolder", "  Passive lookup (uncached scan)",
    "Frame: DLL polls + overlay (no swap)", "Character::IsEnemy (with game)",
    "Character visual update (with game)", "AI score character (with game)", "Ability apply at tile (with game)",
    "Area provider (with game)", "Renderer draw: DLL part", "Cursor frame: DLL part",
    "  OverlayWanted", "  DrawOverlay", "  PollVision", "  Frame polls (UI, stand, cards, kitchen, scenes)",
    "  Stand brain tile filter", "Chance roll (true_probability)", "  Streamer chat + panel",
    "  Receive damage: the game's own", "  Attach passive: the game's own",
    "Clairvoyant hover (whole frame)", "  Clairvoyant: ask the AI (one plan)",
    "House update: DLL part", "  House yard update", "  Mound office + furniture ticks"};
struct ProfileSlot {
    volatile LONG64 calls;
    volatile LONG64 ticks;
    volatile LONG64 max_ticks;
};
ProfileSlot g_profile_slots[kProfCount] = {};
bool g_profile_enabled = false;
LONG64 g_profile_frequency = 1;
volatile LONG64 g_profile_last_dump = 0;

SIZE_T AppendDecimal(char* out, SIZE_T position, SIZE_T cap, LONG64 value) {
    char digits[24];
    int count = 0;
    if (value < 0) {
        position = AppendText(out, position, cap, "-");
        value = -value;
    }
    do {
        digits[count++] = static_cast<char>('0' + value % 10);
        value /= 10;
    } while (value > 0 && count < 23);
    while (count > 0 && position + 1 < cap) {
        out[position++] = digits[--count];
    }
    if (position < cap) {
        out[position] = 0;
    }
    return position;
}

void ProfileDumpIfDue() {
    const LONG64 now = static_cast<LONG64>(GetTickCount64());
    LONG64 last = g_profile_last_dump;
    if (last == 0) {
        InterlockedCompareExchange64(&g_profile_last_dump, now, 0);
        return;
    }
    if (now - last < 10000 ||
        InterlockedCompareExchange64(&g_profile_last_dump, now, last) != last) {
        return;
    }
    for (int i = 0; i < kProfCount; ++i) {
        const LONG64 calls = InterlockedExchange64(&g_profile_slots[i].calls, 0);
        const LONG64 ticks = InterlockedExchange64(&g_profile_slots[i].ticks, 0);
        const LONG64 worst =
            InterlockedExchange64(&g_profile_slots[i].max_ticks, 0);
        if (calls == 0) {
            continue;
        }
        const LONG64 total_us = ticks * 1000000 / g_profile_frequency;
        const LONG64 worst_us = worst * 1000000 / g_profile_frequency;
        char message[192];
        message[0] = 0;
        SIZE_T cursor = AppendText(message, 0, sizeof(message), "profile ");
        cursor = AppendText(message, cursor, sizeof(message), kProfileNames[i]);
        cursor = AppendText(message, cursor, sizeof(message), ": calls=");
        cursor = AppendDecimal(message, cursor, sizeof(message), calls);
        cursor = AppendText(message, cursor, sizeof(message), " total_ms=");
        cursor = AppendDecimal(message, cursor, sizeof(message), total_us / 1000);
        cursor = AppendText(message, cursor, sizeof(message), " avg_us=");
        cursor = AppendDecimal(message, cursor, sizeof(message), total_us / calls);
        cursor = AppendText(message, cursor, sizeof(message), " worst_us=");
        AppendDecimal(message, cursor, sizeof(message), worst_us);
        Log(kOwner, message);
    }
    Log(kOwner, "profile ---- end of 10 second window ----");
}

struct ProfileScope {
    int id;
    LONG64 start;
    explicit ProfileScope(int profile_id) : id(profile_id), start(0) {
        if (g_profile_enabled) {
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            start = now.QuadPart;
        }
    }
    ~ProfileScope() {
        if (!start) {
            return;
        }
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        const LONG64 elapsed = now.QuadPart - start;
        ProfileSlot& slot = g_profile_slots[id];
        InterlockedIncrement64(&slot.calls);
        InterlockedAdd64(&slot.ticks, elapsed);
        LONG64 seen = slot.max_ticks;
        while (elapsed > seen &&
               InterlockedCompareExchange64(&slot.max_ticks, elapsed, seen) !=
                   seen) {
            seen = slot.max_ticks;
        }
        ProfileDumpIfDue();
    }
};
