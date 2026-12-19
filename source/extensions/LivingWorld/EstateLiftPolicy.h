#pragma once
#include "EstatePropPolicy.h"
#include <optional>

namespace livingworld {
struct LiftLanding {
    PropPoint standing{};
    float floor{};
    bool Valid() const noexcept {
        return PropPose{standing,0}.Valid()&&std::isfinite(floor)&&
            standing[2]-floor>=.5f&&standing[2]-floor<=1.6f;
    }
};
class EstateLift final {
public:
    static constexpr unsigned Floors=4;
    static constexpr std::uint32_t TravelMs=3000;
    bool Mark(unsigned index,LiftLanding p,PropPoint centre) noexcept {
        if(Active()||index>=Floors||!p.Valid()||!PropNear(p.standing,centre,115.f,24.f))return false;
        for(unsigned i=0;i<Floors;i++)if(i!=index&&m_Landings[i]){
            const auto& q=*m_Landings[i];
            const float delta=p.floor-q.floor;
            if(!PropNear(p.standing,q.standing,2.f,24.f)||
                std::fabs(delta)<2.5f||(index>i?delta<=0:delta>=0))return false;
        }
        m_Landings[index]=p;return true;
    }
    const auto& Landings()const noexcept{return m_Landings;}
    bool Active()const noexcept{return m_Active;}
    unsigned From()const noexcept{return m_From;}
    unsigned To()const noexcept{return m_To;}
    bool Start(unsigned from,unsigned to,std::uint32_t now,PropPoint player,bool safe)noexcept{
        if(!safe||Active()||from>=Floors||to>=Floors||from==to||
            !m_Landings[from]||!m_Landings[to]||!At(from,player))return false;
        m_From=from;m_To=to;m_Start=now;m_Active=true;return true;
    }
    bool At(unsigned index,PropPoint p)const noexcept{
        return index<Floors&&m_Landings[index]&&PropNear(p,m_Landings[index]->standing,.8f,.55f);
    }
    bool Ready(std::uint32_t now)const noexcept{
        return Active()&&now-m_Start>=TravelMs&&now-m_Start<=15000u;
    }
    void Observe(std::uint32_t now,PropPoint p,bool safe)noexcept{
        if(Active()&&(!safe||!At(m_From,p)||now-m_Start>15000u))Cancel();
    }
    void Cancel()noexcept{m_Active=false;}
    void Reset()noexcept{Cancel();m_Landings={};}
private:
    std::array<std::optional<LiftLanding>,Floors> m_Landings{};
    bool m_Active{};
    unsigned m_From{},m_To{};
    std::uint32_t m_Start{};
};
} // namespace livingworld
