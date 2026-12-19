#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace livingworld {
enum class GangActivity : std::uint8_t { Follow, Relax, Party, Workout, Guard, Sleep };
constexpr const char* GangActivityName(GangActivity activity) noexcept {
    switch (activity) {
    case GangActivity::Follow: return "Follow CJ";
    case GangActivity::Relax: return "Relax";
    case GangActivity::Party: return "Party";
    case GangActivity::Workout: return "Workout";
    case GangActivity::Guard: return "Guard";
    case GangActivity::Sleep: return "Sleep";
    }
    return "Unknown";
}
struct GangMemberPlan {
    GangActivity daytime{GangActivity::Follow};
    GangActivity nighttime{GangActivity::Sleep};
    bool enabled{};
};
// Seven slots for existing recruited gang followers; not autonomous task AI yet.
class GangRoutine final {
public:
    static constexpr std::size_t MaxFollowers = 7;
    bool Assign(std::size_t slot, GangActivity daytime, GangActivity nighttime) noexcept {
        if (slot >= MaxFollowers || !Valid(daytime) || !Valid(nighttime)) return false;
        m_Plans[slot] = {daytime, nighttime, true};
        return true;
    }
    bool Clear(std::size_t slot) noexcept {
        if (slot >= MaxFollowers) return false;
        m_Plans[slot] = {};
        return true;
    }
    bool Restore(const std::array<GangMemberPlan, MaxFollowers>& plans) noexcept {
        for (const auto& plan : plans) if (!Valid(plan.daytime) || !Valid(plan.nighttime)) return false;
        m_Plans = plans;
        return true;
    }
    const std::array<GangMemberPlan, MaxFollowers>& Plans() const noexcept { return m_Plans; }
    GangActivity ActivityAt(std::size_t slot, unsigned hour) const noexcept {
        if (slot >= MaxFollowers || hour >= 24 || !m_Plans[slot].enabled) return GangActivity::Follow;
        return hour >= 8 && hour < 22 ? m_Plans[slot].daytime : m_Plans[slot].nighttime;
    }
private:
    static bool Valid(GangActivity a) noexcept { return a <= GangActivity::Sleep; }
    std::array<GangMemberPlan, MaxFollowers> m_Plans{};
};
} // namespace livingworld
