#pragma once
#include "mound_state.h"
#include <array>
#include <cstddef>

namespace mound {
struct Save {
    CampaignState campaign;
    std::uint8_t pending_sewers = 0;
    std::uint8_t pending_junkyard = 0;
    std::uint8_t pending_other[AreaCount - 2] = {};
    std::uint8_t fort_bonus[5] = {};
    std::uint64_t fort_day = ~std::uint64_t(0);
    std::uint64_t fort_uid = 0;
};
constexpr std::size_t LegacySaveBytes = 4 + 4 + 1 + 8 + AreaCount * 10 + 1 + 4;
constexpr std::size_t Version2SaveBytes = LegacySaveBytes + 1 + 5 + 8 + 8;
constexpr std::size_t SaveBytes = Version2SaveBytes + AreaCount - 2;
using SaveBuffer = std::array<std::uint8_t, SaveBytes>;
inline std::uint32_t Checksum(const std::uint8_t* data, std::size_t size) {
    std::uint32_t hash = 2166136261u;
    for (std::size_t i = 0; i < size; ++i) hash = (hash ^ data[i]) * 16777619u;
    return hash;
}
inline bool Valid(const Save& save) {
    if (save.campaign.version != 1 || save.pending_sewers > 3 ||
        (save.pending_sewers && save.campaign.areas[0].choice) || save.pending_junkyard > 3 ||
        (save.pending_junkyard && save.campaign.areas[1].choice)) return false;
    unsigned upgrades = 0;
    for (auto count : save.fort_bonus) upgrades += count;
    if (upgrades > 8 || (!save.fort_uid && (upgrades || save.fort_day != ~std::uint64_t(0)))) return false;
    if (save.fort_uid && (save.campaign.areas[1].choice != 1 || save.campaign.areas[1].consumed ||
                         save.campaign.areas[1].item_uid != save.fort_uid)) return false;
    for (int i = 0; i < AreaCount; ++i) {
        const auto& a = save.campaign.areas[i];
        if (i >= 2 && (save.pending_other[i-2] > 3 || (save.pending_other[i-2] && a.choice))) return false;
        if (a.choice > 3 || (!a.choice && (a.consumed || a.item_uid)) ||
            (a.choice && (a.consumed ? a.item_uid != 0 : a.item_uid == 0))) return false;
        if (a.item_uid) for (int j = 0; j < i; ++j)
            if (a.item_uid == save.campaign.areas[j].item_uid) return false;
    }
    return true;
}
inline SaveBuffer Encode(const Save& save) {
    SaveBuffer bytes{};
    std::size_t at = 0;
    auto put = [&](std::uint64_t n, int size) {
        for (int i = 0; i < size; ++i) { bytes[at++] = static_cast<std::uint8_t>(n); n >>= 8; }
    };
    put(0x444e4f4d, 4);
    put(3, 4);
    put(save.campaign.ticket, 1);
    put(save.campaign.last_victory, 8);
    for (const auto& area : save.campaign.areas) {
        put(area.choice, 1); put(area.consumed, 1); put(area.item_uid, 8);
    }
    put(save.pending_sewers, 1);
    put(save.pending_junkyard, 1);
    for (auto choice : save.pending_other) put(choice, 1);
    for (auto count : save.fort_bonus) put(count, 1);
    put(save.fort_day, 8);
    put(save.fort_uid, 8);
    put(Checksum(bytes.data(), at), 4);
    return bytes;
}
inline bool Decode(const std::uint8_t* data, std::size_t size, Save& output) {
    if (!data || (size != SaveBytes && size != LegacySaveBytes && size != Version2SaveBytes)) return false;
    std::size_t at = 0;
    auto get = [&](int count) {
        std::uint64_t n = 0;
        for (int i = 0; i < count; ++i) n |= std::uint64_t(data[at++]) << (i * 8);
        return n;
    };
    Save candidate{};
    if (get(4) != 0x444e4f4d) return false;
    const auto format = get(4);
    if (!((format == 1 && size == LegacySaveBytes) || (format == 2 && size == Version2SaveBytes) ||
          (format == 3 && size == SaveBytes))) return false;
    auto flag = get(1); if (flag > 1) return false;
    candidate.campaign.ticket = flag != 0;
    candidate.campaign.last_victory = get(8);
    for (auto& area : candidate.campaign.areas) {
        area.choice = static_cast<std::uint8_t>(get(1));
        flag = get(1); if (flag > 1) return false;
        area.consumed = flag != 0;
        area.item_uid = get(8);
    }
    candidate.pending_sewers = static_cast<std::uint8_t>(get(1));
    if (format >= 2) {
        candidate.pending_junkyard = static_cast<std::uint8_t>(get(1));
        if (format >= 3) for (auto& choice : candidate.pending_other) choice = static_cast<std::uint8_t>(get(1));
        for (auto& count : candidate.fort_bonus) count = static_cast<std::uint8_t>(get(1));
        candidate.fort_day = get(8);
        candidate.fort_uid = get(8);
    }
    if (get(4) != Checksum(data, size - 4) || !Valid(candidate)) return false;
    output = candidate;
    return true;
}
inline bool UpgradeFort(Save& candidate, std::uint64_t uid, std::uint64_t day, unsigned stat) {
    const auto& owner = candidate.campaign.areas[1];
    if (!uid || owner.choice != 1 || owner.consumed || owner.item_uid != uid || stat >= 5 ||
        day == ~std::uint64_t(0) || (candidate.fort_uid && candidate.fort_uid != uid)) return false;
    unsigned total = 0;
    for (auto value : candidate.fort_bonus) total += value;
    if (total >= 8 || candidate.fort_day == day) return false;
    candidate.fort_uid = uid;
    candidate.fort_day = day;
    ++candidate.fort_bonus[stat];
    return true;
}
}
