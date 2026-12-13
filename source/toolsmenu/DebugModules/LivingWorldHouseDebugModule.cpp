#include "StdInc.h"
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

#include <imgui.h>
#include <array>
#include <iterator>
#include <cstdint>
#include <cmath>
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
}

namespace {
CObject* FindNearestObject(CPlayerPed* player, const HouseSpot& station) {
    auto* pool = GetObjectPool();
    if (!pool || !player || player->bInVehicle) return nullptr;
    CObject* best{};
    float bestDistance = 9.f;
    const auto playerPos = player->GetPosition();
    for (auto& obj : pool->GetAllValid()) {
        if (obj.objectFlags.bDoNotRender || obj.GetAreaCode() != player->GetAreaCode()) continue;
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

LivingWorldHouseDebugModule::~LivingWorldHouseDebugModule() {
    ClearBoundObject();
    m_Guests.Release(nullptr, m_House, false);
}

void LivingWorldHouseDebugModule::ClearBoundObject() {
    CEntity::SafeCleanUpRef(m_BoundObject);
    m_BoundObject = nullptr;
    m_BoundSpot = 0;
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

void LivingWorldHouseDebugModule::Update() {
    if (m_ReadOnly) {
        m_HomeSession.Cancel();
        if (m_Guests.Active()) m_Guests.Release(nullptr, m_House, false);
        return;
    }
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    m_Utilities.Tick(now,HomeUtilityContext(),m_HomeLife);
    if(m_HomeSession.Active()) {
        const bool safe=HomeLifeSafe(m_HomeSession.Id(),m_HomeSession.Area());
        if(m_HomeSession.Update(now,safe,m_HomeLife))m_Status="Home activity completed; virtual resources and wellness updated.";
        else if(!m_HomeSession.Active())m_Status="Home activity cancelled; no effects applied.";
    }
    const bool previouslyActive = m_Guests.Active();
    m_Guests.Update(FindPlayerPed(), m_House, now);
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

    ImGui::SetNextWindowSize({540.f, 480.f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - House Party (experimental)", &m_IsOpen)) {
        ImGui::TextWrapped("Place virtual stations in an ALREADY reachable building. NPCs use GTA native movement/idle tasks; no 3D furniture is spawned.");
        if (m_ReadOnly) {
            ImGui::TextWrapped("RECOVERY: Invalid House Party save. Original JSON preserved. Editing disabled; back up DebugModules.json.");
        }
        ImGui::BeginDisabled(m_ReadOnly);
        if (ImGui::Button("Set CJ position as house centre")) {
            if (m_Guests.Active()) {
                m_Status = "Release temporary house guests before changing the home.";
            } else if (auto* player = FindPlayerPed(); player && !player->bInVehicle && !CTheScripts::IsPlayerOnAMission()) {
                const auto p = player->GetPosition();
                ClearBoundObject();
                m_House.SetHome({p.x, p.y, p.z});
                m_HomeSession.Cancel();
                m_Utilities.Reset();
                m_HomeLifeArea=static_cast<int>(player->GetAreaCode());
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
                : "Recruit ordinary nearby NPCs first; on foot, off mission, with activity spots marked.";
        }
        if (ImGui::Button("Fill the house to 12 total guests")) {
            const auto added = m_Guests.PopulateTo(FindPlayerPed(), m_House,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()), 12);
            m_HasGuestDispatch = false;
            m_Status = added ? "Built-in GTA civilians invited; count shown above. Real NPC tasks requested."
                : "No new guests: need >=4 activity stations, nearby CJ, off mission, and free ped-pool slots.";
        }
        ImGui::SameLine();
        if (ImGui::Button("Fill the house to 24 guests")) {
            const auto added = m_Guests.PopulateTo(FindPlayerPed(), m_House,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()), 24);
            m_HasGuestDispatch = false;
            m_Status = added ? "Additional civilians invited, capped at 24 and engine-safe pool reserve."
                : "No new guests: need >=8 marked stations and sufficient free ped-pool slots.";
        }
        if (ImGui::Button("Release temporary guest activities")) {
            m_Guests.Release(FindPlayerPed(), m_House, true);
            m_Status = "Civilian NPC ownership restored; gang membership unchanged.";
        }
        if (ImGui::Button("Give gang separate house activities now")) {
            const auto sent = AssignFollowers();
            m_Status = sent ? "Native gang activity tasks requested; group AI may override them."
                : "No available recruited followers near the marked house.";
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
            m_Status = authorized && RequestPlayerHouseActivity(player, *spot)
                ? "Ambient task requested beside the real object (no functional TV/gameplay yet)."
                : "Move near the bound object and station; check area, mission, and object presence.";
        }
        if (ImGui::Button("CJ: use selected nearby station")) {
            const auto* spot = m_House.Find(m_SelectedSpot);
            m_Status = spot && RequestPlayerHouseActivity(FindPlayerPed(), *spot)
                ? "Native CJ ambient action requested (not a functional 3D object)."
                : "Select a station, stand within 3m, and exit any mission.";
        }
        RenderHomeLife();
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
    const bool ready=HomeLifeSafe(m_SelectedSpot,m_HomeLifeArea)&&!m_HomeSession.Active();
    ImGui::Text("Selected activity: %s",ActivityName(action));
    ImGui::BeginDisabled(!ready||!CanBeginHomeActivity(m_HomeLife,action));
    if(ImGui::Button("Begin timed household activity")){
        if(RequestPlayerHouseActivity(player,*spot)&&
            m_HomeSession.Start(spot->id,action,m_HomeLifeArea,
                static_cast<std::uint32_t>(CTimer::GetTimeInMS()),m_HomeLife))
            m_Status="Ambient animation requested. Remain near station until timed activity completes.";
        else m_Status="Native task unavailable; no household effect.";
    }
    ImGui::EndDisabled();
    if(m_HomeSession.Active()){
        ImGui::Text("In progress: %s",ActivityName(m_HomeSession.Activity()));
        if(ImGui::Button("Cancel household activity"))m_HomeSession.Cancel();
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

json LivingWorldHouseDebugModule::Serialize() const {
    if (m_ReadOnly) return m_RawState;
    json spots = json::array();
    for (const auto& spot : m_House.Spots()) {
        spots.push_back({{"id", spot.id}, {"type", static_cast<int>(spot.type)}, {"position", spot.point}});
    }
    return json{{"open", m_IsOpen}, {"hasHome", m_House.HasHome()},
                {"centre", m_House.Home()}, {"spots", std::move(spots)},
                {"nextId", m_House.NextId()}, {"homeLifeArea",m_HomeLifeArea},
                {"homeLife", {m_HomeLife.food,m_HomeLife.water,m_HomeLife.power,m_HomeLife.cleaning,
                    m_HomeLife.energy,m_HomeLife.fullness,m_HomeLife.hygiene,m_HomeLife.comfort,
                    m_HomeLife.fitness,m_HomeLife.cleanliness,m_HomeLife.petCare}}};
}

void LivingWorldHouseDebugModule::Deserialize(const json& state) {
    // Never resurrect live NPC sessions or object refs from settings JSON.
    m_Guests.Release(nullptr, m_House, false);
    ClearBoundObject();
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
    m_House = std::move(restored);
    m_HomeLife=life;
    m_HomeLifeArea=hasHome?lifeArea:-1;
    m_ReadOnly = false;
    m_RawState = json{};
    m_PartyEnabled = false; // Never auto-restart NPC actions on load.
    m_SelectedSpot = 0;
}

