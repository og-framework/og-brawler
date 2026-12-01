#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerSeatPolicy-rationale.md

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

#include "glm/vec3.hpp"
#include "OGSimulation/CompilerControl.h"
#include "OGSimulation/OGAssert.h"
#include "OGBrawler/OGBrawlerLog.h"
#include "OGBrawler/SessionConstants.h"
#include "OGBrawler/SimCharacterId.h"

namespace brawlerSeatPolicy
{

using HeightProbe = std::function<std::optional<float>(float x, float z)>;

inline constexpr unsigned int kSimIdsLeftWarning = 32u;
inline constexpr float        kJoinerRingRadius  = 1.5f;

struct RingStep
{
    float x = 0.f;
    float z = 0.f;
};

inline constexpr std::array<RingStep, 3> kJoinerRingDirections{ {
    { 1.f, 0.f },
    { -0.5f, 0.8660254037844386f },
    { -0.5f, -0.8660254037844386f },
} };

constexpr std::array<RingStep, kJoinerRingDirections.size()> joinerRingOffsets()
{
    std::array<RingStep, kJoinerRingDirections.size()> offsets{};
    for (std::size_t i = 0u; i < offsets.size(); ++i)
    {
        offsets[i].x = kJoinerRingRadius * kJoinerRingDirections[i].x;
        offsets[i].z = kJoinerRingRadius * kJoinerRingDirections[i].z;
    }
    return offsets;
}

inline constexpr std::array<RingStep, kJoinerRingDirections.size()> kJoinerRingOffsets = joinerRingOffsets();

class BrawlerSeatPolicy
{
public:
    BrawlerSeatPolicy(int maxPlayers, int maxLocalPerConnection);

    int maxPlayers() const;
    int maxLocalPerConnection() const;
    std::string admissionLine() const;

    std::optional<SimCharacterId> allocateSimId();
    unsigned int simIdsLeft() const;

    void recordSeat(std::uint32_t connection, std::uint8_t localIndex, SimCharacterId simId);
    void vacate(std::uint32_t connection, std::uint8_t localIndex);
    std::optional<SimCharacterId> simIdOf(std::uint32_t connection, std::uint8_t localIndex) const;

