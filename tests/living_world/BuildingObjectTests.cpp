#include "BuildingObjectState.h"
using namespace livingworld::objects;
constexpr bool Check(){
 Registry<2> r;
 if(!r.Add(1,1,Kind::Door)||r.Add(1,1,Kind::Chair)||!r.Add(2,1,Kind::Cabinet)||r.Add(3,1,Kind::Bin))return false;
 auto* d=r.Find(1,1);auto* c=r.Find(2,1);
 return d&&c&&d->Apply(Action::Open)&&!d->Apply(Action::Open)&&!d->Apply(Action::Deposit)&&!c->Apply(Action::Deposit)&&c->Apply(Action::Open)&&c->Apply(Action::Deposit)&&c->Apply(Action::Retrieve)&&!c->Apply(Action::Retrieve)&&d->Apply(Action::Close);
}
static_assert(Check());
int main(){return Check()?0:1;}
