#include "DirectorPersistence.h"
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

struct Actor { int refs{}; };

int main() {
    using namespace livingworld;
    using R = EstateCycleResult;
    constexpr auto day = EstateEconomy::BusinessCycleIntervalMs;
    EstateEconomy source;
    CHECK(source.Credit(1000));
    CHECK(source.Purchase(EstateAssetKind::Business,"Store",500,10));
    CHECK(source.StartAccounting(0));
    for (unsigned i=1;i<=13;++i) CHECK(source.SettleCycle(i*day,{20,10}) == R::Settled);
    CHECK(source.SettleCycle(14*day,{2000,0}) == R::Insolvent);
    DirectorSaveData data;
    data.economy=source.Save();
    data.nextContactId=4;
    data.contacts={{1,"Officer",SocialRole::Lieutenant,80,SocialInvitation::Meeting},
                   {3,"Guard",SocialRole::Friend,50,{}}};
    data.center=HeadquartersPosition{0,0,0,0};
    data.offices={{1,HeadquartersDuty::Security,{20,0,0,0}}};
    data.staff={{3,StaffRole::Bodyguard,22,6,{0,0,0,0},StaffPoint{10,0,0,0},300}};
    data.household=50;
    auto valid=[](const DirectorSaveData& d) {
        EstateEconomy e; SocialRelations s; HeadquartersPolicy h; EstateStaffRoster<Actor> st;
        return BuildDirectorState(d,123,e,s,h,st);
    };
    CHECK(valid(data));
    EstateEconomy e; SocialRelations s; HeadquartersPolicy h; EstateStaffRoster<Actor> st;
    CHECK(BuildDirectorState(data,123,e,s,h,st));
    CHECK(e.Balance()==source.Balance() && e.SettledCycles()==13);
    CHECK(e.PendingStatement()->payroll==2000 && e.Journal()[0].cycle==13);
    CHECK(e.SettleCycle(123,{0,0})==R::Insolvent);
    CHECK(e.Credit(2000));
    CHECK(e.SettleCycle(124,{0,0})==R::Settled);
    CHECK(e.SettleCycle(124,{0,0})==R::NotDue);
    CHECK(s.AddContact("New",SocialRole::Friend,50)==4);
    CHECK(h.Find(1) && st.Find(3) && st.Find(3)->actor==nullptr && st.Payroll()==300);
    CHECK(st.Find(3)->patrol.x==10);
    Actor actor;
    EstateStaffRoster<Actor> destination;
    CHECK(destination.Assign(7,StaffRole::Cook,8,16,{0,0,0,0},{0,0,0,0}));
    CHECK(destination.Bind(7,&actor,[](Actor*& p){++p->refs;}));
    CHECK(destination.ReplaceUnlinked(st,[](Actor*& p){--p->refs;}));
    CHECK(actor.refs==0 && !destination.Find(7) && destination.Find(3)->actor==nullptr);
    auto bad=data;
    bad.economy.balance=EstateEconomy::MaxBalance+1;
    CHECK(!valid(bad));
    CHECK(!e.Restore(bad.economy,0) && e.SettledCycles()==14);
    bad=data; bad.economy.journal[0].cycle=1; CHECK(!valid(bad));
    bad=data; bad.economy.pending->payroll=320001; CHECK(!valid(bad));
    bad=data; bad.economy.assets.push_back(bad.economy.assets[0]); CHECK(!valid(bad));
    bad=data; bad.contacts[1].nickname="OFFICER"; CHECK(!valid(bad));
    bad=data; bad.nextContactId=3; CHECK(!valid(bad));
    bad=data; bad.staff[0].id=1; CHECK(!valid(bad));
    bad=data; bad.staff.push_back(bad.staff[0]); CHECK(!valid(bad));
    bad=data; bad.staff[0].salary=10001; CHECK(!valid(bad));
    bad=data; bad.staff[0].patrol=StaffPoint{30,0,0,0}; CHECK(!valid(bad));
    bad=data; bad.center.reset(); CHECK(!valid(bad));
    bad=data; bad.offices.push_back(bad.offices[0]); CHECK(!valid(bad));
    bad=data; bad.household=100001; CHECK(!valid(bad));
    CHECK(valid(DirectorSaveData{}));
    EstateEconomy fresh;
    CHECK(fresh.Credit(100) && fresh.StartAccounting(0,{1,0}));
    CHECK(e.Restore(fresh.Save(),500));
    CHECK(e.SettleCycle(500+day-1,{1,0})==R::NotDue);
    CHECK(e.SettleCycle(500+day,{1,0})==R::Settled);
    return 0;
}
