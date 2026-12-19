#pragma once
#include "FacilitySandbox.h"
#include <array>
#include <cstddef>
#include <string_view>

namespace livingworld {
// Session-only fictional room simulation. No world geometry or native peds.
enum class FacilityRoom : std::size_t { Lounge, Quarters, Canteen, Clinic, Workshop,
    Hangar, Briefing, Simulator, Recreation, FlightDeck, Marina, Count };
inline constexpr std::array<std::string_view, static_cast<std::size_t>(FacilityRoom::Count)> FacilityRoomNames{
    "Lounge", "Crew quarters", "Canteen", "Clinic", "Workshop", "Hangar",
    "Briefing room", "Flight simulator", "Recreation room", "Flight deck", "Marina"
};
enum class InteriorAction { Rest, Eat, Checkup, Inspect, Brief, Play, Talk };
enum class AmphibiousStage { Idle, Ground, AirOut, Water, AirBack, Complete };
enum class ArcadeSymbol { Circle, Square, Star };
constexpr bool ValidRoom(FacilityRoom room) {
    return static_cast<std::size_t>(room) < FacilityRoomNames.size();
}
constexpr bool RoomAvailable(FacilityKind kind, FacilityRoom room) {
    if (!ValidRoom(room)) return false;
    if (room == FacilityRoom::FlightDeck) return kind == FacilityKind::Carrier;
    if (room == FacilityRoom::Marina) return kind != FacilityKind::AirBase;
    return true;
}
constexpr FacilityRoom CrewRoom(const FacilitySpec& spec, CrewMember crew) {
    switch (crew.duty) {
    case CrewDuty::Rest: return FacilityRoom::Quarters;
    case CrewDuty::Flight: return FacilityRoom::Count; // away from interior
    case CrewDuty::Standby: return crew.id % 2 ? FacilityRoom::Briefing : FacilityRoom::Lounge;
    case CrewDuty::Maintenance: return crew.id % 2 ? FacilityRoom::Workshop : FacilityRoom::Hangar;
    case CrewDuty::DeckService: return spec.kind == FacilityKind::Carrier ? FacilityRoom::FlightDeck : FacilityRoom::Marina;
    case CrewDuty::Support: return crew.id % 3 == 0 ? FacilityRoom::Clinic : FacilityRoom::Canteen;
    }
    return FacilityRoom::Count;
}
class FacilityInterior {
    struct State {
        FacilityRoom room{FacilityRoom::Lounge};
        int energy{80}, wellbeing{80}, morale{60}, visits{}, inspections{};
        int briefings{}, conversations{}, simulatorCompletions{};
        AmphibiousStage stage{AmphibiousStage::Idle};
    };
public:
    constexpr FacilityRoom Room(const FacilitySandbox& sim) const { return Get(sim).room; }
    constexpr int Energy(const FacilitySandbox& sim) const { return Get(sim).energy; }
    constexpr int Wellbeing(const FacilitySandbox& sim) const { return Get(sim).wellbeing; }
    constexpr int Morale(const FacilitySandbox& sim) const { return Get(sim).morale; }
    constexpr int Visits(const FacilitySandbox& sim) const { return Get(sim).visits; }
    constexpr int Inspections(const FacilitySandbox& sim) const { return Get(sim).inspections; }
    constexpr int Briefings(const FacilitySandbox& sim) const { return Get(sim).briefings; }
    constexpr int Conversations(const FacilitySandbox& sim) const { return Get(sim).conversations; }
    constexpr int SimulatorCompletions(const FacilitySandbox& sim) const { return Get(sim).simulatorCompletions; }
    constexpr AmphibiousStage Stage(const FacilitySandbox& sim) const { return Get(sim).stage; }
    constexpr int Occupancy(const FacilitySandbox& sim, FacilityRoom room) const {
        if (!RoomAvailable(sim.Spec().kind, room)) return 0;
        int n = 0;
        for (int i = 0; i < sim.CrewCount(); ++i)
            if (CrewRoom(sim.Spec(), sim.CrewAt(i)) == room) ++n;
        return n;
    }
    constexpr bool Visit(const FacilitySandbox& sim, FacilityRoom room) {
        if (!RoomAvailable(sim.Spec().kind, room) || room == Room(sim)) return false;
        auto& s = Get(sim);
        if (s.stage != AmphibiousStage::Idle && s.stage != AmphibiousStage::Complete) return false;
        s.room = room; Increment(s.visits); return true;
    }
    constexpr bool Act(const FacilitySandbox& sim, InteriorAction action) {
        auto& s = Get(sim);
        const auto room = s.room;
        switch (action) {
        case InteriorAction::Rest:
            if (room != FacilityRoom::Quarters && room != FacilityRoom::Lounge) return false;
            Add(s.energy, 20); return true;
        case InteriorAction::Eat:
            if (room != FacilityRoom::Canteen) return false;
            Add(s.energy, 12); Add(s.wellbeing, 5); return true;
        case InteriorAction::Checkup:
            if (room != FacilityRoom::Clinic) return false;
            Add(s.wellbeing, 15); return true;
        case InteriorAction::Inspect:
            if (room != FacilityRoom::Workshop && room != FacilityRoom::Hangar) return false;
            if (s.energy < 5) return false;
            s.energy -= 5; Increment(s.inspections); return true;
        case InteriorAction::Brief:
            if (room != FacilityRoom::Briefing) return false;
            Increment(s.briefings); Add(s.morale, 5); return true;
        case InteriorAction::Play:
            if (room != FacilityRoom::Recreation) return false;
            Add(s.morale, 15); return true;
        case InteriorAction::Talk:
            if (!Occupancy(sim, room)) return false;
            Increment(s.conversations); Add(s.morale, 2); return true;
        }
        return false;
    }
    constexpr bool BeginAmphibious(const FacilitySandbox& sim) {
        auto& s = Get(sim);
        if (sim.Active() || s.room != FacilityRoom::Simulator || s.energy < 10 ||
            (s.stage != AmphibiousStage::Idle && s.stage != AmphibiousStage::Complete)) return false;
        s.stage = AmphibiousStage::Ground; s.energy -= 10; return true;
    }
    // A fictional sequence of abstract environment tokens, not flight controls.
    constexpr bool AdvanceAmphibious(const FacilitySandbox& sim, AmphibiousStage next) {
        auto& s = Get(sim);
        if (sim.Active() || s.room != FacilityRoom::Simulator) return false;
        const auto stage = s.stage;
        if (!((stage == AmphibiousStage::Ground && next == AmphibiousStage::AirOut) ||
              (stage == AmphibiousStage::AirOut && next == AmphibiousStage::Water) ||
              (stage == AmphibiousStage::Water && next == AmphibiousStage::AirBack) ||
              (stage == AmphibiousStage::AirBack && next == AmphibiousStage::Complete))) return false;
        s.stage = next;
        if (next == AmphibiousStage::Complete) { Increment(s.simulatorCompletions); Add(s.morale, 10); }
        return true;
    }
    constexpr bool CancelAmphibious(const FacilitySandbox& sim) {
        auto& s = Get(sim);
        if (s.stage == AmphibiousStage::Idle || s.stage == AmphibiousStage::Complete) return false;
        s.stage = AmphibiousStage::Idle; return true;
    }
    constexpr bool AmphibiousActive(const FacilitySandbox& sim) const {
        return Stage(sim) != AmphibiousStage::Idle && Stage(sim) != AmphibiousStage::Complete;
    }
    constexpr bool Valid(const FacilitySandbox& sim) const {
        for (std::size_t i = 0; i < states.size(); ++i) {
            const auto& s = states[i];
            if (!RoomAvailable(FictionalFacilities[i].kind, s.room) || s.energy < 0 || s.energy > 100 ||
                s.wellbeing < 0 || s.wellbeing > 100 || s.morale < 0 || s.morale > 100) return false;
        }
        int inside = 0;
        for (std::size_t i = 0; i < FacilityRoomNames.size(); ++i)
            inside += Occupancy(sim, static_cast<FacilityRoom>(i));
        return inside + sim.Airborne() == sim.CrewCount();
    }
private:
    constexpr const State& Get(const FacilitySandbox& sim) const { return states[sim.SelectedIndex()]; }
    constexpr State& Get(const FacilitySandbox& sim) { return states[sim.SelectedIndex()]; }
    static constexpr void Add(int& value, int amount) { value = value + amount > 100 ? 100 : value + amount; }
    static constexpr void Increment(int& value) { if (value < 1000000) ++value; }
    std::array<State, FictionalFacilities.size()> states{};
};
// Abstract symbol matching for fictional control reward; no physical access model.
constexpr ArcadeSymbol ExpectedArcadeSymbol(const FacilitySandbox& sim) {
    return static_cast<ArcadeSymbol>((sim.SelectedIndex() + static_cast<std::size_t>(sim.Score()) * 2u) % 3u);
}
constexpr bool SubmitArcadeSymbol(FacilitySandbox& sim, ArcadeSymbol symbol) {
    return sim.Activity() == FacilityActivity::CaptureChallenge &&
        symbol == ExpectedArcadeSymbol(sim) && sim.AwardChallengePoint();
}
} // namespace livingworld
