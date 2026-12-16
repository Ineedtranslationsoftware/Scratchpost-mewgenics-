#pragma once
#include <cstdint>

namespace mound {
constexpr int AreaCount = 24;
constexpr int YardSize = 5;
enum class Area : std::uint8_t {
    Sewers, Junkyard, Caves, Boneyard, Meatworld, Desert, Bunker, Crater,
    Moon, Core, DimensionX, Lab, Future, TheEnd, IceAge, Jurassic,
    EndOfTime, Beach, Pathocopia, Trench, Rim, NineCircles, Placeholder, Beehive
};
enum class Kind : std::uint8_t { Yard, Indoor, Gear, Consumable };
struct AreaState {
    std::uint8_t choice = 0;
    bool consumed = false;
    std::uint64_t item_uid = 0;
};
struct CampaignState {
    std::uint32_t version = 1;
    bool ticket = false;
    AreaState areas[AreaCount] = {};
    std::uint64_t last_victory = 0;
};
enum class ClaimResult { Ready, Invalid, Locked, NeedTicket, ReturnItem, Busy };
inline ClaimResult CanClaim(const CampaignState& state, int area, int choice,
                            bool unlocked, bool item_returned, bool busy) {
    if (area < 0 || area >= AreaCount || choice < 1 || choice > 3) return ClaimResult::Invalid;
    if (!unlocked) return ClaimResult::Locked;
    const auto& active = state.areas[area];
    if (!active.choice) return ClaimResult::Ready;
    if (!state.ticket) return ClaimResult::NeedTicket;
    if (busy) return ClaimResult::Busy;
    if (!active.consumed && !item_returned) return ClaimResult::ReturnItem;
    return ClaimResult::Ready;
}
inline bool RecordClaim(CampaignState& candidate, int area, int choice,
                        std::uint64_t new_uid, bool unlocked, bool returned, bool busy) {
    if (!new_uid || CanClaim(candidate, area, choice, unlocked, returned, busy) != ClaimResult::Ready)
        return false;
    if (candidate.areas[area].choice) candidate.ticket = false;
    candidate.areas[area] = {static_cast<std::uint8_t>(choice), false, new_uid};
    return true;
}
inline bool RecordConsumed(CampaignState& state, std::uint64_t uid) {
    if (!uid) return false;
    for (auto& area : state.areas) {
        if (area.choice && !area.consumed && area.item_uid == uid) {
            area.consumed = true;
            area.item_uid = 0;
            return true;
        }
    }
    return false;
}
inline bool RecordVictory(CampaignState& state, std::uint64_t serial, bool qualifying_true_boss) {
    if (!qualifying_true_boss || !serial || serial <= state.last_victory) return false;
    state.last_victory = serial;
    const bool earned = !state.ticket;
    state.ticket = true;
    return earned;
}
struct Placement {
    std::uint64_t uid = 0;
    std::uint8_t x = 0, y = 0, width = 0, height = 0;
    bool bolted = false;
};
inline bool Fits(const Placement* placed, int count, const Placement& piece) {
    if (count < 0 || count > 25 || (count && !placed) || !piece.uid ||
        !piece.width || !piece.height || piece.x + piece.width > YardSize ||
        piece.y + piece.height > YardSize) return false;
    for (int i = 0; i < count; ++i) {
        const auto& other = placed[i];
        if (other.uid == piece.uid) { if (other.bolted) return false; else continue; }
        if (piece.x < other.x + other.width && other.x < piece.x + piece.width &&
            piece.y < other.y + other.height && other.y < piece.y + piece.height) return false;
    }
    return true;
}
}
