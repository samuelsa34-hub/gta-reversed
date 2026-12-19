#pragma once
#include <array>
#include <string_view>
#include <cstddef>
namespace livingworld::emergency {
enum class Unit { Patrol, Interceptor, Showcase, Utility, Motorcycle, Air, Marine, Support, Medical, Fire };
struct Vehicle { std::string_view name; Unit unit; };
inline constexpr std::array<Vehicle,32> Fleet{{
    {"Lamborghini Revuelto",Unit::Interceptor},
    {"Lamborghini Aventador",Unit::Showcase},
    {"Bugatti Chiron",Unit::Showcase},
    {"Bugatti Veyron",Unit::Showcase},
    {"Ferrari SF90",Unit::Interceptor},
    {"Ferrari FF",Unit::Showcase},
    {"Mercedes AMG GT",Unit::Interceptor},
    {"BMW M5",Unit::Interceptor},
    {"BMW M3 Touring",Unit::Patrol},
    {"Mercedes E-Class",Unit::Patrol},
    {"Audi RS6",Unit::Patrol},
    {"Porsche 911 Turbo S",Unit::Interceptor},
    {"Audi R8",Unit::Showcase},
    {"Mercedes G63",Unit::Utility},
    {"BMW X5",Unit::Utility},
    {"Range Rover",Unit::Utility},
    {"Ford Police Interceptor Utility",Unit::Patrol},
    {"Dodge Charger Pursuit",Unit::Patrol},
    {"Chevrolet Tahoe PPV",Unit::Utility},
    {"Toyota Land Cruiser",Unit::Utility},
    {"Tesla Model Y",Unit::Patrol},
    {"Hyundai Ioniq 5",Unit::Patrol},
    {"BMW R 1250 RT",Unit::Motorcycle},
    {"Honda NT1100",Unit::Motorcycle},
    {"Airbus H145",Unit::Air},
    {"Bell 429",Unit::Air},
    {"Police rescue boat",Unit::Marine},
    {"Police jet ski",Unit::Marine},
    {"Mercedes Sprinter",Unit::Support},
    {"Ford Transit",Unit::Support},
    {"Mercedes ambulance",Unit::Medical},
    {"Rosenbauer electric fire engine",Unit::Fire},
}};
enum class Service { Police, Medical, Fire };
enum class State { Available, Assigned, Arrived, Returning };
struct Dispatch {
 Service service{Service::Police}; State state{State::Available};
 unsigned incident{};
 constexpr bool Assign(unsigned id) noexcept {
  if(!id || state!=State::Available) return false;
  incident=id;state=State::Assigned;return true;
 }
 constexpr bool Arrive(unsigned id) noexcept {
  if(state!=State::Assigned||id!=incident)return false;
  state=State::Arrived;return true;
 }
 constexpr bool Release() noexcept {
  if(state!=State::Arrived&&state!=State::Assigned)return false;
  state=State::Returning;return true;
 }
 constexpr bool Reset() noexcept {
  if(state!=State::Returning)return false;
  state=State::Available;incident=0;return true;
 }
};
constexpr bool Compatible(Service service,Unit unit) noexcept {
 switch(service){
 case Service::Medical:return unit==Unit::Medical;
 case Service::Fire:return unit==Unit::Fire;
 case Service::Police:return unit!=Unit::Medical&&unit!=Unit::Fire&&unit!=Unit::Showcase;
 }return false;
}
constexpr unsigned Count(Unit unit) noexcept {
 unsigned n=0;for(auto v:Fleet)if(v.unit==unit)++n;return n;
}
} // namespace livingworld::emergency
