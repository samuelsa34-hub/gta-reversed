#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "GarageParkingPolicy.h"
#include "VehicleLifePolicy.h"

namespace livingworld {

struct TrunkItem {
    std::string name;
    std::uint16_t quantity{};
};

struct GarageVehicle {
    std::uint32_t id{};
    int modelId{};
    std::string nickname;
    std::string plate;
    std::string garage;
    std::array<float, 3> lastPosition{};
    std::vector<TrunkItem> trunk{};
    bool parkedAtSavedSpot{};
    std::uint8_t estateBay{}; // 0 = unassigned; local mansion bay ID, not a world position.
    std::uint64_t acquisitionCost{};
    VehicleCondition condition{};
};

// Owns garage metadata, never live GTA vehicle pointers or game assets.
// IDs and plates are stable across DebugModules.json serialization.
class GarageRegistry final {
public:
    static constexpr std::size_t MaxRecords = 32;
    static constexpr std::size_t MaxTrunkItemTypes = 12;
    static constexpr std::uint16_t MaxTrunkQuantity = 99;

    [[nodiscard]] const std::vector<GarageVehicle>& Records() const noexcept { return m_Records; }
    [[nodiscard]] std::uint32_t NextId() const noexcept { return m_NextId; }
    const auto& CarriedItems() const noexcept { return m_Carried; }
    static constexpr std::size_t MaxCarriedTypes = 24;
    static constexpr unsigned EstateBayCount = 12;
    static constexpr std::uint64_t MaxAcquisitionCost = 10'000'000;
    const GarageVehicle* Find(std::uint32_t id) const noexcept {
        for (const auto& v : m_Records) if (v.id == id) return &v;
        return nullptr;
    }
    VehicleCondition* Condition(std::uint32_t id) noexcept {
        for(auto& v:m_Records) if(v.id==id) return &v.condition;
        return nullptr;
    }
    // Explicit sandbox provisioning, not a transfer from GTA's native inventory.
    bool ProvisionCarried(std::string name, std::uint16_t amount) {
        return AddCargo(m_Carried, MaxCarriedTypes, std::move(name), amount);
    }
    bool TransferCargo(std::uint32_t id, std::string_view name, std::uint16_t amount, bool deposit) {
        if (!amount || amount > MaxTrunkQuantity) return false;
        for (auto& v : m_Records) {
            if (v.id != id) continue;
            // Prepare both sides before committing; no partial removal or duplication.
            auto from = deposit ? m_Carried : v.trunk;
            auto to = deposit ? v.trunk : m_Carried;
            const auto it = std::find_if(from.begin(), from.end(),
                [&](const auto& item) { return SameLabel(item.name, name); });
            if (it == from.end() || it->quantity < amount) return false;
            if (!AddCargo(to, deposit ? MaxTrunkItemTypes : MaxCarriedTypes, it->name, amount)) return false;
            it->quantity = static_cast<std::uint16_t>(it->quantity - amount);
            if (!it->quantity) from.erase(it);
            if (deposit) { m_Carried.swap(from); v.trunk.swap(to); }
            else { v.trunk.swap(from); m_Carried.swap(to); }
            return true;
        }
        return false;
    }
    bool AssignEstateBay(std::uint32_t id, unsigned bay) noexcept {
        if (bay > EstateBayCount) return false;
        for (const auto& v : m_Records)
            if (v.id != id && bay && v.estateBay == bay) return false;
        for (auto& v : m_Records) if (v.id == id) {
            v.estateBay = static_cast<std::uint8_t>(bay);
            return true;
        }
        return false;
    }
    // A logical acquisition of an existing record, not a native car purchase.
    template<class Spend>
    bool RecordAcquisition(std::uint32_t id, std::uint64_t price, Spend spend) {
        if (!price || price > MaxAcquisitionCost) return false;
        for (auto& v : m_Records) if (v.id == id && !v.acquisitionCost) {
            if (!spend(price)) return false;
            v.acquisitionCost = price;
            return true;
        }
        return false;
    }
    // No speculative credit on free records, no cargo destruction, no resale
    // above acquisition cost in this initial virtual accounting model.
    template<class Credit>
    bool RecordSale(std::uint32_t id, std::uint64_t price, Credit credit) {
        const auto it = std::find_if(m_Records.begin(), m_Records.end(),
            [id](const auto& v) { return v.id == id; });
        if (it == m_Records.end() || !it->acquisitionCost || !price ||
            price > it->acquisitionCost || !it->trunk.empty() || !credit(price)) return false;
        m_Records.erase(it);
        return true;
    }
    bool Rename(std::uint32_t id, std::string nickname, std::string plate) {
        plate = NormalizePlate(plate);
        if (!ValidLabel(nickname, 48) || !ValidPlate(plate)) return false;
        for (const auto& v : m_Records) if (v.id != id && v.plate == plate) return false;
        for (auto& v : m_Records) if (v.id == id) {
            v.nickname.swap(nickname); v.plate.swap(plate); return true;
        }
        return false;
    }

