#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace livingworld {

enum class EstateAssetKind : std::uint8_t { Home, Garage, Business, Vehicle };
enum class EstateCycleResult : std::uint8_t { NotStarted, NotDue, Settled, Insolvent, BalanceFull };
struct EstateAsset {
    std::uint32_t id{};
    EstateAssetKind kind{EstateAssetKind::Home};
    std::string label;
    std::uint64_t purchasePrice{};
    std::uint64_t dailyUpkeep{};
};

// Fictional in-game budget only; not connected to real payments or CJ money.
class EstateEconomy final {
public:
    static constexpr std::size_t MaxAssets = 40;
    static constexpr std::uint64_t MaxBalance = 100'000'000ull;
    static constexpr std::uint64_t MaxAssetPrice = 10'000'000ull;
    static constexpr std::uint64_t MaxDailyUpkeep = 100'000ull;
    static constexpr std::uint32_t BusinessCycleIntervalMs = 20u * 60u * 1000u;

    std::uint64_t Balance() const noexcept { return m_Balance; }
    const std::vector<EstateAsset>& Assets() const noexcept { return m_Assets; }
    bool AccountingStarted() const noexcept { return m_AccountingStarted; }
    std::uint32_t SettledCycles() const noexcept { return m_SettledCycles; }

    bool Credit(std::uint64_t amount) noexcept {
        if (!amount || amount > MaxBalance - m_Balance) return false;
        m_Balance += amount;
        return true;
    }

    bool Spend(std::uint64_t amount) noexcept {
        if (!amount || amount > m_Balance) return false;
        m_Balance -= amount;
        return true;
    }

    std::optional<std::uint32_t> Purchase(EstateAssetKind kind, std::string label,
                                           std::uint64_t price, std::uint64_t upkeep) {
        if (kind > EstateAssetKind::Vehicle || !ValidName(label) || price == 0 ||
            price > MaxAssetPrice || upkeep > MaxDailyUpkeep || price > m_Balance ||
            m_Assets.size() >= MaxAssets || m_NextId > 1'000'000) return std::nullopt;
        const auto id = m_NextId++;
        m_Balance -= price;
        m_Assets.push_back({id, kind, std::move(label), price, upkeep});
        return id;
    }

    std::uint64_t DailyUpkeep() const noexcept {
        std::uint64_t due = 0;
        for (const auto& asset : m_Assets) due += asset.dailyUpkeep;
        return due;
    }

    std::uint64_t BusinessGrossRevenue() const noexcept {
        std::uint64_t revenue = 0;
        for (const auto& asset : m_Assets) {
            if (asset.kind != EstateAssetKind::Business) continue;
            const auto proportional = asset.purchasePrice / 200u;
            revenue += proportional < 100u ? 100u : (proportional > 2'500u ? 2'500u : proportional);
        }
        return revenue;
    }

    bool StartAccounting(std::uint32_t nowMs) noexcept {
        if (m_AccountingStarted || !BusinessGrossRevenue()) return false;
        m_AccountingStarted = true;
        m_LastCycleMs = nowMs;
        return true;
    }

    // One virtual business day per >=20 minutes of elapsed game timer, even
    // after a long pause/absence; never accumulate unbounded catch-up days.
    // Income and upkeep are settled atomically against the fictional balance.
    EstateCycleResult SettleCycle(std::uint32_t nowMs) noexcept {
        if (!m_AccountingStarted) return EstateCycleResult::NotStarted;
        if (static_cast<std::uint32_t>(nowMs - m_LastCycleMs) < BusinessCycleIntervalMs) {
            return EstateCycleResult::NotDue;
        }
        const auto gross = BusinessGrossRevenue();
        const auto expenses = DailyUpkeep();
        if (gross >= expenses) {
            const auto net = gross - expenses;
            if (net > MaxBalance - m_Balance) return EstateCycleResult::BalanceFull;
            m_Balance += net;
        } else {
            const auto deficit = expenses - gross;
            if (deficit > m_Balance) return EstateCycleResult::Insolvent;
            m_Balance -= deficit;
        }
        m_LastCycleMs = nowMs;
        ++m_SettledCycles;
        return EstateCycleResult::Settled;
    }

    bool ChargeDailyUpkeep() noexcept {
        const auto due = DailyUpkeep();
        if (due > m_Balance) return false;
        m_Balance -= due;
        return true;
    }

private:
    static bool ValidName(const std::string& name) {
        if (name.empty() || name.size() > 64) return false;
        for (unsigned char ch : name) if (ch < 32 || ch == 127) return false;
        return true;
    }
    std::uint64_t m_Balance{};
    std::uint32_t m_NextId{1};
    std::vector<EstateAsset> m_Assets{};
    bool m_AccountingStarted{};
    std::uint32_t m_LastCycleMs{};
    std::uint32_t m_SettledCycles{};
};
} // namespace livingworld
