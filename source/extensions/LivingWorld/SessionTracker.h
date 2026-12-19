#pragma once

// Living World data per native game (LW-004). Pure logic, unit-tested.
//
// Living World state now follows GTA's own save slots instead of one global file:
//   * a world reset (new game, load) discards the in-memory state;
//   * after a successful native load, the state saved next to that slot is applied,
//     but only if it was written for exactly that save file content;
//   * a native save writes the state next to the slot, replacing any older one,
//     so overwriting a slot overwrites its Living World data too;
//   * a new game starts empty.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace livingworld::session {

//! FNV-1a 64-bit over the native save file: identifies the exact save content.
constexpr std::uint64_t Fnv1a64(std::string_view bytes) noexcept {
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (unsigned char c : bytes) {
        h ^= c;
        h *= 0x100000001b3ull;
    }
    return h;
}

//! Companion file name for a native save path, e.g. ".../GTASAsf3.b" -> "GTASAsf3.b.lw.json".
//! Only the base name is kept; anything unusual yields an empty name (no file).
inline std::string SidecarName(std::string_view nativePath) {
    const auto slash = nativePath.find_last_of("/\\");
    const auto base = slash == std::string_view::npos ? nativePath : nativePath.substr(slash + 1);
    if (base.empty() || base.size() > 64 || base == "." || base == "..") return {};
    for (char c : base) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                        c == '.' || c == '_' || c == '-';
        if (!ok) return {};
    }
    return std::string{base} + ".lw.json";
}

enum class StartKind : std::uint8_t { NewGame, LoadedSave };

struct StartRequest {
    StartKind kind{StartKind::NewGame};
    std::string sidecar;          //!< companion file name (LoadedSave only)
    std::uint64_t nativeHash{};   //!< hash of the loaded native file
    bool hashKnown{};
};

class Tracker {
public:
    //! CGame::ShutDownForRestart: the current world is being torn down.
    void OnWorldReset() noexcept {
        m_Started = false;
        m_PendingLoad.reset();
    }

    //! CGenericGameStorage::GenericLoad succeeded for this file.
    void OnNativeLoaded(std::string sidecar, std::uint64_t hash, bool hashKnown) {
        m_PendingLoad = StartRequest{StartKind::LoadedSave, std::move(sidecar), hash, hashKnown};
    }

    //! First playable frame of a world: what to start from. Empty if already started.
    std::optional<StartRequest> TakeStart() {
        if (m_Started) return std::nullopt;
        m_Started = true;
        ++m_Generation;
        if (m_PendingLoad) {
            auto request = std::move(*m_PendingLoad);
            m_PendingLoad.reset();
            return request;
        }
        return StartRequest{};
    }

    bool Started() const noexcept { return m_Started; }
    std::uint32_t Generation() const noexcept { return m_Generation; }

private:
    bool m_Started{};
    std::uint32_t m_Generation{};
    std::optional<StartRequest> m_PendingLoad{};
};

enum class SidecarVerdict : std::uint8_t {
    Apply,          //!< written for exactly this native save content
    NoSidecar,      //!< the save has no Living World data: start empty
    HashMismatch,   //!< the slot was overwritten by something else: start empty, keep the file
    Unverifiable,   //!< the native file could not be read back: start empty, keep the file
    Corrupt,        //!< unreadable or wrong format: start empty, keep the file
};

constexpr SidecarVerdict Judge(bool sidecarExists, bool sidecarValid, std::uint64_t sidecarHash,
                               bool nativeHashKnown, std::uint64_t nativeHash) noexcept {
    if (!sidecarExists) return SidecarVerdict::NoSidecar;
    if (!sidecarValid) return SidecarVerdict::Corrupt;
    if (!nativeHashKnown) return SidecarVerdict::Unverifiable;
    return sidecarHash == nativeHash ? SidecarVerdict::Apply : SidecarVerdict::HashMismatch;
}

constexpr std::string_view VerdictMessage(SidecarVerdict v) noexcept {
    switch (v) {
    case SidecarVerdict::Apply: return "Living World data of this save restored";
    case SidecarVerdict::NoSidecar: return "this save has no Living World data: starting empty";
    case SidecarVerdict::HashMismatch: return "the save slot was replaced since Living World data was written: starting empty (file kept)";
    case SidecarVerdict::Unverifiable: return "the save file could not be verified: starting empty (Living World file kept)";
    case SidecarVerdict::Corrupt: return "the Living World file of this save is invalid: starting empty (file kept)";
    }
    return "";
}

//! LW-022: whether the module states found in the companion file must be carried into
//! the next save of this slot. Only data that belongs to this exact save is carried;
//! states of modules disabled in this run, or unknown to this version, are then kept
//! untouched next to the states of the active modules.
constexpr bool CarryModuleStates(SidecarVerdict v) noexcept { return v == SidecarVerdict::Apply; }

//! Companion files of another format version are never overwritten: before the first save
//! of this slot they are moved aside (LW-022, version compatibility).
inline constexpr int SidecarFormat = 1;
constexpr bool MustPreserveBeforeOverwrite(bool exists, bool parsed, int format) noexcept {
    return exists && (!parsed || format != SidecarFormat);
}

//! Hex form of a hash, as stored in the companion file.
inline std::string HashHex(std::uint64_t h) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i) { out[static_cast<std::size_t>(i)] = digits[h & 0xF]; h >>= 4; }
    return out;
}

inline std::optional<std::uint64_t> ParseHashHex(std::string_view text) noexcept {
    if (text.size() != 16) return std::nullopt;
    std::uint64_t h = 0;
    for (char c : text) {
        h <<= 4;
        if (c >= '0' && c <= '9') h |= static_cast<std::uint64_t>(c - '0');
        else if (c >= 'a' && c <= 'f') h |= static_cast<std::uint64_t>(c - 'a' + 10);
        else return std::nullopt;
    }
    return h;
}

} // namespace livingworld::session
