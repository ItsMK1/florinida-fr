#pragma once
#include <array>
#include <cstdint>

namespace stolen {
struct Car {
    std::uint64_t model;
    const wchar_t* name;
};

// Scarlett 1.0.2.1, Vehicle-handling.csv and Menu-spawners.csv. Each base
// model appears in both ViceMenu and Kerosene without a service preset.
// Keep each chassis in exactly one slot so the draw is uniform over cars.
inline constexpr std::array<Car,16> cars{{
    // Sedans, starting with the original pursuit car (buffalo6).
    {0x006fb8715d528caeull, L"'19 Buffalo"},
    {0x334a71c4c0f2e29eull, L"Primo"},
    {0x3e06c57806fdecd2ull, L"Asterope GZ"},
    {0x17e47fd641c94862ull, L"Sultan"},
    // Off-road
    {0xbfb1b6cf400d352aull, L"Mesa"},
    {0x6034e585c058fd02ull, L"'95 Bison"},
    {0xae4c6db4025ab2feull, L"'77 Bandito"},
    // Sports
    {0x4892be1f9e76de37ull, L"Banshee"},
    {0xf061c09618df81f2ull, L"Comet S2"},
    {0xd3a19cece719c563ull, L"'90 Elegy"},
    // Coupes
    {0xc9b18cf6b7ccf553ull, L"Dominator ASP"},
    {0x23c17ee8ed35894aull, L"8F Drafter"},
    {0x4c4015feb328af2cull, L"'85 Futo"},
    // SUVs
    {0x2e0b7176d1978a5cull, L"Dubsta"},
    {0x40992ee4e6b8203dull, L"Baller ST-D"},
    {0x109c27150483cb0full, L"Dorado"}
}};

static_assert([] {
    for (const auto& car : cars) {
        if (!car.model || !car.name || !*car.name) return false;
        unsigned count=0;
        for (const auto& other : cars) if (other.model==car.model) ++count;
        if (count!=1) return false;
    }
    return true;
}(), "Stolen car dispatch requires distinct named models");
} // namespace stolen
