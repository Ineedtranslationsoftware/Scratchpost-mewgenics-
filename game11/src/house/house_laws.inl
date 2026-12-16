bool MoundCatAwayForNight(const void* cat);
bool MoundWorkerSkipsBreeding(const void* cat);

enum HouseYardFilterMode {
    kYardFilterAll = 0,
    kYardFilterYardOnly = 1,
    kYardFilterIndoorOnly = 2,
};

bool HouseLawDesertReady();
bool HouseLawMoonReady();
bool HouseLawCoreReady();
bool HouseLawBunkerReady();
bool HouseLawCareReady();
bool HouseLawMeatworldReady();
bool HouseLawVanillaReady();
bool HouseLawFurnitureDefined(const char* furniture);
void* HouseLawFurnitureGrid(void* house, const char* name);

bool IsYardFurnitureId(const char* name);
void BuildYardFurnitureRules();
void HouseYardRestoreInventory(void* specific_inventory = nullptr);
void HouseYardSetFilter(int mode);
int HouseYardGetFilter();
void HouseYardCounts(int* out_yard, int* out_indoor);
bool HouseYardGiveTestFurniture(const char* id);
void HouseYardNotice(const char* text, const char* sfx = nullptr);
void HouseYardUpdate(void* house);
bool HouseYardFilterVisible();
bool HouseYardFilterInput(HWND window, UINT message, WPARAM w, LPARAM l);
void DrawHouseYardFilter(int width, int height);

bool MoundBedRestSkipsInteraction(const void* cat);
bool MoundRoomPolicyBlocksFight(const void* cat, const void* other);
bool MoundRingPair(const void* cat, const void* other);
bool MoundRingSparesLoser(const void* cat);
thread_local const double* g_mound_ring_comfort = nullptr;
thread_local double g_mound_fight_factor = 1.0;
double MoundStickyFightFactor();
double MoundStickyKittenFactor();
bool MoundPedestalBlocksFight(const void* cat, const void* other);
bool MoundFoodPriorityHolds(double requirement, const void* house_cat, const char* data);
bool MoundPinBlocksPair(const void* cat, const void* other, bool breeding);
double MoundBedRestFood(double amount, const void* cat);

bool MoundRestNight();
bool MoundPureFleshNight();
void MoundNightPolicyEnter(void* house);
void MoundNightPolicyLeave();

constexpr std::uint32_t kMoundOldAgeKittenReturnRva = 0x1edbd0;
int MoundEffectiveAge(const void* data,int raw);
bool MoundAgeKitten(const void* data,bool native);
bool MoundAgeSkipNativeStage(const void* data);
bool MoundIsHibernating(const void* data);
bool MoundWakeMeal(const void* data);
void MoundAgingBegin(void* house);
void MoundAgingFinish();
void MoundAgingTick();
void MoundAgingReset();
double MoundAgingRoomStat(void* grid,int stat);
bool MoundAgingRewardReady();

bool MoundBirthCandidateActive();
void MoundBreedingBegin(void* house);
void MoundBreedingFinish();
bool MoundBreedingRoll(void*,void*,double,double);
bool MoundBreedingProtectsFight(const void*,const void*);
void MoundDiffuserSuppressedBrawl(void*,void*,bool);
bool MoundDroneFoodFree(const void*);
bool MoundBreedingRewardReady();

bool MoundReadFatherHistory(bool seed);
