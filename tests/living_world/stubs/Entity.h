#pragma once

#include "StdInc.h"

#include <algorithm>
#include <vector>

// Test-only simulation of GTA's registered references: the game remembers the
// ADDRESS of each pointer slot and nulls it when the entity is destroyed.
struct CEntity {
    static inline std::vector<CVehicle**> s_Refs{};

    static void SafeRegisterRef(CVehicle*& vehicle) {
        if (vehicle) {
            ++vehicle->registeredRefs;
            s_Refs.push_back(&vehicle);
        }
    }
    static void SafeCleanUpRef(CVehicle*& vehicle) {
        if (vehicle) {
            --vehicle->registeredRefs;
            const auto it = std::find(s_Refs.begin(), s_Refs.end(), &vehicle);
            if (it != s_Refs.end()) {
                s_Refs.erase(it);
            }
        }
    }
    // Simulates the game deleting a vehicle (streamed out, blown up...).
    static void DestroyForTests(CVehicle* vehicle) {
        for (auto it = s_Refs.begin(); it != s_Refs.end();) {
            if (**it == vehicle) {
                **it = nullptr;
                --vehicle->registeredRefs;
                it = s_Refs.erase(it);
            } else {
                ++it;
            }
        }
    }
};
