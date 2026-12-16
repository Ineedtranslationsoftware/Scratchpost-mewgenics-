bool CatDataHasLiteralTag(const void* cat_data, const char* tag) {
    if (!cat_data || !tag || !IsReadableAddress(cat_data, 0xC30)) {
        return false;
    }
    const SIZE_T tag_length = StringLength(tag);
    if (tag_length == 0) {
        return false;
    }
    for (int offset = 0; offset <= 0xC10; offset += 8) {
        if (ReadableStdStringEqualsLiteral(
                static_cast<const char*>(cat_data) + offset,
                tag, tag_length)) {
            return true;
        }
    }
    return false;
}

bool CatDataPointersHaveLiteralTag(const void* cat_data, const char* tag) {
    if (!cat_data || !tag || !IsReadableAddress(cat_data, 0xC30)) {
        return false;
    }
    const SIZE_T tag_length = StringLength(tag);
    if (tag_length == 0) {
        return false;
    }
    for (SIZE_T offset = 0; offset + sizeof(void*) <= 0xC30; offset += 8) {
        const void* pointer = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(cat_data) + offset);
        if (!pointer || !IsReadableAddress(pointer, tag_length)) {
            continue;
        }
        if (std::memcmp(pointer, tag, tag_length) == 0 ||
            StdStringEquals(pointer, tag)) {
            return true;
        }
        const bool readable_window = IsReadableAddress(pointer, 0x1F + tag_length);
        for (SIZE_T byte_offset = 1; byte_offset < 0x20; ++byte_offset) {
            const auto* candidate = static_cast<const char*>(pointer) +
                                    byte_offset;
            if ((readable_window || IsReadableAddress(candidate, tag_length)) &&
                std::memcmp(candidate, tag, tag_length) == 0) {
                return true;
            }
        }
        if (!IsReadableAddress(pointer, 0x20)) {
            continue;
        }
        const bool readable_strings = IsReadableAddress(pointer, 16 * 0x20);
        for (int entry = 0; entry < 16; ++entry) {
            const auto* string_value = static_cast<const char*>(pointer) +
                                       entry * 0x20;
            if ((readable_strings || IsReadableAddress(string_value, 0x20)) &&
                ReadableStdStringEqualsLiteral(string_value, tag, tag_length)) {
                return true;
            }
        }
    }
    return false;
}

constexpr SIZE_T kStrictTagUnitDataOffset = 0x240;
struct StrictTagCacheEntry {
    const void* character;
    const void* tactics;
    const void* data;
    char tag[48];
    bool has_tag;
};
constexpr int kStrictTagCacheSize = 128;
StrictTagCacheEntry g_strict_tag_cache[kStrictTagCacheSize] = {};
int g_strict_tag_cache_next = 0;
volatile LONG g_strict_tag_diag_logs = 0;

bool RegionHasStrictTag(const void* region, SIZE_T bytes, const char* tag,
                        SIZE_T tag_length) {
    if (!region || bytes < 0x20 || !IsReadableAddress(region, bytes)) {
        return false;
    }
    for (SIZE_T offset = 0; offset + 0x20 <= bytes; offset += 8) {
        if (ReadableStdStringEqualsLiteral(
                static_cast<const char*>(region) + offset, tag, tag_length)) {
            return true;
        }
    }
    return false;
}

bool ObjectHasStrictTag(const void* object, SIZE_T object_bytes,
                        const char* tag, SIZE_T tag_length) {
    if (!object || !IsReadableAddress(object, object_bytes)) {
        return false;
    }
    if (RegionHasStrictTag(object, object_bytes, tag, tag_length)) {
        return true;
    }
    for (SIZE_T offset = 0; offset + sizeof(void*) <= object_bytes;
         offset += 8) {
        const void* first = *reinterpret_cast<const void* const*>(
            static_cast<const char*>(object) + offset);
        if (!first || first == object ||
            reinterpret_cast<std::uintptr_t>(first) < 0x10000 ||
            !IsReadableAddress(first, 0x200)) {
            continue;
        }
        if (RegionHasStrictTag(first, 0x200, tag, tag_length)) {
            return true;
        }
        for (SIZE_T inner = 0; inner + sizeof(void*) <= 0x80; inner += 8) {
            const void* second = *reinterpret_cast<const void* const*>(
                static_cast<const char*>(first) + inner);
            if (second && second != first && second != object &&
                reinterpret_cast<std::uintptr_t>(second) >= 0x10000 &&
                RegionHasStrictTag(second, 0x100, tag, tag_length)) {
                return true;
            }
        }
    }
    return false;
}

bool CharacterHasStrictTag(void* character, const char* tag) {
    if (!character || !tag || !tag[0]) {
        return false;
    }
    void* tactics = FindCharacterTacticsObject(character);
    const void* data = nullptr;
    if (IsReadableAddress(static_cast<const char*>(character) + kStrictTagUnitDataOffset,
                          sizeof(void*))) {
        data = *reinterpret_cast<const void* const*>(static_cast<const char*>(character) +
                                                     kStrictTagUnitDataOffset);
    }
    for (const StrictTagCacheEntry& entry : g_strict_tag_cache) {
        if (entry.character == character && entry.tactics == tactics &&
            entry.data == data && TextEquals(entry.tag, tag)) {
            return entry.has_tag;
        }
    }
    const SIZE_T length = StringLength(tag);
    bool found = ObjectHasStrictTag(character, 0x1000, tag, length);
    if (!found && tactics) {
        found = ObjectHasStrictTag(tactics, 0x1000, tag, length);
        if (!found &&
            IsReadableAddress(static_cast<const char*>(tactics) +
                                  kTacticsObjectCatDataOffset,
                              sizeof(void*))) {
            const void* cat_data = *reinterpret_cast<const void* const*>(
                static_cast<const char*>(tactics) + kTacticsObjectCatDataOffset);
            found = cat_data && ObjectHasStrictTag(cat_data, 0xC30, tag, length);
        }
    }
    StrictTagCacheEntry& slot = g_strict_tag_cache[g_strict_tag_cache_next];
    g_strict_tag_cache_next = (g_strict_tag_cache_next + 1) % kStrictTagCacheSize;
    slot.character = character;
    slot.tactics = tactics;
    slot.data = data;
    CopyRuleText(slot.tag, sizeof(slot.tag), tag);
    slot.has_tag = found;
    if (g_log && InterlockedIncrement(&g_strict_tag_diag_logs) <= 40) {
        char name[96] = {};
        StdStringReadValue(static_cast<const char*>(character) + 0x248, name,
                           sizeof(name));
        char text[220];
        wsprintfA(text, "tag scan: unit %s tag %s = %d", name[0] ? name : "?",
                  tag, found ? 1 : 0);
        Log(kOwner, text);
    }
    return found;
}

bool CharacterHasLiteralTag(void* character, const char* tag) {
    void* tactics_object = FindCharacterTacticsObject(character);
    if (!tactics_object ||
        !IsReadableAddress(static_cast<const char*>(tactics_object) +
                               kTacticsObjectCatDataOffset,
                           sizeof(void*))) {
        return false;
    }
    const void* cat_data = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(tactics_object) + kTacticsObjectCatDataOffset);
    return CatDataHasLiteralTag(cat_data, tag) ||
           CatDataPointersHaveLiteralTag(cat_data, tag);
}
