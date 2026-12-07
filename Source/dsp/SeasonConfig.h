#pragma once

#include <array>
#include <cstdint>

namespace seasoner
{

enum class Season : int
{
    Winter = 0, // 20 Hz - 250 Hz
    Autumn = 1, // 250 Hz - 800 Hz
    Spring = 2, // 800 Hz - 3000 Hz
    Summer = 3  // 3000 Hz - 15000 Hz
};

struct SeasonInfo
{
    const char* name;
    float lowHz;
    float highHz;
    std::uint32_t colorArgb;
};

inline constexpr std::array<SeasonInfo, 4> kSeasons {{
    { "Winter",   20.0f,   250.0f, 0xff4fc3f7u },
    { "Autumn",  250.0f,   800.0f, 0xffff8a3du },
    { "Spring",  800.0f,  3000.0f, 0xff66bb6au },
    { "Summer", 3000.0f, 15000.0f, 0xffffd54fu }
}};

} // namespace seasoner
