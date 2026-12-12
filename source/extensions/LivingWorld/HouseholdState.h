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
    {"Kitchen", "Prepared meal", Consume},
    {"Pets", "Pet food", Consume},
    {"Utility", "Detergent", Consume},
    {"Utility", "Repair kit", Consume},
    {"Kitchen", "Drinking water", Consume},
    {"Living room", "Remote control", Activity},
};
inline constexpr unsigned CatalogSize = sizeof(Catalog)/sizeof(Catalog[0]);
// Catalog IDs are save-format identifiers. Appended entries never shift earlier IDs.
inline constexpr unsigned OvenKind=14, MicrowaveKind=15, IngredientsKind=28,
    BarbecueKind=55, WindowKind=11, EntryDoorKind=62, MealKind=78,
    PetFoodKind=79, DetergentKind=80, RepairKitKind=81;
static_assert(CatalogSize >= 84);
enum class Action { OpenClose, TogglePower, Damage, Repair, Use, Clean, Deposit, Withdraw, ConsumeOne, Refill, Feed, Play, Rest, ToggleLock };
inline constexpr const char* ActionNames[] = {"Open / close","Power on / off","Simulate damage","Repair","Use / activity","Clean / wash","Deposit one","Withdraw one","Consume one","Refill","Feed pet","Play / pet","Rest pet","Lock / unlock"};
inline constexpr unsigned ActionCount = sizeof(ActionNames)/sizeof(ActionNames[0]);
struct Item {
    unsigned id{}, kind{}, station{}, area{};
    int condition{100}, cleanliness{100}, stock{}, hunger{}, mood{100}, energy{100};
    bool opened{}, powered{}, locked{};
    int channel{}, volume{50};
};
inline bool Has(const Item& x, unsigned cap) { return x.kind < CatalogSize && (Catalog[x.kind].caps & cap) != 0; }
inline bool IsMedia(const Item& x) { return x.kind==2u||x.kind==3u||x.kind==4u||x.kind==41u||x.kind==45u; }
inline bool Valid(const Item& x) {
    if (!x.id || x.id>100000 || x.kind>=CatalogSize || !x.station || x.station>10000 || x.area>255) return false;
    const auto bounded=[](int n){return n>=0 && n<=100;};
    if (!bounded(x.condition)||!bounded(x.cleanliness)||!bounded(x.stock)||!bounded(x.hunger)||!bounded(x.mood)||!bounded(x.energy)) return false;
    if ((x.opened&&!Has(x,Open))||(x.powered&&!Has(x,Power))||(x.locked&&!Has(x,Lock))||(x.locked&&x.opened)) return false;
    if (!Has(x,Store|Consume)&&x.stock!=0) return false;
    if (!Has(x,Pet)&&(x.hunger!=0||x.mood!=100||x.energy!=100)) return false;
    if(x.channel<0||x.channel>15||!bounded(x.volume)||(!IsMedia(x)&&(x.channel!=0||x.volume!=50))) return false;
    return x.condition!=0 || (!x.opened&&!x.powered);
}
inline bool Local(bool alive,bool onFoot,bool mission,int area,const Item& x,float d2,float dz) {
    return alive&&onFoot&&!mission&&area>=0&&static_cast<unsigned>(area)==x.area&&
        std::isfinite(d2)&&std::isfinite(dz)&&d2>=0.f&&d2<=9.f&&std::fabs(dz)<=2.f;
}
// Advance at most one hour per observed game-clock sample, never catch up after
// loading, fast-forward, teleport or absence. Samples are minutes within a day.
class LocalClock {
public:
    void Reset() { last_=-1; accrued_=0; }
    bool Observe(int minute,bool active) {
        if(!active||minute<0||minute>=1440) { Reset(); return false; }
        if(last_<0) { last_=minute; return false; }
        const int delta=(minute-last_+1440)%1440;
        last_=minute;
        if(delta>5) { accrued_=0; return false; }
        accrued_+=delta;
        if(accrued_<60) return false;
        accrued_-=60; return true;
    }
private:
    int last_{-1}, accrued_{};
};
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
        if(Has(x,Consume) && kind!=MealKind) x.stock=10;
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
    // Cross-object actions are atomic. Stock is household-local, not GTA inventory.
    bool Transfer(unsigned from,unsigned to,unsigned count) {
        if(!count||count>100||from==to) return false;
        auto* a=Mutable(from); auto* b=Mutable(to);
        if(!a||!b||a->area!=b->area||a->condition==0||b->condition==0||
           !Has(*a,Store|Consume)||!Has(*b,Store|Consume)||
           a->locked||b->locked||(Has(*a,Open)&&!a->opened)||(Has(*b,Open)&&!b->opened)||
           a->stock<static_cast<int>(count)||b->stock>100-static_cast<int>(count)) return false;
        a->stock-=static_cast<int>(count); b->stock+=static_cast<int>(count); return true;
    }
    bool Cook(unsigned appliance,unsigned ingredients,unsigned meal) {
        auto* a=Mutable(appliance); auto* i=Mutable(ingredients); auto* m=Mutable(meal);
        if(!a||!i||!m||a->area!=i->area||i->area!=m->area||
           (a->kind!=OvenKind&&a->kind!=MicrowaveKind&&a->kind!=BarbecueKind)||!a->powered||a->condition==0||
           (Has(*a,Open)&&a->opened)||i->kind!=IngredientsKind||m->kind!=MealKind||
           i->condition==0||m->condition==0||i->stock<2||m->stock>=100) return false;
        i->stock-=2; ++m->stock; a->cleanliness=std::max(0,a->cleanliness-10); return true;
    }
    bool FeedFromStock(unsigned pet,unsigned food) {
        auto* p=Mutable(pet); auto* f=Mutable(food);
        if(!p||!f||p->area!=f->area||!Has(*p,Pet)||p->hunger==0||
           f->kind!=PetFoodKind||f->stock==0||f->condition==0) return false;
        --f->stock; p->hunger=std::max(0,p->hunger-35); return true;
    }
    bool CleanWithSupply(unsigned item,unsigned supply) {
        auto* x=Mutable(item); auto* s=Mutable(supply);
        if(!x||!s||x==s||x->area!=s->area||x->condition==0||Has(*x,Pet)||
           x->cleanliness==100||s->kind!=DetergentKind||s->stock==0||s->condition==0) return false;
        --s->stock; x->cleanliness=100; return true;
    }
    bool RepairWithSupply(unsigned item,unsigned supply) {
        auto* x=Mutable(item); auto* s=Mutable(supply);
        if(!x||!s||x->area!=s->area||!Has(*x,Fragile)||x->condition==100||
           s->kind!=RepairKitKind||s->stock==0||s->condition==0) return false;
        --s->stock; x->condition=100; return true;
    }
    bool SetMedia(unsigned id,int channel,int volume) {
        auto* x=Mutable(id);
        if(!x||!IsMedia(*x)||!x->powered||x->condition==0||
           channel<0||channel>15||volume<0||volume>100) return false;
        x->channel=channel; x->volume=volume; return true;
    }
    // Observe native destruction without pretending a visual repair took place.
    bool ObserveBreak(unsigned id) {
        auto* x=Mutable(id);
        if(!x||!Has(*x,Fragile)) return false;
        x->condition=0; x->opened=false; x->powered=false; return true;
    }
    bool ObserveDoor(unsigned id,bool opened) {
        auto* x=Mutable(id);
        if(!x||!Has(*x,Open)||x->condition==0||(opened&&x->locked)) return false;
        x->opened=opened; return true;
    }
    enum class PetIntent { Rest, Eat, Play, Idle };
    static PetIntent Intent(const Item& p) {
        if(p.hunger>=65) return PetIntent::Eat;
        if(p.energy<=30) return PetIntent::Rest;
        if(p.mood<=65&&p.energy>=10) return PetIntent::Play;
        return PetIntent::Idle;
    }
    // Bounded virtual routines, no animal entity or pathfinding.
    void RoutineHour(bool autoPets,bool autoClean,int area=-1) {
        const auto local=[area](const Item& x){return area<0||x.area==static_cast<unsigned>(area);};
        for(auto& x:items_) if(Has(x,Pet)&&local(x)) AdvancePet(x);
        if(autoPets) for(auto& p:items_) if(Has(p,Pet)&&local(p)) {
            switch(Intent(p)) {
            case PetIntent::Eat:
                for(auto& f:items_) if(FeedFromStock(p.id,f.id)) break;
                break;
            case PetIntent::Rest: Apply(p.id,Action::Rest); break;
            case PetIntent::Play: Apply(p.id,Action::Play); break;
            case PetIntent::Idle: break;
            }
        }
        if(autoClean) for(auto& x:items_) if(local(x)&&x.cleanliness<=60) {
            for(auto& supply:items_) if(CleanWithSupply(x.id,supply.id)) return; // one job/hour
        }
    }
    // Explicit simulation step; no offline time or real game-clock claims.
    void AdvanceHour() {
        for(auto& x:items_) if(Has(x,Pet)) AdvancePet(x);
    }
private:
    static void AdvancePet(Item& x) {
        x.hunger=std::min(100,x.hunger+10);
        x.energy=std::max(0,x.energy-5);
        if(x.hunger>=70) x.mood=std::max(0,x.mood-5);
    }
    Item* Mutable(unsigned id) { for(auto& x:items_) if(x.id==id) return &x; return nullptr; }
    std::vector<Item> items_;
    unsigned next_{1};
};
} // namespace household
} // namespace livingworld
