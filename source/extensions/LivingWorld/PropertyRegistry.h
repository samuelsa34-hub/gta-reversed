#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace livingworld {

enum class PropertyKind : std::uint8_t { Villa, Penthouse, Manor, Castle };
enum class RoomKind : std::uint8_t { Lounge, Bedroom, Kitchen, Gym, Garage, Office };
constexpr const char* PropertyKindName(PropertyKind kind) noexcept {
    switch (kind) {
    case PropertyKind::Villa: return "Villa";
    case PropertyKind::Penthouse: return "Penthouse";
    case PropertyKind::Manor: return "Manor";
    case PropertyKind::Castle: return "Castle";
    }
    return "Unknown";
}
constexpr const char* RoomKindName(RoomKind kind) noexcept {
    switch (kind) {
    case RoomKind::Lounge: return "Lounge";
    case RoomKind::Bedroom: return "Bedroom";
    case RoomKind::Kitchen: return "Kitchen";
    case RoomKind::Gym: return "Gym";
    case RoomKind::Garage: return "Garage";
    case RoomKind::Office: return "Office";
    }
    return "Unknown";
}
struct RoomRecord {
    RoomKind kind{RoomKind::Lounge};
    bool lightsOn{true};
    bool doorLocked{};
    bool entertainmentOn{};
};
struct PropertyRecord {
    std::uint32_t id{};
    std::string name;
    PropertyKind kind{PropertyKind::Villa};
    std::array<float, 3> entrance{};
    std::vector<RoomRecord> rooms;
};
// Metadata-only house design: no map geometry, doors, interiors or NPC movement.
class PropertyRegistry final {
public:
    static constexpr std::size_t MaxProperties = 8;
    static constexpr std::size_t MaxRooms = 16;
    const std::vector<PropertyRecord>& Properties() const noexcept { return m_Properties; }
    std::optional<std::uint32_t> Register(std::string name, PropertyKind kind, std::array<float, 3> entrance) {
        if (m_Properties.size() >= MaxProperties || m_NextId > 10000 || !ValidName(name) || !ValidKind(kind) || !Finite(entrance)) return std::nullopt;
        if (std::any_of(m_Properties.begin(), m_Properties.end(), [&](const PropertyRecord& p) { return SameName(p.name, name); })) return std::nullopt;
        const auto id = m_NextId++;
        m_Properties.push_back({id, std::move(name), kind, entrance, {}});
        return id;
    }
    bool AddRoom(std::uint32_t propertyId, RoomKind kind) {
        if (!ValidRoom(kind)) return false;
        for (auto& property : m_Properties) {
            if (property.id == propertyId) {
                if (property.rooms.size() >= MaxRooms) return false;
                property.rooms.push_back(RoomRecord{kind});
                return true;
            }
        }
        return false;
    }
    bool SetRoomState(std::uint32_t propertyId, std::size_t roomIndex, bool lightsOn, bool locked, bool entertainmentOn) {
        for (auto& property : m_Properties) {
            if (property.id == propertyId && roomIndex < property.rooms.size()) {
                property.rooms[roomIndex] = {property.rooms[roomIndex].kind, lightsOn, locked, entertainmentOn};
                return true;
            }
        }
        return false;
    }
    bool Remove(std::uint32_t id) {
        const auto it = std::find_if(m_Properties.begin(), m_Properties.end(), [id](const PropertyRecord& p) { return p.id == id; });
        if (it == m_Properties.end()) return false;
        m_Properties.erase(it);
        return true;
    }
    bool Restore(const std::vector<PropertyRecord>& records) {
        if (records.size() > MaxProperties) return false;
        std::uint32_t next = 1;
        for (std::size_t i = 0; i < records.size(); ++i) {
            const auto& p = records[i];
            if (!p.id || p.id > 10000 || !ValidName(p.name) || !ValidKind(p.kind) || !Finite(p.entrance)
                || p.rooms.size() > MaxRooms) return false;
            for (const auto& room : p.rooms) if (!ValidRoom(room.kind)) return false;
            for (std::size_t j = 0; j < i; ++j) {
                if (records[j].id == p.id || SameName(records[j].name, p.name)) return false;
            }
            next = std::max(next, p.id + 1);
        }
        m_Properties = records;
        m_NextId = next;
        return true;
    }
private:
    static bool SameName(std::string_view a, std::string_view b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            auto lower = [](unsigned char ch) {
                return ch >= 'A' && ch <= 'Z' ? static_cast<unsigned char>(ch - 'A' + 'a') : ch;
            };
            if (lower(static_cast<unsigned char>(a[i])) != lower(static_cast<unsigned char>(b[i]))) return false;
        }
        return true;
    }
    static bool ValidName(const std::string& value) {
        if (value.empty() || value.size() > 48) return false;
        for (unsigned char c : value) if (c < 32 || c == 127) return false;
        return true;
    }
    static bool Finite(const std::array<float, 3>& p) {
        return std::all_of(p.begin(), p.end(), [](float v) { return std::isfinite(v); });
    }
    static bool ValidKind(PropertyKind kind) { return kind <= PropertyKind::Castle; }
    static bool ValidRoom(RoomKind kind) { return kind <= RoomKind::Office; }
    std::vector<PropertyRecord> m_Properties;
    std::uint32_t m_NextId{1};
};
} // namespace livingworld
