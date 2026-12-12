#include "FreeRoamContractPolicy.h"
#include "WorldDirector.h"
#include <climits>
#include <iostream>
#include <limits>
#define CHECK(x) do { if(!(x)){std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n';return 1;} }while(false)
int main() {
    using namespace livingworld;
    CHECK(CanStartFreeRoamContract({0,0,10},{60,0,0},true,false));
    CHECK(!CanStartFreeRoamContract({0,0,0},{59.9f,0,0},true,false));
    CHECK(!CanStartFreeRoamContract({0,0,0},{60,0,0},true,true));
    CHECK(!CanStartFreeRoamContract({0,0,0},{60,0,0},false,false));
    CHECK(ReachedFreeRoamWaypoint({0,0,19},{12,0,0},true,false));
    CHECK(!ReachedFreeRoamWaypoint({0,0,0},{12.1f,0,0},true,false));
    CHECK(!ReachedFreeRoamWaypoint({0,0,0},{0,0,0},true,true));
    CHECK(!CanStartFreeRoamContract({0,0,0},{std::numeric_limits<float>::infinity(),0,0},true,false));
    CHECK(!ReachedFreeRoamWaypoint({0,0,0},{std::numeric_limits<float>::quiet_NaN(),0,0},true,false));
    WorldDirector world;
    CHECK(world.Missions().Configure(WorldMissionKind::BusinessDelivery,{"Reach the waypoint"},900'000u,1'000u));
    CHECK(world.Missions().Start(100));
    CHECK(world.Missions().RewardIfCompleted() == 0);
    CHECK(ReachedFreeRoamWaypoint({100,100,0},{107,100,40},true,false));
    CHECK(world.Missions().FinishCurrentObjective());
    CHECK(world.Missions().State() == WorldMissionState::Completed);
    CHECK(world.Economy().Credit(world.Missions().RewardIfCompleted()));
    CHECK(world.Economy().Balance() == 1'000u);
    const auto lieutenant = world.Social().AddContact("Lieutenant",SocialRole::Lieutenant,80);
    CHECK(lieutenant == 1);
    CHECK(!world.Social().AdjustTrust(1, INT_MAX));
    CHECK(!world.Social().AdjustTrust(1, INT_MIN));
    CHECK(world.Social().AdjustTrust(1,-30));
    CHECK(world.Social().Invite(1,SocialInvitation::Meeting));
}
