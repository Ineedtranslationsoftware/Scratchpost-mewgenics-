constexpr std::uint32_t kNpcOfficeInitRva = 0x28F680;
constexpr unsigned char kExpectedNpcOfficeInitPrologue[] = {
    0x48, 0x8B, 0xC4, 0x4C, 0x89, 0x40, 0x18, 0x55, 0x53, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41,
};
constexpr std::uint32_t kOfficeScriptRva = 0x294720;
constexpr unsigned char kExpectedOfficeScriptPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x18, 0x48, 0x8B,
};
constexpr std::uint32_t kShopInitRva = 0x7B2870;
constexpr unsigned char kExpectedShopInitPrologue[] = {
    0x48, 0x8B, 0xC4, 0x44, 0x88, 0x48, 0x20, 0x4C, 0x89, 0x40, 0x18, 0x48, 0x89, 0x50, 0x10, 0x55,
};
constexpr std::uint32_t kPendingSequenceRva = 0x1CB010;
constexpr unsigned char kExpectedPendingSequencePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C,
    0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57,
};
constexpr std::uint32_t kOfficeLeaveRva = 0x293D60;
constexpr unsigned char kExpectedOfficeLeavePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
};
constexpr std::uint32_t kTracyShortcutRva = 0x28BC40;
constexpr unsigned char kExpectedTracyShortcutPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83,
    0xEC, 0x50, 0x48, 0x8B, 0xF9, 0xE8, 0x8E, 0xF0,
};
constexpr std::uint32_t kStockFreeRva = 0x1E0CF0;
constexpr unsigned char kExpectedStockFreePrologue[] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x09, 0x48, 0x85, 0xC9, 0x74,
};
constexpr int kOfficeNpcOffset = 0x38;
constexpr int kShopRendererOffset = 0x38;
constexpr int kNpcTracy = 5;
constexpr int kNpcTink = 2;
constexpr ULONGLONG kLeslieAskMs = 8000;
constexpr float kLeslieStandX = 1120.0f, kLeslieStandY = 712.0f;

using NpcOfficeInitFn = void(__fastcall*)(void* office, int npc, void* callback);
using OfficeScriptFn = void*(__fastcall*)(void* office, GameString* script);
using ShopInitFn = void(__fastcall*)(void* shop, GameString* name, void* stock, unsigned char flag);
using PendingSequenceFn = GameString*(__fastcall*)(void* progress, GameString* out, int npc);
using OfficeLeaveFn = void(__fastcall*)(void** lambda);
using TracyShortcutFn = void(__fastcall*)(void* drawer);
using StockFreeFn = void(__fastcall*)(void* stock);
NpcOfficeInitFn g_original_npc_office_init = nullptr;
OfficeScriptFn g_original_office_script = nullptr;
ShopInitFn g_original_shop_init = nullptr;
PendingSequenceFn g_original_pending_sequence = nullptr;
OfficeLeaveFn g_original_office_leave = nullptr;
TracyShortcutFn g_tracy_shortcut = nullptr;
StockFreeFn g_stock_free = nullptr;

enum NpcOfficeMode { kOfficeNone = 0, kOfficeLeslie, kOfficeCatPile };

struct LeslieShop {
    bool ready;
    int asked_mode;
    int mode;
    ULONGLONG asked_tick;
    bool in_init;
    void* office;
    void* renderer;
    unsigned char* stand;
    unsigned char* root;
    bool speech_open;
    int last_emo;
    int last_mouth;
    ULONGLONG give_tick;
};
LeslieShop g_leslie_shop = {};
volatile LONG g_logged_leslie_stand = 0;
volatile LONG g_logged_leslie_no_tracy = 0;
void MoundShopBegin(void* shop);
void MoundShopEnd();

bool CatPileOfficeActive() {
    return g_leslie_shop.office != nullptr && g_leslie_shop.mode == kOfficeCatPile;
}

bool CatPileSpeechBusy() {
    return g_leslie_shop.speech_open;
}

void CatPileTriggerGiveReaction() {
    if (CatPileOfficeActive()) {
        g_leslie_shop.give_tick = GetTickCount64();
    }
}

void LeslieOpenShop(void* drawer) {
    LeslieShop& s = g_leslie_shop;
    if (!s.ready || !drawer) {
        Log(kOwner, "npc_leslie: his screen is not ready; the click does nothing");
        return;
    }
    s.asked_mode = kOfficeLeslie;
    s.asked_tick = GetTickCount64();
    Log(kOwner, "npc_leslie: opening his screen");
    g_tracy_shortcut(drawer);
}

