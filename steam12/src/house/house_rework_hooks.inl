struct HouseReworkRuntime {
    house_rework::Observer observers[8];
    unsigned observer_count;
    house_rework::Notice recent[32];
    unsigned next;
    std::uint64_t sequence, counts[static_cast<unsigned>(house_rework::Event::Count)];
    bool dispatching;
    struct Resident { long long id; char room[32]; } home[256];
    unsigned home_count;
    bool snapshot_valid;
    CatTalkParty party;
};
HouseReworkRuntime g_house_rework = {};
bool HouseReworkSubscribe(house_rework::Observer observer) {
    auto& s=g_house_rework;
    if (!observer || s.dispatching) return false;
    for (unsigned i=0;i<s.observer_count;++i) if (s.observers[i]==observer) return true;
    if (s.observer_count>=8) return false;
    s.observers[s.observer_count++]=observer; return true;
}
void HouseReworkEvent(house_rework::Event kind,std::uint64_t cat,const char* room) {
    using namespace house_rework;
    auto& s=g_house_rework;
    if (!g_setting_house_enabled || !g_setting_enable_wip || kind>=Event::Count || s.dispatching) return;
    Notice notice{}; notice.kind=kind; notice.sequence=++s.sequence; notice.cat=cat; notice.day=SoapCurrentDay();
    if (room) lstrcpynA(notice.room,room,sizeof(notice.room));
    if (kind==Event::DepartureBefore) {
        HouseShiftReset();
        s.home_count=0; s.snapshot_valid=false; s.party={};
        static SoapWorld world;
        if (g_radio.house && HouseScreenUp() && SoapGatherWorld(g_radio.house,world)) {
            for (int i=0;i<world.cat_count && s.home_count<256;++i) {
                const auto& c=world.cats[i];
                if (c.room_idx<0 || c.room_idx>=world.room_count || !c.cat || c.cat[kHouseCatHeldOffset] || SoapIsCatEscaped(c.id)) continue;
                HouseShiftCapture(c,world.rooms[c.room_idx].key);
                auto& r=s.home[s.home_count++]; r.id=c.id;
                lstrcpynA(r.room,world.rooms[c.room_idx].key,sizeof(r.room));
            }
            ShiftCaptureDetails(world);
            s.snapshot_valid=true;
        }
    }
    if (kind==Event::DepartureAfter) {
        const auto* director=PostCreatorDirector();
        if (director) s.party=ReadCatTalkParty(director+kCatTalkPartyOffset);
        if(s.snapshot_valid) HouseShiftDepart(s.party,notice.sequence);
    }
    HouseShiftLifecycle(kind);
    ++s.counts[static_cast<unsigned>(kind)];
    s.recent[s.next]=notice; s.next=(s.next+1)%32;
    if (kind!=Event::RoomAssignment && kind!=Event::RoomChanged) {
        char line[160]; wsprintfA(line,"house foundation: event=%u seq=%I64u day=%I64d snapshot=%u home=%u party=%u",
            static_cast<unsigned>(kind),notice.sequence,notice.day,s.snapshot_valid?1:0,s.home_count,s.party.count);
        Log(kOwner,line);
    }
    s.dispatching=true;
    const unsigned count=s.observer_count;
    for (unsigned i=0;i<count;++i) s.observers[i](notice);
    s.dispatching=false;
}
