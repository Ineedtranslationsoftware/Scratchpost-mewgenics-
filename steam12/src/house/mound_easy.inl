#include "mound_room_policy.h"
struct MoundEasyRuntime {
    void* director;
    bool roomba_placed, salts_placed, pure_placed, bell_placed, incinerator_placed, doghouse_occupied, bleach_placed, flood_placed;
    void* rug_grid;
    void* cabana_grid;
    void* probation_grid, *guard_grid, *whiteout_grid;
    void* newcomer_grid;
    ULONGLONG whiteout_tick;
    double whiteout_cancel[3];
    struct Night {
        bool active, salts;
        bool porch;
        int booth_coins, tourist_count, rug_count;
        long long rug_cats[256];
        long long tourists[256];
        std::uint64_t porch_uid, booth_uid;
        long long home[256], workers[256], tank_eaters[256], student;
        int home_count, worker_count, tank_eater_count;
        long long patients[256], day;
        bool second[256];
        int patient_count;
        std::uint64_t drip_uid;
        int cabana_count;
        long long cabana_cats[256];
        int probation_count, guard_count;
        long long probation_cats[256], guard_cats[256], guard_student;
        long long guard_teacher;
        bool guard_veteran;
        int ring_count, ring_win_count;
        void* pedestal;
        long long pedestal_leader;
        int pedestal_count, newcomer_count, priority_count;
        long long pedestal_cats[256], newcomers[256], priority[64];
        bool priority_seen[64];
        bool lockbox, bleach, plentiful;
        int prepper_count, slop_count, food_charged;
        long long prepper_cats[256], slop_cats[256];
        double food_owed;
        long long ring_cats[256];
        struct RingWin { long long winner, loser; } ring_wins[128];
    } night;
};
MoundEasyRuntime g_mound_easy = {};
long long g_mound_urn_cats[256] = {};
int g_mound_urn_count = 0;

