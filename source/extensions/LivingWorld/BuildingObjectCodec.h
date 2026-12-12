#pragma once
#include "BuildingObjectState.h"
#include <sstream>
#include <string>
namespace livingworld::objects {
template<unsigned N> std::string Encode(const Registry<N>& r){
 std::ostringstream out;
 out<<"LWOBJECTS 1\n";
 for(const auto& e:r.entries)if(e.building)
  out<<e.building<<' '<<e.object<<' '<<static_cast<unsigned>(e.state.kind)<<' '<<e.state.open<<' '<<e.state.active<<' '<<e.state.occupied<<' '<<e.state.contents<<'\n';
 out<<"END\n";return out.str();
}
template<unsigned N> bool Decode(const std::string& data,Registry<N>& dest){
 if(data.size()>128u+N*128u)return false;
 std::istringstream in(data);std::string magic,line;unsigned version{};
 if(!std::getline(in,line)||line!="LWOBJECTS 1")return false;
 Registry<N> next{};
 while(std::getline(in,line)){
  if(line=="END"){in>>std::ws;if(!in.eof())return false;dest=next;return true;}
  std::istringstream row(line);unsigned b,id,k,o,a,s,c;
  if(!(row>>b>>id>>k>>o>>a>>s>>c)||k>6||o>1||a>1||s>1||c>16)return false;
  row>>std::ws;if(!row.eof())return false;
  auto kind=static_cast<Kind>(k);
  if((o&&k>2)||(a&&k!=3&&k!=4)||(s&&k!=5)||(c&&k!=2&&k!=6))return false;
  if(!next.Add(b,id,kind))return false;
  *next.Find(b,id)=Object{kind,o!=0,a!=0,s!=0,c};
 }
 return false;
}
}
