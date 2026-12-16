struct LabDose{long long cat;char original[64];char borrowed[64];};
bool LabBits(long long day,LabDose& dose,bool store){
    auto bytes=reinterpret_cast<unsigned char*>(&dose);
    char key[96];
    for(int i=0;i<static_cast<int>(sizeof(dose));++i){
        if(!store)bytes[i]=0;
        for(int bit=0;bit<8;++bit){
            if(store && !(bytes[i] & (1<<bit)))continue;
            wsprintfA(key,"REATLab_%I64d_%d",day,i*8+bit);
            if(store)SaveSetFlag(key);
            else if(SaveHasFlag(key))bytes[i]|=static_cast<unsigned char>(1<<bit);
        }
        if(i>=8 && !bytes[i]){
            if(i<72)i=71;
            else break;
        }
    }
    return dose.cat>0 && dose.original[0] && !dose.original[63] && dose.borrowed[0] && !dose.borrowed[63];
}
bool LabRead(char* data,char* text){
    std::uint64_t n=0;
    return data && !data[kCatDataDeadOffset] && ReadAt(data,kCatDataClassStringOffset+0x10,&n) && n && n<64 &&
        StdStringReadValue(data+kCatDataClassStringOffset,text,64) && text[0];
}
void LabRestore(){
    const long long day=SoapCurrentDay();
    for(long long d=day;d>=0 && d>=day-1;--d){
        char used[80],done[80];wsprintfA(used,"REATLabOn_%I64d",d);wsprintfA(done,"REATLabBack_%I64d",d);
        if(!g_string_assign || !SaveHasFlag(used) || SaveHasFlag(done))continue;
        LabDose dose{};
        if(!LabBits(d,dose,false))continue;
        char* cat=HouseClassData(dose.cat);
        if(!cat || !IsWritableAddress(cat+kCatDataClassStringOffset,sizeof(GameString)))continue;
        auto field=cat+kCatDataClassStringOffset;
        if(StdStringEquals(field,dose.borrowed))g_string_assign(field,dose.original,StringLength(dose.original));
        if(!StdStringEquals(field,dose.borrowed))SaveSetFlag(done);
    }
}
void LabDepart(const ButchDepartCats* party){
    if(!g_setting_enable_wip || !party || !IsReadableAddress(party,sizeof(*party)) || party->count<2 ||
       party->count>party->capacity || party->count>kTrenchMaxParty || !IsReadableAddress(party->ids,party->count*sizeof(*party->ids)) ||
       MoundTrenchHouseBossNext() || !MoundAreaGrid(g_radio.house,4,1) || !LabReady())return;
    long long day=SoapCurrentDay(); char used[80]; wsprintfA(used,"REATLabOn_%I64d",day);
    if(day<0 || SaveHasFlag(used))return;
    for(unsigned i=0;i<party->count;++i){
        LabDose dose{};dose.cat=static_cast<long long>(party->ids[i]);
        char* cat=HouseClassData(dose.cat);
        if(!LabRead(cat,dose.original)||!IsWritableAddress(cat+kCatDataClassStringOffset,sizeof(GameString))||
           SoapFirstOpenPassiveSlot(cat,2,4)<0)continue;
        for(unsigned j=0;j<party->count;++j){
            if(j==i || !LabRead(HouseClassData(party->ids[j]),dose.borrowed) || TextEquals(dose.borrowed,"Colorless") ||
               TextEquals(dose.original,dose.borrowed))continue;
            const char* disorder=MoundPickNewDisorder(cat);
            LabDose check{};
            if(!disorder || !LabBits(day,dose,true) || !LabBits(day,check,false) || check.cat!=dose.cat ||
               !TextEquals(check.original,dose.original) || !TextEquals(check.borrowed,dose.borrowed))return;
            SaveSetFlag(used);
            if(!SaveHasFlag(used) || !HouseLawAddDisorder(cat,disorder,false))return;
            g_string_assign(cat+kCatDataClassStringOffset,dose.borrowed,StringLength(dose.borrowed));
            Log(kOwner,"lab: borrowed a teammate's class for this trip");
            return;
        }
    }
}
