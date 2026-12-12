#include "CityLifePolicy.h"
#include <cstdlib>
#include <limits>
#include <iostream>
using namespace livingworld::city;
#define CHECK(x) do { if(!(x)) { std::cerr << "Failed: " << #x << '\n'; return EXIT_FAILURE; } } while(false)
int main() {
 CHECK(Venues.size()==28);
 for(unsigned i=0;i<Venues.size();++i) {
  const auto v=static_cast<Venue>(i);
  CHECK(Spec(v)); CHECK(!Rooms(v).rooms[0].empty());
  for(unsigned h=0;h<24;++h) CHECK(Occupancy(v,h)<=Spec(v)->capacity);
 }
 CHECK(Open(23,20,5)); CHECK(Open(3,20,5)); CHECK(!Open(5,20,5));
 CHECK(!Open(24,0,0)); CHECK(!CanEnter(Venue::House,12,false,false,false));
 CHECK(CanEnter(Venue::House,12,true,false,false));
 CHECK(!CanEnter(Venue::Office,10,true,false,false));
 CHECK(CanEnter(Venue::Office,10,false,true,false));
 CHECK(!CanEnter(Venue::School,10,true,true,false));
 CHECK(!CanEnter(Venue::Store,23,false,false,true));
 CHECK(Routine(Role::Fisher,9)==Activity::Fish);
 CHECK(Routine(Role::Worker,9)==Activity::Work);
 CHECK(Routine(Role::Student,9)==Activity::Study);
 CHECK(Routine(Role::Worker,2)==Activity::Sleep);
 const auto child=HouseholdMember(42,2);
 CHECK(child.age==Age::Child && child.role==Role::Student);
 CHECK(!AtHome(child,10)); CHECK(AtHome(child,2));
 CHECK(child.id==HouseholdMember(42,2).id);
 CHECK(child.id!=HouseholdMember(43,2).id);
 CHECK(!HouseholdMember(0,0).id); CHECK(!HouseholdMember(1,6).id);
 Registry reg;
 const Point door{10,20,3,0};
 CHECK(reg.Add({1,Venue::Store,door,1,true}));
 CHECK(!reg.Add({2,Venue::Store,door,2,true}));
 CHECK(!reg.Add({1,Venue::Store,{40,20,3,0},2,true}));
 CHECK(reg.Add({2,Venue::House,{40,20,3,0},2,false}));
 CHECK(reg.CanVisit(1,door,10,false,false,false));
 CHECK(!reg.CanVisit(1,{10,20,3,1},10,false,false,false));
 CHECK(!reg.CanVisit(2,{40,20,3,0},10,true,false,false));
 CHECK(!Near(door,{std::numeric_limits<float>::quiet_NaN(),20,3,0},3,2));
 SocialContext c{true,true,true,true,true,false,door,{11,20,3,0}};
 CHECK(CanChat(c)); c.transition=true; CHECK(!CanChat(c));
 c.transition=false;c.tasksFree=false;CHECK(!CanChat(c));
 return EXIT_SUCCESS;
}
