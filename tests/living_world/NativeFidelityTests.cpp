// Fidelity of the native functions touched by Living World (LW-001, LW-002)
// against the reference engine (master 7beed6d), and of the opt-in fixes.
#include "../../source/extensions/LivingWorld/RouteSafety.h"
#include "../../source/extensions/LivingWorld/FollowSafety.h"
#include "../../source/extensions/LivingWorld/NativeFixes.h"

#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at " << __LINE__ << "\n"; return 1; } } while (false)

namespace {
constexpr std::uint32_t Capacity = 8; // notsa::Route<CVector, 8> (CPointRoute)

// Literal transcription of 7beed6d CreateNextSubTask's condition, on an unbounded
// index, used as the oracle: `if (m_currPtIdx++ == count) return nullptr;`
bool ReferenceNext(std::uint32_t& index, std::uint32_t count) { return !(index++ == count); }

// Sequence of indices for which sub-tasks are created (first sub-task = index 0).
std::vector<std::uint32_t> Run(std::uint32_t count, bool fix) {
    std::vector<std::uint32_t> created;
    std::uint32_t index = 0;
    auto canCreate = [&](std::uint32_t i) {
        return livingworld::CanReadRouteEntry(i, Capacity) && (!fix || livingworld::HasRoutePoint(i, count));
    };
    if (canCreate(index)) created.push_back(index);
    for (int guard = 0; guard < 64; ++guard) {
        const bool more = fix ? livingworld::AdvanceRoutePoint(index, count)
                              : livingworld::AdvanceRoutePointOriginal(index, count, Capacity);
        if (!more || !canCreate(index)) break;
        created.push_back(index);
    }
    return created;
}

std::uint8_t ReferenceFollowDistanceX86(float radius) {
    // What MSVC x86 emits for (uint8)radius: cvttss2si, then the low byte. Only
    // evaluated here for values where the int32 conversion is well defined.
    return static_cast<std::uint8_t>(static_cast<std::uint32_t>(static_cast<std::int32_t>(radius)) & 0xFFu);
}
} // namespace

int main() {
    using namespace livingworld;

    // --- LW-001: point routes --------------------------------------------------
    // Original mode follows the reference engine exactly while inside the array.
    for (std::uint32_t count = 0; count < Capacity; ++count) {
        std::uint32_t a = 0, b = 0;
        for (int step = 0; step < 4; ++step) {
            const bool ref = ReferenceNext(a, count);
            const bool ours = AdvanceRoutePointOriginal(b, count, Capacity);
            CHECK(a == b);
            CHECK(ours == (ref && b < Capacity));
            if (!ref) break;
        }
    }
    // Reference behaviour: one extra sub-task towards index == count (stale entry).
    CHECK((Run(3, false) == std::vector<std::uint32_t>{0, 1, 2, 3}));
    CHECK((Run(0, false) == std::vector<std::uint32_t>{0}));            // empty route still reads entry 0, in bounds
    // Memory protection: a full route never reads past the fixed array.
    CHECK((Run(8, false) == std::vector<std::uint32_t>{0, 1, 2, 3, 4, 5, 6, 7}));
    for (std::uint32_t count = 0; count <= Capacity; ++count)
        for (auto i : Run(count, false)) CHECK(i < Capacity);
    // Opt-in fix: stops at the last point, nothing for an empty route.
    CHECK((Run(3, true) == std::vector<std::uint32_t>{0, 1, 2}));
    CHECK(Run(0, true).empty());
    CHECK((Run(8, true) == std::vector<std::uint32_t>{0, 1, 2, 3, 4, 5, 6, 7}));

    // --- LW-002: follow distance ------------------------------------------------
    for (float r : {0.f, 1.f, 9.99f, 20.f, 254.9f, 255.f, 256.f, 300.f, 1000.f, -1.f, -3.5f, 65535.f, 1e6f})
        CHECK(OriginalFollowDistance(r) == ReferenceFollowDistanceX86(r));
    CHECK(OriginalFollowDistance(256.f) == 0);   // wraps like the original
    CHECK(OriginalFollowDistance(300.f) == 44);
    CHECK(OriginalFollowDistance(std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK(OriginalFollowDistance(std::numeric_limits<float>::infinity()) == 0);
    CHECK(OriginalFollowDistance(3e9f) == 0);    // x86 integer indefinite, no UB
    // Opt-in fix clamps instead.
    CHECK(ClampFollowDistance(300.f) == 255);
    CHECK(ClampFollowDistance(-1.f) == 0);
    CHECK(ClampFollowDistance(20.f) == 20);

    // --- Defaults: reference behaviour unless explicitly enabled -----------------
    CHECK(!nativefix::FollowCarReference.load());
    CHECK(!nativefix::PointRouteStopsAtLastPoint.load());
    nativefix::SetAll(true);
    CHECK(nativefix::FollowCarReference.load() && nativefix::PointRouteStopsAtLastPoint.load());
    nativefix::SetAll(false);

    std::cout << "native fidelity tests passed\n";
    return 0;
}
