#pragma once

#include <cstdint>

inline constexpr int micSck = 4;
inline constexpr int micWs = 5;
inline constexpr int micSd = 6;

inline constexpr std::int16_t micPcm16(std::int32_t sample)
{
    return static_cast<std::int16_t>(sample >> 16);
}

inline constexpr bool hasMicSignal(std::int16_t low, std::int16_t high)
{
    return static_cast<int>(high) - low >= 16;
}

inline constexpr bool isCrying(float cry, float noise)
{
    return cry > noise;
}
