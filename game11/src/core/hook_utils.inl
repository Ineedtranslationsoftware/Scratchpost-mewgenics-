bool ReadPeImageSize(std::uintptr_t image_base, DWORD* image_size_out) {
    if (!image_base || !image_size_out) {
        return false;
    }
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image_base);
    if (!IsReadableAddress(dos, sizeof(*dos)) ||
        dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew > 0x100000) {
        return false;
    }
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(
        image_base + static_cast<std::uintptr_t>(dos->e_lfanew));
    if (!IsReadableAddress(nt, sizeof(*nt)) ||
        nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt->OptionalHeader.SizeOfImage == 0) {
        return false;
    }
    *image_size_out = nt->OptionalHeader.SizeOfImage;
    return true;
}

bool IsRvaInsideImage(std::uintptr_t image_base, std::uint32_t rva,
                      SIZE_T bytes) {
    DWORD image_size = 0;
    if (!ReadPeImageSize(image_base, &image_size)) {
        return false;
    }
    if (rva > image_size || bytes > image_size - rva) {
        return false;
    }
    MEMORY_BASIC_INFORMATION mbi{};
    const auto* target = reinterpret_cast<const void*>(image_base + rva);
    if (!VirtualQuery(target, &mbi, sizeof(mbi))) {
        return false;
    }
    return reinterpret_cast<std::uintptr_t>(mbi.AllocationBase) == image_base;
}

bool PrologueMatches(std::uintptr_t game_base, std::uint32_t rva,
                      const unsigned char* expected, SIZE_T len) {
    if (!IsRvaInsideImage(game_base, rva, len)) {
        return false;
    }
    const auto* target = reinterpret_cast<const void*>(game_base + rva);
    return IsExecutableAddress(target, len) &&
           MemoryEquals(target, expected, len);
}

bool IsMewjectorHookEntry(std::uintptr_t game_base, std::uint32_t rva) {
    if (!IsRvaInsideImage(game_base, rva, 2)) {
        return false;
    }
    const auto* bytes = reinterpret_cast<const unsigned char*>(game_base + rva);
    if (!IsReadableAddress(bytes, 2)) {
        return false;
    }
    return bytes[0] == 0xE9 || (bytes[0] == 0xFF && bytes[1] == 0x25);
}
