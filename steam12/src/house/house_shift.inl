#include "../../tools/house_kit/events.h"
#include "../../tools/house_kit/pair_preview.h"
house_plan::Feed<house_plan::Preview> g_house_previews;
house_plan::Feed<house_plan::Receipt> g_house_claims;
bool g_shift_toasts=false;
ULONGLONG g_shift_until=0;
char g_shift_text[128]{};
void HousePreviewToast(const house_plan::Preview& p) {
    if(!g_shift_toasts) return;
    wsprintfA(g_shift_text,"House preview | %s | %s",p.actor?p.room:"Home",p.job);
    g_shift_until=GetTickCount64()+2500;
}
struct ShiftResident {
    house_plan::Id id;
    int combo;
    const char* job;
    char room[32];
};
struct ShiftPairPreview {
    const char* job;
    std::uint64_t worker, first, second;
    float delta;
};
struct ShiftState {
    house_plan::Run run{};
    ShiftResident home[256]{};
    unsigned count=0;
    std::vector<ShiftPairPreview> pair_previews{};
    house_kit::World pair_world{};
    const void* save=nullptr;
    house_plan::TurnGate gate;
    bool invalid=false;
    const char* status="Waiting for departure";
};
ShiftState g_shift;
#include "shift_details.inl"
struct ShiftReceipt { const void* save; int slot,choice; std::uint64_t uid; };
ShiftReceipt g_shift_receipt{};
void HouseShiftReset() {
    g_shift=ShiftState{};
    g_shift_care.clear(); g_shift_doors.clear(); g_shift_doors_known=false;
    g_shift_until=0;
    g_house_previews.subscribe(HousePreviewToast);
    g_shift.save=PostCreatorProgression();
    g_shift.status="Waiting for party";
}
void HouseShiftCapture(const SoapCat& cat,const char* room) {
    auto& s=g_shift;
    const int i=cat.bond_idx;
    if(cat.id<=0 || !cat.data || i<0 || i>=kMaxBondCats || s.count>=256 || !BondsReady() || g_bonds.cats[i].id!=cat.id) return;
    auto& out=s.home[s.count++];
    out.id=static_cast<std::uint64_t>(cat.id);
    out.combo=HouseCombo(i,cat.data);
    lstrcpynA(out.room,room,sizeof(out.room));
    std::string_view collar;
    const char* field=cat.data+kCatDataClassStringOffset;
    if(IsReadableAddress(field,0x20)) {
        for(auto label:house_plan::collars) if(StdStringEquals(field,label.data())) collar=label;
        if(StdStringEquals(field,"Colorless")) collar="Collarless";
        if(StdStringEquals(field,"Medic")) collar="Cleric";
    }
    out.job=house_plan::job(collar,out.combo,HouseCondition(cat.data)).data();
    if(!out.job) s.invalid=true;
}
void HouseShiftDepart(const CatTalkParty& party,std::uint64_t serial) {
    auto& s=g_shift;
    if(!party.count || party.count>kCatTalkMaxParty || !s.save || s.save!=PostCreatorProgression() || s.invalid) {
        s.status="Missing party, identity or job"; return;
    }
    std::set<std::uint64_t> away,seen;
    for(unsigned i=0;i<party.count;++i)
        if(!party.cats[i] || !away.insert(party.cats[i]).second) {s.status="Invalid party";return;}
    unsigned n=0;
    for(unsigned i=0;i<s.count;++i) {
        const auto id=s.home[i].id;
        if(away.count(id)) continue;
        if(!seen.insert(id).second) {s.status="Duplicate resident";return;}
        s.home[n++]=s.home[i];
    }
    s.count=n;
    auto capturePairs=[&]() {
    if(!BondsReady()) return;
    s.pair_world=house_kit::World{};
    s.pair_previews.clear();
    std::map<house_kit::Id,std::string> room_names;
    for(unsigned i=0;i<s.count;++i) {
        const auto& resident=s.home[i];
        const auto* fact=ShiftCareFor(resident.id);
        if(!fact || !fact->available) continue;
        if(!resident.room[0]) { return; }
        house_kit::Id room=14695981039346656037ull;
        for(const unsigned char* p=reinterpret_cast<const unsigned char*>(resident.room);*p;++p)
            room=(room^*p)*1099511628211ull;
        if(!room) { return; }
        auto prior=room_names.find(room);
        if(prior!=room_names.end() && prior->second!=resident.room) {
            return;
        }
        room_names.emplace(room,resident.room);
        if(!s.pair_world.add({resident.id,room,true,true,0,false,false,std::nullopt})) {
            return;
        }
    }
    std::map<house_kit::Id,int> bond_indexes;
    for(unsigned i=0;i<s.count;++i) {
        const auto id=s.home[i].id;
        if(!s.pair_world.find(id))continue;
        const int bi=BondIndex(static_cast<long long>(id));
        if(bi<0 || bi>=kMaxBondCats || !g_bonds.cats[bi].used ||
           static_cast<std::uint64_t>(g_bonds.cats[bi].id)!=id) {
            return;
        }
        bond_indexes.emplace(id,bi);
    }
    for(auto a=bond_indexes.begin();a!=bond_indexes.end();++a) {
        auto b=a; ++b;
        for(;b!=bond_indexes.end();++b) {
            if(s.pair_world.cats.at(a->first).room!=s.pair_world.cats.at(b->first).room)continue;
            const float score=g_bonds.bond[a->second][b->second];
            const float reverse=g_bonds.bond[b->second][a->second];
            if(!std::isfinite(score) || !std::isfinite(reverse) || score!=reverse) {
                return;
            }
            if(score==kNoBond) continue;
            if(!s.pair_world.connect(a->first,b->first,score)) {
                return;
            }
        }
    }
    std::set<house_kit::Id> party_ids;
    for(unsigned i=0;i<party.count;++i) party_ids.insert(party.cats[i]);
    for(unsigned i=0;i<s.count;++i) {
        const auto& worker=s.home[i];
        std::vector<house_kit::Selection> selected;
        if(lstrcmpA(worker.job,"Wingcat")==0)
            selected=house_kit::wingcat(s.pair_world,worker.id,party_ids);
        else if(lstrcmpA(worker.job,"Instigator")==0)
            selected=house_kit::instigator(s.pair_world,worker.id,party_ids);
        if(!selected.empty()){
            const auto& choice=selected.front();
            s.pair_previews.push_back({worker.job,worker.id,choice.pair.first,choice.pair.second,choice.proposed_delta});
        }
    }
    };
    capturePairs();
    s.run.campaign=reinterpret_cast<std::uintptr_t>(s.save);
    s.run.expedition=serial;
    s.status="Away";
}
void HouseShiftClose(const char* why) {
    g_shift.gate.consume(); g_shift.run.closed=true; g_shift.status=why;
}
bool HouseShiftLive() {
    auto& s=g_shift;
    if(!g_setting_house_enabled || !g_setting_enable_wip || !s.run.expedition || s.run.closed) return false;
    if(s.save!=PostCreatorProgression()) {HouseShiftClose("Campaign changed");return false;}
    return true;
}
void HouseShiftLifecycle(house_rework::Event event) {
    using E=house_rework::Event;
    if(!g_shift.run.expedition || g_shift.run.closed) return;
    if(event==E::ReturnAfter) HouseShiftClose("Returned");
    if(event==E::AbandonAfter) HouseShiftClose("Abandoned");
    if(event==E::Morning) HouseShiftClose("Back at home");
}
void HouseShiftTurn(void* character) {
    if(HouseShiftLive() && character && ReadBattleKey(character)) g_shift.gate.turn();
}
void HouseShiftVictory() {
    auto& s=g_shift;
    if(!HouseShiftLive() || !s.gate.consume()) return;
    auto& run=s.run;
    const std::uint64_t win=run.history.size()+1;
    const int roll=static_cast<int>(house_rework::TieHash(run.expedition,static_cast<int>(win))%100);
    std::vector<house_plan::Cat> roster;
    for(unsigned i=0;i<s.count;++i) roster.push_back({s.home[i].id,false,true,false});
    auto id=run.preview(run.campaign,run.expedition,win,roll,roster);
    if(!id || !run.record(run.campaign,run.expedition,{win,*id,*id?1:0},roll,roster)) return;
    const char* job="Ambient";
    for(unsigned i=0;i<s.count;++i) if(s.home[i].id==*id) job=s.home[i].job;
    char line[160];
    wsprintfA(line,"house preview: win=%I64u cat=%I64u job=%s",win,*id,job);
    Log(kOwner,line);
    house_plan::Preview event{run.expedition,win,*id,-1,job,{}};
    for(unsigned i=0;i<s.count;++i) if(s.home[i].id==*id) {
        event.combo=s.home[i].combo;
        lstrcpynA(event.room,s.home[i].room,sizeof(event.room));
    }
    g_house_previews.publish(event);
}
void HouseShiftClaim(int slot,int choice,std::uint64_t uid) {
    if(!g_setting_house_enabled || !g_setting_enable_wip || !uid || slot<0 || slot>=24 || choice<1 || choice>3) return;
    g_shift_receipt={PostCreatorProgression(),slot,choice,uid};
    if(g_shift_receipt.save) g_house_claims.publish({slot,choice,uid});
}
void HouseShiftPanel() {
    auto& s=g_shift;
    ImGui::Checkbox("Show preview for 2.5 seconds after victory",&g_shift_toasts);
    ImGui::TextWrapped("Do: Embark, win two fights and return. Check: drafted cats stay out and each worker appears once. Preview only.");
    if(s.save && s.save==PostCreatorProgression()) {
        ImGui::Text("%s | Turn seen: %s | Pings: %u",s.status,s.gate.armed?"yes":"no",unsigned(s.run.history.size()));
        if(s.run.expedition) {
            for(auto p:s.run.highlights()) {
                const char* job="Ambient";
                for(unsigned i=0;i<s.count;++i) if(s.home[i].id==p.actor) job=s.home[i].job;
                ImGui::Text("Fight %llu   %s   %llu",p.combat,job,p.actor);
            }
            if(ImGui::TreeNode("Home roster")) {
                for(unsigned i=0;i<s.count;++i) {
                    const auto& c=s.home[i];
                    ImGui::Text("%llu  %s  #%02d  %s",c.id,c.room,c.combo,c.job);
                    ShiftDetailsPanel(c);
                }
                ImGui::TreePop();
            }
            if(ImGui::TreeNode("Wingcat and Instigator - first eligible pair per worker")) {
                if(s.pair_previews.empty()) ImGui::TextUnformatted("No verified same-room pair is eligible.");
                for(const auto& p:s.pair_previews)
                    ImGui::Text("%s %llu: %llu and %llu (%+.0f preview)",p.job,p.worker,p.first,p.second,p.delta);
                ImGui::TextUnformatted("Dry run only. No bond changes are applied.");
                ImGui::TreePop();
            }
        }
    } else ImGui::TextUnformatted("No departure captured for this campaign.");
    const auto& r=g_shift_receipt;
    if(r.save && r.save==PostCreatorProgression())
        ImGui::Text("Last Mound claim: area %d choice %d UID %llu",r.slot,r.choice,r.uid);
    if(ImGui::TreeNode("Try a job combination")) {
        static int combo=15,collar=4,condition=0;
        ImGui::SliderInt("Combo",&combo,0,50);
        ImGui::SliderInt("Class",&collar,0,13);
        ImGui::Combo("Disorder",&condition,"None\0Rabies\0Depression\0");
        auto label=house_plan::collars[collar];
        ImGui::Text("%s / %s",label.data(),house_plan::job(label,combo,static_cast<house_plan::Override>(condition)).data());
        ImGui::TextUnformatted("Check: Fighter 15 gives Pit Boss. Rabies gives Bully.");
        ImGui::TreePop();
    }
}
