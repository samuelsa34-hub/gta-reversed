#include "PropertyRegistry.h"
#include "GangRoutine.h"
#include "LifestyleProgress.h"
#include "GarageParkingPolicy.h"
#include "WorldSavePolicy.h"
#include <iostream>
#include <limits>
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while(false)
int main() {
    using namespace livingworld;
    static_assert(IsWorldSaveIntegerInRange(0, 3));
    static_assert(IsWorldSaveIntegerInRange(3, 3));
    static_assert(!IsWorldSaveIntegerInRange(256, 3));
    static_assert(!IsWorldSaveIntegerInRange(-1, 3));
    static_assert(!IsWorldSaveIntegerInRange(4, 3));
    PropertyRegistry properties;
    CHECK(properties.Register("Vinewood Villa", PropertyKind::Villa, {10.f,20.f,1.f}) == 1);
    CHECK(!properties.Register("Vinewood Villa", PropertyKind::Villa, {10.f,20.f,1.f}));
    CHECK(!properties.Register("VINEWOOD VILLA", PropertyKind::Villa, {10.f,20.f,1.f}));
    CHECK(!properties.Register("Bad", PropertyKind::Castle, {std::numeric_limits<float>::quiet_NaN(),0,0}));
    CHECK(properties.AddRoom(1,RoomKind::Lounge));
    CHECK(properties.AddRoom(1,RoomKind::Gym));
    CHECK(properties.SetRoomState(1,0,false,true,true));
    CHECK(!properties.SetRoomState(1,9,true,false,false));
    auto snapshot=properties.Properties();
    CHECK(snapshot[0].rooms[0].doorLocked);
    auto bad=snapshot;
    bad[0].rooms.push_back({static_cast<RoomKind>(99),true,false,false});
    CHECK(!properties.Restore(bad));
    CHECK(properties.Properties().size()==1);
    bad=snapshot; bad.push_back(bad[0]);
    CHECK(!properties.Restore(bad));
    bad=snapshot;
    bad[0].name="vinewood villa";
    bad.push_back(snapshot[0]);
    bad.back().id=2; // Different ID, same name case-insensitively.
    CHECK(!properties.Restore(bad));
    CHECK(properties.Restore(snapshot));
    CHECK(properties.Remove(1));
    CHECK(!properties.Remove(1));
    GangRoutine routines;
    CHECK(routines.Assign(0,GangActivity::Party,GangActivity::Sleep));
    CHECK(routines.ActivityAt(0,12)==GangActivity::Party);
    CHECK(routines.ActivityAt(0,23)==GangActivity::Sleep);
    CHECK(routines.ActivityAt(1,12)==GangActivity::Follow);
    CHECK(!routines.Assign(7,GangActivity::Guard,GangActivity::Sleep));
    auto plans=routines.Plans(); auto invalid=plans;
    invalid[1].nighttime=static_cast<GangActivity>(99);
    CHECK(!routines.Restore(invalid));
    CHECK(routines.Restore(plans));
    CHECK(routines.Clear(0));
    CHECK(routines.ActivityAt(0,12)==GangActivity::Follow);
    LifestyleProgress life;
    CHECK(life.Train(WorkoutKind::Cardio,60));
    CHECK(life.Train(WorkoutKind::Strength,60));
    CHECK(life.FitnessLevel()==2);
    CHECK(!life.Train(WorkoutKind::Mobility,121));
    CHECK(life.UseDevice(SmartDevice::Phone,15));
    CHECK(!life.UseDevice(SmartDevice::Phone,0));
    auto health=life.State();
    health.workoutMinutes[1]=LifestyleProgress::MaxTotalMinutes+1;
    CHECK(!life.Restore(health));
    CHECK(life.FitnessLevel()==2);
    CHECK(life.Restore(life.State()));
    static_assert(CanRecordParking({false,true,true,true,0}));
    static_assert(CanRecordParking({false,true,true,true,1225.f}));
    static_assert(!CanRecordParking({true,true,true,true,0}));
    static_assert(!CanRecordParking({false,true,false,true,0}));
    static_assert(!CanRecordParking({false,true,true,false,0}));
    static_assert(!CanRecordParking({false,true,true,true,1225.1f}));
    CHECK(!CanRecordParking({false,true,true,true,std::numeric_limits<float>::quiet_NaN()}));
}
