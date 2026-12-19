#include "DirectorConnectedPolicy.h"
#include "EstateEconomy.h"
#include <climits>
#include <cstdint>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL " << #x << " line " << __LINE__ << '\n'; return 1; } } while (false)

int main() {
    using namespace livingworld;
    SocialRelations social;
    const auto lieutenant = social.AddContact("Officer A", SocialRole::Lieutenant, 80);
    const auto civilian = social.AddContact("Civilian", SocialRole::Friend, 100);
    CHECK(lieutenant == 1 && civilian == 2);
    CHECK(!CanOfferLieutenantContract(social, *lieutenant));
    CHECK(social.Invite(*lieutenant, SocialInvitation::Meeting));
    CHECK(CanOfferLieutenantContract(social, *lieutenant));
    CHECK(!CanOfferLieutenantContract(social, *civilian));
    CHECK(social.ClearInvitation(*lieutenant));
    CHECK(!CanOfferLieutenantContract(social, *lieutenant));
    CHECK(social.Invite(*lieutenant, SocialInvitation::Party));
    CHECK(!CanOfferLieutenantContract(social, *lieutenant));

    static_assert(ShouldReportWantedRise(true, true, false, true, 0, 1, 100, 0, false));
    static_assert(!ShouldReportWantedRise(false, true, false, true, 0, 1, 100, 0, false));
    static_assert(!ShouldReportWantedRise(true, true, true, true, 0, 1, 100, 0, false));
    static_assert(!ShouldReportWantedRise(true, true, false, true, 1, 1, 100, 0, false));
    static_assert(!ShouldReportWantedRise(true, true, false, true, 0, 7, 100, 0, false));
    static_assert(!ShouldReportWantedRise(true, true, false, true, 0, 1, 19'999u, 0u, true));
    static_assert(ShouldReportWantedRise(true, true, false, true, 0, 1, 20'000u, 0u, true));
    static_assert(ShouldReportWantedRise(true, true, false, true, 0, 2, 20'001u, UINT32_MAX-10u, true));
    static_assert(WantedReportConfidence(6) == 92u);

    EstateEconomy economy;
    CHECK(economy.Credit(20'000));
    CHECK(!economy.StartAccounting(0));
    CHECK(economy.Purchase(EstateAssetKind::Business, "Studio", 10'000, 200) == 1);
    CHECK(economy.Purchase(EstateAssetKind::Home, "Flat", 5'000, 50) == 2);
    CHECK(economy.Balance() == 5'000);
    CHECK(economy.BusinessGrossRevenue() == 100);
    CHECK(economy.StartAccounting(100));
    CHECK(!economy.StartAccounting(100));
    CHECK(economy.SettleCycle(100) == EstateCycleResult::NotDue);
    CHECK(economy.SettleCycle(1'200'099) == EstateCycleResult::NotDue);
    CHECK(economy.SettleCycle(1'200'100) == EstateCycleResult::Settled);
    CHECK(economy.Balance() == 4'850);
    CHECK(economy.SettledCycles() == 1);
    CHECK(economy.SettleCycle(1'200'100) == EstateCycleResult::NotDue);
    CHECK(economy.SettleCycle(2'400'100) == EstateCycleResult::Settled);
    CHECK(economy.Balance() == 4'700);
    // Wrap-around: only one cycle is charged, no infinite catch-up.
    EstateEconomy wrapped;
    CHECK(wrapped.Credit(500));
    CHECK(wrapped.Purchase(EstateAssetKind::Business, "Shop", 100, 200));
    CHECK(wrapped.StartAccounting(UINT32_MAX-50u));
    CHECK(wrapped.SettleCycle(1'199'948u) == EstateCycleResult::NotDue);
    CHECK(wrapped.SettleCycle(1'199'949u) == EstateCycleResult::Settled);
    CHECK(wrapped.Balance() == 300);
    EstateEconomy profitable;
    CHECK(profitable.Credit(1'000'000));
    CHECK(profitable.Purchase(EstateAssetKind::Business, "Store", 100'000, 100));
    CHECK(profitable.BusinessGrossRevenue() == 500);
    CHECK(profitable.StartAccounting(0));
    CHECK(profitable.SettleCycle(1'200'000) == EstateCycleResult::Settled);
    CHECK(profitable.Balance() == 900'400);
    EstateEconomy saturated;
    CHECK(saturated.Credit(EstateEconomy::MaxBalance));
    CHECK(saturated.Purchase(EstateAssetKind::Business, "Cloud", 100, 0));
    CHECK(saturated.Credit(100));
    CHECK(saturated.StartAccounting(0));
    CHECK(saturated.SettleCycle(1'200'000) == EstateCycleResult::BalanceFull);
    CHECK(saturated.Balance() == EstateEconomy::MaxBalance);
    // Insufficient funds must not partially debit or advance cycle.
    EstateEconomy insolvent;
    CHECK(insolvent.Credit(100));
    CHECK(insolvent.Purchase(EstateAssetKind::Business, "Tiny", 50, 500));
    CHECK(insolvent.StartAccounting(0));
    CHECK(insolvent.SettleCycle(1'200'000) == EstateCycleResult::Insolvent);
    CHECK(insolvent.Balance() == 50);
    CHECK(insolvent.SettledCycles() == 0);
}
