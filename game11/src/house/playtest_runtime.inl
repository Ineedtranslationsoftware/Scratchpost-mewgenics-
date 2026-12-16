#include "../debug/playtest_contract.h"
struct PlaytestRuntime {
    playtest::Session session;
    void* director;
    char campaign[MAX_PATH*2];
    std::uint64_t fort_uid,fort_day;
    std::uint8_t fort_bonus[5];
};
PlaytestRuntime g_playtest_runtime={};
bool PlaytestCampaignPath(char (&path)[MAX_PATH*2]){
    if(!RoomSettingsPath(PostCreatorDirector(),path))return false;
    path[lstrlenA(path)-lstrlenA(".reat_rooms")]=0;return true;
}
bool PlaytestEnsureCampaign(){
    char path[MAX_PATH*2];void* director=PostCreatorDirector();
    if(!director||!PlaytestCampaignPath(path)){g_playtest_runtime={};return false;}
    auto& t=g_playtest_runtime;
    if(t.director!=director||lstrcmpiA(t.campaign,path)!=0){t={};t.director=director;lstrcpynA(t.campaign,path,sizeof(t.campaign));}
    return true;
}
bool PlaytestOverride(int slot,playtest::Fixture& result){
    return g_playtest_runtime.session.tools&&PlaytestEnsureCampaign()&&playtest::Override(g_playtest_runtime.session,slot,result);
}
mound::AreaState MoundEffectArea(int slot){
    if(slot<0||slot>=mound::AreaCount)return {};
    playtest::Fixture test;
    if(PlaytestOverride(slot,test))return {test.choice,false,test.uid};
    return g_mound.save.campaign.areas[slot];
}
mound::Save MoundRuntimeSave(){
    auto copy=g_mound.save;playtest::Fixture test;
    if(PlaytestOverride(1,test)){
        copy.campaign.areas[1]={test.choice,false,test.uid};
        copy.fort_uid=g_playtest_runtime.fort_uid;copy.fort_day=g_playtest_runtime.fort_day;
        for(int i=0;i<5;++i)copy.fort_bonus[i]=g_playtest_runtime.fort_bonus[i];
    }
    return copy;
}
bool MoundPublishRuntimeSave(const mound::Save& candidate){
    playtest::Fixture test;
    if(PlaytestOverride(1,test)){
        g_playtest_runtime.fort_uid=candidate.fort_uid;g_playtest_runtime.fort_day=candidate.fort_day;
        for(int i=0;i<5;++i)g_playtest_runtime.fort_bonus[i]=candidate.fort_bonus[i];
        return true;
    }
    return MoundWrite(candidate);
}
unsigned MoundRuntimeFortBonus(int stat){
    if(stat<0||stat>=5)return 0;playtest::Fixture test;
    return PlaytestOverride(1,test)?g_playtest_runtime.fort_bonus[stat]:g_mound.save.fort_bonus[stat];
}

void MoundForgetGridCache(){}
