#pragma once

#include <array>
#include <cstdint>

namespace seasoner
{

enum class Season : int
{
    Winter = 0, // Default 20 - 250 Hz
    Autumn = 1, // Default 300 - 800 Hz
    Spring = 2, // Default 800 - 3000 Hz
    Summer = 3  // Default 3000 - 15000 Hz
};

struct SeasonInfo
{
    const char* name;
    float lowMinHz;
    float lowMaxHz;
    float defaultLowHz;
    float highMinHz;
    float highMaxHz;
    float defaultHighHz;
    std::uint32_t accentArgb;
    std::uint32_t labelBgArgb;
};

inline constexpr std::array<SeasonInfo, 4> kSeasons {{
    { "WINTER",   20.0f,  150.0f,   20.0f,   200.0f,   500.0f,   250.0f, 0xff4aa8f0u, 0xff89bef0u },
    { "AUTUMN",  300.0f,  500.0f,  300.0f,   700.0f,  1000.0f,   800.0f, 0xffe8853bu, 0xfff0cc8eu },
    { "SPRING",  800.0f, 1000.0f,  800.0f,  2500.0f,  4000.0f,  3000.0f, 0xff5dc966u, 0xff9ad896u },
    { "SUMMER", 3000.0f, 7000.0f, 3000.0f, 10000.0f, 15000.0f, 15000.0f, 0xfff5cb4cu, 0xfff6e186u }
}};

} // namespace seasoner
