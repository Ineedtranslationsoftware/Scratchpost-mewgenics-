#include "mound_save.h"
constexpr int kMoundLiveAreas = 24;
constexpr int kMoundAreaSlots[] = {0, 1, 7, 9, 11, 4, 6, 17, 14, 16, 2, 8, 19, 21, 22, 10, 15, 23, 3, 13, 5, 20, 18, 12};
constexpr const char* kMoundAreaNames[] = {"Sewers", "Junkyard", "Crater", "Core", "Lab", "Meatworld", "Bunker", "Beach", "Ice Age", "End of Time", "Caves", "Moon", "Trench", "Nine Circles", "Placeholder", "Dimension X", "Jurassic", "Beehive", "Boneyard", "The End", "Desert", "Rim", "Pathocopia", "Future"};
constexpr const char* kMoundAreaUnlocks[] = {"SewersUnlocked", "JunkyardUnlocked", "CraterUnlocked", "CoreUnlocked", "LabUnlocked", "MeatWorldUnlockedFull", "BunkerUnlocked", "REATBeachUnlocked", "IceAgeUnlocked", "EndOfTimeUnlocked", "CavesUnlocked", "MoonUnlocked", "BunkerUnlocked", "TheEndUnlocked", "EndOfTimeUnlocked", "DimensionXUnlocked", "JurassicUnlocked", "REATBeehiveUnlocked", "BoneyardUnlocked", "TheEndUnlocked", "DesertUnlocked", "CraterUnlocked", "MeatWorldUnlockedFull", "FutureUnlocked"};
constexpr const char* kMoundRewardIds[kMoundLiveAreas][3] = {
    {"reat_mound_sifting_litterbox", "reat_yard_sewer_grate", "reat_mound_porcelain_throne"},
    {"reat_mound_box_fort", "reat_yard_compactor_bowl", "reat_mound_rusty_catflap"},
    {"reat_mound_glowing_tap_water", "reat_yard_smelling_salts", "reat_mound_drip_stand"},
    {"REATGlassOfWater", "reat_mound_work_wheel", "reat_yard_sabbath_bell"},
    {"reat_yard_pill_dispenser", "reat_mound_meds_cabinet", "reat_yard_biohazard_waiver"},
    {"reat_yard_pure_flesh", "reat_mound_pustule_tank", "REATPackingTape"},
    {"reat_yard_pickup_crate", "reat_yard_open_sign", "reat_yard_porch_bowl"},
    {"reat_yard_ticket_booth", "reat_mound_cabana_mat", "REATCreditCard"},
    {"reat_mound_thermostat","reat_mound_mammoth_rug","REATHeatingPad"},
    {"reat_yard_hoa_sign","reat_yard_grandfather_pendulum","REATAlarmClock"},
    {"reat_mound_whelping_cage","reat_yard_ripped_doors","reat_mound_alpha_pedestal"},
    {"reat_yard_floodlights","reat_mound_fight_ring","REATVacuum"},
    {"reat_yard_trenchcoat_rack","reat_mound_old_guard_chair","REATCatCarrier"},
    {"reat_mound_pet_shovel","reat_yard_doghouse","reat_mound_probation_mat"},
    {"reat_mound_copy_stamp","reat_yard_sticky_notes","reat_mound_white_out"},
    {"reat_mound_pheromone_diffuser","reat_yard_steven_couch","reat_mound_hallway_mirror"},
    {"reat_mound_dino_lard","reat_mound_apex_nest","reat_yard_heart_amber"},
    {"reat_mound_queen_throne","reat_yard_drone_rack","reat_mound_favorite_pillow"},
    {"reat_yard_cleaver_block","reat_mound_taxidermy_kit","reat_yard_coffin_chute"},
    {"REATStampCard","reat_mound_ashes_urn","reat_yard_incinerator_chute"},
    {"reat_yard_ration_lockbox","reat_mound_prepper_shelf","REATElephantRifle"},
    {"reat_mound_slop_trough","reat_mound_plates","REATDinnerBell"},
    {"reat_mound_uv_lamp","reat_yard_bleach_drum","reat_mound_purge_kit"},
    {"reat_yard_tnr_clinic","reat_yard_roomba_garage","REATLaserPointer"}
};
constexpr const char* kMoundRewardNames[kMoundLiveAreas][3] = {
    {"Self-Sifting Litterbox", "Open Sewer Grate", "Porcelain Throne"},
    {"Cardboard Box Fort", "Trash Compactor Bowl", "Rusty Cat Flap"},
    {"Gallon of Glowing Tap Water", "Smelling-Salts Dispenser", "Homeopathic Drip Stand"},
    {"Glass of Water", "Sweatshop Hamster Wheel", "Sabbath Hammock Bell"},
    {"Porch Pill Dispenser", "Mystery Meds Cabinet", "Biohazard Waiver Box"},
    {"Bleach & Lye Shrine", "Throbbing Pustule Tank", "Packing Tape"},
    {"Porch Pickup Crate", "Neon OPEN Sign", "Bowl on the Porch"},
    {"Velvet Rope & Ticket Booth", "PRIVATE Cabana Mat", "The Owner's Credit Card"},
    {"Padlocked Thermostat","Mammoth-Fur Rug","Heating Pad"},
    {"Pristine HOA Sign & Turf","Grandfather Pendulum","Alarm Clock"},
    {"Rusty Whelping Cage","Pile of Ripped-Off Doors","Alpha's Pedestal"},
    {"Stadium Floodlights","Crushed Spray-Bottle Ring","Vacuum"},
    {"Giant Trenchcoat Rack","Veterans' Leather Armchair","Cat Carrier"},
    {"Sour-Ground Shovel","Backyard Doghouse","Ankle-Monitor Mat"},
    {"CTRL+C / CTRL+V Stamp","Pad of Sticky Notes","Bottle of White-Out"},
    {"Bootleg Pheromone Diffuser","Steven's Soggy Lawn Couch","Warped Hallway Mirror"},
    {"50-lb Tub of Dino-Lard","Apex Predator Nest","Heart-Shaped Amber"},
    {"Royal Jelly Throne","Drone Honeycomb Rack","Monogrammed Pillow"},
    {"Butcher's Cleaver Block","DIY Taxidermy Kit","Tiny Coffin Chute"},
    {"Coffee Shop Stamp Card","Ancestral Ashes Urn","Incinerator Chute"},
    {"Iron Ration Lockbox","Doomsday Prepper Shelf","LeMat"},
    {"Galvanized Slop Trough","Dinner Plates","Dinner Bell"},
    {"UV Mitosis Lamp","Industrial Bleach Drum","Essential-Oil Purge Kit"},
    {"TNR Clinic Drop-Box","Modded Roomba Garage & Chute","Laser Pointer"}
};
constexpr bool kMoundRewardYard[kMoundLiveAreas][3] = {
    {false,true,false}, {false,true,false}, {false,true,false}, {false,false,true}, {true,false,true},
    {true,false,false},
    {true,true,true},
    {true,false,false},
    {false,false,false},
    {true,true,false},
    {false,true,false},
    {true,false,false},
    {true,false,false},
    {false,true,false},
    {false,true,false},
    {false,true,false},
    {false,false,true},
    {false,true,false},
    {true,false,true},
    {false,false,true},
    {true,false,false},
    {false,false,false},
    {false,true,false},
    {true,true,false}
};
bool MoundRewardReady(int area, int choice);
enum class MoundRewardKind : std::uint8_t { None, Furniture, Gear, Consumable };
struct MoundRewardDescriptor {
    std::uint8_t save_area;
    std::uint8_t offer_group;
    std::uint8_t choice;
    MoundRewardKind kind;
    const char* item_id;
    const char* display_name;
    const char* display_key;
    std::uint8_t width, height;
    bool yard;
    bool (*readiness)(int, int);
};
constexpr MoundRewardKind kMoundRewardKinds[kMoundLiveAreas][3] = {
    {MoundRewardKind::Furniture, MoundRewardKind::Furniture, MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture, MoundRewardKind::Furniture, MoundRewardKind::Furniture},
    {MoundRewardKind::Consumable, MoundRewardKind::Furniture, MoundRewardKind::Furniture},
    {MoundRewardKind::Gear, MoundRewardKind::Furniture, MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture, MoundRewardKind::Furniture, MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture, MoundRewardKind::Furniture, MoundRewardKind::Gear},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Gear},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Gear},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Gear},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Gear},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Gear},
    {MoundRewardKind::Consumable,MoundRewardKind::Furniture,MoundRewardKind::Furniture},
    {MoundRewardKind::Consumable,MoundRewardKind::Furniture,MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Furniture},
    {MoundRewardKind::Consumable,MoundRewardKind::Furniture,MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture,MoundRewardKind::Consumable,MoundRewardKind::Furniture},
    {MoundRewardKind::Gear,MoundRewardKind::Furniture,MoundRewardKind::Furniture},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Gear},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Gear},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Consumable},
    {MoundRewardKind::Furniture,MoundRewardKind::Furniture,MoundRewardKind::Gear}
};
constexpr const char* kMoundRewardDisplayKeys[kMoundLiveAreas][3] = {
    {"FURNITURE_NAME_MOUND_SEWERS_1", "FURNITURE_NAME_MOUND_SEWERS_2", "FURNITURE_NAME_MOUND_SEWERS_3"},
    {"FURNITURE_NAME_MOUND_JUNKYARD_1", "FURNITURE_NAME_MOUND_JUNKYARD_2", "FURNITURE_NAME_MOUND_JUNKYARD_3"},
    {"FURNITURE_NAME_MOUND_CRATER_1", "FURNITURE_NAME_MOUND_CRATER_2", "FURNITURE_NAME_MOUND_CRATER_3"},
    {"FURNITURE_NAME_MOUND_CORE_1", "FURNITURE_NAME_MOUND_CORE_2", "FURNITURE_NAME_MOUND_CORE_3"},
    {"FURNITURE_NAME_MOUND_LAB_1", "FURNITURE_NAME_MOUND_LAB_2", "FURNITURE_NAME_MOUND_LAB_3"},
    {"FURNITURE_NAME_MOUND_MEATWORLD_1", "FURNITURE_NAME_MOUND_MEATWORLD_2", "FURNITURE_NAME_MOUND_MEATWORLD_3"},
    {"FURNITURE_NAME_MOUND_BUNKER_1","FURNITURE_NAME_MOUND_BUNKER_2","FURNITURE_NAME_MOUND_BUNKER_3"},
    {"FURNITURE_NAME_MOUND_BEACH_1","FURNITURE_NAME_MOUND_BEACH_2","FURNITURE_NAME_MOUND_BEACH_3"},
    {"FURNITURE_NAME_MOUND_ICEAGE_1","FURNITURE_NAME_MOUND_ICEAGE_2","ITEM_REAT_HEATING_PAD_NAME"},
    {"FURNITURE_NAME_MOUND_ENDOFTIME_1","FURNITURE_NAME_MOUND_ENDOFTIME_2","FURNITURE_NAME_MOUND_ENDOFTIME_3"},
    {"FURNITURE_NAME_MOUND_CAVES_1","FURNITURE_NAME_MOUND_CAVES_2","FURNITURE_NAME_MOUND_CAVES_3"},
    {"FURNITURE_NAME_MOUND_MOON_1","FURNITURE_NAME_MOUND_MOON_2","ITEM_REAT_VACUUM_NAME"},
    {"FURNITURE_NAME_MOUND_TRENCH_1","FURNITURE_NAME_MOUND_TRENCH_2","FURNITURE_NAME_MOUND_TRENCH_3"},
    {"FURNITURE_NAME_MOUND_NINECIRCLES_1","FURNITURE_NAME_MOUND_NINECIRCLES_2","FURNITURE_NAME_MOUND_NINECIRCLES_3"},
    {"FURNITURE_NAME_MOUND_PLACEHOLDER_1","FURNITURE_NAME_MOUND_PLACEHOLDER_2","FURNITURE_NAME_MOUND_PLACEHOLDER_3"},
    {"FURNITURE_NAME_MOUND_DIMENSIONX_1","FURNITURE_NAME_MOUND_DIMENSIONX_2","FURNITURE_NAME_MOUND_DIMENSIONX_3"},
    {"FURNITURE_NAME_MOUND_JURASSIC_1","FURNITURE_NAME_MOUND_JURASSIC_2","FURNITURE_NAME_MOUND_JURASSIC_3"},
    {"FURNITURE_NAME_MOUND_BEEHIVE_1","FURNITURE_NAME_MOUND_BEEHIVE_2","FURNITURE_NAME_MOUND_BEEHIVE_3"},
    {"FURNITURE_NAME_MOUND_BONEYARD_1","FURNITURE_NAME_MOUND_BONEYARD_2","FURNITURE_NAME_MOUND_BONEYARD_3"},
    {"FURNITURE_NAME_MOUND_THEEND_1","FURNITURE_NAME_MOUND_THEEND_2","FURNITURE_NAME_MOUND_THEEND_3"},
    {"FURNITURE_NAME_MOUND_DESERT_1","FURNITURE_NAME_MOUND_DESERT_2","FURNITURE_NAME_MOUND_DESERT_3"},
    {"FURNITURE_NAME_MOUND_RIM_1","FURNITURE_NAME_MOUND_RIM_2","ITEM_REAT_DINNER_BELL_NAME"},
    {"FURNITURE_NAME_MOUND_PATHOCOPIA_1","FURNITURE_NAME_MOUND_PATHOCOPIA_2","FURNITURE_NAME_MOUND_PATHOCOPIA_3"},
    {"FURNITURE_NAME_MOUND_FUTURE_1","FURNITURE_NAME_MOUND_FUTURE_2","FURNITURE_NAME_MOUND_FUTURE_3"}
};
constexpr std::uint8_t kMoundRewardFootprints[kMoundLiveAreas][3][2] = {
    {{1,2}, {4,1}, {2,2}},
    {{2,2}, {2,1}, {1,1}},
    {{0,0}, {1,2}, {1,2}},
    {{0,0}, {2,2}, {3,2}},
    {{1,1}, {1,2}, {1,1}},
    {{3,2}, {2,2}, {0,0}},
    {{3,2}, {1,2}, {1,1}},
    {{2,3}, {2,2}, {0,0}},
    {{1,1}, {3,2}, {0,0}},
    {{3,3}, {1,4}, {0,0}},
    {{2,2}, {3,2}, {1,1}},
    {{3,4}, {2,2}, {0,0}},
    {{2,3}, {2,1}, {0,0}},
    {{0,0}, {2,1}, {1,2}},
    {{0,0}, {1,1}, {1,1}},
    {{1,1}, {4,2}, {1,2}},
    {{0,0}, {2,2}, {2,1}},
    {{2,2}, {2,3}, {1,1}},
    {{2,1}, {0,0}, {1,2}},
    {{0,0}, {1,1}, {2,3}},
    {{2,1}, {2,1}, {0,0}},
    {{2,1}, {1,1}, {0,0}},
    {{2,2}, {1,2}, {0,0}},
    {{2,2}, {3,2}, {0,0}}
};
MoundRewardDescriptor MoundRewardAt(int group, int choice) {
    if (group < 0 || group >= kMoundLiveAreas || choice < 1 || choice > 3) return {};
    const int index = choice - 1;
    return {static_cast<std::uint8_t>(kMoundAreaSlots[group]), static_cast<std::uint8_t>(group),
            static_cast<std::uint8_t>(choice), kMoundRewardKinds[group][index], kMoundRewardIds[group][index],
            kMoundRewardNames[group][index], kMoundRewardDisplayKeys[group][index],
            kMoundRewardFootprints[group][index][0], kMoundRewardFootprints[group][index][1],
            kMoundRewardYard[group][index], &MoundRewardReady};
}
constexpr const char* kMoundClaimFlags[kMoundLiveAreas][3] = {
    {"REATMoundSewers1", "REATMoundSewers2", "REATMoundSewers3"},
    {"REATMoundJunkyard1", "REATMoundJunkyard2", "REATMoundJunkyard3"},
    {"REATMoundCrater1", "REATMoundCrater2", "REATMoundCrater3"},
    {"REATMoundCore1", "REATMoundCore2", "REATMoundCore3"},
    {"REATMoundLab1", "REATMoundLab2", "REATMoundLab3"},
    {"REATMoundMeatworld1", "REATMoundMeatworld2", "REATMoundMeatworld3"},
    {"REATMoundBunker1","REATMoundBunker2","REATMoundBunker3"},
    {"REATMoundBeach1","REATMoundBeach2","REATMoundBeach3"},
    {"REATMoundIceAge1","REATMoundIceAge2","REATMoundIceAge3"},
    {"REATMoundEndOfTime1","REATMoundEndOfTime2","REATMoundEndOfTime3"},
    {"REATMoundCaves1","REATMoundCaves2","REATMoundCaves3"},
    {"REATMoundMoon1","REATMoundMoon2","REATMoundMoon3"},
    {"REATMoundTrench1","REATMoundTrench2","REATMoundTrench3"},
    {"REATMoundNineCircles1","REATMoundNineCircles2","REATMoundNineCircles3"},
    {"REATMoundPlaceholder1","REATMoundPlaceholder2","REATMoundPlaceholder3"},
    {"REATMoundDimensionX1","REATMoundDimensionX2","REATMoundDimensionX3"},
    {"REATMoundJurassic1","REATMoundJurassic2","REATMoundJurassic3"},
    {"REATMoundBeehive1","REATMoundBeehive2","REATMoundBeehive3"},
    {"REATMoundBoneyard1","REATMoundBoneyard2","REATMoundBoneyard3"},
    {"REATMoundTheEnd1","REATMoundTheEnd2","REATMoundTheEnd3"},
    {"REATMoundDesert1","REATMoundDesert2","REATMoundDesert3"},
    {"REATMoundRim1","REATMoundRim2","REATMoundRim3"},
    {"REATMoundPathocopia1","REATMoundPathocopia2","REATMoundPathocopia3"},
    {"REATMoundFuture1","REATMoundFuture2","REATMoundFuture3"}
};
constexpr const char* kMoundPropSymbols[kMoundLiveAreas][3] = {
    {"REATMoundSewers1", "REATMoundSewers2", "REATMoundSewers3"},
    {"REATMoundJunkyard1", "REATMoundJunkyard2", "REATMoundJunkyard3"},
    {"REATMoundCrater1", "REATMoundCrater2" , "REATMoundCrater3"}, {"", "REATMoundCore2", "REATMoundCore3"}, {"REATMoundLab1", "REATMoundLab2" , "REATMoundLab3"},
    {"REATMoundMeatworld1", "REATMoundMeatworld2", ""},
    {"REATMoundBunker1","REATMoundBunker2","REATMoundBunker3"},
    {"REATMoundBeach1","REATMoundBeach2",""},
    {"REATMoundIceAge1","REATMoundIceAge2",""},
    {"REATMoundEndOfTime1","REATMoundEndOfTime2",""},
    {"REATMoundCaves1","REATMoundCaves2","REATMoundCaves3"},
    {"REATMoundMoon1","REATMoundMoon2",""},
    {"REATMoundTrench1","REATMoundTrench2",""},
    {"","REATMoundNineCircles2","REATMoundNineCircles3"},
    {"","REATMoundPlaceholder2","REATMoundPlaceholder3"},
    {"REATMoundDimensionX1","REATMoundDimensionX2","REATMoundDimensionX3"},
    {"","REATMoundJurassic2","REATMoundJurassic3"},
    {"REATMoundBeehive1","REATMoundBeehive2","REATMoundBeehive3"},
    {"REATMoundBoneyard1","","REATMoundBoneyard3"},
    {"","REATMoundTheEnd2","REATMoundTheEnd3"},
    {"REATMoundDesert1","REATMoundDesert2",""},
    {"REATMoundRim1","REATMoundRim2",""},
    {"REATMoundPathocopia1","REATMoundPathocopia2",""},
    {"REATMoundFuture1","REATMoundFuture2",""}
};
std::uint8_t& MoundPending(mound::Save& save, int group) {
    const int slot = kMoundAreaSlots[group];
    return slot == 0 ? save.pending_sewers : slot == 1 ? save.pending_junkyard : save.pending_other[slot-2];
}
std::uint64_t MoundNativeClaimMask() {
    std::uint64_t hash = 14695981039346656037ull;
    for (int group=0;group<kMoundLiveAreas;++group) for (int choice=0;choice<3;++choice)
        hash = (hash ^ static_cast<std::uint64_t>(SaveHasFlag(kMoundClaimFlags[group][choice]))) * 1099511628211ull;
    return hash;
}
bool MoundReconcileNativeClaim();
constexpr const char* kTicketFlag = "REATMoundTicket";
constexpr const char* kTicketNewFlag = "REATMoundTicketNew";
enum class MoundRestock : std::uint8_t { Unknown, Free, NoTicket, Used, Return, Busy };
MoundRestock MoundRestockState(int group);
int MoundClaimedChoice(int group);
bool MoundOfferOpen(int group, int choice);
bool MoundRestockReset(int group);
void MoundRestockPay(int group, int old_choice, int new_choice);
void MoundRestockClearTrash(int group, int choice);
void MoundRestockForget();
void MoundTicketLine(int group, char* out, int cap);
bool MoundSyncFortNative();
struct MoundRuntime {
    char path[MAX_PATH * 2];
    mound::Save save;
    bool loaded, valid;
    void* director;
    std::uint64_t native_mask;
    unsigned char* office_root;
    unsigned char* props[kMoundLiveAreas*3];
    int area;
    float prop_units;
    bool props_visible;
    int mouse_choice, hover_choice;
    char notice[160];
};
MoundRuntime g_mound = {};

