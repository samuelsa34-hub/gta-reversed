#pragma once
#include "VehicleRolePolicy.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace livingworld {

// What can be stored in a vehicle. Weapons, cash and bodies are real game
// state (CJ's weapons, CJ's money, a dead ped removed from the world); the
// others are inventory records used by the vehicle workshop and the story.
enum class CargoKind : std::uint8_t {
    Weapon,      // detail = eWeaponType, quantity = ammo
    Cash,        // quantity = dollars
    Drugs,       // quantity = packs
    SportsGear,  // quantity = items (basketballs, footballs...)
    Toolkit,     // needed for door/windscreen/engine/full repairs
    SpareWheel,  // consumed when changing a wheel
    Shovel,      // needed to bury or dig up a body
    Body,        // detail = ped model id, quantity = 1
    Misc
};
inline constexpr std::size_t CargoKindCount = 9;

enum class CargoCompartment : std::uint8_t { Boot, Glovebox, RoofRack, Saddlebags };

constexpr const char* CargoKindName(CargoKind kind) noexcept {
    switch (kind) {
    case CargoKind::Weapon: return "Weapon";
    case CargoKind::Cash: return "Cash";
    case CargoKind::Drugs: return "Drugs";
    case CargoKind::SportsGear: return "Sports gear";
    case CargoKind::Toolkit: return "Toolkit";
    case CargoKind::SpareWheel: return "Spare wheel";
    case CargoKind::Shovel: return "Shovel";
    case CargoKind::Body: return "Body";
    case CargoKind::Misc: return "Misc";
    }
    return "Unknown";
}

constexpr const char* CargoCompartmentName(CargoCompartment c) noexcept {
    switch (c) {
    case CargoCompartment::Boot: return "Boot";
    case CargoCompartment::Glovebox: return "Glovebox";
    case CargoCompartment::RoofRack: return "Roof rack";
    case CargoCompartment::Saddlebags: return "Saddlebags";
    }
    return "Unknown";
}

// Volume units available per vehicle class and compartment (0 = none).
constexpr std::uint32_t CargoCapacity(VehicleClass vehicle, CargoCompartment c) noexcept {
    switch (vehicle) {
    case VehicleClass::RoadCar:
        return c == CargoCompartment::Boot ? 60u : c == CargoCompartment::Glovebox ? 4u
             : c == CargoCompartment::RoofRack ? 20u : 0u;
    case VehicleClass::Motorbike: return c == CargoCompartment::Saddlebags ? 8u : 0u;
    case VehicleClass::Boat: return c == CargoCompartment::Boot ? 40u : 0u;
    case VehicleClass::Helicopter: return c == CargoCompartment::Boot ? 30u : 0u;
    case VehicleClass::Plane: return c == CargoCompartment::Boot ? 60u : 0u;
    case VehicleClass::Trailer: return c == CargoCompartment::Boot ? 200u : 0u;
    default: return 0u;
    }
}

// Weapon ids follow eWeaponType. 19-21 do not exist; 40 (detonator) only
// works together with satchels already carried, so it is not storable.
constexpr bool IsStorableWeapon(std::uint32_t type) noexcept {
    return (type >= 1 && type <= 18) || (type >= 22 && type <= 46 && type != 40);
}

constexpr const char* WeaponDisplayName(std::uint32_t type) noexcept {
    switch (type) {
    case 1: return "Brass knuckles"; case 2: return "Golf club"; case 3: return "Nightstick";
    case 4: return "Knife"; case 5: return "Baseball bat"; case 6: return "Shovel (weapon)";
    case 7: return "Pool cue"; case 8: return "Katana"; case 9: return "Chainsaw";
    case 10: case 11: case 12: case 13: return "Novelty item"; case 14: return "Flowers";
    case 15: return "Cane"; case 16: return "Grenades"; case 17: return "Tear gas";
    case 18: return "Molotovs"; case 22: return "Pistol"; case 23: return "Silenced pistol";
    case 24: return "Desert Eagle"; case 25: return "Shotgun"; case 26: return "Sawn-off shotgun";
    case 27: return "Combat shotgun"; case 28: return "Micro SMG"; case 29: return "SMG";
    case 30: return "AK-47"; case 31: return "M4"; case 32: return "Tec-9";
    case 33: return "Country rifle"; case 34: return "Sniper rifle"; case 35: return "Rocket launcher";
    case 36: return "Heat-seeking rocket launcher"; case 37: return "Flamethrower";
    case 38: return "Minigun"; case 39: return "Satchel charges"; case 41: return "Spray can";
    case 42: return "Fire extinguisher"; case 43: return "Camera"; case 44: return "Night vision";
    case 45: return "Thermal goggles"; case 46: return "Parachute";
    default: return "Weapon";
    }
}