void MoundRoomStatsInvalidate(void* grid){ if(grid && grid==g_mound_easy.whiteout_grid) g_mound_easy.whiteout_tick=0; }
void MoundWhiteOutRecompute(){
    auto& e=g_mound_easy;
    e.whiteout_tick=GetTickCount64()|1;
    e.whiteout_cancel[0]=e.whiteout_cancel[1]=e.whiteout_cancel[2]=0.0;
    if(!e.whiteout_grid || !g_radio.house) return;
    void* const* pieces=nullptr;int count=0;
    if(!HouseRoomComponents(g_radio.house,kFurniturePieceType,&pieces,&count)) return;
    static const char* const stat_names[3]={"Comfort","Stimulation","Health"};
    mound_policy::NegativeContribution items[256];int n=0;
    for(int i=0;i<count && n<250;++i){
        const char* piece=static_cast<const char*>(pieces[i]);
        void* grid=nullptr;const char* data=nullptr;std::uint64_t uid=0;char id[128]={};
        if(!piece || !IsReadableAddress(piece,kPieceDataOffset+sizeof(data)) || piece[kComponentDying] ||
           !ReadAt(piece,kPieceRoomOffset,&grid) || grid!=e.whiteout_grid || !ReadAt(piece,kPieceDataOffset,&data) || !data ||
           !ReadAt(data,0,&uid) || !StdStringReadValue(data+8,id,sizeof(id))) continue;
        const void* node=HouseFurnitureGonNode(id);
        if(!node) continue;
        for(int s=0;s<3 && n<250;++s){
            int value=0;
            if(ReadGonSignedInt(node,stat_names[s],-99,99,&value) && value<0) items[n++]={uid,s,static_cast<double>(value)};
        }
    }
    mound_policy::AllocateWhiteOut(items,n,4.0,e.whiteout_cancel);
}
double MoundWhiteOutBonus(void* grid,int stat){
    auto& e=g_mound_easy;
    if(stat<0 || stat>2 || !grid || grid!=e.whiteout_grid) return 0.0;
    if(!e.whiteout_tick || GetTickCount64()-e.whiteout_tick>2000) MoundWhiteOutRecompute();
    return e.whiteout_cancel[stat];
}
struct MoundNightPolicy { int depth, phase; long long day; std::uint64_t bell_uid; bool rest,pure,clinic; };
thread_local MoundNightPolicy g_mound_policy={};
bool MoundRestNight(){return g_mound_policy.depth>0 && g_mound_policy.rest;}
bool MoundPureFleshNight(){return g_mound_policy.depth>0 && g_mound_policy.pure;}
void MoundBellFlag(char* out,std::uint64_t uid,long long day,int phase){wsprintfA(out,"REATBell_%I64u_%I64d_%d",uid,day,phase);}
void MoundChuteDusk(void* house);
void MoundNightPolicyEnter(void* house){
    auto& p=g_mound_policy;
    if(p.depth++>0) return;
    if(MoundAreaGrid(house,23,2))MoundChuteDusk(house);
    HouseRoomsPrepareNight(house);
    MoundAgingBegin(house);
    p.clinic=MoundAreaGrid(house,23,1)!=nullptr;
    MoundBreedingBegin(house);
    p.day=SoapCurrentDay();p.rest=false;p.pure=MoundAreaGrid(house,5,1)!=nullptr;p.phase=0;p.bell_uid=0;
    if(p.day<0 || !MoundAreaGrid(house,3,3)) return;
    p.bell_uid=MoundEffectArea(9).item_uid;
    char flag[128];
    for(int phase=1;phase<=3;++phase){MoundBellFlag(flag,p.bell_uid,p.day,phase);if(SaveHasFlag(flag)){p.phase=phase;p.rest=phase==3;return;}}
    p.phase=1;
    MoundBellFlag(flag,p.bell_uid,p.day-1,1);if(SaveHasFlag(flag))p.phase=2;
    MoundBellFlag(flag,p.bell_uid,p.day-1,2);if(SaveHasFlag(flag))p.phase=3;
    p.rest=p.phase==3;
}
void MoundNightPolicyLeave(){if(g_mound_policy.depth>0 && --g_mound_policy.depth==0){MoundAgingFinish();MoundBreedingFinish();g_mound_policy={};}}
double MountBonus(void* grid,int stat);
double LardRoomComfort(const void* grid);
double MoundExtraRoomStatBonus(void* grid,int stat){
    const double aging=MoundAgingRoomStat(grid,stat);
    if(aging!=0)return aging;
    if(!g_setting_enable_wip || !g_mound.valid || !grid || IsYardRoomGrid(grid))return 0;
    const double whiteout=MountBonus(grid,stat)+MoundWhiteOutBonus(grid,stat)+(stat==2 && g_mound_easy.incinerator_placed?1.0:0.0)+
                          (g_mound_easy.bleach_placed ? (stat==2 ? 4.0 : stat==0 ? -1.0 : 0.0) : 0.0);
    if(stat==0)return whiteout+(g_mound_easy.roomba_placed?-1.0:0.0)+(g_mound_easy.salts_placed?-1.0:0.0)+(g_mound_easy.bell_placed?1.0:0.0)+
                      (grid==g_mound_easy.newcomer_grid?-7.0:0.0)+
                      (g_mound_easy.doghouse_occupied?1.0:0.0)+
                      LardRoomComfort(grid)+
                      (g_mound_easy.flood_placed?-2.0:0.0);
    if(g_mound_easy.pure_placed && stat==2)return whiteout+2.0;
    if(g_mound_easy.pure_placed && stat==3)return -99.0;
    return whiteout;
}
bool MoundHasExtraRoomStatBonus(void* grid) {
    if (!grid) return false;
    for (int stat = 0; stat < 5; ++stat) if (MoundExtraRoomStatBonus(grid, stat) != 0.0) return true;
    return false;
}
void MoundEasyRefreshRooms() {
    void* const* rooms=nullptr; int count=0;
    if (!g_radio.house || !HouseRoomComponents(g_radio.house,kRoomGridComponent,&rooms,&count)) return;
    for (int i=0;i<count;++i) if (rooms[i] && !IsYardRoomGrid(rooms[i])) MoundRefreshFort(rooms[i]);
}
void MoundEasyHouseReset() {
    if(g_mound.loaded)MoundAgingReset();
    g_mound_easy={};
    if (HouseScreenUp()) MoundEasyRefreshRooms();
}
bool MoundRoomIgnoresCrowding(void* room){return room && g_setting_enable_wip && g_mound.valid && g_mound_easy.rug_grid==room;}
void MoundStickyNotice();
void MoundPinTick();
bool MoundDoghouseOccupied();
void MoundEasyTick() {
    MoundAgingTick();
    MoundStickyNotice();
    MoundPinTick();
    if (g_mound_easy.director!=PostCreatorDirector()) {
        g_mound_easy={}; g_mound_easy.director=PostCreatorDirector();
    }
    g_mound_easy.cabana_grid=MoundAreaGridCached(g_radio.house,7,2);
    g_mound_easy.probation_grid=MoundAreaGridCached(g_radio.house,13,3);
    g_mound_easy.guard_grid=MoundAreaGridCached(g_radio.house,12,2);
    void* whiteout=MoundAreaGridCached(g_radio.house,14,3);
    if(whiteout!=g_mound_easy.whiteout_grid){
        void* old=g_mound_easy.whiteout_grid;g_mound_easy.whiteout_grid=whiteout;g_mound_easy.whiteout_tick=0;
        MoundRefreshFort(old);MoundRefreshFort(whiteout);
    }
    void* rug=MoundAreaGridCached(g_radio.house,8,2);
    if(rug!=g_mound_easy.rug_grid){
        void* old=g_mound_easy.rug_grid;g_mound_easy.rug_grid=rug;
        MoundRefreshFort(old);MoundRefreshFort(rug);
    }
    const bool placed=MoundAreaGridCached(g_radio.house,2,2)!=nullptr;
    const bool pure=MoundAreaGridCached(g_radio.house,5,1)!=nullptr;
    const bool bell=MoundAreaGridCached(g_radio.house,3,3)!=nullptr;
    const bool incinerator=MoundAreaGridCached(g_radio.house,19,3)!=nullptr;
    const bool bleach=MoundAreaGridCached(g_radio.house,22,2)!=nullptr;
    const bool flood=MoundAreaGridCached(g_radio.house,11,1)!=nullptr;
    const bool roomba=MoundAreaGridCached(g_radio.house,23,2)!=nullptr;
    if (roomba!=g_mound_easy.roomba_placed || placed!=g_mound_easy.salts_placed || pure!=g_mound_easy.pure_placed || bell!=g_mound_easy.bell_placed ||
        incinerator!=g_mound_easy.incinerator_placed || MoundDoghouseOccupied()!=g_mound_easy.doghouse_occupied ||
        bleach!=g_mound_easy.bleach_placed || flood!=g_mound_easy.flood_placed) {
        g_mound_easy.roomba_placed=roomba;
        g_mound_easy.bleach_placed=bleach;
        g_mound_easy.flood_placed=flood;
        g_mound_easy.doghouse_occupied=MoundDoghouseOccupied();
        g_mound_easy.pure_placed=pure;g_mound_easy.bell_placed=bell;g_mound_easy.incinerator_placed=incinerator;
        g_mound_easy.salts_placed=placed;
        MoundEasyRefreshRooms();
    }
}
constexpr int kMoundCatFlagsOffset = 0xBF8;
bool MoundIsRetiredVeteran(const char* data) {
    unsigned char flags = 0;
    return data && ReadAt(data, kMoundCatFlagsOffset, &flags) && (flags & 2);
}
mound_policy::Room MoundNightRoomFacts(long long id) {
    const auto& n = g_mound_easy.night;
    std::uint32_t fixtures = 0;
    for (int i = 0; i < n.cabana_count; ++i) if (n.cabana_cats[i] == id) fixtures |= mound_policy::kFixtureCabana;
    for (int i = 0; i < n.probation_count; ++i) if (n.probation_cats[i] == id) fixtures |= mound_policy::kFixtureProbation;
    if (n.guard_veteran) for (int i = 0; i < n.guard_count; ++i) if (n.guard_cats[i] == id) fixtures |= mound_policy::kFixtureOldGuard;
    return {fixtures, n.guard_veteran};
}
bool MoundRoomPolicyBlocksFight(const void* cat, const void* other) {
    const auto& night = g_mound_easy.night;
    if (!night.active || !cat || !other) return false;
    const auto a = MoundNightRoomFacts(BondDataId(cat)), b = MoundNightRoomFacts(BondDataId(other));
    const mound_policy::Room room{a.fixtures | b.fixtures, a.veteran_present || b.veteran_present};
    if (!room.fixtures) return false;
    const mound_policy::Cat first{MoundIsHibernating(cat), MoundCatAwayForNight(cat)};
    const mound_policy::Cat second{MoundIsHibernating(other), MoundCatAwayForNight(other)};
    return mound_policy::FightBlocks(room, first, second, {MoundRestNight(), false}) != 0;
}
bool MoundRoomBlocksFights(const void* grid) {
    return g_setting_enable_wip && g_mound.valid && grid && g_mound_easy.cabana_grid == grid;
}
bool MoundRoomLocksHouseCat(const void* house_cat) {
    void* grid = nullptr;
    return g_setting_enable_wip && g_mound.valid && g_mound_easy.probation_grid && house_cat &&
           ReadAt(house_cat, kHouseCatHolderOffset, &grid) && grid == g_mound_easy.probation_grid;
}
void MoundRoomPolicyRefresh(void* house) {
    if (!house) return;
    g_mound_easy.cabana_grid = MoundAreaGrid(house, 7, 2);
    g_mound_easy.guard_grid = MoundAreaGrid(house, 12, 2);
    g_mound_easy.probation_grid = MoundAreaGrid(house, 13, 3);
}
int MoundSoapMovedSlot(int kind) {
    switch (kind) {
    case kSoapCliqueExile: case kSoapTurfWar: return 3;
    case kSoapGoodbye: case kSoapDepressed: case kSoapZoomies: case kSoapMirrorFight: return 0;
    case kSoapWarmSpotHog: return 1;
    default: return -1;
    }
}
bool MoundSoapProposalBlocked(const SoapWorld& w, const SoapProposal& p) {
    if (!g_setting_enable_wip || !g_mound.valid || p.room_idx < 0 || p.room_idx >= w.room_count) return false;
    if ((p.kind == kSoapCliqueExile || p.kind == kSoapTurfWar) && MoundDoorsOff()) return true;
    const SoapRoom& room = w.rooms[p.room_idx];
    const auto& e = g_mound_easy;
    std::uint32_t fixtures = 0;
    bool veteran = false;
    if (room.grid && room.grid == e.cabana_grid) fixtures |= mound_policy::kFixtureCabana;
    if (room.grid && room.grid == e.probation_grid) fixtures |= mound_policy::kFixtureProbation;
    if (room.grid && room.grid == e.guard_grid) {
        for (int k = 0; k < room.cat_count; ++k) if (MoundIsRetiredVeteran(w.cats[room.cat_indices[k]].data)) veteran = true;
        if (veteran) fixtures |= mound_policy::kFixtureOldGuard;
    }
    if (!fixtures) return false;
    const mound_policy::Room facts{fixtures, veteran};
    const mound_policy::Cat awake{false, false};
    if (p.kind == kSoapTurfWar && mound_policy::FightBlocks(facts, awake, awake, {false, false}) != 0) return true;
    const int slot = MoundSoapMovedSlot(p.kind);
    if (slot >= 0 && slot < p.cat_count) {
        const bool exile = p.kind == kSoapCliqueExile || p.kind == kSoapTurfWar;
        const std::uint32_t blocked = exile ? mound_policy::ExileBlocks(facts, awake, {false, false})
                                            : mound_policy::MoveBlocks(facts, awake, {false, false});
        if (blocked != 0) return true;
    }
    return false;
}
bool MoundWorkerSkipsBreeding(const void* data) {
    const auto& night=g_mound_easy.night;
    if (!night.active || !data) return false;
    const long long id=BondDataId(data);
    {
        const auto room=MoundNightRoomFacts(id);
        if (room.fixtures && mound_policy::BreedBlocks(room,room,{false,false},{false,false})!=0) return true;
    }
    for (int i=0;i<night.worker_count;++i) if (night.workers[i]==id) return true;
    for (int i=0;i<night.tourist_count;++i) if (night.tourists[i]==id) return true;
    if(night.rug_count>=6) for(int i=0;i<night.rug_count;++i) if(night.rug_cats[i]==id)return true;
    return false;
}
bool MoundCanLearnBonus(const char* data) {
    if (SoapFirstOpenAbilitySlot(data)>=0) for (const char* id:kSoapLearnAbilities)
        if (!SoapCatHasAbility(data,id)) return true;
    if (SoapFirstOpenPassiveSlot(data,0,2)>=0) for (const char* id:kSoapLearnPassives)
        if (!SoapCatHasPassive(data,id)) return true;
    return false;
}
const char* MoundPickNewDisorder(const char* data) {
    constexpr int count=sizeof(kSoapCultDisorders)/sizeof(*kSoapCultDisorders);
    const int first=BondRoll(count);
    for (int i=0;i<count;++i) {
        const char* id=kSoapCultDisorders[(first+i)%count];
        if (!SoapCatHasPassive(data,id)) return id;
    }
    return nullptr;
}
bool MoundHasPhysicalInjury(const char* data) {
    if (!data || !IsReadableAddress(data+kCatDataInjuryCountsOffset,7*sizeof(int))) return false;
    return REAT::Care::HasPhysicalInjury([data](int i, int* count) {
        return ReadAt(data, kCatDataInjuryCountsOffset + i * sizeof(int), count);
    });
}
bool MoundHealPhysicalInjury(char* data) {
    CatInjuryFn remove=g_bond_remove_injury ? g_bond_remove_injury : g_house_class.remove_injury;
    if (!data || !remove || !IsReadableAddress(data+kCatDataInjuryCountsOffset,7*sizeof(int))) return false;
    int chosen=-1,seen=0;
    for (int i=0;i<7;++i) {
        int count=0; ReadAt(data,kCatDataInjuryCountsOffset+i*sizeof(int),&count);
        if (count>0 && BondRoll(++seen)==0) chosen=i;
    }
    if (chosen<0) return false;
    int before=0,after=0;
    ReadAt(data,kCatDataInjuryCountsOffset+chosen*sizeof(int),&before);
    GameString injury{};
    if (!InitGameString(&injury,kHouseInjuryNames[chosen])) return false;
    remove(data,&injury);
    return ReadAt(data,kCatDataInjuryCountsOffset+chosen*sizeof(int),&after) && after<before;
}
void MoundDripFlag(char* out, std::uint64_t uid, long long cat, long long day) {
    wsprintfA(out,"REATDrip_%I64u_%I64d_%I64d",uid,cat,day);
}
bool MoundBedRestSkipsInteraction(const void* data) {
    const auto& n=g_mound_easy.night;
    if(MoundIsHibernating(data))return true;
    if (!n.active || !data) return false;
    const long long id=BondDataId(data);
    for (int i=0;i<n.patient_count;++i) if (n.patients[i]==id) return true;
    return false;
}
bool MoundTankEatsDouble(const void* data) {
    const auto& n = g_mound_easy.night;
    if (!n.active || !data) return false;
    const long long id = BondDataId(data);
    for (int i = 0; i < n.tank_eater_count; ++i) if (n.tank_eaters[i] == id) return true;
    return false;
}
double MoundFoodShare(double amount, const void* data);
double LardMeals(const void* data);
double MoundBedRestFood(double amount, const void* data) {
    const double base = (MoundBedRestSkipsInteraction(data) || MoundTankEatsDouble(data) || MoundWakeMeal(data)) &&
           amount > 0 && amount <= 500000 ? amount * 2 : amount;
    return MoundFoodShare(amount > 0 && amount <= 500000 ? base * LardMeals(data) : base, data);
}
bool MoundCanLearnGuardTrick(const char* data);
void MoundPedestalNightBegin(void* grid);
long long MoundPinCat(int index);
bool MoundPinReady();
void MoundEasyNightBegin(void* house) {
    MoundEasyTick();
    auto& night=g_mound_easy.night; night={}; night.active=true;
    night.salts=MoundAreaGrid(house,2,2)!=nullptr;
    void* wheel=MoundAreaGrid(house,3,2);
    void* cabinet=MoundAreaGrid(house,4,2);
    void* drip=MoundAreaGrid(house,2,3);
    void* tank=MoundAreaGrid(house,5,2);
    void* rug=MoundAreaGrid(house,8,2);
    night.porch=MoundAreaGrid(house,6,3)!=nullptr;
    const bool booth=MoundAreaGrid(house,7,1)!=nullptr;
    if(night.porch) night.porch_uid=MoundEffectArea(6).item_uid;
    if(booth) night.booth_uid=MoundEffectArea(17).item_uid;
    night.day=SoapCurrentDay();
    if (drip) night.drip_uid=MoundEffectArea(7).item_uid;
    void* cabana=MoundAreaGrid(house,7,2);
    void* probation=MoundAreaGrid(house,13,3);
    void* guard=MoundAreaGrid(house,12,2);
    void* ring=MoundAreaGrid(house,11,2);
    void* urn=MoundAreaGrid(house,19,2);
    void* pedestal=MoundAreaGrid(house,10,3);
    night.lockbox=MoundAreaGrid(house,20,1)!=nullptr;
    void* prepper=MoundAreaGrid(house,20,2);
    void* slop=MoundAreaGrid(house,21,1);
    night.bleach=MoundAreaGrid(house,22,2)!=nullptr;
    g_mound_urn_count=0;
    if (!night.salts && !wheel && !cabinet && !drip && !tank && !night.porch && !booth && !MoundRestNight() && !rug && !cabana && !probation && !guard && !ring && !urn && !pedestal && !night.lockbox && !prepper && !slop && !night.bleach) return;
    static SoapWorld world;
    if (!SoapGatherWorld(house,world)) return;
    int tourist_room=-1;
    if(booth) for(int i=0;i<world.room_count;++i) {
        if(tourist_room<0 || world.rooms[i].appeal>world.rooms[tourist_room].appeal ||
           (world.rooms[i].appeal==world.rooms[tourist_room].appeal &&
            lstrcmpA(world.rooms[i].key,world.rooms[tourist_room].key)<0)) tourist_room=i;
    }
    if(tourist_room>=0 && std::isfinite(world.rooms[tourist_room].appeal))
        night.booth_coins=static_cast<int>(std::min(12.0,std::max(0.0,std::floor(world.rooms[tourist_room].appeal/2.0))));
    if (guard) for (int i=0;i<world.cat_count;++i) {
        const auto& c=world.cats[i];
        if (c.room_idx>=0 && world.rooms[c.room_idx].grid==guard && !c.cat[kHouseCatHeldOffset] &&
            !SoapIsCatEscaped(c.id) && !MoundIsHibernating(c.data) && MoundIsRetiredVeteran(c.data)) {
            night.guard_veteran=true;night.guard_teacher=c.id;
        }
    }
    int seen=0,guard_seen=0;
    for (int i=0;i<world.cat_count;++i) {
        const auto& cat=world.cats[i];
        if (cat.room_idx<0 || cat.cat[kHouseCatHeldOffset] || SoapIsCatEscaped(cat.id)) continue;
        if (night.home_count<256) night.home[night.home_count++]=cat.id;
        if (cabana && world.rooms[cat.room_idx].grid==cabana && night.cabana_count<256) night.cabana_cats[night.cabana_count++]=cat.id;
        if (ring && world.rooms[cat.room_idx].grid==ring && night.ring_count<256) night.ring_cats[night.ring_count++]=cat.id;
        if (urn && world.rooms[cat.room_idx].grid==urn && g_mound_urn_count<256) g_mound_urn_cats[g_mound_urn_count++]=cat.id;
        if (pedestal && world.rooms[cat.room_idx].grid==pedestal && night.pedestal_count<256) night.pedestal_cats[night.pedestal_count++]=cat.id;
        if (prepper && world.rooms[cat.room_idx].grid==prepper && night.prepper_count<256) {
            night.prepper_cats[night.prepper_count++]=cat.id;
            if (night.priority_count<64) night.priority[night.priority_count++]=cat.id;
        }
        if (slop && world.rooms[cat.room_idx].grid==slop && night.slop_count<256) night.slop_cats[night.slop_count++]=cat.id;
        if (probation && world.rooms[cat.room_idx].grid==probation && night.probation_count<256) night.probation_cats[night.probation_count++]=cat.id;
        if (night.guard_veteran && world.rooms[cat.room_idx].grid==guard && night.guard_count<256) night.guard_cats[night.guard_count++]=cat.id;
        if(MoundIsHibernating(cat.data))continue;
        if(cat.room_idx==tourist_room && night.tourist_count<256) night.tourists[night.tourist_count++]=cat.id;
        void* room=world.rooms[cat.room_idx].grid;
        if(rug && room==rug && night.rug_count<256)night.rug_cats[night.rug_count++]=cat.id;
        if (tank && room == tank && g_cat_mutations && CatMutationCount(cat.data) > 0 &&
            night.tank_eater_count < 256) night.tank_eaters[night.tank_eater_count++] = cat.id;
        if (drip && room==drip && MoundHasPhysicalInjury(cat.data) && night.day>=0 && night.patient_count<256) {
            const int index=night.patient_count++;
            night.patients[index]=cat.id;
            char flag[128]; MoundDripFlag(flag,night.drip_uid,cat.id,night.day-1);
            night.second[index]=night.day>0 && SaveHasFlag(flag);
        }
        if (cat.age<3 || HouseLawIsKitten(cat.data)) continue;
        if (night.guard_veteran && room==guard && !MoundIsRetiredVeteran(cat.data) && MoundCanLearnGuardTrick(cat.data) && BondRoll(++guard_seen)==0)
            night.guard_student=cat.id;
        if (!MoundRestNight() && wheel && room==wheel && cat.injuries==0 && night.worker_count<256)
            night.workers[night.worker_count++]=cat.id;
        if (cabinet && room==cabinet && MoundCanLearnBonus(cat.data) && BondRoll(++seen)==0)
            night.student=cat.id;
    }
    if (pedestal) MoundPedestalNightBegin(pedestal);
    if (prepper) { const int* food=SoapHouseFoodPtr(); night.plentiful=food && *food>=2*night.home_count; }
    if (const long long favorite = MoundPinCat(0)) if (night.priority_count < 64) night.priority[night.priority_count++] = favorite;
}
bool MoundTeachRandomBonus(char* data) {
    constexpr int abilities=sizeof(kSoapLearnAbilities)/sizeof(*kSoapLearnAbilities);
    constexpr int passives=sizeof(kSoapLearnPassives)/sizeof(*kSoapLearnPassives);
    const bool first_passive=BondRoll(2)==0;
    for (int pass=0;pass<2;++pass) {
        const bool passive=(pass==0)==first_passive;
        const int count=passive ? passives : abilities;
        const int first=BondRoll(count);
        for (int k=0;k<count;++k) {
            const char* id=passive ? kSoapLearnPassives[(first+k)%count] : kSoapLearnAbilities[(first+k)%count];
            if (passive ? SoapTeachPassive(data,id,0,2) : SoapTeachAbility(data,id)) return true;
        }
    }
    return false;
}
bool MoundCanLearnGuardTrick(const char* data) {
    if (!data || SoapFirstOpenAbilitySlot(data)<0) return false;
    for (const char* id:kSoapLearnAbilities) if (!SoapCatHasAbility(data,id)) return true;
    return false;
}
bool MoundTeachGuardTrick(char* data) {
    if (!MoundCanLearnGuardTrick(data)) return false;
    constexpr int count=sizeof(kSoapLearnAbilities)/sizeof(*kSoapLearnAbilities);
    const int first=BondRoll(count);
    for(int i=0;i<count;++i) {
        const char* id=kSoapLearnAbilities[(first+i)%count];
        if (!SoapCatHasAbility(data,id) && SoapTeachAbility(data,id)) return true;
    }
    return false;
}
bool MoundGuardCatStillPresent(long long id, bool teacher) {
    char* data=HouseClassData(id);
    if (!data || data[kCatDataDeadOffset] || MoundCatAwayForNight(data) || MoundIsHibernating(data) ||
        SoapIsCatEscaped(id) || (teacher && !MoundIsRetiredVeteran(data))) return false;
    void* room=MoundAreaGrid(g_radio.house,12,2);
    void* const* cats=nullptr;int count=0;
    if (!room || !HouseRoomComponents(g_radio.house,kHouseCatComponentType,&cats,&count)) return false;
    for(int i=0;i<count;++i) {
        const char* cat=static_cast<const char*>(cats[i]);long long found=0;void* holder=nullptr;
        if(cat && IsReadableAddress(cat,kHouseCatHolderOffset+8) && !cat[kComponentDying] &&
           cat[kHouseCatHomeOffset] && !cat[kHouseCatHeldOffset] && ReadAt(cat,kHouseCatIdOffset,&found) && found==id &&
           ReadAt(cat,kHouseCatHolderOffset,&holder) && holder==room) return true;
    }
    return false;
}
bool MoundPlacedNow(int group, int choice) {
    return g_setting_enable_wip && g_mound.valid && g_radio.house && MoundAreaGridCached(g_radio.house, group, choice) != nullptr;
}
constexpr int kMoundCatStageOffset = 0xC34;
bool MoundDoorsOff() { return MoundPlacedNow(10, 2); }
bool MoundBiohazardPlaced() { return MoundPlacedNow(4, 3); }
bool MoundBiohazardAccepts(const void* cat) {
    const char* data = static_cast<const char*>(cat);
    if (!data || !IsReadableAddress(data + kCatDataInjuryCountsOffset, 12 * sizeof(int)) || data[kCatDataDeadOffset] ||
        !MoundBiohazardPlaced()) return false;
    int stage = 0;
    if (ReadAt(data, kMoundCatStageOffset, &stage) && stage == 2) return true;
    for (int i = 0; i < 12; ++i) {
        int count = 0;
        if (ReadAt(data, kCatDataInjuryCountsOffset + i * static_cast<int>(sizeof(int)), &count) && count > 0) return true;
    }
    return false;
}
long long g_mound_chute_offered[16] = {};
int g_mound_chute_next = 0;
bool MoundChuteAccepts(const void* cat) {
    const char* data = static_cast<const char*>(cat);
    if (!data || data[kCatDataDeadOffset] || !HouseLawIsKitten(data) || !MoundPlacedNow(18, 3)) return false;
    const long long id = BondDataId(data);
    bool listed = false;
    for (long long offered : g_mound_chute_offered) listed = listed || offered == id;
    if (id > 0 && !listed) {
        g_mound_chute_offered[g_mound_chute_next] = id;
        g_mound_chute_next = (g_mound_chute_next + 1) % 16;
    }
    return true;
}
void MoundChuteKittenGone(long long id, long long mom, long long dad, long long day) {
    bool offered = false;
    for (auto& o : g_mound_chute_offered) if (id > 0 && o == id) { o = 0; offered = true; }
    if (!offered) return;
    int moping = 0;
    const long long parents[2] = {mom, dad};
    for (const long long parent : parents) {
        const int p = parent > 0 ? BondIndex(parent) : -1;
        if (p < 0) continue;
        if (g_bonds.cats[p].grief_until < day + 2) g_bonds.cats[p].grief_until = day + 2;
        QueueCatTalkEvent(static_cast<std::uint64_t>(parent), CatTalkEvent::Grief);
        ++moping;
    }
    char line[112];
    wsprintfA(line, "mound coffin chute: kitten %I64d donated, %d parents grieving", id, moping);
    Log(kOwner, line);
}
void MoundCleaverDawn(void* house) {
    if (!house || !g_law_remove_house_corpse || !MoundAreaGrid(house, 18, 1)) return;
    int* food = SoapHouseFoodPtr();
    void* const* list = nullptr;
    int count = 0;
    if (!food || !HouseRoomComponents(house, kHouseCatComponentType, &list, &count)) return;
    char* corpses[kRoomResidentLimit];
    void* corpse_rooms[kRoomResidentLimit];
    int found = 0;
    for (int i = 0; i < count && found < kRoomResidentLimit; ++i) {
        auto* cat = static_cast<char*>(list[i]);
        void* room = nullptr;
        long long id = 0;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] ||
            !cat[kHouseCatHomeOffset] || cat[kHouseCatHeldOffset] ||
            !ReadAt(cat, kHouseCatHolderOffset, &room) || !room || !ReadAt(cat, kHouseCatIdOffset, &id)) continue;
        const char* data = SoapCatData(id);
        if (!data || !data[kCatDataDeadOffset] || HouseLawIsKitten(data)) continue;
        corpses[found] = cat; corpse_rooms[found++] = room;
    }
    if (!found) return;
    static SoapWorld world;
    const bool witnesses = SoapGatherWorld(house, world);
    int used = 0;
    for (int i = 0; i < found && *food <= INT_MAX - 10; ++i) {
        g_law_remove_house_corpse(corpses[i]);
        *food += 10;
        ++used;
        if (!witnesses || !BondsReady()) continue;
        for (int r = 0; r < world.room_count; ++r) {
            const auto& room = world.rooms[r];
            if (room.grid != corpse_rooms[i]) continue;
            for (int k = 0; k < room.cat_count; ++k) {
                const auto& a = world.cats[room.cat_indices[k]];
                if (!a.data || a.data[kCatDataDeadOffset]) continue;
                for (int l = 0; l < k; ++l) {
                    const auto& b = world.cats[room.cat_indices[l]];
                    if (!b.data || b.data[kCatDataDeadOffset]) continue;
                    const int ai = BondIndex(a.id), bi = BondIndex(b.id);
                    if (ai >= 0 && bi >= 0) BondAdd(ai, bi, -5.0f);
                }
            }
            break;
        }
    }
    if (used && BondsReady()) CatBondsSave();
    char line[96];
    wsprintfA(line, "mound cleaver block: %d corpses became %d food", used, 10 * used);
    Log(kOwner, line);
}
bool MoundIncineratorPlaced() { return MoundPlacedNow(19, 3); }
bool MoundIncineratorReady();
bool MoundCouchReady();
bool MoundMirrorReady();
bool MoundTrenchReady();
bool MoundFloodReady();
bool MoundLampReady();
bool MoundOrderReady();
void MoundOrderDeliver(void* house);

