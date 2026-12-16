bool HasAnyProtect(DWORD protect, DWORD mask) {
    return (protect & mask) != 0;
}

bool IsReadableProtect(DWORD protect) {
    return HasAnyProtect(protect,
                         PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                             PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                             PAGE_EXECUTE_WRITECOPY);
}

bool IsWritableProtect(DWORD protect) {
    return HasAnyProtect(protect, PAGE_READWRITE | PAGE_WRITECOPY |
                                      PAGE_EXECUTE_READWRITE |
                                      PAGE_EXECUTE_WRITECOPY);
}

bool IsExecutableProtect(DWORD protect) {
    return HasAnyProtect(protect, PAGE_EXECUTE | PAGE_EXECUTE_READ |
                                      PAGE_EXECUTE_READWRITE |
                                      PAGE_EXECUTE_WRITECOPY);
}

struct ReadableRegion {
    std::uintptr_t begin;
    std::uintptr_t end;
    DWORD protect;
    ULONGLONG epoch;
};
constexpr int kReadableRegionCacheSize = 32;
thread_local ReadableRegion g_readable_regions[kReadableRegionCacheSize] = {};
thread_local int g_readable_region_next = 0;
thread_local int g_readable_region_last = 0;
volatile LONG g_readable_region_flush = 0;
thread_local LONG g_readable_region_flush_seen = 0;

void ForgetReadableRegions() {
    InterlockedIncrement(&g_readable_region_flush);
}

bool IsAddressAllowed(const void* ptr, SIZE_T bytes, bool need_write,
                      bool need_execute) {
    if (!ptr || bytes == 0) {
        return false;
    }
    const auto begin = reinterpret_cast<std::uintptr_t>(ptr);
    if (begin + bytes < begin) {
        return false;
    }

    const ULONGLONG epoch = (GetTickCount64() >> 4) + 1;
    const LONG flush = g_readable_region_flush;
    if (flush != g_readable_region_flush_seen) {
        g_readable_region_flush_seen = flush;
        for (ReadableRegion& region : g_readable_regions) {
            region.epoch = 0;
        }
    }
    DWORD protect = 0;
    bool known = false;
    const ReadableRegion& last = g_readable_regions[g_readable_region_last];
    if (last.epoch == epoch && begin >= last.begin && begin + bytes <= last.end) {
        protect = last.protect;
        known = true;
    }
    for (int i = 0; !known && i < kReadableRegionCacheSize; ++i) {
        const ReadableRegion& region = g_readable_regions[i];
        if (region.epoch == epoch && begin >= region.begin &&
            begin + bytes <= region.end) {
            protect = region.protect;
            known = true;
            g_readable_region_last = i;
        }
    }
    if (!known) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQuery(ptr, &mbi, sizeof(mbi))) {
            return false;
        }
        if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) ||
            (mbi.Protect & PAGE_NOACCESS)) {
            return false;
        }
        const auto region_begin = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress);
        const auto region_end = region_begin + mbi.RegionSize;
        if (begin + bytes > region_end) {
            return false;
        }
        protect = mbi.Protect;
        ReadableRegion& slot = g_readable_regions[g_readable_region_next];
        g_readable_region_last = g_readable_region_next;
        g_readable_region_next = (g_readable_region_next + 1) % kReadableRegionCacheSize;
        slot.begin = region_begin;
        slot.end = region_end;
        slot.protect = protect;
        slot.epoch = epoch;
    }

    if (need_write && !IsWritableProtect(protect)) {
        return false;
    }

    if (need_execute && !IsExecutableProtect(protect)) {
        return false;
    }

    return need_execute || IsReadableProtect(protect);
}

bool IsReadableAddress(const void* ptr, SIZE_T bytes) {
    return IsAddressAllowed(ptr, bytes, false, false);
}

bool IsWritableAddress(void* ptr, SIZE_T bytes) {
    return IsAddressAllowed(ptr, bytes, true, false);
}

bool IsExecutableAddress(const void* ptr, SIZE_T bytes) {
    return IsAddressAllowed(ptr, bytes, false, true);
}

SIZE_T StringLength(const char* text) {
    SIZE_T len = 0;
    if (!text) {
        return 0;
    }
    while (text[len]) {
        ++len;
    }
    return len;
}

void MemoryCopyBytes(void* destination, const void* source, SIZE_T bytes) {
    std::memmove(destination, source, bytes);
}

void MemoryZeroBytes(void* destination, SIZE_T bytes) {
    std::memset(destination, 0, bytes);
}

bool MemoryEquals(const void* a, const void* b, SIZE_T bytes) {
    if (!IsReadableAddress(a, bytes) || !b) {
        return false;
    }
    const auto* lhs = static_cast<const unsigned char*>(a);
    const auto* rhs = static_cast<const unsigned char*>(b);
    for (SIZE_T i = 0; i < bytes; ++i) {
        if (lhs[i] != rhs[i]) {
            return false;
        }
    }
    return true;
}

bool TextEquals(const char* a, const char* b) {
    if (!a || !b) {
        return false;
    }
    SIZE_T i = 0;
    while (a[i] && b[i]) {
        if (a[i] != b[i]) {
            return false;
        }
        ++i;
    }
    return a[i] == b[i];
}

int MaxInt(int a, int b) {
    return a > b ? a : b;
}

bool TextContainsCase(const char* text, const char* part) {
    for (; *text; ++text) {
        const char* a = text;
        const char* b = part;
        while (*a && *b && *a == *b) {
            ++a;
            ++b;
        }
        if (!*b) {
            return true;
        }
    }
    return false;
}

template <typename T>
bool ReadAt(const void* base, int offset, T* out) {
    if (!base || !IsReadableAddress(static_cast<const char*>(base) + offset, sizeof(T))) {
        return false;
    }
    *out = *reinterpret_cast<const T*>(static_cast<const char*>(base) + offset);
    return true;
}
