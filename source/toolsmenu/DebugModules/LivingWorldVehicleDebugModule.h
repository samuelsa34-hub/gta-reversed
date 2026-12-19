#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/VehicleCargo.h"
#include "extensions/LivingWorld/VehicleWorkshopPolicy.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class CVehicle;
class CPed;
class CPlayerPed;

// F7 "Living World - Vehicle Workshop": everything CJ can do around a vehicle.
// Cargo lives in the vehicle while it exists in this game session; a vehicle holding
// cargo is protected from being streamed out. LW-021: the vehicles are not saved by the
// game, so every cargo item (and every burial) is written into this module's save
// state; after a load or a UI reset the items come back as a "recovered" stash that the
// player moves into any vehicle. Nothing (money, weapons, cargo) is silently lost.
class LivingWorldVehicleDebugModule final : public DebugModule {
public:
    LivingWorldVehicleDebugModule();
    LivingWorldVehicleDebugModule(const LivingWorldVehicleDebugModule&) = delete;
    LivingWorldVehicleDebugModule& operator=(const LivingWorldVehicleDebugModule&) = delete;
    ~LivingWorldVehicleDebugModule() override;

    // True if the workshop made this vehicle a mission vehicle only to keep
    // its cargo in the world, so other tools must not treat it as script-owned.
    static bool IsKeptForCargo(const CVehicle* vehicle) noexcept;

    void Simulate() override;
    bool IsLivingWorld() const override { return true; }
    void RenderMenuEntry() override;
    void RenderWindow() override;
    std::string_view GetID() const override { return "LivingWorldVehicleDebugModule"; }
    json Serialize() const override;
    void Deserialize(const json& state) override;

private:
    static constexpr std::size_t MaxTracked = 16;
    static constexpr std::size_t MaxBurials = 16;

    // Fixed slots: the game keeps the address of `vehicle` (registered reference).
    struct Tracked {
        CVehicle* vehicle{};
        livingworld::VehicleClass kind{livingworld::VehicleClass::Unknown};
        livingworld::CargoHold boot{}, glovebox{}, roof{}, saddlebags{};
        std::uint8_t originalCreatedBy{};
        bool protectedByUs{};
        bool HasCargo() const { return !boot.Empty() || !glovebox.Empty() || !roof.Empty() || !saddlebags.Empty(); }
    };
    struct Burial {
        float x{}, y{}, z{};
        std::uint32_t model{};
    };

    // Target and tracking.
    CVehicle* FindTarget(CPlayerPed* player) const;
    Tracked* Track(CVehicle* vehicle);
    Tracked* Find(const CVehicle* vehicle);
    void UpdateProtection(Tracked& t);
    void ReleaseSlot(Tracked& t);
    bool HasItem(const Tracked& t, livingworld::CargoKind kind) const;
    bool ConsumeItem(Tracked& t, livingworld::CargoKind kind);

    // Timed actions.
    bool Begin(livingworld::WorkshopAction action, Tracked& t, CPlayerPed* player, bool crouch);
    void Complete();
    void Cancel(const char* reason);

    // UI sections.
    void RenderStatus(CVehicle* vehicle, livingworld::VehicleZone zone);
    void RenderExterior(Tracked& t, livingworld::VehicleZone zone, CPlayerPed* player);
    void RenderDoorsAndWheels(Tracked& t, livingworld::VehicleZone zone, float lx, float ly, CPlayerPed* player);
    void RenderInside(Tracked& t, CPlayerPed* player);
    void RenderHold(Tracked& t, livingworld::CargoHold& hold, CPlayerPed* player, bool canUseRealCargo);
    void RenderBodies(Tracked& t, livingworld::VehicleZone zone, CPlayerPed* player);

    inline static LivingWorldVehicleDebugModule* s_Instance{};
    bool m_IsOpen{};
    std::array<Tracked, MaxTracked> m_Tracked{};
    std::vector<Burial> m_Burials{};
    std::vector<livingworld::CargoItem> m_Recovered{}; // LW-021: cargo restored from a save or UI reset
    void RenderRecovered(CVehicle* vehicle);

    // Running timed action.
    livingworld::WorkshopProgress m_Progress{};
    std::size_t m_ProgressSlot{};
    livingworld::DoorIndex m_ProgressDoor{livingworld::DoorIndex::LeftFront};
    livingworld::WheelIndex m_ProgressWheel{livingworld::WheelIndex::FrontLeft};
    int m_ProgressColour1{}, m_ProgressColour2{};
    CPed* m_ProgressBody{};           // registered reference while loading a body
    std::size_t m_ProgressBurial{};

    // UI inputs.
    int m_Colour1{1}, m_Colour2{1};
    int m_CashAmount{1000};
    int m_ItemKind{};
    int m_ItemQuantity{1};
    char m_ItemLabel[33]{};
    int m_SelectedItem{-1};
    std::string m_Status{"Walk up to a vehicle: actions depend on where CJ stands."};
};
