#include "attack_fields.h"
namespace REAT { namespace Attacks {
inline void ReadCurveSteps(const void* definition, SpiralConfig& config);
inline void ReadSpiral(const void* definition, SpiralConfig& config) {
    int value = 0;
    if (ReadFieldInt(definition, "damage_instance", "curve_path_damage", "spiral_path_damage", 0, 999,
                     &value)) {
        config.path_damage = value;
    }
    if (ReadFieldInt(definition, "target", "curve_satellites", "spiral_satellites", 0,
                     kSpiralMaxSatellites, &value)) {
        config.satellites = value;
    }
    if (ReadFieldInt(definition, "damage_instance", "curve_satellite_damage", "spiral_satellite_damage",
                     0, 999, &value)) {
        config.satellite_damage = value;
    }
    if (ReadFieldInt(definition, "target", "curve_satellite_max_range", "curve_satellite_range", 0, 64, &value, "spiral_satellite_range")) {
        config.satellite_range = value;
    }
    if (ReadFieldInt(definition, "damage_instance", "curve_satellite_stacks", "spiral_satellite_stacks",
                     1, 99, &value)) {
        config.satellite_stacks = value;
    }
    if (ReadFieldInt(definition, "damage_instance", "curve_target_stacks", "spiral_target_stacks", 1, 99,
                     &value)) {
        config.target_stacks = value;
    }
    char text[kIdBufSize] = {};
    if (ReadFieldText(definition, "target", "curve_satellite_projectile", "spiral_satellite_projectile",
                      text, sizeof(text)) &&
        text[0] && StringLength(text) < sizeof(config.satellite_clip)) {
        CopyRuleText(config.satellite_clip, sizeof(config.satellite_clip), text);
    }
    text[0] = 0;
    if (ReadFieldText(definition, "damage_instance", "curve_satellite_status", "spiral_satellite_status",
                      text, sizeof(text)) && text[0] &&
        StringLength(text) < sizeof(config.satellite_status)) {
        CopyRuleText(config.satellite_status, sizeof(config.satellite_status), text);
    }
    text[0] = 0;
    if (ReadFieldText(definition, "damage_instance", "curve_target_status", "spiral_target_status",
                      text, sizeof(text)) && text[0] &&
        StringLength(text) < sizeof(config.target_status)) {
        CopyRuleText(config.target_status, sizeof(config.target_status), text);
    }
    ReadCurveSteps(definition, config);
}

constexpr int kStepWords = 96;
inline void ReadCurveSteps(const void* definition, SpiralConfig& config) {
    const FieldSource at = FindField(definition, "target", "curve_steps", nullptr);
    if (!at.node) return;
    config.steps_on = true;
    char words[kStepWords][16] = {};
    const char* list[kStepWords] = {};
    int count = 0;
    const Gon::Children items = Gon::ReadChildren(GonFieldNode(at.node, at.key), kStepWords);
    bool read = items.state == Gon::State::Ready;
    if (read) {
        for (const Gon::Child item : items) {
            GameString value;
            const int type = item.Type();
            if (type == 3 || type == 4 || !ReadGonValueString(item.node, &value)) { read = false; break; }
            const bool ok = StdStringReadValue(&value, words[count], sizeof(words[count]));
            if (g_game_string_destroy) g_game_string_destroy(&value);
            if (!ok) { read = false; break; }
            list[count] = words[count];
            ++count;
        }
    }
    if (!read || !ParseSteps(list, count, &config.steps)) {
        static const char* const kStraight[] = {"forward", "1"};
        ParseSteps(kStraight, 2, &config.steps);
        Log(kSpiralOwner, "curve_steps did not read; that shot flies straight");
    }
    config.pierce = ReadFieldBool(definition, "target", "curve_piercing", "curve_pierce", true);
    config.walls = static_cast<int>(Walls::Stop);
    char mode[16] = {};
    if (ReadFieldText(definition, "target", "curve_wall_mode", "curve_walls", mode, sizeof(mode))) {
        if (TextEquals(mode, "bounce")) config.walls = static_cast<int>(Walls::Bounce);
        else if (TextEquals(mode, "skip")) config.walls = static_cast<int>(Walls::Skip);
        else if (!TextEquals(mode, "stop")) Log(kSpiralOwner, "curve_wall_mode is stop, bounce or skip; using stop");
    }
    config.range = 8;
    const FieldSource range_at = FindField(definition, "target", "max_range", nullptr);
    if (range_at.node && !ReadGonSignedInt(range_at.node, range_at.key, 1, 99, &config.range)) {
        config.range = 8;
    }
    config.length = config.range < kStepMaxLength ? config.range : kStepMaxLength;
}
}}
