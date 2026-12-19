#include "TripProgress.h"
#include <iostream>
#include <limits>
#include <string_view>
#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL: " << #expr << " at " << __LINE__ << "\n"; return 1; } } while(false)
int main() {
    using namespace livingworld;
    static_assert(EvaluateTrip({true, true, 0.0f}) == TripState::Arrived);
    static_assert(EvaluateTrip({true, true, 144.0f}) == TripState::Arrived);
    static_assert(EvaluateTrip({true, true, 144.01f}) == TripState::EnRoute);
    static_assert(EvaluateTrip({false, true, 1.0f}) == TripState::Interrupted);
    static_assert(EvaluateTrip({true, false, 1.0f}) == TripState::Interrupted);
    CHECK(EvaluateTrip({true, true, -1.0f}) == TripState::Interrupted);
    CHECK(EvaluateTrip({true, true, std::numeric_limits<float>::infinity()}) == TripState::Interrupted);
    CHECK(EvaluateTrip({true, true, std::numeric_limits<float>::quiet_NaN()}) == TripState::Interrupted);
    CHECK(std::string_view(TripStateLabel(TripState::EnRoute)) == "en route");
    CHECK(std::string_view(TripStateLabel(TripState::Arrived)) == "arrived");
    return 0;
}
