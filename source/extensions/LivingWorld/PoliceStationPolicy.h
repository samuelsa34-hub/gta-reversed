#pragma once
#include <array>
#include <string_view>
namespace livingworld::station {
enum class Room { Reception, Office, Armory, Evidence, Cells, Interview, Locker, Garage, Control, Break, Helipad, Archive };
inline constexpr std::array<std::string_view,12> Rooms{"Reception","Office","Armory","Evidence","Cells","Interview","Locker","Garage","Control","Break room","Helipad","Archive"};
enum class Mission { None, RetrieveProp, RescueAlly, RivalEncounter, PlaceStoryToken };
enum class Phase { Idle, Active, Complete, Failed };
struct Session {
 Mission mission{Mission::None}; Phase phase{Phase::Idle}; unsigned score{}; bool costume{};
 constexpr bool Start(Mission m) noexcept {
  if(m==Mission::None||phase==Phase::Active)return false;
  mission=m;phase=Phase::Active;score=0;costume=false;return true;
 }
 constexpr bool SetCostume(bool value) noexcept {
  if(phase!=Phase::Active)return false;
  costume=value;return true;
 }
 constexpr bool StoryEvent(Mission m,bool success) noexcept {
  if(phase!=Phase::Active||m!=mission)return false;
  phase=success?Phase::Complete:Phase::Failed;score=success?100:0;return true;
 }
 constexpr void Reset() noexcept { *this=Session{}; }
};
enum class VehicleAction { Inspect, Enter, Exit, Door, Trunk, Lights, Siren, Radio, Seatbelt, Refuel, Wash, Repair, Park, Tow };
inline constexpr std::array<std::string_view,14> VehicleActions{"Inspect","Enter","Exit","Door","Trunk","Lights","Siren","Radio","Seatbelt","Refuel","Wash","Repair","Park","Tow"};
} // namespace livingworld::station