bool MoundWrite(const mound::Save& candidate) {
    if (!g_mound.valid || !g_mound.path[0] || !mound::Valid(candidate)) return false;
    const auto bytes = mound::Encode(candidate);
    char temp[MAX_PATH * 2 + 8];
    wsprintfA(temp, "%s.tmp", g_mound.path);
    HANDLE file = CreateFileA(temp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
              written == bytes.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (ok) ok = MoveFileExA(temp, g_mound.path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) { DeleteFileA(temp); return false; }
    g_mound.save = candidate;
    return true;
}

bool MoundLoad() {
    char path[MAX_PATH * 2];
    void* director = PostCreatorDirector();
    if (!g_setting_enable_wip || !RoomSettingsPath(director, path)) return false;
    const auto native_mask = MoundNativeClaimMask();
    lstrcpyA(path + lstrlenA(path) - lstrlenA(".reat_rooms"), ".reat_mound");
    if (g_mound.loaded && g_mound.director == director && g_mound.native_mask == native_mask &&
        lstrcmpiA(path, g_mound.path) == 0) return g_mound.valid;
    g_mound.director = director;
    g_mound.native_mask = native_mask;
    g_mound.loaded = true;
    g_mound.valid = false;
    g_mound.save = {};
    g_mound.notice[0] = 0;
    lstrcpynA(g_mound.path, path, sizeof(g_mound.path));
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        g_mound.valid = GetLastError() == ERROR_FILE_NOT_FOUND;
    } else {
        mound::SaveBuffer bytes{};
        DWORD read = 0;
        const DWORD size = GetFileSize(file, nullptr);
        g_mound.valid = (size == bytes.size() || size == mound::LegacySaveBytes || size == mound::Version2SaveBytes) &&
                        ReadFile(file, bytes.data(), size, &read, nullptr) &&
                        read == size && mound::Decode(bytes.data(), size, g_mound.save);
        CloseHandle(file);
    }
    if (!g_mound.valid) {
        lstrcpyA(g_mound.notice, "Mound save could not be read; rewards paused");
        Log(kOwner, "mound: sidecar read/validation failed; preserving the file and blocking claims");
    }
    if (g_mound.valid && !MoundReconcileNativeClaim()) {
        g_mound.valid = false;
        Log(kOwner, "mound: native claim and sidecar disagree; claims paused for review");
    }
    return g_mound.valid;
}

