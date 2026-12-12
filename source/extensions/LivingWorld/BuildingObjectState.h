#pragma once
#include <array>
#include <cstdint>
namespace livingworld::objects {
enum class Kind { Door, Window, Cabinet, Light, Television, Chair, Bin };
enum class Action { Open, Close, Toggle, Sit, Stand, Deposit, Retrieve };
struct Object {
 Kind kind{Kind::Door}; bool open{}, active{}, occupied{}; unsigned contents{};
 constexpr bool Apply(Action a) noexcept {
 switch(kind){
 case Kind::Door: case Kind::Window: case Kind::Cabinet:
 if(a==Action::Open&&!open){open=true;return true;}
 if(a==Action::Close&&open){open=false;return true;}
 if(kind!=Kind::Cabinet||!open)return false;
 break;
 case Kind::Light: case Kind::Television:
 if(a==Action::Toggle){active=!active;return true;}return false;
 case Kind::Chair:
 if(a==Action::Sit&&!occupied){occupied=true;return true;}
 if(a==Action::Stand&&occupied){occupied=false;return true;}return false;
 case Kind::Bin:break;
 }
 if(a==Action::Deposit&&contents<16){++contents;return true;}
 if(a==Action::Retrieve&&contents&&kind==Kind::Cabinet){--contents;return true;}
 return false;
 }
};
struct Entry { unsigned building{}, object{}; Object state{}; };
template<unsigned N> struct Registry {
 std::array<Entry,N> entries{};
 constexpr Object* Find(unsigned b,unsigned id) noexcept {
 if(!b||!id)return nullptr;
 for(auto& e:entries)if(e.building==b&&e.object==id)return &e.state;
 return nullptr;
 }
 constexpr bool Add(unsigned b,unsigned id,Kind k) noexcept {
 if(!b||!id||Find(b,id))return false;
 for(auto& e:entries)if(!e.building){e={b,id,Object{k}};return true;}
 return false;
 }
};
}
