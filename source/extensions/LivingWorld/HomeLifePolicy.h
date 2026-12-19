#pragma once
#include "HouseActivityPolicy.h"
#include <algorithm>
#include <cstdint>

namespace livingworld {
struct HomeLifeState {
    unsigned food{20}, water{100}, power{100}, cleaning{20};
    unsigned energy{80}, fullness{80}, hygiene{80}, comfort{80}, fitness{0};
    unsigned cleanliness{100}, petCare{80};
    bool Valid() const noexcept {
        return food<=100&&water<=100&&power<=100&&cleaning<=100&&energy<=100&&
            fullness<=100&&hygiene<=100&&comfort<=100&&fitness<=100&&cleanliness<=100&&petCare<=100;
    }
};
enum class HomeActivity { Rest, Eat, Cook, Shower, Workout, Entertainment, Swim, Pet, Clean, Work, None };
struct HomeRecipe {
    unsigned food{},water{},power{},cleaning{},duration{};
};
constexpr HomeRecipe Recipe(HomeActivity a) noexcept {
    switch(a){
    case HomeActivity::Rest:return {0,0,0,0,8000};
    case HomeActivity::Eat:return {1,1,0,0,6000};
    case HomeActivity::Cook:return {2,2,2,0,8000};
    case HomeActivity::Shower:return {0,5,1,0,8000};
    case HomeActivity::Workout:return {0,1,0,0,8000};
    case HomeActivity::Entertainment:return {0,0,2,0,8000};
    case HomeActivity::Swim:return {0,2,0,0,8000};
    case HomeActivity::Pet:return {1,1,0,0,8000};
    case HomeActivity::Clean:return {0,2,0,1,8000};
    case HomeActivity::Work:return {0,0,1,0,8000};
    default:return {};
    }
}
constexpr HomeActivity ActivityForStation(HouseStation t) noexcept {
    switch(t){
    case HouseStation::Bedroom:case HouseStation::GuestSuite:case HouseStation::PrivateSuite:
    case HouseStation::Lounge:case HouseStation::Sofa:case HouseStation::PoolLoungers:return HomeActivity::Rest;
    case HouseStation::DiningRoom:return HomeActivity::Eat;
    case HouseStation::Kitchen:case HouseStation::Barbecue:return HomeActivity::Cook;
    case HouseStation::Spa:case HouseStation::Sauna:return HomeActivity::Shower;
    case HouseStation::Fitness:case HouseStation::BallGames:return HomeActivity::Workout;
    case HouseStation::Television:case HouseStation::VideoGames:case HouseStation::Music:
    case HouseStation::Cinema:return HomeActivity::Entertainment;
    case HouseStation::Pool:return HomeActivity::Swim;
    case HouseStation::PetPlay:return HomeActivity::Pet;
    case HouseStation::GarageShowroom:case HouseStation::Terrace:return HomeActivity::Clean;
    case HouseStation::Computer:case HouseStation::LieutenantOffice:case HouseStation::ExecutiveMeeting:return HomeActivity::Work;
    }
    return HomeActivity::None;
}
constexpr const char* ActivityName(HomeActivity a) noexcept {
    switch(a){
    case HomeActivity::Rest:return "Rest";case HomeActivity::Eat:return "Eat";
    case HomeActivity::Cook:return "Prepare meal";case HomeActivity::Shower:return "Wash / spa";
    case HomeActivity::Workout:return "Workout";case HomeActivity::Entertainment:return "Entertainment";
    case HomeActivity::Swim:return "Pool session";case HomeActivity::Pet:return "Pet care";
    case HomeActivity::Clean:return "Clean / maintain";case HomeActivity::Work:return "Office work";
    default:return "Unavailable";
    }
}
inline bool CanBeginHomeActivity(const HomeLifeState& s,HomeActivity a) noexcept {
    const auto r=Recipe(a);
    return s.Valid()&&r.duration&&s.food>=r.food&&s.water>=r.water&&s.power>=r.power&&
        s.cleaning>=r.cleaning&&((a!=HomeActivity::Workout&&a!=HomeActivity::Swim)||s.energy>=10);
}
inline bool CompleteHomeActivity(HomeLifeState& s,HomeActivity a) noexcept {
    if(!CanBeginHomeActivity(s,a))return false;
    const auto r=Recipe(a);
    s.food-=r.food;s.water-=r.water;s.power-=r.power;s.cleaning-=r.cleaning;
    auto up=[](unsigned& v,unsigned n){v=std::min(100u,v+n);};
    auto down=[](unsigned& v,unsigned n){v=v>n?v-n:0;};
    switch(a){
    case HomeActivity::Rest:up(s.energy,25);up(s.comfort,10);break;
    case HomeActivity::Eat:up(s.fullness,30);up(s.energy,5);down(s.cleanliness,2);break;
    case HomeActivity::Cook:up(s.fullness,40);up(s.comfort,5);down(s.cleanliness,5);break;
    case HomeActivity::Shower:up(s.hygiene,40);up(s.comfort,10);break;
    case HomeActivity::Workout:down(s.energy,10);down(s.hygiene,12);down(s.fullness,8);up(s.fitness,5);break;
    case HomeActivity::Entertainment:up(s.comfort,25);down(s.fullness,3);break;
    case HomeActivity::Swim:down(s.energy,10);up(s.fitness,3);up(s.comfort,15);break;
    case HomeActivity::Pet:up(s.petCare,25);up(s.comfort,15);break;
    case HomeActivity::Clean:up(s.cleanliness,35);down(s.energy,5);break;
    case HomeActivity::Work:down(s.energy,8);down(s.comfort,5);break;
    default:return false;
    }
    return true;
}
class HomeActivitySession final {
public:
    bool Start(std::uint32_t id,HomeActivity a,int area,std::uint32_t now,const HomeLifeState& s) noexcept {
        if(Active()||!id||area<0||!CanBeginHomeActivity(s,a))return false;
        m_Id=id;m_Activity=a;m_Area=area;m_Start=now;return true;
    }
    bool Active() const noexcept{return m_Id!=0;}
    std::uint32_t Id() const noexcept{return m_Id;}
    int Area() const noexcept{return m_Area;}
    HomeActivity Activity() const noexcept{return m_Activity;}
    void Cancel() noexcept{m_Id=0;m_Activity=HomeActivity::None;}
    // Context must be checked each frame; no catch-up on reload.
    bool Update(std::uint32_t now,bool safe,HomeLifeState& state) noexcept {
        if(!Active())return false;
        if(!safe){Cancel();return false;}
        if(now-m_Start<Recipe(m_Activity).duration)return false;
        const auto activity=m_Activity;Cancel();
        return CompleteHomeActivity(state,activity);
    }
private:
    std::uint32_t m_Id{},m_Start{};
    int m_Area{};
    HomeActivity m_Activity{HomeActivity::None};
};
enum class HomeSupply { Food, Water, Power, Cleaning };
template<class Spend>
bool BuyHomeSupply(HomeLifeState& s,HomeSupply kind,Spend spend) {
    if(!s.Valid())return false;
    unsigned* value=nullptr;unsigned price=0;
    switch(kind){
    case HomeSupply::Food:value=&s.food;price=60;break;
    case HomeSupply::Water:value=&s.water;price=15;break;
    case HomeSupply::Power:value=&s.power;price=25;break;
    case HomeSupply::Cleaning:value=&s.cleaning;price=40;break;
    }
    if(!value||*value>=100||!spend(price))return false;
    *value=std::min(100u,*value+20);return true;
}
} // namespace livingworld