bool MoundGearDefined(const char* id);
bool MoundGrantGear(const char* id);
std::uint64_t MoundFindOwnedGear(const char* id, int* matches, bool* readable);
int KitRewardChoice(int group){return group==2||group==13||group==14||group==16?1:group==18?2:group==22?3:0;}
bool KitReward(int group,int choice){return choice && KitRewardChoice(group)==choice;}
bool MoundRewardGrantable(const MoundRewardDescriptor& reward) {
    if(KitReward(reward.offer_group,reward.choice))return true;
    return (reward.kind == MoundRewardKind::Furniture || reward.kind == MoundRewardKind::Gear) && reward.item_id;
}
bool MoundRewardDefined(const MoundRewardDescriptor& reward) {
    if(KitReward(reward.offer_group,reward.choice))return true;
    return reward.kind == MoundRewardKind::Gear ? MoundGearDefined(reward.item_id) : HouseLawFurnitureDefined(reward.item_id);
}

std::uint64_t MoundFindOwnedFurniture(const MoundRewardDescriptor& reward, int* matches, bool* inventory_readable) {
    if (matches && inventory_readable && reward.kind == MoundRewardKind::Gear && reward.item_id)
        return MoundFindOwnedGear(reward.item_id, matches, inventory_readable);
    if (matches) *matches = 0;
    if (inventory_readable) *inventory_readable = false;
    if (!matches || !inventory_readable || reward.kind != MoundRewardKind::Furniture || !reward.item_id) return 0;
    void* inventory = HouseFurnitureInventoryPtr();
    std::uint32_t count = 0;
    const char* const* records = nullptr;
    if (!inventory || !ReadAt(inventory, kLawFurnitureCountOffset, &count) || count > 32768 ||
        !ReadAt(inventory, kLawFurnitureItemsOffset, &records) ||
        (count && (!records || !IsReadableAddress(records, count * sizeof(*records))))) return 0;
    *inventory_readable = true;
    std::uint64_t found = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint64_t uid = 0;
        if (records[i] && ReadAt(records[i], 0, &uid) && uid && StdStringEquals(records[i] + 8, reward.item_id)) {
            found = uid;
            ++*matches;
        }
    }
    return found;
}

