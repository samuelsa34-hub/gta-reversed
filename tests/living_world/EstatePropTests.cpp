#include "EstatePropPolicy.h"
#include <iostream>
#include <limits>
#define CHECK(x) do {if(!(x)){std::cerr<<"FAIL "<<#x<<" line "<<__LINE__<<'\n';return 1;}}while(false)
int main(){
 using namespace livingworld;
 for(unsigned i=0;i<7;i++)CHECK(PropSpec(static_cast<EstatePropKind>(i)).model>0);
 CHECK(PropSpec(EstatePropKind::Count).model==0);
 PropPose p{{0,0,2},0};
 CHECK(p.Valid()&&PropNear(p.point,{3,0,2},3,1));
 CHECK(!PropNear(p.point,{3,0,4},3,1));
 auto gate=PropAt(p,EstatePropKind::Gate,1);
 CHECK(gate.point[0]==4&&gate.point[2]==2);
 auto door=PropAt(p,EstatePropKind::Door,1);
 CHECK(std::fabs(door.heading-1.570796327f)<.001f&&door.point==p.point);
 CHECK(PropPoseNear(p,{{.1f,0,2},.1f}));
 CHECK(!PropPoseNear(p,gate));
 EstatePropMotor m;
 CHECK(!m.Start(EstatePropKind::Chair,true,0));
 CHECK(m.Start(EstatePropKind::Door,true,0)&&!m.Start(EstatePropKind::Door,false,0));
 CHECK(m.Plan(49,true)<0&&m.Active());
 for(unsigned t=100;t<=2000;t+=100){auto n=m.Plan(t,true);CHECK(n>=0);m.Acknowledge(n,true);}
 CHECK(m.Amount()>.99f);
 if(m.Active()){auto n=m.Plan(2100,true);m.Acknowledge(n,true);}
 CHECK(!m.Active()&&m.Amount()==1);
 CHECK(m.Start(EstatePropKind::Gate,false,3000));
 auto n=m.Plan(3100,true);m.Acknowledge(n,false);
 CHECK(!m.Active()&&m.Amount()==1);
 CHECK(m.Start(EstatePropKind::Gate,false,4000));
 CHECK(m.Plan(4501,true)<0&&!m.Active());
 CHECK(m.Start(EstatePropKind::Gate,false,5000));
 CHECK(m.Plan(5100,false)<0&&!m.Active());
 CHECK(m.Start(EstatePropKind::Gate,false,std::numeric_limits<std::uint32_t>::max()-49));
 n=m.Plan(50,true);CHECK(n<1&&n>=0);m.Acknowledge(n,true);
 CHECK(m.Amount()<1);
 p.heading=std::numeric_limits<float>::quiet_NaN();CHECK(!p.Valid());
 return 0;
}
