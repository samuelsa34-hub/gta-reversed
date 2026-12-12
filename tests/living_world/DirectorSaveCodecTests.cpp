#include "DirectorSaveCodec.h"
#include <nlohmann/json.hpp>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    using J = nlohmann::json;
    using Codec = DirectorSaveCodec<J>;
    DirectorSaveData d;
    d.contacts={{1,"Guard",SocialRole::Friend,80,{}}};
    d.nextContactId=2;
    d.center=HeadquartersPosition{0,0,0,0};
    d.staff={{1,StaffRole::Bodyguard,22,6,{0,0,0,0},StaffPoint{10,0,0,0},300}};
    d.household=10;
    auto encoded=Codec::Encode(d);
    CHECK(Codec::Encode(Codec::Decode(J::parse(encoded.dump())))==encoded);
    encoded["open"]=true;
    CHECK(Codec::Decode(encoded).household==10);
    auto rejects=[](const J& j) {
        try { (void)Codec::Decode(j); }
        catch (const std::exception&) { return true; }
        return false;
    };
    auto bad=encoded;
    bad["version"]=2; CHECK(rejects(bad));
    bad=encoded; bad["household"]=-1; CHECK(rejects(bad));
    bad=encoded; bad["household"]=2.5; CHECK(rejects(bad));
    bad=encoded; bad["economy"]["nextId"]=4294967296ull; CHECK(rejects(bad));
    bad=encoded; bad["staff"][0]["role"]=256; CHECK(rejects(bad));
    bad=encoded; bad["staff"][0]["post"][0]="invalid"; CHECK(rejects(bad));
    bad=encoded; bad["staff"][0]["extra"]=1; CHECK(rejects(bad));
    bad=encoded; bad["economy"]["journal"].erase(0); CHECK(rejects(bad));
    bad=encoded; bad["extra"]=1; CHECK(rejects(bad));
    bad=encoded; bad["open"]=1; CHECK(rejects(bad));
    bad=encoded; bad.erase("contacts"); CHECK(rejects(bad));
    return 0;
}
