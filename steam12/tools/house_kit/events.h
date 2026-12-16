#pragma once
#include <cstdint>
namespace house_plan {
struct Preview {
    std::uint64_t expedition,combat,actor;
    int combo;
    const char* job;
    char room[32];
};
struct Receipt { int slot,choice; std::uint64_t uid; };
template<class T> struct Feed {
    using Listener=void(*)(const T&);
    Listener listeners[12]{};
    unsigned count=0;
    bool sending=false;
    bool subscribe(Listener fn) {
        if(!fn || sending) return false;
        for(unsigned i=0;i<count;++i) if(listeners[i]==fn) return true;
        if(count>=12) return false;
        listeners[count++]=fn;
        return true;
    }
    void publish(const T& event) {
        if(sending) return;
        sending=true;
        for(unsigned i=0;i<count;++i) listeners[i](event);
        sending=false;
    }
};
struct TurnGate {
    bool armed=false;
    void turn(){armed=true;}
    bool consume(){bool ok=armed; armed=false; return ok;}
};
}
