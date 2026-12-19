#include "EstateEconomy.h"
#include "EstateStaffPolicy.h"
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

struct Actor {};
int main() {
    using namespace livingworld;
    using R = EstateCycleResult;
    constexpr auto day = EstateEconomy::BusinessCycleIntervalMs;
    EstateStaffRoster<Actor> staff;
    constexpr StaffPoint p{0,0,0,0};
    CHECK(staff.Assign(1, StaffRole::Cook, 8, 16, p, p));
    CHECK(staff.Payroll() == 200);
    CHECK(staff.Assign(2, StaffRole::Chauffeur, 22, 6, p, p));
    CHECK(staff.Payroll() == 400);
    CHECK(!staff.SetSalary(3, 10) && !staff.SetSalary(1, 10001));
    CHECK(staff.SetSalary(1, 300) && staff.SetSalary(2, 0));
    CHECK(staff.Assign(1, StaffRole::Maintenance, 9, 17, p, p));
    CHECK(staff.Payroll() == 300);
    EstateEconomy economy;
    CHECK(!economy.StartAccounting(0));
    CHECK(!economy.StartAccounting(0, {320001,0}));
    CHECK(economy.Credit(100));
    CHECK(economy.StartAccounting(0, {staff.Payroll(),50}));
    CHECK(!economy.ChargeDailyUpkeep());
    CHECK(economy.SettleCycle(day-1, {300,50}) == R::NotDue);
    CHECK(economy.SettleCycle(day, {300,100001}) == R::InvalidCosts);
    CHECK(!economy.PendingStatement());
    CHECK(economy.SettleCycle(day, {300,50}) == R::Insolvent);
    CHECK(economy.Balance() == 100 && economy.SettledCycles() == 0);
    CHECK(economy.PendingStatement()->Expenses() == 350);
    CHECK(staff.Remove(1, [](Actor*&){}));
    CHECK(staff.Payroll() == 0);
    CHECK(economy.SettleCycle(day+1, {0,0}) == R::Insolvent);
    CHECK(economy.Credit(250));
    CHECK(economy.SettleCycle(day+2, {0,0}) == R::Settled);
    CHECK(economy.Balance() == 0 && !economy.PendingStatement());
    CHECK(economy.Journal()[0].statement.payroll == 300);
    CHECK(economy.Journal()[0].statement.Net() == -350);
    CHECK(economy.SettleCycle(day+2, {0,0}) == R::NotDue);
    CHECK(staff.Assign(3, StaffRole::Cook, 8,16,p,p));
    CHECK(staff.Payroll() == 200);
    EstateEconomy business;
    CHECK(business.Credit(10000));
    CHECK(business.Purchase(EstateAssetKind::Business, "Store", 1000, 20));
    CHECK(business.Purchase(EstateAssetKind::Vehicle, "Car", 500, 30));
    CHECK(business.StartAccounting(0));
    const auto forecast = business.Forecast({40,5});
    CHECK(forecast.gross == 100 && forecast.Expenses() == 95 && forecast.Net() == 5);
    for (unsigned i=1; i<=13; ++i)
        CHECK(business.SettleCycle(i*day, {40,5}) == R::Settled);
    CHECK(business.SettledCycles() == 13 && business.Balance() == 8565);
    CHECK(business.Journal()[0].cycle == 13 && business.Journal()[0].closingBalance == 8565);
    CHECK(business.Journal()[1].cycle == 2);
    EstateEconomy capped;
    CHECK(capped.Credit(EstateEconomy::MaxBalance));
    CHECK(capped.Purchase(EstateAssetKind::Business, "Store", 100, 0));
    CHECK(capped.Credit(100));
    CHECK(capped.StartAccounting(0));
    CHECK(capped.SettleCycle(day) == R::BalanceFull);
    CHECK(capped.PendingStatement()->gross == 100);
    CHECK(capped.Purchase(EstateAssetKind::Business, "New store", 1000, 0));
    CHECK(capped.SettleCycle(day+1) == R::Settled);
    CHECK(capped.Balance() == EstateEconomy::MaxBalance - 900);
    CHECK(capped.Journal()[0].statement.gross == 100);
    EstateEconomy wrapped;
    constexpr auto max = std::numeric_limits<std::uint32_t>::max();
    CHECK(wrapped.Credit(10) && wrapped.StartAccounting(max-99,{1,0}));
    CHECK(wrapped.SettleCycle(day-101,{1,0}) == R::NotDue);
    CHECK(wrapped.SettleCycle(day-100,{1,0}) == R::Settled);
    CHECK(wrapped.SettleCycle(day*5,{1,0}) == R::Settled);
    CHECK(wrapped.Balance() == 8 && wrapped.SettledCycles() == 2);
    return 0;
}
