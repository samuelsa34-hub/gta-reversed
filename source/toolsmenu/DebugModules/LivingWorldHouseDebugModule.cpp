#include "StdInc.h"
#include "extensions/LivingWorld/LivingWorldRuntime.h"
#include "LivingWorldHouseDebugModule.h"
#include "LivingWorldDirectorDebugModule.h"
#include "extensions/LivingWorld/ChauffeurService.h"
#include "extensions/LivingWorld/HqConvoyOrder.h"
#include "extensions/LivingWorld/HouseSocialRuntime.h"
#include "extensions/LivingWorld/HomeGuestPolicy.h"
#include "Pools/Pools.h"
#include "Pools/ObjectPool.h"
#include "Object.h"
#include "Entity.h"
#include "PlayerPed.h"
#include "Streaming.h"
#include "ModelInfo.h"
#include "World.h"
#include "Garages.h"
#include "PointLights.h"
#include "ColModel.h"
#include "TaskManager.h"
#include "Glass.h"
#include "Clock.h"
#include "CollisionData.h"
#include "ColTriangle.h"

#include <imgui.h>
#include <array>
#include <iterator>
#include <cstdint>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

using namespace livingworld;

namespace {
bool NearHouse(const CPlayerPed* player, const HouseActivityPolicy& house) {
    if (!player || !house.HasHome() || player->bInVehicle) return false;
    const auto p = player->GetPosition();
    const auto centre = house.Home();
    const float dx = p.x - centre[0];
    const float dy = p.y - centre[1];
    return std::fabs(p.z - centre[2]) <= 25.f && dx * dx + dy * dy <= sq(120.f);
}

// Explains why no recruited follower could receive a house task, without
// issuing any task. The most global reason wins (lowest enum value).
std::string ExplainGangRefusal(CPlayerPed* player, const HouseActivityPolicy& house) {
    if (!player) return "Player unavailable.";
    if (!house.HasHome()) return "Mark the house centre first.";
    if (house.Spots().empty()) return "Mark at least one activity station first.";
    if (!NearHouse(player, house)) return "CJ must be on foot within 120m of the house centre.";
    auto worst = HouseTaskBlock::NotEligible;
    bool anyFollower = false;
    std::size_t slot = 0;
    for (auto* follower : player->GetPlayerGroup().GetMembership().GetFollowers()) {
        anyFollower = true;
        const auto& spot = house.Spots()[slot++ % house.Spots().size()];
        const auto block = CheckGangHouseActivity(follower, player, spot);
        if (block != HouseTaskBlock::None && block < worst) worst = block;
    }
    if (!anyFollower) return "Recruit gang members first (no follower in CJ's group).";
    return HouseTaskBlockMessage(worst);
}
}

namespace {
CObject* FindNearestObject(CPlayerPed* player, const HouseSpot& station, int expectedModel = -1) {
    auto* pool = GetObjectPool();
    if (!pool || !player || player->bInVehicle) return nullptr;
    CObject* best{};
    float bestDistance = 9.f;
    const auto playerPos = player->GetPosition();
    for (auto& obj : pool->GetAllValid()) {
        if (obj.objectFlags.bDoNotRender || obj.GetAreaCode() != player->GetAreaCode() ||
            (expectedModel >= 0 && static_cast<int>(obj.GetModelIndex()) != expectedModel)) continue;
        const auto p = obj.GetPosition();
        const float dx = p.x - playerPos.x;
        const float dy = p.y - playerPos.y;
        const float sx = p.x - station.point[0];
        const float sy = p.y - station.point[1];
        const float distSq = dx * dx + dy * dy;
        if (distSq < bestDistance && sx * sx + sy * sy <= 9.f
            && std::fabs(p.z - playerPos.z) <= 2.f
            && std::fabs(p.z - station.point[2]) <= 2.f) {
            bestDistance = distSq;
            best = &obj;
        }
    }
    return best;
}
}

namespace {
// These adapters are restricted to ordinary game-owned dynamic objects;
// no script/mission, temporary, pickup, attached or garage object is mutated.
bool OrdinaryHouseProp(const CObject& obj) {
    return obj.m_nObjectType == OBJECT_GAME && !obj.objectFlags.bIsPickup &&
        !obj.m_pAttachedTo && !obj.objectFlags.bDoNotRender &&
        obj.m_nGarageDoorGarageIndex < 0 && obj.GetIsVisible();
}

bool CanBreakHousePane(CObject& obj) {
    if (!OrdinaryHouseProp(obj) || obj.objectFlags.bGlassBrokenAltogether ||
        !obj.GetUsesCollision() || !CGlass::IsObjectGlass(&obj)) return false;
    const auto* model=obj.GetColModel();
    const auto* cd=model ? model->m_pColData : nullptr;
    if (!cd || cd->m_nNumTriangles != 2 || !cd->m_pVertices || !cd->m_pTriangles) return false;
    // CGlass reads vertices 0..3. Require both triangles to reference exactly those four.
    unsigned mask=0;
    for (unsigned t=0;t<2;++t) {
        const auto& tri=cd->m_pTriangles[t];
        for (auto v:tri.m_vertIndices) {
            if (v>3) return false;
            mask|=1u<<v;
        }
    }
    return mask==15u;
}

bool IsNativeHingedDoor(const CObject& obj) {
    return OrdinaryHouseProp(obj) && obj.GetUsesCollision() &&
        obj.physicalFlags.bDisableMoveForce && !obj.physicalFlags.bDisableCollisionForce &&
        std::isfinite(obj.m_fDoorStartAngle) && std::fabs(obj.m_fDoorStartAngle)<7.f &&
        std::isfinite(obj.GetHeading()) && !obj.objectFlags.bIsBroken;
}

float DoorAngleDelta(const CObject& obj) {
    return std::remainder(obj.GetHeading()-obj.m_fDoorStartAngle,6.28318530718f);
}
} // namespace

LivingWorldHouseDebugModule::~LivingWorldHouseDebugModule() {
    ClearHouseholdBindings();
    ClearBoundObject();
    ClearEstateProps();
    m_Guests.Release(nullptr, m_House, false);
}

void LivingWorldHouseDebugModule::ClearBoundObject() {
    CEntity::SafeCleanUpRef(m_BoundObject);
    m_BoundObject = nullptr;
    m_BoundSpot = 0;
}

void LivingWorldHouseDebugModule::ClearHouseholdBinding(HouseholdBinding& binding) {
    CEntity::SafeCleanUpRef(binding.object);
    binding.object = nullptr;
    binding.item = 0;
    binding.model = 0;
}

void LivingWorldHouseDebugModule::ClearHouseholdBindings() {
    for (auto& b : m_HouseholdBindings) ClearHouseholdBinding(b);
}

bool LivingWorldHouseDebugModule::ValidHouseholdBinding(const HouseholdBinding& b) const {
    const auto* item = m_Household.Find(b.item);
    const auto* spot = item ? m_House.Find(item->station) : nullptr;
    auto* player = FindPlayerPed();
    if (!item || !spot || !b.object || !player || m_ReadOnly ||
        !NearHouse(player, m_House) || !player->IsAlive() ||
        player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN || CTheScripts::IsPlayerOnAMission() ||
        static_cast<unsigned>(player->GetAreaCode()) != item->area ||
        static_cast<unsigned>(b.object->GetAreaCode()) != item->area ||
        static_cast<unsigned>(b.object->GetModelIndex()) != b.model ||
        b.object->objectFlags.bDoNotRender) return false;
    const auto p = b.object->GetPosition();
    const float dx = p.x - spot->point[0], dy = p.y - spot->point[1];
    return std::isfinite(dx) && std::isfinite(dy) &&
        dx*dx + dy*dy <= 9.f && std::fabs(p.z - spot->point[2]) <= 2.f;
}

std::size_t LivingWorldHouseDebugModule::AssignFollowers() {
    auto* player = FindPlayerPed();
    if (!player || CTheScripts::IsPlayerOnAMission() || !NearHouse(player, m_House)
        || m_House.Spots().empty()) return 0;
    std::size_t sent = 0;
    std::size_t slot = 0;
    for (auto* follower : player->GetPlayerGroup().GetMembership().GetFollowers()) {
        const auto& spot = m_House.Spots()[slot % m_House.Spots().size()];
        if (RequestGangHouseActivity(follower, player, spot)) ++sent;
        ++slot;
    }
    m_CommandsSent += sent;
    return sent;
}

