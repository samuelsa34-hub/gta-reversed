#include "EstateLayoutPolicy.h"
#include <iostream>
#include <limits>
#define CHECK(x) do {if(!(x)){std::cerr<<"FAIL "<<#x<<" line "<<__LINE__<<'\n';return 1;}}while(false)
int main(){
 using namespace livingworld;
 for(unsigned i=0;i<static_cast<unsigned>(EstatePropKind::Count);i++)CHECK(PropSpec(static_cast<EstatePropKind>(i)).model>0);
 std::vector<SavedEstateProp> layout{{EstatePropKind::Bed,{{0,0,4},0}},{EstatePropKind::Sofa,{{0,0,0},0}}};
 CHECK(ValidEstateLayout(layout,{0,0,0},0));
 CHECK(!ValidEstateLayout(layout,{0,0,0},-1));
 CHECK(!ValidEstateLayout(layout,{500,0,0},0));
 auto bad=layout;bad[1].pose.point[2]=4;CHECK(!ValidEstateLayout(bad,{0,0,0},0));
 bad=layout;bad[0].kind=EstatePropKind::Count;CHECK(!ValidEstateLayout(bad,{0,0,0},0));
 bad=layout;bad[0].pose.heading=std::numeric_limits<float>::quiet_NaN();CHECK(!ValidEstateLayout(bad,{0,0,0},0));
 bad.resize(13);CHECK(!ValidEstateLayout(bad,{0,0,0},0));
 CHECK(PropMatchesStation(EstatePropKind::Bed,HouseStation::Bedroom));
 CHECK(PropMatchesStation(EstatePropKind::Fridge,HouseStation::Kitchen));
 CHECK(PropMatchesStation(EstatePropKind::Shower,HouseStation::Spa));
 CHECK(!PropMatchesStation(EstatePropKind::Bed,HouseStation::Kitchen));
 CHECK(!PropMatchesStation(EstatePropKind::Gate,HouseStation::GarageShowroom));
 return 0;
}
