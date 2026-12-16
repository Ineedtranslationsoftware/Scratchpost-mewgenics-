volatile LONG g_logged_edge_bonus = 0;
void ApplyEdgeBonus(const void* ability, void* caster) {
    if (!ability || !caster ||
        !IsReadableAddress(static_cast<const char*>(ability) + 0x30,
                           sizeof(void*))) {
        return;
    }
    const void* gon = *reinterpret_cast<const void* const*>(
        static_cast<const char*>(ability) + 0x28);
    if (!gon) {
        return;
    }
    int maximum = 0;
    const bool per_distance = GonHasField(gon, "edge_status_0") ||
                              GonHasField(gon, "edge_status_1") ||
                              GonHasField(gon, "edge_status_2");
    if (!per_distance &&
        !ReadNumberField(ability, gon, "edge_bonus", 1, 16, &maximum)) {
        return;
    }
    char status[kIdBufSize] = {};
    if (!ReadGonFieldString(gon, "edge_bonus_status", status,
                            sizeof(status)) ||
        !status[0]) {
        CopyIdStringInto(status, sizeof(status), "DamageUp");
    }
    void* tactics = FindCharacterTacticsObject(caster);
    BoardPosition here;
    if (!tactics || !ReadTacticsPosition(tactics, &here) ||
        !IsReadableAddress(static_cast<const char*>(tactics) +
                               kTacticsObjectGridOffset + sizeof(void*),
                           sizeof(void*))) {
        return;
    }
    const char* grid = *reinterpret_cast<const char* const*>(
        static_cast<const char*>(tactics) + kTacticsObjectGridOffset);
    if (!grid || !IsReadableAddress(grid + kGridWidthOffset, sizeof(int)) ||
        !IsReadableAddress(grid + kGridHeightOffset, sizeof(int))) {
        return;
    }
    const int width = *reinterpret_cast<const int*>(grid + kGridWidthOffset);
    const int height = *reinterpret_cast<const int*>(grid + kGridHeightOffset);
    if (width <= 0 || width > 64 || height <= 0 || height > 64 ||
        here.x < 0 || here.x >= width || here.y < 0 || here.y >= height) {
        return;
    }
    int distance = here.x;
    if (width - 1 - here.x < distance) distance = width - 1 - here.x;
    if (here.y < distance) distance = here.y;
    if (height - 1 - here.y < distance) distance = height - 1 - here.y;
    if (per_distance) {
        static const char* const kNames[3] = {"edge_status_0", "edge_status_1",
                                              "edge_status_2"};
        char chosen[kIdBufSize] = {};
        if (distance <= 2 &&
            ReadGonFieldString(gon, kNames[distance], chosen, sizeof(chosen)) &&
            chosen[0]) {
            LogOnce(&g_logged_edge_bonus, kOwner,
                    "edge_bonus granted a status from board-edge distance");
            DispatchStatusThroughChain(caster, chosen, 1, caster);
        }
        return;
    }
    if (void* status_node = GonFieldNode(gon, "edge_bonus_status")) {
        RemoveStatusThroughChain(caster, status_node, status, caster);
    }
    char status2[kIdBufSize] = {};
    void* status2_node = GonFieldNode(gon, "edge_bonus_status_2");
    const bool has_status2 = status2_node &&
                             ReadGonFieldString(gon, "edge_bonus_status_2", status2, sizeof(status2)) &&
                             status2[0];
    if (has_status2) {
        RemoveStatusThroughChain(caster, status2_node, status2, caster);
    }
    const int stacks = maximum - distance;
    if (stacks <= 0) {
        return;
    }
    LogOnce(&g_logged_edge_bonus, kOwner,
            "edge_bonus granted stacks from board-edge distance");
    DispatchStatusThroughChain(caster, status, stacks, caster);
    if (has_status2) {
        DispatchStatusThroughChain(caster, status2, stacks, caster);
    }
}