void LivingWorldHouseDebugModule::Simulate() {
    for (auto& b : m_HouseholdBindings) if (b.item && !ValidHouseholdBinding(b)) ClearHouseholdBinding(b);
    if (m_ReadOnly) {
        ClearEstateProps();
        m_Lift.Reset();
        m_HomeSession.Cancel();
        m_HouseClock.Reset();
        if (m_Guests.Active()) m_Guests.Release(nullptr, m_House, false);
        return;
    }
    auto* routinePlayer=FindPlayerPed();
    const bool localRoutine=(m_AutoPets||m_AutoClean) && routinePlayer &&
        NearHouse(routinePlayer,m_House) && routinePlayer->IsAlive() &&
        routinePlayer->GetWantedLevel()==eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission();
    if (m_HouseClock.Observe(static_cast<int>(CClock::GetGameClockHours())*60+
        static_cast<int>(CClock::GetGameClockMinutes()),localRoutine)) {
        m_Household.RoutineHour(m_AutoPets,m_AutoClean,static_cast<int>(routinePlayer->GetAreaCode()));
    }
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    m_Utilities.Tick(now,HomeUtilityContext(),m_HomeLife);
    UpdateEstateProps(now);
    UpdateEstateLift(now);
    if(m_HomeSession.Active()) {
        const bool safe=HomeLifeSafe(m_HomeSession.Id(),m_HomeSession.Area())&&EstateActivityReady();
        if(m_HomeSession.Update(now,safe,m_HomeLife))m_Status="Home activity completed; virtual resources and wellness updated.";
        else if(!m_HomeSession.Active())m_Status="Home activity cancelled; no effects applied.";
    }
    if(!m_HomeSession.Active())m_ActivityProp=-1;
    const bool previouslyActive = m_Guests.Active();
    if (CTheScripts::IsPlayerOnAMission() && (m_Guests.Active() || m_Guests.Pending())) {
        m_Guests.Release(nullptr, m_House, false); // LW-023: guests handed back to the game
        m_Status = "An original mission started: temporary guests were released.";
    }
    m_Guests.Update(FindPlayerPed(), m_House, now);
    if (m_Guests.Pending() && m_Guests.PumpPending(FindPlayerPed(), m_House, now)) {
        m_Status = "Guests arrived once their models finished streaming.";
    }
    if (previouslyActive && !m_Guests.Active()) {
        m_Status = "Estate guest session ended; NPC ownership returned to GTA.";
    }
    if (m_Guests.Active() &&
        (!m_HasGuestDispatch || static_cast<std::uint32_t>(now - m_LastGuestDispatchMs) >= 30'000u)) {
        m_LastGuestDispatchMs = now;
        m_HasGuestDispatch = true;
        m_CommandsSent += m_Guests.Dispatch(m_House);
    }
    if (m_PartyEnabled &&
        (!m_HasDispatched || static_cast<std::uint32_t>(now - m_LastDispatchMs) >= 30'000u)) {
        m_LastDispatchMs = now;
        m_HasDispatched = true;
        AssignFollowers();
    }
}

void LivingWorldHouseDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - House Party", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldHouseDebugModule::RenderWindow() {
    if (!m_IsOpen) return;
    if (livingworld::runtime::RenderBlockedWindow("Living World - House Party (experimental)", &m_IsOpen)) return;

    ImGui::SetNextWindowSize({540.f, 480.f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - House Party (experimental)", &m_IsOpen)) {
        ImGui::TextWrapped("Place virtual stations in an ALREADY reachable building. NPCs use GTA native movement/idle tasks; no 3D furniture is spawned.");
        if (m_ReadOnly) {
            ImGui::TextWrapped("RECOVERY: Invalid House Party save. Original JSON preserved. Editing disabled; back up DebugModules.json.");
        }
        ImGui::BeginDisabled(m_ReadOnly);
        RenderEliteVillas();
        if (ImGui::Button("Set CJ position as house centre")) {
            if (m_Guests.Active()) {
                m_Status = "Release temporary house guests before changing the home.";
            } else if (auto* player = FindPlayerPed(); player && !player->bInVehicle && !CTheScripts::IsPlayerOnAMission()) {
                const auto p = player->GetPosition();
                ClearBoundObject();
                ClearEstateProps();
                m_EstateLayout.clear();m_LayoutSelected=0;m_Lift.Reset();
                m_House.SetHome({p.x, p.y, p.z});
                m_HomeSession.Cancel();
                m_Utilities.Reset();
                m_HomeLifeArea=static_cast<int>(player->GetAreaCode());
                ClearHouseholdBindings();
                m_Household.Clear();
                m_HouseClock.Reset();
                m_AutoPets=m_AutoClean=false;
                m_SelectedItem = 0;
                m_SelectedSpot = 0;
                m_PartyEnabled = false;
                m_Status = "House centre set. Walk to each reachable activity spot and mark it.";
            } else {
                m_Status = "CJ must be on foot and not in a scripted mission.";
            }
        }
        ImGui::Text("Home: %s | Stations: %zu / %zu", m_House.HasHome() ? "marked" : "not marked",
            m_House.Spots().size(), HouseActivityPolicy::MaxSpots);
        constexpr const char* labels[] = {
            "Lounge", "TV", "PlayStation / gaming", "Kitchen", "Music / party",
            "Gym", "Computer", "Pool", "Poolside loungers", "Ball games",
            "Barbecue", "Dining room", "Bedroom", "Sofa", "Private cinema",
            "Lieutenants office", "Executive meeting", "Garage showroom",
            "Play with dog / pet", "Sauna", "Spa", "Guest suite", "Terrace",
            "Private adult suite (non-explicit)"
        };
        ImGui::Combo("Station type", &m_StationType, labels,
            static_cast<int>(std::size(labels)));
        if (ImGui::Button("Mark station at CJ's position")) {
            if (auto* player = FindPlayerPed(); player && !player->bInVehicle
                && !CTheScripts::IsPlayerOnAMission() && NearHouse(player, m_House)) {
                const auto p = player->GetPosition();
                const auto id = m_House.AddSpot(static_cast<HouseStation>(m_StationType), {p.x, p.y, p.z});
                if (id) {
                    m_SelectedSpot = *id;
                    m_Status = "Virtual activity station marked.";
                } else {
                    m_Status = "Too far from home, duplicate station or 48-station limit.";
                }
            } else {
                m_Status = "Mark a house first. CJ must be nearby, on foot and off mission.";
            }
        }
        for (const auto& spot : m_House.Spots()) {
            ImGui::PushID(static_cast<int>(spot.id));
            if (ImGui::Selectable(HouseStationName(spot.type), m_SelectedSpot == spot.id)) {
                m_SelectedSpot = spot.id;
            }
            ImGui::SameLine();
            ImGui::TextDisabled("#%u (%.1f, %.1f, %.1f)", spot.id,
                spot.point[0], spot.point[1], spot.point[2]);
            ImGui::PopID();
        }
        ImGui::Separator();
        ImGui::Text("Estate population: %zu / %zu | Gang lieutenants: %zu | Invited civilians: %zu",
            m_Guests.Count(), livingworld::HouseGuestManager::MaxGuests,
            m_Guests.GangCount(), m_Guests.VisitorCount());
        ImGui::TextDisabled("Fill to 12: 4+ stations. Fill to 24: 8+ stations, available NPC pool.");
        if (ImGui::Button("Assign gang lieutenants house activities (30 min)")) {
            const auto sent = m_Guests.Start(FindPlayerPed(), m_House,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
            m_PartyEnabled = false;
            m_HasGuestDispatch = false;
            m_Status = sent
                ? "Recruited lieutenants assigned activities; they remain in CJ's group."
                : ExplainGangRefusal(FindPlayerPed(), m_House);
        }
        if (ImGui::Button("Fill the house to 12 total guests")) {
            const auto added = m_Guests.PopulateTo(FindPlayerPed(), m_House,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()), 12);
            m_HasGuestDispatch = false;
            m_Status = added ? "Built-in GTA civilians invited; count shown above. Real NPC tasks requested."
                : m_Guests.Pending() ? "Guest models are streaming; guests arrive within a few seconds."
                : "No new guests: need >=4 activity stations, nearby CJ, off mission, and free ped-pool slots.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Fill the house to 24 guests")) {
            const auto added = m_Guests.PopulateTo(FindPlayerPed(), m_House,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()), 24);
            m_HasGuestDispatch = false;
            m_Status = added ? "Additional civilians invited, capped at 24 and engine-safe pool reserve."
                : m_Guests.Pending() ? "Guest models are streaming; guests arrive within a few seconds."
                : "No new guests: need >=8 marked stations and sufficient free ped-pool slots.";
        }
        if (ImGui::Button("Release temporary guest activities")) {
            m_Guests.Release(FindPlayerPed(), m_House, true);
            m_Status = "Civilian NPC ownership restored; gang membership unchanged.";
        }
        if (ImGui::Button("Give gang separate house activities now")) {
            const auto sent = AssignFollowers();
            m_Status = sent ? "Native gang activity tasks requested; group AI may override them."
                : ExplainGangRefusal(FindPlayerPed(), m_House);
        }
        if (ImGui::Button(m_PartyEnabled ? "Stop local house activity loop" : "Start local house activity loop")) {
            m_PartyEnabled = !m_PartyEnabled;
            m_HasDispatched = false;
            m_Status = m_PartyEnabled ? "Local NPC activities run while CJ is nearby. No remote simulation."
                : "Automatic house activity requests stopped.";
        }
        ImGui::Separator();
        if (ImGui::Button("Bind nearby physical GTA object to selected station")) {
            const auto* spot = m_House.Find(m_SelectedSpot);
            auto* player = FindPlayerPed();
            if (spot && player && !CTheScripts::IsPlayerOnAMission()) {
                auto* obj = FindNearestObject(player, *spot);
                if (obj) {
                    ClearBoundObject();
                    m_BoundObject = obj;
                    CEntity::SafeRegisterRef(m_BoundObject);
                    bool registered=false;
                    const auto address=reinterpret_cast<CEntity**>(&m_BoundObject);
                    for(auto* ref=obj->m_pReferences;ref;ref=ref->m_pNext)
                        if(ref->m_ppEntity==address){registered=true;break;}
                    if(registered){
                        m_BoundSpot=spot->id;
                        m_Status="Bound a real loaded CObject for contextual action in this session.";
                    }else{
                        m_BoundObject=nullptr;m_BoundSpot=0;
                        m_Status="Native reference registration failed; object not retained.";
                    }
                } else {
                    m_Status = "No loaded dynamic CObject near CJ and selected station (static furniture may be buildings).";
                }
            } else {
                m_Status = "Select a station and leave scripted missions first.";
            }
        }
        ImGui::Text("Physical object: %s", m_BoundObject ? "bound to station" : "none");
        if (m_BoundObject) {
            ImGui::TextDisabled("Current GTA object model: %u", m_BoundObject->GetModelIndex());
            ImGui::TextDisabled("Observed physical object: health %.0f | mass %.1f | collision %s",
                m_BoundObject->m_fHealth,m_BoundObject->GetMass(),
                m_BoundObject->GetUsesCollision()?"on":"off");
            if(m_BoundObject->physicalFlags.bDisableMoveForce&&
                std::isfinite(m_BoundObject->m_fDoorStartAngle)&&m_BoundObject->m_fDoorStartAngle>-1000.f)
                ImGui::TextDisabled("Native hinged object: %s",m_BoundObject->objectFlags.bIsDoorOpen?"open":"closed");
            ImGui::TextDisabled("Observation only: arbitrary base-game doors/props are not forcibly moved.");
        }
        if (ImGui::Button("CJ: interact with bound physical object")) {
            auto* player = FindPlayerPed();
            const auto* spot = m_House.Find(m_SelectedSpot);
            bool authorized = false;
            if (player && spot && m_BoundObject) {
                const auto cp = player->GetPosition();
                const auto op = m_BoundObject->GetPosition();
                const float dx = cp.x - op.x;
                const float dy = cp.y - op.y;
                const float sx = op.x - spot->point[0];
                const float sy = op.y - spot->point[1];
                authorized = livingworld::CanUsePhysicalHouseObject({
                    .playerOnFoot = !player->bInVehicle && player->IsAlive(),
                    .missionActive = CTheScripts::IsPlayerOnAMission(),
                    .sameArea = m_BoundObject->GetAreaCode() == player->GetAreaCode(),
                    .boundObjectPresent = true,
                    .matchingStation = m_BoundSpot == spot->id,
                    .playerDistanceSquared = dx * dx + dy * dy,
                    .stationDistanceSquared = sx * sx + sy * sy,
                    .heightDifference = cp.z - op.z
                });
            }
            auto block = HouseTaskBlock::NotEligible;
            if (authorized && RequestPlayerHouseActivity(player, *spot, &block)) {
                m_Status = "Ambient task requested beside the real object (no functional TV/gameplay yet).";
            } else if (authorized && block != HouseTaskBlock::NotEligible) {
                m_Status = HouseTaskBlockMessage(block);
            } else {
                m_Status = "Move near the bound object and station; check area, mission, and object presence.";
            }
        }
        if (ImGui::Button("CJ: use selected nearby station")) {
            const auto* spot = m_House.Find(m_SelectedSpot);
            auto block = HouseTaskBlock::NotEligible;
            if (spot && RequestPlayerHouseActivity(FindPlayerPed(), *spot, &block)) {
                m_Status = "Native CJ ambient action requested (not a functional 3D object).";
            } else if (spot && block != HouseTaskBlock::NotEligible) {
                m_Status = HouseTaskBlockMessage(block);
            } else {
                m_Status = "Select a station, stand within 3m on the same floor.";
            }
        }
        RenderHomeLife();
        RenderEstateProps();
        RenderEstateLift();
        RenderHousehold();
        ImGui::EndDisabled();
        ImGui::Separator();
        ImGui::Text("NPC activity commands sent: %zu", m_CommandsSent);
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Temporary NPC tasks: not a persistent household simulation.");
    }
    ImGui::End();
}

