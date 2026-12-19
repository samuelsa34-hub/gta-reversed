#pragma once

#include "HouseActivityPolicy.h"
#include "HomeGuestPolicy.h"
#include "EntityReservations.h"
#include "StreamingRetry.h"
#include <array>
#include <cstddef>
#include <cstdint>

class CPed;
class CPlayerPed;

namespace livingworld {

// Session-only guests, tied to native GTA registered references.
// Never copied/moved; reference slot addresses must remain stable.
class HouseGuestManager final {
public:
    static constexpr std::size_t MaxGuests = MaxEstateGuests;
    HouseGuestManager() = default;
    HouseGuestManager(const HouseGuestManager&) = delete;
    HouseGuestManager& operator=(const HouseGuestManager&) = delete;
    HouseGuestManager(HouseGuestManager&&) = delete;
    HouseGuestManager& operator=(HouseGuestManager&&) = delete;
    ~HouseGuestManager();

    std::size_t Start(CPlayerPed* player, const HouseActivityPolicy& home, std::uint32_t now);
    // Populate built-in GTA civilian visitors up to a requested total.
    std::size_t PopulateTo(CPlayerPed* player, const HouseActivityPolicy& home,
                           std::uint32_t now, std::size_t target);
    std::size_t Dispatch(const HouseActivityPolicy& home);
    void Update(CPlayerPed* player, const HouseActivityPolicy& home, std::uint32_t now);
    void Release(CPlayerPed* player, const HouseActivityPolicy& home, bool tryRejoin);
    //! LW-007: models are requested without a blocking load; a populate request that found
    //! no model resident is retried here (call every simulation tick) for up to 10 s.
    std::size_t PumpPending(CPlayerPed* player, const HouseActivityPolicy& home, std::uint32_t now);
    [[nodiscard]] bool Pending() const noexcept { return m_Retry.armed; }
    //! Living World owner used for the central reservation of these peds.
    void SetOwner(reservation::Owner owner) noexcept { m_Owner = owner; }

    [[nodiscard]] bool Active() const noexcept { return m_Active; }
    [[nodiscard]] std::size_t Count() const noexcept;
    [[nodiscard]] std::size_t GangCount() const noexcept;
    [[nodiscard]] std::size_t VisitorCount() const noexcept;
    [[nodiscard]] std::uint32_t StartedAt() const noexcept { return m_StartedAt; }

private:
    std::array<CPed*, MaxGuests> m_Guests{};
    std::array<bool, MaxGuests> m_FormerFollower{};
    std::uint32_t m_StartedAt{};
    std::size_t m_Allocated{};
    int m_HomeArea{};
    bool m_Active{};
    reservation::Owner m_Owner{reservation::Owner::Guests};
    StreamingRetry m_Retry{};
    void ReleaseRequestedModels();
};
} // namespace livingworld
