#include "LieutenantPresencePolicy.h"
#include <cstdint>
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    constexpr LieutenantPresenceReading valid{true,true,true,true,true,true,true,false,0.0f,0.0f};
    static_assert(CanBindLieutenantActor(valid));
    static_assert(CanRequestLieutenantBriefing(valid, 1, 1, true));
    static_assert(CanInteractWithLieutenant({true,true,true,true,true,true,true,false,64.0f,3.0f}, 8.0f));
    static_assert(!CanInteractWithLieutenant({true,true,true,true,true,true,true,false,64.01f,0.0f}, 8.0f));
    static_assert(!CanInteractWithLieutenant({true,true,true,true,true,true,true,false,0.0f,3.01f}, 8.0f));
    static_assert(!CanBindLieutenantActor({false,true,true,true,true,true,true,false,0.0f,0.0f}));
    static_assert(!CanBindLieutenantActor({true,false,true,true,true,true,true,false,0.0f,0.0f}));
    static_assert(!CanBindLieutenantActor({true,true,true,false,true,true,true,false,0.0f,0.0f}));
    static_assert(!CanBindLieutenantActor({true,true,true,true,true,false,true,false,0.0f,0.0f}));
    static_assert(!CanBindLieutenantActor({true,true,true,true,true,true,false,false,0.0f,0.0f}));
    static_assert(!CanBindLieutenantActor({true,true,true,true,true,true,true,true,0.0f,0.0f}));
    static_assert(!CanRequestLieutenantBriefing(valid, 1, 2, true));
    static_assert(!CanRequestLieutenantBriefing(valid, 1, 1, false));
    static_assert(!CanRequestLieutenantBriefing(valid, 0, 0, true));
    static_assert(!CanRequestLieutenantBriefing({true,true,true,true,true,true,true,false,25.01f,0.0f}, 1, 1, true));
    CHECK(!CanBindLieutenantActor({true,true,true,true,true,true,true,false,
        std::numeric_limits<float>::quiet_NaN(),0.0f}));
    CHECK(!CanBindLieutenantActor({true,true,true,true,true,true,true,false,
        0.0f,std::numeric_limits<float>::infinity()}));
    CHECK(!CanRequestLieutenantBriefing({true,true,true,true,true,true,true,false,
        std::numeric_limits<float>::infinity(),0.0f}, 1, 1, true));
    return 0;
}
