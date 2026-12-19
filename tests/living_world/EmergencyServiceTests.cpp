#include "EmergencyServicePolicy.h"
#include <cstdlib>
using namespace livingworld::emergency;
int main() {
 if(Fleet.size()!=32 || Count(Unit::Showcase)!=5 || Count(Unit::Air)!=2) return EXIT_FAILURE;
 Dispatch d;
 if(d.Assign(0)||!d.Assign(1)||d.Assign(2)||d.Arrive(2)||!d.Arrive(1)||!d.Release()||!d.Reset()||d.incident) return EXIT_FAILURE;
 if(Compatible(Service::Police,Unit::Showcase)||!Compatible(Service::Police,Unit::Patrol)||!Compatible(Service::Medical,Unit::Medical)||Compatible(Service::Fire,Unit::Air)) return EXIT_FAILURE;
 return EXIT_SUCCESS;
}