void MoundPedestalFlag(char* out, const char* kind, std::uint64_t uid, long long id, long long day) {
    wsprintfA(out, "REATPed%s_%I64u_%I64d_%I64d", kind, uid, id, day);
}
void MoundPedestalNightBegin(void* grid) {
    auto& n = g_mound_easy.night;
    const long long day = SoapCurrentDay();
    const std::uint64_t uid = MoundEffectArea(2).item_uid;
    void* old_newcomers = g_mound_easy.newcomer_grid;
    g_mound_easy.newcomer_grid = nullptr;
    n.pedestal = grid;
    if (day < 0 || !uid || !n.pedestal_count) { if (old_newcomers) MoundRefreshFort(old_newcomers); return; }
    long long best_birth = 0;
    for (int i = 0; i < n.pedestal_count; ++i) {
        const char* data = HouseClassData(n.pedestal_cats[i]);
        long long born = 0;
        if (!data || data[kCatDataDeadOffset] || !ReadAt(data, kBondBirthDayOffset, &born)) continue;
        if (!n.pedestal_leader || born < best_birth || (born == best_birth && n.pedestal_cats[i] < n.pedestal_leader)) {
            n.pedestal_leader = n.pedestal_cats[i]; best_birth = born;
        }
    }
    char flag[128];
    MoundPedestalFlag(flag, "Room", uid, 0, day - 1); const bool stood1 = SaveHasFlag(flag);
    MoundPedestalFlag(flag, "Room", uid, 0, day - 2); const bool stood2 = SaveHasFlag(flag);
    for (int i = 0; i < n.pedestal_count; ++i) {
        const long long id = n.pedestal_cats[i];
        if (id == n.pedestal_leader) continue;
        MoundPedestalFlag(flag, "Cat", uid, id, day - 1); const bool here1 = SaveHasFlag(flag);
        MoundPedestalFlag(flag, "Cat", uid, id, day - 2); const bool here2 = SaveHasFlag(flag);
        if ((stood1 && !here1) || (stood2 && here1 && !here2)) n.newcomers[n.newcomer_count++] = id;
    }
    MoundPedestalFlag(flag, "Room", uid, 0, day); SaveSetFlag(flag);
    for (int i = 0; i < n.pedestal_count; ++i) { MoundPedestalFlag(flag, "Cat", uid, n.pedestal_cats[i], day); SaveSetFlag(flag); }
    if (n.pedestal_leader && n.priority_count < 64) n.priority[n.priority_count++] = n.pedestal_leader;
    if (n.newcomer_count) g_mound_easy.newcomer_grid = grid;
    if (old_newcomers != g_mound_easy.newcomer_grid) { MoundRefreshFort(old_newcomers); MoundRefreshFort(g_mound_easy.newcomer_grid); }
}
bool MoundPedestalBlocksFight(const void* cat, const void* other) {
    const auto& n = g_mound_easy.night;
    if (!n.active || !n.pedestal_count || !cat || !other) return false;
    const long long a = BondDataId(cat), b = BondDataId(other);
    bool ha = false, hb = false;
    for (int i = 0; i < n.pedestal_count; ++i) { ha = ha || n.pedestal_cats[i] == a; hb = hb || n.pedestal_cats[i] == b; }
    return ha && hb && n.pedestal_leader;
}
bool MoundFoodPriorityHolds(double requirement, const void* house_cat, const char* data) {
    auto& n = g_mound_easy.night;
    if (!n.active || !n.priority_count || !data || !house_cat) return false;
    const long long id = BondDataId(data);
    for (int i = 0; i < n.priority_count; ++i) if (n.priority[i] == id) { n.priority_seen[i] = true; return false; }
    int reserve = 0;
    for (int i = 0; i < n.priority_count; ++i) {
        const char* p = n.priority_seen[i] ? nullptr : HouseClassData(n.priority[i]);
        if (p && !p[kCatDataDeadOffset] && !MoundCatAwayForNight(p)) ++reserve;
    }
    const int need = static_cast<int>(std::round(requirement));
    if (!reserve || need <= 0) return false;
    void* room = nullptr;
    int room_food = 0;
    if (ReadAt(house_cat, kHouseCatHolderOffset, &room) && room && ReadAt(room, 0x78, &room_food) && room_food >= need) return false;
    const int* food = SoapHouseFoodPtr();
    return food && *food - need < reserve;
}
void MoundPedestalNightFinish() {
    const auto& n = g_mound_easy.night;
    if (!n.pedestal_count) return;
    int healed = 0, pokes = 0;
    char* leader = n.pedestal_leader ? HouseClassData(n.pedestal_leader) : nullptr;
    if (leader && !leader[kCatDataDeadOffset] && BondRoll(2) == 0 && SoapHealOneInjury(leader)) ++healed;
    if (!MoundRestNight() && BondsReady()) {
        for (int i = 0; i < n.newcomer_count; ++i) {
            if (BondRoll(4) == 0) continue;
            long long settled[256]; int count = 0;
            for (int k = 0; k < n.pedestal_count; ++k) {
                bool is_new = false;
                for (int j = 0; j < n.newcomer_count; ++j) is_new = is_new || n.newcomers[j] == n.pedestal_cats[k];
                if (!is_new) settled[count++] = n.pedestal_cats[k];
            }
            if (!count) continue;
            const int a = BondIndex(n.newcomers[i]), b = BondIndex(settled[BondRoll(count)]);
            if (a >= 0 && b >= 0 && a != b) { BondAdd(a, b, -5.0f); ++pokes; }
        }
        if (pokes) CatBondsSave();
    }
    char line[128];
    wsprintfA(line, "mound pedestal: leader %I64d, newcomers=%d, pokes=%d, extra heal=%d", n.pedestal_leader, n.newcomer_count, pokes, healed);
    Log(kOwner, line);
}
struct MoundPin {
    int group, choice, save_slot;
    const char* tag;
    std::uint64_t uid;
    void* piece; void* grid;
    int minx, maxx, miny, maxy;
    int generation;
    long long cat;
    bool resolved;
};
constexpr int kMoundPinCount = 4;
MoundPin g_mound_pins[kMoundPinCount] = {{17, 3, 23, "Pillow"}, {13, 2, 21, "Doghouse"}, {12, 1, 19, "Trench"}, {23, 2, 12, "Roomba"}};
long long g_mound_pin_held[64] = {};
int g_mound_pin_held_count = 0;
ULONGLONG g_mound_pin_refresh = 0;
std::uint64_t g_mound_pin_logged[kMoundPinCount] = {};
bool MoundTrenchAccepts(const char* data);
const char* const kMoundSicknessDisorders[] = {"BirdFlu", "CommonCold", "Covid", "Ebola", "FelineAids", "Flu", "Pox",
                                               "Rabies", "Toxoplasmosis", "REATFever", "ReAbandonedStarsick"};

