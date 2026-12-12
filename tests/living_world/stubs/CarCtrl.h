#pragma once
#include "StdInc.h"
class CCarCtrl {
public:
    static inline int joinRoadCalls{};
    static void JoinCarWithRoadSystem(CVehicle*) { ++joinRoadCalls; }
};