void CatPileOpenOffice(void* drawer) {
    LeslieShop& s = g_leslie_shop;
    if (!s.ready || !drawer) {
        Log(kOwner, "npc_catpile: screen is not ready; the click does nothing");
        return;
    }
    s.asked_mode = kOfficeCatPile;
    s.asked_tick = GetTickCount64();
    Log(kOwner, "npc_catpile: opening The Mound screen");
    g_tracy_shortcut(drawer);
}

void __fastcall Hook_NpcOfficeInit(void* office, int npc, void* callback) {
    NpcOfficeInitFn original = g_original_npc_office_init;
    if (!original) {
        return;
    }
    LeslieShop& s = g_leslie_shop;
    const bool ours = npc == kNpcTracy && s.asked_mode != kOfficeNone && s.asked_tick &&
                      GetTickCount64() - s.asked_tick < kLeslieAskMs;
    const int next_mode = ours ? s.asked_mode : kOfficeNone;
    s.asked_tick = 0;
    s.asked_mode = kOfficeNone;
    s.office = ours ? office : nullptr;
    s.mode = next_mode;
    s.renderer = nullptr;
    s.stand = s.root = nullptr;
    s.speech_open = false;
    s.last_emo = -1;
    s.last_mouth = -1;
    s.give_tick = 0;
    s.in_init = ours;
    original(office, npc, callback);
    s.in_init = false;
    if (ours) {
        Log(kOwner, s.mode == kOfficeCatPile ? "npc_catpile: The Mound screen is up"
                                             : "npc_leslie: his screen is up");
    }
}

void* __fastcall Hook_OfficeScript(void* office, GameString* script) {
    OfficeScriptFn original = g_original_office_script;
    if (!original) {
        return nullptr;
    }
    const LeslieShop& s = g_leslie_shop;
    if (s.in_init && office == s.office && g_string_assign && script) {
        if (s.mode == kOfficeCatPile) {
            g_string_assign(script, "catpile_progression.gon", 23);
        } else {
            g_string_assign(script, "leslie_progression.gon", 22);
        }
    }
    return original(office, script);
}

const char* ShopOverrideForName(const char* shop_name);

void __fastcall Hook_ShopInit(void* shop, GameString* name, void* stock, unsigned char flag) {
    ShopInitFn original = g_original_shop_init;
    if (!original) {
        return;
    }
    LeslieShop& s = g_leslie_shop;
    const bool ours = s.in_init && g_string_assign && name && stock && IsWritableAddress(stock, 24);
    if (ours) {
        if (s.mode == kOfficeCatPile) {
            g_string_assign(name, "CatPileShop", 11);
        } else {
            g_string_assign(name, "LeslieShop", 10);
        }
        g_stock_free(stock);
        MemoryZeroBytes(stock, 24);
        flag = 0;
        if (s.mode == kOfficeCatPile) {
            MoundShopBegin(shop);
        }
    } else if (g_string_assign && g_stock_free && name && stock && IsWritableAddress(stock, 24)) {
        char cur_shop[64] = {};
        if (StdStringReadValue(name, cur_shop, sizeof(cur_shop))) {
            if (const char* replacement = ShopOverrideForName(cur_shop)) {
                g_string_assign(name, replacement, StringLength(replacement));
                g_stock_free(stock);
                MemoryZeroBytes(stock, 24);
                flag = 0;
            }
        }
    }
    original(shop, name, stock, flag);
    if (ours) {
        ReadAt(shop, kShopRendererOffset, &s.renderer);
    }
}

GameString* __fastcall Hook_PendingSequence(void* progress, GameString* out, int npc) {
    PendingSequenceFn original = g_original_pending_sequence;
    if (!original) {
        return out;
    }
    if (g_leslie_shop.in_init && out) {
        MemoryZeroBytes(out, sizeof(GameString));
        out->capacity = 0x0F;
        return out;
    }
    return original(progress, out, npc);
}

