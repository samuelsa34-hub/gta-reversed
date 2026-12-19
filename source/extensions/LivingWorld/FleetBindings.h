#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace livingworld {

// Owns stable reference slots, not the native entities. The garage module
// registers and releases the references on the game thread.
template<class Car, class Driver, std::size_t Capacity = 32>
class FleetBindings final {
public:
    struct Entry {
        std::uint32_t id{};
        Car* car{};
        Driver* driver{};
    };
    FleetBindings() = default;
    FleetBindings(const FleetBindings&) = delete;
    FleetBindings& operator=(const FleetBindings&) = delete;
    const auto& Entries() const noexcept { return m_Entries; }
    const Entry* Find(std::uint32_t id) const noexcept {
        if (id) for (const auto& e : m_Entries) if (e.id == id) return &e;
        return nullptr;
    }
    template<class Register, class Release>
    bool Bind(std::uint32_t id, Car* car, Driver* driver, Register reg, Release release) {
        if (!id || !car || !driver || Find(id)) return false;
        for (const auto& e : m_Entries)
            if (e.car == car || e.driver == driver) return false;
        for (auto& e : m_Entries) {
            if (e.id) continue;
            e = {id, car, driver};
            reg(e.car);
            reg(e.driver);
            if (!e.car || !e.driver) { Clear(id, release); return false; }
            return true;
        }
        return false;
    }
    template<class Release>
    bool Clear(std::uint32_t id, Release release) {
        if (id) for (auto& e : m_Entries) if (e.id == id) {
            if (e.car) release(e.car);
            if (e.driver) release(e.driver);
            e = {};
            return true;
        }
        return false;
    }
    template<class Release>
    void ClearAll(Release release) {
        for (auto& e : m_Entries) if (e.id) Clear(e.id, release);
    }
    template<class Release>
    void Prune(Release release) {
        for (auto& e : m_Entries)
            if (e.id && (!e.car || !e.driver)) Clear(e.id, release);
    }
    // score returns squared distance for an eligible observed car, or -1.
    template<class Score>
    const Entry* Choose(Score score, float maxDistance) const {
        if (!std::isfinite(maxDistance) || maxDistance < 0.f) return nullptr;
        const Entry* best = nullptr;
        float bestScore = maxDistance * maxDistance;
        for (const auto& e : m_Entries) {
            if (!e.id || !e.car || !e.driver) continue;
            const float s = score(e);
            if (!std::isfinite(s) || s < 0.f || s > bestScore) continue;
            if (!best || s < bestScore || e.id < best->id) {
                best = &e;
                bestScore = s;
            }
        }
        return best;
    }
private:
    std::array<Entry, Capacity> m_Entries{};
};

} // namespace livingworld
