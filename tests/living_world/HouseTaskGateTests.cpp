#include "HouseTaskGate.h"
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    for (unsigned bits = 0; bits < 32; ++bits) {
        const HouseTaskGate gate{(bits&1u)!=0,(bits&2u)!=0,(bits&4u)!=0,
            (bits&8u)!=0,(bits&16u)!=0};
        CHECK(CanRequestIntegratedHouseTask(gate) == (bits == 19u));
    }
    return 0;
}