bool MoundReconcileNativeClaim() {
    auto candidate = g_mound.save;
    bool changed = false;
    for (int area = 0; area < kMoundLiveAreas; ++area) {
        int native_choice = 0;
        for (int i = 0; i < 3; ++i) if (SaveHasFlag(kMoundClaimFlags[area][i])) {
            if (native_choice) return false;
            native_choice = i + 1;
        }
        auto& kept = candidate.campaign.areas[kMoundAreaSlots[area]];
        bool renew = kept.choice && native_choice && kept.choice != native_choice;
        if (!renew && kept.choice && native_choice && !KitReward(area, native_choice)) {
            int copies = 0;
            bool readable = false;
            const auto uid = MoundFindOwnedFurniture(MoundRewardAt(area, native_choice), &copies, &readable);
            renew = readable && copies == 1 && uid != kept.item_uid;
        }
        if (renew) {
            kept = {};
            MoundPending(candidate, area) = 0;
            if (area == 1) {
                candidate.fort_uid = 0;
                candidate.fort_day = ~std::uint64_t(0);
                for (auto& bonus : candidate.fort_bonus) bonus = 0;
            }
            changed = true;
        }
        const int choice = kept.choice;
        if(KitReward(area,native_choice?native_choice:choice)){
            if(choice!=native_choice){
                candidate.campaign.areas[kMoundAreaSlots[area]]={static_cast<std::uint8_t>(native_choice),native_choice!=0,0};
                MoundPending(candidate,area)=0;changed=true;
            }
            continue;
        }
        if (!native_choice && choice) {
            const auto reward = MoundRewardAt(area, choice);
            if (!MoundRewardGrantable(reward)) return false;
            int matches = 0;
            bool inventory_readable = false;
            MoundFindOwnedFurniture(reward, &matches, &inventory_readable);
            if (!inventory_readable) return false;
            if (matches) return false;
            candidate.campaign.areas[kMoundAreaSlots[area]] = {};
            MoundPending(candidate, area) = 0;
            if (area == 1) {
                candidate.fort_uid = 0;
                candidate.fort_day = ~std::uint64_t(0);
                for (auto& bonus : candidate.fort_bonus) bonus = 0;
            }
            changed = true;
        }
        if (native_choice && !choice) {
            const auto reward = MoundRewardAt(area, native_choice);
            if (!MoundRewardGrantable(reward)) return false;
            int matches = 0;
            bool inventory_readable = false;
            const auto uid = MoundFindOwnedFurniture(reward, &matches, &inventory_readable);
            if (!inventory_readable) return false;
            if (matches > 1) return false;
            MoundPending(candidate, area) = 0;
            candidate.campaign.areas[kMoundAreaSlots[area]] = {static_cast<std::uint8_t>(native_choice), matches == 0, uid};
            changed = true;
        }
    }
    if (changed && !MoundWrite(candidate)) return false;
    return MoundSyncFortNative();
}

