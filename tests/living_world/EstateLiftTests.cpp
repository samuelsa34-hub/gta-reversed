#include "EstateLiftPolicy.h"
#include <iostream>
#include <limits>
#define CHECK(x) do {if(!(x)){std::cerr<<"FAIL "<<#x<<" line "<<__LINE__<<'\n';return 1;}}while(false)
int main(){
 using namespace livingworld;
 EstateLift lift;
 CHECK(lift.Mark(0,{{0,0,1},0},{0,0,0}));
 CHECK(lift.Mark(1,{{0,0,5},4},{0,0,0}));
 CHECK(!lift.Mark(2,{{3,0,9},8},{0,0,0}));
 CHECK(!lift.Mark(2,{{0,0,6},5},{0,0,0}));
 CHECK(!lift.Mark(2,{{0,0,1},0},{0,0,0}));
 CHECK(lift.Mark(2,{{0,0,9},8},{0,0,0}));
 CHECK(!lift.Start(0,1,100,{1,0,1},true));
 CHECK(!lift.Start(0,1,100,{0,0,1},false));
 CHECK(lift.Start(0,1,100,{0,0,1},true));
 CHECK(!lift.Mark(3,{{0,0,13},12},{0,0,0}));
 CHECK(!lift.Ready(3099)&&lift.Ready(3100));
 lift.Observe(3100,{0,0,2},true);CHECK(!lift.Active());
 CHECK(lift.Start(1,2,4000,{0,0,5},true));
 lift.Observe(4001,{0,0,5},false);CHECK(!lift.Active());
 CHECK(lift.Start(1,2,4000,{0,0,5},true));
 lift.Observe(19001,{0,0,5},true);CHECK(!lift.Active());
 const auto max=std::numeric_limits<std::uint32_t>::max();
 CHECK(lift.Start(1,0,max-99,{0,0,5},true));
 CHECK(lift.Ready(2900));lift.Cancel();CHECK(!lift.Ready(2900));
 lift.Reset();CHECK(!lift.Landings()[0]&&!lift.Active());
 return 0;
}
