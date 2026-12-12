#pragma once
#include <array>
#include <cstdint>
namespace livingworld {
enum class SmartDevice : std::uint8_t { Phone, Tablet, Computer, TV, Headphones };
enum class WorkoutKind : std::uint8_t { Cardio, Strength, Mobility };
constexpr const char* SmartDeviceName(SmartDevice device) noexcept {
    switch (device) {
    case SmartDevice::Phone: return "Phone";
    case SmartDevice::Tablet: return "Tablet";
    case SmartDevice::Computer: return "Computer";
    case SmartDevice::TV: return "TV";
    case SmartDevice::Headphones: return "Headphones";
    }
    return "Unknown";
}
struct LifestyleSnapshot {
    std::array<std::uint32_t, 5> deviceMinutes{};
    std::array<std::uint32_t, 3> workoutMinutes{};
};
// Metadata progression; does NOT alter CJ's model or GTA stats.
class LifestyleProgress final {
public:
    bool UseDevice(SmartDevice device, std::uint32_t minutes) noexcept {
        const auto idx = static_cast<std::uint8_t>(device);
        if (idx >= m_State.deviceMinutes.size() || !ValidMinutes(minutes) ||
            m_State.deviceMinutes[idx] > MaxTotalMinutes - minutes) return false;
        m_State.deviceMinutes[idx] += minutes;
        return true;
    }
    bool Train(WorkoutKind workout, std::uint32_t minutes) noexcept {
        const auto idx = static_cast<std::uint8_t>(workout);
        if (idx >= m_State.workoutMinutes.size() || !ValidMinutes(minutes) ||
            m_State.workoutMinutes[idx] > MaxTotalMinutes - minutes) return false;
        m_State.workoutMinutes[idx] += minutes;
        return true;
    }
    bool Restore(const LifestyleSnapshot& value) noexcept {
        for (const auto v : value.deviceMinutes) if (v > MaxTotalMinutes) return false;
        for (const auto v : value.workoutMinutes) if (v > MaxTotalMinutes) return false;
        m_State = value;
        return true;
    }
    const LifestyleSnapshot& State() const noexcept { return m_State; }
    std::uint32_t FitnessLevel() const noexcept {
        std::uint64_t total = 0;
        for (auto minutes : m_State.workoutMinutes) total += minutes;
        return static_cast<std::uint32_t>(total / 60);
    }
    static constexpr std::uint32_t MaxTotalMinutes = 1'000'000;
private:
    static constexpr bool ValidMinutes(std::uint32_t minutes) noexcept { return minutes > 0 && minutes <= 120; }
    LifestyleSnapshot m_State{};
};
} // namespace livingworld
