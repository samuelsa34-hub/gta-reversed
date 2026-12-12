#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace livingworld {

// Mark a real, reachable position in an existing game-world interior.
// These are virtual activity stations, not spawned physical furniture.
enum class HouseStation : std::uint8_t {
    Lounge, Television, VideoGames, Kitchen, Music, Fitness, Computer,
    Pool, PoolLoungers, BallGames, Barbecue, DiningRoom, Bedroom, Sofa,
    Cinema, LieutenantOffice, ExecutiveMeeting, GarageShowroom, PetPlay,
    Sauna, Spa, GuestSuite, Terrace, PrivateSuite
};

constexpr bool IsValidHouseStationValue(std::int64_t value) noexcept {
    return value >= 0 && value <= static_cast<std::int64_t>(HouseStation::PrivateSuite);
}

constexpr const char* HouseStationName(HouseStation kind) noexcept {
    switch (kind) {
    case HouseStation::Lounge: return "Lounge / relax";
    case HouseStation::Television: return "Watch TV";
    case HouseStation::VideoGames: return "PlayStation / gaming";
    case HouseStation::Kitchen: return "Kitchen / chat";
    case HouseStation::Music: return "Music / party";
    case HouseStation::Fitness: return "Workout area";
    case HouseStation::Computer: return "Computer / tablet";
    case HouseStation::Pool: return "Pool / swimming area";
    case HouseStation::PoolLoungers: return "Poolside loungers";
    case HouseStation::BallGames: return "Ball games";
    case HouseStation::Barbecue: return "Barbecue / grill";
    case HouseStation::DiningRoom: return "Dining / meals";
    case HouseStation::Bedroom: return "Bedroom / sleep";
    case HouseStation::Sofa: return "Sofa / resting";
    case HouseStation::Cinema: return "Private cinema";
    case HouseStation::LieutenantOffice: return "Lieutenants office";
    case HouseStation::ExecutiveMeeting: return "Private meeting";
    case HouseStation::GarageShowroom: return "Garage / car showroom";
    case HouseStation::PetPlay: return "Play with pet";
    case HouseStation::Sauna: return "Sauna";
    case HouseStation::Spa: return "Spa / wellness";
    case HouseStation::GuestSuite: return "Guest suite";
    case HouseStation::Terrace: return "Garden / terrace";
    case HouseStation::PrivateSuite: return "Private adult suite (non-explicit)";
    }
    return "Unknown";
}

struct HouseSpot {
    std::uint32_t id{};
    HouseStation type{HouseStation::Lounge};
    std::array<float, 3> point{};
};

constexpr bool CanRequestHouseAction(bool missionActive, bool onFoot, bool alive,
                                     float squaredDistance, float maximumMeters) noexcept {
    return !missionActive && onFoot && alive && squaredDistance >= 0.0f
        && squaredDistance <= maximumMeters * maximumMeters;
}

class HouseActivityPolicy final {
public:
    static constexpr std::size_t MaxSpots = 48;
    static constexpr float MaxHomeRadius = 120.f;
    static constexpr float MaxStationHeight = 25.f;

    bool HasHome() const noexcept { return m_HasHome; }
    const std::array<float, 3>& Home() const noexcept { return m_Home; }
    const std::vector<HouseSpot>& Spots() const noexcept { return m_Spots; }
    std::uint32_t NextId() const noexcept { return m_NextId; }

    bool SetHome(std::array<float, 3> home) {
        if (!Finite(home)) return false;
        m_Home = home;
        m_HasHome = true;
        m_Spots.clear(); // Old room stations must not move to a new home.
        m_NextId = 1;
        return true;
    }

    std::optional<std::uint32_t> AddSpot(HouseStation type, std::array<float, 3> point) {
        if (!m_HasHome || !Valid(type) || !Finite(point) || m_Spots.size() >= MaxSpots
            || m_NextId > 10000 || !NearHome(point, m_Home)) return std::nullopt;
        for (const auto& other : m_Spots) {
            if (DistanceSquared2D(point, other.point) < 1.f) return std::nullopt;
        }
        const auto id = m_NextId++;
        m_Spots.push_back({id, type, point});
        return id;
    }

    const HouseSpot* Find(std::uint32_t id) const {
        for (const auto& spot : m_Spots) if (spot.id == id) return &spot;
        return nullptr;
    }

    bool Restore(bool hasHome, std::array<float, 3> home,
                 const std::vector<HouseSpot>& spots, std::uint32_t nextId = 0) {
        if (spots.size() > MaxSpots || (hasHome && !Finite(home))
            || (!hasHome && !spots.empty())) return false;
        std::uint32_t highest = 0;
        for (std::size_t i = 0; i < spots.size(); ++i) {
            const auto& spot = spots[i];
            if (!spot.id || spot.id > 10000 || !Valid(spot.type) || !Finite(spot.point)
                || !NearHome(spot.point, home)) return false;
            for (std::size_t j = 0; j < i; ++j) {
                if (spots[j].id == spot.id ||
                    DistanceSquared2D(spots[j].point, spot.point) < 1.f) return false;
            }
            if (spot.id > highest) highest = spot.id;
        }
        const auto inferred = highest + 1;
        if (nextId && (nextId < inferred || nextId > 10001)) return false;
        m_HasHome = hasHome;
        m_Home = home;
        m_Spots = spots;
        m_NextId = nextId ? nextId : inferred;
        return true;
    }

private:
    static bool Valid(HouseStation t) noexcept { return IsValidHouseStationValue(static_cast<std::int64_t>(t)); }
    static bool Finite(const std::array<float, 3>& p) {
        for (const auto value : p) if (!std::isfinite(value)) return false;
        return true;
    }
    static float DistanceSquared2D(const std::array<float, 3>& a,
                                   const std::array<float, 3>& b) noexcept {
        const float dx = a[0] - b[0], dy = a[1] - b[1];
        return dx * dx + dy * dy;
    }
    static bool NearHome(const std::array<float, 3>& p,
                         const std::array<float, 3>& home) noexcept {
        return std::fabs(p[2] - home[2]) <= MaxStationHeight
            && DistanceSquared2D(p, home) <= MaxHomeRadius * MaxHomeRadius;
    }

    bool m_HasHome{};
    std::array<float, 3> m_Home{};
    std::vector<HouseSpot> m_Spots{};
    std::uint32_t m_NextId{1};
};

} // namespace livingworld