bool LivingWorldHouseDebugModule::HomeUtilityContext() const {
    auto* player=FindPlayerPed();
    return !m_ReadOnly&&player&&player->IsAlive()&&!player->bInVehicle&&
        player->GetWantedLevel()==eWantedLevel::WANTED_CLEAN&&!CTheScripts::IsPlayerOnAMission()&&
        static_cast<int>(player->GetAreaCode())==m_HomeLifeArea&&NearHouse(player,m_House);
}

bool LivingWorldHouseDebugModule::HomeLifeSafe(std::uint32_t id,int area) const {
    auto* player=FindPlayerPed();
    const auto* spot=m_House.Find(id);
    const auto& bridge=SharedChauffeurService();
    const auto& order=SharedHqConvoyOrder();
    if(m_ReadOnly||!spot||!player||!player->IsAlive()||player->bInVehicle||
        player->GetWantedLevel()!=eWantedLevel::WANTED_CLEAN||CTheScripts::IsPlayerOnAMission()||
        !LivingWorldDirectorDebugModule::HouseContextReady()||bridge.service.Active()||
        order.Pending()||order.Dispatched()||area!=m_HomeLifeArea||
        static_cast<int>(player->GetAreaCode())!=area||!NearHouse(player,m_House))return false;
    const auto p=player->GetPosition();
    const auto dx=p.x-spot->point[0],dy=p.y-spot->point[1];
    return std::isfinite(dx)&&std::isfinite(dy)&&dx*dx+dy*dy<=9.f&&
        std::fabs(p.z-spot->point[2])<=1.5f;
}

void LivingWorldHouseDebugModule::RenderHomeLife() {
    if(!ImGui::CollapsingHeader("Household resources and CJ activities"))return;
    auto* player=FindPlayerPed();
    if(ImGui::Button("Confirm home game area at centre")){
        if(m_House.HasHome()&&player&&player->IsAlive()&&!player->bInVehicle&&
            !CTheScripts::IsPlayerOnAMission()&&player->GetWantedLevel()==eWantedLevel::WANTED_CLEAN){
            const auto p=player->GetPosition();const auto centre=m_House.Home();
            const auto dx=p.x-centre[0],dy=p.y-centre[1];
            if(dx*dx+dy*dy<=9.f&&std::fabs(p.z-centre[2])<=1.5f){
                if(m_HomeLifeArea!=static_cast<int>(player->GetAreaCode())){
                    ClearEstateProps();m_EstateLayout.clear();m_LayoutSelected=0;m_Lift.Reset();
                }
                m_HomeSession.Cancel();m_Utilities.Reset();m_HomeLifeArea=static_cast<int>(player->GetAreaCode());
            }
        }
    }
    ImGui::Text("Confirmed home area: %d",m_HomeLifeArea);
    ImGui::Text("Food %u | Water %u | Electricity %u | Cleaning supplies %u",
        m_HomeLife.food,m_HomeLife.water,m_HomeLife.power,m_HomeLife.cleaning);
    ImGui::Text("Energy %u | Fullness %u | Hygiene %u | Comfort %u",
        m_HomeLife.energy,m_HomeLife.fullness,m_HomeLife.hygiene,m_HomeLife.comfort);
    ImGui::Text("Fitness %u | Home cleanliness %u | Pet care %u",
        m_HomeLife.fitness,m_HomeLife.cleanliness,m_HomeLife.petCare);
    const auto* spot=m_House.Find(m_SelectedSpot);
    const auto action=spot?ActivityForStation(spot->type):HomeActivity::None;
    const bool ready=HomeLifeSafe(m_SelectedSpot,m_HomeLifeArea)&&!m_HomeSession.Active()&&!m_Lift.Active();
    ImGui::Text("Selected activity: %s",ActivityName(action));
    ImGui::BeginDisabled(!ready||!CanBeginHomeActivity(m_HomeLife,action));
    if(ImGui::Button("Begin timed household activity")){
        m_ActivityProp=-1;
        if(RequestPlayerHouseActivity(player,*spot)&&
            m_HomeSession.Start(spot->id,action,m_HomeLifeArea,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()),m_HomeLife))
            m_Status="Ambient animation requested. Remain near station until timed activity completes.";
        else m_Status="Native task unavailable; no household effect.";
    }
    ImGui::EndDisabled();
    if(m_HomeSession.Active()){
        ImGui::Text("In progress: %s",ActivityName(m_HomeSession.Activity()));
        if(ImGui::Button("Cancel household activity")){m_HomeSession.Cancel();m_ActivityProp=-1;}
    }
    ImGui::BeginDisabled(!ready);
    const char* supplies[]={"Order groceries (+20)","Top up water (+20)","Top up electricity (+20)","Order cleaning supplies (+20)"};
    const unsigned prices[]={60,15,25,40};
    for(unsigned i=0;i<4;i++){
        ImGui::PushID(static_cast<int>(i));
        if(ImGui::Button(supplies[i])){
            m_Status=BuyHomeSupply(m_HomeLife,static_cast<HomeSupply>(i),
                LivingWorldDirectorDebugModule::SpendVehicleBudget)
                ?"Household supplies purchased from virtual estate treasury."
                :"Supply full or insufficient funds.";
        }
        ImGui::SameLine();ImGui::Text("$%u virtual",prices[i]);
        ImGui::PopID();
    }
    ImGui::EndDisabled();
    ImGui::Separator();
    ImGui::Text("House utility controller (virtual devices)");
    const char* devices[]={"Lighting","Air conditioning","Security system","Pool pump","TV / cinema",
        "Audio","Gaming console","Kitchen appliances","Computer","Garage equipment"};
    ImGui::BeginDisabled(!HomeUtilityContext());
    for(unsigned i=0;i<HomeUtilities::Count;i++){
        auto kind=static_cast<HomeDevice>(i);
        bool enabled=m_Utilities.Enabled(kind);
        if(ImGui::Checkbox(devices[i],&enabled)&&!m_Utilities.Set(kind,enabled,m_HomeLife))
            m_Status="Not enough electricity or water.";
        ImGui::SameLine();
        const auto cost=DeviceCost(kind);
        ImGui::TextDisabled("-%u power / -%u water per cycle",cost.power,cost.water);
    }
    ImGui::EndDisabled();
    ImGui::TextDisabled("A local 60-second cycle consumes utilities and gradually lowers needs; devices shut off on shortage. No remote/offline simulation.");
    ImGui::TextWrapped("Virtual needs and resource units only; no native health/stat changes, actual running water, electrical lighting, pet spawn or food object. Completion requires local presence, not proof of animation completion.");
}

namespace {
PropPoint ReadPropPoint(const CEntity* e){
    const auto p=e->GetPosition();return {p.x,p.y,p.z};
}
PropPose ReadPropPose(CObject* o){
    return {ReadPropPoint(o),std::remainder(o->GetHeading(),6.283185307f)};
}
CVector PropVector(PropPoint p){return {p[0],p[1],p[2]};}
bool IsEstateOwnedCandidate(CObject* o,EstatePropKind kind,int area){
    return o&&o->m_nObjectType==OBJECT_GAME&&!o->m_pDummyObject&&
        !o->m_pAttachedTo&&!o->IsMissionObject()&&
        o->GetModelIndex()==PropSpec(kind).model&&static_cast<int>(o->GetAreaCode())==area;
}
bool EstatePropReady(CObject* o,EstatePropKind kind,int area){
    return IsEstateOwnedCandidate(o,kind,area)&&o->GetRwObject()&&o->GetIsStatic()&&
        !o->m_pFire&&!o->objectFlags.bIsBroken&&!o->objectFlags.bIsPickup&&
        !o->objectFlags.bDoNotRender&&o->GetUsesCollision()&&o->m_fHealth>0.f;
}
bool PropSpaceClear(CVector point,float radius,const CEntity* ignore){
    // Conservative dynamic obstruction guard, not swept mesh CCD.
    return !CWorld::TestSphereAgainstWorld(point,radius,ignore,false,true,true,true,true,false);
}
bool PropStaticPlacement(const CColModel& col,PropPose pose,const CEntity* ignore){
    const auto& box=col.GetBoundingBox();
    const auto lo=box.m_vecMin,hi=box.m_vecMax;
    if(!pose.Valid()||!std::isfinite(lo.x)||!std::isfinite(lo.y)||!std::isfinite(lo.z)||
        !std::isfinite(hi.x)||!std::isfinite(hi.y)||!std::isfinite(hi.z)||
        hi.x<=lo.x||hi.y<=lo.y||hi.z<=lo.z)return false;
    const auto floor=pose.point[2]+lo.z;
    bool found=false;
    const auto ground=CWorld::FindGroundZFor3DCoord(
        {pose.point[0],pose.point[1],floor+.4f},&found);
    if(!found||!std::isfinite(ground)||std::fabs(floor-ground)>.35f)return false;
    // Sample the inside of the model's oriented bounds above the floor.
    // These are intentionally sparse static wall checks, not a proof of
    // clearance for all triangles or supported corners.
    const auto c=std::cos(pose.heading),t=std::sin(pose.heading);
    for(const float u:{.12f,.5f,.88f})for(const float v:{.12f,.5f,.88f}){
        const auto x=lo.x+(hi.x-lo.x)*u,y=lo.y+(hi.y-lo.y)*v;
        const auto z=lo.z+(hi.z-lo.z)*.65f;
        const CVector point{pose.point[0]+c*x-t*y,pose.point[1]+t*x+c*y,pose.point[2]+z};
        if(point.z<floor+.09f)continue;
        if(CWorld::TestSphereAgainstWorld(point,.08f,ignore,true,false,false,false,false,false))
            return false;
    }
    return true;
}
}

