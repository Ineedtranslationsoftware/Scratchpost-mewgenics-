#pragma once
#include "../../src/house/house_rework_contract.h"
#include "../../src/house/mound_state.h"
#include <vector>
#include <algorithm>
#include <string_view>
#include <optional>
#include <set>
#include "rules.h"

namespace house_plan {
using Id = std::uint64_t;
enum class Override { None, Rabies, Depression };
inline std::string_view job(std::string_view collar,int combo,Override condition) {
    if(combo<0 || combo>50) return {};
    if(condition==Override::Rabies) return "Bully";
    if(condition==Override::Depression) return "Hermit";
    for(auto s: signatures) if(s.collar==collar && s.combo==combo) return s.job;
    return defaults[combo];
}
struct Cat { Id id; bool drafted, eligible, priority; };
struct Ping { Id combat, actor; int importance; };
struct Run {
    Id campaign, expedition;
    std::vector<Ping> history;
    bool closed=false;
    std::optional<Id> preview(Id save,Id trip,Id win,int roll,const std::vector<Cat>& cats) const {
        if(!save || !trip || !win || save!=campaign || trip!=expedition || closed || roll<0 || roll>=100)
            return std::nullopt;
        std::set<Id> used,seen;
        for(auto p: history) {
            if(p.combat==win) return std::nullopt;
            used.insert(p.actor);
        }
        Id first=0,urgent=0;
        for(auto c: cats) {
            if(!c.id || !seen.insert(c.id).second) return std::nullopt;
            if(c.drafted || !c.eligible || used.count(c.id)) continue;
            if(!first) first=c.id;
            if(c.priority && !urgent) urgent=c.id;
        }
        return roll<25 ? Id(0) : (urgent ? urgent : first);
    }
    bool record(Id save,Id trip,Ping p,int roll,const std::vector<Cat>& cats) {
        if(preview(save,trip,p.combat,roll,cats)!=p.actor) return false;
        history.push_back(p);
        return true;
    }
    std::vector<Ping> highlights() const {
        auto list=history;
        std::stable_sort(list.begin(),list.end(),[](Ping a,Ping b){return a.importance>b.importance;});
        if(list.size()>4) list.resize(4);
        return list;
    }
};
struct Residence {
    Id room=0,cycle=0;
    unsigned streak=0;
    bool advance(Id serial,Id current) {
        if(serial<=cycle) return false;
        streak=!current ? 0 : current==room && serial==cycle+1 ? (streak>=2?2:streak+1) : 1;
        room=current; cycle=serial;
        return true;
    }
    bool local() const {return streak>=2;}
};
inline std::optional<mound::CampaignState> claim(const mound::CampaignState& live,
    int slot,int choice,Id uid,bool unlocked,bool returned,bool busy) {
    if(busy) return std::nullopt;
    for(auto a:live.areas) if(a.item_uid==uid) return std::nullopt;
    auto candidate=live;
    if(!mound::RecordClaim(candidate,slot,choice,uid,unlocked,returned,busy)) return std::nullopt;
    return candidate;
}
}

namespace house_plan {
inline std::string_view titleKey(std::string_view collar,int combo) {
    if(combo>=0 && combo<=50)
        for(int i=0;i<14;++i) if(collars[i]==collar) return titleKeys[i][combo];
    return {};
}
}
