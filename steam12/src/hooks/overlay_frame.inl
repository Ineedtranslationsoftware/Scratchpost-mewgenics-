bool g_overlay_enabled = false;
using SwapBuffersFn = BOOL(WINAPI*)(HDC);
SwapBuffersFn g_original_swap_buffers = nullptr;
volatile LONG g_logged_overlay_draw = 0;
constexpr unsigned int kGlScissorBox = 0x0C10;
constexpr unsigned int kGlColorClearValue = 0x0C22;
constexpr unsigned int kGlColorWritemask = 0x0C23;

constexpr std::uint32_t kCursorFrameRva = 0xA437A0;
constexpr unsigned char kExpectedCursorFramePrologue[] = {
    0x40, 0x55, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xB1,
    0x48, 0x81, 0xEC, 0xE8, 0x00, 0x00, 0x00,
};

bool OverlayWanted();
void DrawOverlay(HDC dc);
bool g_swf_frame_done = false;

void __fastcall Hook_CursorFrame(void* cursor) {
  {
    ProfileScope profile_scope(kProfCursorFrame);
    const char* c = static_cast<const char*>(cursor);
    if (c && IsReadableAddress(c + kCursorModeOffset, kCursorShownOffset + 2 - kCursorModeOffset)) {
        const int state = *reinterpret_cast<const int*>(c + kCursorModeOffset) * 100 +
                          (c[kCursorShownOffset] ? 10 : 0) + (c[kCursorShownOffset + 1] ? 1 : 0);
        if (state != g_cursor_state_seen && InterlockedIncrement(&g_cursor_state_logs) <= 24) {
            char text[96];
            wsprintfA(text, "cursor: mode %d, shown %d, off %d", state / 100, (state / 10) % 10,
                      state % 10);
            Log(kOwner, text);
        }
        g_cursor_state_seen = state;
    }
    if (c && (ModUiUnderMouse() || TestPanelWantsMouse())) {
        SetCursorPicture(const_cast<char*>(c), "default");
        if (IsWritableAddress(const_cast<char*>(c) + kCursorShownOffset, 1)) {
            const_cast<char*>(c)[kCursorShownOffset] = 1;
        }
    }
    if (g_overlay_dc && OverlayWanted()) {
        DrawOverlay(g_overlay_dc);
        g_overlay_drawn_early = true;
        LogOnce(&g_logged_overlay_early, kOwner, "overlay: drawn under the game's cursor");
    }
    if (g_overlay_dc) {
        TestPanelFrame(g_overlay_dc);
    }
  }
    if (g_original_cursor_frame) {
        g_original_cursor_frame(cursor);
    }
}

