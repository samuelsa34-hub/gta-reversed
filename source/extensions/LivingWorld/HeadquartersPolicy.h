#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace livingworld {

struct HeadquartersPosition {
    float x{}, y{}, z{};
    int area{};
};

inline bool ValidHeadquartersPosition(HeadquartersPosition p) noexcept {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) && p.area >= 0;
}

inline bool HeadquartersWithin(HeadquartersPosition a, HeadquartersPosition b,
                               float radius, float height) noexcept {
    if (!ValidHeadquartersPosition(a) || !ValidHeadquartersPosition(b) || a.area != b.area ||
        !std::isfinite(radius) || !std::isfinite(height) || radius < 0.f || height < 0.f) return false;
    const float dx = a.x - b.x, dy = a.y - b.y;
    const float d2 = dx * dx + dy * dy;
    return std::isfinite(d2) && d2 <= radius * radius && std::fabs(a.z - b.z) <= height;
}

enum class HeadquartersDuty : std::uint8_t { Planning, Security, Transport, Estate, Personnel };

class HeadquartersPolicy final {
public:
    static constexpr std::size_t MaxOffices = 7;
    struct Office {
        std::uint32_t contactId{};
        HeadquartersDuty duty{};
        HeadquartersPosition position{};
    };
    bool HasCenter() const noexcept { return m_HasCenter; }
    HeadquartersPosition Center() const noexcept { return m_Center; }
    const auto& Offices() const noexcept { return m_Offices; }
    const Office* Find(std::uint32_t id) const noexcept {
        if (id) for (const auto& office : m_Offices) if (office.contactId == id) return &office;
        return nullptr;
    }
    bool SetCenter(HeadquartersPosition p) noexcept {
        if (!ValidHeadquartersPosition(p)) return false;
        for (const auto& office : m_Offices) if (office.contactId) return false;
        m_Center = p;
        m_HasCenter = true;
        return true;
    }
    bool Assign(std::uint32_t id, HeadquartersDuty duty, HeadquartersPosition p) noexcept {
        if (!id || !m_HasCenter || duty > HeadquartersDuty::Personnel ||
            !HeadquartersWithin(p, m_Center, 120.f, 25.f)) return false;
        Office* slot = nullptr;
        for (auto& office : m_Offices) {
            if (office.contactId == id) { slot = &office; continue; }
            if (!office.contactId) { if (!slot) slot = &office; continue; }
            if (HeadquartersWithin(p, office.position, 6.f, 3.f)) return false;
        }
        if (!slot) return false;
        *slot = {id, duty, p};
        return true;
    }
    bool Remove(std::uint32_t id) noexcept {
        if (id) for (auto& office : m_Offices) if (office.contactId == id) {
            office = {}; return true;
        }
        return false;
    }
    bool AtOffice(std::uint32_t id, HeadquartersPosition p) const noexcept {
        const auto* office = Find(id);
        return office && HeadquartersWithin(p, office->position, 3.f, 1.5f);
    }
    bool CanBriefAtOffice(std::uint32_t id, HeadquartersPosition player,
                          HeadquartersPosition actor, bool nativeReady) const noexcept {
        return nativeReady && AtOffice(id, player) && AtOffice(id, actor);
    }
private:
    bool m_HasCenter{};
    HeadquartersPosition m_Center{};
    std::array<Office, MaxOffices> m_Offices{};
};

} // namespace livingworld
