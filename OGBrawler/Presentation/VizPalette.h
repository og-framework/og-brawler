#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/VizPalette-rationale.md

#include "OGBrawler/BrawlerScoreboardVisualization.h"
#include "OGBrawler/SimCharacterId.h"

#include <cstddef>
#include <cstdint>
#include <iterator>

namespace vizPalette
{

enum class ColorSpace : std::uint8_t
{
    Srgb,
    Linear,
};

struct Srgb8Color
{
    static constexpr ColorSpace kSpace = ColorSpace::Srgb;

    std::uint8_t r = 0u;
    std::uint8_t g = 0u;
    std::uint8_t b = 0u;
    std::uint8_t a = 255u;
};

struct LinearColor
{
    static constexpr ColorSpace kSpace = ColorSpace::Linear;

    float r = 0.f;
    float g = 0.f;
    float b = 0.f;
    float a = 1.f;
};

inline constexpr Srgb8Color kVizColors[] = {
    Srgb8Color{ 255u,   0u,   0u },
    Srgb8Color{   0u, 255u,   0u },
    Srgb8Color{   0u,   0u, 255u },
    Srgb8Color{ 255u, 255u,   0u },
    Srgb8Color{   0u, 255u, 255u },
    Srgb8Color{ 255u,   0u, 255u },
    Srgb8Color{ 243u, 156u,  18u },
    Srgb8Color{ 169u,   7u, 228u },
    Srgb8Color{  26u, 188u, 156u },
    Srgb8Color{  46u, 204u, 113u },
    Srgb8Color{ 189u, 195u, 199u },
    Srgb8Color{ 189u, 195u, 199u },
    Srgb8Color{ 255u, 255u, 255u },
    Srgb8Color{   0u,   0u,   0u },
    Srgb8Color{ 249u, 205u,   9u },
};
inline constexpr std::size_t kVizColorCount = std::size(kVizColors);
inline constexpr Srgb8Color kVizColorFallback = Srgb8Color{ 0u, 0u, 0u };

constexpr Srgb8Color vizColor(unsigned int colorId)
{
    return colorId < kVizColorCount ? kVizColors[colorId] : kVizColorFallback;
}

inline constexpr LinearColor kBrawlerPalette[] = {
    LinearColor{ 0.90f, 0.20f, 0.20f },
    LinearColor{ 0.20f, 0.45f, 0.95f },
    LinearColor{ 0.95f, 0.75f, 0.10f },
    LinearColor{ 0.20f, 0.75f, 0.35f },
    LinearColor{ 0.70f, 0.30f, 0.85f },
    LinearColor{ 0.15f, 0.80f, 0.80f },
    LinearColor{ 0.95f, 0.50f, 0.15f },
    LinearColor{ 0.95f, 0.45f, 0.70f },
    LinearColor{ 0.55f, 0.75f, 0.20f },
    LinearColor{ 0.45f, 0.35f, 0.75f },
};
inline constexpr std::int32_t kBrawlerPaletteCount = static_cast<std::int32_t>(std::size(kBrawlerPalette));

static_assert(
    kBrawlerPaletteCount
        >= static_cast<std::int32_t>(brawlerScoreboardVisualization::kScoreboardMaxRows),
    "the brawler palette must carry at least one distinct tint per drawable scoreboard "
    "row, or two rows of the ring-out scoreboard can show the same swatch");

constexpr std::int32_t tintIndexFor(SimCharacterId id)
{
    return static_cast<std::int32_t>((toStorageKey(id) - 1u) % static_cast<unsigned int>(kBrawlerPaletteCount));
}

static_assert(tintIndexFor(static_cast<SimCharacterId>(1u)) == 0,
    "sim id 1, the first character the authority registers, wears palette entry 0. Was the possession counter "
    "gNextBrawlerColorIndex, whose first value 0 gave the first possessed brawler entry 0.");
static_assert(tintIndexFor(static_cast<SimCharacterId>(10u)) == 9,
    "sim id 10 wears the 10-entry palette's last entry, 9: the colour is (id - 1) mod kBrawlerPaletteCount, "
    "derived on every peer from the replicated sim id. Was the replicated BrawlerColor property.");
static_assert(tintIndexFor(static_cast<SimCharacterId>(11u)) == 0,
    "sim id 11 wraps to entry 0 of the 10-entry palette, the tint of id 1. Was the counter's "
    "'% kBrawlerPaletteCount' wrap in PossessedBy.");

} // namespace vizPalette
