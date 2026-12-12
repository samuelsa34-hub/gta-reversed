#include "FacilityInterior.h"
#include <initializer_list>
using namespace livingworld;
constexpr bool ExerciseInterior() {
    FacilitySandbox sim;
    FacilityInterior rooms;
    if (!rooms.Valid(sim) || rooms.Visit(sim, FacilityRoom::FlightDeck) ||
        rooms.Act(sim, InteriorAction::Eat) || !rooms.Visit(sim, FacilityRoom::Canteen) ||
        !rooms.Act(sim, InteriorAction::Eat) || rooms.Energy(sim) != 92) return false;
    if (!rooms.Visit(sim, FacilityRoom::Workshop) || !rooms.Act(sim, InteriorAction::Inspect) ||
        rooms.Inspections(sim) != 1 || !rooms.Act(sim, InteriorAction::Talk)) return false;
    if (!rooms.Visit(sim, FacilityRoom::Simulator) || !rooms.BeginAmphibious(sim) ||
        rooms.Visit(sim, FacilityRoom::Lounge) || rooms.AdvanceAmphibious(sim, AmphibiousStage::Water)) return false;
    for (auto next : {AmphibiousStage::AirOut, AmphibiousStage::Water, AmphibiousStage::AirBack, AmphibiousStage::Complete})
        if (!rooms.AdvanceAmphibious(sim, next)) return false;
    if (rooms.SimulatorCompletions(sim) != 1 || rooms.AmphibiousActive(sim)) return false;
    if (!sim.Select(3) || !rooms.Visit(sim, FacilityRoom::FlightDeck) || !rooms.Valid(sim) ||
        rooms.Occupancy(sim, FacilityRoom::FlightDeck) != sim.Crew().deckCrew) return false;
    if (!sim.ToggleShift() || !rooms.Valid(sim) || !sim.StartTraining() || !sim.Launch() || !rooms.Valid(sim)) return false;
    if (!sim.Recover() || !sim.Cancel() || !sim.StartChallenge()) return false;
    const auto wrong = static_cast<ArcadeSymbol>((static_cast<int>(ExpectedArcadeSymbol(sim)) + 1) % 3);
    if (SubmitArcadeSymbol(sim, wrong) || sim.Score() != 0) return false;
    for (int i=0;i<5;++i) if (!SubmitArcadeSymbol(sim, ExpectedArcadeSymbol(sim))) return false;
    if (!sim.Controlled() || SubmitArcadeSymbol(sim, ExpectedArcadeSymbol(sim))) return false;
    if (!sim.Select(0) || rooms.Room(sim) != FacilityRoom::Simulator || rooms.Inspections(sim) != 1 ||
        rooms.SimulatorCompletions(sim) != 1 || sim.Controlled()) return false;
    if (!sim.StartChallenge() || !sim.Cancel()) return false;
    return rooms.Valid(sim);
}
static_assert(ExerciseInterior());
int main() { return ExerciseInterior() ? 0 : 1; }
