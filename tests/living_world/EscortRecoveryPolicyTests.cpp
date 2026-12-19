#include "EscortRecoveryPolicy.h"

#include <cassert>
#include <cstdint>
#include <limits>

int main() {
    using namespace livingworld;
    static_assert(!ShouldRecoverEscort({9999.0f, true, true}));
    static_assert(ShouldRecoverEscort({10000.0f, true, true}));
    static_assert(ShouldRecoverEscort({1000000.0f, true, true}));
    static_assert(!ShouldRecoverEscort({1000000.1f, true, true}));
    static_assert(!ShouldRecoverEscort({12000.0f, false, true}));
    static_assert(!ShouldRecoverEscort({12000.0f, true, false}));
    static_assert(EscortRecoveryDue(0, 0, false));
    static_assert(!EscortRecoveryDue(4999, 0, true));
    static_assert(EscortRecoveryDue(5000, 0, true));
    static_assert(!EscortRecoveryDue(2, UINT32_MAX-2, true));
    static_assert(EscortRecoveryDue(5002, UINT32_MAX-2, true));
    assert(!ShouldRecoverEscort({std::numeric_limits<float>::quiet_NaN(), true, true}));
    assert(!ShouldRecoverEscort({std::numeric_limits<float>::infinity(), true, true}));
}
