#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace livingworld {

enum class EstateAssetKind : std::uint8_t { Home, Garage, Business, Vehicle };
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

    std::uint64_t Balance() const noexcept { return m_Balance; }
    const std::vector<EstateAsset>& Assets() const noexcept { return m_Assets; }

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
};
} // namespace livingworld