void MoundPinFlag(char* out, const MoundPin& pin, const char* kind, int generation, long long cat) {
    wsprintfA(out, "REAT%s%s_%I64u_%d_%I64d", pin.tag, kind, pin.uid, generation, cat);
}
bool MoundPinReady() {
    return g_bond_piece_cell && g_moon_installed && g_house_breed_roll && (g_bond_remove_injury || g_house_class.remove_injury) &&
           g_string_assign;
}
bool MoundPinCatCell(const char* cat, void* grid, int* cell) {
    void* cat_transform = nullptr; void* grid_transform = nullptr;
    double x = 0, y = 0, rx = 0, ry = 0;
    if (!cat || !grid || !ReadAt(cat, 0x40, &cat_transform) || !cat_transform || !ReadAt(cat_transform, 0x80, &x) ||
        !ReadAt(cat_transform, 0x88, &y) || !ReadAt(grid, 0x38, &grid_transform) || !grid_transform ||
        !ReadAt(grid_transform, 0x80, &rx) || !ReadAt(grid_transform, 0x88, &ry)) return false;
    cell[0] = static_cast<int>(std::floor(x + 0.5 - rx));
    cell[1] = static_cast<int>(std::floor(y - ry));
    return true;
}
bool MoundPinOver(const MoundPin& pin, const char* cat) {
    int cell[2] = {};
    return pin.piece && MoundPinCatCell(cat, pin.grid, cell) && cell[0] >= pin.minx && cell[0] <= pin.maxx &&
           cell[1] >= pin.miny - 1 && cell[1] <= pin.maxy + 1;
}
void MoundPinRefresh(MoundPin& pin, void* house) {
    const auto reward = MoundRewardAt(pin.group, pin.choice);
    const auto active = MoundEffectArea(pin.save_slot);
    const std::uint64_t uid = active.choice == pin.choice && !active.consumed ? active.item_uid : 0;
    if (uid != pin.uid) { pin = MoundPin{pin.group, pin.choice, pin.save_slot, pin.tag}; pin.uid = uid; }
    pin.piece = pin.grid = nullptr;
    void* const* pieces = nullptr; int count = 0;
    if (!uid || !house || !reward.item_id || !HouseRoomComponents(house, kFurniturePieceType, &pieces, &count)) return;
    for (int i = 0; i < count; ++i) {
        void* grid = nullptr; const char* record = nullptr; std::uint64_t piece_uid = 0; const unsigned char* shape = nullptr;
        if (!HouseLawFurnitureMatches(static_cast<const char*>(pieces[i]), reward.item_id, &grid) ||
            !ReadAt(pieces[i], kPieceDataOffset, &record) || !record || !ReadAt(record, 0, &piece_uid) || piece_uid != uid ||
            !ReadAt(pieces[i], kPieceShapeOffset, &shape) || !IsReadableAddress(shape, kPieceShapeSize * kPieceShapeSize)) continue;
        int lx0 = kPieceShapeSize, lx1 = -1, ly0 = kPieceShapeSize, ly1 = -1;
        for (int y = 0; y < kPieceShapeSize; ++y) for (int x = 0; x < kPieceShapeSize; ++x) if (shape[y * kPieceShapeSize + x]) {
            lx0 = x < lx0 ? x : lx0; lx1 = x > lx1 ? x : lx1; ly0 = y < ly0 ? y : ly0; ly1 = y > ly1 ? y : ly1;
        }
        if (lx1 < 0) continue;
        int a[2] = {}, b[2] = {};
        g_bond_piece_cell(pieces[i], a, static_cast<std::uint32_t>(lx0) | (static_cast<std::uint64_t>(ly0) << 32), grid);
        g_bond_piece_cell(pieces[i], b, static_cast<std::uint32_t>(lx1) | (static_cast<std::uint64_t>(ly1) << 32), grid);
        pin.piece = pieces[i]; pin.grid = grid;
        pin.minx = (std::min)(a[0], b[0]); pin.maxx = (std::max)(a[0], b[0]);
        pin.miny = (std::min)(a[1], b[1]); pin.maxy = (std::max)(a[1], b[1]);
        break;
    }
    if (pin.resolved) return;
    pin.resolved = true;
    char flag[160];
    pin.generation = 0;
    for (;;) { MoundPinFlag(flag, pin, "Gen", pin.generation + 1, 0); if (!SaveHasFlag(flag)) break; ++pin.generation; }
    pin.cat = 0;
    void* const* cats = nullptr; int cat_count = 0;
    if (!pin.generation || !HouseRoomComponents(house, kHouseCatComponentType, &cats, &cat_count)) return;
    for (int i = 0; i < cat_count && !pin.cat; ++i) {
        long long id = 0;
        if (cats[i] && ReadAt(cats[i], kHouseCatIdOffset, &id) && id > 0) {
            MoundPinFlag(flag, pin, "Cat", pin.generation, id);
            if (SaveHasFlag(flag)) pin.cat = id;
        }
    }
}
void MoundPinBind(MoundPin& pin, long long cat) {
    char flag[160];
    ++pin.generation;
    MoundPinFlag(flag, pin, "Gen", pin.generation, 0); SaveSetFlag(flag);
    if (cat > 0) { MoundPinFlag(flag, pin, "Cat", pin.generation, cat); SaveSetFlag(flag); }
    pin.cat = cat;
}
bool MoundCatAtHomeNow(long long id) {
    void* house = g_radio.house;
    void* const* cats = nullptr;
    int count = 0;
    if (!house || !id || !HouseRoomComponents(house, kHouseCatComponentType, &cats, &count)) return false;
    for (int k = 0; k < count; ++k) {
        const char* cat = static_cast<const char*>(cats[k]);
        long long found = 0;
        if (cat && IsReadableAddress(cat, kHouseCatHolderOffset + 8) && !cat[kComponentDying] && cat[kHouseCatHomeOffset] &&
            ReadAt(cat, kHouseCatIdOffset, &found) && found == id) {
            return true;
        }
    }
    return false;
}
bool MoundDoghouseAccepts(long long id, const char* data) {
    if (!data || data[kCatDataDeadOffset] || HouseLawIsKitten(data) || !BondsReady()) return false;
    const int i = BondIndex(id);
    if (i < 0) return false;
    for (int j = 0; j < kMaxBondCats; ++j) {
        if (j == i || !g_bonds.cats[j].used || g_bonds.cats[j].group != g_bonds.cats[i].group) continue;
        const char* other = BondCatData(g_bonds.cats[j].id);
        if (other && !other[kCatDataDeadOffset] && MoundCatAtHomeNow(g_bonds.cats[j].id)) return false;
    }
    return true;
}
void MoundPinHold(const MoundPin& pin, char* cat) {
    int state = 0;
    if (!pin.piece || !cat || cat[kHouseCatHeldOffset] || !ReadAt(cat, kHouseCatStateOffset, &state) || (state != 2 && state != 7)) return;
    int cell[2] = {};
    if (!MoundPinCatCell(cat, pin.grid, cell) || cell[0] < pin.minx || cell[0] > pin.maxx || cell[1] != pin.maxy) {
        void* grid_transform = nullptr; void* cat_transform = nullptr; double rx = 0, ry = 0;
        if (ReadAt(pin.grid, 0x38, &grid_transform) && grid_transform && ReadAt(grid_transform, 0x80, &rx) &&
            ReadAt(grid_transform, 0x88, &ry) && ReadAt(cat, 0x40, &cat_transform) && cat_transform &&
            IsWritableAddress(static_cast<char*>(cat_transform) + 0x80, 2 * sizeof(double))) {
            *reinterpret_cast<double*>(static_cast<char*>(cat_transform) + 0x80) = rx + (pin.minx + pin.maxx) / 2;
            *reinterpret_cast<double*>(static_cast<char*>(cat_transform) + 0x88) = ry + pin.maxy;
        }
    }
    if (IsWritableAddress(cat + kHouseCatTimerOffset, sizeof(double))) {
        *reinterpret_cast<int*>(cat + kHouseCatStateOffset) = 6;
        *reinterpret_cast<double*>(cat + kHouseCatTimerOffset) = 120.0;
    }
}
#include "mound_roomba.inl"
#include "mound_plates_tap.inl"
#include "mound_mount.inl"
double MountBonus(void* grid,int stat){
    double sum=0;
    if(grid)for(const auto& s:g_mount.stands)if(s.grid==grid && s.look.stat==stat)sum+=2.0;
    return sum;
}
#include "mound_items.inl"
void MoundPinTick() {
    void* house = g_radio.house;
    if (!g_setting_enable_wip || !g_mound.valid || !house || !MoundPinReady()) return;
    const ULONGLONG now = GetTickCount64();
    if (now - g_mound_pin_refresh >= 250) {
        g_mound_pin_refresh = now;
        for (int p = 0; p < kMoundPinCount; ++p) MoundPinRefresh(g_mound_pins[p], house);
        for (int p = 0; p < kMoundPinCount; ++p) {
            const auto& pin = g_mound_pins[p];
            if (!pin.piece || pin.uid == g_mound_pin_logged[p]) continue;
            g_mound_pin_logged[p] = pin.uid;
            char line[160];
            _snprintf_s(line, sizeof(line), _TRUNCATE, "mound pin: %s zone uid=%I64u cells x %d..%d y %d..%d", pin.tag, pin.uid,
                        pin.minx, pin.maxx, pin.miny, pin.maxy);
            Log(kOwner, line);
        }
    }
    void* const* cats = nullptr; int count = 0;
    if (!HouseRoomComponents(house, kHouseCatComponentType, &cats, &count)) return;
    long long held_now[64]; int held_count = 0;
    struct ChuteDrag {void* house; char* actor; long long id; std::uint64_t uid; ULONGLONG tick;};
    static ChuteDrag drag{};
    const auto previous=drag;
    drag={};
    auto& chute=g_mound_pins[3];
    if(chute.cat && (!chute.piece || !MoundChuteDay(chute,false)))MoundPinBind(chute,0);
    for (int k = 0; k < count; ++k) {
        char* cat = static_cast<char*>(cats[k]);
        long long id = 0;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] || !ReadAt(cat, kHouseCatIdOffset, &id) || id <= 0) continue;
        if (cat[kHouseCatHeldOffset]) {
            if (held_count < 64) held_now[held_count++] = id;
            if(chute.cat==id)MoundPinBind(chute,0);
            MoundPinRefresh(chute,house);
            if(chute.piece && MoundChuteOver(chute,cat))drag={house,cat,id,chute.uid,now};
            continue;
        }
        bool released = false;
        for (int i = 0; i < g_mound_pin_held_count; ++i) released = released || g_mound_pin_held[i] == id;
        for (int p = 0; p < kMoundPinCount; ++p) {
            auto& pin = g_mound_pins[p];
            if(p==3){
                const bool dropped=released && previous.house==house && previous.actor==cat &&
                    previous.id==id && previous.uid==pin.uid && now-previous.tick<250;
                MoundChuteTick(pin,house,cat,id,dropped);
                continue;
            }
            if (!pin.piece) continue;
            if (released) {
                const bool over = MoundPinOver(pin, cat);
                const char* data = HouseClassData(id);
                if (over && id != pin.cat) {
                    const bool doghouse = pin.group == 13, trench = pin.group == 12;
                    const bool alive = data && !data[kCatDataDeadOffset];
                    const bool stays = alive && (!doghouse || MoundDoghouseAccepts(id, data)) && (!trench || MoundTrenchAccepts(data));
                    char line[128];
                    _snprintf_s(line, sizeof(line), _TRUNCATE, "mound pin: %s drop cat=%lld over=%d accept=%d alive=%d",
                                pin.tag, id, over ? 1 : 0, stays ? 1 : 0, alive ? 1 : 0);
                    Log(kOwner, line);
                    if (stays) {
                        MoundPinBind(pin, id);
                        HouseYardNotice(trench ? "The rookie hides under the trenchcoat." :
                                        doghouse ? "The exile moves into the doghouse." : "The pillow has a new favorite.");
                    } else if (doghouse) {
                        HouseYardNotice("Only an exiled cat will stay in the doghouse.");
                    } else if (trench) {
                        HouseYardNotice("Only a level 1 collarless cat fits under the trenchcoat.");
                    }
                } else if (!over && id == pin.cat) {
                    MoundPinBind(pin, 0);
                    HouseYardNotice(pin.group == 12 ? "The trenchcoat is empty again." :
                                    pin.group == 13 ? "The doghouse is empty again." : "The pillow has no favorite now.");
                }
            }
            if (id == pin.cat) MoundPinHold(pin, cat);
        }
    }
    g_mound_pin_held_count = held_count;
    for (int i = 0; i < held_count; ++i) g_mound_pin_held[i] = held_now[i];
}
long long MoundPinCat(int index) {
    const auto& pin = g_mound_pins[index];
    if (!pin.piece || !pin.cat) return 0;
    const char* data = HouseClassData(pin.cat);
    return data && !data[kCatDataDeadOffset] && !MoundCatAwayForNight(data) ? pin.cat : 0;
}
bool MoundDoghouseOccupied() { return MoundPinCat(1) != 0; }
constexpr int kMoundCatLevelOffset = 0xC30;
bool MoundTrenchAccepts(const char* data) {
    int level = 99;
    return data && !data[kCatDataDeadOffset] && !HouseLawIsKitten(data) && ReadAt(data, kMoundCatLevelOffset, &level) &&
           level <= 1 && IsReadableAddress(data + kCatDataClassStringOffset, 0x20) &&
           StdStringEquals(data + kCatDataClassStringOffset, "Colorless");
}
long long MoundTrenchRookie() {
    const auto& pin = g_mound_pins[2];
    if (!g_mound.valid || !g_radio.house || !pin.piece || !pin.cat || !MoundCatAtHomeNow(pin.cat)) return 0;
    const char* data = HouseClassData(pin.cat);
    return MoundTrenchAccepts(data) && !MoundCatAwayForNight(data) ? pin.cat : 0;
}
void MoundTrenchUsed() { MoundPinBind(g_mound_pins[2], 0); }
bool MoundPinBlocksPair(const void* cat, const void* other, bool breeding) {
    const long long a = BondDataId(cat), b = BondDataId(other);
    const long long favorite = breeding ? 0 : MoundPinCat(0), exile = MoundPinCat(1);
    return (favorite && (a == favorite || b == favorite)) || (exile && (a == exile || b == exile));
}
bool MoundPillowCureOne(char* data) {
    CatInjuryFn remove = g_bond_remove_injury ? g_bond_remove_injury : g_house_class.remove_injury;
    if (!data || !IsReadableAddress(data + kCatDataInjuryCountsOffset, 12 * sizeof(int))) return false;
    int options[16]; int count = 0;
    for (int i = 7; i < 12; ++i) { int n = 0; if (ReadAt(data, kCatDataInjuryCountsOffset + i * static_cast<int>(sizeof(int)), &n) && n > 0) options[count++] = i; }
    for (int s = 0; s < kCatDataDisorderSlotCount; ++s) {
        char* slot = data + kCatDataDisorderSlotsOffset + s * kCatDataPassiveSlotSize;
        for (const char* sick : kMoundSicknessDisorders) if (StdStringEquals(slot, sick)) { options[count++] = 100 + s; break; }
    }
    if (!count) return false;
    const int pick = options[BondRoll(count)];
    if (pick >= 100) {
        char* slot = data + kCatDataDisorderSlotsOffset + (pick - 100) * kCatDataPassiveSlotSize;
        if (!IsWritableAddress(slot, kCatDataPassiveSlotSize)) return false;
        g_string_assign(slot, "None", 4);
        *reinterpret_cast<int*>(slot + 0x20) = 1;
        return true;
    }
    int before = 0, after = 0;
    ReadAt(data, kCatDataInjuryCountsOffset + pick * static_cast<int>(sizeof(int)), &before);
    GameString injury{};
    if (!remove || !InitGameString(&injury, kHouseInjuryNames[pick])) return false;
    remove(data, &injury);
    return ReadAt(data, kCatDataInjuryCountsOffset + pick * static_cast<int>(sizeof(int)), &after) && after < before;
}
void MoundPinsNightFinish() {
    int cured = 0, jealous = 0, disorders = 0;
    const long long favorite = MoundPinCat(0);
    if (favorite) {
        char* data = HouseClassData(favorite);
        if (BondRoll(2) == 0 && MoundPillowCureOne(data)) ++cured;
        void* room = HouseClassRoomOf(favorite);
        const int f = BondIndex(favorite);
        for (int j = 0; room && f >= 0 && BondsReady() && j < kMaxBondCats; ++j) {
            if (j == f || !g_bonds.cats[j].used || HouseClassRoomOf(g_bonds.cats[j].id) != room) continue;
            const char* other = BondCatData(g_bonds.cats[j].id);
            if (!other || other[kCatDataDeadOffset]) continue;
            BondAdd(j, f, -3.0f);
            ++jealous;
        }
        if (jealous) CatBondsSave();
    }
    const long long exile = MoundPinCat(1);
    if (exile && BondRoll(4) == 0) {
        char* data = HouseClassData(exile);
        const char* disorder = data ? MoundPickNewDisorder(data) : nullptr;
        if (disorder && HouseLawAddDisorder(data, disorder, false)) ++disorders;
    }
    if (favorite || exile) {
        char line[140];
        wsprintfA(line, "mound pins: pillow %I64d cured=%d jealous=%d, doghouse %I64d disorders=%d", favorite, cured, jealous, exile, disorders);
        Log(kOwner, line);
    }
}

