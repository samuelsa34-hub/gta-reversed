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
