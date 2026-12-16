#pragma once
#include <cstdint>
#include <string>
namespace playtest {
struct Chord {bool latched=false,suppress_tab=false;};
inline bool KeyDown(Chord& s,int key,bool tab,bool f8,bool repeated){
    if((key!=9 && key!=119)||!tab||!f8||repeated||s.latched)return false;
    s.latched=true;s.suppress_tab=true;return true;
}
inline void KeyUp(Chord& s,int key){if(key==9||key==119)s.latched=false;if(key==9)s.suppress_tab=false;}
struct Fixture {std::uint8_t choice=0;std::uint64_t uid=0;};
struct Session {bool tools=false;Fixture fixtures[24]={};};
inline bool Arm(Session& s,int slot,int choice,std::uint64_t uid){
    if(!s.tools||slot<0||slot>=24||choice<1||choice>3||!uid)return false;
    s.fixtures[slot]={static_cast<std::uint8_t>(choice),uid};return true;
}
inline bool Override(const Session& s,int slot,Fixture& out){
    if(!s.tools||slot<0||slot>=24||!s.fixtures[slot].choice||!s.fixtures[slot].uid)return false;
    out=s.fixtures[slot];return true;
}
enum Result {NotRun,Passed,Failed,Blocked};
inline bool ValidResult(int r){return r>=NotRun&&r<=Blocked;}
inline void CsvField(std::string& out,const char* value){out+='"';for(const char* p=value?value:"";*p;++p){out+=*p;if(*p=='"')out+='"';}out+='"';}
}
