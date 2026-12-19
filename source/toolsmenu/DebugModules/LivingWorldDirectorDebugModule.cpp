#include "StdInc.h"
#include "extensions/LivingWorld/LivingWorldRuntime.h"
#include "LivingWorldDirectorDebugModule.h"
#include "LivingWorldGarageDebugModule.h"
#include "PlayerPed.h"
#include "Clock.h"
#include "Radar.h"
#include "extensions/LivingWorld/DirectorConnectedPolicy.h"
#include "extensions/LivingWorld/LieutenantPresencePolicy.h"
#include "extensions/LivingWorld/HqConvoyOrder.h"
#include "extensions/LivingWorld/ChauffeurService.h"
#include "extensions/LivingWorld/DirectorSaveCodec.h"
#include "TaskSimpleChat.h"
#include "TaskManager.h"
#include "TaskComplexGoToPointAndStandStill.h"
#include "TaskSimpleStandStill.h"
#include "Entity.h"
#include "EntryExit.h"
#include "EntryExitManager.h"
#include "Pools/Pools.h"
#include "Pools/PedPool.h"
#include "Pools/ObjectPool.h"
#include "Object.h"
#include <cmath>
#include "extensions/LivingWorld/CityLifePolicy.h"
#include "extensions/LivingWorld/EmergencyServicePolicy.h"
#include "extensions/LivingWorld/PoliceStationPolicy.h"
#include "extensions/LivingWorld/PoliceNetworkPolicy.h"
#include "extensions/LivingWorld/BuildingObjectState.h"
#include "extensions/LivingWorld/ReservationHooks.h"

#include <imgui.h>
#include <cstdint>
#include <string>
#include <algorithm>
#include <limits>

using namespace livingworld;

