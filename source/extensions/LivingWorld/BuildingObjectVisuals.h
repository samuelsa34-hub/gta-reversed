#pragma once
#include "BuildingObjectState.h"
#include <string_view>

namespace livingworld::objects {
// Source mesh names, not native GTA model IDs. The runtime must resolve
// converted assets through a verified registry before applying any swap.
constexpr std::string_view SourceMesh(const Object& state) noexcept {
    switch (state.kind) {
    case Kind::Door: return state.open ? "door_open" : "door_closed";
    case Kind::Window: return state.open ? "window_open" : "window_closed";
    case Kind::Cabinet: return state.open ? "cabinet_open" : "cabinet_closed";
    case Kind::Light: return state.active ? "light_on" : "light_off";
    case Kind::Television: return state.active ? "television_on" : "television_off";
    case Kind::Chair: return "chair";
    case Kind::Bin: return state.contents ? "bin_full" : "bin_empty";
    }
    return {};
}
constexpr bool ShowCabinetContents(const Object& state) noexcept {
    return state.kind == Kind::Cabinet && state.open && state.contents != 0;
}
static_assert(SourceMesh(Object{Kind::Door}) == "door_closed");
static_assert(SourceMesh(Object{Kind::Window, true}) == "window_open");
static_assert(SourceMesh(Object{Kind::Light, false, true}) == "light_on");
static_assert(SourceMesh(Object{Kind::Bin, false, false, false, 1}) == "bin_full");
} // namespace livingworld::objects
