#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace livingworld {
enum class EstatePropKind : unsigned { Door, Gate, Crate, Chair, Table, TV, Lamp, Sofa, Bed, Fridge, Stove, Sink, Shower, Toilet, Computer, Count };
struct EstatePropSpec { int model; const char* name; float maxRadius; };
constexpr EstatePropSpec PropSpec(EstatePropKind kind) noexcept {
    switch(kind){
    case EstatePropKind::Door:return {1491,"Interior door",2.f};
    case EstatePropKind::Gate:return {969,"Sliding gate",6.f};
    case EstatePropKind::Crate:return {1230,"Cardboard box",1.f};
    case EstatePropKind::Chair:return {1810,"Folding chair",1.5f};
    case EstatePropKind::Table:return {1432,"Table",2.f};
    case EstatePropKind::TV:return {1429,"Television",1.5f};
    case EstatePropKind::Lamp:return {2238,"Decorative lamp",1.f};
    case EstatePropKind::Sofa:return {1753,"Sofa",3.f};
    case EstatePropKind::Bed:return {1798,"Bed",3.f};
    case EstatePropKind::Fridge:return {2131,"Fridge",2.5f};
    case EstatePropKind::Stove:return {2170,"Stove",2.5f};
    case EstatePropKind::Sink:return {2150,"Sink",1.5f};
    case EstatePropKind::Shower:return {2517,"Shower",2.5f};
    case EstatePropKind::Toilet:return {2514,"Toilet",1.5f};
    case EstatePropKind::Computer:return {2190,"Computer",1.5f};
    default:return {0,"Unknown",0.f};
    }
}
using PropPoint=std::array<float,3>;
struct PropPose {
    PropPoint point{};
    float heading{};
    bool Valid() const noexcept {
        if(!std::isfinite(heading)||std::fabs(heading)>7.f)return false;
        for(auto v:point)if(!std::isfinite(v)||std::fabs(v)>10000.f)return false;
        return true;
    }
};
inline bool PropNear(PropPoint a,PropPoint b,float radius,float height) noexcept {
    for(auto v:a)if(!std::isfinite(v))return false;
    for(auto v:b)if(!std::isfinite(v))return false;
    const auto x=double(a[0])-b[0],y=double(a[1])-b[1];
    return x*x+y*y<=double(radius)*radius&&std::fabs(a[2]-b[2])<=height;
}
inline bool PropPoseNear(PropPose a,PropPose b) noexcept {
    return a.Valid()&&b.Valid()&&PropNear(a.point,b.point,.15f,.15f)&&
        std::fabs(std::remainder(a.heading-b.heading,6.283185307f))<=.12f;
}
inline PropPose PropAt(PropPose base,EstatePropKind kind,float amount) noexcept {
    amount=std::clamp(amount,0.f,1.f);
    if(kind==EstatePropKind::Door)
        base.heading=std::remainder(base.heading+amount*1.570796327f,6.283185307f);
    if(kind==EstatePropKind::Gate){
        base.point[0]+=std::cos(base.heading)*amount*4.f;
        base.point[1]+=std::sin(base.heading)*amount*4.f;
    }
    return base;
}
inline bool IsPoweredProp(EstatePropKind kind) noexcept {
    return kind==EstatePropKind::Door||kind==EstatePropKind::Gate;
}
class EstatePropMotor final {
public:
    bool Start(EstatePropKind kind, bool open, std::uint32_t now) noexcept {
        if(!IsPoweredProp(kind)||m_Active)return false;
        m_Active=true;m_Open=open;m_Start=m_Last=now;return true;
    }
    bool Active() const noexcept{return m_Active;}
    float Amount() const noexcept{return m_Amount;}
    void Cancel() noexcept{m_Active=false;}
    // Negative means no step; caller must check collision before acknowledging.
    float Plan(std::uint32_t now,bool safe) noexcept {
        if(!m_Active)return -1;
        if(!safe||now-m_Start>10000u||now-m_Last>500u){Cancel();return -1;}
        const auto dt=now-m_Last;
        if(dt<50u)return -1;
        m_Last=now;
        return std::clamp(m_Amount+(m_Open?1.f:-1.f)*dt*.0005f,0.f,1.f);
    }
    void Acknowledge(float amount,bool moved) noexcept {
        if(!m_Active)return;
        if(!moved||!std::isfinite(amount)||amount<0||amount>1||
            (m_Open?amount<m_Amount:amount>m_Amount)){Cancel();return;}
        m_Amount=amount;
        if((m_Open&&amount>=1)||(!m_Open&&amount<=0))Cancel();
    }
private:
    bool m_Active{},m_Open{};
    float m_Amount{};
    std::uint32_t m_Start{},m_Last{};
};
} // namespace livingworld
