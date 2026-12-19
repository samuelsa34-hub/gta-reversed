#include "FacilitySandbox.h"
using namespace livingworld;
constexpr bool Exercise() {
    FacilitySandbox sim;
    if (!sim.Valid() || !sim.StartChallenge() || !sim.Cancel() || !sim.StartTraining()) return false;
    if (!sim.Launch() || sim.Cancel() || sim.Select(3) || sim.ToggleShift()) return false;
    if (sim.CrewAt(0).duty != CrewDuty::Flight || !sim.Recover()) return false;
    for (int i=0;i<2;++i) if (!sim.Launch() || !sim.Recover()) return false;
    if (sim.Activity()!=FacilityActivity::Completed || !sim.Valid()) return false;
    if (!sim.Select(3) || !sim.StartChallenge() || sim.Launch()) return false;
    for (int i=0;i<5;++i) if (!sim.AwardChallengePoint()) return false;
    if (!sim.Controlled() || sim.AwardChallengePoint() || sim.StartChallenge()) return false;
    const auto day=sim.Crew().Total();
    if (!sim.ToggleShift() || sim.Crew().Total()>=day || !sim.Valid()) return false;
    int working=0;
    for (int i=0;i<sim.CrewCount();++i) if (sim.CrewAt(i).duty!=CrewDuty::Rest) ++working;
    if (working!=sim.Crew().Total() || sim.CrewAt(-1).id!=0 || sim.CrewAt(sim.CrewCount()).id!=0) return false;
    if (!sim.Select(1) || sim.Controlled() || sim.Recover()) return false;
    if (!sim.Select(3) || !sim.Controlled() || !sim.Night()) return false;
    if (!sim.Select(5) || sim.Controlled() || !sim.StartTraining()) return false;
    while (sim.Launch()) {}
    if (!sim.Valid() || sim.Parked()!=0 || sim.Airborne()!=6) return false;
    while (sim.Recover()) {}
    return sim.Activity()==FacilityActivity::Completed && sim.Valid();
}
static_assert(Exercise());
int main() { return Exercise() ? 0 : 1; }