void __fastcall Hook_OfficeLeave(void** lambda) {
    OfficeLeaveFn original = g_original_office_leave;
    if (!original) {
        return;
    }
    LeslieShop& s = g_leslie_shop;
    if (lambda && s.office && *lambda == s.office &&
        IsWritableAddress(static_cast<char*>(s.office) + kOfficeNpcOffset, sizeof(int))) {
        const bool was_pile = s.mode == kOfficeCatPile;
        if (was_pile) {
            MoundShopEnd();
        }
        *reinterpret_cast<int*>(static_cast<char*>(s.office) + kOfficeNpcOffset) = kNpcTink;
        s.office = nullptr;
        s.mode = kOfficeNone;
        s.renderer = nullptr;
        s.stand = s.root = nullptr;
        s.speech_open = false;
        s.last_emo = -1;
        s.last_mouth = -1;
        s.give_tick = 0;
        Log(kOwner, was_pile ? "npc_catpile: The Mound screen was left" : "npc_leslie: his screen was left");
    }
    original(lambda);
}

void PollLeslieOffice() {
    LeslieShop& s = g_leslie_shop;
    unsigned char* renderer = static_cast<unsigned char*>(s.renderer);
    if (!s.office || !renderer || !IsReadableAddress(renderer, kRendererClipNameOffset + 0x20) ||
        renderer[kComponentDying] != 0 ||
        !StdStringEquals(renderer + kRendererClipNameOffset, "TracyOffice")) {
        s.speech_open = false;
        return;
    }
    unsigned char* root = *reinterpret_cast<unsigned char**>(renderer + kRendererClip);
    if (!root || !IsReadableAddress(root + kClipSlotCap, 0x10)) {
        return;
    }
    const int count = ClipChildCount(root);
    unsigned char* const* slots = ClipChildren(root);
    if (!slots || count <= 0 || count > 4096 || !IsReadableAddress(slots, count * sizeof(void*))) {
        return;
    }
    unsigned char* tracy = nullptr;
    float units = 1.0f;
    bool stand_here = false;
    for (int i = 0; i < count; ++i) {
        unsigned char* child = slots[i];
        if (!child || !IsWritableAddress(child + kDoFlags, kDoMinSize - kDoFlags)) {
            continue;
        }
        if (child == s.stand) {
            stand_here = true;
            continue;
        }
        const float* m = reinterpret_cast<const float*>(child + kDoMatrix);
        if (m[0] < -0.8f && m[0] > -2.5f) {
            if (m[4] > 800.0f && m[4] < 1500.0f) {
                tracy = child;
                units = 1.0f;
            } else if (m[4] > 16000.0f && m[4] < 30000.0f) {
                tracy = child;
                units = 20.0f;
            }
        }
    }
    if (!tracy) {
        LogOnce(&g_logged_leslie_no_tracy, kOwner, "npc_leslie: Tracy's sprite was not found on his screen");
        return;
    }
    tracy[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
    const bool is_pile = s.mode == kOfficeCatPile;
    if (s.root != root || !stand_here) {
        if (s.root == root && s.stand) {
            return;
        }
        GameString symbol;
        const char* sym_name = is_pile ? "REATMoundStand" : "REATLeslieStand";
        if (!InitGameString(&symbol, sym_name)) {
            return;
        }
        unsigned char* clip = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &symbol);
        s.root = root;
        if (!clip || !IsWritableAddress(clip, kClipFrame + 4)) {
            s.stand = root;
            Log(kOwner, is_pile ? "npc_catpile: clip REATMoundStand not found (is reatCatPileNpc.swf in swflist?)"
                                : "npc_leslie: clip REATLeslieStand not found (is reatHouseNpcs.swf in swflist?)");
            return;
        }
        reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(clip, tracy);
        *reinterpret_cast<const char**>(clip + kDoName) = is_pile ? "reatmoundstand" : "reatlesliestand";
        float* m = reinterpret_cast<float*>(clip + kDoMatrix);
        m[0] = 1.0f;
        m[1] = 1.0f;
        m[2] = 0.0f;
        m[3] = 0.0f;
        m[4] = kLeslieStandX * units;
        m[5] = kLeslieStandY * units;
        clip[kDoFlags] |= kDoVisible;
        reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(root, clip, false);
        s.stand = clip;
        s.last_emo = -1;
        s.last_mouth = -1;
        LogOnce(&g_logged_leslie_stand, kOwner, "npc_leslie: stand clip placed on NPC screen");
    }
    if (is_pile && s.stand && s.stand != root && IsWritableAddress(s.stand + kDoFlags, kClipFrame + 4 - kDoFlags)) {
        int root_frame = 0;
        if (IsReadableAddress(root + kClipFrame, 4)) {
            root_frame = *reinterpret_cast<const int*>(root + kClipFrame);
        }
        s.speech_open = (root_frame >= 2);

        const ULONGLONG give_now = GetTickCount64();
        const bool giving = !s.speech_open && s.give_tick != 0 && (give_now - s.give_tick < 1250ULL);
        float give_wave = 0.0f;
        float give_lean = 0.0f;
        if (giving && (give_now - s.give_tick) < 580ULL) {
            const float gt = static_cast<float>(give_now - s.give_tick) / 580.0f;
            give_wave = std::sinf(gt * 6.2831853f) * (1.0f - gt);
            give_lean = std::sinf(gt * 3.14159265f);
        }
        const float* tm = reinterpret_cast<const float*>(tracy + kDoMatrix);
        const float cam_sc = std::fabs(tm[0]) / 1.145355f;
        float* sm = reinterpret_cast<float*>(s.stand + kDoMatrix);
        sm[0] = (0.88f + 0.085f * give_wave) * cam_sc;
        sm[1] = (0.88f - 0.065f * give_wave) * cam_sc;
        sm[2] = 0.0f;
        sm[3] = 0.0f;
        sm[4] = tm[4] - (80.0f + 24.0f * give_lean) * units;
        sm[5] = tm[5] + (95.0f - 10.0f * std::fabs(give_wave)) * units;
        s.stand[kDoFlags] |= kDoVisible;

        if (!g_swf.goto_frame) {
            SwfUiEngineReady();
        }
        if (g_clip_find && g_swf.goto_frame) {
            auto find_child = [](unsigned char* parent, const char* nm, char deep) -> unsigned char* {
                GameString gs;
                if (!parent || !InitGameString(&gs, nm)) {
                    return nullptr;
                }
                return g_clip_find(parent, &gs, deep);
            };
            unsigned char* t_char = find_child(tracy, "character", 0);
            unsigned char* m_char = find_child(s.stand, "character", 0);
            if (t_char && m_char && IsReadableAddress(t_char + kClipFrame, 4) &&
                IsWritableAddress(m_char + kSwfDoPlayFlags, kClipFrame + 4 - kSwfDoPlayFlags)) {
                int emo = *reinterpret_cast<const int*>(t_char + kClipFrame);
                if (emo < 0) emo = 0;
                if (emo > 23) emo = 23;
                m_char[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
                if (emo != s.last_emo || *reinterpret_cast<const int*>(m_char + kClipFrame) != emo) {
                    g_swf.goto_frame(m_char, emo);
                    m_char[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
                    s.last_emo = emo;
                    s.last_mouth = -1;
                }
                unsigned char* t_mouth = find_child(t_char, "mouth", 1);
                unsigned char* m_mouth = find_child(m_char, "mouth", 1);
                if (t_mouth && m_mouth && IsReadableAddress(t_mouth + kClipFrame, 4) &&
                    IsWritableAddress(m_mouth + kSwfDoPlayFlags, kClipFrame + 4 - kSwfDoPlayFlags)) {
                    const bool talk_flap = giving && (give_now - s.give_tick) < 960ULL;
                    const int mf = talk_flap
                        ? static_cast<int>(((give_now - s.give_tick) / 90ULL) & 1ULL)
                        : (*reinterpret_cast<const int*>(t_mouth + kClipFrame) > 0 ? 1 : 0);
                    m_mouth[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
                    if (mf != s.last_mouth || *reinterpret_cast<const int*>(m_mouth + kClipFrame) != mf) {
                        g_swf.goto_frame(m_mouth, mf);
                        m_mouth[kSwfDoPlayFlags] &= static_cast<unsigned char>(~0x02);
                        s.last_mouth = mf;
                    }
                }
            }
        }
    }
}

void InstallLeslieShopHooks(const MewjectorApi& api, std::uintptr_t game_base) {
    LeslieShop& s = g_leslie_shop;
    if ((!g_npc_people.leslie.on && !g_npc_people.catpile.on) || !g_original_npc_map_update) {
        return;
    }
    if (!g_clip_find && (PrologueMatches(game_base, kClipFindRva, kExpectedClipFindPrologue, 16) ||
                         IsMewjectorHookEntry(game_base, kClipFindRva))) {
        g_clip_find = reinterpret_cast<ClipFindFn>(game_base + kClipFindRva);
    }
    const struct {
        std::uint32_t rva;
        const unsigned char* bytes;
    } needs[] = {
        {kNpcOfficeInitRva, kExpectedNpcOfficeInitPrologue},   {kOfficeScriptRva, kExpectedOfficeScriptPrologue},
        {kShopInitRva, kExpectedShopInitPrologue},             {kPendingSequenceRva, kExpectedPendingSequencePrologue},
        {kOfficeLeaveRva, kExpectedOfficeLeavePrologue},       {kTracyShortcutRva, kExpectedTracyShortcutPrologue},
        {kStockFreeRva, kExpectedStockFreePrologue},
    };
    for (const auto& need : needs) {
        if (!PrologueMatches(game_base, need.rva, need.bytes, 16) && !IsMewjectorHookEntry(game_base, need.rva)) {
            char text[96];
            wsprintfA(text, "NPC office bytes did not match at 0x%X; Leslie's screen off", need.rva);
            Log(kOwner, text);
            return;
        }
    }
    g_tracy_shortcut = reinterpret_cast<TracyShortcutFn>(game_base + kTracyShortcutRva);
    g_stock_free = reinterpret_cast<StockFreeFn>(game_base + kStockFreeRva);
    void* init = nullptr;
    void* script = nullptr;
    void* shop = nullptr;
    void* pending = nullptr;
    void* leave = nullptr;
    const bool ok =
        api.install_hook(kNpcOfficeInitRva, 0, reinterpret_cast<void*>(&Hook_NpcOfficeInit), &init, 30, kOwner) &&
        init && IsExecutableAddress(init, 16) &&
        api.install_hook(kOfficeScriptRva, 0, reinterpret_cast<void*>(&Hook_OfficeScript), &script, 30, kOwner) &&
        script && IsExecutableAddress(script, 16) &&
        api.install_hook(kShopInitRva, 0, reinterpret_cast<void*>(&Hook_ShopInit), &shop, 30, kOwner) &&
        shop && IsExecutableAddress(shop, 16) &&
        api.install_hook(kPendingSequenceRva, 0, reinterpret_cast<void*>(&Hook_PendingSequence), &pending, 30,
                         kOwner) &&
        pending && IsExecutableAddress(pending, 16) &&
        api.install_hook(kOfficeLeaveRva, 0, reinterpret_cast<void*>(&Hook_OfficeLeave), &leave, 30, kOwner) &&
        leave && IsExecutableAddress(leave, 16);
    if (init && IsExecutableAddress(init, 16)) g_original_npc_office_init = reinterpret_cast<NpcOfficeInitFn>(init);
    if (script && IsExecutableAddress(script, 16)) g_original_office_script = reinterpret_cast<OfficeScriptFn>(script);
    if (shop && IsExecutableAddress(shop, 16)) g_original_shop_init = reinterpret_cast<ShopInitFn>(shop);
    if (pending && IsExecutableAddress(pending, 16)) {
        g_original_pending_sequence = reinterpret_cast<PendingSequenceFn>(pending);
    }
    if (leave && IsExecutableAddress(leave, 16)) g_original_office_leave = reinterpret_cast<OfficeLeaveFn>(leave);
    s.ready = ok;
    Log(kOwner, ok ? "enable_wip=1: installed Leslie's screen (the NPC office swap)"
                   : "failed to install an NPC office hook; Leslie's screen off");
}

void InstallShopOverrideHook(const MewjectorApi& api, std::uintptr_t game_base) {
    if (g_original_shop_init) return;
    if ((!PrologueMatches(game_base, kShopInitRva, kExpectedShopInitPrologue, 16) &&
         !IsMewjectorHookEntry(game_base, kShopInitRva)) ||
        (!PrologueMatches(game_base, kStockFreeRva, kExpectedStockFreePrologue, 16) &&
         !IsMewjectorHookEntry(game_base, kStockFreeRva))) {
        return;
    }
    g_stock_free = reinterpret_cast<StockFreeFn>(game_base + kStockFreeRva);
    void* shop = nullptr;
    if (api.install_hook(kShopInitRva, 0, reinterpret_cast<void*>(&Hook_ShopInit), &shop, 30, kOwner) &&
        shop && IsExecutableAddress(shop, 16)) {
        g_original_shop_init = reinterpret_cast<ShopInitFn>(shop);
        Log(kOwner, "shop_override: installed Shop::init hook");
    }
}
