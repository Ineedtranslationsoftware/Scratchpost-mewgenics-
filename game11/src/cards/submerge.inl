CharacterOnCorpsePopFn g_original_corpse_pop = nullptr;

constexpr std::uint32_t kCharacterVisualUpdateRva = 0x108490;
constexpr unsigned char kExpectedCharacterVisualUpdatePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57,
    0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
};
constexpr std::uint32_t kGridTileAtRva = 0x8AB870;
constexpr std::size_t kTileShroudOffset = 0x88;
constexpr std::size_t kTileLiquidOffset = 0xB0;
constexpr std::size_t kCharacterTacticsOffset = 0x60;
constexpr std::size_t kCharacterGridOffset = 0x80;
constexpr std::size_t kCharacterShroudNodeOffset = 0xA0;
using CharacterVisualUpdateFn = void(__fastcall*)(void* character);
using GridTileAtFn = void*(__fastcall*)(void* grid, std::uint64_t position, char layer);
CharacterVisualUpdateFn g_original_character_visual_update = nullptr;
volatile LONG g_logged_submerged_look = 0;
volatile LONG g_logged_submerged_look_missing = 0;
volatile LONG g_submerge_look_traces = 0;

int SubmergeTraceHeight(void* character) {
    void* position = IsReadableAddress(static_cast<char*>(character) + 0x38, sizeof(void*))
                         ? *reinterpret_cast<void**>(static_cast<char*>(character) + 0x38)
                         : nullptr;
    if (!position || !IsReadableAddress(static_cast<char*>(position) + 0x88, sizeof(double))) {
        return -99999;
    }
    return static_cast<int>(*reinterpret_cast<double*>(static_cast<char*>(position) + 0x88) * 1000);
}

unsigned char* SubmergeTileShroud(void* character) {
    if (!g_game_base || !IsReadableAddress(static_cast<char*>(character) + kCharacterGridOffset,
                                           sizeof(void*))) {
        return nullptr;
    }
    void* tactics = *reinterpret_cast<void**>(static_cast<char*>(character) +
                                              kCharacterTacticsOffset);
    void* grid = *reinterpret_cast<void**>(static_cast<char*>(character) +
                                           kCharacterGridOffset);
    if (!tactics || !grid || !IsReadableAddress(static_cast<char*>(tactics) + 0x48, 8)) {
        return nullptr;
    }
    const std::uint64_t position =
        *reinterpret_cast<const std::uint64_t*>(static_cast<char*>(tactics) + 0x48);
    auto tile_at = reinterpret_cast<GridTileAtFn>(g_game_base + kGridTileAtRva);
    auto* tile = static_cast<unsigned char*>(tile_at(grid, position, 0));
    if (!tile || !IsWritableAddress(tile + kTileShroudOffset, 32) ||
        !IsWritableAddress(tile + kTileLiquidOffset, 1)) {
        return nullptr;
    }
    return tile + kTileShroudOffset;
}

void CandleSteerPrimedUpdate(void* character);

bool PassiveSubmergeVisual(void* character, const char** shroud_out, int* depth_out);

