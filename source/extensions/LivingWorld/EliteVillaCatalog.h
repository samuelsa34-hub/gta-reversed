#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <algorithm>

namespace livingworld::elite {
enum class Faction : unsigned { Mafia, Celebrity, Executive };
struct Villa {
    const char* name;
    const char* owner;
    Faction faction;
    const char* profession;
    const char* district;
    const char* architecture;
    unsigned floors, bedrooms, bathrooms, garageSlots, luxury, security;
    unsigned guards, domestic, chauffeurs, maxGuests;
    const char* rooms;
    const char* fleet;
    const char* equipment;
    const char* mission;
    unsigned eventStart, eventEnd;
    const char* event;
};
inline constexpr std::array<Villa,9> Villas{{
    {"Casa Moretti","Salvatore Moretti",Faction::Mafia,"Family patriarch","Mulholland, Los Santos","Mediterranean limestone courtyard",3,6,7,8,5,5,8,5,2,16,
     "Reception; library; dining hall; kitchen; six suites; wine cellar; meeting room; safe room; gym; pool; courtyard; garage",
     "Stafford; Admiral; Huntley; Sentinel; PCJ-600","Marble fireplace; wine racks; meeting table; safe; cameras; dog",
     "Family meeting and rival-faction defence scenario",19,23,"Family dinner"},
    {"Neon Palms","Rafael Cortez",Faction::Mafia,"Nightlife syndicate boss","Paradiso, San Fierro","Tropical modern glass and neon",2,5,6,10,5,4,6,4,1,24,
     "Lounge; bar; DJ room; kitchen; guest suites; cinema; party terrace; infinity pool; office; garage",
     "Infernus; Cheetah; Turismo; Patriot; NRG-500","DJ equipment; speakers; bar; loungers; pool; cat",
     "Private party protection and fictional rivalry event",21,3,"Private party"},
    {"Blackwood Retreat","Nikolai Volkov",Faction::Mafia,"Private syndicate leader","Vinewood hills, Los Santos","Secluded stone and timber manor",3,7,8,8,5,5,10,6,2,12,
     "Library; formal lounge; kitchen; suites; meeting room; gym; secure study; garden; helipad; garage",
     "Huntley; Stafford; Patriot; Maverick","Fireplace; library shelves; secure cabinets; dog; helipad marker",
     "Private audience and estate defence scenario",18,22,"Private audience"},
    {"Gold Record Estate","Malik Saint",Faction::Celebrity,"Recording artist","Richman, Los Santos","Contemporary resort with recording wing",3,6,7,12,5,3,4,6,2,24,
     "Recording studio; sound booth; lounge; kitchen; cinema; gaming room; gym; basketball court; suites; pool; garage",
     "Bullet; Infernus; Super GT; Stretch; Huntley","Microphone; mixing desk; speakers; console; basketball; dog",
     "Studio session, guest party and VIP escort",16,1,"Recording and reception"},
    {"La Belle Vue","Elena Rossi",Faction::Celebrity,"Film actress","Vinewood, Los Santos","Hollywood Regency with panoramic terrace",2,5,6,6,5,3,3,5,1,16,
     "Reception; dressing room; makeup room; cinema; art gallery; spa; kitchen; guest suites; terrace; pool",
     "Windsor; Euros; Super GT; Huntley","Vanity mirror; paintings; projector; spa furniture; cat",
     "Film premiere reception and artwork exhibition",17,23,"Film reception"},
    {"Cloud Nine House","Jordan Blake",Faction::Celebrity,"Media creator","Santa Maria Beach, Los Santos","Coastal white contemporary rooftop villa",3,4,5,6,4,2,2,3,1,20,
     "Video studio; gaming room; editing office; kitchen; guest suites; rooftop terrace; gym; pool; garage",
     "Jester; Sultan; Banshee; FCR-900","Cameras; computers; console; display screens; lighting; cat",
     "Content production and fan event",14,22,"Creator event"},
    {"Apex Residence","Marcus Vale",Faction::Executive,"Technology CEO","Calton Heights, San Fierro","Minimalist concrete and glass smart home",3,5,7,8,5,4,6,4,2,12,
     "Smart lounge; boardroom; home office; server room; kitchen; suites; gym; cinema; pool; garage",
     "Elegant; Sultan; Huntley; Stafford","Servers; workstation; meeting table; smart switches; cameras",
     "Board meeting and fictional technology demo",9,18,"Executive meeting"},
    {"The Meridian","Victor Lang",Faction::Executive,"Investment firm founder","Prickle Pine, Las Venturas","Quiet luxury marble and dark walnut",2,6,7,8,5,4,5,5,2,14,
     "Trading office; library; art gallery; wine cellar; dining hall; suites; gym; pool; secure study; garage",
     "Stafford; Stretch; Admiral; Super GT","Trading screens; books; art; wine racks; safe; dog",
     "Investor dinner and confidential briefing",18,22,"Investor dinner"},
    {"Ironcrest Manor","Amara Bennett",Faction::Executive,"Industrial group CEO","Whitewood Estates, Las Venturas","Grand modern-classical landscaped estate",3,8,9,12,5,4,7,8,3,18,
     "Grand hall; boardroom; kitchen; suites; service wing; workshop; cinema; gym; tennis court; pool; helipad; garage",
     "Stafford; Huntley; Stretch; Burrito; Maverick","Workshop tools; service equipment; garden furniture; cameras; dogs",
     "Corporate reception and logistics assignment",10,17,"Corporate reception"}
}};
constexpr const char* FactionName(Faction f) {
    switch(f) { case Faction::Mafia:return "Mafia"; case Faction::Celebrity:return "Celebrity"; case Faction::Executive:return "Executive"; }
    return "Unknown";
}
// Catalog indices are stable save IDs. District strings are proposals, not mapped coordinates.
struct Record {
    bool surveyed{};
    std::array<float,3> entrance{};
    unsigned area{};
    int reputation{};
    unsigned visits{};
};
inline bool FinitePoint(const std::array<float,3>& p) {
    for(float v:p) if(!std::isfinite(v)||std::fabs(v)>20000.f) return false;
    return true;
}
inline float Distance2D(const std::array<float,3>& a,const std::array<float,3>& b) {
    const float x=a[0]-b[0],y=a[1]-b[1]; return x*x+y*y;
}
constexpr bool EventActive(const Villa& v,unsigned hour) {
    if(hour>=24) return false;
    return v.eventStart<v.eventEnd ? hour>=v.eventStart&&hour<v.eventEnd :
        hour>=v.eventStart||hour<v.eventEnd;
}
enum class Access { Unmapped, NotLocal, Closed, InviteOnly, Guest };
class District {
public:
    using Records=std::array<Record,Villas.size()>;
    const Records& All() const { return records_; }
    bool Survey(std::size_t id,std::array<float,3> p,unsigned area) {
        if(id>=records_.size()||area>255||!FinitePoint(p)) return false;
        for(std::size_t j=0;j<records_.size();++j)
            if(j!=id&&records_[j].surveyed&&records_[j].area==area&&
                Distance2D(p,records_[j].entrance)<100.f&&std::fabs(p[2]-records_[j].entrance[2])<5.f) return false;
        // Never silently move a registered estate or lose its progress.
        auto& v=records_[id];
        if(v.surveyed) return false;
        v.surveyed=true;v.entrance=p;v.area=area;return true;
    }
    Access Query(std::size_t id,const std::array<float,3>& p,unsigned area,unsigned hour,bool safe) const {
        if(id>=records_.size()||!records_[id].surveyed) return Access::Unmapped;
        const auto& v=records_[id];
        if(!safe||!FinitePoint(p)||area!=v.area||Distance2D(p,v.entrance)>25.f||
            std::fabs(p[2]-v.entrance[2])>2.f) return Access::NotLocal;
        if(!EventActive(Villas[id],hour)) return Access::Closed;
        const int threshold=Villas[id].security>=4?20:0;
        return v.reputation>=threshold?Access::Guest:Access::InviteOnly;
    }
    bool Meet(std::size_t id,const std::array<float,3>& p,unsigned area,unsigned hour,bool safe) {
        const auto access=Query(id,p,area,hour,safe);
        if(access!=Access::Guest&&access!=Access::InviteOnly) return false;
        auto& v=records_[id];
        if(v.reputation>=100) return false;
        v.reputation=std::min(100,v.reputation+5);return true;
    }
    bool Visit(std::size_t id,const std::array<float,3>& p,unsigned area,unsigned hour,bool safe) {
        if(Query(id,p,area,hour,safe)!=Access::Guest||records_[id].visits>=100000) return false;
        ++records_[id].visits;return true;
    }
    bool Restore(const Records& input) {
        District candidate;
        for(std::size_t i=0;i<input.size();++i) {
            const auto& x=input[i];
            if(x.reputation<0||x.reputation>100||x.visits>100000||x.area>255||!FinitePoint(x.entrance)) return false;
            if(!x.surveyed) {
                if(x.reputation||x.visits||x.area||x.entrance!=std::array<float,3>{}) return false;
            } else {
                if(!candidate.Survey(i,x.entrance,x.area)) return false;
                candidate.records_[i]=x;
            }
        }
        records_=candidate.records_;return true;
    }
private:
    Records records_{};
};
} // namespace livingworld::elite
