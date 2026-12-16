constexpr std::uint32_t kStatusMenuUpdateRva = 0x839F90;
constexpr unsigned char kExpectedStatusMenuUpdatePrologue[] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x55,
    0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
};
constexpr std::size_t kStatusMenuDisplayOffset = 0x38;
constexpr std::size_t kDisplayFlagsOffset = 0x08;
constexpr unsigned char kDisplayVisibleBit = 0x20;
using StatusMenuUpdateFn = void(__fastcall*)(void* menu);
StatusMenuUpdateFn g_original_status_menu_update = nullptr;
DisplayFindChildFn g_display_find_child = nullptr;
volatile LONG g_logged_portrait_hidden = 0;

void HideStatusPortraitBox(void* menu) {
    if (!g_display_find_child) return;
    void* const* slot = reinterpret_cast<void* const*>(static_cast<char*>(menu) + kStatusMenuDisplayOffset);
    if (!IsReadableAddress(slot, sizeof(void*)) || !*slot) return;
    static const char kName[] = "portrait_box";
    GameShortString path = {};
    for (int i = 0; kName[i]; ++i) path.buf[i] = kName[i];
    path.size = sizeof(kName) - 1;
    path.capacity = 15;
    unsigned char* box = static_cast<unsigned char*>(g_display_find_child(*slot, &path));
    if (!box || !IsWritableAddress(box + kDisplayFlagsOffset, 1)) return;
    box[kDisplayFlagsOffset] &= static_cast<unsigned char>(~kDisplayVisibleBit);
    if (InterlockedCompareExchange(&g_logged_portrait_hidden, 1, 0) == 0) {
        Log(kOwner, "erzat device: game portrait panel hidden under the device");
    }
}

void __fastcall Hook_StatusMenuUpdate(void* menu) {
    StatusMenuUpdateFn original = g_original_status_menu_update;
    if (original) original(menu);
    if (menu && ErzatDeviceVisible()) HideStatusPortraitBox(menu);
}