bool MoundPrepareClaimRewardIntent(int area, int choice) {
    if (area < 0 || area >= kMoundLiveAreas || choice < 1 || choice > 3 || !MoundLoad() ||
        !SaveHasMapgenFlag(kMoundAreaUnlocks[area]) || !CatPileOfficeActive() || CatPileSpeechBusy() ||
        !g_law_give_furniture) return false;
    const auto reward = MoundRewardAt(area, choice);
    if (!MoundRewardGrantable(reward) || !reward.readiness ||
        !reward.readiness(reward.offer_group, reward.choice) ||
        g_mound.save.campaign.areas[reward.save_area].choice || !MoundRewardDefined(reward)) return false;
    auto candidate = g_mound.save;
    if (MoundPending(candidate, area) && MoundPending(candidate, area) != choice) return false;
    if (!MoundPending(candidate, area)) {
        MoundPending(candidate, area) = static_cast<std::uint8_t>(choice);
        if (!MoundWrite(candidate)) return false;
    }
    return true;
}

bool PlatesComplete();
bool MoundClaimReward(int area, int choice);
bool MoundClaimFresh(int area, int choice) {
    if (area < 0 || area >= kMoundLiveAreas || choice < 1 || choice > 3 || !MoundLoad()) return false;
    if(KitReward(area,choice)){
        for(int i=0;i<3;++i)if(SaveHasFlag(kMoundClaimFlags[area][i]))return false;
        if(!MoundPrepareClaimRewardIntent(area,choice))return false;
        if(area==2)SaveSetFlag("REATTapMenu");
        SaveSetFlag(kMoundClaimFlags[area][choice-1]);
        if(!SaveHasFlag(kMoundClaimFlags[area][choice-1]))return false;
        g_mound.loaded=false;
        if(!MoundLoad())return false;
        lstrcpyA(g_mound.notice,"Added to House Items");
        OverviewQueueSfx("REATTabClick");
        return true;
    }
    const bool pending_intent = MoundPending(g_mound.save, area) == choice;
    const auto requested = MoundRewardAt(area, choice);
    if (!pending_intent) {
        int existing = 0;
        bool inventory_readable = false;
        MoundFindOwnedFurniture(requested, &existing, &inventory_readable);
        if (!inventory_readable || existing != 0) return false;
    }
    if (!MoundPrepareClaimRewardIntent(area, choice)) return false;
    const auto reward = MoundRewardAt(area, choice);
    int matches = 0;
    bool inventory_readable = false;
    std::uint64_t uid = MoundFindOwnedFurniture(reward, &matches, &inventory_readable);
    if (!inventory_readable) return false;
    if (matches > 1) return false;
    if (!matches && reward.kind == MoundRewardKind::Gear) {
        if (!MoundGrantGear(reward.item_id)) return false;
        uid = MoundFindOwnedFurniture(reward, &matches, &inventory_readable);
        if (!inventory_readable || matches != 1 || !uid) return false;
    } else if (!matches) {
        void* inventory = HouseFurnitureInventoryPtr();
        if (!inventory) return false;
        GameString key{};
        if (!InitGameString(&key, reward.item_id)) return false;
        const long long granted = g_law_give_furniture(inventory, &key, 0);
        uid = MoundFindOwnedFurniture(reward, &matches, &inventory_readable);
        if (!inventory_readable) return false;
        if (granted <= 0 || matches != 1 || uid != static_cast<std::uint64_t>(granted)) return false;
    }
    auto candidate = g_mound.save;
    MoundPending(candidate, area) = 0;
    if(area==21 && choice==2 && !PlatesComplete())return false;
    if (!mound::RecordClaim(candidate.campaign, reward.save_area, choice, uid, true, false, false)) return false;
    SaveSetFlag(kMoundClaimFlags[area][choice-1]);
    if (!SaveHasFlag(kMoundClaimFlags[area][choice-1]) || !MoundWrite(candidate))
        return false;
    g_mound.native_mask = MoundNativeClaimMask();
    lstrcpyA(g_mound.notice, "Reward added to furniture inventory");
    OverviewQueueSfx("REATTabClick");
    Log(kOwner, "mound: recorded free area claim with native furniture UID");
    return true;
}

