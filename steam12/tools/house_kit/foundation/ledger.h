#pragma once
#include "../planner.h"
#include <map>
#include <string>
#include <tuple>

namespace house_kit {
using Id=std::uint64_t;
enum class Phase : unsigned { Empty, Boarding, Away, Pending, Returned, Abandoned, Lost };
enum class Op : unsigned { Begin=1, Home, Party, Launch, Plan, Confirm, Cancel, Return, Abandon, Loss };
struct Entry {
    Op op{};
    Id campaign=0,trip=0,combat=0,actor=0,target=0,other=0,item=0,room=0,rule=0,roll=0;
};
inline bool same(const Entry& a,const Entry& b){
    return std::tie(a.campaign,a.trip,a.combat,a.actor,a.target,a.other,a.item,a.room,a.rule,a.roll)==
           std::tie(b.campaign,b.trip,b.combat,b.actor,b.target,b.other,b.item,b.room,b.rule,b.roll);
}
enum class Result { Accepted, Foreign, WrongPhase, Duplicate, Invalid, Capacity, Mismatch };
struct Ledger {
    Id campaign=0,trip=0;
    Phase phase=Phase::Empty;
    std::map<Id,Entry> home;
    std::set<Id> party,workers,encounters;
    std::vector<Entry> completed;
    Entry pending{};
    bool closed()const{return phase==Phase::Returned || phase==Phase::Abandoned || phase==Phase::Lost;}
    bool resident(Id id)const{return home.count(id) && !party.count(id);}
    Result apply(const Entry& e){
        using R=Result;
        if(!e.campaign || !e.trip || (campaign && campaign!=e.campaign)) return R::Foreign;
        const Entry blank{e.op,e.campaign,e.trip};
        if(e.op==Op::Begin){
            if(!same(e,blank))return R::Invalid;
            if(phase!=Phase::Empty && !closed())return R::WrongPhase;
            if(e.trip<=trip)return R::Duplicate;
            *this=Ledger{}; campaign=e.campaign;trip=e.trip;phase=Phase::Boarding;
            return R::Accepted;
        }
        if(!campaign || trip!=e.trip)return R::Foreign;
        if(phase==Phase::Boarding){
            if(e.op==Op::Launch){
                if(party.empty() || !same(e,blank))return R::Invalid;
                phase=Phase::Away;return R::Accepted;
            }
            if(e.op!=Op::Party && e.op!=Op::Home)return R::WrongPhase;
            if(!e.actor || e.combat || e.target || e.other || e.item || e.roll)return R::Invalid;
            if(e.op==Op::Party){
                if(e.room || e.rule)return R::Invalid;
                if(party.size()>=256)return R::Capacity;
                return party.insert(e.actor).second?R::Accepted:R::Duplicate;
            }
            if(!e.room || !e.rule)return R::Invalid;
            if(home.size()>=256)return R::Capacity;
            return home.emplace(e.actor,e).second?R::Accepted:R::Duplicate;
        }
        if(phase==Phase::Pending){
            if(e.op!=Op::Confirm && e.op!=Op::Cancel)return R::WrongPhase;
            if(!same(e,pending))return R::Mismatch;
            encounters.insert(e.combat);
            if(e.op==Op::Confirm){
                if(e.actor)workers.insert(e.actor);
                completed.push_back(e);
            }
            pending={};phase=Phase::Away;return R::Accepted;
        }
        if(phase!=Phase::Away)return R::WrongPhase;
        if(e.op==Op::Plan){
            if(!e.combat || e.roll>99)return R::Invalid;
            if(encounters.count(e.combat) || (e.actor && workers.count(e.actor)))return R::Duplicate;
            if(!e.actor){
                if(e.room || e.target || e.other || e.item || e.rule)return R::Invalid;
            }else{
                if(!resident(e.actor))return R::Invalid;
                auto& actor=home.at(e.actor);
                if(actor.room!=e.room || actor.rule!=e.rule)return R::Mismatch;
                if(e.target && (!resident(e.target) || e.target==e.actor))return R::Invalid;
                if(e.other && (!e.target || !resident(e.other) || e.other==e.actor || e.other==e.target))return R::Invalid;
            }
            pending=e;phase=Phase::Pending;return R::Accepted;
        }
        if(!same(e,blank))return R::Invalid;
        if(e.op==Op::Return)phase=Phase::Returned;
        else if(e.op==Op::Abandon)phase=Phase::Abandoned;
        else if(e.op==Op::Loss)phase=Phase::Lost;
        else return R::WrongPhase;
        return R::Accepted;
    }
};
enum class Evidence { Unknown, ProvenApplied, ProvenAbsent };
inline std::optional<Entry> reconcile(const Ledger& state,Evidence evidence){
    if(state.phase!=Phase::Pending || (evidence!=Evidence::ProvenApplied && evidence!=Evidence::ProvenAbsent))
        return std::nullopt;
    Entry answer=state.pending;
    answer.op=evidence==Evidence::ProvenApplied?Op::Confirm:Op::Cancel;
    return answer;
}
using Frame=std::array<std::uint8_t,108>;
inline Frame encode(const Entry& e,Id seq,std::uint32_t previous){
    Frame bytes{}; unsigned n=0;
    auto put=[&](Id x,int len){while(len--){bytes[n++]=static_cast<std::uint8_t>(x);x>>=8;}};
    put(0x314a5248,4);put(seq,8);put(previous,4);put(unsigned(e.op),4);
    for(Id x:{e.campaign,e.trip,e.combat,e.actor,e.target,e.other,e.item,e.room,e.rule,e.roll}) put(x,8);
    put(0,4);
    put(house_rework::Hash(bytes.data(),104),4);return bytes;
}
inline bool decode(const Frame& b,Id seq,std::uint32_t previous,Entry& output){
    unsigned n=0;
    auto get=[&](int len){Id x=0;for(int i=0;i<len;++i)x|=Id(b[n++])<<(i*8);return x;};
    if(get(4)!=0x314a5248 || get(8)!=seq || get(4)!=previous)return false;
    unsigned op=unsigned(get(4));if(!op || op>unsigned(Op::Loss))return false;
    Entry e{static_cast<Op>(op)};
    for(auto x:{&e.campaign,&e.trip,&e.combat,&e.actor,&e.target,&e.other,&e.item,&e.room,&e.rule,&e.roll})*x=get(8);
    if(get(4) || get(4)!=house_rework::Hash(b.data(),104))return false;
    output=e;return true;
}
}
