#include "VehicleLifePolicy.h"
#include <iostream>
#include <limits>
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<#x<<" line "<<__LINE__<<'\n';return 1;} }while(false)
int main(){
 using namespace livingworld;
 CHECK(PoweredTrunkStep(0,true,.25)==.2);
 CHECK(PoweredTrunkStep(1,false,.25)==.8);
 CHECK(PoweredTrunkStep(.95,true,.25)==1);
 CHECK(PoweredTrunkStep(.05,false,.25)==0);
 CHECK(PoweredTrunkStep(.5,true,1)==-1);
 VehicleCondition c;
 CHECK(c.Valid());
 CHECK(SimulateDrive(c,{1,20,.8,.2,.3,true,{true,false,false,false}}));
 CHECK(c.fuel<60&&c.kilometres==.02&&c.tyres[0]<c.tyres[1]&&c.oil<100&&c.brakes<100);
 auto before=c;
 CHECK(!SimulateDrive(c,{1,500,0,0,0,true,{}}));
 CHECK(!SimulateDrive(c,{3,20,0,0,0,true,{}}));
 CHECK(!SimulateDrive(c,{1,20,std::numeric_limits<double>::quiet_NaN(),0,0,true,{}}));
 CHECK(c.fuel==before.fuel&&c.kilometres==before.kilometres);
 CHECK(SimulateDrive(c,{1,0,0,0,0,true,{}})&&c.fuel<before.fuel);
 before=c;
 CHECK(SimulateDrive(c,{1,20,0,0,0,false,{}})&&c.fuel==before.fuel);
 c.fuel=.0001;CHECK(SimulateDrive(c,{1,20,1,1,1,true,{true,true,true,true}})&&c.fuel==0);
 for(int i=0;i<10000;i++)CHECK(SimulateDrive(c,{1,100,1,1,1,true,{true,true,true,true}}));
 CHECK(c.Valid()&&c.tyres[0]==0&&c.brakes==0);
 std::uint64_t balance=1000;
 auto pay=[&](auto n){if(n>balance)return false;balance-=n;return true;};
 CHECK(PayVehicleService(c,VehicleService::Fuel,pay)&&c.fuel==60&&balance==820);
 CHECK(!PayVehicleService(c,VehicleService::Fuel,pay)&&balance==820);
 CHECK(PayVehicleService(c,VehicleService::Tyres,pay)&&c.tyres[0]==100&&balance==340);
 CHECK(!PayVehicleService(c,VehicleService::Brakes,pay)&&c.brakes==0&&balance==340);
 CHECK(PayVehicleService(c,VehicleService::Oil,pay)&&c.oil==100&&balance==250);
 ServiceLocation point{true,{10,20,3},0};
 CHECK(point.Near({18,20,3},0)&&!point.Near({18.1f,20,3},0)&&!point.Near({10,20,6},0)&&!point.Near({10,20,3},1));
 point.marked=false;CHECK(!point.Near({10,20,3},0));
 c.tyres[0]=101;CHECK(!c.Valid()&&!PayVehicleService(c,VehicleService::Oil,pay));
 return 0;
}
