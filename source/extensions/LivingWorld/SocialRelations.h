#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace livingworld {

enum class SocialRole : std::uint8_t { Friend, Family, Partner, Lieutenant, Rival };
enum class SocialInvitation : std::uint8_t { Party, Dinner, Cinema, Gym, Meeting };

struct SocialContact {
    std::uint32_t id{};
    std::string nickname;
    SocialRole role{SocialRole::Friend};
    unsigned trust{};
    std::optional<SocialInvitation> invitation{};
};

// Game-only contacts. No real personal contact information is stored.
class SocialRelations final {
public:
    static constexpr std::size_t MaxContacts = 32;
    const std::vector<SocialContact>& Contacts() const noexcept { return m_Contacts; }

    std::uint32_t NextId() const noexcept { return m_NextId; }
    bool Restore(std::vector<SocialContact> contacts, std::uint32_t nextId) {
        if (!nextId || nextId > 1'000'001u || contacts.size() > MaxContacts) return false;
        for (std::size_t i = 0; i < contacts.size(); ++i) {
            const auto& c = contacts[i];
            if (!c.id || c.id >= nextId || !ValidName(c.nickname) ||
                c.role > SocialRole::Rival || c.trust > 100 ||
                (c.invitation && (*c.invitation > SocialInvitation::Meeting ||
                    c.role == SocialRole::Rival))) return false;
            for (std::size_t j = 0; j < i; ++j)
                if (contacts[j].id == c.id || EqualName(contacts[j].nickname, c.nickname))
                    return false;
        }
        m_Contacts = std::move(contacts);
        m_NextId = nextId;
        return true;
    }

    std::optional<std::uint32_t> AddContact(std::string name, SocialRole role,
                                             unsigned initialTrust) {
        if (!ValidName(name) || role > SocialRole::Rival || initialTrust > 100 ||
            m_Contacts.size() >= MaxContacts || m_NextId > 1'000'000) return std::nullopt;
        if (std::any_of(m_Contacts.begin(), m_Contacts.end(),
            [&](const SocialContact& c) { return EqualName(c.nickname, name); })) return std::nullopt;
        const auto id = m_NextId++;
        m_Contacts.push_back({id, std::move(name), role, initialTrust, std::nullopt});
        return id;
    }

    bool AdjustTrust(std::uint32_t id, int delta) {
        for (auto& contact : m_Contacts) {
            if (contact.id != id) continue;
            const auto next = static_cast<std::int64_t>(contact.trust) + static_cast<std::int64_t>(delta);
            if (next < 0 || next > 100) return false;
            contact.trust = static_cast<unsigned>(next);
            return true;
        }
        return false;
    }

    bool Invite(std::uint32_t id, SocialInvitation invitation) {
        if (invitation > SocialInvitation::Meeting) return false;
        for (auto& contact : m_Contacts) {
            if (contact.id != id) continue;
            if (contact.role == SocialRole::Rival || contact.trust < 40 ||
                contact.invitation.has_value()) return false;
            contact.invitation = invitation;
            return true;
        }
        return false;
    }

    bool ClearInvitation(std::uint32_t id) {
        for (auto& contact : m_Contacts) {
            if (contact.id != id || !contact.invitation) continue;
            contact.invitation.reset();
            return true;
        }
        return false;
    }

private:
    static bool ValidName(const std::string& name) {
        if (name.empty() || name.size() > 48) return false;
        for (unsigned char ch : name) {
            if (ch < 32 || ch == 127) return false;
        }
        return true;
    }
    static bool EqualName(const std::string& a, const std::string& b) {
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            auto lower = [](unsigned char ch) {
                return ch >= 'A' && ch <= 'Z' ? static_cast<unsigned char>(ch - 'A' + 'a') : ch;
            };
            if (lower(static_cast<unsigned char>(a[i])) !=
                lower(static_cast<unsigned char>(b[i]))) return false;
        }
        return true;
    }

    std::vector<SocialContact> m_Contacts{};
    std::uint32_t m_NextId{1};
};
} // namespace livingworld