    std::optional<glm::vec3> joinerPosition(std::uint8_t localIndex, std::optional<glm::vec3> primaryPose,
                                            const HeightProbe& probe) const;

private:
    int                                                               m_maxPlayers;
    int                                                               m_maxLocalPerConnection;
    SimCharacterIdAllocator                                           m_simIds;
    std::map<std::pair<std::uint32_t, std::uint8_t>, SimCharacterId> m_seats;
};

OGSIM_OPTIMIZE_OFF

inline BrawlerSeatPolicy::BrawlerSeatPolicy(int maxPlayers, int maxLocalPerConnection)
    : m_maxPlayers(maxPlayers)
    , m_maxLocalPerConnection(maxLocalPerConnection)
{
    OG_CHECK(maxPlayers >= 1 && maxPlayers <= og::brawler::session::hardPlayerCeiling,
             "BrawlerSeatPolicy: maxPlayers must be in 1..hardPlayerCeiling. The C ABI validates its config first and returns a "
             "status, so this only catches a programming error");
    OG_CHECK(maxLocalPerConnection >= 1 && maxLocalPerConnection <= og::brawler::session::maxLocalPlayersPerClient,
             "BrawlerSeatPolicy: maxLocalPerConnection must be in 1..maxLocalPlayersPerClient. The C ABI validates its config "
             "first and returns a status, so this only catches a programming error");
}

inline int BrawlerSeatPolicy::maxPlayers() const
{
    return m_maxPlayers;
}

inline int BrawlerSeatPolicy::maxLocalPerConnection() const
{
    return m_maxLocalPerConnection;
}

inline std::string BrawlerSeatPolicy::admissionLine() const
{
    const bool fromConstants = m_maxPlayers == og::brawler::session::hardPlayerCeiling
                               && m_maxLocalPerConnection == og::brawler::session::maxLocalPlayersPerClient;
    const char* const source = fromConstants ? "SessionConstants" : "config";
    constexpr const char* kFormat = "[Admission] maxPlayers=%d maxLocalPerConnection=%d (%s)";
    const int length = std::snprintf(nullptr, 0, kFormat, m_maxPlayers, m_maxLocalPerConnection, source);
    std::string line(static_cast<std::size_t>(length > 0 ? length : 0), '\0');
    std::snprintf(line.data(), line.size() + 1u, kFormat, m_maxPlayers, m_maxLocalPerConnection, source);
    return line;
}

inline std::optional<SimCharacterId> BrawlerSeatPolicy::allocateSimId()
{
    const SimCharacterId simId = m_simIds.allocate();
    if (simId == SimCharacterId::None)
    {
        OGBLOG_G("[Error][Admission] simIdsExhausted");
        return std::nullopt;
    }
    const unsigned int left = simIdsLeft();
    if (left <= kSimIdsLeftWarning)
        OGBLOG_G("[Warning][Admission] simIdsLeft=%u", left);
    return simId;
}

inline unsigned int BrawlerSeatPolicy::simIdsLeft() const
{
    return static_cast<unsigned int>(SimCharacterIdAllocator::kLastAssignable) - m_simIds.assignedCount();
}

inline void BrawlerSeatPolicy::recordSeat(std::uint32_t connection, std::uint8_t localIndex, SimCharacterId simId)
{
    OG_CHECK(static_cast<int>(localIndex) < m_maxLocalPerConnection,
             "BrawlerSeatPolicy::recordSeat: the local index is not below maxLocalPerConnection. The seat desk refuses such a "
             "request (IndexOutOfRange) before it grants a seat");
    OG_CHECK(simId != SimCharacterId::None, "BrawlerSeatPolicy::recordSeat: a seat holds a sim id from allocateSimId, never None");
    const bool inserted = m_seats.emplace(std::make_pair(connection, localIndex), simId).second;
    OG_CHECK(inserted,
             "BrawlerSeatPolicy::recordSeat: the seat is already occupied. The seat desk refuses such a request (AlreadySeated) "
             "before it grants a seat");
}

inline void BrawlerSeatPolicy::vacate(std::uint32_t connection, std::uint8_t localIndex)
{
    m_seats.erase(std::make_pair(connection, localIndex));
}

inline std::optional<SimCharacterId> BrawlerSeatPolicy::simIdOf(std::uint32_t connection, std::uint8_t localIndex) const
{
    const auto it = m_seats.find(std::make_pair(connection, localIndex));
    if (it == m_seats.end())
        return std::nullopt;
    return it->second;
}

inline std::optional<glm::vec3> BrawlerSeatPolicy::joinerPosition(std::uint8_t localIndex, std::optional<glm::vec3> primaryPose,
                                                                  const HeightProbe& probe) const
{
    OG_CHECK(static_cast<int>(localIndex) < m_maxLocalPerConnection,
             "BrawlerSeatPolicy::joinerPosition: the local index is not below maxLocalPerConnection. The seat desk refuses such a "
             "request (IndexOutOfRange) before it grants a seat");
    if (localIndex == 0u || !primaryPose.has_value())
        return std::nullopt;

    const glm::vec3 primary = *primaryPose;
    std::optional<float> heightAboveGround;
    if (probe)
    {
        const std::optional<float> groundAtPrimary = probe(primary.x, primary.z);
        if (!groundAtPrimary.has_value())
            return std::nullopt;
        heightAboveGround = primary.y - *groundAtPrimary;
    }

    const std::size_t first = (static_cast<std::size_t>(localIndex) - 1u) % kJoinerRingOffsets.size();
    for (std::size_t step = 0u; step < kJoinerRingOffsets.size(); ++step)
    {
        const RingStep& offset = kJoinerRingOffsets[(first + step) % kJoinerRingOffsets.size()];
        glm::vec3 candidate(primary.x + offset.x, primary.y, primary.z + offset.z);
        if (heightAboveGround.has_value())
        {
            const std::optional<float> ground = probe(candidate.x, candidate.z);
            if (!ground.has_value())
                continue;
            candidate.y = *ground + *heightAboveGround;
        }
        return candidate;
    }
    return std::nullopt;
}

OGSIM_OPTIMIZE_ON

namespace detail
{

inline constexpr float ringTolerance = 1e-6f;

constexpr float absolute(float value)
{
    return value < 0.f ? -value : value;
}

constexpr bool ringStepsAreDistinct()
{
    for (std::size_t i = 0u; i < kJoinerRingDirections.size(); ++i)
    {
        for (std::size_t j = i + 1u; j < kJoinerRingDirections.size(); ++j)
        {
            if (kJoinerRingDirections[i].x == kJoinerRingDirections[j].x && kJoinerRingDirections[i].z == kJoinerRingDirections[j].z)
                return false;
        }
    }
    return true;
}

constexpr bool ringStepsAre120DegreesApartFromPlusXTowardsPlusZ()
{
    constexpr float cos120 = -0.5f;
    constexpr float sin120 = 0.8660254037844386f;
    if (kJoinerRingDirections[0].x != 1.f || kJoinerRingDirections[0].z != 0.f)
        return false;
    for (std::size_t i = 0u; i < kJoinerRingDirections.size(); ++i)
    {
        const RingStep& from = kJoinerRingDirections[i];
        const RingStep& to   = kJoinerRingDirections[(i + 1u) % kJoinerRingDirections.size()];
        if (absolute(from.x * from.x + from.z * from.z - 1.f) > ringTolerance)
            return false;
        if (absolute(from.x * cos120 - from.z * sin120 - to.x) > ringTolerance
            || absolute(from.x * sin120 + from.z * cos120 - to.z) > ringTolerance)
            return false;
    }
    return true;
}

} // namespace detail

static_assert(kJoinerRingDirections.size() >= static_cast<std::size_t>(og::brawler::session::maxLocalPlayersPerClient - 1)
                  && detail::ringStepsAreDistinct(),
              "BrawlerSeatPolicy: the joiner ring has at least maxLocalPlayersPerClient - 1 distinct angles, so every joiner index of "
              "one connection starts on its own angle (Backlog task 53b)");
static_assert(detail::ringStepsAre120DegreesApartFromPlusXTowardsPlusZ(),
              "BrawlerSeatPolicy: the joiner ring's angles are 0, 120 and 240 degrees, measured from +x towards +z (y is up), as "
              "Backlog task 53b specifies");
static_assert(!std::is_copy_constructible_v<BrawlerSeatPolicy> && !std::is_copy_assignable_v<BrawlerSeatPolicy>
                  && !std::is_move_constructible_v<BrawlerSeatPolicy> && !std::is_move_assignable_v<BrawlerSeatPolicy>,
              "BrawlerSeatPolicy is neither copyable nor movable, as its SimCharacterIdAllocator: a copy or an assignment would issue "
              "an id a character still holds, and sim ids are never reused (SimCharacterId guard G-01)");

} // namespace brawlerSeatPolicy
