#include "PoliceStationPolicy.h"
#include <cstdlib>
using namespace livingworld::station;
int main(){
 Session s;
 if(s.SetCostume(true)||s.Start(Mission::None)||!s.Start(Mission::RescueAlly)||s.Start(Mission::RetrieveProp)||!s.SetCostume(true)||s.StoryEvent(Mission::RetrieveProp,true)||!s.StoryEvent(Mission::RescueAlly,true)||s.score!=100||s.StoryEvent(Mission::RescueAlly,true))return EXIT_FAILURE;
 s.Reset();
 if(s.costume||s.phase!=Phase::Idle||!s.Start(Mission::RivalEncounter)||!s.StoryEvent(Mission::RivalEncounter,false)||s.phase!=Phase::Failed)return EXIT_FAILURE;
 return EXIT_SUCCESS;
}
