bool MoundFosterEarReady();
void MoundFosterEar(char* data);
bool MoundFosterReady() {
    return HouseLawBunkerReady() && HouseLawCoreReady() && MoundBreedingRewardReady() && MoundFosterEarReady();
}
bool MoundFosterMorning(void* house, const long long* ids, int count) {
    if (count < 0 || count >= kRoomResidentLimit-1 || !MoundFosterReady() || !MoundAreaGrid(house,23,1)) return false;
    const auto uid = MoundEffectArea(12).item_uid;
    const auto day = SoapCurrentDay();
    if (!uid || day < 0) return false;
    char flag[96];
    wsprintfA(flag,"REATClinicDay_%I64u_%I64d",uid,day);
    if (SaveHasFlag(flag)) return false;
    SaveSetFlag(flag);
    if (!SaveHasFlag(flag)) return false;
    int lo=0, hi=1;
    while (hi < (1<<30)) {
        wsprintfA(flag,"REATClinicCount_%I64u_%d",uid,hi);
        if (!SaveHasFlag(flag)) break;
        lo=hi; hi*=2;
    }
    while (hi-lo>1) {
        const int mid=lo+(hi-lo)/2;
        wsprintfA(flag,"REATClinicCount_%I64u_%d",uid,mid);
        if (SaveHasFlag(flag)) lo=mid; else hi=mid;
    }
    wsprintfA(flag,"REATClinicCount_%I64u_%d",uid,hi);
    SaveSetFlag(flag);
    if (hi%3 || !SaveHasFlag(flag)) return false;
    for (int i=0;i<count;++i) {
        wsprintfA(flag,"REATClinicCat_%I64d",ids[i]);
        if (!SaveHasFlag(flag)) continue;
        char* data=HouseClassData(ids[i]);
        if (!data || (!data[kCatDataDeadOffset] && HouseLawIsKitten(data))) return false;
    }
    return true;
}
long long MoundFosterArrival(void* house,const long long* before,int count,int expected) {
    if (expected<=0 || count<0 || expected>=kRoomResidentLimit-count) return 0;
    long long after[kRoomResidentLimit];
    const int n=MoundHomeCatIds(house,after,kRoomResidentLimit);
    if (n!=count+expected) return 0;
    int added=0;
    long long id=0;
    for (int i=0;i<n;++i) {
        if (MoundNightListHas(before,count,after[i])) continue;
        ++added;
        id=after[i];
    }
    if (added!=expected || id<=0) return 0;
    char* data=HouseClassData(id);
    const long long day=SoapCurrentDay();
    if (!data || data[kCatDataDeadOffset] || day<0 ||
        !IsWritableAddress(data+kBondBirthDayOffset,sizeof(day))) return 0;
    auto& born=*reinterpret_cast<long long*>(data+kBondBirthDayOffset);
    const auto previous=born;
    born=day;
    if (!HouseLawIsKitten(data)) { born=previous; return 0; }
    char flag[96];
    wsprintfA(flag,"REATClinicCat_%I64d",id);
    SaveSetFlag(flag);
    if (!SaveHasFlag(flag)) { born=previous; return 0; }
    MoundFosterEar(data);
    return id;
}
