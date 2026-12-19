#pragma once

// Living World: opt-in behaviour changes to native GTA Reversed functions.
//
// By default every native function keeps the behaviour of the reference engine
// (master 7beed6d), with only the memory protections that are required to never
// read out of bounds or dereference null. The fixes below change gameplay-visible
// behaviour of the original game, so they are OFF unless enabled in
// LivingWorld/config.json ("native_fixes": true) or by the experimental mode.
// Living World's own code never depends on them: it applies the same safety in
// its own functions (ConvoyRuntime).

#include <atomic>

namespace livingworld::nativefix {

//! LW-002: CCarAI::TellCarToFollowOtherCar releases the previous target's registered
//! reference, refuses self-follow and clamps the follow distance to 0..255.
inline std::atomic<bool> FollowCarReference{false};

//! LW-001: CTaskComplexDrivePointRoute stops after the last point instead of
//! creating one extra sub-task towards the stale entry just past the route.
inline std::atomic<bool> PointRouteStopsAtLastPoint{false};

inline void SetAll(bool enabled) noexcept {
    FollowCarReference = enabled;
    PointRouteStopsAtLastPoint = enabled;
}

} // namespace livingworld::nativefix
