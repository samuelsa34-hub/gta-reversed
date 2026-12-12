#include "ExpandedTransportCatalog.h"
#include <iostream>
int main() {
    using namespace livingworld;
    static_assert(ValidExpandedCatalog());
    static_assert(ExpandedTransportCatalog.size() == 1643);
    static_assert(FindExpandedTransport("lw/417/0") != nullptr);
    static_assert(FindExpandedTransport("vdb/van/volkswagen/california") != nullptr);
    static_assert(FindExpandedTransport("invalid") == nullptr);
    static_assert(ContainsTransportText("Porsche 911", "PORSCHE"));
    static_assert(!ContainsTransportText("SUV", "helicopter"));
    static_assert(ContainsTransportText("", ""));
    static_assert(RequiredVehicleModelCapacity(1351) == 1563);
    for (const auto& entry : ExpandedTransportCatalog) {
        if (FindExpandedTransport(entry.key) != &entry || !MatchesTransport(entry, entry.label)) {
            std::cerr << "Catalogue lookup mismatch\n";
            return 1;
        }
    }
    return 0;
}
