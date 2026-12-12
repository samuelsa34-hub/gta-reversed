#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace livingworld {

enum class EstateAssetKind : std::uint8_t { Home, Garage, Business, Vehicle };
enum class EstateCycleResult : std::uint8_t { NotStarted, NotDue, Settled, Insolvent, BalanceFull, InvalidCosts };
struct EstateAsset {
    std::uint32_t id{};
    EstateAssetKind kind{EstateAssetKind::Home};
    std::string label;
    std::uint64_t purchasePrice{};
    std::uint64_t dailyUpkeep{};
};

struct EstateOperatingCosts {
    std::uint64_t payroll{};
    std::uint64_t household{};
    static constexpr std::uint64_t MaxPayroll = 320'000;
    static constexpr std::uint64_t MaxHousehold = 100'000;
    bool Valid() const noexcept { return payroll <= MaxPayroll && household <= MaxHousehold; }
};

struct EstateStatement {
    std::uint64_t gross{}, upkeep{}, payroll{}, household{};
    std::uint64_t Expenses() const noexcept { return upkeep + payroll + household; }
    std::int64_t Net() const noexcept {
        return static_cast<std::int64_t>(gross) - static_cast<std::int64_t>(Expenses());
    }
};

struct EstateJournalEntry {
    std::uint32_t cycle{};
    EstateStatement statement{};
    std::uint64_t closingBalance{};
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
    const std::optional<EstateStatement>& PendingStatement() const noexcept { return m_Pending; }
    const auto& Journal() const noexcept { return m_Journal; }
    EstateStatement Forecast(EstateOperatingCosts costs) const noexcept {
        if (!costs.Valid()) return {};
        return {BusinessGrossRevenue(), DailyUpkeep(), costs.payroll, costs.household};
    }

    struct Snapshot {
        std::uint64_t balance{};
        std::uint32_t nextId{1};
        std::vector<EstateAsset> assets{};
        bool accounting{};
        std::uint32_t cycles{};
        std::optional<EstateStatement> pending{};
        std::array<EstateJournalEntry, 12> journal{};
    };
    Snapshot Save() const {
        return {m_Balance, m_NextId, m_Assets, m_AccountingStarted,
                m_SettledCycles, m_Pending, m_Journal};
    }
    bool Restore(Snapshot state, std::uint32_t now) {
        if (state.balance > MaxBalance || state.assets.size() > MaxAssets ||
            !state.nextId || state.nextId > 1'000'001u ||
            (!state.accounting && (state.cycles || state.pending))) return false;
        for (std::size_t i = 0; i < state.assets.size(); ++i) {
            const auto& a = state.assets[i];
            if (!a.id || a.id >= state.nextId || a.kind > EstateAssetKind::Vehicle ||
                !ValidName(a.label) || !a.purchasePrice || a.purchasePrice > MaxAssetPrice ||
                a.dailyUpkeep > MaxDailyUpkeep) return false;
            for (std::size_t j = 0; j < i; ++j)
                if (state.assets[j].id == a.id) return false;
        }
        const auto validStatement = [](const EstateStatement& a) {
            return a.gross <= MaxAssets * 2'500ull &&
                a.upkeep <= MaxAssets * MaxDailyUpkeep &&
                EstateOperatingCosts{a.payroll, a.household}.Valid();
        };
        if (state.pending && !validStatement(*state.pending)) return false;
        for (std::size_t i = 0; i < state.journal.size(); ++i) {
            const auto& entry = state.journal[i];
            const auto expected = state.cycles > i
                ? state.cycles - static_cast<std::uint32_t>(
                    (static_cast<std::size_t>(state.cycles - 1u) % state.journal.size() + state.journal.size() - i) % state.journal.size())
                : 0u;
            if (entry.cycle != expected || entry.closingBalance > MaxBalance ||
                !validStatement(entry.statement)) return false;
            if (!expected && (entry.closingBalance || entry.statement.gross || entry.statement.Expenses()))
                return false;
        }
        m_Balance = state.balance;
        m_NextId = state.nextId;
        m_Assets = std::move(state.assets);
        m_AccountingStarted = state.accounting;
        m_SettledCycles = state.cycles;
        m_Pending = state.pending;
        m_Journal = state.journal;
        m_LastCycleMs = now;
        return true;
    }
    void RebaseClock(std::uint32_t now) noexcept { m_LastCycleMs = now; }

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

    bool StartAccounting(std::uint32_t nowMs, EstateOperatingCosts costs = {}) noexcept {
        if (m_AccountingStarted || !costs.Valid() ||
            (!BusinessGrossRevenue() && !DailyUpkeep() && !costs.payroll && !costs.household)) return false;
        m_AccountingStarted = true;
        m_LastCycleMs = nowMs;
        return true;
    }

    // One virtual business day per >=20 minutes of elapsed game timer, even
    // after a long pause/absence; never accumulate unbounded catch-up days.
    // Income and upkeep are settled atomically against the fictional balance.
    EstateCycleResult SettleCycle(std::uint32_t nowMs, EstateOperatingCosts costs = {}) noexcept {
        if (!m_AccountingStarted) return EstateCycleResult::NotStarted;
        if (!m_Pending && static_cast<std::uint32_t>(nowMs - m_LastCycleMs) < BusinessCycleIntervalMs) {
            return EstateCycleResult::NotDue;
        }
        if (m_SettledCycles == UINT32_MAX) return EstateCycleResult::BalanceFull;
        if (!m_Pending) {
            if (!costs.Valid()) return EstateCycleResult::InvalidCosts;
            m_Pending = Forecast(costs);
        }
        // Freeze the first due statement until settled. Editing future expenses
        // or buying a new business cannot erase a previously due amount.
        const auto gross = m_Pending->gross;
        const auto expenses = m_Pending->Expenses();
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
        m_Journal[(m_SettledCycles - 1u) % m_Journal.size()] =
            {m_SettledCycles, *m_Pending, m_Balance};
        m_Pending.reset();
        return EstateCycleResult::Settled;
    }

    bool ChargeDailyUpkeep() noexcept {
        const auto due = DailyUpkeep();
        if (m_AccountingStarted || due > m_Balance) return false;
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
    std::optional<EstateStatement> m_Pending{};
    std::array<EstateJournalEntry, 12> m_Journal{};
};
} // namespace livingworld
