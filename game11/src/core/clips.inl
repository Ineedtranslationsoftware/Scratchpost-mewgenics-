constexpr std::uint32_t kCreateClipRva = 0x9BB890;
constexpr unsigned char kExpectedCreateClipPrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x56,
};
using CreateClipFn = unsigned char*(__fastcall*)(void* unused, GameString* name);
constexpr std::uint32_t kAddChildRva = 0x999B90;
constexpr unsigned char kExpectedAddChildPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x56, 0x57, 0x48, 0x8D, 0x6C, 0x24,
};
using AddChildFn = void(__fastcall*)(void* container, void* child, bool flag);
constexpr std::uint32_t kClipGotoLabelRva = 0x9A8C00;
constexpr unsigned char kExpectedClipGotoLabelPrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89,
};
using ClipGotoLabelFn = void(__fastcall*)(void* clip, GameString* label);
constexpr std::uint32_t kCopyPlacementRva = 0x9B1A10;
constexpr unsigned char kExpectedCopyPlacementPrologue[] = {
    0x0F, 0x10, 0x42, 0x60, 0x4C, 0x8B, 0xC9, 0x4C, 0x8B, 0xC2, 0x0F, 0x11,
};
using CopyPlacementFn = void(__fastcall*)(void* to, const void* from);
constexpr std::uint32_t kSwfGotoFrameRva = 0x9A88A0;
constexpr unsigned char kExpectedSwfGotoFramePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48,
};
using SwfGotoFrameFn = void(__fastcall*)(void* clip, int frame);
constexpr std::uint32_t kDisplayFindChildRva = 0x5A100;
constexpr unsigned char kExpectedDisplayFindChildPrologue[] = {
    0x48, 0x89, 0x54, 0x24, 0x10, 0x53, 0x56, 0x57,
    0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xF2, 0x48,
};
using DisplayFindChildFn = void*(__fastcall*)(void* wrapper, void* path);
struct GameShortString {
    char buf[16];
    unsigned long long size;
    unsigned long long capacity;
};

constexpr std::size_t kDoFlags = 0x08;
constexpr unsigned char kDoVisible = 0x20;
constexpr std::size_t kDoMinSize = 0x98;
constexpr std::size_t kClipSlotCap = 0xA8;
constexpr std::size_t kClipSlotCount = 0xAC;
constexpr std::size_t kClipSlots = 0xB0;
constexpr std::size_t kClipDefinition = 0xD0;
constexpr std::size_t kClipFrame = 0xD8;
constexpr std::size_t kRendererClip = 0x80;
constexpr std::size_t kDoMatrix = 0x60;
constexpr std::size_t kDoColorMult = 0x78;
constexpr std::size_t kDoParent = 0x38;
constexpr std::size_t kDoName = 0x48;
constexpr int kSwfDoPlayFlags = 0x09;

int ClipChildCount(const unsigned char* clip) {
    return static_cast<int>(*reinterpret_cast<const std::uint32_t*>(clip + kClipSlotCount));
}

unsigned char* const* ClipChildren(const unsigned char* clip) {
    const std::uint32_t cap = *reinterpret_cast<const std::uint32_t*>(clip + kClipSlotCap);
    return cap > 4 ? *reinterpret_cast<unsigned char* const* const*>(clip + kClipSlots)
                   : reinterpret_cast<unsigned char* const*>(clip + kClipSlots);
}
