#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace livingworld {
// Fictional arcade sandbox. No native game entities are created here.
enum class FacilityKind { AirBase, NavalBase, Carrier };
enum class FacilityActivity { Idle, FlightTraining, CaptureChallenge, Completed, Failed };
enum class CrewRole { Pilot, Technician, Deck, Services };
enum class CrewDuty { Rest, Standby, Flight, Maintenance, DeckService, Support };
struct FacilitySpec {
    std::string_view name;
    FacilityKind kind;
    int pilots, technicians, deckCrew, services, capacity;
};
inline constexpr std::array<FacilitySpec, 6> FictionalFacilities{{
    {"Los Santos fictional air station", FacilityKind::AirBase, 12, 16, 0, 10, 8},
    {"Bone County fictional test airfield", FacilityKind::AirBase, 8, 12, 0, 8, 6},
    {"San Fierro fictional naval station", FacilityKind::NavalBase, 6, 12, 8, 12, 4},
    {"LW Ocean Crown", FacilityKind::Carrier, 16, 24, 24, 16, 12},
    {"LW Pacific Horizon", FacilityKind::Carrier, 10, 16, 16, 12, 8},
    {"LW Liberty", FacilityKind::Carrier, 8, 12, 12, 10, 6},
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
struct CrewMember {
    int id{};
    CrewRole role{};
    CrewDuty duty{};
};
class FacilitySandbox {
    struct State {
        int parked{}, airborne{}, score{};
        bool controlled{}, night{};
        FacilityActivity activity{FacilityActivity::Idle};
    };
public:
    constexpr FacilitySandbox() {
        for (std::size_t i=0; i<states.size(); ++i) states[i].parked = FictionalFacilities[i].capacity;
    }
    constexpr bool Select(std::size_t index) {
        if (index >= FictionalFacilities.size() || Active()) return false;
        selected = index; return true;
    }
    constexpr std::size_t SelectedIndex() const { return selected; }
    constexpr const FacilitySpec& Spec() const { return FictionalFacilities[selected]; }
    constexpr FacilityCrew Crew() const { return CrewOnShift(Spec(), Night()); }
    constexpr int CrewCount() const { return CrewOnShift(Spec(), false).Total(); }
    constexpr CrewMember CrewAt(int index) const {
        if (index < 0 || index >= CrewCount()) return {};
        const auto all= CrewOnShift(Spec(), false), shift = Crew();
        const int id = static_cast<int>(selected) * 1000 + index + 1;
        if (index < all.pilots) return {id,CrewRole::Pilot,index >= shift.pilots ? CrewDuty::Rest : (index < Airborne() ? CrewDuty::Flight : CrewDuty::Standby)};
        index -= all.pilots;
        if (index < all.technicians) return {id,CrewRole::Technician,index < shift.technicians ? CrewDuty::Maintenance : CrewDuty::Rest};
        index -= all.technicians;
        if (index < all.deckCrew) return {id,CrewRole::Deck,index < shift.deckCrew ? CrewDuty::DeckService : CrewDuty::Rest};
        index -= all.deckCrew;
        return {id,CrewRole::Services,index < shift.services ? CrewDuty::Support : CrewDuty::Rest};
    }
    constexpr bool Active() const { return Activity() == FacilityActivity::FlightTraining || Activity() == FacilityActivity::CaptureChallenge; }
    constexpr FacilityActivity Activity() const { return Current().activity; }
    constexpr bool Controlled() const { return Current().controlled; }
    constexpr int Parked() const { return Current().parked; }
    constexpr int Airborne() const { return Current().airborne; }
    constexpr int Score() const { return Current().score; }
    constexpr bool Night() const { return Current().night; }
    constexpr bool ToggleShift() {
        if (Airborne() != 0) return false;
        Current().night = !Night(); return true;
    }
    constexpr bool StartTraining() {
        if (Active() || Airborne() != 0 || Parked() <= 0) return false;
        Current().activity = FacilityActivity::FlightTraining; Current().score = 0; return true;
    }
    constexpr bool Launch() {
        if (Activity() != FacilityActivity::FlightTraining || Parked() <= 0 ||
            Crew().pilots <= Airborne() || Crew().technicians == 0 ||
            (Spec().kind == FacilityKind::Carrier && Crew().deckCrew == 0)) return false;
        --Current().parked; ++Current().airborne; return true;
    }
    constexpr bool Recover() {
        if (Activity() != FacilityActivity::FlightTraining || Airborne() <= 0 || Parked() >= Spec().capacity) return false;
        --Current().airborne; ++Current().parked; ++Current().score;
        if (Score() >= 3 && Airborne() == 0) Current().activity = FacilityActivity::Completed;
        return true;
    }
    constexpr bool StartChallenge() {
        if (Active() || Airborne() != 0 || Controlled()) return false;
        Current().activity = FacilityActivity::CaptureChallenge; Current().score = 0; return true;
    }
    // Abstract fictional score challenge; not an intrusion simulation.
    constexpr bool AwardChallengePoint() {
        if (Activity() != FacilityActivity::CaptureChallenge) return false;
        if (++Current().score == 5) { Current().controlled = true; Current().activity = FacilityActivity::Completed; }
        return true;
    }
    constexpr bool Cancel() {
        if (!Active() || Airborne() != 0) return false;
        Current().activity = FacilityActivity::Failed; Current().score = 0; return true;
    }
    constexpr bool Valid() const {
        if (selected >= FictionalFacilities.size()) return false;
        for (std::size_t i=0; i<states.size(); ++i) {
            const auto& state = states[i];
            if (state.parked < 0 || state.airborne < 0 || state.parked + state.airborne != FictionalFacilities[i].capacity) return false;
            if (state.airborne > CrewOnShift(FictionalFacilities[i], state.night).pilots) return false;
        }
        return true;
    }
private:
    constexpr State& Current() { return states[selected]; }
    constexpr const State& Current() const { return states[selected]; }
    std::size_t selected{};
    std::array<State, FictionalFacilities.size()> states{};
};
} // namespace livingworld
