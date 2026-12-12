#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace livingworld {
// Pure arcade simulation; no GTA entities or real-world facility procedures.
enum class FacilityKind { AirBase, NavalBase, Carrier };
enum class FacilityActivity { Idle, FlightTraining, CaptureChallenge, Completed, Failed };
struct FacilitySpec {
    std::string_view name;
    FacilityKind kind;
    int pilots, technicians, deckCrew, services, capacity;
};
inline constexpr std::array<FacilitySpec, 5> FictionalFacilities{{
    {"Los Santos fictional air station", FacilityKind::AirBase, 12, 16, 0, 10, 8},
    {"Bone County fictional test airfield", FacilityKind::AirBase, 8, 12, 0, 8, 6},
    {"San Fierro fictional naval station", FacilityKind::NavalBase, 6, 12, 8, 12, 4},
    {"LW Ocean Crown", FacilityKind::Carrier, 16, 24, 24, 16, 12},
    {"LW Pacific Horizon", FacilityKind::Carrier, 10, 16, 16, 12, 8},
}};
struct FacilityCrew {
    int pilots{}, technicians{}, deckCrew{}, services{};
    constexpr int Total() const { return pilots + technicians + deckCrew + services; }
};
constexpr FacilityCrew CrewOnShift(const FacilitySpec& spec, bool night) {
    return night ? FacilityCrew{(spec.pilots+1)/2,(spec.technicians+1)/2,
        (spec.deckCrew+1)/2,(spec.services+1)/2}
        : FacilityCrew{spec.pilots,spec.technicians,spec.deckCrew,spec.services};
}
class FacilitySandbox {
public:
    constexpr bool Select(std::size_t index) {
        if (index >= FictionalFacilities.size() || Active()) return false;
        selected = index; parked = Spec().capacity; airborne = 0;
        activity = FacilityActivity::Idle; score = 0; controlled = false; night = false;
        return true;
    }
    constexpr const FacilitySpec& Spec() const { return FictionalFacilities[selected]; }
    constexpr FacilityCrew Crew() const { return CrewOnShift(Spec(), night); }
    constexpr bool Active() const { return activity == FacilityActivity::FlightTraining || activity == FacilityActivity::CaptureChallenge; }
    constexpr FacilityActivity Activity() const { return activity; }
    constexpr bool Controlled() const { return controlled; }
    constexpr int Parked() const { return parked; }
    constexpr int Airborne() const { return airborne; }
    constexpr int Score() const { return score; }
    constexpr bool Night() const { return night; }
    constexpr void ToggleShift() { night = !night; }
    constexpr bool StartTraining() {
        if (Active() || airborne != 0 || parked <= 0) return false;
        activity = FacilityActivity::FlightTraining; score = 0; return true;
    }
    constexpr bool Launch() {
        if (activity != FacilityActivity::FlightTraining || parked <= 0 ||
            Crew().pilots <= airborne || Crew().technicians == 0 ||
            (Spec().kind == FacilityKind::Carrier && Crew().deckCrew == 0)) return false;
        --parked; ++airborne; return true;
    }
    constexpr bool Recover() {
        if (activity != FacilityActivity::FlightTraining || airborne <= 0 || parked >= Spec().capacity) return false;
        --airborne; ++parked; ++score;
        if (score >= 3 && airborne == 0) activity = FacilityActivity::Completed;
        return true;
    }
    constexpr bool StartChallenge() {
        if (Active() || airborne != 0 || controlled || Spec().kind != FacilityKind::Carrier) return false;
        activity = FacilityActivity::CaptureChallenge; score = 0; return true;
    }
    // Abstract fictional score challenge; deliberately not an intrusion simulation.
    constexpr bool AwardChallengePoint() {
        if (activity != FacilityActivity::CaptureChallenge) return false;
        if (++score == 5) { controlled = true; activity = FacilityActivity::Completed; }
        return true;
    }
    constexpr bool Cancel() {
        if (!Active() || airborne != 0) return false;
        activity = FacilityActivity::Failed; score = 0; return true;
    }
    constexpr bool Valid() const {
        return selected < FictionalFacilities.size() && parked >= 0 && airborne >= 0 &&
            parked + airborne == Spec().capacity;
    }
private:
    std::size_t selected{};
    int parked{FictionalFacilities[0].capacity}, airborne{}, score{};
    bool controlled{}, night{};
    FacilityActivity activity{FacilityActivity::Idle};
};
} // namespace livingworld
