#pragma once
#include "StdInc.h"
class CCarAI {
public:
    static inline int followCalls{};
    static inline int driveCalls{};
    static inline CVehicle* lastFollower{};
    static inline CVehicle* lastLeader{};
    static inline float lastGap{};
    static inline CVector lastDestination{};
    static inline int lastDrivingStyle{DRIVING_STYLE_UNSET_FOR_TESTS};
    static inline bool lastSetCruise{};
    static void TellCarToFollowOtherCar(CVehicle* follower, CVehicle* leader, float gap) {
        ++followCalls;
        lastFollower = follower;
        lastLeader = leader;
        lastGap = gap;
    }
    static float GetCarToGoToCoors(CVehicle*, const CVector& point, int style, bool setCruiseSpeed) {
        ++driveCalls;
        lastDestination = point;
        lastDrivingStyle = style;
        lastSetCruise = setCruiseSpeed;
        return 0.0f;
    }
};
