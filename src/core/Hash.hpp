#pragma once

#include <cstdint>
#include <utility>

namespace tf::core {

// Deterministic integer PCG hashes mirroring shaders/common.hlsli bit-for-bit.
[[nodiscard]] constexpr std::uint32_t hash_u32(std::uint32_t v) noexcept {
    const std::uint32_t state = v * 747796405u + 2891336453u;
    const std::uint32_t word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

[[nodiscard]] constexpr std::pair<std::uint32_t, std::uint32_t> hash_u32x2(
    std::uint32_t x, std::uint32_t y, std::uint32_t seed) noexcept {
    const std::uint32_t h1 = hash_u32(x ^ hash_u32(y ^ seed));
    const std::uint32_t h2 = hash_u32(y ^ hash_u32(x + 0x9E3779B9u ^ seed));
    return {h1, h2};
}

[[nodiscard]] constexpr float hash_unorm(
    std::uint32_t x, std::uint32_t y, std::uint32_t seed) noexcept {
    const auto [h1, _] = hash_u32x2(x, y, seed);
    return static_cast<float>(h1 & 0x00FFFFFFu) / 16777216.0f;
}

} // namespace tf::core
