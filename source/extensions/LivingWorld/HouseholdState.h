#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <cmath>

namespace livingworld {
namespace household {
enum Capability : unsigned { Open=1, Power=2, Fragile=4, Wash=8, Store=16, Consume=32, Pet=64, Service=128, Activity=256, Lock=512 };
struct Spec { const char* room; const char* name; unsigned caps; };
// Stable append-only IDs; never reorder the catalog without a save migration.
inline constexpr Spec Catalog[] = {
    {"Living room", "Sofa", Activity},
    {"Living room", "Armchair", Activity},
    {"Living room", "Television", Power},
    {"Living room", "Console", Power},
    {"Living room", "Speakers", Power},
    {"Living room", "Coffee table", Store},
    {"Living room", "Bookshelf", Store},
    {"Living room", "Curtains", Open},
    {"Living room", "Lamp", Power},
    {"Living room", "Vase", Fragile},
    {"Living room", "Picture frame", Fragile},
    {"Living room", "Window / glass", Open|Fragile},
    {"Kitchen", "Refrigerator", Open|Store},
    {"Kitchen", "Freezer", Open|Store},
    {"Kitchen", "Oven", Open|Power},
    {"Kitchen", "Microwave", Open|Power},
    {"Kitchen", "Coffee machine", Power|Service},
    {"Kitchen", "Dishwasher", Open|Power|Service},
    {"Kitchen", "Cupboard", Open|Store},
    {"Kitchen", "Drawer", Open|Store},
    {"Kitchen", "Sink", Service},
    {"Kitchen", "Plate", Fragile|Wash},
    {"Kitchen", "Glass", Fragile|Wash},
    {"Kitchen", "Cup", Fragile|Wash},
    {"Kitchen", "Bowl", Fragile|Wash},
    {"Kitchen", "Cutlery", Wash},
    {"Kitchen", "Pan", Wash},
    {"Kitchen", "Bottle", Fragile|Consume},
    {"Kitchen", "Food", Consume},
    {"Dining", "Dining chair", Activity},
    {"Dining", "Dining table", Service},
    {"Bedroom", "Bed", Activity},
    {"Bedroom", "Wardrobe", Open|Store},
    {"Bedroom", "Safe", Open|Store|Lock},
    {"Bedroom", "Alarm clock", Power},
    {"Bathroom", "Shower", Service},
    {"Bathroom", "Bath", Service},
    {"Bathroom", "Mirror", Fragile},
    {"Bathroom", "Towel", Wash},
    {"Bathroom", "Medicine cabinet", Open|Store},
    {"Bathroom", "Toilet", Service},
    {"Office", "Computer", Power},
    {"Office", "Desk", Store},
    {"Office", "Document drawer", Open|Store|Lock},
    {"Office", "Telephone", Activity},
    {"Cinema", "Projector", Power},
    {"Cinema", "Cinema seat", Activity},
    {"Gym", "Treadmill", Power|Activity},
    {"Gym", "Dumbbells", Activity},
    {"Gym", "Exercise bike", Activity},
    {"Garage", "Garage door", Open|Lock|Power},
    {"Garage", "Toolbox", Open|Store},
    {"Garage", "Work bench", Service},
    {"Garage", "Vehicle cleaning kit", Service},
    {"Garden", "Gate", Open|Lock|Power},
    {"Garden", "Barbecue", Power|Service},
    {"Garden", "Pool", Service|Activity},
    {"Garden", "Lounger", Activity},
    {"Garden", "Parasol", Open},
    {"Garden", "Ball", Activity},
    {"Garden", "Plant", Service},
    {"Garden", "Fountain", Power},
    {"Security", "Entry door", Open|Lock},
    {"Security", "Alarm", Power},
    {"Security", "Camera", Power},
    {"Pets", "Dog", Pet},
    {"Pets", "Cat", Pet},
    {"Pets", "Pet bed", Activity},
    {"Pets", "Food bowl", Wash|Store},
    {"Pets", "Water bowl", Wash|Store},
    {"Pets", "Pet toy", Activity},
    {"Utility", "Washing machine", Open|Power|Service},
    {"Utility", "Cleaning supplies", Store},
    {"Utility", "Air conditioner", Power},
    {"Utility", "Light switch", Power},
    {"Utility", "Trash bin", Open|Store|Service},
    {"Utility", "Storage box", Open|Store},
    {"Utility", "Smoke detector", Power},
};
inline constexpr unsigned CatalogSize = sizeof(Catalog)/sizeof(Catalog[0]);
enum class Action { OpenClose, TogglePower, Damage, Repair, Use, Clean, Deposit, Withdraw, ConsumeOne, Refill, Feed, Play, Rest, ToggleLock };
inline constexpr const char* ActionNames[] = {"Open / close","Power on / off","Simulate damage","Repair","Use / activity","Clean / wash","Deposit one","Withdraw one","Consume one","Refill","Feed pet","Play / pet","Rest pet","Lock / unlock"};
inline constexpr unsigned ActionCount = sizeof(ActionNames)/sizeof(ActionNames[0]);
struct Item {
    unsigned id{}, kind{}, station{}, area{};
    int condition{100}, cleanliness{100}, stock{}, hunger{}, mood{100}, energy{100};
    bool opened{}, powered{}, locked{};
};
inline bool Has(const Item& x, unsigned cap) { return x.kind < CatalogSize && (Catalog[x.kind].caps & cap) != 0; }
inline bool Valid(const Item& x) {
    if (!x.id || x.id>100000 || x.kind>=CatalogSize || !x.station || x.station>10000 || x.area>255) return false;
    const auto bounded=[](int n){return n>=0 && n<=100;};
    if (!bounded(x.condition)||!bounded(x.cleanliness)||!bounded(x.stock)||!bounded(x.hunger)||!bounded(x.mood)||!bounded(x.energy)) return false;
    if ((x.opened&&!Has(x,Open))||(x.powered&&!Has(x,Power))||(x.locked&&!Has(x,Lock))||(x.locked&&x.opened)) return false;
    if (!Has(x,Store|Consume)&&x.stock!=0) return false;
    if (!Has(x,Pet)&&(x.hunger!=0||x.mood!=100||x.energy!=100)) return false;
    return x.condition!=0 || (!x.opened&&!x.powered);
}
inline bool Local(bool alive,bool onFoot,bool mission,int area,const Item& x,float d2,float dz) {
    return alive&&onFoot&&!mission&&area>=0&&static_cast<unsigned>(area)==x.area&&
        std::isfinite(d2)&&std::isfinite(dz)&&d2>=0.f&&d2<=9.f&&std::fabs(dz)<=2.f;
}
class State {
public:
    static constexpr unsigned Limit=256;
    const std::vector<Item>& Items() const { return items_; }
    unsigned NextId() const { return next_; }
    void Clear() { items_.clear(); next_=1; }
    const Item* Find(unsigned id) const { for(const auto& x:items_) if(x.id==id) return &x; return nullptr; }
    unsigned Add(unsigned kind,unsigned station,unsigned area) {
        Item x{}; x.id=next_; x.kind=kind; x.station=station; x.area=area;
        if(items_.size()>=Limit||!Valid(x)) return 0;
        if(Has(x,Consume)) x.stock=10;
        items_.push_back(x); return next_++;
    }
    bool Restore(const std::vector<Item>& xs,unsigned next) {
        if(xs.size()>Limit||!next||next>100001) return false;
        for(std::size_t i=0;i<xs.size();++i) {
            if(!Valid(xs[i])||xs[i].id>=next) return false;
            for(std::size_t j=0;j<i;++j) if(xs[i].id==xs[j].id) return false;
        }
        items_=xs; next_=next; return true;
    }
    bool Remove(unsigned id) {
        const auto it=std::find_if(items_.begin(),items_.end(),[id](const Item& x){return x.id==id;});
        if(it==items_.end()) return false;
        items_.erase(it); return true;
    }
    bool Apply(unsigned id,Action a) {
        for(auto& x:items_) if(x.id==id) {
            if(x.condition==0&&a!=Action::Repair) return false;
            switch(a) {
            case Action::OpenClose: if(!Has(x,Open)||x.locked) return false; x.opened=!x.opened; break;
            case Action::TogglePower: if(!Has(x,Power)) return false; x.powered=!x.powered; break;
            case Action::Damage: if(!Has(x,Fragile)) return false; x.condition=0; x.opened=false; x.powered=false; break;
            case Action::Repair: if(!Has(x,Fragile)||x.condition==100) return false; x.condition=100; break;
            case Action::Use: if(!Has(x,Activity|Wash|Service)) return false; x.cleanliness=std::max(0,x.cleanliness-10); break;
            case Action::Clean: if(Has(x,Pet)||x.cleanliness==100) return false; x.cleanliness=100; break;
            case Action::Deposit: if(!Has(x,Store)||x.locked||(Has(x,Open)&&!x.opened)||x.stock==100) return false; ++x.stock; break;
            case Action::Withdraw: if(!Has(x,Store)||x.locked||(Has(x,Open)&&!x.opened)||x.stock==0) return false; --x.stock; break;
            case Action::ConsumeOne: if(!Has(x,Consume)||x.stock==0) return false; --x.stock; break;
            case Action::Refill: if(!Has(x,Consume)||x.stock==100) return false; x.stock=100; break;
            case Action::Feed: if(!Has(x,Pet)||x.hunger==0) return false; x.hunger=std::max(0,x.hunger-35); break;
            case Action::Play: if(!Has(x,Pet)||x.energy<10) return false; x.mood=std::min(100,x.mood+15); x.energy-=10; break;
            case Action::Rest: if(!Has(x,Pet)||x.energy==100) return false; x.energy=std::min(100,x.energy+25); break;
            case Action::ToggleLock: if(!Has(x,Lock)||x.opened) return false; x.locked=!x.locked; break;
            default: return false;
            }
            return true;
        }
        return false;
    }
    // Explicit simulation step; no offline time or real game-clock claims.
    void AdvanceHour() {
        for(auto& x:items_) if(Has(x,Pet)) {
            x.hunger=std::min(100,x.hunger+10);
            x.energy=std::max(0,x.energy-5);
            if(x.hunger>=70) x.mood=std::max(0,x.mood-5);
        }
    }
private:
    std::vector<Item> items_;
    unsigned next_{1};
};
} // namespace household
} // namespace livingworld
