bool MoundActiveGearHooks();
bool MoundGearCast(const void* a,const char* id) {
    const void* gon=nullptr;
    return a && ReadAt(a,0x28,&gon) && gon && IsReadableAddress(static_cast<const char*>(gon)+0x88,sizeof(GameString)) &&
        StdStringEquals(static_cast<const char*>(gon)+0x88,id);
}
LaserPick g_vacuum={},g_dinner={};
bool MoundSameTurn(const LaserPick& p,void* u) {
    return u && p.unit==u && p.turn==g_turn_number && CharacterGenerationIs(u,p.generation) && ReadBattleKey(u)==p.battle;
}
bool MoundNewBlocked(const void* a,void* u) {
    return (MoundGearCast(a,"REATDinnerBellUse") && MoundSameTurn(g_dinner,u)) ||
        (MoundGearCast(a,"REATVacuumUse") && MoundSameTurn(g_vacuum,u) && g_vacuum.done);
}
bool MoundSmallMover(void* u) {
    unsigned char obj=1;
    int x,y,r,b,w,h;
    return u && !GearPreviewUnit(u) && ReadAt(u,0xCD9,&obj) && !obj && !UnitIsDead(u) && FollowUpCharacterAlive(u) &&
        ReadUnitFootprint(u,&x,&y,&r,&b,&w,&h) && x==r && y==b;
}
bool MoundApproach(void* u,void* goal,bool leap) {
    int x,y,r,b,w,h;
    BoardPosition from{};
    void* o=FindCharacterTacticsObject(u);
    if(!o || !ReadTacticsPosition(o,&from) || !ReadUnitFootprint(goal,&x,&y,&r,&b,&w,&h))return false;
    auto distance=[&](int i,int j){return (i<x?x-i:i>r?i-r:0)+(j<y?y-j:j>b?j-b:0);};
    BoardPosition best=from;
    int d=distance(from.x,from.y),travel=0;
    for(int j=0;j<h;++j)for(int i=0;i<w;++i){
        int gap=distance(i,j),cost=std::abs(i-from.x)+std::abs(j-from.y);
        if(gap>0 && (gap<d || (gap==d && cost<travel)) && DukeTileFree(u,{i,j})){
            best={i,j}; d=gap; travel=cost;
        }
    }
    if(travel)MoveWithMirrorSlide(o,best,nullptr,leap);
    return d==1;
}
void MoundRingBell(std::uintptr_t payload) {
    GearPending p{};
    if(!GearTake(payload,&p))return;
    void* units[256]={}; std::uint64_t gen[256]={};
    int w,h,n=0;
    if(!ReadTacticsGridSize(p.unit,&w,&h)||w<=0||h<=0||w>64||h>64)return;
    for(int y=0;y<h;++y)for(int x=0;x<w && n<256;++x){
        void* u=FindCharacterAtPosition(p.unit,{x,y});
        if(u!=p.unit && MoundSmallMover(u) && ReadCharacterGeneration(u,&gen[n]))units[n++]=u;
    }
    for(int i=0;i<n;++i){
        if(!CharacterGenerationIs(p.unit,p.unit_generation)||UnitIsDead(p.unit))break;
        if(CharacterGenerationIs(units[i],gen[i]) && ReadBattleKey(units[i])==p.battle && MoundSmallMover(units[i]))
            MoundApproach(units[i],p.unit,false);
    }
}
void* VacuumLoad(void* u) {
    const auto& p=g_vacuum;
    return MoundSameTurn(p,u) && !p.done && p.enemy && CharacterGenerationIs(p.enemy,p.enemy_generation) &&
        ReadBattleKey(p.enemy)==p.battle && MoundSmallMover(p.enemy) && ClairEnemy(u,p.enemy)?p.enemy:nullptr;
}
bool VacuumAllowed(void* a,std::uint64_t target) {
    if(!MoundGearCast(a,"REATVacuumUse"))return true;
    void* u=AbilityCaster(a); BoardPosition t{};
    if(!u || !ReadBoardPosition(target,&t) || MoundNewBlocked(a,u))return false;
    void* v=FindCharacterAtPosition(u,t);
    if(!v || !ClairEnemy(u,v))return false;
    if(void* load=VacuumLoad(u))return load!=v;
    return MoundSmallMover(v) && !ClairUnitIsBoss(v);
}
void VacuumLaunch(std::uintptr_t payload){
    GearPending p{};
    if(!GearTake(payload,&p) || UnitIsDead(p.wearer) || !ClairEnemy(p.wearer,p.unit))return;
    void* victim=FindCharacterAtPosition(p.wearer,{p.dx,p.dy});
    std::uint64_t gen=0;
    if(!victim || victim==p.unit || !ClairEnemy(p.wearer,victim) || !ReadCharacterGeneration(victim,&gen))return;
    if(!MoundApproach(p.unit,victim,true) || !CharacterGenerationIs(p.wearer,p.wearer_generation))return;
    if(CharacterGenerationIs(victim,gen) && !UnitIsDead(victim))DealReflectedDamage(victim,p.wearer,3);
    if(CharacterGenerationIs(p.unit,p.unit_generation) && !UnitIsDead(p.unit) && CharacterGenerationIs(p.wearer,p.wearer_generation))
        DealReflectedDamage(p.unit,p.wearer,3);
}
void VacuumPull(std::uintptr_t payload){
    GearPending p{};
    if(GearTake(payload,&p) && !UnitIsDead(p.wearer) && ClairEnemy(p.wearer,p.unit))MoundApproach(p.unit,p.wearer,false);
}
void MoundNewTrigger(void* a,void* u,const void* act) {
    if(!u || GearPreviewUnit(u) || MoundNewBlocked(a,u))return;
    bool bell=MoundGearCast(a,"REATDinnerBellUse");
    if(!bell && !MoundGearCast(a,"REATVacuumUse"))return;
    LaserPick p{}; p.unit=u; p.turn=g_turn_number; p.battle=ReadBattleKey(u);
    if(!p.battle || !ReadCharacterGeneration(u,&p.generation))return;
    if(bell){
        if(GearQueue(u,u,0,0,&MoundRingBell))g_dinner=p;
        return;
    }
    std::uint64_t target=0; BoardPosition t{};
    if(!ReadAt(act,0x10,&target)||!VacuumAllowed(a,target)||!ReadBoardPosition(target,&t))return;
    p.enemy=FindCharacterAtPosition(u,t);
    if(!ReadCharacterGeneration(p.enemy,&p.enemy_generation))return;
    if(void* load=VacuumLoad(u)){
        g_vacuum.done=true;
        if(!GearQueue(load,u,t.x,t.y,&VacuumLaunch))g_vacuum.done=false;
    }else{
        if(GearQueue(p.enemy,u,0,0,&VacuumPull))g_vacuum=p;
    }
}
struct PadSpot { void* battle; void* owner; std::uint64_t generation; BoardPosition tile; int round; };
PadSpot g_pad_spots[128]={};
unsigned g_pad_next=0;
bool PadCurrent(const PadSpot& s,void* battle,int round){
    return s.owner && s.battle==battle && round>=s.round && round<=s.round+1 &&
        CharacterGenerationIs(s.owner,s.generation) && ReadBattleKey(s.owner)==battle;
}
void PadMove(void* u,BoardPosition old){
    if(!u || GearPreviewUnit(u) || !ShieldUnitCatData(u) || UnitIsDead(u))return;
    void* battle=ReadBattleKey(u); int round=BattleRound(u);
    BoardPosition here{}; int w,h;
    if(!battle || round<1 || !ReadTacticsGridSize(u,&w,&h) || !ReadTacticsPosition(FindCharacterTacticsObject(u),&here))return;
    bool warm=false;
    bool wear=UnitWearsGear(u,"REATHeatingPad") && old.x>=0 && old.y>=0 && old.x<w && old.y<h;
    for(auto& s:g_pad_spots)if(PadCurrent(s,battle,round)){
        if(s.tile.x==here.x && s.tile.y==here.y){s={};warm=true;}
        else if(wear && s.tile.x==old.x && s.tile.y==old.y)s={};
    }
    std::uint64_t gen=0;
    if(wear && ReadCharacterGeneration(u,&gen))g_pad_spots[g_pad_next++%128]={battle,u,gen,old,round};
    if(warm)DispatchVanillaEffect(u,"RefreshActPoints",1,u);
}
bool PadVisible(){
    if(!g_pad_next || !g_panel_turn_unit)return false;
    void* battle=ReadBattleKey(g_panel_turn_unit);
    int round=BattleRound(g_panel_turn_unit);
    for(const auto& s:g_pad_spots)if(PadCurrent(s,battle,round))return true;
    return false;
}
void DrawPadTiles(int width,int height){
    ForecastCam cam{};
    if(!ForecastReadCam(g_panel_turn_unit,width,height,&cam)||!BeginShaderLayer(width,height))return;
    const OverlayColor fill={1.f,.42f,.08f,.36f};
    void* battle=ReadBattleKey(g_panel_turn_unit); int round=BattleRound(g_panel_turn_unit);
    for(const auto& s:g_pad_spots)if(PadCurrent(s,battle,round)){
        float x[4],y[4];
        if(!ForecastTileCorners(cam,s.tile,x,y))continue;
        OverlayTriangle(x[0],y[0],fill,x[1],y[1],fill,x[2],y[2],fill);
        OverlayTriangle(x[0],y[0],fill,x[2],y[2],fill,x[3],y[3],fill);
    }
    EndShaderLayer();
}
