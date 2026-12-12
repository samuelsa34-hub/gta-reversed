#include "StdInc.h"
#include "LivingWorldDirectorDebugModule.h"
#include "PlayerPed.h"
#include "Radar.h"
#include "extensions/LivingWorld/DirectorConnectedPolicy.h"
#include "extensions/LivingWorld/LieutenantPresencePolicy.h"
#include "TaskSimpleChat.h"
#include "Entity.h"

#include <imgui.h>
#include <cstdint>
#include <string>
#include <algorithm>
#include <limits>

using namespace livingworld;

namespace {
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
// One safely tracked, already recruited GTA follower may be linked to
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

bool IsLieutenantContact(const SocialRelations& social, std::uint32_t id) {
    for (const auto& contact : social.Contacts()) {
        if (contact.id == id) return contact.role == SocialRole::Lieutenant;
    }
    return false;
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

LivingWorldDirectorDebugModule::~LivingWorldDirectorDebugModule() {
    ClearBoundLieutenant();
}

void LivingWorldDirectorDebugModule::ClearBoundLieutenant() {
    CEntity::SafeCleanUpRef(m_BoundLieutenant);
    m_BoundLieutenant = nullptr;
    m_BoundLieutenantContactId = 0;
}

bool LivingWorldDirectorDebugModule::BindNearestFollower(CPlayerPed* player) {
    if (!player || m_SelectedContactId <= 0 ||
        !IsLieutenantContact(m_World.Social(), static_cast<std::uint32_t>(m_SelectedContactId))) {
        return false;
    }
    CPed* closest{};
    float closestDistanceSq = LieutenantBindDistanceMeters * LieutenantBindDistanceMeters;
    for (auto* const member : player->GetPlayerGroup().GetMembership().GetFollowers()) {
        const auto reading = ReadLieutenantPresence(player, member, true);
        if (!CanBindLieutenantActor(reading)) continue;
        if (!closest || reading.distanceSquared < closestDistanceSq) {
            closestDistanceSq = reading.distanceSquared;
            closest = member;
        }
    }
    if (!closest) return false;
    // Keep an old valid binding when the new selection is not eligible.
    ClearBoundLieutenant();
    m_BoundLieutenant = closest;
    CEntity::SafeRegisterRef(m_BoundLieutenant);
    m_BoundLieutenantContactId = static_cast<std::uint32_t>(m_SelectedContactId);
    return true;
}

bool LivingWorldDirectorDebugModule::IsBoundLieutenantReady(
    CPlayerPed* player, std::uint32_t contactId
) const {
    if (!m_BoundLieutenant || !player) return false;
    const auto reading = ReadLieutenantPresence(
        player, m_BoundLieutenant, IsLieutenantContact(m_World.Social(), contactId)
    );
    return CanRequestLieutenantBriefing(reading, contactId,
                                        m_BoundLieutenantContactId, true);
}

void LivingWorldDirectorDebugModule::Update() {
    const auto now = static_cast<std::uint32_t>(CTimer::GetTimeInMS());
    m_World.Tick(now);
    auto* player = FindPlayerPed();
    const bool playerAlive = player && player->IsAlive();
    const bool scriptedMission = CTheScripts::IsPlayerOnAMission();

    // The safe registered pointer is set to nullptr if GTA removes the ped.
    // Revoke the binding if the ped is no longer an active group follower.
    if (m_BoundLieutenant && (!playerAlive || scriptedMission ||
        !player->GetPlayerGroup().GetMembership().IsFollower(m_BoundLieutenant) ||
        !m_BoundLieutenant->IsAlive())) {
        ClearBoundLieutenant();
        m_Status = "Bound lieutenant no longer available; native reference released.";
    } else if (!m_BoundLieutenant && m_BoundLieutenantContactId) {
        m_BoundLieutenantContactId = 0;
    }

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
        const auto cycle = m_World.Economy().SettleCycle(now);
        if (cycle == EstateCycleResult::Settled) {
            m_Status = "Simulated business cycle: income and upkeep posted.";
        } else if (cycle == EstateCycleResult::Insolvent &&
                   m_LastCycleResult != EstateCycleResult::Insolvent) {
            m_Status = "Business settlement blocked: insufficient virtual funds.";
        } else if (cycle == EstateCycleResult::BalanceFull &&
                   m_LastCycleResult != EstateCycleResult::BalanceFull) {
            m_Status = "Business settlement blocked: virtual account cap.";
        }
        m_LastCycleResult = cycle;
    }

    if (m_World.Missions().State() != WorldMissionState::Active) return;
    if (!playerAlive || scriptedMission) {
        m_World.Missions().Abort();
        m_ActiveLieutenantId = 0;
        m_Status = "Contract aborted: scripted GTA mission or CJ unavailable.";
        return;
    }
    if (!m_HasWaypoint || !ReachedFreeRoamWaypoint(
        GetPlayerPosition(player), {m_Target[0], m_Target[1], m_Target[2]}, true, false
    ) || !m_World.Missions().FinishCurrentObjective()) return;
    if (m_World.Missions().State() != WorldMissionState::Completed || m_DeliveryCredited) return;
    const auto credited = m_World.Economy().Credit(m_World.Missions().RewardIfCompleted());
    m_DeliveryCredited = true; // One reward attempt per completed contract.
    if (credited && m_ActiveLieutenantId) {
        for (const auto& contact : m_World.Social().Contacts()) {
            if (contact.id != m_ActiveLieutenantId) continue;
            const auto bonus = static_cast<int>(std::min(5u, 100u - contact.trust));
            if (bonus > 0) m_World.Social().AdjustTrust(contact.id, bonus);
            m_World.Social().ClearInvitation(contact.id);
            break;
        }
    }
    m_ActiveLieutenantId = 0;
    m_Status = credited
        ? "Contract complete: virtual payment posted; assigned lieutenant trust updated."
        : "Contract complete; virtual budget cannot accept reward.";
}

void LivingWorldDirectorDebugModule::RenderMenuEntry() {
    if (ImGui::BeginMenu("Tools")) {
        ImGui::MenuItem("Living World - Director", nullptr, &m_IsOpen);
        ImGui::EndMenu();
    }
}

void LivingWorldDirectorDebugModule::RenderWindow() {
    if (!m_IsOpen) return;
    ImGui::SetNextWindowSize({580.0f, 520.0f}, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Living World - Director (experimental)", &m_IsOpen)) {
        ImGui::TextWrapped("One real CJ GPS arrival event; police, social and budget are simulated. No GTA script mission or wanted level changed.");
        if (ImGui::BeginTabBar("WorldDirectorTabs")) {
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
            if (ImGui::BeginTabItem("Estate budget")) {
                RenderEconomy();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        ImGui::Separator();
        ImGui::TextWrapped("%s", m_Status.c_str());
        ImGui::TextDisabled("All simulated records reset on restart. CJ's actual GTA money and game saves stay unchanged.");
    }
    ImGui::End();
}

void LivingWorldDirectorDebugModule::RenderContracts() {
    ImGui::Text("Contract status: %s", MissionStateName(m_World.Missions().State()));
    ImGui::TextDisabled("Go to a map waypoint at least 60m away, off GTA missions.");
    if (ImGui::Button("Use the GTA map waypoint")) {
        if (m_World.Missions().State() == WorldMissionState::Active) {
            m_Status = "Finish or abort the current contract before changing destination.";
        } else {
            m_HasWaypoint = ReadDirectorWaypoint(m_Target);
            m_Status = m_HasWaypoint ? "Map waypoint captured." : "Place a waypoint on the game map first.";
        }
    }
    if (m_HasWaypoint) ImGui::Text("Waypoint: %.1f, %.1f", m_Target[0], m_Target[1]);
    if (ImGui::Button("Start free-roam delivery contract")) {
        auto* player = FindPlayerPed();
        if (!m_HasWaypoint || !CanStartFreeRoamContract(
            GetPlayerPosition(player), {m_Target[0], m_Target[1], m_Target[2]},
            player && player->IsAlive(), CTheScripts::IsPlayerOnAMission()
        )) {
            m_Status = "CJ must be alive, off mission, with a waypoint at least 60m away.";
        } else if (m_World.Missions().Configure(
            WorldMissionKind::BusinessDelivery, {"Reach the selected waypoint"},
            15u * 60u * 1000u, 1'000u
        ) && m_World.Missions().Start(static_cast<std::uint32_t>(CTimer::GetTimeInMS()))) {
            m_DeliveryCredited = false;
            m_ActiveLieutenantId = 0;
            m_Status = "Contract active: arrive within 12m of the waypoint in 15 minutes.";
        } else {
            m_Status = "Another contract is active or could not start.";
        }
    }
    if (ImGui::Button("Accept selected lieutenant's meeting contract")) {
        auto* player = FindPlayerPed();
        if (m_SelectedContactId <= 0 ||
            !CanOfferLieutenantContract(m_World.Social(),
                static_cast<std::uint32_t>(m_SelectedContactId))) {
            m_Status = "Choose a lieutenant (trust >=60) and give them a Meeting invitation first.";
        } else if (!IsBoundLieutenantReady(
            player, static_cast<std::uint32_t>(m_SelectedContactId)
        )) {
            m_Status = "Bind the selected lieutenant to a nearby recruited GTA gang member first (within 5m).";
        } else if (!m_HasWaypoint || !CanStartFreeRoamContract(
            GetPlayerPosition(player), {m_Target[0], m_Target[1], m_Target[2]},
            player && player->IsAlive(), CTheScripts::IsPlayerOnAMission()
        )) {
            m_Status = "Set a distant waypoint; CJ must be alive and off scripted missions.";
        } else if (m_World.Missions().Configure(
            WorldMissionKind::GangMeeting, {"Reach the lieutenant's meeting location"},
            20u * 60u * 1000u, 2'500u
        ) && m_World.Missions().Start(static_cast<std::uint32_t>(CTimer::GetTimeInMS()))) {
            m_ActiveLieutenantId = static_cast<std::uint32_t>(m_SelectedContactId);
            m_DeliveryCredited = false;
            // A short existing GTA chat gesture, not a voiced dialogue.
            m_BoundLieutenant->GetTaskManager().SetTask(
                new CTaskSimpleChat{3'000u}, TASK_PRIMARY_PRIMARY
            );
            m_Status = "Nearby recruited lieutenant briefed CJ: native chat gesture requested. Drive to waypoint.";
        } else {
            m_Status = "Another contract is already running.";
        }
    }
    if (ImGui::Button("Abort")) {
        const bool aborted = m_World.Missions().Abort();
        if (aborted) m_ActiveLieutenantId = 0;
        m_Status = aborted ? "Contract abandoned." : "No running contract.";
    }
    ImGui::Text("Objectives: %zu / %zu", m_World.Missions().ObjectiveIndex(),
        m_World.Missions().ObjectiveCount());
    ImGui::TextDisabled("Normal: $1,000; physically briefed lieutenant: $2,500 simulated.");
    ImGui::TextDisabled("A live recruited NPC is required within 5m; no scripted GTA quest was created.");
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
    ImGui::Text("Linked GTA lieutenant: %s", m_BoundLieutenant ? "live recruited follower" : "none");
    if (m_BoundLieutenant) {
        ImGui::TextDisabled("Contact ID: %u | Ped model: %u",
            m_BoundLieutenantContactId, m_BoundLieutenant->GetModelIndex());
    }
    if (ImGui::Button("Bind closest recruited follower to selected lieutenant")) {
        m_Status = BindNearestFollower(FindPlayerPed())
            ? "Selected fictional lieutenant linked to a nearby real recruited GTA ped."
            : "Select a lieutenant contact and recruit a living on-foot gang member within 8m, off mission.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Unbind lieutenant")) {
        ClearBoundLieutenant();
        m_Status = "Native lieutenant reference released; the gang member is unchanged.";
    }
    ImGui::TextDisabled("Real NPC linkage is session-only and cannot survive game reloads.");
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

void LivingWorldDirectorDebugModule::RenderEconomy() {
    ImGui::Text("Virtual estate funds: $%llu",
        static_cast<unsigned long long>(m_World.Economy().Balance()));
    ImGui::Text("Daily expenses: $%llu",
        static_cast<unsigned long long>(m_World.Economy().DailyUpkeep()));
    ImGui::Text("Business gross / 20-minute cycle: $%llu",
        static_cast<unsigned long long>(m_World.Economy().BusinessGrossRevenue()));
    ImGui::Text("Completed business cycles: %u", m_World.Economy().SettledCycles());
    ImGui::TextDisabled("Business accounting begins after the first business purchase.");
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
                    static_cast<std::uint32_t>(CTimer::GetTimeInMS())
                );
            }
            m_Status = id ? "Virtual asset added; no GTA building or car created."
                          : "Insufficient balance or input invalid.";
        }
    }
    ImGui::TextDisabled("Revenue minus upkeep posted automatically each 20-minute play cycle.");
    ImGui::TextDisabled("No manual daily charge and no real GTA property purchase.");
    for (const auto& asset : m_World.Economy().Assets()) {
        ImGui::TextDisabled("#%u %s: $%llu", asset.id, asset.label.c_str(),
            static_cast<unsigned long long>(asset.purchasePrice));
    }
}

// Save window state only. No fictional balances or characters are serialized.
json LivingWorldDirectorDebugModule::Serialize() const {
    return json{{"open", m_IsOpen}};
}
void LivingWorldDirectorDebugModule::Deserialize(const json& state) {
    // A serialized contact ID can never identify the same native GTA ped.
    ClearBoundLieutenant();
    if (!state.is_object()) return;
    if (const auto it = state.find("open"); it != state.end() && it->is_boolean()) {
        m_IsOpen = it->get<bool>();
    }
}
