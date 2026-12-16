bool HouseLawCareReady() {
    return g_house_soap.set_passive && g_game_string_destroy &&
           (g_bond_remove_injury || g_house_class.remove_injury);
}

int HouseLawReadDisorders(const char* cat, char (&out)[kCatDataDisorderSlotCount][kIdBufSize]) {
    if (!cat) return 0;
    int count = 0;
    for (int i = 0; i < kCatDataDisorderSlotCount; ++i) {
        const char* slot = cat + kCatDataDisorderSlotsOffset + i * kCatDataPassiveSlotSize;
        if (StdStringReadValue(slot, out[count], sizeof(out[count])) &&
            out[count][0] && !TextEquals(out[count], "None")) ++count;
    }
    return count;
}

bool HouseLawAddDisorder(char* cat, const char* disorder, bool replace_if_full) {
    if (SoapTeachPassive(cat, disorder, 2, 4)) return true;
    if (!replace_if_full || !cat || SoapCatHasPassive(cat, disorder) ||
        SoapFirstOpenPassiveSlot(cat, 2, 4) >= 0) return false;
    GameString id = {};
    if (!InitGameString(&id, disorder)) return false;
    g_house_soap.set_passive(cat, &id, 2 + static_cast<int>(SoapRoll(kCatDataDisorderSlotCount)), 1);
    FreeGameString(&id);
    return true;
}
