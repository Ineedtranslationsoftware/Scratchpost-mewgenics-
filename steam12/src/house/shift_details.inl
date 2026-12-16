struct ShiftCareFact {
    house_plan::Id id;
    int injuries;
    bool available;
};
struct ShiftDoorFact { std::string from, to; };
std::vector<ShiftCareFact> g_shift_care;
std::vector<ShiftDoorFact> g_shift_doors;
bool g_shift_doors_known=false;
void ShiftCaptureDetails(const SoapWorld& world) {
    g_shift_care.clear();
    g_shift_doors.clear();
    g_shift_doors_known=false;
    if(world.cat_count<0 || world.cat_count>256 || world.room_count<1 || world.room_count>32) return;
    for(int i=0;i<world.cat_count;++i) {
        const auto& c=world.cats[i];
        if(c.id<=0 || !c.data || !c.cat || c.room_idx<0 || c.room_idx>=world.room_count ||
           SoapCatData(c.id)!=c.data || !IsReadableAddress(c.data+kCatDataInjuryCountsOffset,12*sizeof(int))) continue;
        unsigned char dead=0,held=0;
        long long liveId=0;
        if(!ReadAt(c.cat,kHouseCatIdOffset,&liveId) || liveId!=c.id)continue;
        void* grid=nullptr;
        if(!ReadAt(c.data,kCatDataDeadOffset,&dead) || !ReadAt(c.cat,kHouseCatHeldOffset,&held) ||
           !ReadAt(c.cat,kHouseCatHolderOffset,&grid) || !grid || grid!=world.rooms[c.room_idx].grid) continue;
        const bool available=!dead && !held && !SoapIsCatEscaped(c.id) && !MoundCatAwayForNight(c.data) &&
            !MoundRoomLocksHouseCat(c.cat);
        g_shift_care.push_back({static_cast<house_plan::Id>(c.id),SoapCountInjuries(c.data),available});
    }
    const auto& rooms=g_house_rooms;
    if(!rooms.loaded || !rooms.ready || !rooms.house || rooms.house!=g_radio.house ||
       rooms.room_count<1 || rooms.room_count>kRoomLimit) return;
    std::vector<const HouseRoom*> checked;
    for(int i=0;i<world.room_count;++i){
        const auto& seen=world.rooms[i];
        if(!seen.grid || !RoomKeyValid(seen.key) || IsYardRoomKey(seen.key))continue;
        const auto* room=FindHouseRoom(seen.key);
        if(!room || room->grid!=seen.grid || room->width!=seen.width || room->height!=seen.height ||
           room->x!=seen.x || room->y!=seen.y || std::find(checked.begin(),checked.end(),room)!=checked.end())return;
        checked.push_back(room);
    }
    for(const auto* a:checked)for(const auto* b:checked)if(a!=b){
        bool forward=false,back=false;
        const auto* link=RoomPassage(*a,*b,&forward);
        if(link && link->kind==kRoomDoor && RoomPassage(*b,*a,&back)==link && forward!=back)
            g_shift_doors.push_back({a->key,b->key});
    }
    g_shift_doors_known=!checked.empty();
}
const ShiftCareFact* ShiftCareFor(house_plan::Id id){
    const ShiftCareFact* found=nullptr;
    for(const auto& item:g_shift_care) if(item.id==id){
        if(found)return nullptr;
        found=&item;
    }
    return found;
}
void ShiftDetailsPanel(const ShiftResident& worker){
    if(!worker.job)return;
    const bool care=TextEquals(worker.job,"Groomer");
    if(!care && !TextEquals(worker.job,"Door-Popper"))return;
    const auto* fact=ShiftCareFor(worker.id);
    if(!fact || !fact->available){ImGui::TextDisabled("  Worker unavailable or unverified");return;}
    if(care){
        unsigned n=0;
        for(unsigned i=0;i<g_shift.count;++i){
            const auto& c=g_shift.home[i];
            if(c.id==worker.id || !TextEquals(worker.room,c.room))continue;
            const auto* p=ShiftCareFor(c.id);
            if(p && p->available && p->injuries>0){
                ImGui::Text("  Injured roommate %llu (%d)",c.id,p->injuries);
                ++n;
            }
        }
        if(!n)ImGui::TextDisabled("  No verified injured roommate");
        ImGui::TextDisabled("  Injury preview only.");
    }else{
        bool any=false;
        for(const auto& e:g_shift_doors)if(e.from==worker.room){
            ImGui::Text("  Unlocked door to %s",e.to.c_str());any=true;
        }
        if(!any)ImGui::TextDisabled(g_shift_doors_known?"  No verified door from this room":"  Door snapshot unavailable");
    }
}