int MoundHomeCatIds(void* house, long long* ids, int cap);
bool MoundNightListHas(const long long* list, int count, long long id) {
    for (int i = 0; i < count; ++i) if (list[i] == id) return true;
    return false;
}
double MoundFoodShare(double amount, const void* data) {
    auto& n = g_mound_easy.night;
    if (!n.active || !data || !(amount > 0 && amount <= 500000)) return amount;
    const long long id = BondDataId(data);
    double share = 1.0;
    if (n.lockbox) share *= 0.5;
    if (MoundNightListHas(n.slop_cats, n.slop_count, id)) share *= 0.5;
    const double extra = n.plentiful && MoundNightListHas(n.prepper_cats, n.prepper_count, id) ? 1.0 : 0.0;
    if (share == 1.0) return amount + extra;
    n.food_owed += amount * share;
    const int due = static_cast<int>(std::ceil(n.food_owed - 1e-9));
    const int charge = due > n.food_charged ? due - n.food_charged : 0;
    n.food_charged += charge;
    return static_cast<double>(charge) + extra;
}
bool MoundLockboxStarving(double requirement, const void* house_cat, const char* data, bool forced_short) {
    const auto& n = g_mound_easy.night;
    if (!n.active || !n.lockbox || !data || !house_cat) return false;
    if (MoundNightListHas(n.prepper_cats, n.prepper_count, BondDataId(data))) return false;
    const int need = static_cast<int>(std::round(requirement));
    if (need <= 0) return false;
    if (forced_short) return true;
    void* room = nullptr;
    if (!ReadAt(house_cat, kHouseCatHolderOffset, &room) || !room) return true;
    const int* food = SoapHouseFoodPtr();
    int room_food = 0;
    if (food && *food >= need) return false;
    return !(ReadAt(room, 0x78, &room_food) && room_food >= need);
}
void MoundBleachNightFinish() {
    const auto& n = g_mound_easy.night;
    if (!n.bleach) return;
    int cured = 0;
    for (int i = 0; i < n.home_count; ++i) {
        char* data = HouseClassData(n.home[i]);
        if (data && !data[kCatDataDeadOffset] && BondRoll(2) == 0 && MoundPillowCureOne(data)) ++cured;
    }
    if (cured) { char line[80]; wsprintfA(line, "mound bleach drum: cured %d sicknesses", cured); Log(kOwner, line); }
}
int MoundBleachBurnStrays(void* house, const long long* before, int before_count) {
    if (!g_house_class.add_injury) return 0;
    static long long after[kRoomResidentLimit];
    const int after_count = MoundHomeCatIds(house, after, kRoomResidentLimit);
    int burned = 0;
    for (int i = 0; i < after_count; ++i) {
        if (MoundNightListHas(before, before_count, after[i])) continue;
        char* data = HouseClassData(after[i]);
        GameString injury{};
        if (!data || data[kCatDataDeadOffset] || !InitGameString(&injury, kHouseInjuryNames[7])) continue;
        g_house_class.add_injury(data, &injury);
        ++burned;
    }
    return burned;
}