#include "playtest_runtime.inl"

void* MoundAreaGrid(void* house, int area, int choice) {
    if (!house || !MoundLoad()) return nullptr;
    const auto reward = MoundRewardAt(area, choice);
    if (reward.kind != MoundRewardKind::Furniture || !reward.item_id) return nullptr;
    const auto active = MoundEffectArea(reward.save_area);
    if (active.choice != choice || active.consumed || !active.item_uid) return nullptr;
    void* const* pieces = nullptr;
    int count = 0;
    if (!HouseRoomComponents(house, kFurniturePieceType, &pieces, &count)) return nullptr;
    for (int i = 0; i < count; ++i) {
        void* grid = nullptr;
        const char* record = nullptr;
        std::uint64_t uid = 0;
        if (HouseLawFurnitureMatches(static_cast<const char*>(pieces[i]), reward.item_id, &grid) &&
            ReadAt(pieces[i], kPieceDataOffset, &record) && record && ReadAt(record, 0, &uid) &&
            uid == active.item_uid && IsYardRoomGrid(grid) == reward.yard) return grid;
    }
    return nullptr;
}

void* MoundSewersGrid(void* house, int choice) { return MoundAreaGrid(house, 0, choice); }

struct MoundSewersNight {
    void* house;
    void* litterbox;
    void* throne;
    bool grate;
    int suppressed, redirected, meals;
    struct Eater { long long id; const void* room; } eaters[kRoomResidentLimit];
    int eater_count;
};
thread_local MoundSewersNight* g_mound_night = nullptr;

void* MoundPoopDestination(void* room) {
    auto* night = g_mound_night;
    if (!night) return room;
    if (room == night->litterbox) { ++night->suppressed; return nullptr; }
    if (night->throne) { ++night->redirected; return night->throne; }
    return room;
}

bool MoundGrateBlocksSweep() {
    return g_setting_enable_wip && MoundSewersGrid(g_radio.house, 2) != nullptr;
}

bool MoundTryPoopMeal(const void* room, char* cat) {
    auto* night = g_mound_night;
    if (!night || !night->grate || !room || !cat || !g_house_class.original_corpse ||
        !g_house_class.add_injury) return false;
    void* const* pieces = nullptr;
    int count = 0;
    if (!HouseRoomComponents(night->house, kFurniturePieceType, &pieces, &count)) return false;
    for (int i = 0; i < count; ++i) {
        void* grid = nullptr;
        if (!HouseLawFurnitureMatches(static_cast<const char*>(pieces[i]), "poop", &grid) || grid != room) continue;
        g_house_class.original_corpse(pieces[i]);
        if (BondRoll(3) == 0) {
            GameString poison{};
            if (InitGameString(&poison, "poisoned")) {
                g_house_class.add_injury(cat, &poison);
                FreeGameString(&poison);
            }
        }
        const long long id = BondDataId(cat);
        bool recorded = false;
        for (int j = 0; j < night->eater_count; ++j) if (night->eaters[j].id == id) recorded = true;
        if (id > 0 && !recorded && night->eater_count < kRoomResidentLimit)
            night->eaters[night->eater_count++] = {id, room};
        ++night->meals;
        return true;
    }
    return false;
}

