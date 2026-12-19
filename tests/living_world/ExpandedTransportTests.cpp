#include "ExpandedTransportCatalog.h"
#include <iostream>

// Sanitizer instrumentation makes address comparisons on the global catalogue
// non-constant for GCC, so the same checks run at run time in sanitizer builds (LW-012).
#if defined(LW_SANITIZER_BUILD)
#define LW_CATALOG_CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "FAIL: " #__VA_ARGS__ << "\n"; return 1; } } while (false)
#else
#define LW_CATALOG_CHECK(...) static_assert(__VA_ARGS__)
#endif

int main() {
    using namespace livingworld;
    LW_CATALOG_CHECK(ValidExpandedCatalog());
    LW_CATALOG_CHECK(ExpandedTransportCatalog.size() == 1780);
    LW_CATALOG_CHECK(FindExpandedTransport("lw/417/0") != nullptr);
    LW_CATALOG_CHECK(FindExpandedTransport("vdb/van/volkswagen/california") != nullptr);
    LW_CATALOG_CHECK(FindExpandedTransport("invalid") == nullptr);
    LW_CATALOG_CHECK(FindExpandedTransport("lw/460/0")->kind == "amphibious");
    LW_CATALOG_CHECK(FindExpandedTransport("lw/520/1")->donorHint == 0);
    LW_CATALOG_CHECK(FindExpandedTransport("lw/592/1")->kind == "bomber");
    LW_CATALOG_CHECK(FindExpandedTransport("lw/aviation/carrier/lw-ocean-crown-fleet-carrier")->donorHint == 0);
    LW_CATALOG_CHECK(FindExpandedTransport("lw/568/0")->kind == "buggy");
    LW_CATALOG_CHECK(FindExpandedTransport("lw/buggy/polaris-rzr-pro-r-4")->donorHint == 0);
    LW_CATALOG_CHECK(MatchesTransport(*FindExpandedTransport("lw/424/0"), "BUGGY"));
    LW_CATALOG_CHECK(ContainsTransportText("Porsche 911", "PORSCHE"));
    LW_CATALOG_CHECK(!ContainsTransportText("SUV", "helicopter"));
    LW_CATALOG_CHECK(ContainsTransportText("", ""));
    LW_CATALOG_CHECK(RequiredVehicleModelCapacity(1351) == 1563);
    for (const auto& entry : ExpandedTransportCatalog) {
        if (FindExpandedTransport(entry.key) != &entry || !MatchesTransport(entry, entry.label)) {
            std::cerr << "Catalogue lookup mismatch\n";
            return 1;
        }
    }
    return 0;
}
