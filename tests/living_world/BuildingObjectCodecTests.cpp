#include "BuildingObjectCodec.h"
using namespace livingworld::objects;
int main(){
 Registry<2> a{},b{};
 if(!a.Add(1,1,Kind::Door)||!a.Find(1,1)->Apply(Action::Open))return 1;
 if(!Decode(Encode(a),b)||!b.Find(1,1)||!b.Find(1,1)->open)return 2;
 if(Decode("LWOBJECTS 1\n1 1 0 0 0 0 0\n1 1 0 0 0 0 0\nEND\n",b))return 3;
 if(!b.Find(1,1)->open)return 4;
 if(Decode("LWOBJECTS 1\n",b))return 5;
 if(Decode("LWOBJECTS 1\n1 2 0 0 1 0 0\nEND\n",b))return 6;
 return 0;
}
