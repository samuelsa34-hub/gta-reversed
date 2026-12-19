#include "HomeUtilities.h"
#include <iostream>
#include <limits>
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<#x<<" line "<<__LINE__<<'\n';return 1;} }while(false)
int main(){
 using namespace livingworld;
 HomeLifeState s;
 HomeUtilities u;
 CHECK(u.Set(HomeDevice::Lights,true,s)&&u.Set(HomeDevice::Climate,true,s)&&u.Set(HomeDevice::PoolPump,true,s));
 CHECK(!u.Set(HomeDevice::Count,true,s));
 CHECK(!u.Tick(100,true,s)&&!u.Tick(60099,true,s));
 CHECK(u.Tick(60100,true,s)&&s.power==94&&s.water==99&&s.energy==79&&s.comfort==81);
 CHECK(!u.Tick(60100,true,s));
 CHECK(u.Tick(601000,true,s)&&s.power==88);
 CHECK(!u.Tick(602000,false,s)&&!u.Tick(900000,true,s)&&s.power==88);
 s.power=1;CHECK(u.Tick(960000,true,s)&&s.power==0);
 CHECK(u.Enabled(HomeDevice::Lights)&&!u.Enabled(HomeDevice::Climate)&&!u.Enabled(HomeDevice::PoolPump));
 CHECK(!u.Set(HomeDevice::TV,true,s));
 CHECK(u.Tick(1020000,true,s)&&!u.Enabled(HomeDevice::Lights));
 u.Reset();s.power=10;
 CHECK(u.Set(HomeDevice::Garage,true,s));
 const auto max=std::numeric_limits<std::uint32_t>::max();
 CHECK(!u.Tick(max-99,true,s));
 CHECK(!u.Tick(59899,true,s)&&u.Tick(59900,true,s)&&s.power==9);
 u.Reset();CHECK(!u.Enabled(HomeDevice::Garage));
 return 0;
}
