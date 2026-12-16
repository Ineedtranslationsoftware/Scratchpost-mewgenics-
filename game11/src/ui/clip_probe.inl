bool g_probe_clips = false;

constexpr std::uint32_t kDisplaySetClipRva = 0x97A900;
constexpr unsigned char kExpectedDisplaySetClipPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x54,
    0x24, 0x10, 0x55, 0x56, 0x57, 0x48, 0x81, 0xEC,
};
using DisplaySetClipFn = void(__fastcall*)(void* display, void* name);
DisplaySetClipFn g_original_display_set_clip = nullptr;
volatile LONG g_probe_clip_logs = 0;
void CollarTaintSawClip(void* renderer, const char* name);
void SwfUiSawClip(void* renderer, const char* name);

void __fastcall Hook_DisplaySetClip(void* display, void* name) {
    DisplaySetClipFn original = g_original_display_set_clip;
    char clip[64] = {};
    const bool named = name && StdStringReadValue(name, clip, sizeof(clip));
    if (g_probe_clips && named) {
        if ((TextContainsCase(clip, "Shroud") || TextContainsCase(clip, "Mask")) &&
            InterlockedIncrement(&g_probe_clip_logs) <= 300) {
            void* frames[10] = {};
            const USHORT count = RtlCaptureStackBackTrace(1, 10, frames, nullptr);
            void* entity = IsReadableAddress(static_cast<char*>(display) + 0x18, sizeof(void*))
                               ? *reinterpret_cast<void**>(static_cast<char*>(display) + 0x18)
                               : nullptr;
            char text[512];
            int used = wsprintfA(text, "probe_clip: %s display=%p entity=%p from", clip,
                                 display, entity);
            for (USHORT i = 0; i < count && used < 470; ++i) {
                const std::uintptr_t at = reinterpret_cast<std::uintptr_t>(frames[i]);
                if (at > g_game_base && at < g_game_base + 0x1500000) {
                    used += wsprintfA(text + used, " +0x%X",
                                      static_cast<unsigned>(at - g_game_base));
                } else {
                    used += wsprintfA(text + used, " ext");
                }
            }
            Log(kOwner, text);
        }
    }
    if (original) {
        original(display, name);
    }
    if (named) {
        CollarTaintSawClip(display, clip);
        SwfUiSawClip(display, clip);
    }
}