void DrawOverlay(HDC dc) {
    ProfileScope profile_scope(kProfOverlayDraw);
    FinishMirrorSlides();
    if (!LoadGlFns()) {
        return;
    }
    RECT client = {};
    HWND window = WindowFromDC(dc);
    if (!window || !GetClientRect(window, &client)) {
        return;
    }
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) {
        return;
    }
    const unsigned char scissor_was_on = g_gl.is_enabled(kGlScissorTest);
    int box[4] = {};
    float clear_value[4] = {};
    unsigned char write_mask[4] = {1, 1, 1, 1};
    g_gl.get_integerv(kGlScissorBox, box);
    g_gl.get_floatv(kGlColorClearValue, clear_value);
    g_gl.get_booleanv(kGlColorWritemask, write_mask);
    g_gl.enable(kGlScissorTest);
    g_gl.color_mask(1, 1, 1, 1);
    SwfUiFrameBegin(width, height);

    if ((BoardTestVisible() || SoggyCatVisible() || BrainBadgesVisible() ||
         UnitGlitchVisible() || DeliriumBoisvertVisible()) &&
        BeginShaderLayer(width, height)) {
        ClipToGameView(GameViewBox(width, height), height);
        if (DeliriumBoisvertVisible()) {
            DrawDeliriumBoisvert(width, height);
        }
        if (UnitGlitchVisible()) {
            DrawUnitGlitch(width, height);
        }
        if (BoardTestVisible()) {
            DrawBoardTest(width, height);
        }
        if (SoggyCatVisible()) {
            SwfUiUse(kSwfGen, kSwfScreenBattle, kSwfBandBoard);
            DrawSoggyCat(width, height);
            SwfUiDone();
        }
        if (BrainBadgesVisible()) {
            SwfUiUse(kSwfErzat, kSwfScreenBattle, kSwfBandBoard);
            DrawBrainBadges(width, height);
            SwfUiDone();
        }
        EndShaderLayer();
    }
    if (DreamWashVisible() && BeginShaderLayer(width, height)) {
        ClipToGameView(GameViewBox(width, height), height);
        DrawDreamFilter(width, height);
        EndShaderLayer();
    }
    if (StandCardVisible() && BeginShaderLayer(width, height)) {
        ClipToGameView(GameViewBox(width, height), height);
        DrawStandCard(width, height);
        EndShaderLayer();
    }
    if (CollarTaintVisible()) {
        SwfUiUse(kSwfGen, kSwfScreenCollar);
        DrawCollarTaint(width, height);
        SwfUiDone();
    }
    if (g_overlay_enabled) {
        const int size = height / 10;
        const int x = width - size - 20;
        const int y = 20;
        OverlayRect(height, x - 3, y - 3, size + 6, size + 6, 0.05f, 0.05f, 0.05f);
        OverlayRect(height, x, y, size, size, 0.9f, 0.1f, 0.8f);
    }
    g_mod_ui_box_count = 0;
    if (ErzatDeviceVisible()) {
        ModUiBegin("HUD_REATTINKERER_DEVICE");
        DrawErzatDevice(width, height);
        ModUiEnd();
    }
    if (StockTickerVisible()) {
        ModUiBegin("HUD_REATTINKERER_STOCK");
        SwfUiUse(kSwfErzat);
        DrawStockTicker(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (ModulePanelVisible()) {
        ModUiBegin("HUD_REATTINKERER_MODULE");
        SwfUiUse(kSwfErzat);
        DrawModulePanel(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (ClassCodeEchoVisible()) {
        ModUiBegin();
        DrawClassCodeEcho(width, height);
        ModUiEnd();
    }
    if (CastMeterVisible()) {
        ModUiBegin();
        SwfUiUse(kSwfUnlk);
        DrawCastMeter(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (StoneVisible()) {
        ModUiBegin();
        SwfUiUse(kSwfUnlk);
        DrawSunStone(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (GrowthVisible()) {
        ModUiBegin();
        SwfUiUse(kSwfUnlk);
        DrawGrowth(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (ClothVisible()) {
        ModUiBegin();
        SwfUiUse(kSwfUnlk);
        DrawCloth(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (CorpseSkullVisible()) {
        ModUiBegin();
        SwfUiUse(kSwfUnlk);
        DrawCorpseSkull(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (HungerMeterVisible()) {
        ModUiBegin("HUD_REATBUTCHER_HUNGER");
        SwfUiUse(kSwfButch);
        DrawHungerMeter(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (FuelMeterVisible()) {
        ModUiBegin("HUD_REATTANK_FUEL");
        SwfUiUse(kSwfFurn);
        DrawFuelMeter(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (StreamerChatVisible()) {
        SwfUiUse(kSwfGen);
        DrawStreamerChat(width, height);
        SwfUiDone();
    }
    if (StreamerPanelVisible()) {
        ModUiBegin("HUD_REATHUNTER_STREAM");
        SwfUiUse(kSwfGen);
        DrawStreamerPanel(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (EatUnlockStomachVisible()) {
        ModUiBegin();
        SwfUiUse(kSwfButch);
        DrawEatUnlockStomach(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (PickupChargeMarkVisible()) {
        ModUiBegin("HUD_REATBUTCHER_OVERCHARGE");
        SwfUiUse(kSwfButch);
        DrawPickupChargeMark(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (PocketDisplayVisible()) {
        ModUiBegin("HUD_REATTHIEF_POCKET");
        SwfUiUse(kSwfThief);
        DrawPocketDisplay(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (PadVisible()) {
        SwfUiUse(kSwfGen,kSwfScreenBattle,kSwfBandBoard);
        DrawPadTiles(width,height);
        SwfUiDone();
    }
    if (ForecastTilesVisible()) {
        SwfUiUse(kSwfGen, kSwfScreenBattle, kSwfBandBoard);
        DrawForecastTiles(width, height);
        SwfUiDone();
    }
    if (CablesVisible()) {
        DrawCables(width, height);
    }
    if (ClairAimMarkVisible()) {
        SwfUiUse(kSwfGen, kSwfScreenBattle, kSwfBandBoard);
        DrawClairAimMark(width, height);
        SwfUiDone();
    }
    if (ForecastListVisible()) {
        ModUiBegin(kHudTipForecastPick);
        SwfUiUse(kSwfFcast);
        DrawForecastList(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (CardMenuVisible()) {
        const bool panel_only = !g_card_menu_open;
        if (panel_only) ModUiBegin();
        SwfUiUse(kSwfCards);
        DrawCardMenu(width, height);
        SwfUiDone();
        if (panel_only) ModUiEnd();
    }
    if (!KitchenVisible() && KitchenButtonVisible() && BeginShaderLayer(width, height)) {
        ModUiBegin();
        SwfUiUse(kSwfKitch, kSwfScreenInventory);
        DrawKitchenButton(width, height);
        SwfUiDone();
        ModUiEnd();
        EndShaderLayer();
    }
    if (g_setting_house_enabled) {
        if (RadioTabVisible() && BeginShaderLayer(width, height)) {
            ModUiBegin();
            SwfUiUse(kSwfGen, kSwfScreenHouse);
            DrawRadioTuner(width, height);
            SwfUiDone();
            ModUiEnd();
            EndShaderLayer();
        }
        if (HouseConnectionsVisible()) {
            DrawHouseConnections();
        }
        if ((KitVisible() || HouseOverviewTabVisible() || PickupPaperVisible()) && BeginShaderLayer(width, height)) {
            ModUiBegin();
            SwfUiUse(kSwfGen, kSwfScreenHouse);
            if (HouseOverviewTabVisible() && !g_overview.show_order) DrawHouseOverview(width, height);
            if (PickupPaperVisible()) DrawPickupPaper(width, height);
            if (KitVisible()) DrawKits(width,height);
            SwfUiDone();
            ModUiEnd();
            EndShaderLayer();
        }
        if (CatPileOfficeActive() && BeginShaderLayer(width, height)) {
            ModUiBegin();
            DrawMoundOffer(width, height);
            ModUiEnd();
            EndShaderLayer();
        }
        if (MoundGearDragVisible() && BeginShaderLayer(width, height)) {
            ModUiBegin();
            SwfUiUse(kSwfGen, kSwfScreenHouse);
            DrawMoundGearDrag(width, height);
            SwfUiDone();
            ModUiEnd();
            EndShaderLayer();
        }
        if ((HouseYardFilterVisible() || HouseYardNoticeVisible()) && BeginShaderLayer(width, height)) {
            ModUiBegin();
            SwfUiUse(kSwfGen, kSwfScreenHouse);
            DrawHouseYardFilter(width, height);
            SwfUiDone();
            ModUiEnd();
            EndShaderLayer();
        }
        if (HouseAwayUiVisible() && BeginShaderLayer(width, height)) {
            DrawHouseAway(width, height);
            EndShaderLayer();
        }
        if (NpcMapOpen() && NpcSliceOverlayWanted() && BeginShaderLayer(width, height)) {
            ModUiBegin();
            DrawNpcSlice(width, height);
            ModUiEnd();
            EndShaderLayer();
        }
        if (CatTalkVisible() && CatBubbleOverlayWanted() && BeginShaderLayer(width, height)) {
            DrawCatTalk(width, height);
            EndShaderLayer();
        }
    }
    if (KitchenVisible() && g_mod_ui_box_count < kMaxModUiBoxes) {
        g_mod_ui_boxes[g_mod_ui_box_count++] = {0.0f, 0.0f, static_cast<float>(width),
                                                static_cast<float>(height)};
    }
    if (ScourgeMonitorVisible()) {
        ModUiBegin();
        SwfUiUse(kSwfScrg, kSwfScreenBattle, kSwfBandTop);
        DrawScourgeMonitor(width, height);
        SwfUiDone();
        ModUiEnd();
    }
    if (TwoArrowBarVisible()) {
        DrawTwoArrowBar(width, height);
    }
    MemoryCopyBytes(g_mod_ui_shown, g_mod_ui_boxes, sizeof(ModUiBox) * g_mod_ui_box_count);
    g_mod_ui_shown_count = g_mod_ui_box_count;
    g_mod_ui_shown_tick = GetTickCount64();
    if (BloodDropsVisible()) {
        SwfUiUse(kSwfCards, kSwfScreenBattle, kSwfBandBoard);
        DrawBloodDrops(width, height);
        SwfUiDone();
    }
    if (CardPickVisible()) {
        SwfUiUse(kSwfCards, kSwfScreenLevelUp, kSwfBandTop);
        DrawCardPick(width, height);
        SwfUiDone();
    }
    if (CardFxVisible() && CombatScreenUp()) {
        SwfUiUse(kSwfCards, kSwfScreenBattle, kSwfBandTop);
        DrawCardFx(width, height);
        SwfUiDone();
    } else if (CardFxVisible()) {
        SwfUiUse(kSwfCards, kSwfScreenLevelUp, kSwfBandTop);
        DrawCardFx(width, height);
        SwfUiDone();
    }
    if (StandCdPickVisible() && BeginShaderLayer(width, height)) {
        SwfUiUse(kSwfStand, kSwfScreenLevelUp, kSwfBandTop);
        DrawStandCdPick(width, height);
        SwfUiDone();
        EndShaderLayer();
    }
    if (KitchenVisible() && BeginShaderLayer(width, height)) {
        SwfUiUse(kSwfKitch, kSwfScreenInventory, kSwfBandTop);
        DrawKitchen(width, height);
        SwfUiDone();
        EndShaderLayer();
    }
    if (ScreenFlashVisible() && BeginShaderLayer(width, height)) {
        DrawScreenFlash(width, height);
        EndShaderLayer();
    }
    if (SceneBlackVisible() && BeginShaderLayer(width, height)) {
        DrawSceneBlack(width, height);
        EndShaderLayer();
    }
    if (ConsoleScreenVisible()) {
        DrawConsoleScreen(width, height);
    }
    SwfUiFrameEnd();
    g_swf_frame_done = true;

    g_gl.color_mask(write_mask[0], write_mask[1], write_mask[2], write_mask[3]);
    g_gl.clear_color(clear_value[0], clear_value[1], clear_value[2], clear_value[3]);
    g_gl.scissor(box[0], box[1], box[2], box[3]);
    if (!scissor_was_on) {
        g_gl.disable(kGlScissorTest);
    }
    LogOnce(&g_logged_overlay_draw, kOwner, "overlay: drew on a frame");
}

bool OverlayWanted() {
    ProfileScope profile_scope(kProfOverlayWanted);
    return g_overlay_enabled || ScourgeMonitorVisible() || BoardTestVisible() || SoggyCatVisible() ||
           ErzatDeviceVisible() || StockTickerVisible() || ModulePanelVisible() ||
           ClassCodeEchoVisible() || CastMeterVisible() || StoneVisible() ||
           GrowthVisible() || ClothVisible() || CorpseSkullVisible() || CardMenuVisible() ||
           BloodDropsVisible() || HungerMeterVisible() || FuelMeterVisible() || EatUnlockStomachVisible() || PocketDisplayVisible() || CardPickVisible() || CardFxVisible() ||
           BrainBadgesVisible() || ScreenFlashVisible() || ConsoleScreenVisible() ||
           CollarTaintVisible() || UnitGlitchVisible() || DeliriumBoisvertVisible() || StandCardVisible() ||
           StandCdPickVisible() || KitchenVisible() || KitchenButtonVisible() ||
           (g_setting_house_enabled &&
            (RadioTabVisible() || HouseConnectionsVisible() || HouseOverviewTabVisible() || PickupPaperVisible() || KitVisible() || HouseYardFilterVisible() || MoundOfficeVisible() || MoundGearDragVisible() ||
             (CatTalkVisible() && CatBubbleOverlayWanted()) ||
             (NpcMapOpen() && NpcSliceOverlayWanted()) ||
             HouseAwayUiVisible())) ||
           DreamWashVisible() || SceneBlackVisible() || ForecastListVisible() ||
           PadVisible() || ForecastTilesVisible() || StreamerPanelVisible() || StreamerChatVisible() || ClairAimMarkVisible() ||
           CablesVisible() || TwoArrowBarVisible();
}

BOOL WINAPI Hook_SwapBuffers(HDC dc) {
  {
    ProfileScope profile_scope(kProfFrame);
    TryInstallRollClassListHook();
   {
    ProfileScope polls_scope(kProfFramePolls);
    if (g_stock_rule) {
        StockTick();
    }
    PollClassCodes(dc);
    PollUnlockAllClasses();
    PollUnitGlitch();
    PollTempInjuries();
    PollScourgeMonitor(dc);
    PollConduct(dc);
    CablesFrameEnd(dc);
    PollStandOverlay();
    PollStandCard(dc);
    PollStandCdPick(dc);
    PollKitchen(dc);
    if (g_setting_house_enabled) {
        PollRadioTuner(dc);
        if (ScratchpostContent()) {
            PollHouseOverview(dc);
            PollNpcTabs(dc);
        }
        PollCatBubble(dc);
        if (ScratchpostContent()) {
            PollLeslieOffice();
        }
        {
            ProfileScope mound_scope(kProfMoundTick);
            MoundOfficeTick();
            MoundJunkyardTick();
        }
    }
    PollBoardCalibration(dc);
    PollCardMenu(dc);
    PollCardPick(dc);
    PollErzatDevice(dc);
    PollForecast(dc);
    PollDreamScreen();
    PollSceneScreen();
    PollPhaseScreen();
    PollHoneyMaterial();
    PollStreamerChat();
    PollTwoArrowBar(dc);
   }
   {
    ProfileScope vision_scope(kProfVisionPoll);
    PollVision();
   }
    PollSharedHealthPop();
    g_overlay_dc = dc;
    if (!g_overlay_drawn_early && OverlayWanted()) {
        DrawOverlay(dc);
    }
    TestPanelFrame(dc);
    TestPanelFrameEnd();
    if (!g_swf_frame_done) {
        SwfUiFrameBegin(0, 0);
        SwfUiFrameEnd();
    }
    g_swf_frame_done = false;
    g_overlay_drawn_early = false;
    FlushCardSounds();
  }
    return g_original_swap_buffers ? g_original_swap_buffers(dc) : FALSE;
}

bool InstallSwapBuffersHook() {
    auto* base = reinterpret_cast<unsigned char*>(GetModuleHandleA(nullptr));
    if (!base) {
        return false;
    }
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) {
        return false;
    }
    for (auto* imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress);
         imp->Name; ++imp) {
        const char* dll = reinterpret_cast<const char*>(base + imp->Name);
        if (lstrcmpiA(dll, "gdi32.dll") != 0) {
            continue;
        }
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + imp->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA64*>(base + imp->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL64(names->u1.Ordinal)) {
                continue;
            }
            auto* by_name = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(
                base + names->u1.AddressOfData);
            if (lstrcmpA(reinterpret_cast<const char*>(by_name->Name), "SwapBuffers") != 0) {
                continue;
            }
            DWORD old = 0;
            if (!VirtualProtect(&slots->u1.Function, sizeof(ULONGLONG), PAGE_READWRITE, &old)) {
                return false;
            }
            g_original_swap_buffers = reinterpret_cast<SwapBuffersFn>(slots->u1.Function);
            slots->u1.Function = reinterpret_cast<ULONGLONG>(&Hook_SwapBuffers);
            VirtualProtect(&slots->u1.Function, sizeof(ULONGLONG), old, &old);
            ForgetReadableRegions();
            return g_original_swap_buffers != nullptr;
        }
    }
    return false;
}
