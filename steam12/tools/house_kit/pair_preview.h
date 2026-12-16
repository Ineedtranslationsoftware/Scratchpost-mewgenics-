#pragma once

#include "foundation/targets.h"

namespace house_kit {
using house_rework::Tier;

enum class Job { Wingcat, Instigator };
struct Selection {
    Job job;
    Pair pair;
    float proposed_delta;
};

inline std::vector<Selection> select(const World& world, Id worker,
                                     const std::set<Id>& party, Job job) {
    std::vector<Selection> out;
    if (world.invalid || party.count(worker)) return out;
    const float delta = job == Job::Wingcat ? 15.0f : -15.0f;
    auto pairs = world.pairs(worker, [&world, job](Id a, Id b, Tier tier) {
        if (tier == Tier::Unknown) return false;
        const auto i = world.bonds.find(ordered(a,b));
        if (i == world.bonds.end()) return false;
        return job == Job::Wingcat ? house_rework::KeepHated(i->second) == false : true;
    });
    out.reserve(pairs.size());
    for (const Pair& p : pairs)
        if (!party.count(p.first) && !party.count(p.second))
            out.push_back({job, p, delta});
    return out;
}

inline std::vector<Selection> wingcat(const World& world, Id worker,
                                      const std::set<Id>& party) {
    return select(world, worker, party, Job::Wingcat);
}
inline std::vector<Selection> instigator(const World& world, Id worker,
                                         const std::set<Id>& party) {
    return select(world, worker, party, Job::Instigator);
}
}