bool MoundUrnSleeper(long long id) {
    for (int i = 0; i < g_mound_urn_count; ++i) if (g_mound_urn_cats[i] == id) return true;
    return false;
}
void MoundUrnCatDied(long long id, const char* dead, long long mom, long long dad) {
    if (!dead || !g_mound_urn_count || !BondsReady() || !MoundPlacedNow(19, 2)) return;
    auto kin = [&](long long other) {
        const int o = BondIndex(other);
        return other == mom || other == dad ||
               (o >= 0 && (g_bonds.cats[o].mom == id || g_bonds.cats[o].dad == id));
    };
    bool linked = MoundUrnSleeper(id);
    for (int i = 0; i < g_mound_urn_count && !linked; ++i) linked = kin(g_mound_urn_cats[i]);
    if (!linked) return;
    long long heir = 0;
    for (int pass = 0; pass < 2 && !heir; ++pass) {
        int seen = 0;
        for (int i = 0; i < g_mound_urn_count; ++i) {
            const long long other = g_mound_urn_cats[i];
            const char* data = other != id ? HouseClassData(other) : nullptr;
            if (!data || data[kCatDataDeadOffset] || (pass == 0 && !kin(other))) continue;
            if (SoapRoll(++seen) == 0) heir = other;
        }
    }
    char* cat = heir ? HouseClassData(heir) : nullptr;
    if (!cat) return;
    char picks[kInheritedSlots + 2][64] = {};
    bool passive[kInheritedSlots + 2] = {};
    int count = 0;
    for (int k = 0; k < kInheritedSlots; ++k) {
        if (StdStringReadValue(dead + kAbilityArrayOffset + k * kAbilityArrayStride, picks[count], 64) &&
            picks[count][0] && !TextEquals(picks[count], "None")) passive[count++] = false;
    }
    for (int k = 0; k < 2; ++k) {
        if (StdStringReadValue(dead + kPassiveArrayOffset + k * kPassiveArrayStride, picks[count], 64) &&
            picks[count][0] && !TextEquals(picks[count], "None")) passive[count++] = true;
    }
    char learned[64] = "";
    const int first = count ? static_cast<int>(SoapRoll(count)) : 0;
    for (int k = 0; k < count && !learned[0]; ++k) {
        const int i = (first + k) % count;
        if (passive[i] ? SoapTeachPassive(cat, picks[i], 0, 2) : SoapTeachAbility(cat, picks[i])) lstrcpynA(learned, picks[i], sizeof(learned));
    }
    char disorders[kCatDataDisorderSlotCount][kIdBufSize];
    const int disorder_count = HouseLawReadDisorders(dead, disorders);
    bool caught = false;
    const int start = disorder_count ? static_cast<int>(SoapRoll(disorder_count)) : 0;
    for (int k = 0; k < disorder_count && !caught; ++k) caught = HouseLawAddDisorder(cat, disorders[(start + k) % disorder_count], false);
    long long grudge = -1;
    const bool hates = ReadAt(dead, kBondHatesOffset, &grudge) && grudge > 0 && grudge != heir;
    if (hates) SoapSetHates(cat, grudge, 0.9);
    char line[200];
    wsprintfA(line, "mound ashes urn: %I64d inherited %s, %s, %s from %I64d", heir, learned[0] ? learned : "no trick",
              caught ? "a disorder" : "no disorder", hates ? "a rival" : "no rival", id);
    Log(kOwner, line);
}
struct MoundStickyOdds { double fight, kittens, poop; };
MoundStickyOdds MoundStickyToday() {
    static const double steps[5] = {0.0, 0.5, 1.0, 2.0, 3.0};
    if (!MoundPlacedNow(14, 2)) return {1.0, 1.0, 1.0};
    const long long day = SoapCurrentDay();
    const std::uint64_t uid = MoundEffectArea(22).item_uid;
    if (day < 0 || !uid) return {1.0, 1.0, 1.0};
    std::uint64_t h = 14695981039346656037ull ^ uid;
    h = (h ^ static_cast<std::uint64_t>(day)) * 1099511628211ull;
    auto next = [&h]() { h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ull; h ^= h >> 33; return h; };
    MoundStickyOdds odds;
    odds.fight = steps[next() % 5];
    odds.kittens = steps[next() % 5];
    odds.poop = steps[next() % 5];
    return odds;
}
double MoundStickyFightFactor() { return MoundStickyToday().fight; }
double MoundStickyKittenFactor() { return MoundStickyToday().kittens; }
int MoundStickyPoopTimes() {
    const double f = MoundStickyToday().poop;
    int times = static_cast<int>(f);
    if (f - times > 0.0 && BondRoll(2) == 0) ++times;
    return times;
}
void MoundStickyNotice() {
    static long long shown_day = -1;
    if (!MoundPlacedNow(14, 2)) return;
    const long long day = SoapCurrentDay();
    if (day < 0 || day == shown_day) return;
    shown_day = day;
    const auto odds = MoundStickyToday();
    auto text = [](double v) { return v == 0.0 ? "x0" : v == 0.5 ? "x0.5" : v == 1.0 ? "x1" : v == 2.0 ? "x2" : "x3"; };
    char line[160];
    wsprintfA(line, "Sticky note: fights %s, kittens %s, poop %s today.", text(odds.fight), text(odds.kittens), text(odds.poop));
    HouseYardNotice(line);
    Log(kOwner, line);
}

