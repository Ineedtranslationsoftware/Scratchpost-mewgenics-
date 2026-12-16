struct MountLook {
    long long id;
    int frame[14], texture[14], fur, palette, collar, stat;
    char name[192];
};
constexpr int kMaxMounts=32;
struct MountStand {
    void* world; void* renderer; void* grid;
    std::uint64_t uid; MountLook look; double x,y;
};
struct MountState { void* director; void* house; ULONGLONG next; MountStand stands[kMaxMounts]; };
MountState g_mount{};
alignas(16) unsigned char g_mount_model[kMaxMounts][(kCatDataSize+15)&~SIZE_T(15)];
constexpr const char* kMountItem="reat_mound_stuffed_cat";
bool MountReady(){
    return g_law_remove_house_corpse && g_law_give_furniture && g_mound_room_effects && g_mound_add_stat &&
        g_bond_piece_cell && g_setting_swf_ui && SwfUiEngineReady() && StandEngineReady() && HouseLawFurnitureDefined(kMountItem);
}
int MountBest(const int* stats){
    const int map[]={1,1,2,3,1,4,4};
    int best=0;
    for(int i=1;i<7;++i)if(stats[i]>stats[best])best=i;
    return map[best];
}
bool MountSnapshot(const char* data,long long id,MountLook& v){
    int stats[7]{};
    if(!data || !IsReadableAddress(data,kCatDataSize) || !data[kCatDataDeadOffset])return false;
    for(int i=0;i<7;++i)if(!ReadAt(data,kCatDataBaseStatsOffset+4*i,&stats[i]))return false;
    v.stat=MountBest(stats);v.id=id;
    BondCatName(id,v.name,sizeof(v.name));
    if(!v.name[0])return false;
    const char* look=data+kCatLookOffset;
    for(int i=0;i<14;++i){
        const int pos=kStandPieceFields[2+i].offset;
        if(!ReadAt(look,pos+kCatPartFrameOffset,&v.frame[i]) || !ReadAt(look,pos+kCatPartTextureOffset,&v.texture[i]))return false;
    }
    return ReadAt(look,kCatLookTextureOffset,&v.fur) && ReadAt(look,kCatLookPaletteOffset,&v.palette) &&
        ReadAt(look,kCatLookClassPaletteOffset,&v.collar);
}
bool MountFile(MountLook& v,std::uint64_t uid,bool save,char* key){
    if(!uid || !g_mound.valid || !g_mound.path[0])return false;
    char path[650];wsprintfA(path,"%s.stand.%I64u",g_mound.path,uid);
    HANDLE f=CreateFileA(path,save?GENERIC_WRITE:GENERIC_READ,0,nullptr,save?CREATE_ALWAYS:OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;
    bool ok=save?(WriteFile(f,&v,sizeof v,&n,nullptr)&&FlushFileBuffers(f)):ReadFile(f,&v,sizeof v,&n,nullptr)!=0;
    CloseHandle(f);
    if(!ok || n!=sizeof v || v.stat<1 || v.stat>4 || !v.name[0] || v.name[191] || v.id<=0)return false;
    unsigned hash=2166136261u;
    for(unsigned i=0;i<sizeof v;++i)hash=(hash^reinterpret_cast<unsigned char*>(&v)[i])*16777619u;
    wsprintfA(key,"REATMount_%I64u_%08X",uid,hash);
    return save || SaveHasFlag(key);
}
int MountPieces(std::uint64_t* out,int cap,bool* ok){
    void* inventory=HouseFurnitureInventoryPtr();
    std::uint32_t count=0;const char* const* records=nullptr;int n=0;
    *ok=inventory && ReadAt(inventory,kLawFurnitureCountOffset,&count) && count<=32768 &&
        ReadAt(inventory,kLawFurnitureItemsOffset,&records) &&
        (!count || (records && IsReadableAddress(records,count*sizeof(*records))));
    if(*ok)for(std::uint32_t i=0;i<count && n<cap;++i){
        std::uint64_t uid=0;
        if(records[i] && ReadAt(records[i],0,&uid) && uid && StdStringEquals(records[i]+8,kMountItem))out[n++]=uid;
    }
    return n;
}
std::uint64_t MountEmptyStand(bool* ok){
    std::uint64_t uids[128];
    const int n=MountPieces(uids,128,ok);
    for(int i=0;i<n;++i){MountLook v{};char key[100];if(!MountFile(v,uids[i],false,key))return uids[i];}
    return 0;
}
bool MountMake(char* actor,char* data,long long id){
    if(!MountReady() || !actor || !data || !data[kCatDataDeadOffset])return false;
    MountLook v{};char key[100];
    if(!MountSnapshot(data,id,v))return false;
    bool ok=false;
    HouseYardRestoreInventory();
    auto uid=MountEmptyStand(&ok);
    if(!ok || (uid && !SaveHasFlag("REATMountPending")))return false;
    if(!uid){
        SaveSetFlag("REATMountPending");
        if(!SaveHasFlag("REATMountPending") || !HouseYardGiveTestFurniture(kMountItem))return false;
        HouseYardRestoreInventory();
        uid=MountEmptyStand(&ok);
    }
    if(!ok || !uid || !MountFile(v,uid,true,key))return false;
    SaveSetFlag(key);
    MountLook check{};
    if(!MountFile(check,uid,false,key) || check.id!=id)return false;
    SaveSetFlag("REATMountedOnce");
    if(!SaveHasFlag("REATMountedOnce"))return false;
    SaveClearFlag("REATMountPending");
    g_law_remove_house_corpse(actor);
    return true;
}
void MountHide(MountStand& s){
    if(s.renderer && g_mount.house==g_radio.house && g_mount.director==PostCreatorDirector())LivelyDestroySwf(s.world,s.renderer);
    s.renderer=nullptr;s.world=nullptr;
}
void MountMoved(void* house,MountStand& s,void* grid){
    if(s.grid==grid)return;
    void* old=s.grid;s.grid=grid;
    void* const* rooms=nullptr;int nr=0;
    if(HouseRoomComponents(house,kRoomGridComponent,&rooms,&nr))
        for(int i=0;i<nr;++i)if(rooms[i] && (rooms[i]==old || rooms[i]==grid))MoundRefreshFort(rooms[i]);
}
void MountShow(void* house,MountStand& s,unsigned char* model_data){
    if(s.renderer && !SwfRendererLive(s.renderer,s.world))s.renderer=nullptr;
    void* const* list=nullptr;int count=0;
    if(!s.renderer && MountReady()){
        if(!HouseRoomComponents(house,kHouseCatComponentType,&list,&count))return;
        for(int i=0;i<count;++i){
            auto actor=static_cast<char*>(list[i]);long long id=0;void* ren=nullptr;
            if(!actor || !IsReadableAddress(actor,kHouseCatHolderOffset+8) || actor[kComponentDying] ||
                !ReadAt(actor,kHouseCatIdOffset,&id) || id<=0 || !ReadAt(actor,0x48,&ren) || !ren)continue;
            auto data=SoapCatData(id);
            if(!data || !IsReadableAddress(data,kCatDataSize))continue;
            void* world=SwfRendererWorld(ren);int layer=0;
            if(!SwfWorldOpen(world)||!ReadAt(ren,kSwfRendererLayer,&layer))continue;
            MemoryCopyBytes(model_data,data,kCatDataSize);
            auto look=model_data+kCatLookOffset;
            for(int j=0;j<14;++j){
                auto p=look+kStandPieceFields[j+2].offset;
                MemoryCopyBytes(p+kCatPartFrameOffset,&s.look.frame[j],4);
                MemoryCopyBytes(p+kCatPartTextureOffset,&s.look.texture[j],4);
            }
            MemoryCopyBytes(look+kCatLookTextureOffset,&s.look.fur,4);
            MemoryCopyBytes(look+kCatLookPaletteOffset,&s.look.palette,4);
            MemoryCopyBytes(look+kCatLookClassPaletteOffset,&s.look.collar,4);
            auto& e=g_stand_engine;
            void* entity=e.create_entity(world);
            void* model=entity?e.add_renderer(world,entity,"CatTest"):nullptr;
            void* ptr=model_data;void* clip=nullptr;
            if(!model)return;
            if(!ReadAt(model,0x80,&clip)||!clip||!e.add_cat_parts(world,entity,&ptr)){e.destroy_entity(model);return;}
            auto root=static_cast<unsigned char*>(clip);
            if(IsWritableAddress(root+kSwfDoPlayFlags,1))root[kSwfDoPlayFlags]&=static_cast<unsigned char>(~0x02);
            g_swf.set_layer(model,LivelySafeLayer(world,layer));
            s.world=world;s.renderer=model;break;
        }
    }
    if(s.renderer)LivelyPlaceSwf(s.renderer,s.x,s.y,0.006,0.006);
}
void MountTick(void* house){
    auto& m=g_mount;
    if(m.house!=house || m.director!=PostCreatorDirector()){
        MemoryZeroBytes(&m,sizeof m);m.house=house;m.director=PostCreatorDirector();
    }
    if(!house || !g_mound.valid || !g_setting_enable_wip || !HouseScreenUp())return;
    auto now=GetTickCount64();if(now<m.next)return;m.next=now+180;
    if(!SaveHasFlag("REATMountedOnce") && !SaveHasFlag("REATMountedEver"))return;
    void* const* list=nullptr;int count=0;
    if(!HouseRoomComponents(house,kFurniturePieceType,&list,&count))return;
    struct Found{char* piece;void* grid;std::uint64_t uid;};
    Found found[kMaxMounts];
    int n=0;
    for(int i=0;i<count && n<kMaxMounts;++i){
        auto a=static_cast<char*>(list[i]);const char* rec=nullptr;void* grid=nullptr;std::uint64_t uid=0;
        if(HouseLawFurnitureMatches(a,kMountItem,&grid) && !IsYardRoomGrid(grid) &&
           ReadAt(a,kPieceDataOffset,&rec) && rec && ReadAt(rec,0,&uid) && uid)found[n++]={a,grid,uid};
    }
    for(auto& s:m.stands){
        bool here=false;
        for(int i=0;i<n;++i)if(s.uid==found[i].uid)here=true;
        if(s.uid && !here){MountHide(s);MountMoved(house,s,nullptr);MemoryZeroBytes(&s,sizeof s);}
    }
    for(int i=0;i<n;++i){
        int at=-1;
        for(int j=0;j<kMaxMounts;++j)if(m.stands[j].uid==found[i].uid)at=j;
        for(int j=0;j<kMaxMounts && at<0;++j)if(!m.stands[j].uid){
            char key[100];MountLook v{};
            if(!MountFile(v,found[i].uid,false,key))break;
            m.stands[j].uid=found[i].uid;m.stands[j].look=v;at=j;
        }
        if(at<0)continue;
        auto& s=m.stands[at];
        void* tr=nullptr;int cells[12]={};double x=0,y=0;
        if(HouseYardPieceCells(found[i].piece,cells,12)<2 || !ReadAt(found[i].grid,0x38,&tr) || !tr ||
           !ReadAt(tr,0x80,&x)||!ReadAt(tr,0x88,&y)){MountHide(s);MountMoved(house,s,nullptr);continue;}
        MountMoved(house,s,found[i].grid);
        s.x=x+cells[0];s.y=y+cells[1]+0.59;
        MountShow(house,s,g_mount_model[at]);
    }
}
bool MountAnyUp(){
    for(const auto& s:g_mount.stands)if(s.grid)return true;
    return false;
}
