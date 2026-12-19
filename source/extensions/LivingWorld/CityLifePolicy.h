#pragma once
#include <array>
#include <cstdint>
#include <cmath>
#include <cstddef>
#include <string_view>

namespace livingworld::city {
enum class Venue : unsigned { House, Apartment, Office, Store, Restaurant, Hotel, Hospital, Police, FireStation, School, University, Gym, Cinema, Bank, Workshop, Factory, Warehouse, Marina, Farm, Church, Library, Museum, Airport, Station, Market, Club, Beach, Park, Count };
enum class Access { Public, Invitation, Appointment, Restricted };
enum class Activity { Sleep, Breakfast, Commute, Work, Lunch, ReturnHome, Dinner, Relax, Study, Shop, Fish, Exercise, Serve, Clean, Travel, Count };
struct VenueSpec { std::string_view name; Access access; unsigned opens, closes, capacity; Activity daytime; };
inline constexpr std::array<VenueSpec,static_cast<unsigned>(Venue::Count)> Venues{{
 {"House",Access::Invitation,0,0,6,Activity::Relax},
 {"Apartment",Access::Invitation,0,0,8,Activity::Relax},
 {"Office",Access::Appointment,7,19,24,Activity::Work},
 {"Store",Access::Public,8,21,16,Activity::Shop},
 {"Restaurant",Access::Public,10,23,24,Activity::Serve},
 {"Hotel",Access::Public,0,0,24,Activity::Travel},
 {"Hospital",Access::Public,0,0,24,Activity::Work},
 {"Police",Access::Restricted,0,0,16,Activity::Work},
 {"Fire station",Access::Restricted,0,0,12,Activity::Work},
 {"School",Access::Restricted,7,17,20,Activity::Study},
 {"University",Access::Public,7,21,24,Activity::Study},
 {"Gym",Access::Public,6,23,16,Activity::Exercise},
 {"Cinema",Access::Public,12,1,24,Activity::Relax},
 {"Bank",Access::Public,9,17,16,Activity::Work},
 {"Workshop",Access::Public,8,18,8,Activity::Work},
 {"Factory",Access::Restricted,6,22,24,Activity::Work},
 {"Warehouse",Access::Restricted,6,20,12,Activity::Work},
 {"Marina",Access::Public,5,21,12,Activity::Fish},
 {"Farm",Access::Invitation,5,20,8,Activity::Work},
 {"Church",Access::Public,7,20,24,Activity::Relax},
 {"Library",Access::Public,9,19,16,Activity::Study},
 {"Museum",Access::Public,10,18,24,Activity::Relax},
 {"Airport",Access::Public,0,0,24,Activity::Travel},
 {"Station",Access::Public,0,0,24,Activity::Travel},
 {"Market",Access::Public,6,17,24,Activity::Shop},
 {"Club",Access::Public,20,5,24,Activity::Relax},
 {"Beach",Access::Public,0,0,24,Activity::Fish},
 {"Park",Access::Public,0,0,20,Activity::Exercise}
}};
inline constexpr std::array<std::string_view,static_cast<unsigned>(Activity::Count)> ActivityNames{
 "Sleep","Breakfast","Commute","Work","Lunch","Return home","Dinner","Relax","Study","Shop","Fish","Exercise","Serve","Clean","Travel"
};
constexpr const VenueSpec* Spec(Venue v) noexcept {
 const auto i=static_cast<unsigned>(v); return i<Venues.size()?&Venues[i]:nullptr;
}
constexpr bool Open(unsigned hour,unsigned start,unsigned end) noexcept {
 return hour<24 && start<24 && end<24 && (start==end || (start<end ? hour>=start && hour<end : hour>=start || hour<end));
}
constexpr bool CanEnter(Venue v,unsigned hour,bool invitation,bool appointment,bool permission) noexcept {
 const auto* s=Spec(v); if(!s || !Open(hour,s->opens,s->closes)) return false;
 switch(s->access) {
 case Access::Public:return true;
 case Access::Invitation:return invitation || permission;
 case Access::Appointment:return appointment || permission;
 case Access::Restricted:return permission;
 } return false;
}
enum class Role { Resident, Worker, Student, Visitor, Fisher, Service };
constexpr Activity Routine(Role role,unsigned hour,unsigned offset=0) noexcept {
 if(hour>=24) return Activity::Sleep;
 // Stagger schedules by up to one hour, without non-monotone wrap.
 const unsigned h=hour > offset%2 ? hour-offset%2 : 0;
 if(h<6 || h>=23) return Activity::Sleep;
 if(h<7) return Activity::Breakfast;
 if(h<8) return role==Role::Resident?Activity::Relax:Activity::Commute;
 if(h<12 || (h>=13 && h<17)) {
  switch(role) {
   case Role::Resident:return Activity::Clean;
   case Role::Worker:return Activity::Work;
   case Role::Student:return Activity::Study;
   case Role::Visitor:return Activity::Shop;
   case Role::Fisher:return Activity::Fish;
   case Role::Service:return Activity::Serve;
  }
 }
 if(h==12) return Activity::Lunch;
 if(h<18) return Activity::ReturnHome;
 if(h<19) return Activity::Dinner;
 return Activity::Relax;
}
constexpr unsigned Occupancy(Venue v,unsigned hour) noexcept {
 const auto* s=Spec(v); if(!s || hour>=24) return 0;
 if(v==Venue::House || v==Venue::Apartment) return hour<7 || hour>=19?s->capacity:s->capacity/3;
 if(!Open(hour,s->opens,s->closes)) return 0;
 return hour>=11 && hour<15?s->capacity:s->capacity/2;
}
struct Point { float x{},y{},z{}; int area{}; };
inline bool Valid(Point p) noexcept {
 return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&
 std::abs(p.x)<=20000.f&&std::abs(p.y)<=20000.f&&std::abs(p.z)<=20000.f&&p.area>=0&&p.area<=255;
}
inline bool Near(Point a,Point b,float radius,float height) noexcept {
 if(!Valid(a)||!Valid(b)||a.area!=b.area||!std::isfinite(radius)||!std::isfinite(height)||radius<0||height<0) return false;
 const float x=a.x-b.x,y=a.y-b.y;
 return x*x+y*y<=radius*radius&&std::abs(a.z-b.z)<=height;
}
struct Building { std::uint32_t id{}; Venue type{}; Point door{}; std::uint32_t assetId{}; bool verified{}; };
class Registry {
 std::array<Building,4096> entries_{};
 std::size_t count_{};
public:
 bool Add(Building b) noexcept {
  if(!b.id||!Spec(b.type)||!Valid(b.door)||!b.assetId||count_==entries_.size()) return false;
  for(std::size_t i=0;i<count_;++i)
   if(entries_[i].id==b.id||Near(entries_[i].door,b.door,0.5f,0.5f)) return false;
  entries_[count_++]=b; return true;
 }
 const Building* Find(std::uint32_t id) const noexcept {
  for(std::size_t i=0;i<count_;++i) if(entries_[i].id==id)return &entries_[i];
  return nullptr;
 }
 std::size_t Size() const noexcept {return count_;}
 bool CanVisit(std::uint32_t id,Point player,unsigned hour,bool invite,bool appointment,bool permission) const noexcept {
  const auto* b=Find(id);return b&&b->verified&&Near(player,b->door,2.5f,1.5f)&&CanEnter(b->type,hour,invite,appointment,permission);
 }
};
enum class Interaction { Greet, Chat, AskDirections, AskOccupation, AskLocalNews, Thank, Farewell, Invite, Count };
inline constexpr std::array<std::string_view,static_cast<unsigned>(Interaction::Count)> InteractionNames{
 "Greet","Chat","Ask directions","Ask occupation","Ask local news","Thank","Farewell","Invite"
};
struct SocialContext { bool playerSafe{},actorSafe{},ambient{},unreserved{},tasksFree{},transition{}; Point player{},actor{}; };
inline bool CanChat(const SocialContext& c) noexcept {
 return c.playerSafe&&c.actorSafe&&c.ambient&&c.unreserved&&c.tasksFree&&!c.transition&&Near(c.player,c.actor,3.f,1.5f);
}

enum class Age { Adult, Child, Senior };
struct Resident { std::uint64_t id{}; std::uint32_t household{}; Age age{}; Role role{}; unsigned offset{}; };
constexpr Resident HouseholdMember(std::uint32_t building,unsigned slot) noexcept {
 if(!building || slot>=6) return {};
 // Family records are deterministic virtual identities; never mapped to arbitrary native peds.
 constexpr std::array<Age,6> ages{Age::Adult,Age::Adult,Age::Child,Age::Child,Age::Senior,Age::Adult};
 constexpr std::array<Role,6> roles{Role::Worker,Role::Service,Role::Student,Role::Student,Role::Resident,Role::Fisher};
 return {(static_cast<std::uint64_t>(building)<<8)|(slot+1u),building,ages[slot],roles[slot],(building+slot)%2u};
}
constexpr bool AtHome(Resident r,unsigned hour) noexcept {
 if(!r.id||hour>=24) return false;
 const auto a=Routine(r.role,hour,r.offset);
 return a==Activity::Sleep||a==Activity::Breakfast||a==Activity::Dinner||
   a==Activity::Relax||a==Activity::Clean;
}
constexpr const char* AgeName(Age age) noexcept {
 switch(age){case Age::Adult:return "Adult";case Age::Child:return "Child";case Age::Senior:return "Senior";}
 return "Unknown";
}
struct RoomPlan { std::array<std::string_view,6> rooms{}; };
constexpr RoomPlan Rooms(Venue v) noexcept {
 switch(v) {
 case Venue::House:case Venue::Apartment:return {{{"Entrance","Living room","Kitchen","Bedroom","Bathroom","Dining room"}}};
 case Venue::Office:case Venue::Bank:return {{{"Lobby","Reception","Open office","Meeting room","Break room","Restroom"}}};
 case Venue::Restaurant:case Venue::Club:return {{{"Entrance","Dining area","Kitchen","Bar","Storage","Restroom"}}};
 case Venue::Hotel:return {{{"Lobby","Reception","Guest room","Bathroom","Restaurant","Service room"}}};
 case Venue::Hospital:return {{{"Reception","Waiting room","Consultation","Ward","Staff room","Restroom"}}};
 case Venue::School:case Venue::University:return {{{"Entrance","Classroom","Library","Staff room","Cafeteria","Restroom"}}};
 case Venue::Gym:return {{{"Reception","Weights","Cardio","Studio","Changing room","Restroom"}}};
 case Venue::Cinema:return {{{"Lobby","Ticket counter","Screening room","Concessions","Projection","Restroom"}}};
 case Venue::Workshop:case Venue::Factory:case Venue::Warehouse:return {{{"Entrance","Workshop","Storage","Office","Loading bay","Break room"}}};
 case Venue::Marina:case Venue::Beach:return {{{"Shore","Pier","Fishing spot","Boat storage","Service point","Rest area"}}};
 case Venue::Airport:case Venue::Station:return {{{"Entrance","Ticket desk","Waiting area","Platform","Service area","Restroom"}}};
 case Venue::Police:case Venue::FireStation:return {{{"Reception","Office","Staff room","Equipment","Garage","Restroom"}}};
 case Venue::Farm:return {{{"Farmhouse","Barn","Field","Storage","Workshop","Yard"}}};
 case Venue::Church:case Venue::Library:case Venue::Museum:return {{{"Entrance","Main hall","Reception","Quiet area","Storage","Restroom"}}};
 case Venue::Store:case Venue::Market:return {{{"Entrance","Sales area","Checkout","Storage","Staff room","Restroom"}}};
 case Venue::Park:return {{{"Entrance","Path","Bench","Exercise area","Garden","Rest area"}}};
 default:return {};
 }
}
} // namespace livingworld::city