void MoundFinishSewersNight(const MoundSewersNight& night) {
    if (!BondsReady()) return;
    for (int i = 0; i < night.eater_count; ++i) {
        const int eater = BondIndex(night.eaters[i].id);
        if (eater < 0) continue;
        for (int j = 0; j < kMaxBondCats; ++j) {
            if (!g_bonds.cats[j].used || g_bonds.cats[j].id == night.eaters[i].id ||
                HouseClassRoomOf(g_bonds.cats[j].id) != night.eaters[i].room) continue;
            bool also_ate = false;
            for (int k = 0; k < night.eater_count; ++k)
                if (night.eaters[k].id == g_bonds.cats[j].id) also_ate = true;
            if (!also_ate) BondAdd(eater, j, -5.0f);
        }
    }
}

bool MoundOfficeVisible() {
    return g_setting_enable_wip && CatPileOfficeActive() && !CatPileSpeechBusy();
}

bool MoundSlotBuildable(int area, int index) {
    if (area < 0 || area >= kMoundLiveAreas || index < 0 || index >= 3) return false;
    const auto reward = MoundRewardAt(area, index + 1);
    return MoundRewardGrantable(reward) && reward.readiness &&
           reward.readiness(reward.offer_group, reward.choice) && MoundRewardDefined(reward);
}

