struct SwBox { float x, y, w, h; int side; };
struct SwCell { short x, y, w, h; };
struct SwText { SwBox box; int halign, valign; float step; };
struct SwGlyph { signed char w, h, bx, by, advance; };
struct SwLimb { SwBox box; SwCell outline, middle; bool flip; SwBox hover; int zone; };
struct SwSocket { SwBox box; SwCell cell; SwBox lock; };
struct SwKey { float time, value, in, out; };
struct SwColor { float r, g, b, a; };
struct SwButton { SwColor normal, over, down, off; };
constexpr int kSwAtlasW = 512, kSwAtlasH = 1024;
constexpr int kSwSocketIcon = 26;
constexpr int kSwFontAscent = 8, kSwFontDescent = 2, kSwFontLine = 10;
constexpr float kSwFontSize = 3;
namespace swc {
constexpr SwCell abdomenMiddle{155, 529, 40, 30};
constexpr SwCell abdomenOutline{196, 529, 40, 30};
constexpr SwCell armMiddle{265, 563, 36, 21};
constexpr SwCell armOutline{302, 563, 36, 21};
constexpr SwCell barBlood{339, 563, 2, 19};
constexpr SwCell barBrain{0, 590, 96, 2};
constexpr SwCell barFood{97, 590, 61, 1};
constexpr SwCell barFoodOrange{159, 590, 61, 1};
constexpr SwCell barThermometer{199, 563, 7, 24};
constexpr SwCell barWater{221, 590, 49, 1};
constexpr SwCell barWaterOrange{271, 590, 49, 1};
constexpr SwCell computerBack{239, 0, 159, 271};
constexpr SwCell criticalpanelpiece{54, 563, 94, 25};
constexpr SwCell crusMiddle{149, 563, 24, 25};
constexpr SwCell crusOutline{174, 563, 24, 25};
constexpr SwCell disfiguredExpWound{240, 462, 46, 45};
constexpr SwCell dislocatedBone{297, 529, 20, 27};
constexpr SwCell dollScreen{0, 0, 238, 296};
constexpr SwCell footMiddle{39, 529, 24, 32};
constexpr SwCell footOutline{64, 529, 24, 32};
constexpr SwCell forearmMiddle{342, 563, 34, 17};
constexpr SwCell forearmOutline{377, 563, 34, 17};
constexpr SwCell fracturedBone{318, 529, 20, 27};
constexpr SwCell handMiddle{339, 529, 29, 27};
constexpr SwCell handOutline{369, 529, 29, 27};
constexpr SwCell headMiddle{287, 462, 46, 45};
constexpr SwCell headoutline{334, 462, 46, 45};
constexpr SwCell hemothoraxFill{412, 563, 22, 17};
constexpr SwCell limbBleed{435, 563, 11, 17};
constexpr SwCell limbBleedOuter{207, 563, 33, 23};
constexpr SwCell locked{447, 563, 15, 16};
constexpr SwCell lungFill{482, 563, 7, 15};
constexpr SwCell modearmor{194, 462, 22, 48};
constexpr SwCell modewound{217, 462, 22, 48};
constexpr SwCell radFill{463, 563, 18, 16};
constexpr SwCell screenSkills{129, 297, 134, 72};
constexpr SwCell screenSkillsGlow{264, 297, 128, 66};
constexpr SwCell screenSmallStatic{0, 462, 128, 66};
constexpr SwCell screenStatic{0, 297, 128, 164};
constexpr SwCell syringeOutline{237, 529, 29, 29};
constexpr SwCell syringefill{490, 563, 13, 13};
constexpr SwCell thighMiddle{381, 462, 31, 44};
constexpr SwCell thighOutline{413, 462, 31, 44};
constexpr SwCell thoraxMiddle{445, 462, 38, 33};
constexpr SwCell thoraxOutline{0, 529, 38, 33};
constexpr SwCell toxinOutline{267, 529, 29, 29};
constexpr SwCell toxinOutlineDither{241, 563, 23, 23};
constexpr SwCell uiBlock{129, 462, 64, 64};
constexpr SwCell uiBlockSmall{89, 529, 32, 32};
constexpr SwCell veil{399, 0, 1, 256};
constexpr SwCell woundview{122, 529, 32, 32};
constexpr SwCell woundviewblock0{399, 529, 26, 26};
constexpr SwCell woundviewblock1{426, 529, 26, 26};
constexpr SwCell woundviewblock2{453, 529, 26, 26};
constexpr SwCell woundviewblock3{480, 529, 26, 26};
constexpr SwCell woundviewblock4{0, 563, 26, 26};
constexpr SwCell woundviewblock5{27, 563, 26, 26};
}
namespace swb {
constexpr SwBox ComputerBack{19.00f, 20.00f, 477.00f, 813.00f, 0};
constexpr SwBox SkillsBack{1501.90f, 13.94f, 402.00f, 216.00f, 2};
constexpr SwBox SkillsBack_Image{1510.90f, 22.94f, 384.00f, 198.00f, 2};
constexpr SwBox SkillsBack_LVStrength{1522.85f, 61.43f, 60.22f, 25.00f, 2};
constexpr SwBox SkillsBack_LVRes{1522.85f, 121.44f, 60.22f, 25.00f, 2};
constexpr SwBox SkillsBack_LVInt{1522.85f, 181.44f, 60.22f, 25.00f, 2};
constexpr SwBox ExperimentTitle{9.00f, 13.94f, 417.77f, 84.62f, 0};
constexpr SwBox ExperimentTitle_Species{36.30f, 30.94f, 264.00f, 25.00f, 0};
constexpr SwBox ExperimentTitle_BodyStat{36.30f, 51.14f, 372.43f, 25.00f, 0};
constexpr SwBox StatMenu{9.12f, 69.62f, 417.77f, 570.75f, 0};
constexpr SwBox StatMenu_Background{28.10f, 89.02f, 384.00f, 492.00f, 0};
constexpr SwBox StatMenu_VITALS{28.10f, 91.83f, 384.00f, 25.00f, 0};
constexpr SwBox StatMenu_BrainBar{103.08f, 124.90f, 288.26f, 6.00f, 0};
constexpr SwBox StatMenu_BrainText{93.98f, 133.77f, 81.45f, 25.00f, 0};
constexpr SwBox StatMenu_TempFill{373.11f, 218.01f, 21.00f, 72.00f, 0};
constexpr SwBox StatMenu_FoodFill{76.00f, 290.00f, 183.00f, 3.00f, 0};
constexpr SwBox StatMenu_OvereatFill{76.00f, 290.00f, 183.00f, 3.00f, 0};
constexpr SwBox StatMenu_WaterFill{76.10f, 257.00f, 147.00f, 3.00f, 0};
constexpr SwBox StatMenu_OverhydrateFill{76.10f, 257.00f, 147.00f, 3.00f, 0};
constexpr SwBox StatMenu_BloodFill{46.16f, 166.92f, 6.00f, 57.00f, 0};
constexpr SwBox StatMenu_RadFill{343.10f, 386.02f, 54.00f, 48.00f, 0};
constexpr SwBox StatMenu_ConscText{302.03f, 139.53f, 74.00f, 25.00f, 0};
constexpr SwBox StatMenu_OxyText{302.00f, 482.16f, 74.00f, 30.00f, 0};
constexpr SwBox StatMenu_ImmuneText{185.19f, 172.80f, 74.00f, 17.85f, 0};
constexpr SwBox StatMenu_PainText{302.03f, 164.12f, 74.00f, 30.00f, 0};
constexpr SwBox StatMenu_BloodText{84.86f, 173.03f, 86.88f, 17.99f, 0};
constexpr SwBox StatMenu_BPMText{67.02f, 482.17f, 50.64f, 30.00f, 0};
constexpr SwBox StatMenu_BleedText{84.90f, 206.07f, 74.00f, 18.12f, 0};
constexpr SwBox StatMenu_TempText{302.02f, 230.10f, 74.00f, 17.84f, 0};
constexpr SwBox StatMenu_RRText{46.04f, 440.02f, 72.16f, 30.00f, 0};
constexpr SwBox StatMenu_OpiateText{139.04f, 440.02f, 72.16f, 30.00f, 0};
constexpr SwBox StatMenu_OpiateText1{243.88f, 440.02f, 72.16f, 30.00f, 0};
constexpr SwBox StatMenu_RadText{323.01f, 434.12f, 74.00f, 30.00f, 0};
constexpr SwBox StatMenu_WaterText{235.22f, 248.06f, 56.16f, 17.94f, 0};
constexpr SwBox StatMenu_FoodText{271.19f, 280.46f, 53.83f, 18.67f, 0};
constexpr SwBox StatMenu_ECG{40.00f, 515.00f, 360.00f, 75.00f, 0};
constexpr SwBox StatMenu_PressureHover{130.83f, 482.16f, 114.25f, 30.00f, 0};
constexpr SwBox StatMenu_LungFill1{46.18f, 391.99f, 21.00f, 45.00f, 0};
constexpr SwBox StatMenu_LungFill2{85.18f, 391.99f, 21.00f, 45.00f, 0};
constexpr SwBox StatMenu_HemothoraxFill{43.15f, 388.99f, 66.00f, 51.00f, 0};
constexpr SwBox StatMenu_StaminaText{40.00f, 386.23f, 78.20f, 53.80f, 0};
constexpr SwBox StatMenu_OpiateBack{133.00f, 383.02f, 87.00f, 87.00f, 0};
constexpr SwBox StatMenu_OpiateFill{153.99f, 398.03f, 39.00f, 39.00f, 0};
constexpr SwBox StatMenu_ToxinFill{244.10f, 383.03f, 69.00f, 69.00f, 0};
constexpr SwBox StatMenu_ToxinBack{232.10f, 383.02f, 87.00f, 87.00f, 0};
constexpr SwBox LimbView{12.77f, 611.78f, 414.45f, 228.45f, 0};
constexpr SwBox LimbView_Background{28.00f, 604.98f, 384.00f, 198.00f, 0};
constexpr SwBox LimbView_LimbName{31.58f, 607.57f, 376.84f, 25.00f, 0};
constexpr SwBox LimbView_BleedBar{363.94f, 737.00f, 33.00f, 51.00f, 0};
constexpr SwBox LimbView_BleedText{292.19f, 734.02f, 65.76f, 44.76f, 0};
constexpr SwBox LimbView_InfectionText{150.96f, 718.50f, 55.27f, 25.00f, 0};
constexpr SwBox LimbView_HealTimeText{210.94f, 772.20f, 65.76f, 25.00f, 0};
constexpr SwBox LimbView_FracDislocImage{240.92f, 712.90f, 60.00f, 81.00f, 0};
constexpr SwBox LimbView_LimbBleedOuter{303.98f, 724.96f, 99.00f, 69.00f, 0};
constexpr SwBox ModeToggle{421.30f, 629.30f, 66.00f, 144.00f, 0};
constexpr SwBox PanelCritical{819.00f, 958.70f, 282.00f, 75.00f, 1};
constexpr SwBox PanelCritical_Text{851.46f, 971.36f, 219.19f, 49.68f, 1};
constexpr SwBox CloseButton{-0.00f, 976.15f, 96.10f, 96.10f, 0};
}
namespace swt {
constexpr SwText SkillsBack_LVStrength{{1522.85f, 61.43f, 60.22f, 25.00f, 2}, 0, 1, 30.00f};
constexpr SwText SkillsBack_LVRes{{1522.85f, 121.44f, 60.22f, 25.00f, 2}, 0, 1, 30.00f};
constexpr SwText SkillsBack_LVInt{{1522.85f, 181.44f, 60.22f, 25.00f, 2}, 0, 1, 30.00f};
constexpr SwText ExperimentTitle_Species{{36.30f, 30.94f, 264.00f, 25.00f, 0}, 0, 1, 30.00f};
constexpr SwText ExperimentTitle_BodyStat{{36.30f, 51.14f, 372.43f, 25.00f, 0}, 0, 1, 30.00f};
constexpr SwText StatMenu_VITALS{{28.10f, 91.83f, 384.00f, 25.00f, 0}, 1, 1, 30.00f};
constexpr SwText StatMenu_BrainText{{93.98f, 133.77f, 81.45f, 25.00f, 0}, 0, 1, 30.00f};
constexpr SwText StatMenu_ConscText{{302.03f, 139.53f, 74.00f, 25.00f, 0}, 2, 1, 30.00f};
constexpr SwText StatMenu_OxyText{{302.00f, 482.16f, 74.00f, 30.00f, 0}, 2, 1, 30.00f};
constexpr SwText StatMenu_ImmuneText{{185.19f, 172.80f, 74.00f, 17.85f, 0}, 2, 1, 30.00f};
constexpr SwText StatMenu_PainText{{302.03f, 164.12f, 74.00f, 30.00f, 0}, 2, 1, 30.00f};
constexpr SwText StatMenu_BloodText{{84.86f, 173.03f, 86.88f, 17.99f, 0}, 0, 1, 30.00f};
constexpr SwText StatMenu_BPMText{{67.02f, 482.17f, 50.64f, 30.00f, 0}, 0, 1, 30.00f};
constexpr SwText StatMenu_BleedText{{84.90f, 206.07f, 74.00f, 18.12f, 0}, 0, 1, 30.00f};
constexpr SwText StatMenu_TempText{{302.02f, 230.10f, 74.00f, 17.84f, 0}, 2, 1, 30.00f};
constexpr SwText StatMenu_RRText{{46.04f, 440.02f, 72.16f, 30.00f, 0}, 0, 1, 30.00f};
constexpr SwText StatMenu_OpiateText{{139.04f, 440.02f, 72.16f, 30.00f, 0}, 0, 1, 30.00f};
constexpr SwText StatMenu_OpiateText1{{243.88f, 440.02f, 72.16f, 30.00f, 0}, 2, 1, 30.00f};
constexpr SwText StatMenu_RadText{{323.01f, 434.12f, 74.00f, 30.00f, 0}, 2, 1, 30.00f};
constexpr SwText StatMenu_WaterText{{235.22f, 248.06f, 56.16f, 17.94f, 0}, 0, 1, 30.00f};
constexpr SwText StatMenu_FoodText{{271.19f, 280.46f, 53.83f, 18.67f, 0}, 0, 1, 30.00f};
constexpr SwText LimbView_LimbName{{31.58f, 607.57f, 376.84f, 25.00f, 0}, 1, 1, 30.00f};
constexpr SwText LimbView_BleedText{{292.19f, 734.02f, 65.76f, 44.76f, 0}, 2, 0, 17.86f};
constexpr SwText LimbView_InfectionText{{150.96f, 718.50f, 55.27f, 25.00f, 0}, 0, 1, 30.00f};
constexpr SwText LimbView_HealTimeText{{210.94f, 772.20f, 65.76f, 25.00f, 0}, 0, 2, 20.92f};
constexpr SwText PanelCritical_Text{{851.46f, 971.36f, 219.19f, 49.68f, 1}, 1, 1, 21.96f};
}
constexpr SwGlyph kSwGlyphs[95] = {
    {0, 0, 0, 0, 4}, {1, 5, 0, 5, 2}, {3, 2, 0, 5, 4}, {5, 5, 0, 5, 6}, {3, 5, 0, 5, 4}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {1, 2, 0, 5, 2},
    {3, 5, 0, 5, 4}, {3, 5, 0, 5, 4}, {3, 3, 0, 5, 4}, {3, 3, 0, 3, 4}, {1, 2, 0, 1, 2}, {3, 1, 0, 2, 4}, {1, 1, 0, 1, 2}, {5, 5, 0, 5, 6},
    {5, 5, 0, 5, 6}, {3, 5, 0, 5, 4}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {3, 5, 0, 5, 4},
    {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {1, 3, 0, 3, 2}, {1, 4, 0, 3, 2}, {3, 5, 0, 5, 4}, {3, 3, 0, 4, 4}, {3, 5, 0, 5, 4}, {5, 5, 0, 5, 6},
    {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6},
    {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6},
    {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6},
    {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {5, 5, 0, 5, 6}, {3, 5, 0, 5, 4}, {5, 5, 0, 5, 6}, {3, 5, 0, 5, 4}, {3, 2, 0, 5, 4}, {5, 1, 0, 1, 6},
    {2, 2, 0, 5, 3}, {4, 3, 0, 3, 5}, {3, 5, 0, 5, 4}, {3, 3, 0, 3, 4}, {3, 5, 0, 5, 4}, {3, 3, 0, 3, 4}, {2, 5, 0, 4, 3}, {3, 5, 0, 3, 4},
    {3, 5, 0, 5, 4}, {1, 4, 0, 4, 2}, {2, 6, -1, 4, 2}, {3, 5, 0, 5, 4}, {2, 5, 0, 5, 3}, {5, 3, 0, 3, 6}, {3, 3, 0, 3, 4}, {3, 3, 0, 3, 4},
    {3, 5, 0, 3, 4}, {3, 5, 0, 3, 4}, {2, 3, 0, 3, 3}, {2, 4, 0, 3, 3}, {2, 5, 0, 5, 3}, {3, 3, 0, 3, 4}, {3, 3, 0, 3, 4}, {5, 3, 0, 3, 6},
    {3, 3, 0, 3, 4}, {3, 5, 0, 3, 4}, {3, 4, 0, 3, 4}, {3, 5, 0, 5, 4}, {1, 5, 0, 5, 2}, {3, 5, 0, 5, 4}, {4, 2, 0, 3, 5},
};
constexpr SwLimb kSwLimbs[15] = {
    {{891.00f, 234.00f, 138.00f, 135.00f, 1}, {334, 462, 46, 45}, {287, 462, 46, 45}, false, {903.73f, 237.16f, 115.33f, 130.04f, 1}, 4},
    {{903.00f, 366.00f, 114.00f, 99.00f, 1}, {0, 529, 38, 33}, {445, 462, 38, 33}, false, {902.34f, 367.20f, 115.33f, 97.55f, 1}, 3},
    {{900.00f, 465.00f, 120.00f, 90.00f, 1}, {196, 529, 40, 30}, {155, 529, 40, 30}, false, {902.34f, 464.75f, 115.33f, 88.16f, 1}, 6},
    {{810.00f, 369.00f, 108.00f, 63.00f, 1}, {302, 563, 36, 21}, {265, 563, 36, 21}, false, {809.39f, 377.31f, 92.94f, 55.67f, 1}, 2},
    {{708.00f, 384.00f, 102.00f, 51.00f, 1}, {377, 563, 34, 17}, {342, 563, 34, 17}, false, {709.49f, 384.70f, 99.91f, 48.28f, 1}, 2},
    {{624.00f, 369.00f, 87.00f, 81.00f, 1}, {369, 529, 29, 27}, {339, 529, 29, 27}, false, {626.11f, 372.52f, 83.37f, 74.38f, 1}, 1},
    {{1002.00f, 369.00f, 108.00f, 63.00f, 1}, {302, 563, 36, 21}, {265, 563, 36, 21}, true, {1019.06f, 377.31f, 92.94f, 55.67f, 1}, 2},
    {{1110.00f, 384.00f, 102.00f, 51.00f, 1}, {377, 563, 34, 17}, {342, 563, 34, 17}, true, {1112.00f, 384.70f, 99.91f, 48.28f, 1}, 2},
    {{1209.00f, 369.00f, 87.00f, 81.00f, 1}, {369, 529, 29, 27}, {339, 529, 29, 27}, true, {1211.90f, 372.52f, 83.37f, 74.38f, 1}, 1},
    {{867.00f, 540.00f, 93.00f, 132.00f, 1}, {413, 462, 31, 44}, {381, 462, 31, 44}, false, {869.77f, 552.91f, 90.23f, 115.99f, 1}, 5},
    {{876.00f, 662.97f, 72.00f, 75.00f, 1}, {174, 563, 24, 25}, {149, 563, 24, 25}, false, {879.00f, 668.90f, 66.34f, 68.75f, 1}, 8},
    {{876.00f, 725.97f, 72.00f, 96.00f, 1}, {64, 529, 24, 32}, {39, 529, 24, 32}, false, {879.00f, 737.65f, 66.34f, 83.89f, 1}, 8},
    {{960.00f, 540.00f, 93.00f, 132.00f, 1}, {413, 462, 31, 44}, {381, 462, 31, 44}, true, {960.00f, 552.91f, 90.23f, 115.99f, 1}, 5},
    {{972.20f, 662.97f, 72.00f, 75.00f, 1}, {174, 563, 24, 25}, {149, 563, 24, 25}, true, {975.03f, 668.90f, 66.34f, 68.75f, 1}, 8},
    {{972.20f, 725.97f, 72.00f, 96.00f, 1}, {64, 529, 24, 32}, {39, 529, 24, 32}, true, {975.03f, 737.66f, 66.34f, 83.89f, 1}, 8},
};
constexpr SwBox kSwDollScreen{603.00f, 120.00f, 714.00f, 888.00f, 1};
constexpr SwBox kSwDisfigured{891.00f, 234.00f, 138.00f, 135.00f, 1};
constexpr SwSocket kSwSockets[6] = {
    {{627.10f, 278.00f, 80.00f, 80.00f, 1}, {399, 529, 26, 26}, {644.58f, 293.98f, 45.05f, 48.05f, 1}},
    {{1214.60f, 278.00f, 80.00f, 80.00f, 1}, {426, 529, 26, 26}, {1232.08f, 293.98f, 45.05f, 48.05f, 1}},
    {{920.00f, 142.60f, 80.00f, 80.00f, 1}, {453, 529, 26, 26}, {937.48f, 158.58f, 45.05f, 48.05f, 1}},
    {{822.90f, 835.00f, 80.00f, 80.00f, 1}, {480, 529, 26, 26}, {840.38f, 850.98f, 45.05f, 48.05f, 1}},
    {{920.00f, 835.00f, 80.00f, 80.00f, 1}, {0, 563, 26, 26}, {937.48f, 850.98f, 45.05f, 48.05f, 1}},
    {{1016.80f, 835.00f, 80.00f, 80.00f, 1}, {27, 563, 26, 26}, {1034.28f, 850.98f, 45.05f, 48.05f, 1}},
};
constexpr SwKey kSwHeart[12] = {
    {-0.1000f, 0.0000f, 0.000f, 1.235f},
    {-0.0059f, 0.1162f, -0.016f, -0.378f},
    {0.1640f, -0.2316f, -0.057f, 28.833f},
    {0.2854f, 0.9988f, -0.368f, -0.144f},
    {0.3720f, -0.6999f, 0.319f, -0.266f},
    {0.4413f, -0.2915f, 7.326f, 2.529f},
    {0.5197f, -0.2318f, 0.715f, 1.104f},
    {0.5627f, 0.0882f, 13.444f, 7.385f},
    {0.6199f, 0.2699f, 0.985f, 0.354f},
    {0.7046f, 0.1489f, -2.370f, -1.885f},
    {0.8602f, -0.0407f, -0.190f, -0.000f},
    {1.0000f, 0.0000f, 0.291f, 0.000f},
};
constexpr SwColor kSwInk{0.094f, 0.725f, 0.231f, 1.000f};
constexpr SwColor kSwInkAlert{1.000f, 0.000f, 0.032f, 1.000f};
constexpr SwColor kSwCriticalInk{1.000f, 0.085f, 0.131f, 1.000f};
constexpr SwColor kSwTraceInk{0.169f, 0.875f, 0.502f, 1.000f};
constexpr int kSwTraceW = 120, kSwTraceH = 25;
constexpr float kSwVeil = 0.616f;
constexpr SwButton kSwModeButton{{0.184f, 0.878f, 0.506f, 1.000f}, {0.552f, 1.000f, 0.759f, 1.000f}, {1.000f, 1.000f, 1.000f, 0.000f}, {0.784f, 0.784f, 0.784f, 0.502f}};
constexpr SwButton kSwCloseButton{{1.000f, 1.000f, 1.000f, 1.000f}, {0.840f, 0.840f, 0.840f, 1.000f}, {0.660f, 0.660f, 0.660f, 1.000f}, {0.784f, 0.784f, 0.784f, 0.502f}};