struct CargoItem {
    CargoKind kind{CargoKind::Misc};
    std::uint32_t detail{};
    std::uint32_t quantity{};
    std::string label{};
};

inline constexpr std::uint32_t MaxCashPerStack = 10'000'000u;
inline constexpr std::uint32_t MaxAmmoPerStack = 9'999u;
inline constexpr std::uint32_t MaxUnitsPerStack = 999u;
inline constexpr std::uint32_t BodyVolume = 40u;

// Volume used by a stack. Weapons take room per gun, not per bullet.
constexpr std::uint32_t CargoVolume(CargoKind kind, std::uint32_t quantity) noexcept {
    switch (kind) {
    case CargoKind::Weapon: return 4u;
    case CargoKind::Cash: return quantity == 0 ? 0u : 1u + (quantity - 1u) / 50'000u; // 1 unit per $50k
    case CargoKind::Drugs: return quantity;
    case CargoKind::SportsGear: return 3u * quantity;
    case CargoKind::Toolkit: return 6u * quantity;
    case CargoKind::SpareWheel: return 12u * quantity;
    case CargoKind::Shovel: return 6u * quantity;
    case CargoKind::Body: return BodyVolume * quantity;
    case CargoKind::Misc: return quantity;
    }
    return quantity;
}

constexpr bool CargoAllowedIn(CargoKind kind, CargoCompartment c) noexcept {
    switch (c) {
    case CargoCompartment::Boot: return true;
    case CargoCompartment::Glovebox:
        return kind == CargoKind::Weapon || kind == CargoKind::Cash ||
               kind == CargoKind::Drugs || kind == CargoKind::Misc;
    case CargoCompartment::RoofRack:
        return kind == CargoKind::SportsGear || kind == CargoKind::SpareWheel ||
               kind == CargoKind::Shovel || kind == CargoKind::Misc;
    case CargoCompartment::Saddlebags:
        return kind != CargoKind::Body && kind != CargoKind::SpareWheel;
    }
    return false;
}

inline std::string DefaultCargoLabel(CargoKind kind, std::uint32_t detail) {
    if (kind == CargoKind::Weapon) return WeaponDisplayName(detail);
    if (kind == CargoKind::Body) return "Body (ped model " + std::to_string(detail) + ")";
    return CargoKindName(kind);
}

// One compartment of one vehicle. Pure bookkeeping: the caller performs the
// matching game action (take the weapon from CJ, remove the ped, ...) only
// after CanAdd/Add succeeded, and undoes nothing on failure.
class CargoHold final {
public:
    static constexpr std::size_t MaxStacks = 24;

    CargoHold() = default;
    CargoHold(VehicleClass vehicle, CargoCompartment compartment) noexcept
        : m_Compartment(compartment), m_Capacity(CargoCapacity(vehicle, compartment)) {}

    CargoCompartment Compartment() const noexcept { return m_Compartment; }
    std::uint32_t Capacity() const noexcept { return m_Capacity; }
    std::uint32_t Used() const noexcept {
        std::uint32_t used = 0;
        for (const auto& item : m_Items) used += CargoVolume(item.kind, item.quantity);
        return used;
    }
    std::uint32_t Free() const noexcept { return m_Capacity - std::min(m_Capacity, Used()); }
    bool Empty() const noexcept { return m_Items.empty(); }
    const std::vector<CargoItem>& Items() const noexcept { return m_Items; }

    bool CanAdd(CargoKind kind, std::uint32_t detail, std::uint32_t quantity) const {
        if (!m_Capacity || !quantity || !CargoAllowedIn(kind, m_Compartment) || !ValidDetail(kind, detail))
            return false;
        if (kind == CargoKind::Body && quantity != 1) return false;
        const auto index = FindStack(kind, detail);
        const std::uint64_t merged = static_cast<std::uint64_t>(quantity) +
            (index ? m_Items[*index].quantity : 0u);
        if (merged > StackLimit(kind)) return false;
        if (!index && m_Items.size() >= MaxStacks) return false;
        const auto before = index ? CargoVolume(kind, m_Items[*index].quantity) : 0u;
        const auto after = CargoVolume(kind, static_cast<std::uint32_t>(merged));
        return Used() - before + after <= m_Capacity;
    }

