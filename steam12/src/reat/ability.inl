#include "field_names.h"
#include "target_rules.h"
#include "targeting.inl"
#include "limits.inl"
#include "attacks.inl"
#include "board.inl"
#include "care.inl"
#include "pocket.inl"
#include "restrictions.inl"
#include "timing.inl"

#include "readers/actions.inl"
#include "readers/stands.inl"
#include "readers/cards.inl"
#include "readers/modules.inl"
#include "readers/terrain.inl"
#include "readers/encounters.inl"

namespace REAT {
inline void ReadAbilityDefinition(const void* gon, AbilityKeywordInfo& info) {
    info.gon = gon;
    REAT::Attacks::ReadGon(gon, info);
    Readers::ActionFlags(gon, info);
    Readers::Commands(gon, info);
    Readers::Deck(gon, info);
    REAT::Targeting::ReadRange(gon, info);
    Readers::PickupAndElements(gon, info);
    REAT::Targeting::ReadStatus(gon, info);
    Readers::CardsAndSigils(gon, info);
    Readers::MarksAndForms(gon, info);
    Readers::EffectsAndProbes(gon, info);
    Readers::Modules(gon, info);
    Readers::MultiPick(gon, info);
    REAT::Board::ReadThrows(gon, info);
    REAT::Targeting::ReadInanimate(gon, info);
    REAT::Board::ReadSafety(gon, info);
    REAT::Board::ReadLaunch(gon, info);
    REAT::Board::ReadWallsAndRings(gon, info);
    REAT::Timing::ReadGon(gon, info);
    REAT::Restrictions::ReadGroups(gon, info);
    REAT::Board::ReadResources(gon, info);
    REAT::Board::ReadRingOptions(gon, info);
    REAT::Board::ReadCount(gon, info);
    REAT::Care::ReadKill(gon, info);
    REAT::Targeting::ReadHalf(gon, info);
    REAT::Care::ReadHit(gon, info);
    REAT::Care::ReadDemon(gon, info);
    Readers::PrimingAndAllies(gon, info);
    REAT::Pocket::ReadGon(gon, info);
    Readers::Orders(gon, info);
    REAT::Pocket::ReadCrit(gon, info);
    Readers::FlashAndEdges(gon, info);
    Readers::ScenesAndWalls(gon, info);
    Readers::PathsAndDrops(gon, info);
    REAT::Limits::ReadCharge(gon, info);
    Readers::Trails(gon, info);
    REAT::Limits::ReadCap(gon, info);
    Readers::BlocksAndForecast(gon, info);
}
}
