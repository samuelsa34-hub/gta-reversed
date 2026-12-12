#include "HouseholdState.h"
#include <cstdlib>
#include <cstring>
#include <limits>
#include <iostream>
using namespace livingworld::household;
static void check(bool ok) { if(!ok) { std::cerr<<"Household test failed\n"; std::exit(1); } }
static unsigned kind(const char* name) {
    for(unsigned i=0;i<CatalogSize;++i) if(std::strcmp(Catalog[i].name,name)==0) return i;
    std::abort();
}
int main() {
    State s;
    check(CatalogSize>=70);
    check(s.Add(CatalogSize,1,0)==0);
    check(s.Add(kind("Dog"),0,0)==0);
    check(s.Add(kind("Dog"),1,256)==0);
    const auto window=s.Add(kind("Window / glass"),1,0);
    check(window!=0);
    check(s.Apply(window,Action::OpenClose));
    check(s.Apply(window,Action::Damage));
    check(s.Find(window)->condition==0&&!s.Find(window)->opened);
    check(!s.Apply(window,Action::OpenClose));
    check(s.Apply(window,Action::Repair));
    check(s.Find(window)->condition==100);
    const auto safe=s.Add(kind("Safe"),1,0);
    check(s.Apply(safe,Action::ToggleLock));
    check(!s.Apply(safe,Action::OpenClose));
    check(!s.Apply(safe,Action::Deposit));
    check(s.Apply(safe,Action::ToggleLock));
    check(s.Apply(safe,Action::OpenClose));
    check(!s.Apply(safe,Action::ToggleLock));
    check(s.Apply(safe,Action::Deposit));
    check(s.Apply(safe,Action::Withdraw));
    check(!s.Apply(safe,Action::Withdraw));
    const auto plate=s.Add(kind("Plate"),2,3);
    check(s.Apply(plate,Action::Use));
    check(s.Find(plate)->cleanliness==90);
    check(s.Apply(plate,Action::Clean));
    const auto tv=s.Add(kind("Television"),2,3);
    check(s.Apply(tv,Action::TogglePower));
    check(!s.Apply(tv,Action::Damage));
    check(s.Find(tv)->powered);
    const auto food=s.Add(kind("Food"),2,3);
    for(int i=0;i<10;++i) check(s.Apply(food,Action::ConsumeOne));
    check(!s.Apply(food,Action::ConsumeOne));
    check(s.Apply(food,Action::Refill));
    const auto dog=s.Add(kind("Dog"),2,3);
    const auto cat=s.Add(kind("Cat"),2,3);
    for(int i=0;i<20;++i) s.AdvanceHour();
    check(s.Find(dog)->hunger==100&&s.Find(cat)->energy==0);
    check(!s.Apply(dog,Action::Play));
    check(s.Apply(dog,Action::Feed));
    check(s.Find(dog)->hunger==65);
    check(s.Apply(dog,Action::Rest));
    check(s.Apply(dog,Action::Play));
    check(Local(true,true,false,3,*s.Find(cat),9.f,2.f));
    check(!Local(true,true,true,3,*s.Find(cat),0.f,0.f));
    check(!Local(true,true,false,0,*s.Find(cat),0.f,0.f));
    check(!Local(true,true,false,3,*s.Find(cat),9.1f,0.f));
    check(!Local(true,true,false,3,*s.Find(cat),0.f,std::numeric_limits<float>::quiet_NaN()));
    State restored;
    check(restored.Restore(s.Items(),s.NextId()));
    check(restored.Find(dog)->hunger==65&&restored.Find(tv)->powered);
    auto invalid=s.Items();
    invalid.push_back(invalid.front());
    check(!restored.Restore(invalid,s.NextId()));
    check(restored.Find(dog)->hunger==65);
    invalid=s.Items(); invalid[0].kind=CatalogSize;
    check(!restored.Restore(invalid,s.NextId()));
    invalid=s.Items(); invalid[0].powered=true;
    check(!restored.Restore(invalid,s.NextId()));
    check(!restored.Restore(s.Items(),dog));
    check(restored.Remove(dog)); check(!restored.Find(dog));
    check(restored.Add(kind("Dog"),2,3)>cat);
    while(restored.Items().size()<State::Limit) check(restored.Add(kind("Plate"),1,0)!=0);
    check(restored.Add(kind("Plate"),1,0)==0);
    restored.Clear(); check(restored.Items().empty()&&restored.NextId()==1);
    std::cout<<"Household state checks passed\n";
}
