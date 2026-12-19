#pragma once
#include "EstatePropPolicy.h"
#include "HouseActivityPolicy.h"
#include <vector>

namespace livingworld {
struct SavedEstateProp {
    EstatePropKind kind{};
    PropPose pose{}; // actual native pivot; powered props restore closed.
};
constexpr std::size_t MaxEstateLayout=12;
inline bool ValidEstateLayout(const std::vector<SavedEstateProp>& items,PropPoint centre,int area) noexcept {
    if(items.size()>MaxEstateLayout||area<0||area>255||!PropPose{centre,0}.Valid())return false;
    for(std::size_t i=0;i<items.size();i++){
        const auto& item=items[i];
        if(!PropSpec(item.kind).model||!item.pose.Valid()||
            !PropNear(item.pose.point,centre,115.f,24.f))return false;
        for(std::size_t j=0;j<i;j++)
            if(PropNear(item.pose.point,items[j].pose.point,.25f,.25f))return false;
    }
    return true;
}
constexpr bool PropMatchesStation(EstatePropKind kind,HouseStation station) noexcept {
    switch(kind){
    case EstatePropKind::Sofa:case EstatePropKind::Chair:
        return station==HouseStation::Lounge||station==HouseStation::Sofa;
    case EstatePropKind::Bed:
        return station==HouseStation::Bedroom||station==HouseStation::GuestSuite||station==HouseStation::PrivateSuite;
    case EstatePropKind::Fridge:case EstatePropKind::Stove:
        return station==HouseStation::Kitchen;
    case EstatePropKind::Sink:case EstatePropKind::Shower:case EstatePropKind::Toilet:
        return station==HouseStation::Spa;
    case EstatePropKind::TV:return station==HouseStation::Television||station==HouseStation::Cinema;
    case EstatePropKind::Table:return station==HouseStation::DiningRoom;
    case EstatePropKind::Computer:return station==HouseStation::Computer;
    default:return false;
    }
}
} // namespace livingworld
