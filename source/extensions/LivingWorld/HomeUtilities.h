#pragma once
#include "HomeLifePolicy.h"
#include <array>
#include <cstdint>

namespace livingworld {
enum class HomeDevice : unsigned { Lights, Climate, Security, PoolPump, TV, Audio, Console, Kitchen, Computer, Garage, Count };
struct DeviceSpec { unsigned power,water; };
constexpr DeviceSpec DeviceCost(HomeDevice d) noexcept {
    switch(d){
    case HomeDevice::Lights:return {1,0};
    case HomeDevice::Climate:return {3,0};
    case HomeDevice::Security:return {1,0};
    case HomeDevice::PoolPump:return {2,1};
    case HomeDevice::TV:return {1,0};
    case HomeDevice::Audio:return {1,0};
    case HomeDevice::Console:return {2,0};
    case HomeDevice::Kitchen:return {3,1};
    case HomeDevice::Computer:return {1,0};
    case HomeDevice::Garage:return {1,0};
    default:return {};
    }
}
class HomeUtilities final {
public:
    static constexpr unsigned Count=static_cast<unsigned>(HomeDevice::Count);
    static constexpr std::uint32_t Interval=60'000;
    bool Enabled(HomeDevice d) const noexcept {
        const auto i=static_cast<unsigned>(d);
        return i<Count&&m_Devices[i];
    }
    bool Set(HomeDevice d,bool enabled,const HomeLifeState& state) noexcept {
        const auto i=static_cast<unsigned>(d);
        if(i>=Count||!state.Valid())return false;
        const auto cost=DeviceCost(d);
        if(enabled&&(state.power<cost.power||state.water<cost.water))return false;
        m_Devices[i]=enabled;return true;
    }
    void Reset() noexcept{m_Devices={};m_ClockReady=false;}
    bool Tick(std::uint32_t now,bool safe,HomeLifeState& state) noexcept {
        if(!safe||!state.Valid()){m_ClockReady=false;return false;}
        if(!m_ClockReady){m_ClockReady=true;m_Last=now;return false;}
        if(now-m_Last<Interval)return false;
        m_Last=now;
        // A single elapsed cycle only. Earlier devices have priority.
        for(unsigned i=0;i<Count;i++)if(m_Devices[i]){
            const auto cost=DeviceCost(static_cast<HomeDevice>(i));
            if(state.power<cost.power||state.water<cost.water){m_Devices[i]=false;continue;}
            state.power-=cost.power;state.water-=cost.water;
        }
        auto down=[](unsigned& v,unsigned n){v=v>n?v-n:0;};
        down(state.energy,1);down(state.fullness,2);down(state.hygiene,1);
        down(state.cleanliness,1);down(state.petCare,1);
        if(Enabled(HomeDevice::Climate))state.comfort=std::min(100u,state.comfort+1);
        else down(state.comfort,1);
        return true;
    }
private:
    std::array<bool,Count> m_Devices{};
    bool m_ClockReady{};
    std::uint32_t m_Last{};
};
} // namespace livingworld