    [[nodiscard]] std::optional<std::uint32_t> Register(int modelId,
                                                        std::string nickname,
                                                        std::string plate,
                                                        std::string garage,
                                                        std::array<float, 3> position) {
        if (m_Records.size() >= MaxRecords || m_NextId > 1'000'000) {
            return std::nullopt;
        }
        GarageVehicle record{m_NextId, modelId, std::move(nickname), NormalizePlate(plate), std::move(garage), position};
        if (!ValidRecord(record) || HasPlate(record.plate)) {
            return std::nullopt;
        }
        m_Records.push_back(std::move(record));
        return m_NextId++;
    }

    bool AddTrunkItem(std::uint32_t id, std::string name, std::uint16_t quantity) {
        if (!ValidLabel(name, 32) || quantity == 0 || quantity > MaxTrunkQuantity) return false;
        for (auto& vehicle : m_Records) {
            if (vehicle.id != id) continue;
            for (auto& item : vehicle.trunk) {
                if (!SameLabel(item.name, name)) continue;
                if (item.quantity > MaxTrunkQuantity - quantity) return false;
                item.quantity = static_cast<std::uint16_t>(item.quantity + quantity);
                return true;
            }
            if (vehicle.trunk.size() >= MaxTrunkItemTypes) return false;
            vehicle.trunk.push_back({std::move(name), quantity});
            return true;
        }
        return false;
    }

    bool RemoveTrunkItem(std::uint32_t id, std::string_view name, std::uint16_t quantity) {
        if (quantity == 0) return false;
        for (auto& vehicle : m_Records) {
            if (vehicle.id != id) continue;
            for (auto it = vehicle.trunk.begin(); it != vehicle.trunk.end(); ++it) {
                if (!SameLabel(it->name, name)) continue;
                if (quantity > it->quantity) return false;
                it->quantity = static_cast<std::uint16_t>(it->quantity - quantity);
                if (it->quantity == 0) vehicle.trunk.erase(it);
                return true;
            }
        }
        return false;
    }

    // Record a parking event for an existing registered GTA vehicle; this
    // changes metadata only and never freezes/respawns the live car.
    bool MarkParked(std::uint32_t id, int modelId, std::array<float, 3> position,
                    bool stopped, bool missionActive, bool sameRegisteredVehicle) {
        for (auto& vehicle : m_Records) {
            if (vehicle.id != id) continue;
            for (float v : position) if (!std::isfinite(v)) return false;
            if (!CanRecordParking({
                .missionActive = missionActive,
                .carAvailable = true,
                .carStopped = stopped,
                .matchingModel = vehicle.modelId == modelId,
                .sameRegisteredVehicle = sameRegisteredVehicle
            })) return false;
            vehicle.lastPosition = position;
            vehicle.parkedAtSavedSpot = true;
            return true;
        }
        return false;
    }

    bool MarkUnparked(std::uint32_t id) {
        for (auto& vehicle : m_Records) {
            if (vehicle.id == id) {
                vehicle.parkedAtSavedSpot = false;
                return true;
            }
        }
        return false;
    }

    bool Remove(std::uint32_t id) {
        const auto it = std::find_if(m_Records.begin(), m_Records.end(),
                                     [id](const GarageVehicle& v) { return v.id == id; });
        if (it == m_Records.end()) return false;
        m_Records.erase(it);
        return true;
    }

    bool AssignGarage(std::uint32_t id, std::string garage) {
        if (!ValidLabel(garage, 32)) return false;
        for (auto& vehicle : m_Records) {
            if (vehicle.id == id) {
                vehicle.garage = std::move(garage);
                return true;
            }
        }
        return false;
    }

