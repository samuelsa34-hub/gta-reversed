#pragma once

#include "DebugModule.h"
#include "extensions/LivingWorld/GarageRegistry.h"
#include "extensions/LivingWorld/FleetBindings.h"
#include "extensions/LivingWorld/VehicleInteractionPolicy.h"
#include "extensions/LivingWorld/FacilitySandbox.h"
#include "extensions/LivingWorld/FacilityInterior.h"
#include "extensions/LivingWorld/HouseGuestManager.h"

#include <cstdint>
#include <string_view>

class CVehicle;
class CPed;

class LivingWorldGarageDebugModule final : public DebugModule {
public:
    using Fleet = livingworld::FleetBindings<CVehicle, CPed, livingworld::GarageRegistry::MaxRecords>;
    LivingWorldGarageDebugModule();
    ~LivingWorldGarageDebugModule() override;
    void Simulate() override;
    bool IsLivingWorld() const override { return true; }
    static const Fleet* GetFleet() noexcept { return s_Fleet; }
    void RenderMenuEntry() override;
    void RenderWindow() override;
    json Serialize() const override;
    void Deserialize(const json& state) override;
    std::string_view GetID() const override { return "LivingWorldGarageDebugModule"; }

private:
    bool m_IsOpen{};
    livingworld::GarageRegistry m_Garage{};
    Fleet m_Fleet{};
    inline static const Fleet* s_Fleet{};
    // On corrupt/unsupported input, round-trip the original JSON instead
    // of silently saving an empty registry over the user's vehicles.
    bool m_GarageReadOnly{};
    json m_UnreadableGarageState{};
    std::uint32_t m_SelectedId{};
    livingworld::VehicleSessionBindings<CVehicle> m_Cars{};
    CVehicle* SelectedCar() const noexcept;
    bool BindSessionCar(CVehicle* car, std::uint32_t id);
    void RenderVehicleInteractions();
    void RenderVehicleLife();
    void UpdateVehicleLife();
    std::array<livingworld::ServiceLocation,3> m_ServiceLocations{};
    int m_ServiceLocationType{};
    bool m_TrackDriving{};
    bool m_FuelCutoff{};
    bool m_TyreFailure{};
    void UpdatePoweredTrunk();
    std::uint32_t m_PoweredId{},m_PoweredStart{},m_PoweredLast{};
    bool m_PoweredOpen{};
    bool m_HaveSample{};
    std::uint32_t m_SampleId{}, m_SampleTime{};
    std::array<float,3> m_SamplePosition{};
    int m_SampleArea{};
    double m_LastSpeed{};
    int m_Component{};
    int m_EstateBay{};
    int m_TradePrice{10000};
    int m_PrimaryColor{};
    int m_SecondaryColor{};
    livingworld::FacilitySandbox m_FacilitySandbox{};
    livingworld::FacilityInterior m_FacilityInterior{};
    livingworld::HouseActivityPolicy m_CrewPreviewHome{};
    livingworld::HouseGuestManager m_CrewPreview{};
    int m_CrewPreviewArea{};
    void ClearCrewPreview();
    void UpdateCrewPreview();
    void StartCrewPreview();
    char m_TransportSearch[96]{};
    char m_Nickname[49]{"My car"};
    char m_Plate[13]{"LW-001"};
    char m_GarageName[33]{"Grove Street"};
    char m_TrunkItem[33]{"First aid"};
    int m_TrunkQuantity{1};
    std::string m_Status{"Register a vehicle to create a persistent garage record."};
};
