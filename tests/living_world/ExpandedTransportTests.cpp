#include "ExpandedTransportCatalog.h"
#include <iostream>
int main() {
    using namespace livingworld;
    static_assert(ValidExpandedCatalog());
    static_assert(ExpandedTransportCatalog.size() == 1780);
    static_assert(FindExpandedTransport("lw/417/0") != nullptr);
    static_assert(FindExpandedTransport("vdb/van/volkswagen/california") != nullptr);
    static_assert(FindExpandedTransport("invalid") == nullptr);
    static_assert(FindExpandedTransport("lw/460/0")->kind == "amphibious");
    static_assert(FindExpandedTransport("lw/520/1")->donorHint == 0);
    static_assert(FindExpandedTransport("lw/592/1")->kind == "bomber");
    static_assert(FindExpandedTransport("lw/aviation/carrier/lw-ocean-crown-fleet-carrier")->donorHint == 0);
    static_assert(FindExpandedTransport("lw/568/0")->kind == "buggy");
    static_assert(FindExpandedTransport("lw/buggy/polaris-rzr-pro-r-4")->donorHint == 0);
    static_assert(MatchesTransport(*FindExpandedTransport("lw/424/0"), "BUGGY"));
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