bool LivingWorldHouseDebugModule::PropContext() const {
    const auto& bridge=SharedChauffeurService();
    const auto& order=SharedHqConvoyOrder();
    return HomeUtilityContext()&&!m_HomeSession.Active()&&
        LivingWorldDirectorDebugModule::HouseContextReady()&&
        !bridge.convoyRegistered&&!bridge.service.Active()&&!order.Pending()&&!order.Dispatched();
}
void LivingWorldHouseDebugModule::ReleaseProp(OwnedProp& p){
    if(m_ActivityProp==static_cast<int>(&p-m_Props.data())){
        m_HomeSession.Cancel();m_ActivityProp=-1;
    }
    auto* o=p.object;
    if(o&&m_BoundObject==o)ClearBoundObject();
    if(o){
        // Never delete an object that has since been taken by native scripts.
        const bool ours=IsEstateOwnedCandidate(o,p.kind,p.area)&&!o->m_pFire;
        CEntity::SafeCleanUpRef(p.object);
        p.object=nullptr;
        if(ours){CWorld::Remove(o);delete o;}
    }
    p={};
}
void LivingWorldHouseDebugModule::ClearEstateProps(){
    for(auto& p:m_Props)ReleaseProp(p);
    m_PropPlacementArea=-1;
}
bool LivingWorldHouseDebugModule::SpawnEstateProp(EstatePropKind kind,bool exactPivot,int layoutIndex){
    auto* player=FindPlayerPed();
    const auto spec=PropSpec(kind);
    if(m_Lift.Active()||!PropContext()||!spec.model||m_PropPlacementArea!=m_HomeLifeArea||
        !m_PropPlacement.Valid()||!PropNear(ReadPropPoint(player),m_PropPlacement.point,12.f,2.5f)||
        !PropNear(m_PropPlacement.point,m_House.Home(),115.f,24.f))return false;
    auto* pool=GetObjectPool();
    if(!pool||pool->GetNoOfFreeSpaces()<=32)return false;
    auto slot=std::find_if(m_Props.begin(),m_Props.end(),[](const auto& p){return !p.object;});
    if(slot==m_Props.end())return false;
    auto* mi=CModelInfo::GetModelInfo(spec.model);
    if(!mi||mi->GetModelType()!=MODEL_INFO_ATOMIC||!mi->GetColModel()||
        CGarages::IsModelIndexADoor(spec.model))return false;
    if(!CStreaming::IsModelLoaded(spec.model)){
        CStreaming::RequestModel(spec.model,0); // ordinary request, no permanent pin
        m_Status="Model requested; step clear and retry when loaded.";
        return false;
    }
    const auto* col=mi->GetColModel();
    if(!mi->GetRwObject()||!col->m_bHasCollisionVolumes||!col->GetData())return false;
    const auto radius=col->GetBoundRadius();
    const auto minZ=col->GetBoundingBox().m_vecMin.z;
    if(!std::isfinite(radius)||radius<=0||radius>spec.maxRadius||
        !std::isfinite(minZ)||std::fabs(minZ)>spec.maxRadius)return false;
    PropPose pose=m_PropPlacement;
    if(!exactPivot)pose.point[2]-=minZ;
    if(!pose.Valid())return false;
    // Probe around pivot with an intentionally conservative extra margin.
    const auto& bc=col->GetBoundingSphere().m_vecCenter;
    const auto clearance=radius+bc.Magnitude()+.15f;
    if(!std::isfinite(clearance)||clearance>10.f||
        !PropSpaceClear(PropVector(pose.point),clearance,nullptr)||
        !PropStaticPlacement(*col,pose,nullptr)){
        m_Status="Placement occupied; move CJ and all vehicles/people clear.";return false;
    }
    auto* o=new CObject(spec.model,true);
    if(!o||!o->GetRwObject()){delete o;return false;}
    o->SetAreaCode(player->GetAreaCode());
    o->SetPosn(PropVector(pose.point));
    o->SetHeading(pose.heading);
    o->SetIsStatic(true);
    o->SetUsesCollision(true);
    o->UpdateRwMatrix();o->UpdateRwFrame();
    slot->object=o;slot->kind=kind;slot->area=m_HomeLifeArea;
    CEntity::SafeRegisterRef(slot->object);
    bool registered=false;
    const auto address=reinterpret_cast<CEntity**>(&slot->object);
    for(auto* ref=o->m_pReferences;ref;ref=ref->m_pNext)
        if(ref->m_ppEntity==address){registered=true;break;}
    if(!registered){slot->object=nullptr;*slot={};delete o;return false;}
    slot->base=slot->observed=ReadPropPose(o);
    slot->layoutIndex=layoutIndex;
    CWorld::Add(o);
    m_PropSelected=static_cast<int>(slot-m_Props.begin());
    m_Status="Native estate object created with collision. Session only; check placement.";
    return true;
}
bool LivingWorldHouseDebugModule::MoveEstateProp(OwnedProp& p,PropPose target){
    auto* player=FindPlayerPed();
    auto* o=p.object;
    if(m_Lift.Active()||!PropContext()||!EstatePropReady(o,p.kind,p.area)||!target.Valid()||
        p.area!=m_HomeLifeArea||!PropPoseNear(ReadPropPose(o),p.observed)||
        !PropNear(ReadPropPoint(player),p.observed.point,12.f,3.f)||
        !PropNear(target.point,m_House.Home(),115.f,24.f))return false;
    const auto current=ReadPropPose(o);
    const auto centre=o->GetBoundCentre();
    const auto radius=o->GetBoundRadius();
    const auto origin=PropVector(current.point);
    const auto dest=PropVector(target.point);
    const auto delta=dest-origin;
    const auto sweep=radius+(centre-origin).Magnitude()+delta.Magnitude()+.15f;
    const auto* col=o->GetColModel();
    if(!col||!col->m_bHasCollisionVolumes||!col->GetData()||
        !std::isfinite(sweep)||sweep<=0||sweep>11.f||
        !PropSpaceClear(origin,sweep,o)||!PropStaticPlacement(*col,target,o))return false;
    CWorld::Remove(o);
    o->SetPosn(dest);o->SetHeading(target.heading);
    o->SetIsStatic(true);
    o->UpdateRwMatrix();o->UpdateRwFrame();
    CWorld::Add(o);
    const auto actual=ReadPropPose(o);
    p.observed=actual;
    return PropPoseNear(actual,target);
}
void LivingWorldHouseDebugModule::UpdateEstateProps(std::uint32_t now){
    auto* player=FindPlayerPed();
    // Temporary props are deliberately cleaned when the estate is left,
    // a mission begins, or the area changes. No persistent native pointers.
    if(!player||!player->IsAlive()||CTheScripts::IsPlayerOnAMission()||
        !m_House.HasHome()||static_cast<int>(player->GetAreaCode())!=m_HomeLifeArea||
        !PropNear(ReadPropPoint(player),m_House.Home(),120.f,25.f)){
        ClearEstateProps();return;
    }
    unsigned lights=0;
    for(auto& p:m_Props){
        if(!p.object){p={};continue;}
        if(!IsEstateOwnedCandidate(p.object,p.kind,p.area)){
            ReleaseProp(p);continue;
        }
        if(p.motor.Active()){
            const auto next=p.motor.Plan(now,PropContext()&&EstatePropReady(p.object,p.kind,p.area)&&
                m_Utilities.Enabled(HomeDevice::Garage)&&m_HomeLife.power>0);
            if(next>=0){
                const bool moved=MoveEstateProp(p,PropAt(p.base,p.kind,next));
                p.motor.Acknowledge(next,moved);
                if(!moved)m_Status="Motor stopped: obstruction or native pose/context changed.";
            }
        }
        // Native point-light request; leave at least eight slots for GTA.
        if(p.kind==EstatePropKind::Lamp&&HomeUtilityContext()&&
            m_Utilities.Enabled(HomeDevice::Lights)&&m_HomeLife.power>0&&
            EstatePropReady(p.object,p.kind,p.area)&&lights<4&&
            CPointLights::NumLights+8<MAX_POINT_LIGHTS){
            const auto pos=p.object->GetPosition()+CVector{0.f,0.f,.65f};
            CPointLights::AddLight(PLTYPE_POINTLIGHT,pos,CVector{},5.f,.85f,.65f,.4f);
            ++lights;
        }
    }
}
void LivingWorldHouseDebugModule::RenderEstateProps(){
    if(!ImGui::CollapsingHeader("Native estate objects / powered doors"))return;
    const bool ready=PropContext()&&!m_Lift.Active();
    auto* player=FindPlayerPed();
    ImGui::TextWrapped("Temporary original GTA models. Mark a clear floor position, step away, then spawn. Never targets existing map objects. Ground and sparse wall probes are checked; still verify static clearance manually.");
    const char* labels[static_cast<unsigned>(EstatePropKind::Count)]{};
    for(unsigned i=0;i<static_cast<unsigned>(EstatePropKind::Count);i++)
        labels[i]=PropSpec(static_cast<EstatePropKind>(i)).name;
    ImGui::Combo("Prop model",&m_PropKind,labels,static_cast<int>(EstatePropKind::Count));
    ImGui::BeginDisabled(!ready);
    if(ImGui::Button("Mark placement on ground at CJ")){
        bool found=false;
        const auto p=player->GetPosition();
        const auto z=CWorld::FindGroundZFor3DCoord(p+CVector{0.f,0.f,.2f},&found);
        const PropPose candidate{{p.x,p.y,z},std::remainder(player->GetHeading(),6.283185307f)};
        if(found&&candidate.Valid()&&std::fabs(p.z-z)<2.5f){
            m_PropPlacement=candidate;m_PropPlacementArea=m_HomeLifeArea;
            m_Status="Placement marked. Step out of the model's clearance radius.";
        }else m_Status="No nearby ground found.";
    }
    if(ImGui::Button("Load / spawn selected estate prop")){
        if(!SpawnEstateProp(static_cast<EstatePropKind>(m_PropKind))&&
            m_Status!="Model requested; step clear and retry when loaded.")
            m_Status="Spawn unavailable: check clearance, model, pool reserve, location and context.";
    }
    ImGui::EndDisabled();
    ImGui::Text("Placement: %s",m_PropPlacementArea>=0?"marked":"unset");
    for(std::size_t i=0;i<m_Props.size();i++){
        const auto& p=m_Props[i];if(!p.object)continue;
        ImGui::PushID(static_cast<int>(i));
        if(ImGui::Selectable(PropSpec(p.kind).name,m_PropSelected==static_cast<int>(i)))
            m_PropSelected=static_cast<int>(i);
        ImGui::SameLine();ImGui::TextDisabled("slot %zu",i+1);
        ImGui::PopID();
    }
    auto& p=m_Props[static_cast<std::size_t>(m_PropSelected)];
    const bool selected=ready&&EstatePropReady(p.object,p.kind,p.area)&&
        PropNear(ReadPropPoint(player),p.observed.point,12.f,3.f);
    const bool anotherMotor=std::any_of(m_Props.begin(),m_Props.end(),
        [&p](const auto& other){return &other!=&p&&other.motor.Active();});
    ImGui::BeginDisabled(!selected);
    if(IsPoweredProp(p.kind)){
        ImGui::Text("Motor position: %.0f%%",p.motor.Amount()*100);
        ImGui::BeginDisabled(p.motor.Active()||anotherMotor||!m_Utilities.Enabled(HomeDevice::Garage)||!m_HomeLife.power);
        if(ImGui::Button("Power open estate door / gate"))
            p.motor.Start(p.kind,true,static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
        ImGui::SameLine();
        if(ImGui::Button("Power close estate door / gate"))
            p.motor.Start(p.kind,false,static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
        ImGui::EndDisabled();
        if(ImGui::Button("Stop estate motor"))p.motor.Cancel();
    }else{
        const char* move[]={"Move +X 0.5m","Move -X 0.5m","Move +Y 0.5m","Move -Y 0.5m","Rotate 15 degrees"};
        for(unsigned i=0;i<5;i++){
            ImGui::PushID(static_cast<int>(i));
            if(ImGui::Button(move[i])){
                auto target=p.observed;
                if(i<4)target.point[i/2]+=(i%2?-.5f:.5f);
                else target.heading=std::remainder(target.heading+.2617994f,6.283185307f);
                m_Status=MoveEstateProp(p,target)?"Native prop moved; verify static floor/walls.":"Move refused: clearance, context or native pose changed.";
                p.base=p.observed;
            }
            ImGui::PopID();
        }
    }
    const auto* station=m_House.Find(m_SelectedSpot);
    const auto action=station?ActivityForStation(station->type):HomeActivity::None;
    const bool usable=selected&&station&&PropMatchesStation(p.kind,station->type)&&
        PropNear(p.observed.point,station->point,3.f,1.5f)&&
        PropNear(ReadPropPoint(player),p.observed.point,3.f,1.5f)&&
        HomeLifeSafe(station->id,m_HomeLifeArea)&&CanBeginHomeActivity(m_HomeLife,action)&&
        !p.motor.Active()&&!anotherMotor;
    ImGui::BeginDisabled(!usable);
    if(ImGui::Button("Use selected physical furnishing at selected station")){
        if(RequestPlayerHouseActivity(player,*station)&&
            m_HomeSession.Start(station->id,action,m_HomeLifeArea,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()),m_HomeLife))
        {
            m_ActivityProp=m_PropSelected;
            m_Status="Ambient furnishing activity requested; remain at station.";
        }else m_Status="Furnishing action unavailable.";
    }
    ImGui::EndDisabled();
    if(ImGui::Button("Remove selected estate prop"))ReleaseProp(p);
    ImGui::EndDisabled();
    if(ImGui::Button("Remove all temporary estate props"))ClearEstateProps();
    RenderEstateLayout();
    ImGui::TextWrapped("Door rotates by 90 degrees; gate slides 4m. Enable garage equipment and keep electricity available for the motor. Model pivot may differ. Lamp requests native point lighting when the house light controller is on. TV remains a physical prop, not video playback.");
}

void LivingWorldHouseDebugModule::RenderEstateLayout(){
    if(!ImGui::CollapsingHeader("Saved furnishing layout"))return;
    const bool ready=PropContext()&&!m_Lift.Active();
    ImGui::TextWrapped("Snapshot replaces the entire saved layout with the current live objects, including dropping any items not restored. Powered doors restore closed. No auto-spawn; restore individual items only in the same home area.");
    ImGui::BeginDisabled(!ready);
    if(ImGui::Button("Save current live furnishing layout")){
        std::vector<SavedEstateProp> candidate;
        bool valid=true;
        for(const auto& p:m_Props)if(p.object){
            if(p.motor.Active()||!EstatePropReady(p.object,p.kind,p.area)||
                p.area!=m_HomeLifeArea||!PropPoseNear(ReadPropPose(p.object),p.observed)){
                valid=false;break;
            }
            candidate.push_back({p.kind,IsPoweredProp(p.kind)?p.base:p.observed});
        }
        if(valid&&!candidate.empty()&&ValidEstateLayout(candidate,m_House.Home(),m_HomeLifeArea)){
            m_EstateLayout=std::move(candidate);m_LayoutSelected=0;
            int index=0;
            for(auto& p:m_Props)if(p.object)p.layoutIndex=index++;
            m_Status="Furnishing snapshot saved.";
        }else m_Status="Snapshot refused: empty, moving, invalid or changed object.";
    }
    ImGui::EndDisabled();
    for(std::size_t i=0;i<m_EstateLayout.size();i++){
        const auto& item=m_EstateLayout[i];
        const bool live=std::any_of(m_Props.begin(),m_Props.end(),[i](const auto& p){
            return p.object&&p.layoutIndex==static_cast<int>(i);
        });
        ImGui::PushID(static_cast<int>(i));
        if(ImGui::Selectable(PropSpec(item.kind).name,m_LayoutSelected==static_cast<int>(i)))
            m_LayoutSelected=static_cast<int>(i);
        ImGui::SameLine();ImGui::TextDisabled("%s | %.1f %.1f %.1f",live?"live":"saved",
            item.pose.point[0],item.pose.point[1],item.pose.point[2]);
        ImGui::PopID();
    }
    const bool chosen=m_LayoutSelected>=0&&static_cast<std::size_t>(m_LayoutSelected)<m_EstateLayout.size();
    const bool already=std::any_of(m_Props.begin(),m_Props.end(),[this](const auto& p){
        return p.object&&p.layoutIndex==m_LayoutSelected;
    });
    ImGui::BeginDisabled(!ready||!chosen||already);
    if(ImGui::Button("Restore selected saved furnishing")){
        const auto& item=m_EstateLayout[static_cast<std::size_t>(m_LayoutSelected)];
        const auto oldPlacement=m_PropPlacement;const auto oldArea=m_PropPlacementArea;
        m_PropPlacement=item.pose;m_PropPlacementArea=m_HomeLifeArea;
        m_Status="Restore refused: approach location and check model/clearance.";
        SpawnEstateProp(item.kind,true,m_LayoutSelected);
        m_PropPlacement=oldPlacement;m_PropPlacementArea=oldArea;
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!ready||m_EstateLayout.empty());
    if(ImGui::Button("Erase saved furnishing layout (not live objects)")){
        m_EstateLayout.clear();m_LayoutSelected=0;
        for(auto& p:m_Props)p.layoutIndex=-1;
    }
    ImGui::EndDisabled();
}

bool LivingWorldHouseDebugModule::EstateActivityReady() const {
    if(m_ActivityProp<0)return true;
    if(static_cast<std::size_t>(m_ActivityProp)>=m_Props.size())return false;
    const auto& p=m_Props[static_cast<std::size_t>(m_ActivityProp)];
    const auto* spot=m_House.Find(m_HomeSession.Id());
    return spot&&EstatePropReady(p.object,p.kind,p.area)&&p.area==m_HomeLifeArea&&
        PropMatchesStation(p.kind,spot->type)&&PropPoseNear(ReadPropPose(p.object),p.observed)&&
        PropNear(p.observed.point,spot->point,3.f,1.5f);
}

bool LivingWorldHouseDebugModule::LiftSafe() const {
    auto* player=FindPlayerPed();
    if(!PropContext()||m_Guests.Active()||m_PartyEnabled||!m_HomeLife.power||
        !m_Utilities.Enabled(HomeDevice::Garage)||!player->bIsStanding||
        player->GetMoveSpeed().SquaredMagnitude2D()>sq(.02f)||
        std::fabs(player->GetMoveSpeed().z)>.02f)return false;
    for(auto* follower:player->GetPlayerGroup().GetMembership().GetFollowers())
        if(follower)return false;
    for(const auto& prop:m_Props)if(prop.motor.Active())return false;
    auto& tasks=player->GetTaskManager();
    return !tasks.GetTaskPrimary(TASK_PRIMARY_PHYSICAL_RESPONSE)&&
        !tasks.GetTaskPrimary(TASK_PRIMARY_EVENT_RESPONSE_TEMP)&&
        !tasks.GetTaskPrimary(TASK_PRIMARY_EVENT_RESPONSE_NONTEMP)&&
        !tasks.GetTaskPrimary(TASK_PRIMARY_PRIMARY)&&
        !tasks.GetTaskSecondary(TASK_SECONDARY_ATTACK)&&
        !tasks.GetTaskSecondary(TASK_SECONDARY_DUCK);
}

void LivingWorldHouseDebugModule::UpdateEstateLift(std::uint32_t now){
    if(!m_Lift.Active())return;
    auto* player=FindPlayerPed();
    const bool safe=LiftSafe();
    m_Lift.Observe(now,player?ReadPropPoint(player):PropPoint{},safe);
    if(!m_Lift.Active())m_Status="Lift call cancelled; CJ not moved.";
}

void LivingWorldHouseDebugModule::RenderEstateLift(){
    if(!ImGui::CollapsingHeader("Experimental floor transfer (no cabin)"))return;
    ImGui::TextWrapped("Mark each landing by walking there normally first. Same area, near a common shaft; confirm transfer manually after a 3s call. No NPC or vehicle transport. Requires garage equipment and electricity.");
    auto* player=FindPlayerPed();
    const bool safe=LiftSafe();
    const char* names[]={"Ground","First","Second","Roof"};
    ImGui::Combo("Departure landing",&m_LiftFrom,names,4);
    ImGui::Combo("Destination landing",&m_LiftTo,names,4);
    ImGui::BeginDisabled(!safe||m_Lift.Active());
    if(ImGui::Button("Mark departure landing at CJ")){
        bool found=false;
        const auto pos=player->GetPosition();
        const auto ground=CWorld::FindGroundZFor3DCoord(pos+CVector{0.f,0.f,.2f},&found);
        m_Status=found&&m_Lift.Mark(static_cast<unsigned>(m_LiftFrom),{ReadPropPoint(player),ground},m_House.Home())
            ?"Landing marked for this session.":"Landing refused: check ground, ordering or alignment.";
    }
    const auto now=static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    if(ImGui::Button("Call floor transfer")){
        m_Status=m_Lift.Start(static_cast<unsigned>(m_LiftFrom),static_cast<unsigned>(m_LiftTo),
            now,ReadPropPoint(player),safe)?"Lift call started; remain at departure.":"Call refused: mark both landings and stand at departure.";
    }
    ImGui::EndDisabled();
    for(unsigned i=0;i<EstateLift::Floors;i++)
        ImGui::TextDisabled("%s: %s",names[i],m_Lift.Landings()[i]?"marked":"unset");
    if(m_Lift.Active()){
        ImGui::Text("Requested destination: %s",names[m_Lift.To()]);
        ImGui::BeginDisabled(!safe||!m_Lift.Ready(now)||!m_Lift.At(m_Lift.From(),ReadPropPoint(player)));
        if(ImGui::Button("Confirm native transfer to marked floor")){
            const auto landing=*m_Lift.Landings()[m_Lift.To()];
            const auto dest=PropVector(landing.standing);
            bool found=false;
            const auto ground=CWorld::FindGroundZFor3DCoord(dest+CVector{0.f,0.f,.2f},&found);
            const bool clear=found&&std::isfinite(ground)&&std::fabs(ground-landing.floor)<=.15f&&
                !CWorld::TestSphereAgainstWorld(dest,.32f,player,true,true,true,true,true,false)&&
                !CWorld::TestSphereAgainstWorld(dest+CVector{0.f,0.f,.5f},.32f,player,true,true,true,true,true,false);
            m_Lift.Cancel();
            if(clear&&LiftSafe()){
                player->Teleport(dest,false);
                m_Status="Native floor transfer requested; verify landing.";
            }else m_Status="Destination obstructed or floor changed; CJ not moved.";
        }
        ImGui::EndDisabled();
        if(ImGui::Button("Cancel floor transfer"))m_Lift.Cancel();
    }
    if(ImGui::Button("Clear all lift landings"))m_Lift.Reset();
    ImGui::TextDisabled("Prototype uses explicit same-area native teleport, not moving platform physics or an installed elevator.");
}

void LivingWorldHouseDebugModule::RenderHousehold() {
    namespace hh = livingworld::household;
    ImGui::Separator();
    if (!ImGui::CollapsingHeader("Household objects and pets (simulation)")) return;
    ImGui::TextWrapped("Persistent household objects. Native glass and hinged-door controls require compatible loaded objects; all other effects are simulations.");
    ImGui::Text("Objects: %zu / %u", m_Household.Items().size(), hh::State::Limit);
    auto* player = FindPlayerPed();
    const auto* station = m_House.Find(m_SelectedSpot);
    const auto local = [player, this](const hh::Item& x) {
        const auto* spot = m_House.Find(x.station);
        if (!player || !spot || !NearHouse(player, m_House)) return false;
        const auto p = player->GetPosition();
        const float dx = p.x - spot->point[0], dy = p.y - spot->point[1];
        return hh::Local(player->IsAlive(), !player->bInVehicle,
            CTheScripts::IsPlayerOnAMission(), static_cast<int>(player->GetAreaCode()),
            x, dx*dx+dy*dy, p.z-spot->point[2]);
    };
    if (ImGui::BeginCombo("Object type", hh::Catalog[m_ItemKind].name)) {
        for (unsigned i=0;i<hh::CatalogSize;++i) {
            ImGui::PushID(static_cast<int>(i));
            const auto label = std::string(hh::Catalog[i].room) + " / " + hh::Catalog[i].name;
            if (ImGui::Selectable(label.c_str(), static_cast<unsigned>(m_ItemKind)==i))
                m_ItemKind=static_cast<int>(i);
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    hh::Item probe{};
    probe.station = m_SelectedSpot;
    if (player) probe.area=static_cast<unsigned>(player->GetAreaCode());
    ImGui::BeginDisabled(!station || !local(probe));
    if (ImGui::Button("Register virtual object at selected station")) {
        const auto id=m_Household.Add(static_cast<unsigned>(m_ItemKind), probe.station, probe.area);
        if (id) { m_SelectedItem=id; m_Status="Household object registered."; }
        else m_Status="Object limit or invalid location.";
    }
    if (ImGui::Button("Advance household simulation one hour")) {
        m_Household.AdvanceHour();
        m_Status="Virtual pet needs advanced by one hour.";
    }
    ImGui::EndDisabled();
    RenderHouseholdRoutines();
    for (const auto& x:m_Household.Items()) {
        ImGui::PushID(static_cast<int>(x.id));
        const auto label = std::string(hh::Catalog[x.kind].name) + " #" + std::to_string(x.id);
        if (ImGui::Selectable(label.c_str(), m_SelectedItem==x.id)) m_SelectedItem=x.id;
        ImGui::SameLine();
        ImGui::TextDisabled("Station %u / area %u", x.station, x.area);
        ImGui::PopID();
    }
    const auto* item=m_Household.Find(m_SelectedItem);
    if (!item) return;
    const auto id=item->id;
    const bool authorized=local(*item);
    ImGui::Text("Condition %d | Cleanliness %d | Stock %d",item->condition,item->cleanliness,item->stock);
    ImGui::Text("Open %s | Power %s | Locked %s",item->opened?"yes":"no",item->powered?"yes":"no",item->locked?"yes":"no");
    if (hh::Has(*item,hh::Pet)) ImGui::Text("Hunger %d | Mood %d | Energy %d",item->hunger,item->mood,item->energy);
    ImGui::BeginDisabled(!authorized);
    if(hh::IsMedia(*item)) {
        int channel=item->channel, volume=item->volume;
        ImGui::BeginDisabled(!item->powered||item->condition==0);
        const bool changedChannel=ImGui::SliderInt("Virtual channel / mode",&channel,0,15);
        const bool changedVolume=ImGui::SliderInt("Virtual volume",&volume,0,100);
        if(changedChannel||changedVolume) m_Household.SetMedia(id,channel,volume);
        ImGui::TextDisabled("Settings only: no video/audio playback.");
        ImGui::EndDisabled();
    }
    ImGui::Separator();
    ImGui::TextWrapped("Optional physical binding: use the exact model ID of a loaded dynamic object. No model is spawned.");
    ImGui::InputInt("Expected GTA model ID", &m_ExpectedModel);
    HouseholdBinding* bound = nullptr;
    HouseholdBinding* freeSlot = nullptr;
    for (auto& b : m_HouseholdBindings) {
        if (b.item == id && ValidHouseholdBinding(b)) bound = &b;
        else if (!b.item && !freeSlot) freeSlot = &b;
    }
    const auto* itemSpot = m_House.Find(item->station);
    ImGui::BeginDisabled(bound || !freeSlot || m_ExpectedModel < 0 ||
        m_ExpectedModel > 65535 || !itemSpot || hh::Has(*item, hh::Pet) ||
        !player || player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN);
    if (ImGui::Button("Bind selected item to matching loaded object")) {
        auto* obj = FindNearestObject(player, *itemSpot, m_ExpectedModel);
        bool duplicate = false;
        for (const auto& b : m_HouseholdBindings) if (obj && b.object == obj) duplicate = true;
        if (obj && !duplicate && freeSlot) {
            freeSlot->object = obj;
            freeSlot->item = id;
            freeSlot->model = static_cast<unsigned>(m_ExpectedModel);
            CEntity::SafeRegisterRef(freeSlot->object);
            if (ValidHouseholdBinding(*freeSlot)) {
                bound = freeSlot;
                m_Status = "Session binding established; physical actions not yet mapped.";
            } else {
                ClearHouseholdBinding(*freeSlot);
                m_Status = "Binding rejected by area or safety checks.";
            }
        } else m_Status = "No matching nearby object, or object is already bound.";
    }
    ImGui::EndDisabled();
    if (bound) {
        ImGui::Text("Bound model: %u", bound->model);
        if (ImGui::Button("Release physical binding")) {
            ClearHouseholdBinding(*bound);
            bound = nullptr;
        }
    }
    if (bound && ImGui::Button("Request native ambient action beside bound object")) {
        const auto p = bound->object->GetPosition();
        const auto cp = player->GetPosition();
        const float dx = p.x-cp.x, dy = p.y-cp.y;
        const bool close = dx*dx+dy*dy <= 9.f && std::fabs(p.z-cp.z) <= 1.5f;
        m_Status = close && ValidHouseholdBinding(*bound) && itemSpot &&
            RequestPlayerHouseActivity(player, *itemSpot)
            ? "Native ambient task accepted; completion not tracked."
            : "Native task unavailable; move closer or finish the active task.";
    }
    if (bound && player && ValidHouseholdBinding(*bound)) {
        auto& obj=*bound->object;
        const auto p=obj.GetPosition(), cp=player->GetPosition();
        const float dx=p.x-cp.x, dy=p.y-cp.y;
        const bool close=dx*dx+dy*dy<=4.f && std::fabs(p.z-cp.z)<=1.5f;
        if (item->kind==hh::WindowKind) {
            if (CGlass::IsObjectGlass(&obj) && obj.objectFlags.bGlassBrokenAltogether) {
                if (ImGui::Button("Record observed native broken pane")) m_Household.ObserveBreak(id);
            } else {
                ImGui::BeginDisabled(!close || !CanBreakHousePane(obj));
                if (ImGui::Button("Break native glass pane (test copy only)")) {
                    CGlass::WindowRespondsToCollision(&obj,400.f,CVector{0.f,0.f,0.f},p,true);
                    if (obj.objectFlags.bGlassBrokenAltogether) {
                        m_Household.ObserveBreak(id);
                        m_Status="Native glass break confirmed; physical repair requires a fresh pane.";
                    } else m_Status="Engine did not confirm glass break.";
                }
                ImGui::EndDisabled();
            }
        }
        if (item->kind==hh::EntryDoorKind && IsNativeHingedDoor(obj)) {
            const float angle=DoorAngleDelta(obj);
            ImGui::Text("Native hinge angle: %.1f degrees",static_cast<double>(angle)*57.2957795);
            if (ImGui::Button("Read actual door position")) {
                m_Status=m_Household.ObserveDoor(id,std::fabs(angle)>0.523599f)
                    ?"Native door position observed.":"Door state rejected by virtual lock.";
            }
            ImGui::BeginDisabled(!close || item->locked || item->condition==0 ||
                !obj.GetIsStatic() || std::fabs(angle)>0.10f || obj.objectFlags.bIsDoorMoving);
            if (ImGui::Button("Nudge native unlocked hinge (test copy only)")) {
                // Small native angular impulse; engine collision and spring remain in charge.
                // No teleport, collision disabling, force-unlock or invented completion.
                obj.SetIsStatic(false);
                obj.AddToMovingList();
                obj.m_vecTurnSpeed.z=0.035f;
                m_Status="Hinge impulse requested; observe actual position after movement.";
            }
            ImGui::EndDisabled();
        }
    }
    ImGui::Separator();
    ImGui::TextDisabled("Actions below change simulation data only.");
    for (unsigned a=0;a<hh::ActionCount;++a) {
        // Preview against a copy, so unsupported/no-op actions are disabled.
        auto preview=m_Household;
        const auto action=static_cast<hh::Action>(a);
        ImGui::BeginDisabled(!preview.Apply(id,action));
        if (ImGui::Button(hh::ActionNames[a])) {
            m_Status=m_Household.Apply(id,action)?"Virtual household state updated.":"Action not available.";
        }
        ImGui::EndDisabled();
    }
    if (ImGui::Button("Remove virtual object")) {
        for (auto& b : m_HouseholdBindings) if (b.item == id) ClearHouseholdBinding(b);
        m_Household.Remove(id);
        m_SelectedItem=0;
        m_Status="Virtual object removed; no game entity deleted.";
    }
    ImGui::EndDisabled();
}

void LivingWorldHouseDebugModule::RenderHouseholdRoutines() {
    namespace hh=livingworld::household;
    if (!ImGui::TreeNode("Linked household activities and routines")) return;
    auto* player=FindPlayerPed();
    const bool safe=player && NearHouse(player,m_House) && player->IsAlive() &&
        player->GetWantedLevel()==eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission();
    const auto local=[this,player,safe](unsigned id) {
        const auto* x=m_Household.Find(id);
        const auto* spot=x?m_House.Find(x->station):nullptr;
        if(!safe||!x||!spot) return false;
        const auto p=player->GetPosition();
        const float dx=p.x-spot->point[0],dy=p.y-spot->point[1];
        return hh::Local(true,!player->bInVehicle,false,static_cast<int>(player->GetAreaCode()),
            *x,dx*dx+dy*dy,p.z-spot->point[2]);
    };
    ImGui::TextWrapped("Use nearby registered item IDs. Food, detergent and repair kits are household stock, not CJ's GTA inventory. Automatic routines run only while locally safe.");
    ImGui::BeginDisabled(!safe);
    ImGui::Checkbox("Automatic virtual pet routine",&m_AutoPets);
    ImGui::Checkbox("Automatic virtual housekeeping",&m_AutoClean);
    ImGui::InputInt("Source / ingredients / supply ID",&m_SourceId);
    ImGui::InputInt("Destination / appliance / pet ID",&m_TargetId);
    ImGui::InputInt("Prepared meal ID",&m_MealId);
    ImGui::InputInt("Transfer units",&m_TransferCount);
    const auto src=static_cast<unsigned>(m_SourceId),dst=static_cast<unsigned>(m_TargetId),
        meal=static_cast<unsigned>(m_MealId);
    ImGui::BeginDisabled(!local(src)||!local(dst));
    if(ImGui::Button("Transfer stock")) m_Status=m_TransferCount>0&&
        m_Household.Transfer(src,dst,static_cast<unsigned>(m_TransferCount))?"Stock moved.":"Transfer rejected.";
    ImGui::BeginDisabled(!local(meal));
    if(ImGui::Button("Cook meal with powered appliance")) {
        const auto* appliance=m_Household.Find(dst);
        const auto* spot=appliance?m_House.Find(appliance->station):nullptr;
        const bool cooked=m_Household.Cook(dst,src,meal);
        if(cooked&&spot) RequestPlayerHouseActivity(player,*spot); // ambient request, not completion
        m_Status=cooked?"Virtual meal prepared.":"Recipe rejected.";
    }
    ImGui::EndDisabled();
    if(ImGui::Button("Feed pet from stock")) m_Status=m_Household.FeedFromStock(dst,src)
        ?"Pet food consumed.":"Feeding rejected.";
    if(ImGui::Button("Clean using detergent")) m_Status=m_Household.CleanWithSupply(dst,src)
        ?"Object cleaned in simulation.":"Cleaning rejected.";
    if(ImGui::Button("Repair using kit (simulation only)")) m_Status=m_Household.RepairWithSupply(dst,src)
        ?"Virtual object repaired.":"Repair rejected.";
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::TreePop();
}

void LivingWorldHouseDebugModule::RenderEliteVillas() {
    namespace ev=livingworld::elite;
    if (!ImGui::CollapsingHeader("Elite villas - independent catalogue and visits")) return;
    if (ImGui::BeginCombo("Villa",ev::Villas[static_cast<std::size_t>(m_EliteSelected)].name)) {
        for (std::size_t i=0;i<ev::Villas.size();++i)
            if (ImGui::Selectable(ev::Villas[i].name,static_cast<std::size_t>(m_EliteSelected)==i))
                m_EliteSelected=static_cast<int>(i);
        ImGui::EndCombo();
    }
    const auto id=static_cast<std::size_t>(m_EliteSelected);
    const auto& v=ev::Villas[id];
    const auto& state=m_EliteVillas.All()[id];
    ImGui::Text("%s | %s",v.owner,ev::FactionName(v.faction));
    ImGui::TextWrapped("%s - %s",v.profession,v.architecture);
    ImGui::TextWrapped("Proposed district: %s",v.district);
    ImGui::Text("%u floors | %u beds | %u baths | %u garage slots",v.floors,v.bedrooms,v.bathrooms,v.garageSlots);
    ImGui::Text("Luxury %u/5 | security %u/5 | reputation %d",v.luxury,v.security,state.reputation);
    ImGui::Text("Target staff: %u guards, %u domestic, %u chauffeurs | guests %u",v.guards,v.domestic,v.chauffeurs,v.maxGuests);
    ImGui::TextWrapped("Rooms: %s",v.rooms);
    ImGui::TextWrapped("Fleet concept: %s",v.fleet);
    ImGui::TextWrapped("Equipment concept: %s",v.equipment);
    ImGui::TextWrapped("Mission concept: %s",v.mission);
    const auto hour=static_cast<unsigned>(CClock::GetGameClockHours());
    ImGui::Text("Event: %s (%02u:00-%02u:00) | %s",v.event,v.eventStart,v.eventEnd,ev::EventActive(v,hour)?"active":"closed");
    auto* player=FindPlayerPed();
    const bool safe=player&&player->IsAlive()&&!player->bInVehicle&&
        player->GetWantedLevel()==eWantedLevel::WANTED_CLEAN&&!CTheScripts::IsPlayerOnAMission();
    std::array<float,3> point{};
    unsigned area=0;
    if(player) {
        const auto p=player->GetPosition();
        point={p.x,p.y,p.z};
        area=static_cast<unsigned>(player->GetAreaCode());
    }
    ImGui::TextWrapped("Survey an existing reachable entrance manually. No building, NPC, vehicle or gate is spawned. This catalogue does not modify CJ's current house.");
    ImGui::BeginDisabled(!safe||state.surveyed);
    if(ImGui::Button("Register CJ position as this villa entrance"))
        m_Status=m_EliteVillas.Survey(id,point,area)?"Villa entrance registered.":"Invalid or overlapping villa entrance.";
    ImGui::EndDisabled();
    if(state.surveyed) ImGui::Text("Registered area %u | visits %u",state.area,state.visits);
    const auto access=m_EliteVillas.Query(id,point,area,hour,safe);
    const char* accessName="Unmapped";
    switch(access) {
        case ev::Access::Unmapped: break;
        case ev::Access::NotLocal: accessName="Not local / unsafe"; break;
        case ev::Access::Closed: accessName="Event closed"; break;
        case ev::Access::InviteOnly: accessName="Invitation required"; break;
        case ev::Access::Guest: accessName="Guest eligible"; break;
    }
    ImGui::Text("Simulated access: %s",accessName);
    ImGui::BeginDisabled(access!=ev::Access::Guest&&access!=ev::Access::InviteOnly);
    if(ImGui::Button("Simulate owner introduction (+5 reputation)"))
        m_Status=m_EliteVillas.Meet(id,point,area,hour,safe)?"Reputation updated.":"Introduction unavailable.";
    ImGui::EndDisabled();
    ImGui::BeginDisabled(access!=ev::Access::Guest);
    if(ImGui::Button("Record simulated visit"))
        m_Status=m_EliteVillas.Visit(id,point,area,hour,safe)?"Visit recorded.":"Visit rejected.";
    ImGui::EndDisabled();
    ImGui::TextDisabled("Prototype relationship counters; no physical access or mission dispatch.");
}

json LivingWorldHouseDebugModule::Serialize() const {
    if (m_ReadOnly) return m_RawState;
    json spots = json::array();
    for (const auto& spot : m_House.Spots()) {
        spots.push_back({{"id", spot.id}, {"type", static_cast<int>(spot.type)}, {"position", spot.point}});
    }
    json layout=json::array();
    for(const auto& item:m_EstateLayout)
        layout.push_back({{"kind",static_cast<unsigned>(item.kind)},{"point",item.pose.point},{"heading",item.pose.heading}});
    json items=json::array();
    for (const auto& x:m_Household.Items()) {
        items.push_back(json::array({x.id,x.kind,x.station,x.area,x.condition,x.cleanliness,x.stock,
            x.hunger,x.mood,x.energy,x.opened?1:0,x.powered?1:0,x.locked?1:0,x.channel,x.volume}));
    }
    json villas=json::array();
    for(const auto& v:m_EliteVillas.All()) villas.push_back({{"surveyed",v.surveyed},{"entrance",v.entrance},{"area",v.area},{"reputation",v.reputation},{"visits",v.visits}});
    return json{{"eliteVillas",{{"version",1},{"records",std::move(villas)}}},
                {"open", m_IsOpen}, {"hasHome", m_House.HasHome()}, {"estateLayout",std::move(layout)},
                {"centre", m_House.Home()}, {"spots", std::move(spots)},
                {"nextId", m_House.NextId()}, {"homeLifeArea",m_HomeLifeArea},
                {"homeLife", {m_HomeLife.food,m_HomeLife.water,m_HomeLife.power,m_HomeLife.cleaning,
                    m_HomeLife.energy,m_HomeLife.fullness,m_HomeLife.hygiene,m_HomeLife.comfort,
                    m_HomeLife.fitness,m_HomeLife.cleanliness,m_HomeLife.petCare}},
                {"household", {{"version",2},{"next",m_Household.NextId()},{"items",std::move(items)}}}};
}

void LivingWorldHouseDebugModule::Deserialize(const json& state) {
    // Never resurrect live NPC sessions or object refs from settings JSON.
    ClearHouseholdBindings();
    m_HouseClock.Reset();
    m_AutoPets=m_AutoClean=false;
    m_Guests.Release(nullptr, m_House, false);
    ClearBoundObject();
    ClearEstateProps();
    m_Lift.Reset();m_ActivityProp=-1;
    m_HomeSession.Cancel();
    m_Utilities.Reset();
    if (state.is_object()) {
        if (auto it = state.find("open"); it != state.end() && it->is_boolean()) {
            m_IsOpen = it->get<bool>();
        }
    }
    auto reject = [this, &state]() {
        m_ReadOnly = true;
        m_RawState = state;
        m_PartyEnabled = false;
        m_Status = "Invalid House Party JSON: preserved in read-only recovery state.";
    };
    if (!state.is_object()) {
        reject();
        return;
    }
    bool hasHome = false;
    std::array<float, 3> centre{};
    std::vector<HouseSpot> spots;
    std::uint32_t nextId = 0;
    HomeLifeState life{};
    int lifeArea=-1;
    std::vector<SavedEstateProp> layout;
    try {
        if(const auto it=state.find("homeLife");it!=state.end()){
            if(!it->is_array()||it->size()!=11){reject();return;}
            std::array<unsigned,11> values{};
            for(std::size_t i=0;i<values.size();i++){
                const auto& n=it->at(i);
                if(!n.is_number_integer()||(n.is_number_unsigned()&&n.get<std::uint64_t>()>100)){reject();return;}
                auto v=n.get<std::int64_t>();if(v<0||v>100){reject();return;}
                values[i]=static_cast<unsigned>(v);
            }
            life={values[0],values[1],values[2],values[3],values[4],values[5],values[6],values[7],values[8],values[9],values[10]};
        }
        if(const auto it=state.find("homeLifeArea");it!=state.end()){
            if(!it->is_number_integer()||(it->is_number_unsigned()&&it->get<std::uint64_t>()>255)){reject();return;}
            auto n=it->get<std::int64_t>();if(n< -1||n>255){reject();return;}
            lifeArea=static_cast<int>(n);
        }
        if (!state.contains("hasHome") || !state.at("hasHome").is_boolean()) {
            reject();
            return;
        }
        hasHome = state.at("hasHome").get<bool>();
        centre = state.at("centre").get<std::array<float, 3>>();
        const auto& saved = state.at("spots");
        if (!saved.is_array() || saved.size() > HouseActivityPolicy::MaxSpots) {
            reject();
            return;
        }
        for (const auto& value : saved) {
            if (!value.is_object() || !value.contains("id") || !value.contains("type")
                || !value.at("id").is_number_integer() || !value.at("type").is_number_integer()) {
                reject();
                return;
            }
            const auto id = value.at("id").get<std::int64_t>();
            const auto type = value.at("type").get<std::int64_t>();
            if (id <= 0 || id > 10000 || !IsValidHouseStationValue(type)) {
                reject();
                return;
            }
            spots.push_back({static_cast<std::uint32_t>(id), static_cast<HouseStation>(type),
                             value.at("position").get<std::array<float, 3>>()});
        }
        if(const auto it=state.find("estateLayout");it!=state.end()){
            if(!it->is_array()||it->size()>MaxEstateLayout){reject();return;}
            for(const auto& v:*it){
                const auto& k=v.at("kind");
                if(!k.is_number_integer()||(k.is_number_unsigned()&&k.get<std::uint64_t>()>=static_cast<unsigned>(EstatePropKind::Count))){reject();return;}
                const auto kind=k.get<std::int64_t>();
                const auto& p=v.at("point");
                if(kind<0||kind>=static_cast<std::int64_t>(EstatePropKind::Count)||!p.is_array()||p.size()!=3||
                    !v.at("heading").is_number()){reject();return;}
                for(const auto& n:p)if(!n.is_number()){reject();return;}
                layout.push_back({static_cast<EstatePropKind>(kind),
                    {p.get<PropPoint>(),v.at("heading").get<float>()}});
            }
            if(!layout.empty()&&(!hasHome||!ValidEstateLayout(layout,centre,lifeArea))){reject();return;}
        }
        if (const auto it = state.find("nextId"); it != state.end()) {
            if (!it->is_number_integer()) {
                reject();
                return;
            }
            const auto next = it->get<std::int64_t>();
            if (next < 1 || next > 10001) {
                reject();
                return;
            }
            nextId = static_cast<std::uint32_t>(next);
        }
    } catch (const json::exception&) {
        reject();
        return;
    }
    auto restored = m_House;
    if (!restored.Restore(hasHome, centre, spots, nextId)) {
        reject();
        return;
    }
    namespace hh = livingworld::household;
    hh::State restoredHousehold;
    try {
        if (const auto it=state.find("household"); it!=state.end()) {
            if (!it->is_object() || !it->at("version").is_number_integer()
                || !it->at("next").is_number_integer()) { reject(); return; }
            const auto version=it->at("version").get<std::int64_t>();
            if(version!=1&&version!=2) { reject(); return; }
            const auto next=it->at("next").get<std::int64_t>();
            const auto& rows=it->at("items");
            if(next<1||next>100001||!rows.is_array()||rows.size()>hh::State::Limit) { reject(); return; }
            std::vector<hh::Item> xs;
            for (const auto& row:rows) {
                if(!row.is_array()||row.size()!=(version==1?13u:15u)) { reject(); return; }
                std::array<int,15> v{};
                v[14]=50;
                for(std::size_t i=0;i<row.size();++i) {
                    if(!row[i].is_number_integer()) { reject(); return; }
                    const auto n=row[i].get<std::int64_t>();
                    if(n<0||n>100000) { reject(); return; }
                    v[i]=static_cast<int>(n);
                }
                if(v[10]>1||v[11]>1||v[12]>1) { reject(); return; }
                hh::Item x{static_cast<unsigned>(v[0]),static_cast<unsigned>(v[1]),
                    static_cast<unsigned>(v[2]),static_cast<unsigned>(v[3]),v[4],v[5],v[6],
                    v[7],v[8],v[9],v[10]!=0,v[11]!=0,v[12]!=0,v[13],v[14]};
                if(!restored.Find(x.station)) { reject(); return; }
                xs.push_back(x);
            }
            if(!restoredHousehold.Restore(xs,static_cast<unsigned>(next))) { reject(); return; }
        }
    } catch (const json::exception&) { reject(); return; }
    elite::District restoredVillas;
    try {
        if(const auto it=state.find("eliteVillas");it!=state.end()) {
            if(!it->is_object()||!it->at("version").is_number_integer()||it->at("version")!=1) { reject(); return; }
            const auto& rows=it->at("records");
            elite::District::Records records{};
            if(!rows.is_array()||rows.size()!=records.size()) { reject(); return; }
            for(std::size_t i=0;i<records.size();++i) {
                const auto& row=rows[i];
                if(!row.is_object()||!row.at("surveyed").is_boolean()||!row.at("area").is_number_integer()||
                   !row.at("reputation").is_number_integer()||!row.at("visits").is_number_integer()) { reject(); return; }
                const auto area=row.at("area").get<std::int64_t>(), rep=row.at("reputation").get<std::int64_t>(),
                    visits=row.at("visits").get<std::int64_t>();
                if(area<0||area>255||rep<0||rep>100||visits<0||visits>100000) { reject(); return; }
                records[i]={row.at("surveyed").get<bool>(),row.at("entrance").get<std::array<float,3>>(),
                    static_cast<unsigned>(area),static_cast<int>(rep),static_cast<unsigned>(visits)};
            }
            if(!restoredVillas.Restore(records)) { reject(); return; }
        }
    } catch(const json::exception&) { reject(); return; }
    m_EliteVillas=std::move(restoredVillas);
    m_EliteSelected=0;
    m_House = std::move(restored);
    m_EstateLayout=std::move(layout);m_LayoutSelected=0;
    m_HomeLife=life;
    m_HomeLifeArea=hasHome?lifeArea:-1;
    m_Household=std::move(restoredHousehold);
    m_SelectedItem=0;
    m_ReadOnly = false;
    m_RawState = json{};
    m_PartyEnabled = false; // Never auto-restart NPC actions on load.
    m_SelectedSpot = 0;
}

