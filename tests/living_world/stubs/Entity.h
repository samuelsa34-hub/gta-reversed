#pragma once

#include "StdInc.h"

// Test-only entity reference simulation. In-game entity references are
// nulled by GTA Reversed when an entity is destroyed.
struct CEntity {
    static void SafeRegisterRef(CVehicle*& vehicle) {
        if (vehicle) {
            ++vehicle->registeredRefs;
        }
    }
    static void SafeCleanUpRef(CVehicle*& vehicle) {
        if (vehicle) {
            --vehicle->registeredRefs;
        }
    }
};
