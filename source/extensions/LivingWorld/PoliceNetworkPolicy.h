#pragma once
#include <array>
#include <string_view>
namespace livingworld::network {
enum class Kind { Local, Municipal, HQ, Special, Air, Marine };
struct Profile { unsigned floors, staff, cars, motorcycles, heavy, helicopters, boats, prestige; };
constexpr Profile Capacity(Kind k) noexcept {
 switch(k){
 case Kind::Local:return {1,10,3,2,0,0,0,0};
 case Kind::Municipal:return {3,30,10,4,0,0,0,0};
 case Kind::HQ:return {7,100,24,8,3,2,0,4};
 case Kind::Special:return {3,50,12,2,5,0,0,0};
 case Kind::Air:return {2,25,5,0,0,5,0,0};
 case Kind::Marine:return {2,20,4,0,0,0,5,0};
 }return {};
}
struct Site { unsigned id; std::string_view region, district; Kind kind; };
inline constexpr std::array<Site,30> Sites{{
 {1,"Los Santos","Pershing Square",Kind::HQ},
 {2,"Los Santos","Ganton",Kind::Local},
 {3,"Los Santos","Idlewood",Kind::Local},
 {4,"Los Santos","Vinewood",Kind::Municipal},
 {5,"Los Santos","Market",Kind::Municipal},
 {6,"Los Santos","Santa Maria",Kind::Marine},
 {7,"Los Santos","Airport",Kind::Air},
 {8,"Los Santos","East Beach",Kind::Local},
 {9,"Los Santos","Commerce",Kind::Special},
 {10,"Los Santos","Verdant Bluffs",Kind::Local},
 {11,"San Fierro","Doherty",Kind::HQ},
 {12,"San Fierro","Garcia",Kind::Local},
 {13,"San Fierro","Chinatown",Kind::Local},
 {14,"San Fierro","Queens",Kind::Municipal},
 {15,"San Fierro","Esplanade",Kind::Marine},
 {16,"San Fierro","Easter Bay",Kind::Air},
 {17,"San Fierro","Ocean Flats",Kind::Local},
 {18,"San Fierro","Financial",Kind::Municipal},
 {19,"Las Venturas","The Strip",Kind::HQ},
 {20,"Las Venturas","Old Venturas",Kind::Municipal},
 {21,"Las Venturas","Redsands",Kind::Local},
 {22,"Las Venturas","Prickle Pine",Kind::Local},
 {23,"Las Venturas","Airport",Kind::Air},
 {24,"Las Venturas","Industrial",Kind::Special},
 {25,"County","Dillimore",Kind::Local},
 {26,"County","Palomino Creek",Kind::Local},
 {27,"County","Angel Pine",Kind::Local},
 {28,"County","Fort Carson",Kind::Municipal},
 {29,"County","Bayside",Kind::Marine},
 {30,"County","El Quebrados",Kind::Local},
}};
constexpr bool Valid() noexcept {
 for(unsigned i=0;i<Sites.size();++i){
  if(Sites[i].id!=i+1 || Sites[i].district.empty())return false;
  auto p=Capacity(Sites[i].kind);
  if(!p.staff||!p.floors||!p.cars)return false;
  if(Sites[i].kind==Kind::Local&&(p.heavy||p.helicopters||p.boats))return false;
 }return true;
}
static_assert(Valid());
} // namespace livingworld::network
