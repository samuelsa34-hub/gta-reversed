#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace livingworld {
// Fictional GTA catalogue; no real facility layouts, procedures or native entities.
struct AgencyFacility {
    const char* name;
    const char* city;
    const char* architecture;
    std::array<const char*, 3> roles;
    std::array<const char*, 3> fleet;
    const char* equipment;
    const char* exhibit;
    const char* appliance;
    const char* room;
};
inline constexpr std::array<AgencyFacility, 14> AgencyFacilities{{
    {"FBI - Federal Nexus", "Los Santos", "Glass federal tower", {"Investigator", "Analyst", "Receptionist"}, {"Armored sedan", "Command SUV", "Utility van"}, "Pulse carbine (fictional)", "Case exhibition", "Desk lamp", "Interview room"},
    {"FBI - Silver Annex", "Las Venturas", "Desert research campus", {"Agent", "Instructor", "Technician"}, {"Off-road SUV", "Lab truck", "Shuttle"}, "Training blaster", "Training scoreboard", "Water dispenser", "Classroom"},
    {"CIA - Meridian", "San Fierro", "Futuristic intelligence tower", {"Analyst", "Linguist", "Administrator"}, {"Executive sedan", "Electric shuttle", "Tech van"}, "Photon sidearm (fictional)", "Holographic map", "Projector", "Briefing theater"},
    {"CIA - Pacific Studio", "Los Santos", "Modern research pavilion", {"Coordinator", "Technician", "Liaison"}, {"Electric SUV", "Executive car", "Shuttle"}, "Arc simulator", "Story terminal", "Studio lighting", "Media studio"},
    {"GIGN - Atlas", "San Fierro", "Steel and glass training campus", {"Instructor", "Operator", "Medic"}, {"Armored game truck", "Utility SUV", "Game helicopter"}, "Atlas stun emitter (fictional)", "Training trophy", "Exercise screen", "Sports hall"},
    {"RAID - Horizon", "Los Santos", "Modern intervention headquarters", {"Coordinator", "Operator", "Mechanic"}, {"Armored game van", "Electric SUV", "Service truck"}, "Horizon pulse rifle (fictional)", "Team exhibition", "Coffee machine", "Cafeteria"},
    {"SWAT - Metro", "Los Santos", "Urban response campus", {"Officer", "Instructor", "Medic"}, {"Response truck", "Patrol SUV", "Game helicopter"}, "Metro energy launcher (fictional)", "Fitness scoreboard", "Television", "Gym"},
    {"DEA - Silver Office", "Las Venturas", "Modern investigations center", {"Investigator", "Analyst", "Administrator"}, {"Sedan", "SUV", "Van"}, "Silver training emitter", "Exhibition poster", "Desk fan", "Education hall"},
    {"US Marshals - Civic", "San Fierro", "Civic justice complex", {"Marshal", "Clerk", "Liaison"}, {"Sedan", "Shuttle", "SUV"}, "Civic simulator", "Visitor brochure", "Cafe radio", "Meeting hall"},
    {"INTERPOL - Unity", "Las Venturas", "International conference tower", {"Liaison", "Translator", "Analyst"}, {"Executive sedan", "Shuttle", "Van"}, "Unity training device", "Cooperation exhibit", "Conference screen", "Conference hall"},
    {"Aegis - Quantum Bunker", "Bone County", "Science-fiction underground campus", {"Scientist", "Engineer", "Medic"}, {"Electric rover", "Armored sci-fi carrier", "Maintenance buggy"}, "Quantum projector (fictional)", "Reactor exhibit", "Ambient light", "Simulation chamber"},
    {"Aegis - Orion Prison", "Las Venturas", "Futuristic fictional detention complex", {"Counselor", "Custody officer", "Medical worker"}, {"Transport bus", "Utility rover", "Service van"}, "Orion stun simulator (fictional)", "Visitor information", "Intercom display", "Visiting room"},
    {"Aegis - Nova Air Hub", "San Fierro", "Futuristic aviation hangar", {"Pilot", "Engineer", "Dispatcher"}, {"Sci-fi helicopter", "Electric tug", "Rescue aircraft"}, "Nova energy simulator", "Aircraft exhibit", "Hangar display", "Observation deck"},
    {"Aegis - Titan Lab", "Los Santos", "Advanced robotics research campus", {"Researcher", "Robotics engineer", "Technician"}, {"Autonomous rover (game)", "Lab shuttle", "Utility buggy"}, "Titan training projector", "Robot exhibit", "Lab display", "Research gallery"},
}};
enum class AgencyAction : std::uint8_t { Examine, Toggle, Talk, Rest, Door, Training, Count };
enum class AgencyVisit : std::uint8_t { Entered, Denied, Busy, Invalid };

class SpecialAgencyWorld final {
public:
    static constexpr std::size_t SiteCount = AgencyFacilities.size();
    struct SiteState {
        unsigned visits{}, denied{}, interactions{}, conversations{}, training{};
        bool applianceOn{}, doorOpen{}, rested{}, exhibitSeen{};
    };
    const SiteState* State(std::size_t site) const noexcept {
        return site < SiteCount ? &m_Sites[site] : nullptr;
    }
    std::optional<std::size_t> ActiveSite() const noexcept { return m_Active; }
    AgencyVisit Visit(std::size_t site, bool storyInvitation, bool gameBusy) noexcept {
        if (site >= SiteCount) return AgencyVisit::Invalid;
        if (gameBusy || m_Active) return AgencyVisit::Busy;
        auto& state = m_Sites[site];
        if (!storyInvitation) {
            Increment(state.denied);
            return AgencyVisit::Denied;
        }
        m_Active = site;
        Increment(state.visits);
        return AgencyVisit::Entered;
    }
    bool Leave() noexcept {
        if (!m_Active) return false;
        m_Active.reset();
        return true;
    }
    bool Interact(AgencyAction action, bool gameBusy = false) noexcept {
        if (!m_Active || gameBusy) return false;
        auto& s = m_Sites[*m_Active];
        switch (action) {
        case AgencyAction::Examine: s.exhibitSeen = true; break;
        case AgencyAction::Toggle: s.applianceOn = !s.applianceOn; break;
        case AgencyAction::Talk: Increment(s.conversations); break;
        case AgencyAction::Rest: s.rested = true; break;
        case AgencyAction::Door: s.doorOpen = !s.doorOpen; break;
        case AgencyAction::Training: Increment(s.training); break;
        default: return false;
        }
        Increment(s.interactions);
        return true;
    }
    // Shift population is a game-only deterministic budget, not actual NPC spawning.
    static constexpr unsigned StaffBudget(std::size_t site, unsigned hour) noexcept {
        if (site >= SiteCount || hour >= 24) return 0;
        return (hour >= 8 && hour < 20 ? 12u : 5u) + static_cast<unsigned>(site % 4);
    }
private:
    static void Increment(unsigned& n) noexcept { if (n < 1000000u) ++n; }
    std::array<SiteState, SiteCount> m_Sites{};
    std::optional<std::size_t> m_Active;
};
} // namespace livingworld
