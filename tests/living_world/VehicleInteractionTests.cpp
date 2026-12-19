#include "VehicleInteractionPolicy.h"
#include "GarageRegistry.h"
#include <iostream>
#include <limits>
#include <type_traits>
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)
struct Car { int refs{}; };
int main() {
    using namespace livingworld;
    for (unsigned bits=0; bits<1024; ++bits) {
        VehicleAccessReading reading{(bits&1u)!=0,(bits&2u)!=0,(bits&4u)!=0,(bits&8u)!=0,
            (bits&16u)!=0,(bits&32u)!=0,(bits&64u)!=0,(bits&128u)!=0,(bits&256u)!=0,(bits&512u)!=0,6.25f,1.8f};
        CHECK(CanAccessVehicle(reading)==(bits==1023u));
        CHECK(CanAccessCargo(reading,true,1.f)==(bits==1023u));
    }
    VehicleAccessReading read{true,true,true,true,true,true,true,true,true,true,6.25f,1.8f};
    CHECK(!CanAccessCargo(read,false,1.f) && !CanAccessCargo(read,true,.74f));
    CHECK(CanAccessCargo(read,true,.75f));
    read.distanceSquared=6.26f; CHECK(!CanAccessVehicle(read));
    read.distanceSquared=0; read.heightDifference=std::numeric_limits<float>::quiet_NaN(); CHECK(!CanAccessVehicle(read));
    VehicleSessionBindings<Car,2> links; Car a{},b{},c{};
    auto reg=[](Car*& p){++p->refs;}; auto rel=[](Car*& p){--p->refs;p=nullptr;};
    CHECK(!links.Bind(0,&a,reg) && !links.Bind(1,nullptr,reg));
    CHECK(!links.Bind(1,&a,[](Car*& p){p=nullptr;}));
    CHECK(links.Bind(1,&a,reg) && links.Bind(2,&b,reg));
    CHECK(!links.Bind(3,&a,reg) && !links.Bind(1,&c,reg) && !links.Bind(3,&c,reg));
    CHECK(links.IdOf(&a)==1 && links.Find(2)==&b);
    CHECK(links.Clear(1,rel) && a.refs==0 && links.Bind(3,&c,reg));
    links.ClearAll(rel); CHECK(b.refs==0 && c.refs==0);
    GarageRegistry g;
    CHECK(g.Register(411,"Car","LW-1","Home",{0,0,0})==1);
    CHECK(g.Register(400,"SUV","LW-2","Home",{0,0,0})==2);
    CHECK(!g.Rename(1,"New","LW-2") && g.Rename(1,"New","LW-3"));
    CHECK(g.AssignEstateBay(1,12) && !g.AssignEstateBay(2,12) && !g.AssignEstateBay(1,13));
    CHECK(g.AssignEstateBay(1,0) && g.AssignEstateBay(2,12));
    std::uint64_t balance=1000;
    auto spend=[&](std::uint64_t n){if(n>balance)return false;balance-=n;return true;};
    auto credit=[&](std::uint64_t n){balance+=n;return true;};
    CHECK(!g.RecordAcquisition(1,1001,spend) && balance==1000);
    CHECK(g.RecordAcquisition(1,300,spend) && balance==700);
    CHECK(!g.RecordAcquisition(1,300,spend) && !g.RecordSale(1,301,credit) && balance==700);
    CHECK(!g.RecordSale(2,1,credit) && balance==700);
    CHECK(g.ProvisionCarried("First aid",99));
    CHECK(g.TransferCargo(1,"first aid",90,true));
    CHECK(g.CarriedItems()[0].quantity==9 && g.Find(1)->trunk[0].quantity==90);
    CHECK(!g.TransferCargo(1,"First aid",10,true));
    CHECK(g.TransferCargo(1,"First aid",9,true) && g.CarriedItems().empty());
    CHECK(g.ProvisionCarried("First aid",1));
    CHECK(!g.TransferCargo(1,"First aid",1,true));
    CHECK(g.CarriedItems()[0].quantity==1 && g.Find(1)->trunk[0].quantity==99);
    CHECK(!g.TransferCargo(1,"First aid",99,false));
    CHECK(g.TransferCargo(1,"First aid",98,false));
    CHECK(g.CarriedItems()[0].quantity==99 && g.Find(1)->trunk[0].quantity==1);
    CHECK(g.TransferCargo(2,"First aid",99,true));
    CHECK(g.CarriedItems().empty() && g.Find(2)->trunk[0].quantity==99);
    CHECK(!g.TransferCargo(99,"First aid",1,true));
    CHECK(g.ProvisionCarried("Tools",4));
    GarageRegistry restored;
    CHECK(restored.Restore(g.Records(),g.NextId(),g.CarriedItems()));
    CHECK(restored.CarriedItems()[0].quantity==4 && restored.Find(2)->trunk[0].quantity==99);
    CHECK(restored.Find(1)->acquisitionCost==300 && restored.Find(2)->estateBay==12);
    CHECK(!g.RecordSale(1,200,credit) && balance==700);
    auto invalid=g.Records(); invalid[0].estateBay=12;
    CHECK(!restored.Restore(invalid,g.NextId(),g.CarriedItems()));
    CHECK(!restored.Restore(g.Records(),g.NextId(),{{"Tools",1},{"tools",2}}));
    CHECK(restored.CarriedItems()[0].quantity==4);
    for(unsigned i=0;i<GarageRegistry::MaxTrunkItemTypes-1;++i) CHECK(g.AddTrunkItem(1,"Item "+std::to_string(i),1));
    CHECK(!g.TransferCargo(1,"Tools",1,true) && g.CarriedItems()[0].quantity==4);
    GarageRegistry sale;
    CHECK(sale.Register(411,"Car","LW-9","Home",{0,0,0})==1);
    CHECK(sale.RecordAcquisition(1,200,spend) && balance==500);
    CHECK(!sale.RecordSale(1,150,[](std::uint64_t){return false;}));
    CHECK(sale.Find(1) && balance==500);
    CHECK(sale.RecordSale(1,150,credit) && balance==650 && !sale.Find(1));
    CHECK(!sale.RecordSale(1,150,credit) && balance==650);
    return 0;
}
