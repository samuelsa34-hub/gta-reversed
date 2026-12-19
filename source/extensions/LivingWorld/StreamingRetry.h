#pragma once

// LW-026: a populate request that is waiting for models to stream in. The deadline is set
// once, when the request is first armed; re-arming never extends it, so an abandoned
// request always expires and its models are released.

#include <cstddef>
#include <cstdint>

namespace livingworld {

struct StreamingRetry {
    static constexpr std::uint32_t DefaultTimeoutMs = 10'000u;

    std::size_t target{};
    std::uint32_t deadline{};
    bool armed{};

    void Arm(std::size_t wanted, std::uint32_t now, std::uint32_t timeoutMs = DefaultTimeoutMs) noexcept {
        if (!armed) {
            deadline = now + timeoutMs;
            armed = true;
        }
        target = wanted;
    }
    //! Wrap-safe (CTimer milliseconds wrap after ~49 days of play).
    [[nodiscard]] bool Expired(std::uint32_t now) const noexcept {
        return armed && static_cast<std::int32_t>(now - deadline) >= 0;
    }
    void Clear() noexcept { *this = StreamingRetry{}; }
};

} // namespace livingworld
