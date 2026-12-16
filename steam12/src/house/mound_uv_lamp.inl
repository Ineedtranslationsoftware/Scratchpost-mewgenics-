constexpr int kLampEveryNights = 7;
using LampDefectFn = std::uint64_t(__fastcall*)(void* child, const void* pool);

struct MoundLampNight { std::uint64_t uid; void* grid; long long cats[64]; int count; bool due; };
MoundLampNight g_mound_lamp = {};

bool MoundLampReady() {
    const auto& s = g_house_soap;
    return g_law_selection_installed && g_law_create_kitten && s.gon_find && s.scene_create_entity && s.scene_add_house_cat &&
           s.set_ability && s.set_passive && g_string_assign && g_game_string_destroy && g_house_rooms.ready && g_house_rooms.add &&
           HouseLawDesertReady();
}

void MoundLampNightBegin(void* house) {
    g_mound_lamp = {};
    if (!g_setting_enable_wip || !MoundLampReady() || !house) return;
    void* grid = MoundAreaGrid(house, 22, 1);
    const std::uint64_t uid = MoundEffectArea(18).item_uid;
    if (!grid || !uid) return;
    char flag[80];
    int nights = 0;
    for (;;) { wsprintfA(flag, "REATLamp_%I64u_%d", uid, nights + 1); if (!SaveHasFlag(flag)) break; ++nights; }
    wsprintfA(flag, "REATLamp_%I64u_%d", uid, nights + 1);
    SaveSetFlag(flag);
    g_mound_lamp.uid = uid;
    g_mound_lamp.grid = grid;
    g_mound_lamp.due = (nights + 1) % kLampEveryNights == 0;
    if (!g_mound_lamp.due) return;
    static SoapWorld world;
    if (!SoapGatherWorld(house, world)) return;
    for (int i = 0; i < world.cat_count && g_mound_lamp.count < 64; ++i) {
        const auto& c = world.cats[i];
        if (c.room_idx < 0 || world.rooms[c.room_idx].grid != grid || !c.data || c.data[kCatDataDeadOffset] ||
            c.cat[kHouseCatHeldOffset] || SoapIsCatEscaped(c.id) || MoundIsHibernating(c.data)) continue;
        std::uint64_t flags = 0;
        if (!ReadAt(c.data, kMoundCatFlagsOffset, &flags) || (flags & 2)) continue;
        g_mound_lamp.cats[g_mound_lamp.count++] = c.id;
    }
}

char* MoundLampHouseCat(void* house, long long id) {
    void* const* cats = nullptr; int count = 0;
    if (!HouseRoomComponents(house, kHouseCatComponentType, &cats, &count)) return nullptr;
    for (int k = 0; k < count; ++k) {
        long long found = 0;
        char* cat = static_cast<char*>(cats[k]);
        if (cat && !cat[kComponentDying] && ReadAt(cat, kHouseCatIdOffset, &found) && found == id) return cat;
    }
    return nullptr;
}

bool MoundLampClone(void* house, long long id) {
    const auto& s = g_house_soap;
    char* original = HouseClassData(id);
    char* original_cat = MoundLampHouseCat(house, id);
    void* director = PostCreatorDirector();
    void* cats = nullptr; void* holder = nullptr; void* scene = nullptr; void* data_global = nullptr; void* room = nullptr;
    if (!original || !original_cat || !director || !ReadAt(director, kProgressCatsOffset, &cats) || !cats ||
        !ReadAt(house, 0x18, &holder) || !holder || !ReadAt(holder, 0x08, &scene) || !scene ||
        !IsReadableAddress(scene, 0x4B1) || static_cast<const char*>(scene)[0x4B0] != 0 ||
        !ReadAt(original_cat, kHouseCatHolderOffset, &room) || !room) return false;
    char* child = g_law_create_kitten(cats, id, id, nullptr);
    if (!child || !IsReadableAddress(child, 0xC58)) return false;
    GameString key{};
    if (ReadAt(reinterpret_cast<const void*>(g_game_base), static_cast<int>(kCustomCatsGlobalRva), &data_global) && data_global &&
        InitGameString(&key, "birth_defects")) {
        const void* pool = s.gon_find(static_cast<char*>(data_global) + 0x458, &key);
        g_game_string_destroy(&key);
        if (pool) reinterpret_cast<LampDefectFn>(g_game_base + kBirthDefectPassiveRva)(child, pool);
    }
    if (IsWritableAddress(child + kCatDataBaseStatsOffset, kCatBaseStatCount * sizeof(int)))
        MemoryCopyBytes(child + kCatDataBaseStatsOffset, original + kCatDataBaseStatsOffset, kCatBaseStatCount * sizeof(int));
    char skill[64];
    for (int k = 0; k < kInheritedSlots; ++k) {
        if (StdStringReadValue(original + kAbilityArrayOffset + k * kAbilityArrayStride, skill, sizeof(skill)) &&
            skill[0] && !TextEquals(skill, "None")) SoapTeachAbility(child, skill);
    }
    for (int k = 0; k < 2; ++k) {
        if (StdStringReadValue(original + kPassiveArrayOffset + k * kPassiveArrayStride, skill, sizeof(skill)) &&
            skill[0] && !TextEquals(skill, "None")) SoapTeachPassive(child, skill, 0, 2);
    }
    void* ent = s.scene_create_entity(scene);
    char* hc = ent ? static_cast<char*>(s.scene_add_house_cat(scene, ent, child + 0xC48)) : nullptr;
    if (!hc) return false;
    char* from = nullptr; char* to = nullptr;
    if (ReadAt(original_cat, 0x40, &from) && from && ReadAt(hc, 0x40, &to) && to && IsWritableAddress(to + 0x80, 24))
        MemoryCopyBytes(to + 0x80, from + 0x80, 24);
    if (IsWritableAddress(hc + kHouseCatHolderOffset, sizeof(void*))) {
        *reinterpret_cast<void**>(hc + kHouseCatHolderOffset) = room;
        g_house_rooms.add(room, hc);
    }
    return true;
}

void MoundLampNightFinish(void* house) {
    if (!g_mound_lamp.due || !g_mound_lamp.count) return;
    const long long id = g_mound_lamp.cats[BondRoll(g_mound_lamp.count)];
    const bool made = MoundLampClone(house, id);
    char line[96];
    wsprintfA(line, "mound uv lamp: clone of %I64d %s", id, made ? "budded" : "failed");
    Log(kOwner, line);
    if (made) HouseYardNotice("Something budded under the UV lamp.", "REATTabClose");
    g_mound_lamp = {};
}
