#pragma once
#include "ledger.h"
namespace house_kit {
enum class Shape { Actor, Room, One, Two, CrossRoom, Adjacent, Floor, Furnishing, Grave, Reaction };
enum Capability : unsigned { Care=1, Bond=2, Move=4, Inventory=8, Training=16, Scene=32,
    Fight=64, Temporary=128, Spawn=256, Resource=512, Copy=1024, Guard=2048 };
struct Recipe {std::string_view job;Shape shape;unsigned needs;};
using S=Shape;
inline constexpr Recipe recipes[]={
    {"Groomer",S::One,Care},{"Sparrer",S::One,Training|Temporary},
    {"Rummager",S::Room,Inventory|Spawn},{"Klepto",S::One,Inventory},
    {"Bully",S::Room,Temporary|Fight},{"Weirdo",S::Room,Scene|Temporary},
    {"Hermit",S::Actor,Care},{"Loafer",S::Room,Scene|Temporary},
    {"Bouncer",S::Reaction,Guard|Fight},{"Watchcat",S::Reaction,Guard|Inventory|Bond},
    {"Door-Popper",S::Adjacent,Move},{"Trash Gobbler",S::Floor,Inventory|Temporary},
    {"Instigator",S::Two,Bond},{"Wingcat",S::Two,Bond},{"Copycat",S::One,Copy},
    {"Clinger",S::Room,Bond|Temporary},{"Shredder",S::Furnishing,Temporary|Scene},
    {"Hoarder",S::Room,Inventory|Guard|Temporary},
    {"Alley Trader",S::Floor,Inventory|Resource},{"Stray Magnet",S::Room,Spawn},
    {"Pit Boss",S::Two,Fight|Training},{"Spotter",S::One,Training|Temporary},
    {"Scrap Stripper",S::Floor,Inventory|Resource},{"Duct-Tape Medic",S::One,Care|Temporary},
    {"Chiropractor",S::One,Care|Temporary},{"Vow Enforcer",S::Reaction,Guard|Temporary},
    {"Exterminator",S::Room,Care|Spawn},{"Window Sniper",S::Room,Spawn|Inventory},
    {"Catnip Grower",S::Room,Spawn|Bond},{"Composter",S::Floor,Inventory|Spawn},
    {"Sleep-Floater",S::Room,Move|Inventory},{"Brainwasher",S::Two,Bond},
    {"Miracle Licker",S::One,Care},{"Exorcist",S::Room,Bond|Care|Scene},
    {"Vent Goblin",S::CrossRoom,Inventory},{"Black Market Fence",S::Floor,Inventory|Resource},
    {"Doorstop",S::Reaction,Guard},{"Living Couch",S::Room,Temporary},
    {"Microwave Wizard",S::Floor,Inventory|Spawn},{"Mana Hack",S::Room,Spawn},
    {"Grave Penpal",S::Grave,Scene|Care},{"Rat Reanimator",S::Floor,Inventory|Temporary},
    {"Mystery Chef",S::Two,Inventory|Temporary},{"Scrap Butcher",S::Reaction,Fight|Spawn},
    {"Hat Swapper",S::Room,Inventory},{"Class Clown",S::Two,Guard|Fight|Bond}
};
inline const Recipe* recipe(std::string_view name){
    for(auto& r:recipes)if(r.job==name)return &r;
    return nullptr;
}
struct Member {
    Id id=0,room=0;
    bool home=false,available=false;
    unsigned injuries=0;
    bool stressed=false,kitten=false;
    std::optional<unsigned> level;
};
using Pair=std::pair<Id,Id>;
inline Pair ordered(Id a,Id b){return a<b ? Pair{a,b}:Pair{b,a};}
struct World {
    std::map<Id,Member> cats;
    std::map<Pair,float> bonds;
    std::set<Pair> doors;
    bool invalid=false;
    bool add(Member m){
        if(!m.id || (m.home && !m.room) || !cats.emplace(m.id,m).second)invalid=true;
        return !invalid;
    }
    bool connect(Id a,Id b,float score){
        if(!cats.count(a)||!cats.count(b)||a==b||house_rework::Relationship(score)==house_rework::Tier::Unknown ||
           !bonds.emplace(ordered(a,b),score).second)invalid=true;
        return !invalid;
    }
    const Member* find(Id id)const{
        auto i=cats.find(id);
        if(invalid || i==cats.end() || !i->second.home || !i->second.available)return nullptr;
        return &i->second;
    }
    house_rework::Tier tier(Id a,Id b)const{
        auto i=bonds.find(ordered(a,b));
        return invalid||i==bonds.end()?house_rework::Tier::Unknown:house_rework::Relationship(i->second);
    }
    std::vector<Id> candidates(Id actor,bool elsewhere=false)const{
        std::vector<Id> out;
        const auto* a=find(actor);if(!a)return out;
        for(const auto& p:cats){
            auto& b=p.second;
            if(b.id!=actor && find(b.id) && (a->room!=b.room)==elsewhere)out.push_back(b.id);
        }
        return out;
    }
    template<class Accept> std::vector<Pair> pairs(Id actor,Accept ok)const{
        auto ids=candidates(actor);
        std::vector<Pair> out;
        for(size_t i=0;i<ids.size();++i)for(size_t j=i+1;j<ids.size();++j)
            if(ok(ids[i],ids[j],tier(ids[i],ids[j])))out.emplace_back(ids[i],ids[j]);
        return out;
    }
    std::vector<Id> patients(Id actor)const{
        auto ids=candidates(actor);
        ids.erase(std::remove_if(ids.begin(),ids.end(),[&](Id id){
            const auto& m=cats.at(id);return !m.injuries && !m.stressed;
        }),ids.end());return ids;
    }
    std::vector<Id> pupils(Id actor,bool allowKitten)const{
        auto ids=candidates(actor);
        ids.erase(std::remove_if(ids.begin(),ids.end(),[&](Id id){
            auto& a=cats.at(actor);auto& b=cats.at(id);
            return !(allowKitten && b.kitten) && !(a.level && b.level && *b.level<*a.level);
        }),ids.end());return ids;
    }
    std::vector<Id> ties(Id actor)const{
        using T=house_rework::Tier;
        std::vector<Id> ids;
        if(!find(actor))return ids;
        for(auto& p:cats){
            auto t=tier(actor,p.first);
            if(find(p.first)&&p.first!=actor&&t!=T::Unknown&&t!=T::Neutral)ids.push_back(p.first);
        }
        auto strength=[&](Id id){return std::fabs(bonds.at(ordered(actor,id)));};
        std::stable_sort(ids.begin(),ids.end(),[&](Id a,Id b){return strength(a)>strength(b);});
        if(ids.size()>4)ids.resize(4);
        return ids;
    }
    bool adjacent(Id actor,Id destination)const{
        auto a=find(actor);
        return a && destination && destination!=a->room && doors.count(ordered(a->room,destination));
    }
};
struct Location {
    Id owner,slot;
    bool operator<(const Location& b)const{return std::tie(owner,slot)<std::tie(b.owner,b.slot);}
    bool operator==(const Location& b)const{return owner==b.owner && slot==b.slot;}
};
struct Transfer {Id item;Location from,to;};
using Slots=std::map<Location,Id>;
inline std::optional<Slots> stageTransfers(const Slots& live,const std::set<Location>& allowed,
    const std::set<Id>& locked,const std::vector<Transfer>& requests){
    if(requests.empty())return std::nullopt;
    std::set<Id> seen;
    for(auto& row:live)if(!row.first.owner || !row.second || !seen.insert(row.second).second)return std::nullopt;
    auto next=live;
    for(auto& r:requests){
        auto i=next.find(r.from);
        if(i==next.end() || i->second!=r.item || r.from==r.to || !r.to.owner || !allowed.count(r.to) ||
           !allowed.count(r.from) || locked.count(r.item))return std::nullopt;
        next.erase(i);
    }
    for(auto& r:requests)if(!next.emplace(r.to,r.item).second)return std::nullopt;
    return next;
}
}
