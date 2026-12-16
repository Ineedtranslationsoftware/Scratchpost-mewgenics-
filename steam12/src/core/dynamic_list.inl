template <typename T>
struct ScratchpostList {
    T* data;
    int count;
    int capacity;

    bool Ensure(int needed) {
        if (needed <= capacity) {
            return true;
        }
        int next_cap = capacity > 0 ? capacity * 2 : 32;
        while (next_cap < needed) {
            if (next_cap > (1 << 24)) {
                return false;
            }
            next_cap *= 2;
        }
        HANDLE heap = GetProcessHeap();
        if (!heap) {
            return false;
        }
        const SIZE_T bytes = static_cast<SIZE_T>(next_cap) * sizeof(T);
        T* mem = data ? static_cast<T*>(HeapReAlloc(heap, HEAP_ZERO_MEMORY, data, bytes))
                      : static_cast<T*>(HeapAlloc(heap, HEAP_ZERO_MEMORY, bytes));
        if (!mem) {
            return false;
        }
        data = mem;
        capacity = next_cap;
        return true;
    }

    T* Emplace() {
        if (!Ensure(count + 1)) {
            return nullptr;
        }
        T* slot = &data[count++];
        MemoryZeroBytes(slot, sizeof(T));
        return slot;
    }

    bool Push(const T& item) {
        T* slot = Emplace();
        if (!slot) {
            return false;
        }
        *slot = item;
        return true;
    }

    void Clear() {
        count = 0;
    }

    void Free() {
        if (data) {
            HeapFree(GetProcessHeap(), 0, data);
        }
        data = nullptr;
        count = 0;
        capacity = 0;
    }

    T& operator[](int idx) {
        if (idx >= capacity) {
            Ensure(idx + 1);
        }
        return data[idx];
    }

    const T& operator[](int idx) const {
        return data[idx];
    }

    T* begin() { return data; }
    T* end() { return data ? data + count : nullptr; }
    const T* begin() const { return data; }
    const T* end() const { return data ? data + count : nullptr; }
};

template <typename T, int kChunk = 64>
struct ScratchpostStableList {
    T** chunks;
    int chunk_count;
    int chunk_capacity;
    int count;

    bool Ensure(int needed) {
        const int want_chunks = (needed + kChunk - 1) / kChunk;
        HANDLE heap = GetProcessHeap();
        if (!heap) {
            return false;
        }
        if (want_chunks > chunk_capacity) {
            int next_cap = chunk_capacity > 0 ? chunk_capacity * 2 : 8;
            while (next_cap < want_chunks) {
                if (next_cap > (1 << 20)) {
                    return false;
                }
                next_cap *= 2;
            }
            const SIZE_T bytes = static_cast<SIZE_T>(next_cap) * sizeof(T*);
            T** mem = chunks ? static_cast<T**>(HeapReAlloc(heap, HEAP_ZERO_MEMORY, chunks, bytes))
                             : static_cast<T**>(HeapAlloc(heap, HEAP_ZERO_MEMORY, bytes));
            if (!mem) {
                return false;
            }
            chunks = mem;
            chunk_capacity = next_cap;
        }
        while (chunk_count < want_chunks) {
            T* block = static_cast<T*>(HeapAlloc(heap, HEAP_ZERO_MEMORY, static_cast<SIZE_T>(kChunk) * sizeof(T)));
            if (!block) {
                return false;
            }
            chunks[chunk_count++] = block;
        }
        return true;
    }

    T* Emplace() {
        if (!Ensure(count + 1)) {
            return nullptr;
        }
        const int idx = count++;
        T* slot = &chunks[idx / kChunk][idx % kChunk];
        MemoryZeroBytes(slot, sizeof(T));
        return slot;
    }

    bool Push(const T& item) {
        T* slot = Emplace();
        if (!slot) {
            return false;
        }
        *slot = item;
        return true;
    }

    void Clear() {
        count = 0;
    }

    T& operator[](int idx) {
        if (idx >= chunk_count * kChunk) {
            Ensure(idx + 1);
        }
        return chunks[idx / kChunk][idx % kChunk];
    }

    const T& operator[](int idx) const {
        return chunks[idx / kChunk][idx % kChunk];
    }
};
