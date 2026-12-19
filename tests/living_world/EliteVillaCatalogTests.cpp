#include "EliteVillaCatalog.h"
#include <cstdlib>
#include <cstring>
#include <limits>
#include <iostream>
using namespace livingworld::elite;
static void check(bool b) { if(!b) { std::cerr<<"Elite villa test failed\n"; std::exit(1); } }
int main() {
    check(Villas.size()==9);
    std::array<unsigned,3> counts{};
    for(std::size_t i=0;i<Villas.size();++i) {
        const auto& v=Villas[i];
        ++counts[static_cast<unsigned>(v.faction)];
        check(v.maxGuests>=12&&v.maxGuests<=24&&v.security>=1&&v.security<=5);
        check(v.eventStart<24&&v.eventEnd<24&&v.eventStart!=v.eventEnd);
        check(EventActive(v,v.eventStart)&&!EventActive(v,v.eventEnd));
        for(std::size_t j=0;j<i;++j) {
            check(std::strcmp(v.name,Villas[j].name)!=0);
            check(std::strcmp(v.owner,Villas[j].owner)!=0);
        }
    }
    check(counts[0]==3&&counts[1]==3&&counts[2]==3);
    check(EventActive(Villas[1],0)&&!EventActive(Villas[1],4));
    District d;
    const std::array<float,3> p{100,200,10}, q{150,200,10};
    check(d.Query(0,p,0,20,true)==Access::Unmapped);
    check(d.Survey(0,p,0));
    check(!d.Survey(0,q,0));
    check(!d.Survey(1,p,0));
    check(d.Survey(1,q,0));
    check(!d.Survey(2,{0,0,std::numeric_limits<float>::quiet_NaN()},0));
    check(d.Query(0,p,0,20,false)==Access::NotLocal);
    check(d.Query(0,p,1,20,true)==Access::NotLocal);
    check(d.Query(0,q,0,20,true)==Access::NotLocal);
    check(d.Query(0,p,0,12,true)==Access::Closed);
    check(d.Query(0,p,0,20,true)==Access::InviteOnly);
    check(!d.Visit(0,p,0,20,true));
    for(int i=0;i<4;++i) check(d.Meet(0,p,0,20,true));
    check(d.Query(0,p,0,20,true)==Access::Guest);
    check(d.Visit(0,p,0,20,true));
    check(d.All()[0].visits==1&&d.All()[1].visits==0&&d.All()[1].reputation==0);
    District copy;
    check(copy.Restore(d.All()));
    check(copy.All()[0].visits==1);
    auto bad=d.All(); bad[1].entrance=p;
    check(!copy.Restore(bad));
    check(copy.All()[0].visits==1);
    bad=d.All(); bad[3].reputation=10;
    check(!copy.Restore(bad));
    bad=d.All(); bad[0].reputation=101;
    check(!copy.Restore(bad));
    std::cout<<"Elite villa catalog checks passed\n";
}
