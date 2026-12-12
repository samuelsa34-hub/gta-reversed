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

namespace livingworld {

struct GarageVehicle {
    std::uint32_t id{};
    int modelId{};
    std::string nickname;
    std::string plate;
    std::string garage;
    std::array<float, 3> lastPosition{};
};

// Owns garage metadata, never live GTA vehicle pointers or game assets.
// IDs and plates are stable across DebugModules.json serialization.
class GarageRegistry final {
public:
    static constexpr std::size_t MaxRecords = 32;

    [[nodiscard]] const std::vector<GarageVehicle>& Records() const noexcept { return m_Records; }
    [[nodiscard]] std::uint32_t NextId() const noexcept { return m_NextId; }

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
    bool Restore(std::vector<GarageVehicle> records) {
        if (records.size() > MaxRecords) return false;
        GarageRegistry replacement;
        for (auto& record : records) {
            record.plate = NormalizePlate(record.plate);
            if (!ValidRecord(record)) return false;
            for (const auto& existing : replacement.m_Records) {
                if (existing.id == record.id || existing.plate == record.plate) return false;
            }
            replacement.m_NextId = std::max(replacement.m_NextId, record.id + 1);
            replacement.m_Records.push_back(std::move(record));
        }
        *this = std::move(replacement);
        return true;
    }

private:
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

    static bool ValidPlate(std::string_view plate) {
        if (plate.size() < 3 || plate.size() > 12) return false;
        for (const unsigned char c : plate) {
            if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-')) return false;
        }
        return true;
    }

    static bool ValidRecord(const GarageVehicle& v) {
        if (v.id == 0 || v.id > 1'000'000 || v.modelId <= 0 ||
            !ValidLabel(v.nickname, 48) || !ValidLabel(v.garage, 32) || !ValidPlate(v.plate)) return false;
        for (const float coord : v.lastPosition) if (!std::isfinite(coord)) return false;
        return true;
    }

    bool HasPlate(std::string_view plate) const {
        return std::any_of(m_Records.begin(), m_Records.end(),
                           [plate](const GarageVehicle& v) { return v.plate == plate; });
    }

    std::vector<GarageVehicle> m_Records{};
    std::uint32_t m_NextId{1};
};

} // namespace livingworld
