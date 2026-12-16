#pragma once
#include <cstdint>

namespace mound_policy {

enum Fixture : std::uint32_t {
    kFixtureCabana = 1u << 0,
    kFixtureProbation = 1u << 1,
    kFixtureOldGuard = 1u << 2,
    kFixtureDoorsOff = 1u << 3,
};

enum Block : std::uint32_t {
    kBlockNone = 0,
    kBlockHibernating = 1u << 0,
    kBlockAway = 1u << 1,
    kBlockSabbath = 1u << 2,
    kBlockCabana = 1u << 3,
    kBlockProbation = 1u << 4,
    kBlockOldGuard = 1u << 5,
};

struct Room {
    std::uint32_t fixtures;
    bool veteran_present;
};
struct Cat {
    bool hibernating;
    bool away;
};
struct Night {
    bool sabbath;
    bool doors_off;
};

inline std::uint32_t OldGuardActive(const Room& r) {
    return (r.fixtures & kFixtureOldGuard) && r.veteran_present ? kBlockOldGuard : kBlockNone;
}

inline std::uint32_t CatBlocks(const Cat& c) {
    return (c.hibernating ? kBlockHibernating : 0u) | (c.away ? kBlockAway : 0u);
}

inline std::uint32_t FightBlocks(const Room& r, const Cat& a, const Cat& b, const Night& n) {
    std::uint32_t m = CatBlocks(a) | CatBlocks(b) | OldGuardActive(r);
    if (n.sabbath) m |= kBlockSabbath;
    if (r.fixtures & kFixtureCabana) m |= kBlockCabana;
    return m;
}

inline std::uint32_t BreedBlocks(const Room& a_room, const Room& b_room, const Cat& a, const Cat& b) {
    std::uint32_t m = CatBlocks(a) | CatBlocks(b) | OldGuardActive(a_room) | OldGuardActive(b_room);
    if ((a_room.fixtures | b_room.fixtures) & kFixtureProbation) m |= kBlockProbation;
    return m;
}

inline std::uint32_t MoveBlocks(const Room& from, const Cat& c, const Night& n) {
    std::uint32_t m = CatBlocks(c);
    if (n.sabbath) m |= kBlockSabbath;
    if (from.fixtures & kFixtureProbation) m |= kBlockProbation;
    return m;
}

inline std::uint32_t ExileBlocks(const Room& from, const Cat& c, const Night& n) {
    return MoveBlocks(from, c, n) | OldGuardActive(from);
}

inline bool ArrivalRoomAllowed(const Room& r) { return !(r.fixtures & kFixtureCabana); }

struct NegativeContribution {
    std::uint64_t fixture_uid;
    int stat;
    double amount;
};

inline double AllocateWhiteOut(const NegativeContribution* items, int count, double budget,
                               double cancel[3]) {
    cancel[0] = cancel[1] = cancel[2] = 0.0;
    if (!items || count <= 0 || count > 256 || !(budget > 0.0)) return 0.0;
    int order[256];
    int n = 0;
    for (int i = 0; i < count; ++i)
        if (items[i].stat >= 0 && items[i].stat <= 2 && items[i].amount < 0.0) order[n++] = i;
    for (int i = 1; i < n; ++i) {
        const int key = order[i];
        int j = i - 1;
        while (j >= 0 && (items[order[j]].fixture_uid > items[key].fixture_uid ||
                          (items[order[j]].fixture_uid == items[key].fixture_uid &&
                           items[order[j]].stat > items[key].stat))) {
            order[j + 1] = order[j];
            --j;
        }
        order[j + 1] = key;
    }
    double remaining = budget, total = 0.0;
    for (int i = 0; i < n && remaining > 0.0; ++i) {
        const auto& it = items[order[i]];
        const double give = -it.amount < remaining ? -it.amount : remaining;
        cancel[it.stat] += give;
        remaining -= give;
        total += give;
    }
    return total;
}

}
