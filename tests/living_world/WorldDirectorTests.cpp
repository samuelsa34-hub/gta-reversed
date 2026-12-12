#include "WorldDirector.h"
#include <cassert>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    WorldDirector world;
    auto& agency = world.Agencies();
    CHECK(SpecialAgencyWorld::SiteCount == 14);
    CHECK(agency.State(14) == nullptr);
    CHECK(agency.Visit(14, true, false) == AgencyVisit::Invalid);
    CHECK(!agency.Interact(AgencyAction::Talk));
    CHECK(agency.Visit(0, false, false) == AgencyVisit::Denied);
    CHECK(agency.State(0)->denied == 1);
    CHECK(agency.Visit(0, true, true) == AgencyVisit::Busy);
    CHECK(agency.Visit(0, true, false) == AgencyVisit::Entered);
    CHECK(agency.Visit(1, true, false) == AgencyVisit::Busy);
    CHECK(!agency.Interact(AgencyAction::Toggle, true));
    CHECK(agency.Interact(AgencyAction::Toggle));
    CHECK(agency.State(0)->applianceOn);
    CHECK(agency.Interact(AgencyAction::Door));
    CHECK(agency.Interact(AgencyAction::Examine));
    CHECK(agency.Interact(AgencyAction::Rest));
    CHECK(agency.Interact(AgencyAction::Talk));
    CHECK(agency.Interact(AgencyAction::Training));
    CHECK(!agency.Interact(AgencyAction::Count));
    CHECK(agency.State(0)->interactions == 6);
    CHECK(agency.State(0)->doorOpen && agency.State(0)->exhibitSeen && agency.State(0)->rested);
    CHECK(agency.State(0)->conversations == 1 && agency.State(0)->training == 1);
    CHECK(agency.Leave());
    CHECK(!agency.Leave());
    for (std::size_t i = 0; i < SpecialAgencyWorld::SiteCount; ++i) {
        CHECK(agency.Visit(i, true, false) == AgencyVisit::Entered);
        CHECK(agency.Interact(AgencyAction::Talk));
        CHECK(agency.Leave());
        CHECK(SpecialAgencyWorld::StaffBudget(i, 12) > SpecialAgencyWorld::StaffBudget(i, 2));
    }
    CHECK(agency.State(0)->applianceOn && !agency.State(1)->applianceOn);
    CHECK(SpecialAgencyWorld::StaffBudget(0, 24) == 0);
    CHECK(world.Police().Record(EvidenceKind::Witness, 80, 1000) == 1);
    CHECK(world.Police().Record(EvidenceKind::VehiclePlate, 100, 1000) == 2);
    CHECK(world.Police().SimulatedHeat(2000) == 2);
    CHECK(world.Police().Suspicion(301'000) == 90);
    CHECK(world.Police().Dismiss(1));
    CHECK(!world.Police().Dismiss(1));
    CHECK(world.Police().SimulatedHeat(2000) == 1);
    world.Tick(601'000);
    CHECK(world.Police().Records().empty());
    CHECK(world.Police().SimulatedHeat(601'000) == 0);
    CHECK(!world.Police().Record(static_cast<EvidenceKind>(99), 80, 1000));
    CHECK(!world.Police().Record(EvidenceKind::Location, 0, 1000));

    CHECK(!world.Missions().Start(0));
    CHECK(world.Missions().Configure(WorldMissionKind::EscortContract,
        {"Meet the driver", "Escort reaches destination"}, 60000, 1500));
    CHECK(world.Missions().Start(100));
    CHECK(!world.Missions().Start(100));
    CHECK(world.Missions().FinishCurrentObjective());
    CHECK(world.Missions().ObjectiveIndex() == 1);
    world.Tick(59'999);
    CHECK(world.Missions().State() == WorldMissionState::Active);
    CHECK(world.Missions().FinishCurrentObjective());
    CHECK(world.Missions().State() == WorldMissionState::Completed);
    CHECK(world.Missions().RewardIfCompleted() == 1500);
    CHECK(!world.Missions().Abort());
    CHECK(world.Missions().Configure(WorldMissionKind::GangMeeting,
        {"Arrive at the office"}, 500, 300));
    CHECK(world.Missions().Start(UINT32_MAX - 100));
    world.Tick(200); // handles unsigned clock wrap
    CHECK(world.Missions().State() == WorldMissionState::Active);
    world.Tick(401);
    CHECK(world.Missions().State() == WorldMissionState::Failed);
    CHECK(world.Missions().RewardIfCompleted() == 0);
    CHECK(!world.Missions().Configure(WorldMissionKind::FictionalHeist, {}, 500, 300));

    const auto lieutenant = world.Social().AddContact("Marcus", SocialRole::Lieutenant, 60);
    CHECK(lieutenant == 1);
    CHECK(!world.Social().AddContact("MARCUS", SocialRole::Friend, 50));
    CHECK(!world.Social().AdjustTrust(1, 50));
    CHECK(world.Social().AdjustTrust(1, 10));
    CHECK(world.Social().Invite(1, SocialInvitation::Meeting));
    CHECK(!world.Social().Invite(1, SocialInvitation::Meeting));
    CHECK(world.Social().ClearInvitation(1));
    CHECK(!world.Social().ClearInvitation(1));
    const auto rival = world.Social().AddContact("Rival", SocialRole::Rival, 100);
    CHECK(rival == 2);
    CHECK(!world.Social().Invite(*rival, SocialInvitation::Party));

    CHECK(world.Economy().Credit(500000));
    CHECK(!world.Economy().Credit(EstateEconomy::MaxBalance));
    CHECK(world.Economy().Purchase(EstateAssetKind::Home, "Vinewood", 250000, 500) == 1);
    CHECK(world.Economy().Purchase(EstateAssetKind::Garage, "Grove", 100000, 100) == 2);
    CHECK(world.Economy().Balance() == 150000);
    CHECK(world.Economy().DailyUpkeep() == 600);
    CHECK(world.Economy().ChargeDailyUpkeep());
    CHECK(world.Economy().Balance() == 149400);
    CHECK(!world.Economy().Spend(200000));
    CHECK(!world.Economy().Purchase(EstateAssetKind::Business, "Too much", 200000, 0));
    CHECK(world.Economy().Spend(149400));
    CHECK(!world.Economy().ChargeDailyUpkeep());
    CHECK(world.Economy().Balance() == 0);
}