    // Transactional restore: invalid JSON records cannot erase a valid garage.
    bool Restore(std::vector<GarageVehicle> records, std::uint32_t persistedNextId = 0,
                 std::vector<TrunkItem> carried = {}) {
        if (records.size() > MaxRecords) return false;
        GarageRegistry replacement;
        if (carried.size() > MaxCarriedTypes) return false;
        for (const auto& item : carried) {
            if (std::any_of(replacement.m_Carried.begin(), replacement.m_Carried.end(),
                [&](const auto& existing) { return SameLabel(existing.name, item.name); }) ||
                !AddCargo(replacement.m_Carried, MaxCarriedTypes, item.name, item.quantity)) return false;
        }
        std::uint32_t highestId = 0;
        for (auto& record : records) {
            record.plate = NormalizePlate(record.plate);
            if (!ValidRecord(record)) return false;
            for (const auto& existing : replacement.m_Records) {
                if (existing.id == record.id || existing.plate == record.plate ||
                    (record.estateBay && existing.estateBay == record.estateBay)) return false;
            }
            highestId = std::max(highestId, record.id);
            replacement.m_Records.push_back(std::move(record));
        }
        // Keep the monotonic counter even when the most recent vehicle
        // was deleted. Zero means legacy data written without a counter.
        const std::uint32_t inferredNextId = highestId + 1;
        if (persistedNextId != 0 &&
            (persistedNextId < inferredNextId || persistedNextId > 1'000'001)) {
            return false;
        }
        replacement.m_NextId = persistedNextId ? persistedNextId : inferredNextId;
        *this = std::move(replacement);
        return true;
    }

private:
    static bool AddCargo(std::vector<TrunkItem>& items, std::size_t capacity,
                         std::string name, std::uint16_t quantity) {
        if (!ValidLabel(name, 32) || !quantity || quantity > MaxTrunkQuantity) return false;
        for (auto& item : items) if (SameLabel(item.name, name)) {
            if (item.quantity > MaxTrunkQuantity - quantity) return false;
            item.quantity = static_cast<std::uint16_t>(item.quantity + quantity);
            return true;
        }
        if (items.size() >= capacity) return false;
        items.push_back({std::move(name), quantity});
        return true;
    }
    static bool ValidLabel(std::string_view s, std::size_t max) {
        if (s.empty() || s.size() > max) return false;
        for (const unsigned char c : s) {
            if (c < 32 || c == 127) return false;
        }
        return true;
    }

    static std::string NormalizePlate(std::string_view plate) {
        std::string out;
        out.reserve(plate.size());
        for (const unsigned char c : plate) {
            out.push_back(c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : static_cast<char>(c));
        }
        return out;
    }

    static bool SameLabel(std::string_view a, std::string_view b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            auto norm = [](unsigned char ch) {
                return ch >= 'A' && ch <= 'Z' ? static_cast<unsigned char>(ch - 'A' + 'a') : ch;
            };
            if (norm(static_cast<unsigned char>(a[i])) != norm(static_cast<unsigned char>(b[i]))) return false;
        }
        return true;
    }

    static bool ValidPlate(std::string_view plate) {
        if (plate.size() < 3 || plate.size() > 12) return false;
        for (const unsigned char c : plate) {
            if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-')) return false;
        }
        return true;
    }

    static bool ValidRecord(const GarageVehicle& v) {
        if (v.id == 0 || v.id > 1'000'000 || v.modelId <= 0 ||
            !ValidLabel(v.nickname, 48) || !ValidLabel(v.garage, 32) || !ValidPlate(v.plate) ||
            v.estateBay > EstateBayCount || v.acquisitionCost > MaxAcquisitionCost || !v.condition.Valid()) return false;
        for (const float coord : v.lastPosition) if (!std::isfinite(coord)) return false;
        if (v.trunk.size() > MaxTrunkItemTypes) return false;
        for (std::size_t i = 0; i < v.trunk.size(); ++i) {
            const auto& item = v.trunk[i];
            if (!ValidLabel(item.name, 32) || item.quantity == 0 || item.quantity > MaxTrunkQuantity) return false;
            for (std::size_t j = 0; j < i; ++j) {
                if (SameLabel(v.trunk[j].name, item.name)) return false;
            }
        }
        return true;
    }

    bool HasPlate(std::string_view plate) const {
        return std::any_of(m_Records.begin(), m_Records.end(),
                           [plate](const GarageVehicle& v) { return v.plate == plate; });
    }

    std::vector<GarageVehicle> m_Records{};
    std::vector<TrunkItem> m_Carried{};
    std::uint32_t m_NextId{1};
};

} // namespace livingworld
