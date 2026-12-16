constexpr std::uint32_t kRoombaCreditRva = 0x1C8250;
constexpr unsigned char kRoombaCreditStart[] = {0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x54,0x41,0x56};
using RoombaCreditFn = void(__fastcall*)(void*,int,void*,int);
constexpr std::uint64_t kRoombaGiven[] = {0x801,0x1001,0x2001,0x10001,0x20001,0x4001,0x8001};
bool MoundRoombaReady() {
    return MoundPinReady() && g_holder_drop && g_entity_remove && g_npc_cat_by_id && g_house_class.original_accepts &&
        g_law_sweep_poop && g_mound_room_effects && g_mound_add_stat && HouseLawDesertReady() &&
        PrologueMatches(g_game_base,kRoombaCreditRva,kRoombaCreditStart,sizeof(kRoombaCreditStart));
}
int MoundRoombaRecipient(char* data, char** owner) {
    void* progress=nullptr;
    char* npcs=nullptr;
    if (!data || !ReadAt(reinterpret_cast<void*>(g_game_base),kProgressGlobalRva,&progress) || !progress ||
        !ReadAt(progress,0x5a8,&npcs) || !npcs || !IsReadableAddress(npcs,0x48+7*kNpcStride)) return -1;
    *owner=npcs;
    for(int i=0;i<7;++i)
        if (g_house_class.original_accepts(npcs+0x48,i,data)&0xff) return i;
    return -1;
}
bool MoundChuteOver(const MoundPin& pin,const char* cat) {
    int cell[2], cells[12];
    if (!pin.piece || !pin.grid || !IsYardRoomGrid(pin.grid) || !MoundPinCatCell(cat,pin.grid,cell)) return false;
    const int n=HouseYardPieceCells(static_cast<char*>(pin.piece),cells,12);
    for (int i=0;i+1<n;i+=2) if(cells[i]==cell[0] && cells[i+1]==cell[1])return true;
    return false;
}
bool MoundChuteDay(const MoundPin& pin,bool write) {
    char flag[160];
    const auto day=SoapCurrentDay();
    if(day<0)return false;
    MoundPinFlag(flag,pin,"Day",pin.generation,day);
    if(write)SaveSetFlag(flag);
    return SaveHasFlag(flag);
}
void MoundChuteTick(MoundPin& pin,void* house,char* cat,long long id,bool released) {
    if(!released && pin.cat!=id)return;
    if(released)MoundPinRefresh(pin,house);
    if(!pin.piece || !MoundRoombaReady())return;
    if(released) {
        if(pin.cat==id)MoundPinBind(pin,0);
        if(!MoundChuteOver(pin,cat) || pin.cat)return;
        char* data=static_cast<char*>(NpcCatData(cat));
        char* owner=nullptr;
        if (!data || !cat[kHouseCatHomeOffset] || MoundCatAwayForNight(data) || MoundRoombaRecipient(data,&owner)<0) return;
        MoundPinBind(pin,id);
        if (!MoundChuteDay(pin,true)) { MoundPinBind(pin,0); return; }
        HouseYardNotice("Queued for dusk. Pick up to cancel.");
    }
    if(pin.cat==id && MoundChuteDay(pin,false))MoundPinHold(pin,cat);
}
void MoundChuteDusk(void* house) {
    MoundPin pin{23,2,12,"Roomba"};
    MoundPinRefresh(pin,house);
    if (!pin.cat || !pin.piece || !MoundChuteDay(pin,false) || !MoundRoombaReady())return;
    const auto id=pin.cat;
    MoundPinBind(pin,0);
    g_mound_pins[3]=pin;
    void* const* actors=nullptr; int count=0;
    if (!HouseRoomComponents(house,kHouseCatComponentType,&actors,&count))return;
    for(int i=0;i<count;++i) {
        char* cat=static_cast<char*>(actors[i]);
        long long found=0;
        if(!cat || !ReadAt(cat,kHouseCatIdOffset,&found) || found!=id)continue;
        void* holder=nullptr;
        if (!IsWritableAddress(cat,kHouseCatHolderOffset+8) || cat[kComponentDying] || !cat[kHouseCatHomeOffset] ||
            cat[kHouseCatHeldOffset] || !MoundChuteOver(pin,cat) || !ReadAt(cat,kHouseCatHolderOffset,&holder))return;
        char* data=static_cast<char*>(NpcCatData(cat));
        char* owner=nullptr;
        if (!data || MoundCatAwayForNight(data) || (*reinterpret_cast<std::uint64_t*>(data+kCatDataFlagsOffset)&1))return;
        const int npc=MoundRoombaRecipient(data,&owner);
        if(npc<0)return;
        reinterpret_cast<RoombaCreditFn>(g_game_base+kRoombaCreditRva)(owner,npc,data,1);
        *reinterpret_cast<std::uint64_t*>(data+kCatDataFlagsOffset)|=kRoombaGiven[npc];
        cat[kHouseCatHomeOffset]=0;
        if(holder)g_holder_drop(holder,cat);
        g_entity_remove(cat);
        Log(kOwner,"mound: delivered queued cat to vanilla NPC");
        return;
    }
}
int MoundRoombaCount(void* house,void* room,void** first) {
    void* const* pieces=nullptr;int n=0,total=0;
    if(!HouseRoomComponents(house,kFurniturePieceType,&pieces,&n))return -1;
    for(int i=0;i<n;++i){
        void* grid=nullptr;
        if(!HouseLawFurnitureMatches(static_cast<char*>(pieces[i]),"poop",&grid) || grid!=room)continue;
        if(!total)*first=pieces[i];
        ++total;
    }
    return total;
}
void MoundRoombaDawn(void* house,std::uint64_t uid) {
    if(!uid || !MoundAreaGrid(house,23,2) || MoundEffectArea(12).item_uid!=uid || !MoundRoombaReady())return;
    int* food=SoapHouseFoodPtr();int* coins=HouseCoins();
    if(!food || !coins || *coins<=0)return;
    void* rooms[kRoomLimit]; int count=0;
    void* const* pieces=nullptr;int n=0;
    if(!HouseRoomComponents(house,kFurniturePieceType,&pieces,&n))return;
    for(int i=0;i<n && count<kRoomLimit;++i){
        void* grid=nullptr;
        if(!HouseLawFurnitureMatches(static_cast<char*>(pieces[i]),"poop",&grid) || IsYardRoomGrid(grid))continue;
        int j=0;while(j<count && rooms[j]!=grid)++j;
        if(j==count)rooms[count++]=grid;
    }
    if(!count)return;
    char flag[96];
    int lo=0,hi=1;
    while(hi<(1<<30)){
        wsprintfA(flag,"REATVac_%I64u_%d",uid,hi);
        if(!SaveHasFlag(flag))break;
        lo=hi;hi*=2;
    }
    while(hi-lo>1){
        const int mid=lo+(hi-lo)/2;
        wsprintfA(flag,"REATVac_%I64u_%d",uid,mid);
        if(SaveHasFlag(flag))lo=mid;else hi=mid;
    }
    for(int r=0;r<count && *coins>0;++r){
        void* first=nullptr;
        int left=MoundRoombaCount(house,rooms[r],&first);
        bool paid=false;
        while(left>0 && first && *food<INT_MAX){
            g_law_sweep_poop(first);
            first=nullptr;
            const int next=MoundRoombaCount(house,rooms[r],&first);
            if(next<0 || next!=left-1)break;
            left=next;
            if(!paid){--*coins;paid=true;}
            wsprintfA(flag,"REATVac_%I64u_%d",uid,++lo);
            SaveSetFlag(flag);
            if(!SaveHasFlag(flag))return;
            if(lo%3==0)++*food;
        }
    }
}
