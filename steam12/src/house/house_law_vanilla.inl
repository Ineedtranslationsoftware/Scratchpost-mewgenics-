bool HouseLawVanillaReady() {
    return true;
}

constexpr int kInventoryTrashMapOffset = 0xB8;

char* HouseLawTrashMap() {
    if (!g_inventory_erase || !g_game_base) return nullptr;
    void* const* global = reinterpret_cast<void* const*>(g_game_base + kInventoryGlobalRva);
    if (!IsReadableAddress(global, sizeof(void*)) || !*global) return nullptr;
    char* map = static_cast<char*>(*global) + kInventoryTrashMapOffset;
    return IsReadableAddress(map, 0x18) ? map : nullptr;
}

int HouseLawTrashCount() {
    char* map = HouseLawTrashMap();
    std::uint64_t size = 0;
    return map && ReadAt(map, 0x10, &size) && size < 4096 ? static_cast<int>(size) : 0;
}

int HouseLawEmptyTrash() {
    char* map = HouseLawTrashMap();
    char* head = nullptr;
    if (!map || !ReadAt(map, 8, &head) || !head || !IsReadableAddress(head, 0x18)) return 0;
    long long ids[256];
    int count = 0;
    char* node = nullptr;
    ReadAt(head, 0, &node);
    while (node && node != head && count < 256 && IsReadableAddress(node, 0x18)) {
        ReadAt(node, 0x10, &ids[count]);
        ++count;
        ReadAt(node, 0, &node);
    }
    for (int i = 0; i < count; ++i) g_inventory_erase(map, &ids[i]);
    return count;
}

bool HouseLawIsKitten(const void* data) {
    return data && g_core_is_kitten && g_core_is_kitten(data);
}
