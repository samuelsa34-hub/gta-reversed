#include "HomeLifePolicy.h"
#include <iostream>
#include <limits>
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<#x<<" line "<<__LINE__<<'\n';return 1;} }while(false)
int main(){
 using namespace livingworld;
 HomeLifeState s;
 CHECK(s.Valid());
 for(unsigned i=0;i<24;i++)CHECK(ActivityForStation(static_cast<HouseStation>(i))!=HomeActivity::None);
 HomeActivitySession a;
 CHECK(a.Start(1,HomeActivity::Cook,0,100,s));
 CHECK(!a.Start(2,HomeActivity::Eat,0,100,s));
 CHECK(!a.Update(8099,true,s)&&a.Active()&&s.food==20);
 CHECK(a.Update(8100,true,s)&&!a.Active()&&s.food==18&&s.fullness==100&&s.cleanliness==95);
 CHECK(!a.Update(8100,true,s)&&s.food==18);
 CHECK(a.Start(2,HomeActivity::Rest,0,9000,s));
 CHECK(!a.Update(10000,false,s)&&!a.Active()&&s.energy==80);
 constexpr auto max=std::numeric_limits<std::uint32_t>::max();
 CHECK(a.Start(3,HomeActivity::Rest,0,max-99,s));
 CHECK(!a.Update(7899,true,s)&&a.Active());
 CHECK(a.Update(7900,true,s)&&s.energy==100);
 s.energy=0;CHECK(!a.Start(4,HomeActivity::Workout,0,0,s));
 s.water=0;CHECK(!CompleteHomeActivity(s,HomeActivity::Shower));
 std::uint64_t cash=20;
 auto pay=[&](unsigned n){if(n>cash)return false;cash-=n;return true;};
 CHECK(!BuyHomeSupply(s,HomeSupply::Food,pay)&&s.food==18);
 CHECK(BuyHomeSupply(s,HomeSupply::Water,pay)&&s.water==20&&cash==5);
 CHECK(CompleteHomeActivity(s,HomeActivity::Shower)&&s.hygiene==100&&s.water==15);
 CHECK(!BuyHomeSupply(s,static_cast<HomeSupply>(99),pay));
 s.water=101;CHECK(!s.Valid()&&!CompleteHomeActivity(s,HomeActivity::Rest));
 return 0;
}