    bool Add(CargoKind kind, std::uint32_t detail, std::uint32_t quantity, std::string label = {}) {
        if (!CanAdd(kind, detail, quantity)) return false;
        if (const auto index = FindStack(kind, detail)) {
            m_Items[*index].quantity += quantity;
            return true;
        }
        if (label.empty() || label.size() > 32) label = DefaultCargoLabel(kind, detail);
        m_Items.push_back({kind, detail, quantity, std::move(label)});
        return true;
    }

    // Removes up to `quantity` from stack `index`; returns what was removed.
    std::optional<CargoItem> Take(std::size_t index, std::uint32_t quantity) {
        if (index >= m_Items.size() || !quantity) return std::nullopt;
        auto& item = m_Items[index];
        CargoItem taken = item;
        taken.quantity = std::min(quantity, item.quantity);
        item.quantity -= taken.quantity;
        if (!item.quantity) m_Items.erase(m_Items.begin() + static_cast<std::ptrdiff_t>(index));
        return taken;
    }

    std::optional<std::size_t> FindKind(CargoKind kind) const noexcept {
        for (std::size_t i = 0; i < m_Items.size(); ++i)
            if (m_Items[i].kind == kind) return i;
        return std::nullopt;
    }
    bool Has(CargoKind kind) const noexcept { return FindKind(kind).has_value(); }
    std::uint32_t Count(CargoKind kind) const noexcept {
        std::uint32_t total = 0;
        for (const auto& item : m_Items) if (item.kind == kind) total += item.quantity;
        return total;
    }

private:
    static constexpr std::uint32_t StackLimit(CargoKind kind) noexcept {
        return kind == CargoKind::Cash ? MaxCashPerStack
             : kind == CargoKind::Weapon ? MaxAmmoPerStack
             : kind == CargoKind::Body ? 1u : MaxUnitsPerStack;
    }
    static constexpr bool ValidDetail(CargoKind kind, std::uint32_t detail) noexcept {
        if (kind == CargoKind::Weapon) return IsStorableWeapon(detail);
        if (kind == CargoKind::Body) return detail > 0 && detail < 20000;
        return detail == 0;
    }
    // Bodies never stack; weapons stack per weapon type; others per kind.
    std::optional<std::size_t> FindStack(CargoKind kind, std::uint32_t detail) const noexcept {
        if (kind == CargoKind::Body) return std::nullopt;
        for (std::size_t i = 0; i < m_Items.size(); ++i)
            if (m_Items[i].kind == kind && m_Items[i].detail == detail) return i;
        return std::nullopt;
    }

    CargoCompartment m_Compartment{CargoCompartment::Boot};
    std::uint32_t m_Capacity{};
    std::vector<CargoItem> m_Items{};
};

// LW-021: cargo must survive saves, loads and UI resets even though the vehicles that
// held it are not saved by the game. The module writes every item (all vehicles plus
// the recovered stash) into its save state; on restore the items come back as a
// recovered stash that the player moves into any vehicle.
constexpr bool ValidCargoItem(CargoKind kind, std::uint32_t detail, std::uint32_t quantity) noexcept {
    if (static_cast<std::size_t>(kind) >= CargoKindCount || quantity == 0) return false;
    switch (kind) {
    case CargoKind::Weapon: return IsStorableWeapon(detail) && quantity <= MaxAmmoPerStack;
    case CargoKind::Cash: return quantity <= MaxCashPerStack;
    case CargoKind::Body: return quantity == 1;
    default: return quantity <= MaxUnitsPerStack;
    }
}

inline void AppendItems(std::vector<CargoItem>& out, const CargoHold& hold) {
    out.insert(out.end(), hold.Items().begin(), hold.Items().end());
}

//! Moves every stash item that fits into `hold`; the rest stays in the stash. Returns stacks moved.
inline std::size_t MoveInto(CargoHold& hold, std::vector<CargoItem>& stash) {
    std::size_t moved = 0;
    for (auto it = stash.begin(); it != stash.end();) {
        if (hold.Capacity() && hold.Add(it->kind, it->detail, it->quantity, it->label)) {
            it = stash.erase(it);
            ++moved;
        } else {
            ++it;
        }
    }
    return moved;
}

} // namespace livingworld
