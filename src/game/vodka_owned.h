#pragma once
#include <array>
#include <cstdint>

// Function entries VODKA hooks itself on build 1.0.2.1.
// An entry hook of this mod must never sit on one of these RVAs.
inline constexpr std::array<std::uint32_t, 13> kVodkaOwnedRvas{
    0x02232FF0,  // input update
    0x041C9310,  // control subscribe
    0x00E4E3D0,  // look_pull
    0x022BF310,  // UI screens loop
    0x0108ABF0,  // fwui get bounds
    0x0232F250,  // fwui is focusable 1
    0x02A295F0,  // fwui is focusable 2
    0x008E84E0,  // fwui dynamic list widget
    0x02A2BC50,  // fwui list item id
    0x0232E580,  // fwui ctrl process focus
    0x0232F300,  // fwui ctrl set target
    0x02A28670,  // fwui mgr process focus
    0x02A28820,  // fwui mgr set target
};
