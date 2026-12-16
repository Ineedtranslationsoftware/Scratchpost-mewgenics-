bool MoundNativeBreedRoll(void* a,void* b,double comfort,double furniture){return g_house_breed_roll(a,b,comfort);}
using MoundBirthCreateFn=char*(__fastcall*)(void*,long long,long long,const void*);
using MoundMateSelectorFn=void*(__fastcall*)(void*,const void*,void*,void*);
using MoundCatDeathFn=void(__fastcall*)(void*);
MoundMateSelectorFn g_mound_mate_selector=nullptr;
MoundCatDeathFn g_mound_cat_death=nullptr;
bool g_mound_breeding_adapters=false;
extern bool g_law_selection_installed;
thread_local bool g_mound_birth_candidate=false;
bool MoundBirthCandidateActive(){return g_mound_birth_candidate;}
void ReAbandonedHoldBirths(bool hold){
    using Fn=void(*)(int);
    const HMODULE dll=GetModuleHandleA("reabandoned.dll");
    if(const auto fn=dll?reinterpret_cast<Fn>(GetProcAddress(dll,"ReAbandoned_HoldBirths")):nullptr)fn(hold?1:0);
}
void ReAbandonedKittenKept(void* child){
    using Fn=void(*)(void*);
    const HMODULE dll=GetModuleHandleA("reabandoned.dll");
    if(const auto fn=dll?reinterpret_cast<Fn>(GetProcAddress(dll,"ReAbandoned_KittenKept")):nullptr)fn(child);
}
struct MoundBreedCat {
    long long id,lover,selected;
    void* actor;void* room;
    int age,sex;
    bool cage,diffuser,nest,queen_room;
};
struct MoundBreedPair {long long a,b;bool accepted;};
struct MoundBirthPlan {
    long long a,b,mother;int remaining,created;
    bool cage,nest,diffuser,valid;
};
struct MoundBreedingState {
    bool active,amber,drones;
    long long day,queen;
    void* house;void* queen_grid;
    int count,pairs;
    MoundBreedCat cats[256];MoundBreedPair rolls[256];
    MoundBirthPlan plan;
};
MoundBreedingState g_mound_breeding={};
MoundBreedCat* MoundBreedRecord(long long id){
    for(int i=0;i<g_mound_breeding.count;++i)if(g_mound_breeding.cats[i].id==id)return &g_mound_breeding.cats[i];
    return nullptr;
}
void MoundBirthFlag(char* out,const char* kind,long long id,long long day){wsprintfA(out,"REATBirth_%s_%I64d_%I64d",kind,id,day);}
bool LardIsMega(long long id);
bool MoundBreedingEligible(const void* value){
    const char* data=static_cast<const char*>(value);
    const auto* record=data?MoundBreedRecord(BondDataId(data)):nullptr;
    const char* actor=record?static_cast<const char*>(record->actor):nullptr;
    if(!actor || !IsReadableAddress(actor,kHouseCatHeldOffset+1) || actor[kComponentDying] || !actor[kHouseCatHomeOffset] || actor[kHouseCatHeldOffset])return false;
    if(!data || !g_mound_breeding.active || !MoundBreedRecord(BondDataId(data)) || data[kCatDataDeadOffset] ||
       HouseLawIsKitten(data) || MoundCatAwayForNight(data) || MoundBedRestSkipsInteraction(data) ||
       MoundWorkerSkipsBreeding(data) || SoapIsCatEscaped(BondDataId(data)) || LardIsMega(BondDataId(data)))return false;
    double fertility=0;
    if(!ReadAt(data,0xBF0,&fertility) || !std::isfinite(fertility) || fertility<=0)return false;
    std::uint64_t flags=0;
    if(!ReadAt(data,0xBF8,&flags) || (flags&(1ULL<<21)))return false;
    char lock[128];MoundBirthFlag(lock,"lock",BondDataId(data),g_mound_breeding.day);
    return !SaveHasFlag(lock);
}
bool MoundReadFatherHistory(bool seed){
    const void* registry=nullptr;const unsigned char* control=nullptr;const char* entries=nullptr;std::uint64_t capacity=0;
    if(!ReadAt(PostCreatorDirector(),0x598,&registry) || !registry ||
       !ReadAt(registry,0x38,&control) || !ReadAt(registry,0x40,&entries) || !ReadAt(registry,0x50,&capacity) || capacity>262143)return false;
    if(!capacity)return true;
    if(!control || !entries || !IsReadableAddress(control,capacity+1) || !IsReadableAddress(entries,capacity*32))return false;
    if(!seed)return true;
    for(std::uint64_t i=0;i<capacity;++i)if(control[i]<128){
        long long a=0,b=0;ReadAt(entries+i*32,8,&a);ReadAt(entries+i*32,16,&b);
        for(int k=0;k<g_mound_breeding.count;++k){const auto& cat=g_mound_breeding.cats[k];
            if(cat.sex==0 && (cat.id==a || cat.id==b)){char flag[128];MoundBirthFlag(flag,"father",cat.id,0);if(!SaveHasFlag(flag))SaveSetFlag(flag);}
        }
    }
    return true;
}
void MoundBreedingBegin(void* house){
    auto& s=g_mound_breeding;s={};
    if(!g_setting_enable_wip || !g_mound_breeding_adapters || !g_law_selection_installed || !g_mound_room_effects || !house)return;
    s.house=house;s.day=SoapCurrentDay();if(s.day<0)return;
    s.active=true;s.amber=MoundAreaGrid(house,16,3)!=nullptr;s.drones=MoundAreaGrid(house,17,2)!=nullptr;
    void* cage=MoundAreaGrid(house,10,1);void* diffuser=MoundAreaGrid(house,15,1);
    void* nest=MoundAreaGrid(house,16,2);s.queen_grid=MoundAreaGrid(house,17,1);
    static SoapWorld world;if(!SoapGatherWorld(house,world)){s.drones=s.drones && MoundReadFatherHistory(false);return;}
    for(int i=0;i<world.cat_count && s.count<256;++i){
        const auto& cat=world.cats[i];
        if(cat.room_idx<0 || cat.cat[kHouseCatHeldOffset] || SoapIsCatEscaped(cat.id))continue;
        auto& r=s.cats[s.count++];r.id=cat.id;r.actor=cat.cat;r.room=world.rooms[cat.room_idx].grid;
        r.age=cat.age;r.sex=cat.body_sex;ReadAt(cat.data,0xBC8,&r.lover);
        r.cage=cage && r.room==cage;r.diffuser=diffuser && r.room==diffuser;r.nest=nest && r.room==nest;
        r.queen_room=s.queen_grid && r.room==s.queen_grid;
    }
    if(!MoundReadFatherHistory(true))s.drones=false;
    int oldest=-1;
    for(int i=0;i<s.count;++i){auto& r=s.cats[i];
        if(r.queen_room && r.sex==1 && MoundBreedingEligible(HouseClassData(r.id)) &&
           (oldest<0 || r.age>s.cats[oldest].age || (r.age==s.cats[oldest].age && r.id<s.cats[oldest].id)))oldest=i;
    }
    if(oldest>=0)s.queen=s.cats[oldest].id;
}
void MoundBreedingFinish(){g_mound_breeding.active=false;g_mound_breeding.plan={};}
bool MoundBreedingPairBlocked(const void* a,const void* b){
    if(g_mound_policy.depth && g_mound_policy.clinic)return true;
    if(!g_mound_breeding.active)return false;
    if(!MoundBreedingEligible(a) || !MoundBreedingEligible(b))return true;
    const auto* x=MoundBreedRecord(BondDataId(a));const auto* y=MoundBreedRecord(BondDataId(b));
    for(const auto* r:{x,y})if(r && r->queen_room && r->sex==1 && r->id!=g_mound_breeding.queen)return true;
    return false;
}
bool MoundBreedingIgnoresOrientation(const void* a,const void* b){
    if(!g_mound_breeding.active || MoundBreedingPairBlocked(a,b))return false;
    const auto* x=MoundBreedRecord(BondDataId(a));const auto* y=MoundBreedRecord(BondDataId(b));
    return x && y && x->room==y->room && x->diffuser && y->diffuser;
}
bool MoundBreedingAllowSameSex(const void* a,const void* b,bool native){return native || MoundBreedingIgnoresOrientation(a,b);}
bool MoundMutualLovers(const MoundBreedCat* a,const MoundBreedCat* b){
    return a && b && a->id!=b->id && a->lover==b->id && b->lover==a->id;
}
bool MoundBreedingRoll(void* a,void* b,double comfort,double furniture){
    if(MoundBreedingPairBlocked(a,b))return false;
    auto& s=g_mound_breeding;
    const auto* x=MoundBreedRecord(BondDataId(a));const auto* y=MoundBreedRecord(BondDataId(b));
    if(!s.active || !s.amber || !MoundMutualLovers(x,y))return MoundNativeBreedRoll(a,b,comfort,furniture);
    const long long lo=std::min(x->id,y->id),hi=std::max(x->id,y->id);
    for(int i=0;i<s.pairs;++i)if(s.rolls[i].a==lo && s.rolls[i].b==hi)return s.rolls[i].accepted;
    if(s.pairs>=256)return false;
    bool success=false;
    for(int attempt=0;attempt<2 && !success;++attempt)
        success=MoundNativeBreedRoll(a,b,comfort,furniture) && MoundNativeBreedRoll(b,a,comfort,furniture);
    s.rolls[s.pairs++]={lo,hi,success};return success;
}
void* MoundPreferredMate(const void* capture,bool* handled){
    *handled=false;auto& s=g_mound_breeding;
    if(!s.active || !capture)return nullptr;
    const void* current=nullptr;const void* slot=nullptr;
    if(!ReadAt(capture,8,&slot) || !ReadAt(slot,0,&current))return nullptr;
    auto* a=MoundBreedRecord(BondDataId(current));if(!a)return nullptr;
    if(!MoundBreedingEligible(current) || a->selected || (a->queen_room && a->sex==1 && a->id!=s.queen)){
        *handled=true;return nullptr;
    }
    MoundBreedCat* b=nullptr;
    if(s.amber){auto* lover=MoundBreedRecord(a->lover);if(MoundMutualLovers(a,lover))b=lover;}
    if(!b && a->queen_room && a->sex!=1 && s.queen)b=MoundBreedRecord(s.queen);
    if(!b)return nullptr;
    *handled=true;
    if(b->selected || MoundBreedingPairBlocked(current,HouseClassData(b->id)))return nullptr;
    a->selected=b->id;b->selected=a->id;
    return b->actor;
}
bool MoundQueenActive(){const char* queen=HouseClassData(g_mound_breeding.queen);return queen && !queen[kCatDataDeadOffset] && !MoundCatAwayForNight(queen);}
bool MoundBreedingProtectsFight(const void* a,const void* b){
    if(!g_mound_breeding.active)return false;
    const auto* x=MoundBreedRecord(BondDataId(a));const auto* y=MoundBreedRecord(BondDataId(b));
    return (x && (x->diffuser || (x->queen_room && MoundQueenActive()))) ||
           (y && (y->diffuser || (y->queen_room && MoundQueenActive())));
}
void MoundDiffuserSuppressedBrawl(void* a,void* b,bool would_fight){
    if(!would_fight)return;
    const auto* x=MoundBreedRecord(BondDataId(a));const auto* y=MoundBreedRecord(BondDataId(b));
    if(!x || !y || !x->diffuser || !y->diffuser || x->room!=y->room)return;
    long long hate_a=0,hate_b=0;ReadAt(a,0xBD8,&hate_a);ReadAt(b,0xBD8,&hate_b);
    if(hate_a!=BondDataId(b) && hate_b!=BondDataId(a))return;
    char flag[128];
    wsprintfA(flag,"REATFumes_%I64d_%I64d_%I64d",std::min(BondDataId(a),BondDataId(b)),std::max(BondDataId(a),BondDataId(b)),g_mound_breeding.day);
    if(SaveHasFlag(flag))return;
    if(BondRoll(2)==0){char* target=static_cast<char*>(BondRoll(2)?a:b);const char* disorder=MoundPickNewDisorder(target);if(disorder)HouseLawAddDisorder(target,disorder,true);}
    SaveSetFlag(flag);
}
bool MoundBreedingSoapBlocked(const SoapWorld& world,const SoapProposal& p){
    if(!g_mound_breeding.active || p.kind!=kSoapTurfWar)return false;
    for(int i=0;i<p.cat_count && i<11;++i){const auto* r=MoundBreedRecord(world.cats[p.cats[i]].id);
        if(r && (r->diffuser || (r->queen_room && MoundQueenActive())))return true;
    }
    return false;
}
bool MoundDroneFoodFree(const void* data){
    if(!g_mound_breeding.active || !g_mound_breeding.drones || !data)return false;
    int sex=-1;const char* cat=static_cast<const char*>(data);
    return !cat[kCatDataDeadOffset] && ReadAt(data,0x58,&sex) && sex==0;
}
int MoundPlanLitter(int rolled,bool first_day,const void* a,const void* b,const void* furniture=nullptr){
    auto& s=g_mound_breeding;s.plan={};const int native=first_day?1:rolled;
    if(g_mound_policy.depth && g_mound_policy.clinic)return 0;
    if(!s.active)return native;
    if(MoundBreedingPairBlocked(a,b))return 0;
    const auto* x=MoundBreedRecord(BondDataId(a));const auto* y=MoundBreedRecord(BondDataId(b));
    if(!x || !y)return native;
    if(s.amber && MoundMutualLovers(x,y))for(int i=0;i<s.pairs;++i)
        if(s.rolls[i].a==std::min(x->id,y->id) && s.rolls[i].b==std::max(x->id,y->id) && !s.rolls[i].accepted)return 0;
    if(native<=0)return 0;
    const auto* mom=(y->sex==1 && x->sex!=1)?y:x;
    const MoundBreedCat* birth_room=mom;
    if(furniture && g_mound_room_effects){
        if(x->room && g_mound_room_effects(x->room)==furniture)birth_room=x;
        else if(y->room && g_mound_room_effects(y->room)==furniture)birth_room=y;
        else birth_room=nullptr;
    }
    const bool cage=birth_room && birth_room->cage && !MoundHasPhysicalInjury(HouseClassData(mom->id));
    const bool nest=birth_room && birth_room->nest;
    const int count=nest?1:(cage?2:native);
    s.plan={x->id,y->id,mom->id,count,0,cage,nest,birth_room && birth_room->diffuser,true};return count;
}
void MoundCommittedLitter(){
    auto& s=g_mound_breeding;auto& p=s.plan;
    if(!p.valid || p.created<=0)return;
    char* mother=HouseClassData(p.mother);
    if(mother && !mother[kCatDataDeadOffset]){
        if(p.cage){
            for(int n=1;n<=3;++n){char flag[128];MoundBirthFlag(flag,"lock",p.mother,s.day+n);SaveSetFlag(flag);}
            if(g_house_class.add_injury){GameString injury{};if(InitGameString(&injury,kHouseInjuryNames[BondRoll(7)]))g_house_class.add_injury(mother,&injury);}
        }
        if(p.diffuser){const char* disorder=MoundPickNewDisorder(mother);if(disorder)HouseLawAddDisorder(mother,disorder,true);}
    }
    for(long long id:{p.a,p.b}){const auto* r=MoundBreedRecord(id);if(!r || r->sex!=0)continue;
        char first[128];MoundBirthFlag(first,"father",id,0);
        const bool previous=SaveHasFlag(first);SaveSetFlag(first);
        if(s.drones && !previous && g_mound_cat_death){char* father=HouseClassData(id);if(father && !father[kCatDataDeadOffset])g_mound_cat_death(father);}
    }
}
int MoundChildStrength(const char* child){int total=0,value=0;for(int i=0;i<kCatBaseStatCount;++i)if(ReadAt(child,kCatDataBaseStatsOffset+i*4,&value))total+=value;return total;}
char* MoundCreateBirth(void* registry,long long a,long long b,const void* furniture,MoundBirthCreateFn original,bool native_caller){
    auto& p=g_mound_breeding.plan;
    if(!native_caller || !g_mound_breeding.active || !p.valid || !((p.a==a&&p.b==b)||(p.a==b&&p.b==a)))return original(registry,a,b,furniture);
    char* child=nullptr;
    if(p.nest){
        const bool previous=g_mound_birth_candidate;g_mound_birth_candidate=true;ReAbandonedHoldBirths(true);
        char* first=original(registry,a,b,furniture);char* second=original(registry,a,b,furniture);g_mound_birth_candidate=previous;ReAbandonedHoldBirths(false);
        if(!first || !second)child=first?first:second;
        else{
            const int x=MoundChildStrength(first),y=MoundChildStrength(second);
            const bool keep_first=x==y?BondRoll(2)==0:x>y;child=keep_first?first:second;
            char* runt=keep_first?second:first;g_mound_cat_death(runt);
            char flag[128];MoundBirthFlag(flag,"runt",BondDataId(runt),0);SaveSetFlag(flag);
        }
        if(child){ReAbandonedKittenKept(child);QueueCatTalkBirth(child,HouseClassData(a),HouseClassData(b));CatBondsBirth(child,HouseClassData(a),HouseClassData(b));}
    }else child=original(registry,a,b,furniture);
    if(child)++p.created;
    if(--p.remaining<=0){MoundCommittedLitter();p.valid=false;}
    return child;
}
bool MoundBreedingRewardReady(){return g_mound_room_effects && HouseLawDesertReady() && g_mound_breeding_adapters && g_law_selection_installed && g_house_breed_roll && g_house_fight_roll && HouseLawCareReady() && g_house_class.add_injury;}

