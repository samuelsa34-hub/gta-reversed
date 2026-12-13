#include "StdInc.h"
#include "LivingWorldHouseDebugModule.h"
#include "extensions/LivingWorld/HouseSocialRuntime.h"
#include "extensions/LivingWorld/HomeGuestPolicy.h"
#include "Pools/Pools.h"
#include "Pools/ObjectPool.h"
#include "Object.h"
#include "Entity.h"
#include "PlayerPed.h"
#include "Glass.h"
#include "Clock.h"
#include "CollisionData.h"
#include "ColTriangle.h"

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

void LivingWorldHouseDebugModule::Update() {
    for (auto& b : m_HouseholdBindings) if (b.item && !ValidHouseholdBinding(b)) ClearHouseholdBinding(b);
    if (m_ReadOnly) {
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
        RenderEliteVillas();
        if (ImGui::Button("Set CJ position as house centre")) {
            if (m_Guests.Active()) {
                m_Status = "Release temporary house guests before changing the home.";
            } else if (auto* player = FindPlayerPed(); player && !player->bInVehicle && !CTheScripts::IsPlayerOnAMission()) {
                const auto p = player->GetPosition();
                ClearBoundObject();
                m_House.SetHome({p.x, p.y, p.z});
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
                    m_BoundSpot = spot->id;
                    m_Status = "Bound a real loaded CObject for contextual action in this session.";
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
        RenderHousehold();
        ImGui::EndDisabled();
        ImGui::Separator();
        ImGui::Text("NPC activity commands sent: %zu", m_CommandsSent);
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Temporary NPC tasks: not a persistent household simulation.");
    }
    ImGui::End();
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
    json items=json::array();
    for (const auto& x:m_Household.Items()) {
        items.push_back(json::array({x.id,x.kind,x.station,x.area,x.condition,x.cleanliness,x.stock,
            x.hunger,x.mood,x.energy,x.opened?1:0,x.powered?1:0,x.locked?1:0,x.channel,x.volume}));
    }
    json villas=json::array();
    for(const auto& v:m_EliteVillas.All()) villas.push_back({{"surveyed",v.surveyed},{"entrance",v.entrance},{"area",v.area},{"reputation",v.reputation},{"visits",v.visits}});
    return json{{"eliteVillas",{{"version",1},{"records",std::move(villas)}}},{"open", m_IsOpen}, {"hasHome", m_House.HasHome()},
                {"centre", m_House.Home()}, {"spots", std::move(spots)},
                {"nextId", m_House.NextId()},
                {"household", {{"version",2},{"next",m_Household.NextId()},{"items",std::move(items)}}}};
}

void LivingWorldHouseDebugModule::Deserialize(const json& state) {
    // Never resurrect live NPC sessions or object refs from settings JSON.
    ClearHouseholdBindings();
    m_HouseClock.Reset();
    m_AutoPets=m_AutoClean=false;
    m_Guests.Release(nullptr, m_House, false);
    ClearBoundObject();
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
    try {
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
    m_Household=std::move(restoredHousehold);
    m_SelectedItem=0;
    m_ReadOnly = false;
    m_RawState = json{};
    m_PartyEnabled = false; // Never auto-restart NPC actions on load.
    m_SelectedSpot = 0;
}

