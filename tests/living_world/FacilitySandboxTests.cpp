#include "FacilitySandbox.h"
using namespace livingworld;
constexpr bool Exercise() {
    FacilitySandbox sim;
    if (!sim.Valid() || sim.StartChallenge() || !sim.StartTraining()) return false;
    if (!sim.Launch() || sim.Cancel() || sim.Select(3) || !sim.Recover()) return false;
    for (int i=0;i<2;++i) if (!sim.Launch() || !sim.Recover()) return false;
    if (sim.Activity()!=FacilityActivity::Completed || !sim.Valid()) return false;
    if (!sim.Select(3) || !sim.StartChallenge() || sim.Launch()) return false;
    for (int i=0;i<5;++i) if (!sim.AwardChallengePoint()) return false;
    if (!sim.Controlled() || sim.AwardChallengePoint() || sim.StartChallenge()) return false;
    const auto day=sim.Crew().Total();
    sim.ToggleShift();
    if (sim.Crew().Total()>=day || !sim.Valid()) return false;
    if (!sim.Select(1) || sim.Controlled() || sim.Recover()) return false;
    return sim.Valid();
}
static_assert(Exercise());
int main() { return Exercise() ? 0 : 1; }