constexpr std::uint32_t kMoundMateSelectorRva=0x1f21a0,kMoundMateReturnRva=0x1e9ae9;
void* __fastcall Hook_MoundMateSelector(void* list,const void* capture,void* third,void* rng){
    if(reinterpret_cast<std::uintptr_t>(_ReturnAddress())==g_game_base+kMoundMateReturnRva){bool handled=false;void* choice=MoundPreferredMate(capture,&handled);if(handled && choice)return choice;}
    return g_mound_mate_selector(list,capture,third,rng);
}
bool MoundPublishBirthPatch(std::uintptr_t address,const unsigned char* bytes,SIZE_T size,SIZE_T replaced){
    if(replaced<14)return false;
    auto* code=static_cast<unsigned char*>(VirtualAlloc(nullptr,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));if(!code)return false;
    MemoryCopyBytes(code,bytes,size);DWORD old=0;
    if(!VirtualProtect(code,size,PAGE_EXECUTE_READ,&old)){VirtualFree(code,0,MEM_RELEASE);return false;}
    FlushInstructionCache(GetCurrentProcess(),code,size);
    if(!VirtualProtect(reinterpret_cast<void*>(address),replaced,PAGE_EXECUTE_READWRITE,&old)){VirtualFree(code,0,MEM_RELEASE);return false;}
    unsigned char jump[14]={0xff,0x25,0,0,0,0};MemoryCopyBytes(jump+6,&code,8);MemoryCopyBytes(reinterpret_cast<void*>(address),jump,14);
    for(SIZE_T i=14;i<replaced;++i)reinterpret_cast<unsigned char*>(address)[i]=0x90;
    DWORD ignored=0;VirtualProtect(reinterpret_cast<void*>(address),replaced,old,&ignored);FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(address),replaced);return true;
}
bool InstallMoundBreedingAdapters(const MewjectorApi& api,std::uintptr_t base){
const unsigned char expectedMate[]={0x4c,0x89,0x4c,0x24,0x20,0x41,0x54,0x41,0x55,0x41,0x57,0x48,0x83,0xec,0x60,0x8b};
if(!PrologueMatches(base,0x1f21a0,expectedMate,sizeof(expectedMate)))return false;
const unsigned char expectedDeath[]={0x48,0x83,0x89,0xf8,0xb,0x0,0x0,0x20,0x48,0x83,0xb9,0x40,0xc,0x0,0x0,0xff};
if(!PrologueMatches(base,0xd3420,expectedDeath,sizeof(expectedDeath)))return false;
const unsigned char expectedOrientation[]={0x83,0xf9,0x2,0x74,0x14,0x8b,0x43,0x5c,0x83,0xf8,0x2,0x74,0xc,0x3b,0xc8,0x74,0x5,0xf,0x28,0xfb,0xeb,0x3,0xf,0x28,0xf8};
if(!PrologueMatches(base,0xd2904,expectedOrientation,sizeof(expectedOrientation)))return false;
const unsigned char expectedPermission[]={0x41,0x8b,0x47,0x58,0x41,0x3b,0x46,0x58,0x75,0x4c,0x83,0xf8,0x2,0x74,0x47};
if(!PrologueMatches(base,0x1ea0c4,expectedPermission,sizeof(expectedPermission)))return false;
void* original=nullptr;if(!api.install_hook(kMoundMateSelectorRva,0,reinterpret_cast<void*>(&Hook_MoundMateSelector),&original,40,kOwner)||!original)return false;g_mound_mate_selector=reinterpret_cast<MoundMateSelectorFn>(original);
unsigned char orientation[]={0x48,0x81,0xec,0xd0,0x0,0x0,0x0,0x48,0x89,0x84,0x24,0x20,0x0,0x0,0x0,0x48,0x89,0x8c,0x24,0x28,0x0,0x0,0x0,0x48,0x89,0x94,0x24,0x30,0x0,0x0,0x0,0x4c,0x89,0x84,0x24,0x38,0x0,0x0,0x0,0x4c,0x89,0x8c,0x24,0x40,0x0,0x0,0x0,0x4c,0x89,0x94,0x24,0x48,0x0,0x0,0x0,0x4c,0x89,0x9c,0x24,0x50,0x0,0x0,0x0,0xf3,0xf,0x7f,0x84,0x24,0x60,0x0,0x0,0x0,0xf3,0xf,0x7f,0x8c,0x24,0x70,0x0,0x0,0x0,0xf3,0xf,0x7f,0x94,0x24,0x80,0x0,0x0,0x0,0xf3,0xf,0x7f,0x9c,0x24,0x90,0x0,0x0,0x0,0xf3,0xf,0x7f,0xa4,0x24,0xa0,0x0,0x0,0x0,0xf3,0xf,0x7f,0xac,0x24,0xb0,0x0,0x0,0x0,0x48,0x8b,0xcf,0x48,0x8b,0xd3,0x48,0xb8,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0xff,0xd0,0x88,0x84,0x24,0xc8,0x0,0x0,0x0,0xf3,0xf,0x6f,0x84,0x24,0x60,0x0,0x0,0x0,0xf3,0xf,0x6f,0x8c,0x24,0x70,0x0,0x0,0x0,0xf3,0xf,0x6f,0x94,0x24,0x80,0x0,0x0,0x0,0xf3,0xf,0x6f,0x9c,0x24,0x90,0x0,0x0,0x0,0xf3,0xf,0x6f,0xa4,0x24,0xa0,0x0,0x0,0x0,0xf3,0xf,0x6f,0xac,0x24,0xb0,0x0,0x0,0x0,0x48,0x8b,0x84,0x24,0x20,0x0,0x0,0x0,0x48,0x8b,0x8c,0x24,0x28,0x0,0x0,0x0,0x48,0x8b,0x94,0x24,0x30,0x0,0x0,0x0,0x4c,0x8b,0x84,0x24,0x38,0x0,0x0,0x0,0x4c,0x8b,0x8c,0x24,0x40,0x0,0x0,0x0,0x4c,0x8b,0x94,0x24,0x48,0x0,0x0,0x0,0x4c,0x8b,0x9c,0x24,0x50,0x0,0x0,0x0,0x80,0xbc,0x24,0xc8,0x0,0x0,0x0,0x0,0xf,0x84,0x15,0x0,0x0,0x0,0x48,0x81,0xc4,0xd0,0x0,0x0,0x0,0xff,0x25,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x48,0x81,0xc4,0xd0,0x0,0x0,0x0,0x83,0xf9,0x2,0xf,0x84,0x1f,0x0,0x0,0x0,0x8b,0x43,0x5c,0x83,0xf8,0x2,0xf,0x84,0x13,0x0,0x0,0x0,0x3b,0xc8,0xf,0x84,0x8,0x0,0x0,0x0,0xf,0x28,0xfb,0xe9,0x3,0x0,0x0,0x0,0xf,0x28,0xf8,0xff,0x25,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0};
{const std::uintptr_t value=reinterpret_cast<std::uintptr_t>(&MoundBreedingIgnoresOrientation);MemoryCopyBytes(orientation+125,&value,8);}
{const std::uintptr_t value=base+0xd291d;MemoryCopyBytes(orientation+279,&value,8);}
{const std::uintptr_t value=base+0xd291d;MemoryCopyBytes(orientation+340,&value,8);}
unsigned char permission[]={0x48,0x81,0xec,0xd0,0x0,0x0,0x0,0x48,0x89,0x84,0x24,0x20,0x0,0x0,0x0,0x48,0x89,0x8c,0x24,0x28,0x0,0x0,0x0,0x48,0x89,0x94,0x24,0x30,0x0,0x0,0x0,0x4c,0x89,0x84,0x24,0x38,0x0,0x0,0x0,0x4c,0x89,0x8c,0x24,0x40,0x0,0x0,0x0,0x4c,0x89,0x94,0x24,0x48,0x0,0x0,0x0,0x4c,0x89,0x9c,0x24,0x50,0x0,0x0,0x0,0xf3,0xf,0x7f,0x84,0x24,0x60,0x0,0x0,0x0,0xf3,0xf,0x7f,0x8c,0x24,0x70,0x0,0x0,0x0,0xf3,0xf,0x7f,0x94,0x24,0x80,0x0,0x0,0x0,0xf3,0xf,0x7f,0x9c,0x24,0x90,0x0,0x0,0x0,0xf3,0xf,0x7f,0xa4,0x24,0xa0,0x0,0x0,0x0,0xf3,0xf,0x7f,0xac,0x24,0xb0,0x0,0x0,0x0,0x49,0x8b,0xcf,0x49,0x8b,0xd6,0x45,0x33,0xc0,0x48,0xb8,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0xff,0xd0,0x88,0x84,0x24,0xc8,0x0,0x0,0x0,0xf3,0xf,0x6f,0x84,0x24,0x60,0x0,0x0,0x0,0xf3,0xf,0x6f,0x8c,0x24,0x70,0x0,0x0,0x0,0xf3,0xf,0x6f,0x94,0x24,0x80,0x0,0x0,0x0,0xf3,0xf,0x6f,0x9c,0x24,0x90,0x0,0x0,0x0,0xf3,0xf,0x6f,0xa4,0x24,0xa0,0x0,0x0,0x0,0xf3,0xf,0x6f,0xac,0x24,0xb0,0x0,0x0,0x0,0x48,0x8b,0x84,0x24,0x20,0x0,0x0,0x0,0x48,0x8b,0x8c,0x24,0x28,0x0,0x0,0x0,0x48,0x8b,0x94,0x24,0x30,0x0,0x0,0x0,0x4c,0x8b,0x84,0x24,0x38,0x0,0x0,0x0,0x4c,0x8b,0x8c,0x24,0x40,0x0,0x0,0x0,0x4c,0x8b,0x94,0x24,0x48,0x0,0x0,0x0,0x4c,0x8b,0x9c,0x24,0x50,0x0,0x0,0x0,0x80,0xbc,0x24,0xc8,0x0,0x0,0x0,0x0,0xf,0x84,0x15,0x0,0x0,0x0,0x48,0x81,0xc4,0xd0,0x0,0x0,0x0,0xff,0x25,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x48,0x81,0xc4,0xd0,0x0,0x0,0x0,0x41,0x8b,0x47,0x58,0x41,0x3b,0x46,0x58,0xf,0x85,0x17,0x0,0x0,0x0,0x83,0xf8,0x2,0xf,0x84,0xe,0x0,0x0,0x0,0xff,0x25,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0xff,0x25,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0,0x0};
{const std::uintptr_t value=reinterpret_cast<std::uintptr_t>(&MoundBreedingAllowSameSex);MemoryCopyBytes(permission+128,&value,8);}
{const std::uintptr_t value=base+0x1ea11a;MemoryCopyBytes(permission+282,&value,8);}
{const std::uintptr_t value=base+0x1ea0d3;MemoryCopyBytes(permission+326,&value,8);}
{const std::uintptr_t value=base+0x1ea11a;MemoryCopyBytes(permission+340,&value,8);}
if(!MoundPublishBirthPatch(base+0xd2904,orientation,sizeof(orientation),25) || !MoundPublishBirthPatch(base+0x1ea0c4,permission,sizeof(permission),15))return false;
g_mound_cat_death=reinterpret_cast<MoundCatDeathFn>(base+0xd3420);g_mound_breeding_adapters=true;return true;
}