void MoundOfficeTick() {
    auto& m = g_mound;
    m.props_visible = false;
    if (!MoundOfficeVisible() || !MoundLoad()) {
        if (m.office_root && CatPileOfficeActive() && g_leslie_shop.root == m.office_root) {
            auto* const* children = ClipChildren(m.office_root);
            const int count = ClipChildCount(m.office_root);
            if (children && count > 0 && count < 4096 && IsReadableAddress(children, count * sizeof(void*)))
                for (int i = 0; i < count; ++i) for (auto* prop : m.props)
                    if (prop && children[i] == prop && IsWritableAddress(prop, kDoMinSize))
                        prop[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
        }
        return;
    }
    auto* root = g_leslie_shop.root;
    auto* stand = g_leslie_shop.stand;
    if (!root || !stand || root == stand || !IsReadableAddress(stand, kDoMinSize)) return;
    if (m.office_root != root) {
        m.office_root = root;
        for (auto& prop : m.props) prop = nullptr;
    }
    const int area = m.area;
    const bool offer = SaveHasMapgenFlag(kMoundAreaUnlocks[area]) &&
                       (MoundOfferOpen(area, 1) || MoundOfferOpen(area, 2) || MoundOfferOpen(area, 3));
    auto* const* live_children = ClipChildren(root);
    const int live_count = ClipChildCount(root);
    for (auto*& prop : m.props) {
        bool found = false;
        if (prop && live_children && live_count > 0 && live_count < 4096 &&
            IsReadableAddress(live_children, live_count * sizeof(void*)))
            for (int j = 0; j < live_count; ++j) if (live_children[j] == prop) found = true;
        if (!found) prop = nullptr;
        else if (IsWritableAddress(prop, kDoMinSize)) prop[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
    }
    const float* source_matrix = reinterpret_cast<const float*>(stand + kDoMatrix);
    const float units = std::fabs(source_matrix[4]) > 4000.0f ? 20.0f : 1.0f;
    m.prop_units = units;
    for (int i = 0; i < 3; ++i) {
        auto*& prop = m.props[area*3+i];
        bool attached = false;
        auto* const* children = ClipChildren(root);
        const int count = ClipChildCount(root);
        if (children && count > 0 && count < 4096 && IsReadableAddress(children, count * sizeof(void*)))
            for (int j = 0; j < count; ++j) if (children[j] == prop) attached = true;
        if (!attached) prop = nullptr;
        const auto reward = MoundRewardAt(area, i + 1);
        if (!prop && offer && MoundOfferOpen(area, i + 1) && MoundSlotBuildable(area, i)) {
            const char* symbol = kMoundPropSymbols[area][i];
            if (!symbol || !symbol[0]) continue;
            GameString key{};
            if (!InitGameString(&key, symbol)) continue;
            prop = reinterpret_cast<CreateClipFn>(g_game_base + kCreateClipRva)(nullptr, &key);
            if (!prop || !IsWritableAddress(prop, kClipFrame + 4)) { prop = nullptr; continue; }
            reinterpret_cast<CopyPlacementFn>(g_game_base + kCopyPlacementRva)(prop, stand);
            *reinterpret_cast<const char**>(prop + kDoName) = reward.item_id;
            float* matrix = reinterpret_cast<float*>(prop + kDoMatrix);
            matrix[0] = matrix[1] = 1.5f;
            matrix[2] = matrix[3] = 0;
            matrix[4] = (180.0f + 180.0f * i) * units;
            matrix[5] = 575.0f * units;
            reinterpret_cast<AddChildFn>(g_game_base + kAddChildRva)(root, prop, false);
        }
        if (prop && IsWritableAddress(prop, kDoMinSize)) {
            if (offer && MoundOfferOpen(area, i + 1)) prop[kDoFlags] |= kDoVisible;
            else prop[kDoFlags] &= static_cast<unsigned char>(~kDoVisible);
        }
    }
    m.props_visible = offer && (m.props[area*3] || m.props[area*3+1] || m.props[area*3+2]);
}

const char* const kMoundTooltipHand[5][3] = {{
            "Indoor 1x2 | Comfort +1, Health -2 | Stops new poop in this room",
            "Yard 4x1 | Appeal -2 | Blocks sweeping; cats eat room poop before pantry food",
            "Indoor 2x2 | Comfort -1 | Collects new overnight poop from every room"
        },{
            "Indoor 2x2 | Comfort +1, Stimulation +1 | Feed gear once a day; up to +8 stats",
            "Yard 2x1 | Appeal -1 | Compacts discarded storage items into 4 food each",
            "Indoor 1x1 | One healthy adult sneaks out overnight for loot or an injury"
        },{
            "House Items | Give an adult mutations, an injury and a disorder.", "Yard 1x2 | Comfort -1 indoors | Heal one physical injury; gain a Disorder", "Indoor 1x2 | Health +4, Stimulation -2 | Injured cats rest for two nights; eat twice"
        },{
            "Trinket | Enemies you knock into the edge fall off", "Indoor 2x2 | Comfort -2, Stimulation -2 | Healthy adults work for 3 coins", "Coming later"
        },{
            "Yard | Borrow a teammate class for the run and gain a disorder.", "Indoor 1x2 | Health +2, Stimulation +2, Comfort -1 | Learn a trick/passive", "Coming later"
        }};

void MoundTooltip(int area, int choice, char* out, int cap) {
    out[0] = 0;
    if (area >= 0 && area < 5 && choice >= 1 && choice <= 3) { lstrcpynA(out, kMoundTooltipHand[area][choice-1], cap); return; }
    const auto r = MoundRewardAt(area, choice);
    if(KitReward(area,choice)){
        lstrcpynA(out,area==18?"House Items | Turn one corpse into a permanent stuffed cat.":
            area==13?"House Items | A dead cat comes back wrong.":
            area==14?"House Items | Copy a cat. The two share injuries, disorders and death.":
            area==16?"House Items | 20 food turn a cat into a Megacat.":
            "House Items | Bad mutations and birth defects turn good. One new disorder.",cap);
        return;
    }
    if (r.kind == MoundRewardKind::Gear && MoundSlotBuildable(area, choice - 1)) { lstrcpynA(out, r.display_name, cap); return; }
    if (!r.item_id || r.kind != MoundRewardKind::Furniture || !MoundSlotBuildable(area, choice - 1)) { lstrcpynA(out, "Coming later", cap); return; }
    _snprintf_s(out, cap, _TRUNCATE, "%s %dx%d | %s", r.yard ? "Yard" : "Indoor", r.width, r.height, r.display_name);
}

void DrawMoundOffer(int width, int height) {
    if (!MoundOfficeVisible()) return;
    const auto v = GameViewBox(width, height);
    const float s = v.w / 1280.0f;
    const auto& m = g_mound;
    char heading[80];
    wsprintfA(heading, "%s - %s", kMoundAreaNames[m.area], !m.valid ? "save unavailable" :
              !SaveHasMapgenFlag(kMoundAreaUnlocks[m.area]) ? "locked" :
              MoundOfferOpen(m.area, 1) || MoundOfferOpen(m.area, 2) || MoundOfferOpen(m.area, 3) ? "Pick 1" : "reward claimed");
    GameFontText(v.x+105*s, v.y+435*s, 22*s, "<", kOverviewInk, true);
    GameFontText(v.x+615*s, v.y+435*s, 22*s, ">", kOverviewInk, true);
    GameFontText(v.x + 360*s, v.y + 435*s, 20*s, heading, kOverviewInk, true);
    if (m.props_visible) for (int i = 0; i < 3; ++i) {
        const auto reward = MoundRewardAt(m.area, i + 1);
        if (!MoundOfferOpen(m.area, i + 1)) continue;
        const bool ready = MoundSlotBuildable(m.area, i);
        GameFontText(v.x+(180+180*i)*s,v.y+610*s,12*s,reward.display_name,ready?kOverviewInk:kOverviewSoftInk,true);
        if(ready && KitReward(m.area,i+1))GameFontText(v.x+(180+180*i)*s,v.y+575*s,15*s,"House Item",kOverviewInk,true);
        if (!ready) GameFontText(v.x+(180+180*i)*s,v.y+575*s,12*s,"Coming later",kOverviewSoftInk,true);
    }
    if (m.props_visible && m.hover_choice >= 1 && m.hover_choice <= 3) {
        char tip[160];
        MoundTooltip(m.area, m.hover_choice, tip, sizeof(tip));
        GameFontText(v.x+360*s, v.y+642*s, 12*s, tip, kOverviewInk, true);
    }
    char ticket[128] = {};
    if (m.valid && SaveHasMapgenFlag(kMoundAreaUnlocks[m.area])) MoundTicketLine(m.area, ticket, sizeof(ticket));
    if (ticket[0]) GameFontText(v.x+360*s, v.y+458*s, 14*s, ticket, kOverviewInk, true);
    if (m.notice[0]) GameFontText(v.x+360*s, v.y+670*s, 12*s, m.notice, kOverviewInk, true);
}

bool MoundOfferInput(HWND window, UINT message, WPARAM, LPARAM l) {
    if (!MoundOfficeVisible()) { g_mound.mouse_choice = 0; return false; }
    if (message != WM_LBUTTONDOWN && message != WM_LBUTTONUP && message != WM_MOUSEMOVE) return false;
    RECT bounds{};
    if (!GetClientRect(window, &bounds)) return false;
    const auto v = GameViewBox(bounds.right, bounds.bottom);
    const float s = v.w / 1280.0f;
    if (s <= 0) return false;
    const float x = (static_cast<short>(LOWORD(l)) - v.x) / s;
    const float y = (static_cast<short>(HIWORD(l)) - v.y) / s;
    if (message == WM_LBUTTONDOWN && y >= 415 && y <= 455 && (x < 130 || x > 590) && x >= 80 && x <= 640) {
        g_mound.area = (g_mound.area + (x<130 ? kMoundLiveAreas-1 : 1)) % kMoundLiveAreas;
        g_mound.hover_choice = g_mound.mouse_choice = 0;
        g_mound.props_visible = false;
        return true;
    }
    if (!g_mound.props_visible) return false;
    int choice = x >= 100 && x < 620 && y >= 470 && y < 625 ?
        static_cast<int>((x - 90) / 180) + 1 : 0;
    g_mound.hover_choice = choice;
    if (choice && (!MoundSlotBuildable(g_mound.area, choice - 1) || !MoundOfferOpen(g_mound.area, choice))) choice=0;
    if (message == WM_MOUSEMOVE) return false;
    if (message == WM_LBUTTONDOWN) { g_mound.mouse_choice = choice; return choice >= 1 && choice <= 3; }
    const int captured = g_mound.mouse_choice;
    g_mound.mouse_choice = 0;
    if (captured && captured == choice && !MoundClaimReward(g_mound.area, choice))
        lstrcpyA(g_mound.notice, "Claim not finalized; retry the same reward");
    return captured;
}
