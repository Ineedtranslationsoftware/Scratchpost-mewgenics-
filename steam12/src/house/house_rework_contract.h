#pragma once
#include <cstdint>
#include <cmath>
#include <array>

namespace house_rework {
enum class Tier : std::uint8_t { Nemesis, Beefing, Neutral, Tight, Devoted, Unknown };
inline Tier Relationship(float score) {
    if (!std::isfinite(score) || score < -100 || score > 100) return Tier::Unknown;
    if (score <= -60) return Tier::Nemesis;
    if (score <= -25) return Tier::Beefing;
    if (score < 25) return Tier::Neutral;
    return score < 60 ? Tier::Tight : Tier::Devoted;
}
inline bool KeepLoved(float score) { return Relationship(score)!=Tier::Unknown && score>=30; }
inline bool KeepHated(float score) { return Relationship(score)!=Tier::Unknown && score<=-30; }
enum TraitPole : int { PoleNone = 0, PoleLow = -1, PoleHigh = 1 };
inline int PoleOf(int value) {
    const int d = value > 5 ? value - 5 : 5 - value;
    if (d <= 1) return PoleNone;
    return value < 5 ? PoleLow : PoleHigh;
}
struct ComboSpec { int trait_a, pole_a, trait_b, pole_b; };
inline constexpr ComboSpec kCombos[51] = {
    { 0,  0, -1,  0},
    { 0,  1, -1,  0},
    { 0, -1, -1,  0},
    { 1,  1, -1,  0},
    { 1, -1, -1,  0},
    { 2,  1, -1,  0},
    { 2, -1, -1,  0},
    { 3,  1, -1,  0},
    { 3, -1, -1,  0},
    { 4,  1, -1,  0},
    { 4, -1, -1,  0},
    { 0,  1,  1,  1},
    { 0,  1,  2,  1},
    { 0,  1,  3,  1},
    { 0,  1,  4,  1},
    { 1,  1,  2,  1},
    { 1,  1,  3,  1},
    { 1,  1,  4,  1},
    { 2,  1,  3,  1},
    { 2,  1,  4,  1},
    { 3,  1,  4,  1},
    { 0, -1,  1, -1},
    { 0, -1,  2, -1},
    { 0, -1,  3, -1},
    { 0, -1,  4, -1},
    { 1, -1,  2, -1},
    { 1, -1,  3, -1},
    { 1, -1,  4, -1},
    { 2, -1,  3, -1},
    { 2, -1,  4, -1},
    { 3, -1,  4, -1},
    { 0,  1,  1, -1},
    { 0, -1,  1,  1},
    { 0,  1,  2, -1},
    { 0, -1,  2,  1},
    { 0,  1,  3, -1},
    { 0, -1,  3,  1},
    { 0,  1,  4, -1},
    { 0, -1,  4,  1},
    { 1,  1,  2, -1},
    { 1, -1,  2,  1},
    { 1,  1,  3, -1},
    { 1, -1,  3,  1},
    { 1,  1,  4, -1},
    { 1, -1,  4,  1},
    { 2,  1,  3, -1},
    { 2, -1,  3,  1},
    { 2,  1,  4, -1},
    { 2, -1,  4,  1},
    { 3,  1,  4, -1},
    { 3, -1,  4,  1},
};
enum Job : unsigned char {
    JobGroomer, JobSparrer, JobRummager, JobKlepto, JobBully, JobWeirdo, JobHermit, JobLoafer,
    JobBouncer, JobWatchcat, JobDoorPopper, JobTrashGobbler, JobInstigator, JobWingcat,
    JobCopycat, JobClinger, JobShredder, JobHoarder, JobCount
};
inline constexpr unsigned char kDefaultJob[51] = {
    JobLoafer, JobHermit, JobWatchcat, JobWingcat, JobHermit,
    JobBully, JobCopycat, JobRummager, JobWatchcat, JobGroomer,
    JobBully, JobClinger, JobHoarder, JobWeirdo, JobClinger,
    JobSparrer, JobDoorPopper, JobWingcat, JobKlepto, JobSparrer,
    JobRummager, JobWatchcat, JobLoafer, JobWatchcat, JobBully,
    JobHermit, JobHermit, JobWeirdo, JobLoafer, JobWeirdo,
    JobBouncer, JobHermit, JobDoorPopper, JobClinger, JobBouncer,
    JobHermit, JobTrashGobbler, JobWeirdo, JobGroomer, JobCopycat,
    JobHoarder, JobBouncer, JobShredder, JobInstigator, JobGroomer,
    JobBouncer, JobRummager, JobBully, JobGroomer, JobKlepto,
    JobGroomer,
};
inline std::uint32_t TieHash(std::uint64_t id, int trait) {
    std::uint32_t h = 2166136261u;
    for (int i = 0; i < 8; ++i) h = (h ^ static_cast<std::uint8_t>(id >> (i * 8))) * 16777619u;
    return (h ^ static_cast<std::uint32_t>(trait + 1)) * 16777619u;
}
inline int ComboID(int skittish, int outgoing, int bossy, int impulsive, int friendly, std::uint64_t id) {
    const int v[5] = {skittish, outgoing, bossy, impulsive, friendly};
    int order[5] = {0, 1, 2, 3, 4}, dist[5], active = 0;
    for (int t = 0; t < 5; ++t) {
        dist[t] = v[t] > 5 ? v[t] - 5 : 5 - v[t];
        if (PoleOf(v[t]) != PoleNone) ++active;
    }
    if (active == 0) return 0;
    for (int a = 0; a < 5; ++a) {
        for (int b = a + 1; b < 5; ++b) {
            const int ta = order[a], tb = order[b];
            const bool swap = dist[tb] == dist[ta] ? TieHash(id, tb) > TieHash(id, ta) : dist[tb] > dist[ta];
            if (swap) { order[a] = tb; order[b] = ta; }
        }
    }
    int picked[2] = {-1, -1}, n = 0;
    for (int k = 0; k < 5 && n < 2; ++k) {
        if (PoleOf(v[order[k]]) != PoleNone) picked[n++] = order[k];
    }
    if (n == 1) return 1 + picked[0] * 2 + (PoleOf(v[picked[0]]) == PoleHigh ? 0 : 1);
    int a = picked[0], b = picked[1];
    if (a > b) { const int t = a; a = b; b = t; }
    const int pa = PoleOf(v[a]), pb = PoleOf(v[b]);
    for (int c = 1; c < 51; ++c) {
        const ComboSpec& s = kCombos[c];
        if (s.trait_b < 0) continue;
        if ((s.trait_a == a && s.pole_a == pa && s.trait_b == b && s.pole_b == pb) ||
            (s.trait_a == b && s.pole_a == pb && s.trait_b == a && s.pole_b == pa)) return c;
    }
    return 0;
}
inline Job DefaultJob(int combo) {
    return combo >= 0 && combo < 51 ? static_cast<Job>(kDefaultJob[combo]) : JobLoafer;
}
enum class Event : std::uint8_t {
    DepartureBefore, DepartureAfter, ReturnBefore, ReturnAfter, AbandonBefore, AbandonAfter,
    NightBefore, NightAfter, Morning, RoomAssignment, RoomChanged, Count
};
struct Notice {
    Event kind;
    std::uint64_t sequence, cat;
    std::int64_t day;
    char room[32];
};
using Observer = void(*)(const Notice&);

enum class Phase : std::uint8_t { Idle, Prepared, Away, Pending };
enum class Outcome : std::uint8_t { None, Returned, Abandoned };
struct Cycle {
    std::uint64_t serial=0, completed=0;
    Phase phase=Phase::Idle;
    Outcome outcome=Outcome::None;
};
inline bool Valid(const Cycle& c) {
    if (c.phase>Phase::Pending || c.outcome>Outcome::Abandoned || c.completed>c.serial) return false;
    if (c.phase==Phase::Idle) return c.completed==c.serial && c.outcome==Outcome::None;
    return c.serial>0 && c.completed==c.serial-1 &&
        ((c.phase==Phase::Pending)==(c.outcome!=Outcome::None));
}
inline bool Prepare(Cycle& c) {
    if (!Valid(c) || c.phase!=Phase::Idle || c.serial==UINT64_MAX) return false;
    ++c.serial; c.phase=Phase::Prepared; return true;
}
inline bool Depart(Cycle& c) {
    if (!Valid(c) || c.phase!=Phase::Prepared) return false;
    c.phase=Phase::Away; return true;
}
inline bool QueueReturn(Cycle& c, Outcome outcome) {
    if (!Valid(c) || c.phase!=Phase::Away || outcome==Outcome::None || outcome>Outcome::Abandoned) return false;
    c.phase=Phase::Pending; c.outcome=outcome; return true;
}
inline bool Complete(Cycle& c, std::uint64_t serial) {
    if (!Valid(c) || c.phase!=Phase::Pending || c.serial!=serial) return false;
    c.completed=c.serial; c.phase=Phase::Idle; c.outcome=Outcome::None; return true;
}
using CycleBytes=std::array<std::uint8_t,30>;
inline std::uint32_t Hash(const std::uint8_t* bytes,unsigned count) {
    std::uint32_t h=2166136261u;
    for (unsigned i=0;i<count;++i) h=(h^bytes[i])*16777619u;
    return h;
}
inline CycleBytes Encode(const Cycle& c) {
    CycleBytes b{}; unsigned at=0;
    auto put=[&](std::uint64_t n,int size) { while(size--) {b[at++]=static_cast<std::uint8_t>(n); n>>=8;} };
    put(0x4C435948,4); put(1,4); put(c.serial,8); put(c.completed,8);
    put(static_cast<unsigned>(c.phase),1); put(static_cast<unsigned>(c.outcome),1); put(Hash(b.data(),26),4);
    return b;
}
inline bool Decode(const std::uint8_t* bytes,unsigned size,Cycle& out) {
    if (!bytes || size!=30) return false;
    unsigned at=0;
    auto get=[&](int size) { std::uint64_t n=0; for(int i=0;i<size;++i) n|=std::uint64_t(bytes[at++])<<(i*8); return n; };
    if (get(4)!=0x4C435948 || get(4)!=1) return false;
    Cycle c; c.serial=get(8); c.completed=get(8); c.phase=static_cast<Phase>(get(1)); c.outcome=static_cast<Outcome>(get(1));
    if (get(4)!=Hash(bytes,26) || !Valid(c)) return false;
    out=c; return true;
}
}