namespace {
//! Give a Director primary task, unless another Living World module drives this ped,
//! and record it so it can be handed back if an original mission starts.
bool IssueDirectorTask(CPed* ped, CTask* task) {
    // LW-024: reserve before mutating; released when the task ends (runtime sweep).
    if (!ped || !task || !livingworld::reservation::TryReserve(ped, livingworld::reservation::Owner::Director)) {
        delete task;
        return false;
    }
    ped->GetTaskManager().SetTask(task, TASK_PRIMARY_PRIMARY);
    livingworld::reservation::NoteTask(ped, livingworld::reservation::Owner::Director);
    return true;
}

bool ReadDirectorWaypoint(float (&target)[3]) {
    for (const auto& trace : CRadar::ms_RadarTrace) {
        if (trace.m_bTrackingBlip && trace.m_nBlipSprite == RADAR_SPRITE_WAYPOINT) {
            const FreeRoamPoint p{trace.m_vPosition.x, trace.m_vPosition.y, trace.m_vPosition.z};
            if (!ValidFreeRoamPoint(p)) return false;
            target[0] = p.x;
            target[1] = p.y;
            target[2] = p.z;
            return true;
        }
    }
    return false;
}
FreeRoamPoint GetPlayerPosition(CPlayerPed* player) {
    if (!player) return {};
    const auto position = player->GetPosition();
    return {position.x, position.y, position.z};
}
// A safely tracked, already recruited GTA follower may be linked to
// a simulated lieutenant contact. No NPC is spawned, renamed or reassigned.
LieutenantPresenceReading ReadLieutenantPresence(
    CPlayerPed* player, CPed* actor, bool isLieutenant
) {
    if (!player || !actor) return {};
    const auto playerPos = player->GetPosition();
    const auto actorPos = actor->GetPosition();
    const float dx = playerPos.x - actorPos.x;
    const float dy = playerPos.y - actorPos.y;
    return {
        .contactIsLieutenant = isLieutenant,
        .recruitedFollower = !actor->IsPlayer() &&
            player->GetPlayerGroup().GetMembership().IsFollower(actor),
        .playerAlive = player->IsAlive(),
        .actorAlive = actor->IsAlive(),
        .playerOnFoot = !player->bInVehicle,
        .actorOnFoot = !actor->bInVehicle,
        .sameArea = player->GetAreaCode() == actor->GetAreaCode(),
        .scriptedMission = CTheScripts::IsPlayerOnAMission(),
        .distanceSquared = dx * dx + dy * dy,
        .heightDifference = actorPos.z - playerPos.z
    };
}

HeadquartersPosition ReadHeadquartersPosition(CPed* ped) {
    if (!ped) return {0.f, 0.f, 0.f, -1};
    const auto p = ped->GetPosition();
    return {p.x, p.y, p.z, static_cast<int>(ped->GetAreaCode())};
}

StaffPoint ToStaffPoint(HeadquartersPosition p) {
    return {p.x, p.y, p.z, p.area};
}

constexpr const char* StaffRoleNames[] = {
    "Chauffeur", "Bodyguard", "Security chief", "Garage manager",
    "Maintenance", "Cook", "Estate manager", "Assistant"
};

const char* StaffStatusName(StaffStatus status) {
    switch (status) {
    case StaffStatus::OffDuty: return "Off duty (schedule)";
    case StaffStatus::Unlinked: return "On duty - no linked actor";
    case StaffStatus::Unavailable: return "On duty - actor unavailable";
    case StaffStatus::AwayFromPost: return "On duty - away from post";
    case StaffStatus::AtPost: return "On duty - observed at post";
    }
    return "Unknown";
}

void RegisterStaffRef(CPed*& actor) {
    if (!actor) return;
    CEntity::SafeRegisterRef(actor);
    const auto address = reinterpret_cast<CEntity**>(&actor);
    for (auto* ref = actor->m_pReferences; ref; ref = ref->m_pNext)
        if (ref->m_ppEntity == address) return;
    actor = nullptr;
}

void ReleaseStaffRef(CPed*& actor) {
    CEntity::SafeCleanUpRef(actor);
}

constexpr const char* HeadquartersDutyNames[] = {
    "Planning", "Security", "Transport / convoys", "Estate management", "Personnel"
};

bool IsLieutenantContact(const SocialRelations& social, std::uint32_t id) {
    for (const auto& contact : social.Contacts()) {
        if (contact.id == id) return contact.role == SocialRole::Lieutenant;
    }
    return false;
}

bool HqTasksFree(CTaskManager& tasks) {
    return !tasks.GetTaskPrimary(TASK_PRIMARY_PHYSICAL_RESPONSE) &&
        !tasks.GetTaskPrimary(TASK_PRIMARY_EVENT_RESPONSE_TEMP) &&
        !tasks.GetTaskPrimary(TASK_PRIMARY_EVENT_RESPONSE_NONTEMP) &&
        !tasks.GetTaskPrimary(TASK_PRIMARY_PRIMARY) &&
        !tasks.GetTaskSecondary(TASK_SECONDARY_ATTACK) &&
        !tasks.GetTaskSecondary(TASK_SECONDARY_DUCK);
}


void RenderCityLife() {
    namespace city = livingworld::city;
    auto* player = FindPlayerPed();
    if (!player) { ImGui::TextUnformatted("No player loaded."); return; }
    const auto p = player->GetPosition();
    const city::Point here{p.x,p.y,p.z,static_cast<int>(player->GetAreaCode())};
    const auto hour = static_cast<unsigned>(CClock::GetGameClockHours());
    ImGui::Text("GTA clock: %02u:00 | area %d", hour, here.area);
    ImGui::TextWrapped("Native portals are discovered, not unlocked or modified. Counts are portal records, not unique buildings.");
    if (auto* pool = CEntryExitManager::GetPool()) {
        unsigned total=0, enabled=0, nearby=0;
        for (auto& door : pool->GetAllValid()) {
            ++total;
            if (door.bEnableAccess && !door.bDeleteEnex && door.IsVisibleByTime()) ++enabled;
            const auto v=door.GetPosition();
            if (city::Near(here,{v.x,v.y,v.z,here.area},80.f,5.f)) ++nearby;
        }
        ImGui::Text("Native portals: %u | enabled/time-visible: %u | nearby coordinates: %u",total,enabled,nearby);
        ImGui::TextWrapped("Nearby coordinates are not proof of access: stacked interiors, scripts and locks may prevent entry. Use the normal GTA marker.");
        unsigned shown=0;
        for (auto& door : pool->GetAllValid()) {
            const auto v=door.GetPosition();
            if (!city::Near(here,{v.x,v.y,v.z,here.area},80.f,5.f) || shown>=20) continue;
            ++shown;
            ImGui::Text("%.8s (%.1f, %.1f, %.1f) -> area %u | %s",door.m_Name,v.x,v.y,v.z,
                static_cast<unsigned>(door.GetMyOrLinkedArea()),
                door.bEnableAccess && !door.bDeleteEnex && door.IsVisibleByTime() ? "candidate" : "closed");
        }
    }
    ImGui::Separator();
    ImGui::TextUnformatted("Nearby native civilians");
    const bool transitioning=CEntryExitManager::WeAreInInteriorTransition();
    const bool safe=player->IsAlive()&&!player->bInVehicle&&player->GetWantedLevel()==eWantedLevel::WANTED_CLEAN&&
        !CTheScripts::IsPlayerOnAMission()&&!transitioning&&
        LivingWorldDirectorDebugModule::HouseContextReady();
    // LW-010: the ped pool is scanned at most every 250 ms for the counters shown here,
    // and again only when the button is pressed. No ped pointer is kept between frames.
    const auto scan=[&](CPed** closestOut)->unsigned {
        unsigned local=0;
        float best=10.f;
        if (auto* pool=GetPedPool()) {
            for (auto& ped:pool->GetAllValid()) {
                if (&ped==player || !ped.IsCivilian() || !ped.IsAlive()) continue;
                const auto q=ped.GetPosition();
                const city::Point there{q.x,q.y,q.z,static_cast<int>(ped.GetAreaCode())};
                if (city::Near(here,there,25.f,3.f)) ++local;
                if (!safe || !city::Near(here,there,3.f,1.5f) ||
                    ped.bInVehicle || !ped.IsCreatedBy(PED_GAME) || ped.GetGroup() ||
                    LivingWorldDirectorDebugModule::IsHouseActorReserved(&ped) ||
                    !HqTasksFree(ped.GetTaskManager())) continue;
                const float dx=p.x-q.x,dy=p.y-q.y,d=dx*dx+dy*dy;
                if (d<best) {best=d;*closestOut=&ped;}
            }
        }
        return local;
    };
    static std::uint32_t s_CityScanAt{};
    static unsigned s_CityLocal{};
    static bool s_CityGreetable{};
    const auto nowMs=static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    if (nowMs-s_CityScanAt>=250u || nowMs<s_CityScanAt) {
        CPed* candidate=nullptr;
        s_CityLocal=scan(&candidate);
        s_CityGreetable=candidate!=nullptr;
        s_CityScanAt=nowMs;
    }
    ImGui::Text("Living civilians within 25m on same area/floor: %u",s_CityLocal);
    ImGui::BeginDisabled(!s_CityGreetable);
    if (ImGui::Button("Greet nearest available civilian")) {
        // A short native animation only; no lasting pointer, dialogue audio or identity assignment.
        CPed* closest=nullptr;
        scan(&closest);
        if (closest) IssueDirectorTask(closest, new CTaskSimpleChat{3'000u});
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("Greeting is an animation request, not generated speech. Busy, grouped, mission and reserved actors are excluded.");
    ImGui::Separator();
    ImGui::TextUnformatted("City simulation preview (virtual, not spawned)");
    static int selected=0;
    if (ImGui::BeginCombo("Venue template",city::Venues[static_cast<unsigned>(selected)].name.data())) {
        for (unsigned i=0;i<city::Venues.size();++i) {
            if (ImGui::Selectable(city::Venues[i].name.data(),selected==static_cast<int>(i))) selected=static_cast<int>(i);
        }
        ImGui::EndCombo();
    }
    const auto v=static_cast<city::Venue>(selected);
    const auto& spec=city::Venues[static_cast<unsigned>(selected)];
    static bool invited=false,appointment=false,permission=false;
    ImGui::Checkbox("Invitation (preview)",&invited);
    ImGui::Checkbox("Appointment (preview)",&appointment);
    ImGui::Checkbox("Permission (preview)",&permission);
    ImGui::Text("Opening hours %02u-%02u | simulated occupants %u / %u",spec.opens,spec.closes,city::Occupancy(v,hour),spec.capacity);
    ImGui::Text("Simulated access: %s",city::CanEnter(v,hour,invited,appointment,permission)?"allowed":"denied");
    constexpr const char* roles[]{"Resident","Worker","Student","Visitor","Fisher","Service"};
    for (unsigned i=0;i<6;++i) {
        const auto activity=city::Routine(static_cast<city::Role>(i),hour);
        ImGui::Text("%s: %s",roles[i],city::ActivityNames[static_cast<unsigned>(activity)].data());
    }
    ImGui::TextUnformatted("Planned rooms (not geometry):");
    const auto plan=city::Rooms(v);
    for(const auto room:plan.rooms) if(!room.empty()) ImGui::BulletText("%s",room.data());
    if(v==city::Venue::House || v==city::Venue::Apartment) {
        static int homeId=1;
        ImGui::InputInt("Virtual household ID",&homeId);
        if(homeId<1) homeId=1;
        for(unsigned slot=0;slot<6;++slot) {
            const auto person=city::HouseholdMember(static_cast<std::uint32_t>(homeId),slot);
            const auto activity=city::Routine(person.role,hour,person.offset);
            ImGui::Text("Member %u | %s | %s | %s",slot+1,city::AgeName(person.age),
                city::ActivityNames[static_cast<unsigned>(activity)].data(),
                city::AtHome(person,hour)?"at home":"away");
        }
    }
    ImGui::TextWrapped("Future authored building scenes will use these policies. No building model, child model, physical household or new entrance is created by this preview.");
}

const char* MeetingStateName(HqMeetingState state) {
    switch (state) {
    case HqMeetingState::Idle: return "Not convened";
    case HqMeetingState::Gathering: return "Gathering";
    case HqMeetingState::Briefing: return "Briefing";
    case HqMeetingState::Completed: return "Completed";
    case HqMeetingState::Cancelled: return "Cancelled";
    case HqMeetingState::TimedOut: return "Timed out";
    }
    return "Unknown";
}

const char* MissionStateName(WorldMissionState state) {
    switch (state) {
    case WorldMissionState::Unconfigured: return "Not configured";
    case WorldMissionState::Staged: return "Staged";
    case WorldMissionState::Active: return "In progress";
    case WorldMissionState::Completed: return "Completed";
    case WorldMissionState::Failed: return "Timed out";
    case WorldMissionState::Aborted: return "Aborted";
    }
    return "Unknown";
}
}

LivingWorldDirectorDebugModule::LivingWorldDirectorDebugModule() {
    s_Instance = this;
}

bool LivingWorldDirectorDebugModule::IsHouseActorReserved(const CPed* actor) noexcept {
    if (!actor) return true;
    // A read-only director runs no routine (Update returns early), so it
    // cannot compete with house tasks for any ped.
    if (!s_Instance || s_Instance->m_DirectorReadOnly) return false;
    const auto& self = *s_Instance;
    // Being linked is not enough to block house activities: only routines
    // that actually issue tasks to this ped reserve it.
    if (self.m_StaffRoutine.Enabled() && self.m_Staff.HasActor(actor)) return true;
    if (self.m_HqRoutine.Enabled()) {
        for (const auto& entry : self.m_Lieutenants.Entries()) {
            if (entry.actor == actor && self.m_Headquarters.Find(entry.contactId)) return true;
        }
    }
    // Fleet drivers are only used while seated in their car, and seated peds
    // never receive house tasks (bInVehicle is checked first).
    return false;
}

bool LivingWorldDirectorDebugModule::HouseContextReady() noexcept {
    // Only a running HQ meeting moves the same followers around; contracts,
    // a read-only save or idle bindings no longer block house activities.
    return !s_Instance || s_Instance->m_DirectorReadOnly || !s_Instance->m_Meeting.Active();
}

bool LivingWorldDirectorDebugModule::SpendVehicleBudget(std::uint64_t amount) noexcept {
    return s_Instance && !s_Instance->m_DirectorReadOnly && s_Instance->m_World.Economy().Spend(amount);
}

bool LivingWorldDirectorDebugModule::CreditVehicleBudget(std::uint64_t amount) noexcept {
    return s_Instance && !s_Instance->m_DirectorReadOnly && s_Instance->m_World.Economy().Credit(amount);
}

LivingWorldDirectorDebugModule::~LivingWorldDirectorDebugModule() {
    if (s_Instance == this) s_Instance = nullptr;
    SharedHqConvoyOrder().Cancel();
    m_Staff.Clear(ReleaseStaffRef);
    ClearBoundLieutenants();
}

void LivingWorldDirectorDebugModule::ClearBoundLieutenants() {
    m_Lieutenants.ClearAll([](CPed*& actor) { CEntity::SafeCleanUpRef(actor); });
}

bool LivingWorldDirectorDebugModule::BindNearestFollower(CPlayerPed* player) {
    if (!player || m_SelectedContactId <= 0 ||
        !IsLieutenantContact(m_World.Social(), static_cast<std::uint32_t>(m_SelectedContactId))) return false;
    const auto id = static_cast<std::uint32_t>(m_SelectedContactId);
    if (m_Lieutenants.Find(id)) return false;
    CPed* closest{};
    float closestDistanceSq = LieutenantBindDistanceMeters * LieutenantBindDistanceMeters;
    for (auto* const member : player->GetPlayerGroup().GetMembership().GetFollowers()) {
        if (m_Lieutenants.IsAssigned(member) || m_Staff.HasActor(member)) continue;
        const auto reading = ReadLieutenantPresence(player, member, true);
        if (!CanBindLieutenantActor(reading)) continue;
        if (!closest || reading.distanceSquared < closestDistanceSq) {
            closestDistanceSq = reading.distanceSquared;
            closest = member;
        }
    }
    return m_Lieutenants.Bind(id, closest, RegisterStaffRef);
}

bool LivingWorldDirectorDebugModule::IsBoundLieutenantReady(
    CPlayerPed* player, std::uint32_t contactId
) const {
    const auto* entry = m_Lieutenants.Find(contactId);
    if (!entry || !entry->actor || !player) return false;
    const auto reading = ReadLieutenantPresence(
        player, entry->actor, IsLieutenantContact(m_World.Social(), contactId)
    );
    return CanRequestLieutenantBriefing(reading, contactId, entry->contactId, true);
}

bool LivingWorldDirectorDebugModule::TargetAvailable(FreeRoamPoint target) const {
    if (m_World.Missions().State() == WorldMissionState::Active &&
        LieutenantTargetsOverlap(target, m_DeliveryTarget)) return false;
    for (const auto& entry : m_Lieutenants.Entries()) {
        if (entry.mission.State() == WorldMissionState::Active &&
            LieutenantTargetsOverlap(target, entry.target)) return false;
    }
    return true;
}

void LivingWorldDirectorDebugModule::UpdateLieutenantContracts(
    CPlayerPed* player, std::uint32_t now, bool playerAlive, bool scriptedMission
) {
    for (auto& entry : m_Lieutenants.Entries()) {
        if (!entry.contactId) continue;
        if (!entry.actor || !playerAlive || scriptedMission ||
            !entry.actor->IsAlive() ||
            !player->GetPlayerGroup().GetMembership().IsFollower(entry.actor) ||
            !IsLieutenantContact(m_World.Social(), entry.contactId)) {
            m_Lieutenants.Clear(entry.contactId,
                [](CPed*& actor) { CEntity::SafeCleanUpRef(actor); });
            m_Status = "Lieutenant unavailable; binding and its contract cleared.";
            continue;
        }
        auto& mission = entry.mission;
        if (mission.State() != WorldMissionState::Active) continue;
        mission.Tick(now);
        if (mission.State() != WorldMissionState::Active) {
            m_Status = "A lieutenant contract timed out.";
            continue;
        }
        if (!ReachedFreeRoamWaypoint(GetPlayerPosition(player), entry.target, true, false) ||
            !mission.FinishCurrentObjective() ||
            mission.State() != WorldMissionState::Completed) continue;
        // Only the Active -> Completed transition attempts the reward.
        const bool credited = m_World.Economy().Credit(mission.RewardIfCompleted());
        if (credited) {
            for (const auto& contact : m_World.Social().Contacts()) {
                if (contact.id != entry.contactId) continue;
                const auto bonus = static_cast<int>(std::min(5u, 100u - contact.trust));
                if (bonus > 0) m_World.Social().AdjustTrust(contact.id, bonus);
                m_World.Social().ClearInvitation(contact.id);
                break;
            }
        }
        m_Status = credited ? "Lieutenant contract complete; virtual reward posted."
                            : "Lieutenant contract complete; virtual budget cannot accept reward.";
    }
}

void LivingWorldDirectorDebugModule::UpdateHeadquartersRoutine(
    CPlayerPed* player, std::uint32_t now, bool playerAlive, bool scriptedMission
) {
    if (SharedChauffeurService().service.Active() || SharedChauffeurService().convoyActive ||
        m_Meeting.Active() || SharedHqConvoyOrder().Pending() ||
        SharedHqConvoyOrder().Dispatched() || !m_HqRoutine.Poll(now)) return;
    if (!playerAlive || scriptedMission || player->bInVehicle ||
        player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN || !m_Headquarters.HasCenter() ||
        m_World.Missions().State() == WorldMissionState::Active) return;
    // Do not interfere with any contract already accepted by CJ.
    for (const auto& entry : m_Lieutenants.Entries()) {
        if (entry.mission.State() == WorldMissionState::Active) return;
    }
    const auto playerPos = ReadHeadquartersPosition(player);
    if (!HeadquartersWithin(playerPos, m_Headquarters.Center(), 120.f, 25.f)) return;
    for (const auto& office : m_Headquarters.Offices()) {
        if (!office.contactId) continue;
        const auto* entry = m_Lieutenants.Find(office.contactId);
        auto* actor = entry ? entry->actor : nullptr;
        if (!actor || actor == player || !actor->IsAlive() || actor->bInVehicle ||
            !player->GetPlayerGroup().GetMembership().IsFollower(actor) ||
            !IsLieutenantContact(m_World.Social(), office.contactId)) continue;
        const auto* fleet = LivingWorldGarageDebugModule::GetFleet();
        if (fleet && std::any_of(fleet->Entries().begin(), fleet->Entries().end(),
            [actor](const auto& binding) { return binding.driver == actor; })) continue;
        const auto actorPos = ReadHeadquartersPosition(actor);
        // Existing same-floor positions only; no teleportation or cross-floor routing.
        const bool local = HeadquartersWithin(actorPos, playerPos, 35.f, 2.5f) &&
            HeadquartersWithin(actorPos, office.position, 20.f, 2.5f) &&
            HeadquartersWithin(playerPos, office.position, 35.f, 2.5f);
        if (!local) continue;
        auto& tasks = actor->GetTaskManager();
        const bool tasksFree = HqTasksFree(tasks);
        const auto action = DecideHqRoutine({
            true, true, local, tasksFree,
            HqOnBreak(now, m_HqRoutine.Started(), office.contactId),
            m_Headquarters.AtOffice(office.contactId, actorPos)
        });
        if (action == HqRoutineAction::WalkToOffice) {
            const CVector target{office.position.x, office.position.y, office.position.z};
            IssueDirectorTask(actor, new CTaskComplexGoToPointAndStandStill{
                PEDMOVE_WALK, target, 1.25f, 2.f, false, false
            });
        } else if (action == HqRoutineAction::WorkAtOffice) {
            // Short ambient stand, not an actual office computer or paperwork system.
            IssueDirectorTask(actor, new CTaskSimpleStandStill{8'000, false, true});
        }
        // Break and suspended phases do not issue or cancel native tasks.
    }
}

bool LivingWorldDirectorDebugModule::MeetingContextSafe(CPlayerPed* player) const {
    if (SharedChauffeurService().service.Active() || SharedHqConvoyOrder().Pending() || SharedHqConvoyOrder().Dispatched()) return false;
    if (!player || !player->IsAlive() || player->bInVehicle ||
        CTheScripts::IsPlayerOnAMission() || player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN ||
        !m_HasMeetingRoom || !m_Headquarters.HasCenter() ||
        !HeadquartersWithin(m_MeetingRoom, m_Headquarters.Center(), 120.f, 25.f) ||
        !HeadquartersWithin(ReadHeadquartersPosition(player), m_MeetingRoom, 35.f, 2.5f) ||
        m_World.Missions().State() == WorldMissionState::Active) return false;
    for (const auto& entry : m_Lieutenants.Entries())
        if (entry.mission.State() == WorldMissionState::Active) return false;
    return true;
}

void LivingWorldDirectorDebugModule::UpdateMeeting(CPlayerPed* player, std::uint32_t now) {
    if (!m_Meeting.Active()) return;
    if (!MeetingContextSafe(player)) {
        m_Meeting.Cancel();
        m_Status = "HQ meeting cancelled: CJ unavailable or unsafe context.";
        return;
    }
    std::array<bool, HqMeetingSession::Capacity> present{};
    bool allLinked = true;
    const auto playerPos = ReadHeadquartersPosition(player);
    for (std::size_t i = 0; i < m_Meeting.Members().size(); ++i) {
        const auto id = m_Meeting.Members()[i];
        if (!id) continue;
        const auto* entry = m_Lieutenants.Find(id);
        const auto* actor = entry ? entry->actor : nullptr;
        if (!actor || actor == player || !actor->IsAlive() ||
            !player->GetPlayerGroup().GetMembership().IsFollower(entry->actor) ||
            !IsLieutenantContact(m_World.Social(), id) ||
            !m_Headquarters.Find(id) || m_MeetingSeats[i].contactId != id) {
            allLinked = false;
            continue;
        }
        present[i] = !actor->bInVehicle && HeadquartersWithin(
            ReadHeadquartersPosition(entry->actor), m_MeetingSeats[i].position, 1.5f, 1.5f);
    }
    const auto oldState = m_Meeting.State();
    m_Meeting.Observe(now, true, allLinked,
        HeadquartersWithin(playerPos, m_MeetingRoom, 8.f, 1.5f), present);
    if (!m_Meeting.Active()) {
        m_Status = m_Meeting.State() == HqMeetingState::TimedOut
            ? "HQ meeting timed out." : "HQ meeting cancelled: attendance or binding lost.";
        return;
    }
    if (oldState != HqMeetingState::Gathering ||
        now - m_MeetingLastDispatch < 10'000u) return;
    m_MeetingLastDispatch = now;
    for (std::size_t i = 0; i < m_Meeting.Members().size(); ++i) {
        const auto id = m_Meeting.Members()[i];
        if (!id || present[i]) continue;
        const auto* entry = m_Lieutenants.Find(id);
        auto* actor = entry ? entry->actor : nullptr;
        if (!actor || actor->bInVehicle) continue; // Already validated in the attendance pass.
        const auto pos = ReadHeadquartersPosition(actor);
        const auto target = m_MeetingSeats[i].position;
        if (!HeadquartersWithin(pos, target, 20.f, 2.5f) ||
            !HeadquartersWithin(pos, playerPos, 35.f, 2.5f)) continue;
        auto& tasks = actor->GetTaskManager();
        if (!HqTasksFree(tasks)) continue;
        IssueDirectorTask(actor, new CTaskComplexGoToPointAndStandStill{
            PEDMOVE_WALK, CVector{target.x, target.y, target.z}, 1.25f, 2.f, false, false
        });
    }
}

void LivingWorldDirectorDebugModule::UpdateTransportOrder(CPlayerPed* player, std::uint32_t now) {
    auto& order = SharedHqConvoyOrder();
    order.Tick(now);
    if (!order.Pending()) return;
    const auto id = order.Issuer();
    const auto* office = m_Headquarters.Find(id);
    const auto* entry = m_Lieutenants.Find(id);
    bool safe = player && player->IsAlive() && !CTheScripts::IsPlayerOnAMission() &&
        player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN && !m_Meeting.Active() &&
        m_World.Missions().State() != WorldMissionState::Active &&
        office && office->duty == HeadquartersDuty::Transport && entry && entry->actor &&
        entry->actor->IsAlive() && player->GetPlayerGroup().GetMembership().IsFollower(entry->actor);
    for (const auto& member : m_Lieutenants.Entries())
        if (member.mission.State() == WorldMissionState::Active) safe = false;
    if (!safe) order.Cancel();
}

void LivingWorldDirectorDebugModule::SyncChauffeurGate() const {
    bool busy = m_Meeting.Active() || m_World.Missions().State() == WorldMissionState::Active;
    for (const auto& member : m_Lieutenants.Entries())
        if (member.mission.State() == WorldMissionState::Active) busy = true;
    SharedChauffeurService().directorBusy = busy;
}

void LivingWorldDirectorDebugModule::Simulate() {
    if (m_DirectorReadOnly) {
        SharedChauffeurService().directorBusy = true;
        return;
    }
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    if (m_RebaseAccountingClock) {
        m_World.Economy().RebaseClock(now);
        m_RebaseAccountingClock = false;
    }
    m_World.Tick(now);
    auto* player = FindPlayerPed();
    const bool playerAlive = player && player->IsAlive();
    const bool scriptedMission = CTheScripts::IsPlayerOnAMission();

    UpdateLieutenantContracts(player, now, playerAlive, scriptedMission);
    UpdateStaff(player);
    UpdateTransportOrder(player, now);
    UpdateMeeting(player, now);
    SyncChauffeurGate();
    UpdateHeadquartersRoutine(player, now, playerAlive, scriptedMission);
    UpdateStaffRoutines(player, now);

    // Read-only observation of native GTA wanted level. The ledger is fictional.
    if (m_ObserveWanted && player) {
        const auto level = static_cast<unsigned>(player->GetWantedLevel());
        if (ShouldReportWantedRise(m_WantedBaselineReady, true, scriptedMission,
                                   playerAlive, m_LastWantedLevel, level,
                                   now, m_LastPoliceReportMs, m_HasPoliceReport)) {
            const auto report = m_World.Police().Record(
                EvidenceKind::Witness, WantedReportConfidence(level), now
            );
            if (report) {
                m_LastPoliceReportMs = now;
                m_HasPoliceReport = true;
                m_Status = "GTA wanted-level increased: simulated witness report created.";
            }
        }
        m_WantedBaselineReady = true;
        m_LastWantedLevel = level;
    } else {
        m_WantedBaselineReady = false;
    }

    // Only the fictional estate balance changes; no GTA cash/stat writes.
    if (!scriptedMission) {
        const auto cycle = m_World.Economy().SettleCycle(now, OperatingCosts());
        if (cycle == EstateCycleResult::Settled) {
            m_Status = "Simulated estate cycle: income, upkeep, payroll and household expenses posted.";
        } else if (cycle == EstateCycleResult::Insolvent &&
                   m_LastCycleResult != EstateCycleResult::Insolvent) {
            m_Status = "Business settlement blocked: insufficient virtual funds.";
        } else if (cycle == EstateCycleResult::BalanceFull &&
                   m_LastCycleResult != EstateCycleResult::BalanceFull) {
            m_Status = "Business settlement blocked: virtual account cap.";
        }
        if (cycle == EstateCycleResult::InvalidCosts && m_LastCycleResult != cycle)
            m_Status = "Invalid estate operating costs; settlement refused.";
        m_LastCycleResult = cycle;
    }

    if (m_World.Missions().State() != WorldMissionState::Active) return;
    if (!playerAlive || scriptedMission) {
        m_World.Missions().Abort();
        m_Status = "Contract aborted: scripted GTA mission or CJ unavailable.";
        return;
    }
    if (!ReachedFreeRoamWaypoint(
        GetPlayerPosition(player), m_DeliveryTarget, true, false
    ) || !m_World.Missions().FinishCurrentObjective()) return;
    if (m_World.Missions().State() != WorldMissionState::Completed || m_DeliveryCredited) return;
    const auto credited = m_World.Economy().Credit(m_World.Missions().RewardIfCompleted());
    m_DeliveryCredited = true; // One reward attempt per completed contract.
    m_Status = credited
        ? "Delivery complete: virtual payment posted."
        : "Delivery complete; virtual budget cannot accept reward.";
}

void LivingWorldDirectorDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - Director", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldDirectorDebugModule::RenderWindow() {
    if (!m_IsOpen) return;
    if (livingworld::runtime::RenderBlockedWindow("Living World - Director (experimental)", &m_IsOpen)) return;
    ImGui::SetNextWindowSize({580.0f, 520.0f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - Director (experimental)", &m_IsOpen)) {
        if (m_DirectorReadOnly) {
            ImGui::TextWrapped("DIRECTOR RECOVERY: unsupported or invalid save. Original JSON retained. Editing and simulation disabled. Back up DebugModules.json before repair.");
            ImGui::End();
            return;
        }
        ImGui::TextWrapped("Independent GPS contracts for recruited lieutenants; police, social and budget are simulated.");
        if (ImGui::BeginTabBar("WorldDirectorTabs")) {
            if (ImGui::BeginTabItem("Native objects")) {
                ImGui::TextWrapped("Live streamed objects; experimental ordinary swing-door nudge. No lock changes.");
                auto* player=FindPlayerPed();
                auto* pool=GetObjectPool();
                if(player && pool && !CEntryExitManager::WeAreInInteriorTransition()){
                    const auto p=player->GetPosition();
                    unsigned count=0, shown=0;
                    CObject* ordinaryDoor=nullptr;
                    float nearest=2.25f;
                    const bool safe=player->IsAlive()&&!player->bInVehicle&&
                        player->GetWantedLevel()==eWantedLevel::WANTED_CLEAN&&!CTheScripts::IsPlayerOnAMission()&&
                        LivingWorldDirectorDebugModule::HouseContextReady();
                    for(auto& obj:pool->GetAllValid()){
                        if(obj.GetAreaCode()!=player->GetAreaCode()) continue;
                        const auto q=obj.GetPosition();
                        const float dx=q.x-p.x,dy=q.y-p.y,dz=q.z-p.z;
                        const float d=dx*dx+dy*dy+dz*dz;
                        if(!std::isfinite(d)||d>100.f)continue;
                        ++count;
                        if(safe && d<nearest && std::fabs(dz)<1.f &&
                            obj.m_nObjectType==OBJECT_GAME &&
                            obj.m_nSpecialColResponseCase==COL_SPECIAL_RESPONSE_SWINGDOOR &&
                            obj.m_nGarageDoorGarageIndex<0 && !obj.objectFlags.bIsBroken &&
                            !obj.objectFlags.bIsDoorMoving && !obj.objectFlags.bIsPickup &&
                            obj.physicalFlags.bDisableMoveForce && !obj.physicalFlags.bDisableCollisionForce &&
                            !obj.physicalFlags.bAttachedToEntity && obj.GetIsStatic() &&
                            obj.m_fHealth>0.f && obj.GetRwObject()){
                            nearest=d;ordinaryDoor=&obj;
                        }
                        if(shown>=32)continue;
                        ++shown;
                        const bool swing=obj.m_nSpecialColResponseCase==COL_SPECIAL_RESPONSE_SWINGDOOR;
                        const bool locked=obj.m_nSpecialColResponseCase==COL_SPECIAL_RESPONSE_LOCKDOOR;
                        ImGui::Text("Model %u | %.1fm | %s | health %.0f",
                            static_cast<unsigned>(obj.GetModelIndex()),std::sqrt(d),
                            swing?"Swing door":locked?"Lock door":"Object",obj.m_fHealth);
                        if(swing||locked) ImGui::Text("  Native door flag: %s",obj.objectFlags.bIsDoorOpen?"open":"closed");
                    }
                    ImGui::Text("Nearby streamed objects: %u (first 32 shown)",count);
                    ImGui::BeginDisabled(!ordinaryDoor);
                    if(ImGui::Button("Nudge ordinary swing door (experimental)") && ordinaryDoor){
                        ordinaryDoor->SetIsStatic(false);
                        ordinaryDoor->AddToMovingList();
                        ordinaryDoor->GetTurnSpeed().z=0.025f;
                    }
                    ImGui::EndDisabled();
                    ImGui::TextWrapped("Requests a small native rotation; no forced unlock, teleport or collision bypass. Result depends on physics.");
                } else ImGui::TextUnformatted("World unavailable or transitioning.");
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Building objects")) {
                namespace ob = livingworld::objects;
                static ob::Registry<210> registry{};
                static int building=1, object=0;
                constexpr const char* labels[]{"Door","Window","Cabinet","Light","Television","Chair","Bin"};
                constexpr const char* actions[]{"Open","Close","Toggle","Sit","Stand","Deposit","Retrieve"};
                ImGui::TextWrapped("Virtual object state; no native geometry or save integration.");
                ImGui::SliderInt("Building",&building,1,30);
                ImGui::Combo("Object",&object,labels,7);
                const auto b=static_cast<unsigned>(building), id=static_cast<unsigned>(object+1);
                registry.Add(b,id,static_cast<ob::Kind>(object));
                if(auto* state=registry.Find(b,id)){
                    for(unsigned i=0;i<7;++i)
                        if(ImGui::Button(actions[i])) state->Apply(static_cast<ob::Action>(i));
                    ImGui::Text("Open %d | Active %d | Occupied %d | Contents %u",state->open,state->active,state->occupied,state->contents);
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Police network")) {
                namespace pn = livingworld::network;
                ImGui::TextWrapped("Virtual planning catalog; no physical sites or spawned fleets.");
                static int selected=0;
                ImGui::SliderInt("Facility",&selected,0,static_cast<int>(pn::Sites.size())-1);
                const auto& site=pn::Sites[static_cast<unsigned>(selected)];
                const auto p=pn::Capacity(site.kind);
                ImGui::Text("%s / %s",site.region.data(),site.district.data());
                ImGui::Text("Floors %u | Staff %u | Cars %u | Motorcycles %u",p.floors,p.staff,p.cars,p.motorcycles);
                ImGui::Text("Heavy %u | Helicopters %u | Boats %u | Prestige %u",p.heavy,p.helicopters,p.boats,p.prestige);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Station preview")) {
                namespace st = livingworld::station;
                static st::Session session{};
                ImGui::TextWrapped("Virtual story sandbox only; no native world effects.");
                for (auto room:st::Rooms) ImGui::BulletText("%s",room.data());
                if (ImGui::Button("Retrieve story prop")) session.Start(st::Mission::RetrieveProp);
                if (ImGui::Button("Rescue ally story")) session.Start(st::Mission::RescueAlly);
                if (ImGui::Button("Rival encounter story")) session.Start(st::Mission::RivalEncounter);
                if (ImGui::Button("Place story token")) session.Start(st::Mission::PlaceStoryToken);
                bool costume=session.costume;
                if (ImGui::Checkbox("Story costume",&costume)) session.SetCostume(costume);
                if (ImGui::Button("Simulate success")) session.StoryEvent(session.mission,true);
                if (ImGui::Button("Simulate failure")) session.StoryEvent(session.mission,false);
                if (ImGui::Button("Reset preview")) session.Reset();
                ImGui::Text("Mission %u / phase %u / score %u",static_cast<unsigned>(session.mission),static_cast<unsigned>(session.phase),session.score);
                ImGui::Separator();
                for (auto action:st::VehicleActions) ImGui::BulletText("%s",action.data());
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Emergency fleet")) {
                namespace em = livingworld::emergency;
                ImGui::TextWrapped("Proposed vehicle variants only: no DFF/TXD assets or native dispatch changes.");
                constexpr const char* names[]{"Patrol","Interceptor","Showcase","Utility","Motorcycle","Air","Marine","Support","Medical","Fire"};
                for (unsigned i=0;i<10;++i) {
                    const auto unit=static_cast<em::Unit>(i);
                    ImGui::Text("%s: %u",names[i],em::Count(unit));
                    for (const auto& vehicle:em::Fleet)
                        if (vehicle.unit==unit) ImGui::BulletText("%s",vehicle.name.data());
                }
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("City life")) {
                RenderCityLife();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("GPS contract")) {
                RenderContracts();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Police")) {
                RenderPolice();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Contacts")) {
                RenderSocial();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Headquarters")) {
                RenderHeadquarters();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("HQ meeting")) {
                RenderMeeting();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("HQ transport")) {
                RenderTransportOrders();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Estate staff")) {
                RenderStaff();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Estate budget")) {
                RenderEconomy();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("Director metadata saved in DebugModules.json; live links, tasks and contracts reset. CJ money and game saves stay unchanged.");
        SyncChauffeurGate();
    }
    ImGui::End();
}

void LivingWorldDirectorDebugModule::RenderContracts() {
    if (SharedChauffeurService().service.Active() || m_Meeting.Active() || SharedHqConvoyOrder().Pending() || SharedHqConvoyOrder().Dispatched()) {
        ImGui::TextUnformatted("Finish or cancel the chauffeur service, HQ meeting or transport order before accepting a contract.");
        return;
    }
    ImGui::Text("Delivery status: %s", MissionStateName(m_World.Missions().State()));
    ImGui::TextDisabled("Capture a new map waypoint at least 60m away, off GTA missions.");
    if (ImGui::Button("Use the GTA map waypoint")) {
        m_HasWaypoint = ReadDirectorWaypoint(m_Target);
        m_Status = m_HasWaypoint ? "Draft waypoint captured." : "Place a waypoint on the game map first.";
    }
    if (m_HasWaypoint) ImGui::Text("Draft waypoint: %.1f, %.1f", m_Target[0], m_Target[1]);
    const FreeRoamPoint target{m_Target[0], m_Target[1], m_Target[2]};
    if (ImGui::Button("Start free-roam delivery contract")) {
        auto* player = FindPlayerPed();
        if (!m_HasWaypoint || !CanStartFreeRoamContract(
            GetPlayerPosition(player), target, player && player->IsAlive(),
            CTheScripts::IsPlayerOnAMission()) || !TargetAvailable(target)) {
            m_Status = "Choose a distant waypoint not overlapping an active contract; CJ must be off mission.";
        } else if (m_World.Missions().Configure(
            WorldMissionKind::BusinessDelivery, {"Reach the selected waypoint"},
            15u * 60u * 1000u, 1'000u
        ) && m_World.Missions().Start(static_cast<std::uint32_t>(CTimer::GetTimeInMS()))) {
            m_DeliveryTarget = target;
            m_DeliveryCredited = false;
            m_Status = "Delivery active: arrive within 12m in 15 minutes.";
        } else {
            m_Status = "A delivery is already active or could not start.";
        }
    }
    if (m_World.Missions().State() == WorldMissionState::Active) {
        ImGui::Text("Delivery destination: %.1f, %.1f", m_DeliveryTarget.x, m_DeliveryTarget.y);
    }
    if (ImGui::Button("Abort delivery")) {
        m_Status = m_World.Missions().Abort() ? "Delivery abandoned." : "No running delivery.";
    }
    ImGui::Separator();
    const auto id = m_SelectedContactId > 0 ? static_cast<std::uint32_t>(m_SelectedContactId) : 0u;
    auto* entry = m_Lieutenants.Find(id);
    ImGui::Text("Selected lieutenant: %u", id);
    const bool fieldBriefing = ImGui::Button("Accept selected lieutenant's meeting contract");
    const bool officeBriefing = ImGui::Button("Accept contract at assigned HQ office");
    if (fieldBriefing || officeBriefing) {
        auto* player = FindPlayerPed();
        if (!entry || !CanOfferLieutenantContract(m_World.Social(), id) ||
            !IsBoundLieutenantReady(player, id)) {
            m_Status = "Select a linked lieutenant within 5m with trust >=60 and a Meeting invitation.";
        } else if (officeBriefing && !m_Headquarters.CanBriefAtOffice(id,
            ReadHeadquartersPosition(player), ReadHeadquartersPosition(entry->actor), true)) {
            m_Status = "CJ and this lieutenant must both be at the assigned HQ office, on the same floor.";
        } else if (!m_HasWaypoint || !CanStartFreeRoamContract(
            GetPlayerPosition(player), target, player && player->IsAlive(),
            CTheScripts::IsPlayerOnAMission()) || !TargetAvailable(target)) {
            m_Status = "Choose a distant waypoint not overlapping an active contract.";
        } else if (entry->mission.Configure(WorldMissionKind::GangMeeting,
            {"Reach the lieutenant's meeting location"}, 20u * 60u * 1000u, 2'500u
        ) && entry->mission.Start(static_cast<std::uint32_t>(CTimer::GetTimeInMS()))) {
            entry->target = target;
            IssueDirectorTask(entry->actor, new CTaskSimpleChat{3'000u});
            m_Status = officeBriefing ? "HQ office briefing requested; independent contract started."
                                      : "Lieutenant briefed CJ; independent contract started.";
        } else {
            m_Status = "This lieutenant already has an active contract.";
        }
    }
    if (ImGui::Button("Abort selected lieutenant contract")) {
        m_Status = entry && entry->mission.Abort() ? "Selected contract abandoned." : "No running selected contract.";
    }
    for (const auto& e : m_Lieutenants.Entries()) {
        if (!e.contactId) continue;
        ImGui::Text("Lieutenant #%u: %s", e.contactId, MissionStateName(e.mission.State()));
        if (e.mission.State() == WorldMissionState::Active) {
            ImGui::TextDisabled("Destination: %.1f, %.1f", e.target.x, e.target.y);
        }
    }
    ImGui::TextDisabled("Delivery: $1,000; each lieutenant: $2,500 virtual. No GTA cash.");
    ImGui::TextDisabled("Draft waypoint changes never move active destinations. No automatic GPS switching.");
}

void LivingWorldDirectorDebugModule::RenderPolice() {
    constexpr const char* labels[] = {"Witness", "Vehicle plate", "Appearance", "Clothing", "Location"};
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    ImGui::Combo("Evidence type", &m_EvidenceType, labels, 5);
    ImGui::SliderInt("Report confidence", &m_Confidence, 1, 100);
    if (ImGui::Checkbox("Observe GTA wanted-level increases (read-only)", &m_ObserveWanted)) {
        m_WantedBaselineReady = false;
    }
    if (auto* player = FindPlayerPed()) {
        ImGui::Text("Actual GTA wanted level: %u",
            static_cast<unsigned>(player->GetWantedLevel()));
    }
    ImGui::TextDisabled("Upward changes yield fictional reports, at most every 20 seconds.");
    if (ImGui::Button("Record fictional evidence")) {
        const auto id = m_World.Police().Record(
            static_cast<EvidenceKind>(m_EvidenceType), static_cast<unsigned>(m_Confidence), now
        );
        m_Status = id ? "Evidence recorded in simulation. No vanilla police event."
                      : "Evidence registry full or confidence invalid.";
    }
    ImGui::Text("Simulated suspicion: %u", m_World.Police().Suspicion(now));
    ImGui::Text("Simulated heat: %u / 5", m_World.Police().SimulatedHeat(now));
    ImGui::Text("Reports: %zu / %zu", m_World.Police().Records().size(),
        PoliceEvidenceLedger::MaxEvidence);
    ImGui::TextDisabled("Reports expire after 10 minutes; GTA wanted level is unaffected.");

    ImGui::Separator();
    ImGui::TextUnformatted("Special agencies - fictional site simulation");
    auto& agencies = m_World.Agencies();
    static int lwAgencySelection = 0;
    if (ImGui::BeginCombo("Agency site", AgencyFacilities[static_cast<std::size_t>(lwAgencySelection)].name)) {
        for (std::size_t i = 0; i < AgencyFacilities.size(); ++i) {
            if (ImGui::Selectable(AgencyFacilities[i].name, static_cast<std::size_t>(lwAgencySelection) == i))
                lwAgencySelection = static_cast<int>(i);
        }
        ImGui::EndCombo();
    }
    const auto selectedSite = static_cast<std::size_t>(lwAgencySelection);
    const auto activeSite = agencies.ActiveSite();
    const auto shownSite = activeSite.value_or(selectedSite);
    const auto& facility = AgencyFacilities[shownSite];
    ImGui::Text("%s | %s", facility.name, facility.city);
    ImGui::TextWrapped("%s", facility.architecture);
    ImGui::Text("Room: %s", facility.room);
    ImGui::Text("Staff: %s / %s / %s", facility.roles[0], facility.roles[1], facility.roles[2]);
    ImGui::Text("Fleet concepts: %s / %s / %s", facility.fleet[0], facility.fleet[1], facility.fleet[2]);
    ImGui::Text("Fictional equipment concept: %s", facility.equipment);
    auto* agencyPlayer = FindPlayerPed();
    const bool agencyBusy = !agencyPlayer || !agencyPlayer->IsAlive() || CTheScripts::IsPlayerOnAMission();
    if (!activeSite) {
        if (ImGui::Button("Request uninvited visit")) {
            const auto outcome = agencies.Visit(selectedSite, false, agencyBusy);
            m_Status = outcome == AgencyVisit::Denied ? "Fictional visit denied." : "Visit unavailable.";
        }
        if (ImGui::Button("Start invited story visit")) {
            const auto outcome = agencies.Visit(selectedSite, true, agencyBusy);
            m_Status = outcome == AgencyVisit::Entered ? "Simulated visit started." : "Visit unavailable.";
        }
    } else {
        ImGui::TextUnformatted(facility.exhibit);
        if (ImGui::Button("Examine exhibit")) agencies.Interact(AgencyAction::Examine, agencyBusy);
        ImGui::TextUnformatted(facility.appliance);
        if (ImGui::Button("Toggle appliance")) agencies.Interact(AgencyAction::Toggle, agencyBusy);
        if (ImGui::Button("Talk to staff")) agencies.Interact(AgencyAction::Talk, agencyBusy);
        if (ImGui::Button("Rest in lounge")) agencies.Interact(AgencyAction::Rest, agencyBusy);
        if (ImGui::Button("Toggle interior door")) agencies.Interact(AgencyAction::Door, agencyBusy);
        if (ImGui::Button("Play fictional training challenge")) agencies.Interact(AgencyAction::Training, agencyBusy);
        if (ImGui::Button("End simulated visit")) agencies.Leave();
    }
    if (const auto* agencyState = agencies.State(shownSite)) {
        ImGui::Text("Visits %u | denied %u | interactions %u | conversations %u | training %u",
            agencyState->visits, agencyState->denied, agencyState->interactions, agencyState->conversations, agencyState->training);
        ImGui::Text("Appliance: %s | door: %s", agencyState->applianceOn ? "on" : "off", agencyState->doorOpen ? "open" : "closed");
    }
    ImGui::TextDisabled("Prototype: no native interiors, NPCs, vehicles, equipment or save binding.");

}

void LivingWorldDirectorDebugModule::RenderSocial() {
    constexpr const char* roles[] = {"Friend", "Family", "Partner", "Lieutenant", "Rival"};
    constexpr const char* types[] = {"Party", "Dinner", "Cinema", "Gym", "Meeting"};
    ImGui::InputText("Fictional nickname", m_ContactName, sizeof(m_ContactName));
    ImGui::Combo("Relationship", &m_SocialRole, roles, 5);
    ImGui::SliderInt("Starting trust", &m_StartTrust, 0, 100);
    if (ImGui::Button("Add simulated contact")) {
        const auto id = m_World.Social().AddContact(m_ContactName,
            static_cast<SocialRole>(m_SocialRole), static_cast<unsigned>(m_StartTrust));
        if (id) m_SelectedContactId = static_cast<int>(*id);
        m_Status = id ? "Contact recorded, not attached to any GTA NPC."
                      : "Name duplicate, invalid or contact registry full.";
    }
    for (const auto& contact : m_World.Social().Contacts()) {
        ImGui::PushID(static_cast<int>(contact.id));
        if (ImGui::Selectable(contact.nickname.c_str(),
            m_SelectedContactId == static_cast<int>(contact.id))) {
            m_SelectedContactId = static_cast<int>(contact.id);
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Trust %u", contact.trust);
        ImGui::PopID();
    }
    unsigned linked = 0;
    for (const auto& e : m_Lieutenants.Entries()) {
        if (!e.actor) continue;
        ++linked;
        ImGui::TextDisabled("Linked contact #%u | Ped model: %u", e.contactId, e.actor->GetModelIndex());
    }
    ImGui::Text("Linked GTA lieutenants: %u / 7", linked);
    if (ImGui::Button("Bind closest unassigned follower to selected lieutenant")) {
        m_Status = BindNearestFollower(FindPlayerPed())
            ? "Selected lieutenant linked to a distinct recruited GTA ped."
            : "Select an unbound lieutenant and an unassigned living follower within 8m, off mission.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Unbind selected lieutenant")) {
        const auto id = m_SelectedContactId > 0 ? static_cast<std::uint32_t>(m_SelectedContactId) : 0u;
        m_Status = m_Lieutenants.Clear(id, [](CPed*& actor) { CEntity::SafeCleanUpRef(actor); })
            ? "Selected reference and contract cleared; other lieutenants unchanged."
            : "Selected contact is not linked.";
    }
    ImGui::TextDisabled("Contact metadata persists; real NPC linkage and contracts are session-only.");
    ImGui::Combo("Invitation", &m_InvitationType, types, 5);
    if (ImGui::Button("Invite selected contact")) {
        m_Status = m_SelectedContactId > 0 && m_World.Social().Invite(
            static_cast<std::uint32_t>(m_SelectedContactId),
            static_cast<SocialInvitation>(m_InvitationType)
        ) ? "Fictional invitation recorded; no NPC was contacted."
          : "Contact not eligible: low trust, rival or already invited.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Clear invitation")) {
        m_Status = m_SelectedContactId > 0 && m_World.Social().ClearInvitation(
            static_cast<std::uint32_t>(m_SelectedContactId)
        ) ? "Invitation cleared." : "Nothing to clear.";
    }
}

void LivingWorldDirectorDebugModule::RenderHeadquarters() {
    auto* player = FindPlayerPed();
    const bool canMark = !m_Meeting.Active() && !SharedHqConvoyOrder().Pending() &&
        !SharedHqConvoyOrder().Dispatched() && player && player->IsAlive() && !player->bInVehicle &&
        !CTheScripts::IsPlayerOnAMission();
    ImGui::TextWrapped("Mark real positions in an existing interior or estate. No new building or furniture is created.");
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    bool routineEnabled = m_HqRoutine.Enabled();
    if (ImGui::Checkbox("Enable local HQ work / break routines", &routineEnabled)) {
        if (routineEnabled && m_Headquarters.HasCenter()) m_HqRoutine.Enable(now);
        else m_HqRoutine.Disable();
    }
    ImGui::TextDisabled("90s work / 30s break, staggered by contact. Requests every 30s.");
    ImGui::TextWrapped("Only nearby, same-floor followers with free priority task slots. No new requests during contracts, wanted level or scripted missions. Turning off stops new requests, not tasks already issued.");
    if (m_Headquarters.HasCenter()) {
        const auto center = m_Headquarters.Center();
        ImGui::Text("HQ: %.1f, %.1f, %.1f | Area %d", center.x, center.y, center.z, center.area);
    } else {
        ImGui::TextUnformatted("HQ not configured.");
    }
    if (ImGui::Button("Mark HQ center at CJ")) {
        const bool hasStaff = std::any_of(m_Staff.Entries().begin(), m_Staff.Entries().end(),
            [](const auto& entry) { return entry.contactId != 0; });
        if (canMark && !hasStaff && m_Headquarters.SetCenter(ReadHeadquartersPosition(player))) {
            m_HasMeetingRoom = false;
            m_MeetingSeats = {};
            m_Status = "HQ center marked; old meeting room cleared.";
        } else m_Status = "Stand alive on foot off mission; end meeting and remove offices and staff posts before moving HQ.";
    }
    for (const auto& contact : m_World.Social().Contacts()) {
        if (contact.role != SocialRole::Lieutenant) continue;
        ImGui::PushID(static_cast<int>(contact.id));
        if (ImGui::Selectable(contact.nickname.c_str(),
            m_SelectedContactId == static_cast<int>(contact.id))) {
            m_SelectedContactId = static_cast<int>(contact.id);
        }
        ImGui::PopID();
    }
    const auto id = m_SelectedContactId > 0 ? static_cast<std::uint32_t>(m_SelectedContactId) : 0u;
    ImGui::Combo("Department", &m_HeadquartersDuty, HeadquartersDutyNames, 5);
    if (ImGui::Button("Assign selected lieutenant an office at CJ")) {
        m_Status = canMark && IsLieutenantContact(m_World.Social(), id) &&
            m_Headquarters.Assign(id, static_cast<HeadquartersDuty>(m_HeadquartersDuty),
                                  ReadHeadquartersPosition(player))
            ? "Personal office and department assigned."
            : "Select a lieutenant and mark a free office within 120m of HQ, same area.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Remove selected office")) {
        m_Status = !m_Meeting.Active() && !SharedHqConvoyOrder().Pending() &&
            !SharedHqConvoyOrder().Dispatched() && m_Headquarters.Remove(id) ? "Office assignment removed; missions unchanged."
                                            : "No selected office.";
    }
    ImGui::Separator();
    for (const auto& office : m_Headquarters.Offices()) {
        if (!office.contactId) continue;
        const auto* entry = m_Lieutenants.Find(office.contactId);
        const bool present = entry && entry->actor && entry->actor->IsAlive() &&
            m_Headquarters.AtOffice(office.contactId, ReadHeadquartersPosition(entry->actor));
        const bool ready = present && IsBoundLieutenantReady(player, office.contactId) &&
            m_Headquarters.AtOffice(office.contactId, ReadHeadquartersPosition(player));
        ImGui::Text("Lieutenant #%u | %s", office.contactId,
            HeadquartersDutyNames[static_cast<std::size_t>(office.duty)]);
        ImGui::TextDisabled("Office: %.1f, %.1f, %.1f | Area %d", office.position.x,
            office.position.y, office.position.z, office.position.area);
        ImGui::TextDisabled("%s", ready ? "CJ and lieutenant ready at office"
            : present ? "Lieutenant at office" : "Lieutenant not observed at office");
        if (m_HqRoutine.Enabled())
            ImGui::TextDisabled("Schedule: %s (not observed task state)",
                HqOnBreak(now, m_HqRoutine.Started(), office.contactId) ? "Break" : "Work");
        if (entry && entry->mission.State() == WorldMissionState::Active)
            ImGui::TextDisabled("CJ has an active contract from this lieutenant.");
    }
    ImGui::TextWrapped("Use GPS contract > Accept contract at assigned HQ office for an office briefing. Department is a label, not autonomous AI. Office assignments survive unbinding within this session only.");
}

void LivingWorldDirectorDebugModule::RenderMeeting() {
    auto* player = FindPlayerPed();
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    UpdateMeeting(player, now);
    const bool canMark = !m_Meeting.Active() && player && player->IsAlive() &&
        !player->bInVehicle && !CTheScripts::IsPlayerOnAMission();
    const auto p = ReadHeadquartersPosition(player);
    ImGui::Text("Meeting: %s", MeetingStateName(m_Meeting.State()));
    if (m_HasMeetingRoom)
        ImGui::Text("Room: %.1f, %.1f, %.1f | Area %d", m_MeetingRoom.x, m_MeetingRoom.y,
            m_MeetingRoom.z, m_MeetingRoom.area);
    if (ImGui::Button("Mark meeting room at CJ")) {
        if (canMark && m_Headquarters.HasCenter() &&
            HeadquartersWithin(p, m_Headquarters.Center(), 120.f, 25.f)) {
            m_MeetingRoom = p;
            m_HasMeetingRoom = true;
            m_MeetingSeats = {};
            m_Status = "Meeting room marked; mark each participant position separately.";
        } else m_Status = "Mark a room inside the HQ, on foot, with no active meeting.";
    }
    for (const auto& office : m_Headquarters.Offices()) {
        if (!office.contactId) continue;
        ImGui::PushID(static_cast<int>(office.contactId));
        const auto id = static_cast<int>(office.contactId);
        for (const auto& contact : m_World.Social().Contacts()) {
            if (contact.id != office.contactId) continue;
            if (ImGui::Selectable(contact.nickname.c_str(), m_SelectedContactId == id))
                m_SelectedContactId = id;
            break;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s", HeadquartersDutyNames[static_cast<std::size_t>(office.duty)]);
        ImGui::PopID();
    }
    const auto id = m_SelectedContactId > 0 ? static_cast<std::uint32_t>(m_SelectedContactId) : 0u;
    if (ImGui::Button("Mark selected participant position at CJ")) {
        if (canMark && m_HasMeetingRoom && m_Headquarters.Find(id) &&
            HeadquartersWithin(p, m_MeetingRoom, 8.f, 1.5f)) {
            MeetingSeat* slot = nullptr;
            bool overlap = false;
            for (auto& seat : m_MeetingSeats) {
                if (seat.contactId == id) { slot = &seat; continue; }
                if (!seat.contactId) { if (!slot) slot = &seat; continue; }
                if (HeadquartersWithin(p, seat.position, 3.f, 3.f)) overlap = true;
            }
            if (slot && !overlap) {
                *slot = {id, p};
                m_Status = "Participant position marked.";
            } else m_Status = "Position overlaps another participant or capacity reached.";
        } else m_Status = "Select an assigned lieutenant and mark a free position in the room.";
    }
    if (ImGui::Button("Remove selected participant position")) {
        if (!m_Meeting.Active() && id) {
            for (auto& seat : m_MeetingSeats) if (seat.contactId == id) seat = {};
        }
    }
    if (ImGui::Button("Convene marked lieutenants")) {
        HqMeetingSession::Participants members{};
        bool valid = MeetingContextSafe(player);
        for (std::size_t i = 0; i < m_MeetingSeats.size(); ++i) {
            const auto sid = m_MeetingSeats[i].contactId;
            if (!sid) continue;
            members[i] = sid;
            const auto* entry = m_Lieutenants.Find(sid);
            if (!valid || !entry || !entry->actor || !entry->actor->IsAlive() ||
                !player->GetPlayerGroup().GetMembership().IsFollower(entry->actor) ||
                !m_Headquarters.Find(sid) || !IsLieutenantContact(m_World.Social(), sid))
                valid = false;
        }
        if (valid && m_Meeting.Start(members, now)) {
            m_MeetingLastDispatch = now - 10'000u;
            m_Status = "HQ meeting convened; two-minute deadline.";
            UpdateMeeting(player, now);
        } else m_Status = "Need at least two distinct linked lieutenants, marked positions and safe HQ context.";
    }
    ImGui::Text("Attendance: %zu / %zu | %s", m_Meeting.Present(), m_Meeting.Count(),
        m_Meeting.Ready() ? "All present including CJ" : "Not ready");
    for (const auto& seat : m_MeetingSeats) {
        if (!seat.contactId) continue;
        const auto* entry = m_Lieutenants.Find(seat.contactId);
        const bool present = entry && entry->actor && entry->actor->IsAlive() &&
            !entry->actor->bInVehicle && HeadquartersWithin(
                ReadHeadquartersPosition(entry->actor), seat.position, 1.5f, 1.5f);
        ImGui::Text("Lieutenant #%u: %s", seat.contactId, present ? "At marked position" : "Absent");
    }
    if (ImGui::Button("Begin collective briefing")) {
        if (m_Meeting.BeginBriefing(now)) {
            for (const auto sid : m_Meeting.Members()) {
                const auto* entry = m_Lieutenants.Find(sid);
                if (!entry || !entry->actor) continue;
                auto& tasks = entry->actor->GetTaskManager();
                if (HqTasksFree(tasks)) IssueDirectorTask(entry->actor, new CTaskSimpleChat{3'000u});
            }
            m_Status = "Collective briefing started; review assigned departments.";
        } else m_Status = "All invited lieutenants and CJ must be physically present.";
    }
    if (ImGui::Button("Finish briefing")) {
        m_Status = m_Meeting.Finish(now) ? "Meeting completed; department assignments unchanged."
            : "Briefing needs at least ten seconds with all participants present.";
    }
    if (ImGui::Button("Cancel meeting")) {
        if (m_Meeting.Cancel()) m_Status = "HQ meeting cancelled.";
    }
    ImGui::TextWrapped("Same-floor local movement only. Office routines pause during the meeting. No spoken dialogue, dispatch orders or forced native task cancellation.");
}

void LivingWorldDirectorDebugModule::RenderTransportOrders() {
    auto& order = SharedHqConvoyOrder();
    auto* player = FindPlayerPed();
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    UpdateTransportOrder(player, now);
    ImGui::Text("Transport order: %s", HqConvoyOrderLabel(order.State()));
    if (order.Issuer()) {
        const auto dest = order.Destination();
        ImGui::Text("Issuer #%u | destination %.1f, %.1f, %.1f | speed %u",
            order.Issuer(), dest.x, dest.y, dest.z, static_cast<unsigned>(order.Speed()));
    }
    for (const auto& office : m_Headquarters.Offices()) {
        if (!office.contactId || office.duty != HeadquartersDuty::Transport) continue;
        ImGui::PushID(static_cast<int>(office.contactId));
        for (const auto& contact : m_World.Social().Contacts()) {
            if (contact.id != office.contactId) continue;
            if (ImGui::Selectable(contact.nickname.c_str(),
                m_SelectedContactId == static_cast<int>(contact.id)))
                m_SelectedContactId = static_cast<int>(contact.id);
            break;
        }
        ImGui::PopID();
    }
    ImGui::SliderInt("Order cruise speed", &m_HqTransportSpeed, 8, 90);
    if (ImGui::Button("Prepare transport order from map waypoint")) {
        const auto id = m_SelectedContactId > 0 ? static_cast<std::uint32_t>(m_SelectedContactId) : 0u;
        const auto* office = m_Headquarters.Find(id);
        const auto* entry = m_Lieutenants.Find(id);
        bool authorized = !SharedChauffeurService().service.Active() && office && office->duty == HeadquartersDuty::Transport &&
            entry && entry->actor && player && player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN &&
            !m_Meeting.Active() && m_World.Missions().State() != WorldMissionState::Active &&
            IsBoundLieutenantReady(player, id) &&
            m_Headquarters.CanBriefAtOffice(id, ReadHeadquartersPosition(player),
                ReadHeadquartersPosition(entry->actor), true);
        for (const auto& member : m_Lieutenants.Entries())
            if (member.mission.State() == WorldMissionState::Active) authorized = false;
        float target[3]{};
        if (authorized && ReadDirectorWaypoint(target) &&
            order.Prepare(id, {target[0], target[1], target[2]}, m_HqTransportSpeed, now, true))
            m_Status = "Order prepared. Board an NPC-driven leader and confirm in Convoy within five minutes.";
        else m_Status = "Need a live transport lieutenant at their office, a map waypoint and no active order or contract.";
    }
    if (ImGui::Button("Cancel pending transport order")) {
        if (order.Cancel()) m_Status = "Pending transport order cancelled.";
    }
    ImGui::TextWrapped("This transfers a destination and cruise speed to the existing Convoy tool. Register vehicles, assign a chauffeur and board there. No automatic dispatch or garage routing.");
}

void LivingWorldDirectorDebugModule::UpdateStaff(CPlayerPed* player) {
    // Drop dead or departed actors, preserving the role and shift for rebinding.
    if (!player || !player->IsAlive() || CTheScripts::IsPlayerOnAMission()) {
        for (const auto& e : m_Staff.Entries())
            if (e.actor) m_Staff.Unbind(e.contactId, ReleaseStaffRef);
        return;
    }
    for (const auto& e : m_Staff.Entries())
        if (e.actor && (!e.actor->IsAlive() ||
            !player->GetPlayerGroup().GetMembership().IsFollower(e.actor)))
            m_Staff.Unbind(e.contactId, ReleaseStaffRef);
}

bool LivingWorldDirectorDebugModule::BindStaffFollower(CPlayerPed* player, std::uint32_t id) {
    if (!player || !m_Staff.Find(id)) return false;
    CPed* closest = nullptr;
    float best = LieutenantBindDistanceMeters * LieutenantBindDistanceMeters;
    for (auto* const member : player->GetPlayerGroup().GetMembership().GetFollowers()) {
        if (m_Staff.HasActor(member) || m_Lieutenants.IsAssigned(member)) continue;
        const auto reading = ReadLieutenantPresence(player, member, true);
        if (!CanBindLieutenantActor(reading)) continue;
        if (!closest || reading.distanceSquared < best) {
            closest = member;
            best = reading.distanceSquared;
        }
    }
    return m_Staff.Bind(id, closest, RegisterStaffRef);
}

void LivingWorldDirectorDebugModule::UpdateStaffRoutines(CPlayerPed* player, std::uint32_t now) {
    if (!m_StaffRoutine.Poll(now)) return;
    if (!player || !player->IsAlive() || player->bInVehicle ||
        player->GetWantedLevel() != eWantedLevel::WANTED_CLEAN || CTheScripts::IsPlayerOnAMission() ||
        !m_Headquarters.HasCenter() || m_Meeting.Active() ||
        SharedChauffeurService().service.Active() || SharedChauffeurService().convoyActive ||
        SharedHqConvoyOrder().Pending() || SharedHqConvoyOrder().Dispatched() ||
        m_World.Missions().State() == WorldMissionState::Active) return;
    for (const auto& member : m_Lieutenants.Entries())
        if (member.mission.State() == WorldMissionState::Active) return;
    const auto cj = ToStaffPoint(ReadHeadquartersPosition(player));
    if (!StaffNear(cj, ToStaffPoint(m_Headquarters.Center()), 120.f, 25.f)) return;
    const auto minute = static_cast<unsigned>(CClock::GetGameClockHours()) * 60u +
        static_cast<unsigned>(CClock::GetGameClockMinutes());
    const auto* fleet = LivingWorldGarageDebugModule::GetFleet();
    const auto& entries = m_Staff.Entries();
    unsigned issued = 0;
    for (unsigned scanned = 0; scanned < entries.size() && issued < StaffRoutineClock::MaxRequests; ++scanned) {
        const auto& e = entries[m_StaffRoutine.Next(static_cast<unsigned>(entries.size()))];
        auto* actor = e.actor;
        if (!e.contactId || !actor || actor == player || !actor->IsAlive() || actor->bInVehicle ||
            e.role == StaffRole::Chauffeur || m_Lieutenants.IsAssigned(actor) ||
            !player->GetPlayerGroup().GetMembership().IsFollower(actor)) continue;
        if (fleet && std::any_of(fleet->Entries().begin(), fleet->Entries().end(),
            [actor](const auto& binding) { return binding.driver == actor; })) continue;
        const auto phase = StaffShiftPhase(minute, e.start, e.end, e.contactId);
        if (phase != StaffRoutineAction::Stand) continue;
        const auto target = e.patrol.area >= 0 && StaffPatrolSecond(minute, e.contactId)
            ? e.patrol : e.post;
        const auto pos = ToStaffPoint(ReadHeadquartersPosition(actor));
        const bool nearby = StaffNear(pos, cj, 35.f, 2.5f) &&
            StaffNear(pos, target, 20.f, 2.5f) && StaffNear(cj, target, 35.f, 2.5f);
        if (!nearby) continue;
        auto& tasks = actor->GetTaskManager();
        const auto action = DecideStaffRoutine({true, true, nearby, HqTasksFree(tasks),
            StaffNear(pos, target, 3.f, 1.5f), phase});
        if (action == StaffRoutineAction::Walk) {
            if (IssueDirectorTask(actor, new CTaskComplexGoToPointAndStandStill{
                PEDMOVE_WALK, CVector{target.x, target.y, target.z}, 1.25f, 2.f, false, false
            })) ++issued;
        } else if (action == StaffRoutineAction::Stand) {
            if (IssueDirectorTask(actor, new CTaskSimpleStandStill{8'000, false, true})) ++issued;
        }
    }
}

void LivingWorldDirectorDebugModule::RenderStaff() {
    auto* player = FindPlayerPed();
    const auto hour = static_cast<unsigned>(CClock::GetGameClockHours());
    ImGui::Text("GTA time: %02u:%02u", hour, static_cast<unsigned>(CClock::GetGameClockMinutes()));
    ImGui::TextWrapped("Create Friend contacts, then assign estate jobs. Lieutenants keep their HQ assignments.");
    bool enabled = m_StaffRoutine.Enabled();
    if (ImGui::Checkbox("Enable local staff routines", &enabled)) {
        if (enabled && m_Headquarters.HasCenter())
            m_StaffRoutine.Enable(static_cast<std::uint32_t>(CTimer::GetTimeInMS()));
        else m_StaffRoutine.Disable();
    }
    ImGui::TextWrapped("Up to two requests per 15 seconds; no new tasks during breaks, off duty, missions, meetings or any registered convoy. Chauffeurs and fleet drivers excluded. Existing tasks are not forcibly cancelled.");
    for (const auto& contact : m_World.Social().Contacts()) {
        if (contact.role != SocialRole::Friend) continue;
        ImGui::PushID(static_cast<int>(contact.id));
        if (ImGui::Selectable(contact.nickname.c_str(),
            m_SelectedContactId == static_cast<int>(contact.id)))
            m_SelectedContactId = static_cast<int>(contact.id);
        ImGui::PopID();
    }
    const auto id = m_SelectedContactId > 0 ? static_cast<std::uint32_t>(m_SelectedContactId) : 0u;
    const auto& contacts = m_World.Social().Contacts();
    const bool eligible = std::any_of(contacts.begin(), contacts.end(), [id](const auto& c) {
        return c.id == id && c.role == SocialRole::Friend;
    });
    ImGui::Combo("Staff role", &m_StaffRole, StaffRoleNames, 8);
    ImGui::SliderInt("Shift start (GTA hour)", &m_StaffStart, 0, 23);
    ImGui::SliderInt("Shift end (GTA hour)", &m_StaffEnd, 0, 23);
    const bool safe = player && player->IsAlive() && !player->bInVehicle &&
        player->GetWantedLevel() == eWantedLevel::WANTED_CLEAN && !CTheScripts::IsPlayerOnAMission() &&
        !m_Meeting.Active() && !SharedChauffeurService().service.Active() &&
        !SharedHqConvoyOrder().Pending() && !SharedHqConvoyOrder().Dispatched();
    if (ImGui::Button("Assign staff role and post at CJ")) {
        m_Status = eligible && safe && m_Headquarters.HasCenter() &&
            m_Staff.Assign(id, static_cast<StaffRole>(m_StaffRole),
                static_cast<unsigned>(m_StaffStart), static_cast<unsigned>(m_StaffEnd),
                ToStaffPoint(ReadHeadquartersPosition(player)), ToStaffPoint(m_Headquarters.Center()))
            ? "Staff post and shift recorded." : "Select Friend contact, valid shift and position inside HQ.";
    }
    ImGui::InputInt("Salary per accounting cycle", &m_StaffSalary);
    if (ImGui::Button("Set selected employee salary")) {
        m_Status = eligible && m_StaffSalary >= 0 &&
            m_Staff.SetSalary(id, static_cast<std::uint64_t>(m_StaffSalary))
            ? "Salary set for future statements." : "Select assigned staff; salary must be 0-10000.";
    }
    if (ImGui::Button("Mark second guard patrol point at CJ")) {
        m_Status = eligible && safe && m_Headquarters.HasCenter() &&
            m_Staff.SetPatrol(id, ToStaffPoint(ReadHeadquartersPosition(player)),
                ToStaffPoint(m_Headquarters.Center()))
            ? "Second patrol point recorded; alternates every 20 GTA minutes."
            : "Select assigned guard or security chief; mark point more than 5m and at most 15m from post, same floor.";
    }
    if (ImGui::Button("Link closest unassigned recruited follower")) {
        m_Status = eligible && safe && BindStaffFollower(player, id)
            ? "Staff member linked to a real recruited ped."
            : "Need assigned staff and a distinct available recruited follower within 8m.";
    }
    if (ImGui::Button("Unlink selected staff actor")) {
        m_Status = m_Staff.Unbind(id, ReleaseStaffRef) ? "Actor unlinked; staff role retained." : "No actor linked.";
    }
    if (ImGui::Button("Remove selected staff assignment")) {
        m_Status = m_Staff.Remove(id, ReleaseStaffRef) ? "Staff assignment removed." : "No staff assignment.";
    }
    ImGui::Separator();
    unsigned total = 0, onDuty = 0, present = 0;
    for (const auto& e : m_Staff.Entries()) {
        if (!e.contactId) continue;
        ++total;
        if (StaffOnDuty(hour, e.start, e.end)) ++onDuty;
        const bool available = player && player->IsAlive() && e.actor && e.actor->IsAlive() &&
            !e.actor->bInVehicle && !CTheScripts::IsPlayerOnAMission() &&
            player->GetPlayerGroup().GetMembership().IsFollower(e.actor);
        const auto status = EstateStaffRoster<CPed>::Status(
            e, hour, available, ToStaffPoint(ReadHeadquartersPosition(e.actor)));
        if (status == StaffStatus::AtPost) ++present;
        const char* name = "Unknown contact";
        for (const auto& contact : contacts)
            if (contact.id == e.contactId) { name = contact.nickname.c_str(); break; }
        ImGui::Text("%s | %s | %02u:00-%02u:00", name,
            StaffRoleNames[static_cast<std::size_t>(e.role)], e.start, e.end);
        ImGui::TextDisabled("%s | Post %.1f, %.1f, %.1f / area %d",
            StaffStatusName(status), e.post.x, e.post.y, e.post.z, e.post.area);
        const auto minute = hour * 60u + static_cast<unsigned>(CClock::GetGameClockMinutes());
        const auto phase = StaffShiftPhase(minute, e.start, e.end, e.contactId);
        ImGui::TextDisabled("Salary per cycle: $%llu", static_cast<unsigned long long>(e.salary));
        ImGui::TextDisabled("Planned phase: %s", phase == StaffRoutineAction::Break ? "Break" :
            phase == StaffRoutineAction::OffDuty ? "Off duty" : "Work");
        if (e.patrol.area >= 0)
            ImGui::TextDisabled("Patrol target: %s (planned, not actual)",
                StaffPatrolSecond(minute, e.contactId) ? "Second point" : "Main post");
    }
    ImGui::Text("Staff assignments: %u | Scheduled on duty: %u | Observed at post: %u", total, onDuty, present);
    ImGui::TextWrapped("Shift times use the GTA clock. Routines request walking and ambient standing only; no combat, cooking or cleaning. Assignments persist, live actor links do not. Salary accounting is virtual, independent of actual attendance.");
}

EstateOperatingCosts LivingWorldDirectorDebugModule::OperatingCosts() const noexcept {
    return {m_Staff.Payroll(), static_cast<std::uint64_t>(m_HouseholdCost)};
}

void LivingWorldDirectorDebugModule::RenderEconomy() {
    ImGui::Text("Virtual estate funds: $%llu",
        static_cast<unsigned long long>(m_World.Economy().Balance()));
    auto& economy = m_World.Economy();
    const auto forecast = economy.Forecast(OperatingCosts());
    ImGui::Text("Asset upkeep / cycle: $%llu", static_cast<unsigned long long>(forecast.upkeep));
    ImGui::Text("Staff payroll / cycle: $%llu", static_cast<unsigned long long>(forecast.payroll));
    ImGui::Text("Household / cycle: $%llu", static_cast<unsigned long long>(forecast.household));
    ImGui::Text("Total forecast expenses: $%llu", static_cast<unsigned long long>(forecast.Expenses()));
    ImGui::Text("Forecast net: $%lld", static_cast<long long>(forecast.Net()));
    ImGui::InputInt("Household cost per cycle", &m_HouseholdDraft);
    if (ImGui::Button("Apply household budget")) {
        if (m_HouseholdDraft >= 0 && static_cast<std::uint64_t>(m_HouseholdDraft) <= EstateOperatingCosts::MaxHousehold) {
            m_HouseholdCost = m_HouseholdDraft;
            m_Status = "Household budget updated for future statements.";
        } else m_Status = "Household cost must be between 0 and 100000.";
    }
    if (const auto& pending = economy.PendingStatement(); pending) {
        ImGui::TextWrapped("Pending statement frozen: revenue $%llu, upkeep $%llu, payroll $%llu, household $%llu, net $%lld.",
            static_cast<unsigned long long>(pending->gross), static_cast<unsigned long long>(pending->upkeep),
            static_cast<unsigned long long>(pending->payroll), static_cast<unsigned long long>(pending->household),
            static_cast<long long>(pending->Net()));
    }
    ImGui::Text("Business gross / 20-minute cycle: $%llu",
        static_cast<unsigned long long>(m_World.Economy().BusinessGrossRevenue()));
    ImGui::Text("Completed business cycles: %u", m_World.Economy().SettledCycles());
    ImGui::TextDisabled("Accounting starts on first business purchase or explicit activation.");
    if (!economy.AccountingStarted() && ImGui::Button("Start household accounting")) {
        m_Status = economy.StartAccounting(static_cast<std::uint32_t>(CTimer::GetTimeInMS()), OperatingCosts())
            ? "Estate accounting started." : "Add a business or positive operating expense first.";
    }
    if (ImGui::Button("Seed virtual funds ($10,000)")) {
        m_Status = m_World.Economy().Credit(10'000)
            ? "Simulated funds added; CJ money unchanged." : "Simulated balance limit reached.";
    }
    ImGui::InputText("Asset name", m_AssetName, sizeof(m_AssetName));
    constexpr const char* kinds[] = {"Home", "Garage", "Business", "Vehicle"};
    ImGui::Combo("Asset kind", &m_AssetKind, kinds, 4);
    ImGui::InputInt("Purchase price", &m_AssetPrice);
    ImGui::InputInt("Daily upkeep", &m_AssetUpkeep);
    if (ImGui::Button("Buy simulated asset")) {
        if (m_AssetPrice <= 0 || m_AssetUpkeep < 0) {
            m_Status = "Price must be positive and upkeep cannot be negative.";
        } else {
            const auto id = m_World.Economy().Purchase(static_cast<EstateAssetKind>(m_AssetKind),
                m_AssetName, static_cast<std::uint64_t>(m_AssetPrice),
                static_cast<std::uint64_t>(m_AssetUpkeep));
            if (id && m_AssetKind == static_cast<int>(EstateAssetKind::Business)) {
                m_World.Economy().StartAccounting(
                    static_cast<std::uint32_t>(CTimer::GetTimeInMS()), OperatingCosts()
                );
            }
            m_Status = id ? "Virtual asset added; no GTA building or car created."
                          : "Insufficient balance or input invalid.";
        }
    }
    ImGui::TextDisabled("One atomic statement each 20-minute play cycle; no catch-up days.");
    ImGui::TextDisabled("All assigned staff are paid, whether linked or on duty. Lieutenants are excluded.");
    if (ImGui::CollapsingHeader("Last 12 settled statements")) {
        for (std::size_t offset = 0; offset < economy.Journal().size() && offset < economy.SettledCycles(); ++offset) {
            const auto index = (economy.SettledCycles() - 1u - offset) % economy.Journal().size();
            const auto& entry = economy.Journal()[index];
            ImGui::Text("#%u Revenue $%llu | Expenses $%llu | Net $%lld | Close $%llu",
                entry.cycle, static_cast<unsigned long long>(entry.statement.gross),
                static_cast<unsigned long long>(entry.statement.Expenses()),
                static_cast<long long>(entry.statement.Net()), static_cast<unsigned long long>(entry.closingBalance));
        }
    }
    ImGui::TextDisabled("No manual daily charge and no real GTA property purchase.");
    for (const auto& asset : m_World.Economy().Assets()) {
        ImGui::TextDisabled("#%u %s: $%llu", asset.id, asset.label.c_str(),
            static_cast<unsigned long long>(asset.purchasePrice));
    }
}

// Only logical state is serialized; never write native entity references or active contracts.
json LivingWorldDirectorDebugModule::Serialize() const {
    if (m_DirectorReadOnly) return m_UnreadableDirectorState;
    DirectorSaveData data;
    data.economy = m_World.Economy().Save();
    data.nextContactId = m_World.Social().NextId();
    data.contacts = m_World.Social().Contacts();
    if (m_Headquarters.HasCenter()) data.center = m_Headquarters.Center();
    for (const auto& office : m_Headquarters.Offices())
        if (office.contactId) data.offices.push_back(office);
    for (const auto& e : m_Staff.Entries()) {
        if (!e.contactId) continue;
        data.staff.push_back({e.contactId, e.role, e.start, e.end, e.post,
            e.patrol.area >= 0 ? std::optional<StaffPoint>{e.patrol} : std::nullopt, e.salary});
    }
    data.household = static_cast<std::uint64_t>(m_HouseholdCost);
    auto state = DirectorSaveCodec<json>::Encode(data);
    state["open"] = m_IsOpen;
    return state;
}
void LivingWorldDirectorDebugModule::Deserialize(const json& state) {
    auto reject = [this, &state]() {
        m_DirectorReadOnly = true;
        m_UnreadableDirectorState = state;
        m_StaffRoutine.Disable();
        m_HqRoutine.Disable();
        SharedChauffeurService().directorBusy = true;
        m_Status = "Invalid director save; original preserved. Back up DebugModules.json.";
    };
    if (!state.is_object() || (state.contains("open") && !state.at("open").is_boolean())) {
        reject();
        return;
    }
    if (state.contains("open")) m_IsOpen = state.at("open").get<bool>();
    DirectorSaveData data;
    EstateEconomy economy;
    SocialRelations social;
    HeadquartersPolicy hq;
    EstateStaffRoster<CPed> staff;
    try {
        if (state.contains("version")) data = DirectorSaveCodec<json>::Decode(state);
        else if (!(state.empty() || (state.size() == 1 && state.contains("open")))) {
            reject();
            return;
        }
        if (!BuildDirectorState(data, 0, economy, social, hq, staff)) {
            reject();
            return;
        }
    } catch (const json::exception&) {
        reject();
        return;
    } catch (const std::invalid_argument&) {
        reject();
        return;
    }

    // Validation succeeded; only now replace the previous logical state.
    ClearBoundLieutenants();
    m_Staff.ReplaceUnlinked(staff, ReleaseStaffRef);
    m_World = {};
    m_World.Economy() = std::move(economy);
    m_World.Social() = std::move(social);
    m_Headquarters = hq;
    m_HouseholdCost = static_cast<int>(data.household);
    m_HouseholdDraft = m_HouseholdCost;
    m_RebaseAccountingClock = true;
    m_StaffRoutine.Disable();
    m_HqRoutine.Disable();
    SharedHqConvoyOrder().Cancel();
    m_Meeting = {};
    m_MeetingSeats = {};
    m_HasMeetingRoom = false;
    m_MeetingRoom = {};
    m_MeetingLastDispatch = 0;
    m_HasWaypoint = false;
    m_DeliveryCredited = false;
    m_DeliveryTarget = {};
    m_SelectedContactId = 0;
    m_ObserveWanted = false;
    m_WantedBaselineReady = false;
    m_HasPoliceReport = false;
    m_LastCycleResult = EstateCycleResult::NotStarted;
    m_DirectorReadOnly = false;
    m_UnreadableDirectorState = json{};
    m_Status = "Director metadata loaded. Rebind live staff and lieutenants before enabling routines.";
}
