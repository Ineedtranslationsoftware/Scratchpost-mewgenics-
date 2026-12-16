struct GameString {
    char inline_or_ptr[16];
    SIZE_T size;
    SIZE_T capacity;
};

const char* StdStringData(const void* s, SIZE_T* size_out) {
    if (!IsReadableAddress(s, 0x20)) {
        return nullptr;
    }
    const auto* bytes = static_cast<const char*>(s);
    const SIZE_T size = *reinterpret_cast<const SIZE_T*>(bytes + 0x10);
    const SIZE_T capacity = *reinterpret_cast<const SIZE_T*>(bytes + 0x18);
    if (size > 256) {
        return nullptr;
    }
    const char* data = bytes;
    if (capacity > 0x0F) {
        if (!IsReadableAddress(bytes, sizeof(const char*))) {
            return nullptr;
        }
        data = *reinterpret_cast<const char* const*>(bytes);
    }
    if (size > 0 && !IsReadableAddress(data, size)) {
        return nullptr;
    }
    if (size_out) {
        *size_out = size;
    }
    return data;
}

bool ReadableStdStringEqualsLiteral(const void* s, const char* literal,
                                    SIZE_T literal_size) {
    const auto* bytes = static_cast<const char*>(s);
    const SIZE_T size = *reinterpret_cast<const SIZE_T*>(bytes + 0x10);
    if (size != literal_size || size > 256) {
        return false;
    }

    const SIZE_T capacity = *reinterpret_cast<const SIZE_T*>(bytes + 0x18);
    const char* data = bytes;
    if (capacity > 0x0F) {
        data = *reinterpret_cast<const char* const*>(bytes);
        if (!data || !IsReadableAddress(data, size)) {
            return false;
        }
    } else if (size > 0x0F) {
        return false;
    }
    for (SIZE_T i = 0; i < literal_size; ++i) {
        if (data[i] != literal[i]) {
            return false;
        }
    }
    return true;
}

bool StdStringEqualsLiteral(const void* s, const char* literal,
                            SIZE_T literal_size) {
    return literal && IsReadableAddress(s, 0x20) &&
           ReadableStdStringEqualsLiteral(s, literal, literal_size);
}

bool StdStringEquals(const void* s, const char* literal) {
    return literal && StdStringEqualsLiteral(s, literal, StringLength(literal));
}

bool StdStringReadValue(const void* s, char* out, SIZE_T cap) {
    SIZE_T size = 0;
    const char* data = StdStringData(s, &size);
    if (!data || !out || cap == 0) {
        return false;
    }
    if (size >= cap) {
        return false;
    }
    MemoryCopyBytes(out, data, size);
    out[size] = 0;
    return true;
}

bool InitGameString(GameString* out, const char* literal) {
    if (!out || !literal) {
        return false;
    }
    MemoryZeroBytes(out, sizeof(*out));
    const SIZE_T len = StringLength(literal);
    out->size = len;
    if (len <= 0x0F) {
        MemoryCopyBytes(out->inline_or_ptr, literal, len);
        out->inline_or_ptr[len] = 0;
        out->capacity = 0x0F;
        return true;
    }
    char* heap = static_cast<char*>(HeapAlloc(GetProcessHeap(), 0, len + 1));
    if (!heap) {
        return false;
    }
    MemoryCopyBytes(heap, literal, len);
    heap[len] = 0;
    *reinterpret_cast<char**>(out->inline_or_ptr) = heap;
    out->capacity = len;
    return true;
}

void FreeGameString(GameString* s) {
    if (!s || s->capacity <= 0x0F) {
        return;
    }
    char* heap = *reinterpret_cast<char**>(s->inline_or_ptr);
    if (heap) {
        HeapFree(GetProcessHeap(), 0, heap);
    }
    MemoryZeroBytes(s, sizeof(*s));
}

void CopyIdStringInto(char* destination, SIZE_T destination_size,
                      const char* source) {
    destination[0] = 0;
    if (!source) {
        return;
    }
    SIZE_T i = 0;
    for (; source[i] && i + 1 < destination_size; ++i) {
        destination[i] = source[i];
    }
    destination[i] = 0;
}

void InitGameString(GameString* value) {
    if (!value) {
        return;
    }
    for (SIZE_T i = 0; i < sizeof(GameString); ++i) {
        value->inline_or_ptr[i] = 0;
    }
    value->size = 0;
    value->capacity = 0xF;
}

bool GameStringToInt(const GameString* value, int* result) {
    if (!value || !result || value->size == 0 || value->size > 3) {
        return false;
    }
    const char* text = value->capacity > 0xF
                           ? *reinterpret_cast<const char* const*>(value)
                           : value->inline_or_ptr;
    if (!text || !IsReadableAddress(text, value->size)) {
        return false;
    }
    int parsed = 0;
    for (SIZE_T i = 0; i < value->size; ++i) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        parsed = parsed * 10 + (text[i] - '0');
    }
    if (parsed <= 0 || parsed > kMaxCustomRestrictionDistance) {
        return false;
    }
    *result = parsed;
    return true;
}
