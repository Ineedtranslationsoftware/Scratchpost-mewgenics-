constexpr std::uint32_t kMoundNativeAgeRva=0xd8090;
constexpr unsigned char kExpectedMoundNativeAge[]={0x48,0x8b,0x15,0x39,0xfb,0x33,0x01,0x48,0x85,0xd2,0x74,0x27,0x48,0x8b,0x05,0x35};
using MoundNativeAgeFn=int(__fastcall*)(const void*);
MoundNativeAgeFn g_mound_native_age=nullptr;
bool g_mound_aging_ready=false;
constexpr int kMoundAgeRecords=1024;
struct MoundAgeRecord {
    long long id;
    int skipped,halves,raw_at_begin;
    bool sleeper,half,adult,night,skip;
};
struct MoundAgingRuntime {
    MoundAgeRecord records[kMoundAgeRecords];
    void* house;
    void* director;
    char campaign_path[MAX_PATH*2];
    void* hoa_grid;
    long long day;
    bool night,hoa,violation;
    ULONGLONG tick;
    unsigned eviction;
};
MoundAgingRuntime g_mound_aging={};

bool MoundAgeEnsureCampaign(){
    void* director=PostCreatorDirector();char path[MAX_PATH*2];
    if(!director || !RoomSettingsPath(director,path))return false;
    auto& s=g_mound_aging;
    if(s.director!=director || lstrcmpiA(s.campaign_path,path)!=0){
        s={};s.director=director;lstrcpynA(s.campaign_path,path,sizeof(s.campaign_path));
    }
    return true;
}
void MoundAgeFlag(char* out,const char* kind,long long id,long long value){
    wsprintfA(out,"REATAge_%s_%I64d_%I64d",kind,id,value);
}
int MoundAgeReadCounter(const char* kind,long long id){
    char flag[128];int lo=0,hi=1;
    while(hi<1048576){MoundAgeFlag(flag,kind,id,hi);if(!SaveHasFlag(flag))break;lo=hi;hi*=2;}
    while(lo+1<hi){const int mid=lo+(hi-lo)/2;MoundAgeFlag(flag,kind,id,mid);if(SaveHasFlag(flag))lo=mid;else hi=mid;}
    return lo;
}
MoundAgeRecord* MoundAgeRecordOf(long long id){
    if(id<=0)return nullptr;
    MoundAgeRecord* empty=nullptr;
    for(auto& r:g_mound_aging.records){if(r.id==id)return &r;if(!r.id&&!empty)empty=&r;}
    if(!empty) for(int i=0;i<kMoundAgeRecords;++i){
        auto& candidate=g_mound_aging.records[g_mound_aging.eviction++%kMoundAgeRecords];
        if(!candidate.night){candidate={};empty=&candidate;break;}
    }
    if(!empty)return nullptr;
    empty->id=id;empty->skipped=MoundAgeReadCounter("skip",id);empty->halves=MoundAgeReadCounter("half",id);
    return empty;
}
bool MoundAgePauses(const MoundAgeRecord& r);
int MoundEffectiveAge(const void* data,int raw){
    if(!g_setting_enable_wip || !g_mound_aging_ready || !data || raw<0 || !MoundAgeEnsureCampaign())return raw;
    const auto* r=MoundAgeRecordOf(BondDataId(data));
    if(!r)return raw;
    int skipped=r->skipped;
    char done[128];MoundAgeFlag(done,"done",r->id,g_mound_aging.day);
    if(g_mound_aging.night && r->night && raw>r->raw_at_begin &&
       !MoundCatAwayForNight(data) && !SaveHasFlag(done) && MoundAgePauses(*r))++skipped;
    return std::max(0,raw-skipped);
}
int __fastcall Hook_MoundNativeAge(const void* data){
    const int raw=g_mound_native_age?g_mound_native_age(data):100;
    return MoundEffectiveAge(data,raw);
}
bool MoundAgeKitten(const void* data,bool native){
    return native || (g_mound_native_age && Hook_MoundNativeAge(data)<=1);
}
int MoundHousePopulation(void* house){
    void* const* cats=nullptr;int n=0,result=0;
    if(!house || !HouseRoomComponents(house,kHouseCatComponentType,&cats,&n))return -1;
    long long seen[kRoomResidentLimit]={};int count=0;
    for(int i=0;i<n;++i){
        const char* c=static_cast<const char*>(cats[i]);long long id=0;
        if(!c || !IsReadableAddress(c,kHouseCatHolderOffset+8) || c[kComponentDying] ||
           !c[kHouseCatHomeOffset] || !ReadAt(c,kHouseCatIdOffset,&id) || id<=0)continue;
        const char* data=HouseClassData(id);if(!data || data[kCatDataDeadOffset])continue;
        bool duplicate=false;for(int j=0;j<count;++j)if(seen[j]==id)duplicate=true;
        if(!duplicate){++result;if(count<kRoomResidentLimit)seen[count++]=id;}
    }
    return result;
}
bool MoundAgePauses(const MoundAgeRecord& r){
    char saved[128];MoundAgeFlag(saved,"done",r.id,g_mound_aging.day);
    if(SaveHasFlag(saved)){MoundAgeFlag(saved,"pause",r.id,g_mound_aging.day);return SaveHasFlag(saved);}
    if(r.sleeper)return true;
    const int population=g_mound_aging.hoa&&r.adult?MoundHousePopulation(g_mound_aging.house):-1;
    if(population>=0 && population<=12)return true;
    return r.half && (r.halves%2==0);
}
bool MoundAgeSkipNativeStage(const void* data){
    if(!g_mound_aging.night || !data)return false;
    auto* r=MoundAgeRecordOf(BondDataId(data));
    return r && r->night && !MoundCatAwayForNight(data) && MoundAgePauses(*r);
}
bool MoundIsHibernating(const void* data){
    if(!g_mound_aging.night || !data)return false;
    const auto* r=MoundAgeRecordOf(BondDataId(data));return r&&r->night&&r->sleeper;
}
bool MoundWakeMeal(const void* data){
    if(!g_mound_aging.night || !data || MoundIsHibernating(data))return false;
    char flag[128];MoundAgeFlag(flag,"sleep",BondDataId(data),g_mound_aging.day-1);
    return g_mound_aging.day>0&&SaveHasFlag(flag);
}
void MoundAgingBegin(void* house){
    if(!MoundAgeEnsureCampaign())return;
    auto& s=g_mound_aging;s.night=false;s.house=house;s.day=SoapCurrentDay();
    for(auto& r:s.records)r.night=r.sleeper=r.half=r.skip=false;
    if(!g_mound_aging_ready || s.day<0 || !MoundLoad())return;
    void* thermostat=MoundAreaGrid(house,8,1);
    s.hoa=MoundAreaGrid(house,9,1)!=nullptr;
    const bool pendulum=MoundAreaGrid(house,9,2)!=nullptr;
    void* const* cats=nullptr;int n=0;
    if(!HouseRoomComponents(house,kHouseCatComponentType,&cats,&n))return;
    s.night=true;
    for(int i=0;i<n;++i){
        const char* cat=static_cast<const char*>(cats[i]);long long id=0;void* room=nullptr;
        if(!cat || !IsReadableAddress(cat,kHouseCatHolderOffset+8) || cat[kComponentDying] ||
           !cat[kHouseCatHomeOffset] || cat[kHouseCatHeldOffset] ||
           !ReadAt(cat,kHouseCatIdOffset,&id) || id<=0 || SoapIsCatEscaped(id))continue;
        char* data=HouseClassData(id);if(!data || data[kCatDataDeadOffset])continue;
        auto* r=MoundAgeRecordOf(id);if(!r)continue;
        ReadAt(cat,kHouseCatHolderOffset,&room);
        r->night=true;r->sleeper=thermostat && room==thermostat;
        r->half=pendulum;r->raw_at_begin=g_mound_native_age?g_mound_native_age(data):100;
        r->adult=!HouseLawIsKitten(data);
    }
}
void MoundAgingFinish(){
    auto& s=g_mound_aging;if(!s.night)return;
    if(SoapCurrentDay()<=s.day){s.night=false;return;}
    for(auto& r:s.records){
        if(!r.night || (!r.sleeper && !r.half && !s.hoa))continue;
        char flag[128];MoundAgeFlag(flag,"done",r.id,s.day);
        if(SaveHasFlag(flag))continue;
        char* data=HouseClassData(r.id);if(!data || MoundCatAwayForNight(data))continue;
        if(data[kCatDataDeadOffset] && (!g_mound_native_age || g_mound_native_age(data)<=r.raw_at_begin))continue;
        if(MoundAgePauses(r) && r.skipped<1048575){
            MoundAgeFlag(flag,"pause",r.id,s.day);SaveSetFlag(flag);
            MoundAgeFlag(flag,"skip",r.id,++r.skipped);SaveSetFlag(flag);
        }
        if(r.half && !r.sleeper && r.halves<1048575){MoundAgeFlag(flag,"half",r.id,++r.halves);SaveSetFlag(flag);}
        if(r.sleeper){MoundAgeFlag(flag,"sleep",r.id,s.day);SaveSetFlag(flag);}
        MoundAgeFlag(flag,"done",r.id,s.day);SaveSetFlag(flag);
    }
    s.night=false;
}
void MoundAgingReset(){g_mound_aging={};}
double MoundAgingRoomStat(void* grid,int stat){
    return g_setting_enable_wip&&g_mound.valid&&stat==4&&grid&&grid==g_mound_aging.hoa_grid&&g_mound_aging.violation?-9.0:0.0;
}
void MoundAgingTick(){
    if(!MoundAgeEnsureCampaign())return;
    auto& s=g_mound_aging;const auto now=GetTickCount64();
    if(now-s.tick<250)return;s.tick=now;
    void* grid=MoundAreaGrid(g_radio.house,9,1);const int population=grid?MoundHousePopulation(g_radio.house):-1;
    const bool violation=grid && (population<0 || population>12);
    if(grid && violation!=s.violation)HouseYardNotice(violation?"HOA VIOLATION: 13+ living house cats. Normal aging; Appeal -4.":"HOA compliant: adults stop aging; Appeal +5.",nullptr);
    if(grid!=s.hoa_grid || violation!=s.violation){void* old=s.hoa_grid;s.hoa_grid=grid;s.violation=violation;MoundRefreshFort(old);MoundRefreshFort(grid);}
}
bool MoundAgingRewardReady(){return g_mound_aging_ready && g_house_breed_roll && g_house_fight_roll && HouseLawDesertReady() && g_mound_room_effects && g_mound_add_stat;}

void InstallMoundAging(const MewjectorApi& api,std::uintptr_t base){
    if(!g_setting_enable_wip || !g_law_native_is_kitten ||
       !PrologueMatches(base,kMoundNativeAgeRva,kExpectedMoundNativeAge,sizeof(kExpectedMoundNativeAge)) ||
       !HouseLawValidCall(base,kMoundOldAgeKittenReturnRva,kCoreKittenRva))return;
    void* original=nullptr;
    if(api.install_hook(kMoundNativeAgeRva,0,reinterpret_cast<void*>(&Hook_MoundNativeAge),&original,40,kOwner) && original){
        g_mound_native_age=reinterpret_cast<MoundNativeAgeFn>(original);g_mound_aging_ready=true;
        Log(kOwner,"mound aging: shared virtual age, kitten growth, old-age stage and hibernation adapters installed");
    }
}