bool MoundRingHas(long long id) {
    const auto& n=g_mound_easy.night;
    if (!n.active || id<=0) return false;
    for (int i=0;i<n.ring_count;++i) if (n.ring_cats[i]==id) return true;
    return false;
}
bool MoundRingPair(const void* cat, const void* other) {
    return cat && other && MoundRingHas(BondDataId(cat)) && MoundRingHas(BondDataId(other));
}
bool MoundRingSparesLoser(const void* cat) { return cat && MoundRingHas(BondDataId(cat)); }
double MoundRingFightUrge(double urge) {
    return g_mound_ring_comfort ? g_mound_fight_factor*urge + (g_mound_fight_factor-1.0)*(*g_mound_ring_comfort) : urge;
}
void MoundRingNightWin(std::uint64_t winner, std::uint64_t loser) {
    auto& n=g_mound_easy.night;
    if (!MoundRingHas(static_cast<long long>(winner)) || n.ring_win_count>=128) return;
    n.ring_wins[n.ring_win_count++]={static_cast<long long>(winner),static_cast<long long>(loser)};
}
constexpr std::uint32_t kMoundRingAddStatsRva = 0xC7A70;
constexpr unsigned char kExpectedMoundRingAddStats[] = {0x48,0x8B,0xC4,0x48,0x89,0x58,0x08,0x57,0x48,0x83,0xEC,0x70};
using MoundRingAddStatsFn = void(__fastcall*)(void*, const int*);
MoundRingAddStatsFn MoundRingAddStats() {
    static MoundRingAddStatsFn fn=nullptr;
    static bool tried=false;
    if (!tried && g_game_base) {
        tried=true;
        if (PrologueMatches(g_game_base,kMoundRingAddStatsRva,kExpectedMoundRingAddStats,sizeof(kExpectedMoundRingAddStats)))
            fn=reinterpret_cast<MoundRingAddStatsFn>(g_game_base+kMoundRingAddStatsRva);
    }
    return fn;
}
void MoundRingRewards(int* forgiven, int* raised) {
    const auto& n=g_mound_easy.night;
    for (int i=0;i<n.ring_win_count;++i) {
        const long long id=n.ring_wins[i].winner;
        char* data=HouseClassData(id);
        if (!data || data[kCatDataDeadOffset]) continue;
        long long hated=-1;
        if (ReadAt(data,kBondHatesOffset,&hated) && hated>0) {
            SoapSetHates(data,-1,0.0);
            const int me=BondIndex(id), grudge=BondIndex(hated);
            if (BondsReady() && me>=0 && grudge>=0 && g_bonds.bond[me][grudge]!=kNoBond && g_bonds.bond[me][grudge]<0.0f)
                BondAdd(me,grudge,-g_bonds.bond[me][grudge]);
            ++*forgiven;
        }
        const MoundRingAddStatsFn add=MoundRingAddStats();
        if (add && BondRoll(2)==0) {
            int delta[7]={};
            delta[BondRoll(7)]=1;
            add(data,delta); ++*raised;
        }
    }
}
void MoundEasyNightFinish() {
    auto& night=g_mound_easy.night;
    int healed=0,disorders=0,paid=0,injured=0,learned=0;
    if (night.salts) for (int i=0;i<night.home_count;++i) {
        char* data=HouseClassData(night.home[i]);
        if (!data || data[kCatDataDeadOffset]) continue;
        const char* disorder=MoundPickNewDisorder(data);
        if (disorder && MoundHealPhysicalInjury(data)) {
            ++healed;
            if (HouseLawAddDisorder(data,disorder,true)) ++disorders;
        }
    }
    for (int i=0;i<night.worker_count;++i) {
        char* data=HouseClassData(night.workers[i]);
        int* coins=HouseCoins();
        if (!data || data[kCatDataDeadOffset] || !coins || *coins>INT_MAX-3 || !SoapAddCoins(3)) continue;
        ++paid;
        if (BondRoll(10)==0 && g_house_class.add_injury) {
            GameString injury{};
            if (InitGameString(&injury,kHouseInjuryNames[BondRoll(7)])) {
                g_house_class.add_injury(data,&injury); ++injured;
            }
        }
    }
    char* student=night.student>0 ? HouseClassData(night.student) : nullptr;
    if (student && !student[kCatDataDeadOffset] && MoundTeachRandomBonus(student)) {
        learned=1;
        if (BondRoll(2)==0) {
            const char* disorder=MoundPickNewDisorder(student);
            if (disorder && HouseLawAddDisorder(student,disorder,true)) ++disorders;
        }
    }
    if (night.guard_veteran && night.guard_student>0 && !MoundRestNight() && SoapCurrentDay()>night.day &&
        MoundGuardCatStillPresent(night.guard_teacher,true) && MoundGuardCatStillPresent(night.guard_student,false)) {
        char flag[128];
        wsprintfA(flag,"REATGuard_%I64u_%I64d",MoundEffectArea(19).item_uid,night.day);
        if (!SaveHasFlag(flag)) {
            char* pupil=HouseClassData(night.guard_student);
            if (BondRoll(2)==0 && MoundTeachGuardTrick(pupil)) ++learned;
            SaveSetFlag(flag);
        }
    }
    int rested=0;
    for (int i=0;i<night.patient_count;++i) {
        char* data=HouseClassData(night.patients[i]);
        if (!data || data[kCatDataDeadOffset] || MoundCatAwayForNight(data) || !MoundHasPhysicalInjury(data)) continue;
        if (night.second[i]) { if (MoundHealPhysicalInjury(data)) ++rested; }
        else {
            char flag[128]; MoundDripFlag(flag,night.drip_uid,night.patients[i],night.day);
            SaveSetFlag(flag);
        }
    }
    if (rested) { char line[96]; wsprintfA(line,"mound drip: physical injuries healed=%d",rested); Log(kOwner,line); }
    if(g_mound_policy.bell_uid && g_mound_policy.phase>0){
        char flag[128];MoundBellFlag(flag,g_mound_policy.bell_uid,g_mound_policy.day,g_mound_policy.phase);
        if(!SaveHasFlag(flag)){
            if(MoundRestNight() && BondsReady()){
                for(int i=0;i<night.home_count;++i) for(int j=i+1;j<night.home_count;++j){
                    char* a=HouseClassData(night.home[i]);char* b=HouseClassData(night.home[j]);
                    if(!a || !b || a[kCatDataDeadOffset] || b[kCatDataDeadOffset])continue;
                    void* room=HouseClassRoomOf(night.home[i]);
                    if(room && room==HouseClassRoomOf(night.home[j])){
                        const int ai=BondIndex(night.home[i]),bi=BondIndex(night.home[j]);
                        if(ai>=0 && bi>=0)BondAdd(ai,bi,2.0f);
                    }
                }
            }
            SaveSetFlag(flag);
        }
    }
    if(night.active && night.day>=0) {
        char flag[128];
        if(night.booth_uid && night.booth_coins>0) {
            wsprintfA(flag,"REATBooth_%I64u_%I64d",night.booth_uid,night.day);
            int* coins=HouseCoins();
            if(!SaveHasFlag(flag) && coins && *coins<=INT_MAX-night.booth_coins && SoapAddCoins(night.booth_coins)) SaveSetFlag(flag);
        }
        if(night.porch && !MoundRestNight()) {
            wsprintfA(flag,"REATPorch_%I64u_%I64d",night.porch_uid,night.day);
            int* food=SoapHouseFoodPtr(); int* coins=HouseCoins();
            if(!SaveHasFlag(flag) && food && *food>=2 && coins && *coins<=INT_MAX-3) {
                SaveSetFlag(flag); *food-=2;
                if(BondRoll(2)==0) {
                    if(BondRoll(2)==0) SoapAddCoins(3); else { const char* gift=MoundLowTrinket(); if(!gift || !HouseClassGiveItem(gift)) SoapAddCoins(3); }
                }
            }
        }
    }
    MoundPedestalNightFinish();
    MoundPinsNightFinish();
    MoundBleachNightFinish();
    int ring_forgiven=0,ring_raised=0;
    MoundRingRewards(&ring_forgiven,&ring_raised);
    if (night.ring_win_count) {
        if (ring_forgiven && BondsReady()) CatBondsSave();
        char ring_line[120];
        wsprintfA(ring_line,"mound fight ring: wins=%d grudges cleared=%d stats raised=%d",night.ring_win_count,ring_forgiven,ring_raised);
        Log(kOwner,ring_line);
    }
    night={};
    if (healed || paid || learned) {
        char line[160];
        wsprintfA(line,"mound easy: physical injuries healed=%d disorders=%d workers paid=%d work injuries=%d learned=%d",
                  healed,disorders,paid,injured,learned);
        Log(kOwner,line);
    }
}
int MoundHomeCatIds(void* house, long long* ids, int cap) {
    void* const* cats = nullptr; int n = 0, out = 0;
    if (!HouseRoomComponents(house, kHouseCatComponentType, &cats, &n)) return -1;
    for (int i = 0; i < n && out < cap; ++i) {
        long long id = 0;
        if (cats[i] && ReadAt(cats[i], kHouseCatIdOffset, &id) && id > 0) ids[out++] = id;
    }
    return out;
}
int MoundCabanaEvictStrays(void* house, void* cabana, const long long* before, int before_count) {
    if (!cabana || before_count < 0 || !g_house_rooms.ready || !g_house_rooms.add || !HouseRoomSnapshot(house)) return 0;
    int from = -1;
    for (int i = 0; i < g_house_rooms.room_count; ++i) if (g_house_rooms.rooms[i].grid == cabana) from = i;
    void* const* cats = nullptr; int n = 0, moved = 0;
    if (from < 0 || !HouseRoomComponents(house, kHouseCatComponentType, &cats, &n)) return 0;
    for (int i = 0; i < n; ++i) {
        char* cat = static_cast<char*>(cats[i]);
        long long id = 0; void* holder = nullptr;
        if (!cat || !IsReadableAddress(cat, kHouseCatHolderOffset + 8) || cat[kComponentDying] ||
            !cat[kHouseCatHomeOffset] || !ReadAt(cat, kHouseCatIdOffset, &id) || id <= 0 ||
            !ReadAt(cat, kHouseCatHolderOffset, &holder) || holder != cabana) continue;
        bool known = false;
        for (int j = 0; j < before_count; ++j) if (before[j] == id) known = true;
        if (known) continue;
        int to = -1;
        for (int r = 0; r < g_house_rooms.room_count; ++r) {
            if (r == from || IsYardRoomKey(g_house_rooms.rooms[r].key)) continue;
            if (to < 0 || g_house_rooms.rooms[r].occupants < g_house_rooms.rooms[to].occupants) to = r;
        }
        if (to >= 0 && RoomTransfer(cat, g_house_rooms.rooms[from], g_house_rooms.rooms[to], id, true)) {
            ++g_house_rooms.rooms[to].occupants; --g_house_rooms.rooms[from].occupants; ++moved;
        }
    }
    return moved;
}
#include "mound_foster.inl"
void MoundGenerateStrays(void* house, GenerateStraysFn original) {
    if(!original) return;
    const int previous=g_bunker_stray_count;
    if(MoundAreaGrid(house,6,2)) g_bunker_stray_count=2;
    else if(MoundAreaGrid(house,6,3)) g_bunker_stray_count=0;
    long long before[kRoomResidentLimit];
    void* cabana=MoundAreaGrid(house,7,2);
    const bool bleach=MoundAreaGrid(house,22,2)!=nullptr;
    const bool clinic=MoundAreaGrid(house,23,1)!=nullptr;
    int before_count=(cabana || bleach || clinic) ? MoundHomeCatIds(house,before,kRoomResidentLimit) : -1;
    const int old_room=g_clinic_quota_room, old_expected=g_clinic_expected;
    g_clinic_expected=0;
    g_clinic_quota_room=clinic && MoundFosterMorning(house,before,before_count) ? kRoomResidentLimit-before_count : 0;
    original(house);
    const int expected=g_clinic_expected;
    g_clinic_quota_room=old_room;
    g_clinic_expected=old_expected;
    g_bunker_stray_count=previous;
    if (expected>0) {
        const auto foster=MoundFosterArrival(house,before,before_count,expected);
        if (foster) before[before_count++]=foster;
        else Log(kOwner,"clinic: could not verify a new kitten in the native stray roster");
    }
    int MoundBleachBurnStrays(void* house, const long long* before, int before_count);
    if(bleach && before_count>=0){
        const int burned=MoundBleachBurnStrays(house,before,before_count);
        if(burned){char line[80];wsprintfA(line,"mound bleach drum: %d stray(s) arrived burned",burned);Log(kOwner,line);}
    }
    if(cabana && before_count>=0){
        const int moved=MoundCabanaEvictStrays(house,cabana,before,before_count);
        if(moved){char line[96];wsprintfA(line,"mound cabana: moved %d arriving stray(s) out of the Cabana room",moved);Log(kOwner,line);}
    }
    MoundOrderDeliver(house);
}
bool MoundGearReady(const char* id);
bool LabReady(){return MoundFloodReady() && g_house_soap.set_passive && g_string_assign && g_game_string_destroy;}
bool MoundEasyRewardReady(int group,int choice) {
    if(group==4 && choice==1)return LabReady();
    if(group==2 && choice==1)return TapReady();
    if(group==18 && choice==2)return MountReady();
    if(KitReward(group,choice))return LastItemReady(KitKind(group,choice));
    if(group==21 && choice==2)return PlateReady();
    const auto gear=MoundRewardAt(group,choice);
    if(gear.kind==MoundRewardKind::Gear)return MoundGearReady(gear.item_id);
    if((group==8 && choice==1) || (group==9 && (choice==1 || choice==2)))return MoundAgingRewardReady();
    if(group==8)return choice==2 && g_house_class.original_comfort && g_house_breed_roll;
    if(group==5 && choice==1)return HouseLawMeatworldReady() && g_mound_room_effects && g_mound_add_stat;
    if(group==3 && choice==3)return HouseLawDesertReady() && g_house_fight_roll && g_house_breed_roll && g_mound_room_effects && g_mound_add_stat;
    if(group==6) return (choice==1 && MoundOrderReady()) ||
                        ((choice==2 || choice==3) && HouseLawBunkerReady() && HouseLawDesertReady());
    if(group==17 && choice==2)return MoundBreedingRewardReady() && MoundReadFatherHistory(false);
    if((group==10 && choice==1) || (group==15 && choice==1) || (group==16 && (choice==2 || choice==3)) || (group==17 && (choice==1 || choice==2)))return MoundBreedingRewardReady();
    if(group==23) return (choice==1 && MoundFosterReady()) || (choice==2 && MoundRoombaReady());
    if(group>=10) {
        if(group==10) return (choice==2 && g_house_rooms.ready) ||
                             (choice==3 && g_moon_installed && CatBondsWanted());
        if(group==18) return g_core_is_kitten && ((choice==1 && g_law_remove_house_corpse) || (choice==3 && g_house_class.original_accepts));
        if(group==19) return (choice==3 && MoundIncineratorReady()) ||
                             (choice==2 && CatBondsWanted() && g_house_soap.set_ability && g_house_soap.set_passive && g_game_string_destroy);
        if(group==11) return (choice==1 && MoundFloodReady()) ||
                             choice==2 && HouseLawMoonReady() && g_original_cat_fight_want && g_original_cat_house_text_context && MoundRingAddStats();
        if(group==12) return (choice==1 && MoundPinReady() && MoundTrenchReady()) ||
                             (choice==2 && HouseLawDesertReady() && g_house_fight_roll && g_house_breed_roll &&
                             g_house_soap.set_ability && g_house_soap.set_passive && g_game_string_destroy);
        if(group==13) return (choice==3 && HouseLawDesertReady() && g_house_breed_roll && g_house_rooms.ready && g_house_rooms.add) ||
                             (choice==2 && MoundPinReady());
        if(group==17) return choice==3 && MoundPinReady();
        if(group==15) return (choice==2 && MoundCouchReady()) || (choice==3 && MoundMirrorReady());
        if(group==20) return choice==1 || choice==2;
        if(group==21) return choice==1;
        if(group==22) return (choice==1 && MoundLampReady()) ||
                             (choice==2 && g_house_class.add_injury && (g_bond_remove_injury || g_house_class.remove_injury) && g_string_assign);
        if(group==14) return (choice==3 && g_mound_room_effects && g_mound_add_stat) ||
                             (choice==2 && g_moon_installed && g_house_breed_roll && g_house_class.original_poop);
        return false;
    }
    if(group==7) {
        if(choice==1) return HouseLawDesertReady() && g_house_breed_roll;
        if(choice==2) return HouseLawDesertReady() && g_house_fight_roll && g_house_soap.original_generate_strays &&
                             g_house_rooms.ready && g_house_rooms.add;
        return false;
    }
    if (group == 5 && choice == 2) return HouseLawDesertReady() && g_cat_mutations;
    if (group==2 && choice==3) return HouseLawDesertReady() && g_house_breed_roll && g_house_fight_roll &&
        (g_bond_remove_injury || g_house_class.remove_injury);
    if (group==4 && choice==3) return g_house_class.original_accepts && g_law_beanies_reward;
    if (choice!=2) return false;
    if (group==2) return g_mound_room_effects && g_mound_add_stat && g_house_soap.set_passive &&
                         (g_bond_remove_injury || g_house_class.remove_injury);
    if (group==3) return g_house_breed_roll && g_house_class.add_injury;
    if (group==4) return g_house_soap.set_ability && g_house_soap.set_passive && g_game_string_destroy;
    return false;
}
