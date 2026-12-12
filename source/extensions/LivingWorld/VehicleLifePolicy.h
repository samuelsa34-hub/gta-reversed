#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace livingworld {
struct VehicleCondition {
    double fuel{60}, kilometres{}, oil{100}, brakes{100}, engineTemperature{20}, brakeTemperature{20};
    std::array<double,4> tyres{100,100,100,100};
    static constexpr double Tank = 60;
    bool Valid() const noexcept {
        const auto range=[](double n,double lo,double hi){return std::isfinite(n)&&n>=lo&&n<=hi;};
        if (!range(fuel,0,Tank)||!range(kilometres,0,10'000'000)||!range(oil,0,100)||
            !range(brakes,0,100)||!range(engineTemperature,0,150)||!range(brakeTemperature,0,800)) return false;
        for(auto n:tyres) if(!range(n,0,100)) return false;
        return true;
    }
};
struct DrivingSample {
    double seconds{}, metres{}, throttle{}, brake{}, steering{};
    bool engineRunning{};
    std::array<bool,4> slipping{};
};
// Observed distance (not engine velocity units); deliberately accelerated game wear.
inline bool SimulateDrive(VehicleCondition& c, DrivingSample s) noexcept {
    if(!c.Valid()||!std::isfinite(s.seconds)||s.seconds<.1||s.seconds>2||
        !std::isfinite(s.metres)||s.metres<0||s.metres>120*s.seconds+2||
        !std::isfinite(s.throttle)||s.throttle<0||s.throttle>1||
        !std::isfinite(s.brake)||s.brake<0||s.brake>1||
        !std::isfinite(s.steering)||s.steering<0||s.steering>1) return false;
    const double km=s.metres/1000, speed=s.metres/s.seconds;
    const auto slip=static_cast<double>(std::count(s.slipping.begin(),s.slipping.end(),true))/4;
    c.kilometres=std::min(10'000'000.,c.kilometres+km);
    if(s.engineRunning){
        c.fuel=std::max(0.,c.fuel-km*(.10+.12*s.throttle+.09*slip)-s.seconds*.00035);
        c.oil=std::max(0.,c.oil-km*(.25+.35*s.throttle)-s.seconds*.0003);
    }
    const double target=s.engineRunning?75+35*s.throttle:20;
    c.engineTemperature=std::clamp(c.engineTemperature+(target-c.engineTemperature)*s.seconds*.025,0.,150.);
    c.brakeTemperature=std::clamp(c.brakeTemperature+(20-c.brakeTemperature)*s.seconds*.06+
        s.brake*speed*s.seconds*.45,0.,800.);
    c.brakes=std::max(0.,c.brakes-km*s.brake*(.4+c.brakeTemperature/300));
    for(std::size_t i=0;i<4;i++) c.tyres[i]=std::max(0.,c.tyres[i]-
        km*(.12+.55*s.steering+.4*s.brake+(s.slipping[i]?4.:0.))-
        (s.slipping[i]?s.seconds*.025:0.));
    return true;
}
// Powered trunk servo: use observed native angle, not a fictional open flag.
inline double PoweredTrunkStep(double observed,bool open,double seconds) noexcept {
    if(!std::isfinite(observed)||observed<0||observed>1.01||
        !std::isfinite(seconds)||seconds<=0||seconds>0.5)return -1;
    return std::clamp(observed+(open?1.:-1.)*seconds*.8,0.,1.);
}
struct ServiceLocation {
    bool marked{};
    std::array<float,3> point{};
    int area{};
    bool Valid() const noexcept {
        return area>=0 && area<=255 && std::all_of(point.begin(),point.end(),
            [](float n){return std::isfinite(n)&&std::fabs(n)<=20000.f;});
    }
    bool Near(std::array<float,3> p,int a) const noexcept {
        if(!marked||!Valid()||a!=area) return false;
        for(auto n:p) if(!std::isfinite(n))return false;
        const double x=p[0]-point[0],y=p[1]-point[1];
        return x*x+y*y<=64 && std::fabs(p[2]-point[2])<=2;
    }
};
enum class VehicleService : std::uint8_t { Fuel, Tyres, Oil, Brakes, Wash };
struct ServiceQuote { std::uint64_t price{}; double litres{}; };
inline ServiceQuote QuoteService(const VehicleCondition& c,VehicleService kind) noexcept {
    if(!c.Valid())return {};
    switch(kind){
    case VehicleService::Fuel: {
        const double litres=VehicleCondition::Tank-c.fuel;
        return litres>=.1?ServiceQuote{static_cast<std::uint64_t>(std::ceil(litres*3)),litres}:ServiceQuote{};
    }
    case VehicleService::Tyres: return {480,0};
    case VehicleService::Oil: return {90,0};
    case VehicleService::Brakes: return {350,0};
    case VehicleService::Wash: return {25,0};
    }
    return {};
}
template<class Spend>
bool PayVehicleService(VehicleCondition& c,VehicleService kind,Spend spend) {
    auto q=QuoteService(c,kind);
    if(!q.price||!spend(q.price))return false;
    switch(kind){
    case VehicleService::Fuel:c.fuel=VehicleCondition::Tank;break;
    case VehicleService::Tyres:c.tyres.fill(100);break;
    case VehicleService::Oil:c.oil=100;break;
    case VehicleService::Brakes:c.brakes=100;c.brakeTemperature=20;break;
    case VehicleService::Wash:break;
    }
    return true;
}
} // namespace livingworld