void __fastcall Hook_CharacterVisualUpdate(void* character) {
    ProfileScope profile_scope(kProfVisualUpdate);
    CharacterVisualUpdateFn original = g_original_character_visual_update;
    if (!original) {
        return;
    }
    unsigned char* shroud = nullptr;
    unsigned char saved[32];
    unsigned char saved_liquid = 0;
    if (g_mirror_slide_count > 0 && character) {
        StepMirrorSlideFor(character);
    }
    PrimeFixedUpdate(character);
    CandleSteerPrimedUpdate(character);
    const SigilHiddenUnit* submerge = character ? FindSigilSubmergeUnit(character) : nullptr;
    const char* passive_shroud = nullptr;
    int passive_depth = 0;
    const bool passive_sub = !submerge && character && PassiveSubmergeVisual(character, &passive_shroud, &passive_depth);
    if (submerge || passive_sub) {
        shroud = SubmergeTileShroud(character);
        if (shroud && submerge && InterlockedIncrement(&g_submerge_look_traces) <= 4) {
            char was[32] = {};
            StdStringReadValue(shroud, was, sizeof(was));
            void* tactics = *reinterpret_cast<void**>(static_cast<char*>(character) +
                                                      kCharacterTacticsOffset);
            const int flying = tactics && IsReadableAddress(static_cast<char*>(tactics) + 0x63, 1)
                                   ? *(static_cast<unsigned char*>(tactics) + 0x63)
                                   : -1;
            char text[200];
            wsprintfA(text, "sigil_submerge trace: unit=%p tile='%s' height=%d c8b=%d flying=%d",
                      character, was, SubmergeTraceHeight(character),
                      *(static_cast<unsigned char*>(character) + 0xC8B), flying);
            Log(kOwner, text);
        }
        if (shroud) {
            MemoryCopyBytes(saved, shroud, sizeof(saved));
            unsigned char* liquid = shroud - kTileShroudOffset + kTileLiquidOffset;
            saved_liquid = *liquid;
            *liquid = 1;
            const char* clip = submerge ? SigilSubmergeShroud(submerge) : (passive_shroud ? passive_shroud : "WaterShroud");
            const SIZE_T length = StringLength(clip);
            unsigned char liquid_name[32] = {};
            if (length < 16) {
                MemoryCopyBytes(liquid_name, clip, length);
                *reinterpret_cast<std::uint64_t*>(liquid_name + 0x10) = length;
                *reinterpret_cast<std::uint64_t*>(liquid_name + 0x18) = 15;
                MemoryCopyBytes(shroud, liquid_name, sizeof(liquid_name));
            }
        }
    }
    original(character);
    if (shroud) {
        MemoryCopyBytes(shroud, saved, sizeof(saved));
        *(shroud - kTileShroudOffset + kTileLiquidOffset) = saved_liquid;
        const bool node = IsReadableAddress(static_cast<char*>(character) +
                                                kCharacterShroudNodeOffset, sizeof(void*)) &&
                          *reinterpret_cast<void**>(static_cast<char*>(character) +
                                                    kCharacterShroudNodeOffset) != nullptr;
        if (submerge && g_submerge_look_traces <= 4) {
            char text[120];
            wsprintfA(text, "sigil_submerge trace: after update node=%d height=%d", node ? 1 : 0,
                      SubmergeTraceHeight(character));
            Log(kOwner, text);
        }
        if (node) {
            LogOnce(&g_logged_submerged_look, kOwner,
                    "sigil_submerge: summon drawn in its liquid on any tile");
            const int depth = submerge ? SigilSubmergeDepth(submerge) : passive_depth;
            void* position = *reinterpret_cast<void**>(static_cast<char*>(character) + 0x38);
            if (depth > 0 && character != g_panel_turn_unit && position &&
                IsWritableAddress(static_cast<char*>(position) + 0x88, sizeof(double)) &&
                IsWritableAddress(static_cast<char*>(character) + 0xB0, sizeof(double))) {
                const double height = -0.1 - depth / 1000.0;
                *reinterpret_cast<double*>(static_cast<char*>(position) + 0x88) = height;
                *reinterpret_cast<double*>(static_cast<char*>(character) + 0xB0) = height;
            }
        }
    }
}

void CreditCorpsePop(void* corpse);
void UnitReactionOnCorpsePop(void* corpse);

void __fastcall Hook_CharacterOnCorpsePop(void* character, char flag) {
    void* battle = ReadBattleKey(character);
    CharacterOnCorpsePopFn original = g_original_corpse_pop;
    ForgetSigilHiddenUnit(character);
    const int corpse_bones =
        character == g_evolving_unit ? 0 : SigilCorpseBones(character);
    void* destroyer = battle ? CorpseDestroyer(character) : nullptr;
    bool pays[kMaxCardDecks] = {};
    bool any_pays = false;
    for (int i = 0; i < kMaxCardDecks; ++i) {
        const CardDeckState& deck = g_card_decks[i];
        pays[i] = battle && deck.character && deck.battle == battle &&
                  OnOwnersSide(deck.character, destroyer);
        any_pays = any_pays || pays[i];
    }
    FxTile corpse = {};
    if (battle && corpse_bones > 0 && any_pays) {
        CaptureFxTile(character, &corpse);
        if (corpse_bones > 1) {
            SigilFxFire(character, "sigil_corpse_bones");
        }
    }
    if (battle) {
        UnitReactionOnCorpsePop(character);
    }
    if (original) {
        original(character, flag);
    }
    CreditCorpsePop(character);
    if (!battle) {
        return;
    }
    for (int i = 0; i < kMaxCardDecks; ++i) {
        CardDeckState& deck = g_card_decks[i];
        if (!deck.character || deck.battle != battle) {
            continue;
        }
        char text[128];
        if (!pays[i]) {
            wsprintfA(text, "card_deck: corpse %p destroyed by %p (the other side), no bones",
                      character, destroyer);
            CardLog(text);
            continue;
        }
        deck.bones += corpse_bones;
        SpawnCurrencyFx(&deck, 1, corpse_bones, corpse);
        wsprintfA(text, "card_deck: deck %p corpse %p destroyed, %d bones",
                  &deck, character, deck.bones);
        CardLog(text);
    }
}
