struct KitDef {
    int kind, group, choice;
    const char *used, *hint, *none, *button, *done;
};
constexpr KitDef kKits[]={
    {1,2,1,"REATTapUsed","Adult cat  /  Mutations, injury and a disorder","No adults with a free disorder slot.","Use water","Water used."},
    {2,18,2,"REATMountedOnce","Corpse  /  Permanent stuffed cat with +2 Comfort","No corpses at home.","Make permanent stand","The finished stand is in your furniture."},
    {4,22,3,"REATPurgeUsed","Bad mutations and birth defects turn good  /  One new disorder","No cat here needs purging.","Purge","Good as new. Mostly."},
    {8,14,1,"REATStampUsed","Adult cat  /  An exact twin: same injuries, disorders and death","No adult to copy.","Stamp","Copied."},
    {16,13,1,"REATShovelUsed","Dead cat  /  Comes back with +2 CON, a disorder and no friends","Nobody to dig up.","Dig up","It's back."},
    {32,16,1,"REATLardUsed","Adult that can still go out  /  20 food  /  Becomes a Megacat","No adult can eat this now.","Feed the tub","That's a Megacat."}};
struct KitTarget {long long id;char name[192];int bonus;};
struct KitMenu {
    void* house;void* director;int owned,selected,tests,page,count;
    bool open,down;long long target;KitTarget rows[kRoomResidentLimit];
    volatile LONG request;ULONGLONG refresh;char notice[128];
};
KitMenu g_kits{};
void LastItemsTick(void* house);
bool LastItemReady(int kind);
bool LastItemCandidate(int kind,char* actor,char* data,long long id,int* note);
bool LastItemUse(int kind,void* house,char* actor,long long id);
int KitGraves(long long* out,int cap,bool* searching);
void KitGravesOpen();
const KitDef* KitByKind(int kind){
    for(const auto& k:kKits)if(k.kind==kind)return &k;
    return nullptr;
}
int KitKind(int group,int choice){
    for(const auto& k:kKits)if(k.group==group && k.choice==choice)return k.kind;
    return 0;
}
const char* KitName(const KitDef& k){return kMoundRewardNames[k.group][k.choice-1];}
bool KitHas(int kind){
    if(!g_mound.valid)return false;
    if(kind==2 && SaveHasFlag("REATMountedOnce"))return false;
    if((g_kits.tests & kind) && g_playtest_runtime.session.tools)return true;
    if(kind==2)return SaveHasFlag(kMoundClaimFlags[18][1]);
    if(kind!=1){
        const auto* k=KitByKind(kind);
        return k && SaveHasFlag(kMoundClaimFlags[k->group][k->choice-1]) && !SaveHasFlag(k->used);
    }
    if(!SaveHasFlag(kMoundClaimFlags[2][0]) || SaveHasFlag("REATTapUsed"))return false;
    auto old=g_mound.save.campaign.areas[7];
    if(old.item_uid){
        char key[96];wsprintfA(key,"REATTapEmpty_%I64u",old.item_uid);
        return !SaveHasFlag(key);
    }
    return SaveHasFlag("REATTapMenu") || !old.consumed;
}
bool KitVisible(){
    return g_setting_enable_wip && (g_kits.open || g_kits.owned || MountAnyUp()) && HouseScreenUp() &&
        !NpcMapOpen() && !g_overview.open && !g_overview.show_order && !g_radio.open && !PlaytestCapturesTab() && !NativeDebugConsoleOpen();
}
bool KitCandidate(char* actor,int kind,KitTarget& row){
    if(!actor || !IsReadableAddress(actor,kHouseCatHolderOffset+8) || actor[kComponentDying] ||
       !actor[kHouseCatHomeOffset] || actor[kHouseCatHeldOffset] ||
       !ReadAt(actor,kHouseCatIdOffset,&row.id) || row.id<=0)return false;
    char* cat=SoapCatData(row.id);
    if(!cat || !IsReadableAddress(cat,kCatDataSize))return false;
    if(kind==2){
        MountLook v{};
        if(!MountSnapshot(cat,row.id,v))return false;
        row.bonus=v.stat;
    }else if(kind!=1){
        if(!LastItemCandidate(kind,actor,cat,row.id,&row.bonus))return false;
    }else if(cat[kCatDataDeadOffset] || !TapReady() || g_core_is_kitten(cat) ||
        MoundCatAwayForNight(cat) || SoapIsCatEscaped(row.id) || SoapFirstOpenPassiveSlot(cat,2,4)<0)return false;
    BondCatName(row.id,row.name,sizeof row.name);
    return row.name[0]!=0;
}
void KitTick(void* house){
    auto& k=g_kits;
    void* d=PostCreatorDirector();
    if(k.director!=d){MemoryZeroBytes(&k,sizeof k);k.director=d;}
    if(!house || !d || !g_setting_enable_wip || !HouseScreenUp() || NpcMapOpen() || g_mound_policy.depth){
        k.open=false;k.request=0;k.target=0;k.selected=0;return;
    }
    if(k.house!=house){k.house=house;k.open=false;k.selected=0;k.target=0;k.request=0;k.refresh=0;}
    LastItemsTick(house);
    if(!g_mound.loaded || g_mound.director!=d)if(!MoundLoad())return;
    MountTick(house);
    bool use=InterlockedExchange(&k.request,0)!=0;
    auto now=GetTickCount64();
    if(!use && now<k.refresh)return;
    k.refresh=now+250;
    k.owned=0;
    for(const auto& kit:kKits)if(KitHas(kit.kind))k.owned|=kit.kind;
    if(!(k.owned&k.selected)){k.selected=0;k.target=0;k.count=0;}
    static int last_selected=0;
    if(k.selected!=last_selected){last_selected=k.selected;if(k.selected==16)KitGravesOpen();}
    if(!k.open || !KitVisible() || !k.selected)return;
    void* const* cats=nullptr;int n=0;int count=0;
    if(!HouseRoomComponents(house,kHouseCatComponentType,&cats,&n)){k.count=0;return;}
    char* chosen=nullptr;bool found=false;
    for(int i=0;i<n && count<kRoomResidentLimit;++i){
        auto actor=static_cast<char*>(cats[i]);KitTarget row{};
        if(!KitCandidate(actor,k.selected,row))continue;
        if(row.id==k.target){chosen=actor;found=true;}
        k.rows[count++]=row;
    }
    if(k.selected==16){
        long long graves[64];bool searching=false;
        const int at_home=count,dug=KitGraves(graves,64,&searching);
        for(int i=0;i<dug && count<kRoomResidentLimit;++i){
            bool seen=false;
            for(int j=0;j<at_home && !seen;++j)seen=k.rows[j].id==graves[i];
            for(int j=0;j<n && !seen;++j){
                long long id=0;
                seen=cats[j] && ReadAt(cats[j],kHouseCatIdOffset,&id) && id==graves[i];
            }
            KitTarget row{graves[i],{},0};
            if(seen)continue;
            BondCatName(row.id,row.name,sizeof row.name);
            if(!row.name[0])continue;
            if(row.id==k.target)found=true;
            k.rows[count++]=row;
        }
        if(searching)k.refresh=now+50;
    }
    k.count=count;
    if(!found)k.target=0;
    if(k.page*6>=k.count)k.page=0;
    if(!use || !found || !k.target || !KitHas(k.selected))return;
    const auto* kit=KitByKind(k.selected);
    bool test=(k.tests&k.selected) && g_playtest_runtime.session.tools;
    bool ok=k.selected==1?TapUse(k.target,test):k.selected==2?MountMake(chosen,SoapCatData(k.target),k.target):
        LastItemUse(k.selected,house,chosen,k.target);
    if(ok){
        if(test)k.tests&=~k.selected;
        else if(k.selected>2)SaveSetFlag(kit->used);
        k.owned&=~k.selected;
        lstrcpyA(k.notice,kit->done);
        OverviewQueueSfx("REATTabClick");
        k.selected=0;k.target=0;k.count=0;
    }else{
        const int* food=SoapHouseFoodPtr();
        lstrcpyA(k.notice,k.selected==32 && food && *food<20?"The tub needs 20 food.":"Could not use this item. Check the target.");
    }
}
void DrawKits(int width,int height){
    auto& k=g_kits;auto& o=g_overview;
    const GameView v=GameViewBox(width,height);float s=v.w/1280.f;
    o.vx=v.x;o.vy=v.y;o.vw=v.w;o.vh=v.h;
    auto panel=[&](float x,float y,float w,float h,const char* text,float size){
        OverviewSprite("ui/general/house_panel.png",1,1,0,v.x+x*s,v.y+y*s,w*s,h*s);
        GameFontText(v.x+(x+w/2)*s,v.y+(y+h/2)*s,size*s,text,kOverviewInk,true);
    };
    if(!k.open){
        if(k.owned)panel(604,8,126,32,"House Items",16);
        float x=0,y=0;
        for(const auto& stand:g_mount.stands)if(stand.grid && OverviewWorldToWindow(stand.x,stand.y,&x,&y) && x>=v.x && x<v.x+v.w && y>=v.y && y<v.y+v.h){
            char label[256];_snprintf_s(label,sizeof label,_TRUNCATE,"Stuffed %s",stand.look.name);
            panel((x-v.x)/s-86,(y-v.y)/s+20,172,24,label,13);
        }
        return;
    }
    panel(360,105,560,506,"",1);panel(853,121,46,36,"X",20);
    GameFontText(v.x+640*s,v.y+141*s,24*s,"House Items",kOverviewInk,true);
    if(const auto* kit=KitByKind(k.selected)){
        panel(382,121,85,36,"Back",16);
        GameFontText(v.x+640*s,v.y+181*s,16*s,kit->hint,kOverviewInk,true);
        if(!k.count)GameFontText(v.x+640*s,v.y+288*s,17*s,kit->none,kOverviewSoftInk,true);
        for(int j=0;j<6 && k.page*6+j<k.count;++j){
            auto& row=k.rows[k.page*6+j];char text[256],extra[64]="";
            if(k.selected==2)wsprintfA(extra,"   +2 %s",kMoundFortStats[row.bonus]);
            if(k.selected==4)wsprintfA(extra,"   %d to fix",row.bonus);
            _snprintf_s(text,sizeof text,_TRUNCATE,"%s%s   #%I64d%s",k.target==row.id?"> ":"",row.name,row.id,extra);
            panel(395,207.f+j*43.f,490,39,text,16);
        }
        if(k.page)panel(397,476,72,36,"<",18);
        if(k.count>(k.page+1)*6)panel(811,476,72,36,">",18);
        if(k.target)panel(493,482,294,48,kit->button,17);
    }else{
        int line=0;
        for(const auto& kit2:kKits)if(k.owned&kit2.kind)panel(395,191.f+56.f*line++,490,48,KitName(kit2),19);
    }
    GameFontText(v.x+640*s,v.y+566*s,15*s,k.notice,kOverviewInk,true);
}
bool KitInput(HWND win,UINT msg,WPARAM key,LPARAM pos){
    auto& k=g_kits;
    if(msg==WM_LBUTTONUP && k.down){k.down=false;return true;}
    if(!KitVisible())return false;
    if(k.open && msg==WM_KEYDOWN && key==VK_ESCAPE){k.open=false;k.request=0;return true;}
    if(msg!=WM_LBUTTONDOWN)return k.open && (msg==WM_RBUTTONDOWN||msg==WM_RBUTTONUP||msg==WM_LBUTTONDBLCLK||msg==WM_MOUSEWHEEL);
    RECT r{};if(!GetClientRect(win,&r))return false;
    auto v=GameViewBox(r.right,r.bottom);float s=v.w/1280.f;if(s<=0)return false;
    float x=(static_cast<short>(LOWORD(pos))-v.x)/s,y=(static_cast<short>(HIWORD(pos))-v.y)/s;
    auto hit=[&](int a,int b,int w,int h){return x>=a && x<a+w && y>=b && y<b+h;};
    if(!k.open && (!k.owned || !hit(604,8,126,32)))return false;
    k.down=true;
    if(k.request)return true;
    k.notice[0]=0;
    if(!k.open){k.open=true;k.selected=0;k.target=0;}
    else if(hit(853,121,46,36)||!hit(360,105,560,506))k.open=false;
    else if(!k.selected){
        int line=0,pick=0;
        for(const auto& kit:kKits)if(k.owned&kit.kind){if(hit(395,191+56*line,490,48))pick=kit.kind;++line;}
        k.page=k.count=0;k.target=0;k.refresh=0;
        k.selected=pick;
    }else if(hit(382,121,85,36)){k.selected=0;k.target=0;}
    else if(k.page && hit(397,476,72,36)){--k.page;k.target=0;}
    else if(k.count>(k.page+1)*6 && hit(811,476,72,36)){++k.page;k.target=0;}
    else if(k.target && hit(493,482,294,48))InterlockedExchange(&k.request,1);
    else for(int j=0;j<6 && k.page*6+j<k.count;++j)if(hit(395,207+j*43,490,39))k.target=k.rows[k.page*6+j].id;
    return true;
}
