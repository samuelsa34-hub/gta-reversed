#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace livingworld {

struct VehicleAccessReading {
    bool exactIdentity{}, safePlayer{}, safeCar{}, sameArea{}, stopped{}, empty{};
    bool transportIdle{}, ordinaryLock{}, componentPresent{}, componentIntact{};
    float distanceSquared{}, heightDifference{};
};

inline bool CanAccessVehicle(VehicleAccessReading r) noexcept {
    return r.exactIdentity && r.safePlayer && r.safeCar && r.sameArea &&
        r.stopped && r.empty && r.transportIdle && r.ordinaryLock &&
        r.componentPresent && r.componentIntact &&
        std::isfinite(r.distanceSquared) && r.distanceSquared >= 0.f &&
        r.distanceSquared <= 6.25f && std::isfinite(r.heightDifference) &&
        std::fabs(r.heightDifference) <= 1.8f;
}

inline bool CanAccessCargo(VehicleAccessReading r, bool unlocked, float opening) noexcept {
    return CanAccessVehicle(r) && unlocked && std::isfinite(opening) &&
        opening >= 0.75f && opening <= 1.01f;
}

// Fixed-address native reference slots; never moved or serialized.
// Reg must null the pointer if the engine fails to register it.
template<class Car, std::size_t Capacity = 32>
class VehicleSessionBindings final {
public:
    struct Entry { std::uint32_t id{}; Car* car{}; };
    VehicleSessionBindings() = default;
    VehicleSessionBindings(const VehicleSessionBindings&) = delete;
    VehicleSessionBindings& operator=(const VehicleSessionBindings&) = delete;
    const auto& Entries() const noexcept { return m_Entries; }
    Car* Find(std::uint32_t id) const noexcept {
        if (id) for (const auto& e : m_Entries) if (e.id == id) return e.car;
        return nullptr;
    }
    std::uint32_t IdOf(const Car* car) const noexcept {
        if (car) for (const auto& e : m_Entries) if (e.car == car) return e.id;
        return 0;
    }
    template<class Register>
    bool Bind(std::uint32_t id, Car* car, Register reg) {
        Prune();
        if (!id || !car || Find(id) || IdOf(car)) return false;
        for (auto& e : m_Entries) {
            if (e.car) continue;
            e = {id, car};
            reg(e.car);
            if (!e.car) { e = {}; return false; }
            return true;
        }
        return false;
    }
    template<class Release>
    bool Clear(std::uint32_t id, Release rel) {
        if (id) for (auto& e : m_Entries) if (e.id == id) {
            if (e.car) rel(e.car);
            e = {};
            return true;
        }
        return false;
    }
    template<class Release>
    void ClearAll(Release rel) {
        for (auto& e : m_Entries) if (e.id) Clear(e.id, rel);
    }
    void Prune() noexcept {
        for (auto& e : m_Entries) if (!e.car) e = {};
    }
private:
    std::array<Entry, Capacity> m_Entries{};
};

} // namespace livingworld
