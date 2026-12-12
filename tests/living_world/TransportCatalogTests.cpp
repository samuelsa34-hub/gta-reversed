#include "TransportCatalog.h"
#include <cassert>
int main() {
    using namespace livingworld;
    static_assert(ValidTransportCatalog());
    static_assert(TransportCandidates.size() == 188);
    static_assert(FindTransportCandidate(520)->experimental);
    static_assert(FindTransportCandidate(520)->nativeType == "plane");
    static_assert(FindTransportCandidate(471)->nativeType == "quad");
    static_assert(FindTransportCandidate(452)->nativeType == "boat");
    static_assert(FindTransportCandidate(487)->nativeType == "heli");
    static_assert(!FindTransportCandidate(411)->experimental);
    static_assert(FindTransportCandidate(399) == nullptr);
    static_assert(FindTransportCandidate(612) == nullptr);
}
