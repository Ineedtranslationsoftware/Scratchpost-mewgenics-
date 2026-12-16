bool MoundMirrorReady() {
    return MoundTrenchReady() && g_string_assign;
}
bool MoundMirrorStarter(const char* data, char* out, int cap) {
    if (!data || data[kCatDataDeadOffset] || !IsReadableAddress(data+kAbilityArrayOffset,kInheritedSlots*kAbilityArrayStride))
        return false;
    std::uint64_t size=0;
    return ReadAt(data,kAbilityArrayOffset+0x10,&size) && size && size<static_cast<std::uint64_t>(cap) &&
           StdStringReadValue(data+kAbilityArrayOffset,out,cap) && out[0] && !TextEquals(out,"None");
}
void MoundMirrorDepart(const ButchDepartCats* depart) {
    if (!g_setting_enable_wip || !MoundMirrorReady() || !depart || !IsReadableAddress(depart,sizeof(*depart)) ||
        !depart->count || depart->count>depart->capacity || !depart->ids ||
        !IsReadableAddress(depart->ids,sizeof(*depart->ids)) || MoundTrenchHouseBossNext()) return;
    void* house=g_radio.house;
    if (!house) return;
    void* grid=MoundAreaGrid(house,15,3);
    if (!grid) return;
    const long long runner_id=static_cast<long long>(depart->ids[0]);
    if (runner_id<=0) return;
    char* runner=HouseClassData(runner_id);
    char old[256]={};
    if (!MoundMirrorStarter(runner,old,sizeof(old)) || !IsWritableAddress(runner+kAbilityArrayOffset,kAbilityArrayStride)) return;
    void* const* actors=nullptr; int count=0;
    if (!HouseRoomComponents(house,kHouseCatComponentType,&actors,&count)) return;
    for (int i=0;i<count;++i) {
        const auto* actor=static_cast<const char*>(actors[i]);
        long long id=0; void* holder=nullptr;
        if (!actor || !IsReadableAddress(actor,kHouseCatHolderOffset+8) || actor[kComponentDying] ||
            !actor[kHouseCatHomeOffset] || actor[kHouseCatHeldOffset] ||
            !ReadAt(actor,kHouseCatHolderOffset,&holder) || holder!=grid ||
            !ReadAt(actor,kHouseCatIdOffset,&id) || id<=0 || id==runner_id) continue;
        const char* donor=HouseClassData(id);
        char starter[256]={};
        if (!MoundIsRetiredVeteran(donor) || !MoundMirrorStarter(donor,starter,sizeof(starter)) ||
            MoundCatAwayForNight(donor) || SoapIsCatEscaped(id) || MoundIsHibernating(donor) ||
            SoapCatHasAbility(runner,starter)) continue;
        g_string_assign(runner+kAbilityArrayOffset,starter,StringLength(starter));
        Log(kOwner,StdStringEquals(runner+kAbilityArrayOffset,starter) ?
            "mound mirror: copied the veteran's starter to the first runner" : "mound mirror: starter write failed");
        return;
    }
}
