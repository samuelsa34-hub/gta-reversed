#include "HouseTaskGate.h"
#include <cstring>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    // Exhaustive: only safe player + no meeting + no trip + not reserved + free slots passes.
    for (unsigned bits = 0; bits < 32; ++bits) {
        const HouseTaskGate gate{(bits&1u)!=0,(bits&2u)!=0,(bits&4u)!=0,
            (bits&8u)!=0,(bits&16u)!=0};
        CHECK(CanRequestIntegratedHouseTask(gate) == (bits == 19u));
        CHECK((ClassifyIntegratedHouseTask(gate) == HouseTaskBlock::None) == (bits == 19u));
    }

    // The most global reason is reported first, so the player fixes the right thing.
    constexpr HouseTaskGate ok{true, true, false, false, true};
    static_assert(ClassifyIntegratedHouseTask(ok) == HouseTaskBlock::None);
    static_assert(ClassifyIntegratedHouseTask({false, false, true, true, false}) == HouseTaskBlock::PlayerUnsafe);
    static_assert(ClassifyIntegratedHouseTask({true, false, true, true, false}) == HouseTaskBlock::MeetingActive);
    static_assert(ClassifyIntegratedHouseTask({true, true, true, true, false}) == HouseTaskBlock::TransportActive);
    static_assert(ClassifyIntegratedHouseTask({true, true, false, true, false}) == HouseTaskBlock::ReservedActor);
    static_assert(ClassifyIntegratedHouseTask({true, true, false, false, false}) == HouseTaskBlock::ActorBusy);
    static_assert(HouseTaskBlock::PlayerUnsafe < HouseTaskBlock::NotEligible);

    // Every refusal has a non-empty explanation; success has none.
    CHECK(std::strlen(HouseTaskBlockMessage(HouseTaskBlock::None)) == 0);
    for (const auto block : {HouseTaskBlock::PlayerUnsafe, HouseTaskBlock::MeetingActive,
                             HouseTaskBlock::TransportActive, HouseTaskBlock::ReservedActor,
                             HouseTaskBlock::ActorBusy, HouseTaskBlock::NotEligible}) {
        CHECK(std::strlen(HouseTaskBlockMessage(block)) > 10);
    }
    return 0;
}
