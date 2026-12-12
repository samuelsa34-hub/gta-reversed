#pragma once
#include "EstateEconomy.h"
#include "EstateStaffPolicy.h"
#include "HeadquartersPolicy.h"
#include "SocialRelations.h"
#include <algorithm>
#include <optional>
#include <vector>

namespace livingworld {

struct SavedStaff {
    std::uint32_t id{};
    StaffRole role{};
    unsigned start{}, end{};
    StaffPoint post{};
    std::optional<StaffPoint> patrol{};
    std::uint64_t salary{};
};

struct DirectorSaveData {
    EstateEconomy::Snapshot economy{};
    std::uint32_t nextContactId{1};
    std::vector<SocialContact> contacts{};
    std::optional<HeadquartersPosition> center{};
    std::vector<HeadquartersPolicy::Office> offices{};
    std::vector<SavedStaff> staff{};
    std::uint64_t household{};
};

// Builds only into fresh, unlinked temporary policies. Callers discard all
// temporaries on failure; no live GTA entity or existing state is touched.
template<class Actor>
bool BuildDirectorState(const DirectorSaveData& data, std::uint32_t now,
                        EstateEconomy& economy, SocialRelations& social,
                        HeadquartersPolicy& hq, EstateStaffRoster<Actor>& staff) {
    if (data.household > EstateOperatingCosts::MaxHousehold ||
        data.offices.size() > HeadquartersPolicy::MaxOffices ||
        data.staff.size() > SocialRelations::MaxContacts ||
        (!data.center && (!data.offices.empty() || !data.staff.empty())) ||
        !economy.Restore(data.economy, now) || !social.Restore(data.contacts, data.nextContactId))
        return false;
    const auto hasRole = [&](std::uint32_t id, SocialRole role) {
        return std::any_of(data.contacts.begin(), data.contacts.end(),
            [=](const auto& c) { return c.id == id && c.role == role; });
    };
    if (data.center && !hq.SetCenter(*data.center)) return false;
    for (const auto& office : data.offices) {
        if (!hasRole(office.contactId, SocialRole::Lieutenant) || hq.Find(office.contactId) ||
            !hq.Assign(office.contactId, office.duty, office.position)) return false;
    }
    if (data.center) {
        const auto c = *data.center;
        const StaffPoint center{c.x, c.y, c.z, c.area};
        for (const auto& e : data.staff) {
            if (!hasRole(e.id, SocialRole::Friend) || staff.Find(e.id) ||
                !staff.Assign(e.id, e.role, e.start, e.end, e.post, center) ||
                !staff.SetSalary(e.id, e.salary) ||
                (e.patrol && !staff.SetPatrol(e.id, *e.patrol, center))) return false;
        }
    }
    return true;
}

} // namespace livingworld
