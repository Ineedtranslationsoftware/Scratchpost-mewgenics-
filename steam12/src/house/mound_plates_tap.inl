bool TapReady(){return g_core_is_kitten && g_house_class.add_injury && g_house_soap.mutate_piece &&
    g_house_soap.set_passive && g_game_string_destroy && g_string_assign;}
bool TapUse(long long id,bool test){
    if(!TapReady())return false;
    char* data=HouseClassData(id);
    if(!data || data[kCatDataDeadOffset] || g_core_is_kitten(data) || MoundCatAwayForNight(data) ||
       SoapFirstOpenPassiveSlot(data,2,4)<0)return false;
    const char* disorder=MoundPickNewDisorder(data);
    if(!disorder)return false;
    GameString injury{};
    if(!InitGameString(&injury,kHouseInjuryNames[BondRoll(7)]))return false;
    int count=0, goal=2+BondRoll(2), start=BondRoll(9);
    for(int i=0;i<9 && count<goal;++i){
        GameString tag{};tag.capacity=0x0F;
        g_string_assign(&tag,"",0);
        if(g_house_soap.mutate_piece(data,(start+i)%9,&tag))++count;
    }
    if(count){
        if(!test)SaveSetFlag("REATTapUsed");
        g_house_class.add_injury(data,&injury);
        bool learned=HouseLawAddDisorder(data,disorder,false);
        char line[160];wsprintfA(line,"tap water: %I64d mutations=%d disorder=%d spent=%d",id,count,learned,test || SaveHasFlag("REATTapUsed"));
        Log(kOwner,line);
        OverviewQueueSfx("REATTabClick");
    }
    FreeGameString(&injury);
    return count>0;
}
bool PlateReady(){
    return g_original_stat_mods && g_law_give_furniture && HouseLawFurnitureDefined("reat_mound_spare_plate");
}
bool PlatesComplete(){
    auto spare=MoundRewardAt(21,2);spare.item_id="reat_mound_spare_plate";
    int n=0;bool ok=false;MoundFindOwnedFurniture(spare,&n,&ok);
    if(!ok)return false;
    HouseYardRestoreInventory();
    while(n<11){
        if(!HouseYardGiveTestFurniture(spare.item_id))return false;
        ++n;
    }
    HouseYardRestoreInventory();
    MoundFindOwnedFurniture(spare,&n,&ok);
    return ok && n>=11;
}
int PlateCost(int count){return count/3;}
void PlateNight(void* house){
    auto claim=MoundEffectArea(20);
    if(claim.choice!=2 || claim.consumed || !claim.item_uid || !PlateReady() || MoundRestNight())return;
    long long day=SoapCurrentDay();
    int* food=SoapHouseFoodPtr();
    void* const* pieces=nullptr;int count=0;
    if(day<0 || !food || !HouseRoomComponents(house,kFurniturePieceType,&pieces,&count))return;
    static SoapWorld world;
    if(!SoapGatherWorld(house,world))return;
    char flag[96];wsprintfA(flag,"REATPlatesPaid_%I64d",day);
    if(SaveHasFlag(flag))return;
    SaveSetFlag(flag);
    for(int r=0;r<world.room_count;++r){
        void* room=world.rooms[r].grid;
        if(!room || IsYardRoomGrid(room))continue;
        bool set=false;
        for(int i=0;i<count && !set;++i){
            void* grid=nullptr;auto piece=static_cast<const char*>(pieces[i]);
            set=(HouseLawFurnitureMatches(piece,"reat_mound_plates",&grid) ||
                 HouseLawFurnitureMatches(piece,"reat_mound_spare_plate",&grid)) && grid==room;
        }
        if(!set)continue;
        auto present=[&](int i){
            const auto& c=world.cats[i];
            return c.room_idx==r && !c.cat[kHouseCatHeldOffset] && !SoapIsCatEscaped(c.id) && !MoundCatAwayForNight(c.data);
        };
        int cats=0;
        for(int i=0;i<world.cat_count;++i)if(present(i))++cats;
        int cost=PlateCost(cats);
        if(*food<cost)continue;
        *food-=cost;
        for(int i=0;i<world.cat_count;++i)if(present(i) && BondRoll(3)==0){
            wsprintfA(flag,"REATOverfed_%I64d_%I64d",day+1,static_cast<long long>(world.cats[i].id));
            SaveSetFlag(flag);
        }
    }
}
void PlateStats(const void* cat,int* out){
    long long id=0;
    if(!g_setting_enable_wip || !cat || !out || !ReadAt(cat,kCatDataCatIdOffset,&id) || id<=0)return;
    auto day=SoapCurrentDay();
    if(day<=0)return;
    char key[96];wsprintfA(key,"REATOverfed_%I64d_%I64d",static_cast<long long>(day),id);
    if(SaveHasFlag(key) && IsWritableAddress(out,kRunStatCount*sizeof(int)))
        for(int i=0;i<kRunStatCount;++i)++out[i];
}
